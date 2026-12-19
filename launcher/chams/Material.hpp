#pragma once

#include "Bytes.hpp"

#include <optional>

namespace cortisol::launcher::chams {

bool is_actor_material(std::string_view name);
bool is_ui_material(std::string_view name);

enum class ShaderStage : std::uint8_t { vertex, fragment, compute, unknown };

enum class ShaderPlatform : std::uint8_t {
    direct3d_sm40,
    direct3d_sm50,
    direct3d_sm60,
    direct3d_sm65,
    direct3d_xb1,
    direct3d_xbx,
    glsl_120,
    glsl_430,
    essl_310,
    essl_320,
    metal,
    vulkan,
    pssl,
    unknown
};

struct Uniform {
    std::string name;
    std::uint8_t type = 0;
    std::uint8_t count = 0;
    std::uint16_t index = 0;
    std::uint16_t registers = 0;
};

struct BgfxShader {
    Bytes header;
    std::vector<Uniform> uniforms;
    Bytes groups;
    Bytes program;
    Bytes attributes;
    int size = -1;

    static BgfxShader read(View binary, ShaderStage stage, ShaderPlatform platform);
    Bytes write() const;
    const Uniform* overlay() const;
    void add_overlay(const BgfxShader& vertex);
};

struct Shader {
    std::string stage_name;
    std::string platform_name;
    ShaderStage stage = ShaderStage::vertex;
    ShaderPlatform platform = ShaderPlatform::direct3d_sm40;
    std::size_t begin = 0;
    std::size_t end = 0;
    std::uint64_t hash = 0;
    View inputs;
    View bgfx;
    std::optional<Bytes> replacement;

    void replace(const Shader& source, const BgfxShader& shader, std::uint64_t hash);
};

struct Variant {
    std::string pass;
    std::vector<Shader> shaders;
    Shader* find(ShaderStage stage, ShaderPlatform platform);
};

// Keep unknown/native metadata as opaque spans; only changed shader records are serialized.
class Material {
public:
    explicit Material(Bytes binary);
    Material(const Material&) = delete;
    Material& operator=(const Material&) = delete;
    std::vector<Variant>& variants() {
        return variants_;
    }
    Bytes write() const;

private:
    void read(bool extended_buffers);
    Bytes raw_;
    std::vector<Variant> variants_;
};

}
