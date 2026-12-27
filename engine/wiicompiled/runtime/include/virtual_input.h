#pragma once

// Gamepad, keyboard or scripted input for the virtual Wii Remote (virtual_remote.h).

#include "virtual_remote.h"
#include "virtual_swing.h"

#include <cstdint>
#include <vector>

struct SDL_Gamepad;

namespace Wiimote {

class VirtualInputSource {
public:
    VirtualInputSource();
    VirtualInput Read(uint64_t nowUs, bool rumble);

private:
    struct Press {
        uint64_t startUs, endUs;
        uint32_t control;
        uint32_t room = 0; // "42:ROOM=302" jumps there once (debug_rooms.h)
    };
    SDL_Gamepad* Pad(uint64_t nowUs);

    std::vector<Press> m_script;
    uint64_t m_startUs = 0, m_nextPadSearchUs = 0, m_shakeUs = 0, m_nextRumbleUs = 0;
    uint32_t m_pad = 0;
    SwingQueue m_swing;
    bool m_swingHeld = false, m_flicked = false, m_rumble = false;
};

} // namespace Wiimote
