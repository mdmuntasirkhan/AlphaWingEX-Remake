#pragma once
// IntroTimeline.h
// The timing and movement of the team intro (the satellite that builds itself). Pure math, no OpenGL.
//
// You give it a time in seconds and it gives back everything the scene needs for that moment:
// where each of the three satellite parts is, how it is turned, how bright the lines are,
// how soft the picture is (the light autofocus), when the name shows up, and so on.
// Because it only depends on the time, the F10 window can pause and scrub it without any problem.
//
// The numbers are the ones from the approved preview video (the 9 second one with the spinning parts).

#include <cmath>
#include <algorithm>

namespace IntroMath {

struct V3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
struct M3 { float m[9]; };   // row major: m[row * 3 + column]

inline float Rad(float deg) { return deg * 0.017453292f; }
inline float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float Sm(float x) { x = Clamp01(x); return x * x * (3.0f - 2.0f * x); }                     // smoothstep of 0..1
inline float Seg(float t, float a, float b) { return Sm((t - a) / (b - a)); }                      // 0 before a, 1 after b, smooth between

inline M3 Ident() { M3 r = { { 1, 0, 0, 0, 1, 0, 0, 0, 1 } }; return r; }
inline M3 Mul(const M3& a, const M3& b) {
    M3 r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            float v = 0.0f;
            for (int k = 0; k < 3; k++) v += a.m[i * 3 + k] * b.m[k * 3 + j];
            r.m[i * 3 + j] = v;
        }
    return r;
}
inline V3 Apply(const M3& a, const V3& v) {
    V3 r;
    r.x = a.m[0] * v.x + a.m[1] * v.y + a.m[2] * v.z;
    r.y = a.m[3] * v.x + a.m[4] * v.y + a.m[5] * v.z;
    r.z = a.m[6] * v.x + a.m[7] * v.y + a.m[8] * v.z;
    return r;
}
inline M3 RotX(float deg) { const float c = std::cos(Rad(deg)), s = std::sin(Rad(deg)); M3 r = { { 1, 0, 0, 0, c, -s, 0, s, c } }; return r; }
inline M3 RotY(float deg) { const float c = std::cos(Rad(deg)), s = std::sin(Rad(deg)); M3 r = { { c, 0, s, 0, 1, 0, -s, 0, c } }; return r; }
inline M3 RotZ(float deg) { const float c = std::cos(Rad(deg)), s = std::sin(Rad(deg)); M3 r = { { c, -s, 0, s, c, 0, 0, 0, 1 } }; return r; }
// turn around any axis (Rodrigues)
inline M3 RotAxis(V3 a, float deg) {
    const float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
    a.x /= l; a.y /= l; a.z /= l;
    const float c = std::cos(Rad(deg)), s = std::sin(Rad(deg)), k = 1.0f - c;
    M3 r = { { c + a.x * a.x * k,       a.x * a.y * k - a.z * s, a.x * a.z * k + a.y * s,
               a.y * a.x * k + a.z * s, c + a.y * a.y * k,       a.y * a.z * k - a.x * s,
               a.z * a.x * k - a.y * s, a.z * a.y * k + a.x * s, c + a.z * a.z * k } };
    return r;
}

}  // namespace IntroMath

// The sliders of the F10 window. The start values are the approved look.
struct IntroTune {
    float speed      = 1.0f;     // playback speed of the whole intro
    float autofocus  = 1.0f;     // how soft the picture is while the parts fly in, and the small hunt at the lock. 0 = never soft
    float spin       = 1.0f;     // how much each part tumbles before it joins. 0 = none
    float yawSpeed   = 26.0f;    // degrees per second, the slow turn of the whole satellite
    float size       = 1.0f;     // size of the satellite on screen
    float drift      = 1.0f;     // the slight handheld camera drift. 0 = locked off camera
    float glow       = 0.6f;     // how strong the glow around the lines is
    float lineBright = 0.7f;     // how bright the lines are
    float wireWidth  = 1.0f;     // thickness of the lines
    float grain      = 0.06f;    // film grain
    float vignette   = 0.45f;    // dark edge of the picture
    float lensFringe = 0.0035f;  // the tiny color fringe at the edges (like a real lens)
};

// Everything the scene needs for one moment of the intro.
struct IntroState {
    IntroMath::M3 A[3];          // A * v + T = where a mesh point of part k ends up in the world. Parts: 0 computer, 1 dish, 2 solar panels
    IntroMath::V3 T[3];
    float fp[3];                 // how far each part still is from its place (1 = far, 0 = joined)
    float camDx, camDy;          // camera drift, in screen units where the screen height = 2 (so 0.01 is half a percent of the height)
    float zoom;                  // slow push in (1 = start)
    float wireA;                 // brightness of the lines, 0..1
    float lock;                  // 0..1, peaks when the parts click together
    float solA;                  // how solid the satellite is, 0..1
    float dishGlow;              // gold glow on the dish, 0..1
    float blur;                  // softness of the picture as a fraction of the screen height (0.007 = 7 pixels on a 1000 pixel tall screen)
    float lineA, nameA, subA;    // the thin line, the team name, the three names under it
    float fade;                  // 0..1, black over everything (fade in at the start, fade out at the end)
};

class IntroTimeline {
public:
    static constexpr float kTotal     = 11.0f;  // length of the intro in seconds. Everything happens at the same times as before, the finished picture just stays longer (the fade out starts 0.6 s before the end)
    static constexpr float kSkipAfter = 0.8f;   // a key press can skip the intro after this many seconds

