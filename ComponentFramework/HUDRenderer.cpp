// AlphaWingEX-Remake
// Brief: HUD, pause menu, and game-over screen drawing — extracted from SceneMuntasir.

#include <algorithm>
#include <cmath>
#include <SDL.h>
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_events.h>
#include "HUDRenderer.h"
#include "imgui.h"
#include "SaveData.h"
#include "SceneSwitcher.h"
#include "GameConstants.h"
#include "Version.h"
#include "Fonts.h"
#include "Player.h"
#include "Bullet.h"
#include "Environment.h"
#include "ShardBeacon.h"
#include "LevelDirector.h"
#include "Asteroid.h"
#include "Bot01.h"
#include "Bot02.h"
#include "Sound.h"
#include "ShieldBars.h"
#include "HudAssemble.h"
#include "FMOD_AudioManager.h"

HUDRenderer::HUDRenderer() :
    ctx{},
    pauseShowSettings{ false },
    pendingResIndex{ SaveData::current.resolutionIndex },
    pendingFullscreen{ SaveData::current.fullscreen },
    pendingVsync{ SaveData::current.vsyncMode },
    pendingTargetFPS{ SaveData::current.targetFPS },
    musicPaused{ false },
    lastHoveredId{ 0 },
    lastHoverTick{ 0 } {
}

HUDRenderer::~HUDRenderer() {
}

void HUDRenderer::Init(const Context& context) {
    ctx = context;
}

// Plays a quiet click when the cursor first moves onto a new ImGui widget.
void HUDRenderer::PlayHoverSound() {
    if (!ctx.uiClickSound || !ctx.hoverStream || !ImGui::IsItemHovered()) return;
    unsigned int id  = ImGui::GetItemID();
    Uint64       now = SDL_GetTicks();
    if (id == lastHoveredId || now - lastHoverTick < 150) return;
    lastHoveredId = id;
    lastHoverTick = now;
    ctx.fmod_manager->PlaySFXEvent("UIClickSound");
}

