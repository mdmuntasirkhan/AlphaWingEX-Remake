#pragma once
// MissileDock.h
// The three missiles shown as real meshes hanging under the ship (they replace the missile bars in the left panel).
//
// What you see:
//   a loaded slot   : the missile mesh, hovering a little
//   a fired slot    : the missile leaves from ITS slot (the scene spawns the real missile at SlotPos). The slot is just empty, nothing is drawn there.
//   a reloading slot: after most of the reload time a new missile appears far away, curves in, speeds up like a magnet and snaps into the slot
//
// The dock does not own any game state. Every frame it reads the missile count and the reload fraction from Bullet.
//
// Usage (SceneMuntasir):
//    missileDock.OnCreate(MeshPath::kPlayerMissile);
//    missileDock.Update(dt, player->GetPosition(), bullet->GetMissileCount(), bullet->GetMaxMissiles(), bullet->GetReloadFraction());
//    missileDock.Render(shader, projectionMatrix, viewMatrix);      // BEFORE player->Render, so the shield glow draws over the missiles
//    bullet->SpawnHoming(MissileDock::SlotPos(slotIndex, player->GetPosition()), ...);   // the missile leaves from its slot
#include "Mesh.h"
#include "Shader.h"
#include "HudAssemble.h"
#include <Matrix.h>
#include <Vector.h>
#include <MMath.h>
#include <glew.h>
#include <cmath>
#include <algorithm>

using namespace MATH;

class MissileDock {
public:
    static constexpr int   kMaxSlots   = 3;
    static constexpr float kScale      = 0.36f;   // the flying missile uses the same size (Bullet::SetMissileScale), so the launch looks the same
    static constexpr float kArriveFrom = 0.65f;   // the new missile shows up after this part of the reload time (0.65 = the last 35 percent)
    static constexpr bool  kSnapFlash  = true;    // a very short white flash when the missile snaps in (false = no flash at all)
    static constexpr float kSnapTime   = 0.18f;   // length of that flash

    // Like a real fighter: all three missiles point forward, side by side, two hang under the wings and one under the belly.
    // The position is from the ship center (x forward, y up, z toward the camera). The wing ones are spread apart in depth and along the ship,
    // so nothing touches and the camera sees three clear missiles.
    struct Slot { float x, y, z, yaw, pitch; };
    static constexpr Slot kSlots[kMaxSlots] = {
        {  0.30f, -0.32f,  0.45f, 0.0f, 0.0f },   // under the near wing, front
        { -0.08f, -0.46f,  0.00f, 0.0f, 0.0f },   // under the belly, lowest
        { -0.46f, -0.34f, -0.45f, 0.0f, 0.0f },   // under the far wing, back
    };

    bool OnCreate(const char* meshFile) {
        mesh = new Mesh(meshFile);
        if (mesh->OnCreate() == false) { delete mesh; mesh = nullptr; return false; }
        return true;
    }
    void OnDestroy() {
        if (mesh) { mesh->OnDestroy(); delete mesh; mesh = nullptr; }
    }

    // Where a slot is in the world (for the real missile to start there). z stays the ship z, because the game plays on one plane.
    static Vec3 SlotPos(int slot, const Vec3& ship) {
        slot = std::max(0, std::min(kMaxSlots - 1, slot));
        return Vec3(ship.x + kSlots[slot].x, ship.y + kSlots[slot].y, ship.z);
    }

    // The forming at the start of the level (see HudAssemble.h): 0 = no missile is there, 1 = all three sit in their slots.
    // Each missile grows out of the middle of the ship into its slot, one after the other.
    void SetAssemble(float p) { assemble = Clamp01(p); }

    // Call once per frame. reload is Bullet::GetReloadFraction (0 to 1, restarts after every missile that comes back).
    void Update(float dt, const Vec3& shipPos, int count, int maxCount, float reload) {
        dt = std::min(dt, 0.05f);
        time += dt;
        ship = shipPos;
        slots = std::max(0, std::min(kMaxSlots, maxCount));
        ready = std::max(0, std::min(slots, count));
        reloadFrac = std::max(0.0f, std::min(1.0f, reload));

        if (!started) { prevReady = ready; started = true; }
        if (ready > prevReady) { for (int i = prevReady; i < ready; i++) snapT[i] = kSnapTime; }      // a missile snapped in
        prevReady = ready;
        for (int i = 0; i < kMaxSlots; i++) {
            snapT[i] = std::max(0.0f, snapT[i] - dt);
        }
    }

