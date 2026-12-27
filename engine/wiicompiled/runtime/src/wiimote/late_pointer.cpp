#include "late_pointer.h"

#include "guest_abi/guest_region.h"
#include "memory.h"
#include "virtual_mouse.h"

#include <aurora/gfx.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Wiimote::LatePointer {
namespace LatePointerDetail {

struct Point {
    float x, y;
};

std::atomic<Point> g_published{Point{0, 0}};
std::atomic<bool> g_visible{false}, g_mouse{false};
std::atomic<Point> g_matched{Point{0, 0}}; // for the log only

// Where the game last pointed, -1..1 like the mouse, and what it makes of it on its 640 x 448 screen (measured).
constexpr uint32_t kGuestX = 0x805D41F0, kGuestY = 0x805D41F4;
constexpr Point ToScreen(float x, float y) { return {319.33f * x - 0.27f, -223.83f * y - 0.59f}; }
constexpr float kTolerance = 1.5f;

bool Match(float x, float y, float* offsetX, float* offsetY) {
    if (!g_visible.load(std::memory_order_relaxed)) return false;
    // Pictures that fill the screen and black bars are drawn without any translation. With the pointer in the middle
    // they would pass for it and follow the mouse. The pointer itself is never exactly there.
    if (x == 0.f && y == 0.f) return false;
    const Point guest = ToScreen(Memory::ReadFloat32(kGuestX), Memory::ReadFloat32(kGuestY));
    *offsetX = x - guest.x;
    *offsetY = y - guest.y;
    if (!(std::fabs(*offsetX) < kTolerance && std::fabs(*offsetY) < kTolerance)) return false;
    g_matched.store(guest, std::memory_order_relaxed);
    return true;
}

bool Position(float* x, float* y) {
    if (!g_visible.load(std::memory_order_relaxed)) return false;
    Point now = g_published.load(std::memory_order_relaxed);
    if (g_mouse.load(std::memory_order_relaxed)) {
        const Mouse::State mouse = Mouse::Read();
        if (!mouse.inside) return false;
        now = {mouse.x, mouse.y};
    }
    const Point screen = ToScreen(now.x, now.y);
    *x = screen.x;
    *y = screen.y;
    static const bool log = std::getenv("WIICOMPILED_LOG_POINTER") != nullptr;
    if (log) {
        const Point drawn = g_matched.load(std::memory_order_relaxed);
        std::fprintf(stderr, "pointer drawn %.2f %.2f now %.2f %.2f\n", drawn.x, drawn.y, screen.x, screen.y);
    }
    return true;
}

} // namespace LatePointerDetail

using namespace LatePointerDetail;

void Publish(float x, float y, bool visible, bool mouse) {
    g_published.store({x, y}, std::memory_order_relaxed);
    g_mouse.store(mouse, std::memory_order_relaxed);
    g_visible.store(visible, std::memory_order_relaxed);
}

void Install() {
    if (::GuestRegion::Current() != ::GuestRegion::Id::Rtzp08) return;
    Mouse::WatchMotion();
    aurora_set_late_pointer(Match, Position);
}

} // namespace Wiimote::LatePointer
