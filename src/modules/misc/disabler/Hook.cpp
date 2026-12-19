#include "engine/hook/Manager.hpp"
#include "engine/hook/Backend.hpp"

#include "modules/Manager.hpp"
#include "modules/misc/disabler/Disabler.hpp"
#include "modules/combat/infiniteAura/InfiniteAura.hpp"
#include "modules/combat/tpAura/TpAura.hpp"
#include "modules/combat/velocity/Velocity.hpp"
#include "modules/misc/antiVoid/AntiVoid.hpp"
#include "modules/misc/longJump/LongJump.hpp"
#include "modules/misc/timer/Timer.hpp"
#include "modules/movement/airJump/AirJump.hpp"
#include "modules/movement/fly/Fly.hpp"
#include "modules/movement/phase/Phase.hpp"
#include "modules/movement/speed/Speed.hpp"
#include "engine/memory/Image.hpp"
#include "engine/sdk/Layout.hpp"
#include "engine/sdk/Offsets.hpp"
#include "engine/sdk/actor/Local.hpp"
#include "engine/sdk/entity/Lookup.hpp"
#include "engine/sdk/world/Session.hpp"
#include "engine/hook/authInput/AuthInput.hpp"
#include "engine/hook/packetReceive/PacketReceive.hpp"
#include "engine/hook/packetSend/PacketSend.hpp"
#include "engine/hook/localPlayer/Turn.hpp"
#include "rendering/Overlay.hpp"
#include "rendering/ui/Notification.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <mutex>
#include <unordered_map>

