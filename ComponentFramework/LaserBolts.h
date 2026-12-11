#pragma once
// LaserBolts.h
// Draws the player's laser shots as small crescent bolts, like the original Alpha Wing:
//   - a thin blue crescent ")" that faces where the shot flies, with a bright almost white front edge
//   - three short cyan streaks behind it, fading out like a comet tail
//   - the shape changes while it flies: at the gun it is a long flat arrowhead with a long trail, then over a third
//     of a second it relaxes into a slimmer crescent that stays a little stretched, with a shorter trail that shimmers
//
// The shape is drawn by a small shader on a flat square that is turned to the flight direction, not by a mesh,
// so the edges stay sharp at any size. The colors are cold (blue, cyan, white) on purpose: explosions are warm
// (orange, red), so the two never look alike on screen.
//
// Header only, so the project file does not need a new entry. Bullet owns one of these (see Bullet.cpp).
// If the shader can not be made, Ready() is false and Bullet draws the old sphere instead, so the game still works.

#include <glew.h>
#include <Matrix.h>
#include <Vector.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include "IntroPost.h"     // only for IntroGl::BuildProgram

class LaserBolts {
public:
    // Size and feel (world units and seconds). A shot flies 10 units a second.
    static constexpr float kHalfHeight   = 0.060f;  // half the height of the crescent
    static constexpr float kTailBorn     = 1.50f;   // trail length right at the gun
    static constexpr float kTailFlying   = 0.95f;   // trail length once it has settled
    static constexpr float kStretchBorn  = 3.4f;    // how much longer the crescent is at the gun (a flat arrowhead)
    static constexpr float kStretchFlying = 2.1f;   // and once it has settled (it stays a little stretched)
    static constexpr float kSettleTime   = 0.30f;   // seconds to go from the gun shape to the flying shape

    bool OnCreate() {
        const char* vs =
            "#version 450 core\n"
            "layout(location = 0) in vec3 inPos;\n"      // one of these per bolt (not per corner)
            "layout(location = 1) in vec2 inDir;\n"
            "layout(location = 2) in float inAge;\n"
            "uniform mat4 proj;\n"
            "uniform mat4 view;\n"
            "uniform float halfH;\n"
            "uniform vec4 shape;\n"                  // tail at the gun, tail flying, stretch at the gun, stretch flying
            "uniform float settle;\n"
            "out vec2 vP;\n"                         // this point, in crescent heights: x back from the front (0 = front), y across
            "out float vStretch;\n"
            "out float vTail;\n"
            "out float vAge;\n"
            "void main(){\n"
            "  const vec2 corners[6] = vec2[6](vec2(-1,-1), vec2(1,-1), vec2(1,1), vec2(-1,-1), vec2(1,1), vec2(-1,1));\n"
            "  vec2 k = corners[gl_VertexID];\n"
            "  vec2 d = normalize(inDir);\n"
            "  vec2 n = vec2(-d.y, d.x);\n"
            "  float e = exp(-inAge / settle);\n"                         // 1 at the gun, goes to 0
            "  float tail = mix(shape.y, shape.x, e);\n"
            "  float front = halfH * 0.35;\n"                             // a little room in front of the shot for the soft edge
            "  float along = mix(-tail - halfH, front, k.x * 0.5 + 0.5);\n"   // world units from the shot, forward is +
            "  vec3 p = inPos + vec3(d * along + n * (k.y * halfH * 1.15), 0.0);\n"
            "  gl_Position = proj * view * vec4(p, 1.0);\n"
            "  vP = vec2(along, k.y * halfH * 1.15) / halfH;\n"
            "  vStretch = mix(shape.w, shape.z, e);\n"
            "  vTail = tail / halfH;\n"
            "  vAge = inAge;\n"
            "}\n";
        const char* fs =
            "#version 450 core\n"
            "in vec2 vP;\n"
            "in float vStretch;\n"
            "in float vTail;\n"
            "in float vAge;\n"
            "out vec4 fragColor;\n"
            "void main(){\n"
            "  vec2 p = vec2(vP.x / vStretch + 0.8, vP.y);\n"   // the crescent is squeezed long by the stretch (a flat arrowhead at the gun); its front is at the shot
            // the crescent: inside a big circle, outside the same circle moved back a little (a thin arc with sharp tips)
            "  float outer = length((p - vec2(-0.55, 0.0)) * vec2(1.0, 0.92)) - 1.35;\n"
            "  float inner = length((p - vec2(-1.10, 0.0)) * vec2(1.0, 0.92)) - 1.35;\n"
            "  float moon  = smoothstep(0.06, -0.02, outer) * smoothstep(-0.06, 0.04, inner);\n"
            "  float edge  = smoothstep(0.08, 0.0, abs(outer)) * step(0.0, inner + 0.03);\n"
            // the trail: three streaks from the crescent back, thin and fading, that shimmer a little
            "  float back  = clamp(-vP.x / max(vTail, 0.001), 0.0, 1.0);\n"     // 0 at the shot, 1 at the end of the trail
            "  float tail  = 0.0;\n"
            "  for (int i = -1; i <= 1; i++) {\n"
            "    float y = float(i) * 0.38 * (1.0 - 0.5 * back);\n"            // the streaks come together toward the end
            "    float shimmer = 0.75 + 0.25 * sin(vAge * 40.0 + float(i) * 2.1 - back * 9.0);\n"
            "    float w = 0.16 * (1.0 - 0.35 * abs(float(i))) * (1.0 - 0.5 * back);\n"
            "    float s = smoothstep(w, 0.0, abs(vP.y - y)) * pow(1.0 - back, 1.2) * shimmer * step(vP.x, -0.15);\n"
            "    tail = max(tail, s * (i == 0 ? 1.0 : 0.75));\n"
            "  }\n"
            "  vec3 body = vec3(0.15, 0.55, 1.6);\n"
            "  vec3 col  = body * moon + vec3(0.5, 1.3, 2.8) * tail * (1.0 - moon) + vec3(1.6, 2.2, 2.6) * edge;\n"
            "  fragColor = vec4(col, 1.0);\n"
            "}\n";
        prog = IntroGl::BuildProgram(vs, fs, "laser bolts");

        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, kMaxBolts * kFloats * sizeof(float), nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, kFloats * sizeof(float), (void*)(5 * sizeof(float)));   // the age
        glVertexAttribDivisor(0, 1);     // one value per bolt, used by all 6 corners of its square
        glVertexAttribDivisor(1, 1);
        glVertexAttribDivisor(2, 1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        upload.resize(kMaxBolts * kFloats);
        return prog != 0;
    }

