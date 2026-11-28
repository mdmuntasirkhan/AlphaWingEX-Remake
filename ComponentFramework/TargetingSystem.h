#ifndef TARGETINGSYSTEM_H
#define TARGETINGSYSTEM_H

#include <vector>
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstdio>
#include <Vector.h>
#include <Matrix.h>
#include "imgui.h"
#include "GameConstants.h"

using namespace MATH;

// The auto focus reticle ("Camera AF" look).
//
// Three states:
//   SEARCH   nothing in range. The reticle floats a little in front of the ship.
//   ACQUIRE  an enemy is inside the snap circle. The box closes in on it and focuses for kLockTime seconds.
//   LOCKED   the box is stuck to the enemy. Lasers fired now home in on it, and so do new missiles.
//
// The scene gives this class a list of Candidates every frame (every enemy that can be locked).
// The enemy lists are plain vectors of positions, so an enemy has no id and its index can change
// when another enemy dies. To keep following the SAME enemy, we remember where it was last frame
// and pick the closest candidate of the same kind to that spot. That is the "continuity match".
//
// Header only on purpose, so no change to the Visual Studio project is needed.
class TargetingSystem {
public:
    enum class Kind  { ASTEROID, BOT01, BOT02, BOSS };
    enum class State { SEARCH, ACQUIRE, LOCKED };

    struct Candidate {
        Vec3  pos;       // world position
        Vec3  vel;       // world velocity, used for the lead of a missile
        float radius;    // about how big the enemy is, in world units
        Kind  kind;
    };

    // ---- Tuning (world units unless it says otherwise) ----
    static constexpr float kLockRange       = 7.0f;   // an enemy must be closer than this (distance from the ship) to be locked
    static constexpr float kAimAhead        = 4.5f;   // the idle box sits this far straight in front of the ship
    static constexpr float kSearchBaseWidth = 2.0f;   // search cone: half height right next to the ship
    static constexpr float kSearchSpread    = 0.55f;  // search cone: extra half height for every unit further ahead
    static constexpr float kDropFactor      = 1.35f;  // the target is let go when it leaves the range and cone made this much bigger
    static constexpr float kSwapMargin      = 1.6f;   // another enemy must be this much closer to the aim line to take over
    static constexpr float kLockTime        = 0.7f;   // seconds from first focus to lock
    static constexpr float kHoldAfterSwitch = 2.2f;   // after a manual switch, auto drop and auto swap pause for this long
    static constexpr float kMatchRadius     = 1.2f;   // how far an enemy may move in one frame and still be the same enemy
    static constexpr float kIdleSize        = 0.30f;  // half size of the box while searching
    static constexpr float kLockPunch       = 0.10f;  // the box flares this much wider at the moment of lock, then snaps back

    TargetingSystem()
        : state(State::SEARCH), hasTarget(false), targetKind(Kind::BOT01),
          targetPos(0.0f, 0.0f, GameConst::kWorldZ), targetVel(0.0f, 0.0f, 0.0f), targetRadius(0.5f),
          acquireTimer(0.0f), holdTimer(0.0f), time(0.0f), flash(0.0f),
          rx(0.0f), ry(0.0f), rvx(0.0f), rvy(0.0f), size(kIdleSize), placed(false),
          shipPos(0.0f, 0.0f, GameConst::kWorldZ), matchedIndex(-1), manual(false) {}

    // ---- Queries for the scene and for Bullet ----
    bool  IsLocked()      const { return hasTarget && state == State::LOCKED; }
    State GetState()      const { return state; }
    Kind  GetLockKind()   const { return targetKind; }
    Vec3  GetLockPos()    const { return targetPos; }
    Vec3  GetLockVel()    const { return targetVel; }
    bool  IsManualPick()  const { return hasTarget && manual; }   // the player chose this one with Tab
    Vec3  GetReticlePos() const { return Vec3(rx, ry, GameConst::kWorldZ); }   // where the box is drawn (for tests and debugging)

    void Reset() {
        Drop();
        holdTimer = 0.0f;
        placed = false;
        cands.clear();
    }

