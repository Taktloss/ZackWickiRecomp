#pragma once

// The mouse as the pointer of the virtual Wii Remote. The thread that pumps SDL events writes,
// the emulation thread reads.

#include <cstdint>

union SDL_Event;

namespace Wiimote::Mouse {

struct State {
    bool seen = false;        // the mouse was used at least once
    bool inside = false;      // it is over the game picture
    float x = 0, y = 0;       // -1..1 across the picture, right and down are positive
    bool left = false, right = false;
    float tiltDegrees = 0;    // where the wheel wants the remote to be
};

void HandleEvent(const SDL_Event& event);
State Read();

} // namespace Wiimote::Mouse