    // Draw with the same shader as the ship. Leaves the GL state the way it found it (blend off, depth write on, emissive 0).
    void Render(Shader* shader, const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const {
        if (!mesh) return;
        glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
        glUniformMatrix4fv(shader->GetUniformID("viewMatrix"),       1, GL_FALSE, viewMatrix);

        const bool reloading = (ready < slots);
        const float arrive = reloading ? Clamp01((reloadFrac - kArriveFrom) / (1.0f - kArriveFrom)) : 0.0f;

        // solid missiles first (the loaded ones and the one that is flying in)
        glUniform1f(shader->GetUniformID("emissive"), 0.0f);
        glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 0.0f, 1.0f);   // same yellow as the flying missile
        for (int i = 0; i < slots; i++) {
            if (i < ready) {
                if (assemble < 1.0f) {
                    const float a = Clamp01((assemble - 0.22f * (float)i) / 0.56f);   // slot 0 first, slot 2 lands at the very end
                    if (a <= 0.0f) continue;
                    if (a < 1.0f) {
                        SetModel(shader, ModelGrow(i, HudAssemble::Out(a)));
                        mesh->Render();
                        continue;
                    }
                }
                SetModel(shader, ModelFor(i, 0.0f, 1.0f));
                mesh->Render();
            } else if (i == ready && arrive > 0.0f) {
                const float grow = Smooth(Clamp01(arrive / 0.2f));         // it appears small and grows
                if (grow > 0.01f) {
                    SetModel(shader, ModelFor(i, arrive, grow));
                    mesh->Render();
                }
            }
        }

        // the short white flash when a missile snaps into its slot (additive, no depth write)
        if (kSnapFlash) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glUniform1f(shader->GetUniformID("emissive"), 1.0f);
            for (int i = 0; i < slots; i++) {
                if (snapT[i] <= 0.0f) continue;
                const float k = snapT[i] / kSnapTime;                      // 1 to 0
                glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 0.9f, 0.6f * k);
                SetModel(shader, ModelFor(i, 0.0f, 1.0f + 0.4f * (1.0f - k)));
                mesh->Render();
            }
            glUniform1f(shader->GetUniformID("emissive"), 0.0f);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

private:
    static float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
    static float Smooth(float v)  { return v * v * (3.0f - 2.0f * v); }

    static void SetModel(Shader* shader, const Matrix4& m) {
        glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
    }

    // A missile growing out of the middle of the ship into its slot (the forming at the start of the level). e goes from 0 (inside the ship) to 1.
    Matrix4 ModelGrow(int i, float e) const {
        const Slot& sl = kSlots[i];
        const Vec3 p(ship.x + sl.x * e, ship.y + sl.y * e, ship.z + sl.z * e);
        return MMath::translate(p) *
               MMath::rotate(sl.pitch, Vec3(0.0f, 0.0f, 1.0f)) *
               MMath::rotate(sl.yaw,   Vec3(0.0f, 1.0f, 0.0f)) *
               MMath::scale(kScale * e, kScale * e, kScale * e);
    }

    // The matrix of one slot. arrive is 0 for a missile that sits in its slot, or 0 to 1 for one that is flying in.
    // sizeMul scales the missile (the grow in, and the flash).
    Matrix4 ModelFor(int i, float arrive, float sizeMul) const {
        const Slot& sl = kSlots[i];
        const float bob = 0.02f * std::sin(time * 2.2f + 1.7f * (float)i);        // a slow hover
        Vec3 p(ship.x + sl.x, ship.y + sl.y + bob, ship.z + sl.z);
        float yaw = sl.yaw, spin = 0.0f;
        if (arrive > 0.0f) {
            // the magnet: it starts far away (behind, below, close to the camera) and speeds up as it comes (cubic ease in)
            const float e = arrive * arrive * arrive;
            const float rest = 1.0f - e;
            p.x += -1.7f * rest;
            p.y += -1.0f * rest + std::sin(3.14159265f * e) * 0.30f;               // the curve
            p.z +=  0.9f * rest;
            yaw  = sl.yaw + 60.0f * rest;
            spin = 540.0f * rest;
        }
        return MMath::translate(p) *
               MMath::rotate(sl.pitch, Vec3(0.0f, 0.0f, 1.0f)) *
               MMath::rotate(yaw,      Vec3(0.0f, 1.0f, 0.0f)) *
               MMath::rotate(spin,     Vec3(1.0f, 0.0f, 0.0f)) *
               MMath::scale(kScale * sizeMul, kScale * sizeMul, kScale * sizeMul);
    }

    Mesh*  mesh       = nullptr;
    Vec3   ship       = Vec3(0.0f, 0.0f, 0.0f);
    int    slots      = 3;
    int    ready      = 3;
    int    prevReady  = 3;
    bool   started    = false;
    float  assemble   = 0.0f;     // the fly-in, 0 to 1 (see SetAssemble)
    float  reloadFrac = 0.0f;
    float  time       = 0.0f;
    float  snapT[kMaxSlots] = { 0.0f, 0.0f, 0.0f };
};
