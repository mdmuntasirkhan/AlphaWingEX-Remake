#pragma once
// The controls on screen, right next to the P key in the bottom left corner.
// It is laid out like the real keyboard:
//
//   LOCK  UPGRADE      SHIELD
//   [TAB] [Q]   [W]   [E]           MISSILE
//         [A]   [S]   [D]     [R-SHIFT]
//      [        SPACE        ]          LASER [L|R] MISSILE   (the mouse, with its cable)
//                LASER
//
// W A S D carry a small arrow so they read as the movement keys. Q is dimmed: it is the placeholder for
// Jackie's upgrade. Every key goes down and lights up while it is held, with the same spring as the P key,
// and everything uses the colors of the look that is on (Theme.h), so it works in Smooth, Pixel, Amber and ASCII.
// Header only, so there is nothing to add to the project file.

#include "imgui.h"
#include "Theme.h"
#include "Fonts.h"
#include "SaveData.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

class KeysWidget {
public:
    // style: the look that is on (0 Smooth, 1 Pixel, 2 Amber, 3 ASCII)
    // paused: the pause menu is open, so only the CAPS key shows (the keys and the mouse would sit under the menu)
    void Draw(int style, bool paused = false) {
        // the background layer: the pause menu and every other window are drawn over the keys
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const Theme::Palette& pal = Theme::Pal();
        const ImGuiIO& io = ImGui::GetIO();
        ImFont* small = Fonts::body ? Fonts::body : ImGui::GetFont();
        ImFont* big   = Fonts::medium ? Fonts::medium : ImGui::GetFont();
        const float smallSize = small->LegacySize, bigSize = big->LegacySize;
        const float dt = std::min(io.DeltaTime, 0.05f);

        // the same sizes as the P key (SceneGame::DrawLookWidget)
        const float cap = 52.0f, depth = 7.0f, margin = 22.0f;
        const float gap = 6.0f;                     // between the rows
        const float colGap = 12.0f;                 // between the keys in a row
        const float U = cap + colGap;               // one key and its gap
        const float R = cap + depth + gap;          // one row
        const float bottom = io.DisplaySize.y - margin - cap - depth;   // the top of the bottom row (the same line as the P key)

        // start right after the P key and the name of the look (the widest of the four names, so nothing moves when the look changes)
        float nameW = 0.0f;
        for (int i = 0; i < 4; i++) nameW = std::max(nameW, big->CalcTextSizeA(bigSize, FLT_MAX, 0.0f, Theme::Name(i)).x);
        const float x0 = std::max(226.0f, margin + cap + 14.0f + nameW + 36.0f);

        const float tabW = cap * 1.35f, shiftW = cap * 1.75f;
        const float xq = x0 + tabW + 20.0f;         // the Q / A column
        const float xr = xq + 3.0f * U + 14.0f;     // R-SHIFT, a little away from D
        const float xs = xq - 30.0f;                // SPACE: a bit wider than A S D on both sides
        const float spaceW = 3.0f * cap + 2.0f * colGap + 60.0f;
        const float y1 = bottom - 2.0f * R, y2 = bottom - R, y3 = bottom;

        const bool* k = SDL_GetKeyboardState(nullptr);
        auto held = [&](SDL_Scancode s) { return k && k[s]; };

        // The Caps Lock key, right above the P key: it shows or hides the controls (the label says ON or OFF).
        // It is always there, so the player can always bring the controls back.
        {
            const float capsW = cap * 1.6f;
            const float cy = bottom - (cap + depth) - 12.0f;
            const bool on = SaveData::current.showControls;
            Key(dl, pal, style, big, bigSize, small, smallSize, dt, 11, margin, cy, capsW, "CAPS", held(SDL_SCANCODE_CAPSLOCK), !on);
            const ImU32 nameCol = style == 0 ? pal.accent : (style == 2 ? pal.border : (style == 1 ? pal.selBg : pal.selText));
            const float tx = margin + capsW + 14.0f;
            const float ty = cy + depth + cap * 0.5f - (smallSize + bigSize + 2.0f) * 0.5f;
            dl->AddText(small, smallSize, ImVec2(tx, ty), pal.hint, style == 3 ? "SYS> CONTROLS" : "CONTROLS");
            dl->AddText(big, bigSize, ImVec2(tx, ty + smallSize + 2.0f), Theme::Fade(nameCol, on ? 0.9f : 0.45f), on ? "ON" : "OFF");
        }
        if (!SaveData::current.showControls || paused) return;

        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 0, x0, y1, tabW, "TAB", held(SDL_SCANCODE_TAB));
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 1, xq, y1, cap, "Q", held(SDL_SCANCODE_Q), true);
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 2, xq + U, y1, cap, "W", held(SDL_SCANCODE_W), false, UP);
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 3, xq + 2.0f * U, y1, cap, "E", held(SDL_SCANCODE_E));
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 4, xq, y2, cap, "A", held(SDL_SCANCODE_A), false, LEFT);
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 5, xq + U, y2, cap, "S", held(SDL_SCANCODE_S), false, DOWN);
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 6, xq + 2.0f * U, y2, cap, "D", held(SDL_SCANCODE_D), false, RIGHT);
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 7, xr, y2, shiftW, "R-SHIFT", held(SDL_SCANCODE_RSHIFT));
        Key(dl, pal, style, big, bigSize, small, smallSize, dt, 8, xs, y3, spaceW, "SPACE", held(SDL_SCANCODE_SPACE));

        // what each key does: over the top row and R-SHIFT, under SPACE
        Label(dl, pal, small, smallSize, x0 + tabW * 0.5f, y1 - smallSize - 4.0f, "LOCK");
        Label(dl, pal, small, smallSize, xq + cap * 0.5f, y1 - smallSize - 4.0f, "UPGRADE", true);
        Label(dl, pal, small, smallSize, xq + 2.0f * U + cap * 0.5f, y1 - smallSize - 4.0f, "SHIELD");
        Label(dl, pal, small, smallSize, xr + shiftW * 0.5f, y2 - smallSize - 4.0f, "MISSILE");
        Label(dl, pal, small, smallSize, xs + spaceW * 0.5f, y3 + cap + depth + 3.0f, "LASER");

        // the mouse, to the right of R-SHIFT, its bottom on the same line as SPACE
        const SDL_MouseButtonFlags mb = SDL_GetMouseState(nullptr, nullptr);
        Mouse(dl, pal, style, small, smallSize, dt, xr + shiftW + 84.0f, y3 + cap - 78.0f,
              (mb & SDL_BUTTON_LMASK) != 0, (mb & SDL_BUTTON_RMASK) != 0);
    }

