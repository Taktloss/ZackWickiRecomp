#pragma once

// A Wii Remote with a Nunchuk that exists only in software. It answers the game's
// HID output reports the way the hardware does (memory, status, extension with
// encryption, data reports), so the game's own WPAD/KPAD drive it unchanged.
// No SDL and no guest memory in here, so it can be tested on its own.

#include "wiimote_ext_crypto.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace Wiimote {

namespace RemoteButton {
inline constexpr uint16_t Left = 0x0100, Right = 0x0200, Down = 0x0400, Up = 0x0800, Plus = 0x1000;
inline constexpr uint16_t Two = 0x0001, One = 0x0002, B = 0x0004, A = 0x0008, Minus = 0x0010, Home = 0x0080;
} // namespace RemoteButton

struct Vec3 {
    float x = 0, y = 0, z = 0; // in g
};

struct VirtualInput {
    uint16_t buttons = 0;
    bool c = false, z = false;
    float stickX = 0, stickY = 0; // -1..1, up is positive
    Vec3 remote{0, 0, 1};         // lying flat: gravity on z only
    Vec3 nunchuk{0, 0, 1};
    // Where it points: -1..1 across the screen, right and down are positive. Hidden: no sensor bar in sight.
    float pointerX = 0, pointerY = 0;
    bool pointerVisible = true;
    float rollDegrees = 0; // turned clockwise around its long axis; `remote` already includes the gravity for it
    bool operator==(const VirtualInput& o) const;
};

class VirtualRemote {
public:
    VirtualRemote();
    // A new connection: queues are empty and reporting is off until the game asks.
    void Reset();
    void HandleOutput(const uint8_t* report, size_t size);
    // Next input report at time `nowUs`, false when none is due.
    bool NextReport(const VirtualInput& input, uint64_t nowUs, std::vector<uint8_t>& report);
    bool Rumble() const { return m_rumble; }
    bool KeyRejected() const { return m_keyRejected; }

private:
    void Ack(uint8_t id, uint8_t error);
    void Status();
    void WriteMemory(const uint8_t* report, size_t size);
    void ReadMemory(const uint8_t* report, size_t size);
    uint8_t ReadBytes(bool registers, uint32_t address, uint8_t* out, size_t size) const;
    void WriteExtension(uint32_t reg, uint8_t value);
    void UpdateExtension(const VirtualInput& input);
    std::vector<uint8_t> DataReport(const VirtualInput& input) const;
    void AppendIr(std::vector<uint8_t>& report, bool extended, const VirtualInput& input) const;

    std::array<uint8_t, 0x1700> m_eeprom{};
    std::array<uint8_t, 0x100> m_extension{};
    std::array<uint8_t, 0x100> m_speaker{};
    std::array<uint8_t, 0x100> m_camera{};
    std::optional<ExtCrypto::Tables> m_tables;
    bool m_keyRejected = false;
    std::deque<std::vector<uint8_t>> m_replies;
    uint8_t m_leds = 0;
    uint8_t m_mode = 0x30;
    bool m_continuous = false, m_reporting = false;
    bool m_rumble = false, m_speakerOn = false, m_cameraOn = false;
    VirtualInput m_last;
    uint64_t m_lastUs = 0;
};

} // namespace Wiimote
