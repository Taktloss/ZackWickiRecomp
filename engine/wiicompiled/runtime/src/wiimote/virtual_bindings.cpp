#include "virtual_bindings.h"

#include "runtime_config.h"
#include "runtime_log.h"
#include "virtual_mouse.h"
#include "virtual_remote.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>

namespace Wiimote::Bindings {
namespace BindingsDetail {

constexpr std::array<Action, kActionCount> kActions = {{
    {"a", "A", RemoteButton::A, kMouseLeft, SDL_SCANCODE_SPACE, SDL_GAMEPAD_BUTTON_SOUTH, false},
    {"b", "B", RemoteButton::B, kMouseRight, SDL_SCANCODE_LSHIFT, kPadAxis + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, false},
    {"one", "1", RemoteButton::One, SDL_SCANCODE_1, kMouseSide1, SDL_GAMEPAD_BUTTON_NORTH, false},
    {"two", "2", RemoteButton::Two, SDL_SCANCODE_2, kMouseSide2, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false},
    {"plus", "+", RemoteButton::Plus, SDL_SCANCODE_RETURN, kNone, SDL_GAMEPAD_BUTTON_START, false},
    {"minus", "-", RemoteButton::Minus, SDL_SCANCODE_BACKSPACE, kNone, SDL_GAMEPAD_BUTTON_BACK, false},
    {"home", "HOME", RemoteButton::Home, SDL_SCANCODE_HOME, kNone, SDL_GAMEPAD_BUTTON_GUIDE, false},
    {"up", "D-pad up", RemoteButton::Up, SDL_SCANCODE_I, kNone, SDL_GAMEPAD_BUTTON_DPAD_UP, false},
    {"down", "D-pad down", RemoteButton::Down, SDL_SCANCODE_K, kNone, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false},
    {"left", "D-pad left", RemoteButton::Left, SDL_SCANCODE_J, kNone, SDL_GAMEPAD_BUTTON_DPAD_LEFT, false},
    {"right", "D-pad right", RemoteButton::Right, SDL_SCANCODE_L, kNone, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false},
    {"tilt_left", "Turn left", kTiltLeft, kWheelDown, kNone, kNone, false},
    {"tilt_right", "Turn right", kTiltRight, kWheelUp, kNone, kNone, false},
    {"level", "Turn back to level", kLevel, kMouseMiddle, kNone, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false},
    {"tilt", "Tilt by hand", kTiltByHand, SDL_SCANCODE_LCTRL, kNone, SDL_GAMEPAD_BUTTON_LEFT_STICK, false},
    {"shake", "Shake", kShake, SDL_SCANCODE_E, kNone, SDL_GAMEPAD_BUTTON_EAST, false},
    {"upright", "Hold upright", kUpright, SDL_SCANCODE_Q, kNone, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false},
    {"sideways", "Hold sideways", kSideways, SDL_SCANCODE_X, kNone, kPadAxis + SDL_GAMEPAD_AXIS_LEFT_TRIGGER, false},
    {"ring", "Ring Wiki", kRing, SDL_SCANCODE_R, kNone, SDL_GAMEPAD_BUTTON_WEST, false},
    {"swing_up", "Swing up", kSwingUp, SDL_SCANCODE_W, SDL_SCANCODE_UP, kNone, false},
    {"swing_down", "Swing down", kSwingDown, SDL_SCANCODE_S, SDL_SCANCODE_DOWN, kNone, false},
    {"swing_left", "Swing left", kSwingLeft, SDL_SCANCODE_A, SDL_SCANCODE_LEFT, kNone, false},
    {"swing_right", "Swing right", kSwingRight, SDL_SCANCODE_D, SDL_SCANCODE_RIGHT, kNone, false},
    {"thrust", "Push forward", kThrust, SDL_SCANCODE_F, kNone, kNone, false},
    // The game never asks for a Nunchuk, so it has no keys at first.
    {"nunchuk_shake", "Shake Nunchuk", kNunchukShake, kNone, kNone, kNone, true},
    {"c", "C", kC, kNone, kNone, kNone, true},
    {"z", "Z", kZ, kNone, kNone, kNone, true},
    {"stick_up", "Stick up", kStickUp, kNone, kNone, kNone, true},
    {"stick_down", "Stick down", kStickDown, kNone, kNone, kNone, true},
    {"stick_left", "Stick left", kStickLeft, kNone, kNone, kNone, true},
    {"stick_right", "Stick right", kStickRight, kNone, kNone, kNone, true},
}};
constexpr float kPullDefault = 0.4f, kWheelDefault = 15.0f;
constexpr const char* kSuffix[kSlotCount] = {"", "_2", "_pad"};

// The menu writes, the thread that feeds the remote reads.
std::array<std::array<std::atomic<int>, kSlotCount>, kActionCount> g_codes;
std::atomic<float> g_pull{kPullDefault}, g_wheel{kWheelDefault};

int Default(int action, int slot) {
    const Action& a = kActions[static_cast<size_t>(action)];
    return slot == kKey1 ? a.key : slot == kKey2 ? a.key2 : a.pad;
}

std::atomic<int>& Code(int action, int slot) { return g_codes[static_cast<size_t>(action)][static_cast<size_t>(slot)]; }
std::string ConfigKey(int action, int slot) { return std::string(kActions[static_cast<size_t>(action)].id) + kSuffix[slot]; }

struct Named { int code; const char* name; };
constexpr Named kNames[] = {
    {kNone, "none"}, {kMouseLeft, "Mouse left"}, {kMouseMiddle, "Mouse middle"}, {kMouseRight, "Mouse right"},
    {kMouseSide1, "Mouse side 1"}, {kMouseSide2, "Mouse side 2"}, {kWheelUp, "Wheel up"}, {kWheelDown, "Wheel down"},
};

bool Parse(int slot, const std::string& text, int& code) {
    if (text == "none") {
        code = kNone;
        return true;
    }
    if (slot == kPad) {
        if (const auto button = SDL_GetGamepadButtonFromString(text.c_str()); button != SDL_GAMEPAD_BUTTON_INVALID) {
            code = button;
            return true;
        }
        const auto axis = SDL_GetGamepadAxisFromString(text.c_str());
        code = kPadAxis + axis;
        return axis != SDL_GAMEPAD_AXIS_INVALID;
    }
    for (const Named& n : kNames) {
        if (text == n.name) {
            code = n.code;
            return true;
        }
    }
    code = SDL_GetScancodeFromName(text.c_str());
    if (code == SDL_SCANCODE_UNKNOWN && text.starts_with("key ")) code = std::atoi(text.c_str() + 4); // no name in SDL
    return code > SDL_SCANCODE_UNKNOWN && code < SDL_SCANCODE_COUNT;
}

void Save(int action, int slot) {
    const int code = Code(action, slot);
    RuntimeConfigFile::SetRemoteSetting(ConfigKey(action, slot), Name(static_cast<Slot>(slot), code));
}

} // namespace BindingsDetail

using namespace BindingsDetail;

const std::array<Action, kActionCount>& Actions() { return kActions; }
int Get(int action, Slot slot) { return Code(action, slot); }
float PullDistance() { return g_pull; }
float WheelDegrees() { return g_wheel; }

std::string Name(Slot slot, int code) {
    if (code == kNone) return "none";
    if (slot == kPad) {
        const char* name = code >= kPadAxis ? SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(code - kPadAxis))
                                            : SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(code));
        return name != nullptr ? name : "none";
    }
    for (const Named& n : kNames) {
        if (code == n.code) return n.name;
    }
    const std::string name = SDL_GetScancodeName(static_cast<SDL_Scancode>(code));
    return name.empty() ? "key " + std::to_string(code) : name;
}