    // Tab. dir = +1 next target (left to right), -1 previous. Works on any enemy that is on screen and in lock range.
    void CycleTarget(int dir) {
        std::vector<int> idx;
        for (int i = 0; i < (int)cands.size(); i++)
            if (OnScreen(cands[i].pos) && InReach(cands[i].pos, 1.0f)) idx.push_back(i);
        if (idx.empty()) return;
        std::sort(idx.begin(), idx.end(), [&](int a, int b) { return cands[a].pos.x < cands[b].pos.x; });

        int cur = -1;
        for (int k = 0; k < (int)idx.size(); k++) if (idx[k] == matchedIndex) cur = k;
        const int n = (int)idx.size();
        int next = (cur < 0) ? (dir > 0 ? 0 : n - 1) : (cur + dir + n) % n;
        Acquire(idx[next]);
        holdTimer = kHoldAfterSwitch;
        manual = true;
    }

    void Update(float dt, const Vec3& playerPos, const std::vector<Candidate>& list) {
        time += dt;
        shipPos = playerPos;
        cands = list;

        const float aimX = playerPos.x + kAimAhead;
        const float aimY = playerPos.y;
        if (!placed) { rx = aimX; ry = aimY; rvx = 0.0f; rvy = 0.0f; placed = true; }

        // 1. Keep following the enemy we had: the closest candidate of the same kind to where it was.
        matchedIndex = -1;
        if (hasTarget) {
            const float ox = targetPos.x + targetVel.x * dt;
            const float oy = targetPos.y + targetVel.y * dt;
            float bestSq = kMatchRadius * kMatchRadius;
            for (int i = 0; i < (int)cands.size(); i++) {
                if (cands[i].kind != targetKind) continue;
                float dx = cands[i].pos.x - ox, dy = cands[i].pos.y - oy;
                float sq = dx * dx + dy * dy;
                if (sq < bestSq) { bestSq = sq; matchedIndex = i; }
            }
            if (matchedIndex >= 0) {
                targetPos    = cands[matchedIndex].pos;
                targetVel    = cands[matchedIndex].vel;
                targetRadius = cands[matchedIndex].radius;
            } else {
                Drop();    // it died, or it is gone
            }
        }
        if (hasTarget && !OnScreen(targetPos)) Drop();

        // 2. The best enemy inside the search area: a cone that opens up in front of the ship, cut off at the
        //    lock range. The player has to fly close enough. Bots and the boss come first,
        //    asteroids only count when there is no bot or boss in range.
        int   best = -1;
        for (int i = 0; i < (int)cands.size(); i++) {
            if (!OnScreen(cands[i].pos) || !InReach(cands[i].pos, 1.0f)) continue;
            if (best < 0 || Better(cands[i], cands[best])) best = i;
        }

        if (holdTimer > 0.0f) holdTimer -= dt;

        // 3. Let go, grab, or swap.
        if (hasTarget && holdTimer <= 0.0f && !InReach(targetPos, kDropFactor)) {
            Drop();
        }
        if (!hasTarget) {
            if (best >= 0) Acquire(best);
        } else if (holdTimer <= 0.0f && best >= 0 && best != matchedIndex) {
            const Candidate cur = [&]() { Candidate c; c.pos = targetPos; c.vel = targetVel; c.radius = targetRadius; c.kind = targetKind; return c; }();
            const bool curIsAsteroid  = (cur.kind == Kind::ASTEROID);
            const bool bestIsAsteroid = (cands[best].kind == Kind::ASTEROID);
            if (curIsAsteroid && !bestIsAsteroid) {
                Acquire(best);                                              // a bot or the boss showed up: switch to it
            } else if (curIsAsteroid == bestIsAsteroid &&
                       Score(cur.pos) > Score(cands[best].pos) * kSwapMargin + 1.0f) {
                Acquire(best);                                              // clearly closer to the aim line
            }
        }

        // 4. Focusing finishes: lock.
        if (hasTarget && state == State::ACQUIRE) {
            acquireTimer += dt;
            if (acquireTimer >= kLockTime) {
                state = State::LOCKED;
                acquireTimer = kLockTime;
                flash = 1.0f;
                size += kLockPunch;      // the box flares out for a moment and snaps back in
            }
        }
        const float u = Progress();

        // 5. The reticle follows its goal on a critically damped spring: it glides and never overshoots.
        // Searching: the box just waits straight in front of the ship. No animation.
        float gx = aimX;
        float gy = aimY;
        if (hasTarget) { gx = targetPos.x; gy = targetPos.y; }

        const float K = (state == State::LOCKED) ? 1600.0f : (state == State::ACQUIRE) ? 260.0f : 90.0f;
        const float D = 2.0f * sqrtf(K);                       // critical damping: no bounce
        int steps = (int)ceilf(dt / 0.008f);                   // small steps keep a stiff spring stable
        if (steps < 1) steps = 1;
        const float h = dt / (float)steps;
        for (int s = 0; s < steps; s++) {
            rvx += ((gx - rx) * K - rvx * D) * h;
            rvy += ((gy - ry) * K - rvy * D) * h;
            rx  += rvx * h;
            ry  += rvy * h;
        }

        // 6. The size of the box.
        float goal = kIdleSize;
        if (hasTarget) {
            const float fit = std::max(0.45f, targetRadius * 0.75f + 0.10f);
            if (state == State::ACQUIRE) {
                float e = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);   // ease out, no wobble
                goal = kIdleSize + (fit - kIdleSize) * e;
            } else {
                goal = fit;
            }
        }
        size += (goal - size) * std::min(1.0f, ((state == State::LOCKED) ? 34.0f : 20.0f) * dt);
        flash = std::max(0.0f, flash - dt * 4.5f);
    }

    // Draws the reticle with ImGui. proj and view are the game camera, used to turn world units into pixels.
    void Draw(ImDrawList* dl, const Matrix4& proj, const Matrix4& view) const {
        ImGuiViewport* vp = ImGui::GetMainViewport();
        auto toScreen = [&](const Vec3& w) {
            Vec4 clip = proj * view * Vec4(w, 1.0f);
            return ImVec2(vp->Pos.x + (0.5f + 0.5f * clip.x / clip.w) * vp->Size.x,
                          vp->Pos.y + (0.5f - 0.5f * clip.y / clip.w) * vp->Size.y);
        };

        const Vec3 reticleWorld(rx, ry, GameConst::kWorldZ);
        const ImVec2 c = toScreen(reticleWorld);
        const float ppu = fabsf(toScreen(Vec3(rx + 1.0f, ry, GameConst::kWorldZ)).x - c.x);   // pixels per world unit here
        const float s   = size * ppu;
        const float ui  = std::max(1.0f, vp->Size.y / 1080.0f);                                // line widths grow on big screens

        int cr = 79, cg = 227, cb = 255;                                       // search: cyan
        if (state == State::ACQUIRE) { cr = 255; cg = 200; cb = 87; }          // focusing: amber
        if (state == State::LOCKED)  { cr = 124; cg = 255; cb = 155; }         // locked: green
        auto col = [&](float a) { return IM_COL32(cr, cg, cb, (int)(255.0f * std::min(1.0f, std::max(0.0f, a)))); };

        const bool lk = (state == State::LOCKED);
        const float u = Progress();

        // The search area, only while searching: two faint dashed lines from the ship, ending in a dashed arc
        // at the lock range, so it is easy to see how close you have to be.
        if (state == State::SEARCH) {
            auto half = [&](float dx) { return kSearchBaseWidth + kSearchSpread * dx; };
            float dxEnd = 0.6f;
            while (dxEnd < kLockRange && Dist(dxEnd, half(dxEnd), 0.0f, 0.0f) < kLockRange) dxEnd += 0.05f;
            const float angEnd = atan2f(half(dxEnd), dxEnd);
            const float x0 = shipPos.x + 0.6f;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                const ImVec2 p0 = toScreen(Vec3(x0, shipPos.y + sgn * half(0.6f), GameConst::kWorldZ));
                const ImVec2 p1 = toScreen(Vec3(shipPos.x + dxEnd, shipPos.y + sgn * half(dxEnd), GameConst::kWorldZ));
                const float ex = p1.x - p0.x, ey = p1.y - p0.y;
                const int n = std::max(1, (int)(sqrtf(ex * ex + ey * ey) / (16.0f * ui)));
                for (int i = 0; i < n; i++) {
                    float t0 = (float)i / (float)n, t1 = t0 + 0.4f / (float)n;
                    dl->AddLine(ImVec2(p0.x + ex * t0, p0.y + ey * t0), ImVec2(p0.x + ex * t1, p0.y + ey * t1), col(0.10f), ui);
                }
            }
            const int arcN = 36;
            for (int i = 0; i < arcN; i += 2) {
                float a0 = -angEnd + 2.0f * angEnd * (float)i / arcN, a1 = -angEnd + 2.0f * angEnd * (float)(i + 1) / arcN;
                dl->AddLine(toScreen(Vec3(shipPos.x + cosf(a0) * kLockRange, shipPos.y + sinf(a0) * kLockRange, GameConst::kWorldZ)),
                            toScreen(Vec3(shipPos.x + cosf(a1) * kLockRange, shipPos.y + sinf(a1) * kLockRange, GameConst::kWorldZ)),
                            col(0.16f), ui);
            }
        }

        // Short corner brackets, longer and bolder when locked.
        {
            const float len = (std::max(3.0f, std::min(7.0f, s * 0.2f)) + (lk ? 4.0f : 0.0f) + flash * 4.0f);
            const float th  = (lk ? 2.5f : 1.5f) * ui;
            for (int ix = -1; ix <= 1; ix += 2) {
                for (int iy = -1; iy <= 1; iy += 2) {
                    const float x = c.x + ix * s, y = c.y + iy * s;
                    dl->AddLine(ImVec2(x, y - iy * len), ImVec2(x, y), col(1.0f), th);
                    dl->AddLine(ImVec2(x - ix * len, y), ImVec2(x, y), col(1.0f), th);
                }
            }
        }

        // The thin scan line sweeping through the box: slow while searching, fast while focusing, parked when locked.
        {
            const float sp = (state == State::ACQUIRE) ? 2.6f : (lk ? 0.0f : 0.9f);
            const float ph = lk ? 0.5f : fmodf(time * sp, 1.0f);
            const float sy = c.y - s + ph * s * 2.0f;
            const float a  = lk ? 0.35f : 0.9f;
            dl->AddRectFilledMultiColor(ImVec2(c.x - s, sy), ImVec2(c.x, sy + ui), col(0.0f), col(a), col(a), col(0.0f));
            dl->AddRectFilledMultiColor(ImVec2(c.x, sy), ImVec2(c.x + s, sy + ui), col(a), col(0.0f), col(0.0f), col(a));
            if (!lk) dl->AddLine(ImVec2(c.x - s, sy - 3.0f * ui), ImVec2(c.x + s, sy - 3.0f * ui), col(0.12f), ui);
        }

        // Just a tiny centre dot.
        dl->AddRectFilled(ImVec2(c.x - 1.0f, c.y - 1.0f), ImVec2(c.x + 1.0f, c.y + 1.0f), col(1.0f));

        // A tight ripple at the moment of lock.
        if (flash > 0.0f) {
            const float g = (1.0f - flash) * 9.0f * ui;
            const float len = 5.0f;
            for (int ix = -1; ix <= 1; ix += 2) {
                for (int iy = -1; iy <= 1; iy += 2) {
                    const float x = c.x + ix * (s + g), y = c.y + iy * (s + g);
                    dl->AddLine(ImVec2(x, y - iy * len), ImVec2(x, y), col(flash * 0.9f), 1.5f * ui);
                    dl->AddLine(ImVec2(x - ix * len, y), ImVec2(x, y), col(flash * 0.9f), 1.5f * ui);
                }
            }
        }

        // Text.
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(10.0f, 11.0f * ui);
        const char* tag = (state == State::SEARCH) ? "AF  SCAN" : (state == State::ACQUIRE) ? "AF  FOCUS" : "AF  LOCK";
        {
            ImVec2 tb = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, tag);
            dl->AddText(font, fs, ImVec2(c.x - tb.x * 0.5f, c.y - s - tb.y - 4.0f), col(0.85f), tag);
        }

        // The bar under the box while focusing.
        if (state == State::ACQUIRE) {
            dl->AddRectFilled(ImVec2(c.x - s, c.y + s + 5.0f), ImVec2(c.x + s, c.y + s + 5.0f + 1.5f * ui), col(0.3f));
            dl->AddRectFilled(ImVec2(c.x - s, c.y + s + 5.0f), ImVec2(c.x - s + s * 2.0f * u, c.y + s + 5.0f + 1.5f * ui), col(1.0f));
        }

        // The readout beside the box.
        if (hasTarget) {
            char line[4][48];
            int n = 0;
            if (state == State::ACQUIRE) {
                snprintf(line[n++], sizeof(line[0]), "ACQUIRING %d%%", (int)(u * 100.0f));
            } else {
                const float rng = Dist(targetPos.x, targetPos.y, shipPos.x, shipPos.y) * 10.0f;
                snprintf(line[n++], sizeof(line[0]), "LOCK  %s", KindName(targetKind));
                snprintf(line[n++], sizeof(line[0]), "RNG   %d M", (int)rng);
            }
            const bool right = c.x < vp->Pos.x + vp->Size.x * 0.62f;
            const float tx = right ? c.x + s + 16.0f : c.x - s - 16.0f;
            const float ty = c.y - s * 0.6f;
            dl->AddLine(ImVec2(right ? c.x + s + 4.0f : c.x - s - 4.0f, ty), ImVec2(right ? tx - 3.0f : tx + 3.0f, ty), col(0.6f), ui);
            for (int i = 0; i < n; i++) {
                ImVec2 tb = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, line[i]);
                dl->AddText(font, fs, ImVec2(right ? tx : tx - tb.x, ty + 3.0f + i * (fs + 3.0f)), col(0.95f), line[i]);
            }
        }
    }

    static const char* KindName(Kind k) {
        switch (k) {
            case Kind::ASTEROID: return "ASTEROID";
            case Kind::BOT01:    return "BOT-01";
            case Kind::BOT02:    return "BOT-02";
            case Kind::BOSS:     return "SPIDER";
        }
        return "?";
    }

