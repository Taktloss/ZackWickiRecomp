#include "debug_rooms.h"
#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"
#include "virtual_mouse.h"

#include <chrono>
#include <cstdint>
#include <thread>

extern "C" int32_t OS__DisableInterrupts_801a65ac();
extern "C" int32_t OSRestoreInterrupts_Guest_801a65d4(int32_t level);

// MadWorld 0x8026F2AC: holds the main loop until enough 60 Hz alarms have passed (two, so 30 steps per
// second, on PAL as well). The original spins on a counter that an alarm callback raises. Clang drops
// that loop, since it has no side effects, and nothing would deliver the alarm inside it either.
extern "C" void FrameWait_MadWorld(CpuContext* cpu)
{
    using namespace std::chrono_literals;
    constexpr uint32_t kAlarmsPassed = 0x806A4134u;
    constexpr uint32_t kAlarmsPerStep = 0x805CBDE0u;

    const auto start = std::chrono::steady_clock::now();
    const uint32_t wanted = Memory::Read32(kAlarmsPerStep);
    bool reported = false;
    while (Memory::Read32(kAlarmsPassed) < wanted) {
        // Interrupts are taken here on hardware; the guest version delivers what is due.
        OSRestoreInterrupts_Guest_801a65d4(OS__DisableInterrupts_801a65ac());
        Audio_HLE_PollDeferred();
        if (Memory::Read32(kAlarmsPassed) >= wanted) {
            break;
        }
        if (!reported && std::chrono::steady_clock::now() - start > 1s) {
            reported = true;
            RT_LOGF(RT_TAG_OS, "frame wait: the 60 Hz alarm has not come for a second\n");
        }
        std::this_thread::sleep_for(500us);
    }
    Memory::Write32(kAlarmsPassed, 0);
    DebugRooms::Service(cpu);
    cpu->gpr[3] = 0x806A0000u;
    cpu->gpr[4] = wanted;
}
PPC_NATIVE_OVERRIDE_VOID(F026F2AC, FrameWait_MadWorld, (CpuContext* ctx), (ctx));

// Zack & Wiki 0x802819EC: "have no more than r3 of my 60 Hz alarms passed?" (unsigned counter <= r3). The end of
// frame at 0x8027AB8C calls it in a loop without any system call, so nothing would deliver the alarm that
// raises the counter. Interrupts are taken here instead.
extern "C" uint32_t FrameStillWaiting_ZackWiki(uint32_t wanted)
{
    using namespace std::chrono_literals;
    constexpr uint32_t kAlarmsPassed = 0x80636724u;
    static std::chrono::steady_clock::time_point s_waitingSince{};
    static bool s_reported = false;

    if (Memory::Read32(kAlarmsPassed) > wanted) {
        s_waitingSince = {};
        s_reported = false;
        DebugRooms::ServiceZack();
        return 0;
    }
    OSRestoreInterrupts_Guest_801a65d4(OS__DisableInterrupts_801a65ac());
    Audio_HLE_PollDeferred();
    if (Memory::Read32(kAlarmsPassed) <= wanted) {
        const auto now = std::chrono::steady_clock::now();
        if (s_waitingSince == std::chrono::steady_clock::time_point{}) {
            s_waitingSince = now;
        } else if (!s_reported && now - s_waitingSince > 1s) {
            s_reported = true;
            RT_LOG(RT_TAG_OS) << "end of frame: the 60 Hz alarm has not come for a second\n";
        }
        Wiimote::Mouse::PumpWhileWaiting();
        std::this_thread::sleep_for(500us);
    }
    return 1;
}
PPC_NATIVE_OVERRIDE(E02819EC, FrameStillWaiting_ZackWiki, uint32_t, (uint32_t wanted), (wanted));

// Zack & Wiki 0x8024E120 prints a line for the developers, empty in the shop version. 0x8026B7EC calls it over and over
// while a sound group is not loaded yet, again without any system call: interrupts are taken here, or the load never ends.
extern "C" void DeveloperLine_ZackWiki(uint32_t text)
{
    constexpr uint32_t kSoundGroupNotLoaded = 0x803BAF24u;
    if (text != kSoundGroupNotLoaded) return;
    OSRestoreInterrupts_Guest_801a65d4(OS__DisableInterrupts_801a65ac());
    Audio_HLE_PollDeferred();
    Wiimote::Mouse::PumpWhileWaiting();
    std::this_thread::sleep_for(std::chrono::microseconds(500));
}
PPC_NATIVE_OVERRIDE_VOID(E024E120, DeveloperLine_ZackWiki, (uint32_t text), (text));
