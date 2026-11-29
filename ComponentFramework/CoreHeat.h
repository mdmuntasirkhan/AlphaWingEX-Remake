#pragma once
// CoreHeat: shows the reactor core temperature of the ship.
//
// Three parts, all drawn with ImGui (no shader, no art files):
//  1. The thermal trace: a small line graph of the last 6 seconds of core temperature, with no box around it.
//     Two faint dashed lines mark where the heat turns amber and red. The numbers are kelvin (300 K cold, 1200 K at the limit).
//  2. Electricity around the shield. It follows the heat smoothly: sparks start at kElectricStart, grow with the heat, and change
//     color from cyan to amber to red. During the overheat (SCRAM) the whole shield is electrocuted. While the core cools down
//     the same effect runs backward, gets weaker and cools from red to cyan, and ends with one last discharge and a ring.
//  3. The SCRAM text at the top and a short white flash when the overheat starts.
//
// Usage: Update every frame, then draw (after the shield bars):
//    coreHeat.Update(dt, player->GetHeatLevel(), player->GetHeatLockdown());
//    coreHeat.DrawShieldEffect(dl, shieldCenter, shieldRadiusX, shieldRadiusY);
//    coreHeat.DrawTrace(dl);
//    coreHeat.DrawOverlay(dl);
#include "imgui.h"
#include <vector>
#include <cmath>
#include <cstdio>
#include <algorithm>

class CoreHeat {
public:
    // Tuning knobs
    static constexpr float kElectricStart = 45.0f;    // heat where the first sparks show (make it smaller to start earlier)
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

        if (over && !wasOver) { overTime = 0.0f; pop = 0.0f; online = 0.0f; }
        if (over) overTime += dt;
        if (!over && wasOver) { online = 1.2f; pop = 0.6f; boltTimer = 1.0f; }       // the core is back: last discharge
        online = std::max(0.0f, online - dt);
        pop    = std::max(0.0f, pop - dt);

        // How strong the electricity is, 0 to 1. While overheated it follows the heat straight down to 0, so the cooldown is
        // the heating run in reverse. Otherwise it starts at kElectricStart.
        if (over) intensity = heat / 100.0f;
        else      intensity = std::min(1.0f, std::max(0.0f, (heat - kElectricStart) / (100.0f - kElectricStart)));

        histTimer += dt;
        while (histTimer >= 0.05f) {
            histTimer -= 0.05f;
            if (histCount < kHist) histData[histCount++] = heat;
            else { for (int i = 1; i < kHist; i++) histData[i - 1] = histData[i]; histData[kHist - 1] = heat; }
        }

        boltTimer += dt;                                   // new lightning shapes about 16 times a second
        if (boltTimer >= 0.06f) { boltTimer = 0.0f; rebuild = true; }
    }

    // Electricity around the shield. center and radii are in screen pixels.
    void DrawShieldEffect(ImDrawList* dl, ImVec2 c, float rx, float ry) {
        if (rebuild) { BuildBolts(rx, ry); rebuild = false; }
        const float k = std::min(2.0f, std::max(0.6f, ry / 57.0f));          // line widths grow with the shield size
        const float tint = pop > 0.0f ? 0.0f : std::max(intensity, 0.05f);

        // The shield outline takes the color of the heat
        if (intensity > 0.05f) {
            float a = 0.4f + 0.45f * intensity;
            if (over && intensity > 0.5f) a = Blink(6.0f) ? 0.95f : 0.6f;
            dl->AddEllipse(c, ImVec2(rx, ry), Rgba(HeatRGB(intensity), a), 0.0f, 64, (1.0f + intensity) * std::max(1.0f, k * 0.8f));
            if (over) {                                                         // a faint tint inside the shield while it is shocked
                const float fa = Blink(6.0f) ? 0.10f : 0.04f;
                dl->AddEllipseFilled(c, ImVec2(rx, ry), Rgba(HeatRGB(1.0f), fa * intensity), 0.0f, 64);
            }
        }

        if (pop > 0.0f) {                                                       // the ring that leaves the shield at the end
            const float u = 1.0f - pop / 0.6f;
            dl->AddEllipse(c, ImVec2(rx * (1.0f + 0.45f * u), ry * (1.0f + 0.45f * u)),
                           Rgba(HeatRGB(0.0f), 0.8f * (1.0f - u)), 0.0f, 64, (2.0f * (1.0f - u) + 0.5f) * std::max(1.0f, k * 0.8f));
        }

        for (const Bolt& b : bolts) DrawBolt(dl, c, b, tint, k);
    }

    // The thermal trace in the bottom-left corner (no box)
    void DrawTrace(ImDrawList* dl) const {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float s = vp->Size.x / kDemoWidth;
        const float w = kTraceW * s, h = kTraceH * s;
        const float x = std::floor(vp->Pos.x + kTraceX * s);
        const float y = std::floor(vp->Pos.y + vp->Size.y - kTraceBottom * s - h);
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
            dl->AddText(font, fs, ImVec2(x + 40.0f * s, y - 15.0f * s), Blink(3.0f) ? Rgba(HeatRGB(1.0f), 1.0f) : IM_COL32(122, 42, 38, 255), buf);
        } else {
            std::snprintf(buf, sizeof(buf), "%d K", (int)(kKelvinBase + heat * kKelvinPerHeat + 0.5f));
            dl->AddText(font, fs, ImVec2(x + 40.0f * s, y - 15.0f * s), Rgba(ZoneRGB(heat), 1.0f), buf);
        }
    }

    // SCRAM text at the top and the white flash when the overheat starts
    void DrawOverlay(ImDrawList* dl) const {
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        const float s = vp->Size.x / kDemoWidth;
        if (over && overTime < 0.25f)
            dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y),
                              IM_COL32(255, 255, 255, (int)(255.0f * 0.35f * (1.0f - overTime / 0.25f))));
        const char* text = nullptr;
        ImU32 col = 0;
        if (over)             { text = "SCRAM  WEAPONS OFFLINE"; col = Blink(3.0f) ? Rgba(HeatRGB(1.0f), 1.0f) : IM_COL32(122, 42, 38, 255); }
        else if (online > 0.0f) { text = "REACTOR ONLINE";          col = Rgba(HeatRGB(0.0f), std::min(1.0f, online * 3.0f)); }
        if (!text) return;
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(11.0f, 15.0f * s);
        const ImVec2 sz = font->CalcTextSizeA(fs, 100000.0f, 0.0f, text);
        dl->AddText(font, fs, ImVec2(std::floor(vp->Pos.x + vp->Size.x * 0.5f - sz.x * 0.5f), std::floor(vp->Pos.y + 40.0f * s)), col, text);
    }

    float GetIntensity() const { return intensity; }     // 0 to 1 (for tests)

