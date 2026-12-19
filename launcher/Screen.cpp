#include "launcher/Screen.hpp"

#include "launcher/Injector.hpp"
#include "launcher/Platform.hpp"
#include "rendering/ui/Canvas.hpp"
#include "rendering/ui/Theme.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace cortisol::launcher::screen {
namespace {

using namespace rendering::ui::canvas;
namespace theme = rendering::ui::theme;

std::filesystem::path dll;

std::mutex state_mutex;
injector::Status current;
std::string message = "ready";
bool message_ok = true;
std::atomic_bool busy = false;

injector::Status snapshot() {
    std::lock_guard lock(state_mutex);
    return current;
}

std::filesystem::path selected_dll() {
    std::lock_guard lock(state_mutex);
    return dll;
}

void set_message(std::string text, bool ok) {
    std::lock_guard lock(state_mutex);
    message = std::move(text);
    message_ok = ok;
}

void watch() {
    std::thread([] {
        while (true) {
            const auto next = injector::status(selected_dll());
            {
                std::lock_guard lock(state_mutex);
                current = next;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(busy ? 250 : 1000));
        }
    }).detach();
}

void run(bool inject) {
    if (busy.exchange(true)) {
        return;
    }
    const std::filesystem::path target = selected_dll();
    set_message(inject ? "injecting..." : "uninjecting...", true);
    std::thread([inject, target] {
        const auto result = inject ? injector::inject(target) : injector::uninject(target);
        set_message(result.message, result.ok);
        const auto next = injector::status(target);
        {
            std::lock_guard lock(state_mutex);
            current = next;
        }
        busy = false;
    }).detach();
}

void status_row(ImDrawList* draw, ImVec2 origin, float y, std::string_view label, std::string_view value, ImU32 dot) {
    const ImVec2 min = at(origin, 10, y);
    const ImVec2 max(min.x + u(size.x - 20), min.y + u(22));
    draw->AddRectFilled(min, max, theme::m, u(3));
    const float mid = min.y + u(11);
    text_mid(draw, Font::regular, 0.85F, min.x + u(8), mid, theme::A, label);
    const float value_w = text_width(Font::regular, 0.8F, value);
    text_mid(draw, Font::regular, 0.8F, max.x - u(8) - value_w, mid, theme::Z, value);
    draw->AddCircleFilled({max.x - u(14) - value_w, mid}, u(2.5F), dot, 16);
}

}

void init() {
    dll = platform::bundled_dll();
    watch();
}

void render() {
    const injector::Status state = snapshot();
    const std::filesystem::path shown_dll = selected_dll();
    const auto& game = state.game;
    const bool loaded = state.loaded;
    theme::sync();
    const ImGuiIO& io = ImGui::GetIO();
    set_unit(io.DisplaySize.x / size.x);

    ImGui::SetNextWindowPos({0.0F, 0.0F});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::Begin("##launcher", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin(0.0F, 0.0F);
    const ImVec2 end = io.DisplaySize;
    draw->AddRectFilled(origin, end, theme::i);

    draw->AddRectFilled(origin, {end.x, u(36)}, theme::r);
    draw->AddRectFilled({0.0F, u(35.5F)}, {end.x, u(36)}, theme::s);
    button("drag", origin, {end.x - u(30), u(36)});
    if (ImGui::IsItemActivated()) {
        platform::start_window_drag();
    }
    logo(draw, at(origin, 10, 13), 9.0F);
    text_mid(draw, Font::bold, 0.7F, u(10) + image_size("cortisol_word", 9.0F * 661.0F / 101.0F, 9.0F).x + u(26), u(18),
             theme::h, "LAUNCHER");

    if (button("close", {end.x - u(24), u(8)}, {u(18), u(18)})) {
        platform::close_window();
    }
    image_centered(draw, "newclose", {end.x - u(15), u(17)}, 18, 18, ImGui::IsItemHovered() ? theme::A : theme::h);

    const ImU32 on = theme::rgb(84, 214, 120);
    const ImU32 off = theme::h;
    const std::string game_state = game ? "running  pid " + std::to_string(*game) : "not running";
    status_row(draw, origin, 46, "Minecraft", game_state, game ? on : off);
    status_row(draw, origin, 72, "Cortisol", loaded ? "injected" : "not injected",
               loaded ? theme::accent_at(0.5F) : off);

    const bool has_dll = std::filesystem::is_regular_file(shown_dll);
    const bool enabled = game.has_value() && has_dll && !busy;
    const ImVec2 action_min = at(origin, 10, 104);
    const ImVec2 action_max(action_min.x + u(size.x - 20), action_min.y + u(28));
    if (button("action", action_min, {action_max.x - action_min.x, action_max.y - action_min.y}) && enabled) {
        run(!loaded);
    }
    const bool hovered = ImGui::IsItemHovered() && enabled;
    const int start = draw->VtxBuffer.Size;
    const ImU32 fill = !enabled ? theme::m : (loaded ? theme::H : theme::accent().start);
    draw->AddRectFilled(action_min, action_max, fill, u(4));
    if (enabled && !loaded) {
        theme::shade_accent(draw, start, action_min.x, action_max.x);
    }
    if (hovered) {
        draw->AddRectFilled(action_min, action_max, theme::rgb(255, 255, 255, 18), u(4));
    }
    if (loaded && enabled) {
        draw->AddRect(action_min, action_max, theme::l, u(4), 0, u(1));
    }
    const std::string_view label = busy ? "..." : (loaded ? "Uninject" : "Inject");
    const ImU32 label_color = !enabled ? theme::h : (loaded ? theme::A : theme::accent().text);
    text_mid(draw, Font::bold, 1.0F, (action_min.x + action_max.x) * 0.5F - text_width(Font::bold, 1.0F, label) * 0.5F,
             (action_min.y + action_max.y) * 0.5F, label_color, label);

    {
        std::lock_guard lock(state_mutex);
        const std::string shown = !has_dll ? "Cortisol.dll not found next to the launcher"
            : game                         ? message
                                           : "start minecraft first";
        text_mid(draw, Font::regular, 0.75F, u(10), u(150), has_dll && (message_ok || !game) ? theme::W : theme::I,
                 shown);
    }

    ImGui::End();
    ImGui::PopStyleVar(2);
}

}
