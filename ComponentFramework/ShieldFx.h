#pragma once
// ShieldFx: the electricity around the shield. It follows how much of the shield has been USED (not the heat).
//
//   0 to 80 percent used : calm. A few small sparks that grow slowly, so there is time to enjoy the look.
//   80 to 90 percent used: first warning (amber). Bigger bolts jump across the shield. Same moment as the first warning sound.
//   90 to 100 percent    : the show (red). Bolts across the shield and to the ship. Same moment as the second warning sound.
//   Shield runs out      : one big discharge, then the electricity dies down while the bubble collapses (red to amber to cyan).
//   Shield turned off    : the electricity fades out quickly.
//   Shield recharging    : the shield is gone, so a ghost of it rebuilds. A dashed outline, an arc that grows around it, a fill line
//                          that rises from the bottom, and small sparks at the head of the arc that calm down. Red turns to cyan.
//   Shield recharged     : a cyan ring leaves the shield and "SHIELD ONLINE" shows for a moment.
//
// The numbers 0.80 and 0.90 are the same ones Player uses for the two warning sounds and the recharge penalties.
//
// Usage, every frame:
//    shieldFx.Update(dt, 1.0f - player->GetShieldChargeFraction(), player->IsShieldActive(), player->IsShieldRecharging());
//    shieldFx.Draw(drawList, shieldCenter, shieldRadiusX, shieldRadiusY);     // after the health and shield bars
#include "imgui.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdio>

class ShieldFx {
public:
    // Tuning knobs
    static constexpr bool  kDrawRings    = false;   // the outline on the shield edge and the rings that open out of it (off: only the bubble and the electricity)
    static constexpr float kTier2        = 0.80f;   // used amount where the first warning starts (Player.h: recharge penalty 1, first sound)
    static constexpr float kTier3        = 0.90f;   // used amount where the show starts (Player.h: recharge penalty 2, second sound)
    static constexpr float kStartLevel   = 0.05f;   // electricity strength when the shield opens (0 to 1)
    static constexpr float kCalmLevel    = 0.30f;   // strength at the end of the calm part (80 percent used)
    static constexpr float kTier3Level   = 0.60f;   // strength when the show starts (90 percent used)
    static constexpr float kCalmCurve    = 1.4f;    // above 1 means even calmer at the start of the calm part
    static constexpr float kAfterExpired = 3.0f;    // seconds the electricity takes to die down after the shield ran out
    static constexpr float kAfterManual  = 0.5f;    // seconds to fade out when the player turns the shield off
    static constexpr float kEaseUpSpeed  = 1.5f;    // how fast the shown amount follows a sudden jump (a hit adds 1 to 4 seconds of use)

    void Update(float dt, float usage, bool active, bool recharging) {
        dt = std::min(dt, 0.05f);
        time += dt;
        const float u = std::min(1.0f, std::max(0.0f, usage));

        if (active && !wasActive) {                                     // the shield opens
            shown = u;
            afterOn = false;
            burst = std::max(burst, 0.35f);
            AddRing(0.35f, 0.5f, 1.0f, 0.0f);
        }
        if (!active && wasActive) {                                     // the shield closes
            const bool expired = (u >= 0.995f || prevU >= 0.995f);
            afterOn = true;
            afterT = 0.0f;
            afterExpired = expired;
            afterLen = expired ? kAfterExpired : kAfterManual;
            afterI0 = expired ? 1.0f : Level(shown);
            afterC0 = expired ? 1.0f : ColorT(shown);
            if (expired) { flash = 1.0f; burst = 1.0f; }
        }
        if (active) {
            if (u > shown) shown = std::min(u, shown + kEaseUpSpeed * dt); else shown = u;
            if (u - prevU > 0.03f) burst = std::max(burst, 0.3f);      // the shield took a hit
            if (prevU < kTier2 && u >= kTier2) { burst = std::max(burst, 0.4f); AddRing(0.4f, 1.0f, 1.25f, 0.5f); }
            if (prevU < kTier3 && u >= kTier3) { burst = std::max(burst, 0.6f); AddRing(0.45f, 1.0f, 1.3f, 1.0f); }
        }
        if (!active && wasRecharging && !recharging && u <= 0.001f) {   // fully recharged
            ready = 1.2f;
            AddRing(0.6f, 1.0f, 1.45f, 0.0f);
        }

        // How strong the electricity is (0 to 1) and how hot the color is (0 cyan, 0.5 amber, 1 red)
        if (active) {
            intensity = Level(shown);
            colorT = ColorT(shown);
        } else if (afterOn) {
            afterT += dt;
            const float t = std::min(1.0f, afterT / afterLen);
            intensity = afterI0 * std::pow(1.0f - t, 1.5f);
            colorT = afterC0 * (1.0f - t);
            if (t >= 1.0f) { afterOn = false; intensity = 0.0f; }
        } else {
            intensity = 0.0f;
        }
        intensity = std::min(1.0f, intensity + burst);

        burst = std::max(0.0f, burst - 1.8f * dt);
        flash = std::max(0.0f, flash - 3.5f * dt);
        ready = std::max(0.0f, ready - dt);
        for (Ring& r : rings) r.t += dt;
        rings.erase(std::remove_if(rings.begin(), rings.end(), [](const Ring& r) { return r.t >= r.dur; }), rings.end());

        // The recharge animation. It follows how much of the shield is back (1 minus the used amount).
        rechP = 1.0f - u;
        const bool rechShow = !active && recharging && !afterOn;
        rechFade = rechShow ? std::min(1.0f, rechFade + 2.5f * dt) : std::max(0.0f, rechFade - 4.0f * dt);

        boltTimer += dt;                                // new lightning shapes about 16 times a second
        if (boltTimer >= 0.06f) { boltTimer = 0.0f; rebuild = true; }

        prevU = u;
        wasActive = active;
        wasRecharging = recharging;
    }

