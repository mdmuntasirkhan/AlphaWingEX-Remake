#pragma once
#ifndef SHOT_RENDERER_H
#define SHOT_RENDERER_H
// ShotRenderer.h
// Draws every enemy bullet (EnemyShots.h) and its effects on the GPU, the same way Particles.h draws its sparks
// (one square per thing, painted by the shader). Everything moves, nothing is a flat picture:
//
//   TRAILS   a fading streak behind each moving bullet. Its length is how far the bullet goes on screen in a short moment,
//            so it gets longer when a bullet speeds up and shrinks in the shield slow motion.
//   GLOW     soft light around each bullet (feeds the game's own glow in IntroPost)
//   EFFECTS  MUZZLE: a flash and a ring where a pattern is fired. POP: a bullet that runs out shrinks and pops.
//            RIPPLE: rings where the shield ate a bullet.
//   ARCS     little lightning bolts that jump between violet sparks flying close to each other
//   BODY     the bullet itself: a thin DARK OUTLINE, the COLOR rim, a WHITE HOT core (it reads on any background)
//            ORB    round, a thin ring inside it spins and the rim breathes (every bullet a little out of step)
//            NEEDLE a long capsule, longer when faster, with a bright pulse that runs from its tip to its tail
//            SPARK  round, with electric rays flickering around it
//            MINE   a small pulsing orb with four turning spikes
//            Close to the player every bullet crackles and gets brighter (simple far away, detailed up close).
// All of it is drawn in the world, before the lens, so every look (Smooth, Pixel, Amber, ASCII) shows it its own way.
//
// Header only, like Particles.h, so the project file does not need a new entry.

#include <glew.h>
#include <Matrix.h>
#include <Vector.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include "IntroPost.h"     // only for IntroGl::BuildProgram
#include "EnemyShots.h"

class ShotRenderer {
public:
    static constexpr int kFloats  = 15;    // x y z, r g b t, radius length dirX dirY, kind seed age trail
    static constexpr int kMaxArcs = 300;

    // How many things of each kind are in the upload buffer, in this order: bullets, effects, arcs
    struct Counts { int shots = 0, fx = 0, arcs = 0; };

    // Fills `out` with one row of kFloats per thing (no OpenGL here, so it can be tested on its own).
    // timeScale: how fast the world runs right now (the pause and shield slow motion), for the trail lengths.
    // An extra lightning arc from a to b (the power cell links, PowerCells.h). strength 0 to 1 fades it in and out.
    struct ExtraArc { MATH::Vec3 a, b; float r, g, b2, strength, seed; };