// HUD
void HUDRenderer::DrawHUD() {
    if (pilotFly <= 0.001f && timerFly <= 0.001f) return;     // the panels have not flown in yet
    const ImVec2 screen = ImGui::GetIO().DisplaySize;

    // Where the HUD grows out of at the start of the level: the middle of the ship
    const ImVec2 shipCenter = shieldValid ? ImVec2(shieldCx, shieldCy) : ImVec2(screen.x * 0.5f, screen.y * 0.5f);

    // Game HUD (always visible)
    ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(318, 350), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.75f);
    ImGui::Begin("##hud", nullptr,
        ImGuiWindowFlags_NoResize   | ImGuiWindowFlags_NoMove        |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar   |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImGui::TextColored(ImVec4(0.6f, 0.8f, 1.0f, 1.0f),
        "PILOT: %s", SaveData::current.profileName.c_str());
    ImGui::Text("SCORE: %-8d   HI: %d", *ctx.score, SaveData::current.highScore);
    ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.1f, 1.0f), "SHARDS: %d", *ctx.shardCount);
    if (showMissileBars) {
        // Missile slots — solid colored bars (green=ready, dark=spent) + vertical reload bar
        ImGui::Text("MISSILES");
        const ImVec2 slotSize(14.0f, 22.0f);
        const float  slotGap  = 3.0f;
        int maxM = ctx.bullet->GetMaxMissiles();
        int curM = ctx.bullet->GetMissileCount();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int mi = 0; mi < maxM; mi++) {
            if (mi > 0) ImGui::SameLine(0.0f, slotGap);
            ImVec2 p = ImGui::GetCursorScreenPos();
            bool  ready = (mi < curM);
            ImU32 fill  = ready ? IM_COL32(55, 210, 80, 255) : IM_COL32(28, 28, 28, 220);
            dl->AddRectFilled(p, ImVec2(p.x + slotSize.x, p.y + slotSize.y), fill, 2.0f);
            dl->AddRect(p, ImVec2(p.x + slotSize.x, p.y + slotSize.y), IM_COL32(160, 160, 160, 200), 2.0f);
            ImGui::Dummy(slotSize);
        }
        // Vertical reload bar — fills from the bottom up while a slot reloads
        if (curM < maxM) {
            ImGui::SameLine(0.0f, slotGap * 2.0f);
            float   frac    = ctx.bullet->GetReloadFraction();
            ImVec2  p       = ImGui::GetCursorScreenPos();
            ImVec2  barSize(7.0f, slotSize.y);
            float   fillH   = barSize.y * frac;
            dl->AddRectFilled(p, ImVec2(p.x + barSize.x, p.y + barSize.y), IM_COL32(28, 28, 28, 220), 2.0f);
            dl->AddRectFilled(ImVec2(p.x, p.y + barSize.y - fillH),
                              ImVec2(p.x + barSize.x, p.y + barSize.y),
                              IM_COL32(255, 165, 30, 230), 2.0f);
            dl->AddRect(p, ImVec2(p.x + barSize.x, p.y + barSize.y), IM_COL32(160, 160, 160, 200), 2.0f);
            ImGui::Dummy(barSize);
        }
    }

    // Lives
    ImGui::Text("LIVES:");
    for (int i = 0; i < ctx.player->GetLives(); i++) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[*]");
    }

    // Health bar — green / yellow / red
    ImGui::Text("HP:");
    float hp = ctx.player->GetHealth() / ctx.player->GetMaxHealth();
    ImVec4 hpCol = hp > 0.6f ? ImVec4(0.0f, 1.0f, 0.0f, 1.0f)
                 : hp > 0.3f ? ImVec4(1.0f, 1.0f, 0.0f, 1.0f)
                             : ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, hpCol);
    ImGui::ProgressBar(hp, ImVec2(-1.0f, 20.0f), "");
    ImGui::PopStyleColor();

    // Heat level bar, cyan (a scene with its own heat gauge turns this off)
    if (showHeatBar) {
        ImGui::Text("HEAT LEVEL:");
        float heat = ctx.player->GetHeatLevel() / 100.0f;
        ImVec4 heatCol = ctx.player->GetHeatLockdown() ? ImVec4(1.0f, 0.3f, 0.3f, 1.0f)
            : ImVec4(0.3, 1.0f, 1.0f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, heatCol);
        ImGui::ProgressBar(heat, ImVec2(-1.0f, 20.0f), "");
        ImGui::PopStyleColor();
    }

    // Three-chunk shield bar matching the three recharge penalty tiers
    {
        float charge = ctx.player->GetShieldChargeFraction();

        if (ctx.player->IsShieldActive()) {
            ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "SHIELD ACTIVE  [E]");
        } else if (ctx.player->IsShieldRecharging()) {
            ImGui::TextColored(ImVec4(0.75f, 0.75f, 0.75f, 1.0f), "SHIELD RECHARGING");
        } else {
            ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "SHIELD READY  [E]");
        }

        ImDrawList* dl   = ImGui::GetWindowDrawList();
        ImVec2      pos  = ImGui::GetCursorScreenPos();
        float       barW = ImGui::GetContentRegionAvail().x;
        const float barH = 12.0f;
        const float gap  = 3.0f;

        // Chunk widths — proportional to their charge range
        float wRed  = barW * 0.10f;
        float wOrg  = barW * 0.10f;
        float wCyan = barW * 0.80f - gap * 2.0f;

        float xRed  = pos.x;
        float xOrg  = xRed  + wRed  + gap;
        float xCyan = xOrg  + wOrg  + gap;
        float y0    = pos.y;
        float y1    = pos.y + barH;

        // Fill fractions — each chunk fills independently for its tier
        float fRed  = charge <= 0.10f ? charge / 0.10f : 1.0f;
        float fOrg  = charge <= 0.10f ? 0.0f : charge <= 0.20f ? (charge - 0.10f) / 0.10f : 1.0f;
        float fCyan = charge <= 0.20f ? 0.0f : (charge - 0.20f) / 0.80f;

        const ImU32 bgCol   = IM_COL32( 25,  25,  45, 210);
        const ImU32 redCol  = IM_COL32(220,  35,  35, 255);
        const ImU32 orgCol  = IM_COL32(255, 140,   0, 255);
        const ImU32 cyanCol = IM_COL32(  0, 185, 255, 255);
        const ImU32 rimCol  = IM_COL32(255, 255, 255,  35);
        const float r       = 2.0f;

        // Red chunk
        dl->AddRectFilled(ImVec2(xRed,  y0), ImVec2(xRed  + wRed,  y1), bgCol,  r);
        if (fRed  > 0.0f) dl->AddRectFilled(ImVec2(xRed,  y0), ImVec2(xRed  + wRed  * fRed,  y1), redCol,  r);
        dl->AddRect(      ImVec2(xRed,  y0), ImVec2(xRed  + wRed,  y1), rimCol, r);

        // Orange chunk
        dl->AddRectFilled(ImVec2(xOrg,  y0), ImVec2(xOrg  + wOrg,  y1), bgCol,  r);
        if (fOrg  > 0.0f) dl->AddRectFilled(ImVec2(xOrg,  y0), ImVec2(xOrg  + wOrg  * fOrg,  y1), orgCol,  r);
        dl->AddRect(      ImVec2(xOrg,  y0), ImVec2(xOrg  + wOrg,  y1), rimCol, r);

        // Cyan chunk
        dl->AddRectFilled(ImVec2(xCyan, y0), ImVec2(xCyan + wCyan, y1), bgCol,  r);
        if (fCyan > 0.0f) dl->AddRectFilled(ImVec2(xCyan, y0), ImVec2(xCyan + wCyan * fCyan, y1), cyanCol, r);
        dl->AddRect(      ImVec2(xCyan, y0), ImVec2(xCyan + wCyan, y1), rimCol, r);

        ImGui::Dummy(ImVec2(barW, barH));
    }

    // Lost shard beacon status
    if (*ctx.beaconTriggerTime > 0.0f && !ctx.shardBeacon->IsActive()) {
        float timeLeft = *ctx.beaconTriggerTime - ctx.levelDirector->GetTime();
        ImGui::TextColored(ImVec4(1.0f, 0.70f, 0.10f, 0.85f),
            "BEACON IN %.0fs  [%d shards]",
            timeLeft, SaveData::current.lostShardCount);
    } else if (ctx.shardBeacon->IsActive()) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.05f, 1.0f),
            ">> RECOVER %d LOST SHARDS", ctx.shardBeacon->GetCount());
    }

    // Warp Drive charge — always visible in HUD
    ImGui::Separator();
    {
        bool  charging = *ctx.Q_Held && !ctx.environment->IsWarpActive();
        float progress = charging ? (*ctx.Q_HoldTimer / 3.0f) : 0.0f;
        float t        = (float)ImGui::GetTime();

        // Label left, hint right-aligned to avoid border clipping
        ImVec4 labelCol = charging
            ? ImVec4(0.4f + progress * 0.6f, 0.7f + progress * 0.3f, 1.0f, 1.0f)
            : ImVec4(0.55f, 0.80f, 1.0f, 0.95f);
        ImGui::TextColored(labelCol, "WARP DRIVE");
        const char* hint = charging ? "release to cancel" : "HOLD Q";
        float hintW = ImGui::CalcTextSize(hint).x;
        ImGui::SameLine(0, 0);
        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - hintW - ImGui::GetStyle().WindowPadding.x);
        ImGui::TextDisabled("%s", hint);

        // Full-width bar
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.04f, 0.04f, 0.12f, 0.95f));
        if (charging) {
            // Charging: dark-blue → bright cyan fill
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram,
                ImVec4(progress * 0.15f, 0.35f + progress * 0.65f, 1.0f, 1.0f));
            ImGui::ProgressBar(progress, ImVec2(-1.0f, 16.0f), "");
            ImGui::PopStyleColor(2);
        } else {
            // Idle: full bar with animated electric-blue → violet gradient
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.05f, 0.08f, 0.18f, 1.0f));
            ImGui::ProgressBar(1.0f, ImVec2(-1.0f, 16.0f), "");
            ImGui::PopStyleColor(2);
            float  pulse = 0.70f + 0.30f * sinf(t * 1.4f);
            int    a     = (int)(248 * pulse);
            ImVec2 bMin  = ImGui::GetItemRectMin();
            ImVec2 bMax  = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddRectFilledMultiColor(
                bMin, bMax,
                IM_COL32(0,   195, 255, a),   // electric blue (left)
                IM_COL32(160,  35, 255, a),   // violet (right)
                IM_COL32(160,  35, 255, a),
                IM_COL32(0,   195, 255, a)
            );
        }
    }

    ImGui::TextDisabled("ESC  Pause");
    if (pilotFly < 1.0f) {
        HudAssemble::OpenClip(ImGui::GetWindowDrawList(), screen);                 // so it is not cut off while it grows
        HudAssemble::Fly(ImGui::GetWindowDrawList(), 0, pilotFly, shipCenter);     // the whole panel, text and bars
    }
    ImGui::End();

    // Level Timer
    {
        float levelSec = ctx.levelDirector->GetTime();
        int   mm       = (int)(levelSec / 60.0f);
        int   ss       = (int)(levelSec) % 60;
        float t        = (float)ImGui::GetTime();

        ImGuiIO& io = ImGui::GetIO();
        // Camera debug sits at cx ± 190 (380 px wide, centered).
        // Pin the timer's right edge 10 px left of that panel's left edge.
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f - 200.0f, 20.0f),
                                ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.05f, 0.13f, 0.90f));
        ImGui::PushStyleColor(ImGuiCol_Border,   ImVec4(0.15f, 0.55f, 1.0f,  0.55f));
        ImGui::Begin("##leveltimer", nullptr,
            ImGuiWindowFlags_NoTitleBar     | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoMove         | ImGuiWindowFlags_NoScrollbar      |
            ImGuiWindowFlags_NoSavedSettings| ImGuiWindowFlags_NoNav            |
            ImGuiWindowFlags_NoBringToFrontOnFocus);

        // Small spaced header — body font (no scaling)
        ImGui::TextDisabled("  L E V E L  ");

        // Large MM:SS — dedicated 32 px raster, crisp at any resolution
        ImGui::PushFont(Fonts::large);
        float colonAlpha = 0.35f + 0.65f * sinf(t * GameConst::kPi);
        ImGui::TextColored(ImVec4(0.15f, 0.88f, 1.0f,  1.0f), "%02d", mm);
        ImGui::SameLine(0, 0);
        ImGui::TextColored(ImVec4(1.0f,  1.0f,  1.0f,  colonAlpha), ":");
        ImGui::SameLine(0, 0);
        ImGui::TextColored(ImVec4(0.65f, 0.25f, 1.0f,  1.0f), "%02d", ss);
        ImGui::PopFont();

        if (timerFly < 1.0f) {
            HudAssemble::OpenClip(ImGui::GetWindowDrawList(), screen);
            HudAssemble::Fly(ImGui::GetWindowDrawList(), 0, timerFly, shipCenter);
        }
        ImGui::End();
        ImGui::PopStyleColor(2);
    }

    // Build Version
    {
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 10.0f, io.DisplaySize.y - 10.0f),
                                ImGuiCond_Always, ImVec2(1.0f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.0f);
        ImGui::Begin("##buildver", nullptr,
            ImGuiWindowFlags_NoTitleBar     | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoMove         | ImGuiWindowFlags_NoScrollbar      |
            ImGuiWindowFlags_NoSavedSettings| ImGuiWindowFlags_NoNav            |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoInputs);

        ImGui::TextDisabled("Alpha Engine  v%d.%d.%d  build %d",
            AppVersion::kMajor, AppVersion::kMinor, AppVersion::kPatch, AppVersion::kBuild);

        ImGui::End();
    }
}

