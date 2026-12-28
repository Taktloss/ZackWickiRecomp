#include "setup_menu.h"

#include "disc_logo.h"
#include "runtime_config.h"
#include "runtime_log.h"
#include "setup_menu_paint.h"

#include <aurora/imgui.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>

#include "setup_menu_fonts.inc"

namespace setup_menu {
namespace {
using paint::Fade;

struct Colors {
    ImU32 text;      // on a page
    ImU32 faded;
    ImU32 marked;    // text of the marked line
    ImU32 markedBar; // what lies behind it
    ImU32 accent;
    ImU32 track;     // sliders, switches that are off
    ImU32 knob;
    ImU32 light;     // text outside of a page
    ImU32 lightFaded;
};
constexpr Colors kPirate{IM_COL32(62, 34, 14, 255),   IM_COL32(122, 84, 46, 255), IM_COL32(120, 18, 8, 255),   IM_COL32(178, 112, 40, 80),  IM_COL32(176, 34, 16, 255),
                         IM_COL32(150, 108, 60, 255), IM_COL32(252, 196, 52, 255), IM_COL32(250, 238, 212, 255), IM_COL32(214, 190, 150, 255)};
constexpr Colors kModern{IM_COL32(226, 226, 222, 255), IM_COL32(142, 144, 142, 255), IM_COL32(255, 255, 255, 255), IM_COL32(255, 255, 255, 22), IM_COL32(214, 166, 82, 255),
                         IM_COL32(72, 75, 76, 255),    IM_COL32(244, 244, 240, 255), IM_COL32(255, 255, 255, 255), IM_COL32(160, 164, 162, 255)};
constexpr ImU32 kGold = IM_COL32(252, 196, 52, 255);
constexpr float kTextSize = 16.0f;

Look s_look = Look::Pirate;
unsigned s_language = 1; // as on the Wii, 1 is English
std::unordered_map<const char*, const char*> s_english; // for the translated text on the left
bool Pirate() { return s_look == Look::Pirate; }
const Colors& C() { return Pirate() ? kPirate : kModern; }

// Each in several sizes: letters drawn much smaller than they were made look torn.
using Sizes = std::array<ImFont*, 4>;
Sizes g_plain{}, g_bookText{}, g_bookTitle{};
ImFont* Fitting(const Sizes& fonts, float size) {
    const auto it = std::find_if(fonts.begin(), fonts.end(), [&](const ImFont* font) { return font->FontSize >= size * 0.97f; });
    return it != fonts.end() ? *it : fonts.back();
}
ImGuiStyle g_savedStyle;
ImFont* TextFont(float size) { return Fitting(Pirate() ? g_bookText : g_plain, size); }
ImFont* TitleFont(float size) { return Fitting(Pirate() ? g_bookTitle : g_plain, size); }

float s_unit = 7.2f; // a hundredth of the height of the menu
bool s_gamepad = false, s_mouse = true; // used last
bool s_focusFirst = false;              // the next line takes the cursor
std::string s_help;

struct Picture {
    ImTextureID texture{};
    float aspect = 1.0f;
};

Picture Load(const char* what, const char* const (&path)[3], std::optional<DiscLogo::Image> (*decode)(const std::vector<uint8_t>&)) {
    Picture result;
    std::filesystem::path file = RuntimeConfigFile::ResolvedDvdRoot() / "files";
    for (const char* part : path) {
        if (*part != 0) file /= part;
    }
    std::ifstream stream(file, std::ios::binary);
    const auto image = decode({std::istreambuf_iterator<char>(stream), {}});
    if (!image) {
        RT_LOG(RT_TAG_RUNTIME) << "setup menu: no " << what << " in " << file.filename().string() << ", going without" << std::endl;
        return result;
    }
    result.texture = aurora_imgui_add_texture(image->width, image->height, image->rgba.data());
    result.aspect = static_cast<float>(image->width) / static_cast<float>(image->height);
    return result;
}

const Picture& TitleLogo() {
    static const Picture logo = Load("title logo", {"opening.bnr", "", ""}, [](const std::vector<uint8_t>& file) { return DiscLogo::FromBanner(file); });
    return logo;
}

// A drawing from the gallery of the game: the hero runs off with the treasure, the dark forest on the left leaves room.
const Picture& Artwork() {
    static const Picture art = Load("drawing", {"Layout", "bmp", "ILL_003.bmp"}, DiscLogo::FromBmp);
    return art;
}

void DrawLogo(ImDrawList* list, ImVec2 at, ImVec2 box, bool centered) {
    const Picture& logo = TitleLogo();
    if (logo.texture == ImTextureID{}) {
        constexpr const char* kName = "ZACK & WIKI";
        const float height = std::min(box.y * 0.5f, box.x * 0.15f);
        const ImVec2 text = TitleFont(height)->CalcTextSizeA(height, FLT_MAX, 0.0f, kName);
        list->AddText(TitleFont(height), height, {at.x + (centered ? (box.x - text.x) * 0.5f : 0.0f), at.y + (box.y - text.y) * 0.5f}, kGold, kName);
        return;
    }
    const float width = std::min(box.x, box.y * logo.aspect), height = width / logo.aspect;
    const ImVec2 min{at.x + (centered ? (box.x - width) * 0.5f : 0.0f), at.y + (box.y - height) * 0.5f};
    list->AddImage(logo.texture, min, {min.x + width, min.y + height});
}

// The drawing stands on the right in full height and runs into the dark on the left, whatever the shape of the window.
void DrawBackdrop(ImDrawList* list, ImVec2 pos, ImVec2 size, bool picture, float darker) {
    const ImVec2 end{pos.x + size.x, pos.y + size.y};
    const ImU32 dark = Pirate() ? IM_COL32(16, 14, 8, 255) : IM_COL32(8, 11, 11, 255);
    if (!picture) { // over the game
        list->AddRectFilled(pos, end, Fade(dark, 0.62f + darker * 0.3f));
        return;
    }
    list->AddRectFilled(pos, end, dark);
    const Picture& art = Artwork();
    if (art.texture == ImTextureID{}) {
        const ImU32 above = Pirate() ? IM_COL32(58, 14, 8, 255) : IM_COL32(26, 34, 34, 255);
        list->AddRectFilledMultiColor(pos, end, above, above, dark, dark);
        return;
    }
    float width = size.y * art.aspect, cut = 0.0f;
    if (width > size.x) {
        cut = (1.0f - size.x / width) * 0.5f;
        width = size.x;
    }
    const float free = size.x - width; // beside it, on a wide screen half of that goes to the right
    const float left = end.x - width - std::max(0.0f, size.x - size.y * 2.0f) * 0.4f;
    list->AddImage(art.texture, {left, pos.y}, {left + width, end.y}, {cut, 0}, {1.0f - cut, 1});
    const float edge = width * (free > 0 ? 0.45f : 0.6f);
    list->AddRectFilledMultiColor({left, pos.y}, {left + edge, end.y}, dark, Fade(dark, 0), Fade(dark, 0), dark);
    if (left + width < end.x - 1) list->AddRectFilledMultiColor({left + width * 0.8f, pos.y}, {left + width + 1, end.y}, Fade(dark, 0), dark, dark, Fade(dark, 0));
    const ImU32 soft = Fade(dark, 0.86f), none = Fade(dark, 0);
    list->AddRectFilledMultiColor({pos.x, end.y - size.y * 0.42f}, end, none, none, soft, soft);
    list->AddRectFilledMultiColor(pos, {end.x, pos.y + size.y * 0.2f}, soft, soft, none, none);
    if (darker > 0) list->AddRectFilled(pos, end, Fade(dark, darker));
}

void DrawProgressBar(ImDrawList* list, ImVec2 at, ImVec2 size, float textSize, Progress shaders) {
    if (shaders.done >= shaders.total) return;
    char text[96];
    std::snprintf(text, sizeof(text), "%s  %u / %u", L("Preparing shaders", "Shader werden vorbereitet"), shaders.done, shaders.total);
    list->AddText(TextFont(textSize), textSize, {at.x, at.y - textSize * 1.4f}, C().lightFaded, text);
    const float part = static_cast<float>(shaders.done) / static_cast<float>(shaders.total);
    list->AddRectFilled(at, {at.x + size.x, at.y + size.y}, IM_COL32(255, 255, 255, 36), size.y * 0.5f);
    if (part > 0) list->AddRectFilled(at, {at.x + std::max(size.y, size.x * part), at.y + size.y}, Pirate() ? kGold : C().accent, size.y * 0.5f);
}

void UpdateLastDevice() {
    const ImGuiIO& io = ImGui::GetIO();
    for (int key = ImGuiKey_GamepadStart; key <= ImGuiKey_GamepadRStickDown; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) {
            s_gamepad = true;
            s_mouse = false;
        }
    }
    for (int key = ImGuiKey_Tab; key < ImGuiKey_GamepadStart; ++key) {
        if (ImGui::IsKeyDown(static_cast<ImGuiKey>(key))) s_gamepad = s_mouse = false;
    }
    if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0 || ImGui::IsAnyMouseDown() || io.MouseWheel != 0) {
        s_gamepad = false;
        s_mouse = true;
    }
}