    static Counts Build(const EnemyShots& shots, float timeScale, std::vector<float>& out, const std::vector<ExtraArc>* extra = nullptr) {
        Counts c;
        out.clear();
        auto row = [&](float x, float y, float z, float r, float g, float b, float t, float rad, float len,
                       float dx, float dy, float kind, float seed, float age, float trail) {
            const float v[kFloats] = { x, y, z, r, g, b, t, rad, len, dx, dy, kind, seed, age, trail };
            out.insert(out.end(), v, v + kFloats);
        };
        // bullets
        for (const EnemyShots::Shot& s : shots.Get()) {
            const float sp = std::sqrt(s.vel.x * s.vel.x + s.vel.y * s.vel.y);
            const float dx = sp > 1e-5f ? s.vel.x / sp : 1.0f, dy = sp > 1e-5f ? s.vel.y / sp : 0.0f;
            const bool needle = s.kind == EnemyShots::Kind::NEEDLE;
            const bool mine   = s.kind == EnemyShots::Kind::MINE;
            const float born  = std::min(1.0f, s.age / 0.12f);                              // pops out of the gun
            const float dying = std::clamp((s.m.life - s.age) / 0.25f, 0.0f, 1.0f);        // shrinks in its last moment
            float trail = mine ? 0.0f : std::min(sp * timeScale * 0.09f, 2.4f);             // how far it goes on screen in 0.09 s
            if (needle) trail *= 0.5f;                                                       // a needle is already long
            row(s.pos.x, s.pos.y, s.pos.z, s.color.r, s.color.g, s.color.b, s.flash,
                s.size * (0.4f + 0.6f * born) * (0.3f + 0.7f * std::sqrt(dying)),
                needle ? EnemyShots::NeedleHalfLength(s) / s.size : 1.0f,
                dx, dy, (float)(int)s.kind, s.seed, s.age, trail);
            c.shots++;
        }
        // effects (t = how far through its life, 0 to 1)
        for (const EnemyShots::Fx& f : shots.GetFx()) {
            row(f.pos.x, f.pos.y, f.pos.z, f.color.r, f.color.g, f.color.b, f.age / f.life,
                f.size, 1.0f, 1.0f, 0.0f, (float)(int)f.type, f.seed, f.age, 0.0f);
            c.fx++;
        }
        // arcs between violet sparks flying close (each spark joins at most two arcs, so it stays a net, not a mess)
        static constexpr float kArcReach = 0.95f;
        std::vector<int> sparks;
        const auto& list = shots.Get();
        for (int i = 0; i < (int)list.size(); i++) if (list[i].kind == EnemyShots::Kind::SPARK) sparks.push_back(i);
        std::vector<int> used(list.size(), 0);
        for (int a = 0; a < (int)sparks.size() && c.arcs < kMaxArcs; a++) {
            const EnemyShots::Shot& A = list[sparks[a]];
            for (int b = a + 1; b < (int)sparks.size() && used[sparks[a]] < 2 && c.arcs < kMaxArcs; b++) {
                const EnemyShots::Shot& B = list[sparks[b]];
                if (used[sparks[b]] >= 2) continue;
                const float ex = B.pos.x - A.pos.x, ey = B.pos.y - A.pos.y;
                const float d = std::sqrt(ex * ex + ey * ey);
                if (d > kArcReach || d < 0.05f) continue;
                const float halfW = 0.16f;   // room for the bolt to zigzag
                row((A.pos.x + B.pos.x) * 0.5f, (A.pos.y + B.pos.y) * 0.5f, A.pos.z, A.color.r, A.color.g, A.color.b, 0.0f,
                    halfW, (d * 0.5f) / halfW, ex / d, ey / d, 7.0f, std::fmod(A.seed * 13.0f + B.seed * 7.0f, 1.0f), 0.0f, 0.0f);
                used[sparks[a]]++; used[sparks[b]]++;
                c.arcs++;
            }
        }
        // the power cell links: longer arcs, so a little more room to zigzag. A weak link is a thinner arc.
        if (extra) {
            for (const ExtraArc& e : *extra) {
                if (c.arcs >= kMaxArcs) break;
                const float ex = e.b.x - e.a.x, ey = e.b.y - e.a.y;
                const float d = std::sqrt(ex * ex + ey * ey);
                if (d < 0.05f) continue;
                const float halfW = 0.10f + 0.12f * e.strength;
                row((e.a.x + e.b.x) * 0.5f, (e.a.y + e.b.y) * 0.5f, e.a.z, e.r * e.strength, e.g * e.strength, e.b2 * e.strength, 0.0f,
                    halfW, (d * 0.5f) / halfW, ex / d, ey / d, 7.0f, e.seed, 0.0f, 0.0f);
                c.arcs++;
            }
        }
        return c;
    }

