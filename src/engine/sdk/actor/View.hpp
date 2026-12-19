#pragma once

#include <cstdint>

namespace cortisol::engine::sdk::actor {

// standing player eyes above the feet
inline constexpr double kEyeHeight = 1.62;

// one read of an actor's movement state: position, box, motion, rotation, ground and sneak
struct View {
    std::uintptr_t actor = 0;
    double x = 0.0;
    // feet, the bottom of the box
    double y = 0.0;
    double z = 0.0;
    float low[3]{};
    float high[3]{};
    float motion[3]{};
    float pitch = 0.0F;
    // folded into [0, 360)
    float yaw = 0.0F;
    bool on_ground = false;
    bool sneaking = false;
};

[[nodiscard]] bool read_view(std::uintptr_t actor, View& out);

}
