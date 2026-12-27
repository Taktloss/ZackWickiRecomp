#pragma once

// Jumps to any room of MadWorld or stage of Zack & Wiki through the game's own room change, for testing.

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
bool Ready(); // the game can change rooms now, false in menus
void Request(uint32_t id);
constexpr uint32_t kFinish = 0xFFFF; // as an id: ends the stage as if its chest had been opened, Zack & Wiki only
// Called by the main loop between two steps, where the game itself may change rooms.
void Service(CpuContext* cpu);
void ServiceZack();

} // namespace DebugRooms
