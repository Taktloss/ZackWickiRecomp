#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"

#include <cstdint>

// MadWorld 0x8008F7D8: finds an effect's texture set by its number (r3 = effect manager, r4 = number).
// The title scene and the loading of the system files start together. The effect data arrives first,
// the table only once everything is loaded. An effect started in between made the original read
// from address 0 + number. Here it gets "not found", which 0x8008F1AC answers by not creating it.
extern "C" void FindEffectTextures_MadWorld(CpuContext* cpu)
{
    const uint32_t self = cpu->gpr[3];
    const uint32_t number = cpu->gpr[4];
    if (number > 0xFFu) {
        Memory::Write32(self + 0x1Cu, 0);
        cpu->gpr[3] = self + 0x14u;
        return;
    }
    const uint32_t table = Memory::Read32(self + 0x54u);
    if (table == 0) {
        RT_LOGF(RT_TAG_OS, "effect 0x%02X started before the effect table was loaded; not created\n", number);
        cpu->gpr[3] = 0;
        return;
    }
    const uint32_t index = Memory::Read8(table + number);
    if (index == 0xFFu) {
        cpu->gpr[3] = 0;
        return;
    }
    Memory::Write32(self + 0x1Cu, index);
    cpu->gpr[3] = self + 0x14u;
}
PPC_NATIVE_OVERRIDE_VOID(F008F7D8, FindEffectTextures_MadWorld, (CpuContext* ctx), (ctx));