bool Pressed(std::initializer_list<ImGuiKey> keys, bool repeat = false) {
    return std::any_of(keys.begin(), keys.end(), [&](ImGuiKey key) { return ImGui::IsKeyPressed(key, repeat); });
}

// What is under the mouse takes the cursor. So there is one mark, and the arrow keys go on from there.
// Call right after the item.
bool TakeCursor() {
    if (s_focusFirst) {
        s_focusFirst = false;
        ImGui::SetKeyboardFocusHere(-1);
    }
    if (s_mouse && ImGui::IsItemHovered() && !ImGui::IsItemFocused()) {
        ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
        ImGui::FocusWindow(ImGui::GetCurrentWindow());
    }
    return ImGui::IsItemFocused();
}

struct Row {
    ImVec2 min, max;
    float control = 0; // where the right half starts
    bool marked = false, used = false, held = false;
    int step = 0; // left or right was pressed
    float Middle() const { return (min.y + max.y) * 0.5f; }
    float Height() const { return max.y - min.y; }
};

void RowLabel(const Row& row, const char* label, bool marked, ImU32 color) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float size = s_unit * 2.7f, inset = s_unit * 2.0f;
    if (marked) {
        list->AddRectFilled(row.min, row.max, C().markedBar, Pirate() ? s_unit * 0.6f : 0.0f);
        if (!Pirate()) list->AddRectFilled(row.min, {row.min.x + s_unit * 0.35f, row.max.y}, C().accent);
    }
    list->AddText(TextFont(size), size, {row.min.x + inset, row.Middle() - size * 0.5f}, color, label);
}

