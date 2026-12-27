#pragma once

// Gamepad, keyboard or scripted input for the virtual Wii Remote (virtual_remote.h).

#include "virtual_pose.h"
#include "virtual_remote.h"
#include "virtual_swing.h"

#include <cstdint>
#include <deque>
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
    float m_restX = 0, m_restY = 0;                            // where the mouse was when it last counted as moved
    uint64_t m_stale = 0;                                      // held since the menu, not for the game until let go
    bool m_sticksStale = false;
    uint32_t m_blockCount = 0;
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
    struct Step { uint64_t us; float x, y; };
    std::deque<Step> m_way; // where the mouse was lately, while the key for tilting is held
    float m_tip = 0;        // tipped with a key
    uint64_t m_rollUs = 0;
    uint64_t m_startUs = 0, m_nextPadSearchUs = 0, m_shakeUs = 0, m_nextRumbleUs = 0;
    uint32_t m_pad = 0;
    SwingQueue m_swing;
    bool m_swingHeld = false, m_flicked = false, m_rumble = false;
};

// The gamepad was used after the mouse and the keys.
bool GamepadUsedLast();

// Lets a test program use its gamepad while the game does not read the remote yet.
void PollTestInput();

} // namespace Wiimote
