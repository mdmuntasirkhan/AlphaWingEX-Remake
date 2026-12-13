#pragma once
#ifndef SHIP_SHATTER_H
#define SHIP_SHATTER_H
// ShipShatter.h
// A Hangar ship cut into pieces, for the death rewind (DeathRewind.h).
//
// Load() reads the ship's OBJ (and its glow OBJ) once, and cuts it into kPieces pieces that make sense: the triangles are
// grouped by where they are (k-means on their middles), so a piece is a wing tip, a pod, a part of the hull.
// Each piece also gets its outline: the sharp edges and the open edges of its triangles (not every triangle edge).
//
// Draw() draws the pieces with the game shader, each one moved out along its own direction and turned on its own axis:
//   explode  0 = the ship is whole, 1 = the pieces are as far apart as they get
//   tumble   how far the pieces have turned (it goes up while they fly apart, and back down while they come home)
//   home[k]  0 to 1 for each piece: 1 = back in its place (the rewind brings them home one by one)
// DrawEdges() draws the outlines of the loose pieces as thin cyan light, and a flash when a piece locks back in.
//
// Only the Hangar ships (one mesh with its own colors) can be cut for now. Alpha Wing EX is several meshes: later.
// Header only, so the project file does not need a new entry.

#include <glew.h>
#include <Matrix.h>
#include <MMath.h>
#include <Vector.h>
#include <vector>
#include <map>
#include <random>
#include <cmath>
#include <algorithm>
#include <string>
#include "tiny_obj_loader.h"   // the loader itself is built in Mesh.cpp
#include "Shader.h"

using namespace MATH;

class ShipShatter {
public:
    static constexpr int   kPieces = 14;
    static constexpr float kScale  = 0.3f;   // the same size as the player ship

    bool Load(const char* bodyObj, const char* glowObj) {
        Destroy();
        std::vector<Vert> body, glow;
        std::vector<int>  bodyIdx;            // the welded vertex of each corner (for the outlines)
        std::vector<Vec3> welded;
        if (!Read(bodyObj, body, &bodyIdx, &welded)) return false;
        Read(glowObj, glow, nullptr, nullptr);   // no glow is fine

        const int tris = (int)body.size() / 3;
        if (tris < kPieces) return false;

        // the middle of each triangle
        std::vector<Vec3> mid(tris);
        for (int t = 0; t < tris; t++) mid[t] = Avg(body[t * 3].p, body[t * 3 + 1].p, body[t * 3 + 2].p);

        // k-means: start from evenly spread triangles, 25 rounds
        for (int k = 0; k < kPieces; k++) center[k] = mid[(k * tris) / kPieces];
        std::vector<int> label(tris, 0);
        for (int it = 0; it < 25; it++) {
            for (int t = 0; t < tris; t++) label[t] = Nearest(mid[t]);
            Vec3 sum[kPieces]; int n[kPieces] = { 0 };
            for (int k = 0; k < kPieces; k++) sum[k] = Vec3(0.0f, 0.0f, 0.0f);
            for (int t = 0; t < tris; t++) { sum[label[t]] += mid[t]; n[label[t]]++; }
            for (int k = 0; k < kPieces; k++) if (n[k]) center[k] = sum[k] / (float)n[k];
        }

        // the body, sorted by piece, in one buffer
        std::vector<float> data;
        for (int k = 0; k < kPieces; k++) {
            bodyFirst[k] = (int)data.size() / kFloats;
            for (int t = 0; t < tris; t++) if (label[t] == k) for (int c = 0; c < 3; c++) Put(data, body[t * 3 + c]);
            bodyCount[k] = (int)data.size() / kFloats - bodyFirst[k];
        }
        bodyVao = Upload(data, bodyVbo);

        // the glow parts go with the piece they sit on
        data.clear();
        const int gtris = (int)glow.size() / 3;
        std::vector<int> glabel(gtris);
        for (int t = 0; t < gtris; t++) glabel[t] = Nearest(Avg(glow[t * 3].p, glow[t * 3 + 1].p, glow[t * 3 + 2].p));
        for (int k = 0; k < kPieces; k++) {
            glowFirst[k] = (int)data.size() / kFloats;
            for (int t = 0; t < gtris; t++) if (glabel[t] == k) for (int c = 0; c < 3; c++) Put(data, glow[t * 3 + c]);
            glowCount[k] = (int)data.size() / kFloats - glowFirst[k];
        }
        if (!data.empty()) glowVao = Upload(data, glowVbo);

        BuildEdges(body, bodyIdx, welded, label);
        BuildMotion();
        lineProgram = BuildLineProgram();
        return bodyVao != 0;
    }

