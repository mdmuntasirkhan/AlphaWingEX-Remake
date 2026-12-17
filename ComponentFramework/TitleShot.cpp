#include "TitleShot.h"
#include "GameConstants.h"
#include "Fonts.h"
#include "TitleUi.h"
#include "AsciiBanner.h"
#include "Theme.h"
#include "Version.h"
#include "IntroPost.h"      // only for IntroGl::BuildProgram
#include "Shader.h"
#include "SceneSwitcher.h"
#include "QrCodes.h"        // the GitHub, portfolio and LinkedIn QR codes under the title menu
#include <MMath.h>
#include "imgui.h"
#include <SDL3/SDL_events.h>
#include <glew.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cfloat>
#include <random>

namespace {

constexpr float kPi = 3.14159265358979f;

using namespace TitleUi;   // Clamp01, TrackedWidth, DrawTracked, Col

// One small shader for everything the title draws in 3D space: soft round sprites (nebula, light, dust)
// and thin streaks (the stars rushing past). Both are quads with a soft edge, added on top of the black.
const char* kVert =
    "#version 450 core\n"
    "layout(location = 0) in vec2 inPos;\n"     // already in screen space (-1..1)
    "layout(location = 1) in vec2 inUv;\n"
    "layout(location = 2) in vec4 inCol;\n"
    "out vec2 uv;\n"
    "out vec4 col;\n"
    "void main() {\n"
    "  uv = inUv;\n"
    "  col = inCol;\n"
    "  gl_Position = vec4(inPos, 0.0, 1.0);\n"
    "}\n";

const char* kFrag =
    "#version 450 core\n"
    "in vec2 uv;\n"
    "in vec4 col;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "  float r2 = dot(uv, uv);\n"
    "  if (r2 > 1.0) discard;\n"
    "  float a = max(exp(-3.0 * r2) - 0.05, 0.0) / 0.95;\n"   // soft in the middle, zero at the edge
    "  fragColor = vec4(col.rgb, col.a * a);\n"
    "}\n";

}  // namespace

// ---------------------------------------------------------------------------------------------
// Math helpers
// ---------------------------------------------------------------------------------------------
float TitleShot::Sm(float x) { x = Clamp01(x); return x * x * (3.0f - 2.0f * x); }
float TitleShot::Seg(float t, float a, float b) { return Sm((t - a) / (b - a)); }

TitleShot::F3 TitleShot::Lerp3(const F3& a, const F3& b, float k) {
    return F3{ a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k };
}

TitleShot::F3 TitleShot::Norm(const F3& v) {
    const float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (l < 1e-6f) return F3{ 0.0f, 0.0f, -1.0f };
    return F3{ v.x / l, v.y / l, v.z / l };
}

TitleShot::F3 TitleShot::Cross(const F3& a, const F3& b) {
    return F3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

// ---------------------------------------------------------------------------------------------
// Create / destroy
// ---------------------------------------------------------------------------------------------
TitleShot::TitleShot()
    : state(State::TITLE), time(0.0f), transTime(0.0f), startTime(0.0f), scroll(0.0f),
      aspect(16.0f / 9.0f), gameFov(48.0f), menuAlpha(0.0f), blackFade(1.0f),
      camPos{ 0.0f, 0.0f, 0.0f }, camDir{ 0.0f, 0.0f, -1.0f }, camFov(38.0f),
      shipPos(-30.0f, 2.2f, -46.0f), shipBank(0.0f), shipPitch(0.0f), shipYaw(0.0f),
      handoffTex(0), handoffChecked(false), handoffAlpha(0.0f),
      streakAlpha(1.0f), lightAlpha(1.0f), beaconReady(false), beaconStart{ 0.0f, 0.0f, -16.0f },
      program(0), vao(0), vbo(0), drawW(1920.0f), drawH(1080.0f) {}

TitleShot::~TitleShot() {}

bool TitleShot::OnCreate() {
    program = IntroGl::BuildProgram(kVert, kFrag, "title streaks");
    if (program == 0) return false;

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLsizei stride = 8 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)(4 * sizeof(float)));
    glBindVertexArray(0);

    jump.Build();

    // The satellite beacon uses the same meshes as the real lost-shard beacon in the game
    beaconReady = beacon.OnCreate();
    if (beaconReady) beacon.Place(Vec3(0.0f, 0.0f, -16.0f), 0);

    // A fixed seed: the same sky every time
    std::mt19937 rng(11);
    auto uni = [&rng](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    stars.clear();
    for (int i = 0; i < 1300; i++) {
        Star s;
        s.x = uni(-45.0f, 45.0f);
        s.y = uni(-12.0f, 12.0f);
        s.z = -10.0f + uni(-16.0f, 3.0f);
        const float b = uni(0.0f, 1.0f);
        s.bright = b;
        s.speed = (2.2f + b * 8.8f);     // units per second at full speed
        stars.push_back(s);
    }

    // Far nebula clouds (very faint, far behind the ship). They give the empty parts of the screen some depth.
    blobs.clear();
    blobs.push_back({ -10.0f, -3.0f, -40.0f,  9.0f, 0.12f, 0.27f, 0.78f });
    blobs.push_back({  25.0f,  2.0f, -44.0f, 12.0f, 0.08f, 0.47f, 0.67f });
    blobs.push_back({  50.0f, -4.0f, -38.0f,  8.0f, 0.27f, 0.20f, 0.75f });
    blobs.push_back({ -40.0f,  3.0f, -46.0f, 11.0f, 0.10f, 0.35f, 0.70f });

    Begin();
    return true;
}

