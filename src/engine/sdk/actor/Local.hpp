#pragma once

#include <cstdint>

namespace cortisol::engine::sdk::actor {

[[nodiscard]] std::uintptr_t local_player();
void set_local_player(std::uintptr_t player);
// the ClientInstance that owns the local player, 0 when none is known
[[nodiscard]] std::uintptr_t local_client();
void set_local_client(std::uintptr_t client);
void note_local_knockback();
[[nodiscard]] std::uint32_t local_knockbacks();
void note_local_motion(const float* motion);
void last_local_motion(float* motion);

}
