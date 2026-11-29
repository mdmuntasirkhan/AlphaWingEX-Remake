#pragma once
// HeatGauge: a small analog heat meter drawn in 8-bit pixel art, in the bottom-left corner.
//
// How it works, in short:
//  - The whole gauge lives on a tiny grid of kW x kH "game pixels" (65 x 50).
//  - Every game pixel is drawn as a square of kPixelSize screen pixels (scaled with the screen size).
//  - The face, the colored arc and the ticks are built one time (BuildBase). Each frame we copy that
//    picture, draw the needle, the lamp and the label on top, and send it to ImGui as filled rectangles.
//  - Neighbouring pixels with the same color in one row are merged into one rectangle, so it stays cheap.
//  - The needle sits on a spring, so it swings past the value a little and settles, like a real meter.
//
// Zones (heat is 0 to 100): green 0 to 50, yellow 50 to 80, red 80 to 100. Change the three constants below.
#include "imgui.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

class HeatGauge {
public:
    // Tuning knobs
    static constexpr float kYellowStart = 50.0f;   // heat where yellow begins
    static constexpr float kRedStart    = 80.0f;   // heat where red begins
    static constexpr float kPixelSize   = 3.0f;    // one game pixel = this many "demo pixels" (1480 wide screen)
    static constexpr float kMargin      = 20.0f;   // gap to the screen corner, in demo pixels
    static constexpr float kDemoWidth   = 1480.0f;

    static constexpr int kW = 65;
    static constexpr int kH = 50;

    HeatGauge() { BuildBase(); }

    // Call once per frame. heat is 0 to 100. lockdown is true while the ship is overheated.
    void Update(float dt, float heat, bool lockdown) {
        dt = std::min(dt, 0.033f);                       // a long frame must not make the spring explode
        time += dt;
        overheated = lockdown;
        target = std::clamp(heat / 100.0f, 0.0f, 1.0f);

        // Spring: pulls the needle toward the target, damping slows it down (a bit under-damped = small overshoot)
        const float k = 120.0f;
        const float c = 13.0f;
        const int   steps = 4;
        const float h = dt / steps;
        for (int i = 0; i < steps; i++) {
            float accel = k * (target - needle) - c * needleVel;
            needleVel += accel * h;
            needle    += needleVel * h;
        }
        needle = std::clamp(needle, -0.04f, 1.04f);      // the needle can swing just past the ends
    }

    // Draws in the bottom-left corner of the main window.
    void Draw(ImDrawList* dl) const {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        float scale = vp->Size.x / kDemoWidth;
        float px = std::max(2.0f, std::floor(kPixelSize * scale + 0.5f));
        float margin = std::floor(kMargin * scale + 0.5f);
        ImVec2 topLeft(std::floor(vp->Pos.x + margin),
                       std::floor(vp->Pos.y + vp->Size.y - margin - kH * px));
        DrawAt(dl, topLeft, px);
    }

    // Draws with the top-left corner at a position you choose, with a chosen game pixel size.
    void DrawAt(ImDrawList* dl, ImVec2 topLeft, float px) const {
        uint8_t grid[kH][kW];
        for (int y = 0; y < kH; y++)
            for (int x = 0; x < kW; x++)
                grid[y][x] = base[y][x];

        PaintDynamic(grid);

        // Palette. The red of the arc blinks while the ship is overheated.
        ImU32 pal[16];
        for (int i = 0; i < 16; i++) pal[i] = basePal[i];
        bool blinkOn = std::fmod(time, 0.5f) < 0.25f;
        if (overheated && !blinkOn) pal[kRed] = IM_COL32(120, 28, 26, 255);

        // One rectangle per run of the same color in a row
        for (int y = 0; y < kH; y++) {
            int x = 0;
            while (x < kW) {
                uint8_t c = grid[y][x];
                int x2 = x + 1;
                while (x2 < kW && grid[y][x2] == c) x2++;
                if (c != kClear) {
                    dl->AddRectFilled(ImVec2(topLeft.x + x * px,  topLeft.y + y * px),
                                      ImVec2(topLeft.x + x2 * px, topLeft.y + (y + 1) * px),
                                      pal[c]);
                }
                x = x2;
            }
        }
    }

