#include "Material.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace cortisol::launcher::chams {
namespace {
constexpr std::uint64_t kMagic = 168942106;
constexpr std::array<std::string_view, 4> kStages{"Vertex", "Fragment", "Compute", "Unknown"};
constexpr std::array<std::string_view, 14> kPlatforms{
    "Direct3D_SM40", "Direct3D_SM50", "Direct3D_SM60", "Direct3D_SM65", "Direct3D_XB1", "Direct3D_XBX", "GLSL_120",
    "GLSL_430",      "ESSL_310",      "ESSL_320",      "Metal",         "Vulkan",       "PSSL",         "Unknown"};

void skip_buffer(Reader& reader, bool extended) {
    reader.string();
    // register slot, access, precision, unordered-access flag and buffer type.
    reader.take(6);
    reader.string();
    reader.u32(); // slot count
    reader.u8(); // binding slot
    if (extended) {
        reader.u32(); // added in 26.60 without changing the material version.
    }
    if (reader.boolean()) {
        reader.u8();
    }
    if (reader.boolean()) {
        reader.string();
    }
    if (reader.boolean()) {
        reader.string();
    }
    if (reader.boolean()) {
        reader.string();
        reader.u32();
    }
}

void skip_uniform(Reader& reader) {
    reader.string();
    const auto type = reader.u16();
    if (type >= 2 && type <= 4) {
        reader.u32();
        if (reader.boolean()) {
            reader.take(type == 2 ? 16 : type == 3 ? 36 : 64);
        }
    } else if (type != 5) {
        throw std::runtime_error("unsupported material uniform type");
    }
}

Shader read_shader(Reader& reader, View binary) {
    Shader result;
    result.begin = reader.position();
    result.stage_name = reader.string();
    result.platform_name = reader.string();
    const auto stage = reader.u8();
    const auto platform = reader.u8();
    if (stage >= kStages.size() || result.stage_name != kStages[stage] || platform >= kPlatforms.size() ||
        result.platform_name != kPlatforms[platform]) {
        throw std::runtime_error("material shader stage/platform mismatch");
    }
    result.stage = static_cast<ShaderStage>(stage);
    result.platform = static_cast<ShaderPlatform>(platform);
    const auto inputs_begin = reader.position();
    const auto count = reader.u16();
    if (count > reader.remaining() / 10) {
        throw std::runtime_error("invalid material input count");
    }
    for (unsigned i = 0; i < count; ++i) {
        reader.string();
        reader.take(3);
        reader.boolean();
        if (reader.boolean()) {
            reader.u8();
        }
        if (reader.boolean()) {
            reader.u8();
        }
    }
    result.inputs = binary.subspan(inputs_begin, reader.position() - inputs_begin);
    result.hash = reader.u64();
    result.bgfx = reader.array();
    result.end = reader.position();
    return result;
}

Variant read_variant(Reader& reader, View binary, const std::string& pass) {
    reader.boolean();
    const auto flag_count = reader.u16();
    const auto shader_count = reader.u16();
    for (unsigned flag = 0; flag < flag_count; ++flag) {
        reader.string();
        reader.string();
    }
    Variant variant{pass, {}};
    for (unsigned shader = 0; shader < shader_count; ++shader) {
        variant.shaders.push_back(read_shader(reader, binary));
    }
    return variant;
}

void read_pass(Reader& reader, View binary, std::vector<Variant>& variants) {
    const auto name = reader.string();
    reader.string(); // supported platforms
    reader.string(); // fallback pass
    if (reader.boolean()) {
        reader.u16(); // default blend mode
    }
    const auto flag_count = reader.u16();
    for (unsigned flag = 0; flag < flag_count; ++flag) {
        reader.string();
        const auto value_count = reader.u16();
        for (unsigned value = 0; value < value_count; ++value) {
            reader.string();
        }
    }
    reader.u32(); // output binding signature
    const auto variant_count = reader.u16();
    for (unsigned variant = 0; variant < variant_count; ++variant) {
        variants.push_back(read_variant(reader, binary, name));
    }
}
}

bool is_actor_material(std::string_view name) {
    return (name.starts_with("Actor") || name.starts_with("ItemInHand")) && name.ends_with(".material.bin") &&
        name.find("Prepass") == std::string_view::npos && name.find("ForwardPBR") == std::string_view::npos;
}

bool is_ui_material(std::string_view name) {
    return ((name.starts_with("UI") || name.starts_with("Gameface")) && name.ends_with(".material.bin")) ||
        name == "ImGui.material.bin" || name == "ScreenBlit.material.bin";
}

