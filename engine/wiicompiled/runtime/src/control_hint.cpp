#include "control_hint.h"

#include "setup_menu.h"
#include "setup_menu_paint.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace control_hint {
namespace {
using setup_menu::L;
using setup_menu::paint::Board;
using setup_menu::paint::Parchment;

constexpr ImU32 kInk = IM_COL32(24, 16, 10, 255), kWhite = IM_COL32(246, 246, 242, 255), kGrey = IM_COL32(188, 190, 190, 255);
constexpr ImU32 kLit = IM_COL32(255, 158, 34, 255), kLight = IM_COL32(250, 238, 212, 255), kBrown = IM_COL32(62, 34, 14, 255);
constexpr ImU32 kWood = IM_COL32(104, 66, 36, 255), kArrow = IM_COL32(196, 44, 20, 255);
constexpr float kPi = std::numbers::pi_v<float>;
constexpr double kRowSeconds = 2.4; // so long each way is shown

enum class Hold { Point, Upright, Aside, Low, Across, Cross, Ear };

// Read off the figure of the game, all 26 seen in 3/0.
Hold HoldOf(int grip) {
    switch (grip) {
    case 6: case 7: case 8: case 10: case 11: case 23: return Hold::Upright;
    case 9: case 12: case 13: case 14: case 15: case 19: case 21: return Hold::Aside;
    case 5: case 24: return Hold::Low;
    case 18: case 20: case 25: return Hold::Across;
    case 16: case 17: return Hold::Cross;
    case 22: return Hold::Ear;
    default: return Hold::Point;
    }
}
int CueOf(int grip) { return grip == 8 || grip == 15 ? 1 : grip == 1 || grip == 14 ? -1 : 0; } // LOS! and HALT!

ImVec2 operator+(ImVec2 a, ImVec2 b) { return {a.x + b.x, a.y + b.y}; }

float Width(float size, const char* text, bool title = false) {
    return setup_menu::BookFont(size, title)->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
}

void Text(ImDrawList* list, ImVec2 at, float size, ImU32 color, const char* text, bool title = false) {
    list->AddText(setup_menu::BookFont(size, title), size, at, color, text);
}

// White letters with a dark edge, as on the signs of the game.
void Outlined(ImDrawList* list, ImVec2 at, float size, ImU32 color, ImU32 edge, float thick, const char* text, bool title) {
    for (int i = 0; i < 12; ++i) {
        const float angle = kPi * static_cast<float>(i) / 6.0f;
        Text(list, at + ImVec2{std::cos(angle) * thick, std::sin(angle) * thick}, size, edge, text, title);
    }
    Text(list, at, size, color, text, title);
}

// Key caps with a plus between them. Returns the width; list may be null to only measure.
float Chips(ImDrawList* list, ImVec2 at, float size, const std::vector<std::string>& chips, ImU32 plus = kInk) {
    float x = at.x;
    for (size_t i = 0; i < chips.size(); ++i) {
        if (i != 0) {
            if (list != nullptr) Text(list, {x + size * 0.18f, at.y}, size, plus, "+", true);
            x += size * 0.36f + Width(size, "+", true);
        }
        const float text = Width(size, chips[i].c_str()), wide = std::max(text + size * 0.7f, size * 1.4f);
        if (list != nullptr) {
            const ImVec2 min{x, at.y - size * 0.14f}, max{x + wide, at.y + size * 1.26f};
            list->AddRectFilled({min.x, min.y + size * 0.12f}, {max.x, max.y + size * 0.12f}, kInk, size * 0.3f);
            list->AddRectFilled(min, max, kWhite, size * 0.3f);
            list->AddRect(min, max, kInk, size * 0.3f, 0, std::max(1.0f, size * 0.09f));
            Text(list, {x + (wide - text) * 0.5f, at.y}, size, kInk, chips[i].c_str());
        }
        x += wide;
    }
    return x - at.x;
}

void Arrow(ImDrawList* list, ImVec2 from, ImVec2 to, float thick) {
    const float length = std::hypot(to.x - from.x, to.y - from.y);
    if (length < 1.0f) return;
    const ImVec2 d{(to.x - from.x) / length, (to.y - from.y) / length};
    const auto draw = [&](ImU32 color, float t, float more) {
        const ImVec2 neck{to.x - d.x * thick * 2.2f, to.y - d.y * thick * 2.2f};
        const float w = thick * 1.7f + more;
        list->AddLine({from.x - d.x * more, from.y - d.y * more}, neck, color, t);
        list->AddTriangleFilled({to.x + d.x * more * 1.6f, to.y + d.y * more * 1.6f}, {neck.x - d.y * w - d.x * more, neck.y + d.x * w - d.y * more},
                                {neck.x + d.y * w - d.x * more, neck.y - d.x * w - d.y * more}, color);
    };
    draw(kInk, thick * 1.9f, thick * 0.45f);
    draw(kArrow, thick, 0.0f);
}

void Curl(ImDrawList* list, ImVec2 center, float radius, float start, float end, float thick) {
    list->PathArcTo(center, radius, start, end, 24);
    list->PathStroke(kInk, 0, thick * 1.9f);
    list->PathArcTo(center, radius, start, end, 24);
    list->PathStroke(kArrow, 0, thick);
    const float turn = end > start ? 1.0f : -1.0f;
    const ImVec2 tip{center.x + std::cos(end) * radius, center.y + std::sin(end) * radius}, d{-std::sin(end) * turn, std::cos(end) * turn};
    Arrow(list, tip, {tip.x + d.x * thick * 3.0f, tip.y + d.y * thick * 3.0f}, thick);
}

// button: 1 left, 2 wheel, 3 right is lit.
void Mouse(ImDrawList* list, ImVec2 center, float height, int button) {
    const float w = height * 0.32f, h = height * 0.5f, line = std::max(1.5f, height * 0.035f), round = w * 0.95f;
    const ImVec2 min{center.x - w, center.y - h}, max{center.x + w, center.y + h};
    list->AddBezierCubic({center.x, min.y}, {center.x, min.y - h * 0.4f}, {center.x + w, min.y - h * 0.15f}, {center.x + w * 1.1f, min.y - h * 0.5f}, kInk, line * 1.4f);
    list->AddRectFilled({min.x + line, min.y + line * 2.0f}, {max.x + line, max.y + line * 2.0f}, IM_COL32(0, 0, 0, 90), round);
    list->AddRectFilled(min, max, kWhite, round);
    list->AddRectFilled({min.x, center.y + h * 0.35f}, max, kGrey, round, ImDrawFlags_RoundCornersBottom);
    const float split = center.y - h * 0.12f;
    if (button == 1) list->AddRectFilled(min, {center.x, split}, kLit, round, ImDrawFlags_RoundCornersTopLeft);
    if (button == 3) list->AddRectFilled({center.x, min.y}, {max.x, split}, kLit, round, ImDrawFlags_RoundCornersTopRight);
    list->AddLine({min.x, split}, {max.x, split}, kInk, line);
    list->AddLine({center.x, min.y}, {center.x, split}, kInk, line);
    const ImVec2 wheelMin{center.x - w * 0.17f, center.y - h * 0.72f}, wheelMax{center.x + w * 0.17f, center.y - h * 0.3f};
    list->AddRectFilled(wheelMin, wheelMax, button == 2 ? kLit : kGrey, w * 0.17f);
    list->AddRect(wheelMin, wheelMax, kInk, w * 0.17f, 0, line);
    list->AddRect(min, max, kInk, round, 0, line * 1.6f);
}

// The sticks lean by left and right (-1 to 1); lit marks the button for A.
void Gamepad(ImDrawList* list, ImVec2 center, float height, ImVec2 left, ImVec2 right, bool lit) {
    const float s = height * 0.5f, line = std::max(1.5f, height * 0.035f);
    const auto body = [&](ImU32 color, float more, ImVec2 off) {
        const ImVec2 c = center + off;
        list->AddCircleFilled({c.x - s * 0.95f, c.y + s * 0.42f}, s * 0.42f + more, color, 32);
        list->AddCircleFilled({c.x + s * 0.95f, c.y + s * 0.42f}, s * 0.42f + more, color, 32);
        list->AddRectFilled({c.x - s * 1.25f - more, c.y - s * 0.6f - more}, {c.x + s * 1.25f + more, c.y + s * 0.42f + more}, color, s * 0.5f + more);
    };
    for (const float side : {-1.0f, 1.0f}) {
        list->AddRectFilled({center.x + side * s * 0.8f - s * 0.28f, center.y - s * 0.82f}, {center.x + side * s * 0.8f + s * 0.28f, center.y - s * 0.4f}, kInk, s * 0.14f);
    }
    body(IM_COL32(0, 0, 0, 90), line, {line, line * 2.0f});
    body(kInk, line * 1.4f, {});
    body(kWhite, 0.0f, {});
    const auto stick = [&](ImVec2 at, ImVec2 lean) {
        const float r = s * 0.27f;
        const bool used = std::hypot(lean.x, lean.y) > 0.05f;
        list->AddCircleFilled(at, r, kGrey, 24);
        list->AddCircle(at, r, kInk, 24, line);
        const ImVec2 top{at.x + lean.x * r * 0.75f, at.y + lean.y * r * 0.75f};
        list->AddCircleFilled(top, r * 0.68f, used ? kLit : IM_COL32(92, 94, 96, 255), 24);
        list->AddCircle(top, r * 0.68f, kInk, 24, line);
    };
    stick({center.x - s * 0.8f, center.y - s * 0.15f}, left);
    stick({center.x + s * 0.36f, center.y + s * 0.2f}, right);
    const ImVec2 cross{center.x - s * 0.36f, center.y + s * 0.2f};
    list->AddRectFilled({cross.x - s * 0.21f, cross.y - s * 0.075f}, {cross.x + s * 0.21f, cross.y + s * 0.075f}, kInk);
    list->AddRectFilled({cross.x - s * 0.075f, cross.y - s * 0.21f}, {cross.x + s * 0.075f, cross.y + s * 0.21f}, kInk);
    const ImVec2 buttons{center.x + s * 0.8f, center.y - s * 0.15f};
    for (int i = 0; i < 4; ++i) {
        const float angle = kPi * 0.5f * static_cast<float>(i);
        const ImVec2 at{buttons.x + std::cos(angle) * s * 0.2f, buttons.y + std::sin(angle) * s * 0.2f};
        list->AddCircleFilled(at, s * 0.1f, i == 1 && lit ? kLit : kGrey, 16);
        list->AddCircle(at, s * 0.1f, kInk, 16, line * 0.8f);
    }
}

void KeyCap(ImDrawList* list, ImVec2 center, float height, const std::string& label, bool down) {
    float size = height * 0.42f;
    const float limit = height * 2.0f, measured = Width(size, label.c_str());
    if (measured > limit) size *= limit / measured;
    const float w = std::max(height, Width(size, label.c_str()) + height * 0.5f) * 0.5f, h = height * 0.5f, line = std::max(1.5f, height * 0.05f);
    const float sink = down ? height * 0.1f : 0.0f;
    list->AddRectFilled({center.x - w, center.y - h + height * 0.14f}, {center.x + w, center.y + h + height * 0.14f}, kInk, height * 0.2f);
    list->AddRectFilled({center.x - w, center.y - h + sink}, {center.x + w, center.y + h + sink}, down ? kLit : kWhite, height * 0.2f);
    list->AddRect({center.x - w, center.y - h + sink}, {center.x + w, center.y + h + sink}, kInk, height * 0.2f, 0, line);
    Text(list, {center.x - Width(size, label.c_str()) * 0.5f, center.y - size * 0.56f + sink}, size, kInk, label.c_str());
}

// The device doing what the row says, in a box of this size around the center.
void Picture(ImDrawList* list, ImVec2 center, ImVec2 box, const Row& row, bool pad, float t) {
    const float size = std::min(box.y, box.x * (pad ? 0.62f : 0.8f)), thick = size * 0.045f;
    const float wave = std::sin(t * 5.0f), beat = std::fmod(t, 0.8f) < 0.4f ? 1.0f : 0.0f;
    // Only a key is needed: nothing moves but that key.
    const bool still = row.motion == Motion::Press || row.motion == Motion::Shake || row.motion == Motion::Upright || row.motion == Motion::Sideways ||
                       row.motion == Motion::Cross || (row.motion == Motion::Thrust && !pad) ||
                       (row.motion == Motion::Turn && !pad && row.held.mouse == 0);
    if (still && !(row.motion == Motion::Press && (pad || row.held.mouse != 0))) {
        const bool holds = row.motion == Motion::Upright || row.motion == Motion::Sideways;
        KeyCap(list, center, size * 0.55f, row.held.label, holds || beat > 0);
        return;
    }
    // A key that is held meanwhile stands beside the device.
    const bool beside = !row.held.label.empty() && row.held.mouse == 0 && row.motion != Motion::Press && row.motion != Motion::Point && row.motion != Motion::Turn;
    ImVec2 at = center;
    float device = size * (pad ? 0.62f : 0.7f);
    if (beside) {
        const float cap = size * 0.26f;
        KeyCap(list, {center.x, center.y - size * 0.42f}, cap, row.held.label, true);
        at.y += size * 0.14f;
        device *= 0.82f;
    }
    ImVec2 way{}; // -1 to 1
    switch (row.motion) {
    case Motion::Point: way = {std::sin(t * 2.2f), std::sin(t * 3.1f) * 0.5f}; break;
    case Motion::Swing: way = {0, wave}; break;
    case Motion::Thrust: way = {0, -std::max(0.0f, wave)}; break;
    case Motion::Ear: way = {0, std::min(1.0f, std::fmod(t, 1.6f) * 1.6f)}; break;
    case Motion::Crank: way = {std::cos(t * 5.0f), std::sin(t * 5.0f)}; break;
    case Motion::Turn: way = {pad ? wave : 0.0f, 0}; break;
    default: break;
    }
    if (pad) {
        const bool right = row.motion == Motion::Swing || row.motion == Motion::Thrust;
        Gamepad(list, at, device, right ? ImVec2{} : way, right ? way : ImVec2{}, row.motion == Motion::Press && beat > 0);
        const ImVec2 stick = right ? ImVec2{at.x + device * 0.18f, at.y + device * 0.1f} : ImVec2{at.x - device * 0.4f, at.y - device * 0.075f};
        if (row.motion == Motion::Crank) Curl(list, stick, device * 0.24f, t * 5.0f - 4.4f, t * 5.0f - 0.6f, thick * 0.7f);
        return;
    }
    const float reach = size * 0.11f;
    const int lit = row.motion == Motion::Press ? (beat > 0 ? row.held.mouse : 0) : row.motion == Motion::Turn ? 2 : row.motion == Motion::Point ? 0 : row.held.mouse;
    const ImVec2 mouse{at.x + way.x * reach * 1.4f, at.y + way.y * reach};
    Mouse(list, mouse, device, lit);
    const float side = device * 0.62f;
    if (row.motion == Motion::Swing) {
        Arrow(list, {at.x + side, at.y}, {at.x + side, at.y - device * 0.45f}, thick);
        Arrow(list, {at.x + side, at.y}, {at.x + side, at.y + device * 0.45f}, thick);
    } else if (row.motion == Motion::Ear) {
        Arrow(list, {at.x + side, at.y - device * 0.35f}, {at.x + side, at.y + device * 0.4f}, thick);
    } else if (row.motion == Motion::Turn) {
        const ImVec2 wheel{mouse.x, mouse.y - device * 0.26f};
        Arrow(list, wheel, {wheel.x, wheel.y + (wave > 0 ? 1.0f : -1.0f) * device * 0.34f}, thick);
    } else if (row.motion == Motion::Crank) {
        Curl(list, at, device * 0.68f, t * 5.0f - 4.4f, t * 5.0f - 0.9f, thick);
    }
}

void Cue(ImDrawList* list, ImVec2 center, float size, int cue, float t) {
    if (cue == 0) return;
    const char* text = cue > 0 ? L("GO!", "LOS!") : L("STOP!", "HALT!");
    if (cue > 0) size *= 1.0f + 0.06f * std::sin(t * 9.0f);
    const float width = Width(size, text, true);
    const ImVec2 at{center.x - width * 0.5f, center.y - size * 0.6f};
    Outlined(list, at, size, kWhite, kInk, size * 0.13f, text, true);
    Outlined(list, at, size, cue > 0 ? IM_COL32(255, 122, 16, 255) : IM_COL32(28, 104, 232, 255), kWhite, size * 0.06f, text, true);
}

void DrawSmall(ImDrawList* list, ImVec2 min, float width, float height, const State& state, const std::vector<Row>& rows, const Controls& controls, double seconds) {
    const float u = height / 100.0f, t = static_cast<float>(std::fmod(seconds, 3600.0));
    const Row& row = rows[static_cast<size_t>(seconds / kRowSeconds) % rows.size()];
    // Covers the figure, its wheel and the two signs below it.
    const ImVec2 card{min.x + width * 0.722f, min.y + u * 0.6f}, end{min.x + width * 0.996f, min.y + u * 32.0f};
    Parchment(list, card, end, u, 41);
    Picture(list, {(card.x + end.x) * 0.5f, (card.y + end.y) * 0.5f}, {end.x - card.x - u * 5.0f, end.y - card.y - u * 5.0f}, row, controls.pad, t);
    Cue(list, {(card.x + end.x) * 0.5f, end.y - u * 5.5f}, u * 9.0f, CueOf(state.grip), t);
    const float inner = end.x - card.x - u * 5.0f;
    Board(list, {card.x + u * 0.5f, min.y + u * 31.0f}, {end.x, min.y + u * 39.5f}, 11, kWood, false);
    float size = u * 3.7f;
    size = std::min(size, size * inner / Chips(nullptr, {}, size, row.chips));
    Chips(list, {(card.x + end.x - Chips(nullptr, {}, size, row.chips)) * 0.5f, min.y + u * 35.2f - size * 0.6f}, size, row.chips, kLight);
    Board(list, {card.x, min.y + u * 39.0f}, {end.x - u * 0.6f, min.y + u * 46.6f}, 12, kWood, false);
    size = u * 4.0f;
    size = std::min(size, size * inner / Width(size, row.text));
    Outlined(list, {(card.x + end.x - Width(size, row.text)) * 0.5f, min.y + u * 42.7f - size * 0.62f}, size, kLight, kInk, size * 0.06f, row.text, false);
    if (controls.minus.label.empty()) return;
    // MINUS opens the large picture.
    const std::vector<std::string> chip{controls.minus.label};
    const char* help = L("Help", "Hilfe");
    size = u * 2.9f;
    const float chips = Chips(nullptr, {}, size, chip), total = chips + size * 0.5f + Width(size, help);
    const ImVec2 at{end.x - total - u * 2.6f, min.y + u * 48.4f};
    Board(list, {at.x - u * 2.0f, min.y + u * 46.2f}, {end.x - u * 0.2f, min.y + u * 53.0f}, 13, kWood, false);
    Chips(list, at, size, chip);
    Outlined(list, {at.x + chips + size * 0.5f, at.y}, size, kLight, kInk, size * 0.06f, help, false);
}

void DrawBig(ImDrawList* list, ImVec2 min, float width, float height, const std::vector<Row>& rows, const Controls& controls, double seconds) {
    const float u = height / 100.0f, t = static_cast<float>(std::fmod(seconds, 3600.0));
    const size_t now = static_cast<size_t>(seconds / kRowSeconds) % rows.size();
    // Covers the banner and the hand of the game, and ends under the small one.
    const float right = min.x + width * 0.735f, half = std::min(width * 0.35f, std::max(u * 64.0f, width * 0.27f)), middle = right - half;
    const ImVec2 card{middle - half, min.y + u * 17.0f}, end{middle + half, min.y + u * 99.8f};
    Parchment(list, card, end, u * 1.4f, 43);
    Board(list, {middle - half * 0.96f, min.y + u * 8.5f}, {middle + half * 0.96f, min.y + u * 24.0f}, 14, IM_COL32(150, 98, 46, 255), true);
    const char* title = controls.pad ? L("Your controls: gamepad", "Deine Steuerung: Gamepad") : L("Your controls: mouse", "Deine Steuerung: Maus");
    const float titleSize = u * 6.4f;
    Outlined(list, {middle - Width(titleSize, title, true) * 0.5f, min.y + u * 12.2f}, titleSize, kLight, kInk, titleSize * 0.07f, title, true);
    const float left = card.x + half * 0.84f; // the picture is left of this
    Picture(list, {(card.x + left) * 0.5f + u, min.y + u * 54.0f}, {left - card.x - u * 5.0f, u * 46.0f}, rows[now], controls.pad, t);
    const float line = std::min(u * 17.0f, u * 56.0f / static_cast<float>(rows.size()));
    const float top = min.y + u * 54.5f - line * static_cast<float>(rows.size()) * 0.5f, room = end.x - left - u * 7.0f;
    for (size_t i = 0; i < rows.size(); ++i) {
        const float y = top + line * static_cast<float>(i);
        if (i == now) list->AddRectFilled({left - u * 0.5f, y}, {end.x - u * 3.5f, y + line - u}, IM_COL32(178, 112, 40, 80), u);
        float size = u * 4.3f;
        size = std::min(size, size * room / Chips(nullptr, {}, size, rows[i].chips));
        const float text = std::min(u * 4.5f, u * 4.5f * room / Width(u * 4.5f, rows[i].text));
        Text(list, {left + u, y + line * 0.5f - u * 6.6f}, text, i == now ? IM_COL32(120, 18, 8, 255) : kBrown, rows[i].text, true);
        Chips(list, {left + u, y + line * 0.5f - u * 0.2f}, size, rows[i].chips);
    }
    const std::vector<std::string> chip{controls.a.label};
    const float size = u * 4.2f, chips = Chips(nullptr, {}, size, chip);
    const char* next = L("Continue", "Weiter");
    const float at = middle - (chips + size * 0.5f + Width(size, next, true)) * 0.5f;
    Chips(list, {at, min.y + u * 86.6f}, size, chip);
    Text(list, {at + chips + size * 0.5f, min.y + u * 86.6f}, size, kBrown, next, true);
}

} // namespace

