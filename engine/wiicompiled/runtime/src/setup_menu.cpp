#include "setup_menu.h"

#include "disc_logo.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <aurora/imgui.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "setup_menu_fonts.inc"

namespace setup_menu {
namespace {
// Parchment, gold and mahogany, taken from the title logo.
constexpr ImU32 kText = IM_COL32(247, 236, 210, 255);
constexpr ImU32 kFaded = IM_COL32(178, 156, 122, 255);
constexpr ImU32 kRed = IM_COL32(160, 22, 10, 255);
constexpr ImU32 kGold = IM_COL32(250, 188, 28, 255);
constexpr ImU32 kFrame = IM_COL32(128, 84, 32, 255);
constexpr float kTextSize = 16.0f;

ImFont* g_text = nullptr;
ImFont* g_heading = nullptr;
ImGuiStyle g_savedStyle;

struct Logo {
    ImTextureID texture{};
    float aspect = 1.0f;
};

const Logo& DiscTitleLogo() {
    static const Logo logo = [] {
        Logo result;
        const auto root = RuntimeConfigFile::ResolvedDvdRoot();
        std::ifstream file(root / "files" / "opening.bnr", std::ios::binary);
        const auto image = DiscLogo::FromBanner({std::istreambuf_iterator<char>(file), {}});
        if (!image) {
            RT_LOG(RT_TAG_RUNTIME) << "setup menu: no title logo in files/opening.bnr, showing the name as text" << std::endl;
            return result;
        }
        result.texture = aurora_imgui_add_texture(image->width, image->height, image->rgba.data());
        result.aspect = static_cast<float>(image->width) / static_cast<float>(image->height);
        return result;
    }();
    return logo;
}

// "center" and "box" say where the logo goes, it keeps its shape.
void DrawBackdrop(ImDrawList* list, ImVec2 pos, ImVec2 size, bool opaque, ImVec2 center, ImVec2 box) {
    const int alpha = opaque ? 255 : 225;
    const ImU32 above = IM_COL32(58, 14, 8, alpha), below = IM_COL32(14, 6, 5, alpha);
    list->AddRectFilledMultiColor(pos, {pos.x + size.x, pos.y + size.y}, above, above, below, below);
    const Logo& logo = DiscTitleLogo();
    if (logo.texture == ImTextureID{}) {
        constexpr const char* kName = "ZACK & WIKI";
        const float height = std::min(box.y * 0.5f, box.x * 0.17f);
        const ImVec2 text = g_heading->CalcTextSizeA(height, FLT_MAX, 0.0f, kName);
        list->AddText(g_heading, height, {center.x - text.x * 0.5f, center.y - text.y * 0.5f}, kGold, kName);
        return;
    }
    const float halfWidth = std::min(box.x, box.y * logo.aspect) * 0.5f, halfHeight = halfWidth / logo.aspect;
    list->AddImage(logo.texture, {center.x - halfWidth, center.y - halfHeight}, {center.x + halfWidth, center.y + halfHeight});
}

void DrawProgressBar(ImDrawList* list, ImVec2 at, ImVec2 size, float textSize, Progress shaders) {
    if (shaders.done >= shaders.total) return;
    char text[64];
    std::snprintf(text, sizeof(text), "Preparing shaders  %u / %u", shaders.done, shaders.total);
    list->AddText(g_text, textSize, {at.x, at.y - textSize * 1.3f}, kFaded, text);
    const float part = static_cast<float>(shaders.done) / static_cast<float>(shaders.total);
    list->AddRectFilled(at, {at.x + size.x * part, at.y + size.y}, kGold);
    list->AddRect(at, {at.x + size.x, at.y + size.y}, kFrame);
}

// One line of the section list. Returns true when it was activated; "focused" reports the cursor.
bool Entry(const char* title, bool selected, ImVec2 size, bool& focused) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(title, size, ImGuiButtonFlags_EnableNav);
    const bool hovered = ImGui::IsItemHovered();
    focused = ImGui::IsItemFocused();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const bool cursor = hovered || (focused && ImGui::GetIO().NavVisible);
    const ImVec2 end{at.x + size.x, at.y + size.y};
    if (selected || cursor) list->AddRectFilled(at, end, selected ? kRed : IM_COL32(92, 40, 20, 255), size.y * 0.18f);
    if (cursor && !(focused && ImGui::GetIO().NavVisible)) list->AddRect(at, end, kGold, size.y * 0.18f, 0, 2.0f);
    const float height = size.y * 0.74f;
    list->AddText(g_heading, height, {at.x + size.y * 0.5f, at.y + (size.y - height) * 0.5f},
                  selected || cursor ? kGold : kText, title);
    return pressed;
}
} // namespace

