#pragma once
// TermUi.h: the "old ship computer" look for menus and messages, used only in the ASCII look (Fonts::IsAscii()).
// In Smooth and Pixel every function here does the normal thing, so callers can use them everywhere.
//
//   TermUi::Button("RESUME", size)   ASCII: "  [ RESUME ]", and under the mouse "> [ RESUME ] _" with a blinking cursor.
//                                    Otherwise: a normal ImGui::Button.
//   TermUi::PushStyle / PopStyle     ASCII: square corners, a dark terminal screen, thin cyan lines. Otherwise nothing.
//   TermUi::Typed(text, seconds)     the text typed out letter by letter (40 a second), with a blinking "_" at the end.
//   TermUi::Bar(fraction, cells)     "[######----]"
#include "imgui.h"
#include "Fonts.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace TermUi {

    inline bool On() { return Fonts::IsAscii(); }

    // the blinking cursor: on a bit more than half the time
    inline bool CursorOn() { return std::fmod(ImGui::GetTime(), 0.8) < 0.45; }

    // "RESUME##pause" -> "RESUME" (ImGui ids after ## are not shown)
    inline std::string Visible(const char* label) {
        std::string s(label);
        const size_t p = s.find("##");
        return p == std::string::npos ? s : s.substr(0, p);
    }

    inline bool Button(const char* label, ImVec2 size) {
        if (!On()) return ImGui::Button(label, size);
        const std::string text = Visible(label);
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float fs = ImGui::GetFontSize();
        const float textW = ImGui::CalcTextSize(("> [ " + text + " ] _").c_str()).x;
        if (size.x <= 0.0f) size.x = size.x < 0.0f ? std::max(1.0f, avail.x + size.x + 1.0f) : textW + fs;   // the same rules as ImGui::Button
        if (size.y <= 0.0f) size.y = fs * 1.8f;
        const bool pressed = ImGui::InvisibleButton(label, size);
        const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        const std::string shown = hot ? "> [ " + text + " ]" + (CursorOn() ? " _" : "  ") : "  [ " + text + " ]  ";
        const ImVec2 ts = ImGui::CalcTextSize(shown.c_str());
        const ImU32 col = hot ? IM_COL32(0, 217, 255, 255) : IM_COL32(70, 130, 150, 255);
        ImGui::GetWindowDrawList()->AddText(ImVec2((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f), col, shown.c_str());
        return pressed;
    }

    // 9 colors and 4 sizes are pushed, PopStyle takes the same off again. Nothing happens outside ASCII.
    inline void PushStyle() {
        if (!On()) return;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg,       ImVec4(0.01f, 0.03f, 0.055f, 0.95f));
        ImGui::PushStyleColor(ImGuiCol_Border,         ImVec4(0.00f, 0.85f, 1.00f, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_Text,           ImVec4(0.67f, 0.92f, 1.00f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Separator,      ImVec4(0.00f, 0.55f, 0.65f, 0.60f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0.00f, 0.12f, 0.16f, 0.80f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.00f, 0.22f, 0.28f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab,     ImVec4(0.00f, 0.85f, 1.00f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_CheckMark,      ImVec4(0.00f, 0.85f, 1.00f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_Header,         ImVec4(0.00f, 0.25f, 0.32f, 0.80f));
    }
    inline void PopStyle() {
        if (!On()) return;
        ImGui::PopStyleColor(9);
        ImGui::PopStyleVar(4);
    }

    // The first part of text that has been "typed" after this many seconds, plus the blinking cursor
    inline std::string Typed(const std::string& text, double seconds, double lettersPerSecond = 40.0) {
        size_t n = seconds <= 0.0 ? 0 : (size_t)(seconds * lettersPerSecond);
        if (n > text.size()) n = text.size();
        return text.substr(0, n) + (CursorOn() ? "_" : " ");
    }

    inline std::string Bar(float fraction, int cells, char full = '#', char empty = '.') {
        fraction = fraction < 0.0f ? 0.0f : (fraction > 1.0f ? 1.0f : fraction);
        const int on = (int)std::lround(fraction * cells);
        return "[" + std::string(on, full) + std::string(cells - on, empty) + "]";
    }
}
