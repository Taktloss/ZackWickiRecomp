#pragma once

#include <span>

// The full-screen setup menu: title logo from the user's disc above the section list on the left, the
// selected section's settings on the right. Also shown before the game starts. The settings themselves live in settings_overlay.cpp.
namespace setup_menu {

struct Page {
    const char* title;
    void (*draw)();
};

enum class Action { None, Close, Quit };

// Adds the menu fonts. Call once, before the first ImGui frame.
void LoadFonts();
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
// Draws one frame. "justOpened" puts the keyboard/gamepad cursor on the first entry, "beforeGame" makes
// that entry PLAY and hides the (still empty) game picture.
Action Draw(std::span<const Page> pages, int& page, bool justOpened, bool beforeGame, Progress shaders);

// Title logo while the game itself has no picture yet.
void DrawStartScreen(Progress shaders);

} // namespace setup_menu
