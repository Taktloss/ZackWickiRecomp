#pragma once

// How the looks of the setup menu paint wood, parchment and text. Only used by setup_menu.cpp.

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace setup_menu::paint {

inline ImU32 Fade(ImU32 color, float alpha) {
    const auto a = static_cast<ImU32>(static_cast<float>(color >> IM_COL32_A_SHIFT & 0xFF) * std::clamp(alpha, 0.0f, 1.0f));
    return (color & ~IM_COL32_A_MASK) | a << IM_COL32_A_SHIFT;
}

// The same "random" numbers every frame, so nothing trembles.
class Dice {
public:
    explicit Dice(uint32_t seed) : m_state(seed * 2654435761u + 12345u) {}
    float operator()(float low, float high) {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 17;
        m_state ^= m_state << 5;
        return low + (high - low) * static_cast<float>(m_state & 0xFFFF) / 65535.0f;
    }

private:
    uint32_t m_state;
};

// Text with extra room between the letters. Returns its width; list may be null to only measure.
inline float Text(ImDrawList* list, ImFont* font, float size, ImVec2 at, ImU32 color, const char* text, float spacing = 0.0f) {
    float x = at.x;
    while (*text != 0) {
        unsigned int letter = 0;
        const int bytes = ImTextCharFromUtf8(&letter, text, nullptr);
        if (bytes <= 0) break;
        const float width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text, text + bytes).x;
        if (list != nullptr) list->AddText(font, size, {x, at.y}, color, text, text + bytes);
        x += width + spacing;
        text += bytes;
    }
    return std::max(0.0f, x - at.x - spacing);
}

// Outline of a sheet whose edges are not quite straight. "rough" is how far they go in, "step" how often.
inline std::vector<ImVec2> Ragged(ImVec2 min, ImVec2 max, float rough, float step, uint32_t seed, bool sidesOnly = false) {
    Dice dice(seed);
    std::vector<ImVec2> points;
    const auto edge = [&](ImVec2 from, ImVec2 to, ImVec2 inward, float amount) {
        const float length = std::hypot(to.x - from.x, to.y - from.y);
        const int parts = std::max(1, static_cast<int>(length / step));
        for (int i = 0; i < parts; ++i) {
            const float t = (static_cast<float>(i) + (i == 0 ? 0.0f : dice(-0.25f, 0.25f))) / static_cast<float>(parts);
            const float in = dice(0.0f, amount);
            points.push_back({from.x + (to.x - from.x) * t + inward.x * in, from.y + (to.y - from.y) * t + inward.y * in});
        }
    };
    const float flat = sidesOnly ? rough * 0.25f : rough;
    edge(min, {max.x, min.y}, {0, 1}, flat);
    edge({max.x, min.y}, max, {-1, 0}, rough);
    edge(max, {min.x, max.y}, {0, -1}, flat);
    edge({min.x, max.y}, min, {1, 0}, rough);
    return points;
}

inline void Fill(ImDrawList* list, const std::vector<ImVec2>& points, ImU32 color, ImVec2 offset = {}) {
    std::vector<ImVec2> moved(points);
    for (ImVec2& p : moved) p = {p.x + offset.x, p.y + offset.y};
    list->AddConcavePolyFilled(moved.data(), static_cast<int>(moved.size()), color);
}

inline void Outline(ImDrawList* list, const std::vector<ImVec2>& points, ImU32 color, float thickness) {
    list->AddPolyline(points.data(), static_cast<int>(points.size()), color, ImDrawFlags_Closed, thickness);
}

inline void Nail(ImDrawList* list, ImVec2 at, float radius) {
    list->AddCircleFilled({at.x + radius * 0.25f, at.y + radius * 0.35f}, radius, IM_COL32(0, 0, 0, 110));
    list->AddCircleFilled(at, radius, IM_COL32(74, 66, 60, 255));
    list->AddCircleFilled({at.x - radius * 0.25f, at.y - radius * 0.3f}, radius * 0.45f, IM_COL32(176, 164, 146, 255));
}

// A wooden board lying from left to right.
inline void Board(ImDrawList* list, ImVec2 min, ImVec2 max, uint32_t seed, ImU32 wood, bool nails) {
    const float height = max.y - min.y;
    const auto shape = Ragged(min, max, height * 0.16f, height * 0.3f, seed, true);
    Fill(list, shape, IM_COL32(0, 0, 0, 90), {height * 0.05f, height * 0.09f});
    Fill(list, shape, wood);
    Dice dice(seed + 77);
    const float inset = height * 0.2f;
    list->PushClipRect({min.x + inset * 0.8f, min.y + height * 0.05f}, {max.x - inset * 0.8f, max.y - height * 0.05f}, true);
    for (int i = 0; i < 7; ++i) { // grain
        const float y = min.y + height * (0.1f + 0.8f * (static_cast<float>(i) + dice(0.1f, 0.9f)) / 7.0f);
        const float x0 = min.x + dice(0.0f, 0.3f) * (max.x - min.x), x1 = max.x - dice(0.0f, 0.3f) * (max.x - min.x), bend = height * 0.07f;
        list->AddBezierCubic({x0, y}, {x0 + (x1 - x0) * 0.3f, y + dice(-bend, bend)}, {x0 + (x1 - x0) * 0.7f, y + dice(-bend, bend)}, {x1, y},
                             i % 2 == 0 ? IM_COL32(40, 18, 6, 80) : IM_COL32(255, 214, 150, 26), std::max(1.0f, height * 0.03f));
    }
    list->AddRectFilledMultiColor(min, {max.x, min.y + height * 0.35f}, IM_COL32(255, 225, 170, 46), IM_COL32(255, 225, 170, 46),
                                  IM_COL32(255, 225, 170, 0), IM_COL32(255, 225, 170, 0));
    list->AddRectFilledMultiColor({min.x, max.y - height * 0.4f}, max, IM_COL32(20, 8, 2, 0), IM_COL32(20, 8, 2, 0), IM_COL32(20, 8, 2, 100),
                                  IM_COL32(20, 8, 2, 100));
    list->PopClipRect();
    Outline(list, shape, IM_COL32(38, 18, 8, 255), std::max(1.0f, height * 0.035f));
    if (nails) {
        Nail(list, {min.x + height * 0.42f, (min.y + max.y) * 0.5f}, height * 0.075f);
        Nail(list, {max.x - height * 0.42f, (min.y + max.y) * 0.5f}, height * 0.075f);
    }
}

// A piece of an old chart: torn edges, darker towards them.
inline void Parchment(ImDrawList* list, ImVec2 min, ImVec2 max, float unit, uint32_t seed) {
    const auto shape = Ragged(min, max, unit * 0.9f, unit * 2.6f, seed);
    Fill(list, shape, IM_COL32(0, 0, 0, 120), {unit * 0.5f, unit * 0.7f});
    Fill(list, shape, IM_COL32(232, 208, 158, 255));
    for (int i = 0; i < 6; ++i) {
        const float in = unit * (0.9f + static_cast<float>(i) * 0.55f);
        list->AddRect({min.x + in, min.y + in}, {max.x - in, max.y - in}, IM_COL32(140, 86, 34, 34 - i * 5), unit * 2.0f, 0, unit * 1.3f);
    }
    Outline(list, shape, IM_COL32(104, 62, 24, 255), std::max(1.5f, unit * 0.28f));
}

} // namespace setup_menu::paint
