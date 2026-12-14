#pragma once
#ifndef DEATH_REWIND_H
#define DEATH_REWIND_H
// DeathRewind.h
// What happens when you lose your last life (with a ship that can break apart, ShipShatter.h):
//
//   BREAK    1.6 s  time slows down (the world runs at 12 percent), the ship breaks into pieces that drift apart and turn.
//                   The camera moves in on the ship a little (a bit of focus, not a big zoom: the lens zooms, IntroPost).
//   REWIND   2.4 s  the last seconds play BACKWARDS (RewindTape.h), faster and faster, with the rewind look. On the way the
//                   ship puts itself back together: the outer pieces come home first, the core last, each one's outline
//                   flashes when it locks in. The camera moves back out to the game view.
//   HANDOFF  0.6 s  the tape runs off its start in a streak; the ship slides to where the flight into the level ends.
//   FLIGHT          the flight into the level plays backwards (TitleShot::BeginRewind): back out through the slipstream.
//                   The level is put back to its start here (you cannot see it).
//   HOLD            it stops just before the jump, everything still moving. RETRY plays the jump forward into the level,
//                   EXIT goes back to the title (the same as the Escape menu).
//
// This class is only the timing and the numbers for each moment, plus the rewind overlay and the RETRY / EXIT menu.
// SceneGame does the drawing and the resets. Header only, so the project file does not need a new entry.

#include <Vector.h>
#include <cmath>
#include <algorithm>
#include "imgui.h"
#include "Theme.h"
#include "RewindTape.h"
#include "ShipShatter.h"

using namespace MATH;

class DeathRewind {
public:
    enum class Phase { OFF, BREAK, REWIND, HANDOFF, FLIGHT, HOLD };
    enum class Choice { NONE, RETRY, EXIT };

    static constexpr float kBreak     = 1.6f;
    static constexpr float kRewind    = 2.4f;
    static constexpr float kHandoff   = 0.6f;
    static constexpr float kBreakWorldSpeed = 0.12f;   // how fast the world runs while the ship breaks
    static constexpr float kFocus     = 0.35f;         // the camera push: 0.35 = things on screen get 35 percent bigger
    static constexpr float kMenuDelay = 0.9f;          // RETRY and EXIT come up this long after the rewind stops

    void Begin(const Vec3& deathPos, float tapeSeconds) {
        phase = Phase::BREAK; t = 0.0f; at = deathPos; tapeLen = tapeSeconds; holdT = 0.0f;
    }
    void Finish() { phase = Phase::OFF; }

    Phase Get()       const { return phase; }
    bool  Active()    const { return phase != Phase::OFF; }
    bool  InBreak()   const { return phase == Phase::BREAK; }
    bool  ShowsTape() const { return phase == Phase::REWIND || phase == Phase::HANDOFF; }
    bool  IsHolding() const { return phase == Phase::HOLD; }
    // the pieces are drawn instead of the ship (in FLIGHT and HOLD the title draws the whole ship)
    bool  ShowsPieces() const { return phase == Phase::BREAK || phase == Phase::REWIND || phase == Phase::HANDOFF; }

    // Moves the clock. flightHolding: the title has reached the point before the jump.
    // Returns true on the frame FLIGHT starts: the scene must put the level back and start the flight backwards.
    bool Tick(float dt, bool flightHolding) {
        t += dt;
        switch (phase) {
        case Phase::BREAK:   if (t >= kBreak)   { phase = Phase::REWIND;  t = 0.0f; } break;
        case Phase::REWIND:  if (t >= kRewind)  { phase = Phase::HANDOFF; t = 0.0f; } break;
        case Phase::HANDOFF: if (t >= kHandoff) { phase = Phase::FLIGHT;  t = 0.0f; return true; } break;
        case Phase::FLIGHT:  if (flightHolding) { phase = Phase::HOLD;    t = 0.0f; } break;
        case Phase::HOLD:    holdT += dt; break;
        default: break;
        }
        return false;
    }

    // ---- the tape
    // how many seconds back from the moment of death the tape is showing
    float TapeBack() const {
        if (phase == Phase::REWIND) { const float u = t / kRewind; return tapeLen * u * u; }   // faster and faster
        return tapeLen;
    }
    float Smear() const {
        if (phase == Phase::REWIND)  { const float u = t / kRewind; return 0.2f + 1.2f * u * u; }
        if (phase == Phase::HANDOFF) return 1.4f + 1.4f * Sm(t / kHandoff);
        return 0.0f;
    }
    // the rewind look (blue, color split, scan lines): 0 to 1
    float Look() const {
        switch (phase) {
        case Phase::REWIND:  return std::min(1.0f, t / 0.6f);
        case Phase::HANDOFF: case Phase::FLIGHT: return 1.0f;
        case Phase::HOLD:    return 1.0f - Sm(t / 0.5f);
        default: return 0.0f;
        }
    }
    // the first moments of the flight: the tape's last picture fades out over the live sky
    float FlightBlend() const { return phase == Phase::FLIGHT ? 1.0f - Sm(t / 0.35f) : 0.0f; }

    // ---- the camera push (a zoom around the ship, put on the projection and on the tape alike)
    float Zoom() const {
        if (phase == Phase::BREAK)  return 1.0f + kFocus * Sm(t / 1.2f);
        if (phase == Phase::REWIND) return 1.0f + kFocus * (1.0f - Sm((t - (kRewind - 0.7f)) / 0.7f));
        return 1.0f;
    }

