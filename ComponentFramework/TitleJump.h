#pragma once
#ifndef TITLE_JUMP_H
#define TITLE_JUMP_H
// TitleJump.h
// "Slipstream": the flight from the title into level 1, in one shot with no cut (TitleShot runs it).
//
//   0.6 to 3.8 s   the camera swings round behind the ship, low and from an angle (third person). The sky fades away.
//   3.6 to 5.4 s   space tears open ahead: a thin line of light becomes a gate.
//   4.9 to 10.2 s  the ship goes through: thin threads of white light rush past, the view opens up with the speed.
//   10.0 to 13.0 s the threads become stars again, the camera swings round to the side and lands on the game camera.
//
// The ship never shakes: it floats, with its own slow sway and roll (TitleShot::Update). This file has the timing
// and the light (gate, threads, stars) as 3D line pieces; TitleShot turns them into thin streaks on the screen.
// Header only, so the project file does not need a new entry.

#include <vector>
#include <cmath>
#include <random>
#include <algorithm>

class TitleJump {
public:
    static constexpr float kTotal = 13.6f;   // the whole flight (TitleShot::kTransitionSeconds)

    // The camera behind the ship (relative to where the ship will be in the game): low, behind, a little to the side
    static constexpr float kChaseEye[3]    = { -3.2f, 1.05f, 1.7f };
    static constexpr float kChaseTarget[3] = {  4.0f, 0.15f, -0.3f };
    static constexpr float kChaseFov       = 56.0f;
    static constexpr float kJumpFovAdd     = 22.0f;   // the view opens up at full speed

