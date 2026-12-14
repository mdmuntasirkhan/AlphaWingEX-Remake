#pragma once
#ifndef POWER_CELLS_H
#define POWER_CELLS_H
// PowerCells.h
// The currency you collect (the old "shards"): cyan hex power cells that burst out of a kill and float.
// Every cell has its own magnetic field. Fly inside it and an electric arc locks the cell to the ship and reels it in.
// Pull away too hard before it arrives and the arc snaps: that cell stays behind and you have to come back for it.
// A kill worth 5 or more drops big cells (each worth 5), so the screen does not fill up with small ones.
//
// SceneGame owns one: Spawn on a kill, Update every frame, Render with the mesh shader, and the arcs go to ShotRenderer.
// The count itself stays SceneGame::shardCount (the save file still calls it that).
// Header only, like Particles.h, so the project file does not need a new entry.

#include <Vector.h>
#include <Matrix.h>
#include <MMath.h>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include "Mesh.h"
#include "Shader.h"
#include "MeshPaths.h"

class PowerCells {
public:
    // Tuning (world units and seconds)
    static constexpr float kField      = 1.45f;  // inside this, the arc locks on
    static constexpr float kSnap       = 2.4f;   // a locked cell further than this: the arc snaps
    static constexpr float kPull       = 14.0f;  // how hard a locked cell is reeled in
    static constexpr float kCollect    = 0.3f;   // reaches the ship: collected
    static constexpr float kRelockWait = 0.8f;   // after a snap, a short wait before it can lock again
    static constexpr float kDrift      = 0.25f;  // a free cell never stops completely
    static constexpr float kSmallSize  = 0.42f;  // mesh scale (the hex is about 0.9 wide)
    static constexpr float kBigSize    = 0.72f;
    static constexpr int   kBigValue   = 5;

    struct Cell {
        MATH::Vec3 pos, vel;
        float spin = 0.0f, spinSpeed = 0.0f;  // turns like a coin (around its up axis)
        float age = 0.0f;
        float link = 0.0f;                    // 0 = free, 1 = fully locked (grows when it locks, so the pull builds up)
        float sinceSnap = 99.0f;
        float seed = 0.0f;
        bool  big = false, locked = false;
    };
    struct Arc  { MATH::Vec3 a, b; float strength, seed; };     // cell to ship, while locked
    struct Event { MATH::Vec3 pos; int value; };                // what Update reports

    bool OnCreate() {
        body = new Mesh(MeshPath::kPowerCellBody);
        core = new Mesh(MeshPath::kPowerCellCore);
        const bool ok = body->OnCreate() && core->OnCreate();
        if (!ok) OnDestroy();
        return ok;
    }
    void OnDestroy() {
        if (body) { body->OnDestroy(); delete body; body = nullptr; }
        if (core) { core->OnDestroy(); delete core; core = nullptr; }
        list.clear();
    }
    void Clear() { list.clear(); }
    bool Empty() const { return list.empty(); }
    const std::vector<Cell>& Get() const { return list; }
    int TotalValue() const { int v = 0; for (const Cell& c : list) v += c.big ? kBigValue : 1; return v; }

    // A kill worth `value` cells: big ones first (worth 5 each), the rest small. They burst out and slow down.
    void Spawn(const MATH::Vec3& at, int value) {
        while (value > 0) {
            const bool big = value >= kBigValue;
            Cell c;
            c.big = big;
            c.pos = at;
            const float a = Rand(0.0f, 6.2831853f);
            const float sp = big ? Rand(0.5f, 0.9f) : Rand(1.1f, 1.8f);   // a soft burst, not a throw
            c.vel = MATH::Vec3(std::cos(a) * sp, std::sin(a) * sp, 0.0f);
            c.spin = Rand(0.0f, 360.0f);
            c.spinSpeed = Rand(170.0f, 300.0f) * (std::rand() % 2 ? 1.0f : -1.0f);
            c.seed = Rand(0.0f, 1.0f);
            list.push_back(c);
            value -= big ? kBigValue : 1;
        }
    }