namespace cortisol::engine::hook::impl::disabler {
namespace {

using client::feature::impl::misc::Disabler;
using Clock = std::chrono::steady_clock;

constexpr std::uintptr_t kPosition = auth_input::position;
constexpr std::uintptr_t kDelta = auth_input::delta;
constexpr std::uintptr_t kInputData = auth_input::input_data;
constexpr std::uintptr_t kClientTick = auth_input::client_tick;
// the tick offset comes from the payload layout, not a named validator; anything this big is not a tick
constexpr std::uint64_t kMaxTick = 1ULL << 32;
constexpr std::uint64_t kJumping = 1ULL << 6;
constexpr std::uint64_t kStartJumping = 1ULL << 31;

constexpr int kMovePlayer = packet_receive::move_player;
constexpr int kActorEvent = packet_receive::actor_event;
constexpr int kRespawn = packet_receive::respawn;
constexpr int kChangeDimension = packet_receive::change_dimension;
constexpr int kSetPlayerGameType = packet_receive::set_player_game_type;
constexpr int kCorrectPlayerMovePrediction = packet_receive::correct_player_move_prediction;
constexpr int kDeathInfo = packet_receive::death_info;
constexpr std::uintptr_t kActorEventId = packet_receive::actor_event_id;
constexpr std::uint8_t kEventDeath = 3;
constexpr std::uint8_t kEventDeathSmoke = 61;

constexpr auto kRespawnPause = std::chrono::seconds(3);
constexpr auto kWorldPause = std::chrono::seconds(1);

Mid correction_hook;
Detour prediction_hook;
Detour fall_damage_hook;
std::atomic<bool> dead = false;
std::atomic<Clock::rep> paused_until = 0;

Disabler* active_disabler() {
    auto* disabler = client::feature::Manager::instance().find<Disabler>();
    return disabler != nullptr && disabler->is_enabled() && disabler->lifeboat() ? disabler : nullptr;
}

void pause_for(Clock::duration duration) {
    const Clock::rep until = (Clock::now() + duration).time_since_epoch().count();
    if (until > paused_until.load()) {
        paused_until = until;
    }
}

bool suspended(const Disabler& disabler) {
    if (disabler.no_respawn()) {
        return Clock::now().time_since_epoch().count() < paused_until.load() && !dead;
    }
    return dead || Clock::now().time_since_epoch().count() < paused_until.load();
}

template <typename Module>
bool enabled() {
    auto* module = client::feature::Manager::instance().find<Module>();
    return module != nullptr && module->is_enabled();
}

bool moving_module() {
    using namespace client::feature::impl;
    return enabled<movement::Speed>() || enabled<movement::Fly>() || enabled<movement::Phase>() ||
        enabled<movement::AirJump>() || enabled<misc::LongJump>() || enabled<combat::Velocity>() ||
        enabled<misc::AntiVoid>() || enabled<misc::Timer>() || enabled<combat::TpAura>() ||
        enabled<combat::InfiniteAura>();
}

bool bypass_active() {
    const Disabler* disabler = active_disabler();
    return disabler != nullptr && moving_module() && !suspended(*disabler);
}

// sentinel: every auth input goes out as two copies placed at +2^31 and -2^31 on all three axes with jump, sprint
// and glide forced on and sneaking forced off, the real one never leaves. the bits follow the protocol's input flags
// (Sneaking 8, SneakDown 9, StopSprinting 26, StartSneaking 27, StopGliding 33 off; NorthJump 2, JumpDown 3,
// SprintDown 4, Jumping 6, WantUp 16, Sprinting 20, StartSprinting 25, StartJumping 31, StartGliding 32 on)
constexpr std::uint64_t kSentinelClear = 0xFFFFFFFC71EEFCA3ULL;
constexpr std::uint64_t kSentinelSet = 0x18211005CULL;
constexpr float kSentinelHigh = 2147483648.0F;
constexpr float kSentinelLow = -2147483648.0F;
// a MovePlayer for another runtime id this soon after the last one is dropped
constexpr auto kSentinelMoveWindow = std::chrono::milliseconds(101);

struct SentinelSaved {
    bool edited = false;
    float position[3]{};
    std::uint64_t input = 0;
};
SentinelSaved sentinel_saved;

bool sentinel_active() {
    const auto* disabler = client::feature::Manager::instance().find<Disabler>();
    return disabler != nullptr && disabler->is_enabled() && disabler->sentinel();
}

// the serialized packet carries the high copy; the low one is the same bytes with the three floats flipped
void sentinel_write(std::uintptr_t packet) {
    std::uint64_t input = 0;
    if (!sdk::entity::read_floats(packet + kPosition, sentinel_saved.position, 3) ||
        !sdk::entity::read_bytes(packet + kInputData, &input, sizeof(input))) {
        return;
    }
    sentinel_saved.input = input;
    sentinel_saved.edited = true;
    const float high[3]{kSentinelHigh, kSentinelHigh, kSentinelHigh};
    input = (input & kSentinelClear) | kSentinelSet;
    sdk::entity::write_bytes(packet + kPosition, high, sizeof(high));
    sdk::entity::write_bytes(packet + kInputData, &input, sizeof(input));
}

// the client replays its kept auth inputs after a correction, so it gets its own values back once serialized
void sentinel_written(std::uintptr_t packet) {
    if (!sentinel_saved.edited) {
        return;
    }
    sentinel_saved.edited = false;
    sdk::entity::write_bytes(packet + kPosition, sentinel_saved.position, sizeof(sentinel_saved.position));
    sdk::entity::write_bytes(packet + kInputData, &sentinel_saved.input, sizeof(sentinel_saved.input));
}

bool sentinel_send(const packet_send::Outgoing& packet) {
    if (packet.id != packet_send::player_auth_input || !sentinel_active()) {
        return false;
    }
    std::uint8_t high[12];
    std::uint8_t low[12];
    for (int axis = 0; axis < 3; ++axis) {
        std::memcpy(high + axis * 4, &kSentinelHigh, 4);
        std::memcpy(low + axis * 4, &kSentinelLow, 4);
    }
    const std::string_view pattern(reinterpret_cast<const char*>(high), sizeof(high));
    const std::size_t at = packet.data.find(pattern);
    if (at == std::string::npos) {
        return false;  // not one we edited, let it through untouched
    }
    packet_send::Outgoing second = packet;
    second.data.replace(at, sizeof(low), reinterpret_cast<const char*>(low), sizeof(low));
    packet_send::resend(packet);
    packet_send::resend(second);
    return true;
}

struct SentinelMove {
    std::mutex lock;
    bool set = false;
    std::uint64_t actor = 0;
    Clock::time_point at{};
};
SentinelMove sentinel_move;

bool sentinel_move_player(std::uintptr_t packet) {
    std::uint64_t actor = 0;
    if (!sdk::entity::read_bytes(packet + packet_receive::runtime_id, &actor, sizeof(actor))) {
        return false;
    }
    const auto now = Clock::now();
    std::lock_guard guard(sentinel_move.lock);
    if (!sentinel_move.set || now - sentinel_move.at >= kSentinelMoveWindow) {
        sentinel_move.set = true;
        sentinel_move.actor = actor;
        sentinel_move.at = now;
        return false;
    }
    return actor != sentinel_move.actor;
}

// lifeboat replays movement from the client tick; a constant fake jump with tick 0 makes it lenient
void lifeboat_write(std::uintptr_t packet) {
    if (!bypass_active()) {
        return;
    }
    std::uint64_t tick = 0;
    float y = 0.0F;
    std::uint64_t input = 0;
    if (!sdk::entity::read_bytes(packet + kClientTick, &tick, sizeof(tick)) ||
        !sdk::entity::read_bytes(packet + kPosition + sizeof(float), &y, sizeof(y)) ||
        !sdk::entity::read_bytes(packet + kInputData, &input, sizeof(input)) || tick > kMaxTick) {
        return;
    }
    const int phase = static_cast<int>(tick % 3);
    if (phase == 1) {
        y += 0.02F / 3.0F;
    } else if (phase == 2) {
        y -= 0.02F * 2.0F / 3.0F;
    }
    input |= kJumping;
    if (phase == 0) {
        input |= kStartJumping;
    }
    const float fall = -1.0F / 3.0F;
    const std::uint64_t zero = 0;
    sdk::entity::write_bytes(packet + kPosition + sizeof(float), &y, sizeof(y));
    sdk::entity::write_bytes(packet + kDelta + sizeof(float), &fall, sizeof(fall));
    sdk::entity::write_bytes(packet + kInputData, &input, sizeof(input));
    sdk::entity::write_bytes(packet + kClientTick, &zero, sizeof(zero));
}

void on_write(std::uintptr_t packet) {
    lifeboat_write(packet);
    if (sentinel_active()) {
        sentinel_write(packet);
    }
}

// true drops the packet before the game handles it
bool on_receive(int id, std::uintptr_t packet) {
    const Disabler* disabler = active_disabler();
    switch (id) {
    case kDeathInfo:
        dead = true;
        return false;
    case kActorEvent: {
        std::uint8_t event = 0;
        if (sdk::entity::read_byte(packet + kActorEventId, event) &&
            (event == kEventDeath || event == kEventDeathSmoke) && packet_receive::targets_local(packet)) {
            dead = true;
        }
        return false;
    }
    case kRespawn:
        dead = false;
        if (disabler == nullptr || !disabler->no_respawn()) {
            pause_for(kRespawnPause);
        }
        return false;
    case kChangeDimension:
    case kSetPlayerGameType:
        pause_for(kWorldPause);
        return false;
    case kCorrectPlayerMovePrediction:
        return bypass_active();
    case kMovePlayer:
        if (sentinel_active() && sentinel_move_player(packet)) {
            return true;
        }
        if (disabler == nullptr || !packet_receive::targets_local(packet)) {
            return false;
        }
        return bypass_active() || (disabler->no_respawn() && !suspended(*disabler));
    default:
        return false;
    }
}

bool skip_server_checks() {
    const auto* disabler = client::feature::Manager::instance().find<Disabler>();
    return disabler != nullptr && disabler->is_enabled() && disabler->singleplayer();
}

// these systems only exist in the integrated server, so skipping their tick turns off its checks and nothing else
// (movement correction is not skipped: it is also what moves the server to the client position).
// a tick is (system, context, ...) and returns nothing; the extra slots just forward whatever is in the registers
template <Detour& Hook>
void server_check(void* system, void* context, void* extra, void* more) {
    if (!skip_server_checks()) {
        Hook.call<void>(system, context, extra, more);
    }
}

constexpr float kAcceptAnything = 3.0e38F;
// the threshold is the component's own value, so it's put back once the mode is off
std::unordered_map<std::uintptr_t, float> accept_thresholds;
std::mutex accept_mutex;

void on_correction(Registers& registers) {
    sdk::world::note_local_server_tick();
    const std::uintptr_t threshold = registers.arg(3) + layout::ServerChecks::AcceptThreshold;
    if (registers.arg(3) == 0) {
        return;
    }
    std::lock_guard lock(accept_mutex);
    const auto saved = accept_thresholds.find(threshold);
    if (skip_server_checks()) {
        float current = 0.0F;
        if (saved == accept_thresholds.end() && sdk::entity::read_bytes(threshold, &current, sizeof(current))) {
            accept_thresholds.emplace(threshold, current);
        }
        sdk::entity::write_bytes(threshold, &kAcceptAnything, sizeof(kAcceptAnything));
        // the body clears this byte itself after the accept, so it needs setting again every tick
        const std::uint8_t accept = 1;
        sdk::entity::write_bytes(registers.arg(3) + layout::ServerChecks::AcceptEnabled, &accept, sizeof(accept));
    } else if (saved != accept_thresholds.end()) {
        sdk::entity::write_bytes(threshold, &saved->second, sizeof(saved->second));
        accept_thresholds.erase(saved);
    }
}

sdk::world::RemoteSessionCheck remote_session;

void on_turn(std::uintptr_t player, float*) {
    auto* disabler = client::feature::Manager::instance().find<Disabler>();
    const bool playing = disabler != nullptr && disabler->is_enabled() && disabler->singleplayer() &&
        !rendering::is_menu_visible() && rendering::is_game_cursor_locked();
    if (remote_session.confirmed(playing ? player : 0)) {
        disabler->set_enabled(false);
        rendering::ui::notification::push(rendering::ui::notification::Kind::warning, "Disabler",
                                          "Singleplayer mode only works in a singleplayer world", 3.0F);
    }
}

void install() {
    auth_input::listen_write(&on_write);
    auth_input::listen_written(&sentinel_written);
    packet_send::listen_send(&sentinel_send);
    packet_receive::listen_receive(&on_receive);
    local_player::listen_turn(&on_turn);
    if (!correction_hook) {
        correction_hook.attach<on_correction>(memory::resolve<void>(offsets::ServerChecks::MovementCorrectionBody));
    }
    if (!prediction_hook) {
        prediction_hook.attach(memory::resolve<void>(offsets::ServerChecks::ClientPredictionTick),
                               reinterpret_cast<void*>(&server_check<prediction_hook>));
    }
    if (!fall_damage_hook) {
        if (auto* site = memory::resolve<void>(offsets::ServerChecks::FallDamageTick)) {
            fall_damage_hook.attach(site, reinterpret_cast<void*>(&server_check<fall_damage_hook>));
        }
    }
}

void remove() {
    correction_hook.detach();
    prediction_hook.detach();
    fall_damage_hook.detach();
    dead = false;
    paused_until = 0;
}

}

const Registration registration{install, nullptr, remove};

}
