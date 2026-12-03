#pragma once
// TitleBackdrop.h
// The moving picture behind the title menu: your ship flying INTO a field of stars, in 3D.
//
// Only the background. The title menu itself (SceneTitle) is not changed.
//
//   - The ship is the real ship (body, cockpit, magnet attachment, thrust), colored like Player::Render.
//   - The stars are real 3D points around the ship. They fly past it along the way the ship faces:
//     some pass in front of it, some behind it, some close to the camera. The ship hides the stars that
//     are behind it (normal depth test), so the ship is INSIDE the stars, not under a flat layer.
//   - The speed never changes (no stopping and going). It is a steady hyperspeed.
//   - The stars use the same numbers as your Environment: base speed 20..99, size 0.5 or 1.5,
//     brightness 150 + speed, colors bleaching to blue-white, streaks.
//
// Press F10 on the title to open the tuning window: sliders for the angle, size, position and lens.
// When you like the picture, press "Copy numbers" and send them to me (or type them into the Look block below).

#include "Mesh.h"
#include "Shader.h"
#include "imgui.h"
#include <Vector.h>
#include <Matrix.h>
#include <MMath.h>
#include <glew.h>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <algorithm>

using namespace MATH;

class TitleBackdrop {
public:
    // ---------------- Look (start values, the F10 window changes them live) ----------------
    static constexpr float kTurnDeg     = -50.0f;   // nose toward the camera (negative = toward you)
    static constexpr float kTiltDeg     = -14.0f;   // nose up
    static constexpr float kRollDeg     =  14.0f;
    static constexpr float kSizePercent =  85.0f;   // 100 = the ship is 60 percent of the screen width when seen from the side
    static constexpr float kShipX       =   0.68f;  // ship center, from the left of the screen (0..1)
    static constexpr float kShipY       =   0.54f;  // ship center, from the top of the screen (0..1)
    static constexpr float kLensDeg     =  30.0f;   // vertical field of view. Small = zoomed in (telephoto), big = wide

    // ---------------- Stars ----------------
    static constexpr int   kStarCount     = 4200;   // stars in the whole 3D field (about a fifth of them are on screen)
    static constexpr float kSpeedScale    = 0.45f;  // world units per second for each point of the Environment speed (20..99)
    static constexpr float kStreakSeconds = 0.10f;  // streak length = speed * this. Bigger = longer lines
    static constexpr float kFieldHalfLength = 40.0f; // the field is this long on each side of the ship, along the flying direction
    static constexpr float kFieldHalfWidth  = 10.0f; // and this wide on each side
    static constexpr float kClearRadius   = 2.4f;   // empty tube around the ship's flight line, so no star goes through the ship

    // Idle motion of the ship
    static constexpr float kBobWorld  = 0.04f;      // up and down, in world units
    static constexpr float kSwayYaw   = 0.03f;      // radians
    static constexpr float kSwayPitch = 0.02f;
    static constexpr float kSwayRoll  = 0.04f;

    bool OnCreate(float width, float height) {
        body       = new Mesh("meshes/Temp_AlphaWingEX.obj");
        cockpit    = new Mesh("meshes/Temp_AlphaWingEX_Cockpit.obj");
        attachment = new Mesh("meshes/Temp_AlphaWingEX_Attachment01.obj");
        thrust     = new Mesh("meshes/Temp_AlphaWing_Thrust.obj");
        shader     = new Shader("shaders/alphaWingVert.glsl", "shaders/alphaWingFrag.glsl");

        const bool meshesOk = body->OnCreate() && cockpit->OnCreate() && attachment->OnCreate() && thrust->OnCreate();
        const bool shaderOk = shader->OnCreate();
        shipReady = meshesOk && shaderOk;
        if (!shipReady) std::cout << "TitleBackdrop: ship not loaded (meshes " << meshesOk << ", shader " << shaderOk << ")\n";

        starsReady = BuildStarShader();

        InitStars();
        SetupCamera(width, height);
        return shipReady && starsReady;
    }

    void OnDestroy() {
        if (body)       { body->OnDestroy();       delete body;       body = nullptr; }
        if (cockpit)    { cockpit->OnDestroy();    delete cockpit;    cockpit = nullptr; }
        if (attachment) { attachment->OnDestroy(); delete attachment; attachment = nullptr; }
        if (thrust)     { thrust->OnDestroy();     delete thrust;     thrust = nullptr; }
        if (shader)     { shader->OnDestroy();     delete shader;     shader = nullptr; }
        if (starVbo)  { glDeleteBuffers(1, &starVbo);       starVbo = 0; }
        if (starVao)  { glDeleteVertexArrays(1, &starVao);  starVao = 0; }
        if (starProg) { glDeleteProgram(starProg);          starProg = 0; }
        shipReady = false;
        starsReady = false;
    }

