#include "SceneIntro.h"
#include "SpaceJourney.h"   // the ONE space of the whole game starts here
#include "MeshPaths.h"
#include "SceneSwitcher.h"
#include "Fonts.h"
#include "imgui.h"
#include "tiny_obj_loader.h"      // only the parser, the implementation is compiled in Mesh.cpp
#include <SDL3/SDL.h>
#include <Vector.h>
#include <Matrix.h>
#include <MMath.h>
#include <array>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <iostream>
#include <algorithm>

using namespace MATH;

namespace {

const float kPi = 3.14159265f;
const float kBaseCamD = 12.0f;            // camera distance (the satellite is made 2.6 units big, see kSatelliteSize)
const float kSatelliteSize = 2.6f;        // the biggest side of the finished satellite, in world units
const float kFeatureAngleDeg = 10.0f;     // an edge is drawn when the two faces beside it differ by more than this

const char* kFullscreenVert =
    "#version 450 core\n"
    "out vec2 uv;\n"
    "void main(){\n"
    "  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
    "  uv = p;\n"
    "  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
    "}\n";

// The game's background: black, with the deep blue band across the top (solid for the top 15 percent, fading to black at 33 percent).
const char* kSkyFrag =
    "#version 450 core\n"
    "in vec2 uv;\n"
    "out vec4 fragColor;\n"
    "void main(){\n"
    "  float y = 1.0 - uv.y;\n"                                   // 0 at the top of the screen
    "  float k = clamp((0.33 - y) / 0.18, 0.0, 1.0);\n"
    "  fragColor = vec4(vec3(10.0, 30.0, 120.0) / 255.0 * k, 1.0);\n"
    "}\n";

const char* kStarVert =
    "#version 450 core\n"
    "layout(location=0) in vec2 pos;\n"
    "layout(location=1) in float size;\n"
    "layout(location=2) in float bright;\n"
    "layout(location=3) in float phase;\n"
    "uniform vec2 drift;\n"
    "uniform float zoom;\n"
    "uniform float time;\n"
    "uniform float pxScale;\n"
    "out float vb;\n"
    "void main(){\n"
    "  vec2 p = vec2(pos.x * 2.0 - 1.0, 1.0 - pos.y * 2.0);\n"
    "  float par = 0.3 + 0.7 * bright;\n"                          // brighter stars are closer, so they move more with the camera
    "  p = p * (1.0 + (zoom - 1.0) * par) + drift * par;\n"
    "  p.y = mod(p.y + time * 0.004 * par + 1.0, 2.0) - 1.0;\n"
    "  gl_Position = vec4(p, 0.0, 1.0);\n"
    "  gl_PointSize = size * pxScale;\n"
    "  vb = bright * (0.75 + 0.25 * sin(time * (0.8 + bright) + phase));\n"
    "}\n";

const char* kStarFrag =
    "#version 450 core\n"
    "in float vb;\n"
    "out vec4 fragColor;\n"
    "void main(){\n"
    "  float a = smoothstep(0.5, 0.0, length(gl_PointCoord - 0.5));\n"
    "  fragColor = vec4(vec3(0.75, 0.86, 1.0) * vb, a * vb);\n"
    "}\n";

// Thin glowing lines. Every edge is two triangles (a ribbon) that the vertex shader makes a fixed number of pixels wide.
const char* kWireVert =
    "#version 450 core\n"
    "layout(location=0) in vec3 pa;\n"
    "layout(location=1) in vec3 pb;\n"
    "layout(location=2) in vec2 corner;\n"                          // x: 0 = start of the edge, 1 = end. y: -1 or +1 = which side
    "uniform mat4 mvp;\n"
    "uniform vec2 screen;\n"
    "uniform float width;\n"
    "out float vSide;\n"
    "void main(){\n"
    "  vec4 ca = mvp * vec4(pa, 1.0);\n"
    "  vec4 cb = mvp * vec4(pb, 1.0);\n"
    "  vec2 sa = ca.xy / ca.w * screen * 0.5;\n"
    "  vec2 sb = cb.xy / cb.w * screen * 0.5;\n"
    "  vec2 d = sb - sa;\n"
    "  float l = length(d);\n"
    "  d = l > 0.0001 ? d / l : vec2(1.0, 0.0);\n"
    "  vec2 n = vec2(-d.y, d.x);\n"
    "  vec4 c = mix(ca, cb, corner.x);\n"
    "  vec2 off = n * corner.y * width * 0.5 * 2.0 / screen;\n"
    "  gl_Position = vec4(c.xy + off * c.w, c.z, c.w);\n"
    "  vSide = corner.y;\n"
    "}\n";

const char* kWireFrag =
    "#version 450 core\n"
    "in float vSide;\n"
    "uniform vec3 col;\n"
    "uniform float intensity;\n"
    "out vec4 fragColor;\n"
    "void main(){\n"
    "  float a = 1.0 - smoothstep(0.35, 1.0, abs(vSide));\n"
    "  vec3 c = mix(col, vec3(1.0), 0.25 * (1.0 - abs(vSide)));\n"    // a slightly whiter core, like a lit tube
    "  fragColor = vec4(c * intensity, a);\n"
    "}\n";

struct F3 { float x, y, z; };

F3 Cross(const F3& a, const F3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
F3 Sub(const F3& a, const F3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
float Dot(const F3& a, const F3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct EdgeInfo {
    int count = 0;
    F3  n0 = { 0, 0, 0 }, n1 = { 0, 0, 0 };
};

// Reads the OBJ again (the Mesh class does not keep its points after uploading) and finds the "feature edges":
// the outline of every flat surface, so the Tron lines follow the shape and not every triangle.
// lineVerts gets 6 vertices (2 triangles) of 8 floats for each edge: start (3), end (3), corner (2).
bool ExtractFeatureEdges(const char* file, std::vector<float>& lineVerts, float mn[3], float mx[3]) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;
    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, file)) {
        std::cout << "SceneIntro: could not read " << file << ": " << warn << err << "\n";
        return false;
    }
    if (attrib.vertices.empty()) return false;

    mn[0] = mn[1] = mn[2] = 1e30f;
    mx[0] = mx[1] = mx[2] = -1e30f;
    const size_t vc = attrib.vertices.size() / 3;
    for (size_t i = 0; i < vc; i++)
        for (int a = 0; a < 3; a++) {
            const float v = attrib.vertices[3 * i + a];
            mn[a] = std::min(mn[a], v);
            mx[a] = std::max(mx[a], v);
        }

    // points that sit at the same place count as one point (the OBJ can repeat them)
    std::map<std::array<long long, 3>, int> weld;
    std::vector<int> weldOf(vc);
    std::vector<F3> pos;
    for (size_t i = 0; i < vc; i++) {
        const F3 p = { attrib.vertices[3 * i], attrib.vertices[3 * i + 1], attrib.vertices[3 * i + 2] };
        const std::array<long long, 3> key = { (long long)std::llround(p.x * 10000.0), (long long)std::llround(p.y * 10000.0), (long long)std::llround(p.z * 10000.0) };
        auto it = weld.find(key);
        if (it == weld.end()) {
            it = weld.insert({ key, (int)pos.size() }).first;
            pos.push_back(p);
        }
        weldOf[i] = it->second;
    }

    std::map<std::pair<int, int>, EdgeInfo> edges;
    for (const auto& shape : shapes) {
        const auto& idx = shape.mesh.indices;
        for (size_t f = 0; f + 2 < idx.size(); f += 3) {
            const int a = weldOf[idx[f].vertex_index];
            const int b = weldOf[idx[f + 1].vertex_index];
            const int c = weldOf[idx[f + 2].vertex_index];
            if (a == b || b == c || a == c) continue;
            F3 n = Cross(Sub(pos[b], pos[a]), Sub(pos[c], pos[a]));
            const float len = std::sqrt(Dot(n, n));
            if (len < 1e-12f) continue;
            n = { n.x / len, n.y / len, n.z / len };
            const int e[3][2] = { { a, b }, { b, c }, { c, a } };
            for (int k = 0; k < 3; k++) {
                const std::pair<int, int> key = { std::min(e[k][0], e[k][1]), std::max(e[k][0], e[k][1]) };
                EdgeInfo& info = edges[key];
                if (info.count == 0) info.n0 = n;
                else if (info.count == 1) info.n1 = n;
                info.count++;
            }
        }
    }

    const float cosLimit = std::cos(kFeatureAngleDeg * kPi / 180.0f);
    lineVerts.clear();
    for (const auto& kv : edges) {
        const EdgeInfo& info = kv.second;
        const bool border = (info.count == 1);                       // an open edge, like the rim of a dish
        const bool sharp  = (info.count >= 2) && (Dot(info.n0, info.n1) < cosLimit);
        if (!border && !sharp) continue;
        const F3& A = pos[kv.first.first];
        const F3& B = pos[kv.first.second];
        const float c[6][2] = { { 0, -1 }, { 0, 1 }, { 1, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 } };
        for (int k = 0; k < 6; k++) {
            lineVerts.push_back(A.x); lineVerts.push_back(A.y); lineVerts.push_back(A.z);
            lineVerts.push_back(B.x); lineVerts.push_back(B.y); lineVerts.push_back(B.z);
            lineVerts.push_back(c[k][0]); lineVerts.push_back(c[k][1]);
        }
    }
    return !lineVerts.empty();
}

// Letters with a little extra space between them. Returns the width.
float TrackedWidth(ImFont* font, float size, const char* text, float tracking) {
    float w = 0.0f;
    for (const char* p = text; *p; p++) {
        char s[2] = { *p, 0 };
        w += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
    }
    return w - tracking;
}

void DrawTracked(ImDrawList* dl, ImFont* font, float size, float centerX, float y, const char* text, ImU32 col, float tracking) {
    float x = centerX - TrackedWidth(font, size, text, tracking) * 0.5f;
    for (const char* p = text; *p; p++) {
        char s[2] = { *p, 0 };
        dl->AddText(font, size, ImVec2(x, y), col, s);
        x += font->CalcTextSizeA(size, 10000.0f, 0.0f, s).x + tracking;
    }
}

}  // namespace

