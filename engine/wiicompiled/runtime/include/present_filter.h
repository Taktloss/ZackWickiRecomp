#pragma once
#include <cstdint>

// Filters between the finished game picture and the window: edge smoothing, scaling and sharpening.
// Compiled into Aurora (MKW_AURORA_EXTRA_SOURCES), applied before the menu is drawn on top.
namespace present_filter {

struct Settings {
    bool smaa = false;
    // Only acts when enlarging. Shrinking always averages every source pixel.
    bool fsr1 = false;
    // 0 (off) to 1 (strongest).
    float sharpness = 0.0f;
};

// Any thread, takes effect with the next frame.
void Set(const Settings& settings) noexcept;

} // namespace present_filter