    void Destroy() {
        if (bodyVao) { glDeleteVertexArrays(1, &bodyVao); glDeleteBuffers(1, &bodyVbo); }
        if (glowVao) { glDeleteVertexArrays(1, &glowVao); glDeleteBuffers(1, &glowVbo); }
        if (edgeVao) { glDeleteVertexArrays(1, &edgeVao); glDeleteBuffers(1, &edgeVbo); }
        if (lineProgram) glDeleteProgram(lineProgram);
        bodyVao = bodyVbo = glowVao = glowVbo = edgeVao = edgeVbo = lineProgram = 0;
    }

    bool Ready() const { return bodyVao != 0; }

    // The pieces in the order they come home in the rewind: the outer ones first, the core last
    int HomeOrder(int j) const { return homeOrder[j]; }

    // The model matrix of one piece. base: the ship's own matrix without its scale (position and turn).
    Matrix4 PieceMatrix(const Matrix4& base, int k, float explode, float tumble, float home) const {
        const float e = explode * (1.0f - home);
        const Vec3 c = center[k];
        const Vec3 d = dir[k] * e;
        return base * MMath::scale(kScale, kScale, kScale) *
               MMath::translate(Vec3(c.x + d.x, c.y + d.y, c.z + d.z)) *
               MMath::rotate(spinSpeed[k] * tumble * (1.0f - home), spinAxis[k]) *
               MMath::translate(Vec3(-c.x, -c.y, -c.z));
    }

    // The game shader must be in use, with its projection and view set. glow: 0 to 1 (the engines and energy lines).
    void Draw(Shader* shader, const Matrix4& base, float explode, float tumble, const float home[kPieces], float glow, float time) const {
        if (!bodyVao) return;
        glUniform1f(shader->GetUniformID("emissive"), 0.0f);
        glUniform1f(shader->GetUniformID("flash"), 0.0f);   // no hit flash left over from something drawn before
        glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 1.0f, 1.0f);
        glBindVertexArray(bodyVao);
        for (int k = 0; k < kPieces; k++) {
            if (!bodyCount[k]) continue;
            const Matrix4 m = PieceMatrix(base, k, explode, tumble, home[k]);
            glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
            glDrawArrays(GL_TRIANGLES, bodyFirst[k], bodyCount[k]);
        }
        if (glowVao && glow > 0.01f) {
            // the same as Player::RenderHangarShip: added on top, depth equal passes, no depth write
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glDepthFunc(GL_LEQUAL);
            glUniform1f(shader->GetUniformID("emissive"), 2.0f);
            const float pulse = 0.80f + 0.12f * sinf(time * 9.0f) + 0.08f * sinf(time * 5.3f);
            glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 1.0f, pulse * glow);
            glBindVertexArray(glowVao);
            for (int k = 0; k < kPieces; k++) {
                if (!glowCount[k]) continue;
                const Matrix4 m = PieceMatrix(base, k, explode, tumble, home[k]);
                glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
                glDrawArrays(GL_TRIANGLES, glowFirst[k], glowCount[k]);
            }
            glUniform1f(shader->GetUniformID("emissive"), 0.0f);
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
        glBindVertexArray(0);
    }

    // The outlines. light[k]: 0 to 1+ for each piece (0 = not drawn). Uses its own small shader; the game shader is put back after.
    void DrawEdges(const Matrix4& projection, const Matrix4& view, const Matrix4& base, float explode, float tumble,
                   const float home[kPieces], const float light[kPieces]) const {
        if (!edgeVao || !lineProgram) return;
        GLint prog = 0; glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        glUseProgram(lineProgram);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        glBindVertexArray(edgeVao);
        const GLint locMvp = glGetUniformLocation(lineProgram, "uMvp");
        const GLint locCol = glGetUniformLocation(lineProgram, "uColor");
        for (int k = 0; k < kPieces; k++) {
            if (!edgeCount[k] || light[k] < 0.01f) continue;
            const Matrix4 mvp = projection * view * PieceMatrix(base, k, explode, tumble, home[k]);
            glUniformMatrix4fv(locMvp, 1, GL_FALSE, mvp);
            const float a = std::min(1.0f, light[k]);
            const float hot = std::max(0.0f, light[k] - 1.0f);   // above 1: the flash goes white and brighter than white (it glows)
            glUniform4f(locCol, (0.35f + 0.9f * hot) * 1.4f, (0.85f + 0.4f * hot) * 1.4f, (1.0f + 0.4f * hot) * 1.4f, a);
            glDrawArrays(GL_LINES, edgeFirst[k], edgeCount[k]);
        }
        glBindVertexArray(0);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUseProgram((GLuint)prog);
    }

    // Where a piece's middle is in the world (for the flash when it locks in)
    Vec3 PieceCenter(const Matrix4& base, int k, float explode, float tumble, float home) const {
        const Matrix4 m = PieceMatrix(base, k, explode, tumble, home);
        return m * center[k];
    }

    ~ShipShatter() = default;

