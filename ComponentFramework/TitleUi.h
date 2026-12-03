#pragma once
#ifndef TITLEUI_H
#define TITLEUI_H

#include "imgui.h"

// Small drawing helpers the title screen uses (spaced letters, colors with alpha).
// Shared by TitleShot (the header and the shot) and TitleMenu (the menu pages).
namespace TitleUi {

    inline float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

    // Width of a text with letter spacing
    inline float TrackedWidth(ImFont* font, float size, const char* text, float tracking) {
        float w = 0.0f;
        for (const char* p = text; *p; p++) {
            char s[2] = { *p, 0 };
            w += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
        }
        return w - tracking;
    }

    // Text centered on centerX with letter spacing
    inline void DrawTracked(ImDrawList* dl, ImFont* font, float size, float centerX, float y,
                            const char* text, ImU32 col, float tracking) {
        float x = centerX - TrackedWidth(font, size, text, tracking) * 0.5f;
        for (const char* p = text; *p; p++) {
            char s[2] = { *p, 0 };
            dl->AddText(font, size, ImVec2(x, y), col, s);
            x += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
        }
    }

    inline ImU32 Col(int r, int g, int b, float a) {
        return IM_COL32(r, g, b, (int)(255.0f * Clamp01(a)));
    }
}

#endif // TITLEUI_H
