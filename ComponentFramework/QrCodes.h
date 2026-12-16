#pragma once
// QrCodes.h
// Three QR codes under the title menu: the Alpha Wing EX project on GitHub, Muntasir's portfolio website, and his LinkedIn.
// The codes are kept here as grids of 0 and 1 (made from the links with a QR generator, error correction level M, and
// scan-tested), and drawn with ImGui squares, so there are no image files and no new libraries.
// The codes stay dark squares on a light square in every look (that is what phones need to scan them); the light square
// gets a soft tint of the look, and the frame and the labels use the look's colors (Theme.h).
// Header only, so the project file needs no new entry.

#include "imgui.h"
#include "Theme.h"
#include "Fonts.h"
#include <algorithm>
#include <cmath>

namespace QrCodes {
    // https://github.com/mdmuntasirkhan/alphawingex-remake  (33 x 33, 1 = dark square)
    inline const char* const* Repo(int& n) {
        static const char* const rows[] = {
        "111111101111001000100010001111111",
        "100000100111111001100000101000001",
        "101110101111101010110111001011101",
        "101110100110001010100100101011101",
        "101110100011101110111110001011101",
        "100000101101010010101100101000001",
        "111111101010101010101010101111111",
        "000000000111101000101000100000000",
        "101000110100100100011011000100101",
        "000101011111100110111101101001001",
        "110111110111011101110101111001111",
        "011011001111101000101010010111001",
        "011101110100111011101000101100000",
        "101001001101001010111111111101111",
        "110011100001001011010001000110001",
        "001101001110110110110001111011000",
        "100011100001110010001001101101010",
        "100101001101100111011001101001001",
        "100100110110101100010011101101101",
        "111010010011000101011000111011010",
        "001101111010101101001001101100011",
        "001001000001000001011001101100001",
        "111001100011011100010011101110101",
        "000010001000001000000011111001000",
        "110100111101010100011000111111001",
        "000000001011001110110001100010001",
        "111111101100110101110100101011101",
        "100000100111010000101011100011000",
        "101110100000010111101001111110010",
        "101110100011010010111101010111111",
        "101110101110001011010001010111111",
        "100000100101001110001010101111000",
        "111111101110111010001000101110001"
        };
        n = (int)(sizeof(rows) / sizeof(rows[0]));
        return rows;
    }
    // https://mdmuntasirkhan.github.io/  (33 x 33, 1 = dark square)
    inline const char* const* Portfolio(int& n) {
        static const char* const rows[] = {
        "111111100110000000111111001111111",
        "100000100010100100101100101000001",
        "101110101001001000000111001011101",
        "101110101010000100100101101011101",
        "101110101000111111001110001011101",
        "100000101010011001010111101000001",
        "111111101010101010101010101111111",
        "000000001111000010111101000000000",
        "101111100001111001110011101111100",
        "000111010001110011111001001101100",
        "000101101100011111000010000010100",
        "011110001101110111100000010011111",
        "011001110010101110011110000101011",
        "110010001100110101100100110011011",
        "001100100110101111001100011110010",
        "101010001000101100100110111011000",
        "011110101001111111000010010110101",
        "001100001111001010111111001101101",
        "011000110011111100101100011110100",
        "001111000010000100010110001111111",
        "111001100000000000110101111001011",
        "100110000001011110001110000100101",
        "101000101011100001010001111001110",
        "101111001010101010011111010100110",
        "101011101101011001010011111111100",
        "000000001100111011111000100010101",
        "111111100001101101000011101010110",
        "100000101001011111110001100011110",
        "101110101001101110001110111111001",
        "101110101110111101100000110011001",
        "101110101000101110101101101100000",
        "100000100010010100000111100011000",
        "111111101000101111001010110100110"
        };
        n = (int)(sizeof(rows) / sizeof(rows[0]));
        return rows;
    }
    // https://www.linkedin.com/in/mdmuntasirkhan99  (33 x 33, 1 = dark square)
    inline const char* const* LinkedIn(int& n) {
        static const char* const rows[] = {
        "111111101111010011111001001111111",
        "100000101101010010101111001000001",
        "101110100011100001001110101011101",
        "101110101110001010011111101011101",
        "101110100101001001001101001011101",
        "100000100001111001011010101000001",
        "111111101010101010101010101111111",
        "000000001100101001101011000000000",
        "101101110101101011110101001001011",
        "111001011011000010110101001101111",
        "010010100010101011001001000111011",
        "011001001010011100101001101101011",
        "110010100000100000110101010111011",
        "001110001110010010100110000100010",
        "011011110111011111100100101000000",
        "100101000110000010011100111101100",
        "110001110010000100111110011011100",
        "100000011110100111001111001011011",
        "000000101010101101001010001110110",
        "001010011100001110001100101010011",
        "010111111100000100101000100101100",
        "100110001001101101100001101000101",
        "001011110110011011100101011100011",
        "010010010011110010110001101001010",
        "100001100001010101100011111111011",
        "000000001000101111010000100011010",
        "111111101000000000010011101010000",
        "100000101011101100001111100011110",
        "101110100011010101001001111110110",
        "101110101000011001111001100100011",
        "101110101100111001010111111101000",
        "100000100110101111110011101110001",
        "111111101011100111100101000010100"
        };
        n = (int)(sizeof(rows) / sizeof(rows[0]));
        return rows;
    }