BgfxShader BgfxShader::read(View binary, ShaderStage stage, ShaderPlatform platform) {
    Reader reader(binary);
    BgfxShader result;
    result.header = copy(reader.take(8));
    const auto expected = stage == ShaderStage::vertex ? "VSH" : stage == ShaderStage::fragment ? "FSH" : "CSH";
    if (!std::equal(expected, expected + 3, result.header.begin()) ||
        (result.header[3] != 5 && !(stage == ShaderStage::compute && result.header[3] == 3))) {
        throw std::runtime_error("invalid bgfx shader header");
    }
    const auto count = reader.u16();
    if (count > reader.remaining() / 7) {
        throw std::runtime_error("invalid bgfx uniform count");
    }
    for (unsigned i = 0; i < count; ++i) {
        Uniform item;
        const auto name = reader.take(reader.u8());
        item.name.assign(name.begin(), name.end());
        item.type = reader.u8();
        item.count = reader.u8();
        item.index = reader.u16();
        item.registers = reader.u16();
        result.uniforms.push_back(std::move(item));
    }
    if (stage == ShaderStage::compute && platform == ShaderPlatform::metal) {
        result.groups = copy(reader.take(6));
    }
    result.program = copy(reader.array());
    if (reader.u8() != 0) {
        throw std::runtime_error("invalid bgfx padding");
    }
    if (reader.remaining()) {
        const auto attributes = reader.u8();
        result.attributes = copy(reader.take(attributes * 2));
        result.size = reader.u16();
    }
    reader.finish();
    return result;
}

Bytes BgfxShader::write() const {
    Bytes result = header;
    if (uniforms.size() > 65535) {
        throw std::runtime_error("too many bgfx uniforms");
    }
    put(result, static_cast<std::uint16_t>(uniforms.size()));
    for (const auto& item : uniforms) {
        if (item.name.size() > 255) {
            throw std::runtime_error("bgfx uniform name too long");
        }
        put(result, static_cast<std::uint8_t>(item.name.size()));
        append(result, bytes(item.name));
        put(result, item.type);
        put(result, item.count);
        put(result, item.index);
        put(result, item.registers);
    }
    append(result, groups);
    array(result, program);
    result.push_back(0);
    if (size >= 0) {
        put(result, static_cast<std::uint8_t>(attributes.size() / 2));
        append(result, attributes);
        put(result, static_cast<std::uint16_t>(size));
    }
    return result;
}

const Uniform* BgfxShader::overlay() const {
    for (const auto& item : uniforms) {
        if (item.name == "OverlayColor") {
            return &item;
        }
    }
    return nullptr;
}

void BgfxShader::add_overlay(const BgfxShader& vertex) {
    if (overlay()) {
        return;
    }
    const auto* binding = vertex.overlay();
    if (!binding || size < 0 || size > 65504) {
        throw std::runtime_error("cannot append OverlayColor binding");
    }
    auto item = *binding;
    item.type |= 0x10;
    item.index = static_cast<std::uint16_t>((size + 15) & ~15);
    item.registers = 1;
    item.count = 1;
    size = item.index + 16;
    uniforms.push_back(std::move(item));
}

void Shader::replace(const Shader& source, const BgfxShader& shader, std::uint64_t hash) {
    Bytes result;
    string(result, stage_name);
    string(result, platform_name);
    put(result, static_cast<std::uint8_t>(stage));
    put(result, static_cast<std::uint8_t>(platform));
    append(result, source.inputs);
    put(result, hash);
    array(result, shader.write());
    replacement = std::move(result);
}

Shader* Variant::find(ShaderStage stage, ShaderPlatform platform) {
    for (auto& shader : shaders) {
        if (shader.stage == stage && shader.platform == platform) {
            return &shader;
        }
    }
    return nullptr;
}

Material::Material(Bytes binary) : raw_(std::move(binary)) {
    try {
        read(true);
    } catch (const std::runtime_error&) {
        // 26.52 and 26.60 both say v26; only the latter adds a u32 to each buffer.
        variants_.clear();
        read(false);
    }
}

void Material::read(bool extended_buffers) {
    Reader reader(raw_);
    if (reader.u64() != kMagic || reader.string() != "RenderDragon.CompiledMaterialDefinition") {
        throw std::runtime_error("not a compiled RenderDragon material");
    }
    if (reader.u64() != 26) {
        throw std::runtime_error("expected material version 26");
    }
    if (copy(reader.take(4)) != copy(bytes("ENON"))) {
        throw std::runtime_error("encrypted material definitions are unsupported");
    }
    const auto name = reader.string();
    if (reader.boolean()) {
        reader.string();
    }
    auto count = reader.u8();
    for (unsigned i = 0; i < count; ++i) {
        skip_buffer(reader, extended_buffers);
    }
    const auto uniforms = reader.u16();
    for (unsigned i = 0; i < uniforms; ++i) {
        skip_uniform(reader);
    }
    if (name != "Core/Builtins") {
        const auto overrides = reader.u16();
        for (unsigned i = 0; i < overrides; ++i) {
            reader.string();
            reader.string();
        }
    }
    const auto passes = reader.u16();
    for (unsigned i = 0; i < passes; ++i) {
        read_pass(reader, raw_, variants_);
    }
    if (reader.u64() != kMagic) {
        throw std::runtime_error("invalid material footer");
    }
    reader.finish();
}

Bytes Material::write() const {
    Bytes result;
    result.reserve(raw_.size());
    std::size_t cursor = 0;
    for (const auto& variant : variants_) {
        for (const auto& shader : variant.shaders) {
            if (!shader.replacement) {
                continue;
            }
            append(result, View(raw_).subspan(cursor, shader.begin - cursor));
            append(result, *shader.replacement);
            cursor = shader.end;
        }
    }
    append(result, View(raw_).subspan(cursor));
    return result;
}

}
