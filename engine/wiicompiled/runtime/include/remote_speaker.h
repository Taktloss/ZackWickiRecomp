#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>

namespace Wiimote {

// The loudspeaker inside the Wii Remote, played with the rest of the sound. Reads the output reports the game sends
// to the remote (wiibrew.org/wiki/Wiimote, "Speaker") and adds the result to the game's own mix.
class RemoteSpeaker {
public:
    static constexpr float kStart = 0.04f, kMost = 0.4f; // seconds: gathered before a sound starts, kept at most

    // Automatic: a real remote plays its sounds itself, the PC plays them for the virtual one.
    void SetAlwaysPc(bool always) { m_alwaysPc = always; }
    bool OnPc(bool realRemote) const { return !realRemote || m_alwaysPc; }

    // Every output report to the remote, first byte is its number; its settings count even while it plays them itself,
    // the game sends them only once. Any thread.
    void Output(const uint8_t* report, size_t size, bool play = true) {
        if (size < 2) return;
        std::lock_guard lock(m_mutex);
        const bool on = (report[1] & 0x04) != 0;
        switch (report[0]) {
        case 0x14:
            if (on && !m_on) ResetDecoder();
            m_on = on;
            break;
        case 0x16: Write(report, size); break;
        case 0x18:
            if (play) Samples(report, size);
            break;
        case 0x19: m_muted = on; break;
        default: break;
        }
    }

    // Adds to `frames` interleaved stereo samples at `rate`.
    void Mix(int16_t* out, size_t frames, uint32_t rate) {
        std::lock_guard lock(m_mutex);
        if (!m_playing && (m_queue.empty() || (m_queue.size() < static_cast<size_t>(m_rate * kStart) && ++m_waited < 8))) return;
        m_playing = true;
        m_waited = 0;
        const float step = m_rate / static_cast<float>(rate);
        // The small loudspeaker has no bass, and the packed samples drift away from zero.
        const float drift = 1.0f - std::exp(-6.2831853f * 150.0f / static_cast<float>(rate));
        const auto& table = Filter();
        for (size_t i = 0; i < frames; ++i) {
            for (m_phase += step; m_phase >= 1.0f; m_phase -= 1.0f) {
                m_silence = m_queue.empty() ? m_silence + 1 : 0;
                std::copy(m_points.begin() + 1, m_points.end(), m_points.begin());
                m_points.back() = m_queue.empty() ? 0.0f : m_queue.front();
                if (!m_queue.empty()) m_queue.pop_front();
            }
            const auto& taps = table[static_cast<size_t>(m_phase * kPhases)];
            float now = 0;
            for (size_t k = 0; k < kTaps; ++k) now += taps[k] * m_points[k];
            m_bass += drift * (now - m_bass);
            now = std::tanh((now - m_bass) * m_gain * kBoost / kLoudest) * kLoudest;
            for (size_t side = 0; side < 2; ++side) {
                int16_t& sample = out[i * 2 + side];
                sample = static_cast<int16_t>(std::clamp(std::lround(sample + now), -32768L, 32767L));
            }
        }
        if (m_silence > 2 * kTaps + static_cast<size_t>(m_rate * 0.02f)) { // faded out
            m_playing = false;
            m_bass = 0;
            m_silence = 0;
        }
    }

    void SetVolume(float volume) {
        std::lock_guard lock(m_mutex);
        m_gain = std::clamp(volume, 0.0f, 1.0f);
    }

private:
    static constexpr size_t kTaps = 32, kPhases = 256;
    // The remote was in the player's hand, much nearer than the television; the bell alone came 27 dB below the game.
    static constexpr float kBoost = 4.0f, kLoudest = 14000.0f;

