#pragma once
// CoreHeat: shows the reactor core temperature of the ship, as a small thermal trace in the corner.
//
// The trace is a line graph of the last 6 seconds of core temperature, with no box around it.
// Two faint dashed lines mark where the heat turns amber and red. The numbers are kelvin (300 K cold, 1200 K at the limit).
// While the ship is overheated (the SCRAM) the label under the line says SCRAM and COOLING.
//
// The big SCRAM overlay (white flash and the "WEAPONS OFFLINE" text at the top) is switched off for now with kShowScramOverlay.
// The electricity around the shield now belongs to the shield, see ShieldFx.h.
//
// Usage:
//    coreHeat.Update(dt, player->GetHeatLevel(), player->GetHeatLockdown());   // every frame
//    coreHeat.DrawTrace(dl);
//    coreHeat.DrawOverlay(dl);
#include "imgui.h"
#include <cmath>
#include <cstdio>
#include <algorithm>

class CoreHeat {
public:
    // Tuning knobs
    static constexpr bool  kShowScramOverlay = false; // the white flash and the top text when overheated (parked until the heat look is decided)
    static constexpr float kAmberAt       = 50.0f;    // heat lines on the trace
    static constexpr float kRedAt         = 80.0f;
    static constexpr float kKelvinBase    = 300.0f;   // temperature at heat 0
    static constexpr float kKelvinPerHeat = 9.0f;     // heat 100 = 1200 K
    static constexpr float kDemoWidth     = 1480.0f;  // sizes below are "demo pixels" (screen width / 1480)
    static constexpr float kTraceX        = 26.0f;    // trace position: from the left edge
    static constexpr float kTraceBottom   = 26.0f;    // trace position: from the bottom edge to the bottom of the graph
    static constexpr float kTraceW        = 150.0f;
    static constexpr float kTraceH        = 40.0f;

    // Call once per frame. heat is 0 to 100. lockdown is true while the ship is overheated (the SCRAM).
    void Update(float dt, float heatNow, bool lockdown) {
        dt = std::min(dt, 0.05f);
        time += dt;
        const bool wasOver = over;
        over = lockdown;
        heat = std::min(100.0f, std::max(0.0f, heatNow));

        if (over && !wasOver) overTime = 0.0f;
        if (over) overTime += dt;
        if (!over && wasOver) online = 1.2f;
        online = std::max(0.0f, online - dt);

        histTimer += dt;
        while (histTimer >= 0.05f) {
            histTimer -= 0.05f;
            if (histCount < kHist) histData[histCount++] = heat;
            else { for (int i = 1; i < kHist; i++) histData[i - 1] = histData[i]; histData[kHist - 1] = heat; }
        }
    }

    // The thermal trace in the bottom-left corner (no box). The old place, still used when the shield position is not known.
    void DrawTrace(ImDrawList* dl) const {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float s = vp->Size.x / kDemoWidth;
        const float h = kTraceH * s;
        DrawTraceAt(dl, std::floor(vp->Pos.x + kTraceX * s), std::floor(vp->Pos.y + vp->Size.y - kTraceBottom * s - h), s);
    }

    // The thermal trace right under the health and shield bars, centered under the ship (c and ry come from HUDRenderer::GetShieldEllipse).
    // It sits below the small shield text ("SHIELD RECHARGING", "SHIELD ONLINE"). When the ship is so low that there is no room
    // under the bars, it goes above them instead, so it never leaves the screen.
    void DrawTraceUnder(ImDrawList* dl, ImVec2 c, float ry) const {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float s = vp->Size.x / kDemoWidth;
        const float w = kTraceW * s, h = kTraceH * s;
        const float barsBottom = c.y + ry * 1.45f;                       // the same line the shield text uses
        float y = barsBottom + 40.0f * s;                                // text row, then the CORE label row
        if (y + h > vp->Pos.y + vp->Size.y - 8.0f * s)
            y = c.y - ry * 1.45f - 12.0f * s - h;                        // above the top bar instead
        float x = c.x - w * 0.5f;
        x = std::max(vp->Pos.x + 6.0f * s, std::min(x, vp->Pos.x + vp->Size.x - w - 6.0f * s));
        DrawTraceAt(dl, std::floor(x), std::floor(y), s);
    }