void LoadFonts() {
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    // Stays the default: the FPS display and the other overlays keep their look.
    atlas->AddFontDefault();
    static constexpr ImWchar kRanges[] = {0x20, 0xFF, 0x2013, 0x2014, 0x2026, 0x2026, 0};
    // Drawn larger than used, so the text stays sharp on big windows.
    g_text = atlas->AddFontFromMemoryCompressedTTF(RobotoRegular_compressed_data, RobotoRegular_compressed_size, 30.0f, nullptr, kRanges);
    g_heading = atlas->AddFontFromMemoryCompressedTTF(RobotoBoldItalic_compressed_data, RobotoBoldItalic_compressed_size, 60.0f, nullptr, kRanges);
}

Theme::Theme() {
    ImGuiIO& io = ImGui::GetIO();
    g_savedStyle = ImGui::GetStyle();
    m_fontScale = io.FontGlobalScale;
    const float scale = std::clamp(std::min(io.DisplaySize.y / 600.0f, io.DisplaySize.x / 1000.0f), 0.85f, 6.0f);
    ImGuiStyle& style = ImGui::GetStyle();
    style.FramePadding = {8, 4};
    style.ItemSpacing = {10, 7};
    style.WindowPadding = {16, 14};
    style.FrameBorderSize = 1;
    style.ScrollbarSize = 12;
    style.GrabMinSize = 14;
    style.WindowRounding = style.ChildRounding = style.PopupRounding = 6;
    style.FrameRounding = style.GrabRounding = style.ScrollbarRounding = 3;
    style.ScaleAllSizes(scale);
    const auto set = [&](ImGuiCol index, ImU32 color) { style.Colors[index] = ImGui::ColorConvertU32ToFloat4(color); };
    set(ImGuiCol_Text, kText);
    set(ImGuiCol_TextDisabled, kFaded);
    set(ImGuiCol_WindowBg, IM_COL32(26, 12, 8, 250));
    set(ImGuiCol_PopupBg, IM_COL32(26, 12, 8, 250));
    set(ImGuiCol_ChildBg, IM_COL32(18, 9, 6, 215));
    set(ImGuiCol_Border, kFrame);
    set(ImGuiCol_FrameBg, IM_COL32(56, 31, 17, 255));
    set(ImGuiCol_FrameBgHovered, IM_COL32(88, 49, 24, 255));
    set(ImGuiCol_FrameBgActive, IM_COL32(112, 64, 30, 255));
    for (const ImGuiCol index : {ImGuiCol_Button, ImGuiCol_Header, ImGuiCol_TitleBgActive}) set(index, IM_COL32(112, 24, 12, 255));
    for (const ImGuiCol index : {ImGuiCol_ButtonHovered, ImGuiCol_HeaderHovered, ImGuiCol_SliderGrab}) set(index, kRed);
    for (const ImGuiCol index : {ImGuiCol_ButtonActive, ImGuiCol_HeaderActive, ImGuiCol_SliderGrabActive}) set(index, IM_COL32(200, 44, 20, 255));
    set(ImGuiCol_TableHeaderBg, IM_COL32(56, 31, 17, 255));
    set(ImGuiCol_CheckMark, kGold);
    set(ImGuiCol_NavCursor, kGold);
    set(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 170));
    set(ImGuiCol_Separator, kFrame);
    set(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
    set(ImGuiCol_ScrollbarGrab, kFaded);
    // Every size in the settings pages is a multiple of FontGlobalScale.
    io.FontGlobalScale = scale;
    g_text->Scale = kTextSize / g_text->FontSize;
    ImGui::PushFont(g_text);
}

