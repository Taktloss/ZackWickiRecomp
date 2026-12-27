// Turns a gamepad, the keyboard or a scripted sequence into the state of the virtual remote.

#include "virtual_input.h"

#include "debug_rooms.h"
#include "guest_abi/guest_region.h"
#include "input_bindings.h"
#include "runtime_log.h"
#include "virtual_bindings.h"
#include "virtual_mouse.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" bool PAD_HLE_RumbleEnabled();

namespace Wiimote {
namespace VirtualInputDetail {

constexpr float kDeadZone = 0.2f;
constexpr float kFlick = 0.7f, kFlickRelease = 0.4f;
constexpr uint64_t kPressUs = 200'000;
constexpr float kRollGlideSeconds = 0.06f;

using namespace Bindings;
constexpr float kMaxTilt = 180.0f, kTiltPerSecond = 120.0f; // a held key turns it this fast
constexpr float kAimPerSecond = 1.8f; // the stick at its end moves the pointer this fast, 2 is the width of the picture

const std::map<std::string, uint64_t> kNames = {
    {"A", RemoteButton::A}, {"B", RemoteButton::B}, {"1", RemoteButton::One}, {"2", RemoteButton::Two},
    {"PLUS", RemoteButton::Plus}, {"MINUS", RemoteButton::Minus}, {"HOME", RemoteButton::Home},
    {"UP", RemoteButton::Up}, {"DOWN", RemoteButton::Down}, {"LEFT", RemoteButton::Left},
    {"RIGHT", RemoteButton::Right}, {"C", kC}, {"Z", kZ}, {"SUP", kStickUp}, {"SDOWN", kStickDown},
    {"SLEFT", kStickLeft}, {"SRIGHT", kStickRight}, {"SWUP", kSwingUp}, {"SWDOWN", kSwingDown},
    {"SWLEFT", kSwingLeft}, {"SWRIGHT", kSwingRight}, {"THRUST", kThrust}, {"NSHAKE", kNunchukShake}, {"SHAKE", kShake}, {"UPRIGHT", kUpright}, {"RING", kRing},
    {"TURNLEFT", kTiltLeft}, {"TURNRIGHT", kTiltRight}, {"LEVEL", kLevel},
};

float Axis(SDL_Gamepad* pad, SDL_GamepadAxis axis) {
    return std::clamp(SDL_GetGamepadAxis(pad, axis) / 32767.0f, -1.0f, 1.0f);
}

} // namespace VirtualInputDetail

using namespace VirtualInputDetail;

VirtualInputSource::VirtualInputSource() {
    // "12.5:A 14:SRIGHT/2": press A at 12.5 s and hold the stick right for 2 s from 14 s on.
    const char* script = std::getenv("WIICOMPILED_INPUT_SCRIPT");
    std::istringstream entries(script != nullptr ? script : "");
    for (std::string entry; entries >> entry;) {
        const size_t colon = entry.find(':');
        const size_t slash = entry.find('/');
        if (colon != std::string::npos && entry.compare(colon + 1, 5, "ROOM=") == 0) {
            const auto at = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
            m_script.push_back({at, UINT64_MAX, 0, static_cast<uint32_t>(std::strtoul(entry.c_str() + colon + 6, nullptr, 16))});
            continue;
        }
        const bool pos = colon != std::string::npos && entry.compare(colon + 1, 4, "POS=") == 0;
        if (pos || (colon != std::string::npos && entry.compare(colon + 1, 5, "TILT=") == 0)) {
            char* rest = nullptr;
            const float a = std::strtof(entry.c_str() + colon + (pos ? 5 : 6), &rest);
            const float b = *rest == ',' ? std::strtof(rest + 1, nullptr) : 0.0f;
            m_aims.push_back({static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6), !pos, a, b});
            continue;
        }
        const auto name = colon == std::string::npos ? kNames.end()
                                                     : kNames.find(entry.substr(colon + 1, slash == std::string::npos ? slash : slash - colon - 1));
        if (name == kNames.end()) {
            RT_LOG(RT_TAG_HLE) << "input script: ignored \"" << entry << "\"" << std::endl;
            continue;
        }
        const auto start = static_cast<uint64_t>(std::strtod(entry.c_str(), nullptr) * 1e6);
        const auto length = slash == std::string::npos
            ? kPressUs : static_cast<uint64_t>(std::strtod(entry.c_str() + slash + 1, nullptr) * 1e6);
        m_script.push_back({start, start + length, name->second});
    }
}