std::vector<Row> Rows(int grip, const Controls& c) {
    std::vector<Row> rows;
    const std::string moved = c.pad ? L("Left stick", "Linker Stick") : L("Mouse", "Maus");
    const auto key = [&](Motion motion, const Key& held, const char* text) {
        if (!held.label.empty()) rows.push_back({motion, held, {held.label}, text});
    };
    const auto with = [&](Motion motion, const Key& held, const std::string& chip, const char* text) {
        if (!held.label.empty()) rows.push_back({motion, held, {held.label, chip}, text});
    };
    const auto swing = [&](const char* text) {
        if (c.pad) rows.push_back({Motion::Swing, {}, {L("Right stick", "Rechter Stick")}, text});
        else with(Motion::Swing, c.swingWithA ? c.a : c.tilt, c.swingWithA ? L("pull", "ziehen") : L("pull fast", "schnell ziehen"), text);
    };
    const auto turn = [&](const char* text) {
        if (c.pad) with(Motion::Turn, c.tilt, moved, text);
        else key(Motion::Turn, c.turn, text);
    };
    switch (HoldOf(grip)) {
    case Hold::Point:
        rows.push_back({Motion::Point, {}, {moved}, L("Point", "Zeigen")});
        key(Motion::Press, c.a, L("Press A", "A dr\xC3\xBC" "cken"));
        turn(L("Turn", "Drehen"));
        break;
    case Hold::Upright:
        swing(L("Swing", "Schwingen"));
        key(Motion::Shake, c.shake, L("Shake", "Sch\xC3\xBCtteln"));
        key(Motion::Upright, c.upright, L("Hold upright", "Aufrecht halten"));
        break;
    case Hold::Aside:
        swing(L("Swing", "Schwingen"));
        if (c.pad) rows.push_back({Motion::Thrust, {}, {L("Right stick up", "Rechter Stick hoch")}, L("Push forward", "Nach vorn sto\xC3\x9F" "en")});
        else key(Motion::Thrust, c.thrust, L("Push forward", "Nach vorn sto\xC3\x9F" "en"));
        turn(L("Turn", "Drehen"));
        break;
    case Hold::Low:
        swing(L("Up and down", "Hoch und runter"));
        key(Motion::Shake, c.shake, L("Shake", "Sch\xC3\xBCtteln"));
        break;
    case Hold::Across:
        key(Motion::Sideways, c.sideways, L("Hold sideways", "Quer halten"));
        swing(L("and swing", "und dazu schwingen"));
        with(Motion::Crank, c.sideways, c.pad ? L("circle left stick", "Linker Stick im Kreis") : L("mouse in circles", "Maus im Kreis"), L("Crank", "Kurbeln"));
        break;
    case Hold::Cross:
        key(Motion::Cross, c.cross, L("Control Pad", "Steuerkreuz"));
        key(Motion::Cross, c.one, L("Button 1", "Taste 1"));
        key(Motion::Cross, c.two, L("Button 2", "Taste 2"));
        break;
    case Hold::Ear:
        with(Motion::Ear, c.tilt, c.pad ? L("Left stick down", "Linker Stick runter") : L("mouse down", "Maus runter"), L("Hold to the ear", "Ans Ohr halten"));
        break;
    }
    if (rows.empty()) rows.push_back({Motion::Point, {}, {moved}, L("Point", "Zeigen")});
    return rows;
}

void Draw(ImDrawList* list, ImVec2 min, ImVec2 max, const State& state, const Controls& controls, double seconds) {
    if (state.grip < 0) return;
    const std::vector<Row> rows = Rows(state.grip, controls);
    const float width = max.x - min.x, height = max.y - min.y;
    list->PushClipRect(min, max); // nothing on the black bars
    if (state.big) DrawBig(list, min, width, height, rows, controls, seconds);
    DrawSmall(list, min, width, height, state, rows, controls, seconds);
    list->PopClipRect();
}

} // namespace control_hint
