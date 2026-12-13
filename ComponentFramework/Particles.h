#pragma once
// Particles.h
// Small glowing dots that fly, slow down, shrink and fade: explosions, hit sparks, shard pickups.
//
// How it works:
//   - Every particle is one point in the world (x, y, z) with a speed, a color and a life time.
//   - Update() moves them and removes the dead ones.
//   - Render() sends all of them to the GPU in one go and draws each one as a small square that always faces the camera,
//     with a soft round dot painted on it. The dots add light (additive blending), so where many overlap it gets brighter.
//     (Squares, not GL points: points draw nothing on some cards in the OpenGL mode this game runs in.) The colors can go above 1.0, and the
//     glow of the game screen (IntroPost) then makes them bleed light around them.
//
// Header only, so the project file does not need a new entry.
//
// Use (see SceneGame):
//   particles.OnCreate();                                       once
//   particles.Explosion(pos, 1.0f);                             an enemy dies (size 1 = a normal enemy)
//   particles.Update(dt);                                       every frame
//   particles.Render(projectionMatrix, viewMatrix, screenH);    inside the 3D drawing
//   particles.OnDestroy();

#include <glew.h>
#include <Matrix.h>
#include <Vector.h>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include "IntroPost.h"     // only for IntroGl::BuildProgram

class Particles {
public:
    struct P {
        MATH::Vec3 pos;
        MATH::Vec3 vel;
        float r, g, b;           // color at the start (can be above 1: it glows)
        float r2, g2, b2;        // color at the end of its life
        float size, size2;       // size at the start and the end, in world units
        float life, maxLife;     // seconds left, and the whole life
        float drag;              // how fast it slows down (0 = never, 4 = stops quickly)
    };

    static constexpr int kMaxParticles = 6000;