Theme::~Theme() {
    ImGui::GetIO().FontGlobalScale = m_fontScale;
    ImGui::PopFont();
    ImGui::GetStyle() = g_savedStyle;
}

Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool beforeGame, Progress shaders) {
    Action action = Action::None;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 size = viewport->Size;
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("Setup", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    if (justOpened) ImGui::SetWindowFocus();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float margin = size.x * 0.025f, column = std::min(size.x * 0.27f, size.y * 0.5f);
    const float top = size.y * 0.36f, bottom = size.y * 0.93f;
    DrawBackdrop(list, viewport->Pos, size, beforeGame,
                 {viewport->Pos.x + margin + column * 0.5f, viewport->Pos.y + size.y * 0.19f}, {column, size.y * 0.3f});

    const int count = static_cast<int>(pages.size());
    page = std::clamp(page, 0, count - 1);
    const float row = std::min((bottom - top) / static_cast<float>(count + 2), size.y * 0.085f);
    const auto place = [&](int index) { ImGui::SetCursorPos({margin, top + row * static_cast<float>(index)}); };
    const ImVec2 line{column, row * 0.86f};
    bool focused = false, enter = false;
    place(0);
    if (Entry(beforeGame ? "PLAY" : "RESUME", false, line, focused)) action = Action::Close;
    if (justOpened && beforeGame) ImGui::SetKeyboardFocusHere(-1);
    for (int i = 0; i < count; ++i) {
        place(i + 1);
        if (Entry(pages[static_cast<size_t>(i)].title, i == page, line, focused) || (focused && ImGui::GetIO().NavVisible)) page = i;
        if (justOpened && !beforeGame && i == page) ImGui::SetKeyboardFocusHere(-1);
        enter |= focused && (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false));
    }
    place(count + 1);
    if (Entry("QUIT GAME", false, line, focused)) action = Action::Quit;

    DrawProgressBar(list, {viewport->Pos.x + margin, viewport->Pos.y + size.y * 0.95f}, {column, size.y * 0.012f},
                    std::max(12.0f, size.y * 0.022f), shaders);

    const float left = margin * 2.0f + column, pageTop = size.y * 0.05f;
    ImGui::SetCursorPos({left, pageTop});
    ImGui::PushID(page);
    if (ImGui::BeginChild("page", {size.x - left - margin, bottom - pageTop}, ImGuiChildFlags_Borders)) {
        // Right enters the page and left returns, whatever the rows' heights: ImGui's own search only
        // finds settings that happen to be level with the list entry.
        ImGuiWindow* child = ImGui::GetCurrentWindow();
        if (enter) {
            ImGui::FocusWindow(child);
            ImGui::NavInitWindow(child, true);
            ImGui::SetNavCursorVisible(true);
        } else if (ImGui::IsWindowFocused() && !ImGui::IsAnyItemActive() &&
                   (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false))) {
            ImGui::NavMoveRequestCancel();
            ImGui::FocusWindow(child->ParentWindow);
        }
        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.42f);
        ImGui::PushTextWrapPos(0.0f);
        pages[static_cast<size_t>(page)].draw();
        ImGui::PopTextWrapPos();
        ImGui::PopItemWidth();
    }
    ImGui::EndChild();
    ImGui::PopID();

    const char* const kHint = beforeGame ? "Arrows: select    Enter / Space: change    F10: play"
                                         : "Arrows: select    Enter / Space: change    F10: back to the game";
    const float hint = ImGui::GetFontSize() * 0.9f;
    list->AddText(g_text, hint, {viewport->Pos.x + left, viewport->Pos.y + bottom + (size.y - bottom - hint) * 0.5f}, kFaded, kHint);
    ImGui::End();
    return action;
}

void DrawStartScreen(Progress shaders) {
    const Theme theme;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 at = viewport->Pos, size = viewport->Size;
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    DrawBackdrop(list, at, size, true, {at.x + size.x * 0.5f, at.y + size.y * 0.42f}, {size.x * 0.8f, size.y * 0.6f});
    const float width = size.x * 0.4f;
    DrawProgressBar(list, {at.x + (size.x - width) * 0.5f, at.y + size.y * 0.84f}, {width, size.y * 0.02f},
                    std::max(14.0f, size.y * 0.028f), shaders);
}

} // namespace setup_menu