    static float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    static float Smoother(float x) { x = Clamp01(x); return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f); }
    static float Bump(float t, float a, float b) { const float k = Clamp01((t - a) / (b - a)); return std::sin(3.14159265f * k); }

    // 0 to 1: how far the camera has swung from the title to behind the ship, and from behind the ship to the game view
    static float SwingIn(float t)  { return Smoother((t - 0.6f) / 3.2f); }
    static float SwingOut(float t) { return Smoother((t - 10.0f) / 3.0f); }
    // 0 = normal space, 1 = inside the slipstream
    static float Jump(float t) {
        if (t < 4.9f)  return 0.0f;
        if (t < 5.5f)  return Smoother((t - 4.9f) / 0.6f);
        if (t < 9.0f)  return 1.0f;
        if (t < 10.2f) return 1.0f - Smoother((t - 9.0f) / 1.2f);
        return 0.0f;
    }
    // How much of the normal sky (planets, nebula, 2D stars) shows: it fades out as the camera goes behind the ship,
    // and comes back as the camera reaches the game view (it is a flat sky, it only fits the side view)
    static float Sky(float t) { return Clamp01(1.0f - Smoother((t - 1.6f) / 1.8f) + Smoother((t - 10.8f) / 2.0f)); }

    // One thin line of light in the world (from a to b), its width in pixels at 1080p and its color
    struct Piece { float ax, ay, az, bx, by, bz, width, r, g, b, a; };

    void Build() {
        if (!threads.empty()) return;
        std::mt19937 rng(23);
        auto uni = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
        std::gamma_distribution<float> gam(2.0f, 1.6f);
        for (int i = 0; i < kThreads; i++) {
            Thread t;
            t.angle = uni(0.0f, 6.2831853f);
            t.radius = 1.2f + gam(rng);
            t.x = uni(-60.0f, 260.0f);
            t.bright = uni(0.35f, 1.0f);
            t.warm = uni(0.0f, 1.0f) < 0.04f;      // a few warm threads, the rest cold white-blue
            t.ribbon = uni(0.0f, 1.0f) < 0.015f;  // a few bright ribbons that whip past close
            threads.push_back(t);
        }
        for (int i = 0; i < kStars; i++) {        // far stars all around, for the views behind the ship
            float x = uni(-1.0f, 1.0f), y = uni(-1.0f, 1.0f), z = uni(-1.0f, 1.0f);
            const float l = std::sqrt(x * x + y * y + z * z) + 1e-4f;
            const float d = uni(300.0f, 600.0f);
            stars.push_back({ x / l * d, y / l * d, z / l * d, uni(0.3f, 1.0f) });
        }
    }

    // Moves the light along. t: seconds since Start, dt: this frame.
    void Update(float t, float dt) {
        const float J = Jump(t);
        speed = 0.6f + J * 95.0f + (t < 4.9f ? Smoother((t - 3.6f) / 1.3f) * 6.0f : 0.0f);
        travel += speed * dt;
    }
    void Reset() { travel = 0.0f; speed = 0.0f; }

    // The light for this frame, around the flight line (the line through (cx, cy, cz) along +x)
    void Pieces(float t, float cx, float cy, float cz, std::vector<Piece>& out) const {
        out.clear();
        const float J = Jump(t);
        const float sky = Sky(t);
        // far stars: only where the flat sky is gone, short lines that stretch with the speed
        const float sa = (1.0f - sky) * (1.0f - J);
        if (sa > 0.01f) {
            const float len = 0.6f + std::min(180.0f, speed * 0.03f);
            for (const Star& s : stars) {
                const float c = s.bright * sa;
                out.push_back({ cx + s.x, cy + s.y, cz + s.z, cx + s.x + len, cy + s.y, cz + s.z, 1.2f, 0.85f * c, 0.9f * c, c, 1.0f });
            }
        }
        // the gate: a thin line across, opening into a ring ahead of the ship; the ship goes through it
        if (t > 3.6f && t < 6.4f) {
            const float g = Smoother((t - 3.6f) / 1.0f);
            const float fade = 1.0f - Smoother((t - 5.6f) / 0.8f);
            const float gx = cx + 26.0f - std::max(0.0f, t - 4.6f) * 45.0f;
            const float rad = 0.2f + 9.0f * Smoother((t - 4.2f) / 0.8f);
            const float ry = rad * (0.25f + 0.75f * g);
            const int n = 96;
            for (int k = 0; k < n; k++) {
                const float a0 = 6.2831853f * (float)k / n, a1 = 6.2831853f * (float)(k + 1) / n;
                out.push_back({ gx, cy + std::sin(a0) * ry, cz + std::cos(a0) * rad, gx, cy + std::sin(a1) * ry, cz + std::cos(a1) * rad,
                                2.0f, 0.8f * fade, 0.92f * fade, fade, 1.0f });
            }
            const float tl = 12.0f * g * fade;
            out.push_back({ gx, cy, cz - tl, gx, cy, cz + tl, 2.6f, fade, fade, fade, 1.0f });
        }
        // the threads of the slipstream
        if (J > 0.01f) {
            const float L = std::min(28.0f, speed * 0.22f);
            for (const Thread& th : threads) {
                float x = std::fmod(th.x - travel, 320.0f); if (x < 0.0f) x += 320.0f; x -= 60.0f;
                const float a = th.angle + x * 0.012f;                        // a slow twist along the tunnel
                float r = th.radius * (1.0f + 0.15f * std::sin(x * 0.05f + th.angle * 3.0f));
                if (th.ribbon) r *= 0.55f;
                const float y = std::sin(a) * r, z = std::cos(a) * r;
                const float near = std::min(1.0f, (std::fabs(y) + std::fabs(z)) / 2.5f);   // not right on top of the ship
                const float ends = Clamp01((x + 55.0f) / 20.0f) * Clamp01((255.0f - x) / 40.0f);
                const float b = th.bright * J * (th.ribbon ? 1.5f : 0.55f) * near * ends;
                if (b < 0.01f) continue;
                const float len = L * (th.ribbon ? 1.6f : 1.0f);
                if (th.warm) out.push_back({ cx + x, cy + y, cz + z, cx + x + len, cy + y, cz + z, th.ribbon ? 2.4f : 1.3f, b, 0.82f * b, 0.6f * b, 1.0f });
                else         out.push_back({ cx + x, cy + y, cz + z, cx + x + len, cy + y, cz + z, th.ribbon ? 2.4f : 1.3f, 0.72f * b, 0.86f * b, b, 1.0f });
            }
        }
    }

private:
    static constexpr int kThreads = 2200;
    static constexpr int kStars = 1600;
    struct Thread { float angle, radius, x, bright; bool warm, ribbon; };
    struct Star { float x, y, z, bright; };
    std::vector<Thread> threads;
    std::vector<Star> stars;
    float travel = 0.0f, speed = 0.0f;
};

#endif // TITLE_JUMP_H
