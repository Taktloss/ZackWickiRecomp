// Fuehrt die uebersetzten CPU-Tests nativ aus und schreibt dieselben Ergebnisse wie driver.c.
// Speicher: flacher Gastraum wie in der Laufzeit. Alles, was ein Test nicht brauchen darf, bricht ab.
#include "guest_abi/guest_abi.h"
#include "guest_abi/memory.h"
#include "memory.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <unordered_map>
#include <vector>

#define T(name) extern "C" void name(CpuContext*);
#include "table.inc"
#undef T

namespace MemoryInline {
PageEntry g_pageTable[kPageCount]{};
uintptr_t g_fullPageBias[kPageCount]{};
uintptr_t g_fullReadablePageBias[kPageCount]{};
uintptr_t g_fullWritablePageBias[kPageCount]{};
const SparseWritablePageTable* g_sparseWritablePageTables[kPageCount]{};
uint8_t g_deferredReadCoveredPages[kPageCount]{};
}
namespace RecompMod {
std::atomic<uint8_t> g_executableWriteGuardPages[kExecutableWriteGuardPageCount]{};
}

static uint8_t* Guest(uint32_t address) { return MKW_FLAT_GUEST_BASE + address; }
static uint32_t Read(uint32_t address) {
    uint32_t value;
    std::memcpy(&value, Guest(address), 4);
    return __builtin_bswap32(value);
}

static uint32_t Swap(uint32_t v) { return __builtin_bswap32(v); }
static uint16_t Swap(uint16_t v) { return __builtin_bswap16(v); }
static uint64_t Swap(uint64_t v) { return __builtin_bswap64(v); }
static uint8_t Swap(uint8_t v) { return v; }
[[noreturn]] static void Stop(const char* what, uint32_t address) {
    std::fprintf(stderr, "Testgestell: %s 0x%08X\n", what, address);
    std::abort();
}
static uint8_t* Ram(uint32_t address, uint32_t size) {
    if (address < 0x80000000u || address - 0x80000000u > 0x01800000u - size) Stop("Zugriff ausserhalb des RAM", address);
    return Guest(address);
}
template <typename V> static V Load(uint32_t address) {
    V value;
    std::memcpy(&value, Ram(address, sizeof(V)), sizeof(V));
    return Swap(value);
}
template <typename V> static void Store(uint32_t address, V value) {
    value = Swap(value);
    std::memcpy(Ram(address, sizeof(V)), &value, sizeof(V));
}
static CpuContext context;

// Ersatz fuer die Teile der Laufzeit, die nicht geprueft werden: einfacher Speicher, sonst Abbruch.
extern "C" const uint8_t kMkwGuestRegion = 0;
CpuContext& GetPersistentCpuContext() { return context; }
static std::unordered_map<uint32_t, TranslatedFunctionInfo> registry;
const TranslatedFunctionInfo* TranslatedFunctionRegistry::FindByAddressPtrSlow(uint32_t address) {
    const auto found = registry.find(address);
    return found != registry.end() ? &found->second : nullptr;
}
void RuntimeCrash::FatalMissingGuestTarget(uint32_t target, CpuContext*) noexcept { Stop("fehlendes Ziel", target); }
void ReportMissingIndirectJumpTarget(uint32_t target, CpuContext*) { Stop("fehlendes Sprungziel", target); }
uint32_t FilterScnRendererPathMaskOption(uint32_t mask) noexcept { return mask; }
void ShowRuntimeFatalPopup(std::string_view, std::string_view) { Stop("Laufzeitfehler", 0); }
uint8_t* Memory::GetPointer(uint32_t address, size_t size) { return Ram(address, static_cast<uint32_t>(size)); }
namespace MemoryInline {
bool ResolveDeferredReads(uint32_t, size_t) { return true; }
uint8_t Read8Slow(uint32_t a) { return Load<uint8_t>(a); }
uint16_t Read16Slow(uint32_t a) { return Load<uint16_t>(a); }
uint32_t Read32Slow(uint32_t a) { return Load<uint32_t>(a); }
uint64_t Read64Slow(uint32_t a) { return Load<uint64_t>(a); }
void Write8Slow(uint32_t a, uint8_t v) { Store(a, v); }
void Write16Slow(uint32_t a, uint16_t v) { Store(a, v); }
void Write32Slow(uint32_t a, uint32_t v) { Store(a, v); }
void Write64Slow(uint32_t a, uint64_t v) { Store(a, v); }
void WriteFloat32Slow(uint32_t a, double) { Stop("langsamer Gleitkommazugriff", a); }
void WriteFloat64Slow(uint32_t a, double) { Stop("langsamer Gleitkommazugriff", a); }
template <typename V> V ReadResolvedFallback(uint32_t a) { return Load<V>(a); }
template <typename V> void WriteResolvedFallback(uint32_t a, V v) { Store(a, v); }
template uint32_t ReadResolvedFallback<uint32_t>(uint32_t);
template void WriteResolvedFallback<uint32_t>(uint32_t, uint32_t);
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    const std::string folder = argv[1];
    const uint32_t dataAt = std::strtoul(argv[2], nullptr, 0), index = std::strtoul(argv[3], nullptr, 0);
    const uint32_t outAt = std::strtoul(argv[4], nullptr, 0);
    constexpr size_t ram = 0x01800000;
    if (mmap(Guest(0x80000000), ram, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED)
        return std::perror("mmap"), 1;
    for (uint32_t page = 0x80000000u / MemoryInline::kPageSize; page < (0x80000000u + ram) / MemoryInline::kPageSize; ++page)
        MemoryInline::g_pageTable[page] = {Guest(page * MemoryInline::kPageSize), MemoryInline::kPageSize};
    std::ifstream file(folder + "/data.bin", std::ios::binary);
    const std::vector<char> data(std::istreambuf_iterator<char>(file), {});
    std::memcpy(Guest(dataAt), data.data(), data.size());

    static void (*const tests[])(CpuContext*) = {
#define T(name) name,
#include "table.inc"
#undef T
    };
    uint32_t out = outAt;
    const uint32_t count = Read(index);
    if (count != std::size(tests)) return std::fprintf(stderr, "Tabelle passt nicht\n"), 1;
    for (uint32_t i = 0; i < count; ++i) {
        TranslatedFunctionInfo info{};
        info.address = Read(index + 4 + i * 24);
        info.entryPoint = reinterpret_cast<void*>(tests[i]);
        info.rawCpuInvoker = tests[i];
        registry.emplace(info.address, info);
    }
    for (uint32_t i = 0, entry = index + 4; i < count; ++i, entry += 24)
        for (uint32_t mode = 0; mode < Read(entry + 16); ++mode)
            for (uint32_t row = 0; row < Read(entry + 8); ++row, out += 64) {
                context = {};
                context.gpr[1] = 0x80700000;
                context.gpr[3] = Read(entry + 4) + row * Read(entry + 12);
                context.gpr[4] = out;
                context.fpscr = mode ? 4 : 0;
                context.hid2 = 0xA0000000;
                CpuContextScope scope(&context);
                tests[i](&context);
            }
    std::fwrite(Guest(outAt), 1, out - outAt, stdout);
}
