#include "control_hint.h"

#include "guest_abi/guest_region.h"
#include "memory.h"

// Zack & Wiki (RTZP08): what the game says about holding the remote right now. The script of a stage sets the grip with
// its command 0x94 (0x80198664 -> 0x80184FA4). Seen in 2/0 and 3/0 with all 26 grips.
namespace control_hint {
namespace {
constexpr uint32_t kGame = 0x80625534u;     // 0 until the title screen is over
constexpr uint32_t kFlags = 0x810, kPaused = 1u << 7;
constexpr uint32_t kFigure = 0x8054A07Cu;   // the figure in the corner, 0 while Zack holds nothing
constexpr uint32_t kGrip = 0x8054A084u;     // one byte
constexpr uint32_t kPicture = 0x8054BDD0u;  // the large hand, 0 while it is not shown
} // namespace

State Read() {
    if (!::GuestRegion::IsOtherGame(::GuestRegion::Current())) return {};
    const uint32_t game = Memory::Read32(kGame);
    if (game == 0 || (Memory::Read32(game + kFlags) & kPaused) != 0 || Memory::Read32(kFigure) == 0) return {};
    const int grip = static_cast<int>(Memory::Read32(kGrip) >> 24);
    if (grip >= kGripCount) return {};
    return {grip, Memory::Read32(kPicture) != 0};
}

} // namespace control_hint
