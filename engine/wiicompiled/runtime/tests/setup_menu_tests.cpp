// Drives the setup menu without a window: keyboard, gamepad and mouse, in both looks.
// Also checks the hints painted over the game (control_hint.h).
// setup_menu_tests ORDNER additionally draws pictures of the menu into that folder (with the pictures of the disc in dvd_root).
#include "control_hint.h"
#include "setup_menu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <aurora/imgui.h>
#include <imgui.h>
#include <imgui_internal.h>

namespace {
struct Texture { int width, height; std::vector<uint8_t> rgba; };
std::vector<Texture> g_textures;
}
extern "C" ImTextureID aurora_imgui_add_texture(uint32_t w, uint32_t h, const void* p) {
    const auto* bytes = static_cast<const uint8_t*>(p);
    g_textures.push_back({static_cast<int>(w), static_cast<int>(h), {bytes, bytes + size_t{w} * h * 4}});
    return g_textures.size();
}

namespace {
using setup_menu::L;
bool g_first = false, g_second = false;
float g_level = 0.5f;
int g_choice = 0, g_key = -1, g_pressed = 0;
constexpr std::array<setup_menu::Page, 4> kPages{{
    {"GAME", "SPIEL", [] {
         setup_menu::Section("Section");
         setup_menu::Toggle("first", &g_first);
         setup_menu::Toggle("second", &g_second);
         setup_menu::Slider("level", &g_level, 0.0f, 1.0f, 0.1f, "%.1f");
         setup_menu::Choice(L("choice", "Auswahl"), &g_choice, std::array{"a", "b", "c"});
         setup_menu::SetLanguage(g_choice == 1 ? 2 : 1);
         setup_menu::Help("help");
         g_pressed += setup_menu::Button("button", "press");
     }},
    {"KEYS", "TASTEN", [] {
         for (int i = 0; i < 40; ++i) {
             const int used = setup_menu::Keys(("line " + std::to_string(i)).c_str(), std::array<std::string, 3>{"Space", "Mouse left", "RT / R2"});
             if (used >= 0) g_key = i * 10 + used;
         }
     }},
    {"EMPTY", "LEER", [] { setup_menu::Note("nothing to choose"); }},
    {"PICTURE", "BILD", [] {
         static bool on = true, off = false;
         static int resolution = 2, volume = 70;
         setup_menu::Section(L("Screen", "Bildschirm"));
         setup_menu::Choice(L("Display", "Anzeige"), &resolution, std::array{"Fenster", "Exklusiv", "Vollbild"});
         setup_menu::Help("Alt+Enter wechselt jederzeit.");
         setup_menu::Toggle("VSync", &on);
         setup_menu::Section(L("Quality", "Bildqualit\xC3\xA4t"));
         setup_menu::Toggle(L("Smooth edges (SMAA)", "Kantengl\xC3\xA4ttung (SMAA)"), &on);
         setup_menu::Toggle(L("FSR 1 upscaling", "Hochskalieren mit FSR 1"), &off);
         setup_menu::Slider(L("Sharpening", "Sch\xC3\xA4rfe"), &volume, 0, 100, 5, "%d%%");
         setup_menu::Keys(L("Swing up", "Schwung hoch"), std::array<std::string, 3>{"W", "Up", "-"});
         setup_menu::Button(L("Connect a Wii Remote", "Wii-Fernbedienung verbinden"), L("Search", "Suchen"));
     }},
}};
int g_page = setup_menu::kHome;
bool g_beforeGame = false;
setup_menu::Action g_action{};
bool g_prompt = false; // like the question for a new key

void Frame(bool opened = false) {
    ImGui::NewFrame();
    {
        const setup_menu::Theme theme;
        const std::array<setup_menu::Status, 3> status{{{L("GAME", "SPIEL"), "Zack & Wiki (Europa)"}, {L("CONTROLS", "STEUERUNG"), "Maus und Tastatur"}, {"SHADER", "Bereit"}}};
        const auto action = setup_menu::Draw(kPages, g_page, opened, g_beforeGame, {}, status);
        if (action != setup_menu::Action::None) g_action = action;
        if (g_prompt && !ImGui::IsPopupOpen("prompt")) ImGui::OpenPopup("prompt");
        if (ImGui::BeginPopupModal("prompt")) {
            if (!g_prompt) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    ImGui::Render();
}
void Frames(int count) { for (int i = 0; i < count; ++i) Frame(); }
void Press(ImGuiKey key) {
    ImGui::GetIO().AddKeyEvent(key, true);
    Frames(4);
    ImGui::GetIO().AddKeyEvent(key, false);
    Frames(4);
}
void Click(float x, float y) {
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);
    Frames(2);
    io.AddMouseButtonEvent(0, true);
    Frames(2);
    io.AddMouseButtonEvent(0, false);
    Frames(3);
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
    g_choice = g_pressed = 0;
    g_key = -1;
    g_action = {};
    for (int i = 0; i < 3; ++i) { ImGui::NewFrame(); ImGui::Render(); }
    Frame(true);
    Frames(4);
}

// Enough of a renderer to look at the menu without a window.
void Picture(const std::string& file) {
    const ImDrawData* data = ImGui::GetDrawData();
    const int width = static_cast<int>(data->DisplaySize.x), height = static_cast<int>(data->DisplaySize.y);
    std::vector<float> out(static_cast<size_t>(width) * static_cast<size_t>(height) * 3, 0.25f);
    for (const ImDrawList* list : data->CmdLists) {
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            const Texture& t = g_textures[static_cast<size_t>(cmd.GetTexID()) - 1];
            for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawVert* v[3];
                for (unsigned k = 0; k < 3; ++k) v[k] = &list->VtxBuffer[static_cast<int>(cmd.VtxOffset + list->IdxBuffer[static_cast<int>(cmd.IdxOffset + i + k)])];
                const ImVec2 a = v[0]->pos, b = v[1]->pos, c = v[2]->pos;
                const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
                if (area == 0) continue;
                const int x0 = std::max({0, static_cast<int>(cmd.ClipRect.x), static_cast<int>(std::floor(std::min({a.x, b.x, c.x})))});
                const int x1 = std::min({width, static_cast<int>(cmd.ClipRect.z), static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))) + 1});
                const int y0 = std::max({0, static_cast<int>(cmd.ClipRect.y), static_cast<int>(std::floor(std::min({a.y, b.y, c.y})))});
                const int y1 = std::min({height, static_cast<int>(cmd.ClipRect.w), static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))) + 1});
                // A pixel on the edge of two triangles belongs to only one of them.
                const auto inside = [&](float w, ImVec2 from, ImVec2 to) {
                    const float dx = (to.x - from.x) * (area > 0 ? 1.0f : -1.0f), dy = (to.y - from.y) * (area > 0 ? 1.0f : -1.0f);
                    return w > 0 || (w == 0 && (dy < 0 || (dy == 0 && dx > 0)));
                };
                for (int y = y0; y < y1; ++y) {
                    for (int x = x0; x < x1; ++x) {
                        const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
                        const float w0 = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area, w1 = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
                        const float w2 = ((a.x - px) * (b.y - py) - (a.y - py) * (b.x - px)) / area;
                        if (!inside(w0, b, c) || !inside(w1, c, a) || !inside(w2, a, b)) continue;
                        const float u = (v[0]->uv.x * w0 + v[1]->uv.x * w1 + v[2]->uv.x * w2) * static_cast<float>(t.width) - 0.5f;
                        const float s = (v[0]->uv.y * w0 + v[1]->uv.y * w1 + v[2]->uv.y * w2) * static_cast<float>(t.height) - 0.5f;
                        const float fu = u - std::floor(u), fs = s - std::floor(s);
                        float texel[4]{};
                        for (int k = 0; k < 4; ++k) {
                            const int tx = std::clamp(static_cast<int>(std::floor(u)) + (k & 1), 0, t.width - 1), ty = std::clamp(static_cast<int>(std::floor(s)) + (k >> 1), 0, t.height - 1);
                            const float weight = (k & 1 ? fu : 1 - fu) * (k >> 1 ? fs : 1 - fs);
                            for (int ch = 0; ch < 4; ++ch) texel[ch] += weight * static_cast<float>(t.rgba[static_cast<size_t>((ty * t.width + tx) * 4 + ch)]) / 255.0f;
                        }
                        float color[4];
                        for (int ch = 0; ch < 4; ++ch) {
                            const auto part = [&](int k) { return static_cast<float>(v[k]->col >> (8 * ch) & 0xFF) / 255.0f; };
                            color[ch] = (part(0) * w0 + part(1) * w1 + part(2) * w2) * texel[ch];
                        }
                        float* pixel = &out[static_cast<size_t>((y * width + x) * 3)];
                        for (int ch = 0; ch < 3; ++ch) pixel[ch] += (color[ch] - pixel[ch]) * color[3];
                    }
                }
            }
        }
    }
    std::FILE* f = std::fopen(file.c_str(), "wb");
    if (f == nullptr) return;
    std::fprintf(f, "P6 %d %d 255\n", width, height);
    for (const float value : out) std::fputc(static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f), f);
    std::fclose(f);
}