    bool OnCreate() {
        const char* vs =
            "#version 450 core\n"
            "layout(location = 0) in vec3 inPos;\n"      // one of these per particle (not per corner)
            "layout(location = 1) in vec4 inCol;\n"
            "layout(location = 2) in float inSize;\n"
            "uniform mat4 proj;\n"
            "uniform mat4 view;\n"
            "out vec4 vCol;\n"
            "out vec2 vUV;\n"
            "void main(){\n"
            "  const vec2 corners[6] = vec2[6](vec2(-1,-1), vec2(1,-1), vec2(1,1), vec2(-1,-1), vec2(1,1), vec2(-1,1));\n"
            "  vec2 c = corners[gl_VertexID];\n"        // the 6 corners of the two triangles of the square
            "  vec4 p = view * vec4(inPos, 1.0);\n"
            "  p.xy += c * inSize * 0.5;\n"               // the square faces the camera
            "  gl_Position = proj * p;\n"
            "  vCol = inCol;\n"
            "  vUV = c;\n"
            "}\n";
        const char* fs =
            "#version 450 core\n"
            "in vec4 vCol;\n"
            "in vec2 vUV;\n"
            "out vec4 fragColor;\n"
            "void main(){\n"
            "  float r = dot(vUV, vUV);\n"
            "  if (r > 1.0) discard;\n"
            "  float k = exp(-r * 4.0) - 0.0183;\n"  // bright in the middle, soft at the edge (0 at the rim)
            "  fragColor = vec4(vCol.rgb * vCol.a * k, 1.0);\n"
            "}\n";
        prog = IntroGl::BuildProgram(vs, fs, "particles");

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, kMaxParticles * kFloats * sizeof(float), nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)(7 * sizeof(float)));
        glVertexAttribDivisor(0, 1);     // one value per particle, used by all 6 corners of its square
        glVertexAttribDivisor(1, 1);
        glVertexAttribDivisor(2, 1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        list.reserve(kMaxParticles);
        upload.resize(kMaxParticles * kFloats);
        return prog != 0;
    }

    void OnDestroy() {
        if (vbo)  { glDeleteBuffers(1, &vbo);       vbo = 0; }
        if (vao)  { glDeleteVertexArrays(1, &vao);  vao = 0; }
        if (prog) { glDeleteProgram(prog);          prog = 0; }
        list.clear();
    }

    void Clear() { list.clear(); }
    int  Count() const { return (int)list.size(); }

    // The whole effect can be made brighter or dimmer (the look tuner, F8)
    float brightness = 1.0f;
    // The graphics setting: 1 = every spark, 0.35 = about a third of the small sparks and embers (big flashes always stay)
    float amount = 1.0f;

    // ---------------------------------------------------------------------------------------------
    // The effects. size 1 is a normal enemy, 0.5 a small asteroid, 3 the boss.
    // ---------------------------------------------------------------------------------------------

    // An enemy blows up: a white flash, a ring of sparks, an orange fireball and fast embers
    void Explosion(const MATH::Vec3& at, float size = 1.0f) {
        size = std::max(0.3f, std::min(size, 4.0f));
        const float s = size;

        // 1. the flash: one big dot that is gone very fast
        Add(at, MATH::Vec3(), 6.0f, 5.5f, 4.5f, 2.0f, 0.8f, 0.2f, 1.6f * s, 2.4f * s, 0.14f, 0.0f);

        // 2. the ring: dots in a circle that all fly out at the same speed, so it reads as a shock wave
        const int ring = (int)(28 * std::sqrt(s));
        const float ringSpeed = 5.5f * std::sqrt(s);
        for (int i = 0; i < ring; i++) {
            const float a = (float)i / (float)ring * 6.2831853f;
            Add(at, MATH::Vec3(std::cos(a) * ringSpeed, std::sin(a) * ringSpeed, 0.0f),
                1.2f, 2.2f, 3.0f, 0.1f, 0.3f, 0.9f, 0.10f * s, 0.02f, 0.35f, 3.0f);
        }

        // 3. the fireball: big orange dots that slowly drift out and turn dark red
        const int fire = (int)(18 * s);
        for (int i = 0; i < fire; i++) {
            const MATH::Vec3 v = RandDir2D() * Rand(0.4f, 2.4f) * std::sqrt(s);
            Add(at + RandDir2D() * Rand(0.0f, 0.25f * s), v,
                3.2f, 1.5f, 0.35f, 0.5f, 0.05f, 0.02f, Rand(0.35f, 0.6f) * s, Rand(0.6f, 0.9f) * s, Rand(0.45f, 0.8f), 2.5f);
        }

        // 4. the embers: small fast hot dots that fly far and slow down
        const int embers = (int)(26 * s);
        for (int i = 0; i < embers; i++) {
            const MATH::Vec3 v = RandDir2D() * Rand(3.0f, 9.0f) * std::sqrt(s);
            Add(at, v, 4.0f, 2.6f, 1.0f, 1.0f, 0.2f, 0.0f, Rand(0.05f, 0.09f), 0.01f, Rand(0.4f, 0.9f), 3.5f);
        }
    }

    // A laser hits something but does not kill it: a sharp, cold, quick burst. Blue-white and tiny, gone in about a tenth
    // of a second, so it never looks like an explosion (those are warm and slow). The sparks spray back toward the gun.
    void HitSparks(const MATH::Vec3& at, float dirX = -1.0f) {
        Add(at, MATH::Vec3(), 3.2f, 3.6f, 4.0f, 0.4f, 0.8f, 1.6f, 0.50f, 0.20f, 0.09f, 0.0f);     // the small flash
        for (int i = 0; i < 14; i++) {
            MATH::Vec3 v = RandDir2D() * Rand(2.5f, 7.0f);
            v.x += dirX * 4.0f;
            Add(at, v, 2.2f, 3.0f, 3.8f, 0.1f, 0.35f, 1.2f, Rand(0.06f, 0.08f), 0.015f, Rand(0.10f, 0.20f), 7.0f);
        }
    }

    // The player is hit: red-white sparks all around the ship
    void PlayerHit(const MATH::Vec3& at) {
        for (int i = 0; i < 24; i++) {
            const MATH::Vec3 v = RandDir2D() * Rand(2.0f, 7.0f);
            Add(at, v, 4.0f, 1.0f, 0.8f, 1.0f, 0.05f, 0.05f, 0.08f, 0.01f, Rand(0.2f, 0.45f), 4.0f);
        }
        Add(at, MATH::Vec3(), 3.5f, 0.8f, 0.6f, 0.8f, 0.0f, 0.0f, 1.2f, 1.8f, 0.12f, 0.0f);
    }

    // A laser leaves the gun: a quick small blue-white flash at the nose and a few tiny sparks thrown forward.
    // Gone in under a tenth of a second, so fast fire looks like a flickering gun, not a light that stays on.
    void MuzzleFlash(const MATH::Vec3& at) {
        Add(at, MATH::Vec3(), 3.0f, 3.6f, 4.2f, 0.5f, 1.0f, 2.0f, 0.30f, 0.12f, 0.07f, 0.0f);   // about half the old size
        for (int i = 0; i < 3; i++) {
            const MATH::Vec3 v(Rand(3.0f, 6.0f), Rand(-1.2f, 1.2f), 0.0f);
            Add(at, v, 2.0f, 2.8f, 3.6f, 0.1f, 0.3f, 1.0f, 0.03f, 0.01f, Rand(0.04f, 0.07f), 8.0f);
        }
    }

    // A flying missile, every frame. nozzle is the back of the missile now, prevNozzle where it was last frame,
    // dir the flight direction. The flame is a bright glow with a short hot tongue, the vapor is soft gray-blue puffs
    // placed all along the path of this frame, so the trail is one smooth line that follows the curve.
    void MissileExhaust(const MATH::Vec3& nozzle, const MATH::Vec3& prevNozzle, const MATH::Vec3& dir, float dt) {
        if (dt <= 0.0f) return;
        Add(nozzle, MATH::Vec3(), 5.0f, 3.6f, 1.8f, 3.0f, 1.2f, 0.3f, 0.30f, 0.22f, dt * 1.2f, 0.0f);   // the glow, lives one frame
        flameCarry += 240.0f * dt;
        while (flameCarry >= 1.0f) {
            flameCarry -= 1.0f;
            const MATH::Vec3 v(-dir.x * 3.0f + Rand(-0.3f, 0.3f), -dir.y * 3.0f + Rand(-0.3f, 0.3f), 0.0f);
            Add(nozzle, v, 4.0f, 2.4f, 0.8f, 1.5f, 0.4f, 0.05f, 0.16f, 0.04f, Rand(0.05f, 0.09f), 3.0f);
        }
        vaporCarry += 260.0f * dt;
        const int n = (int)vaporCarry;
        vaporCarry -= (float)n;
        for (int i = 0; i < n; i++) {
            const float f = ((float)i + Rand(0.0f, 1.0f)) / (float)n;
            const MATH::Vec3 at(prevNozzle.x + (nozzle.x - prevNozzle.x) * f, prevNozzle.y + (nozzle.y - prevNozzle.y) * f, nozzle.z);
            Add(at, MATH::Vec3(Rand(-0.12f, 0.12f), Rand(-0.12f, 0.12f), 0.0f),
                0.30f, 0.34f, 0.45f, 0.05f, 0.06f, 0.10f, 0.10f, 0.42f, Rand(0.8f, 1.1f), 1.5f);
        }
    }

    // A missile leaves the ship: a small flash and a puff of vapor
    void MissileLaunch(const MATH::Vec3& at) {
        Add(at, MATH::Vec3(), 3.0f, 2.6f, 2.0f, 0.5f, 0.3f, 0.1f, 0.5f, 0.7f, 0.1f, 0.0f);
        for (int i = 0; i < 16; i++) {
            const MATH::Vec3 d = RandDir2D();
            Add(at, MATH::Vec3(d.x * 1.2f - 1.0f, d.y * 1.2f, 0.0f), 0.6f, 0.65f, 0.8f, 0.1f, 0.1f, 0.15f, 0.08f, 0.28f, Rand(0.4f, 0.7f), 3.0f);
        }
    }

    // A missile hits: on top of the normal explosion, a fast white shock ring and heavy hot debris (the missile's own signature)
    void MissileImpact(const MATH::Vec3& at) {
        for (int i = 0; i < 48; i++) {
            const float a = (float)i / 48.0f * 6.2831853f;
            Add(at, MATH::Vec3(std::cos(a) * 11.0f, std::sin(a) * 11.0f, 0.0f), 3.0f, 3.0f, 3.0f, 0.8f, 0.5f, 0.2f, 0.09f, 0.02f, 0.28f, 4.0f);
        }
        for (int i = 0; i < 14; i++) {
            const MATH::Vec3 v = RandDir2D() * Rand(4.0f, 8.0f);
            Add(at, v, 4.0f, 2.0f, 0.6f, 0.6f, 0.1f, 0.0f, 0.12f, 0.05f, Rand(0.6f, 1.0f), 2.0f);
        }
    }

    // The burning rock pieces (Asteroid's burn state machine asks for these, see SceneGame_Update.cpp)
    void RockFlame(const MATH::Vec3& at, bool dim) {          // one flame rising off a hot piece
        const MATH::Vec3 d = RandDir2D() * 0.08f;
        const MATH::Vec3 v(Rand(-0.3f, 0.3f) - 0.4f, Rand(0.6f, 1.4f), 0.0f);
        if (dim) Add(at + d, v, 1.8f, 0.45f, 0.08f, 0.6f, 0.1f, 0.02f, Rand(0.09f, 0.14f), Rand(0.22f, 0.32f), Rand(0.3f, 0.5f), 1.0f);
        else     Add(at + d, v, 3.2f, 1.6f, 0.35f, 0.6f, 0.1f, 0.02f, Rand(0.09f, 0.14f), Rand(0.22f, 0.32f), Rand(0.3f, 0.5f), 1.0f);
    }
    void RockChipFlame(const MATH::Vec3& at) {                // a small flame off a burning chip
        Add(at, MATH::Vec3(Rand(-0.25f, 0.25f) - 0.4f, Rand(0.4f, 1.0f), 0.0f), 3.0f, 1.4f, 0.3f, 0.5f, 0.08f, 0.02f, 0.06f, Rand(0.12f, 0.18f), Rand(0.2f, 0.35f), 1.0f);
    }
    void RockChipSpark(const MATH::Vec3& at) {                // a chip spits a spark as it goes out
        const MATH::Vec3 v = RandDir2D() * 1.5f;
        Add(at, v, 3.0f, 2.0f, 0.6f, 0.6f, 0.1f, 0.0f, 0.035f, 0.01f, 0.25f, 3.0f);
    }
    void RockCrack(const MATH::Vec3& at, int sparks, bool flash) {   // a piece cracks into chips
        const float k = flash ? 1.5f : 1.0f;
        for (int i = 0; i < sparks; i++) {
            const MATH::Vec3 v = RandDir2D() * (Rand(2.0f, 5.0f) * k);
            Add(at, v, 4.0f, 2.6f, 1.0f, 1.0f, 0.2f, 0.0f, 0.05f, 0.01f, Rand(0.25f, 0.5f), 4.0f);
        }
        if (flash) Add(at, MATH::Vec3(), 5.0f, 4.5f, 3.5f, 1.0f, 0.4f, 0.1f, 0.35f, 0.5f, 0.12f, 0.0f);
    }

    // A shard is picked up: a small gold twinkle
    void ShardPickup(const MATH::Vec3& at) {
        for (int i = 0; i < 6; i++) {
            const MATH::Vec3 v = RandDir2D() * Rand(0.8f, 2.2f);
            Add(at, v, 3.0f, 2.4f, 0.5f, 1.0f, 0.6f, 0.0f, 0.07f, 0.01f, Rand(0.2f, 0.35f), 3.0f);
        }
        Add(at, MATH::Vec3(), 2.5f, 2.0f, 0.6f, 0.6f, 0.4f, 0.0f, 0.35f, 0.05f, 0.15f, 0.0f);
    }

    // ---------------------------------------------------------------------------------------------

    void Update(float dt) {
        if (dt <= 0.0f) return;
        for (int i = (int)list.size() - 1; i >= 0; i--) {
            P& p = list[i];
            p.life -= dt;
            if (p.life <= 0.0f) {                 // dead: the last one takes its place (the order does not matter)
                list[i] = list.back();
                list.pop_back();
                continue;
            }
            const float slow = 1.0f / (1.0f + p.drag * dt);
            p.vel = p.vel * slow;
            p.pos = p.pos + p.vel * dt;
        }
    }

    void Render(const MATH::Matrix4& projection, const MATH::Matrix4& view, float /*unused, kept so the callers do not change*/ = 0.0f) {
        if (!prog || list.empty()) return;

        // fill the buffer: position, color (rgb + fade), size
        int n = 0;
        for (const P& p : list) {
            const float t = 1.0f - p.life / p.maxLife;        // 0 at birth, 1 at death
            const float fade = (1.0f - t) * (1.0f - t);         // fades out toward the end
            float* f = &upload[(size_t)n * kFloats];
            f[0] = p.pos.x; f[1] = p.pos.y; f[2] = p.pos.z;
            f[3] = (p.r + (p.r2 - p.r) * t) * brightness;
            f[4] = (p.g + (p.g2 - p.g) * t) * brightness;
            f[5] = (p.b + (p.b2 - p.b) * t) * brightness;
            f[6] = fade;
            f[7] = p.size + (p.size2 - p.size) * t;
            n++;
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)n * kFloats * sizeof(float), upload.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glUseProgram(prog);
        glUniformMatrix4fv(glGetUniformLocation(prog, "proj"), 1, GL_FALSE, projection);
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, view);

        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);                               // effects sit on top of the ships
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);                            // adds light
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, n);      // 6 corners per square, n squares
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glUseProgram(0);
    }

