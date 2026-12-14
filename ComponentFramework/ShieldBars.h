#pragma once
// ShieldBars: the health bar (top) and the shield bar (bottom) that wrap around the ship's shield.
//
// Shape (from Muntasir's Paint drawing): each bar is a crescent that is thick at the back (left), has a slanted back cut,
// arches over the shield and gets thin toward the front (right), where it ends in a small rounded tip.
// Both bars drain from the tip first. Every piece has a bright border and a dark inside, so the shape stays visible when it is empty.
//
// Two looks, pick one with kStyle:
//   0 = slanted pips (12 separate pieces). The default.
//   1 = fine blade (one smooth shape with 24 thin tick lines).
//
// All sizes are relative to the shield ellipse, so the bars follow the shield at any resolution.
#include "imgui.h"
#include <cmath>
#include <cfloat>
#include <cstdio>
#include <algorithm>

namespace ShieldBars {

constexpr int kStyle = 0;                 // 0 = pips, 1 = fine blade

// Pips
constexpr int   kPipCount = 12;
constexpr float kPipGap   = 0.012f;       // gap between pips (fraction of the bar length)
// Fine blade
constexpr int   kBladeTicks = 24;

// Shape numbers (angles in radians, sizes as a fraction of the shield radius)
struct Style {
    float back;      // how far the back end stops above or below the left side of the shield
    float tip;       // how far the front tip stops above or below the right side of the shield
    float gap;       // empty space between the shield and the bar
    float slant;     // how far the outer corner of a cut leans toward the back
    float wMax;      // thickness at the back end
    float wMin;      // thickness at the tip
    float wPow;      // how fast it gets thinner (bigger = stays thick longer)
};
constexpr Style kPipStyle   = { 0.50f, 0.30f, 0.10f, 0.10f, 0.17f, 0.07f, 1.2f };
constexpr Style kBladeStyle = { 0.55f, 0.30f, 0.10f, 0.11f, 0.20f, 0.035f, 1.3f };

inline const Style& CurrentStyle() { return kStyle == 0 ? kPipStyle : kBladeStyle; }

struct Frame {
    ImVec2 c;        // center of the shield on the screen
    float  rx, ry;   // shield radii in pixels
    bool   top;      // true = health bar (over the shield), false = shield bar (under it)
};

// Angle (screen, y down) of the point at position s (0 = back end, 1 = front tip)
inline float AngleAt(const Frame& f, const Style& st, float s) {
    const float pi = 3.14159265f;
    const float span = pi - st.back - st.tip;
    return f.top ? pi + st.back + s * span : pi - st.back - s * span;
}

inline float WidthAt(const Style& st, float s) {
    float k = std::min(1.0f, std::max(0.0f, s));
    return std::max(st.wMin, st.wMax * (1.0f - std::pow(k, st.wPow)));
}

// The inner and outer edge point of the bar at position s
inline void EdgePoints(const Frame& f, const Style& st, float s, ImVec2& inner, ImVec2& outer) {
    const float a  = AngleAt(f, st, s);
    const float ri = 1.0f + st.gap;
    const float ro = ri + WidthAt(st, s);
    const float ao = a - (f.top ? 1.0f : -1.0f) * st.slant;      // the outer edge leans toward the back
    inner = ImVec2(f.c.x + ri * f.rx * std::cos(a),  f.c.y + ri * f.ry * std::sin(a));
    outer = ImVec2(f.c.x + ro * f.rx * std::cos(ao), f.c.y + ro * f.ry * std::sin(ao));
}

constexpr int kMaxSamples = 64;

// Outline of the bar between s0 and s1. inset pulls both edges toward the middle (so a fill sits inside its border).
// Returns the number of points written to out (inner edge going forward, then outer edge coming back).
inline int BandPoints(const Frame& f, const Style& st, float s0, float s1, float inset, int n, ImVec2* out) {
    n = std::min(n, kMaxSamples - 1);
    ImVec2 outerPts[kMaxSamples];
    for (int k = 0; k <= n; k++) {
        const float s = s0 + (s1 - s0) * (float)k / (float)n;
        ImVec2 in, ou;
        EdgePoints(f, st, s, in, ou);
        const float w = std::sqrt((ou.x - in.x) * (ou.x - in.x) + (ou.y - in.y) * (ou.y - in.y));
        const float t = std::min(0.45f, inset / std::max(w, 0.001f));
        out[k]        = ImVec2(in.x + (ou.x - in.x) * t, in.y + (ou.y - in.y) * t);
        outerPts[k]   = ImVec2(ou.x - (ou.x - in.x) * t, ou.y - (ou.y - in.y) * t);
    }
    for (int k = 0; k <= n; k++) out[n + 1 + k] = outerPts[n - k];
    return 2 * (n + 1);
}

struct Colors { ImU32 fill; ImU32 border; };

inline Colors HealthColors(float frac) {
    if (frac > 0.6f) return { IM_COL32(63, 209, 111, 255), IM_COL32(184, 255, 208, 255) };
    if (frac > 0.3f) return { IM_COL32(232, 185, 35, 255), IM_COL32(255, 240, 160, 255) };
    return { IM_COL32(224, 69, 58, 255), IM_COL32(255, 176, 168, 255) };
}
inline Colors ShieldColors(bool offline) {
    if (offline) return { IM_COL32(150, 52, 48, 255), IM_COL32(255, 150, 140, 255) };    // the shield is off while the core is shut down
    return { IM_COL32(47, 184, 232, 255), IM_COL32(191, 241, 255, 255) };
}

// One bar with the pip look
inline void DrawPips(ImDrawList* dl, const Frame& f, float value01, const Colors& col, float scale) {
    const Style& st = kPipStyle;
    const float inset = std::max(1.0f, 2.0f * scale);
    const float lineW = std::max(1.0f, 1.2f * scale);
    const ImU32 emptyFill   = IM_COL32(16, 26, 40, 140);
    const ImU32 emptyBorder = IM_COL32(90, 115, 140, 190);
    ImVec2 p[2 * kMaxSamples];

    int n = BandPoints(f, st, 0.0f, 1.0f, 0.0f, 50, p);                       // the thin track around everything
    dl->AddPolyline(p, n, IM_COL32(120, 150, 180, 120), ImDrawFlags_Closed, lineW);

    for (int i = 0; i < kPipCount; i++) {
        const float a = (float)i / kPipCount + kPipGap;
        const float b = (float)(i + 1) / kPipCount - kPipGap;
        const float lit = std::min(1.0f, std::max(0.0f, value01 * kPipCount - (float)i));    // 0 empty, 1 full

        n = BandPoints(f, st, a, b, inset, 8, p);
        dl->AddConcavePolyFilled(p, n, lit > 0.02f ? col.fill : emptyFill);
        if (lit > 0.02f && lit < 1.0f) {                                        // a part-lit pip: the front part is dark
            n = BandPoints(f, st, a + (b - a) * lit, b, inset, 8, p);
            dl->AddConcavePolyFilled(p, n, emptyFill);
        }
        n = BandPoints(f, st, a, b, inset, 8, p);
        dl->AddPolyline(p, n, lit > 0.02f ? col.border : emptyBorder, ImDrawFlags_Closed, lineW);
    }
}

// One bar with the fine blade look
inline void DrawBlade(ImDrawList* dl, const Frame& f, float value01, const Colors& col, float scale) {
    const Style& st = kBladeStyle;
    const float inset = std::max(1.0f, 1.4f * scale);
    const float lineW = std::max(1.0f, 1.3f * scale);
    ImVec2 p[2 * kMaxSamples];

    int n = BandPoints(f, st, 0.0f, 1.0f, 0.0f, 50, p);
    dl->AddConcavePolyFilled(p, n, IM_COL32(16, 26, 40, 140));
    if (value01 > 0.0f) {
        n = BandPoints(f, st, 0.0f, std::max(0.03f, value01), inset, 50, p);
        dl->AddConcavePolyFilled(p, n, col.fill);
    }
    for (int k = 1; k < kBladeTicks; k++) {
        ImVec2 in, ou;
        EdgePoints(f, st, (float)k / kBladeTicks, in, ou);
        dl->AddLine(in, ou, IM_COL32(7, 11, 20, 240), 1.0f);
    }
    n = BandPoints(f, st, 0.0f, 1.0f, 0.0f, 50, p);
    dl->AddPolyline(p, n, col.border, ImDrawFlags_Closed, lineW);
}

// Draws both bars. rx and ry are the shield radii in pixels. scale = screen width / 1480.
// vtxAfterHealth (optional) gets the vertex count of the draw list right after the health bar, so the caller can tell the two bars apart.
inline void Draw(ImDrawList* dl, ImVec2 center, float rx, float ry, float health01, float shield01, bool shieldOffline, float scale, int* vtxAfterHealth = nullptr) {
    health01 = std::min(1.0f, std::max(0.0f, health01));
    shield01 = std::min(1.0f, std::max(0.0f, shield01));
    Frame top    = { center, rx, ry, true };
    Frame bottom = { center, rx, ry, false };
    const Colors hc = HealthColors(health01);
    const Colors sc = ShieldColors(shieldOffline);
    if (kStyle == 0) {
        DrawPips(dl, top, health01, hc, scale);
        if (vtxAfterHealth) *vtxAfterHealth = dl->VtxBuffer.Size;
        DrawPips(dl, bottom, shield01, sc, scale);
    } else {
        DrawBlade(dl, top, health01, hc, scale);
        if (vtxAfterHealth) *vtxAfterHealth = dl->VtxBuffer.Size;
        DrawBlade(dl, bottom, shield01, sc, scale);
    }
}

// The ASCII look of the two bars (Fonts::IsAscii()): one thin row of characters along the same curve.
// The letters get lighter from the back to the tip ('#' then '=' then '-'), so the bar still looks thick at the back
// and thin at the front. The used up part (it drains from the tip) shows as dim dots. A small label sits at the back end.
inline void DrawAsciiBar(ImDrawList* dl, ImFont* font, float size, const Frame& f, float value01, const Colors& col, const char* label) {
    const Style& st = CurrentStyle();
    const float r = 1.0f + st.gap + st.wMin * 0.5f;                          // on the middle line of the thin end of the real bar
    const float cw = font->CalcTextSizeA(size, FLT_MAX, 0.0f, "#").x;
    auto point = [&](float s) {
        const float a = AngleAt(f, st, s);
        return ImVec2(f.c.x + r * f.rx * std::cos(a), f.c.y + r * f.ry * std::sin(a));
    };
    // the length of the curve, so the letters sit one letter width apart
    float length = 0.0f;
    ImVec2 prev = point(0.0f);
    for (int k = 1; k <= 40; k++) { const ImVec2 p = point(k / 40.0f); length += std::sqrt((p.x - prev.x) * (p.x - prev.x) + (p.y - prev.y) * (p.y - prev.y)); prev = p; }
    const int n = std::max(2, (int)(length / (cw * 1.05f)));
    const ImVec4 dim = ImVec4(0.30f, 0.40f, 0.50f, 0.70f);
    for (int i = 0; i <= n; i++) {
        const float s = (float)i / (float)n;                                   // 0 = back, 1 = tip
        const bool on = value01 > 0.0f && s <= value01;
        const char* ch = !on ? "." : (s < 0.30f ? "#" : (s < 0.65f ? "=" : "-"));
        const ImVec2 p = point(s);
        dl->AddText(font, size, ImVec2(p.x - cw * 0.5f, p.y - size * 0.5f), on ? col.border : ImGui::ColorConvertFloat4ToU32(dim), ch);
    }
    // the label, just outside the back end
    const ImVec2 back = point(0.0f);
    const ImVec2 ls = font->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
    dl->AddText(font, size, ImVec2(back.x - ls.x - cw * 0.8f, back.y - size * 0.5f + (f.top ? -size * 0.6f : size * 0.6f)), col.border, label);
}

inline void DrawAscii(ImDrawList* dl, ImFont* font, ImVec2 center, float rx, float ry, float health01, float shield01, bool shieldOffline, int* vtxAfterHealth = nullptr) {
    if (!font) font = ImGui::GetFont();
    health01 = std::min(1.0f, std::max(0.0f, health01));
    shield01 = std::min(1.0f, std::max(0.0f, shield01));
    const float size = 16.0f;                                                  // the pixel font is sharp at 16
    char hl[16], sl[16];
    std::snprintf(hl, sizeof(hl), "HP %d", (int)std::lround(health01 * 100.0f));
    std::snprintf(sl, sizeof(sl), "SH %d", (int)std::lround(shield01 * 100.0f));
    DrawAsciiBar(dl, font, size, Frame{ center, rx, ry, true }, health01, HealthColors(health01), hl);
    if (vtxAfterHealth) *vtxAfterHealth = dl->VtxBuffer.Size;
    DrawAsciiBar(dl, font, size, Frame{ center, rx, ry, false }, shield01, ShieldColors(shieldOffline), sl);
}

}   // namespace ShieldBars
