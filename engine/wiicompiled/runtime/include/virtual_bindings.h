#pragma once

// Which key, mouse button or gamepad button drives which control of the virtual Wii Remote. The settings menu
// changes it, Config.toml [remote] keeps it.

#include <array>
#include <cstdint>
#include <string>

struct SDL_Gamepad;

namespace Wiimote::Bindings {

// The remote's own buttons use their report bits (RemoteButton), the rest starts above them.
enum : uint32_t {
    kC = 1u << 16, kZ = 1u << 17, kStickUp = 1u << 18, kStickDown = 1u << 19, kStickLeft = 1u << 20,
    kStickRight = 1u << 21, kSwingUp = 1u << 22, kSwingDown = 1u << 23, kSwingLeft = 1u << 24,
    kSwingRight = 1u << 25, kThrust = 1u << 26, kNunchukShake = 1u << 27,
    kTiltLeft = 1u << 28, kTiltRight = 1u << 29, kLevel = 1u << 30,
};

// A keyboard code is an SDL scancode, or one of these. The mouse buttons match PAD_KEY_MOUSE_*.
constexpr int kNone = -1, kMouseLeft = -2, kMouseMiddle = -3, kMouseRight = -4, kMouseSide1 = -5, kMouseSide2 = -6;
constexpr int kWheelUp = -20, kWheelDown = -21;
// A gamepad code is an SDL_GamepadButton, or this plus an SDL_GamepadAxis for a trigger.
constexpr int kPadAxis = 64;

struct Action {
    const char* id;    // name in Config.toml
    const char* label; // name in the menu
    uint32_t control;
    int key, key2, pad; // as delivered
    bool nunchuk;
};
constexpr int kActionCount = 26;
const std::array<Action, kActionCount>& Actions();

enum Slot { kKey1, kKey2, kPad, kSlotCount };
int Get(int action, Slot slot);
void Set(int action, Slot slot, int code); // takes the code away from any other action and saves
bool IsBound(int key); // keyboard or mouse code
void ResetAll();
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
uint32_t ReadKeyboardAndMouse();
uint32_t ReadPad(SDL_Gamepad* pad);
bool IsMouseButtonFor(uint32_t control); // a mouse button bound to this control is held

} // namespace Wiimote::Bindings