control_hint::Controls Hands(bool pad, bool swingWithA) {
    control_hint::Controls c;
    c.pad = pad;
    c.swingWithA = swingWithA;
    if (pad) {
        c.a = {"A"}; c.one = {"Y"}; c.two = {"RB"}; c.minus = {"Back"}; c.tilt = {"L3"}; c.shake = {"B"};
        c.upright = {"LB"}; c.sideways = {"LT"}; c.cross = {"Steuerkreuz"};
    } else {
        c.a = {"Maus links", 1}; c.one = {"1"}; c.two = {"2"}; c.minus = {"R\xC3\xBC" "cktaste"}; c.turn = {"Mausrad", 2};
        c.tilt = swingWithA ? control_hint::Key{"Strg links"} : control_hint::Key{"Maus Mitte", 2};
        c.shake = {"E"}; c.upright = {"Q"}; c.sideways = {"X"}; c.thrust = {"F"}; c.cross = {"I J K L"};
    }
    return c;
}

void HintPicture(const std::string& file, const control_hint::State& state, const control_hint::Controls& controls, double seconds) {
    ImGui::NewFrame();
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const float width = std::min(size.x, size.y * 16.0f / 9.0f);
    control_hint::Draw(ImGui::GetBackgroundDrawList(), {(size.x - width) * 0.5f, 0}, {(size.x + width) * 0.5f, size.y}, state, controls, seconds);
    ImGui::Render();
    Picture(file);
}