void TitleShot::FreeHandoff() {
    if (handoffTex) { glDeleteTextures(1, &handoffTex); handoffTex = 0; }
    handoffAlpha = 0.0f;
}

void TitleShot::OnDestroy() {
    FreeHandoff();
    if (beaconReady) { beacon.OnDestroy(); beaconReady = false; }
    if (vbo) { glDeleteBuffers(1, &vbo); vbo = 0; }
    if (vao) { glDeleteVertexArrays(1, &vao); vao = 0; }
    if (program) { glDeleteProgram(program); program = 0; }
}

void TitleShot::Begin() {
    state = State::TITLE;
    time = 0.0f;
    transTime = 0.0f;
    startTime = 0.0f;
    scroll = 0.0f;
    menuAlpha = 0.0f;
    blackFade = 1.0f;
    FreeHandoff();
    rewinding = holding = rewound = false;
    handoffChecked = false;     // the picture of the old scene is taken on the first Update (it is saved after the new scene is built)
    menu.Reset();
}

void TitleShot::StartGame() {
    if (state != State::TITLE) return;
    beaconStart = BeaconTitlePos(time);   // the beacon leaves from where it is right now
    state = State::TRANSITION;
    transTime = 0.0f;
    jump.Reset();
    startTime = time;
}

// The death rewind: the flight starts at its end (exactly the game view) and plays backwards
void TitleShot::BeginRewind() {
    state = State::TRANSITION;
    transTime = kTransitionSeconds;
    rewindClock = 0.0f;
    rewinding = true;
    holding = false;
    rewound = true;
    menuAlpha = 0.0f;
    blackFade = 0.0f;
}

// ---------------------------------------------------------------------------------------------
// The shot, as functions of time
// ---------------------------------------------------------------------------------------------

// Where the ship floats when it has arrived.
TitleShot::F3 TitleShot::ShipRestPos(float tt) const {
    return F3{ -7.4f, 0.06f * sinf(1.1f * tt), -10.0f };
}

// How far the ship is on its way in: 0 = far away, 1 = arrived. It comes in fast and slows down smoothly (no start-up, it is already moving).
float TitleShot::ShipArrival(float tt) const {
    const float k = Clamp01((tt - 0.2f) / 6.3f);
    return 1.0f - powf(1.0f - k, 3.0f);
}

// The ship comes in from the very back: far away, behind the stars, small, flying toward us and to the right, and then it settles.
TitleShot::F3 TitleShot::ShipTitlePos(float tt) const {
    const F3 rest = ShipRestPos(tt);
    const F3 from{ -30.0f, 2.2f, -46.0f };
    return Lerp3(from, rest, ShipArrival(tt));
}

