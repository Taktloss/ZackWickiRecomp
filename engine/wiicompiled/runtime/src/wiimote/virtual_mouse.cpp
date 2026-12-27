#include "virtual_mouse.h"

#include "input_bindings.h"
#include "runtime_config.h"

#include <aurora/aurora.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include "virtual_bindings.h"

#include <algorithm>
#include <array>
#include <mutex>

namespace Wiimote::Mouse {
namespace MouseDetail {

// The game looks at the buttons 30 times a second. A tap on a touch pad is shorter than that.
constexpr Uint64 kShortestClickMs = 80;

std::mutex g_mutex;
State g_state;
std::array<Uint64, 32> g_until{};
bool g_watching = false;

void Move(SDL_WindowID id, float x, float y) {
    int width = 0, height = 0;
    SDL_Window* window = SDL_GetWindowFromID(id);
    if (window == nullptr || !SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0) return;
    float pictureWidth = static_cast<float>(width), pictureHeight = static_cast<float>(height);
    if (RuntimeConfigFile::ForceAspectEnabled()) { // black bars around the picture
        const float shown = aurora_get_present_aspect_ratio(); // 4:3 is a little wider than 4:3, as on a television
        const float aspect = shown > 0 ? shown : 16.0f / 9.0f;
        pictureWidth = std::min(pictureWidth, pictureHeight * aspect);
        pictureHeight = std::min(pictureHeight, pictureWidth / aspect);
    }
    g_state.x = (2.0f * x - static_cast<float>(width)) / pictureWidth;
    g_state.y = (2.0f * y - static_cast<float>(height)) / pictureHeight;
    g_state.inside = g_state.x >= -1 && g_state.x <= 1 && g_state.y >= -1 && g_state.y <= 1;
    g_state.seen = true;
}

} // namespace MouseDetail

using namespace MouseDetail;

void HandleEvent(const SDL_Event& event) {
    const std::lock_guard lock(g_mutex);
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION: Move(event.motion.windowID, event.motion.x, event.motion.y); break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: g_state.inside = false; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: g_state.buttons = 0; break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        Move(event.button.windowID, event.button.x, event.button.y);
        // A click into the settings must not reach the game, but a release always counts.
        const bool down = event.button.down && !InputBindings::InputBlocked();
        if (event.button.button < 1 || event.button.button > 5) break;
        const uint32_t bit = event.button.button + 1u; // SDL counts left, middle, right, side 1, side 2 from 1
        g_state.buttons = down ? g_state.buttons | 1u << bit : g_state.buttons & ~(1u << bit);
        if (down) g_until[bit] = SDL_GetTicks() + kShortestClickMs;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (InputBindings::InputBlocked()) break;
        g_state.notches += event.wheel.y;
        if (event.wheel.y != 0) g_until[event.wheel.y > 0 ? -Bindings::kWheelUp : -Bindings::kWheelDown] = SDL_GetTicks() + kShortestClickMs;
        break;
    default: break;
    }
}

State Read() {
    const std::lock_guard lock(g_mutex);
    State state = g_state;
    const Uint64 now = SDL_GetTicks();
    for (size_t bit = 0; bit < g_until.size(); ++bit) {
        if (now < g_until[bit]) state.buttons |= 1u << bit;
    }
    return state;
}

void WatchMotion() {
    static const bool added = SDL_AddEventWatch(
        [](void*, SDL_Event* event) {
            if (event->type == SDL_EVENT_MOUSE_MOTION) HandleEvent(*event);
            return true;
        },
        nullptr);
    g_watching = added;
}

void PumpWhileWaiting() {
    static Uint64 s_last = 0;
    const Uint64 now = SDL_GetTicks();
    if (!g_watching || now - s_last < 2) return;
    s_last = now;
    SDL_PumpEvents();
}

} // namespace Wiimote::Mouse