SceneIntro::SceneIntro() {}

SceneIntro::~SceneIntro() {}

bool SceneIntro::BuildPart(Part& part, const char* file) {
    std::vector<float> verts;
    if (!ExtractFeatureEdges(file, verts, part.rawMin, part.rawMax)) return false;

    part.mesh = new Mesh(file);
    part.mesh->OnCreate();

    glGenVertexArrays(1, &part.vao);
    glGenBuffers(1, &part.vbo);
    glBindVertexArray(part.vao);
    glBindBuffer(GL_ARRAY_BUFFER, part.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glBindVertexArray(0);
    part.vertCount = (GLsizei)(verts.size() / 8);
    return true;
}

void SceneIntro::DestroyPart(Part& part) {
    if (part.mesh) { part.mesh->OnDestroy(); delete part.mesh; part.mesh = nullptr; }
    if (part.vbo)  { glDeleteBuffers(1, &part.vbo);       part.vbo = 0; }
    if (part.vao)  { glDeleteVertexArrays(1, &part.vao);  part.vao = 0; }
    part.vertCount = 0;
}

bool SceneIntro::BuildFx() {
    solidShader = new Shader("shaders/alphaWingVert.glsl", "shaders/alphaWingFrag.glsl");
    const bool shaderOk = solidShader->OnCreate();

    wireProg = IntroGl::BuildProgram(kWireVert, kWireFrag, "wire");
    skyProg  = IntroGl::BuildProgram(kFullscreenVert, kSkyFrag, "sky");
    starProg = IntroGl::BuildProgram(kStarVert, kStarFrag, "stars");
    glGenVertexArrays(1, &emptyVao);

    // a fixed field of stars, in screen positions (0..1). x, y, size in pixels (at 1080p), brightness, twinkle phase.
    unsigned int seed = 20240917u;
    auto rnd = [&seed]() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; };
    std::vector<float> stars;
    starCount = 900;
    for (int i = 0; i < starCount; i++) {
        const float b = 0.25f + 0.75f * rnd() * rnd();       // most stars are dim, a few are bright
        stars.push_back(rnd());
        stars.push_back(rnd());
        stars.push_back(1.0f + 1.8f * b);
        stars.push_back(b);
        stars.push_back(rnd() * 6.28f);
    }
    glGenVertexArrays(1, &starVao);
    glGenBuffers(1, &starVbo);
    glBindVertexArray(starVao);
    glBindBuffer(GL_ARRAY_BUFFER, starVbo);
    glBufferData(GL_ARRAY_BUFFER, stars.size() * sizeof(float), stars.data(), GL_STATIC_DRAW);
    for (int a = 0; a < 4; a++) glEnableVertexAttribArray(a);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(4 * sizeof(float)));
    glBindVertexArray(0);

    const bool postOk = post.OnCreate();
    return shaderOk && postOk && wireProg && skyProg && starProg;
}

