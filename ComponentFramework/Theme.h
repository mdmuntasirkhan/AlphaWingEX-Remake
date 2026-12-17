#pragma once
// Theme.h: every look of the game (P key) has its own menus. This file knows how to draw them, so the menus only say
// "a window here, a title, a button" and the look that is on decides how it looks.
//
//   0 SMOOTH  clean flight display: dark see-through box, thin light border with bright corner marks, Exo 2 spaced out,
//             the picked item is a solid white bar.
//   1 PIXEL   bright arcade: dark purple box, hot pink pixel border with a cyan line inside, yellow title with a pink
//             shadow, pink items, the picked item is a cyan bar with a pixel arrow.
//   2 AMBER   old amber screen: only 4 shades of amber, a solid amber title band, the picked item is an amber bar with ">".
//   3 ASCII   ship computer: a border made of + - | characters, the title as ASCII art, "> [ RESUME ] _".
//
// No rounded corners anywhere. Menu text is big (the 32 pixel fonts). Menus work with the mouse and with
// W/S or the arrow keys plus Enter (see BeginMenu).
//
// Use:
//   Theme::PushWindowStyle();  ImGui::Begin(...);  Theme::DecorateWindow();
//   Theme::Title("PAUSED");
//   Theme::BeginMenu("pause");
//   if (Theme::Item("RESUME", ImVec2(w, 0))) ...
//   Theme::EndMenu();
//   Theme::Hint("W/S SELECT   ENTER CONFIRM   ESC BACK");
//   ImGui::End();  Theme::PopWindowStyle();
#include "imgui.h"
#include "imgui_internal.h"   // only for GetItemFlags (is the button disabled?)
#include "Fonts.h"
#include "AsciiBanner.h"
#include <algorithm>
#include <cfloat>
#include <cstring>
#include <cmath>
#include <string>
#include <unordered_map>