// The name of a line in English, whatever is shown: the cursor stays on it when the language changes.
const char* Id(const char* label) {
    const auto it = s_language != 1 ? s_english.find(label) : s_english.end();
    return it != s_english.end() ? it->second : label;
}

Row BeginRow(const char* label, bool leftRight) {
    Row row;
    row.min = ImGui::GetCursorScreenPos();
    const ImVec2 size{ImGui::GetContentRegionAvail().x, s_unit * 5.2f};
    row.max = {row.min.x + size.x, row.min.y + size.y};
    row.control = row.min.x + size.x * 0.52f;
    row.used = ImGui::InvisibleButton(Id(label), size, ImGuiButtonFlags_EnableNav);
    row.held = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    row.marked = TakeCursor();
    if (row.marked && leftRight) {
        row.step = (Pressed({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight}, true) ? 1 : 0) -
                   (Pressed({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft}, true) ? 1 : 0);
    }
    if (row.marked) s_help.clear();
    RowLabel(row, label, row.marked, row.marked ? C().marked : C().text);
    return row;
}

void RowValue(const Row& row, float left, float right, const char* text, float align) {
    const float size = s_unit * 2.6f, width = TextFont(size)->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
    ImGui::GetWindowDrawList()->AddText(TextFont(size), size, {left + (right - left - width) * align, row.Middle() - size * 0.5f},
                                        row.marked ? C().marked : C().text, text);
}

template <typename T>
bool SliderRow(const char* label, T* value, T low, T high, T step, const char* format) {
    const Row row = BeginRow(label, true);
    const T before = *value;
    const float right = row.max.x - s_unit * 2.0f, to = right - s_unit * 13.0f, from = row.control;
    if (row.step != 0) *value = static_cast<T>(*value + static_cast<T>(row.step) * step);
    if (row.held && ImGui::GetIO().MouseClickedPos[0].x >= from - s_unit) {
        const float part = std::clamp((ImGui::GetIO().MousePos.x - from) / (to - from), 0.0f, 1.0f);
        *value = static_cast<T>(static_cast<float>(low) + std::round(part * static_cast<float>(high - low) / static_cast<float>(step)) * static_cast<float>(step));
    }
    *value = std::clamp(*value, low, high);
    const float part = static_cast<float>(*value - low) / static_cast<float>(high - low), x = from + (to - from) * part, y = row.Middle();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float thin = s_unit * (Pirate() ? 0.4f : 0.22f);
    list->AddRectFilled({from, y - thin}, {to, y + thin}, C().track, thin);
    list->AddRectFilled({from, y - thin}, {x, y + thin}, C().accent, thin);
    if (Pirate()) { // a doubloon
        list->AddCircleFilled({x + s_unit * 0.12f, y + s_unit * 0.2f}, s_unit * 1.25f, IM_COL32(60, 30, 8, 110));
        list->AddCircleFilled({x, y}, s_unit * 1.25f, IM_COL32(150, 96, 14, 255));
        list->AddCircleFilled({x, y}, s_unit * 1.05f, C().knob);
        list->AddCircle({x, y}, s_unit * 0.72f, IM_COL32(176, 118, 20, 255), 0, s_unit * 0.16f);
    } else {
        list->AddCircleFilled({x, y}, s_unit * 0.95f, C().knob);
    }
    char text[48];
    std::snprintf(text, sizeof(text), format, *value);
    RowValue(row, to, right, text, 1.0f);
    return *value != before;
}

void Arrow(ImDrawList* list, float x, float y, float direction, ImU32 color) {
    const float size = s_unit * 0.75f;
    const ImVec2 points[]{{x - direction * size * 0.5f, y - size}, {x + direction * size * 0.5f, y}, {x - direction * size * 0.5f, y + size}};
    list->AddPolyline(points, 3, color, 0, std::max(1.5f, s_unit * 0.3f));
}

void PaintButton(ImVec2 min, ImVec2 max, const char* caption, bool marked) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    float size = s_unit * 2.4f;
    const float room = max.x - min.x - s_unit * 1.2f, natural = TextFont(size)->CalcTextSizeA(size, FLT_MAX, 0.0f, caption).x;
    if (natural > room) size *= room / natural;
    const float width = std::min(natural, room), round = s_unit * (Pirate() ? 0.7f : 0.3f);
    list->AddRectFilled(min, max, marked ? C().accent : Pirate() ? IM_COL32(120, 74, 34, 255) : IM_COL32(48, 51, 52, 255), round);
    if (Pirate()) list->AddRect(min, max, IM_COL32(66, 34, 12, 255), round, 0, s_unit * 0.2f);
    list->AddText(TextFont(size), size, {(min.x + max.x - width) * 0.5f, (min.y + max.y - size) * 0.5f}, marked && !Pirate() ? IM_COL32(20, 18, 12, 255) : IM_COL32(250, 240, 218, 255), caption);
}