    // center and radii are the shield on the screen, in pixels
    void Draw(ImDrawList* dl, ImVec2 c, float rx, float ry) {
        if (afterOn && afterExpired) {                  // the bubble collapses a little while the electricity dies down
            const float s = 1.0f - 0.35f * std::min(1.0f, afterT / afterLen);
            rx *= s; ry *= s;
        }
        if (rebuild) { BuildBolts(rx, ry); rebuild = false; }
        const float k = std::min(2.0f, std::max(0.6f, ry / 57.0f));          // line widths grow with the shield size
        const float lineK = std::max(1.0f, k * 0.8f);
        const RGB col = HeatRGB(colorT);

        if (flash > 0.0f)                               // red flash inside the shield when it runs out
            dl->AddEllipseFilled(c, ImVec2(rx, ry), Rgba(HeatRGB(1.0f), 0.35f * flash), 0.0f, 64);

        if (kDrawRings && wasActive && intensity > 0.04f) {   // outline of the shield takes the color of the electricity
            float a = 0.4f + 0.45f * intensity;
            const bool show = prevU >= kTier3;
            if (show) a = Blink(8.0f) ? 0.95f : 0.6f;
            dl->AddEllipse(c, ImVec2(rx, ry), Rgba(col, a), 0.0f, 64, (1.0f + intensity) * lineK);
            if (show) dl->AddEllipseFilled(c, ImVec2(rx, ry), Rgba(HeatRGB(1.0f), Blink(8.0f) ? 0.10f : 0.04f), 0.0f, 64);
        }

        if (kDrawRings) for (const Ring& r : rings) {   // rings that open or leave the shield
            const float t = r.t / r.dur;
            const float e = 1.0f - (1.0f - t) * (1.0f - t);
            const float s = r.s0 + (r.s1 - r.s0) * e;
            dl->AddEllipse(c, ImVec2(rx * s, ry * s), Rgba(HeatRGB(r.ct), 0.8f * (1.0f - t)), 0.0f, 64, (2.0f * (1.0f - t) + 0.5f) * lineK);
        }

        if (rechFade > 0.01f && !wasActive) DrawRecharge(dl, c, rx, ry, k, lineK);

        for (const Bolt& b : bolts) DrawBolt(dl, c, b, (rechFade > 0.01f && !wasActive) ? HeatRGB(RechargeColorT()) : col, k);

        if (rechFade > 0.01f && !wasActive && ready <= 0.0f) {     // small text while the shield comes back
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            const float s = vp->Size.x / 1480.0f;
            const float fs = std::max(10.0f, 13.0f * s);
            char buf[40];
            std::snprintf(buf, sizeof(buf), "SHIELD RECHARGING  %d%%", (int)(rechP * 100.0f + 0.5f));
            const ImVec2 sz = ImGui::GetFont()->CalcTextSizeA(fs, 100000.0f, 0.0f, buf);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(std::floor(c.x - sz.x * 0.5f), std::floor(c.y + ry * 1.45f + 6.0f * s)),
                        Rgba(HeatRGB(RechargeColorT()), 0.85f * rechFade), buf);
        }
        if (ready > 0.0f) {                             // short text under the shield bars
            const ImGuiViewport* vp = ImGui::GetMainViewport();
            const float s = vp->Size.x / 1480.0f;
            const float fs = std::max(10.0f, 13.0f * s);
            const char* text = "SHIELD ONLINE";
            const ImVec2 sz = ImGui::GetFont()->CalcTextSizeA(fs, 100000.0f, 0.0f, text);
            dl->AddText(ImGui::GetFont(), fs, ImVec2(std::floor(c.x - sz.x * 0.5f), std::floor(c.y + ry * 1.45f + 6.0f * s)),
                        Rgba(HeatRGB(0.0f), std::min(1.0f, ready * 2.0f)), text);
        }
    }

    float GetIntensity() const { return intensity; }     // 0 to 1 (for tests)

