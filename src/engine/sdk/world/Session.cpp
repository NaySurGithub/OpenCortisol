#include "engine/sdk/world/Session.hpp"

#include "engine/memory/Access.hpp"
#include "engine/sdk/Layout.hpp"
#include "engine/sdk/actor/Local.hpp"

#include <atomic>
#include <chrono>

namespace cortisol::engine::sdk::world {
namespace {

using Clock = std::chrono::steady_clock;

std::atomic<Clock::rep> server_ticked_at{0};

template <typename T>
bool read(std::uintptr_t address, T& value) {
    return address != 0 && memory::read(address, &value, sizeof(value));
}

std::uintptr_t client_of(std::uintptr_t local_player) {
    std::uintptr_t client = actor::local_client();
    if (client == 0 && layout::Block::LocalPlayerClient != 0) {
        read(local_player + layout::Block::LocalPlayerClient, client);
    }
    return client;
}

}

void note_local_server_tick() {
    server_ticked_at = Clock::now().time_since_epoch().count();
}

WorldKind world_kind(std::uintptr_t local_player) {
    if (local_player == 0) {
        return WorldKind::none;
    }
    const auto since_tick = Clock::now().time_since_epoch() - Clock::duration(server_ticked_at.load());
    if (since_tick < std::chrono::seconds(1)) {
        return WorldKind::local;
    }
    std::uintptr_t game = 0;
    std::uintptr_t multiplayer = 0;
    std::uint8_t hosting = 0;
    if (!read(client_of(local_player) + layout::Session::Game, game) ||
        !read(game + layout::Session::Multiplayer, multiplayer) ||
        !read(multiplayer + layout::Session::Hosting, hosting)) {
        return WorldKind::none;
    }
    if ((hosting & 1) != 0) {
        return WorldKind::local;
    }
    std::uintptr_t realm = 0;
    std::int32_t realm_id = 0;
    // the game reads this under the session's mutex; a racy int read only risks one stale answer
    if (read(multiplayer + layout::Session::RealmSession, realm) && read(realm + layout::Session::RealmId, realm_id) &&
        realm_id != 0) {
        return WorldKind::realm;
    }
    return WorldKind::server;
}

bool RemoteSessionCheck::confirmed(std::uintptr_t player) {
    const auto kind = world_kind(player);
    if (kind != WorldKind::realm && kind != WorldKind::server) {
        player_ = 0;
        return false;
    }

    // The local server can stop ticking before the client stops processing turns.
    const auto now = Clock::now();
    if (player_ != player || now - last_checked_ > std::chrono::seconds(1)) {
        player_ = player;
        since_ = now;
    }
    last_checked_ = now;
    return now - since_ >= std::chrono::seconds(2);
}

}
