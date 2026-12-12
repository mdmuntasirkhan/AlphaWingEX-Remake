// AlphaWingEX-Remake
// Brief: HUD, pause menu, and game-over screen drawing — extracted from SceneMuntasir.

#include <glew.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cfloat>
#include <string>
#include <SDL.h>
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_events.h>
#include "HUDRenderer.h"
#include "imgui.h"
#include "SaveData.h"
#include "AsciiBanner.h"
#include "TermUi.h"
#include "SceneSwitcher.h"
#include "GameConstants.h"
#include "Version.h"
#include "Fonts.h"
#include "Player.h"
#include "Shader.h"
#include <MMath.h>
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
    if (timerFly <= 0.001f) return;     // the timer has not flown in yet
    const ImVec2 screen = ImGui::GetIO().DisplaySize;

    // Where the HUD grows out of at the start of the level: the middle of the ship
    const ImVec2 shipCenter = shieldValid ? ImVec2(shieldCx, shieldCy) : ImVec2(screen.x * 0.5f, screen.y * 0.5f);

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

// ---------------------------------------------------------------------------------------------
// The top-left readouts: no windows. The numbers are ImGui text, the pictures are the real game meshes.
// ---------------------------------------------------------------------------------------------
namespace {
    // Layout, in units of a screen that is 1080 pixels high (it scales with the real height)
    constexpr float kCounterMarginX = 44.0f;     // from the left edge
    constexpr float kCounterMarginY = 30.0f;     // from the top edge
    constexpr float kLifeShipW      = 70.0f;     // width of one life ship
    constexpr float kLifeShipGap    = 16.0f;     // space between the life ships
    constexpr float kRowGap         = 22.0f;     // space between the rows
    constexpr float kNumberSize     = 44.0f;     // text size of the numbers
    constexpr float kIconBox        = 60.0f;     // the room for the shard and the satellite in a row (they sit in the middle of it)
    constexpr int   kLifeSlots      = 3;         // ships drawn (a lost life stays as a dark ship)

    // Sizes of the meshes (measured from the .obj files, the middle of each is moved to the middle of its icon):
    // ship Temp_AlphaWingEX.obj: x -2.57 to 2.3, y -1.08 to 1.47
    constexpr float kShipMeshW = 4.87f, kShipMeshH = 2.55f, kShipMeshCx = -0.13f, kShipMeshCy = 0.2f;
    // shard Temp_AlphaWing_Bullet.obj: about 0.2 in every direction
    constexpr float kShardMeshSize = 0.2f, kShardMeshCx = 0.015f;
    // satellite (the three beacon parts together): y -0.86 to 0.68, x and z within about 1.0 of the middle
    constexpr float kSatMeshH = 1.54f, kSatMeshCy = -0.09f;

    constexpr float Sat01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

    struct Rows {
        float S, x0, iconCx, textX, numSize, lifeCy, shardCy, lostCy;
    };
    Rows MakeRows(float screenH) {
        Rows r;
        r.S = screenH / 1080.0f;
        r.x0 = kCounterMarginX * r.S;
        r.iconCx = r.x0 + kIconBox * 0.5f * r.S;
        r.textX = r.x0 + (kIconBox + 14.0f) * r.S;
        r.numSize = kNumberSize * r.S;
        const float lifeHalfH = kLifeShipW * (kShipMeshH / kShipMeshW) * 0.5f;
        r.lifeCy  = (kCounterMarginY + lifeHalfH) * r.S;
        r.shardCy = r.lifeCy + (lifeHalfH + kRowGap + kNumberSize * 0.5f) * r.S;
        r.lostCy  = r.shardCy + (kNumberSize + 14.0f) * r.S;
        return r;
    }
}

bool HUDRenderer::LostShards(int& lost) const {
    const bool beaconOn = ctx.shardBeacon && ctx.shardBeacon->IsActive();
    const bool pending  = ctx.beaconTriggerTime && *ctx.beaconTriggerTime > 0.0f && !beaconOn;
    if (!beaconOn && !pending) return false;
    lost = beaconOn ? ctx.shardBeacon->GetCount() : SaveData::current.lostShardCount;
    return true;
}