namespace Theme {

// ONE text size for every menu: the main title list, the buttons and everything inside the pages
// (settings, profiles, credits, pause settings), so they all match. It grows with the screen:
// 24 pixels at 1080p, 32 at 1440p, 48 at 4K. The pixel fonts stay at a multiple of 8, so their letters stay crisp.
inline float MenuTextSize() {
    const float H = ImGui::GetIO().DisplaySize.y;
    if (Fonts::look == 1 || Fonts::look == 2 || Fonts::look == 3) return std::max(16.0f, std::floor(H * 0.0235f / 8.0f) * 8.0f);   // 16 at 720p
    return std::max(16.0f, std::round(H * 0.0235f));                                                                               // 17 at 720p
}
// Bigger boxes around sliders and buttons to match the bigger text
inline void PushMenuSpacing() {
    const float s = MenuTextSize() / 24.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f * s, 6.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,  ImVec2(12.0f * s, 9.0f * s));
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize,  14.0f * s);
}
inline void PopMenuSpacing() { ImGui::PopStyleVar(3); }



    enum Look { SMOOTH = 0, PIXEL = 1, AMBER = 2, ASCII = 3 };
    inline int Current() { return Fonts::look; }

    struct Palette {
        ImU32 bg, border, accent, title, titleShadow, text, selBg, selText, hint;
    };
    inline const Palette& Pal() {
        static const Palette p[4] = {
            // SMOOTH
            { IM_COL32(8, 16, 30, 205),  IM_COL32(140, 200, 240, 230), IM_COL32(225, 240, 255, 255), IM_COL32(235, 245, 255, 255),
              IM_COL32(0, 0, 0, 0),      IM_COL32(170, 200, 225, 255), IM_COL32(225, 240, 255, 255), IM_COL32(8, 16, 30, 255), IM_COL32(120, 160, 195, 255) },
            // PIXEL
            { IM_COL32(18, 8, 40, 245),  IM_COL32(255, 40, 160, 255),  IM_COL32(0, 230, 255, 255),   IM_COL32(255, 240, 80, 255),
              IM_COL32(255, 40, 160, 255), IM_COL32(255, 140, 220, 255), IM_COL32(0, 230, 255, 255),  IM_COL32(18, 8, 40, 255),  IM_COL32(120, 90, 200, 255) },
            // AMBER (the 4 shades: 20,10,4  90,40,6  190,100,20  255,190,80)
            { IM_COL32(20, 10, 4, 250),  IM_COL32(255, 190, 80, 255),  IM_COL32(255, 190, 80, 255),  IM_COL32(20, 10, 4, 255),
              IM_COL32(0, 0, 0, 0),      IM_COL32(190, 100, 20, 255),  IM_COL32(190, 100, 20, 255),  IM_COL32(20, 10, 4, 255),  IM_COL32(90, 40, 6, 255) },
            // ASCII
            { IM_COL32(2, 8, 14, 245),   IM_COL32(60, 120, 140, 255),  IM_COL32(0, 217, 255, 255),   IM_COL32(0, 217, 255, 255),
              IM_COL32(0, 0, 0, 0),      IM_COL32(70, 130, 150, 255),  IM_COL32(0, 0, 0, 0),         IM_COL32(0, 217, 255, 255), IM_COL32(170, 235, 255, 255) },
        };
        return p[std::max(0, std::min(3, Current()))];
    }
    inline ImVec4 V(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
    inline ImU32 Fade(ImU32 c, float a) { ImVec4 v = V(c); v.w *= a; return ImGui::ColorConvertFloat4ToU32(v); }

    inline ImFont* ItemFont()  { return Fonts::large ? Fonts::large : ImGui::GetFont(); }   // 32 in both font sets
    inline ImFont* TitleFont() { return Current() == SMOOTH ? (Fonts::title ? Fonts::title : ItemFont()) : (Fonts::huge ? Fonts::huge : ItemFont()); }
    inline ImFont* HintFont()  { return Fonts::body ? Fonts::body : ImGui::GetFont(); }

    inline bool CursorOn() { return std::fmod(ImGui::GetTime(), 0.8) < 0.45; }

    // Text with extra space between the letters (the smooth look)
    inline void Spaced(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 col, const char* text, float track) {
        if (size < 1.0f) return;
        char s[2] = { 0, 0 };
        for (const char* c = text; *c; c++) { s[0] = *c; dl->AddText(f, size, p, col, s); p.x += f->CalcTextSizeA(size, FLT_MAX, 0.0f, s).x + track; }
    }
    inline float SpacedWidth(ImFont* f, float size, const char* text, float track) {
        const int n = (int)std::strlen(text);
        return f->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x + track * std::max(0, n - 1);
    }

    // ---- window style: 9 colors and 5 sizes, PopWindowStyle takes the same off again ----
    inline void PushWindowStyle() {
        const Palette& p = Pal();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);   // the border is drawn by DecorateWindow
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(30.0f, 28.0f));   // room for the thick borders
        ImGui::PushStyleColor(ImGuiCol_WindowBg,       V(p.bg));
        ImGui::PushStyleColor(ImGuiCol_Text,           V(Current() == SMOOTH ? IM_COL32(205, 225, 245, 255) : p.text));
        ImGui::PushStyleColor(ImGuiCol_Separator,      V(Fade(p.border, 0.6f)));
        ImGui::PushStyleColor(ImGuiCol_FrameBg,        V(Fade(p.accent, 0.15f)));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, V(Fade(p.accent, 0.30f)));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab,     V(p.accent));
        ImGui::PushStyleColor(ImGuiCol_CheckMark,      V(p.accent));
        ImGui::PushStyleColor(ImGuiCol_Button,         V(Fade(p.accent, 0.20f)));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,  V(Fade(p.accent, 0.45f)));
    }
    inline void PopWindowStyle() { ImGui::PopStyleColor(9); ImGui::PopStyleVar(5); }

    // ---- the border (and, if fill, the inside) of a box. Each look has its own border. ----
    inline void Frame(ImDrawList* dl, ImVec2 a, ImVec2 b, float alpha = 1.0f, bool fill = true) {
        const Palette& p = Pal();
        if (fill) dl->AddRectFilled(a, b, Fade(p.bg, alpha));
        const ImU32 border = Fade(p.border, alpha), accent = Fade(p.accent, alpha);
        switch (Current()) {
        case SMOOTH: {
            dl->AddRect(a, b, border, 0.0f, 0, 1.0f);
            const float L = 18.0f, t = 3.0f;
            dl->AddRectFilled(a, ImVec2(a.x + L, a.y + t), accent);             dl->AddRectFilled(a, ImVec2(a.x + t, a.y + L), accent);
            dl->AddRectFilled(ImVec2(b.x - L, a.y), ImVec2(b.x, a.y + t), accent); dl->AddRectFilled(ImVec2(b.x - t, a.y), ImVec2(b.x, a.y + L), accent);
            dl->AddRectFilled(ImVec2(a.x, b.y - t), ImVec2(a.x + L, b.y), accent); dl->AddRectFilled(ImVec2(a.x, b.y - L), ImVec2(a.x + t, b.y), accent);
            dl->AddRectFilled(ImVec2(b.x - L, b.y - t), b, accent);              dl->AddRectFilled(ImVec2(b.x - t, b.y - L), b, accent);
            break; }
        case PIXEL: {
            const float P = 4.0f;
            dl->AddRect(ImVec2(a.x + P, a.y + P), ImVec2(b.x - P, b.y - P), border, 0.0f, 0, 2.0f * P);   // thick pink
            dl->AddRect(ImVec2(a.x + 3.5f * P, a.y + 3.5f * P), ImVec2(b.x - 3.5f * P, b.y - 3.5f * P), accent, 0.0f, 0, P);   // thin cyan inside
            break; }
        case AMBER: {
            const float P = 6.0f;
            dl->AddRect(ImVec2(a.x + P * 0.5f, a.y + P * 0.5f), ImVec2(b.x - P * 0.5f, b.y - P * 0.5f), border, 0.0f, 0, P);
            break; }
        case ASCII: {
            ImFont* f = HintFont();
            const float size = 24.0f;
            const float cw = f->CalcTextSizeA(size, FLT_MAX, 0.0f, "-").x;
            const int cols = std::max(2, (int)((b.x - a.x) / cw));
            const int rows = std::max(2, (int)((b.y - a.y) / size));
            const std::string edge = "+" + std::string(cols - 2, '-') + "+";
            dl->AddText(f, size, a, border, edge.c_str());
            dl->AddText(f, size, ImVec2(a.x, b.y - size), border, edge.c_str());
            for (int r = 1; r < rows - 1; r++) {
                dl->AddText(f, size, ImVec2(a.x, a.y + r * size), border, "|");
                dl->AddText(f, size, ImVec2(a.x + (cols - 1) * cw, a.y + r * size), border, "|");
            }
            break; }
        }
    }

    // ---- the border of the current window (call right after ImGui::Begin) ----
    inline void DecorateWindow() {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 a = ImGui::GetWindowPos();
        const ImVec2 b(a.x + ImGui::GetWindowSize().x, a.y + ImGui::GetWindowSize().y);
        dl->PushClipRect(a, b, false);
        Frame(dl, a, b, ImGui::GetStyle().Alpha, false);
        dl->PopClipRect();
    }

    // ---- the big title at the top of a window ----
    inline void Title(const char* text) {
        const Palette& p = Pal();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 cur = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        float h = 0.0f;
        const float k = MenuTextSize() / 24.0f;                              // grows with the screen like the rest of the menu
        const float px = std::max(32.0f, std::round(64.0f * k / 16.0f) * 16.0f);   // pixel letters at a multiple of 16
        switch (Current()) {
        case SMOOTH: {
            ImFont* f = TitleFont(); const float s = 48.0f * k;
            Spaced(dl, f, s, ImVec2(cur.x + 6.0f * k, cur.y), p.title, text, 10.0f * k);
            dl->AddRectFilled(ImVec2(cur.x + 6.0f * k, cur.y + s + 10.0f * k), ImVec2(cur.x + 106.0f * k, cur.y + s + 12.0f * k), IM_COL32(120, 200, 255, 255));
            h = s + 26.0f * k; break; }
        case PIXEL: {
            ImFont* f = TitleFont(); const float s = px; const float sh = std::round(s / 16.0f);   // 4 px at 64, 8 px at 128
            dl->AddText(f, s, ImVec2(cur.x + 6.0f + sh, cur.y + sh), p.titleShadow, text);
            dl->AddText(f, s, ImVec2(cur.x + 6.0f, cur.y), p.title, text);
            h = s + 12.0f * k; break; }
        case AMBER: {
            ImFont* f = TitleFont(); const float s = px;
            dl->AddRectFilled(ImVec2(cur.x - 4.0f, cur.y), ImVec2(cur.x + w + 4.0f, cur.y + s + 20.0f * k), Pal().accent);
            dl->AddText(f, s, ImVec2(cur.x + 14.0f * k, cur.y + 10.0f * k), p.title, text);
            h = s + 32.0f * k; break; }
        case ASCII: {
            const float s = std::round(16.0f * k);
            const ImVec2 sz = AsciiBanner::Size(HintFont(), text, s);
            AsciiBanner::Draw(dl, HintFont(), s, ImVec2(cur.x + w * 0.5f, cur.y + 6.0f * k), text, p.title, ImGui::GetTime());
            h = sz.y + 16.0f * k; break; }
        }
        ImGui::Dummy(ImVec2(w, h));
    }

    // How wide Title(text) is in the look that is on (a window that shows the title must be at least this wide inside)
    inline float TitleWidth(const char* text) {
        const float k  = MenuTextSize() / 24.0f;
        const float px = std::max(32.0f, std::round(64.0f * k / 16.0f) * 16.0f);
        switch (Current()) {
        case SMOOTH: { const float s = 48.0f * k; const float n = (float)std::strlen(text);
                       return 6.0f * k + TitleFont()->CalcTextSizeA(s, FLT_MAX, 0.0f, text).x + 10.0f * k * std::max(0.0f, n - 1.0f); }
        case PIXEL:  return 6.0f + std::round(px / 16.0f) + TitleFont()->CalcTextSizeA(px, FLT_MAX, 0.0f, text).x;
        case AMBER:  return 14.0f * k + TitleFont()->CalcTextSizeA(px, FLT_MAX, 0.0f, text).x;
        case ASCII:  return AsciiBanner::Size(HintFont(), text, std::round(16.0f * k)).x;
        }
        return 0.0f;
    }

    // ---- the small hint line ----
    inline void Hint(const char* text) {
        const Palette& p = Pal();
        std::string t = Current() == ASCII ? std::string("SYS> ") + text : std::string(text);
        ImFont* f = Fonts::medium ? Fonts::medium : ImGui::GetFont();   // 24 pixel font / 22 Exo 2
        ImGui::PushFont(f, f->LegacySize);
        ImGui::PushStyleColor(ImGuiCol_Text, V(p.hint));
        ImGui::TextUnformatted(t.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    // ---- keyboard: one list of items per menu, W/S or the arrows move, Enter picks ----
    struct MenuState { int sel = 0; int count = 0; int lastCount = 0; bool enter = false; };
    inline MenuState*& CurrentMenu() { static MenuState* m = nullptr; return m; }
    inline void BeginMenu(const char* id) {
        static std::unordered_map<std::string, MenuState> menus;
        MenuState& m = menus[id];
        CurrentMenu() = &m;
        m.lastCount = m.count; m.count = 0; m.enter = false;
        if (m.lastCount <= 0) return;
        const bool typing = ImGui::GetIO().WantTextInput;   // while typing a name, W and S are letters
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || (!typing && ImGui::IsKeyPressed(ImGuiKey_S))) m.sel = (m.sel + 1) % m.lastCount;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)   || (!typing && ImGui::IsKeyPressed(ImGuiKey_W))) m.sel = (m.sel + m.lastCount - 1) % m.lastCount;
        if (m.sel >= m.lastCount) m.sel = 0;
        m.enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    }
    inline void EndMenu() { CurrentMenu() = nullptr; }

    // How one menu item looks, in a rectangle. hot = picked (mouse or keys).
    inline void DrawItem(ImDrawList* dl, ImVec2 a, ImVec2 b, const char* label, bool hot,
                         float alpha = 1.0f, bool disabled = false, float centeredTextSize = 0.0f) {
        const Palette& p = Pal();
        ImFont* f = ItemFont();
        const bool centered = centeredTextSize > 0.0f;
        const float s = std::min(centered ? centeredTextSize : MenuTextSize(), (b.y - a.y) * 0.85f);
        if (s < 4.0f) return;   // a row with no height (clipped, or the first frame of a list): nothing to draw (a 0 size text stops ImGui)
        const float ty = (a.y + b.y - s) * 0.5f;
        const auto textX = [=](const char* shown, float inset, float tracking = 0.0f) {
            if (!centered) return a.x + inset;
            return (a.x + b.x - SpacedWidth(f, s, shown, tracking)) * 0.5f;
        };
        ImU32 text = disabled ? Fade(p.text, 0.4f) : p.text;
        switch (Current()) {
        case SMOOTH:
            if (hot) { dl->AddRectFilled(a, b, Fade(p.selBg, alpha)); text = p.selText; }
            Spaced(dl, f, s, ImVec2(textX(label, 22.0f, 4.0f), ty), Fade(text, alpha), label, 4.0f);
            break;
        case PIXEL:
            if (hot) {
                dl->AddRectFilled(a, b, Fade(p.selBg, alpha)); text = p.selText;
                const float P = centered ? std::min(4.0f, s / 8.0f) : 4.0f;
                const float ax = centered ? textX(label, 44.0f) - 7.0f * P : a.x + 12.0f;
                const float ay = (a.y + b.y) * 0.5f - 5.0f * P * 0.5f - 2.0f;
                for (int r = 0; r < 5; r++) dl->AddRectFilled(ImVec2(ax + r * P, ay + r * P * 0.5f), ImVec2(ax + r * P + P, ay + (10 - r) * P * 0.5f), Fade(p.selText, alpha));
            }
            dl->AddText(f, s, ImVec2(textX(label, 44.0f), ty), Fade(text, alpha), label);
            break;
        case AMBER: {
            if (hot) { dl->AddRectFilled(a, b, Fade(p.selBg, alpha)); text = p.selText; }
            const std::string t = (hot ? "> " : "  ") + std::string(label);
            const float x = centered ? textX(label, 14.0f) - f->CalcTextSizeA(s, FLT_MAX, 0.0f, hot ? "> " : "  ").x
                : a.x + 14.0f;
            dl->AddText(f, s, ImVec2(x, ty), Fade(text, alpha), t.c_str());
            break; }
        case ASCII: {
            const std::string t = hot ? "> [ " + std::string(label) + " ]" + (CursorOn() ? " _" : "  ") : "  [ " + std::string(label) + " ]";
            const float x = centered ? textX(label, 10.0f) -
                f->CalcTextSizeA(s, FLT_MAX, 0.0f, hot ? "> [ " : "  [ ").x : a.x + 10.0f;
            dl->AddText(f, s, ImVec2(x, ty), Fade(hot ? p.selText : text, alpha), t.c_str());
            break; }
        }
    }

    // A menu button. size.x 0 = as wide as the window, size.y 0 = the normal height.
    // was the last Item() the picked one? (a list can scroll to keep it in view)
    inline bool& LastItemHot() { static bool hot = false; return hot; }

    inline bool Item(const char* label, ImVec2 size = ImVec2(0, 0)) {
        std::string shown(label);
        const size_t hh = shown.find("##");
        if (hh != std::string::npos) shown = shown.substr(0, hh);
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        if (size.x <= 0.0f) size.x = size.x < 0.0f ? std::max(1.0f, avail.x + size.x + 1.0f) : avail.x;
        if (size.y <= 0.0f) size.y = MenuTextSize() * 1.6f;
        size.y = std::max(size.y, MenuTextSize() * 1.4f);    // always big enough for the menu text
        const bool clicked = ImGui::InvisibleButton(label, size);
        MenuState* m = CurrentMenu();
        int idx = -1;
        if (m) {
            idx = m->count++;
            const ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsItemHovered() && (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)) m->sel = idx;   // the mouse picks only when it moves
        }
        const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;   // inside BeginDisabled: shown dim, Enter does nothing
        const bool hot = m ? (m->sel == idx) : (ImGui::IsItemHovered() || ImGui::IsItemActive());
        DrawItem(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), shown.c_str(), hot, 1.0f, disabled);
        LastItemHot() = hot;
        return clicked || (hot && !disabled && m && m->enter);
    }

    // The big name on the title screen ("ALPHA WING EX"), centered on cx with its top at y. Returns its height.
    // size: the letter height for Smooth (0 = the old fixed 56). The pixel looks and ASCII scale from it.
    // dl = nullptr only measures (nothing is drawn): the title layout uses it to know the real height and width
    // of the name in the look that is on. outWidth (optional) gets the width.
    inline float Header(ImDrawList* dl, float cx, float y, const char* text, float alpha, float maxWidth, float size = 0.0f, float* outWidth = nullptr) {
        const Palette& p = Pal();
        const float k = size > 0.0f ? size / 56.0f : 1.0f;
        switch (Current()) {
        case SMOOTH: {
            ImFont* f = Fonts::title ? Fonts::title : ImGui::GetFont();
            float s = 56.0f * k; float w = SpacedWidth(f, s, text, 12.0f * k);
            if (w > maxWidth) { s *= maxWidth / w; w = maxWidth; }
            if (outWidth) *outWidth = w;
            if (dl) Spaced(dl, f, s, ImVec2(cx - w * 0.5f, y), Fade(p.title, alpha), text, 12.0f * s / 56.0f);
            return s * 1.25f; }
        case PIXEL: case AMBER: {
            ImFont* f = Fonts::huge ? Fonts::huge : ImGui::GetFont();
            float s = std::max(32.0f, std::round(64.0f * k / 16.0f) * 16.0f); float w = f->CalcTextSizeA(s, FLT_MAX, 0.0f, text).x;   // a multiple of 16: crisp pixel letters
            if (w > maxWidth) { s = std::max(32.0f, std::floor(s * maxWidth / w / 16.0f) * 16.0f); w = f->CalcTextSizeA(s, FLT_MAX, 0.0f, text).x; }
            if (outWidth) *outWidth = w;
            const float sh = std::round(s / 13.0f);   // the pink shadow offset grows with the letters
            if (dl && Current() == PIXEL) dl->AddText(f, s, ImVec2(cx - w * 0.5f + sh, y + sh), Fade(p.titleShadow, alpha), text);
            if (dl) dl->AddText(f, s, ImVec2(cx - w * 0.5f, y), Fade(Current() == PIXEL ? p.title : p.accent, alpha), text);
            return s * 1.15f + sh; }
        case ASCII: default: {
            float s = std::max(12.0f, std::round(16.0f * k));
            const float w16 = AsciiBanner::Size(HintFont(), text, s).x;
            if (w16 > maxWidth) s = std::floor(s * maxWidth / w16);
            if (outWidth) *outWidth = AsciiBanner::Size(HintFont(), text, s).x;
            if (dl) AsciiBanner::Draw(dl, HintFont(), s, ImVec2(cx, y), text, Fade(p.title, alpha), ImGui::GetTime());
            return AsciiBanner::Size(HintFont(), text, s).y + 8.0f; }
        }
    }

    // Any menu can ask to switch to the next look (the title list, the pause menu, the corner widget).
    // The game scene picks the request up once a frame (TakeLookRequest) and changes the look.
    inline int& LookRequests() { static int n = 0; return n; }
    inline void RequestNextLook() { LookRequests()++; }
    inline int  TakeLookRequests() { const int n = LookRequests(); LookRequests() = 0; return n; }

    // Short name of a look, for the look badge
    inline const char* Name(int look) {
        static const char* n[4] = { "SMOOTH", "PIXEL", "AMBER", "ASCII" };
        return n[std::max(0, std::min(3, look))];
    }