private:
    struct Vert { Vec3 p, n; float u, v; Vec3 c; };
    static constexpr int kFloats = 11;

    Vec3  center[kPieces];
    Vec3  dir[kPieces];         // where each piece flies (mesh units at full explode)
    Vec3  spinAxis[kPieces];
    float spinSpeed[kPieces] = { 0 };
    int   homeOrder[kPieces] = { 0 };
    int   bodyFirst[kPieces] = { 0 }, bodyCount[kPieces] = { 0 };
    int   glowFirst[kPieces] = { 0 }, glowCount[kPieces] = { 0 };
    int   edgeFirst[kPieces] = { 0 }, edgeCount[kPieces] = { 0 };
    GLuint bodyVao = 0, bodyVbo = 0, glowVao = 0, glowVbo = 0, edgeVao = 0, edgeVbo = 0, lineProgram = 0;

    static Vec3 Avg(const Vec3& a, const Vec3& b, const Vec3& c) { return Vec3((a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f, (a.z + b.z + c.z) / 3.0f); }
    static float Dist2(const Vec3& a, const Vec3& b) { const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return x * x + y * y + z * z; }
    static float Len(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

    int Nearest(const Vec3& p) const {
        int best = 0; float bd = 1e30f;
        for (int k = 0; k < kPieces; k++) { const float d = Dist2(p, center[k]); if (d < bd) { bd = d; best = k; } }
        return best;
    }

    static void Put(std::vector<float>& d, const Vert& v) {
        const float f[kFloats] = { v.p.x, v.p.y, v.p.z, v.n.x, v.n.y, v.n.z, v.u, v.v, v.c.x, v.c.y, v.c.z };
        d.insert(d.end(), f, f + kFloats);
    }

    // The same layout as Mesh (position 0, normal 1, uv 2, color 3), so the game shader draws it
    static GLuint Upload(const std::vector<float>& data, GLuint& vbo) {
        GLuint vao = 0;
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
        const GLsizei stride = kFloats * sizeof(float);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(3); glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        return vao;
    }

    static bool Read(const char* file, std::vector<Vert>& out, std::vector<int>* idx, std::vector<Vec3>* welded) {
        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;
        std::string warn, err;
        if (!file || !tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, file)) return false;
        if (welded) {
            welded->resize(attrib.vertices.size() / 3);
            for (size_t i = 0; i < welded->size(); i++)
                (*welded)[i] = Vec3(attrib.vertices[3 * i], attrib.vertices[3 * i + 1], attrib.vertices[3 * i + 2]);
        }
        for (const auto& shape : shapes) {
            for (const auto& ix : shape.mesh.indices) {
                Vert v;
                v.p = Vec3(attrib.vertices[3 * ix.vertex_index], attrib.vertices[3 * ix.vertex_index + 1], attrib.vertices[3 * ix.vertex_index + 2]);
                if (ix.normal_index >= 0) v.n = Vec3(attrib.normals[3 * ix.normal_index], attrib.normals[3 * ix.normal_index + 1], attrib.normals[3 * ix.normal_index + 2]);
                else v.n = Vec3(0.0f, 1.0f, 0.0f);
                v.u = ix.texcoord_index >= 0 ? attrib.texcoords[2 * ix.texcoord_index] : 0.0f;
                v.v = ix.texcoord_index >= 0 ? attrib.texcoords[2 * ix.texcoord_index + 1] : 0.0f;
                v.c = attrib.colors.empty() ? Vec3(1.0f, 1.0f, 1.0f)
                    : Vec3(attrib.colors[3 * ix.vertex_index], attrib.colors[3 * ix.vertex_index + 1], attrib.colors[3 * ix.vertex_index + 2]);
                out.push_back(v);
                if (idx) idx->push_back(ix.vertex_index);
            }
        }
        return !out.empty();
    }

    // The outline of each piece: an edge is kept if only one triangle uses it, or its two triangles meet at a sharp angle
    void BuildEdges(const std::vector<Vert>& body, const std::vector<int>& idx, const std::vector<Vec3>& welded, const std::vector<int>& label) {
        const int tris = (int)body.size() / 3;
        std::vector<Vec3> fn(tris);
        for (int t = 0; t < tris; t++) {
            const Vec3 a = body[t * 3].p, b = body[t * 3 + 1].p, c = body[t * 3 + 2].p;
            const Vec3 u(b.x - a.x, b.y - a.y, b.z - a.z), v(c.x - a.x, c.y - a.y, c.z - a.z);
            Vec3 n(u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x);
            const float l = Len(n);
            fn[t] = l > 1e-9f ? n / l : Vec3(0.0f, 1.0f, 0.0f);
        }
        std::map<std::pair<int, int>, std::vector<int>> edges;
        for (int t = 0; t < tris; t++)
            for (int e = 0; e < 3; e++) {
                int a = idx[t * 3 + e], b = idx[t * 3 + (e + 1) % 3];
                if (a == b) continue;
                if (a > b) std::swap(a, b);
                edges[{ a, b }].push_back(t);
            }
        const float cosSharp = std::cos(32.0f * 3.14159265f / 180.0f);
        std::vector<std::vector<float>> perPiece(kPieces);
        for (const auto& e : edges) {
            const std::vector<int>& ts = e.second;
            const bool keep = ts.size() == 1 ||
                (ts.size() >= 2 && (fn[ts[0]].x * fn[ts[1]].x + fn[ts[0]].y * fn[ts[1]].y + fn[ts[0]].z * fn[ts[1]].z) < cosSharp);
            if (!keep) continue;
            const Vec3& a = welded[e.first.first];
            const Vec3& b = welded[e.first.second];
            std::vector<float>& d = perPiece[label[ts[0]]];
            d.insert(d.end(), { a.x, a.y, a.z, b.x, b.y, b.z });
        }
        std::vector<float> all;
        for (int k = 0; k < kPieces; k++) {
            edgeFirst[k] = (int)all.size() / 3;
            all.insert(all.end(), perPiece[k].begin(), perPiece[k].end());
            edgeCount[k] = (int)all.size() / 3 - edgeFirst[k];
        }
        if (all.empty()) return;
        glGenVertexArrays(1, &edgeVao);
        glBindVertexArray(edgeVao);
        glGenBuffers(1, &edgeVbo);
        glBindBuffer(GL_ARRAY_BUFFER, edgeVbo);
        glBufferData(GL_ARRAY_BUFFER, all.size() * sizeof(float), all.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    // Where each piece flies and how it turns (the same every time: a fixed seed), and the order they come home
    void BuildMotion() {
        std::mt19937 rng(4);
        std::normal_distribution<float> nd(0.0f, 0.35f);
        std::uniform_real_distribution<float> far_(2.2f, 4.0f), spin(40.0f, 120.0f);
        const Vec3 mid(0.0f, 0.3f, 0.0f);
        float dist[kPieces];
        for (int k = 0; k < kPieces; k++) {
            Vec3 d(center[k].x - mid.x, center[k].y - mid.y, center[k].z - mid.z);
            const float l = Len(d) + 1e-3f;
            d = Vec3(d.x / l + nd(rng), d.y / l + nd(rng), d.z / l + nd(rng));
            const float l2 = Len(d) + 1e-6f;
            dir[k] = d * (far_(rng) / l2);
            spinAxis[k] = Vec3(nd(rng), nd(rng) + 0.01f, nd(rng));
            spinSpeed[k] = spin(rng);
            dist[k] = l;
            homeOrder[k] = k;
        }
        std::sort(homeOrder, homeOrder + kPieces, [&](int a, int b) { return dist[a] > dist[b]; });   // outer first
    }

    static GLuint BuildLineProgram() {
        const char* vs = R"(#version 450
layout(location = 0) in vec3 inVertex;
uniform mat4 uMvp;
void main() { gl_Position = uMvp * vec4(inVertex, 1.0); })";
        const char* fs = R"(#version 450
uniform vec4 uColor;
out vec4 o;
void main() { o = uColor; })";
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
};

#endif // SHIP_SHATTER_H