// One line of the home screen.
bool Entry(const char* title, ImVec2 size, uint32_t seed) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool used = ImGui::InvisibleButton(title, size, ImGuiButtonFlags_EnableNav);
    const bool marked = TakeCursor();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float letters = size.y * (Pirate() ? 0.56f : 0.48f), y = at.y + (size.y - letters) * 0.5f;
    if (Pirate()) {
        const float out = marked ? s_unit * 1.6f : 0.0f;
        paint::Board(list, {at.x + out, at.y + size.y * 0.06f}, {at.x + size.x + out, at.y + size.y * 0.92f}, seed, marked ? IM_COL32(168, 96, 40, 255) : IM_COL32(112, 64, 30, 255), true);
        const float x = at.x + out + size.y * 0.95f;
        paint::Text(list, TitleFont(letters), letters, {x + s_unit * 0.15f, y + s_unit * 0.2f}, IM_COL32(24, 10, 2, 200), title, s_unit * 0.12f);
        paint::Text(list, TitleFont(letters), letters, {x, y}, marked ? IM_COL32(255, 214, 84, 255) : IM_COL32(244, 226, 190, 255), title, s_unit * 0.12f);
    } else {
        if (marked) list->AddRectFilled({at.x, at.y + size.y * 0.2f}, {at.x + s_unit * 0.35f, at.y + size.y * 0.8f}, C().accent);
        paint::Text(list, TitleFont(letters), letters, {at.x + (marked ? s_unit * 2.4f : 0.0f), y}, marked ? C().light : IM_COL32(206, 208, 204, 255), title, s_unit * 0.42f);
    }
    return used;
}

// A key as it looks on the keyboard or gamepad, with what it does. A click on it does the same.
bool KeyHint(ImDrawList* list, float& right, float y, const char* key, const char* what) {
    const float size = s_unit * 1.9f, pad = s_unit * 0.8f, high = s_unit * 3.1f;
    const float whatWidth = TextFont(size)->CalcTextSizeA(size, FLT_MAX, 0.0f, what).x;
    const float keyWidth = std::max(high, TextFont(size)->CalcTextSizeA(size, FLT_MAX, 0.0f, key).x + pad * 2);
    const float left = right - whatWidth - keyWidth - (*what != 0 ? pad : 0.0f);
    const ImVec2 min{left, y}, max{left + keyWidth, y + high};
    const bool hovered = s_mouse && ImGui::IsMouseHoveringRect(min, {right, max.y}, false) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    const float round = s_unit * (s_gamepad ? 1.55f : 0.45f);
    list->AddRectFilled(min, max, Pirate() ? IM_COL32(86, 48, 22, 235) : IM_COL32(58, 61, 62, 235), round);
    list->AddRect(min, max, hovered ? C().light : Pirate() ? IM_COL32(190, 140, 66, 255) : IM_COL32(110, 114, 114, 255), round, 0, std::max(1.0f, s_unit * 0.14f));
    const float keyText = TextFont(size)->CalcTextSizeA(size, FLT_MAX, 0.0f, key).x;
    list->AddText(TextFont(size), size, {left + (keyWidth - keyText) * 0.5f, y + (high - size) * 0.5f}, C().light, key);
    list->AddText(TextFont(size), size, {max.x + pad, y + (high - size) * 0.5f}, hovered ? C().light : C().lightFaded, what);
    right = left - s_unit * 2.6f;
    return hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && ImGui::GetIO().MouseClickedPos[0].x >= min.x && ImGui::GetIO().MouseClickedPos[0].y >= min.y;
}

// The names of the pages along the top. Returns the page a click asks for, otherwise the current one.
int Tabs(ImDrawList* list, std::span<const Page> pages, int page, float left, float right, float y) {
    const float size = s_unit * (Pirate() ? 2.5f : 2.0f), spacing = Pirate() ? 0.0f : s_unit * 0.28f, high = s_unit * 5.0f;
    const auto name = [&](int i) { return i == kHome ? L("HOME", "START") : L(pages[static_cast<size_t>(i)].english, pages[static_cast<size_t>(i)].german); };
    if (Pirate()) paint::Board(list, {left - s_unit * 1.5f, y - s_unit * 0.3f}, {right + s_unit * 1.5f, y + high + s_unit * 0.3f}, 3, IM_COL32(94, 52, 24, 255), true);
    float x = left + s_unit * (Pirate() ? 4.0f : 0.0f);
    const auto key = [&](const char* text) {
        float end = x + std::max(s_unit * 3.1f, TextFont(s_unit * 1.9f)->CalcTextSizeA(s_unit * 1.9f, FLT_MAX, 0.0f, text).x + s_unit * 1.6f);
        const float next = end;
        const bool used = KeyHint(list, end, y + (high - s_unit * 3.1f) * 0.5f, text, "");
        x = next + s_unit * 2.6f;
        return used;
    };
    const int count = static_cast<int>(pages.size());
    int wanted = page;
    if (key(s_gamepad ? "LB" : "Q")) wanted = page == kHome ? count - 1 : page - 1;
    for (int i = kHome; i < count; ++i) {
        const float width = paint::Text(nullptr, TitleFont(size), size, {}, 0, name(i), spacing);
        const bool hovered = s_mouse && ImGui::IsMouseHoveringRect({x - s_unit, y}, {x + width + s_unit, y + high}, false) && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
        const ImU32 color = i == page ? (Pirate() ? IM_COL32(255, 214, 84, 255) : C().light) : hovered ? C().light : C().lightFaded;
        if (Pirate()) paint::Text(list, TitleFont(size), size, {x + s_unit * 0.12f, y + (high - size) * 0.5f + s_unit * 0.15f}, IM_COL32(20, 8, 2, 190), name(i), spacing);
        paint::Text(list, TitleFont(size), size, {x, y + (high - size) * 0.5f}, color, name(i), spacing);
        if (i == page) list->AddRectFilled({x, y + high - s_unit * (Pirate() ? 0.75f : 0.3f)}, {x + width, y + high - s_unit * (Pirate() ? 0.45f : 0.0f)}, Pirate() ? kGold : C().accent);
        if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) wanted = i;
        x += width + s_unit * 3.4f;
    }
    if (key(s_gamepad ? "RB" : "E")) wanted = page == count - 1 ? kHome : page + 1;
    return wanted;
}
} // namespace

