#pragma once

#include <imgui.h>

#include <span>
#include <string>

// The setup menu: a home screen with the title logo, PLAY and the state of things, and one page of settings per tab.
// Layout and handling are the same for every look; a look only decides how things are painted. Pictures come from the
// user's own disc at run time. The settings themselves live in settings_overlay.cpp.
namespace setup_menu {

enum class Look { Pirate, Modern };
void SetLook(Look look);
Look CurrentLook();

// The language of the menu by its number on the Wii: 2 German, 3 French, 4 Spanish, 5 Italian, anything else English.
// French, Italian and Spanish come from menu_texts.inc.
void SetLanguage(unsigned language);
const char* L(const char* english, const char* german);

struct Page {
    const char* english;
    const char* german;
    void (*draw)();
};
constexpr int kHome = -1; // instead of the number of a page

enum class Action { None, Close, Quit };

// Adds the menu fonts. Call once, before the first ImGui frame.
void LoadFonts();
// The font of the pirate look that fits this size, for what is painted over the game.
ImFont* BookFont(float size, bool title);
// Menu colours, fonts and sizes for everything drawn while an instance lives.
class Theme {
public:
    Theme();
    ~Theme();
    Theme(const Theme&) = delete;
    Theme& operator=(const Theme&) = delete;

private:
    float m_fontScale;
};

// Shaders built so far, for a progress bar. Nothing is shown when done == total.
struct Progress {
    unsigned done = 0, total = 0;
};
struct Status {
    std::string name, value;
};
// Draws one frame. "justOpened" puts the cursor on the first entry, "beforeGame" makes that entry PLAY and paints a
// picture behind the menu, because the game has none yet.
Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool beforeGame, Progress shaders, std::span<const Status> status);

// One line of a page each: the name on the left, the control on the right. Exactly one line is marked, by the device
// used last. Left and right change it, Enter or a click too.
void Section(const char* title);
bool Toggle(const char* label, bool* value);
bool Slider(const char* label, int* value, int low, int high, int step, const char* format);
bool Slider(const char* label, float* value, float low, float high, float step, const char* format);
bool Choice(const char* label, int* index, std::span<const char* const> names);
bool Button(const char* label, const char* caption);
// Several buttons in one line. Returns the one that was used or -1.
int Keys(const char* label, std::span<const std::string> captions);
void Info(const char* label, const char* value);
void Note(const char* text);
// Explains the line above it, shown below the page while that line is marked.
void Help(const char* text);

// Title logo while the game itself has no picture yet.
void DrawStartScreen(Progress shaders);

} // namespace setup_menu
