#pragma once
#ifndef CREDITS_ROLL_H
#define CREDITS_ROLL_H
// CreditsRoll.h
// The end credits, film style, drawn with ImGui on top of whatever is behind it (the title sky, or the game sky after
// the Spider boss). It uses the menu fonts and colors of the look that is on (Theme.h), so it works in all four looks,
// and every line has a soft shadow so it reads over a bright planet without covering the sky.
//
//   0.3 s   "A MUNTASIR KHAN GAME" over the game's name (drawn like the title screen's name) and REMAKE
//   4.5 s   the roll: the team, the playtesters, the framework, music, sound, textures, fonts, technology, the
//           original game, special thanks
//   47 s    "CREATED AND DIRECTED BY MUNTASIR KHAN" (the only place his name is in the roll)
//   53.5 s  THANK YOU FOR PLAYING
//   58.5 s  the screen goes dark, and the lost-cell beacon blinks on in the dark
//   66 s    done
// SPACE (held) runs it 4 times faster, ESC skips to the end. Header only, so the project file needs no new entry.

#include "imgui.h"
#include "Theme.h"
#include "Fonts.h"
#include <cmath>
#include <algorithm>

class CreditsRoll {
public:
    void Begin() { t = 0.0f; on = true; done = false; }
    void Stop()  { on = false; done = false; }
    bool Active() const { return on; }
    bool Done()   const { return done; }   // it has ended (or was skipped); Active stays true until Stop, so nothing behind it moves on

    // Draws one frame and moves the clock. canUse: SPACE and ESC work. Returns true on the frame it ends.
    bool Draw(float dt, float alpha = 1.0f, bool canUse = true) {
        if (!on) return false;
        bool endedNow = false;
        if (!done) {
            float speed = 1.0f;
            if (canUse && ImGui::IsKeyDown(ImGuiKey_Space)) speed = 4.0f;
            t += dt * speed;
            if ((canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) || t >= kEnd) { done = true; endedNow = true; t = kEnd; }
        }

        const ImVec2 ds = ImGui::GetIO().DisplaySize;
        const float W = ds.x, H = ds.y;
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        const float cx = W * 0.66f;   // the right side: the ship floats on the left

        // the end: the screen goes dark (also after a skip)
        const float dark = Sm((t - 58.5f) / 1.5f);
        if (dark > 0.001f) dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(235.0f * dark * alpha)));

        // the opening card: A MUNTASIR KHAN GAME / the name / REMAKE
        if (float a = Card(0.3f, 4.6f) * alpha) {
            const Theme::TitleLayoutInfo L = Theme::TitleLayout();
            const float sub = L.subSize;
            float y = H * 0.40f;
            const float own = Size(sub * 0.78f);   // the same as the title screen (TitleShot.cpp), with room above the name
            Tracked(dl, Small(), own, cx, y - own - sub * 0.22f, "A MUNTASIR KHAN GAME", HeadCol(a), own * 0.22f, a);
            const float nameH = Theme::Header(dl, cx, y, "ALPHA WING EX", a, W * 0.6f, L.titleSize);
            Tracked(dl, Small(), sub, cx, y + nameH, "REMAKE", TextCol(a), sub * 0.55f, a);
        }

        // the roll
        if (t >= kRoll0 && t <= kRoll1 + 2.0f) {
            int n = 0;
            const Line* lines = Lines(n);
            float total = 0.0f;
            for (int i = 0; i < n; i++) total += LineH(lines[i].kind, H);
            float y = H + 20.0f - (t - kRoll0) / (kRoll1 - kRoll0) * (total + H + 40.0f);
            for (int i = 0; i < n; i++) {
                const Line& l = lines[i];
                const float h = LineH(l.kind, H);
                if (y > -h && y < H + h) {
                    // fade in at the bottom, out at the top
                    const float a = alpha * Clamp((y - H * 0.06f) / (H * 0.12f)) * Clamp((H * 0.94f - y) / (H * 0.12f));
                    if (a > 0.01f) DrawLine(dl, l, cx, y, H, a);
                }
                y += h;
            }
        }

        // the one card with his name
        if (float a = Card(47.0f, 53.0f) * alpha) {
            const float s1 = Size(H * 0.022f), s2 = Size(H * 0.05f), s3 = Size(H * 0.02f);
            const float y = H * 0.40f;
            Tracked(dl, Small(), s1, cx, y, "CREATED AND DIRECTED BY", HeadCol(a), s1 * 0.5f, a);
            Tracked(dl, Big(), s2, cx, y + s1 * 2.0f, "MUNTASIR KHAN", NameCol(a), s2 * 0.12f, a);
            Tracked(dl, Small(), s3, cx, y + s1 * 2.0f + s2 * 1.5f, "design  /  programming  /  3D art  /  sound and music", TextCol(a), s3 * 0.08f, a);
        }

        if (float a = Card(53.5f, 59.0f) * alpha) {
            const float s = Size(H * 0.04f);
            Tracked(dl, Big(), s, cx, H * 0.47f, "THANK YOU FOR PLAYING", NameCol(a), s * 0.2f, a);
        }

        // after the credits: in the dark, the lost-cell beacon blinks back on
        if (t > 60.0f) {
            const float u = t - 60.0f;
            const ImVec2 c(W * 0.5f, H * 0.5f);
            const float blink = (u > 1.0f && std::sin(u * 5.0f) > 0.6f) ? 1.0f : 0.0f;
            const float k = H / 1080.0f;
            dl->AddCircleFilled(c, 60.0f * k, IM_COL32(60, 180, 255, (int)(20.0f * blink * alpha)), 48);
            dl->AddCircleFilled(c, 26.0f * k, IM_COL32(110, 220, 255, (int)(60.0f * blink * alpha)), 32);
            dl->AddCircleFilled(c, 8.0f * k, IM_COL32(200, 245, 255, (int)(230.0f * blink * alpha)), 24);
            if (u > 1.0f) {
                const float ring = std::fmod(u * 0.9f, 1.0f);
                dl->AddCircle(c, (10.0f + 120.0f * ring) * k, IM_COL32(100, 230, 255, (int)(90.0f * (1.0f - ring) * alpha)), 64, 1.5f);
            }
        }

        // the keys, bottom right
        if (!done && t < 58.5f && canUse) {
            const float s = Size(H * 0.016f);
            const char* hint = "SPACE  faster     ESC  skip";
            const float w = TitleUi_Width(Small(), s, hint, s * 0.15f);
            Tracked(dl, Small(), s, W - w * 0.5f - W * 0.02f, H - s * 2.2f, hint, TextCol(0.6f * alpha), s * 0.15f, 0.6f * alpha);
        }
        return endedNow;
    }