    // Low-pass between the samples: the bell rings at 2.8 kHz, its mirror image at 3.2 kHz has to go.
    static const std::array<std::array<float, kTaps>, kPhases>& Filter() {
        static const auto table = [] {
            std::array<std::array<float, kTaps>, kPhases> t{};
            for (size_t p = 0; p < kPhases; ++p) {
                float sum = 0;
                for (size_t k = 0; k < kTaps; ++k) {
                    constexpr float pi = 3.14159265f, cut = 0.96f;
                    const float x = static_cast<float>(k) - (kTaps / 2 - 1) - static_cast<float>(p) / kPhases;
                    const float window = 0.5f + 0.5f * std::cos(pi * x / (kTaps / 2 + 1));
                    t[p][k] = (std::fabs(x) < 1e-5f ? cut : std::sin(pi * cut * x) / (pi * x)) * window;
                    sum += t[p][k];
                }
                for (float& tap : t[p]) tap /= sum;
            }
            return t;
        }();
        return table;
    }

    void ResetDecoder() {
        m_value = 0;
        m_step = 127;
    }

    // Registers 0xA20001 to 0xA20007: 0, format, rate (low byte first), volume, 0, 0.
    void Write(const uint8_t* report, size_t size) {
        if (size < 6 || (report[1] & 0x04) == 0 || (report[2] & 0xFE) != 0xA2) return;
        const size_t length = std::min<size_t>(report[5], size - 6);
        for (size_t i = 0; i < length && report[4] + i < m_registers.size(); ++i) m_registers[report[4] + i] = report[6 + i];
        m_pcm = m_registers[2] == 0x40;
        const uint32_t divider = m_registers[3] | m_registers[4] << 8;
        // wiibrew gives half of this for ADPCM, but the game sends 150 packets of 40 samples a second for divider 2000.
        if (divider != 0) m_rate = std::clamp(12e6f / static_cast<float>(divider), 1000.0f, 24000.0f);
        m_level = std::min(static_cast<float>(m_registers[5]) / (m_pcm ? 255.0f : 64.0f), 1.0f);
        ResetDecoder();
    }

    void Samples(const uint8_t* report, size_t size) {
        const size_t length = std::min<size_t>({static_cast<size_t>(report[1] >> 3), size - 2, 20});
        if (!m_on) return;
        for (size_t i = 0; i < length; ++i) {
            const uint8_t data = report[2 + i];
            if (m_pcm) Push(static_cast<float>(static_cast<int8_t>(data)) * 256.0f);
            else for (const uint8_t nibble : {static_cast<uint8_t>(data >> 4), static_cast<uint8_t>(data & 15)}) Push(Decode(nibble));
        }
    }

    // Yamaha ADPCM: three bits of size, one of sign, the step follows the size.
    float Decode(uint8_t nibble) {
        static constexpr std::array<int, 8> kNext{230, 230, 230, 230, 307, 409, 512, 614};
        const int size = nibble & 7, change = m_step * (2 * size + 1) / 8;
        m_value = std::clamp(m_value + ((nibble & 8) != 0 ? -change : change), -32768, 32767);
        m_step = std::clamp(m_step * kNext[size] >> 8, 127, 24576);
        return static_cast<float>(m_value);
    }

    void Push(float sample) {
        if (m_queue.size() >= static_cast<size_t>(m_rate * kMost)) m_queue.pop_front();
        m_queue.push_back(m_muted ? 0.0f : sample * m_level);
    }

    std::mutex m_mutex;
    std::atomic<bool> m_alwaysPc{false};
    std::array<uint8_t, 16> m_registers{};
    std::deque<float> m_queue;
    std::array<float, kTaps> m_points{};
    size_t m_silence = 0;
    float m_bass = 0, m_rate = 6000, m_level = 1, m_gain = 1, m_phase = 0;
    int m_value = 0, m_step = 127, m_waited = 0;
    bool m_on = false, m_muted = false, m_pcm = false, m_playing = false;
};

inline RemoteSpeaker& TheRemoteSpeaker() {
    static RemoteSpeaker speaker;
    return speaker;
}

} // namespace Wiimote
