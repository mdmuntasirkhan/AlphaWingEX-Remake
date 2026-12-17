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
//   59.3 s  done, right after THANK YOU FOR PLAYING has faded out (no black screen); the title menu fades back in
//           After the Spider boss (Begin(true)) THE END fades in instead and stays: it is the picture on screen while
//           the title loads (the screen holds still for a moment there), then the title blends in over it. Done at 61.2 s.
// SPACE (held) runs it 4 times faster, ESC fades whatever is on screen out quickly and ends. Header only, so the project file needs no new entry.

#include "imgui.h"
#include "Theme.h"
#include "Fonts.h"
#include <glew.h>
#include <SDL3_image/SDL_image.h>
#include <cmath>
#include <algorithm>

class CreditsRoll {
public:
    void Begin(bool theEndCard = false) { t = 0.0f; on = true; done = false; skip = -1.0f; theEnd = theEndCard; }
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
            if (canUse && skip < 0.0f && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) skip = 0.0f;   // skip: fade out what is on screen
            if (skip >= 0.0f) skip += dt;
            if (theEnd) { if (t >= kEndTheEnd || skip >= kSkipFade + 1.1f) { done = true; endedNow = true; } }
            else if (t >= kEnd || skip >= kSkipFade) { done = true; endedNow = true; }
        }

        const ImVec2 ds = ImGui::GetIO().DisplaySize;
        const float W = ds.x, H = ds.y;
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        const float cx = W * 0.66f;   // the right side: the ship floats on the left

        // THE END (after the Spider boss only): it fades in after THANK YOU FOR PLAYING (or right after an ESC skip)
        // and stays, also after the roll is done, so it is what holds on screen while the title loads
        if (theEnd) {
            const float endA = alpha * (skip >= 0.0f ? Sm((skip - 0.3f) / 0.8f) : Sm((t - 59.3f) / 1.2f));
            if (endA > 0.01f) {
                const float s1 = Size(H * 0.06f), s2 = Size(H * 0.018f);
                const float y = H * 0.44f;
                Tracked(dl, Big(), s1, cx, y, "THE END", NameCol(endA), s1 * 0.25f, endA);
                Tracked(dl, Small(), s2, cx, y + s1 * 1.6f, "returning to title", TextCol(0.8f * endA), s2 * 0.3f, 0.8f * endA);
            }
        }

        // ESC: everything fades out quickly (no black screen)
        if (skip >= 0.0f) alpha *= 1.0f - Sm(skip / kSkipFade);
        if (done) return endedNow;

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
            // everything he made, in two lines
            Tracked(dl, Small(), s3, cx, y + s1 * 2.0f + s2 * 1.5f, "game design  /  programming  /  UI and HUD", TextCol(a), s3 * 0.08f, a);
            Tracked(dl, Small(), s3, cx, y + s1 * 2.0f + s2 * 1.5f + s3 * 1.6f, "3D art  /  visual effects  /  sound and music", TextCol(a), s3 * 0.08f, a);
        }

        if (float a = Card(53.5f, 59.0f) * alpha) {
            const float s = Size(H * 0.04f);
            Tracked(dl, Big(), s, cx, H * 0.47f, "THANK YOU FOR PLAYING", NameCol(a), s * 0.2f, a);
        }

        // the keys, bottom right
        if (!done && skip < 0.0f && t < 58.5f && canUse) {
            const float s = Size(H * 0.016f);
            const char* hint = "SPACE  faster     ESC  skip";
            const float w = TitleUi_Width(Small(), s, hint, s * 0.15f);
            Tracked(dl, Small(), s, W - w * 0.5f - W * 0.02f, H - s * 2.2f, hint, TextCol(0.6f * alpha), s * 0.15f, 0.6f * alpha);
        }
        return endedNow;
    }

