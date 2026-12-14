#pragma once
#ifndef ENEMY_SHOTS_H
#define ENEMY_SHOTS_H
// EnemyShots.h
// Every bullet the new enemies fire lives here: one pool, one update, one hit check. The look is in ShotRenderer.h,
// the patterns (ring, fan, spiral...) are in ShotPatterns.h.
//
// The bullet hell rules this follows (from the research, Dec 12):
//   - The color says what kind of danger it is:
//       PINK orbs     aimed shots that chase you (round, fat: they push you to move)
//       RED needles   fast streams that make lanes (long: the faster, the longer)
//       VIOLET sparks electric shots, they crackle
//       LIME mines    slow, they hang in space for a while
//     Cyan is never used here: cyan belongs to the player's lasers and shield.
//   - Every bullet has a white hot core, a color rim and a thin dark outline, so it reads on any background (ShotRenderer).
//   - Real motion: speed up, slow down, curve, snake, or stop and then snap at the player. This is what makes the
//     shield slow motion look good.
//
// Header only, like Particles.h, so the project file does not need a new entry.

#include <Vector.h>
#include <vector>
#include <cmath>
#include <algorithm>

class EnemyShots {
public:
    enum class Kind : int { ORB = 0, NEEDLE = 1, SPARK = 2, MINE = 3 };

    // The four danger colors (they can go above 1 in the glow, see ShotRenderer)
    struct Color { float r, g, b; };
    static constexpr Color kPink   { 1.00f, 0.22f, 0.62f };
    static constexpr Color kRed    { 1.00f, 0.16f, 0.20f };
    static constexpr Color kViolet { 0.70f, 0.52f, 1.00f };
    static constexpr Color kLime   { 0.55f, 1.00f, 0.25f };

    // How a bullet moves after it is fired. All optional: the default is a straight shot at a fixed speed.
    struct Motion {
        float accel     = 0.0f;   // speed change per second (above 0 speeds up, below 0 slows down)
        float minSpeed  = 0.0f;   // it never gets slower than this
        float maxSpeed  = 40.0f;  // or faster than this
        float turnRate  = 0.0f;   // radians per second it keeps turning (curving shots, spirals that bend)
        float waveAmp   = 0.0f;   // snaking: how far it swings to each side (world units)
        float waveFreq  = 0.0f;   // and how many swings per second
        float stopAt    = -1.0f;  // stop and snap: after this many seconds it brakes to a stop...
        float stopTime  = 0.5f;   // ...hangs there this long...
        float snapSpeed = 9.0f;   // ...then shoots at the player at this speed (where the player is at that moment)
        float life      = 9.0f;   // seconds before it fades away on its own
        float damage    = 8.0f;
    };

    struct Shot {
        MATH::Vec3 pos;
        MATH::Vec3 vel;
        Kind  kind = Kind::ORB;
        Color color = kPink;
        float size = 0.14f;       // the radius of the round part, in world units (the player's shield is about 1 wide)
        float age  = 0.0f;
        float seed = 0.0f;        // 0 to 1, so two bullets never flicker the same way
        float waveSide = 0.0f;    // how far the snaking has pushed it sideways right now
        bool  snapped = false;
        float flash = 0.0f;       // 1 right after it snaps, fades (it lights up so you see it go)
        Motion m;
    };

    static constexpr int kMaxShots = 2500;

    // Short effects that are not bullets (they never hurt): where a pattern is fired, where a bullet ran out, where the shield ate one.
    enum class FxType : int { MUZZLE = 4, POP = 5, RIPPLE = 6 };   // the numbers continue the bullet kinds (ShotRenderer uses them)
    struct Fx {
        MATH::Vec3 pos;
        Color  color;
        FxType type;
        float  size;     // how far it reaches, world units
        float  age;
        float  life;
        float  seed;
    };
    static constexpr int kMaxFx = 400;
    const std::vector<Fx>& GetFx() const { return fx; }

