#include "debug_rooms.h"

#include "guest_abi/guest_region.h"
#include "guest_interrupt_context.h"
#include "memory.h"
#include "ppc_runtime.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <iterator>

namespace DebugRooms {
namespace {

constexpr uint32_t kGame = 0x80697E54u;
constexpr uint32_t kGameState = kGame + 0xBCu; // 0 loads a room, 1 runs it, 2 leaves it
constexpr uint32_t kGameRoom = kGame + 0xC0u;
constexpr uint32_t kChangeRoom = 0x80200A10u; // (game, room, argument), used by the world map as well
constexpr uint32_t kRoomTable = 0x805A3A98u;  // id, id, constructor, flags, name
constexpr uint32_t kRoomEntry = 20, kMaxRooms = 64;

std::atomic<uint32_t> g_request{0};

// Zack & Wiki (RTZP08). An id is area << 8 | number, as in the file names Stage/STG_aa_nn on the disc.
namespace Zack {
constexpr uint32_t kGamePointer = 0x80625534u;     // 0 until the title screen is over
constexpr uint32_t kStepFunction = 0x0C;           // the current step is a member function pointer at +4
constexpr uint32_t kFlags = 0x810;
constexpr uint32_t kArea = 0x23C0, kNumber = 0x23C4; // where the next load goes
constexpr uint32_t kSubStep = 0x23EC;
constexpr uint32_t kPlayStep = 0x801BB578u;        // runs a stage
constexpr uint32_t kLoadStep = 0x804BCB14u;        // member function pointer to 0x801BD58C, loads a stage
constexpr uint32_t kSound = 0x805D4C00u;
constexpr uint32_t kSoundStep = 0x723;             // 0 when no sound group is being loaded
constexpr uint32_t kLoader = 0x80625DE0u;          // not 0 while files are waiting to be loaded
constexpr uint32_t kScene = 3;                     // a cutscene or a dialogue runs, finishing now would leave it hanging
constexpr uint32_t kDone = 1u << 0x18;            // the chest of the stage is open, the game sets it at 0x802037D4
constexpr uint32_t kNoTreasure = 1u << (0x32 - 32); // in the second word
constexpr uint32_t kDoneStep = 0x801BCE50u;        // "stage cleared", the treasure, then the result
constexpr uint32_t kDoneScene = 0x80549F10u;       // that scene: a member function pointer at +0x60 ...
constexpr uint32_t kDoneSceneCue = 0xAC;           // ... whose first two parts wait for this byte from Zack's animation
constexpr uint32_t kDoneSceneParts[] = {0x8017CE74u, 0x8017CF44u};
constexpr uint32_t kPaused = 1u << 7;              // the pause menu runs instead of the step
// Not 09_02 and 99_99: the disc has only parts of them, the game crashes while loading.
constexpr uint32_t kStages[] = {
    0x0100, 0x0101, 0x0102, 0x0103, 0x0104, 0x0105, 0x0200, 0x0201, 0x0202, 0x0204,
    0x0205, 0x0300, 0x0301, 0x0302, 0x0305, 0x0400, 0x0401, 0x0402, 0x0403, 0x0405,
    0x0500, 0x0600, 0x0601, 0x0602, 0x0603, 0x0605, 0x0700, 0x0701, 0x0702, 0x0703,
    0x0800, 0x0801, 0x0900, 0x0903};

uint32_t Game() { return Memory::Read32(kGamePointer); }
// Without one the last scene shows a model that is not there. 07_02 and 07_03 are films, 09 is the hideout.
bool HasTreasure(uint32_t stage) { return stage != 0x0702 && stage != 0x0703 && stage >> 8 != 9; }

void Call(uint32_t function, uint32_t r3, uint32_t r4 = 0) {
    GuestInterruptCallbackContext context;
    CpuContext* cpu = context.get();
    cpu->gpr[3] = r3;
    cpu->gpr[4] = r4;
    InvokeIndirectCpu(function, cpu);
}
} // namespace Zack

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
    if (::GuestRegion::Current() == ::GuestRegion::Id::Rtzp08) {
        for (const uint32_t id : Zack::kStages) {
            char name[16];
            std::snprintf(name, sizeof(name), "STG_%02u_%02u", id >> 8, id & 0xFFu);
            rooms.push_back({id, name});
        }
        return rooms;
    }
    for (uint32_t i = 0; i < kMaxRooms; ++i) {
        const uint32_t entry = kRoomTable + i * kRoomEntry;
        const uint32_t id = Memory::Read32(entry), name = Memory::Read32(entry + 16);
        if (id == 0 || id >= 0xFFF || name < 0x80500000u || name >= 0x80600000u) break;
        rooms.push_back({id, Text(name)});
    }
    return rooms;
}

uint32_t Current() {
    if (::GuestRegion::Current() == ::GuestRegion::Id::Rtzp08) {
        const uint32_t game = Zack::Game();
        return game == 0 ? 0 : Memory::Read32(game + Zack::kArea) << 8 | (Memory::Read32(game + Zack::kNumber) & 0xFFu);
    }
    return Memory::Read32(kGameRoom);
}

bool Ready() {
    if (::GuestRegion::Current() != ::GuestRegion::Id::Rtzp08) return true;
    const uint32_t game = Zack::Game();
    return game != 0 && Memory::Read32(game + Zack::kStepFunction) == Zack::kPlayStep &&
           (Memory::Read32(game + Zack::kFlags) & Zack::kPaused) == 0;
}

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

// Nobody opens the chest, so nobody gives the cues that Zack's animation gives.
static void FinishZack() {
    const uint32_t game = Zack::Game();
    if (game == 0) return;
    static bool waiting = false;
    // Finishing waits for the end of a scene, but never for another stage: that one would end by itself on arrival.
    static uint32_t asked = 0;
    if (g_request.load() != kFinish) {
        asked = 0;
    } else if (asked == 0 && Zack::HasTreasure(Current())) {
        asked = Current();
    } else if (asked != Current()) {
        g_request.store(0);
        asked = 0;
        RT_LOGF(RT_TAG_OS, "debug: stage %04X not finished, nothing to finish here\n", Current());
    }
    if (g_request.load() == kFinish && Ready() && (Memory::Read32(game + Zack::kFlags) & Zack::kScene) == 0 &&
        Zack::HasTreasure(Current())) {
        g_request.store(0);
        waiting = true;
        RT_LOGF(RT_TAG_OS, "debug: stage %04X finished without playing it\n", Current());
        // The last fight ends without a chest: straight to the result.
        if (Current() == 0x0801) Memory::Write32(game + Zack::kFlags + 4, Memory::Read32(game + Zack::kFlags + 4) | Zack::kNoTreasure);
        Memory::Write32(game + Zack::kFlags, Memory::Read32(game + Zack::kFlags) | Zack::kDone);
    }
    if (!waiting || Memory::Read32(game + Zack::kStepFunction) != Zack::kDoneStep) return;
    const uint32_t part = Memory::Read32(Zack::kDoneScene + 0x64);
    if (part == Zack::kDoneSceneParts[0] || part == Zack::kDoneSceneParts[1]) {
        Memory::Write8(Zack::kDoneScene + Zack::kDoneSceneCue, 1);
    } else {
        waiting = false;
    }
}

// The start of the game is a task with steps. Step 0 loads and then shows the picture with the wrist strap (0x8024038C),
// which also loads the package with the sounds of the title meanwhile. So ask for that package here, while the game waits
// for its loader anyway (part 3), and set the picture to "over", as after a press of A: the game leaves it on its own way.
static void SkipStrap() {
    constexpr uint32_t kTask = 0x80628A38u, kHandler = 0x8023FE84u, kPart = 0x8061FF80u, kOver = 0x63;
    constexpr uint32_t kLoadPackage = 0x8024E5BCu, kTitlePackage = 1;
    static bool done = false;
    if (done || Memory::Read32(kTask + 0xC) != kHandler) return;
    const uint32_t step = Memory::Read32(kTask + 4); // step << 16 | part of it
    if (step < 3) return;
    done = true;
    if (step != 3 || Memory::Read16(kPart) != 0 || !RuntimeConfigFile::SkipStrapScreen()) return;
    Zack::Call(kLoadPackage, kTitlePackage);
    Memory::Write16(kPart, kOver);
    RT_LOG(RT_TAG_OS) << "start: picture with the wrist strap skipped\n";
}

// Between two frames. What the pause menu does for "back to the base" (0x801BCB64, case 2), with another stage.
void ServiceZack() {
    SkipStrap();
    FinishZack();
    // A stage still loads sounds for a while after it began to run. Taken down then, they never give their memory back:
    // the next stage finds none, loads its sounds to address 0 over the system's data, and hangs or crashes.
    constexpr int kSettled = 120; // frames without any loading
    static int settled = 0;
    const bool loading = Memory::Read32(Zack::kLoader) != 0 || Memory::Read8(Zack::kSound + Zack::kSoundStep) != 0;
    settled = Ready() && !loading ? std::min(settled + 1, kSettled) : 0;
    if (g_request.load() == 0 || g_request.load() == kFinish || settled < kSettled) return;
    settled = 0;
    const uint32_t id = g_request.exchange(0);
    const bool known = std::find(std::begin(Zack::kStages), std::end(Zack::kStages), id) != std::end(Zack::kStages);
    RT_LOGF(RT_TAG_OS, "debug: stage %04X -> %04X%s\n", Current(), id, known ? "" : " ignored, no such stage");
    if (!known) return;
    const uint32_t game = Zack::Game();
    Zack::Call(0x8022B268u, Zack::kSound, 1); // stop the sound groups
    Zack::Call(0x801C07F4u, game);     // take the stage down
    Memory::Write32(game + Zack::kArea, id >> 8);
    Memory::Write32(game + Zack::kNumber, id & 0xFFu);
    Zack::Call(0x801C106Cu, game);     // keep the player's progress over the load
    Zack::Call(0x801BAE64u, game + 0x10u, game + 0x23F4u);
    Memory::Write8(game + Zack::kSubStep, 0);
    Zack::Call(0x801BA338u, game, Zack::kLoadStep);
}

} // namespace DebugRooms