    // one code: the frame, the light square (with a quiet zone of 3 squares around the code), the dark squares, the label
    inline float DrawOne(ImDrawList* dl, const char* const* rows, int n, float x, float y, float mod, const char* label, float alpha) {
        const Theme::Palette& pal = Theme::Pal();
        const int style = std::max(0, std::min(3, Theme::Current()));
        // the light square and the dark squares for each look (high contrast, so it always scans)
        static const ImU32 plate[4] = { IM_COL32(225, 240, 255, 255), IM_COL32(240, 235, 255, 255), IM_COL32(255, 214, 150, 255), IM_COL32(170, 235, 255, 255) };
        static const ImU32 dot[4]   = { IM_COL32(8, 16, 30, 255),     IM_COL32(18, 8, 40, 255),     IM_COL32(20, 10, 4, 255),     IM_COL32(2, 8, 14, 255) };
        const float quiet = 3.0f * mod;
        const float side = n * mod + 2.0f * quiet;

        dl->AddRect(ImVec2(x - 4.0f, y - 4.0f), ImVec2(x + side + 4.0f, y + side + 4.0f), Theme::Fade(pal.border, alpha), 0.0f, 0, 2.0f);
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + side, y + side), Theme::Fade(plate[style], alpha));
        const ImU32 d = Theme::Fade(dot[style], alpha);
        for (int r = 0; r < n; r++) {
            const char* row = rows[r];
            for (int c = 0; c < n; c++) {
                if (row[c] != '1') continue;
                // runs of dark squares in a row are drawn as one rectangle (fewer squares to draw)
                int e = c;
                while (e + 1 < n && row[e + 1] == '1') e++;
                dl->AddRectFilled(ImVec2(x + quiet + c * mod, y + quiet + r * mod), ImVec2(x + quiet + (e + 1) * mod, y + quiet + (r + 1) * mod), d);
                c = e;
            }
        }

        // the label: big, one size for all three (PORTFOLIO, the longest, fills the code's width), centered under the code
        ImFont* f = Fonts::medium ? Fonts::medium : ImGui::GetFont();
        const float H = ImGui::GetIO().DisplaySize.y;
        const float track = std::round(2.0f * H / 1080.0f);          // a little space between the letters
        const float full = side + 8.0f;                                // the code with its frame
        auto widthAt = [&](const char* t, float s) {
            float w = 0.0f; int n = 0;
            for (const char* p = t; *p; ++p, ++n) { const char ch[2] = { *p, 0 }; w += f->CalcTextSizeA(s, FLT_MAX, 0.0f, ch).x; }
            return w + track * (float)std::max(0, n - 1);
        };
        const float base = f->LegacySize;
        float fs = base * (full - track * 8.0f) / std::max(1.0f, widthAt("PORTFOLIO", base) - track * 8.0f);
        if (Fonts::look != 0) fs = std::max(16.0f, std::floor(fs / 8.0f) * 8.0f);   // pixel fonts: a multiple of 8, crisp
        float lx = std::round(x + side * 0.5f - widthAt(label, fs) * 0.5f);
        const float ly = std::round(y + side + 4.0f + std::round(10.0f * H / 1080.0f));
        const ImU32 col = Theme::Fade(pal.text, 0.95f * alpha);
        for (const char* p = label; *p; ++p) {
            const char ch[2] = { *p, 0 };
            dl->AddText(f, fs, ImVec2(std::round(lx), ly), col, ch);
            lx += f->CalcTextSizeA(fs, FLT_MAX, 0.0f, ch).x + track;
        }
        return side;
    }

    // the three codes under the title menu box, below EXIT: GITHUB (the project) on the box's left edge, PORTFOLIO in the
    // middle, LINKEDIN on the box's right edge. The space under the box is the same as the padding inside it.
    inline void Draw(float alpha) {
        if (alpha < 0.01f) return;
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        const float H = ImGui::GetIO().DisplaySize.y;
        const float mod = std::max(2.0f, std::round(3.0f * H / 1080.0f));   // a whole number of pixels per square, so it stays sharp (3 at 1080p, 6 at 4K)
        const Theme::TitleLayoutInfo L = Theme::TitleLayout();
        // the menu box, the same numbers TitleMenu::DrawMain uses for its frame (5 rows)
        const float boxL = L.cx - L.boxW * 0.5f - L.pad, boxR = L.cx + L.boxW * 0.5f + L.pad;
        const float boxB = L.rowsTop + 4.0f * L.step + L.rowH + L.pad;
        int n = 0;
        const char* const* repo = Repo(n);
        const float side = n * mod + 6.0f * mod;     // the code and its quiet zone (3 squares on each side)
        const float frame = 4.0f;                    // the frame is drawn 4 px outside the light square
        const float y = std::round(boxB + L.pad + frame);
        DrawOne(dl, repo, n, std::round(boxL + frame), y, mod, "GITHUB", alpha);
        const char* const* site = Portfolio(n);
        DrawOne(dl, site, n, std::round((boxL + boxR) * 0.5f - side * 0.5f), y, mod, "PORTFOLIO", alpha);
        const char* const* li = LinkedIn(n);
        DrawOne(dl, li, n, std::round(boxR - frame - side), y, mod, "LINKEDIN", alpha);
    }
}