    // A small flash and a ring where a pattern is fired (the patterns in ShotPatterns.h call it)
    void Muzzle(const MATH::Vec3& at, Color c, float size) { AddFx(at, c, FxType::MUZZLE, size, 0.22f); }
    // A ring of light, and a little pop (the power cells use these when they are collected or their arc snaps)
    void Ripple(const MATH::Vec3& at, Color c, float size) { AddFx(at, c, FxType::RIPPLE, size, 0.35f); }
    void Pop(const MATH::Vec3& at, Color c, float size)    { AddFx(at, c, FxType::POP, size, 0.3f); }

    void Clear() { list.clear(); fx.clear(); }
    int  Count() const { return (int)list.size(); }
    const std::vector<Shot>& Get() const { return list; }

    // Fires one bullet. Returns nothing: every number it needs is in the call.
    void Spawn(const MATH::Vec3& pos, const MATH::Vec3& vel, Kind kind, Color color, float size, const Motion& m) {
        if ((int)list.size() >= kMaxShots) return;
        Shot s;
        s.pos = pos; s.vel = vel; s.kind = kind; s.color = color; s.size = size; s.m = m;
        s.seed = (float)((spawnCount++ * 7919u) % 1000u) / 1000.0f;
        list.push_back(s);
    }

    // Moves every bullet. dt is the WORLD time (it slows down in the shield slow motion and the pause).
    // bound: how far from the middle a bullet may go before it is removed (a little past the screen edge).
    void Update(float dt, const MATH::Vec3& playerPos, float boundX, float boundY) {
        if (dt <= 0.0f) return;
        for (int i = (int)list.size() - 1; i >= 0; i--) {
            Shot& s = list[i];
            s.age += dt;
            s.flash = std::max(0.0f, s.flash - dt * 3.0f);
            const Motion& m = s.m;

            float speed = std::sqrt(s.vel.x * s.vel.x + s.vel.y * s.vel.y);
            float dirX = speed > 1e-5f ? s.vel.x / speed : 1.0f;
            float dirY = speed > 1e-5f ? s.vel.y / speed : 0.0f;

            if (m.stopAt >= 0.0f && !s.snapped && s.age >= m.stopAt) {
                // stop and snap: brake hard, hang, then shoot at the player
                if (s.age < m.stopAt + m.stopTime) {
                    speed *= 1.0f / (1.0f + 14.0f * dt);
                } else {
                    const float ax = playerPos.x - s.pos.x, ay = playerPos.y - s.pos.y;
                    const float len = std::sqrt(ax * ax + ay * ay);
                    if (len > 1e-4f) { dirX = ax / len; dirY = ay / len; }
                    speed = m.snapSpeed;
                    s.snapped = true;
                    s.flash = 1.0f;
                }
            } else {
                speed = std::clamp(speed + m.accel * dt, m.minSpeed, m.maxSpeed);
                if (m.turnRate != 0.0f) {
                    const float c = std::cos(m.turnRate * dt), sn = std::sin(m.turnRate * dt);
                    const float nx = dirX * c - dirY * sn, ny = dirX * sn + dirY * c;
                    dirX = nx; dirY = ny;
                }
            }
            s.vel.x = dirX * speed;
            s.vel.y = dirY * speed;
            s.pos.x += s.vel.x * dt;
            s.pos.y += s.vel.y * dt;

            // snaking: a sideways swing on top of the flight (it does not change the heading, so the shot still reads)
            if (m.waveAmp > 0.0f && !s.snapped) {
                const float side = m.waveAmp * std::sin(s.age * m.waveFreq * 6.2831853f + s.seed * 6.2831853f);
                const float d = side - s.waveSide;
                s.pos.x += -dirY * d;
                s.pos.y +=  dirX * d;
                s.waveSide = side;
            }

            const bool expired = s.age > m.life;
            const bool gone = expired || std::fabs(s.pos.x) > boundX || std::fabs(s.pos.y) > boundY;
            if (expired) AddFx(s.pos, s.color, FxType::POP, s.size * 3.0f, 0.25f);   // it ran out: a little pop, not a blink
            if (gone) { list[i] = list.back(); list.pop_back(); }
        }
        for (int i = (int)fx.size() - 1; i >= 0; i--) {
            fx[i].age += dt;
            if (fx[i].age >= fx[i].life) { fx[i] = fx.back(); fx.pop_back(); }
        }
    }

