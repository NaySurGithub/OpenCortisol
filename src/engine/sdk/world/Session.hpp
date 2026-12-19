#pragma once

#include <chrono>
#include <cstdint>

namespace cortisol::engine::sdk::world {

enum class WorldKind : std::uint8_t {
    none,
    local,
    realm,
    server,
};

// none when there is no local player or the session cannot be determined
[[nodiscard]] WorldKind world_kind(std::uintptr_t local_player);
// the integrated server's tick reports in here, a local world even when the game does not count itself as hosting
void note_local_server_tick();

class RemoteSessionCheck {
public:
    // Pass zero when gameplay is paused or the feature is inactive.
    [[nodiscard]] bool confirmed(std::uintptr_t player);

private:
    using Clock = std::chrono::steady_clock;
    std::uintptr_t player_ = 0;
    Clock::time_point since_{};
    Clock::time_point last_checked_{};
};

}
