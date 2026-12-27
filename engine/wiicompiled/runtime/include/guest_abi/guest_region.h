#pragma once

// Guest addresses are named by their PAL (RMCP01) address. Which address that identity has
// depends on the region the game was translated from, which runtime/game supplies at link
// time, so one compiled runtime serves every region.
//
//   MKW_GADDR(801A9E84)       address of that identity in the running region
//   MKW_GADDR_CT(801A9E84)    same, as a constant expression; translated code only
//
// guest_versions.inc maps PAL ranges to the other regions. A PAL address outside every range
// of a Mario Kart Wii region does not compile. For another game it yields UnmappedMarker and is logged.

#include <cstddef>
#include <cstdint>

namespace GuestRegion {

enum class Id : uint8_t {
    Pal = 0,
    NtscU = 1,
    NtscJ = 2,
    // MadWorld PAL (RZZP8P). A different game: only the SDK parts have a counterpart.
    Rzzp8p = 3,
    // Zack & Wiki PAL (RTZP08). Another game as well.
    Rtzp08 = 4,
};
inline constexpr size_t kCount = 5;

// A game other than Mario Kart Wii: only part of the runtime's addresses has a counterpart.
constexpr bool IsOtherGame(Id region) { return region == Id::Rzzp8p || region == Id::Rtzp08; }

// What a PAL address without a counterpart in another game becomes: unique per address (so constant
// expressions stay distinct) and never a mapped guest address.
// 0x70xxxxxx, because 0x00xxxxxx is the physical view of MEM1 and would alias game code.
constexpr uint32_t UnmappedMarker(uint32_t pal) { return 0x70000000u | (pal & 0x00FFFFFFu); }
constexpr bool IsUnmapped(uint32_t address) { return (address >> 24) == 0x70u; }

// Natives for functions only one game has: 0xF0xxxxxx means MadWorld's 0x80xxxxxx, 0xE0xxxxxx Zack & Wiki's.
// Every other region leaves them out. The translator applies the same rule (GuestAddressTable.cs).
constexpr bool IsGameOnly(uint32_t pal) { return pal >= 0xE0000000u; }
constexpr Id GameOnlyRegion(uint32_t pal) { return pal >= 0xF0000000u ? Id::Rzzp8p : Id::Rtzp08; }
constexpr uint32_t GameOnlyAddress(uint32_t pal) { return (pal & 0x0FFFFFFFu) | 0x80000000u; }

struct Row {
    uint32_t address[kCount];

    constexpr uint32_t In(Id region) const { return address[static_cast<size_t>(region)]; }
};

struct Range {
    Id region;
    uint32_t first;
    uint32_t last;
    int32_t delta;
};

inline constexpr Range kRanges[] = {
#define MKW_REGION_RANGE(region, first, last, delta) {Id::region, 0x##first##u, 0x##last##u, delta},
#include "guest_abi/guest_versions.inc"
#undef MKW_REGION_RANGE
};
inline constexpr size_t kRangeCount = sizeof(kRanges) / sizeof(kRanges[0]);

constexpr bool Precedes(Id region, uint32_t address, const Range& range) {
    return region < range.region || (region == range.region && address < range.first);
}

constexpr bool RangesAreOrdered() {
    for (size_t i = 0; i < kRangeCount; ++i) {
        const Range& range = kRanges[i];
        if (range.region == Id::Pal || range.first > range.last) {
            return false;
        }
        if (i != 0 && !Precedes(kRanges[i - 1].region, kRanges[i - 1].last, range)) {
            return false;
        }
    }
    return true;
}
static_assert(RangesAreOrdered(), "guest_versions.inc ranges must be sorted by region and PAL address without overlaps");

struct Mapping {
    bool found;
    uint32_t address;
};

constexpr Mapping Map(uint32_t pal, Id region) {
    if (IsGameOnly(pal)) {
        return {region == GameOnlyRegion(pal), GameOnlyAddress(pal)};
    }
    if (region == Id::Pal) {
        return {true, pal};
    }
    size_t lo = 0;
    size_t hi = kRangeCount;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (Precedes(region, pal, kRanges[mid])) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    if (lo == 0) {
        return {false, 0};
    }
    const Range& range = kRanges[lo - 1];
    if (range.region != region || pal > range.last) {
        return {false, 0};
    }
    return {true, static_cast<uint32_t>(static_cast<int64_t>(pal) + range.delta)};
}

constexpr Row RowOf(uint32_t pal) {
    const Mapping ntscU = Map(pal, Id::NtscU);
    const Mapping ntscJ = Map(pal, Id::NtscJ);
    const Mapping madWorld = Map(pal, Id::Rzzp8p);
    const Mapping zackWiki = Map(pal, Id::Rtzp08);
    return ntscU.found && ntscJ.found ? Row{{pal, ntscU.address, ntscJ.address,
                                             madWorld.found ? madWorld.address : UnmappedMarker(pal),
                                             zackWiki.found ? zackWiki.address : UnmappedMarker(pal)}}
                                      : throw "PAL address outside guest_abi/guest_versions.inc";
}

} // namespace GuestRegion

