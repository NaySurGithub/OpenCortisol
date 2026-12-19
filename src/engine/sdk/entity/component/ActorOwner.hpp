#pragma once

namespace cortisol::engine::sdk::entity::component {

struct ActorOwner {
    void* actor = nullptr;
};

static_assert(sizeof(ActorOwner) == 0x8);

}