void HUDRenderer::DrawCounters(float p) {
    if (p <= 0.001f) return;
    const ImGuiIO& io = ImGui::GetIO();
    const Rows R = MakeRows(io.DisplaySize.y);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = Fonts::large ? Fonts::large : ImGui::GetFont();
    const ImVec2 shipCenter = shieldValid ? ImVec2(shieldCx, shieldCy) : ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
    const int v0 = dl->VtxBuffer.Size;

    auto number = [&](int value, ImU32 col, float cy) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", value);
        const ImVec2 pos(R.textX, cy - R.numSize * 0.5f);
        dl->AddText(font, R.numSize, ImVec2(pos.x + 2.0f * R.S, pos.y + 2.0f * R.S), IM_COL32(0, 0, 0, 160), buf);   // a soft shadow so it reads on any background
        dl->AddText(font, R.numSize, pos, col, buf);
    };

    number(ctx.shardCount ? *ctx.shardCount : 0, IM_COL32(255, 217, 60, 255), R.shardCy);
    int lost = 0;
    if (LostShards(lost)) number(lost, IM_COL32(255, 150, 50, 255), R.lostCy);

    HudAssemble::Fly(dl, v0, p, shipCenter);     // the numbers grow out of the ship with the rest of the HUD
}

void HUDRenderer::RenderCounterMeshes(Shader* shader, Mesh* shardMesh, float p, float time) const {
    if (!ctx.player || !shader || p <= 0.001f) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    if (W <= 0.0f || H <= 0.0f) return;
    const Rows R = MakeRows(H);
    const ImVec2 shipCenter = shieldValid ? ImVec2(shieldCx, shieldCy) : ImVec2(W * 0.5f, H * 0.5f);

    // A flat view of the screen in pixels (x to the right, y up), so a mesh can be put at an exact spot on the screen
    using namespace MATH;
    const Matrix4 proj = MMath::scale(2.0f / W, 2.0f / H, -0.02f) * MMath::translate(-W * 0.5f, -H * 0.5f, 0.0f);
    const Matrix4 view;                                                      // identity

    glClear(GL_DEPTH_BUFFER_BIT);                                            // the meshes are on top of the world
    glEnable(GL_DEPTH_TEST);
    glUniform3f(shader->GetUniformID("lightPos"), W * 0.3f, H + 300.0f, 500.0f);   // light from above and the front, for these meshes
    glUniform3f(shader->GetUniformID("viewPos"),  W * 0.5f, H * 0.5f, 800.0f);

    // Each piece grows out of the middle of the player ship, one after the other: k is how far it is (0 to 1, a little over at the end)
    auto place = [&](int index, float targetX, float targetY, float& px, float& py, float& k, float& fade) {
        const float a = Sat01((p - 0.08f * (float)index) / 0.6f);
        k = HudAssemble::Out(a);
        fade = Sat01(a * 5.0f);
        px = shipCenter.x + (targetX - shipCenter.x) * k;
        py = shipCenter.y + (targetY - shipCenter.y) * k;
        return a > 0.001f;
    };

    // The lives: the real ship, side view as in the game. A lost life is a dark ship.
    const int lives = ctx.player->GetLives();
    const int slots = std::max(kLifeSlots, lives);
    for (int i = 0; i < slots; i++) {
        float px, py, k, fade;
        const float tx = R.x0 + (kLifeShipW * 0.5f + (float)i * (kLifeShipW + kLifeShipGap)) * R.S;
        if (!place(i, tx, R.lifeCy, px, py, k, fade)) continue;
        const float sc = (kLifeShipW * R.S / kShipMeshW) * k;
        const Matrix4 model = MMath::translate(px, H - py, 0.0f) * MMath::scale(sc, sc, sc) * MMath::translate(-kShipMeshCx, -kShipMeshCy, 0.0f);
        ctx.player->RenderLifeIcon(shader, proj, view, model, ((i < lives) ? 1.0f : 0.16f) * fade);
    }

    // The shards: the same mesh and look as the shards in the level (gold, glowing, turning)
    if (shardMesh) {
        float px, py, k, fade;
        if (place(kLifeSlots, R.iconCx, R.shardCy, px, py, k, fade)) {
            const float sc = (36.0f * R.S / kShardMeshSize) * k;
            const Matrix4 model = MMath::translate(px, H - py, 0.0f) * MMath::rotate(time * 120.0f, Vec3(0.0f, 0.0f, 1.0f)) *
                                  MMath::scale(sc, sc, sc) * MMath::translate(-kShardMeshCx, 0.0f, 0.0f);
            glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, proj);
            glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, view);
            glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, model);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glUniform1f(shader->GetUniformID("emissive"), 1.0f);
            glUniform4f(shader->GetUniformID("color"), 1.0f, 0.85f, 0.1f, 0.9f * fade);
            shardMesh->Render();
            glUniform1f(shader->GetUniformID("emissive"), 0.0f);
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }
    }

    // The lost shards: the real satellite beacon (slowly turning, with its glow), only while shards are lost
    int lost = 0;
    if (ctx.shardBeacon && LostShards(lost)) {
        float px, py, k, fade;
        if (place(kLifeSlots + 1, R.iconCx, R.lostCy, px, py, k, fade)) {
            const float sc = (44.0f * R.S / kSatMeshH) * k;
            const Matrix4 model = MMath::translate(px, H - py, 0.0f) * MMath::rotate(time * 28.0f, Vec3(0.0f, 1.0f, 0.0f)) *
                                  MMath::scale(sc, sc, sc) * MMath::translate(0.0f, -kSatMeshCy, 0.0f);
            ctx.shardBeacon->RenderAt(shader, proj, view, model, time, fade);
        }
    }
}

