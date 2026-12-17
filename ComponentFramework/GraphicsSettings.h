// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  GraphicsSettings: the GRAPHICS part of the settings (title Settings page and the pause menu share it).
//
// One preset sets everything (Low, Medium, High, Ultra). Changing any single option after that shows "Custom".
// The values live in SaveData::current (saved in settings.dat with the other video settings) and the game
// reads them every frame, so every change shows at once, no restart.
//
//   Render scale  how big the Smooth picture is drawn before it is stretched to the screen (the biggest speed win)
//   Glow          Off / Soft (one blur instead of two) / Full
//   Sky detail    how sharp the nebula and the black hole are drawn (the small sky picture)
//   Particles     how many sparks and embers an explosion makes
//   Show FPS      a small frame counter in the top right corner

#pragma once
#include "SaveData.h"
#include "imgui.h"
#include <algorithm>
#include <cfloat>

namespace Gfx {

enum Preset { LOW = 0, MEDIUM = 1, HIGH = 2, ULTRA = 3, CUSTOM = 4 };

inline const char* kPresetNames[] = { "Low", "Medium", "High", "Ultra", "Custom" };

struct Values { float renderScale; int glow; int sky; int particles; };
inline const Values kPresets[4] = {
    { 0.60f, 0, 0, 0 },   // Low
    { 0.80f, 1, 1, 1 },   // Medium
    { 1.00f, 2, 2, 2 },   // High (how the game looked before the settings)
    { 1.00f, 2, 3, 2 },   // Ultra (a sharper sky)
};

inline void ApplyPreset(SaveData& s, int p) {
    if (p < 0 || p > ULTRA) return;
    s.gfxPreset   = p;
    s.renderScale = kPresets[p].renderScale;
    s.glowQuality = kPresets[p].glow;
    s.skyDetail   = kPresets[p].sky;
    s.particles   = kPresets[p].particles;
}

// after a single option changed: is it still exactly one of the presets?
inline int MatchPreset(const SaveData& s) {
    for (int p = 0; p <= ULTRA; p++) {
        const Values& v = kPresets[p];
        if (std::abs(v.renderScale - s.renderScale) < 0.01f && v.glow == s.glowQuality &&
            v.sky == s.skyDetail && v.particles == s.particles) return p;
    }
    return CUSTOM;
}

// what the game uses
inline float SkyFactor()      { static const float f[4] = { 0.65f, 0.82f, 1.0f, 1.45f }; return f[std::clamp(SaveData::current.skyDetail, 0, 3)]; }
inline float ParticleAmount() { static const float a[3] = { 0.35f, 0.65f, 1.0f };        return a[std::clamp(SaveData::current.particles, 0, 2)]; }
inline int   GlowPasses()     { return std::clamp(SaveData::current.glowQuality, 0, 2); }
inline float RenderScale()    { return std::clamp(SaveData::current.renderScale, 0.5f, 1.0f); }

// A row of choices (like radio buttons, but in the theme). Returns true when it changed.
inline bool Choice(const char* id, int& value, const char* const* names, int count) {
    bool changed = false;
    ImGui::PushID(id);
    for (int i = 0; i < count; i++) {
        if (i > 0) ImGui::SameLine();
        if (ImGui::RadioButton(names[i], value == i) && value != i) { value = i; changed = true; }
    }
    ImGui::PopID();
    return changed;
}

// How wide the GRAPHICS rows need to be (the longest is Sky: the label and four choices), for a menu in the given font and
// text size with Theme::PushMenuSpacing. A box that shows Draw is at least this wide inside, so no choice is cut at the edge.
inline float NeededWidth(ImFont* f, float size) {
    const float k = size / 24.0f;                                // Theme::PushMenuSpacing
    const float itemSp = 12.0f * k, framePadY = 6.0f * k;
    const float inner = ImGui::GetStyle().ItemInnerSpacing.x;
    auto tw = [&](const char* t) { return f->CalcTextSizeA(size, FLT_MAX, 0.0f, t).x; };
    float w = tw("Particles") + itemSp * 2.0f;                   // the label column
    static const char* sky[] = { "Low", "Medium", "High", "Ultra" };
    for (const char* n : sky) w += (size + framePadY * 2.0f) + inner + tw(n) + itemSp;   // circle, gap, name, gap
    return w;
}

// Draws the GRAPHICS section. x = where the rows start (pause menu), width = how wide the sliders are.
// Returns true when something changed (the caller saves settings.dat).
inline bool Draw(float x, float width, ImU32 headerColor, bool showHeader = true) {
    SaveData& s = SaveData::current;
    bool changed = false;
    auto row = [&]() { if (x >= 0.0f) ImGui::SetCursorPosX(x); };

    if (showHeader) { row(); ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(headerColor), "GRAPHICS"); }

    // one column of labels, every box or choice starts after the longest label (compact: one row per setting)
    const float x0 = (x >= 0.0f ? x : ImGui::GetCursorPosX());
    const float labelEnd = x0 + ImGui::CalcTextSize("Particles").x + ImGui::GetStyle().ItemSpacing.x * 2.0f;
    const float boxW = std::max(80.0f, width - (labelEnd - x0));   // the boxes end at the right edge in every font
    row(); ImGui::AlignTextToFramePadding(); ImGui::Text("Quality");
    ImGui::SameLine(labelEnd);
    int preset = std::clamp(s.gfxPreset, 0, (int)CUSTOM);
    ImGui::SetNextItemWidth(boxW);
    if (ImGui::Combo("##gfxpreset", &preset, kPresetNames, preset == CUSTOM ? 5 : 4) && preset != CUSTOM) {
        ApplyPreset(s, preset);
        changed = true;
    }

    bool one = false;   // a single option changed (the preset becomes Custom, or matches one again)
    row(); ImGui::AlignTextToFramePadding(); ImGui::Text("Scale");   // render scale (Smooth only)
    ImGui::SameLine(labelEnd);
    ImGui::SetNextItemWidth(boxW);
    if (ImGui::SliderFloat("##gfxscale", &s.renderScale, 0.5f, 1.0f, "%.2f x")) one = true;

    static const char* glowNames[]  = { "Off", "Soft", "Full" };
    static const char* skyNames[]   = { "Low", "Medium", "High", "Ultra" };
    static const char* partNames[]  = { "Low", "Medium", "High" };
    row(); ImGui::AlignTextToFramePadding(); ImGui::Text("Glow");      ImGui::SameLine(labelEnd); one |= Choice("glow", s.glowQuality, glowNames, 3);
    row(); ImGui::AlignTextToFramePadding(); ImGui::Text("Sky");       ImGui::SameLine(labelEnd); one |= Choice("sky",  s.skyDetail,   skyNames,  4);
    row(); ImGui::AlignTextToFramePadding(); ImGui::Text("Particles"); ImGui::SameLine(labelEnd); one |= Choice("part", s.particles,   partNames, 3);

    row();
    if (ImGui::Checkbox("Show FPS", &s.showFps)) changed = true;
    row();
    if (ImGui::Checkbox("Show controls (Caps Lock)", &s.showControls)) changed = true;   // the on-screen keys and mouse

    if (one) { s.gfxPreset = MatchPreset(s); changed = true; }
    return changed;
}

}  // namespace Gfx