// Defined by runtime/game for the translated region.
extern "C" const uint8_t kMkwGuestRegion;

namespace GuestRegion {

inline Id Current() noexcept { return static_cast<Id>(kMkwGuestRegion); }

// Logs once per address that the runtime names something the running game has no known counterpart for.
void ReportUnmapped(uint32_t pal, const char* what) noexcept;

template <uint32_t Pal>
inline uint32_t Address() noexcept {
    constexpr Row row = RowOf(Pal);
    if constexpr (IsUnmapped(row.address[3]) || IsUnmapped(row.address[4])) {
        if (IsUnmapped(row.In(Current()))) {
            ReportUnmapped(Pal, "address");
        }
        return row.In(Current());
    } else if constexpr (row.address[1] == Pal && row.address[2] == Pal && row.address[3] == Pal &&
                         row.address[4] == Pal) {
        return Pal;
    } else {
        return row.In(Current());
    }
}

// Folds to false at compile time for a constant target that no region uses for Pal.
template <uint32_t Pal>
inline bool Is(uint32_t target) noexcept {
    constexpr Row row = RowOf(Pal);
    return (target == row.address[0] || target == row.address[1] || target == row.address[2] ||
            target == row.address[3] || target == row.address[4]) &&
           target == row.In(Current());
}

[[noreturn]] void FatalUnknownAddress(uint32_t pal) noexcept;

// For hand-written registrations, which name the PAL address. UnmappedMarker: do not register.
inline uint32_t Translate(uint32_t pal) noexcept {
    const Mapping mapping = Map(pal, Current());
    if (!mapping.found) {
        if (IsOtherGame(Current()) || IsGameOnly(pal)) {
            return UnmappedMarker(pal);
        }
        FatalUnknownAddress(pal);
    }
    return mapping.address;
}

// Where MadWorld's heap places enemyRSO.rso and its BSS. The module is translated for exactly these
// addresses (projects/rzzp8p/recomp.yml: load_address, bss_address).
inline constexpr uint32_t kMadWorldModule = 0x81549860u;
inline constexpr uint32_t kMadWorldModuleBss = 0x817E4860u;
inline constexpr uint32_t kMadWorldModulePtr = 0x8060BC6Cu; // the BSS pointer follows at +4

struct Facts {
    const char* gameId;
    char letter;
    uint32_t gameCode;
    uint32_t viTvFormat;
    uint32_t mem1ArenaLo;
    // setting.txt defaults for a new NAND
    const char* area;
    const char* model;
    const char* productCode;
    const char* video;
    const char* gameRegion;
    // Disc header bytes 4..7: maker, disc number, version
    uint32_t discMaker;
    uint32_t entryPoint;
    uint32_t iosVersion;
    uint32_t iosDate;
    // The game's own __start runs its constructors; the runtime must not run them first.
    bool guestRunsConstructors;
};

inline constexpr Facts kFacts[kCount] = {
    {"RMCP01", 'P', 0x524D4350u, 1u, 0x80399180u, "EUR", "RVL-001(EUR)", "LEH", "PAL", "EU",
     0x30310100u, 0x800060A4u, 0x00240E18u, 0x00030110u, false},
    {"RMCE01", 'E', 0x524D4345u, 0u, 0x80394E00u, "USA", "RVL-001(USA)", "LU", "NTSC", "US",
     0x30310100u, 0x800060A4u, 0x00240E18u, 0x00030110u, false},
    {"RMCJ01", 'J', 0x524D434Au, 0u, 0x80398B00u, "JPN", "RVL-001(JPN)", "LJ", "NTSC", "JP",
     0x30310100u, 0x800060A4u, 0x00240E18u, 0x00030110u, false},
    {"RZZP8P", 'P', 0x525A5A50u, 1u, 0x8072B2C0u, "EUR", "RVL-001(EUR)", "LEH", "PAL", "EU",
     // IOS53 comes from the disc's TMD, revision 0x1011 is what its apploader demands (0x81200420).
     // The date is only printed; it is still IOS36's (unverified).
     0x38500000u, 0x800062F0u, 0x00351011u, 0x00030110u, true},
    {"RTZP08", 'P', 0x52545A50u, 1u, 0x806FE7E0u, "EUR", "RVL-001(EUR)", "LEH", "PAL", "EU",
     // Arena start: OSInit's own fallback (0x8028A40C). IOS21 comes from the TMD, revision 0x0202 is what the
     // apploader demands (0x81200420). The date is only printed; it is still IOS36's (unverified).
     0x30380000u, 0x8000403Cu, 0x00150202u, 0x00030110u, true},
};

inline const Facts& CurrentFacts() noexcept { return kFacts[static_cast<size_t>(Current())]; }

} // namespace GuestRegion

#define MKW_GADDR(pal) (::GuestRegion::Address<0x##pal##u>())

#if defined(MKW_TRANSLATED_GUEST_REGION)
#define MKW_GADDR_CT(pal) \
    (::GuestRegion::RowOf(0x##pal##u).In(static_cast<::GuestRegion::Id>(MKW_TRANSLATED_GUEST_REGION)))
#endif
