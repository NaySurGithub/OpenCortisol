#pragma once

#include "Bytes.hpp"

#include <array>

namespace cortisol::launcher::chams {
std::array<std::uint8_t, 32> sha256(View binary);
std::string hex(View binary);
std::string hex(std::uint64_t value);
std::string sha256_hex(View binary);
std::uint64_t shader_hash(View binary);
std::uint64_t fingerprint(View binary);
std::string fingerprint_hex(View binary);
}