// The title camera: close to the ship, a bit above and in front, always drifting a little
void TitleShot::TitleCamera(float tt, const F3& ship, F3& pos, F3& dir, float& fov) const {
    const F3 off{ 3.4f + 0.5f * sinf(0.31f * tt), -0.9f + 0.3f * sinf(0.27f * tt + 1.0f), 3.7f };
    pos = F3{ ship.x + off.x, ship.y + off.y, ship.z + off.z };
    const F3 target{ ship.x + 1.1f, ship.y + 0.05f, ship.z };
    dir = Norm(F3{ target.x - pos.x, target.y - pos.y, target.z - pos.z });
    fov = 31.0f - 2.0f * Seg(tt, 0.0f, 14.0f);          // a tight view that pushes in slowly, so the ship and the light read big
}

// The satellite enters from the top left, a little in front of the ship, and drifts toward the middle.
// It is placed relative to the title camera so it always stays well framed, and it never sits under the menu.
TitleShot::F3 TitleShot::BeaconTitlePos(float tt) const {
    const F3 ship = ShipRestPos(tt);
    F3 cp, cd; float cf;
    TitleCamera(tt, ship, cp, cd, cf);
    const F3 right = Norm(Cross(cd, F3{ 0.0f, 1.0f, 0.0f }));
    const F3 up = Cross(right, cd);
    const float dist = 6.5f;
    // placed by how much of the screen it takes (not in world units), so it stays in view whatever the field of view is
    const float halfH = tanf(cf * 0.5f * 3.14159265f / 180.0f) * dist;
    const float halfW = halfH * std::max(0.5f, aspect);
    const float rx = halfW * Lerp(-0.72f, 0.08f, Seg(tt, 6.0f, 20.0f));
    const float ry = halfH * 0.52f;
    return F3{ cp.x + right.x * rx + up.x * ry + cd.x * dist,
               cp.y + right.y * rx + up.y * ry + cd.y * dist,
               cp.z + right.z * rx + up.z * ry + cd.z * dist };
}

