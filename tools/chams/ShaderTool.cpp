#include <windows.h>
#include <d3dcompiler.h>
#include <d3d11.h>

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

int validate(const char* manifest, bool vertex = false) {
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    D3D_FEATURE_LEVEL level{};
    const HRESULT created = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                              D3D11_SDK_VERSION, &device, &level, &context);
    if (FAILED(created)) {
        std::fprintf(stderr, "validation device failed: %08lx\n", static_cast<unsigned long>(created));
        return 1;
    }
    std::ifstream input(manifest);
    std::string path;
    unsigned count = 0;
    while (std::getline(input, path)) {
        std::ifstream shader(path, std::ios::binary);
        const std::vector<char> bytes((std::istreambuf_iterator<char>(shader)), {});
        ID3D11PixelShader* pixel = nullptr;
        ID3D11VertexShader* vertex_shader = nullptr;
        const HRESULT result = vertex ? device->CreateVertexShader(bytes.data(), bytes.size(), nullptr, &vertex_shader)
                                      : device->CreatePixelShader(bytes.data(), bytes.size(), nullptr, &pixel);
        if (FAILED(result)) {
            std::fprintf(stderr, "invalid %s shader %s: %08lx\n", vertex ? "vertex" : "pixel", path.c_str(),
                         static_cast<unsigned long>(result));
            context->Release();
            device->Release();
            return 1;
        }
        if (vertex_shader != nullptr) {
            vertex_shader->Release();
        }
        if (pixel != nullptr) {
            pixel->Release();
        }
        ++count;
    }
    context->Release();
    device->Release();
    std::printf("validated %u %s programs on D3D11 hardware\n", count, vertex ? "vertex" : "pixel");
    return count == 0 ? 1 : 0;
}

int compile(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--validate-vertex") {
        return validate(argv[2], true);
    }
    if (argc == 3 && std::string(argv[1]) == "--validate") {
        return validate(argv[2]);
    }
    if (argc != 6) {
        std::fputs("usage: ShaderTool source.hlsl output.dxbc overlay_index buffer_size output.asm\n", stderr);
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary);
    const std::string source((std::istreambuf_iterator<char>(input)), {});
    if (!input || source.empty()) {
        return 2;
    }
    const D3D_SHADER_MACRO defines[]{
        {"CHAMS_OVERLAY_INDEX", argv[3]}, {"CHAMS_BUFFER_SIZE", argv[4]}, {nullptr, nullptr}};
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    const HRESULT result = D3DCompile(source.data(), source.size(), "Chams.hlsl", defines, nullptr, "main", "ps_5_0",
                                      D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (errors != nullptr) {
        std::fwrite(errors->GetBufferPointer(), 1, errors->GetBufferSize(), stderr);
        errors->Release();
    }
    if (FAILED(result)) {
        return 1;
    }
    std::ofstream output(argv[2], std::ios::binary);
    output.write(static_cast<const char*>(code->GetBufferPointer()), code->GetBufferSize());
    ID3DBlob* assembly = nullptr;
    const HRESULT disassembled = D3DDisassemble(code->GetBufferPointer(), code->GetBufferSize(), 0, nullptr, &assembly);
    if (SUCCEEDED(disassembled)) {
        std::ofstream listing(argv[5], std::ios::binary);
        listing.write(static_cast<const char*>(assembly->GetBufferPointer()), assembly->GetBufferSize());
        assembly->Release();
    }
    code->Release();
    return output && SUCCEEDED(disassembled) ? 0 : 1;
}

int main(int argc, char** argv) {
    if (argc != 3 || std::string(argv[1]) != "--batch") {
        return compile(argc, argv);
    }
    std::ifstream manifest(argv[2]);
    if (!manifest) {
        return 2;
    }
    std::string line;
    while (std::getline(manifest, line)) {
        std::vector<std::string> fields;
        std::size_t begin = 0;
        for (;;) {
            const auto end = line.find('\t', begin);
            fields.push_back(line.substr(begin, end - begin));
            if (end == std::string::npos) {
                break;
            }
            begin = end + 1;
        }
        if (fields.size() != 5) {
            return 2;
        }
        std::vector<char*> arguments{argv[0]};
        for (auto& field : fields) {
            arguments.push_back(field.data());
        }
        if (const auto result = compile(6, arguments.data())) {
            return result;
        }
    }
    return 0;
}
