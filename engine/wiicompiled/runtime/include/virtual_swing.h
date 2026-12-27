#pragma once

#include "virtual_remote.h"

#include <cmath>
#include <cstdint>

namespace Wiimote {

// Turns presses into strokes of the remote. A stroke takes a moment, so a press during one is kept
// and follows right after it. Otherwise quick shaking, as the chainsaw duels want it, loses presses.
class SwingQueue {
public:
    static constexpr uint64_t kStrokeUs = 260'000;
    static constexpr float kStrokeG = 4.6f; // enough for both ends of the stroke to reach the 3.4 g the sensor can show, even against gravity

    // Speeding up, then braking.
    static float Stroke(uint64_t elapsedUs) {
        return elapsedUs >= kStrokeUs ? 0.0f
            : kStrokeG * std::sin(2.0f * 3.14159265f * static_cast<float>(elapsedUs) / static_cast<float>(kStrokeUs));
    }

    // Returns the acceleration of the running stroke at this moment.
    Vec3 Update(bool pressed, Vec3 direction, uint64_t nowUs) {
        const bool running = m_startUs != 0 && nowUs - m_startUs < kStrokeUs;
        if (pressed && running) {
            m_next = direction; // only the latest one, so strokes stop when the presses stop
            m_waiting = true;
        } else if (!running && (pressed || m_waiting)) {
            m_direction = pressed ? direction : m_next;
            m_startUs = nowUs;
            m_waiting = false;
        }
        const float g = m_startUs != 0 ? Stroke(nowUs - m_startUs) : 0.0f;
        return {m_direction.x * g, m_direction.y * g, m_direction.z * g};
    }

private:
    uint64_t m_startUs = 0;
    Vec3 m_direction{}, m_next{};
    bool m_waiting = false;
};

} // namespace Wiimote
