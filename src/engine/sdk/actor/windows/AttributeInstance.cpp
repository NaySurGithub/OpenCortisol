#include "engine/sdk/actor/AttributeInstance.hpp"

#include "engine/abi/Call.hpp"

namespace cortisol::engine::sdk::actor {

std::uintptr_t attribute_instance(void* get, std::uintptr_t actor, void* definition) {
    std::uintptr_t handle[2]{};
    using Get = void*(CORTISOL_GAME_CALL*)(std::uintptr_t, std::uintptr_t*, void*);
    reinterpret_cast<Get>(get)(actor, handle, definition);
    return handle[0];
}

}