// Pause Menu
void HUDRenderer::DrawPauseMenu() {
    if (!*ctx.gamePaused) return;

    ImGuiIO& io   = ImGui::GetIO();
        float    panW = 380.0f;
        float    panH = pauseShowSettings ? 640.0f : 275.0f;
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(panW, panH), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.92f);
        ImGui::Begin("##pause", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);

        float innerW = ImGui::GetContentRegionAvail().x;
        float btnW   = innerW - 16.0f;
        float btnX   = 8.0f;

        // "PAUSED" — large centred title, same style as title screen
        ImGui::SetWindowFontScale(2.0f);
        ImVec2 tSz = ImGui::CalcTextSize("PAUSED");
        ImGui::SetCursorPosX((innerW - tSz.x) * 0.5f);
        ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "PAUSED");
        ImGui::SetWindowFontScale(1.0f);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (ImGui::Button("RESUME", ImVec2(btnW, 40.0f)))
            *ctx.gamePaused = false;
        PlayHoverSound();

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (ImGui::Button(
                pauseShowSettings ? "SETTINGS  [hide]" : "SETTINGS  [show]",
                ImVec2(btnW, 32.0f))) {
            if (!pauseShowSettings) {
                pendingResIndex   = SaveData::current.resolutionIndex;
                pendingFullscreen = SaveData::current.fullscreen;
                pendingVsync      = SaveData::current.vsyncMode;
                pendingTargetFPS  = SaveData::current.targetFPS;
            }
            pauseShowSettings = !pauseShowSettings;
        }
        PlayHoverSound();

        if (pauseShowSettings) {
            // Audio
            ImGui::Spacing();
            ImGui::SetCursorPosX(btnX);
            ImGui::Text("Music Volume");
            ImGui::SetCursorPosX(btnX);
            ImGui::SetNextItemWidth(btnW);
            if (ImGui::SliderFloat("##music", ctx.musicVolume, 0.0f, 1.0f))
                ctx.fmod_manager->SetBGMVolume(*ctx.musicVolume);

            ImGui::SetCursorPosX(btnX);
            ImGui::Text("SFX Volume");
            ImGui::SetCursorPosX(btnX);
            ImGui::SetNextItemWidth(btnW);
            if (ImGui::SliderFloat("##sfx", ctx.sfxVolume, 0.0f, 1.0f)) {
                ctx.fmod_manager->SetSFXVolume(*ctx.sfxVolume);
                if (ctx.hoverStream) SDL_SetAudioStreamGain(ctx.hoverStream, *ctx.sfxVolume * GameConst::kHoverStreamGain);
            }

            ImGui::SetCursorPosX(btnX);
            if (musicPaused) {
                if (ImGui::Button("Play Music", ImVec2(btnW, 28.0f))) {
                    SDL_ResumeAudioStreamDevice(ctx.bgmPlayer);
                    musicPaused = false;
                }
            } else {
                if (ImGui::Button("Pause Music", ImVec2(btnW, 28.0f))) {
                    SDL_PauseAudioStreamDevice(ctx.bgmPlayer);
                    musicPaused = true;
                }
            }
            PlayHoverSound();

            // Video
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::SetCursorPosX(btnX);
            ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "VIDEO");

            ImGui::SetCursorPosX(btnX);
            ImGui::Text("Resolution");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(btnW - 100.0f);
            ImGui::Combo("##res", &pendingResIndex,
                SaveData::kResolutionLabels, SaveData::kResolutionCount);

            ImGui::SetCursorPosX(btnX);
            ImGui::Checkbox("Fullscreen", &pendingFullscreen);

            ImGui::SetCursorPosX(btnX);
            ImGui::Text("Sync");
            ImGui::SameLine();
            if (ImGui::RadioButton("Adaptive##vs", pendingVsync == -1)) pendingVsync = -1;
            ImGui::SameLine();
            if (ImGui::RadioButton("VSync##vs",    pendingVsync ==  1)) pendingVsync =  1;
            ImGui::SameLine();
            if (ImGui::RadioButton("Off##vs",      pendingVsync ==  0)) pendingVsync =  0;

            // Frame Cap (only meaningful when Sync is Off)
            ImGui::SetCursorPosX(btnX);
            ImGui::Text("Frame Cap");
            ImGui::SameLine();
            {
                static const char* capLabels[] = { "Uncapped", "240 FPS", "144 FPS", "120 FPS", "60 FPS" };
                static const int   capValues[] = { 0, 240, 144, 120, 60 };
                int capIdx = 0;
                for (int ci = 0; ci < 5; ci++) if (capValues[ci] == pendingTargetFPS) { capIdx = ci; break; }
                ImGui::SetNextItemWidth(btnW - 100.0f);
                if (ImGui::Combo("##cap", &capIdx, capLabels, 5))
                    pendingTargetFPS = capValues[capIdx];
            }

            ImGui::Spacing();
            ImGui::SetCursorPosX(btnX);
            if (ImGui::Button("APPLY VIDEO", ImVec2(btnW, 30))) {
                SaveData::current.resolutionIndex = pendingResIndex;
                SaveData::current.fullscreen      = pendingFullscreen;
                SaveData::current.vsyncMode       = pendingVsync;
                SaveData::current.targetFPS       = pendingTargetFPS;
                int w = SaveData::kResolutionW[pendingResIndex];
                int h = SaveData::kResolutionH[pendingResIndex];
                SceneSwitcher::RequestVideo(pendingFullscreen, w, h, pendingVsync);
            }
            PlayHoverSound();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (ImGui::Button("BACK TO TITLE", ImVec2(btnW, 36.0f))) {
            *ctx.gamePaused = false;
            SceneSwitcher::Request(GameScene::GAME);
        }
        PlayHoverSound();

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.50f, 0.10f, 0.10f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(1.00f, 0.20f, 0.20f, 1.0f));
        if (ImGui::Button("QUIT GAME", ImVec2(btnW, 36.0f))) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        ImGui::PopStyleColor(3);

    ImGui::End();
}