// ---------------------------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------------------------
void TitleShot::Update(float dt, float aspect_, float gameFovDeg, float shipFinalX) {
    aspect = aspect_;
    gameFov = gameFovDeg;
    time += dt;
    float jumpDt = dt;   // how far the flight's light moves this frame (backwards while the flight rewinds)
    if (state == State::TRANSITION) {
        if (rewinding) {
            // fast at first, then it eases to a stop where it waits
            rewindClock += dt;
            const float u = Clamp01(rewindClock / kRewindSeconds);
            const float to = kTransitionSeconds - (kTransitionSeconds - kHoldAt) * (1.0f - powf(1.0f - u, 2.2f));
            jumpDt = to - transTime;
            transTime = to;
            if (u >= 1.0f) { rewinding = false; holding = true; transTime = kHoldAt; }
        } else if (!holding) {
            transTime += dt;
            if (transTime > kTransitionSeconds) transTime = kTransitionSeconds;
        }
    }
    const float tt = time;
    const float trT = (state == State::TITLE) ? 0.0f : transTime;

    const float e = Sm(Seg(trT, 0.5f, 3.6f));          // how far the ship is on its way to its place in the game (a short glide)

    // Ship: comes in from the far back and floats in the title. After Start it glides to its place in the game (zero speed
    // at the end) and from there it only floats: it never shakes, it has its own slow sway and roll through the whole flight.
    const F3 st = ShipTitlePos(tt);
    const F3 fin{ shipFinalX, 0.0f, -10.0f };
    const F3 sp = Lerp3(st, fin, e);
    const float settle = 1.0f - TitleJump::Smoother((trT - 10.6f) / 2.6f);   // the floating calms down as the game view arrives
    const float J = TitleJump::Jump(trT);
    const float bobY = (state == State::TITLE) ? 0.0f : e * 0.07f * sinf(1.1f * tt) * settle;
    shipPos = Vec3(sp.x, sp.y + bobY, sp.z);

    // On the way in the nose points where it flies (toward us and to the right), then it turns to face right and banks into the turn
    const float arrive = ShipArrival(tt);
    const float turn = Seg(arrive, 0.35f, 0.97f);                 // 0 = still heading in, 1 = turned
    constexpr float kHeadingYaw = -63.0f;                         // the nose points mostly toward the camera at the start
    shipYaw  = kHeadingYaw * (1.0f - turn) * (1.0f - e);
    shipBank = (4.0f * sinf(0.8f * tt) + 14.0f * sinf(kPi * turn)) * (1.0f - e);
    shipPitch = 2.5f * sinf(0.6f * tt + 1.0f) * (1.0f - e);
    if (state == State::TRANSITION) {
        // its own flight: a slow sway while it waits, the nose lifts a little as the gate opens (a breath in),
        // a long calm roll inside the slipstream, a soft dip on the way out, then it levels off for the game
        const float sway = 5.0f * sinf(0.75f * (holding ? tt : trT)) * (1.0f - J);   // (it keeps swaying while the death rewind waits)
        const float roll = 11.0f * sinf(0.9f * (trT - 4.9f)) * J;
        const float dip  = -7.0f * TitleJump::Bump(trT, 9.2f, 11.2f);
        shipBank += e * (sway + roll + dip) * settle;
        shipPitch += e * (4.0f * TitleJump::Bump(trT, 4.0f, 5.6f) + 1.5f * sinf(0.7f * trT) * J) * settle;
        shipYaw  += e * 3.0f * sinf(0.5f * trT) * J * settle;
    }

    // Camera: in the title it stays where the title wants it (built around the place the ship will float at).
    // After Start it swings round behind the ship, stays there through the slipstream, then swings round to exactly the game view.
    // Each swing goes round the ship on a curve (it lifts and moves out in the middle), never through it.
    F3 cp, cd; float cf;
    TitleCamera(tt, Lerp3(ShipRestPos(tt), fin, e), cp, cd, cf);
    if (state == State::TITLE) {
        camPos = cp; camDir = cd; camFov = cf;
    } else {
        const float s1 = TitleJump::SwingIn(trT), s2 = TitleJump::SwingOut(trT);
        const F3 titleT{ cp.x + cd.x * 10.0f, cp.y + cd.y * 10.0f, cp.z + cd.z * 10.0f };
        const F3 chaseP{ fin.x + TitleJump::kChaseEye[0], fin.y + TitleJump::kChaseEye[1], fin.z + TitleJump::kChaseEye[2] };
        const F3 chaseT{ fin.x + TitleJump::kChaseTarget[0], fin.y + TitleJump::kChaseTarget[1], fin.z + TitleJump::kChaseTarget[2] };
        const F3 gameP{ 0.0f, 0.0f, GameConst::kCameraZ };
        const F3 gameT{ 0.0f, 0.0f, GameConst::kCameraZ - 15.7f };
        F3 pos = Lerp3(Lerp3(cp, chaseP, s1), gameP, s2);
        F3 tgt = Lerp3(Lerp3(titleT, chaseT, s1), gameT, s2);
        pos.y += 0.6f * sinf(kPi * s1) + 0.8f * sinf(kPi * s2);
        pos.z += 1.8f * sinf(kPi * s1) + 2.5f * sinf(kPi * s2);
        pos.x -= 1.0f * sinf(kPi * s2);
        camPos = pos;
        camDir = Norm(F3{ tgt.x - pos.x, tgt.y - pos.y, tgt.z - pos.z });
        camFov = Lerp(Lerp(cf, TitleJump::kChaseFov, s1), gameFov, s2) + TitleJump::kJumpFovAdd * J;
        if (trT >= kTransitionSeconds - 0.01f) { camPos = gameP; camDir = F3{ 0.0f, 0.0f, -1.0f }; camFov = gameFov; }
        jump.Update(trT, jumpDt);
    }
    view = MMath::lookAt(Vec3(camPos.x, camPos.y, camPos.z),
                         Vec3(camPos.x + camDir.x, camPos.y + camDir.y, camPos.z + camDir.z),
                         Vec3(0.0f, 1.0f, 0.0f));
    projection = MMath::perspective(camFov, aspect, 0.1f, 100.0f);

    // Stars: the speed grows slowly during the title and rushes up during the transition (it meets the warp)
    const float ramp = 0.22f + 0.78f * Seg(tt, 0.0f, 11.0f);
    const float boost = 1.0f + 3.0f * Seg(trT, 0.5f, 4.5f);
    scroll += ramp * boost * dt;

    streakAlpha = 1.0f - Seg(trT, 1.6f, 3.4f);
    lightAlpha = 1.0f - TitleJump::SwingIn(trT);

    // The menu comes in while the ship is still settling, so the title does not make you wait
    menuAlpha = Seg(tt, 3.0f, 4.6f) * (1.0f - Seg(trT, 0.0f, 0.6f));

    // Coming from another scene (the notice): its last picture fades out over the title, so one blends into the other.
    // Without a picture, a short fade from black.
    if (!handoffChecked) {
        handoffChecked = true;
        handoffTex = SceneSwitcher::TakeHandoff();
    }
    if (handoffTex) {
        // the notice goes see-through a little after the title starts to come up from black, so you see the title through it
        handoffAlpha = 1.0f - Sm((tt - 0.3f) / (kHandoffSeconds - 0.3f));
        blackFade = 1.0f - Sm(tt / (kHandoffSeconds - 0.6f));
        if (tt >= kHandoffSeconds) FreeHandoff();
    } else {
        blackFade = 1.0f - Sm(tt / 0.9f);
    }

    // Beacon
    if (beaconReady) {
        F3 bp;
        if (state == State::TITLE) {
            bp = BeaconTitlePos(tt);
        } else {
            const F3 away{ 18.0f, 2.0f, -10.6f };      // it flies off to the right, ahead of the ship
            const float q = Seg(trT, 0.3f, 5.4f);
            bp = Lerp3(beaconStart, away, q * q);
        }
        beacon.MoveTo(Vec3(bp.x, bp.y, bp.z));
        beacon.Update(dt);
    }

    if (state == State::TRANSITION && !rewinding && !holding && transTime >= kTransitionSeconds) {
        state = State::DONE;
    }
}