    void OnDestroy() {
        if (vbo)  { glDeleteBuffers(1, &vbo);       vbo = 0; }
        if (vao)  { glDeleteVertexArrays(1, &vao);  vao = 0; }
        if (prog) { glDeleteProgram(prog);          prog = 0; }
    }

    bool Ready() const { return prog != 0; }

    // positions, velocities and ages (seconds since fired) of the shots, all the same length
    void Render(const MATH::Matrix4& projection, const MATH::Matrix4& view,
                const std::vector<MATH::Vec3>& positions,
                const std::vector<MATH::Vec3>& velocities,
                const std::vector<float>& ages) {
        if (!prog || positions.empty()) return;

        int n = 0;
        const int count = std::min((int)positions.size(), kMaxBolts);
        for (int i = 0; i < count; i++) {
            const MATH::Vec3& v = velocities[i];
            const float spd = std::sqrt(v.x * v.x + v.y * v.y);
            const float dx = (spd > 0.001f) ? v.x / spd : 1.0f;
            const float dy = (spd > 0.001f) ? v.y / spd : 0.0f;
            float* f = &upload[(size_t)n * kFloats];
            f[0] = positions[i].x; f[1] = positions[i].y; f[2] = positions[i].z;
            f[3] = dx; f[4] = dy;
            f[5] = ages[i];                                   // the shader works out the shape from the age
            n++;
        }

        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)n * kFloats * sizeof(float), upload.data());
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        GLint oldProg = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &oldProg);        // the game shader is in use: put it back afterwards
        glUseProgram(prog);
        glUniformMatrix4fv(glGetUniformLocation(prog, "proj"), 1, GL_FALSE, projection);
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, GL_FALSE, view);
        glUniform1f(glGetUniformLocation(prog, "halfH"), kHalfHeight);
        glUniform4f(glGetUniformLocation(prog, "shape"), kTailBorn, kTailFlying, kStretchBorn, kStretchFlying);
        glUniform1f(glGetUniformLocation(prog, "settle"), kSettleTime);

        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);                            // adds light
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, n);           // 6 corners per square, n bolts
        glBindVertexArray(0);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glUseProgram((GLuint)oldProg);
    }

private:
    static constexpr int kMaxBolts = 512;
    static constexpr int kFloats   = 6;      // x y z, direction x y, age

    std::vector<float> upload;
    GLuint prog = 0, vao = 0, vbo = 0;
};