void SetLook(Look look) { s_look = look; }
Look CurrentLook() { return s_look; }
void SetLanguage(unsigned language) { s_language = language >= 2 && language <= 5 ? language : 1; }
const char* L(const char* english, const char* german) {
    if (s_language == 1) return english;
    const char* text = german;
    if (s_language != 2) {
        struct Texts { const char *english, *french, *italian, *spanish; };
        static constexpr Texts kTexts[] = {
#include "menu_texts.inc"
        };
        static const auto s_texts = [] {
            std::unordered_map<std::string_view, const Texts*> texts;
            for (const auto& row : kTexts) texts.emplace(row.english, &row);
            return texts;
        }();
        const auto it = s_texts.find(english);
        text = it == s_texts.end() ? english : s_language == 3 ? it->second->french : s_language == 4 ? it->second->spanish : it->second->italian;
    }
    s_english[text] = english;
    return text;
}

void Section(const char* title) {
    const float size = s_unit * (Pirate() ? 3.4f : 2.1f);
    if (ImGui::GetCursorPosY() > s_unit * 3.0f) ImGui::Dummy({0, s_unit * 1.4f});
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float x = at.x + s_unit * 2.0f, right = at.x + ImGui::GetContentRegionAvail().x - s_unit * 2.0f;
    const float width = paint::Text(list, TitleFont(size), size, {x, at.y}, C().accent, title, Pirate() ? 0.0f : s_unit * 0.35f), line = at.y + size * 0.55f;
    list->AddLine({x + width + s_unit * 1.5f, line}, {right, line}, Fade(Pirate() ? IM_COL32(120, 74, 34, 255) : IM_COL32_WHITE, Pirate() ? 0.5f : 0.12f), std::max(1.0f, s_unit * 0.15f));
    ImGui::Dummy({0, size + s_unit * 0.8f});
}

bool Toggle(const char* label, bool* value) {
    const ImGuiID id = ImGui::GetID(Id(label));
    const Row row = BeginRow(label, true);
    const bool before = *value;
    if (row.used) *value = !*value;
    if (row.step != 0) *value = row.step > 0;
    const float target = *value ? 1.0f : 0.0f;
    float& on = *ImGui::GetStateStorage()->GetFloatRef(id, target);
    on += std::clamp(target - on, -ImGui::GetIO().DeltaTime * 9.0f, ImGui::GetIO().DeltaTime * 9.0f);
    const float high = s_unit * 2.8f, wide = high * 1.9f, right = row.max.x - s_unit * 2.0f;
    const ImVec2 min{right - wide, row.Middle() - high * 0.5f}, max{right, row.Middle() + high * 0.5f};
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(min, max, ImGui::GetColorU32(ImLerp(ImGui::ColorConvertU32ToFloat4(C().track), ImGui::ColorConvertU32ToFloat4(C().accent), on)), high * 0.5f);
    const ImVec2 knob{min.x + high * 0.5f + (wide - high) * on, row.Middle()};
    list->AddCircleFilled(knob, high * 0.4f, Pirate() ? IM_COL32(150, 96, 14, 255) : C().knob);
    if (Pirate()) list->AddCircleFilled(knob, high * 0.33f, on > 0.5f ? C().knob : IM_COL32(214, 186, 132, 255));
    RowValue(row, row.control, min.x - s_unit * 1.5f, *value ? L("On", "An") : L("Off", "Aus"), 1.0f);
    return *value != before;
}

bool Slider(const char* label, int* value, int low, int high, int step, const char* format) { return SliderRow(label, value, low, high, step, format); }
bool Slider(const char* label, float* value, float low, float high, float step, const char* format) { return SliderRow(label, value, low, high, step, format); }