bool SceneIntro::OnCreate() {
    std::cout << "Loading SceneIntro\n";

    // computer, dish, solar panels (the same order as IntroTimeline)
    const char* files[3] = {
        MeshPath::kBeaconComputer,
        MeshPath::kBeaconDish,
        MeshPath::kBeaconSolar
    };
    meshesReady = true;
    for (int k = 0; k < 3; k++) meshesReady = BuildPart(parts[k], files[k]) && meshesReady;

    if (meshesReady) {
        // the whole satellite gets a fixed size, and each part gets its middle in that size
        float mn[3] = { 1e30f, 1e30f, 1e30f }, mx[3] = { -1e30f, -1e30f, -1e30f };
        for (int k = 0; k < 3; k++)
            for (int a = 0; a < 3; a++) {
                mn[a] = std::min(mn[a], parts[k].rawMin[a]);
                mx[a] = std::max(mx[a], parts[k].rawMax[a]);
            }
        float biggest = 0.0f;
        for (int a = 0; a < 3; a++) {
            normMid[a] = 0.5f * (mn[a] + mx[a]);
            biggest = std::max(biggest, mx[a] - mn[a]);
        }
        normScale = (biggest > 1e-6f) ? kSatelliteSize / biggest : 1.0f;
        for (int k = 0; k < 3; k++) {
            parts[k].center.x = (0.5f * (parts[k].rawMin[0] + parts[k].rawMax[0]) - normMid[0]) * normScale;
            parts[k].center.y = (0.5f * (parts[k].rawMin[1] + parts[k].rawMax[1]) - normMid[1]) * normScale;
            parts[k].center.z = (0.5f * (parts[k].rawMin[2] + parts[k].rawMax[2]) - normMid[2]) * normScale;
        }
    }

    fxReady = BuildFx();
    if (!meshesReady || !fxReady)
        std::cout << "SceneIntro: something did not load (meshes " << meshesReady << ", effects " << fxReady << "), the intro will be skipped\n";

    t = 0.0f;
    leaving = false;
    SpaceJourney::Shared().Ensure();   // the space journey begins with the intro and goes on to the logos, the title and the level
    return true;      // never block the game because of the intro, Update() skips it when something is missing
}

