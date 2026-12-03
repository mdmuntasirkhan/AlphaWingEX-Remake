#pragma once
// HudAssemble.h
// The HUD fly-in. When the level starts, none of the HUD is on screen. During the opening hyper jump every piece (each bar,
// the trace, the text boxes, the missiles, the reticle corners) floats in on its own from a different side of the screen,
// drifts a little, then gets pulled onto the ship like a magnet. No spinning. They are all in place before the jump ends.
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
//    HudAssemble::Fly(dl, v0, p, HudAssemble::kHealthFly, screenSize);   // after drawing it
//
// Header only on purpose, so no change to the Visual Studio project is needed.
#include "imgui.h"
#include <cmath>
#include <algorithm>

class HudAssemble {
public:
    // The pieces, in the order they arrive.
    enum Piece { PILOT, TIMER, HEALTH, SHIELD, HEAT, MISSILES, RETICLE, PIECE_COUNT };

    // When each piece starts and how long it takes, in seconds after Begin() at normal speed.
    // The opening jump lasts 6 seconds, so the last piece (the reticle) is in place at 5.4 s.
    struct Slot { float start; float length; };
    static constexpr Slot kSlots[PIECE_COUNT] = {
        { 0.3f, 2.0f },    // PILOT     the box with the pilot name, score and shards (top left)
        { 0.7f, 2.0f },    // TIMER     the level timer (top)
        { 0.9f, 2.6f },    // HEALTH    the health bar over the shield
        { 1.5f, 2.6f },    // SHIELD    the shield bar under the shield, with its electricity
        { 2.1f, 2.4f },    // HEAT      the thermal trace under the ship
        { 2.5f, 2.6f },    // MISSILES  the three missiles under the ship
        { 2.9f, 2.5f },    // RETICLE   the four brackets of the autofocus
    };

    // How a piece comes in. from is where it starts, as a part of the screen size away from its place (-0.5 is half a screen to the left,
    // 0.5 in y is half a screen down). drift is how far in pixels it wobbles sideways while it floats.
    struct FlyLook { float fromX; float fromY; float drift; };
    static constexpr FlyLook kHealthFly = { -0.45f, -0.55f, 40.0f };   // from the top left
    static constexpr FlyLook kShieldFly = {  0.50f,  0.55f, 40.0f };   // from the bottom right
    static constexpr FlyLook kHeatFly   = { -0.55f,  0.45f, 30.0f };   // from the bottom left

    // Start the fly-in from nothing. speed 1 is the opening jump, a bigger number is a quicker one (used after the Q warp).
    void Begin(float speed = 1.0f) {
        started = true;
        timer   = 0.0f;
        rate    = speed;
    }

    // Everything is in place at once (no jump to fly in during).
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

    // The magnet curve: it floats slowly at first, then the pull gets stronger and it snaps into its place. 0 to 1 in, 0 to 1 out.
    static float Magnet(float t) {
        t = Clamp01(t);
        const float s = t * t * (3.0f - 2.0f * t);
        return std::pow(s, 1.35f);
    }

    // Where a piece is, as a distance still to go: 1 at the start, 0 when it is in place.
    static float Rest(float p) { return 1.0f - Magnet(p); }

    // The shift in pixels of a piece with progress p: its straight way in, plus a small sideways wobble that dies down as it arrives.
    static ImVec2 Offset(float p, const FlyLook& look, ImVec2 screen) {
        const float rest = Rest(p);
        const float dx = look.fromX * screen.x;
        const float dy = look.fromY * screen.y;
        const float len = std::sqrt(dx * dx + dy * dy);
        float px = 0.0f, py = 0.0f;                                   // sideways, at a right angle to the way in
        if (len > 1.0f) { px = -dy / len; py = dx / len; }
        const float wob = look.drift * std::sin(p * 9.0f) * rest;
        return ImVec2(dx * rest + px * wob, dy * rest + py * wob);
    }

    // Moves and fades the vertices of the draw list from v0 up to v1 (v1 = -1 means up to the end).
    static void Fly(ImDrawList* dl, int v0, float p, const FlyLook& look, ImVec2 screen, int v1 = -1) {
        if (p >= 1.0f) return;
        const ImVec2 o = Offset(p, look, screen);
        const float a = Clamp01(p * 3.3f);                            // it fades in during the first part of the flight
        const int end = (v1 < 0) ? dl->VtxBuffer.Size : std::min(v1, (int)dl->VtxBuffer.Size);
        for (int i = v0; i < end; i++) {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.pos.x += o.x;
            v.pos.y += o.y;
            v.col    = Scale(v.col, a);
        }
    }

    // Fades every vertex that was added to the draw list after v0 (text and boxes that stay where they are).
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