// Game Over screen
void HUDRenderer::DrawGameOver() {
    if (!*ctx.gameOver) return;

    ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(400, 220), ImGuiCond_Always);
        ImGui::Begin("##gameover", nullptr,
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove   |
            ImGuiWindowFlags_NoTitleBar);

        ImGui::SetWindowFontScale(2.0f);
        ImVec2 goSz = ImGui::CalcTextSize("GAME OVER");
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - goSz.x) * 0.5f);
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "GAME OVER");
        ImGui::SetWindowFontScale(1.0f);

        ImGui::Spacing();
        ImGui::SetCursorPosX(100);
        ImGui::Text("Final Score: %d", *ctx.score);
        ImGui::Spacing();
        ImGui::Spacing();
        ImGui::SetCursorPosX(50);
        if (ImGui::Button("Try Again", ImVec2(120, 40))) {
            *ctx.gameOver   = false;
            *ctx.score      = 0;
            *ctx.shardCount = 0;
            ctx.clearShards();
            *ctx.autoSaveTimer = 0.0f;
            *ctx.currentPhase  = 1;
            ctx.player->Reset();
            ctx.asteroid->Reset();
            ctx.bot01->Reset();
            ctx.bot02->Reset();
            ctx.levelDirector->Reset();
            if (ctx.resetBoss) ctx.resetBoss();
            *ctx.prevLives = ctx.player->GetLives();
            SaveData::current.lives    = 3;
            SaveData::current.health   = 100.0f;
            SaveData::current.score    = 0;
            SaveData::current.posX     = 0.0f;
            SaveData::current.posY     = 0.0f;
            SaveData::current.waveTime = 0.0f;
            SaveData::current.shardCount = 0;
            SaveData::current.Save();
        }
        PlayHoverSound();
        ImGui::SameLine();
        if (ImGui::Button("Title", ImVec2(70, 40)))
            SceneSwitcher::Request(GameScene::GAME);
        PlayHoverSound();
        ImGui::SameLine();
        if (ImGui::Button("Exit", ImVec2(70, 40))) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        ImGui::End();
}