    // ---- the ship
    Vec3 DeathPos() const { return at; }
    // where the pieces are: at the death, then where the ship was on the tape, then sliding to where the flight ends
    Vec3 ShipPos(const RewindTape& tape, const Vec3& flightEnd) const {
        if (phase == Phase::BREAK) return at;
        const Vec3 p = tape.Count() ? tape.ShipAt(TapeBack()) : at;
        if (phase == Phase::HANDOFF) {
            const float k = Sm(t / kHandoff);
            return Vec3(p.x + (flightEnd.x - p.x) * k, p.y + (flightEnd.y - p.y) * k, p.z + (flightEnd.z - p.z) * k);
        }
        return p;
    }
    float Explode() const { return phase == Phase::BREAK ? Sm(t / 1.4f) * 0.9f : 0.9f; }
    float Tumble()  const {
        if (phase == Phase::BREAK)  return t * 0.35f;
        if (phase == Phase::REWIND) return kBreak * 0.35f - t * 0.3f;
        return 0.0f;
    }
    // the engines and the energy lines: dim while broken, full again once the ship is whole
    float ShipGlow() const {
        if (phase == Phase::BREAK)  return 0.35f * (1.0f - Sm(t / 0.5f)) + 0.2f;
        if (phase == Phase::REWIND) return 0.2f + 0.8f * Sm((t - kRebuildEnd) / 0.3f);
        return 1.0f;
    }
    // home[k]: 0 = loose, 1 = back in place. light[k]: the outline (above 1 = the flash when it locks in)
    void Pieces(const ShipShatter& s, float home[ShipShatter::kPieces], float light[ShipShatter::kPieces]) const {
        constexpr int K = ShipShatter::kPieces;
        for (int j = 0; j < K; j++) {
            const int k = s.HomeOrder(j);
            if (phase == Phase::BREAK) {
                home[k]  = 0.0f;
                light[k] = 0.55f * std::min(1.0f, t / 0.4f);
            } else if (phase == Phase::REWIND) {
                const float t0 = kRebuildStart + (float)j * (kRebuildEnd - kRebuildStart - kLock) / (float)(K - 1);
                home[k] = Sm((t - t0) / kLock);
                const float f = (t - (t0 + kLock)) / 0.12f;
                light[k] = 0.55f * (1.0f - home[k]) + 1.6f * std::exp(-f * f);
            } else {
                home[k] = 1.0f;
                light[k] = 0.0f;
            }
        }
    }

    // ---- ImGui: the rewind overlay, and RETRY / EXIT once it has stopped. shipX, shipY: the ship on the screen (pixels).
    Choice DrawGui(float shipX, float shipY) {
        Choice choice = Choice::NONE;
        const ImGuiIO& io = ImGui::GetIO();
        const float W = io.DisplaySize.x, H = io.DisplaySize.y;
        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        const float k = Look();
        if (k > 0.01f) {
            bg->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), IM_COL32(30, 110, 255, (int)(16.0f * k)));   // a cold tint
            const ImU32 line = IM_COL32(0, 0, 0, (int)(34.0f * k));
            for (float y = 0.0f; y < H; y += 3.0f) bg->AddLine(ImVec2(0, y), ImVec2(W, y), line, 1.0f);
            // the rewind sign (two arrows pointing back), top left, blinking
            const float S = H / 1080.0f;
            const float blink = 0.6f + 0.4f * sinf((float)ImGui::GetTime() * 10.0f);
            const ImU32 c = IM_COL32(190, 230, 255, (int)(230.0f * k * blink));
            for (int i = 0; i < 2; i++) {
                const float x0 = (60.0f + 30.0f * (float)i) * S, y0 = 64.0f * S;
                bg->AddTriangleFilled(ImVec2(x0 + 28 * S, y0 - 16 * S), ImVec2(x0, y0), ImVec2(x0 + 28 * S, y0 + 16 * S), c);
            }
        }
        if (phase == Phase::HOLD) {
            // time snaps back to normal: one soft ring of light out of the ship
            if (holdT < 0.6f) {
                const float u = holdT / 0.6f;
                bg->AddCircle(ImVec2(shipX, shipY), (30.0f + 500.0f * u) * H / 720.0f, IM_COL32(180, 235, 255, (int)(150.0f * (1.0f - u))), 96, 3.0f);
            }
            if (holdT >= kMenuDelay) choice = DrawMenu(Sm((holdT - kMenuDelay) / 0.4f));
        }
        return choice;
    }

private:
    Phase phase = Phase::OFF;
    float t = 0.0f;          // seconds in this phase
    float holdT = 0.0f;      // seconds since it stopped before the jump
    float tapeLen = 0.0f;
    Vec3  at = Vec3(0.0f, 0.0f, -10.0f);
    static constexpr float kRebuildStart = 0.35f, kRebuildEnd = 2.25f, kLock = 0.45f;

    static float Sm(float x) { x = std::max(0.0f, std::min(1.0f, x)); return x * x * (3.0f - 2.0f * x); }

    // The same menu box as the game over screen (Theme.h), so it follows the look that is on. Bottom right, the ship stays free.
    Choice DrawMenu(float alpha) {
        Choice c = Choice::NONE;
        const ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.80f, io.DisplaySize.y * 0.72f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(320.0f, 0.0f), ImVec2(320.0f, io.DisplaySize.y * 0.9f));
        ImGui::SetNextWindowBgAlpha(alpha);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
        Theme::PushWindowStyle();
        ImGui::Begin("##deathrewind", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
        Theme::DecorateWindow();
        Theme::BeginMenu("deathrewind");   // W/S or the arrows move, Enter picks
        if (Theme::Item("RETRY##rw")) c = Choice::RETRY;
        if (Theme::Item("EXIT##rw"))  c = Choice::EXIT;
        Theme::EndMenu();
        ImGui::Spacing();
        Theme::Hint("W/S SELECT   ENTER CONFIRM");
        ImGui::End();
        Theme::PopWindowStyle();
        ImGui::PopStyleVar();
        return c;
    }
};

#endif // DEATH_REWIND_H