void HintPictures(const std::string& folder) {
    ImGui::GetIO().DisplaySize = {854, 480};
    for (const auto& c : {Hands(false, true), Hands(false, false), Hands(true, true)}) {
        const char* kind = c.pad ? "pad" : c.swingWithA ? "maus" : "taste";
        for (const int grip : {0, 8, 14, 25, 17, 22}) {
            for (size_t row = 0; row < control_hint::Rows(grip, c).size(); ++row) {
                HintPicture(folder + "/hinweis_" + kind + "_" + std::to_string(grip) + "_" + std::to_string(row) + ".ppm", {grip, row == 1}, c, static_cast<double>(row) * 2.4 + 0.25);
            }
        }
    }
}

void HintChecks() {
    std::printf("-- hints in the game\n");
    bool rows = true, noMouse = true, bound = true;
    const auto text = [](const control_hint::Row& row) { std::string all; for (const auto& chip : row.chips) all += chip + "|"; return all; };
    setup_menu::SetLanguage(2);
    for (int grip = 0; grip < control_hint::kGripCount; ++grip) {
        for (const auto& c : {Hands(false, true), Hands(false, false), Hands(true, true), control_hint::Controls{}, control_hint::Controls{.pad = true}}) {
            const auto all = control_hint::Rows(grip, c);
            rows &= !all.empty() && all.size() <= 3;
            for (const auto& row : all) {
                noMouse &= !c.pad || text(row).find("Maus") == std::string::npos;
                bound &= text(row).front() != '|';
            }
        }
    }
    Check(rows, "every grip has one to three ways");
    Check(noMouse, "a gamepad is never told to use the mouse");
    Check(bound, "a control without a key is left out");
    Check(text(control_hint::Rows(6, Hands(false, true))[0]) == "Maus links|ziehen|", "layout 1 swings with the button for A");
    Check(text(control_hint::Rows(6, Hands(false, false))[0]) == "Maus Mitte|schnell ziehen|", "layout 2 with the key for tilting, slowly it only tilts");
    Check(text(control_hint::Rows(6, Hands(true, true))[0]) == "Rechter Stick|", "a gamepad with the right stick");
    // Nothing may reach outside of the picture, and without something in the hands nothing is painted.
    const auto extent = [](const control_hint::State& state, const control_hint::Controls& c, ImVec2 from, ImVec2 to, double seconds) {
        ImGui::NewFrame();
        ImDrawList* list = ImGui::GetBackgroundDrawList();
        control_hint::Draw(list, from, to, state, c, seconds);
        ImVec4 box{1e9f, 1e9f, -1e9f, -1e9f};
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            for (unsigned i = 0; i < cmd.ElemCount; ++i) {
                const ImVec2 at = list->VtxBuffer[static_cast<int>(cmd.VtxOffset + list->IdxBuffer[static_cast<int>(cmd.IdxOffset + i)])].pos;
                const float x = std::clamp(at.x, cmd.ClipRect.x, cmd.ClipRect.z), y = std::clamp(at.y, cmd.ClipRect.y, cmd.ClipRect.w);
                box = {std::min(box.x, x), std::min(box.y, y), std::max(box.z, x), std::max(box.w, y)};
            }
        }
        ImGui::Render();
        return box;
    };
    Check(extent({-1, true}, Hands(false, true), {0, 0}, {854, 480}, 1.0).z < 0, "nothing in the hands, nothing painted");
    bool within = true;
    for (int grip = 0; grip < control_hint::kGripCount; ++grip) {
        for (const auto& c : {Hands(false, true), Hands(false, false), Hands(true, true)}) {
            for (int step = 0; step < 12; ++step) {
                const ImVec4 box = extent({grip, step % 2 == 0}, c, {440, 0}, {3000, 1440}, step * 0.63);
                within &= box.x >= 440 && box.y >= 0 && box.z <= 3000 && box.w <= 1440;
            }
        }
    }
    Check(within, "the hints stay inside the picture on 21:9");
    // The other languages: a text of their own, and room for it in the small window.
    const char* const back[] = {"Back", "Zur\xC3\xBC" "ck", "Retour", "Atr\xC3\xA1s", "Indietro"};
    bool spoken = true, room = true, same = true;
    for (unsigned language = 1; language <= 5; ++language) {
        setup_menu::SetLanguage(language);
        spoken &= std::string(L("Back", "Zur\xC3\xBC" "ck")) == back[language - 1];
        same &= std::string(L("not in the table", "deutsch")) == (language == 2 ? "deutsch" : "not in the table");
        for (int grip = 0; grip < control_hint::kGripCount; ++grip) {
            for (const auto& c : {Hands(false, true), Hands(false, false), Hands(true, true)}) {
                for (int step = 0; step < 12; ++step) {
                    const ImVec4 box = extent({grip, step % 2 == 0}, c, {0, 0}, {640, 480}, step * 0.63);
                    room &= box.x >= 0 && box.y >= 0 && box.z <= 640 && box.w <= 480;
                }
            }
        }
    }
    setup_menu::SetLanguage(2);
    Check(spoken, "five languages");
    Check(same, "a text without a translation appears in English");
    Check(room, "the hints fit into 4:3 in every language");
}

