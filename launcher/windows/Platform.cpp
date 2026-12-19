#include "launcher/Platform.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <string_view>

namespace cortisol::launcher::platform {
namespace {

HWND window = nullptr;

}

void attach(void* native_window) {
    window = static_cast<HWND>(native_window);
}

std::filesystem::path bundled_dll() {
    wchar_t buffer[32768]{};
    return GetModuleFileNameW(nullptr, buffer, 32768) ? std::filesystem::path(buffer).parent_path() / L"Cortisol.dll"
                                                      : std::filesystem::path();
}

void start_window_drag() {
    ReleaseCapture();
    SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, 0);
}

void close_window() {
    PostMessageW(window, WM_CLOSE, 0, 0);
}

}
