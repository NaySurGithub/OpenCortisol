#pragma once

#include "Bytes.hpp"

#include <array>

namespace cortisol::launcher::chams::dxbc {

std::array<std::uint8_t, 16> checksum(View binary);
bool has_world_position(View binary);
Bytes sanitize_overlay(View native, std::uint32_t overlay_index, std::uint32_t buffer_index);
Bytes append_effect(View native, View effect, std::uint32_t overlay_index);

}