// The title screen's right side as ONE group: the game name, REMAKE, a line, a gap, then the menu box.
// Everything is measured from the screen height, so it looks the same at 1080p, 1440p and 4K, and the whole
// group is centered up and down (it balances the ship on the left). TitleShot draws the name, TitleMenu the box.
struct TitleLayoutInfo {
    float cx;          // the middle of the group
    float room;        // the widest the name may be
    float nameH;       // the real height of the name in the look that is on (measured)
    float top;         // where the name starts
    float titleSize;   // the name's letter height
    float subSize;     // REMAKE
    float boxW;        // the width of the menu rows (about as wide as the name)
    float rowH, step;  // one menu row, and the distance from one row to the next
    float pad;         // inside the menu box, around the rows
    float rowsTop;     // where the first menu row starts
};
inline TitleLayoutInfo TitleLayout() {
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float W = ds.x, H = ds.y;
    TitleLayoutInfo L;
    const float S = MenuTextSize();
    L.titleSize = H * 0.05f;                       // 54 px at 1080p, 108 at 4K
    L.subSize   = H * 0.024f;
    L.rowH      = S * 2.1f;
    L.step      = L.rowH * 1.1f;
    L.pad       = H * 0.02f;
    L.room      = W * 0.368f;                     // the widest the name may be (the same as before, so its size does not change)
    if (Fonts::look != 0) L.subSize = std::max(16.0f, std::round(L.subSize / 8.0f) * 8.0f);   // pixel fonts: a multiple of 8, crisp
    // measure the name as it will really be drawn in this look (Smooth letters, pixel letters or the ASCII banner)
    float nameW = 0.0f;
    L.nameH = Header(nullptr, 0.0f, 0.0f, "ALPHA WING EX", 1.0f, L.room, L.titleSize, &nameW);
    L.boxW      = std::min(W * 0.36f, std::max(S * 12.0f, nameW));    // the menu is as wide as the name
    // The group sits on the right: its right edge (the menu box, or the name if that is wider) is the same small distance
    // from the screen edge in every look, so Smooth, Pixel, Amber and ASCII line up the same way.
    const float rightMargin = std::max(24.0f, W * 0.03f);
    L.cx        = W - rightMargin - std::max(L.boxW * 0.5f + L.pad, nameW * 0.5f);
    const float headerH = L.nameH + L.subSize * 1.9f;               // the name, REMAKE and the line
    const float gap     = H * 0.045f;
    const float menuH   = 4.0f * L.step + L.rowH + 2.0f * L.pad;     // 5 rows
    L.top     = std::max(H * 0.06f, H * 0.47f - (headerH + gap + menuH) * 0.5f);
    L.rowsTop = L.top + headerH + gap + L.pad;
    return L;
}
}