// Boss health bar at the bottom right of the screen.
// It has the boss name, a dark frame, a red bar, a pale part that drains slowly behind the red part,
// and small marks where the boss changes phase.
void HUDRenderer::DrawBossBar(const char* name, float health, float healthTrail, float phase2At, float phase3At) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float barWidth  = 420.0f;
    const float barHeight = 22.0f;
    const float margin    = 30.0f;

    ImVec2 topLeft(screen.x - margin - barWidth, screen.y - margin - barHeight);
    ImVec2 bottomRight(screen.x - margin, screen.y - margin);

    // the background draw list, so the pause menu windows still draw on top of the bar
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // the name above the bar, on the left
    dl->AddText(ImGui::GetFont(), 24.0f, ImVec2(topLeft.x, topLeft.y - 30.0f), IM_COL32(235, 235, 235, 255), name);

    // dark frame behind everything
    dl->AddRectFilled(topLeft, bottomRight, IM_COL32(25, 8, 8, 220));

    // the pale part shows the health that was just lost, the red part is the health that is left
    if (healthTrail > health) {
        dl->AddRectFilled(topLeft, ImVec2(topLeft.x + barWidth * healthTrail, bottomRight.y), IM_COL32(235, 205, 205, 235));
    }
    dl->AddRectFilled(topLeft, ImVec2(topLeft.x + barWidth * health, bottomRight.y), IM_COL32(205, 30, 35, 255));

    // marks where the phases change
    float x2 = topLeft.x + barWidth * phase2At;
    float x3 = topLeft.x + barWidth * phase3At;
    dl->AddLine(ImVec2(x2, topLeft.y), ImVec2(x2, bottomRight.y), IM_COL32(0, 0, 0, 255), 2.0f);
    dl->AddLine(ImVec2(x3, topLeft.y), ImVec2(x3, bottomRight.y), IM_COL32(0, 0, 0, 255), 2.0f);

    // thin border
    dl->AddRect(topLeft, bottomRight, IM_COL32(170, 170, 170, 220));
}

