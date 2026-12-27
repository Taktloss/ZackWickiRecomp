#pragma once

#include "virtual_remote.h"

#include <cmath>

namespace Wiimote {

// How the remote is held, as the accelerometer sees it. The game tells its poses apart by gravity alone:
// upright has it on the long axis, sideways across the buttons, a crank carries it round and round.
struct Pose {
    float roll = 0;  // around the long axis, clockwise
    float pitch = 0; // 90 points at the ceiling
    float lean = 0;  // around the axis through the buttons: upright it leans right, sideways it is the slope

    Vec3 Gravity() const {
        constexpr float k = 3.14159265f / 180.0f;
        const float x = std::sin(roll * k) * std::cos(pitch * k), y = std::sin(pitch * k);
        const float c = std::cos(lean * k), s = std::sin(lean * k);
        return {x * c + y * s, y * c - x * s, std::cos(roll * k) * std::cos(pitch * k)};
    }
};

// Counts how far a hand moves in circles. Only changes of direction count, so it does not matter where the
// centre of the circle is, and moving straight or back and forth turns nothing.
class CircleTracker {
public:
    static constexpr float kStep = 0.03f; // way between two looks at the direction
    static constexpr float kMostPerStep = 100.0f;

    void Reset() { m_started = m_moving = false; }
    // Position with y pointing down. Returns the degrees turned since the last call, clockwise is positive.
    float Update(float x, float y) {
        if (!m_started) {
            m_started = true;
            m_x = x;
            m_y = y;
            return 0;
        }
        const float dx = x - m_x, dy = y - m_y;
        if (std::hypot(dx, dy) < kStep) return 0;
        const float angle = std::atan2(dy, dx) * 180.0f / 3.14159265f;
        const float turned = m_moving ? std::remainder(angle - m_angle, 360.0f) : 0.0f;
        m_moving = true;
        m_angle = angle;
        m_x = x;
        m_y = y;
        return std::fabs(turned) <= kMostPerStep ? turned : 0.0f;
    }

private:
    bool m_started = false, m_moving = false;
    float m_x = 0, m_y = 0, m_angle = 0;
};

} // namespace Wiimote