bool Choice(const char* label, int* index, std::span<const char* const> names) {
    const Row row = BeginRow(label, true);
    const int count = static_cast<int>(names.size()), before = *index;
    const float right = row.max.x - s_unit * 2.0f;
    int step = row.step;
    // The left arrow goes back, everything else on.
    if (row.used) step = s_mouse && ImGui::GetIO().MousePos.x >= row.control && ImGui::GetIO().MousePos.x < row.control + (right - row.control) * 0.25f ? -1 : 1;
    if (step != 0 && count > 0) *index = (std::max(*index, 0) + step + count) % count;
    ImDrawList* list = ImGui::GetWindowDrawList();
    const ImU32 color = row.marked ? C().accent : C().faded;
    Arrow(list, row.control + s_unit * 0.6f, row.Middle(), -1, color);
    Arrow(list, right - s_unit * 0.6f, row.Middle(), 1, color);
    RowValue(row, row.control + s_unit * 2.0f, right - s_unit * 2.0f, *index >= 0 && *index < count ? names[static_cast<size_t>(*index)] : "-", 0.5f);
    return *index != before;
}

bool Button(const char* label, const char* caption) {
    const Row row = BeginRow(label, false);
    PaintButton({row.control, row.min.y + s_unit * 0.6f}, {row.max.x - s_unit * 2.0f, row.max.y - s_unit * 0.6f}, caption, row.marked);
    return row.used;
}

int Keys(const char* label, std::span<const std::string> captions) {
    Row row;
    row.min = ImGui::GetCursorScreenPos();
    row.max = {row.min.x + ImGui::GetContentRegionAvail().x, row.min.y + s_unit * 4.4f};
    row.control = row.min.x + (row.max.x - row.min.x) * 0.3f;
    const float gap = s_unit * 0.8f, wide = (row.max.x - s_unit * 2.0f - row.control) / static_cast<float>(captions.size());
    int used = -1;
    ImGui::PushID(Id(label));
    for (int i = 0; i < static_cast<int>(captions.size()); ++i) {
        const ImVec2 min{row.control + wide * static_cast<float>(i), row.min.y + s_unit * 0.4f}, max{min.x + wide - gap, row.max.y - s_unit * 0.4f};
        ImGui::SetCursorScreenPos(min);
        if (ImGui::InvisibleButton(("##" + std::to_string(i)).c_str(), {max.x - min.x, max.y - min.y}, ImGuiButtonFlags_EnableNav)) used = i;
        const bool marked = TakeCursor();
        if (marked) s_help.clear();
        PaintButton(min, max, captions[static_cast<size_t>(i)].c_str(), marked);
    }
    ImGui::PopID();
    RowLabel(row, label, false, C().text);
    ImGui::SetCursorScreenPos({row.min.x, row.max.y});
    ImGui::Dummy({0, 0});
    return used;
}

void Info(const char* label, const char* value) {
    Row row;
    row.min = ImGui::GetCursorScreenPos();
    row.max = {row.min.x + ImGui::GetContentRegionAvail().x, row.min.y + s_unit * 4.2f};
    RowLabel(row, label, false, C().faded);
    RowValue(row, row.min.x + (row.max.x - row.min.x) * 0.52f, row.max.x - s_unit * 2.0f, value, 1.0f);
    ImGui::Dummy({0, s_unit * 4.2f});
}

void Note(const char* text) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float size = s_unit * 2.2f, width = ImGui::GetContentRegionAvail().x - s_unit * 4.0f;
    ImGui::GetWindowDrawList()->AddText(TextFont(size), size, {at.x + s_unit * 2.0f, at.y}, C().faded, text, nullptr, width);
    ImGui::Dummy({0, TextFont(size)->CalcTextSizeA(size, FLT_MAX, width, text).y + s_unit * 0.8f});
}

void Help(const char* text) {
    if (ImGui::IsItemFocused()) s_help = text;
}

void LoadFonts() {
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    // Stays the default: the FPS display and the other overlays keep their look.
    atlas->AddFontDefault();
    static constexpr ImWchar kRanges[] = {0x20, 0xFF, 0x2013, 0x2014, 0x2026, 0x2026, 0};
    const auto add = [&](Sizes& fonts, const unsigned int* data, unsigned int size) {
        constexpr std::array<float, 4> kSizes{15.0f, 21.0f, 30.0f, 46.0f};
        for (size_t i = 0; i < kSizes.size(); ++i) {
            fonts[i] = atlas->AddFontFromMemoryCompressedTTF(data, static_cast<int>(size), kSizes[i], nullptr, kRanges);
        }
    };
    add(g_plain, RobotoRegular_compressed_data, RobotoRegular_compressed_size);
    add(g_bookText, NotoSerifSemiBold_compressed_data, NotoSerifSemiBold_compressed_size);
    add(g_bookTitle, NotoSerifCondensedBlack_compressed_data, NotoSerifCondensedBlack_compressed_size);
}

ImFont* BookFont(float size, bool title) { return Fitting(title ? g_bookTitle : g_bookText, size); }