// Pause Menu
void HUDRenderer::DrawPauseMenu() {
    if (!*ctx.gamePaused) return;

    ImGuiIO& io   = ImGui::GetIO();
        float    panW = 380.0f;
        float    panH = pauseShowSettings ? 640.0f : 275.0f;
        if (Fonts::IsAscii()) panH += 50.0f;   // the ASCII art title is taller
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(panW, panH), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.92f);
        TermUi::PushStyle();   // ASCII look: the terminal screen (nothing in the other looks)
        ImGui::Begin("##pause", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);

        float innerW = ImGui::GetContentRegionAvail().x;
        float btnW   = innerW - 16.0f;
        float btnX   = 8.0f;

        // "PAUSED" — large centred title, same style as title screen
        if (Fonts::IsAscii() && Fonts::body) {
            // ASCII look: the title as ASCII art, then an empty box of the same size so the buttons go under it
            const float s = 16.0f;
            const ImVec2 bs = AsciiBanner::Size(Fonts::body, "PAUSED", s);
            const ImVec2 top = ImGui::GetCursorScreenPos();
            AsciiBanner::Draw(ImGui::GetWindowDrawList(), Fonts::body, s, ImVec2(top.x + innerW * 0.5f, top.y),
                              "PAUSED", IM_COL32(0, 217, 255, 255), ImGui::GetTime());
            ImGui::Dummy(ImVec2(innerW, bs.y));
        } else {
            ImGui::SetWindowFontScale(2.0f);
            ImVec2 tSz = ImGui::CalcTextSize("PAUSED");
            ImGui::SetCursorPosX((innerW - tSz.x) * 0.5f);
            ImGui::TextColored(ImVec4(0.0f, 0.85f, 1.0f, 1.0f), "PAUSED");
            ImGui::SetWindowFontScale(1.0f);
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (TermUi::Button("RESUME", ImVec2(btnW, 40.0f)))
            *ctx.gamePaused = false;
        PlayHoverSound();

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (TermUi::Button(
                TermUi::On() ? (pauseShowSettings ? "SETTINGS -##set" : "SETTINGS +##set") : (pauseShowSettings ? "SETTINGS  [hide]" : "SETTINGS  [show]"),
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
                if (TermUi::Button(TermUi::On() ? "PLAY MUSIC##pm" : "Play Music", ImVec2(btnW, 28.0f))) {
                    SDL_ResumeAudioStreamDevice(ctx.bgmPlayer);
                    musicPaused = false;
                }
            } else {
                if (TermUi::Button(TermUi::On() ? "PAUSE MUSIC##pm" : "Pause Music", ImVec2(btnW, 28.0f))) {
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
            if (TermUi::Button("APPLY VIDEO", ImVec2(btnW, 30))) {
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
        if (TermUi::Button("BACK TO TITLE", ImVec2(btnW, 36.0f))) {
            *ctx.gamePaused = false;
            SceneSwitcher::Request(GameScene::GAME);
        }
        PlayHoverSound();

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.50f, 0.10f, 0.10f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(1.00f, 0.20f, 0.20f, 1.0f));
        if (TermUi::Button("QUIT GAME", ImVec2(btnW, 36.0f))) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        ImGui::PopStyleColor(3);

    ImGui::End();
    TermUi::PopStyle();
}

// Game Over screen
void HUDRenderer::DrawGameOver() {
    if (!*ctx.gameOver) return;

    ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        // the ASCII art title needs a wider and taller window
        ImGui::SetNextWindowSize(Fonts::IsAscii() ? ImVec2(480, 280) : ImVec2(400, 220), ImGuiCond_Always);
        TermUi::PushStyle();
        ImGui::Begin("##gameover", nullptr,
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove   |
            ImGuiWindowFlags_NoTitleBar);

        if (Fonts::IsAscii() && Fonts::body) {
            const float s = 16.0f;
            const float availW = ImGui::GetContentRegionAvail().x;
            const ImVec2 bs = AsciiBanner::Size(Fonts::body, "GAME OVER", s);
            const ImVec2 top = ImGui::GetCursorScreenPos();
            AsciiBanner::Draw(ImGui::GetWindowDrawList(), Fonts::body, s, ImVec2(top.x + availW * 0.5f, top.y),
                              "GAME OVER", IM_COL32(255, 40, 40, 255), ImGui::GetTime());
            ImGui::Dummy(ImVec2(availW, bs.y));
        } else {
            ImGui::SetWindowFontScale(2.0f);
            ImVec2 goSz = ImGui::CalcTextSize("GAME OVER");
            ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - goSz.x) * 0.5f);
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "GAME OVER");
            ImGui::SetWindowFontScale(1.0f);
        }

        ImGui::Spacing();
        ImGui::SetCursorPosX(100);
        ImGui::Text("Final Score: %d", *ctx.score);
        ImGui::Spacing();
        ImGui::Spacing();
        ImGui::SetCursorPosX(50);
        if (TermUi::Button(TermUi::On() ? "TRY AGAIN##go" : "Try Again", ImVec2(TermUi::On() ? 150.0f : 120.0f, 40))) {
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
        if (TermUi::Button(TermUi::On() ? "TITLE##go" : "Title", ImVec2(TermUi::On() ? 110.0f : 70.0f, 40)))
            SceneSwitcher::Request(GameScene::GAME);
        PlayHoverSound();
        ImGui::SameLine();
        if (TermUi::Button(TermUi::On() ? "EXIT##go" : "Exit", ImVec2(TermUi::On() ? 100.0f : 70.0f, 40))) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        ImGui::End();
        TermUi::PopStyle();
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

    if (TermUi::On() && Fonts::body) {
        // ASCII look: one line of text, "SPIDER BOSS  [#####::....]  PHASE 2". ':' is the health that was just lost.
        const int cells = 36;
        std::string bar(cells, '.');
        const int hp = (int)std::lround(std::max(0.0f, std::min(1.0f, health)) * cells);
        const int tr = (int)std::lround(std::max(0.0f, std::min(1.0f, healthTrail)) * cells);
        for (int i = 0; i < cells; i++) bar[i] = i < hp ? '#' : (i < tr ? ':' : '.');
        const int p2 = (int)std::lround(phase2At * cells), p3 = (int)std::lround(phase3At * cells);
        if (p2 > hp && p2 < cells) bar[p2] = '|';   // the phase marks show where the bar is empty
        if (p3 > hp && p3 < cells) bar[p3] = '|';
        const int phase = health > phase2At ? 1 : (health > phase3At ? 2 : 3);
        char line[160];
        std::snprintf(line, sizeof(line), "%s  [%s]  PHASE %d", name, bar.c_str(), phase);
        const float size = 24.0f;
        const ImVec2 ts = Fonts::body->CalcTextSizeA(size, FLT_MAX, 0.0f, line);
        dl->AddText(Fonts::body, size, ImVec2(screen.x - margin - ts.x, screen.y - margin - ts.y), IM_COL32(255, 80, 80, 255), line);
        return;
    }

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
    if (TermUi::On() && Fonts::body) {
        // ASCII look: WARNING as ASCII art, then the line types itself out like the ship computer
        const ImVec2 bs = AsciiBanner::Size(Fonts::body, title, 32.0f);
        AsciiBanner::Draw(dl, Fonts::body, 32.0f, ImVec2(screen.x * 0.5f, screen.y * 0.5f - bs.y), title, IM_COL32(235, 40, 40, textAlpha), ImGui::GetTime());
        const std::string typed = "> " + TermUi::Typed(sub, TypedSeconds(0, sub));
        const float size = 32.0f;
        const ImVec2 ts = Fonts::body->CalcTextSizeA(size, FLT_MAX, 0.0f, ("> " + std::string(sub) + "_").c_str());
        dl->AddText(Fonts::body, size, ImVec2((screen.x - ts.x) * 0.5f, screen.y * 0.5f + size * 0.4f), IM_COL32(240, 240, 240, 255), typed.c_str());
        return;
    }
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

    if (TermUi::On() && Fonts::body) {
        // ASCII look: the title as ASCII art (smaller if it does not fit), the subtitle types itself out
        float s = 32.0f;
        const float w = AsciiBanner::Size(Fonts::body, title, s).x;
        if (w > screen.x * 0.9f) s = std::max(8.0f, std::floor(s * screen.x * 0.9f / w));
        const ImVec2 bs = AsciiBanner::Size(Fonts::body, title, s);
        AsciiBanner::Draw(dl, Fonts::body, s, ImVec2(screen.x * 0.5f, screen.y * 0.45f - bs.y), title,
                          IM_COL32(235, 235, 235, (int)(255.0f * alpha)), ImGui::GetTime());
        const std::string typed = "> " + TermUi::Typed(subtitle, TypedSeconds(0, title));
        const float size = 32.0f;
        const ImVec2 ts = Fonts::body->CalcTextSizeA(size, FLT_MAX, 0.0f, ("> " + std::string(subtitle) + "_").c_str());
        dl->AddText(Fonts::body, size, ImVec2((screen.x - ts.x) * 0.5f, screen.y * 0.45f + size * 0.5f),
                    IM_COL32(150, 220, 235, (int)(255.0f * alpha)), typed.c_str());
        return;
    }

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

    if (Fonts::IsAscii())   // ASCII look: the same curves as one thin row of letters
        ShieldBars::DrawAscii(ImGui::GetBackgroundDrawList(), Fonts::body, shipPosBaseOnImGuiVP, shieldRx, shieldRy,
                              health, shield, ctx.player->GetHeatLockdown(), &healthEndVtx);
    else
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
    if (TermUi::On() && Fonts::body) {
        // ASCII look: one typed line at the top, flashing, on a dark band
        const float size = 32.0f;
        const float top = screen.y * 0.12f;
        const std::string full = std::string("> WARNING: ") + text;
        const std::string typed = "> WARNING: " + TermUi::Typed(text, TypedSeconds(1, text));
        const ImVec2 ts = Fonts::body->CalcTextSizeA(size, FLT_MAX, 0.0f, (full + "_").c_str());
        dl->AddRectFilled(ImVec2(0.0f, top - 10.0f), ImVec2(screen.x, top + ts.y + 10.0f), IM_COL32(60, 0, 0, (int)(110.0f * (0.5f + 0.5f * flash))));
        dl->AddText(Fonts::body, size, ImVec2((screen.x - ts.x) * 0.5f, top), IM_COL32(255, 70, 60, alpha), typed.c_str());
        return;
    }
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

// ASCII look: how long the text in this slot has been typing. A new text (or the same text after it was gone
// for a moment) starts again from the first letter.
double HUDRenderer::TypedSeconds(int slot, const char* key) {
    const double now = ImGui::GetTime();
    if (typedKey[slot] != key || now - typedLastSeen[slot] > 0.5) {
        typedKey[slot] = key;
        typedStart[slot] = now;
    }
    typedLastSeen[slot] = now;
    return now - typedStart[slot];
}
