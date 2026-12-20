#include "engine/sdk/actor/View.hpp"

#include "engine/sdk/actor/Flags.hpp"
#include "engine/sdk/entity/Components.hpp"
#include "engine/sdk/entity/Lookup.hpp"

#include <cmath>

namespace cortisol::engine::sdk::actor {
namespace {

using namespace entity::component;

}

bool read_view(Actor source, View& result) {
    if (!source) {
        return false;
    }
    const auto actor = source.address();
    View out;
    float box[6]{};
    float rotation[2]{};
    float position[3]{};
    const std::uintptr_t state = entity::find_component(actor, kStateVector, kStateVectorSize);
    if (state == 0 || !entity::read_floats(state, position, 3) ||
        !entity::read_floats(state + kStateVectorDelta, out.motion, 3) ||
        !entity::read_floats(entity::find_component(actor, kShape, kShapeSize), box, 6) ||
        !entity::read_floats(entity::find_component(actor, kActorRotation, kActorRotationSize), rotation, 2)) {
        return false;
    }
    out.actor = source;
    for (int axis = 0; axis < 3; ++axis) {
        out.low[axis] = box[axis];
        out.high[axis] = box[axis + 3];
    }
    out.x = position[0];
    out.y = box[1];
    out.z = position[2];
    out.pitch = rotation[0];
    out.yaw = static_cast<float>(std::fmod(std::fmod(rotation[1], 360.0) + 360.0, 360.0));
    out.on_ground = entity::has_component(actor, kOnGround);
    out.sneaking = has_flag(actor, flag::sneaking);
    result = out;
    return true;
}

}
