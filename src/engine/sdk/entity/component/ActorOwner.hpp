#pragma once

#include "engine/sdk/NativeRef.hpp"

namespace cortisol::engine::sdk::entity::component {

struct ActorOwner {
    Actor actor;
};

static_assert(sizeof(ActorOwner) == 0x8);

}