private:
    struct Bolt {
        std::vector<ImVec2> pts;     // relative to the shield center
        bool   fork = false;
        int    forkAt = 0;
        ImVec2 f1, f2;               // the little side branch (relative)
    };
    struct Ring { float t, dur, s0, s1, ct; };

    float time = 0.0f;
    float prevU = 0.0f;
    float shown = 0.0f;              // the used amount the effect follows (eases up after a jump)
    bool  wasActive = false;
    bool  wasRecharging = false;
    float intensity = 0.0f;
    float colorT = 0.0f;
    float burst = 0.0f;              // extra strength for a moment (opening, warnings, hits)
    float flash = 0.0f;
    float ready = 0.0f;
    float rechP = 0.0f;              // how much of the shield is back, 0 to 1
    float rechFade = 0.0f;           // fades the recharge animation in and out
    bool  afterOn = false, afterExpired = false;
    float afterT = 0.0f, afterLen = 1.0f, afterI0 = 0.0f, afterC0 = 0.0f;
    float boltTimer = 0.0f;
    bool  rebuild = true;
    std::vector<Ring> rings;
    std::vector<Bolt> bolts;
    unsigned int rng = 2463534242u;

    void AddRing(float dur, float s0, float s1, float ct) { rings.push_back({ 0.0f, dur, s0, s1, ct }); }
    bool Blink(float hz) const { return ((int)std::floor(time * hz * 2.0f)) % 2 == 0; }

    // ---- the curves: used amount (0 to 1) to strength and to color ----
    static float Level(float u) {
        if (u < kTier2) return kStartLevel + (kCalmLevel - kStartLevel) * std::pow(u / kTier2, kCalmCurve);
        if (u < kTier3) return kCalmLevel + (kTier3Level - kCalmLevel) * (u - kTier2) / (kTier3 - kTier2);
        return kTier3Level + (1.0f - kTier3Level) * (u - kTier3) / (1.0f - kTier3);
    }
    static float ColorT(float u) {
        if (u < kTier2) return 0.12f * u / kTier2;
        if (u < kTier3) return 0.12f + 0.38f * (u - kTier2) / (kTier3 - kTier2);
        return 0.5f + 0.5f * (u - kTier3) / (1.0f - kTier3);
    }

    // ---- colors: cyan (cool), amber, red (hot) ----
    struct RGB { float r, g, b; };
    static RGB Mix(RGB a, RGB b, float u) { return { a.r + (b.r - a.r) * u, a.g + (b.g - a.g) * u, a.b + (b.b - a.b) * u }; }
    static RGB HeatRGB(float i) {
        i = std::min(1.0f, std::max(0.0f, i));
        const RGB c0 = { 79, 227, 255 }, c1 = { 255, 184, 74 }, c2 = { 255, 90, 78 };
        return i < 0.5f ? Mix(c0, c1, i / 0.5f) : Mix(c1, c2, (i - 0.5f) / 0.5f);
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
        const ImVec2 t((Rand() - 0.5f) * 0.45f * rx, (Rand() - 0.5f) * 0.35f * ry);
        for (int i = 0; i <= 10; i++) { const float u = (float)i / 10.0f; b.pts.push_back(ImVec2(p0.x + (t.x - p0.x) * u, p0.y + (t.y - p0.y) * u)); }
        Jitter(b.pts, (5.0f + 4.0f * p) * k);
        return b;
    }

    // ---- the recharge animation ----
    float RechargeColorT() const { return std::min(1.0f, std::max(0.0f, 1.0f - rechP * 1.1f)); }    // red when empty, cyan when full
    float HeadAngle() const { return 1.5707963f + rechP * 6.2831853f; }                            // starts at the bottom, goes around clockwise

    // A short spark that runs back along the rim from the head of the arc
    Bolt HeadSpark(float head, float calm, float rx, float ry, float k) {
        Bolt b;
        const float len = 0.12f + Rand() * (0.12f + 0.25f * calm);
        const float a0 = head - Rand() * len;
        const int n = 6;
        for (int i = 0; i <= n; i++) b.pts.push_back(RimPt(a0 + len * (float)i / (float)n, 1.02f, rx, ry));
        Jitter(b.pts, (2.0f + 4.0f * calm) * k);
        if (Rand() < 0.3f * calm) AddFork(b, k);
        return b;
    }

    void DrawRecharge(ImDrawList* dl, ImVec2 c, float rx, float ry, float k, float lineK) const {
        const float p = std::min(1.0f, std::max(0.0f, rechP));
        const RGB col = HeatRGB(RechargeColorT());
        const float fa = rechFade;
        const float TAU = 6.2831853f;

        // 1. the ghost outline, dashes that slowly march around
        const int segs = 56;
        const float march = time * 0.25f;
        for (int i = 0; i < segs; i += 2) {
            const float a0 = TAU * ((float)i / segs + march * 0.1f), a1 = TAU * ((float)(i + 1) / segs + march * 0.1f);
            dl->AddLine(ImVec2(c.x + rx * std::cos(a0), c.y + ry * std::sin(a0)), ImVec2(c.x + rx * std::cos(a1), c.y + ry * std::sin(a1)),
                        Rgba(col, (0.22f + 0.2f * p) * fa), 1.2f * lineK);
        }

        // 2. the fill: the part of the ghost below a line that rises from the bottom
        const float yn = std::min(1.0f, std::max(-1.0f, 1.0f - 2.0f * p));             // line height, -1 top, +1 bottom
        if (p > 0.01f && p < 0.995f) {
            const float aStart = std::asin(yn), aEnd = 3.14159265f - aStart;
            std::vector<ImVec2> poly;
            const int n = 28;
            for (int i = 0; i <= n; i++) {
                const float a = aStart + (aEnd - aStart) * (float)i / (float)n;
                poly.push_back(ImVec2(c.x + rx * std::cos(a), c.y + ry * std::sin(a)));
            }
            dl->AddConvexPolyFilled(poly.data(), (int)poly.size(), Rgba(col, 0.10f * fa));
            const ImVec2 l = poly.front(), r = poly.back();                            // the bright front line
            dl->AddLine(l, r, Rgba(col, 0.25f * fa), 6.0f * k);
            dl->AddLine(l, r, Rgba(col, 0.7f * fa), 2.0f * lineK);
            dl->AddLine(l, r, IM_COL32(255, 255, 255, (int)(180 * fa)), std::max(1.0f, 0.9f * k));
        } else if (p >= 0.995f) {
            dl->AddEllipseFilled(c, ImVec2(rx, ry), Rgba(col, 0.10f * fa), 0.0f, 64);
        }

        // 3. the arc that grows around the outline, with a bright head
        if (p > 0.005f) {
            std::vector<ImVec2> arc;
            const int n = std::max(4, (int)(p * 64.0f));
            const float a0 = 1.5707963f;
            for (int i = 0; i <= n; i++) {
                const float a = a0 + TAU * p * (float)i / (float)n;
                arc.push_back(ImVec2(c.x + rx * 1.0f * std::cos(a), c.y + ry * 1.0f * std::sin(a)));
            }
            dl->AddPolyline(arc.data(), (int)arc.size(), Rgba(col, 0.18f * fa), 0, 7.0f * k);
            dl->AddPolyline(arc.data(), (int)arc.size(), Rgba(col, 0.85f * fa), 0, 2.2f * lineK);
            const ImVec2 h = arc.back();
            const float pulse = 0.75f + 0.25f * std::sin(time * 10.0f);
            dl->AddCircleFilled(h, 6.0f * k * pulse, Rgba(col, 0.25f * fa));
            dl->AddCircleFilled(h, 2.6f * k, IM_COL32(255, 255, 255, (int)(240 * fa)));
        }
    }

    void BuildBolts(float rx, float ry) {
        bolts.clear();
        const float k = std::min(2.0f, std::max(0.6f, ry / 57.0f));
        if (rechFade > 0.01f && !wasActive) {           // small sparks at the head of the growing arc, calmer the more is back
            const float head = HeadAngle();
            const int n = Count(0.4f + 1.6f * (1.0f - rechP));
            for (int i = 0; i < n; i++) bolts.push_back(HeadSpark(head, 1.0f - rechP, rx, ry, k));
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
    void DrawBolt(ImDrawList* dl, ImVec2 c, const Bolt& b, RGB col, float k) const {
        if (b.pts.size() < 2) return;
        std::vector<ImVec2> pts(b.pts.size());
        for (size_t i = 0; i < pts.size(); i++) pts[i] = ImVec2(c.x + b.pts[i].x, c.y + b.pts[i].y);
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
