#pragma once

#include <cstdint>

namespace cortisol::replay {
struct Image;
}

namespace cortisol::rendering {

// Called while building the overlay draw list. Zero selects the regular ImGui upload.
std::uint64_t replay_texture(const replay::Image& image, std::uint64_t revision);

}
