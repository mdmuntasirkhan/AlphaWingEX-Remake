// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  Everything the SceneGame*.cpp files share: the includes, the FMOD names and the tuning numbers.
//         Only include this from the SceneGame*.cpp files.
#pragma once

#include <glew.h>
#include <iostream>
#include <cstdlib>
#include <cmath>
#include <SDL.h>
#include <SDL3/SDL_events.h>
#include "SceneGame.h"
#include "GameConstants.h"
#include "Version.h"
#include "Fonts.h"
#include "Theme.h"
#include "GraphicsSettings.h"
#include "Level01Script.h"
#include "Level02Script.h"
#include <MMath.h>
#include "Debug.h"
#include "Mesh.h"
#include "Shader.h"
#include "imgui.h"
#include "FMOD_AudioManager.h"

// The opening hyper jump. It starts while the title flies into the game and goes on into the level: one jump, no pause.
constexpr float kOpeningWarpSeconds = 9.0f;     // how long the jump takes to slow down from full speed to normal
constexpr float kOpeningWarpFadeIn  = 0.8f;     // the 2D stars fade in this long when the jump starts, over the fading 3D streaks

// FMOD event names and music pitch settings. Same values as SceneMain.h.
namespace {
    const std::string FxMainBank      = "MainBank";
    const std::string FxMainTheme     = "MainTheme";
    const std::string FxSFXLaser      = "SFXLaser";
    const std::string FxSFXLaserHit   = "SFXLaserHit";
    const std::string FxSFXExplosion  = "SFXExplosion";
    const std::string FxSFXMissileHit = "SFXMissileHit";
    const std::string FxSFXShieldHit  = "SFXShieldHit";
    const std::string FxUIClick       = "UIClickSound";   // HUDRenderer plays this exact name

    constexpr float FxNormalPitch   = 0.5f;
    constexpr float FxHitPitch      = 0.25f;
    constexpr float FxHitDuration   = 0.65f;
    constexpr float FxHitRecovery   = 0.35f;

    // Heat added per action. The ship overheats at 100. The plan for the heat gauge:
    // green 0 to 50 (safe to keep firing), yellow 50 to 80 (careful), red 80 to 100 (about to overheat).
    // Cooling and shield heat are per SECOND now (before they were per frame, so a 144 Hz screen changed the whole feel).
    // Measured with a simulation (cooling 12 per second, shield 18 per second):
    //   hold Space (4.5 per shot): yellow at about 3 s, red at about 5 s, overheat at about 6.5 s
    //   hold the left button (3.5 per shot): yellow at about 5 s, red at about 9 s, overheat at about 11 s
    //   shield on for its whole 13 s: heat climbs to about 78 (red but no overheat), Space plus shield overheats at about 3 s
    //   three missiles in a row: about 24 (before, clicking with no missile left still added heat)
    constexpr float kHeatLaserSpace = 4.5f;    // one laser from Space (was 3.5, before that 10, then 3)
    constexpr float kHeatLaserClick = 3.5f;    // one laser from the left mouse button (was 2.5)
    constexpr float kHeatMissile    = 15.0f;   // one missile (was 10)
    constexpr float kHeatCoolPerSecond   = 12.0f;   // how fast the heat goes down (same as the old 0.2 per frame at 60 fps)
    constexpr float kHeatShieldPerSecond = 18.0f;   // heat the shield adds while it is on (was 15), so it really shows on the gauge
    // How fast the shield comes back, as a multiplier (bigger = shorter wait). Used less than 80 percent, 80 to 90 percent, 90 percent or ran out.
    // With these numbers the wait is about 4 s, 8 to 9 s and 12 s. Before it was about 8 s, 16 to 18 s and 66 s (1.0, 0.5, 0.15).
    constexpr float kRechargeBase = 2.0f;
    constexpr float kRecharge80   = 1.0f;
    constexpr float kRecharge90   = 0.8f;
    constexpr float kShieldLateDrainRate = 0.4f;   // the shield uses itself up at this speed in its last 20 percent (1.0 = normal, 0.4 = 5 s instead of 2 s)

    constexpr float FxPhase1        = 0.0f;
    constexpr float FxPhase2        = 3.0f;
}
