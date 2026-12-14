#pragma once
#ifndef REWIND_TAPE_H
#define REWIND_TAPE_H
// RewindTape.h
// The last few seconds of the game, kept as small pictures on the graphics card, so a death can play them backwards.
//
// While you play, about 30 times a second:
//   1. CapturePatch()  right before the ship is drawn: a small picture of what is around the ship (the sky behind it).
//   2. CaptureFrame()  when the world is done (before the lens): the whole picture goes on the tape, and the patch is laid
//                      over the ship with soft edges. So the tape shows the world WITHOUT your ship, and the rewind can draw
//                      the broken ship on top of it, putting itself back together.
// The tape is a ring: the newest picture replaces the oldest. It costs two small copies a frame (no second drawing of the world).
// The pictures are stored as R11G11B10 floats, so the glow (light brighter than white) survives.
//
// Draw() puts one moment of the tape on the screen (between two pictures it blends them), with the rewind look:
// a smear backwards, a blue tint, a color split and faint scan lines. A zoom around a point keeps it lined up with the
// camera push of the death (the same zoom is put on the projection of the pieces).
// Header only, so the project file does not need a new entry.

#include <glew.h>
#include <Vector.h>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace MATH;

class RewindTape {
public:
    static constexpr int   kFps     = 30;
    static constexpr float kSeconds = 2.8f;                              // how far back the tape goes
    static constexpr int   kLayers  = (int)(kFps * kSeconds) + 1;        // 85 pictures
    static constexpr int   kMaxW    = 640;                               // the pictures are at most this wide (0.9 MB each, about 80 MB in all)
    static constexpr int   kPatchW  = 256, kPatchH = 160;

    struct Meta { Vec3 shipPos; };

