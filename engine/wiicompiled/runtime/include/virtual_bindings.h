#pragma once

// Which key, mouse button or gamepad button drives which control of the virtual Wii Remote. The settings menu
// changes it, Config.toml [remote] keeps it.

#include <array>
#include <cstdint>
#include <string>

struct SDL_Gamepad;

namespace Wiimote::Bindings {

// The remote's own buttons use their report bits (RemoteButton), the rest starts above them.
enum : uint64_t {
    kC = 1ull << 16, kZ = 1ull << 17, kStickUp = 1ull << 18, kStickDown = 1ull << 19, kStickLeft = 1ull << 20,
    kStickRight = 1ull << 21, kSwingUp = 1ull << 22, kSwingDown = 1ull << 23, kSwingLeft = 1ull << 24,
    kSwingRight = 1ull << 25, kThrust = 1ull << 26, kNunchukShake = 1ull << 27,
    kTiltLeft = 1ull << 28, kTiltRight = 1ull << 29, kLevel = 1ull << 30,
    kShake = 1ull << 31,   // quick strokes for as long as it is held
    kUpright = 1ull << 32, // the remote points at the ceiling
    kRing = 1ull << 33,    // both at once, that is how Wiki is rung
    kSideways = 1ull << 34, // held at both ends, buttons towards the player: cranks, throws, pumps
    kTiltByHand = 1ull << 35, // the mouse tilts the remote instead of pointing, for as long as it is held
    kPitchUp = 1ull << 36, kPitchDown = 1ull << 37, // tips up or down while held, lets go back to level
};

// A keyboard code is an SDL scancode, or one of these. The mouse buttons match PAD_KEY_MOUSE_*.
constexpr int kNone = -1, kMouseLeft = -2, kMouseMiddle = -3, kMouseRight = -4, kMouseSide1 = -5, kMouseSide2 = -6;
constexpr int kWheelUp = -20, kWheelDown = -21;
// A gamepad code is an SDL_GamepadButton, or this plus an SDL_GamepadAxis for a trigger.
constexpr int kPadAxis = 64;

struct Action {
    const char* id;    // name in Config.toml
    const char* label; // name in the menu
    const char* german;
    uint64_t control;
    std::array<int, 3> pull, move; // key, second key and gamepad in the two layouts
    bool nunchuk;
};
constexpr int kActionCount = 33;
const std::array<Action, kActionCount>& Actions();

enum Slot { kKey1, kKey2, kPad, kSlotCount };
int Get(int action, Slot slot);
void Set(int action, Slot slot, int code); // takes the code away from any other action and saves
bool IsBound(int key); // keyboard or mouse code
// Layouts to choose from. Pull: the mouse swings the remote while the button for A is held. Move: it does so with the
// key for "Tilt by hand", slowly to tilt and quickly to swing. Own: what the player changed, kept when another is chosen.
enum Layout { kPull, kMove, kOwn };
Layout CurrentLayout();
bool HasOwn();
void Choose(Layout layout);
bool SwingWithA();
void SetSwingWithA(bool value);
void Load();
std::string Name(Slot slot, int code);  // as saved
std::string Label(Slot slot, int code); // as shown

// How far the mouse has to be pulled for one swing (1 is half the height of the picture), and how far one
// notch of the wheel turns the remote.
float PullDistance();
float WheelDegrees();
void SetPullDistance(float value);
void SetWheelDegrees(float value);

// Everything held down now.
uint64_t ReadKeyboardAndMouse();
uint64_t ReadPad(SDL_Gamepad* pad);
bool IsMouseButtonFor(uint64_t control); // a mouse button bound to this control is held

} // namespace Wiimote::Bindings
