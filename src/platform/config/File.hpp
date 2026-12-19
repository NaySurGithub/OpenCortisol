#pragma once

#include <filesystem>

namespace cortisol::platform::config {

[[nodiscard]] std::filesystem::path profile_path();

}
