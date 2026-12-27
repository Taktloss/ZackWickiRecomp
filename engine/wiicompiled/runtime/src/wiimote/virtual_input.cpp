// Turns a gamepad, the keyboard or a scripted sequence into the state of the virtual remote.

#include "virtual_input.h"

#include "debug_rooms.h"
#include "guest_abi/guest_region.h"
#include "input_bindings.h"
#include "runtime_log.h"
#include "virtual_mouse.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

extern "C" bool PAD_HLE_RumbleEnabled();

namespace Wiimote {
namespace VirtualInputDetail {

constexpr float kDragSwing = 0.4f; // 1 is half the height of the picture
constexpr float kDeadZone = 0.2f;
constexpr float kFlick = 0.7f, kFlickRelease = 0.4f;
constexpr uint64_t kPressUs = 200'000;
constexpr float kRollGlideSeconds = 0.06f;

// Extra controls beyond the remote's own buttons.
enum : uint32_t {
    kC = 1u << 16, kZ = 1u << 17, kStickUp = 1u << 18, kStickDown = 1u << 19, kStickLeft = 1u << 20,
    kStickRight = 1u << 21, kSwingUp = 1u << 22, kSwingDown = 1u << 23, kSwingLeft = 1u << 24,
    kSwingRight = 1u << 25, kThrust = 1u << 26, kNunchukShake = 1u << 27,
};

struct PadButton { SDL_GamepadButton button; uint32_t control; };
constexpr PadButton kPadButtons[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, RemoteButton::A},          {SDL_GAMEPAD_BUTTON_EAST, kNunchukShake},
    {SDL_GAMEPAD_BUTTON_WEST, kThrust},                   {SDL_GAMEPAD_BUTTON_NORTH, RemoteButton::One},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kC},               {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, RemoteButton::Two},
    {SDL_GAMEPAD_BUTTON_START, RemoteButton::Plus},       {SDL_GAMEPAD_BUTTON_BACK, RemoteButton::Minus},
    {SDL_GAMEPAD_BUTTON_GUIDE, RemoteButton::Home},       {SDL_GAMEPAD_BUTTON_DPAD_UP, RemoteButton::Up},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, RemoteButton::Down},   {SDL_GAMEPAD_BUTTON_DPAD_LEFT, RemoteButton::Left},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, RemoteButton::Right},
};

struct Key { SDL_Scancode key; uint32_t control; };
constexpr Key kKeys[] = {
    {SDL_SCANCODE_W, kStickUp},       {SDL_SCANCODE_S, kStickDown},     {SDL_SCANCODE_A, kStickLeft},
    {SDL_SCANCODE_D, kStickRight},    {SDL_SCANCODE_SPACE, RemoteButton::A}, {SDL_SCANCODE_LSHIFT, RemoteButton::B},
    {SDL_SCANCODE_Q, kC},             {SDL_SCANCODE_E, kZ},             {SDL_SCANCODE_UP, kSwingUp},
    {SDL_SCANCODE_DOWN, kSwingDown},  {SDL_SCANCODE_LEFT, kSwingLeft},  {SDL_SCANCODE_RIGHT, kSwingRight},
    {SDL_SCANCODE_F, kThrust},        {SDL_SCANCODE_R, kNunchukShake},  {SDL_SCANCODE_RETURN, RemoteButton::Plus},
    {SDL_SCANCODE_BACKSPACE, RemoteButton::Minus}, {SDL_SCANCODE_HOME, RemoteButton::Home},
    {SDL_SCANCODE_1, RemoteButton::One}, {SDL_SCANCODE_2, RemoteButton::Two}, {SDL_SCANCODE_I, RemoteButton::Up},
    {SDL_SCANCODE_K, RemoteButton::Down}, {SDL_SCANCODE_J, RemoteButton::Left}, {SDL_SCANCODE_L, RemoteButton::Right},
};