private:
    enum Arrow { NONE, UP, DOWN, LEFT, RIGHT };
    float press[12] = {}, vel[12] = {};   // the spring of each key and the two mouse buttons (0 = up, 1 = down)

    void Spring(int i, bool isHeld, float dt) {
        vel[i] += ((isHeld ? 1.0f : 0.0f) - press[i]) * 900.0f * dt;
        vel[i] *= std::exp(-28.0f * dt);
        press[i] = std::clamp(press[i] + vel[i] * dt, -0.15f, 1.0f);
    }

    // A small square mouse: two buttons split down the middle with the wheel in the split, a cable out of the top,
    // L and R on the buttons, LASER on its left and MISSILE on its right. A held button lights up from the inside.
    void Mouse(ImDrawList* dl, const Theme::Palette& pal, int style, ImFont* f, float fs, float dt,
               float x, float y, bool leftHeld, bool rightHeld) {
        const float w = 46.0f, h = 78.0f, depth = 7.0f, bh = 30.0f, half = w * 0.5f;
        Spring(9, leftHeld, dt);
        Spring(10, rightHeld, dt);

        const ImU32 nameCol = style == 0 ? pal.accent : (style == 2 ? pal.border : (style == 1 ? pal.selBg : pal.selText));
        const ImVec4 up = Theme::V(pal.bg), on = Theme::V(style == 0 ? pal.accent : pal.selBg);

        // the cable: up from the top, then a step to the right, then up again (like a pixel wire)
        const float cx = x + half;
        dl->AddLine(ImVec2(cx, y), ImVec2(cx, y - 14.0f), Theme::Fade(pal.border, 0.8f), 2.0f);
        dl->AddLine(ImVec2(cx - 1.0f, y - 14.0f), ImVec2(cx + 17.0f, y - 14.0f), Theme::Fade(pal.border, 0.8f), 2.0f);
        dl->AddLine(ImVec2(cx + 16.0f, y - 14.0f), ImVec2(cx + 16.0f, y - 30.0f), Theme::Fade(pal.border, 0.8f), 2.0f);

        // the side under the mouse, then the body
        dl->AddRectFilled(ImVec2(x, y + depth), ImVec2(x + w, y + depth + h), Theme::Fade(pal.border, 0.45f));
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), ImGui::ColorConvertFloat4ToU32(ImVec4(up.x, up.y, up.z, 0.95f)));

        // the two buttons
        const char* letters[2] = { "L", "R" };
        for (int b = 0; b < 2; b++) {
            const float bx = x + b * half;
            const float lit = std::max(0.0f, press[9 + b]);
            if (lit > 0.01f) {
                const float m = lit * 0.55f;
                const ImVec4 face(up.x + (on.x - up.x) * m, up.y + (on.y - up.y) * m, up.z + (on.z - up.z) * m, 0.95f);
                dl->AddRectFilled(ImVec2(bx + 2.0f, y + 2.0f), ImVec2(bx + half - 2.0f, y + bh - 2.0f), ImGui::ColorConvertFloat4ToU32(face));
            }
            dl->AddRect(ImVec2(bx, y), ImVec2(bx + half, y + bh), pal.border, 0.0f, 0, 2.0f);
            const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, letters[b]);
            const float lx = bx + (half - ts.x) * 0.5f + (b == 0 ? -3.0f : 3.0f);   // pushed out, away from the wheel
            const ImU32 ink = lit > 0.5f ? (style == 0 ? pal.bg : pal.selText) : nameCol;
            dl->AddText(f, fs, ImVec2(std::round(lx), std::round(y + bh - 6.0f - ts.y)), ink, letters[b]);
        }

        // the outline of the whole mouse
        dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), pal.border, 0.0f, 0, 2.0f);

        // the wheel in the split, with three small lines on it
        dl->AddRectFilled(ImVec2(cx - 4.0f, y + 7.0f), ImVec2(cx + 4.0f, y + 22.0f), ImGui::ColorConvertFloat4ToU32(ImVec4(up.x, up.y, up.z, 1.0f)));
        dl->AddRect(ImVec2(cx - 4.0f, y + 7.0f), ImVec2(cx + 4.0f, y + 22.0f), pal.border, 0.0f, 0, 1.5f);
        for (int k = 0; k < 3; k++)
            dl->AddRectFilled(ImVec2(cx - 2.0f, y + 10.0f + k * 4.0f), ImVec2(cx + 2.0f, y + 11.5f + k * 4.0f), Theme::Fade(pal.border, 0.7f));

        // a faint line where the palm rests
        dl->AddRectFilled(ImVec2(x + 5.0f, y + bh + 6.0f), ImVec2(x + w - 5.0f, y + bh + 7.0f), Theme::Fade(pal.text, 0.18f));

        // what the buttons do, at the height of the buttons
        const ImVec2 l = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, "LASER");
        const float ly = std::round(y + bh * 0.5f - l.y * 0.5f);
        dl->AddText(f, fs, ImVec2(std::round(x - 12.0f - l.x), ly), Theme::Fade(pal.text, 0.9f), "LASER");
        dl->AddText(f, fs, ImVec2(std::round(x + w + 12.0f), ly), Theme::Fade(pal.text, 0.9f), "MISSILE");
    }

    void Key(ImDrawList* dl, const Theme::Palette& pal, int style, ImFont* big, float bigSize, ImFont* small, float smallSize,
             float dt, int i, float x, float y, float w, const char* text, bool isHeld, bool dim = false, Arrow arrow = NONE) {
        const float cap = 52.0f, depth = 7.0f;

        Spring(i, isHeld, dt);   // the same spring as the P key: goes down fast, comes back up with a tiny bounce

        const float a = dim ? 0.45f : 1.0f;
        const float down = std::max(0.0f, press[i]) * (depth - 1.0f);
        const ImVec2 p0(x, y + down), p1(x + w, y + down + cap);

        // colors, the same as the P key
        const ImU32 nameCol = style == 0 ? pal.accent : (style == 2 ? pal.border : (style == 1 ? pal.selBg : pal.selText));
        const float lit = std::max(0.0f, press[i]);
        const ImVec4 up = Theme::V(pal.bg), on = Theme::V(style == 0 ? pal.accent : pal.selBg);
        const float m = lit * 0.55f;
        const ImVec4 face(up.x + (on.x - up.x) * m, up.y + (on.y - up.y) * m, up.z + (on.z - up.z) * m, 0.95f);

        // the side of the key, then the cap on top
        dl->AddRectFilled(ImVec2(x, y + depth), ImVec2(x + w, y + depth + cap), Theme::Fade(pal.border, 0.45f * a));
        dl->AddRect(ImVec2(x, y + depth), ImVec2(x + w, y + depth + cap), Theme::Fade(pal.border, 0.6f * a), 0.0f, 0, 1.5f);
        dl->AddRectFilled(p0, p1, ImGui::ColorConvertFloat4ToU32(face));
        dl->AddRect(p0, p1, Theme::Fade(pal.border, a), 0.0f, 0, 2.0f);
        dl->AddLine(ImVec2(p0.x + 4.0f, p0.y + 4.0f), ImVec2(p1.x - 4.0f, p0.y + 4.0f), Theme::Fade(pal.text, 0.25f * (1.0f - lit) * a), 1.0f);

        // the letter (big) or the key's name (small, for TAB, SPACE and R-SHIFT)
        const bool single = text[1] == '\0';
        ImFont* f = single ? big : small;
        const float fs = single ? bigSize : smallSize;
        const ImU32 ink = Theme::Fade(lit > 0.5f ? (style == 0 ? pal.bg : pal.selText) : nameCol, a);
        const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
        const float lift = arrow != NONE ? 6.0f : 0.0f;   // the letter sits a little higher when there is an arrow under it
        dl->AddText(f, fs, ImVec2(std::round(p0.x + (w - ts.x) * 0.5f), std::round(p0.y + (cap - ts.y) * 0.5f - lift)), ink, text);

        // the movement keys: a small arrow under the letter
        if (arrow != NONE) {
            const float cx = p0.x + w * 0.5f, cy = p0.y + cap - 11.0f, r = 5.0f;
            const ImU32 ac = Theme::Fade(lit > 0.5f ? (style == 0 ? pal.bg : pal.selText) : pal.border, 0.9f);
            switch (arrow) {
            case UP:    dl->AddTriangleFilled(ImVec2(cx, cy - r), ImVec2(cx + r, cy + r * 0.6f), ImVec2(cx - r, cy + r * 0.6f), ac); break;
            case DOWN:  dl->AddTriangleFilled(ImVec2(cx, cy + r), ImVec2(cx - r, cy - r * 0.6f), ImVec2(cx + r, cy - r * 0.6f), ac); break;
            case LEFT:  dl->AddTriangleFilled(ImVec2(cx - r, cy), ImVec2(cx + r * 0.6f, cy - r), ImVec2(cx + r * 0.6f, cy + r), ac); break;
            case RIGHT: dl->AddTriangleFilled(ImVec2(cx + r, cy), ImVec2(cx - r * 0.6f, cy + r), ImVec2(cx - r * 0.6f, cy - r), ac); break;
            default: break;
            }
        }
    }

    void Label(ImDrawList* dl, const Theme::Palette& pal, ImFont* f, float fs, float cx, float y, const char* text, bool dim = false) {
        const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
        dl->AddText(f, fs, ImVec2(std::round(cx - ts.x * 0.5f), std::round(y)), Theme::Fade(pal.text, dim ? 0.5f : 0.9f), text);
    }
};
