#pragma once

#include "engine/sdk/entity/Identifier.hpp"
#include "engine/sdk/entity/Registry.hpp"

namespace cortisol::engine::sdk::entity {

struct Context {
    void* owner = nullptr;
    Registry* registry = nullptr;
    Identifier identifier{};
    bool valid = false;
};

}
