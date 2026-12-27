#include "debug_rooms.h"

#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_log.h"

#include <atomic>

namespace DebugRooms {
namespace {

constexpr uint32_t kGame = 0x80697E54u;
constexpr uint32_t kGameState = kGame + 0xBCu; // 0 loads a room, 1 runs it, 2 leaves it
constexpr uint32_t kGameRoom = kGame + 0xC0u;
constexpr uint32_t kChangeRoom = 0x80200A10u; // (game, room, argument), used by the world map as well
constexpr uint32_t kRoomTable = 0x805A3A98u;  // id, id, constructor, flags, name
constexpr uint32_t kRoomEntry = 20, kMaxRooms = 64;

std::atomic<uint32_t> g_request{0};

std::string Text(uint32_t address) {
    std::string text;
    while (text.size() < 40) {
        const char c = static_cast<char>(Memory::Read8(address + static_cast<uint32_t>(text.size())));
        if (c < 0x20 || c > 0x7E) break;
        text.push_back(c);
    }
    return text;
}

} // namespace

std::vector<Room> List() {
    std::vector<Room> rooms;
    for (uint32_t i = 0; i < kMaxRooms; ++i) {
        const uint32_t entry = kRoomTable + i * kRoomEntry;
        const uint32_t id = Memory::Read32(entry), name = Memory::Read32(entry + 16);
        if (id == 0 || id >= 0xFFF || name < 0x80500000u || name >= 0x80600000u) break;
        rooms.push_back({id, Text(name)});
    }
    return rooms;
}

uint32_t Current() { return Memory::Read32(kGameRoom); }

void Request(uint32_t id) { g_request.store(id); }

void Service(CpuContext* cpu) {
    if (g_request.load() == 0 || Memory::Read32(kGameState) != 1) return;
    const uint32_t id = g_request.exchange(0);
    bool known = false;
    for (const Room& room : List()) known |= room.id == id;
    RT_LOGF(RT_TAG_OS, "debug: room %X -> %X%s\n", Current(), id, known ? "" : " ignored, no such room");
    if (!known) return;
    CpuContext call = *cpu;
    call.gpr[3] = kGame;
    call.gpr[4] = id;
    call.gpr[5] = 0;
    InvokeIndirectCpu(kChangeRoom, &call);
}

} // namespace DebugRooms
