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
    uint32_t buttons = 0;     // held now, bit n is the code -n of virtual_bindings.h
    float notches = 0;        // the wheel so far, up is positive

    bool Held(int code) const { return code < 0 && code > -32 && (buttons >> -code & 1u) != 0; }
};

void HandleEvent(const SDL_Event& event);
State Read();

// Motion counts as soon as SDL hears of it, not only when the runtime works through its events once per retrace.
void WatchMotion();
// Lets SDL hear of it. For waits on the thread that handles the events; does nothing before WatchMotion.
void PumpWhileWaiting();

} // namespace Wiimote::Mouse