private:
    struct Bolt {
        std::vector<ImVec2> pts;     // relative to the shield center
        bool   fork = false;
        int    forkAt = 0;
        ImVec2 f1, f2;               // the little side branch (relative)
    };
    static constexpr int kHist = 120;                    // 120 samples, 20 per second = 6 seconds

    float time = 0.0f;
    float heat = 0.0f;
    bool  over = false;
    float overTime = 0.0f;
    float online = 0.0f;
    float pop = 0.0f;
    float intensity = 0.0f;
    float histData[kHist] = {};
    int   histCount = 0;
    float histTimer = 0.0f;
    float boltTimer = 0.0f;
    bool  rebuild = true;
    std::vector<Bolt> bolts;
    unsigned int rng = 2463534242u;

    bool Blink(float hz) const { return ((int)std::floor(time * hz * 2.0f)) % 2 == 0; }

    // ---- colors: cyan (cool), amber, red (hot) ----
    struct RGB { float r, g, b; };
    static RGB Mix(RGB a, RGB b, float u) { return { a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u }; }
    static RGB HeatRGB(float i) {
        const RGB c0 = { 79, 227, 255 }, c1 = { 255, 184, 74 }, c2 = { 255, 90, 78 };
        return i < 0.5f ? Mix(c0, c1, i / 0.5f) : Mix(c1, c2, (i - 0.5f) / 0.5f);
    }
    static RGB ZoneRGB(float heatValue) {                // the trace uses clear zones
        if (heatValue < kAmberAt) return { 79, 227, 255 };
        if (heatValue < kRedAt)   return { 255, 184, 74 };
        return { 255, 90, 78 };
    }
    static ImU32 Rgba(RGB c, float a) {
        return IM_COL32((int)c.r, (int)c.g, (int)c.b, (int)(std::min(1.0f, std::max(0.0f, a)) * 255.0f));
    }

    // ---- small random number generator ----
    float Rand() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float)(rng & 0xFFFFFF) / 16777216.0f; }
    int Count(float x) { int f = (int)std::floor(x); return f + (Rand() < x - f ? 1 : 0); }

    // ---- lightning shapes ----
    static ImVec2 RimPt(float a, float k, float rx, float ry) { return ImVec2(rx * k * std::cos(a), ry * k * std::sin(a)); }

    void Jitter(std::vector<ImVec2>& pts, float amp) {
        std::vector<ImVec2> out(pts.size());
        const int n = (int)pts.size();
        for (int i = 0; i < n; i++) {
            const ImVec2 q = pts[std::min(i + 1, n - 1)], o = pts[std::max(i - 1, 0)];
            float nx = -(q.y - o.y), ny = q.x - o.x;
            const float l = std::sqrt(nx * nx + ny * ny);
            if (l > 0.0001f) { nx /= l; ny /= l; }
            const float taper = std::sin(3.14159265f * (float)i / (float)(n - 1));    // both ends stay on the shield
            const float d = (Rand() - 0.5f) * 2.0f * amp * taper;
            out[i] = ImVec2(pts[i].x + nx * d, pts[i].y + ny * d);
        }
        pts = out;
    }

    void AddFork(Bolt& b, float k) {
        if (b.pts.size() < 6) return;
        b.forkAt = 2 + (int)(Rand() * (float)(b.pts.size() - 4));
        const ImVec2 p = b.pts[b.forkAt];
        const float a = Rand() * 6.2831853f;
        b.f1 = ImVec2(p.x + std::cos(a) * 9.0f * k, p.y + std::sin(a) * 9.0f * k);
        b.f2 = ImVec2(p.x + std::cos(a + 0.6f) * 18.0f * k, p.y + std::sin(a + 0.6f) * 18.0f * k);
        b.fork = true;
    }

    // Short spark that crawls along the rim of the shield
    Bolt RimBolt(float p, float rx, float ry, float k) {
        Bolt b;
        const float a0 = Rand() * 6.2831853f;
        const float len = (0.18f + Rand() * (0.2f + 0.7f * p)) * (Rand() < 0.5f ? 1.0f : -1.0f);
        const int n = std::max(5, (int)(std::fabs(len) / 0.06f + 0.5f));
        for (int i = 0; i <= n; i++) b.pts.push_back(RimPt(a0 + len * (float)i / (float)n, 1.03f, rx, ry));
        Jitter(b.pts, (3.0f + 6.0f * p) * k);
        if (Rand() < 0.6f * p) AddFork(b, k);
        return b;
    }
    // Arc that jumps across the shield
    Bolt ChordBolt(float p, float rx, float ry, float k) {
        Bolt b;
        const float a0 = Rand() * 6.2831853f;
        const float a1 = a0 + (Rand() < 0.5f ? 1.0f : -1.0f) * (0.9f + Rand() * 1.7f);
        const ImVec2 p0 = RimPt(a0, 1.03f, rx, ry), p1 = RimPt(a1, 1.03f, rx, ry);
        for (int i = 0; i <= 14; i++) { const float u = (float)i / 14.0f; b.pts.push_back(ImVec2(p0.x + (p1.x - p0.x) * u, p0.y + (p1.y - p0.y) * u)); }
        Jitter(b.pts, (8.0f + 8.0f * p) * k);
        if (Rand() < 0.6f) AddFork(b, k);
        return b;
    }
    // Arc from the rim to the ship in the middle
    Bolt ShipBolt(float p, float rx, float ry, float k) {
        Bolt b;
        const ImVec2 p0 = RimPt(Rand() * 6.2831853f, 1.03f, rx, ry);
        const ImVec2 t(( Rand() - 0.5f) * 0.45f * rx, (Rand() - 0.5f) * 0.35f * ry);
        for (int i = 0; i <= 10; i++) { const float u = (float)i / 10.0f; b.pts.push_back(ImVec2(p0.x + (t.x - p0.x) * u, p0.y + (t.y - p0.y) * u)); }
        Jitter(b.pts, (5.0f + 4.0f * p) * k);
        return b;
    }

    void BuildBolts(float rx, float ry) {
        bolts.clear();
        const float k = std::min(2.0f, std::max(0.6f, ry / 57.0f));
        if (pop > 0.0f) {                                                       // the last discharge
            bolts.push_back(ChordBolt(0.6f, rx, ry, k));
            bolts.push_back(ChordBolt(0.6f, rx, ry, k));
            bolts.push_back(RimBolt(0.5f, rx, ry, k));
            return;
        }
        const float p = intensity;
        if (p <= 0.02f) return;
        const int nRim   = Count(p * 6.5f);
        const int nChord = p > 0.45f ? Count((p - 0.35f) * 5.0f) : 0;
        const int nShip  = p > 0.7f  ? Count((p - 0.6f) * 5.0f)  : 0;
        for (int i = 0; i < nRim; i++)   bolts.push_back(RimBolt(p, rx, ry, k));
        for (int i = 0; i < nChord; i++) bolts.push_back(ChordBolt(p, rx, ry, k));
        for (int i = 0; i < nShip; i++)  bolts.push_back(ShipBolt(p, rx, ry, k));
    }

    // Three layers: a wide dim glow, the colored bolt, a thin white core
    void DrawBolt(ImDrawList* dl, ImVec2 c, const Bolt& b, float tint, float k) const {
        if (b.pts.size() < 2) return;
        std::vector<ImVec2> pts(b.pts.size());
        for (size_t i = 0; i < pts.size(); i++) pts[i] = ImVec2(c.x + b.pts[i].x, c.y + b.pts[i].y);
        const RGB col = HeatRGB(tint);
        dl->AddPolyline(pts.data(), (int)pts.size(), Rgba(col, 0.16f), 0, 8.0f * k);
        dl->AddPolyline(pts.data(), (int)pts.size(), Rgba(col, 0.55f), 0, 3.2f * k);
        dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(255, 255, 255, 242), 0, std::max(1.0f, 1.2f * k));
        if (b.fork) {
            const ImVec2 f[3] = { pts[b.forkAt], ImVec2(c.x + b.f1.x, c.y + b.f1.y), ImVec2(c.x + b.f2.x, c.y + b.f2.y) };
            dl->AddPolyline(f, 3, Rgba(col, 0.5f), 0, 2.0f * k);
            dl->AddPolyline(f, 3, IM_COL32(255, 255, 255, 230), 0, std::max(1.0f, 0.9f * k));
        }
    }
};