void SceneIntro::OnDestroy() {
    for (int k = 0; k < 3; k++) DestroyPart(parts[k]);
    post.OnDestroy();
    if (solidShader) { solidShader->OnDestroy(); delete solidShader; solidShader = nullptr; }
    if (wireProg)  { glDeleteProgram(wireProg);  wireProg = 0; }
    if (skyProg)   { glDeleteProgram(skyProg);   skyProg = 0; }
    if (starProg)  { glDeleteProgram(starProg);  starProg = 0; }
    if (starVbo)   { glDeleteBuffers(1, &starVbo);       starVbo = 0; }
    if (starVao)   { glDeleteVertexArrays(1, &starVao);  starVao = 0; }
    if (emptyVao)  { glDeleteVertexArrays(1, &emptyVao); emptyVao = 0; }
    meshesReady = false;
    fxReady = false;
}

// The timeline was made with the parts clicking together at 3.85 s. lockAt moves that moment (to hit a music beat, say):
// the arrival is stretched or squeezed to fit, and everything after the click keeps its normal speed.
float SceneIntro::TimelineTime() const {
    const float lock0 = 3.85f;
    const float at = std::max(0.5f, lockAt);
    return (t < at) ? t * (lock0 / at) : lock0 + (t - at);
}

float SceneIntro::TotalSeconds() const {
    return std::max(0.5f, lockAt) + (IntroTimeline::kTotal - 3.85f);
}

void SceneIntro::GoToNextScene() {
    if (leaving) return;
    leaving = true;
    SceneSwitcher::Request(GameScene::LOGOS);     // then the FMOD logo, the software logos and the notice, then the title
}