    float GetNeedle() const { return needle; }   // 0 to 1 (for tests)

private:
    // Palette indexes
    enum : uint8_t {
        kClear = 0,
        kEdge, kMid, kLight,            // housing: dark outline, mid, highlight
        kCream0, kCream1, kCream2,      // face from light to dark (dither)
        kInk,                           // dark lines and text
        kGreen, kYellow, kRed,          // the zones
        kNeedle,
        kLampOff, kLampOn,
        kTextRed
    };

    // The 8-bit look comes from using only these few colors.
    static constexpr ImU32 basePal[16] = {
        IM_COL32(0, 0, 0, 0),
        IM_COL32(20, 24, 34, 255),      // kEdge
        IM_COL32(60, 68, 86, 255),      // kMid
        IM_COL32(118, 130, 150, 255),   // kLight
        IM_COL32(242, 233, 204, 255),   // kCream0
        IM_COL32(224, 212, 178, 255),   // kCream1
        IM_COL32(198, 183, 148, 255),   // kCream2
        IM_COL32(44, 38, 34, 255),      // kInk
        IM_COL32(64, 196, 88, 255),     // kGreen
        IM_COL32(244, 200, 36, 255),    // kYellow
        IM_COL32(222, 50, 40, 255),     // kRed
        IM_COL32(236, 30, 30, 255),     // kNeedle
        IM_COL32(112, 30, 28, 255),     // kLampOff
        IM_COL32(255, 130, 110, 255),   // kLampOn
        IM_COL32(210, 40, 34, 255)      // kTextRed
    };

    // Geometry of the dial (in game pixels)
    static constexpr float kPivotX = 32.5f;
    static constexpr float kPivotY = 36.5f;
    static constexpr float kBandInner = 19.5f;
    static constexpr float kBandOuter = 24.0f;
    static constexpr float kStartDeg = 190.0f;    // the angle of heat 0 (left)
    static constexpr float kSweepDeg = 200.0f;    // how far the needle can turn
    static constexpr float kNeedleLen = 17.5f;

    uint8_t base[kH][kW];
    float needle = 0.0f;
    float needleVel = 0.0f;
    float target = 0.0f;
    float time = 0.0f;
    bool  overheated = false;

    // ---- small helpers -------------------------------------------------------------------------

    static float AngleOf(float t) { return (kStartDeg - kSweepDeg * t) * 3.14159265f / 180.0f; }

    static void Put(uint8_t g[kH][kW], int x, int y, uint8_t c) {
        if (x >= 0 && x < kW && y >= 0 && y < kH) g[y][x] = c;
    }