// WIICOMPILED_TEST_PAD=1 plugs in a gamepad that exists only inside this process, so that test runs go through the
// same code as a real one. The live file holds it: "P:south", "P:left_trigger", "PL=0.5,0" and "PR=0,-1" (sticks, down is positive).
class TestPad {
public:
    TestPad() {
        const char* on = std::getenv("WIICOMPILED_TEST_PAD");
        if (on == nullptr || *on != '1') return;
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Test gamepad";
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        m_joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
        RT_LOG(RT_TAG_HLE) << "test gamepad: " << (m_joystick != nullptr ? "plugged in" : SDL_GetError()) << std::endl;
    }
    void Begin() { m_buttons = 0; m_axes = {}; }
    void Word(const std::string& word) {
        float x, y;
        if (word.starts_with("P:")) {
            const char* name = word.c_str() + 2;
            if (word == "P:left_trigger") m_axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] = 1;
            else if (word == "P:right_trigger") m_axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] = 1;
            else if (const SDL_GamepadButton button = Button(name); button >= 0) m_buttons |= 1u << button;
        } else if (std::sscanf(word.c_str(), "PL=%f,%f", &x, &y) == 2) {
            m_axes[SDL_GAMEPAD_AXIS_LEFTX] = x;
            m_axes[SDL_GAMEPAD_AXIS_LEFTY] = y;
        } else if (std::sscanf(word.c_str(), "PR=%f,%f", &x, &y) == 2) {
            m_axes[SDL_GAMEPAD_AXIS_RIGHTX] = x;
            m_axes[SDL_GAMEPAD_AXIS_RIGHTY] = y;
        }
    }
    void End() {
        if (m_joystick == nullptr) return;
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(m_joystick, i, (m_buttons >> i & 1u) != 0);
        for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i) {
            const bool trigger = i >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER; // at rest a trigger is at the low end of the joystick axis
            const float value = trigger ? m_axes[static_cast<size_t>(i)] * 2 - 1 : m_axes[static_cast<size_t>(i)];
            SDL_SetJoystickVirtualAxis(m_joystick, i, static_cast<Sint16>(std::clamp(value, -1.0f, 1.0f) * 32767));
        }
    }