    // dt = world time. Fills collected (cells that reached the ship) and snapped (arcs that broke, for sparks).
    void Update(float dt, const MATH::Vec3& ship, float cullLeft, float cullRight, float cullY,
                std::vector<Event>& collected, std::vector<MATH::Vec3>& snapped) {
        collected.clear(); snapped.clear();
        if (dt <= 0.0f) return;
        for (int i = (int)list.size() - 1; i >= 0; i--) {
            Cell& c = list[i];
            c.age += dt;
            c.spin += c.spinSpeed * dt;
            c.sinceSnap += dt;
            const float dx = ship.x - c.pos.x, dy = ship.y - c.pos.y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (!c.locked && dist < kField && c.age > 0.35f && c.sinceSnap > kRelockWait) c.locked = true;
            if (c.locked && dist > kSnap) {                    // pulled away too hard: the arc breaks
                c.locked = false; c.sinceSnap = 0.0f;
                snapped.push_back(MATH::Vec3((c.pos.x + ship.x) * 0.5f, (c.pos.y + ship.y) * 0.5f, c.pos.z));
            }
            if (c.locked) {
                c.link = std::min(1.0f, c.link + dt * 4.0f);
                if (dist > 0.001f) {
                    const float pull = kPull * (1.0f + c.link) * dt;
                    c.vel.x += dx / dist * pull; c.vel.y += dy / dist * pull;
                }
                const float damp = std::exp(-2.0f * dt);
                c.vel.x *= damp; c.vel.y *= damp;
            } else {
                c.link = std::max(0.0f, c.link - dt * 5.0f);
                const float damp = std::exp(-2.4f * dt);
                c.vel.x *= damp; c.vel.y *= damp;
                const float sp = std::sqrt(c.vel.x * c.vel.x + c.vel.y * c.vel.y);
                if (sp < kDrift) {
                    if (sp > 1e-4f) { c.vel.x *= kDrift / sp; c.vel.y *= kDrift / sp; }
                    else c.vel = MATH::Vec3(-kDrift, 0.0f, 0.0f);
                }
            }
            c.pos.x += c.vel.x * dt;
            c.pos.y += c.vel.y * dt;
            if (c.locked && dist < kCollect) {
                collected.push_back({ c.pos, c.big ? kBigValue : 1 });
                list[i] = list.back(); list.pop_back();
                continue;
            }
            if (c.pos.x < cullLeft || c.pos.x > cullRight || std::fabs(c.pos.y) > cullY) {
                list[i] = list.back(); list.pop_back();
            }
        }
    }

    // The arcs to draw this frame (ShotRenderer draws them with its lightning pass)
    void GetArcs(const MATH::Vec3& ship, std::vector<Arc>& out, float time) const {
        out.clear();
        for (const Cell& c : list)
            if (c.link > 0.02f)
                out.push_back({ c.pos, ship, c.link, std::fmod(c.seed * 17.0f + std::floor(time * 20.0f) * 0.13f, 1.0f) });
    }

    // Body: lit cyan metal. Core: flat bright light (emissive 2), it pulses and gets brighter when the ship is near.
    void Render(Shader* shader, const MATH::Matrix4& projection, const MATH::Matrix4& view, const MATH::Vec3& ship, float time) const {
        using namespace MATH;
        if (list.empty() || !body || !core) return;
        glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projection);
        glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, view);
        const GLint uModel = shader->GetUniformID("modelMatrix"), uColor = shader->GetUniformID("color"), uEmit = shader->GetUniformID("emissive");
        for (const Cell& c : list) {
            const float born = std::min(1.0f, c.age / 0.15f);
            const float s = (c.big ? kBigSize : kSmallSize) * (0.4f + 0.6f * born);
            const Matrix4 m = MMath::translate(c.pos) * MMath::rotate(c.spin, Vec3(0.0f, 1.0f, 0.0f)) *
                              MMath::rotate(-20.0f, Vec3(1.0f, 0.0f, 0.0f)) * MMath::scale(s, s, s);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, m);
            glUniform1f(uEmit, 0.0f);
            glUniform4f(uColor, kBody[0], kBody[1], kBody[2], 1.0f);
            body->Render();
            const float dx = ship.x - c.pos.x, dy = ship.y - c.pos.y;
            const float closeness = std::clamp(1.0f - (std::sqrt(dx * dx + dy * dy) - kField) / 2.5f, 0.0f, 1.0f);
            float k = 0.72f + 0.22f * std::sin(time * 6.0f + c.seed * 20.0f) + 0.15f * closeness + 0.3f * c.link;
            if (c.big) k += 0.15f;
            glUniform1f(uEmit, 2.0f);
            glUniform4f(uColor, std::min(1.0f, kCore[0] * k), std::min(1.0f, kCore[1] * k), std::min(1.0f, kCore[2] * k), 1.0f);
            core->Render();
        }
        glUniform1f(uEmit, 0.0f);
    }

    // The counter icon on the HUD uses the same meshes (HUDRenderer::RenderCounterMeshes)
    Mesh* BodyMesh() const { return body; }
    Mesh* CoreMesh() const { return core; }
    static constexpr float kBody[3] = { 0.05f, 0.70f, 0.90f };
    static constexpr float kCore[3] = { 0.85f, 1.00f, 1.00f };

private:
    std::vector<Cell> list;
    Mesh* body = nullptr;
    Mesh* core = nullptr;
    static float Rand(float a, float b) { return a + (b - a) * (float)(std::rand() % 10001) / 10000.0f; }
};

#endif // POWER_CELLS_H
