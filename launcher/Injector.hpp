#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace cortisol::launcher::injector {

struct Result {
    bool ok = false;
    std::string message;
};

struct Status {
    std::optional<int> game;
    bool loaded = false;
};

[[nodiscard]] Status status(const std::filesystem::path& dll);
Result inject(const std::filesystem::path& dll);
Result uninject(const std::filesystem::path& dll);

}
