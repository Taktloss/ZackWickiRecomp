#include "guest_abi/guest_region.h"

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>

namespace GuestRegion {

void FatalUnknownAddress(uint32_t pal) noexcept {
    std::fprintf(stderr, "Guest region: PAL address 0x%08X has no %s address in guest_versions.inc\n",
                 pal, CurrentFacts().gameId);
    std::fflush(stderr);
    std::abort();
}

void ReportUnmapped(uint32_t pal, const char* what) noexcept {
    // Runs during static initialisation too, so nothing here may rely on another global object.
    static std::mutex mutex;
    static std::set<uint32_t> seen;
    const std::lock_guard lock(mutex);
    if (seen.insert(pal).second) {
        std::fprintf(stderr, "[region] %s has no known counterpart for %s 0x%08X\n", CurrentFacts().gameId, what, pal);
    }
}

} // namespace GuestRegion