std::string Label(Slot slot, int code) {
    if (code == kNone) return "-";
    if (slot != kPad) return Name(slot, code);
    static constexpr const char* kButtons[] = {"A / Cross", "B / Circle", "X / Square", "Y / Triangle", "Back / Share", "Guide",
                                               "Start / Options", "Left stick", "Right stick", "LB / L1", "RB / R1", "D-pad up",
                                               "D-pad down", "D-pad left", "D-pad right"};
    if (code == kPadAxis + SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return "LT / L2";
    if (code == kPadAxis + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return "RT / R2";
    return code < static_cast<int>(std::size(kButtons)) ? kButtons[code] : Name(slot, code);
}

void Set(int action, Slot slot, int code) {
    if (code != kNone) { // one key does one thing
        for (int a = 0; a < kActionCount; ++a) {
            for (int s = 0; s < kSlotCount; ++s) {
                if ((s == kPad) != (slot == kPad) || (a == action && s == slot) || Code(a, s) != code) continue;
                Code(a, s) = kNone;
                Save(a, s);
            }
        }
    }
    Code(action, slot) = code;
    Save(action, slot);
}

bool IsBound(int key) {
    for (int a = 0; a < kActionCount; ++a) {
        if (Code(a, kKey1) == key || Code(a, kKey2) == key) return true;
    }
    return false;
}

void ResetAll() {
    for (int a = 0; a < kActionCount; ++a) {
        for (int s = 0; s < kSlotCount; ++s) {
            if (Code(a, s) == Default(a, s)) continue;
            Code(a, s) = Default(a, s);
            Save(a, s);
        }
    }
    SetPullDistance(kPullDefault);
    SetWheelDegrees(kWheelDefault);
}

void Load() {
    const auto& settings = RuntimeConfigFile::Get().remoteSettings;
    for (int a = 0; a < kActionCount; ++a) {
        for (int s = 0; s < kSlotCount; ++s) {
            int code = Default(a, s);
            if (const auto it = settings.find(ConfigKey(a, s)); it != settings.end() && !Parse(s, it->second, code)) {
                RT_LOG(RT_TAG_CONFIG) << "remote." << it->first << ": unknown key \"" << it->second << "\"" << std::endl;
                code = Default(a, s);
            }
            Code(a, s) = code;
        }
    }
    const auto number = [&](const char* key, float fallback, float low, float high) {
        const auto it = settings.find(key);
        const float value = it != settings.end() ? std::strtof(it->second.c_str(), nullptr) : fallback;
        return value >= low && value <= high ? value : fallback;
    };
    g_pull = number("pull_distance", kPullDefault, 0.1f, 1.5f);
    g_wheel = number("wheel_degrees", kWheelDefault, 1.0f, 90.0f);
}

void SetPullDistance(float value) {
    g_pull = std::clamp(value, 0.1f, 1.5f);
    RuntimeConfigFile::SetRemoteSetting("pull_distance", std::to_string(g_pull.load()));
}

void SetWheelDegrees(float value) {
    g_wheel = std::clamp(value, 1.0f, 90.0f);
    RuntimeConfigFile::SetRemoteSetting("wheel_degrees", std::to_string(g_wheel.load()));
}

uint64_t ReadKeyboardAndMouse() {
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    const Mouse::State mouse = Mouse::Read();
    uint64_t controls = 0;
    for (int a = 0; a < kActionCount; ++a) {
        for (const int s : {kKey1, kKey2}) {
            const int code = Code(a, s);
            const bool held = code >= 0 ? keys != nullptr && code < count && keys[code] : mouse.Held(code);
            if (held) controls |= kActions[static_cast<size_t>(a)].control;
        }
    }
    return controls;
}

uint64_t ReadPad(SDL_Gamepad* pad) {
    constexpr int kPulled = 32767 * 3 / 10;
    uint64_t controls = 0;
    for (int a = 0; a < kActionCount; ++a) {
        const int code = Code(a, kPad);
        if (code == kNone) continue;
        const bool held = code >= kPadAxis ? SDL_GetGamepadAxis(pad, static_cast<SDL_GamepadAxis>(code - kPadAxis)) > kPulled
                                           : SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(code));
        if (held) controls |= kActions[static_cast<size_t>(a)].control;
    }
    return controls;
}

bool IsMouseButtonFor(uint64_t control) {
    const Mouse::State mouse = Mouse::Read();
    for (int a = 0; a < kActionCount; ++a) {
        if (kActions[static_cast<size_t>(a)].control != control) continue;
        for (const int s : {kKey1, kKey2}) {
            const int code = Code(a, s);
            if (code <= kMouseLeft && code >= kMouseSide2 && mouse.Held(code)) return true;
        }
    }
    return false;
}

} // namespace Wiimote::Bindings
