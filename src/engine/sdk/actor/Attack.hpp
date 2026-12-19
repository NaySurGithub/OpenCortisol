#pragma once

#include <cstdint>

namespace cortisol::engine::sdk::actor {

// GameMode::attack on our own behalf; attack filters let these through (killaura, antifireball, hitswap's follow-up)
bool attack(std::uintptr_t player, std::uintptr_t target, const float* position);
// the arm swing a real click plays, the attack call alone doesn't animate
void swing(std::uintptr_t player);
// true while one of our own attacks is running on this thread
[[nodiscard]] bool attacking_directly();

}
