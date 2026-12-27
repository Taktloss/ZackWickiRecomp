#pragma once

// Gamepad, keyboard or scripted input for the virtual Wii Remote (virtual_remote.h).

#include "virtual_pose.h"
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
        uint64_t control;
        uint32_t room = 0; // "42:ROOM=302" jumps there once (debug_rooms.h)
    };
    struct Aim { // "12:POS=-0.5,0.2" points there from then on, "15:TILT=30" turns the remote
        uint64_t startUs;
        bool tilt;
        float a, b;
    };
    SDL_Gamepad* Pad(uint64_t nowUs);

    std::vector<Press> m_script;
    std::vector<Aim> m_aims;
    float m_tilt = 0, m_notches = 0; // where the wheel wants the remote to be, and the notches counted for it
    float m_padX = 0, m_padY = 0, m_mouseX = 0, m_mouseY = 0; // where the left stick has moved the pointer
    bool m_padPoints = false;                                  // the stick was used after the mouse
    Pose m_pose;             // where it is now, gliding
    uint64_t m_held = 0;     // kUpright or kSideways while one of them is held, and what moves it in there:
    float m_heldX = 0, m_heldY = 0, m_heldLean = 0, m_heldRoll = 0, m_leanX = 0, m_leanY = 0;
    bool m_byHand = false;     // tilting by hand: since where the mouse was, what the stick added, where it pointed
    float m_leanMouse = 0;   // where the mouse was while it leaned the sideways remote by hand
    bool m_leaning = false;
    float m_handX = 0, m_handY = 0, m_handRoll = 0, m_handPitch = 0;
    VirtualInput m_handPointer;
    CircleTracker m_mouseCircle, m_padCircle;
    bool m_dragging = false; // the mouse button for A is held, last swing started at m_dragX, m_dragY
    float m_dragX = 0, m_dragY = 0;
    uint64_t m_rollUs = 0;
    uint64_t m_startUs = 0, m_nextPadSearchUs = 0, m_shakeUs = 0, m_nextRumbleUs = 0;
    uint32_t m_pad = 0;
    SwingQueue m_swing;
    bool m_swingHeld = false, m_flicked = false, m_rumble = false;
};

} // namespace Wiimote
