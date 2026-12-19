#pragma once

#include <filesystem>

namespace cortisol::launcher::platform {

void attach(void* native_window);
[[nodiscard]] std::filesystem::path bundled_dll();
void start_window_drag();
void close_window();

}