    bool Create() {
        if (program) return true;
        program = Build(kVS, kFS);
        compProgram = Build(kVS, kCompFS);
        if (!program || !compProgram) { Destroy(); return false; }
        glGenVertexArrays(1, &vao);
        glGenFramebuffers(1, &fbo);
        glGenTextures(1, &patchTex);
        glBindTexture(GL_TEXTURE_2D, patchTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R11F_G11F_B10F, kPatchW, kPatchH, 0, GL_RGB, GL_FLOAT, nullptr);
        SetFilter(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
        meta.assign(kLayers, Meta{ Vec3(0.0f, 0.0f, -10.0f) });
        return true;
    }

    void Destroy() {
        if (program)     glDeleteProgram(program);
        if (compProgram) glDeleteProgram(compProgram);
        if (vao)         glDeleteVertexArrays(1, &vao);
        if (fbo)         glDeleteFramebuffers(1, &fbo);
        if (patchTex)    glDeleteTextures(1, &patchTex);
        if (tape)        glDeleteTextures(1, &tape);
        program = compProgram = vao = fbo = patchTex = tape = 0;
        count = head = 0;
    }

    bool Ready() const { return program != 0; }
    void Clear() { count = 0; head = 0; clock = 0.0f; patchOk = false; }

    // Call once a frame from Update: true when this frame should go on the tape (30 times a second)
    bool Due(float frameDt) {
        clock += frameDt;
        if (clock < 1.0f / kFps) return false;
        clock = std::fmod(clock, 1.0f / kFps);
        return true;
    }

    // 1. Right before the ship is drawn. rect: the box around the ship in NDC (x0, y0, x1, y1, -1 to 1).
    void CapturePatch(const float rect[4]) {
        if (!program) return;
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        GLint drawFb = 0, readFb = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFb);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFb);
        for (int i = 0; i < 4; i++) patchRect[i] = std::max(-1.0f, std::min(1.0f, rect[i]));
        const int x0 = vp[0] + (int)((patchRect[0] * 0.5f + 0.5f) * vp[2]), y0 = vp[1] + (int)((patchRect[1] * 0.5f + 0.5f) * vp[3]);
        const int x1 = vp[0] + (int)((patchRect[2] * 0.5f + 0.5f) * vp[2]), y1 = vp[1] + (int)((patchRect[3] * 0.5f + 0.5f) * vp[3]);
        patchOk = (x1 - x0 > 2 && y1 - y0 > 2);
        if (patchOk) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)drawFb);   // what has been drawn so far this frame
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, patchTex, 0);
            glBlitFramebuffer(x0, y0, x1, y1, 0, 0, kPatchW, kPatchH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)drawFb);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)readFb);
    }

    // 2. When the world is done (before the lens). shipPos: where the ship is (the rewind puts the pieces there).
    void CaptureFrame(const Vec3& shipPos) {
        if (!program) return;
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        if (vp[2] < 8 || vp[3] < 8) return;
        GLint drawFb = 0, readFb = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFb);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFb);
        EnsureTape(vp[2], vp[3]);

        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)drawFb);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glFramebufferTextureLayer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, tape, 0, head);
        glBlitFramebuffer(vp[0], vp[1], vp[0] + vp[2], vp[1] + vp[3], 0, 0, tapeW, tapeH, GL_COLOR_BUFFER_BIT, GL_LINEAR);

        // the sky from before the ship was drawn goes over the ship, soft at the edges
        if (patchOk) {
            GLboolean depthOn = glIsEnabled(GL_DEPTH_TEST), blendOn = glIsEnabled(GL_BLEND);
            GLint prog = 0; glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
            glViewport(0, 0, tapeW, tapeH);
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(compProgram);
            glUniform4f(glGetUniformLocation(compProgram, "uRect"), patchRect[0], patchRect[1], patchRect[2], patchRect[3]);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, patchTex);
            glUniform1i(glGetUniformLocation(compProgram, "uPatch"), 0);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
            glBindTexture(GL_TEXTURE_2D, 0);
            glUseProgram((GLuint)prog);
            if (!blendOn) glDisable(GL_BLEND);
            if (depthOn) glEnable(GL_DEPTH_TEST);
            glViewport(vp[0], vp[1], vp[2], vp[3]);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)drawFb);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)readFb);

        meta[head].shipPos = shipPos;
        head = (head + 1) % kLayers;
        count = std::min(count + 1, kLayers);
        patchOk = false;
    }

    int   Count() const { return count; }
    float Length() const { return count > 1 ? (float)(count - 1) / (float)kFps : 0.0f; }   // seconds on the tape

    // Where the ship was, `back` seconds before the newest picture
    Vec3 ShipAt(float back) const {
        if (count == 0) return Vec3(0.0f, 0.0f, -10.0f);
        int a, b; float f; Find(back, a, b, f);
        const Vec3& p = meta[a].shipPos; const Vec3& q = meta[b].shipPos;
        return Vec3(p.x + (q.x - p.x) * f, p.y + (q.y - p.y) * f, p.z + (q.z - p.z) * f);
    }

    // Draws the moment `back` seconds before the newest picture over the whole viewport.
    // smear: 0 to 2 (how fast it runs backwards). look: 0 to 1 (the blue rewind look). zoom >= 1 around the NDC point (zx, zy).
    void Draw(float back, float smear, float look, float zoom, float zx, float zy, float alpha = 1.0f) const {
        if (!program || count == 0) return;
        int a, b; float f; Find(back, a, b, f);
        GLboolean depthOn = glIsEnabled(GL_DEPTH_TEST), blendOn = glIsEnabled(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        if (alpha < 0.999f) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
        else glDisable(GL_BLEND);
        glUseProgram(program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, tape);
        glUniform1i(glGetUniformLocation(program, "uTape"), 0);
        glUniform1f(glGetUniformLocation(program, "uA"), (float)a);
        glUniform1f(glGetUniformLocation(program, "uB"), (float)b);
        glUniform1f(glGetUniformLocation(program, "uMix"), f);
        glUniform1f(glGetUniformLocation(program, "uSmear"), smear);
        glUniform1f(glGetUniformLocation(program, "uLook"), look);
        glUniform1f(glGetUniformLocation(program, "uAlpha"), alpha);
        glUniform3f(glGetUniformLocation(program, "uZoom"), zoom, zx * 0.5f + 0.5f, zy * 0.5f + 0.5f);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
        glUseProgram(0);
        if (blendOn) glEnable(GL_BLEND); else glDisable(GL_BLEND);
        if (depthOn) glEnable(GL_DEPTH_TEST);
    }

    ~RewindTape() = default;

private:
    GLuint program = 0, compProgram = 0, vao = 0, fbo = 0, patchTex = 0, tape = 0;
    int    tapeW = 0, tapeH = 0;
    int    count = 0, head = 0;
    float  clock = 0.0f;
    float  patchRect[4] = { 0, 0, 0, 0 };
    bool   patchOk = false;
    std::vector<Meta> meta;

    // The two pictures around `back` seconds ago (a = older, b = newer) and how far between them
    void Find(float back, int& a, int& b, float& f) const {
        const float pos = std::max(0.0f, std::min((float)(count - 1), (float)(count - 1) - back * kFps));   // 0 = oldest
        const int i = (int)std::floor(pos);
        const int j = std::min(i + 1, count - 1);
        f = pos - (float)i;
        const int oldest = (head - count + kLayers) % kLayers;
        a = (oldest + i) % kLayers;
        b = (oldest + j) % kLayers;
    }

    void EnsureTape(int w, int h) {
        int tw = std::min(w, kMaxW);
        int th = std::max(8, (int)std::lround((float)tw * (float)h / (float)w));
        if (tape && tw == tapeW && th == tapeH) return;
        if (tape && std::abs((float)th / tw - (float)tapeH / tapeW) < 0.02f) return;   // same shape: keep it (the pixel looks draw smaller)
        if (tape) glDeleteTextures(1, &tape);
        tapeW = tw; tapeH = th;
        glGenTextures(1, &tape);
        glBindTexture(GL_TEXTURE_2D_ARRAY, tape);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R11F_G11F_B10F, tapeW, tapeH, kLayers, 0, GL_RGB, GL_FLOAT, nullptr);
        SetFilter(GL_TEXTURE_2D_ARRAY);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
        count = 0; head = 0;   // a new shape starts a new tape
    }

    static void SetFilter(GLenum target) {
        glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    static GLuint Build(const char* vs, const char* fs) {
        auto one = [](GLenum type, const char* src) -> GLuint {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &src, nullptr);
            glCompileShader(s);
            GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok) { glDeleteShader(s); return 0; }
            return s;
        };
        GLuint v = one(GL_VERTEX_SHADER, vs), f = one(GL_FRAGMENT_SHADER, fs);
        if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return 0; }
        GLuint p = glCreateProgram();
        glAttachShader(p, v); glAttachShader(p, f);
        glLinkProgram(p);
        glDeleteShader(v); glDeleteShader(f);
        GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) { glDeleteProgram(p); return 0; }
        return p;
    }

    // One big triangle that covers the screen
    static constexpr const char* kVS = R"(#version 450
