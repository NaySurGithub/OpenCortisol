#pragma once

#include <cstdint>
#include <string>

namespace cortisol::engine::sdk::actor {

[[nodiscard]] std::uintptr_t actor_of(std::uintptr_t any_actor, std::uint32_t identifier);
[[nodiscard]] std::string name_tag(std::uintptr_t actor);

}