    // Plain integer line (Bresenham), one game pixel wide
    static void Line(uint8_t g[kH][kW], int x0, int y0, int x1, int y1, uint8_t c) {
        int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx + dy;
        while (true) {
            Put(g, x0, y0, c);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }

    // Tiny 3 x 5 font: each glyph is five rows of three bits
    static const uint8_t* Glyph(char ch) {
        static const uint8_t H[5] = { 5, 5, 7, 5, 5 };
        static const uint8_t E[5] = { 7, 4, 6, 4, 7 };
        static const uint8_t A[5] = { 2, 5, 7, 5, 5 };
        static const uint8_t T[5] = { 7, 2, 2, 2, 2 };
        static const uint8_t O[5] = { 7, 5, 5, 5, 7 };
        static const uint8_t V[5] = { 5, 5, 5, 5, 2 };
        static const uint8_t R[5] = { 6, 5, 6, 5, 5 };
        static const uint8_t D0[5] = { 7, 5, 5, 5, 7 };
        static const uint8_t D1[5] = { 2, 6, 2, 2, 7 };
        static const uint8_t D5[5] = { 7, 4, 7, 1, 7 };
        switch (ch) {
        case 'H': return H; case 'E': return E; case 'A': return A; case 'T': return T;
        case 'O': return O; case 'V': return V; case 'R': return R;
        case '0': return D0; case '1': return D1; case '5': return D5;
        default: return nullptr;
        }
    }

    // Draws a string with its top-left corner at x, y
    static void Text(uint8_t g[kH][kW], int x, int y, const char* s, uint8_t c) {
        for (; *s; s++, x += 4) {
            const uint8_t* gl = Glyph(*s);
            if (!gl) continue;
            for (int row = 0; row < 5; row++)
                for (int col = 0; col < 3; col++)
                    if (gl[row] & (4 >> col)) Put(g, x + col, y + row, c);
        }
    }

    static int TextWidth(const char* s) {
        int n = 0;
        for (; *s; s++) n++;
        return n > 0 ? n * 4 - 1 : 0;
    }

    // ---- the part that never changes -----------------------------------------------------------

    void BuildBase() {
        // 4 x 4 ordered dither pattern (values 0 to 15)
        static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

        for (int y = 0; y < kH; y++) {
            for (int x = 0; x < kW; x++) {
                // Housing: three rings (dark, mid, dark), then the face. The four corners are cut.
                int edgeDist = std::min(std::min(x, kW - 1 - x), std::min(y, kH - 1 - y));
                bool cut = (std::min(x, kW - 1 - x) + std::min(y, kH - 1 - y)) < 3 && edgeDist < 3;
                if (cut) { base[y][x] = kClear; continue; }
                if (edgeDist == 0)      base[y][x] = kEdge;
                else if (edgeDist == 1) base[y][x] = (y < kH / 2) ? kLight : kMid;   // light from above
                else if (edgeDist == 2) base[y][x] = kEdge;
                else {
                    // Face: cream with a dither that gets darker away from the middle of the dial
                    float dx = x + 0.5f - kPivotX, dy = y + 0.5f - kPivotY;
                    float r = std::sqrt(dx * dx + dy * dy);
                    float dark = std::clamp((r - 12.0f) / 36.0f, 0.0f, 1.0f) * 2.0f;   // 0 to 2
                    int lvl = (int)dark;
                    float frac = dark - lvl;
                    if (frac * 16.0f > bayer[y & 3][x & 3] + 0.5f) lvl++;
                    lvl = std::min(lvl, 2);
                    base[y][x] = (uint8_t)(kCream0 + lvl);
                }
            }
        }

        // Colored arc (the three zones), with thin dark lines inside and outside
        const float pi = 3.14159265f;
        for (int y = 0; y < kH; y++) {
            for (int x = 0; x < kW; x++) {
                float dx = x + 0.5f - kPivotX;
                float dy = kPivotY - (y + 0.5f);
                float r = std::sqrt(dx * dx + dy * dy);
                if (r < kBandInner - 1.0f || r >= kBandOuter + 1.0f) continue;

                float a = std::atan2(dy, dx) * 180.0f / pi;       // -180 to 180
                if (a < kStartDeg - kSweepDeg) a += 360.0f;       // so the sweep is one continuous range
                if (a > kStartDeg || a < kStartDeg - kSweepDeg) continue;
                float t = (kStartDeg - a) / kSweepDeg;            // 0 to 1 along the arc

                bool outline = (r >= kBandOuter) || (r < kBandInner);
                float yStart = kYellowStart / 100.0f, rStart = kRedStart / 100.0f;
                bool divider = std::fabs(t - yStart) < 0.007f || std::fabs(t - rStart) < 0.007f;
                bool cap = t < 0.004f || t > 0.996f;
                if (outline || divider || cap) { base[y][x] = kInk; continue; }
                base[y][x] = (t < yStart) ? kGreen : (t < rStart) ? kYellow : kRed;
            }
        }

        // Ticks (11 of them, 0 to 10) and the numbers 0, 5, 10
        for (int i = 0; i <= 10; i++) {
            float a = AngleOf(i / 10.0f);
            float r0 = (i % 5 == 0) ? 13.0f : 15.0f;
            float r1 = 17.5f;
            Line(base, (int)std::floor(kPivotX + std::cos(a) * r0), (int)std::floor(kPivotY - std::sin(a) * r0),
                       (int)std::floor(kPivotX + std::cos(a) * r1), (int)std::floor(kPivotY - std::sin(a) * r1), kInk);
        }
        // The 5 sits inside the dial. The 0 and the 10 go under the two ends of the arc, so the needle never covers them.
        Text(base, 32 - TextWidth("5") / 2, 25, "5", kInk);
        Text(base, 11 - TextWidth("0") / 2, 42, "0", kInk);
        Text(base, 54 - TextWidth("10") / 2, 42, "10", kInk);
    }

    // ---- the part that changes every frame -------------------------------------------------------

    void PaintDynamic(uint8_t g[kH][kW]) const {
        // Label under the dial. It becomes OVERHEAT (blinking) when the ship is locked down.
        bool blinkOn = std::fmod(time, 0.5f) < 0.25f;
        const char* label = overheated ? "OVERHEAT" : "HEAT";
        uint8_t labelCol = overheated ? (blinkOn ? kTextRed : kLampOff) : kInk;
        int lx = 32 - TextWidth(label) / 2;
        Text(g, lx, 41, label, labelCol);

        // Lamp in the top-right corner of the face (3 x 3 pixels, dark frame around it)
        bool hot = needle * 100.0f >= kRedStart;
        bool lampOn = overheated ? blinkOn : (hot && std::fmod(time, 1.0f) < 0.5f);
        uint8_t lampCol = lampOn ? kLampOn : kLampOff;
        for (int y = 5; y <= 9; y++)
            for (int x = 55; x <= 59; x++) {
                bool inside = x >= 56 && x <= 58 && y >= 6 && y <= 8;
                g[y][x] = inside ? lampCol : kInk;
            }

        // The needle. In the red zone it shakes a little. The jitter is smaller than one game pixel at the tip,
        // so it only flips a pixel now and then, which looks like a real needle trembling.
        float t = needle;
        if (t * 100.0f >= kRedStart || overheated) {
            t += 0.007f * std::sin(time * 83.0f) + 0.005f * std::sin(time * 131.0f);
        }
        float a = AngleOf(t);
        int tipX = (int)std::floor(kPivotX + std::cos(a) * kNeedleLen);
        int tipY = (int)std::floor(kPivotY - std::sin(a) * kNeedleLen);
        Line(g, (int)kPivotX, (int)kPivotY, tipX, tipY, kNeedle);
        // Make the first part of the needle two pixels wide, so it reads well and ends in a thin tip
        {
            int offX = (std::abs(tipY - (int)kPivotY) > std::abs(tipX - (int)kPivotX)) ? 1 : 0;
            int offY = 1 - offX;
            int midX = (int)kPivotX + (int)std::floor((tipX - (int)kPivotX) * 0.6f);
            int midY = (int)kPivotY + (int)std::floor((tipY - (int)kPivotY) * 0.6f);
            Line(g, (int)kPivotX + offX, (int)kPivotY + offY, midX + offX, midY + offY, kNeedle);
        }

        // Hub: a dark round cap with a red dot in the middle
        for (int y = 34; y <= 38; y++)
            for (int x = 30; x <= 34; x++) {
                int ox = x - 32, oy = y - 36;
                if (std::abs(ox) == 2 && std::abs(oy) == 2) continue;    // round the corners
                if (std::abs(ox) + std::abs(oy) <= 3) g[y][x] = kInk;
            }
        g[36][32] = kNeedle;
        g[35][31] = kNeedle;
    }
};
