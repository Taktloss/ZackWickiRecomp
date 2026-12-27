#include "virtual_mouse.h"

#include "input_bindings.h"
#include "runtime_config.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <mutex>

namespace Wiimote::Mouse {
namespace MouseDetail {

constexpr float kDegreesPerNotch = 15.0f, kMaxTilt = 180.0f;
constexpr float kPictureAspect = 16.0f / 9.0f;

// The game looks at the buttons 30 times a second. A tap on a touch pad is shorter than that.
constexpr Uint64 kShortestClickMs = 80;

std::mutex g_mutex;
State g_state;
Uint64 g_leftUntil = 0, g_rightUntil = 0;

void Move(SDL_WindowID id, float x, float y) {
    int width = 0, height = 0;
    SDL_Window* window = SDL_GetWindowFromID(id);
    if (window == nullptr || !SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0) return;
    float pictureWidth = static_cast<float>(width), pictureHeight = static_cast<float>(height);
    if (RuntimeConfigFile::ForceAspectEnabled()) { // black bars around the picture
        pictureWidth = std::min(pictureWidth, pictureHeight * kPictureAspect);
        pictureHeight = std::min(pictureHeight, pictureWidth / kPictureAspect);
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
    case SDL_EVENT_WINDOW_FOCUS_LOST: g_state.left = g_state.right = false; break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        Move(event.button.windowID, event.button.x, event.button.y);
        // A click into the settings must not reach the game, but a release always counts.
        const bool down = event.button.down && !InputBindings::InputBlocked();
        const Uint64 until = SDL_GetTicks() + kShortestClickMs;
        if (event.button.button == SDL_BUTTON_LEFT) {
            g_state.left = down;
            if (down) g_leftUntil = until;
        }
        if (event.button.button == SDL_BUTTON_RIGHT) {
            g_state.right = down;
            if (down) g_rightUntil = until;
        }
        if (event.button.button == SDL_BUTTON_MIDDLE && down) g_state.tiltDegrees = 0;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (InputBindings::InputBlocked()) break;
        g_state.tiltDegrees = std::clamp(g_state.tiltDegrees + event.wheel.y * kDegreesPerNotch, -kMaxTilt, kMaxTilt);
        break;
    default: break;
    }
}

State Read() {
    const std::lock_guard lock(g_mutex);
    State state = g_state;
    const Uint64 now = SDL_GetTicks();
    state.left |= now < g_leftUntil;
    state.right |= now < g_rightUntil;
    return state;
}

} // namespace Wiimote::Mouse