// The WARNING before the boss: red bars at the top and bottom and big flashing text in the middle.
void HUDRenderer::DrawBossWarning(float seconds) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // flashes about twice a second
    float flash = 0.5f + 0.5f * sinf(seconds * 12.0f);
    int barAlpha = (int)(90.0f + 90.0f * flash);
    int textAlpha = (int)(150.0f + 105.0f * flash);

    // bars at the top and bottom
    float barHeight = screen.y * 0.12f;
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(screen.x, barHeight), IM_COL32(190, 20, 25, barAlpha));
    dl->AddRectFilled(ImVec2(0.0f, screen.y - barHeight), ImVec2(screen.x, screen.y), IM_COL32(190, 20, 25, barAlpha));

    // the text, centered
    const char* title = "WARNING";
    const char* sub = "SPIDER BOSS APPROACHING";
    float titleSize = screen.y * 0.14f;
    float subSize = screen.y * 0.04f;

    ImVec2 titleBox = ImGui::GetFont()->CalcTextSizeA(titleSize, 10000.0f, 0.0f, title);
    ImVec2 subBox = ImGui::GetFont()->CalcTextSizeA(subSize, 10000.0f, 0.0f, sub);
    dl->AddText(ImGui::GetFont(), titleSize,
        ImVec2((screen.x - titleBox.x) * 0.5f, screen.y * 0.5f - titleBox.y), IM_COL32(235, 40, 40, textAlpha), title);
    dl->AddText(ImGui::GetFont(), subSize,
        ImVec2((screen.x - subBox.x) * 0.5f, screen.y * 0.5f + subSize * 0.3f), IM_COL32(240, 240, 240, textAlpha), sub);
}

