#include "hle_stubs.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"

#include <cstdint>

namespace {
constexpr uint32_t kSys = 0x80697E10u;
constexpr uint32_t kDvd = 0x806987D4u;
constexpr uint32_t kScene = 0x8069BC68u;
constexpr uint32_t kMessages = 0x80653EC4u;
constexpr uint32_t kIdResources = 0x806A0B20u;
constexpr uint32_t kTextures = 0x8069E2C4u; // 0x101 pointers to texture resources
constexpr uint32_t kTextureSlots = 0x101u;
constexpr uint32_t kFonts = 0x806A4170u;

constexpr uint32_t kSceneFontTexture = kFonts + 0x28u;
constexpr uint32_t kSceneFontGlyphs = kFonts + 0x2Cu;

void Call(CpuContext* cpu, uint32_t function, uint32_t r3, uint32_t r4 = 0)
{
    cpu->gpr[3] = r3;
    cpu->gpr[4] = r4;
    InvokeIndirectCpu(function, cpu);
}

uint32_t FindTexture(uint32_t palette)
{
    for (uint32_t i = 0; i < kTextureSlots; ++i) {
        const uint32_t texture = Memory::Read32(kTextures + i * 4u);
        if (texture != 0 && Memory::Read32(texture + 0x10u) == palette) {
            return texture;
        }
    }
    return 0;
}
} // namespace

// MadWorld 0x802353C8: takes down the "now loading" screen. Its font shares one slot of the font
// table with the subtitles of a cutscene. The original releases whatever the slot holds, which is
// the subtitle font when the cutscene finished loading before the screen went away. Files load at
// once here, so that is the normal case. This version releases the screen's own font.
extern "C" void NowLoadingEnd_MadWorld(CpuContext* cpu)
{
    const uint32_t self = cpu->gpr[3];
    const uint32_t font = Memory::Read32(self + 0x38u);
    const bool ownsSlot = font == 0 || Memory::Read32(kSceneFontGlyphs) == font + 8u;
    // Looked up before the font file is freed below.
    const uint32_t ownTexture = ownsSlot ? 0 : FindTexture(font + Memory::Read32(font + 4u));

    Call(cpu, 0x80222820u, self);
    Call(cpu, 0x8024C808u, kIdResources + 0x40u);
    Call(cpu, 0x800B954Cu, Memory::Read32(self + 0x10u));
    Call(cpu, 0x80208F78u, kDvd, Memory::Read32(self + 0x14u));
    Call(cpu, 0x80208F78u, kDvd, Memory::Read32(self + 0x2Cu));
    Call(cpu, 0x80208F78u, kDvd, Memory::Read32(self + 0x30u));
    Call(cpu, 0x800B954Cu, Memory::Read32(self + 0x34u));
    Call(cpu, 0x800B954Cu, Memory::Read32(self + 0x38u));
    Call(cpu, 0x80182F04u, kMessages, 0x40000000u | (Memory::Read32(kScene + 0x34u) & 0xFu));

    if (ownsSlot) {
        Call(cpu, 0x8026FC1Cu, kFonts);
    } else {
        RT_LOGF(RT_TAG_OS, "loading screen ended after the cutscene font was set (0x%08X); releasing its own 0x%08X\n",
                Memory::Read32(kSceneFontTexture), ownTexture);
        if (ownTexture != 0) {
            Call(cpu, 0x8021F854u, kTextures, ownTexture);
        }
    }
    Call(cpu, 0x800B8240u, kSys, 0xCu);
}
PPC_NATIVE_OVERRIDE_VOID(F02353C8, NowLoadingEnd_MadWorld, (CpuContext* ctx), (ctx));