    void OnResize(float width, float height) {
        SetupCamera(width, height);
    }

    void Update(float deltaTime) {
        const float dt = std::min(deltaTime, 0.05f);
        time += dt;

        yawDeg   = turnDeg + std::sin(time * 0.7f)        * kSwayYaw   * 57.29578f;
        pitchDeg = tiltDeg + std::sin(time * 0.9f + 1.0f) * kSwayPitch * 57.29578f;
        rollDeg  = rollBase + std::sin(time * 1.1f)       * kSwayRoll  * 57.29578f;
        bobY     = std::sin(time * 1.3f) * kBobWorld;

        // The stars fly the opposite way of where the ship faces. Constant speed, always.
        for (Star& s : stars) {
            s.a -= s.speed * speedScale * dt;
            if (s.a < -kFieldHalfLength) {
                s.a = kFieldHalfLength;
                RandomAcross(s.b1, s.b2);
            }
        }
    }

    // Call from Scene::Render(). The ship first, then the stars with a depth test (the ship hides the stars behind it).
    void Render() const {
        GLint vp[4];
        glGetIntegerv(GL_VIEWPORT, vp);

        glEnable(GL_DEPTH_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        if (shipReady) RenderShip();
        if (starsReady) RenderStars((float)vp[2], (float)vp[3]);
    }

    // Five ready made angles to choose from (buttons in the F10 window). Number 5 (Dive) is the start look.
    struct Preset { const char* name; float turn, tilt, roll, size, x, y, lens; };
    static constexpr Preset kPresets[5] = {
        { "1 Hero",    -55.0f,   8.0f, -12.0f, 85.0f, 0.68f, 0.56f, 30.0f },   // three-quarter view, nose toward you and to the right
        { "2 Head-on", -76.0f,   5.0f,  -6.0f, 95.0f, 0.68f, 0.54f, 24.0f },   // almost straight at the camera, strong depth
        { "3 Side",    -22.0f,   4.0f,  -4.0f, 75.0f, 0.67f, 0.56f, 40.0f },   // nearly a side view, long ship across the screen
        { "4 Low",     -45.0f,  22.0f, -18.0f, 85.0f, 0.68f, 0.56f, 26.0f },   // nose lifted, like looking up at it
        { "5 Dive",    -50.0f, -14.0f,  14.0f, 85.0f, 0.68f, 0.54f, 30.0f },   // nose down, diving in
    };

    // Tuning window. Call from Scene::DrawGui(). F10 opens and closes it.
    void DrawTuner() {
        if (ImGui::IsKeyPressed(ImGuiKey_F10, false)) showTuner = !showTuner;
        if (!showTuner) return;

        ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Title backdrop  (F10 to close)", &showTuner, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextUnformatted("Angle options:");
        for (int i = 0; i < 5; i++) {
            if (ImGui::Button(kPresets[i].name)) {
                turnDeg = kPresets[i].turn; tiltDeg = kPresets[i].tilt; rollBase = kPresets[i].roll;
                sizePercent = kPresets[i].size; shipX = kPresets[i].x; shipY = kPresets[i].y; lensDeg = kPresets[i].lens;
                SetupCamera(lastW, lastH);
            }
            if (i < 4) ImGui::SameLine();
        }
        ImGui::Separator();
        bool camChanged = false;
        camChanged |= ImGui::SliderFloat("Turn (nose toward you)", &turnDeg, -90.0f, 0.0f, "%.0f");
        camChanged |= ImGui::SliderFloat("Tilt (nose up)", &tiltDeg, -30.0f, 40.0f, "%.0f");
        camChanged |= ImGui::SliderFloat("Roll", &rollBase, -45.0f, 45.0f, "%.0f");
        camChanged |= ImGui::SliderFloat("Ship size %", &sizePercent, 50.0f, 200.0f, "%.0f");
        camChanged |= ImGui::SliderFloat("Ship x (from left)", &shipX, 0.3f, 0.9f, "%.2f");
        camChanged |= ImGui::SliderFloat("Ship y (from top)", &shipY, 0.2f, 0.8f, "%.2f");
        camChanged |= ImGui::SliderFloat("Lens (small = zoomed)", &lensDeg, 12.0f, 60.0f, "%.0f");
        ImGui::SliderFloat("Star speed", &speedScale, 0.1f, 1.5f, "%.2f");
        ImGui::SliderFloat("Streak length", &streakSeconds, 0.02f, 0.30f, "%.2f");
        if (camChanged) SetupCamera(lastW, lastH);

        if (ImGui::Button("Copy numbers")) {
            char buf[256];
            snprintf(buf, sizeof(buf), "Turn %.0f, Tilt %.0f, Roll %.0f, Size %.0f, X %.2f, Y %.2f, Lens %.0f, Star speed %.2f, Streak %.2f",
                     turnDeg, tiltDeg, rollBase, sizePercent, shipX, shipY, lensDeg, speedScale, streakSeconds);
            ImGui::SetClipboardText(buf);
        }
        ImGui::End();
    }

private:
    struct Star { float a, b1, b2, speed, size; };

    Mesh*   body       = nullptr;
    Mesh*   cockpit    = nullptr;
    Mesh*   attachment = nullptr;
    Mesh*   thrust     = nullptr;
    Shader* shader     = nullptr;
    bool    shipReady  = false;
    bool    starsReady = false;

    // live values (start from the constants, the F10 window changes them)
    float turnDeg = kTurnDeg, tiltDeg = kTiltDeg, rollBase = kRollDeg;
    float sizePercent = kSizePercent, shipX = kShipX, shipY = kShipY, lensDeg = kLensDeg;
    float speedScale = kSpeedScale, streakSeconds = kStreakSeconds;
    bool  showTuner = false;

    Matrix4 projectionMatrix;
    Matrix4 viewMatrix;
    float lastW = 1920.0f, lastH = 1080.0f;
    float aspect = 1.7778f, focal = 2.4f, camD = 5.0f, shipScale = 1.0f, shiftX = 0.0f, shiftY = 0.0f;

    float time = 0.0f;
    float yawDeg = kTurnDeg, pitchDeg = kTiltDeg, rollDeg = kRollDeg;
    float bobY = 0.0f;

    std::vector<Star> stars;

    // flat star shader (pixels + depth)
    GLuint starProg = 0, starVao = 0, starVbo = 0;
    mutable std::vector<float> verts;   // x, y, depth, r, g, b, a

    static float Rand01() { return (float)(rand() % 10000) / 10000.0f; }

    // A place across the flying direction, outside of the empty tube around the ship
    static void RandomAcross(float& b1, float& b2) {
        for (int tries = 0; tries < 20; tries++) {
            b1 = (Rand01() * 2.0f - 1.0f) * kFieldHalfWidth;
            b2 = (Rand01() * 2.0f - 1.0f) * kFieldHalfWidth;
            if (b1 * b1 + b2 * b2 >= kClearRadius * kClearRadius) return;
        }
        b1 = kClearRadius + 0.5f;
        b2 = 0.0f;
    }

    void InitStars() {
        stars.clear();
        for (int i = 0; i < kStarCount; i++) {
            Star s;
            s.a = (Rand01() * 2.0f - 1.0f) * kFieldHalfLength;
            RandomAcross(s.b1, s.b2);
            s.speed = 20.0f + (float)(rand() % 80);       // same as Environment
            s.size  = 0.5f + (float)(rand() % 2);         // same as Environment
            stars.push_back(s);
        }
    }

    // The camera sits on the z axis looking at the ship. The ship is placed on the screen by moving the center
    // of the picture (not by moving the ship), so the angle you see does not change when you move it.
    void SetupCamera(float width, float height) {
        lastW = width;
        lastH = height;
        aspect = width / height;
        const float tanHalf = std::tan(lensDeg * 0.5f * 3.14159265f / 180.0f);
        focal = 1.0f / tanHalf;
        camD  = 6.0f * std::tan(20.0f * 3.14159265f / 180.0f) / tanHalf;   // the ship keeps its size when the lens changes

        // sizePercent = 100 gives a ship length of 60 percent of the screen width (side view, the ship is about 4.5 units long)
        const float pixelsPerUnit = (height * 0.5f) * focal / camD;
        shipScale = (sizePercent / 100.0f) * 0.6f * width / (4.5f * pixelsPerUnit);

        shiftX = 2.0f * shipX - 1.0f;
        shiftY = 1.0f - 2.0f * shipY;
        const float zn = 0.1f, zf = 100.0f;
        projectionMatrix = Matrix4(focal / aspect, 0.0f, 0.0f, 0.0f,
                                   0.0f, focal, 0.0f, 0.0f,
                                   -shiftX, -shiftY, (zn + zf) / (zn - zf), -1.0f,
                                   0.0f, 0.0f, (2.0f * zn * zf) / (zn - zf), 0.0f);
        viewMatrix = MMath::lookAt(Vec3(0.0f, 0.0f, camD), Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
    }

    void RenderShip() const {
        glUseProgram(shader->GetProgram());
        glUniform3f(shader->GetUniformID("lightPos"), 12.6f, 20.4f, 18.0f);
        glUniform3f(shader->GetUniformID("viewPos"), 0.0f, 0.0f, camD);

        const Matrix4 model = MMath::translate(0.0f, bobY, 0.0f) *
                              MMath::rotate(pitchDeg, Vec3(0.0f, 0.0f, 1.0f)) *
                              MMath::rotate(yawDeg,   Vec3(0.0f, 1.0f, 0.0f)) *
                              MMath::rotate(rollDeg,  Vec3(1.0f, 0.0f, 0.0f)) *
                              MMath::scale(shipScale, shipScale, shipScale);

        glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
        glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);
        glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, model);

        // The same colors as Player::Render
        glUniform4f(shader->GetUniformID("color"), 0.72f, 0.76f, 0.82f, 1.0f);
        body->Render();
        glUniform4f(shader->GetUniformID("color"), 0.10f, 0.45f, 1.0f, 1.0f);
        cockpit->Render();
        glUniform4f(shader->GetUniformID("color"), 0.72f, 0.05f, 0.08f, 1.0f);
        attachment->Render();

        // Thrust glow, added on top (same pulse as Player::Render)
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        const float pulse = 0.75f + 0.15f * std::sin(time * 11.0f) + 0.10f * std::sin(time * 7.3f);
        glUniform1f(shader->GetUniformID("emissive"), 1.0f);
        glUniform4f(shader->GetUniformID("color"), 1.0f, 0.45f * pulse, 0.05f, pulse);
        thrust->Render();
        glUniform1f(shader->GetUniformID("emissive"), 0.0f);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // Rotation of the star field: it follows the ship's turn, tilt and roll, but NOT the idle sway (so the lines do not wobble).
    // f = the way the ship flies, u1 = the ship's up, u2 = the ship's side
    void FieldAxes(float* f, float* u1, float* u2) const {
        const float d2r = 3.14159265f / 180.0f;
        const float cy = std::cos(turnDeg * d2r),  sy = std::sin(turnDeg * d2r);
        const float cp = std::cos(tiltDeg * d2r),  sp = std::sin(tiltDeg * d2r);
        const float cr = std::cos(rollBase * d2r), sr = std::sin(rollBase * d2r);
        // R = Rz(pitch) * Ry(yaw) * Rx(roll), the same order as the ship's model matrix
        const float Rx[9] = { 1,0,0,  0,cr,-sr,  0,sr,cr };
        const float Ry[9] = { cy,0,sy,  0,1,0,  -sy,0,cy };
        const float Rz[9] = { cp,-sp,0,  sp,cp,0,  0,0,1 };
        float t[9], R[9];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float v = 0; for (int k = 0; k < 3; k++) v += Ry[i*3+k] * Rx[k*3+j]; t[i*3+j] = v; }
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float v = 0; for (int k = 0; k < 3; k++) v += Rz[i*3+k] * t[k*3+j]; R[i*3+j] = v; }
        f[0] = R[0]; f[1] = R[3]; f[2] = R[6];     // column 0 = R * (1,0,0)
        u1[0] = R[1]; u1[1] = R[4]; u1[2] = R[7];  // column 1
        u2[0] = R[2]; u2[1] = R[5]; u2[2] = R[8];  // column 2
    }

    // world point to screen pixels and depth. Returns false when the point is behind (or too close to) the camera.
    bool Project(const float* p, float W, float H, float& px, float& py, float& depth, float& dist) const {
        dist = camD - p[2];
        if (dist < 0.25f) return false;
        const float k = focal / dist;
        const float ndcX = shiftX + p[0] * k / aspect;
        const float ndcY = shiftY + p[1] * k;
        px = (ndcX + 1.0f) * 0.5f * W;
        py = (1.0f - ndcY) * 0.5f * H;
        const float zn = 0.1f, zf = 100.0f;
        const float A = (zn + zf) / (zn - zf), B = (2.0f * zn * zf) / (zn - zf);
        depth = (A * (-dist) + B) / dist;
        return true;
    }

    void V(float x, float y, float z, float r, float g, float b, float a) const {
        verts.push_back(x); verts.push_back(y); verts.push_back(z);
        verts.push_back(r); verts.push_back(g); verts.push_back(b); verts.push_back(a);
    }

    void RenderStars(float W, float H) const {
        float f[3], u1[3], u2[3];
        FieldAxes(f, u1, u2);

        const float S = W / 1920.0f;
        verts.clear();
        for (const Star& s : stars) {
            // head = where the star is, tail = where it was a moment ago (further along the ship's flying direction)
            float head[3], tail[3];
            for (int i = 0; i < 3; i++) head[i] = f[i] * s.a + u1[i] * s.b1 + u2[i] * s.b2;
            const float len = s.speed * speedScale * streakSeconds;
            for (int i = 0; i < 3; i++) tail[i] = head[i] + f[i] * len;

            float hx, hy, hz, hd, tx, ty, tz, td;
            if (!Project(head, W, H, hx, hy, hz, hd)) continue;
            if (!Project(tail, W, H, tx, ty, tz, td)) {
                // the tail is behind the camera: cut the line where it reaches the camera plane
                const float t = (hd - 0.25f) / (hd - (camD - tail[2]));
                float cut[3] = { head[0] + (tail[0] - head[0]) * t, head[1] + (tail[1] - head[1]) * t, head[2] + (tail[2] - head[2]) * t };
                if (!Project(cut, W, H, tx, ty, tz, td)) continue;
            }
            if ((hx < -200 && tx < -200) || (hx > W + 200 && tx > W + 200) || (hy < -200 && ty < -200) || (hy > H + 200 && ty > H + 200)) continue;

            // colors like Environment at full warp: brightness 150 + speed, bleached toward blue-white
            int br = 150 + (int)s.speed;
            if (br > 255) br = 255;
            float r = (float)br + (255.0f - (float)br) * 0.6f;
            if (r > 255.0f) r = 255.0f;
            r /= 255.0f;
            const float g = r, b = 1.0f;

            // far stars are dimmer, near ones are thicker
            const float fade = std::max(0.25f, std::min(1.0f, 1.15f - (hd - 2.0f) / 30.0f));
            const float width = std::max(1.0f, s.size * S * 1.6f * std::max(0.6f, std::min(3.0f, 4.0f / hd)));

            float dx = tx - hx, dy = ty - hy;
            const float l = std::sqrt(dx * dx + dy * dy);
            if (l < 0.5f) { dx = 1.0f; dy = 0.0f; } else { dx /= l; dy /= l; }
            const float nx = -dy * width * 0.5f, ny = dx * width * 0.5f;

            V(hx + nx, hy + ny, hz, r, g, b, fade); V(hx - nx, hy - ny, hz, r, g, b, fade); V(tx - nx, ty - ny, tz, r, g, b, 0.0f);
            V(hx + nx, hy + ny, hz, r, g, b, fade); V(tx - nx, ty - ny, tz, r, g, b, 0.0f); V(tx + nx, ty + ny, tz, r, g, b, 0.0f);
        }
        if (verts.empty()) return;

        glUseProgram(starProg);
        glUniform2f(glGetUniformLocation(starProg, "screen"), W, H);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glBindVertexArray(starVao);
        glBindBuffer(GL_ARRAY_BUFFER, starVbo);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts.size() / 7));
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        verts.clear();
    }

    bool BuildStarShader() {
        const char* vs =
            "#version 450 core\n"
            "layout(location=0) in vec3 pos;\n"
            "layout(location=1) in vec4 col;\n"
            "uniform vec2 screen;\n"
            "out vec4 vcol;\n"
            "void main(){ vcol = col; gl_Position = vec4(pos.x / screen.x * 2.0 - 1.0, 1.0 - pos.y / screen.y * 2.0, pos.z, 1.0); }\n";
        const char* fs =
            "#version 450 core\n"
            "in vec4 vcol;\n"
            "out vec4 fragColor;\n"
            "void main(){ fragColor = vcol; }\n";
        GLuint v = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(v, 1, &vs, nullptr);
        glCompileShader(v);
        GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(f, 1, &fs, nullptr);
        glCompileShader(f);
        starProg = glCreateProgram();
        glAttachShader(starProg, v);
        glAttachShader(starProg, f);
        glLinkProgram(starProg);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint ok = 0;
        glGetProgramiv(starProg, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024] = {};
            glGetProgramInfoLog(starProg, 1023, nullptr, log);
            std::cout << "TitleBackdrop: star shader failed: " << log << "\n";
            return false;
        }
        glGenVertexArrays(1, &starVao);
        glGenBuffers(1, &starVbo);
        glBindVertexArray(starVao);
        glBindBuffer(GL_ARRAY_BUFFER, starVbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
        glBindVertexArray(0);
        return true;
    }
};