private:
    static SDL_GamepadButton Button(const std::string& name) {
        static const std::unordered_map<std::string, SDL_GamepadButton> kButtons = {
            {"south", SDL_GAMEPAD_BUTTON_SOUTH}, {"east", SDL_GAMEPAD_BUTTON_EAST}, {"west", SDL_GAMEPAD_BUTTON_WEST},
            {"north", SDL_GAMEPAD_BUTTON_NORTH}, {"back", SDL_GAMEPAD_BUTTON_BACK}, {"start", SDL_GAMEPAD_BUTTON_START},
            {"guide", SDL_GAMEPAD_BUTTON_GUIDE}, {"lb", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"rb", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
            {"l3", SDL_GAMEPAD_BUTTON_LEFT_STICK}, {"r3", SDL_GAMEPAD_BUTTON_RIGHT_STICK}, {"up", SDL_GAMEPAD_BUTTON_DPAD_UP},
            {"down", SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {"left", SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {"right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT}};
        const auto found = kButtons.find(name);
        return found != kButtons.end() ? found->second : SDL_GAMEPAD_BUTTON_INVALID;
    }
    SDL_Joystick* m_joystick = nullptr;
    uint32_t m_buttons = 0;
    std::array<float, SDL_GAMEPAD_AXIS_COUNT> m_axes{};
};

// A test program (tools/live.py) writes what to hold down into this file, for example "A POS=0.2,-0.4 TILT=30".
struct Live {
    uint64_t controls = 0;
    bool aimed = false, tilted = false, pitched = false;
    bool released = false; // "FREI": what the script aimed at no longer counts, mouse and stick point again
    float x = 0, y = 0, tilt = 0, pitch = 0;
};

static Live ReadLive() {
    static const char* const path = std::getenv("WIICOMPILED_INPUT_LIVE");
    Live live;
    if (path == nullptr) return live;
    static TestPad pad;
    pad.Begin();
    std::ifstream file(path);
    for (std::string word; file >> word;) {
        pad.Word(word);
        if (const auto name = kNames.find(word); name != kNames.end()) {
            live.controls |= name->second;
        } else if (std::sscanf(word.c_str(), "POS=%f,%f", &live.x, &live.y) == 2) {
            live.aimed = true;
        } else if (std::sscanf(word.c_str(), "TILT=%f", &live.tilt) == 1) {
            live.tilted = true;
        } else if (word == "FREI") {
            live.released = true;
        } else if (std::sscanf(word.c_str(), "PITCH=%f", &live.pitch) == 1) {
            live.pitched = true;
        }
    }
    pad.End();
    return live;
}

SDL_Gamepad* VirtualInputSource::Pad(uint64_t nowUs) {
    if (m_pad != 0) {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(m_pad); pad != nullptr && SDL_GamepadConnected(pad)) return pad;
        m_pad = 0;
    }
    if (nowUs < m_nextPadSearchUs) return nullptr;
    m_nextPadSearchUs = nowUs + 1'000'000;
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    SDL_Gamepad* found = nullptr;
    for (int i = 0; ids != nullptr && i < count && found == nullptr; ++i) {
        if ((found = SDL_GetGamepadFromID(ids[i])) != nullptr) m_pad = ids[i]; // opened by the pad library
    }
    SDL_free(ids);
    if (found != nullptr) {
        const char* name = SDL_GetGamepadName(found);
        RT_LOG(RT_TAG_HLE) << "virtual Wii Remote uses gamepad " << (name != nullptr ? name : "?") << std::endl;
    }
    return found;
}

// How far the bound keys turn the remote. A notch of the wheel is one step, a held key turns on.
static float TiltStep(uint64_t controls, float notches, float seconds) {
    float step = 0;
    for (int a = 0; a < kActionCount; ++a) {
        const uint64_t control = Actions()[static_cast<size_t>(a)].control;
        if (control != kTiltLeft && control != kTiltRight) continue;
        const float sign = control == kTiltRight ? 1.0f : -1.0f;
        bool wheel = false;
        for (const Slot s : {kKey1, kKey2}) {
            const int code = Get(a, s);
            if (code != kWheelUp && code != kWheelDown) continue;
            const float turned = code == kWheelUp ? notches : -notches;
            if (turned > 0) step += sign * turned * WheelDegrees();
            wheel |= turned != 0 || Mouse::Read().Held(code);
        }
        if (!wheel && (controls & control) != 0) step += sign * kTiltPerSecond * seconds;
    }
    return step;
}

VirtualInput VirtualInputSource::Read(uint64_t nowUs, bool rumble) {
    if (m_startUs == 0) m_startUs = nowUs;
    uint64_t controls = 0;
    VirtualInput input;
    SDL_Gamepad* pad = Pad(nowUs);
    float swingX = 0, swingY = 0, aimX = 0, aimY = 0;
    if (!InputBindings::InputBlocked()) {
        if (pad != nullptr) {
            controls |= ReadPad(pad);
            const float x = Axis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = -Axis(pad, SDL_GAMEPAD_AXIS_LEFTY);
            const float length = std::hypot(x, y);
            if (length > kDeadZone) {
                const float scale = (std::min(length, 1.0f) - kDeadZone) / (1.0f - kDeadZone) / length;
                input.stickX = x * scale;
                input.stickY = y * scale;
                // Squared: small moves of the stick aim finely, a full one crosses the picture in about a second.
                aimX = input.stickX * std::hypot(input.stickX, input.stickY);
                aimY = -input.stickY * std::hypot(input.stickX, input.stickY);
            }
            swingX = Axis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
            swingY = -Axis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
        }
        controls |= ReadKeyboardAndMouse();
    }
    for (Press& press : m_script) {
        const uint64_t t = nowUs - m_startUs;
        if (press.room != 0 && t >= press.startUs &&
            ::GuestRegion::IsOtherGame(::GuestRegion::Current())) DebugRooms::Request(std::exchange(press.room, 0));
        if (t >= press.startUs && t < press.endUs) controls |= press.control;
    }

    const Live live = ReadLive();
    controls |= live.controls;

    const float seconds = static_cast<float>(std::min<uint64_t>(nowUs - m_rollUs, 100'000)) / 1e6f;
    m_rollUs = nowUs;

    // The mouse points, the wheel (or whatever is bound to it) turns the remote around its long axis.
    // A script goes first.
    const Mouse::State mouse = Mouse::Read();
    // Scrolling in the menu does not turn the remote.
    m_tilt += TiltStep(controls, InputBindings::InputBlocked() ? 0.0f : mouse.notches - m_notches, seconds);
    m_notches = mouse.notches;
    m_tilt = (controls & kLevel) != 0 ? 0.0f : std::clamp(m_tilt, -kMaxTilt, kMaxTilt);
    float roll = m_tilt;
    if (mouse.seen && !InputBindings::InputBlocked()) {
        input.pointerX = mouse.x;
        input.pointerY = mouse.y;
        input.pointerVisible = mouse.inside;
    }
    // The left stick pushes the pointer, from where the mouse left it. Moving the mouse takes over again.
    if (aimX != 0 || aimY != 0) {
        if (!m_padPoints && input.pointerVisible) {
            m_padX = input.pointerX;
            m_padY = input.pointerY;
        }
        m_padPoints = true;
        m_mouseX = mouse.x;
        m_mouseY = mouse.y;
        m_padX = std::clamp(m_padX + aimX * kAimPerSecond * seconds, -1.0f, 1.0f);
        m_padY = std::clamp(m_padY + aimY * kAimPerSecond * (16.0f / 9.0f) * seconds, -1.0f, 1.0f);
    } else if (std::fabs(mouse.x - m_mouseX) + std::fabs(mouse.y - m_mouseY) > 0.01f) {
        m_padPoints = false;
    }
    if (m_padPoints && !InputBindings::InputBlocked()) {
        input.pointerX = m_padX;
        input.pointerY = m_padY;
        input.pointerVisible = true;
    }
    for (const Aim& aim : m_aims) {
        if (nowUs - m_startUs < aim.startUs || live.released) continue;
        if (aim.tilt) {
            roll = aim.a;
        } else {
            input.pointerX = aim.a;
            input.pointerY = aim.b;
            input.pointerVisible = true;
        }
    }
    if (live.aimed) {
        input.pointerX = live.x;
        input.pointerY = live.y;
        input.pointerVisible = true;
    }
    if (live.tilted) roll = live.tilt;
    float pitch = 0; // 90 points at the ceiling
    if ((controls & (kUpright | kRing)) != 0) pitch = 90.0f;
    if (live.pitched) pitch = live.pitch;
    // Glide to the new angle, a real hand does not jump either.
    const float glide = 1.0f - std::exp(-seconds / kRollGlideSeconds);
    m_roll += (roll - m_roll) * glide;
    if (std::fabs(roll - m_roll) < 0.05f) m_roll = roll;
    m_pitch += (pitch - m_pitch) * glide;
    if (std::fabs(pitch - m_pitch) < 0.05f) m_pitch = pitch;
    input.rollDegrees = m_roll;
    const float radians = m_roll * 3.14159265f / 180.0f, up = m_pitch * 3.14159265f / 180.0f;
    input.remote = {std::sin(radians) * std::cos(up), std::sin(up), std::cos(radians) * std::cos(up)};

    input.buttons = static_cast<uint16_t>(controls);
    input.c = (controls & kC) != 0;
    input.z = (controls & kZ) != 0;
    const float keyX = ((controls & kStickRight) ? 1.0f : 0.0f) - ((controls & kStickLeft) ? 1.0f : 0.0f);
    const float keyY = ((controls & kStickUp) ? 1.0f : 0.0f) - ((controls & kStickDown) ? 1.0f : 0.0f);
    if (keyX != 0 || keyY != 0) {
        const float length = std::hypot(keyX, keyY);
        input.stickX = keyX / length;
        input.stickY = keyY / length;
    }

    // A flick of the right stick is one swing; it must come back before the next one.
    const float flick = std::hypot(swingX, swingY);
    m_flicked = m_flicked ? flick > kFlickRelease : false;
    Vec3 direction{((controls & kSwingRight) ? 1.0f : 0.0f) - ((controls & kSwingLeft) ? 1.0f : 0.0f),
                   (controls & kThrust) ? 1.0f : 0.0f,
                   ((controls & kSwingUp) ? 1.0f : 0.0f) - ((controls & kSwingDown) ? 1.0f : 0.0f)};
    const bool pressed = direction.x != 0 || direction.y != 0 || direction.z != 0;
    bool start = (pressed && !m_swingHeld) || (flick > kFlick && !m_flicked);
    if (flick > kFlick && !m_flicked) {
        m_flicked = true;
        direction.x += swingX / flick;
        direction.y += swingY / flick; // as with the mouse below
        direction.z += swingY / flick;
    }
    m_swingHeld = pressed;
    // Pulling with the mouse button for A held is a swing in that direction, one for each stretch of the way.
    if (!mouse.seen || !IsMouseButtonFor(RemoteButton::A)) {
        m_dragging = false;
    } else if (!m_dragging) {
        m_dragging = true;
        m_dragX = mouse.x;
        m_dragY = mouse.y;
    } else if (const float dx = (mouse.x - m_dragX) * 16.0f / 9.0f, dy = m_dragY - mouse.y, way = std::hypot(dx, dy);
               way > PullDistance()) {
        start = true;
        direction.x += dx / way;
        direction.y += dy / way; // a hand moving the mouse forward also pushes: sawing and pumping read only this axis
        direction.z += dy / way;
        m_dragX = mouse.x;
        m_dragY = mouse.y;
    }
    // Shaking goes on for as long as the key is held, ringing starts once the remote is upright.
    if ((controls & kShake) != 0 || ((controls & kRing) != 0 && m_pitch > 80.0f)) {
        start = !pressed;
        direction = {(controls & kRing) != 0 ? 1.0f : 0.0f, 0.0f, (controls & kRing) != 0 ? 0.0f : 1.0f};
    }
    const Vec3 swing = m_swing.Update(start, direction, nowUs);
    input.remote.x += swing.x;
    input.remote.y += swing.y;
    input.remote.z += swing.z;

    const bool shake = (controls & kNunchukShake) != 0;
    if (shake && nowUs - m_shakeUs >= SwingQueue::kStrokeUs) m_shakeUs = nowUs; // repeats while held
    const float nunchuk = m_shakeUs != 0 ? SwingQueue::Stroke(nowUs - m_shakeUs) : 0.0f;
    input.nunchuk.y += nunchuk;

    // The motor runs for the given time only, so renew it while the game keeps it on.
    const bool wanted = rumble && PAD_HLE_RumbleEnabled();
    if (pad != nullptr && (wanted != m_rumble || (wanted && nowUs >= m_nextRumbleUs))) {
        SDL_RumbleGamepad(pad, wanted ? 0x9000 : 0, wanted ? 0x9000 : 0, wanted ? 1000 : 0);
        m_nextRumbleUs = nowUs + 500'000;
        m_rumble = wanted;
    }
    return input;
}

} // namespace Wiimote
