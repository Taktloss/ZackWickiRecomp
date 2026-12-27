#pragma once

// Mods are folders: mods/NAME/textures replaces textures (names as for Dolphin, DDS or PNG), mods/NAME/files replaces
// files of the disc at the same place, mods/NAME/riivolution/*.xml is a Riivolution pack.
// They lie next to Config.toml or where WIICOMPILED_MODS points. A folder counts as on until it is switched off.

#include <filesystem>
#include <string>
#include <vector>

namespace ModFolders {

struct Mod {
    std::string name;
    std::filesystem::path path;
    bool textures = false, files = false; // what it brings
    bool enabled = true;
    bool filesInUse = false; // the game has started with its files
};

std::filesystem::path Root();
const std::vector<Mod>& List(); // sorted by name, a later one wins
void ApplyTextures();           // once, when the renderer is ready
void SetEnabled(size_t index, bool enabled); // textures change at once, files with the next start of the game
std::vector<std::filesystem::path> FileRoots(); // of the enabled mods, highest priority first; for the start of the game

} // namespace ModFolders