    // The graph itself. x and y are the top-left corner, s is the screen scale (screen width / 1480).
    void DrawTraceAt(ImDrawList* dl, float x, float y, float s) const {
        const float w = kTraceW * s, h = kTraceH * s;
        const float line = std::max(1.5f, 1.8f * s);

        // Dashed lines at the amber and red levels
        const float dash = std::max(1.0f, 2.0f * s), gapW = std::max(2.0f, 4.0f * s);
        const float marks[2] = { kAmberAt, kRedAt };
        for (int m = 0; m < 2; m++) {
            const float yy = std::floor(y + h - h * marks[m] / 100.0f) + 0.5f;
            for (float xx = x; xx < x + w; xx += dash + gapW)
                dl->AddLine(ImVec2(xx, yy), ImVec2(std::min(xx + dash, x + w), yy), IM_COL32(150, 200, 240, 70), 1.0f);
        }

        // The line. Older parts fade out, and every piece takes the color of its heat.
        for (int i = 1; i < histCount; i++) {
            const float x0 = x + w * (float)(i - 1 + kHist - histCount) / (kHist - 1);
            const float x1 = x + w * (float)(i + kHist - histCount) / (kHist - 1);
            const float fade = std::min(1.0f, (float)(i + kHist - histCount) / 40.0f);
            dl->AddLine(ImVec2(x0, y + h - h * histData[i - 1] / 100.0f), ImVec2(x1, y + h - h * histData[i] / 100.0f),
                        Rgba(ZoneRGB(histData[i]), fade), line);
        }
        const float last = histCount > 0 ? histData[histCount - 1] : heat;
        dl->AddCircleFilled(ImVec2(x + w, y + h - h * last / 100.0f), std::max(2.0f, 2.5f * s), Rgba(ZoneRGB(last), 1.0f));

        // Small labels above the graph
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(9.0f, 10.5f * s);
        dl->AddText(font, fs, ImVec2(x, y - 15.0f * s), IM_COL32(127, 149, 171, 255), "CORE");
        char buf[48];
        if (over) {
            std::snprintf(buf, sizeof(buf), "SCRAM  COOLING %d%%", (int)(100.0f - heat + 0.5f));
            dl->AddText(font, fs, ImVec2(x + 40.0f * s, y - 15.0f * s), Blink(3.0f) ? Rgba(ZoneRGB(100.0f), 1.0f) : IM_COL32(122, 42, 38, 255), buf);
        } else {
            std::snprintf(buf, sizeof(buf), "%d K", (int)(kKelvinBase + heat * kKelvinPerHeat + 0.5f));
            dl->AddText(font, fs, ImVec2(x + 40.0f * s, y - 15.0f * s), Rgba(ZoneRGB(heat), 1.0f), buf);
        }
    }

    // SCRAM text at the top and the white flash when the overheat starts (parked, see kShowScramOverlay)
    void DrawOverlay(ImDrawList* dl) const {
        if (!kShowScramOverlay) return;
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float s = vp->Size.x / kDemoWidth;
        if (over && overTime < 0.25f)
            dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y),
                              IM_COL32(255, 255, 255, (int)(255.0f * 0.35f * (1.0f - overTime / 0.25f))));
        const char* text = nullptr;
        ImU32 col = 0;
        if (over)               { text = "SCRAM  WEAPONS OFFLINE"; col = Blink(3.0f) ? Rgba(ZoneRGB(100.0f), 1.0f) : IM_COL32(122, 42, 38, 255); }
        else if (online > 0.0f) { text = "REACTOR ONLINE";         col = Rgba(ZoneRGB(0.0f), std::min(1.0f, online * 3.0f)); }
        if (!text) return;
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(11.0f, 15.0f * s);
        const ImVec2 sz = font->CalcTextSizeA(fs, 100000.0f, 0.0f, text);
        dl->AddText(font, fs, ImVec2(std::floor(vp->Pos.x + vp->Size.x * 0.5f - sz.x * 0.5f), std::floor(vp->Pos.y + 40.0f * s)), col, text);
    }

private:
    static constexpr int kHist = 120;                    // 120 samples, 20 per second = 6 seconds

    float time = 0.0f;
    float heat = 0.0f;
    bool  over = false;
    float overTime = 0.0f;
    float online = 0.0f;
    float histData[kHist] = {};
    int   histCount = 0;
    float histTimer = 0.0f;

    bool Blink(float hz) const { return ((int)std::floor(time * hz * 2.0f)) % 2 == 0; }

    // ---- colors: cyan (cool), amber, red (hot) ----
    struct RGB { float r, g, b; };
    static RGB ZoneRGB(float heatValue) {                // the trace uses clear zones
        if (heatValue < kAmberAt) return { 79, 227, 255 };
        if (heatValue < kRedAt)   return { 255, 184, 74 };
        return { 255, 90, 78 };
    }
    static ImU32 Rgba(RGB c, float a) {
        return IM_COL32((int)c.r, (int)c.g, (int)c.b, (int)(std::min(1.0f, std::max(0.0f, a)) * 255.0f));
    }
};
