#pragma once
// AsciiBanner.h: big titles drawn as ASCII art, for the ASCII look.
//
// Every letter of the title is a small 5 x 7 grid (the table below). Each filled square of the grid is drawn as a '#'
// character with the pixel font, and the empty square right under and right of a filled one gets a dim ':' as a shadow,
// so the title looks raised off the screen. Like the ASCII world, it never stands still: a bright band sweeps across it,
// and now and then a '#' flickers to '@' or '%'.
//
// Use:  AsciiBanner::Draw(drawList, font, 16.0f, ImVec2(centerX, topY), "GAME OVER", IM_COL32(255, 60, 60, 255), time);
//       AsciiBanner::Size("GAME OVER", 16.0f) gives the width and height, to make room for it.
// Only letters A to Z, numbers, space and ! : - . are in the table (small letters are drawn as capitals).

#include "imgui.h"
#include <cfloat>
#include <cmath>
#include <cstring>

namespace AsciiBanner {

    struct Glyph { char c; unsigned char rows[7]; };   // 5 bits per row, the left square is 0x10

    inline const unsigned char* Rows(char c) {
        static const Glyph table[] = {
        { 'A', { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
        { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
        { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
        { 'D', { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E } },
        { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
        { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
        { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } },
        { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
        { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } },
        { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
        { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } },
        { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
        { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } },
        { 'N', { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } },
        { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
        { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
        { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } },
        { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
        { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } },
        { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
        { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
        { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
        { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } },
        { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
        { 'Y', { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 } },
        { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
        { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
        { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
        { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
        { '3', { 0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E } },
        { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
        { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
        { '6', { 0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
        { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
        { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
        { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E } },
        { ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
        { '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
        { ':', { 0x00, 0x04, 0x00, 0x00, 0x00, 0x04, 0x00 } },
        { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
        { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04 } },
        };
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        for (const Glyph& g : table) if (g.c == c) return g.rows;
        return nullptr;   // not in the table: drawn as a space
    }

    // One square of the grid on screen: the width of one character, and the row step (half the font size, so squares look square)
    inline float CellW(ImFont* font, float size) { return font->CalcTextSizeA(size, FLT_MAX, 0.0f, "#").x; }
    inline float CellH(float size) { return size * 0.55f; }

    inline ImVec2 Size(ImFont* font, const char* text, float size) {
        const int letters = (int)std::strlen(text);
        const int cols = letters > 0 ? letters * 6 - 1 : 0;   // 5 squares per letter and 1 gap
        return ImVec2((cols + 1) * CellW(font, size), 8 * CellH(size) + size * 0.45f);   // 7 rows, the shadow row, the font's own height
    }

    inline unsigned int Hash(int x, int y, int t) {
        unsigned int h = (unsigned int)(x * 374761393 + y * 668265263 + t * 2147483647);
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    // center.x is the middle of the title, center.y its top edge. time (seconds) moves the sweep and the flicker.
    inline void Draw(ImDrawList* dl, ImFont* font, float size, ImVec2 center, const char* text, ImU32 color, double time) {
        if (!dl || !font || !text) return;
        const int letters = (int)std::strlen(text);
        const int cols = letters * 6;
        const float cw = CellW(font, size), ch = CellH(size);
        const ImVec2 total = Size(font, text, size);
        const float x0 = center.x - total.x * 0.5f;

        const ImVec4 base = ImGui::ColorConvertU32ToFloat4(color);
        auto filled = [&](int col, int row) -> bool {
            if (col < 0 || row < 0 || row >= 7 || col >= cols) return false;
            const int li = col / 6, lc = col % 6;
            if (lc == 5) return false;                     // the gap between letters
            const unsigned char* r = Rows(text[li]);
            return r && (r[row] & (0x10 >> lc));
        };

        const int tick = (int)(time * 8.0);               // the flicker changes 8 times a second
        const float sweep = (float)std::fmod(time * 0.6, 1.6) - 0.3f;   // the bright band, from left to right, then a short pause
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col <= cols; col++) {
                const ImVec2 p(x0 + col * cw, center.y + row * ch);
                if (filled(col, row)) {
                    char s[2] = { '#', 0 };
                    const unsigned int h = Hash(col, row, tick);
                    if (h % 100 < 4) s[0] = (h & 1) ? '@' : '%';            // a few squares flicker
                    const float u = (float)col / (float)(cols > 0 ? cols : 1);
                    const float lit = std::exp(-((u - sweep) * (u - sweep)) / 0.004f);   // close to the band: brighter
                    const float k = 0.82f + 0.18f * (1.0f - row / 7.0f) + lit * 0.6f;  // the top rows a bit brighter
                    ImVec4 c(base.x * k, base.y * k, base.z * k, base.w);
                    c.x = c.x > 1.0f ? 1.0f : c.x; c.y = c.y > 1.0f ? 1.0f : c.y; c.z = c.z > 1.0f ? 1.0f : c.z;
                    dl->AddText(font, size, p, ImGui::ColorConvertFloat4ToU32(c), s);
                } else if (filled(col - 1, row - 1)) {
                    // the shadow: dim, under and right of a filled square
                    dl->AddText(font, size, p, ImGui::ColorConvertFloat4ToU32(ImVec4(base.x * 0.35f, base.y * 0.35f, base.z * 0.35f, base.w * 0.8f)), ":");
                }
            }
        }
    }
}
