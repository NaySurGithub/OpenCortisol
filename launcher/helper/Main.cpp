#include "launcher/Injector.hpp"
#include "launcher/chams/Patch.hpp"

#include <cstdio>
#include <cwchar>

int wmain(int argc, wchar_t** argv) {
    using namespace cortisol::launcher;
    if (argc != 3) {
        std::fputs(
            "usage: CortisolInjector status|inject|uninject <Cortisol.dll> | prepare-materials <game directory>\n",
            stderr);
        return 2;
    }

    const std::filesystem::path dll(argv[2]);
    if (std::wcscmp(argv[1], L"status") == 0) {
        const auto state = injector::status(dll);
        std::printf("game=%d loaded=%d\n", state.game.value_or(0), state.loaded ? 1 : 0);
        return 0;
    }

    injector::Result result;
    if (std::wcscmp(argv[1], L"prepare-materials") == 0) {
        result = chams::prepare(dll);
    } else if (std::wcscmp(argv[1], L"inject") == 0) {
        result = injector::inject(dll);
    } else if (std::wcscmp(argv[1], L"uninject") == 0) {
        result = injector::uninject(dll);
    } else {
        std::fputs("unknown command\n", stderr);
        return 2;
    }
    std::printf("%s %s\n", result.ok ? "ok" : "fail", result.message.c_str());
    return result.ok ? 0 : 1;
}
