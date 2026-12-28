#include "mod_folders.h"

#include "runtime_config.h"

#include <dolphin/gx.h>
#include <aurora/texture.hpp>

#include <algorithm>
#include <chrono>
#include <compare>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <system_error>

namespace fs = std::filesystem;

namespace ModFolders {
namespace ModFoldersDetail {

std::vector<Mod> g_mods;
std::vector<aurora::texture::ReplacementGroup> g_textures;
std::once_flag g_scanned;
bool g_texturesReady = false;

void Scan() {
    std::error_code ec;
    const std::vector<std::string> off = RuntimeConfigFile::DisabledMods();
    for (const auto& entry : fs::directory_iterator(Root(), ec)) {
        if (!entry.is_directory(ec)) continue;
        Mod mod;
        mod.path = entry.path();
        mod.name = RuntimeConfigFile::PathToUtf8(mod.path.filename());
        mod.textures = fs::is_directory(mod.path / "textures", ec);
        mod.files = fs::is_directory(mod.path / "files", ec) || fs::is_directory(mod.path / "riivolution", ec);
        if (mod.name.starts_with('.') || (!mod.textures && !mod.files)) continue;
        mod.enabled = std::find(off.begin(), off.end(), mod.name) == off.end();
        g_mods.push_back(std::move(mod));
    }
    std::sort(g_mods.begin(), g_mods.end(), [](const Mod& a, const Mod& b) {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
        const auto order = std::lexicographical_compare_three_way(a.name.begin(), a.name.end(), b.name.begin(), b.name.end(),
                                                                  [&](char x, char y) { return lower(x) <=> lower(y); });
        return order != 0 ? order < 0 : a.name < b.name;
    });
    g_textures.resize(g_mods.size());
}

std::vector<Mod>& Mods() {
    std::call_once(g_scanned, Scan);
    return g_mods;
}

void LoadTextures(size_t index) {
    const Mod& mod = g_mods[index];
    if (!mod.textures) return;
    const auto start = std::chrono::steady_clock::now();
    // Above the plain texture_replacements folder, a later mod above an earlier one
    g_textures[index] = aurora::texture::load_replacement_directory(mod.path / "textures", {.priority = static_cast<int32_t>(index) + 1});
    std::fprintf(stderr, "[mods] %s: %zu textures in %.0f ms\n", mod.name.c_str(), g_textures[index].registrations.size(),
                 std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
}

} // namespace ModFoldersDetail

using namespace ModFoldersDetail;

fs::path Root() {
#ifdef _WIN32
    // getenv delivers the old code page there, a folder with an umlaut would not be valid UTF-8
    if (const wchar_t* folder = _wgetenv(L"WIICOMPILED_MODS")) return folder;
#else
    if (const char* folder = std::getenv("WIICOMPILED_MODS")) return RuntimeConfigFile::PathFromUtf8(folder);
#endif
    return RuntimeConfigFile::ResolveConfigPath().parent_path() / "mods";
}

const std::vector<Mod>& List() { return Mods(); }

void ApplyTextures() {
    if (g_texturesReady) return;
    g_texturesReady = true;
    for (size_t i = 0; i < Mods().size(); ++i) {
        if (g_mods[i].enabled) LoadTextures(i);
    }
}

void SetEnabled(size_t index, bool enabled) {
    if (index >= Mods().size() || g_mods[index].enabled == enabled) return;
    g_mods[index].enabled = enabled;
    if (g_texturesReady) {
        if (enabled) {
            LoadTextures(index);
        } else {
            aurora::texture::unregister_replacements(g_textures[index]);
            g_textures[index] = {};
        }
    }
    std::vector<std::string> off;
    for (const Mod& mod : g_mods) {
        if (!mod.enabled) off.push_back(mod.name);
    }
    // Keep what was said about mods that are not there right now
    for (const std::string& name : RuntimeConfigFile::DisabledMods()) {
        if (std::none_of(g_mods.begin(), g_mods.end(), [&](const Mod& mod) { return mod.name == name; })) off.push_back(name);
    }
    RuntimeConfigFile::SetDisabledMods(off);
}

std::vector<fs::path> FileRoots() {
    std::vector<fs::path> roots;
    std::error_code ec;
    for (auto mod = Mods().rbegin(); mod != Mods().rend(); ++mod) {
        mod->filesInUse = mod->enabled && mod->files;
        if (mod->filesInUse) roots.push_back(fs::is_directory(mod->path / "riivolution", ec) ? mod->path : mod->path / "files");
    }
    return roots;
}

} // namespace ModFolders