    // What happened to the bullets that reached the player this frame
    struct HitReport {
        float damage = 0.0f;                    // total damage to the ship (0 if the shield caught everything)
        int   hits = 0;
        std::vector<MATH::Vec3> absorbed;       // where the shield caught bullets (for sparks)
    };

    // The shield (an ellipse around the ship) eats bullets; without it a bullet that touches the ship hurts.
    // The ship's own hit circle is small on purpose (0.2), so close calls feel fair, the same as the boss bullets.
    HitReport CollidePlayer(const MATH::Vec3& p, bool shield, float shieldRX, float shieldRY) {
        HitReport r;
        static constexpr float kShipRadius = 0.2f;
        for (int i = (int)list.size() - 1; i >= 0; i--) {
            const Shot& s = list[i];
            float dx = s.pos.x - p.x, dy = s.pos.y - p.y;
            const float hitR = HitRadius(s);
            bool hit = false, eaten = false;
            if (shield) {
                const float ex = dx / (shieldRX + hitR), ey = dy / (shieldRY + hitR);
                eaten = ex * ex + ey * ey < 1.0f;
            } else {
                if (s.kind == Kind::NEEDLE) {
                    // a needle is a short line along its flight: take the closest point of that line to the ship
                    float sp = std::sqrt(s.vel.x * s.vel.x + s.vel.y * s.vel.y);
                    if (sp > 1e-4f) {
                        const float ux = s.vel.x / sp, uy = s.vel.y / sp;
                        const float half = NeedleHalfLength(s) - s.size;
                        const float t = std::clamp(-(dx * ux + dy * uy), -half, half);
                        dx += ux * t; dy += uy * t;
                    }
                }
                const float reach = hitR + kShipRadius;
                hit = dx * dx + dy * dy < reach * reach;
            }
            if (eaten) { r.absorbed.push_back(s.pos); AddFx(s.pos, s.color, FxType::RIPPLE, 0.7f, 0.3f); }   // the shield ripples where it caught it
            if (hit) { r.damage += s.m.damage; r.hits++; AddFx(s.pos, s.color, FxType::POP, s.size * 5.0f, 0.3f); }
            if (eaten || hit) { list[i] = list.back(); list.pop_back(); }
        }
        return r;
    }

    // Sizes shared with ShotRenderer, so what you see is what hits you
    static float NeedleHalfLength(const Shot& s) {
        const float sp = std::sqrt(s.vel.x * s.vel.x + s.vel.y * s.vel.y);
        return s.size * (1.6f + std::min(sp, 14.0f) * 0.32f);   // the faster, the longer
    }
    static float HitRadius(const Shot& s) {
        switch (s.kind) {
        case Kind::MINE:  return s.size * 0.65f;
        case Kind::SPARK: return s.size * 0.70f;
        default:          return s.size * 0.75f;   // a bit smaller than it looks, so grazing feels fair
        }
    }

private:
    std::vector<Shot> list;
    std::vector<Fx>   fx;
    unsigned spawnCount = 0;

    void AddFx(const MATH::Vec3& at, Color c, FxType type, float size, float life) {
        if ((int)fx.size() >= kMaxFx) return;
        fx.push_back({ at, c, type, size, 0.0f, life, (float)((spawnCount++ * 4243u) % 1000u) / 1000.0f });
    }
};

#endif // ENEMY_SHOTS_H