// ---------------------------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------------------------
void TitleShot::AddSprite(std::vector<float>& v, float cx, float cy, float rx, float ry,
                          float r, float g, float b, float a) const {
    const float W = drawW, H = drawH;
    const float xs[4] = { cx - rx, cx + rx, cx + rx, cx - rx };
    const float ys[4] = { cy - ry, cy - ry, cy + ry, cy + ry };
    const float us[4] = { -1.0f, 1.0f, 1.0f, -1.0f };
    const float vs[4] = { -1.0f, -1.0f, 1.0f, 1.0f };
    const int order[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++) {
        const int c = order[i];
        v.push_back(xs[c] / W * 2.0f - 1.0f);
        v.push_back(1.0f - ys[c] / H * 2.0f);
        v.push_back(us[c]); v.push_back(vs[c]);
        v.push_back(r); v.push_back(g); v.push_back(b); v.push_back(a);
    }
}

void TitleShot::AddStreak(std::vector<float>& v, float x0, float y0, float x1, float y1, float widthPx, float tailU,
                          float r, float g, float b, float a) const {
    const float W = drawW, H = drawH;
    const float dx = x1 - x0, dy = y1 - y0;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.5f) return;
    const float px = -dy / len * widthPx, py = dx / len * widthPx;
    const float xs[4] = { x0 + px, x0 - px, x1 - px, x1 + px };
    const float ys[4] = { y0 + py, y0 - py, y1 - py, y1 + py };
    const float us[4] = { 0.0f, 0.0f, tailU, tailU };
    const float vs[4] = { 1.0f, -1.0f, -1.0f, 1.0f };
    const int order[6] = { 0, 1, 2, 0, 2, 3 };
    for (int i = 0; i < 6; i++) {
        const int c = order[i];
        v.push_back(xs[c] / W * 2.0f - 1.0f);
        v.push_back(1.0f - ys[c] / H * 2.0f);
        v.push_back(us[c]); v.push_back(vs[c]);
        v.push_back(r); v.push_back(g); v.push_back(b); v.push_back(a);
    }
}