private:
    State state;
    bool  hasTarget;
    Kind  targetKind;
    Vec3  targetPos;
    Vec3  targetVel;
    float targetRadius;

    float acquireTimer;
    float holdTimer;
    float time;
    float flash;

    float rx, ry, rvx, rvy;     // the reticle: position and velocity
    float size;                 // half size of the box, world units
    bool  placed;

    Vec3  shipPos;
    std::vector<Candidate> cands;
    int   matchedIndex;         // index into cands of the enemy we are following, or -1
    bool  manual;               // the current target was picked with Tab

    static float Dist(float ax, float ay, float bx, float by) {
        float dx = ax - bx, dy = ay - by;
        return sqrtf(dx * dx + dy * dy);
    }

    // Only enemies the player can see and that are in front of the ship can be locked.
    bool OnScreen(const Vec3& p) const {
        return p.x > shipPos.x + 0.5f &&
               p.x < GameConst::kWorldBoundX + 0.5f &&
               fabsf(p.y) < GameConst::kWorldBoundY;
    }

    // Inside the search area? factor 1 is the area itself, bigger is a larger area (used to let go of a target).
    // The area is the cone in front of the ship, cut off at the lock range (a distance from the ship).
    bool InReach(const Vec3& p, float factor) const {
        const float dx = p.x - shipPos.x;
        const float half = (kSearchBaseWidth + kSearchSpread * dx) * factor;
        return fabsf(p.y - shipPos.y) <= half && Dist(p.x, p.y, shipPos.x, shipPos.y) <= kLockRange * factor;
    }

    // Lower is better: close to the line straight ahead of the ship first, nearer before further.
    float Score(const Vec3& p) const {
        return fabsf(p.y - shipPos.y) + 0.3f * (p.x - shipPos.x);
    }

    // Bots and the boss beat asteroids. Between the same kind of enemy the lower score wins.
    bool Better(const Candidate& a, const Candidate& b) const {
        const bool aa = (a.kind == Kind::ASTEROID), ba = (b.kind == Kind::ASTEROID);
        if (aa != ba) return !aa;
        return Score(a.pos) < Score(b.pos);
    }

    float Progress() const {
        return hasTarget ? std::min(1.0f, acquireTimer / kLockTime) : 0.0f;
    }

    void Drop() {
        hasTarget = false;
        manual = false;
        state = State::SEARCH;
        acquireTimer = 0.0f;
        matchedIndex = -1;
    }

    void Acquire(int index) {
        const Candidate& c = cands[index];
        hasTarget    = true;
        targetKind   = c.kind;
        targetPos    = c.pos;
        targetVel    = c.vel;
        targetRadius = c.radius;
        matchedIndex = index;
        manual       = false;
        rvx *= 0.25f; rvy *= 0.25f;   // most of the sweep speed is gone when the box starts to focus, so it does not overshoot
        state        = State::ACQUIRE;
        acquireTimer = 0.0f;
    }
};

#endif // TARGETINGSYSTEM_H