const std::map<std::string, uint32_t> kNames = {
    {"A", RemoteButton::A}, {"B", RemoteButton::B}, {"1", RemoteButton::One}, {"2", RemoteButton::Two},
    {"PLUS", RemoteButton::Plus}, {"MINUS", RemoteButton::Minus}, {"HOME", RemoteButton::Home},
    {"UP", RemoteButton::Up}, {"DOWN", RemoteButton::Down}, {"LEFT", RemoteButton::Left},
    {"RIGHT", RemoteButton::Right}, {"C", kC}, {"Z", kZ}, {"SUP", kStickUp}, {"SDOWN", kStickDown},
    {"SLEFT", kStickLeft}, {"SRIGHT", kStickRight}, {"SWUP", kSwingUp}, {"SWDOWN", kSwingDown},
    {"SWLEFT", kSwingLeft}, {"SWRIGHT", kSwingRight}, {"THRUST", kThrust}, {"SHAKE", kNunchukShake},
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

// A test program (tools/live.py) writes what to hold down into this file, for example "A POS=0.2,-0.4 TILT=30".
struct Live {
    uint32_t controls = 0;
    bool aimed = false, tilted = false, pitched = false;
    float x = 0, y = 0, tilt = 0, pitch = 0;
};

static Live ReadLive() {
    static const char* const path = std::getenv("WIICOMPILED_INPUT_LIVE");
    Live live;
    if (path == nullptr) return live;
    std::ifstream file(path);
    for (std::string word; file >> word;) {
        if (const auto name = kNames.find(word); name != kNames.end()) {
            live.controls |= name->second;
        } else if (std::sscanf(word.c_str(), "POS=%f,%f", &live.x, &live.y) == 2) {
            live.aimed = true;
        } else if (std::sscanf(word.c_str(), "TILT=%f", &live.tilt) == 1) {
            live.tilted = true;
        } else if (std::sscanf(word.c_str(), "PITCH=%f", &live.pitch) == 1) {
            live.pitched = true;
        }
    }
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

VirtualInput VirtualInputSource::Read(uint64_t nowUs, bool rumble) {
    if (m_startUs == 0) m_startUs = nowUs;
    uint32_t controls = 0;
    VirtualInput input;
    SDL_Gamepad* pad = Pad(nowUs);
    float swingX = 0, swingY = 0;
    if (!InputBindings::InputBlocked()) {
        if (pad != nullptr) {
            for (const PadButton& b : kPadButtons) {
                if (SDL_GetGamepadButton(pad, b.button)) controls |= b.control;
            }
            if (Axis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.3f) controls |= RemoteButton::B;
            if (Axis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.3f) controls |= kZ;
            const float x = Axis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = -Axis(pad, SDL_GAMEPAD_AXIS_LEFTY);
            const float length = std::hypot(x, y);
            if (length > kDeadZone) {
                const float scale = (std::min(length, 1.0f) - kDeadZone) / (1.0f - kDeadZone) / length;
                input.stickX = x * scale;
                input.stickY = y * scale;
            }
            swingX = Axis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
            swingY = -Axis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
        }
        int count = 0;
        const bool* keys = SDL_GetKeyboardState(&count);
        for (const Key& k : kKeys) {
            if (keys != nullptr && k.key < count && keys[k.key]) controls |= k.control;
        }
    }
    for (Press& press : m_script) {
        const uint64_t t = nowUs - m_startUs;
        if (press.room != 0 && t >= press.startUs &&
            ::GuestRegion::IsOtherGame(::GuestRegion::Current())) DebugRooms::Request(std::exchange(press.room, 0));
        if (t >= press.startUs && t < press.endUs) controls |= press.control;
    }

    const Live live = ReadLive();
    controls |= live.controls;

    // The mouse points, the wheel turns the remote around its long axis. A script goes first.
    const Mouse::State mouse = Mouse::Read();
    float roll = mouse.tiltDegrees;
    if (mouse.seen && !InputBindings::InputBlocked()) {
        input.pointerX = mouse.x;
        input.pointerY = mouse.y;
        input.pointerVisible = mouse.inside;
        if (mouse.left) controls |= RemoteButton::A;
        if (mouse.right) controls |= RemoteButton::B;
    }
    for (const Aim& aim : m_aims) {
        if (nowUs - m_startUs < aim.startUs) continue;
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
    if (live.pitched) pitch = live.pitch;
    // Glide to the new angle, a real hand does not jump either.
    const float seconds = static_cast<float>(std::min<uint64_t>(nowUs - m_rollUs, 100'000)) / 1e6f;
    m_rollUs = nowUs;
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
        direction.z += swingY / flick;
    }
    m_swingHeld = pressed;
    // Pulling with the left button held is a swing in that direction, one for each stretch of the way.
    if (!mouse.left || !mouse.seen) {
        m_dragging = false;
    } else if (!m_dragging) {
        m_dragging = true;
        m_dragX = mouse.x;
        m_dragY = mouse.y;
    } else if (const float dx = (mouse.x - m_dragX) * 16.0f / 9.0f, dy = m_dragY - mouse.y, way = std::hypot(dx, dy);
               way > kDragSwing) {
        start = true;
        direction.x += dx / way;
        direction.z += dy / way;
        m_dragX = mouse.x;
        m_dragY = mouse.y;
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