// ---------------------------------------------------------------------------------------------
// Render: nebula, far light, dust and the star streaks (all in 3D, seen through the title camera)
// ---------------------------------------------------------------------------------------------
void TitleShot::RenderWorld() const {
    if (!program || state == State::DONE) return;

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    drawW = (float)vp[2];
    drawH = (float)vp[3];
    const float W = drawW, H = drawH;
    verts.clear();
    if (state == State::TRANSITION) DrawJumpLight(W, H);   // the flight's own light (with any sky)
    if (externalSky) { FlushVerts(); return; }             // the space journey draws the sky itself

    const F3 fwd = camDir;
    const F3 right = Norm(Cross(fwd, F3{ 0.0f, 1.0f, 0.0f }));
    const F3 up = Cross(right, fwd);
    const float tanH = tanf(camFov * kPi / 360.0f);
    const float fpx = (H * 0.5f) / tanH;

    // world point to screen pixels. false when the point is behind the camera.
    auto toScreen = [&](const F3& p, float& sx, float& sy, float& d) -> bool {
        const F3 rel{ p.x - camPos.x, p.y - camPos.y, p.z - camPos.z };
        d = Dot(rel, fwd);
        if (d < 0.4f) return false;
        sx = W * 0.5f + Dot(rel, right) * fpx / d;
        sy = H * 0.5f - Dot(rel, up) * fpx / d;
        return true;
    };

    const float tt = time;

    // The light at the far end of the hyperspace lane, behind the ship
    {
        float sx, sy, d;
        if (toScreen(F3{ -60.0f, 0.0f, -12.0f }, sx, sy, d)) {
            const float r = H * 0.47f;
            AddSprite(verts, sx, sy, r, r * 0.7f, 0.27f, 0.47f, 1.0f, 0.55f * lightAlpha * Seg(tt, 0.0f, 6.0f));
        }
    }

    // Nebula clouds, drifting very slowly
    for (const Blob& b : blobs) {
        float x = b.x - 0.35f * scroll;
        x -= 120.0f * floorf((x + 60.0f) / 120.0f);
        float sx, sy, d;
        if (!toScreen(F3{ x, b.y, b.z }, sx, sy, d)) continue;
        const float rr = b.radius * fpx / d;
        AddSprite(verts, sx, sy, rr, rr * 0.45f, b.r, b.g, b.b, 0.30f * Seg(tt, 2.0f, 9.0f) * lightAlpha);
    }

    // Star streaks
    const float ramp = 0.22f + 0.78f * Seg(tt, 0.0f, 11.0f);
    const float boost = 1.0f + 3.0f * Seg(state == State::TITLE ? 0.0f : transTime, 0.5f, 4.5f);
    const float lenK = ramp * boost;
    for (const Star& s : stars) {
        float x = s.x - s.speed * scroll;
        x -= 90.0f * floorf((x + 45.0f) / 90.0f);

        // keep the stars out of the flight tube of the ship, so none runs through it
        if (fabsf(x - shipPos.x) < 5.0f) {
            const float dy = s.y - shipPos.y, dz = s.z - shipPos.z;
            if (dy * dy + dz * dz < 0.81f) continue;
        }

        float hx, hy, hd, tx, ty, td;
        if (!toScreen(F3{ x, s.y, s.z }, hx, hy, hd)) continue;
        if (hd < 3.0f) continue;                       // nothing close to the camera (it would cross the whole screen)
        if (!toScreen(F3{ x + s.speed * 0.12f * lenK, s.y, s.z }, tx, ty, td)) continue;
        if (hx < -100.0f || hx > W + 100.0f || hy < -100.0f || hy > H + 100.0f) continue;

        const float fade = std::min(1.0f, std::max(0.15f, 1.2f - hd / 40.0f));
        const float b = s.bright;
        const float widthPx = (0.7f + 3.0f / std::max(hd, 1.0f)) * (H / 450.0f) * 0.9f;
        AddStreak(verts, hx, hy, tx, ty, widthPx, 0.7f,
                  (150.0f * b + 60.0f) / 255.0f, (190.0f * b + 40.0f) / 255.0f, 1.0f,
                  fade * (0.55f + 0.45f * b) * streakAlpha);
    }

    // Soft dust in the foreground (out of focus lights)
    const float dustK = lightAlpha * Seg(tt, 1.5f, 5.0f);
    if (dustK > 0.01f) {
        for (int i = 0; i < 14; i++) {
            const float fx = fmodf(0.071f * (float)(i * 53 % 14) + 0.13f * i, 1.0f);
            const float fy = fmodf(0.37f * (float)i + 0.11f, 1.0f);
            const float ba = 0.2f + 0.8f * fmodf(0.618f * (float)(i + 1), 1.0f);
            const float rad = (6.0f + 16.0f * fmodf(0.414f * (float)(i + 2), 1.0f)) * (H / 450.0f);
            float x = fmodf(fx * W - 14.0f * scroll * ba * (H / 450.0f) + 100.0f * W, W);
            const float y = fy * H + 4.0f * (H / 450.0f) * sinf(0.3f * tt + (float)i);
            AddSprite(verts, x, y, rad, rad, 0.47f, 0.67f, 1.0f, 0.12f * ba * dustK);
        }
    }

    FlushVerts();
}