out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    uv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.0, 1.0);
})";

    // The patch over the ship: only inside its box, soft at the edges
    static constexpr const char* kCompFS = R"(#version 450
in vec2 uv;
out vec4 o;
uniform vec4 uRect;
uniform sampler2D uPatch;
void main() {
    vec2 n = uv * 2.0 - 1.0;
    vec2 q = (n - uRect.xy) / (uRect.zw - uRect.xy);
    if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0) discard;
    float e = min(min(q.x, 1.0 - q.x), min(q.y, 1.0 - q.y));
    o = vec4(texture(uPatch, q).rgb, smoothstep(0.0, 0.22, e));
})";

    // The tape on the screen, with the rewind look
    static constexpr const char* kFS = R"(#version 450
in vec2 uv;
out vec4 o;
uniform sampler2DArray uTape;
uniform float uA, uB, uMix, uSmear, uLook, uAlpha;
uniform vec3 uZoom;   // amount, center (0 to 1)
vec3 at(vec2 p) {
    return mix(texture(uTape, vec3(p, uA)).rgb, texture(uTape, vec3(p, uB)).rgb, uMix);
}
void main() {
    vec2 p = uZoom.yz + (uv - uZoom.yz) / max(uZoom.x, 1.0);
    // the smear: things run backwards, to the left, so each point trails a little to the right
    vec3 c = vec3(0.0);
    float len = 0.045 * uSmear, wsum = 0.0;
    for (int i = 0; i < 9; i++) {
        float k = float(i) / 8.0;
        float w = 1.0 - 0.7 * k;
        c += at(p + vec2(len * k, 0.0)) * w;
        wsum += w;
    }
    c /= wsum;
    // the color split
    float s = 0.004 * uLook;
    c.r = mix(c.r, at(p + vec2(s, 0.0)).r, 0.6 * uLook);
    c.b = mix(c.b, at(p - vec2(s, 0.0)).b, 0.6 * uLook);
    // bluer, and faint scan lines
    c = mix(c, c * vec3(0.72, 0.95, 1.25), 0.4 * uLook);
    float line = step(2.0, mod(gl_FragCoord.y, 3.0));
    c *= 1.0 - 0.16 * uLook * line;
    o = vec4(c, uAlpha);
})";
};

#endif // REWIND_TAPE_H
