#pragma once

// Jumps to any room of MadWorld through the game's own room change, for testing.

#include <cstdint>
#include <string>
#include <vector>

struct CpuContext;

namespace DebugRooms {

struct Room {
    uint32_t id;
    std::string name; // from the game's own table
};

std::vector<Room> List();
uint32_t Current(); // 0 before the game has started
void Request(uint32_t id);
// Called by the main loop between two steps, where the game itself may change rooms.
void Service(CpuContext* cpu);

} // namespace DebugRooms