// Draws what is in verts (soft additive quads), then empties it
void TitleShot::FlushVerts() const {
    if (verts.empty()) return;

    const GLboolean depthWas = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glUseProgram(program);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(float)), verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts.size() / 8));
    glBindVertexArray(0);
    glUseProgram(0);

    glDisable(GL_BLEND);
    if (depthWas) glEnable(GL_DEPTH_TEST);
    verts.clear();
}

// The flight's light: each 3D line piece (TitleJump.h) is seen through this frame's camera and drawn as a thin streak.
// Widths are given for a 1080 pixel high screen and scale with the real height.
void TitleShot::DrawJumpLight(float W, float H) const {
    const F3 fwd = camDir;
    const F3 right = Norm(Cross(fwd, F3{ 0.0f, 1.0f, 0.0f }));
    const F3 up = Cross(right, fwd);
    const float fpx = (H * 0.5f) / tanf(camFov * kPi / 360.0f);
    auto toScreen = [&](float x, float y, float z, float& sx, float& sy) -> bool {
        const F3 rel{ x - camPos.x, y - camPos.y, z - camPos.z };
        const float d = Dot(rel, fwd);
        if (d < 0.3f) return false;
        sx = W * 0.5f + Dot(rel, right) * fpx / d;
        sy = H * 0.5f - Dot(rel, up) * fpx / d;
        return true;
    };
    // while the death rewind waits before the jump, the thin line of light breathes a little (it is about to open)
    const float lightT = holding ? transTime + 0.12f * (0.5f + 0.5f * sinf(time * 2.2f)) : transTime;
    jump.Pieces(lightT, shipPos.x, 0.0f, shipPos.z, jumpPieces);
    const float px = H / 1080.0f;
    for (const TitleJump::Piece& p : jumpPieces) {
        float ax, ay, bx, by;
        if (!toScreen(p.ax, p.ay, p.az, ax, ay) || !toScreen(p.bx, p.by, p.bz, bx, by)) continue;
        if ((ax < -200.0f && bx < -200.0f) || (ax > W + 200.0f && bx > W + 200.0f) ||
            (ay < -200.0f && by < -200.0f) || (ay > H + 200.0f && by > H + 200.0f)) continue;
        const float dx = bx - ax, dy = by - ay;
        if (dx * dx + dy * dy < 1.0f) { bx = ax + 1.0f; }   // a far star: still a tiny dot
        AddStreak(verts, ax, ay, bx, by, p.width * px, 0.9f, std::min(1.0f, p.r), std::min(1.0f, p.g), std::min(1.0f, p.b), p.a);
    }
}

void TitleShot::RenderBeacon(Shader* shader, const Matrix4& proj, const Matrix4& v) const {
    if (!beaconReady || state == State::DONE || rewound) return;
    beacon.Render(shader, proj, v);
}