Theme::Theme() {
    ImGuiIO& io = ImGui::GetIO();
    g_savedStyle = ImGui::GetStyle();
    m_fontScale = io.FontGlobalScale;
    const float scale = std::clamp(std::min(io.DisplaySize.y / 600.0f, io.DisplaySize.x / 1000.0f), 0.85f, 6.0f);
    s_unit = std::max(4.0f, std::min(io.DisplaySize.y, io.DisplaySize.x * 9.0f / 16.0f) / 100.0f);
    ImGuiStyle& style = ImGui::GetStyle();
    style.FramePadding = {8, 4};
    style.ItemSpacing = {10, 7};
    style.WindowPadding = {16, 14};
    style.FrameBorderSize = 1;
    style.ScrollbarSize = 10;
    style.GrabMinSize = 14;
    const float round = Pirate() ? 6.0f : 2.0f;
    style.WindowRounding = style.ChildRounding = style.PopupRounding = round;
    style.FrameRounding = style.GrabRounding = style.ScrollbarRounding = round * 0.6f;
    style.ScaleAllSizes(scale);
    const auto set = [&](std::initializer_list<ImGuiCol> which, ImU32 color) {
        for (const ImGuiCol index : which) style.Colors[index] = ImGui::ColorConvertU32ToFloat4(color);
    };
    // For the prompts, which are ordinary ImGui windows.
    set({ImGuiCol_Text}, C().text);
    set({ImGuiCol_TextDisabled}, C().faded);
    set({ImGuiCol_WindowBg, ImGuiCol_PopupBg}, Pirate() ? IM_COL32(232, 208, 158, 255) : IM_COL32(20, 23, 24, 252));
    set({ImGuiCol_ChildBg, ImGuiCol_ScrollbarBg}, 0);
    set({ImGuiCol_Border, ImGuiCol_Separator}, Pirate() ? IM_COL32(104, 62, 24, 255) : IM_COL32(78, 82, 83, 255));
    set({ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive}, Pirate() ? IM_COL32(206, 172, 112, 255) : IM_COL32(48, 51, 52, 255));
    set({ImGuiCol_Button, ImGuiCol_Header}, Pirate() ? IM_COL32(204, 162, 96, 255) : IM_COL32(48, 51, 52, 255));
    set({ImGuiCol_TitleBg, ImGuiCol_TitleBgActive}, Pirate() ? IM_COL32(186, 140, 74, 255) : IM_COL32(34, 37, 38, 255));
    set({ImGuiCol_ButtonHovered, ImGuiCol_HeaderHovered, ImGuiCol_ButtonActive, ImGuiCol_HeaderActive}, Pirate() ? IM_COL32(236, 180, 62, 255) : IM_COL32(132, 104, 54, 255));
    set({ImGuiCol_NavCursor, ImGuiCol_CheckMark}, C().accent);
    set({ImGuiCol_ScrollbarGrab, ImGuiCol_ScrollbarGrabHovered, ImGuiCol_ScrollbarGrabActive}, C().track);
    set({ImGuiCol_ModalWindowDimBg}, IM_COL32(0, 0, 0, 150));
    // Every size in the prompts is a multiple of FontGlobalScale.
    io.FontGlobalScale = scale;
    ImFont* font = TextFont(kTextSize * scale);
    font->Scale = kTextSize / font->FontSize;
    ImGui::PushFont(font);
}