    bool OnCreate() {
        const char* vs =
            "#version 450 core\n"
            "layout(location = 0) in vec3 iPos;\n"     // one of these per thing (not per corner)
            "layout(location = 1) in vec4 iCol;\n"     // rgb, t (bullets: the snap flash, effects: how far through their life)
            "layout(location = 2) in vec4 iShape;\n"   // radius, length (in radii, 1 = round), direction x, y
            "layout(location = 3) in vec4 iMisc;\n"    // kind, seed, age, trail length (world units)
            "uniform mat4 proj;\n"
            "uniform mat4 view;\n"
            "uniform int   uPass;\n"                   // 0 glow, 1 body, 2 trail, 3 effects, 4 arcs
            "uniform float uScale;\n"                  // the glow is bigger than the body
            "out vec2 vUV;\n"
            "out vec4 vCol;\n"
            "out float vLen;\n"
            "out vec2 vWorld;\n"
            "flat out vec4 vMisc;\n"
            "void main(){\n"
            "  const vec2 corners[6] = vec2[6](vec2(-1,-1), vec2(1,-1), vec2(1,1), vec2(-1,-1), vec2(1,1), vec2(-1,1));\n"
            "  vec2 c = corners[gl_VertexID];\n"
            "  vec2 d = iShape.zw;\n"
            "  vec3 center = iPos;\n"
            "  vec2 local;\n"
            "  if (uPass == 2) {\n"                                         // the trail: a streak behind the bullet
            "    float L = iMisc.w * 0.5;\n"
            "    center -= vec3(d * L, 0.0);\n"
            "    local = c * vec2(L, iShape.x * 0.8);\n"
            "  } else if (uPass == 3) {\n"                                  // an effect: a square as big as it reaches
            "    local = c * iShape.x;\n"
            "  } else if (uPass == 4) {\n"                                  // an arc: from one spark to the other
            "    local = c * vec2(iShape.y, 1.0) * iShape.x;\n"
            "  } else {\n"
            "    float grow = (iMisc.x > 1.5 && iMisc.x < 2.5) ? 1.4 : 1.0;\n"   // sparks need room for their rays
            "    local = c * vec2(iShape.y + (uScale - 1.0), uScale) * iShape.x * grow;\n"   // the glow hugs the shape
            "  }\n"
            "  vec2 w = vec2(local.x * d.x - local.y * d.y, local.x * d.y + local.y * d.x);\n"   // turned to face its flight
            "  gl_Position = proj * view * vec4(center + vec3(w, 0.0), 1.0);\n"
            "  vUV = c; vCol = iCol; vLen = iShape.y; vWorld = iPos.xy; vMisc = iMisc;\n"
            "}\n";
        const char* fs =
            "#version 450 core\n"
            "in vec2 vUV;\n"
            "in vec4 vCol;\n"
            "in float vLen;\n"
            "in vec2 vWorld;\n"
            "flat in vec4 vMisc;\n"
            "uniform int   uPass;\n"
            "uniform float uScale;\n"
            "uniform float uTime;\n"
            "uniform float uGlow;\n"      // how strong the glow is (the graphics setting)
            "uniform vec2  uPlayer;\n"
            "out vec4 fragColor;\n"
            "float hash(float n){ return fract(sin(n) * 43758.5453); }\n"
            "void main(){\n"
            "  float kind = vMisc.x, seed = vMisc.y, age = vMisc.z;\n"
            "  vec3 col = vCol.rgb;\n"
            "  float flick = hash(floor(uTime * 24.0) + seed * 97.0);\n"
            // ---- 2: trail (adds light). x goes from the tail end (-1) to the bullet (+1).
            "  if (uPass == 2) {\n"
            "    float along = vUV.x * 0.5 + 0.5;\n"
            "    float across = 1.0 - smoothstep(0.0, 1.0, abs(vUV.y));\n"
            "    float k = along * along * across * 0.7 * uGlow;\n"
            "    fragColor = vec4(col * k, 1.0);\n"
            "    return;\n"
            "  }\n"
            // ---- 3: effects (add light). t = how far through its life.
            "  if (uPass == 3) {\n"
            "    float t = vCol.a, d = length(vUV);\n"
            "    float v = 0.0; vec3 c = col;\n"
            "    if (kind < 4.5) {\n"                                                    // MUZZLE: a flash, then a ring flying out
            "      float flash = exp(-d * d * 9.0) * (1.0 - t) * (1.0 - t) * 1.6;\n"
            "      float ring = exp(-pow((d - t * 0.95) * 11.0, 2.0)) * (1.0 - t);\n"
            "      v = flash + ring; c = mix(col, vec3(1.0), flash * 0.5);\n"
            "    } else if (kind < 5.5) {\n"                                             // POP: a shrinking spark and a thin ring
            "      float spot = exp(-d * d * 40.0 / max(0.05, 1.0 - t)) * (1.0 - t);\n"
            "      float ring = exp(-pow((d - t * 0.8) * 16.0, 2.0)) * (1.0 - t) * 0.8;\n"
            "      v = spot * 1.5 + ring; c = mix(col, vec3(1.0), spot * 0.6);\n"
            "    } else {\n"                                                             // RIPPLE: two rings where the shield caught it
            "      float r1 = exp(-pow((d - (0.25 + 0.75 * t)) * 26.0, 2.0));\n"
            "      float r2 = exp(-pow((d - (0.10 + 0.70 * t)) * 30.0, 2.0)) * 0.6;\n"
            "      v = (r1 + r2) * pow(1.0 - t, 1.5) * 1.3;\n"
            "    }\n"
            "    v *= 1.0 - smoothstep(0.85, 1.0, d);\n"
            "    fragColor = vec4(c * v * uGlow, 1.0);\n"
            "    return;\n"
            "  }\n"
            // ---- 4: arc (adds light). A jagged bolt from one end to the other that changes many times a second.
            "  if (uPass == 4) {\n"
            "    float x01 = vUV.x * 0.5 + 0.5;\n"
            "    float tick = floor(uTime * 22.0);\n"
            "    float f = x01 * 7.0; float i = floor(f); float fr = fract(f);\n"
            "    float o = mix(hash(i + tick * 13.0 + seed * 71.0), hash(i + 1.0 + tick * 13.0 + seed * 71.0), fr) - 0.5;\n"
            "    o *= 1.3 * sin(3.14159 * x01);\n"                                       // pinned at both sparks
            "    float line = exp(-pow((vUV.y - o) * 9.0, 2.0));\n"
            "    float on = step(0.25, hash(seed * 31.0 + tick));\n"                     // it flickers on and off
            "    vec3 c = col * line * 2.0 + vec3(1.0) * pow(line, 4.0);\n"
            "    fragColor = vec4(c * on * uGlow, 1.0);\n"
            "    return;\n"
            "  }\n"
            // ---- 0 and 1: the bullet
            "  bool needle = kind > 0.5 && kind < 1.5;\n"
            "  bool spark  = kind > 1.5 && kind < 2.5;\n"
            "  bool mine   = kind > 2.5;\n"
            "  float grow = spark ? 1.4 : 1.0;\n"
            "  vec2 p = vUV * vec2(vLen + (uScale - 1.0), uScale) * grow;\n"   // in radii of the bullet
            "  float d = needle ? length(vec2(max(abs(p.x) - (vLen - 1.0), 0.0), p.y)) : length(p);\n"
            "  float near = 1.0 - smoothstep(0.8, 2.6, distance(vWorld, uPlayer));\n"   // close to the ship: more detail
            "  float flash = vCol.a;\n"
            "  float breathe = 0.5 + 0.5 * sin(uTime * 6.0 + seed * 6.2831);\n"         // every bullet a little out of step
            "  if (uPass == 0) {\n"
            "    float g = exp(-max(d - 0.6, 0.0) * max(d - 0.6, 0.0) * 1.1) * (1.0 - smoothstep(uScale * 0.6, uScale, d));\n"
            "    float k = uGlow * (0.50 + 0.15 * breathe + 0.9 * flash + 0.5 * near * flick + (spark ? 0.25 * flick : 0.0)) * (needle ? 0.6 : 1.0);\n"
            "    fragColor = vec4(col * g * k, 1.0);\n"
            "    return;\n"
            "  }\n"
            "  float aa = max(fwidth(d), 0.02);\n"
            "  float dn = d;\n"
            "  if (mine) {\n"
            "    float orbR = 0.62;\n"
            "    float a = atan(p.y, p.x) + uTime * 1.6 + seed * 6.2831;\n"
            "    float spike = smoothstep(0.90, 0.97, abs(sin(a * 2.0)));\n"   // four spikes that turn
            "    if (d > orbR) {\n"
            "      if (d > 1.0 || spike < 0.05) discard;\n"
            "      fragColor = vec4(mix(col, vec3(1.0), 0.25), spike * (1.0 - smoothstep(0.85, 1.0, d)));\n"
            "      return;\n"
            "    }\n"
            "    dn = d / orbR;\n"
            "    aa /= orbR;\n"
            "    col *= 0.85 + 0.3 * (0.5 + 0.5 * sin(uTime * 5.0 + seed * 20.0));\n"   // it pulses, it is armed
            "  }\n"
            "  if (spark && d > 1.0) {\n"
            "    float a = atan(p.y, p.x) / 6.2831 + 0.5;\n"
            "    float sector = floor(a * 7.0);\n"
            "    float on = step(0.40, hash(sector + floor(uTime * 18.0) * 7.0 + seed * 31.0));\n"
            "    float wob = (hash(sector * 3.1 + floor(uTime * 30.0)) - 0.5) * 0.08;\n"
            "    float line = 1.0 - smoothstep(0.03, 0.09, abs(fract(a * 7.0) - 0.5 + wob * (d - 1.0) * 4.0));\n"
            "    float r = on * line * (1.0 - smoothstep(1.0, 1.4, d));\n"
            "    if (r < 0.02) discard;\n"
            "    fragColor = vec4(mix(col, vec3(1.0), 0.5), r);\n"
            "    return;\n"
            "  }\n"
            "  if (dn > 1.0 + aa) discard;\n"
            "  vec3 dark = vec3(0.03, 0.02, 0.06);\n"
            "  float rimBright = 0.9 + 0.2 * breathe + 0.6 * near * flick + (spark ? 0.3 * flick : 0.0);\n"
            "  vec3 c = col * rimBright;\n"
            "  if (!needle && !mine) {\n"
            // the living orb: a thin ring inside the rim, two arcs of it spinning around
            "    float a = atan(p.y, p.x) + uTime * (3.0 + seed * 2.0) * (seed > 0.5 ? 1.0 : -1.0);\n"
            "    float band = 1.0 - smoothstep(0.0, 0.05 + aa, abs(dn - 0.64));\n"
            "    float arcs = smoothstep(0.2, 0.5, sin(a * 2.0));\n"
            "    c = mix(c, mix(col, vec3(1.0), 0.6), band * arcs);\n"
            "  }\n"
            "  float core = 1.0 - smoothstep(0.32 - aa, 0.50 + aa, dn);\n"
            "  if (needle) {\n"
            // the needle shimmer: a bright pulse that runs from the tip (+x) to the tail (-x), a little out of step per needle
            "    float s = p.x / max(vLen, 1.0);\n"
            "    float at = 1.0 - 2.0 * fract(uTime * 2.2 + seed);\n"
            "    float pulse = exp(-pow((s - at) * 4.0, 2.0));\n"
            "    core = max(core, pulse * (1.0 - smoothstep(0.25, 0.8, abs(p.y))));\n"
            "  }\n"
            "  c = mix(c, vec3(1.0), core);\n"                                         // white hot core
            "  c = mix(c, dark, smoothstep(0.78 - aa, 0.82 + aa, dn));\n"             // thin dark outline
            "  c = mix(c, vec3(1.0), flash * 0.7);\n"                                 // it lights up when it snaps
            "  fragColor = vec4(c, 1.0 - smoothstep(1.0 - aa, 1.0 + aa, dn));\n"
            "}\n";
        prog = IntroGl::BuildProgram(vs, fs, "enemy shots");

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)kCapacity * kFloats * sizeof(float), nullptr, GL_STREAM_DRAW);
        const GLsizei stride = kFloats * sizeof(float);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void*)(11 * sizeof(float)));
        for (int a = 0; a < 4; a++) glVertexAttribDivisor(a, 1);   // one value per thing, used by all 6 corners of its square
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        upload.reserve((size_t)kCapacity * kFloats);
        return prog != 0;
    }

    void OnDestroy() {
        if (vbo)  { glDeleteBuffers(1, &vbo);      vbo = 0; }
        if (vao)  { glDeleteVertexArrays(1, &vao); vao = 0; }
        if (prog) { glDeleteProgram(prog);         prog = 0; }
    }

    // glow: 0 to 1 (the graphics setting). timeScale: how fast the world runs now (slow motion shortens the trails).
    void Render(const EnemyShots& shots, const MATH::Matrix4& projection, const MATH::Matrix4& view,
                const MATH::Vec3& playerPos, float time, float glow, float timeScale, const std::vector<ExtraArc>* extra = nullptr) {
        if (!prog || (shots.Count() == 0 && shots.GetFx().empty() && (!extra || extra->empty()))) return;
        const Counts n = Build(shots, timeScale, upload, extra);
        const int total = std::min(n.shots + n.fx + n.arcs, kCapacity);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)total * kFloats * sizeof(float), upload.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glUseProgram(prog);
        glUniformMatrix4fv(glGetUniformLocation(prog, "proj"), 1, GL_FALSE, projection);
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, view);
        glUniform1f(glGetUniformLocation(prog, "uTime"), time);
        glUniform1f(glGetUniformLocation(prog, "uGlow"), glow);
        glUniform2f(glGetUniformLocation(prog, "uPlayer"), playerPos.x, playerPos.y);
        const GLint uPass = glGetUniformLocation(prog, "uPass"), uScale = glGetUniformLocation(prog, "uScale");

        glDisable(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);                 // enemy bullets sit on top of everything in the world (you must always see them)
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBindVertexArray(vao);
        auto draw = [&](int pass, float scale, int first, int count) {
            if (count <= 0) return;
            glUniform1i(uPass, pass);
            glUniform1f(uScale, scale);
            glDrawArraysInstancedBaseInstance(GL_TRIANGLES, 0, 6, count, (GLuint)first);
        };
        glBlendFunc(GL_ONE, GL_ONE);              // these add light
        draw(2, 1.0f, 0, n.shots);                // trails
        if (glow > 0.01f) draw(0, 2.6f, 0, n.shots);   // glow
        draw(3, 1.0f, n.shots, n.fx);             // muzzle flashes, pops, shield ripples
        draw(4, 1.0f, n.shots + n.fx, n.arcs);    // arcs between sparks
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        draw(1, 1.0f, 0, n.shots);                // the bullets themselves, on top

        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        glUseProgram(0);
    }

private:
    static constexpr int kCapacity = EnemyShots::kMaxShots + EnemyShots::kMaxFx + kMaxArcs;
    std::vector<float> upload;
    GLuint prog = 0, vao = 0, vbo = 0;
};

#endif // SHOT_RENDERER_H
