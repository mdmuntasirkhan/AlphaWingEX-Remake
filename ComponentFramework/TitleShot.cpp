#include "TitleShot.h"
#include "GameConstants.h"
#include "Fonts.h"
#include "IntroPost.h"      // only for IntroGl::BuildProgram
#include "Shader.h"
#include <MMath.h>
#include "imgui.h"
#include <SDL3/SDL_events.h>
#include <glew.h>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <random>

namespace {

constexpr float kPi = 3.14159265358979f;

float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

// Width of a text with letter spacing
float TrackedWidth(ImFont* font, float size, const char* text, float tracking) {
    float w = 0.0f;
    for (const char* p = text; *p; p++) {
        char s[2] = { *p, 0 };
        w += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
    }
    return w - tracking;
}

// Text centered on centerX with letter spacing
void DrawTracked(ImDrawList* dl, ImFont* font, float size, float centerX, float y, const char* text, ImU32 col, float tracking) {
    float x = centerX - TrackedWidth(font, size, text, tracking) * 0.5f;
    for (const char* p = text; *p; p++) {
        char s[2] = { *p, 0 };
        dl->AddText(font, size, ImVec2(x, y), col, s);
        x += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
    }
}

ImU32 Col(int r, int g, int b, float a) {
    return IM_COL32(r, g, b, (int)(255.0f * Clamp01(a)));
}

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
      shipPos(-18.0f, 0.0f, -10.0f), shipBank(0.0f), shipPitch(0.0f),
      streakAlpha(1.0f), lightAlpha(1.0f), beaconReady(false), beaconStart{ 0.0f, 0.0f, -16.0f },
      program(0), vao(0), vbo(0), drawW(1920.0f), drawH(1080.0f), selected(0) {}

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

void TitleShot::OnDestroy() {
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
    selected = 0;
}

void TitleShot::StartGame() {
    if (state != State::TITLE) return;
    beaconStart = BeaconTitlePos(time);   // the beacon leaves from where it is right now
    state = State::TRANSITION;
    transTime = 0.0f;
    startTime = time;
}

// ---------------------------------------------------------------------------------------------
// The shot, as functions of time
// ---------------------------------------------------------------------------------------------

// The ship glides in from the left slowly and then floats. Everything is slow ease-out, nothing repeats.
TitleShot::F3 TitleShot::ShipTitlePos(float tt) const {
    const float k = 1.0f - powf(1.0f - Seg(tt, 0.6f, 12.0f), 2.4f);
    return F3{ Lerp(-18.0f, -7.4f, k), 0.06f * sinf(1.1f * tt), -10.0f };
}

// The title camera: close to the ship, a bit above and in front, always drifting a little
void TitleShot::TitleCamera(float tt, const F3& ship, F3& pos, F3& dir, float& fov) const {
    const F3 off{ 3.4f + 0.5f * sinf(0.31f * tt), -0.9f + 0.3f * sinf(0.27f * tt + 1.0f), 3.7f };
    pos = F3{ ship.x + off.x, ship.y + off.y, ship.z + off.z };
    const F3 target{ ship.x + 1.1f, ship.y + 0.05f, ship.z };
    dir = Norm(F3{ target.x - pos.x, target.y - pos.y, target.z - pos.z });
    fov = 38.0f - 2.0f * Seg(tt, 0.0f, 14.0f);
}

// The satellite enters from the top left, a little in front of the ship, and drifts toward the middle.
// It is placed relative to the title camera so it always stays well framed, and it never sits under the menu.
TitleShot::F3 TitleShot::BeaconTitlePos(float tt) const {
    const F3 ship = ShipTitlePos(tt);
    F3 cp, cd; float cf;
    TitleCamera(tt, ship, cp, cd, cf);
    const F3 right = Norm(Cross(cd, F3{ 0.0f, 1.0f, 0.0f }));
    const F3 up = Cross(right, cd);
    const float rx = Lerp(-3.6f, 0.4f, Seg(tt, 6.0f, 20.0f));
    const float ry = 1.2f;
    const float dist = 6.5f;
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
    if (state == State::TRANSITION) {
        transTime += dt;
        if (transTime > kTransitionSeconds) transTime = kTransitionSeconds;
    }
    const float tt = time;
    const float trT = (state == State::TITLE) ? 0.0f : transTime;

    const float k = Seg(trT, 0.3f, 5.2f);              // how far the camera is on its way to the game view
    const float e = Sm(Seg(trT, 0.5f, 5.0f));          // how far the ship is on its way to the left quarter

    // Ship: floats in the title, then eases into the left quarter. The slide has zero speed at the end,
    // so the player gets control without any jump.
    const F3 st = ShipTitlePos(tt);
    const F3 fin{ shipFinalX, 0.0f, -10.0f };
    const F3 sp = Lerp3(st, fin, e);
    shipPos = Vec3(sp.x, sp.y, sp.z);
    shipBank = 4.0f * sinf(0.8f * tt) * (1.0f - e);
    shipPitch = 2.5f * sinf(0.6f * tt + 1.0f) * (1.0f - e);

    // Camera: from the title view to exactly the gameplay view
    F3 cp, cd; float cf;
    TitleCamera(tt, sp, cp, cd, cf);
    const F3 gp{ 0.0f, 0.0f, GameConst::kCameraZ };
    const F3 gd{ 0.0f, 0.0f, -1.0f };
    if (k >= 1.0f) {
        camPos = gp; camDir = gd; camFov = gameFov;
    } else {
        camPos = Lerp3(cp, gp, k);
        camPos.y += 1.4f * sinf(kPi * k);              // a small lift so the path sweeps instead of sliding
        camDir = Norm(Lerp3(cd, gd, k));
        camFov = Lerp(cf, gameFov, k);
    }
    view = MMath::lookAt(Vec3(camPos.x, camPos.y, camPos.z),
                         Vec3(camPos.x + camDir.x, camPos.y + camDir.y, camPos.z + camDir.z),
                         Vec3(0.0f, 1.0f, 0.0f));
    projection = MMath::perspective(camFov, aspect, 0.1f, 100.0f);

    // Stars: the speed grows slowly during the title and rushes up during the transition (it meets the warp)
    const float ramp = 0.22f + 0.78f * Seg(tt, 0.0f, 11.0f);
    const float boost = 1.0f + 3.0f * Seg(trT, 0.5f, 4.5f);
    scroll += ramp * boost * dt;

    streakAlpha = 1.0f - Seg(trT, 4.2f, 5.4f);
    lightAlpha = 1.0f - k;

    menuAlpha = Seg(tt, 4.5f, 6.5f) * (1.0f - Seg(trT, 0.0f, 0.6f));
    blackFade = 1.0f - Sm(tt / 1.6f);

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

    if (state == State::TRANSITION && transTime >= kTransitionSeconds) {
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

    verts.clear();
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
}

void TitleShot::RenderBeacon(Shader* shader, const Matrix4& proj, const Matrix4& v) const {
    if (!beaconReady || state == State::DONE) return;
    beacon.Render(shader, proj, v);
}

// ---------------------------------------------------------------------------------------------
// The menu (ImGui). Bigger than the old one. START begins the transition by itself.
// ---------------------------------------------------------------------------------------------
TitleShot::Action TitleShot::DrawMenu() {
    Action result = Action::NONE;
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    if (menuAlpha > 0.01f) {
        ImFont* fTitle = Fonts::title ? Fonts::title : ImGui::GetFont();
        ImFont* fItem  = Fonts::large ? Fonts::large : ImGui::GetFont();
        ImFont* fSmall = Fonts::medium ? Fonts::medium : ImGui::GetFont();
        const float a = menuAlpha;
        const float cx = W * 0.80f;

        // Header
        const float titleSize = H * 0.060f;
        DrawTracked(dl, fTitle, titleSize, cx, H * 0.13f, "ALPHA WING EX", Col(235, 244, 255, a), titleSize * 0.10f);
        const float subSize = H * 0.026f;
        DrawTracked(dl, fSmall, subSize, cx, H * 0.13f + titleSize * 1.25f, "REMAKE", Col(130, 190, 235, a), subSize * 0.55f);
        const float lineY = H * 0.13f + titleSize * 1.25f + subSize * 1.9f;
        dl->AddLine(ImVec2(cx - W * 0.045f, lineY), ImVec2(cx + W * 0.045f, lineY), Col(90, 210, 255, a * 0.8f), 1.5f);

        // Items
        static const char* labels[3] = { "START", "PROFILES AND SETTINGS", "QUIT" };
        const float itemSize = H * 0.040f;
        const float rowH = itemSize * 1.9f;
        const float rowW = W * 0.28f;
        const float y0 = H * 0.40f;
        const bool canUse = (state == State::TITLE) && menuAlpha > 0.85f;

        if (canUse) {
            // mouse: hover selects (only when the mouse really moves, so the keyboard keeps working)
            if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f) {
                for (int i = 0; i < 3; i++) {
                    const float ry = y0 + i * rowH * 1.25f;
                    if (io.MousePos.x >= cx - rowW * 0.5f && io.MousePos.x <= cx + rowW * 0.5f &&
                        io.MousePos.y >= ry && io.MousePos.y <= ry + rowH) selected = i;
                }
            }
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) selected = (selected + 1) % 3;
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)   || ImGui::IsKeyPressed(ImGuiKey_W)) selected = (selected + 2) % 3;
        }

        bool activate = false;
        if (canUse) {
            if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_Space))
                activate = true;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                const float ry = y0 + selected * rowH * 1.25f;
                if (io.MousePos.x >= cx - rowW * 0.5f && io.MousePos.x <= cx + rowW * 0.5f &&
                    io.MousePos.y >= ry && io.MousePos.y <= ry + rowH) activate = true;
            }
        }

        for (int i = 0; i < 3; i++) {
            const float ry = y0 + i * rowH * 1.25f;
            const bool sel = (i == selected);
            if (sel) {
                dl->AddRectFilled(ImVec2(cx - rowW * 0.5f, ry), ImVec2(cx + rowW * 0.5f, ry + rowH), Col(40, 110, 200, a * 0.28f));
                dl->AddRectFilled(ImVec2(cx - rowW * 0.5f, ry), ImVec2(cx - rowW * 0.5f + H * 0.005f, ry + rowH), Col(120, 220, 255, a));
            }
            DrawTracked(dl, fItem, itemSize, cx, ry + (rowH - itemSize) * 0.5f, labels[i],
                        sel ? Col(240, 248, 255, a) : Col(150, 178, 210, a * 0.85f), itemSize * 0.08f);
        }

        // Hint
        const float hintSize = H * 0.022f;
        DrawTracked(dl, fSmall, hintSize, cx, H * 0.88f, "W S or arrows: choose     ENTER: select",
                    Col(120, 150, 190, a * 0.8f), hintSize * 0.12f);

        if (activate) {
            if (selected == 0) StartGame();
            else if (selected == 1) result = Action::OLD_MENU;
            else result = Action::QUIT;
        }
    }

    // Fade in from black at the very start
    if (blackFade > 0.002f) {
        dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(W, H), IM_COL32(0, 0, 0, (int)(255.0f * blackFade)));
    }
    return result;
}