    // cen = the middle of each part's box in mesh space, so each part turns around its own middle
    static void Compute(float t, const IntroTune& tune, const IntroMath::V3 cen[3], IntroState& out) {
        using namespace IntroMath;

        // when each part starts to fly in and arrives, and when each one clicks into place
        const float ARR[3][2]  = { { 0.2f, 2.4f }, { 0.5f, 2.7f }, { 0.8f, 3.0f } };
        const float LOCK[3][2] = { { 3.6f, 3.9f }, { 3.67f, 3.97f }, { 3.74f, 4.04f } };
        const V3 START[3]      = { { -1.9f, 0.35f, 0.0f }, { 1.9f, -0.85f, 0.0f }, { 0.5f, 1.25f, 0.0f } };   // where each part starts, away from its place
        const V3 SPINAXIS[3]   = { { 0.35f, 1.0f, 0.25f }, { 1.0f, 0.3f, 0.1f }, { 0.1f, 0.6f, 1.0f } };      // each part tumbles around its own axis
        const float SPINTURNS[3] = { 0.8f, 0.9f, 0.7f };

        float favg = 0.0f;
        for (int k = 0; k < 3; k++) {
            float fp;
            if (t < LOCK[k][0]) fp = 1.0f - 0.68f * Sm((t - ARR[k][0]) / (ARR[k][1] - ARR[k][0]));
            else                fp = 0.32f * (1.0f - Sm((t - LOCK[k][0]) / (LOCK[k][1] - LOCK[k][0])));
            out.fp[k] = fp;
            favg += fp / 3.0f;
        }

        // a tiny settle after the click
        float settle = 0.0f;
        if (t > 4.04f) { const float s = Seg(t, 4.04f, 4.5f); settle = 0.012f * std::sin(3.14159265f * s) * (1.0f - s); }
        const float scale = (0.70f + 0.30f * (1.0f - favg)) * (1.0f + settle);

        // the slow turn of the whole satellite
        const float yaw  = 35.0f + tune.yawSpeed * t;
        const float tilt = 12.0f + 4.0f * std::sin(0.35f * t);
        const M3 R = Mul(RotX(tilt), RotY(yaw));

        for (int k = 0; k < 3; k++) {
            const float fp = out.fp[k];
            M3 base;
            if (k == 0)      base = Mul(RotZ(60.0f * fp), RotX(40.0f * fp));
            else if (k == 1) base = Mul(RotX(-70.0f * fp), RotY(50.0f * fp));
            else             base = RotZ(-50.0f * fp);

            // the tumble: fast at the start, slows down and ends exactly lined up when the part clicks in
            const float u = Clamp01((t - ARR[k][0]) / (LOCK[k][0] - ARR[k][0]));
            const float spinDeg = SPINTURNS[k] * 360.0f * std::pow(1.0f - u, 2.2f) * tune.spin;
            const M3 rot = Mul(RotAxis(SPINAXIS[k], spinDeg), base);

            // turn around the middle of the part, not around the middle of the satellite
            const V3 c = { cen[k].x * scale, cen[k].y * scale, cen[k].z * scale };
            const V3 rc = Apply(rot, c);
            V3 off;
            off.x = START[k].x * fp + c.x - rc.x;
            off.y = START[k].y * fp + c.y - rc.y;
            off.z = START[k].z * fp + c.z - rc.z;

            M3 A = Mul(R, rot);
            for (int i = 0; i < 9; i++) A.m[i] *= scale;
            out.A[k] = A;
            out.T[k] = Apply(R, off);
        }

        // slight handheld drift (frozen with the slider at 0), slow push in
        const float dx = 2.2f * std::sin(0.61f * t) + 1.3f * std::sin(1.37f * t + 1.0f);
        const float dy = 1.6f * std::sin(0.47f * t + 2.0f) + 1.0f * std::sin(1.91f * t);
        out.camDx = dx * 2.0f / 900.0f * tune.drift;
        out.camDy = dy * 2.0f / 900.0f * tune.drift;
        out.zoom  = (1.0f + 0.04f * t / kTotal) * tune.size;

        // lines
        const float flick = 0.94f + 0.06f * std::sin(37.0f * t) * std::sin(11.0f * t + 0.7f);
        out.wireA = Seg(t, 0.2f, 0.8f) * (1.0f - 0.62f * Seg(t, 4.4f, 5.6f)) * flick;
        out.lock  = (t > 3.55f && t < 4.15f) ? std::max(0.0f, 1.0f - std::fabs(t - 3.85f) / 0.3f) : 0.0f;
        out.solA  = Seg(t, 4.0f, 5.0f);
        out.dishGlow = 0.22f + 0.08f * std::sin(2.5f * t);

        // light autofocus: soft while the parts are far and while the picture starts, one small hunt at the click
        float soft = 0.0f;
        for (int k = 0; k < 3; k++) soft += Seg(out.fp[k], 0.32f, 1.0f) / 3.0f;
        const float bgSoft = 3.0f / 3.2f * (1.0f - Seg(t, 0.2f, 2.2f));
        const float hunt = (t > 3.7f && t < 4.2f) ? 1.6f * std::sin(3.14159265f * Seg(t, 3.7f, 4.2f)) : 0.0f;
        out.blur = (std::max(bgSoft, soft) * 3.2f * 2.0f / 900.0f + hunt * 2.0f / 900.0f) * tune.autofocus;

        // the line, the name, the three names, and the black
        out.lineA = Seg(t, 5.4f, 6.2f);
        out.nameA = Seg(t, 5.9f, 6.6f);
        out.subA  = Seg(t, 6.3f, 7.0f);
        out.fade  = std::max(1.0f - Seg(t, 0.0f, 0.5f), Seg(t, kTotal - 0.6f, kTotal));
    }
};
