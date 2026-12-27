#pragma once

#include <imgui.h>

#include <string>
#include <vector>

// Zack & Wiki shows how to hold the Wii Remote while something is in Zack's hands: a figure in the corner, and a large
// picture the first time or with MINUS. This paints the same places with the player's own mouse, keys or gamepad.
// Everything is drawn here, nothing comes from the disc. Like the game it says how to hold, not what solves the puzzle.
namespace control_hint {

constexpr int kGripCount = 26; // the ways to hold the remote the game knows

struct State {
    int grip = -1;    // -1: nothing in the hands
    bool big = false; // the large picture is open and waits for A
};

struct Key {
    std::string label; // empty: nothing is bound
    int mouse = 0;     // 1 left, 2 middle, 3 right button of the mouse
};
// The controls of the device used last.
struct Controls {
    bool pad = false;
    bool swingWithA = true; // otherwise with "tilt"
    Key a, one, two, minus, turn, tilt, shake, upright, sideways, thrust, cross;
};

enum class Motion { Point, Press, Turn, Swing, Shake, Thrust, Upright, Sideways, Crank, Cross, Ear };
struct Row {
    Motion motion;
    Key held;                        // what is held or pressed meanwhile
    std::vector<std::string> chips;  // what to do, in order
    const char* text;                // what that is good for
};
// What can be done with this grip. Controls without a key are left out.
std::vector<Row> Rows(int grip, const Controls& controls);

// What the game shows now (src/hle/remote_grip.cpp).
State Read();

// Paints over the picture of the game, which lies at min..max.
void Draw(ImDrawList* list, ImVec2 min, ImVec2 max, const State& state, const Controls& controls, double seconds);

} // namespace control_hint