void SceneIntro::Update(const float deltaTime) {
    if (!meshesReady || !fxReady) {
        GoToNextScene();
        return;
    }

    const float dt = std::min(deltaTime, 0.1f);
    {   // the space behind the satellite drifts slowly (the journey has only just begun)
        SpaceJourney& sky = SpaceJourney::Shared();
        if (sky.Ready()) { sky.SetWarp(0.0f); sky.SetBodiesVisible(false); sky.SetFadeTarget(1.0f); sky.Update(dt, 0.6f); }   // only stars and nebula: the satellite is the show
    }
    if (!paused && !leaving) t += dt * tune.speed;
    t = std::max(0.0f, t);
    if (t >= TotalSeconds()) {
        t = TotalSeconds();
        GoToNextScene();
    }

    IntroMath::V3 cen[3] = { parts[0].center, parts[1].center, parts[2].center };
    IntroTimeline::Compute(TimelineTime(), tune, cen, st);
}

void SceneIntro::RenderBackground() {
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void SceneIntro::DrawSky() const {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(skyProg);
    glBindVertexArray(emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void SceneIntro::DrawStars(int w, int h) const {
    (void)w;
    glUseProgram(starProg);
    const float aspect = (float)w / (float)h;
    glUniform2f(glGetUniformLocation(starProg, "drift"), st.camDx / aspect, -st.camDy);
    glUniform1f(glGetUniformLocation(starProg, "zoom"), st.zoom);
    glUniform1f(glGetUniformLocation(starProg, "time"), t);
    glUniform1f(glGetUniformLocation(starProg, "pxScale"), (float)h / 1080.0f);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindVertexArray(starVao);
    glDrawArrays(GL_POINTS, 0, starCount);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glDisable(GL_PROGRAM_POINT_SIZE);
}

void SceneIntro::Render() const {
    if (!meshesReady || !fxReady) return;

    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    post.Begin(vp[0], vp[1], vp[2], vp[3], renderScale);
    const int fw = post.Width();
    const int fh = post.Height();

    // the sky: the shared space journey (the same one the title and the level show), or the old intro sky without it
    const SpaceJourney& sky = SpaceJourney::Shared();
    if (sky.Ready()) sky.Render(0.0f, (float)fw / (float)std::max(1, fh), 0.34f);
    else { DrawSky(); DrawStars(fw, fh); }

    // camera: the same kind of lens as the title scene, with the satellite placed at satelliteY from the top
    const float aspect = (float)fw / (float)fh;
    const float focal = 1.0f / std::tan(15.0f * kPi / 180.0f);
    const float camD = kBaseCamD / st.zoom;
    const float shiftX = st.camDx / aspect;
    const float shiftY = (1.0f - 2.0f * satelliteY) - st.camDy;
    const float zn = 0.1f, zf = 100.0f;
    const Matrix4 projection(focal / aspect, 0.0f, 0.0f, 0.0f,
                             0.0f, focal, 0.0f, 0.0f,
                             -shiftX, -shiftY, (zn + zf) / (zn - zf), -1.0f,
                             0.0f, 0.0f, (2.0f * zn * zf) / (zn - zf), 0.0f);
    const Matrix4 view = MMath::lookAt(Vec3(0.0f, 0.0f, camD), Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
    const Matrix4 norm = MMath::scale(normScale, normScale, normScale) * MMath::translate(-normMid[0], -normMid[1], -normMid[2]);

    Matrix4 model[3];
    for (int k = 0; k < 3; k++) {
        const IntroMath::M3& A = st.A[k];
        const IntroMath::V3& T = st.T[k];
        const Matrix4 place(A.m[0], A.m[3], A.m[6], 0.0f,
                            A.m[1], A.m[4], A.m[7], 0.0f,
                            A.m[2], A.m[5], A.m[8], 0.0f,
                            T.x, T.y, T.z, 1.0f);
        model[k] = place * norm;
    }

    // ---- solid parts (fade in after the click) ----
    if (st.solA > 0.001f) {
        const float colors[3][3] = { { 0.20f, 0.22f, 0.28f }, { 0.75f, 0.78f, 0.86f }, { 0.82f, 0.68f, 0.08f } };   // the same as ShardBeacon::Render
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(solidShader->GetProgram());
        glUniform3f(solidShader->GetUniformID("lightPos"), 12.6f, 20.4f, 18.0f);
        glUniform3f(solidShader->GetUniformID("viewPos"), 0.0f, 0.0f, camD);
        glUniformMatrix4fv(solidShader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projection);
        glUniformMatrix4fv(solidShader->GetUniformID("viewMatrix"), 1, GL_FALSE, view);
        glUniform1f(solidShader->GetUniformID("emissive"), 0.0f);
        for (int k = 0; k < 3; k++) {
            glUniformMatrix4fv(solidShader->GetUniformID("modelMatrix"), 1, GL_FALSE, model[k]);
            glUniform4f(solidShader->GetUniformID("color"), colors[k][0], colors[k][1], colors[k][2], st.solA);
            parts[k].mesh->Render();
        }

        // the gold glow on the dish
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glUniformMatrix4fv(solidShader->GetUniformID("modelMatrix"), 1, GL_FALSE, model[1]);
        glUniform1f(solidShader->GetUniformID("emissive"), 1.0f);
        glUniform4f(solidShader->GetUniformID("color"), 1.0f, 0.88f, 0.25f, st.dishGlow * st.solA);
        parts[1].mesh->Render();
        glUniform1f(solidShader->GetUniformID("emissive"), 0.0f);
        glDepthMask(GL_TRUE);
    }

    // ---- the Tron lines (added on top, no depth test, so you see through the satellite) ----
    if (st.wireA > 0.001f) {
        const float wireColors[3][3] = { { 0.30f, 0.78f, 1.00f }, { 0.50f, 0.95f, 1.00f }, { 0.35f, 0.85f, 1.00f } };
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glUseProgram(wireProg);
        glUniform2f(glGetUniformLocation(wireProg, "screen"), (float)fw, (float)fh);
        glUniform1f(glGetUniformLocation(wireProg, "width"), 1.7f * tune.wireWidth * (float)fh / 1080.0f);
        const float intensity = 1.25f * tune.lineBright * st.wireA * (1.0f + 0.5f * st.lock);
        glUniform1f(glGetUniformLocation(wireProg, "intensity"), intensity);
        for (int k = 0; k < 3; k++) {
            const Matrix4 mvp = projection * view * model[k];
            glUniformMatrix4fv(glGetUniformLocation(wireProg, "mvp"), 1, GL_FALSE, mvp);
            glUniform3f(glGetUniformLocation(wireProg, "col"), wireColors[k][0], wireColors[k][1], wireColors[k][2]);
            glBindVertexArray(parts[k].vao);
            glDrawArrays(GL_TRIANGLES, 0, parts[k].vertCount);
        }
        glBindVertexArray(0);
    }
    glDisable(GL_BLEND);
    glUseProgram(0);

    // blur, glow, grain and fade, then onto the real screen
    IntroPost::Params p;
    p.focusSigma = st.blur;
    p.glow       = 0.9f * tune.glow;       // (tune.glow starts at 0.6 now, it was too bright)
    p.grain      = tune.grain;
    p.vignette   = tune.vignette;
    p.fringe     = tune.lensFringe;
    p.fade       = st.fade;
    p.time       = t;
    post.End(p);
}

void SceneIntro::HandleEvents(const SDL_Event& e) {
    if (e.type == SDL_EVENT_KEY_DOWN) {
        if (e.key.scancode == SDL_SCANCODE_F10) { showTuner = !showTuner; return; }
        if (!e.key.repeat && !showTuner && t >= IntroTimeline::kSkipAfter) GoToNextScene();
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (!showTuner && t >= IntroTimeline::kSkipAfter) GoToNextScene();
    }
}

void SceneIntro::DrawGui() {
    if (!meshesReady || !fxReady) return;

    // ---- the team name (drawn by ImGui on top, so it stays sharp while the picture is soft) ----
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float S = ds.y / 1080.0f;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float visible = 1.0f - st.fade;

    if (st.lineA > 0.001f) {
        const float cx = ds.x * 0.5f;
        const float y = ds.y * lineY;
        const float half = 230.0f * S * st.lineA;       // the line draws out from the middle
        const float a = visible;
        dl->AddLine(ImVec2(cx - half, y), ImVec2(cx + half, y), IM_COL32(90, 210, 255, (int)(70 * a)), 5.0f * S);   // soft glow under the line
        dl->AddLine(ImVec2(cx - half, y), ImVec2(cx + half, y), IM_COL32(170, 235, 255, (int)(255 * a)), 1.5f * S);
    }
    ImFont* big = Fonts::title ? Fonts::title : ImGui::GetFont();     // drawn at a big size, ImGui makes it sharp at any size
    ImFont* small = Fonts::medium ? Fonts::medium : ImGui::GetFont();
    if (st.nameA > 0.001f) {
        const float size = 150.0f * S;
        DrawTracked(dl, big, size, ds.x * 0.5f, ds.y * nameY - size * 0.5f, "MJO", IM_COL32(235, 245, 255, (int)(255 * st.nameA * visible)), 0.12f * size);
    }
    if (st.subA > 0.001f) {
        const float size = 26.0f * S;
        DrawTracked(dl, small, size, ds.x * 0.5f, ds.y * subY - size * 0.5f, "MUNTASIR KHAN  -  JACKIE  -  OLIVER", IM_COL32(150, 190, 230, (int)(255 * st.subA * visible)), 0.18f * size);
    }

    if (!showTuner) return;

    // ---- F10 tuner ----
    ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(400, 0), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Intro tuner (F10)", &showTuner)) {
        ImGui::Text("time %.2f / %.2f s", t, TotalSeconds());
        ImGui::Checkbox("Pause", &paused);
        ImGui::SameLine();
        if (ImGui::Button("Restart")) { t = 0.0f; leaving = false; }
        float scrub = t;
        if (ImGui::SliderFloat("Scrub", &scrub, 0.0f, TotalSeconds() - 0.01f)) { t = scrub; paused = true; }

        ImGui::SeparatorText("Timing");
        ImGui::SliderFloat("Speed", &tune.speed, 0.25f, 2.0f);
        ImGui::SliderFloat("Lock time (s)", &lockAt, 1.5f, 8.0f);
        ImGui::TextDisabled("When the parts click together. Match it with a music hit.");

        ImGui::SeparatorText("Arrival");
        ImGui::SliderFloat("Spin before joining", &tune.spin, 0.0f, 2.5f);
        ImGui::SliderFloat("Turn speed (deg/s)", &tune.yawSpeed, 0.0f, 80.0f);
        ImGui::SliderFloat("Satellite size", &tune.size, 0.6f, 1.6f);

        ImGui::SeparatorText("Lens");
        ImGui::SliderFloat("Autofocus", &tune.autofocus, 0.0f, 2.0f);
        ImGui::SliderFloat("Camera drift", &tune.drift, 0.0f, 2.5f);
        ImGui::SliderFloat("Line brightness", &tune.lineBright, 0.1f, 2.0f);
        ImGui::SliderFloat("Glow", &tune.glow, 0.0f, 2.5f);
        ImGui::SliderFloat("Line width", &tune.wireWidth, 0.4f, 3.0f);
        ImGui::SliderFloat("Grain", &tune.grain, 0.0f, 0.2f);
        ImGui::SliderFloat("Vignette", &tune.vignette, 0.0f, 1.0f);
        ImGui::SliderFloat("Color fringe", &tune.lensFringe, 0.0f, 0.012f, "%.4f");
        ImGui::SliderFloat("Draw size (1 = normal, 2 = smoothest)", &renderScale, 1.0f, 2.0f);

        ImGui::SeparatorText("Layout");
        ImGui::SliderFloat("Satellite height", &satelliteY, 0.25f, 0.6f);
        ImGui::SliderFloat("Line height", &lineY, 0.55f, 0.85f);
        ImGui::SliderFloat("Name height", &nameY, 0.65f, 0.92f);
        ImGui::SliderFloat("Three names height", &subY, 0.8f, 0.97f);

        if (ImGui::Button("Copy numbers")) {
            char buf[768];
            std::snprintf(buf, sizeof(buf),
                "lockAt=%.2f speed=%.2f autofocus=%.2f spin=%.2f yawSpeed=%.1f size=%.2f drift=%.2f lineBright=%.2f glow=%.2f wireWidth=%.2f grain=%.3f vignette=%.2f lensFringe=%.4f renderScale=%.2f satelliteY=%.2f lineY=%.2f nameY=%.2f subY=%.2f",
                lockAt, tune.speed, tune.autofocus, tune.spin, tune.yawSpeed, tune.size, tune.drift, tune.lineBright, tune.glow, tune.wireWidth, tune.grain, tune.vignette, tune.lensFringe, renderScale, satelliteY, lineY, nameY, subY);
            ImGui::SetClipboardText(buf);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("then paste it to me");
    }
    ImGui::End();
}
