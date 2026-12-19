#pragma once

#include "engine/sdk/Offsets.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace cortisol::engine::hook::windows {

// the 32 bytes at an Offsets.hpp entry in the reference exe, one table per build
struct Fingerprint {
    const char* name;
    std::uintptr_t offset;
    // the modules (hook or feature folder names) that use this site, comma separated; "core" for shared code
    const char* users;
    std::array<unsigned char, 32> bytes;
};

} // namespace cortisol::engine::hook::windows

#ifndef CORTISOL_FINGERPRINTS_HPP
#error "CORTISOL_FINGERPRINTS_HPP must name the target's Fingerprints.hpp"
#endif
#include CORTISOL_FINGERPRINTS_HPP
