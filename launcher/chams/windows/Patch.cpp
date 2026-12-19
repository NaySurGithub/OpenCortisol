#include "launcher/chams/Patch.hpp"

#include "launcher/chams/Dxbc.hpp"
#include "launcher/chams/Hash.hpp"
#include "launcher/chams/Material.hpp"
#include "ChamsAssets.hpp"
#include "Installation.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace cortisol::launcher::chams {
namespace {
namespace fs = std::filesystem;

std::vector<fs::path> inputs(const fs::path& directory) {
    std::vector<fs::path> result;
    for (const auto& entry : fs::directory_iterator(directory)) {
        const auto name = entry.path().filename().string();
        if (is_actor_material(name) || is_ui_material(name)) {
            if (!is_safe_name(name)) {
                throw std::runtime_error("unsupported material filename");
            }
            files::require_regular(entry.path());
            result.push_back(entry.path());
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

std::string recipe() {
    return sha256_hex(bytes("launcher-chams-1:" + std::string(assets::effect_hash) + ":" +
                            std::string(assets::mask_hash) + ":" + sha256_hex(bytes(assets::overlay)) + ":" +
                            sha256_hex(bytes(assets::notices))));
}

bool current(const fs::path& directory, const std::vector<fs::path>& sources) {
    if (!fs::exists(directory / kReceipt)) {
        return false;
    }
    const auto receipt = files::read_json(directory / kReceipt);
    if (receipt.at("recipe").get<std::string>() != recipe() || receipt.at("inputs").size() != sources.size()) {
        return false;
    }
    for (const auto& path : sources) {
        const auto name = path.filename().string();
        if (!receipt.at("inputs").contains(name) ||
            receipt.at("inputs").at(name).get<std::string>() != files::hash(path)) {
            return false;
        }
    }
    for (const auto& [name, digest] : receipt.at("outputs").items()) {
        if (!is_owned_name(name) || !fs::exists(directory / name) ||
            files::hash(directory / name) != digest.get<std::string>()) {
            return false;
        }
    }
    return receipt.at("outputs").contains("cortisol-chams.abi") &&
        receipt.at("outputs").contains("cortisol-chams.json");
}

class Patcher {
public:
    explicit Patcher(Installation& installation) : installation_(installation) {
    }

    unsigned patch(Material& material, std::string_view name) {
        unsigned count = 0;
        for (auto& variant : material.variants()) {
            if (!variant.pass.starts_with("Depth")) {
                count += patch_variant(variant, name);
            }
        }
        return count;
    }

    const std::string& mask_manifest() const {
        return mask_manifest_;
    }

private:
    bool patch_fragment(BgfxShader& fragment) {
        const auto* overlay = fragment.overlay();
        if (overlay == nullptr || !dxbc::has_world_position(fragment.program)) {
            return false;
        }
        constexpr unsigned vector_bytes = 16;
        const unsigned index = overlay->index / vector_bytes;
        if (overlay->index % vector_bytes != 0 || index >= assets::effect.size()) {
            throw std::runtime_error("unsupported OverlayColor binding");
        }
        const auto key = std::pair{sha256_hex(fragment.program), index};
        auto found = pixels_.find(key);
        if (found == pixels_.end()) {
            auto color = dxbc::append_effect(fragment.program, bytes(assets::effect[index]), index);
            const auto mask = dxbc::append_effect(fragment.program, bytes(assets::mask[index]), index);
            const auto mask_name = "mask_" + sha256_hex(color) + ".dxbc";
            installation_.stage(mask_name, mask);
            mask_manifest_ += fingerprint_hex(color) + " " + mask_name + "\n";
            found = pixels_.emplace(key, std::move(color)).first;
        }
        fragment.program = found->second;
        return true;
    }

    bool sanitize_vertex(BgfxShader& vertex) {
        const auto* overlay = vertex.overlay();
        if (overlay == nullptr) {
            return false;
        }
        constexpr unsigned vector_bytes = 16;
        if (overlay->index % vector_bytes != 0) {
            throw std::runtime_error("unaligned vertex OverlayColor binding");
        }
        const unsigned index = overlay->index / vector_bytes;
        const auto key = std::pair{sha256_hex(vertex.program), index};
        auto found = vertices_.find(key);
        if (found == vertices_.end()) {
            found = vertices_.emplace(key, dxbc::sanitize_overlay(vertex.program, index, 0)).first;
        }
        vertex.program = found->second;
        return true;
    }

    unsigned patch_variant(Variant& variant, std::string_view name) {
        auto* pixel = variant.find(ShaderStage::fragment, ShaderPlatform::direct3d_sm50);
        if (pixel == nullptr) {
            return 0;
        }
        auto fragment = BgfxShader::read(pixel->bgfx, pixel->stage, pixel->platform);
        auto* vertex = variant.find(ShaderStage::vertex, ShaderPlatform::direct3d_sm50);
        std::optional<BgfxShader> vertex_shader;
        if (vertex != nullptr) {
            vertex_shader = BgfxShader::read(vertex->bgfx, vertex->stage, vertex->platform);
            if (name == "ActorPattern.material.bin" || name == "ActorPatternGlint.material.bin" ||
                name.starts_with("ItemInHand")) {
                fragment.add_overlay(*vertex_shader);
            }
        }
        if (!patch_fragment(fragment)) {
            return 0;
        }
        if (vertex_shader && !sanitize_vertex(*vertex_shader)) {
            vertex_shader.reset();
        }
        const auto pixel_hash = shader_hash(fragment.program);
        const auto vertex_hash = vertex_shader ? shader_hash(vertex_shader->program) : 0;
        unsigned count = 0;
        for (auto& shader : variant.shaders) {
            if (shader.platform > ShaderPlatform::direct3d_sm65) {
                continue;
            }
            if (vertex_shader && shader.stage == ShaderStage::vertex) {
                shader.replace(*vertex, *vertex_shader, vertex_hash);
            }
            if (shader.stage == ShaderStage::fragment) {
                shader.replace(*pixel, fragment, pixel_hash);
                ++count;
            }
        }
        return count;
    }

    Installation& installation_;
    std::map<std::pair<std::string, unsigned>, Bytes> pixels_;
    std::map<std::pair<std::string, unsigned>, Bytes> vertices_;
    std::string mask_manifest_;
};

using UiPrograms = std::set<std::pair<std::uint64_t, std::uint64_t>>;

void collect_ui_programs(Material& material, UiPrograms& programs) {
    for (auto& variant : material.variants()) {
        for (const auto& pixel : variant.shaders) {
            if (pixel.stage != ShaderStage::fragment || !pixel.platform_name.starts_with("Direct3D_")) {
                continue;
            }
            const auto* vertex = variant.find(ShaderStage::vertex, pixel.platform);
            if (vertex == nullptr) {
                continue;
            }
            const auto vertex_shader = BgfxShader::read(vertex->bgfx, vertex->stage, vertex->platform);
            const auto pixel_shader = BgfxShader::read(pixel.bgfx, pixel.stage, pixel.platform);
            programs.emplace(fingerprint(vertex_shader.program), fingerprint(pixel_shader.program));
        }
    }
}

std::string ui_manifest(const UiPrograms& programs) {
    std::string result;
    for (const auto& [vertex, pixel] : programs) {
        result += hex(vertex) + " " + hex(pixel) + "\n";
    }
    return result;
}

void backup_original(const fs::path& path, const fs::path& cache, const std::string& original_hash) {
    const auto backup = cache / "originals" / original_hash / path.filename();
    fs::create_directories(backup.parent_path());
    if (fs::exists(backup)) {
        if (files::hash(backup) != original_hash) {
            throw std::runtime_error("damaged original material backup");
        }
        return;
    }
    const auto original = files::read(path);
    if (sha256_hex(original) != original_hash) {
        throw std::runtime_error("stock material changed before backup");
    }
    files::atomic_write(backup, original);
}

void require_stock(const Json& previous, std::string_view name, const std::string& hash) {
    // v2 replaced the stock file; splicing it again would duplicate the effect.
    for (const auto& item : previous.value("materials", Json::array())) {
        if (item.at("name").get<std::string>() == name && item.at("patched_sha256").get<std::string>() == hash &&
            item.at("original_sha256").get<std::string>() != hash) {
            throw std::runtime_error("restore stock materials from the previous installer before injecting: " +
                                     std::string(name));
        }
    }
}

injector::Result prepare_impl(const fs::path& game) {
    const auto directory = fs::canonical(game / "data/renderer/materials");
    DirectoryLock lock(directory);
    const auto cache = directory / ".cortisol-materials";
    if (fs::exists(cache) && fs::is_symlink(fs::symlink_status(cache))) {
        throw std::runtime_error("material cache must not be a symlink");
    }
    fs::create_directories(cache);
    const auto transaction = cache / "transaction";
    Installation::recover(directory, transaction);
    if (fs::exists(transaction)) {
        fs::remove_all(transaction);
    }
    const auto sources = inputs(directory);
    if (current(directory, sources)) {
        return {true, "materials verified"};
    }
    const auto previous = fs::exists(directory / "cortisol-chams.json")
        ? files::read_json(directory / "cortisol-chams.json")
        : Json::object();
    Installation installation(directory, cache);
    Patcher patcher(installation);
    Json manifest{
        {"format", 1}, {"effect", "satin"}, {"source_sha256", assets::effect_hash}, {"materials", Json::array()}};
    Json input_hashes = Json::object();
    UiPrograms ui_pairs;
    unsigned total = 0;
    for (const auto& path : sources) {
        const auto name = path.filename().string();
        auto raw = files::read(path);
        const auto original_hash = sha256_hex(raw);
        input_hashes[name] = original_hash;
        require_stock(previous, name, original_hash);
        Material material(std::move(raw));
        if (is_ui_material(name)) {
            collect_ui_programs(material, ui_pairs);
            continue;
        }
        const auto count = patcher.patch(material, name);
        if (!count) {
            continue;
        }
        const auto patched = material.write();
        Material verify(patched);
        backup_original(path, cache, original_hash);
        installation.stage("Cortisol" + name, patched);
        manifest["materials"].push_back({{"name", name},
                                         {"patched_name", "Cortisol" + name},
                                         {"original_sha256", original_hash},
                                         {"patched_sha256", sha256_hex(patched)},
                                         {"shaders", count}});
        total += count;
    }
    if (!total || ui_pairs.empty()) {
        throw std::runtime_error("compatible actor materials or native UI shaders missing");
    }
    manifest["mask_sha256"] = assets::mask_hash;
    installation.stage("cortisol-entity-mask.txt", bytes(patcher.mask_manifest()));
    installation.stage("cortisol-entity-ui.txt", bytes(ui_manifest(ui_pairs)));
    installation.stage("cortisol-entity-overlay.hlsl", bytes(assets::overlay));
    installation.stage("cortisol-materials-notices.txt", bytes(assets::notices));
    installation.stage("cortisol-chams.json", bytes(files::dump_json(manifest)));
    Json outputs = installation.outputs();
    outputs["cortisol-chams.abi"] = sha256_hex(bytes(kAbi));
    installation.stage(
        kReceipt, bytes(files::dump_json(Json{{"recipe", recipe()}, {"inputs", input_hashes}, {"outputs", outputs}})));
    installation.stage("cortisol-chams.abi", bytes(kAbi));
    for (const auto& path : sources) {
        if (files::hash(path) != input_hashes.at(path.filename().string()).get<std::string>()) {
            throw std::runtime_error("stock material changed during preparation");
        }
    }
    installation.commit(previous);
    return {true, "prepared " + std::to_string(total) + " material shader variants"};
}
}

injector::Result prepare(const fs::path& game_directory) {
    try {
        return prepare_impl(game_directory);
    } catch (const std::exception& error) {
        return {false, std::string("materials: ") + error.what()};
    }
}
}
