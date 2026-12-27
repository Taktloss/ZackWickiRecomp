#include "virtual_remote.h"

#include <algorithm>
#include <cmath>

namespace Wiimote {
namespace VirtualRemoteDetail {

constexpr uint64_t kReportIntervalUs = 5'000;
constexpr uint8_t kErrorNone = 0, kErrorNoDevice = 7, kErrorAddress = 8;
constexpr uint8_t kStatusExtension = 0x02, kStatusSpeaker = 0x04, kStatusCamera = 0x08;
constexpr uint8_t kBatteryFull = 0xC8;
constexpr uint8_t kEncryptionOn = 0xAA;
constexpr uint32_t kExtensionSpace = 0xA40000, kSpeakerSpace = 0xA20000, kCameraSpace = 0xB00000;
// Accelerometer calibration, 8 high bits of the 10-bit reading at 0 g and 1 g.
constexpr float kZeroG = 0x80 * 4.0f;
constexpr float kRemoteOneG = (0x9A - 0x80) * 4.0f;
constexpr float kNunchukOneG = (0xB3 - 0x80) * 4.0f;
constexpr float kStickCentre = 0x80, kStickRange = 0x60;

template <size_t N, size_t M>
void Put(std::array<uint8_t, N>& memory, size_t at, const std::array<uint8_t, M>& bytes) {
    std::copy(bytes.begin(), bytes.end(), memory.begin() + static_cast<std::ptrdiff_t>(at));
}

uint16_t Acceleration(float g, float oneG) {
    return static_cast<uint16_t>(std::lround(std::clamp(kZeroG + g * oneG, 0.0f, 1023.0f)));
}

uint8_t Stick(float value) {
    return static_cast<uint8_t>(std::lround(kStickCentre + std::clamp(value, -1.0f, 1.0f) * kStickRange));
}

bool Same(const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

} // namespace VirtualRemoteDetail

using namespace VirtualRemoteDetail;

bool VirtualInput::operator==(const VirtualInput& o) const {
    return buttons == o.buttons && c == o.c && z == o.z && stickX == o.stickX && stickY == o.stickY &&
           Same(remote, o.remote) && Same(nunchuk, o.nunchuk) && pointerX == o.pointerX &&
           pointerY == o.pointerY && pointerVisible == o.pointerVisible && rollDegrees == o.rollDegrees;
}

VirtualRemote::VirtualRemote() {
    // Factory calibration, stored twice each; the last byte is the sum plus 0x55.
    constexpr std::array<uint8_t, 11> camera = {0xA1, 0xAA, 0x8B, 0x99, 0xAE, 0x9E, 0x78, 0x30, 0xA7, 0x74, 0xD3};
    constexpr std::array<uint8_t, 10> motion = {0x80, 0x80, 0x80, 0x00, 0x9A, 0x9A, 0x9A, 0x00, 0x40, 0xE3};
    Put(m_eeprom, 0x00, camera);
    Put(m_eeprom, 0x0B, camera);
    Put(m_eeprom, 0x16, motion);
    Put(m_eeprom, 0x20, motion);
    Reset();
}

void VirtualRemote::Reset() {
    m_extension.fill(0);
    m_speaker.fill(0);
    m_camera.fill(0);
    // Zero g, one g, then maximum, minimum and centre of both stick axes.
    std::array<uint8_t, 16> calibration = {0x80, 0x80, 0x80, 0x00, 0xB3, 0xB3, 0xB3, 0x00,
                                           0xE0, 0x20, 0x80, 0xE0, 0x20, 0x80};
    uint8_t sum = 0x55;
    for (size_t i = 0; i < 14; ++i) sum = static_cast<uint8_t>(sum + calibration[i]);
    calibration[14] = sum;
    calibration[15] = static_cast<uint8_t>(sum + 0x55);
    Put(m_extension, 0x20, calibration);
    Put(m_extension, 0x30, calibration);
    Put(m_extension, 0xFA, std::array<uint8_t, 6>{0x00, 0x00, 0xA4, 0x20, 0x00, 0x00}); // Nunchuk
    m_tables.reset();
    m_keyRejected = false;
    m_replies.clear();
    m_leds = 0;
    m_mode = 0x30;
    m_continuous = m_reporting = false;
    m_rumble = m_speakerOn = m_cameraOn = false;
    m_last = {};
    m_lastUs = 0;
    UpdateExtension(m_last);
}

void VirtualRemote::HandleOutput(const uint8_t* report, size_t size) {
    if (size < 2) return;
    const uint8_t id = report[0];
    const uint8_t flags = report[1];
    m_rumble = (flags & 0x01) != 0;
    switch (id) {
    case 0x10: return;                                     // rumble only
    case 0x11: m_leds = flags & 0xF0; break;
    case 0x12:
        if (size < 3) return;
        m_continuous = (flags & 0x04) != 0;
        m_mode = report[2];
        m_reporting = true;
        m_lastUs = 0;
        break;
    case 0x13: break;                                      // camera clock; 0x1A switches the camera itself
    case 0x14: m_speakerOn = (flags & 0x04) != 0; break;
    case 0x15: Status(); return;
    case 0x16: WriteMemory(report, size); return;
    case 0x17: ReadMemory(report, size); return;
    case 0x18: return;                                     // speaker samples
    case 0x19: break;                                      // speaker mute
    case 0x1A: m_cameraOn = (flags & 0x04) != 0; break;
    default: return;
    }
    if (flags & 0x02) Ack(id, kErrorNone);
}

// Replies carry the current buttons in bytes 1 and 2; NextReport fills them in.
void VirtualRemote::Ack(uint8_t id, uint8_t error) { m_replies.push_back({0x22, 0, 0, id, error}); }

void VirtualRemote::Status() {
    uint8_t flags = static_cast<uint8_t>(m_leds | kStatusExtension);
    if (m_speakerOn) flags |= kStatusSpeaker;
    if (m_cameraOn) flags |= kStatusCamera;
    m_replies.push_back({0x20, 0, 0, flags, 0, 0, kBatteryFull});
}

void VirtualRemote::WriteMemory(const uint8_t* report, size_t size) {
    if (size < 6) return;
    const uint32_t address = (report[2] << 16) | (report[3] << 8) | report[4];
    const size_t length = std::min<size_t>({report[5], size - 6, 16});
    const uint8_t* data = report + 6;
    uint8_t error = kErrorNone;
    if ((report[1] & 0x04) == 0) {
        const uint32_t offset = address & 0xFFFF;
        if (offset + length > m_eeprom.size()) error = kErrorAddress;
        else std::copy_n(data, length, m_eeprom.begin() + offset);
    } else {
        const uint32_t space = address & 0xFE0000; // bit 16 mirrors the registers
        const uint32_t reg = address & 0xFF;
        for (size_t i = 0; i < length && reg + i < 0x100; ++i) {
            if (space == kExtensionSpace) WriteExtension(reg + static_cast<uint32_t>(i), data[i]);
            else if (space == kSpeakerSpace) m_speaker[reg + i] = data[i];
            else if (space == kCameraSpace) m_camera[reg + i] = data[i];
            else error = kErrorNoDevice; // e.g. MotionPlus at 0xA60000
        }
    }
    Ack(0x16, error);
}

void VirtualRemote::WriteExtension(uint32_t reg, uint8_t value) {
    // Calibration and identifier are read-only.
    if (reg >= 0x40) {
        if (reg >= 0xFA) return;
        m_extension[reg] = value;
    }
    if (reg >= 0x40 && reg < 0x50) {
        std::array<uint8_t, 16> key{};
        std::copy_n(m_extension.begin() + 0x40, key.size(), key.begin());
        m_tables = ExtCrypto::FromKey(key);
        if (reg == 0x4F) m_keyRejected = !m_tables;
    }
}

uint8_t VirtualRemote::ReadBytes(bool registers, uint32_t address, uint8_t* out, size_t size) const {
    if (!registers) {
        const uint32_t offset = address & 0xFFFF;
        if (offset + size > m_eeprom.size()) return kErrorAddress;
        std::copy_n(m_eeprom.begin() + offset, size, out);
        return kErrorNone;
    }
    const uint32_t space = address & 0xFE0000;
    const uint32_t reg = address & 0xFF;
    const std::array<uint8_t, 0x100>* memory = space == kExtensionSpace ? &m_extension
                                               : space == kSpeakerSpace ? &m_speaker
                                               : space == kCameraSpace  ? &m_camera
                                                                        : nullptr;
    if (memory == nullptr) return kErrorNoDevice;
    for (size_t i = 0; i < size; ++i) out[i] = (*memory)[(reg + i) & 0xFF];
    if (memory == &m_extension && m_extension[0xF0] == kEncryptionOn && m_tables) {
        m_tables->Encrypt(out, reg, size);
    }
    return kErrorNone;
}

void VirtualRemote::ReadMemory(const uint8_t* report, size_t size) {
    if (size < 7) return;
    const bool registers = (report[1] & 0x04) != 0;
    uint32_t address = (report[2] << 16) | (report[3] << 8) | report[4];
    size_t left = static_cast<size_t>((report[5] << 8) | report[6]);
    while (left > 0) {
        const size_t part = std::min<size_t>(left, 16);
        std::vector<uint8_t> reply(22, 0);
        reply[0] = 0x21;
        const uint8_t error = ReadBytes(registers, address, reply.data() + 6, part);
        if (error != kErrorNone) std::fill(reply.begin() + 6, reply.end(), uint8_t{0});
        reply[3] = static_cast<uint8_t>((part - 1) << 4 | error);
        reply[4] = static_cast<uint8_t>(address >> 8);
        reply[5] = static_cast<uint8_t>(address);
        m_replies.push_back(std::move(reply));
        if (error != kErrorNone) return;
        address += static_cast<uint32_t>(part);
        left -= part;
    }
}

void VirtualRemote::UpdateExtension(const VirtualInput& input) {
    const uint16_t x = Acceleration(input.nunchuk.x, kNunchukOneG);
    const uint16_t y = Acceleration(input.nunchuk.y, kNunchukOneG);
    const uint16_t z = Acceleration(input.nunchuk.z, kNunchukOneG);
    m_extension[0] = Stick(input.stickX);
    m_extension[1] = Stick(input.stickY);
    m_extension[2] = static_cast<uint8_t>(x >> 2);
    m_extension[3] = static_cast<uint8_t>(y >> 2);
    m_extension[4] = static_cast<uint8_t>(z >> 2);
    // Buttons are active low.
    m_extension[5] = static_cast<uint8_t>((z & 3) << 6 | (y & 3) << 4 | (x & 3) << 2 | (input.c ? 0 : 2) |
                                          (input.z ? 0 : 1));
}

// Both ends of the sensor bar as the camera sees them. KPAD turns the middle between them into the position
// (read_kpad_dpd, KPADInit), in units of 512 camera pixels: x = -kPosScale * middle, y = kPosScale * (middle + 0.2),
// as for a bar on top of the television. Measured in Zack & Wiki: -1..1 is exactly the picture, y down.
void VirtualRemote::AppendIr(std::vector<uint8_t>& report, bool extended, const VirtualInput& input) const {
    constexpr float kHalfBar = 100, kUnit = 512, kCentreX = 512, kCentreY = 384;
    constexpr float kPosScale = 1.25f / 0.55f, kBarOffset = 0.2f;
    const size_t size = extended ? 12 : 10;
    std::array<uint8_t, 12> ir;
    ir.fill(0xFF);
    if (m_cameraOn && input.pointerVisible) {
        const float middleX = -input.pointerX / kPosScale * kUnit;
        const float middleY = (input.pointerY / kPosScale - kBarOffset) * kUnit;
        const float roll = input.rollDegrees * 3.14159265f / 180.0f;
        std::array<uint16_t, 2> x{}, y{};
        std::array<bool, 2> seen{};
        for (size_t i = 0; i < 2; ++i) {
            const float barX = middleX + (i == 0 ? -kHalfBar : kHalfBar);
            const float px = std::round(kCentreX + barX * std::cos(roll) - middleY * std::sin(roll));
            const float py = std::round(kCentreY + barX * std::sin(roll) + middleY * std::cos(roll));
            seen[i] = px >= 0 && px < 1024 && py >= 0 && py < 768;
            if (!seen[i]) continue;
            x[i] = static_cast<uint16_t>(px);
            y[i] = static_cast<uint16_t>(py);
        }
        const auto high = [&](size_t i) { return static_cast<uint8_t>((y[i] >> 8) << 2 | (x[i] >> 8)); };
        if (extended) {
            for (size_t i = 0; i < 2; ++i) {
                if (!seen[i]) continue;
                ir[i * 3] = static_cast<uint8_t>(x[i]);
                ir[i * 3 + 1] = static_cast<uint8_t>(y[i]);
                ir[i * 3 + 2] = static_cast<uint8_t>(high(i) << 4 | 3);
            }
        } else {
            for (size_t i = 0; i < 2; ++i) {
                if (!seen[i]) continue;
                ir[i * 3] = static_cast<uint8_t>(x[i]);
                ir[i * 3 + 1] = static_cast<uint8_t>(y[i]);
            }
            ir[2] = static_cast<uint8_t>((seen[0] ? high(0) : 0xF) << 4 | (seen[1] ? high(1) : 0xF));
        }
    }
    report.insert(report.end(), ir.begin(), ir.begin() + static_cast<std::ptrdiff_t>(size));
}

std::vector<uint8_t> VirtualRemote::DataReport(const VirtualInput& input) const {
    std::vector<uint8_t> report = {m_mode};
    const auto extension = [&](size_t size) {
        std::array<uint8_t, 21> data{};
        ReadBytes(true, kExtensionSpace, data.data(), size);
        report.insert(report.end(), data.begin(), data.begin() + static_cast<std::ptrdiff_t>(size));
    };
    if (m_mode == 0x3D) {
        extension(21);
        return report;
    }
    report.push_back(static_cast<uint8_t>(input.buttons >> 8));
    report.push_back(static_cast<uint8_t>(input.buttons));
    const auto motion = [&] {
        const uint16_t x = Acceleration(input.remote.x, kRemoteOneG);
        const uint16_t y = Acceleration(input.remote.y, kRemoteOneG);
        const uint16_t z = Acceleration(input.remote.z, kRemoteOneG);
        // The low bits share the button bytes; y and z have one bit less.
        report[1] = static_cast<uint8_t>(report[1] | (x & 3) << 5);
        report[2] = static_cast<uint8_t>(report[2] | ((y >> 1) & 1) << 5 | ((z >> 1) & 1) << 6);
        report.push_back(static_cast<uint8_t>(x >> 2));
        report.push_back(static_cast<uint8_t>(y >> 2));
        report.push_back(static_cast<uint8_t>(z >> 2));
    };
    switch (m_mode) {
    case 0x31: motion(); break;
    case 0x32: extension(8); break;
    case 0x33: motion(); AppendIr(report, true, input); break;
    case 0x34: extension(19); break;
    case 0x35: motion(); extension(16); break;
    case 0x36: AppendIr(report, false, input); extension(9); break;
    case 0x37: motion(); AppendIr(report, false, input); extension(6); break;
    default: report[0] = 0x30; break; // 0x3E/0x3F (full camera data) are not supported
    }
    return report;
}

bool VirtualRemote::NextReport(const VirtualInput& input, uint64_t nowUs, std::vector<uint8_t>& report) {
    if (!m_replies.empty()) {
        report = std::move(m_replies.front());
        m_replies.pop_front();
        report[1] = static_cast<uint8_t>(input.buttons >> 8);
        report[2] = static_cast<uint8_t>(input.buttons);
        return true;
    }
    if (!m_reporting || (m_lastUs != 0 && nowUs - m_lastUs < kReportIntervalUs)) return false;
    if (!m_continuous && m_lastUs != 0 && input == m_last) return false;
    // Keep the cadence, but do not catch up after a long pause.
    m_lastUs = m_lastUs != 0 && nowUs - m_lastUs < 2 * kReportIntervalUs ? m_lastUs + kReportIntervalUs : nowUs;
    m_last = input;
    UpdateExtension(input);
    report = DataReport(input);
    return true;
}

} // namespace Wiimote