private:
    static constexpr int kFloats = 8;     // x y z, r g b a, size

    std::vector<P>     list;
    float flameCarry = 0.0f, vaporCarry = 0.0f;   // parts of a particle left over from the last frame (so the rate is exact)
    std::vector<float> upload;
    GLuint prog = 0, vao = 0, vbo = 0;

    static float Rand(float a, float b) { return a + (b - a) * (float)std::rand() / (float)RAND_MAX; }
    static MATH::Vec3 RandDir2D() {
        const float a = Rand(0.0f, 6.2831853f);
        return MATH::Vec3(std::cos(a), std::sin(a), 0.0f);
    }

    void Add(const MATH::Vec3& pos, const MATH::Vec3& vel,
             float r, float g, float b, float r2, float g2, float b2,
             float size, float size2, float life, float drag) {
        if ((int)list.size() >= kMaxParticles) return;
        if (amount < 1.0f && size < 0.4f && Rand(0.0f, 1.0f) > amount) return;
        P p;
        p.pos = pos; p.vel = vel;
        p.r = r; p.g = g; p.b = b; p.r2 = r2; p.g2 = g2; p.b2 = b2;
        p.size = size; p.size2 = size2;
        p.life = p.maxLife = std::max(0.01f, life);
        p.drag = drag;
        list.push_back(p);
    }
};