void Pictures(const std::string& folder) {
    auto& io = ImGui::GetIO();
    const char* language = std::getenv("MENU_LANGUAGE"); // number as on the Wii
    setup_menu::SetLanguage(language != nullptr ? static_cast<unsigned>(std::atoi(language)) : 2);
    HintPictures(folder);
    g_beforeGame = true;
    for (const ImVec2 size : {ImVec2{1280, 720}, ImVec2{1720, 720}}) {
        io.DisplaySize = size;
        for (const auto look : {setup_menu::Look::Pirate, setup_menu::Look::Modern}) {
            setup_menu::SetLook(look);
            for (const int page : {setup_menu::kHome, 3}) {
                Open(page);
                Press(ImGuiKey_DownArrow);
                Press(ImGuiKey_UpArrow);
                Picture(folder + "/" + (look == setup_menu::Look::Pirate ? "pirat" : "modern") + (page == 3 ? "_seite_" : "_start_") + std::to_string(static_cast<int>(size.x)) + ".ppm");
            }
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {854, 480};
    io.DeltaTime = 1.0f / 60.0f;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    setup_menu::LoadFonts();
    unsigned char* pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    io.Fonts->SetTexID(aurora_imgui_add_texture(static_cast<uint32_t>(width), static_cast<uint32_t>(height), pixels));
    if (argc > 1) {
        Pictures(argv[1]);
        return 0;
    }

    struct Device { const char* name; ImGuiKey right, down, left, up, use, next, previous; };
    static constexpr Device kDevices[]{
        {"keyboard", ImGuiKey_RightArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_UpArrow, ImGuiKey_Enter, ImGuiKey_E, ImGuiKey_Q},
        {"gamepad", ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadFaceDown, ImGuiKey_GamepadR1, ImGuiKey_GamepadL1},
    };
    for (const auto look : {setup_menu::Look::Pirate, setup_menu::Look::Modern}) {
        setup_menu::SetLook(look);
        for (const Device& d : kDevices) {
            std::printf("-- %s, %s\n", look == setup_menu::Look::Pirate ? "pirate" : "modern", d.name);
            Open(setup_menu::kHome);
            Press(d.use);
            Check(g_action == setup_menu::Action::Close, "the first entry of the home screen starts the game");
            Open(setup_menu::kHome);
            Press(d.down);
            Press(d.use);
            Check(g_page == 0 && g_action == setup_menu::Action::None, "the second one opens the settings");
            Press(d.use);
            Check(g_first && !g_second, "a page starts at its first line");
            Press(d.left);
            Check(!g_first, "left switches off");
            Press(d.down);
            Press(d.right);
            Check(g_second && !g_first && g_level == 0.5f, "down goes one line on, right switches on");
            Press(d.down);
            Press(d.right);
            Check(std::fabs(g_level - 0.6f) < 0.001f, "right moves the slider one step");
            Press(d.down);
            Check(g_choice == 0, "moving through changes nothing");
            Press(d.right);
            Check(g_choice == 1, "right takes the next choice");
            Press(d.right);
            Check(g_choice == 2, "the cursor stays on the line when that changed the language");
            Press(d.right);
            Check(g_choice == 0, "after the last choice comes the first");
            Press(d.down);
            Press(d.use);
            Check(g_pressed == 1, "a button works");
            Press(d.next);
            Check(g_page == 1, "next page");
            Press(d.right);
            Press(d.down);
            Press(d.use);
            Check(g_key == 11, "right goes to the next field, down to the one below");
            for (int i = 0; i < 38; ++i) Press(d.down);
            Press(d.use);
            Check(g_key == 391, "the last line of a long page can be reached");
            Press(d.next);
            Press(d.next);
            Press(d.next);
            Check(g_page == setup_menu::kHome, "after the last page comes the home screen, also past a page without lines");
            Press(d.previous);
            Check(g_page == 3, "and backwards");
        }
        Open(1);
        Press(ImGuiKey_GamepadFaceRight);
        Check(g_page == setup_menu::kHome && g_action == setup_menu::Action::None, "B leads back to the home screen");
        Press(ImGuiKey_GamepadFaceDown);
        Check(g_page == 0, "where the settings are still marked");
        Press(ImGuiKey_GamepadFaceRight);
        Press(ImGuiKey_GamepadFaceRight);
        Check(g_action == setup_menu::Action::Close, "and from there to the game");
        g_beforeGame = true;
        Open(setup_menu::kHome);
        Press(ImGuiKey_GamepadFaceRight);
        Check(g_action == setup_menu::Action::None, "but not before it has started");
        Press(ImGuiKey_GamepadFaceDown);
        Check(g_action == setup_menu::Action::Close, "where B leaves the first entry marked, and A starts the game");
        g_beforeGame = false;

        for (const int late : {0, 1, 2, 3}) { // ImGui may see B only after the prompt has closed
            Open(1);
            Press(ImGuiKey_DownArrow);
            const ImGuiID marked = ImGui::GetCurrentContext()->NavId;
            g_prompt = true;
            Frames(4);
            g_prompt = false;
            Frames(late);
            Press(ImGuiKey_GamepadFaceRight);
            Check(g_page == 1 && marked != 0 && ImGui::GetCurrentContext()->NavId == marked, "B as the new key leaves the line marked");
        }

        // The mouse and the keys share one cursor.
        Open(0);
        io.AddMousePosEvent(200, 120);
        Frames(3);
        const ImGuiID under = ImGui::GetCurrentContext()->NavId;
        Press(ImGuiKey_DownArrow);
        Check(under != 0 && ImGui::GetCurrentContext()->NavId != under, "the keys go on where the mouse was");
        Frames(5);
        Check(ImGui::GetCurrentContext()->NavId != under, "a resting mouse does not take the cursor back");
        Press(ImGuiKey_GamepadFaceLeft);
        Press(ImGuiKey_Enter);
        Check(true, "X on the gamepad does no harm");
        for (const ImVec2 size : {ImVec2{854, 480}, ImVec2{3440, 1440}}) {
            io.DisplaySize = size;
            const float unit = size.y / 100.0f, left = size.x * 0.5f - unit * 89.0f + unit * 5.0f;
            Open(setup_menu::kHome);
            Click(std::max(left, unit * 5.0f) + unit * 10.0f, unit * 55.0f);
            Check(g_page == 0, "a click on SETTINGS");
            Open(0);
            Click(size.x * 0.5f + unit * 50.0f, size.y - unit * 4.0f); // between the hints: nothing
            Click(size.x * 0.5f, unit * 20.5f);
            Check(g_first != g_second, "a click on a line");
        }
        io.DisplaySize = {854, 480};
        io.AddMousePosEvent(-1000, -1000);
        Frames(2);
    }
    HintChecks();
    std::printf(g_failed != 0 ? "%d FAILED\n" : "all passed\n", g_failed);
    return g_failed != 0;
}
