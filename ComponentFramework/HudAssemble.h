#pragma once
// HudAssemble.h
// The HUD forms around the ship. When the level starts, none of the HUD is on screen. During the opening hyper jump every piece
// (each bar, the trace, the missiles, the reticle corners, the text boxes) starts hidden inside the ship, then grows outward
// from it into its own place, one after the other, until the whole HUD is formed. No spinning. They are all in place before the jump ends.
//
// Two small parts:
//   HudAssemble    the timeline. It says how far each piece is (0 = not there, 1 = in place).
//   HudAssemble::Fly / Fade    move and fade whatever was just drawn into an ImGui draw list, so the old drawing code stays as it is.
//
// Usage (SceneGame):
//    hudAssemble.Begin();                                   // the jump starts: everything is hidden, then flies in
//    hudAssemble.Update(dt);                                // every frame
//    float p = hudAssemble.Get(HudAssemble::RING);          // 0 to 1
//    int v0 = dl->VtxBuffer.Size;                           // before drawing the piece
//    ... draw the piece ...
//    HudAssemble::Fly(dl, v0, p, shipCenter);                // after drawing it
//
// Header only on purpose, so no change to the Visual Studio project is needed.
#include "imgui.h"
#include <cmath>
#include <algorithm>

class HudAssemble {
public:
    // The pieces, in the order they form: close to the ship first, the far boxes last.
    enum Piece { HEALTH, SHIELD, HEAT, MISSILES, RETICLE, PILOT, TIMER, PIECE_COUNT };

    // When each piece starts and how long it takes, in seconds after Begin() at normal speed.
    // The last piece is in place at 5.4 s.
    struct Slot { float start; float length; };
    static constexpr Slot kSlots[PIECE_COUNT] = {
        { 0.5f, 1.8f },    // HEALTH    the health bar over the shield
        { 0.9f, 1.8f },    // SHIELD    the shield bar under the shield, with its electricity
        { 1.6f, 1.8f },    // HEAT      the thermal trace under the ship
        { 2.0f, 2.0f },    // MISSILES  the three missiles under the ship
        { 2.8f, 2.0f },    // RETICLE   the four brackets of the autofocus
        { 3.3f, 2.0f },    // PILOT     the box with the pilot name, score and shards (top left)
        { 3.4f, 2.0f },    // TIMER     the level timer (top)
    };

    // Start the forming from nothing. speed 1 is normal, a bigger number is quicker, a smaller one is slower.
    // delay is a wait in seconds before the first piece starts (counted at normal speed).
    void Begin(float speed = 1.0f, float delay = 0.0f) {
        started = true;
        timer   = -delay;
        rate    = speed;
    }

    // Everything is in place at once (no jump to form during).
    void Skip() {
        started = true;
        timer   = kEnd + 1.0f;
        rate    = 1.0f;
    }

    // Hide everything again (Started() is false until the next Begin).
    void Hide() {
        started = false;
        timer   = 0.0f;
        rate    = 1.0f;
    }

    void Update(float dt) {
        if (!started) return;
        timer += std::min(dt, 0.05f) * rate;
    }

    bool Started() const { return started; }
    bool Done()    const { return started && timer >= kEnd; }

    // How far a piece is: 0 = not there yet, 1 = in place. Not started means 0.
    float Get(Piece p) const {
        if (!started) return 0.0f;
        return Clamp01((timer - kSlots[p].start) / kSlots[p].length);
    }

    // The growing curve: it bursts out of the ship fast, goes a tiny bit past its place and settles. 0 to 1 in, about 1.04 at most.
    static float Out(float t) {
        t = Clamp01(t);
        const float c1 = 1.1f, c3 = c1 + 1.0f;
        const float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }

    // Grows and fades in the vertices of the draw list from v0 up to v1 (v1 = -1 means up to the end).
    // They start squeezed into center (the middle of the ship) and spread out to where they were drawn.
    static void Fly(ImDrawList* dl, int v0, float p, ImVec2 center, int v1 = -1) {
        if (p >= 1.0f) return;
        const float s = Out(p);
        const float a = Clamp01(p * 5.0f);                            // it fades in during the first part of the growing
        const int end = (v1 < 0) ? dl->VtxBuffer.Size : std::min(v1, (int)dl->VtxBuffer.Size);
        for (int i = v0; i < end; i++) {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.pos.x = center.x + (v.pos.x - center.x) * s;
            v.pos.y = center.y + (v.pos.y - center.y) * s;
            v.col   = Scale(v.col, a);
        }
    }

    // A window draws inside its own clip box, so a piece that grows out of the ship would be cut off. This opens the box to the whole screen.
    static void OpenClip(ImDrawList* dl, ImVec2 screen) {
        for (int i = 0; i < dl->CmdBuffer.Size; i++) dl->CmdBuffer[i].ClipRect = ImVec4(0.0f, 0.0f, screen.x, screen.y);
    }

    // Fades the vertices of the draw list from v0 on (pieces that stay where they are).
    static void Fade(ImDrawList* dl, int v0, float a) {
        if (a >= 1.0f) return;
        for (int i = v0; i < dl->VtxBuffer.Size; i++) dl->VtxBuffer[i].col = Scale(dl->VtxBuffer[i].col, a);
    }

    static float Clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

private:
    // The alpha of a color times a (0 to 1).
    static ImU32 Scale(ImU32 c, float a) {
        const ImU32 al = (ImU32)((float)((c >> IM_COL32_A_SHIFT) & 0xFF) * Clamp01(a) + 0.5f);
        return (c & ~IM_COL32_A_MASK) | (al << IM_COL32_A_SHIFT);
    }

    // The time the last piece is in place.
    static constexpr float kEnd = 5.4f;

    bool  started = false;
    float timer   = 0.0f;
    float rate    = 1.0f;
};