// The dash lane is a red band from the boss to the left edge of the screen.
// The world is turned into pixels the same way the arena does it: the screen shows 6.99 units above and below the middle.
void HUDRenderer::DrawDashLane(float y, float fromX, float halfHeight, float strength) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    float pixelsPerUnit = screen.y / (2.0f * 6.99f);

    float top = screen.y * 0.5f - (y + halfHeight) * pixelsPerUnit;
    float bottom = screen.y * 0.5f - (y - halfHeight) * pixelsPerUnit;
    float right = screen.x * 0.5f + fromX * pixelsPerUnit;

    int alpha = (int)(255.0f * strength);
    if (alpha > 255) alpha = 255;
    if (alpha < 0) alpha = 0;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddRectFilled(ImVec2(0.0f, top), ImVec2(right, bottom), IM_COL32(255, 40, 30, alpha));

    // bright lines on the edges of the lane
    dl->AddLine(ImVec2(0.0f, top), ImVec2(right, top), IM_COL32(255, 120, 90, alpha + 40 > 255 ? 255 : alpha + 40), 2.0f);
    dl->AddLine(ImVec2(0.0f, bottom), ImVec2(right, bottom), IM_COL32(255, 120, 90, alpha + 40 > 255 ? 255 : alpha + 40), 2.0f);
}

// The foreground draw list is drawn after every window, so this covers the whole game, the HUD too.
void HUDRenderer::DrawFade(float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;

    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0.0f, 0.0f), screen, IM_COL32(0, 0, 0, (int)(255.0f * alpha)));
}

void HUDRenderer::DrawBanner(const char* title, const char* subtitle, float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;

    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    float titleSize = screen.y * 0.08f;
    float subSize = screen.y * 0.035f;
    ImVec2 titleBox = ImGui::GetFont()->CalcTextSizeA(titleSize, 10000.0f, 0.0f, title);
    ImVec2 subBox = ImGui::GetFont()->CalcTextSizeA(subSize, 10000.0f, 0.0f, subtitle);

    dl->AddText(ImGui::GetFont(), titleSize,
        ImVec2((screen.x - titleBox.x) * 0.5f, screen.y * 0.45f - titleBox.y), IM_COL32(235, 235, 235, (int)(255.0f * alpha)), title);
    dl->AddText(ImGui::GetFont(), subSize,
        ImVec2((screen.x - subBox.x) * 0.5f, screen.y * 0.45f + subSize * 0.5f), IM_COL32(150, 220, 235, (int)(255.0f * alpha)), subtitle);
}

