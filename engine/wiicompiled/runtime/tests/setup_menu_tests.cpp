// Drives the setup menu without a window: arrow keys must reach the page and come back.
#include "setup_menu.h"

#include <array>
#include <cstdio>
#include <aurora/imgui.h>
#include <imgui.h>

extern "C" ImTextureID aurora_imgui_add_texture(uint32_t, uint32_t, const void*) { return 1; }

namespace {
bool g_first = false, g_second = false;
float g_level = 0.5f;
constexpr std::array<setup_menu::Page, 3> kPages{{
    {"ONE", [] { ImGui::Checkbox("first", &g_first); ImGui::Checkbox("second", &g_second); ImGui::SliderFloat("level", &g_level, 0, 1); }},
    {"TWO", [] { ImGui::SliderFloat("level", &g_level, 0, 1); ImGui::Checkbox("second", &g_second); }},
    {"THREE", [] { for (int i = 0; i < 60; ++i) ImGui::MenuItem("entry"); }},
}};
int g_page = 0;

void Frame(bool opened = false) {
    ImGui::NewFrame();
    {
    const setup_menu::Theme theme;
    setup_menu::Draw(kPages, g_page, opened, false, {});
    }
    ImGui::Render();
}
void Press(ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    for (int i = 0; i < 4; ++i) Frame();
    ImGui::GetIO().AddKeyEvent(key, false);
    for (int i = 0; i < 4; ++i) Frame();
}
int g_failed = 0;
void Check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    g_failed += !ok;
}
void Open(int page) {
    g_page = page;
    g_first = g_second = false;
    g_level = 0.5f;
    for (int i = 0; i < 3; ++i) { ImGui::NewFrame(); ImGui::Render(); }
    Frame(true);
    for (int i = 0; i < 4; ++i) Frame();
}
} // namespace

int main() {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {854, 480};
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    setup_menu::LoadFonts();
    io.Fonts->Build();

    for (const auto [right, down, left, use] : {std::array{ImGuiKey_RightArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_Space},
                                                std::array{ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadFaceDown}}) {
        Open(0);
        Press(right);
        Press(use);
        Check(g_page == 0 && g_first, "right enters the page at its first entry");
        Press(down);
        Press(use);
        Check(g_page == 0 && g_second, "down reaches the second entry");
        Press(left);
        Press(down);
        Check(g_page == 1, "left returns to the list, down selects the next page");
        Press(right);
        Press(down);
        Press(use);
        Check(g_page == 1 && !g_second, "the slider page works the same way");
        Check(g_level == 0.5f, "moving through does not change the slider");
    }
    return g_failed != 0;
}
