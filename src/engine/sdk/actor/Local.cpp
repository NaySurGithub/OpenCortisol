#include "engine/sdk/actor/Local.hpp"

#include "engine/sdk/Layout.hpp"
#include "engine/sdk/entity/Lookup.hpp"

#include <array>
#include <atomic>
#include <mutex>

namespace cortisol::engine::sdk::actor {
namespace {

std::atomic<std::uintptr_t> player{0};
std::atomic<std::uintptr_t> client{0};
std::atomic<std::uint32_t> knockbacks{0};
std::mutex motion_mutex;
std::array<float, 3> motion_value{};

}

std::uintptr_t local_player() {
    return player.load(std::memory_order_acquire);
}

void set_local_player(std::uintptr_t value) {
    player.store(value, std::memory_order_release);
}

// ios has an update hook that hands the client over; windows reads it off the player
std::uintptr_t local_client() {
    const std::uintptr_t known = client.load(std::memory_order_acquire);
    const std::uintptr_t actor = player.load(std::memory_order_acquire);
    std::uintptr_t owner = 0;
    if (known != 0 || layout::Block::LocalPlayerClient == 0 || actor == 0 ||
        !entity::read_bytes(actor + layout::Block::LocalPlayerClient, &owner, sizeof(owner))) {
        return known;
    }
    return owner;
}

void set_local_client(std::uintptr_t value) {
    client.store(value, std::memory_order_release);
}

void note_local_knockback() {
    knockbacks.fetch_add(1, std::memory_order_acq_rel);
}

std::uint32_t local_knockbacks() {
    return knockbacks.load(std::memory_order_acquire);
}

void note_local_motion(const float* motion) {
    std::lock_guard lock(motion_mutex);
    motion_value = {motion[0], motion[1], motion[2]};
}

void last_local_motion(float* motion) {
    std::lock_guard lock(motion_mutex);
    motion[0] = motion_value[0];
    motion[1] = motion_value[1];
    motion[2] = motion_value[2];
}

}