Theme::~Theme() {
    // Holding X would switch windows, which a full-screen menu has no use for; ImGui also trips over it
    // when a key of the keyboard follows.
    ImGuiContext& g = *ImGui::GetCurrentContext();
    g.NavWindowingTarget = nullptr;
    g.NavWindowingToggleLayer = false;
    ImGui::GetIO().FontGlobalScale = m_fontScale;
    ImGui::PopFont();
    ImGui::GetStyle() = g_savedStyle;
}

Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool beforeGame, Progress shaders, std::span<const Status> status) {
    UpdateLastDevice();
    const bool prompt = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    // The key that answered a prompt has done its work. ImGui can hand it on some frames later, so wait until it is up.
    static int s_wait = 0;
    const bool held = std::ranges::any_of(std::array{ImGuiKey_Q, ImGuiKey_E, ImGuiKey_GamepadL1, ImGuiKey_GamepadR1, ImGuiKey_GamepadFaceRight},
                                          [](ImGuiKey key) { return ImGui::IsKeyDown(key); });
    if (prompt || (held && s_wait > 0)) s_wait = 5;
    else if (s_wait > 0) --s_wait;
    const bool free = s_wait == 0 && !justOpened;

    Action action = Action::None;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 pos = viewport->Pos, size = viewport->Size;
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, s_unit * 0.35f));
    // The lines show the cursor themselves.
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
    ImGui::Begin("Setup", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (!prompt || s_mouse) ImGui::SetNavCursorVisible(!prompt); // Enter only works on a cursor ImGui thinks is visible

    const int count = static_cast<int>(pages.size());
    const int before = page = std::clamp(page, kHome, count - 1);
    if (justOpened) ImGui::SetWindowFocus();

    // Everything stays within 16:9 in the middle, however wide the window is.
    const float width = std::min(size.x, s_unit * 178.0f), left = pos.x + (size.x - width) * 0.5f + s_unit * 5.0f, right = pos.x + (size.x + width) * 0.5f - s_unit * 5.0f;
    ImDrawList* list = ImGui::GetWindowDrawList();
    DrawBackdrop(list, pos, size, beforeGame, page == kHome ? 0.0f : 0.55f);
    int wanted = Tabs(list, pages, page, left, right, pos.y + s_unit * 3.0f);
    if (free) {
        if (Pressed({ImGuiKey_Q, ImGuiKey_GamepadL1})) wanted = page == kHome ? count - 1 : page - 1;
        if (Pressed({ImGuiKey_E, ImGuiKey_GamepadR1})) wanted = page == count - 1 ? kHome : page + 1;
    } else {
        wanted = page;
    }
    static int s_shown = kHome;
    // B and Escape with nothing to go back to: ImGui drops its cursor, and A would do nothing any more.
    const bool lost = page == kHome && free && ImGui::GetCurrentContext()->NavId == 0;
    if (justOpened || s_shown != page || lost) {
        s_focusFirst = true;
        s_help.clear();
    }
    static int s_marked = 0; // on the home screen
    if (justOpened) s_marked = 0;
    else if (s_shown != kHome) s_marked = 1; // back from the settings
    const int start = s_marked;
    s_shown = page;

    bool back = free && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false);
    float hint = right;
    const float hintAt = pos.y + size.y - s_unit * 6.0f;
    if (page != kHome || !beforeGame) back |= KeyHint(list, hint, hintAt, s_gamepad ? "B" : "Esc", page != kHome ? L("Back", "Zurück") : L("To the game", "Zum Spiel")) && free;
    KeyHint(list, hint, hintAt, s_gamepad ? "A" : "Enter", L("Select", "Auswählen"));

    if (page == kHome) {
        DrawLogo(list, {left, pos.y + s_unit * 11.0f}, {s_unit * 58.0f, s_unit * 27.0f}, false);
        const ImVec2 entry{s_unit * 46.0f, s_unit * (Pirate() ? 8.4f : 6.8f)};
        const float top = s_unit * 43.0f;
        const auto line = [&](int index, const char* title) {
            ImGui::SetCursorScreenPos({left, pos.y + top + (entry.y + s_unit * 0.6f) * static_cast<float>(index)});
            const bool first = s_focusFirst;
            s_focusFirst = first && index == start;
            const bool used = Entry(title, entry, 11u + static_cast<uint32_t>(index)) && free;
            if (ImGui::IsItemFocused()) s_marked = index;
            s_focusFirst = first && index < start;
            return used;
        };
        if (line(0, beforeGame ? L("PLAY", "SPIELEN") : L("RESUME", "WEITERSPIELEN"))) action = Action::Close;
        if (line(1, L("SETTINGS", "EINSTELLUNGEN"))) wanted = 0;
        if (line(2, L("QUIT GAME", "BEENDEN"))) action = Action::Quit;
        float x = left;
        for (const Status& item : status) {
            const float y = pos.y + size.y - s_unit * 14.0f;
            paint::Text(list, TextFont(s_unit * 1.7f), s_unit * 1.7f, {x, y}, C().lightFaded, item.name.c_str(), s_unit * 0.25f);
            list->AddText(TextFont(s_unit * 2.2f), s_unit * 2.2f, {x, y + s_unit * 2.6f}, C().light, item.value.c_str());
            x += s_unit * 32.0f;
        }
        DrawProgressBar(list, {left, hintAt + s_unit * 2.4f}, {s_unit * 58.0f, s_unit * 0.7f}, s_unit * 1.9f, shaders);
        if (back && !beforeGame) action = Action::Close;
    } else {
        const float wide = std::min(right - left, s_unit * 132.0f);
        const ImVec2 min{pos.x + (size.x - wide) * 0.5f, pos.y + s_unit * 11.5f}, max{min.x + wide, pos.y + size.y - s_unit * 14.5f};
        if (Pirate()) paint::Parchment(list, min, max, s_unit, 40);
        else list->AddRectFilled(min, max, IM_COL32(18, 21, 22, 226), s_unit * 0.4f);
        const float inset = s_unit * (Pirate() ? 2.4f : 1.6f);
        ImGui::SetCursorScreenPos({min.x + inset, min.y + inset});
        ImGui::PushID(page);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, s_unit * 0.6f));
        if (ImGui::BeginChild("page", {wide - inset * 2, max.y - min.y - inset * 2}, ImGuiChildFlags_AlwaysUseWindowPadding)) {
            if (s_focusFirst) {
                ImGui::SetWindowFocus();
                ImGui::SetScrollY(0);
            } else if (!prompt && !ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) {
                ImGui::SetWindowFocus(); // ImGui took B as "leave the page" too: back to the line that was marked
            }
            pages[static_cast<size_t>(page)].draw();
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopID();
        s_focusFirst = false; // a page without lines
        const float helpSize = s_unit * 2.2f;
        list->AddText(TextFont(helpSize), helpSize, {min.x + s_unit * 2.0f, max.y + s_unit * 1.2f}, C().light, s_help.c_str(), nullptr, wide - s_unit * 4.0f);
        if (back) wanted = kHome;
    }
    // Unless something in the page already led elsewhere.
    if (page == before && wanted != page) page = wanted;
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    return action;
}

void DrawStartScreen(Progress shaders) {
    const Theme theme;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 at = viewport->Pos, size = viewport->Size;
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    DrawBackdrop(list, at, size, true, 0.5f);
    DrawLogo(list, {at.x + size.x * 0.1f, at.y + size.y * 0.12f}, {size.x * 0.8f, size.y * 0.6f}, true);
    const float width = size.x * 0.4f;
    DrawProgressBar(list, {at.x + (size.x - width) * 0.5f, at.y + size.y * 0.86f}, {width, s_unit * 1.0f}, s_unit * 2.4f, shaders);
}

} // namespace setup_menu