// ---------------------------------------------------------------------------------------------
// The header and the menu (ImGui). The menu itself is TitleMenu, this only places it.
// ---------------------------------------------------------------------------------------------
TitleShot::Action TitleShot::DrawMenu() {
    Action result = Action::NONE;
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    if (menuAlpha > 0.01f && menu.OnCredits()) {
        // the credits are rolling (TitleMenu, CreditsRoll.h): no name and no version, only the credits over the sky
        const bool canUse = (state == State::TITLE) && menuAlpha > 0.85f;
        menu.Draw(menuAlpha, canUse);
    } else if (menuAlpha > 0.01f) {
        ImFont* fTitle = Fonts::title ? Fonts::title : ImGui::GetFont();
        ImFont* fSmall = Fonts::medium ? Fonts::medium : ImGui::GetFont();
        const float a = menuAlpha * menu.ReturnFade();   // after the credits the name fades back in with the menu
        const float cx = Theme::TitleLayout().cx;   // the middle of the name and the menu (on the right, the same edge in every look)

        // Header
        // The name, drawn by the look that is on (Theme.h): spaced Exo 2, yellow pixel letters with a pink shadow,
        // amber pixel letters, or ASCII art. It must fit the right side of the screen.
        (void)fTitle;
        // the name, REMAKE and the line are the top of one group with the menu box (Theme::TitleLayout)
        const Theme::TitleLayoutInfo L = Theme::TitleLayout();
        const float subSize = L.subSize;
        // over the name, like "Tony Hawk's Pro Skater": whose game it is
        // "A MUNTASIR KHAN GAME": a bit bigger than REMAKE, in blue, with clear room above the name
        // (measured from the approved mockup: 36 px letters with 8 px spacing at 4K, about 50 px of space above the big name)
        float own = subSize * 0.78f;
        if (Fonts::look != 0) own = std::max(16.0f, std::round(own / 8.0f) * 8.0f);   // pixel fonts: a multiple of 8, crisp
        DrawTracked(dl, fSmall, own, cx, L.top - own - subSize * 0.22f, "A MUNTASIR KHAN GAME", Col(115, 225, 255, a), own * 0.22f);
        const float titleH = Theme::Header(dl, cx, L.top, "ALPHA WING EX", a, L.room, L.titleSize);
        DrawTracked(dl, fSmall, subSize, cx, L.top + titleH, "REMAKE", Col(130, 190, 235, a), subSize * 0.55f);
        if (menu.OnMain()) QrCodes::Draw(a);   // under the menu box: GITHUB, PORTFOLIO, LINKEDIN (only on the main menu page)
        const float lineY = L.top + titleH + subSize * 1.9f;
        dl->AddLine(ImVec2(cx - W * 0.045f, lineY), ImVec2(cx + W * 0.045f, lineY), Col(90, 210, 255, a * 0.8f), 1.5f);

        // The menu. It may take the mouse and the keys only while the title is up and the fade is nearly done.
        const bool canUse = (state == State::TITLE) && menuAlpha > 0.85f;
        const TitleMenu::Result r = menu.Draw(a, canUse);
        if (r == TitleMenu::Result::START_GAME) { StartGame(); result = Action::GAME_STARTED; }
        else if (r == TitleMenu::Result::QUIT)  result = Action::QUIT;
        else if (r == TitleMenu::Result::VOLUMES_CHANGED) result = Action::VOLUMES_CHANGED;

        // Version, bottom right
        char ver[64];
        snprintf(ver, sizeof(ver), "Alpha Engine  v%d.%d.%d  build %d",
                 AppVersion::kMajor, AppVersion::kMinor, AppVersion::kPatch, AppVersion::kBuild);
        const float verSize = H * 0.016f;
        const ImVec2 vs = fSmall->CalcTextSizeA(verSize, 10000.0f, 0.0f, ver);
        dl->AddText(fSmall, verSize, ImVec2(W - vs.x - W * 0.01f, H - vs.y - H * 0.015f), Col(110, 130, 160, a * 0.7f), ver);
    }

    // Fade in from black at the very start
    if (blackFade > 0.002f) {
        dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(255.0f * blackFade)));
    }
    if (handoffTex && handoffAlpha > 0.002f) {
        // the last picture of the scene before the title (OpenGL pictures are upside down, so the v of the image is flipped)
        dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)handoffTex), ImVec2(0.0f, 0.0f), ImVec2(W, H),
                     ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f), IM_COL32(255, 255, 255, (int)(255.0f * handoffAlpha)));
    }
    return result;
}