private:
    enum Kind { HEAD, ROLE, NAME, SMALL, GAP, LOGO };   // LOGO: the Humber logo (textures/ui/humber_logo_white.png)
    struct Line { Kind kind; const char* a; const char* b; };

    static constexpr float kRoll0 = 4.5f, kRoll1 = 46.0f, kEnd = 59.3f, kSkipFade = 0.5f, kEndTheEnd = 61.2f;
    float t = 0.0f;
    bool  on = false, done = false;
    float skip = -1.0f;   // time since ESC was pressed (-1 = not skipped)
    bool  theEnd = false; // after the Spider boss: THE END stays on screen at the end (see the top of the file)

    // Everything in the roll. ROLE = role on the left of the middle line, name on the right.
    // (inside a function, so it builds in C++14 as well as C++17)
    static const Line* Lines(int& count) {
    static const Line kLines[] = {
        { HEAD,  "TEAM MJO  /  GAME 211 MIDSTONE", nullptr },
        { ROLE,  "FMOD Audio, Linker Setup, Merging, HUD Concept, Bot03 Enemy", "Jacky (Yaoqiang Yu)" },
        { ROLE,  "Heat System and Upgrade System", "Oliver McCormack" },
        { GAP,   nullptr, nullptr },
        { HEAD,  "PLAYTESTERS", nullptr },
        { SMALL, "GAME 211 classmates", nullptr },
        { NAME,  "Eren Ayaz", nullptr }, { NAME, "Miguel Domingues", nullptr }, { NAME, "Colin Wuthmann", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "FRAMEWORK AND MATH LIBRARY", nullptr },
        { NAME,  "Scott Fielder", nullptr }, { SMALL, "Humber Polytechnic", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "MUSIC", nullptr },
        { ROLE,  "Title Theme", "Alpha Wing EX theme, remixed" },
        { ROLE,  "\"Hidden T\"", "Enrico Sangiuliano" },
        { SMALL, "released on Drumcode", nullptr },
        { SMALL, "remixed for this game in Ableton Live", nullptr },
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
        { HEAD,  "DEVELOPMENT ASSISTANT", nullptr },
        { NAME,  "Claude by Anthropic", nullptr },
        { SMALL, "research, prototyping and debugging support", nullptr },
        { SMALL, "all design, direction and final decisions made in-house", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "BASED ON", nullptr },
        { NAME,  "Alpha Wing EX", nullptr },
        { SMALL, "Macrospace, London, 2004  /  later Glu Mobile", nullptr },
        { SMALL, "All rights belong to their owners.", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "SPECIAL THANKS", nullptr },
        { NAME,  "My family and my wife, for their support", nullptr },
        { GAP,   nullptr, nullptr },
        { HEAD,  "INSTRUCTOR", nullptr },
        { NAME,  "Juriel Garcia Sanchez", nullptr },
        { SMALL, "GAME 211, Humber Polytechnic", nullptr },
        { GAP,   nullptr, nullptr }, { GAP, nullptr, nullptr },
        { LOGO,  nullptr, nullptr },
        { SMALL, "Game Programming  /  2026", nullptr },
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
        case SMALL: return H * 0.028f; case LOGO: return H * 0.39f * 215.0f / 800.0f + H * 0.03f; default: return H * 0.040f;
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

    // The Humber logo, the white version for dark screens (see-through, white instead of navy, the gold kept).
    // Loaded once, the first time it is needed, with smooth filtering so it stays clean when it is drawn smaller.
    static GLuint LogoTexture(int& w, int& h) {
        static GLuint tex = 0;
        static int tw = 0, th = 0;
        static bool tried = false;
        if (!tried) {
            tried = true;
            if (SDL_Surface* s = IMG_Load("textures/ui/humber_logo_white.png")) {
                if (SDL_Surface* rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32)) {
                    glGenTextures(1, &tex);
                    glBindTexture(GL_TEXTURE_2D, tex);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    glBindTexture(GL_TEXTURE_2D, 0);
                    tw = rgba->w; th = rgba->h;
                    SDL_DestroySurface(rgba);
                }
                SDL_DestroySurface(s);
            }
        }
        w = tw; h = th;
        return tex;
    }

    void DrawLine(ImDrawList* dl, const Line& l, float cx, float y, float H, float a) const {
        ImFont* f = Small();
        if (l.kind == LOGO) {
            int tw = 0, th = 0;
            const GLuint tex = LogoTexture(tw, th);
            if (tex && tw > 0) {
                const float w = std::round(H * 0.39f), h = std::round(w * (float)th / (float)tw);   // 420 px wide at 1080p
                const ImVec2 p0(std::round(cx - w * 0.5f), std::round(y + H * 0.01f));
                dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)tex), p0, ImVec2(p0.x + w, p0.y + h), ImVec2(0, 0), ImVec2(1, 1),
                             IM_COL32(255, 255, 255, (int)(255.0f * a)));
            }
            return;   // (if the file is missing, the space just stays empty)
        }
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