private:
    enum Kind { HEAD, ROLE, NAME, SMALL, GAP };
    struct Line { Kind kind; const char* a; const char* b; };

    static constexpr float kRoll0 = 4.5f, kRoll1 = 46.0f, kEnd = 66.0f;
    float t = 0.0f;
    bool  on = false, done = false;

    // Everything in the roll. ROLE = role on the left of the middle line, name on the right.
    // (inside a function, so it builds in C++14 as well as C++17)
    static const Line* Lines(int& count) {
    static const Line kLines[] = {
        { HEAD,  "TEAM MJO  /  GAME 211 MIDSTONE", nullptr },
        { ROLE,  "Audio Programming (FMOD) and FMOD Studio Banks", "Jackie" },
        { ROLE,  "Heat System and Health Regeneration", "Oliver" },
        { GAP,   nullptr, nullptr },
        { HEAD,  "PLAYTESTERS", nullptr },
        { NAME,  "Miguel", nullptr }, { NAME, "Colin", nullptr }, { NAME, "Aaron", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "FRAMEWORK AND MATH LIBRARY", nullptr },
        { NAME,  "Scott Fielder", nullptr }, { SMALL, "Humber College", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "MUSIC", nullptr },
        { ROLE,  "Title Theme", "Alpha Wing EX theme, remixed" },
        { ROLE,  "\"Hidden T\"", "Enrico Sangiuliano" },
        { SMALL, "Drumcode  /  remix made with Ableton Live", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "ADDITIONAL SOUND", nullptr },
        { NAME,  "craigsmith", nullptr }, { SMALL, "Freesound  /  CC0", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "PLANET TEXTURES", nullptr },
        { NAME,  "Solar System Scope", nullptr }, { SMALL, "solarsystemscope.com  /  CC BY 4.0", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "FONTS", nullptr },
        { ROLE,  "Exo 2", "Natanael Gama" }, { SMALL, "SIL Open Font License", nullptr },
        { ROLE,  "Fixedsys Excelsior", "Darien Valentine" },
        { GAP,   nullptr, nullptr },
        { HEAD,  "TECHNOLOGY", nullptr },
        { SMALL, "Made with FMOD Studio by Firelight Technologies Pty Ltd.", nullptr },
        { SMALL, "SDL3   /   OpenGL   /   GLEW", nullptr },
        { SMALL, "Dear ImGui by Omar Cornut   /   tiny_obj_loader by Syoyo Fujita", nullptr },
        { SMALL, "Blender   /   Visual Studio", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "BASED ON", nullptr },
        { NAME,  "Alpha Wing EX", nullptr },
        { SMALL, "Macrospace, London, 2004  /  later Glu Mobile", nullptr },
        { SMALL, "All rights belong to their owners.", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "SPECIAL THANKS", nullptr },
        { NAME,  "My wife, for her support", nullptr },
        { NAME,  "My family", nullptr },
        { NAME,  "Juriel Garcia Sanchez", nullptr }, { SMALL, "GAME 211 instructor", nullptr },
        { GAP,   nullptr, nullptr }, { GAP, nullptr, nullptr },
        { SMALL, "Humber College Game Programming  /  2026", nullptr },
    };
    count = (int)(sizeof(kLines) / sizeof(kLines[0]));
    return kLines;
    }

    static float Clamp(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    static float Sm(float x) { x = Clamp(x); return x * x * (3.0f - 2.0f * x); }
    float Card(float t0, float t1) const { return Sm((t - t0) / 0.8f) * (1.0f - Sm((t - (t1 - 0.8f)) / 0.8f)); }

    // pixel fonts stay crisp at multiples of 8
    static float Size(float s) { return Fonts::look != 0 ? std::max(16.0f, std::round(s / 8.0f) * 8.0f) : s; }
    static ImFont* Small() { return Fonts::medium ? Fonts::medium : ImGui::GetFont(); }
    static ImFont* Big()   { return Fonts::title ? Fonts::title : Small(); }

    // the colors of the look that is on: headers in the accent (cyan in Smooth), names bright, the rest softer
    static ImU32 HeadCol(float a) {
        if (Theme::Current() == Theme::SMOOTH) return IM_COL32(115, 225, 255, (int)(255.0f * a));
        return Theme::Fade(Theme::Pal().accent, a);
    }
    static ImU32 NameCol(float a) {
        if (Theme::Current() == Theme::AMBER) return Theme::Fade(Theme::Pal().accent, a);   // Amber's title color is the dark shade
        return Theme::Fade(Theme::Pal().title, a);
    }
    static ImU32 TextCol(float a) { return Theme::Fade(Theme::Pal().text, a); }

    static float LineH(Kind k, float H) {
        switch (k) {
        case HEAD: return H * 0.042f; case ROLE: return H * 0.036f; case NAME: return H * 0.036f;
        case SMALL: return H * 0.028f; default: return H * 0.040f;
        }
    }

    static float TitleUi_Width(ImFont* f, float size, const char* text, float track) {
        float w = 0.0f; int n = 0;
        for (const char* p = text; *p; p++, n++) { char s[2] = { *p, 0 }; w += f->CalcTextSizeA(size, 10000.0f, 0.0f, s).x; }
        return w + track * (float)std::max(0, n - 1);
    }

    // text with letter spacing, centered on cx, with a soft shadow under it so it reads over a bright planet
    static void Tracked(ImDrawList* dl, ImFont* f, float size, float cx, float y, const char* text, ImU32 col, float track, float a) {
        const float w = TitleUi_Width(f, size, text, track);
        const float sh = std::max(1.0f, std::round(size / 14.0f));
        for (int pass = 0; pass < 2; pass++) {
            float x = cx - w * 0.5f;
            const ImU32 c = pass == 0 ? IM_COL32(0, 0, 0, (int)(190.0f * a)) : col;
            const float o = pass == 0 ? sh : 0.0f;
            for (const char* p = text; *p; p++) {
                char s[2] = { *p, 0 };
                dl->AddText(f, size, ImVec2(x + o, y + o), c, s);
                x += f->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + track;
            }
        }
    }
    static void Plain(ImDrawList* dl, ImFont* f, float size, float x, float y, const char* text, ImU32 col, float a) {
        const float sh = std::max(1.0f, std::round(size / 14.0f));
        dl->AddText(f, size, ImVec2(x + sh, y + sh), IM_COL32(0, 0, 0, (int)(190.0f * a)), text);
        dl->AddText(f, size, ImVec2(x, y), col, text);
    }

    void DrawLine(ImDrawList* dl, const Line& l, float cx, float y, float H, float a) const {
        ImFont* f = Small();
        switch (l.kind) {
        case HEAD: { const float s = Size(H * 0.018f); Tracked(dl, f, s, cx, y + H * 0.012f, l.a, HeadCol(a), s * 0.35f, a); break; }
        case NAME: { const float s = Size(H * 0.026f); Tracked(dl, f, s, cx, y + H * 0.004f, l.a, NameCol(a), 0.0f, a); break; }
        case SMALL:{ const float s = Size(H * 0.017f); Tracked(dl, f, s, cx, y + H * 0.004f, l.a, TextCol(a), 0.0f, a); break; }
        case ROLE: {
            const float sr = Size(H * 0.019f), sn = Size(H * 0.024f), gap = H * 0.013f;
            const float rw = f->CalcTextSizeA(sr, 10000.0f, 0.0f, l.a).x;
            Plain(dl, f, sr, cx - gap - rw, y + H * 0.008f, l.a, TextCol(a), a);
            Plain(dl, f, sn, cx + gap, y + H * 0.004f, l.b, NameCol(a), a);
            break; }
        default: break;
        }
    }
};

#endif // CREDITS_ROLL_H