// The health and shield bars around the ship (health on top, shield at the bottom). See ShieldBars.h for how they are drawn.
// The size comes from the shield itself, so it follows the ship at every resolution and in full screen.
namespace {
    constexpr float kShieldBulge  = 1.06f;   // the shield bubble reaches toward the camera, so on screen it looks about 6 percent bigger than its x and y radius
}

void HUDRenderer::DrawSurroundingBars()
{
    ImGuiViewport* ImGuiMainViewPort = ImGui::GetMainViewport();
    auto toScreen = [&](const Vec3& w) {
        Vec4 c = ctx.projectionMatrix * ctx.viewMatrix * Vec4(w, 1.0f);
        return ImVec2(ImGuiMainViewPort->Pos.x + (0.5f + 0.5f * c.x / c.w) * ImGuiMainViewPort->Size.x,
                      ImGuiMainViewPort->Pos.y + (0.5f - 0.5f * c.y / c.w) * ImGuiMainViewPort->Size.y);
    };

    const Vec3 shipPos = ctx.player->GetPosition();
    ImVec2 shipPosBaseOnImGuiVP = toScreen(shipPos);

    // Pixels per world unit at the ship, across and up.
    const float pxX = fabsf(toScreen(shipPos + Vec3(1.0f, 0.0f, 0.0f)).x - shipPosBaseOnImGuiVP.x);
    const float pxY = fabsf(toScreen(shipPos + Vec3(0.0f, 1.0f, 0.0f)).y - shipPosBaseOnImGuiVP.y);

    // The shield on the screen: this is what the bars wrap around
    shieldCx = shipPosBaseOnImGuiVP.x;
    shieldCy = shipPosBaseOnImGuiVP.y;
    shieldRx = ctx.player->GetShieldRadiusX() * kShieldBulge * pxX;
    shieldRy = ctx.player->GetShieldRadiusY() * kShieldBulge * pxY;
    shieldValid = true;

    const float health = ctx.player->GetHealth() / ctx.player->GetMaxHealth();
    const float shield = ctx.player->GetShieldChargeFraction();
    const float scale = ImGuiMainViewPort->Size.x / 1480.0f;   // the same demo pixel scale as the other HUD parts

    ShieldBars::Draw(ImGui::GetBackgroundDrawList(), shipPosBaseOnImGuiVP, shieldRx, shieldRy,
                     health, shield, ctx.player->GetHeatLockdown(), scale, &healthEndVtx);
}

// A WARNING at the top of the screen, for one dangerous attack.
void HUDRenderer::DrawAttackWarning(const char* text, float seconds) {
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    float flash = 0.5f + 0.5f * sinf(seconds * 16.0f);
    int alpha = (int)(170.0f + 85.0f * flash);

    const char* title = "WARNING";
    float titleSize = screen.y * 0.07f;
    float textSize = screen.y * 0.032f;
    ImVec2 titleBox = ImGui::GetFont()->CalcTextSizeA(titleSize, 10000.0f, 0.0f, title);
    ImVec2 textBox = ImGui::GetFont()->CalcTextSizeA(textSize, 10000.0f, 0.0f, text);

    float top = screen.y * 0.12f;

    // a dark band behind the text so it reads on any background
    dl->AddRectFilled(ImVec2(0.0f, top - 10.0f), ImVec2(screen.x, top + titleBox.y + textBox.y + 20.0f), IM_COL32(60, 0, 0, (int)(110.0f * (0.5f + 0.5f * flash))));

    dl->AddText(ImGui::GetFont(), titleSize, ImVec2((screen.x - titleBox.x) * 0.5f, top), IM_COL32(235, 40, 40, alpha), title);
    dl->AddText(ImGui::GetFont(), textSize, ImVec2((screen.x - textBox.x) * 0.5f, top + titleBox.y), IM_COL32(240, 240, 240, alpha), text);
}
