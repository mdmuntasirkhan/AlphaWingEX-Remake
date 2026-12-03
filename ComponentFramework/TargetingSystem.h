#ifndef TARGETINGSYSTEM_H
#define TARGETINGSYSTEM_H

#include <vector>
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <Vector.h>
#include <Matrix.h>
#include "imgui.h"
#include "GameConstants.h"
#include "HudAssemble.h"

using namespace MATH;

// The auto focus reticle. The look (v9): four thin corner brackets that are NOT joined into a box, plus four short
// crosshair end ticks around an empty centre (a cut-off crosshair). No plus, no triangles.
// The four corners are loose pieces: they float on their own springs while searching, get pulled in with magnet
// steps while focusing, and snap tight around the enemy when the lock lands.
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
// Nothing is drawn until the reticle has been placed (the first Update). SetAssemble(0 to 1) is the fly-in at the start of the level:
// the four corners come in from outside the screen like magnets and the rest fades in. 1 is the normal full reticle.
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
        int   hp    = 0;      // health now (0 with maxHp 0 means unknown)
        int   maxHp = 0;      // full health. For the boss this is 0 and hpFrac is used instead
        float hpFrac = 1.0f;  // health as 0 to 1, used for the boss
        int   phase = 0;      // boss phase 1 to 3, 0 for everything else
    };

    // ---- Tuning (world units unless it says otherwise) ----
    static constexpr float kLockRange       = 7.0f;   // an enemy must be closer than this (distance from the ship) to be locked
    static constexpr float kAimAhead        = 5.5f;   // the idle box sits this far straight in front of the ship
    static constexpr float kIdleDamping     = 0.5f;   // 1.0 = no bounce at all. Lower = a springier idle box (it overshoots a little)
    static constexpr float kIdleStiffness   = 60.0f;  // how fast the idle box catches up with the ship
    static constexpr float kBobAmount       = 0.08f;  // tiny hover bob of the idle box, in world units
    static constexpr float kBobSpeed        = 2.2f;   // radians per second
    static constexpr float kSearchBaseWidth = 2.0f;   // search cone: half height right next to the ship
    static constexpr float kSearchSpread    = 0.55f;  // search cone: extra half height for every unit further ahead
    static constexpr float kDropFactor      = 1.35f;  // the target is let go when it leaves the range and cone made this much bigger
    static constexpr float kSwapMargin      = 1.6f;   // another enemy must be this much closer to the aim line to take over
    static constexpr float kLockTime        = 0.7f;   // seconds from first focus to lock
    static constexpr float kHoldAfterSwitch = 2.2f;   // after a manual switch, auto drop and auto swap pause for this long
    static constexpr float kMatchRadius     = 1.2f;   // how far an enemy may move in one frame and still be the same enemy

    // ---- Look of the reticle ----
    // Sizes are in "demo pixels", the units of the preview Muntasir approved. 1 demo pixel = screen width / kDemoWidth
    // (about 1.3 pixels on a 1080p screen). Make kDemoWidth smaller to make the whole reticle bigger.
    static constexpr float kDemoWidth       = 1480.0f;
    static constexpr float kLooseness       = 0.11f;  // 0 = corners barely move, 1 = very loose. 0.11 is what Muntasir picked
    static constexpr float kCornerIdleHalf  = 16.0f;  // demo pixels: half size of the loose box while searching
    static constexpr float kFitRatio        = 1.0f;   // locked: half size = enemy radius * this + kFitAdd (never below kFitMin)
    static constexpr float kFitAdd          = 0.06f;
    static constexpr float kFitMin          = 0.28f;  // world units
    static constexpr float kPunch           = 4.0f;   // demo pixels the corners flare out at the moment of lock, then snap back
    static constexpr float kBracketLen      = 5.0f;   // demo pixels: length of each arm of a corner bracket
    static constexpr float kTickGap         = 7.0f;   // demo pixels: gap between the centre and the crosshair ticks while searching
    static constexpr float kTickGapLock     = 5.0f;   // ... and when locked
    static constexpr float kTickLen         = 4.0f;   // demo pixels: length of a crosshair tick
    static constexpr float kTrendLimit      = 0.3f;   // world units per second: slower than this the text says STEADY instead of CLOSING or RECEDING
    static constexpr float kLineWidth       = 1.0f;   // screen pixels (at 1080p) for every line of the reticle. Thin so it never hides the enemy
    static constexpr bool  kColorByState    = true;   // cyan searching, amber focusing, green locked. false = amber all the time

    TargetingSystem()
        : state(State::SEARCH), hasTarget(false), targetKind(Kind::BOT01),
          targetPos(0.0f, 0.0f, GameConst::kWorldZ), targetVel(0.0f, 0.0f, 0.0f), targetRadius(0.5f),
          acquireTimer(0.0f), holdTimer(0.0f), time(0.0f), flash(0.0f),
          rx(0.0f), ry(0.0f), rvx(0.0f), rvy(0.0f), ringR(1.0f), placed(false),
          shipPos(0.0f, 0.0f, GameConst::kWorldZ), matchedIndex(-1), manual(false),
          cornerInit(false), worldPerPx(0.0175f) {}

    // ---- Queries for the scene and for Bullet ----
    bool  IsLocked()      const { return hasTarget && state == State::LOCKED; }
    State GetState()      const { return state; }
    Kind  GetLockKind()   const { return targetKind; }
    Vec3  GetLockPos()    const { return targetPos; }
    Vec3  GetLockVel()    const { return targetVel; }
    int   GetLockHp()     const { return targetHp; }
    int   GetLockMaxHp()  const { return targetMaxHp; }
    float GetLockHpFrac() const { return targetHpFrac; }
    int   GetLockPhase()  const { return targetPhase; }
    float GetRangeRate()  const { return rangeRate; }   // world units per second, negative = the target is getting closer
    // The fly-in at the start of the level (see HudAssemble.h). 0 = nothing is drawn, 1 = the normal reticle.
    void  SetAssemble(float p) { assemble = std::max(0.0f, std::min(1.0f, p)); }
    // The scene tells us about the missiles, only for the text: how many are left and how much of the reload is still to go (0 = ready).
    void  SetMissileInfo(int count, float cooldownLeft) { msCount = count; msCooldown = cooldownLeft; }
    bool  IsManualPick()  const { return hasTarget && manual; }   // the player chose this one with Tab
    Vec3  GetReticlePos() const { return Vec3(rx, ry, GameConst::kWorldZ); }   // where the centre dots are drawn (for tests and debugging)
    float GetRingRadius() const { return ringR; }                              // half size of the loose box right now, world units
    Vec3  GetCornerPos(int i) const { return Vec3(cpx[i & 3], cpy[i & 3], GameConst::kWorldZ); }   // corner i: 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right

    void Reset() {
        Drop();
        holdTimer = 0.0f;
        placed = false;
        cornerInit = false;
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
                CopyInfo(cands[matchedIndex]);
            } else {
                Drop();    // it died, or it is gone
            }
        }
        if (hasTarget && !OnScreen(targetPos)) Drop();

        // How fast the distance to the target changes. Smoothed, so the CLOSING / RECEDING text does not flicker.
        if (hasTarget && dt > 0.0f) {
            const float r = Dist(targetPos.x, targetPos.y, shipPos.x, shipPos.y);
            if (rangeInit) rangeRate += ((r - prevRange) / dt - rangeRate) * std::min(1.0f, 8.0f * dt);
            else { rangeRate = 0.0f; rangeInit = true; }
            prevRange = r;
        }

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
            }
        }
        const float u = Progress();

        // 5. The centre of the reticle (where the dots are) follows its goal on a spring.
        // Searching: it hangs on a springy follow straight in front of the ship, with a tiny hover bob.
        float gx = aimX + 0.5f * kBobAmount * sinf(time * kBobSpeed * 0.7f + 1.0f);
        float gy = aimY + kBobAmount * sinf(time * kBobSpeed);
        if (hasTarget) { gx = targetPos.x; gy = targetPos.y; }

        const float K = (state == State::LOCKED) ? 1600.0f : (state == State::ACQUIRE) ? 260.0f : kIdleStiffness;
        const float zeta = (state == State::SEARCH) ? kIdleDamping : 1.0f;   // springy while searching, no bounce when focusing or locked
        const float D = 2.0f * zeta * sqrtf(K);
        int steps = (int)ceilf(dt / 0.008f);                   // small steps keep a stiff spring stable
        if (steps < 1) steps = 1;
        const float h = dt / (float)steps;
        for (int s = 0; s < steps; s++) {
            rvx += ((gx - rx) * K - rvx * D) * h;
            rvy += ((gy - ry) * K - rvy * D) * h;
            rx  += rvx * h;
            ry  += rvy * h;
        }

        // 6. The four corners. Each one is its own loose piece on its own spring.
        //    Searching: they hang around the aim point, each lagging a different amount, with a slow drift.
        //    Focusing:  they are pulled in with magnet steps (35 percent, 70 percent, 100 percent of the way).
        //    Locked:    they snap tight around the enemy, with a small punch outwards at the moment of lock.
        {
            const float wpp   = worldPerPx;                                   // world units per demo pixel
            const float amp   = 0.65f * (2.0f + 14.0f * kLooseness) * wpp;           // how far a corner drifts while searching
            const float kScl  = 1.2f - 0.5f * kLooseness;
            const float zS    = 0.62f - 0.25f * kLooseness;                  // damping while searching: lower = bouncier
            const float lockHalf = std::max(kFitMin, (hasTarget ? targetRadius : 0.3f) * kFitRatio + kFitAdd);
            const float idleHalf = std::max(kCornerIdleHalf * wpp, lockHalf * 1.25f);   // always wider than the locked box
            float eT = 0.0f;                                                  // magnet step: how far in the corners want to be
            if (state == State::ACQUIRE) eT = (u < 0.3f) ? 0.35f : (u < 0.62f) ? 0.7f : 1.0f;
            else if (state == State::LOCKED) eT = 1.0f;
            const float punch = (state == State::LOCKED) ? kPunch * wpp * flash : 0.0f;
            ringR = idleHalf + (lockHalf + punch - idleHalf) * eT;

            static const float kSgX[4]  = { -1.0f, 1.0f, -1.0f, 1.0f };      // top-left, top-right, bottom-left, bottom-right (world, y up)
            static const float kSgY[4]  = {  1.0f, 1.0f, -1.0f, -1.0f };
            static const float kFreq[4] = {  0.55f, 0.75f, 0.65f, 0.85f };
            static const float kBase[4] = { 40.0f, 52.0f, 46.0f, 60.0f };    // each corner has its own stiffness
            float goalX[4], goalY[4];
            for (int i = 0; i < 4; i++) {
                const float br = 1.0f + 0.06f * sinf(time * 1.1f + i * 1.7f) * (1.0f - eT);
                const float wx = sinf(time * kFreq[i] + i * 1.7f) * amp * (1.0f - eT);
                const float wy = cosf(time * kFreq[i] * 1.2f + i * 2.3f) * amp * (1.0f - eT);
                goalX[i] = gx + kSgX[i] * ringR * br + wx;
                goalY[i] = gy + kSgY[i] * ringR * br + wy;
            }
            if (!cornerInit) {
                for (int i = 0; i < 4; i++) { cpx[i] = goalX[i]; cpy[i] = goalY[i]; cvx[i] = 0.0f; cvy[i] = 0.0f; }
                cornerInit = true;
            }
            for (int i = 0; i < 4; i++) {
                float Kw, zw;
                if (state == State::LOCKED)       { Kw = 1600.0f; zw = 1.0f; }
                else if (state == State::ACQUIRE) { Kw = 300.0f;  zw = 0.55f; }
                else                              { Kw = kBase[i] * kScl; zw = zS; }
                const float Dw = 2.0f * zw * sqrtf(Kw);
                for (int s2 = 0; s2 < steps; s2++) {
                    cvx[i] += ((goalX[i] - cpx[i]) * Kw - cvx[i] * Dw) * h;
                    cvy[i] += ((goalY[i] - cpy[i]) * Kw - cvy[i] * Dw) * h;
                    cpx[i] += cvx[i] * h;
                    cpy[i] += cvy[i] * h;
                }
            }
        }
        flash = std::max(0.0f, flash - dt * 4.5f);
    }

    // Draws the reticle with ImGui. proj and view are the game camera, used to turn world units into pixels.
    void Draw(ImDrawList* dl, const Matrix4& proj, const Matrix4& view) const {
        if (!placed || assemble <= 0.001f) return;     // before the first Update the reticle has no place yet, so it draws nothing
        ImGuiViewport* vp = ImGui::GetMainViewport();
        auto toScreen = [&](const Vec3& w) {
            Vec4 clip = proj * view * Vec4(w, 1.0f);
            return ImVec2(vp->Pos.x + (0.5f + 0.5f * clip.x / clip.w) * vp->Size.x,
                          vp->Pos.y + (0.5f - 0.5f * clip.y / clip.w) * vp->Size.y);
        };

        const Vec3 reticleWorld(rx, ry, GameConst::kWorldZ);
        const ImVec2 c = toScreen(reticleWorld);
        const float ppu = fabsf(toScreen(Vec3(rx + 1.0f, ry, GameConst::kWorldZ)).x - c.x);   // pixels per world unit here
        const float u1  = vp->Size.x / kDemoWidth;                                              // one demo pixel, in screen pixels
        const float ui  = std::max(1.0f, vp->Size.y / 1080.0f);                                // line widths grow on big screens
        if (ppu > 1.0f) worldPerPx = u1 / ppu;                                                  // lets Update size things in world units
        // Text anchor: just outside the corners, with room for their breathing and floating.
        const float s    = ringR * ppu * 1.06f + (kBracketLen * 0.5f + 4.0f + 14.0f * kLooseness + 2.0f) * u1;

        int cr = 232, cg = 153, cb = 10;                                       // amber
        if (kColorByState) {
            cr = 79; cg = 227; cb = 255;                                       // search: cyan
            if (state == State::ACQUIRE) { cr = 255; cg = 150; cb = 50; }      // focusing: orange
            if (state == State::LOCKED)  { cr = 110; cg = 255; cb = 150; }     // locked: green
        }
        if (flash > 0.55f) { cr = 232; cg = 255; cb = 240; }                   // a short bright flash at the moment of lock
        const float ga = std::min(1.0f, assemble * 1.6f);                       // the fly-in: everything but the corners fades in over the first part
        auto colRaw = [&](float a) { return IM_COL32(cr, cg, cb, (int)(255.0f * std::min(1.0f, std::max(0.0f, a)))); };
        auto col = [&](float a) { return colRaw(a * ga); };

        // Crisp lines. The reticle moves smoothly, so its points land between pixels, and a thin diagonal-capable line gets smeared
        // over two pixel rows and flickers while it moves. Every line of the reticle is straight up-down or left-right, so each one
        // is drawn as a small filled rectangle on whole pixels (hl and vl). That is sharp at any resolution and does not depend on
        // how the graphics card anti-aliases lines. lw is the line width in whole pixels.
        const float lw = std::max(1.0f, floorf(kLineWidth * ui + 0.5f));
        auto sn = [&](const ImVec2& v) { return ImVec2(floorf(v.x), floorf(v.y)); };              // snap a point to a pixel
        auto wh = [&](float v) { return std::max(1.0f, floorf(v + 0.5f)); };                      // a whole number of pixels, at least 1
        auto hl = [&](float x0, float x1, float y, ImU32 cl) {                                     // horizontal line from x0 to x1 (both ends included)
            if (x1 < x0) std::swap(x0, x1);
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1 + lw, y + lw), cl); };
        auto vl = [&](float x, float y0, float y1, ImU32 cl) {                                     // vertical line from y0 to y1 (both ends included)
            if (y1 < y0) std::swap(y0, y1);
            dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + lw, y1 + lw), cl); };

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

        const bool lk = (state == State::LOCKED);

        // The thin scan line, only while the camera is focusing (two sweeps up and down during the focus).
        if (state == State::ACQUIRE) {
            const ImVec2 tl = toScreen(Vec3(cpx[0], cpy[0], GameConst::kWorldZ)), tr = toScreen(Vec3(cpx[1], cpy[1], GameConst::kWorldZ));
            const ImVec2 bl = toScreen(Vec3(cpx[2], cpy[2], GameConst::kWorldZ)), br2 = toScreen(Vec3(cpx[3], cpy[3], GameConst::kWorldZ));
            const float left = 0.5f * (tl.x + bl.x) + 8.0f * u1, right = 0.5f * (tr.x + br2.x) - 8.0f * u1;
            const float top  = 0.5f * (tl.y + tr.y), bottom = 0.5f * (bl.y + br2.y);
            const float sy = top + fmodf(u * 2.0f, 1.0f) * (bottom - top);
            const float syy = floorf(sy);
            dl->AddRectFilled(ImVec2(floorf(left), syy), ImVec2(floorf(right), syy + lw), col(0.4f));
        }

        // The four corner brackets. They are separate pieces, not a box. Each state has its own shape:
        //   searching  a plain thin L
        //   focusing   the same plain L in orange, its arms grow longer as the focus fills up
        //   locked     a long L with a solid square on the corner point and a faint second L just outside it
        {
            const float arm   = wh(kBracketLen * u1 * (lk ? 1.5f : (state == State::ACQUIRE) ? 1.0f + 0.5f * u : 1.0f));
            for (int i = 0; i < 4; i++) {
                const float sx = (i & 1) ? 1.0f : -1.0f;      // screen side: left or right
                const float sy = (i < 2) ? -1.0f : 1.0f;      // screen side: top or bottom
                ImVec2 p = sn(toScreen(Vec3(cpx[i], cpy[i], GameConst::kWorldZ)));
                float cornerA = 1.0f;
                if (assemble < 1.0f) {
                    // The fly-in: each corner is its own piece. It starts far outside, on its own side, floats in straight and is pulled in one after the other.
                    const float pc   = std::min(1.0f, std::max(0.0f, (assemble - 0.10f * (float)i) / 0.70f));
                    const float rest = 1.0f - HudAssemble::Magnet(pc);
                    const float away = 0.5f * std::max(vp->Size.x, vp->Size.y);    // how far outside it starts
                    const float relX = (p.x - c.x) + sx * away * rest;
                    const float relY = (p.y - c.y) + sy * away * rest;
                    p = sn(ImVec2(c.x + relX, c.y + relY));
                    cornerA = std::min(1.0f, pc * 3.0f);
                }
                hl(p.x, p.x - sx * arm, p.y, colRaw(0.95f * cornerA));        // the two arms of the L, sharing the corner pixel
                vl(p.x, p.y, p.y - sy * arm, colRaw(0.95f * cornerA));
                if (lk) {
                    const float dq = wh(2.4f * u1);                                          // solid square just inside the corner point
                    const float qx = floorf(p.x) - sx * dq, qy = floorf(p.y) - sy * dq;
                    const float h  = floorf(wh(1.1f * u1) * 0.5f + 0.5f);                    // half size in whole pixels
                    dl->AddRectFilled(ImVec2(qx - h, qy - h), ImVec2(qx + h + 1.0f, qy + h + 1.0f), col(1.0f));
                    const float dg = wh(3.2f * u1);                                          // faint second L just outside
                    const ImVec2 o(p.x + sx * dg, p.y + sy * dg);
                    const float a2 = wh(arm * 0.55f);
                    hl(o.x, o.x - sx * a2, o.y, col(0.45f));
                    vl(o.x, o.y, o.y - sy * a2, col(0.45f));
                }
            }
        }

        // The cut crosshair: just the four end ticks, with an empty centre. They tighten as the lock comes in.
        {
            const float e   = lk ? 1.0f : (state == State::ACQUIRE) ? std::min(1.0f, u * 1.5f) : 0.0f;
            const float spread = (1.0f - HudAssemble::Magnet(std::min(1.0f, assemble * 1.25f))) * 80.0f * u1;   // the ticks start wide and close in
            const float gap = wh((kTickGap + (kTickGapLock - kTickGap) * e) * u1 + spread);
            const float len = wh(kTickLen * u1 * (lk ? 1.15f : 1.0f));
            const float a   = (state == State::SEARCH) ? 0.6f : 0.85f;
            const ImVec2 cc = sn(c);
            hl(cc.x - gap - len, cc.x - gap - lw, cc.y, col(a));          // left tick
            hl(cc.x + gap, cc.x + gap + len - lw, cc.y, col(a));          // right tick
            vl(cc.x, cc.y - gap - len, cc.y - gap - lw, col(a));          // top tick
            vl(cc.x, cc.y + gap, cc.y + gap + len - lw, col(a));          // bottom tick
        }

        // Text.
        ImFont* font = ImGui::GetFont();
        const float fs = std::max(10.0f, 11.0f * ui);
        const char* tag = (state == State::SEARCH) ? "AF  SCAN" : (state == State::ACQUIRE) ? "AF  FOCUS" : "AF  LOCK";
        {
            ImVec2 tb = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, tag);
            dl->AddText(font, fs, ImVec2(floorf(c.x - tb.x * 0.5f), floorf(c.y - s - tb.y - 4.0f)), col(0.85f), tag);
        }

        // The bar under the box while focusing.
        if (state == State::ACQUIRE) {
            const float bx0 = floorf(c.x - s), bx1 = floorf(c.x + s), byy = floorf(c.y + s + 5.0f);
            dl->AddRectFilled(ImVec2(bx0, byy), ImVec2(bx1, byy + lw), IM_COL32(48, 58, 70, 255));                       // the empty track (solid, not see-through)
            dl->AddRectFilled(ImVec2(bx0, byy), ImVec2(floorf(bx0 + (bx1 - bx0) * u), byy + lw), col(0.9f));
        }

        // The readout beside the box. Every kind of information has its own colour, so it is easy to tell what is what.
        if (hasTarget) {
            struct Part { char txt[40]; ImU32 colr; };
            struct Row  { Part label, a, b; };            // a label, a first value and an optional second value
            Row rows[8]; int n = 0;
            int   hpRow = -1; float hpShown = 0.0f; ImU32 hpCol = 0;

            auto C = [](int r, int g, int bl) { return IM_COL32(r, g, bl, 240); };
            const ImU32 cLabel = IM_COL32(135, 150, 165, 215);      // the small grey words on the left
            const ImU32 cCyan = C(79, 227, 255), cOrange = C(255, 150, 50), cGreen = C(110, 255, 150), cRed = C(255, 95, 90);
            const ImU32 cBlue = C(120, 170, 255), cGrey = C(170, 180, 190), cWhite = C(235, 240, 248), cYellow = C(255, 205, 90);
            auto add = [&](const char* l, const char* a, ImU32 ca, const char* b2, ImU32 cb) {
                Row& r = rows[n++];
                snprintf(r.label.txt, sizeof(r.label.txt), "%s", l); r.label.colr = cLabel;
                snprintf(r.a.txt, sizeof(r.a.txt), "%s", a);         r.a.colr = ca;
                snprintf(r.b.txt, sizeof(r.b.txt), "%s", b2);        r.b.colr = cb;
            };
            // The name takes the colour of the kind of enemy.
            const ImU32 cKind = (targetKind == Kind::ASTEROID) ? C(205, 185, 150) : (targetKind == Kind::BOT01) ? C(255, 120, 110)
                              : (targetKind == Kind::BOT02) ? C(255, 160, 80) : C(200, 140, 255);

            if (state == State::ACQUIRE) {
                char pct[16]; snprintf(pct, sizeof(pct), "%d%%", (int)(u * 100.0f));
                add("TARGET", KindName(targetKind), cKind, "", 0);
                add("ACQUIRING", pct, cOrange, "", 0);
            } else {
                char buf[40];
                const float rng = Dist(targetPos.x, targetPos.y, shipPos.x, shipPos.y) * 10.0f;
                const float spd = sqrtf(targetVel.x * targetVel.x + targetVel.y * targetVel.y) * 10.0f;

                char ph[16] = ""; if (targetPhase > 0) snprintf(ph, sizeof(ph), "PHASE %d", targetPhase);
                add("LOCK", KindName(targetKind), cKind, ph, cYellow);

                if (targetMaxHp > 0) {                                  // health: 7/10 for bots and asteroids, a percent for the boss
                    hpShown = std::min(1.0f, std::max(0.0f, (float)targetHp / (float)targetMaxHp));
                    snprintf(buf, sizeof(buf), "%d/%d", targetHp, targetMaxHp);
                } else {
                    hpShown = std::min(1.0f, std::max(0.0f, targetHpFrac));
                    snprintf(buf, sizeof(buf), "%d%%", (int)(hpShown * 100.0f + 0.5f));
                }
                hpCol = (hpShown > 0.6f) ? cGreen : (hpShown > 0.3f) ? cYellow : cRed;    // green, then yellow, then red
                hpRow = n;
                add("HP", buf, hpCol, "", 0);

                snprintf(buf, sizeof(buf), "%d M", (int)rng);
                add("RNG", buf, cCyan, "", 0);

                char sp[24]; snprintf(sp, sizeof(sp), "%d M/S", (int)(spd + 0.5f));
                if (rangeRate < -kTrendLimit)     add("SPD", sp, cWhite, "CLOSING", cRed);        // coming at you: red
                else if (rangeRate > kTrendLimit) add("SPD", sp, cWhite, "RECEDING", cBlue);      // running away: blue
                else                              add("SPD", sp, cWhite, "STEADY", cGrey);

                char mc[16]; snprintf(mc, sizeof(mc), "x%d", msCount);
                char rl[24]; snprintf(rl, sizeof(rl), "RELOAD %d%%", (int)((1.0f - msCooldown) * 100.0f));
                if (msCount <= 0)            add("MSL", "EMPTY", cRed, "", 0);
                else if (msCooldown > 0.01f) add("MSL", mc, cWhite, rl, cOrange);
                else                         add("MSL", mc, cWhite, "READY", cGreen);
            }

            // Layout: one column of labels, one column of values.
            const float gapPx = wh(6.0f * u1);
            float labelW = 0.0f, valueW = 0.0f;
            for (int i = 0; i < n; i++) {
                labelW = std::max(labelW, font->CalcTextSizeA(fs, FLT_MAX, 0.0f, rows[i].label.txt).x);
                float w = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, rows[i].a.txt).x;
                if (rows[i].b.txt[0]) w += gapPx + font->CalcTextSizeA(fs, FLT_MAX, 0.0f, rows[i].b.txt).x;
                valueW = std::max(valueW, w);
            }
            labelW = ceilf(labelW) + gapPx;
            const bool right = c.x < vp->Pos.x + vp->Size.x * 0.62f;
            const float tx = floorf(right ? c.x + s + 16.0f : c.x - s - 16.0f);
            const float ty = floorf(c.y - s * 0.6f);
            const float bx = floorf(right ? tx : tx - (labelW + valueW));
            hl(floorf(right ? c.x + s + 4.0f : c.x - s - 4.0f), floorf(right ? tx - 3.0f : tx + 3.0f), ty, col(0.6f));   // the small line from the box to the text
            for (int i = 0; i < n; i++) {
                const float y = floorf(ty + 3.0f + i * (fs + 3.0f));
                dl->AddText(font, fs, ImVec2(bx, y), rows[i].label.colr, rows[i].label.txt);
                dl->AddText(font, fs, ImVec2(bx + labelW, y), rows[i].a.colr, rows[i].a.txt);
                const float aW = ceilf(font->CalcTextSizeA(fs, FLT_MAX, 0.0f, rows[i].a.txt).x);
                if (rows[i].b.txt[0]) dl->AddText(font, fs, ImVec2(bx + labelW + aW + gapPx, y), rows[i].b.colr, rows[i].b.txt);
                if (i == hpRow) {      // thin health bar under the HP value, in the same colour
                    const float by = floorf(y + fs + 2.0f), bw = floorf(std::max(aW, 54.0f * u1)), bxx = bx + labelW;
                    dl->AddRectFilled(ImVec2(bxx, by), ImVec2(bxx + bw, by + lw), IM_COL32(48, 58, 70, 255));               // the empty track (solid, not see-through)
                    dl->AddRectFilled(ImVec2(bxx, by), ImVec2(bxx + floorf(bw * hpShown), by + lw), hpCol);
                }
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
    int   targetHp = 0, targetMaxHp = 0;   // for the readout
    float targetHpFrac = 1.0f;
    int   targetPhase = 0;
    float prevRange = 0.0f, rangeRate = 0.0f;   // how fast the distance to the target changes (smoothed)
    bool  rangeInit = false;
    int   msCount = 0;                     // missiles left
    float msCooldown = 0.0f;               // 0 = ready, 1 = just fired

    float acquireTimer;
    float holdTimer;
    float time;
    float flash;

    float rx, ry, rvx, rvy;     // the reticle: position and velocity
    float ringR;                // half size of the loose box right now, world units
    bool  placed;
    float assemble = 1.0f;      // the fly-in, 0 to 1 (see SetAssemble)

    Vec3  shipPos;
    std::vector<Candidate> cands;
    int   matchedIndex;         // index into cands of the enemy we are following, or -1
    bool  manual;               // the current target was picked with Tab

    float cpx[4] = { 0.0f, 0.0f, 0.0f, 0.0f };    // the four corners (0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right): position
    float cpy[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float cvx[4] = { 0.0f, 0.0f, 0.0f, 0.0f };    // and velocity
    float cvy[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    bool  cornerInit;
    mutable float worldPerPx;                     // world units per demo pixel, measured by Draw and used by Update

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
        rangeInit = false;
    }

    void CopyInfo(const Candidate& c) {
        targetHp = c.hp; targetMaxHp = c.maxHp; targetHpFrac = c.hpFrac; targetPhase = c.phase;
    }

    void Acquire(int index) {
        const Candidate& c = cands[index];
        hasTarget    = true;
        targetKind   = c.kind;
        targetPos    = c.pos;
        targetVel    = c.vel;
        targetRadius = c.radius;
        CopyInfo(c);
        rangeInit    = false;
        matchedIndex = index;
        manual       = false;
        rvx *= 0.25f; rvy *= 0.25f;   // most of the sweep speed is gone when the box starts to focus, so it does not overshoot
        state        = State::ACQUIRE;
        acquireTimer = 0.0f;
    }
};

#endif // TARGETINGSYSTEM_H
