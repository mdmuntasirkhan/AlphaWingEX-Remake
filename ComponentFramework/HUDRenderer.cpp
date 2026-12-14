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
#include "Theme.h"
#include "GraphicsSettings.h"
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
#include "PowerCells.h"
#include "LevelDirector.h"
#include "Asteroid.h"
#include "Bot01.h"
#include "Bot02.h"
#include "Bot03.h"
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
    // power cell PowerCell_Body.obj: a hex about 0.9 wide (PowerCells.h)
    constexpr float kCellMeshSize = 0.9f;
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

    // the power cells: cyan like the cells, and the number jumps a little when a cell lands on it
    const int cells = cellShown >= 0 ? cellShown : (ctx.shardCount ? *ctx.shardCount : 0);
    {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", cells);
        const float size = R.numSize * (1.0f + 0.18f * cellPop);
        const ImVec2 pos(R.textX, R.shardCy - size * 0.5f);
        const int g = (int)(225.0f + 30.0f * cellPop), b = 255;
        dl->AddText(font, size, ImVec2(pos.x + 2.0f * R.S, pos.y + 2.0f * R.S), IM_COL32(0, 0, 0, 160), buf);
        dl->AddText(font, size, pos, IM_COL32((int)(110.0f + 145.0f * cellPop), g, b, 255), buf);
    }
    int lost = 0;
    if (LostShards(lost)) number(lost, IM_COL32(255, 150, 50, 255), R.lostCy);

    HudAssemble::Fly(dl, v0, p, shipCenter);     // the numbers grow out of the ship with the rest of the HUD
}

void HUDRenderer::GetCellIconPos(float& x, float& y) const {
    const Rows R = MakeRows(ImGui::GetIO().DisplaySize.y);
    x = R.iconCx; y = R.shardCy;
}

void HUDRenderer::RenderCounterMeshes(Shader* shader, Mesh* cellBody, Mesh* cellCore, float p, float time) const {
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

    // The power cells: the same meshes and colors as the cells in the level (PowerCells.h). It rocks gently instead of
    // spinning (a full turn would show its thin edge), and it pops when a collected cell lands on it.
    if (cellBody && cellCore) {
        float px, py, k, fade;
        if (place(kLifeSlots, R.iconCx, R.shardCy, px, py, k, fade)) {
            const float sc = (40.0f * R.S / kCellMeshSize) * k * (1.0f + 0.3f * cellPop);
            const Matrix4 model = MMath::translate(px, H - py, 0.0f) * MMath::rotate(28.0f * sinf(time * 1.6f), Vec3(0.0f, 1.0f, 0.0f)) *
                                  MMath::rotate(-15.0f, Vec3(1.0f, 0.0f, 0.0f)) * MMath::scale(sc, sc, sc);
            glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, proj);
            glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, view);
            glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, model);
            const bool faded = fade < 0.99f;
            if (faded) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
            glUniform1f(shader->GetUniformID("emissive"), 0.0f);
            glUniform4f(shader->GetUniformID("color"), PowerCells::kBody[0], PowerCells::kBody[1], PowerCells::kBody[2], fade);
            cellBody->Render();
            const float glow = 0.8f + 0.2f * cellPop;
            glUniform1f(shader->GetUniformID("emissive"), 2.0f);
            glUniform4f(shader->GetUniformID("color"), PowerCells::kCore[0] * glow, PowerCells::kCore[1] * glow, PowerCells::kCore[2] * glow, fade);
            cellCore->Render();
            glUniform1f(shader->GetUniformID("emissive"), 0.0f);
            if (faded) glDisable(GL_BLEND);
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
    static float pauseFooterH = 0.0f;   // height of the bottom part, measured every frame (one pause menu in the game)
    if (!*ctx.gamePaused) return;

    ImGuiIO& io   = ImGui::GetIO();
        // Every look has its own pause menu (Theme.h). The window is as tall as what is in it.
        // Its width follows the menu text (like the title Settings page), so the values fit in every look and every
        // resolution (the ASCII letters are wide), and it is never narrower than the PAUSED title of the look that is on.
        // [Muntasir, Dec 12: was a fixed 540, the ASCII look cut "1920 x 1080", "VSync" and "Medium"]
        const float S    = Theme::MenuTextSize();
        const float padX = 30.0f;   // Theme::PushWindowStyle
        ImFont* hintF = Fonts::medium ? Fonts::medium : ImGui::GetFont();   // the hint line at the bottom (Theme::Hint), with SYS> in ASCII
        const char* hintText = Theme::Current() == Theme::ASCII ? "SYS> W/S SELECT   ENTER CONFIRM   ESC BACK" : "W/S SELECT   ENTER CONFIRM   ESC BACK";
        const float hintW = hintF->CalcTextSizeA(hintF->LegacySize, FLT_MAX, 0.0f, hintText).x;
        const float gfxW = Gfx::NeededWidth(Fonts::medium ? Fonts::medium : ImGui::GetFont(), S) + 2.0f * padX + ImGui::GetStyle().ScrollbarSize;   // the Graphics Sky row
        float panW = std::max({ 540.0f, S * 26.0f, Theme::TitleWidth("PAUSED") + 2.0f * padX + 12.0f, hintW + 2.0f * padX + 4.0f, gfxW });
        panW = std::min(panW, io.DisplaySize.x * 0.95f);
        const float maxH = io.DisplaySize.y * 0.95f;
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(panW, 0.0f), ImVec2(panW, maxH));
        Theme::PushWindowStyle();
        ImGui::Begin("##pause", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
        Theme::DecorateWindow();

        float innerW = ImGui::GetContentRegionAvail().x;
        float btnW   = innerW;
        float btnX   = ImGui::GetCursorPosX();

        Theme::Title("PAUSED");
        Theme::BeginMenu("pause");   // W/S or the arrows move, Enter picks

        ImGui::SetCursorPosX(btnX);
        if (Theme::Item("RESUME", ImVec2(btnW, 40.0f)))
            *ctx.gamePaused = false;
        PlayHoverSound();

        // (the look is not in this menu: it has its own key, P, always on screen in the bottom left)

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (Theme::Item(
                pauseShowSettings ? "SETTINGS  -##set" : "SETTINGS  +##set",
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
            // The settings sit in their own area. If the screen is too short for all of it, only this area scrolls,
            // so BACK TO TITLE and QUIT GAME under it always stay on screen.
            const ImGuiStyle& st = ImGui::GetStyle();
            ImFont* hintFont = Fonts::medium ? Fonts::medium : ImGui::GetFont();
            // the part under the settings (BACK TO TITLE, QUIT GAME, the hint) as it was really drawn last frame (a guess on the first frame)
            const float footerH = pauseFooterH > 0.0f ? pauseFooterH : 36.0f * 2.0f + st.ItemSpacing.y * 7.0f + hintFont->LegacySize + st.WindowPadding.y + 8.0f;
            const float roomH   = std::max(80.0f, maxH - ImGui::GetCursorPosY() - footerH);
            ImGui::SetCursorPosX(btnX);
            ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, roomH));
            ImGui::BeginChild("##pauseSettings", ImVec2(btnW, 0.0f), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoBackground);
            const float bx = ImGui::GetCursorPosX();            // inside the area (it has no padding of its own)
            const float bw = ImGui::GetContentRegionAvail().x;  // narrower by the scroll bar when there is one

            ImFont* settingsFont = Fonts::medium ? Fonts::medium : ImGui::GetFont();   // bigger than the default font, easy to read
            ImGui::PushFont(settingsFont, S);
            Theme::PushMenuSpacing();
            // Audio
            ImGui::Spacing();
            ImGui::SetCursorPosX(bx);
            ImGui::Text("Music Volume");
            ImGui::SetCursorPosX(bx);
            ImGui::SetNextItemWidth(bw);
            if (ImGui::SliderFloat("##music", ctx.musicVolume, 0.0f, 1.0f))
                ctx.fmod_manager->SetBGMVolume(*ctx.musicVolume);

            ImGui::SetCursorPosX(bx);
            ImGui::Text("SFX Volume");
            ImGui::SetCursorPosX(bx);
            ImGui::SetNextItemWidth(bw);
            if (ImGui::SliderFloat("##sfx", ctx.sfxVolume, 0.0f, 1.0f)) {
                ctx.fmod_manager->SetSFXVolume(*ctx.sfxVolume);
                if (ctx.hoverStream) SDL_SetAudioStreamGain(ctx.hoverStream, *ctx.sfxVolume * GameConst::kHoverStreamGain);
            }

            ImGui::SetCursorPosX(bx);
            if (musicPaused) {
                if (Theme::Item("PLAY MUSIC##pm", ImVec2(bw, 28.0f))) {
                    SDL_ResumeAudioStreamDevice(ctx.bgmPlayer);
                    musicPaused = false;
                }
            } else {
                if (Theme::Item("PAUSE MUSIC##pm", ImVec2(bw, 28.0f))) {
                    SDL_PauseAudioStreamDevice(ctx.bgmPlayer);
                    musicPaused = true;
                }
            }
            PlayHoverSound();

            // Video: one column of labels, the boxes start after the longest label and end at the right edge
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::SetCursorPosX(bx);
            ImGui::TextColored(Theme::V(Theme::Pal().accent), "VIDEO");

            const float labelEnd = bx + std::max(ImGui::CalcTextSize("Resolution").x, ImGui::CalcTextSize("Frame Cap").x)
                                 + st.ItemSpacing.x * 2.0f;
            const float boxW = std::max(80.0f, bx + bw - labelEnd);

            ImGui::SetCursorPosX(bx);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Resolution");
            ImGui::SameLine(labelEnd);
            ImGui::SetNextItemWidth(boxW);
            ImGui::Combo("##res", &pendingResIndex,
                SaveData::kResolutionLabels, SaveData::kResolutionCount);

            ImGui::SetCursorPosX(bx);
            ImGui::Checkbox("Fullscreen", &pendingFullscreen);

            ImGui::SetCursorPosX(bx);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Sync");
            ImGui::SameLine(labelEnd);
            if (ImGui::RadioButton("Adaptive##vs", pendingVsync == -1)) pendingVsync = -1;
            ImGui::SameLine();
            if (ImGui::RadioButton("VSync##vs",    pendingVsync ==  1)) pendingVsync =  1;
            ImGui::SameLine();
            if (ImGui::RadioButton("Off##vs",      pendingVsync ==  0)) pendingVsync =  0;

            // Frame Cap (only meaningful when Sync is Off)
            ImGui::SetCursorPosX(bx);
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Frame Cap");
            ImGui::SameLine(labelEnd);
            {
                static const char* capLabels[] = { "Uncapped", "240 FPS", "144 FPS", "120 FPS", "60 FPS" };
                static const int   capValues[] = { 0, 240, 144, 120, 60 };
                int capIdx = 0;
                for (int ci = 0; ci < 5; ci++) if (capValues[ci] == pendingTargetFPS) { capIdx = ci; break; }
                ImGui::SetNextItemWidth(boxW);
                if (ImGui::Combo("##cap", &capIdx, capLabels, 5))
                    pendingTargetFPS = capValues[capIdx];
            }

            ImGui::Spacing();
            ImGui::SetCursorPosX(bx);
            if (Theme::Item("APPLY VIDEO", ImVec2(bw, 30))) {
                SaveData::current.resolutionIndex = pendingResIndex;
                SaveData::current.fullscreen      = pendingFullscreen;
                SaveData::current.vsyncMode       = pendingVsync;
                SaveData::current.targetFPS       = pendingTargetFPS;
                int w = SaveData::kResolutionW[pendingResIndex];
                int h = SaveData::kResolutionH[pendingResIndex];
                SceneSwitcher::RequestVideo(pendingFullscreen, w, h, pendingVsync);
            }
            PlayHoverSound();

            // Graphics (shared with the title Settings page): changes show at once, saved right away
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            if (Gfx::Draw(bx, bw, Theme::Pal().accent)) SaveData::current.SaveMachineSettings();
            Theme::PopMenuSpacing();
            ImGui::PopFont();
            ImGui::EndChild();
        }

        const float footerTop = ImGui::GetCursorPosY();   // measured, so the settings area above leaves exactly this much room
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        if (Theme::Item("BACK TO TITLE", ImVec2(btnW, 36.0f))) {
            *ctx.gamePaused = false;
            SceneSwitcher::Request(GameScene::GAME);
        }
        PlayHoverSound();

        ImGui::Spacing();

        ImGui::SetCursorPosX(btnX);
        ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.50f, 0.10f, 0.10f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(1.00f, 0.20f, 0.20f, 1.0f));
        if (Theme::Item("QUIT GAME", ImVec2(btnW, 36.0f))) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        ImGui::PopStyleColor(3);
        Theme::EndMenu();

        ImGui::Spacing();
        Theme::Hint("W/S SELECT   ENTER CONFIRM   ESC BACK");
        pauseFooterH = ImGui::GetCursorPosY() - footerTop + ImGui::GetStyle().WindowPadding.y;

    ImGui::End();
    Theme::PopWindowStyle();
}

// Game Over screen
void HUDRenderer::DrawGameOver() {
    if (!*ctx.gameOver) return;

    ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(
            ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        // Every look has its own game over window (Theme.h), as tall as what is in it
        ImGui::SetNextWindowSizeConstraints(ImVec2(560.0f, 0.0f), ImVec2(560.0f, io.DisplaySize.y * 0.95f));
        Theme::PushWindowStyle();
        ImGui::Begin("##gameover", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
        Theme::DecorateWindow();
        Theme::Title("GAME OVER");
        {
            ImFont* f = Fonts::medium ? Fonts::medium : ImGui::GetFont();
            ImGui::PushFont(f, f->LegacySize);
            ImGui::Text("FINAL SCORE  %d", *ctx.score);
            ImGui::PopFont();
        }
        ImGui::Spacing();
        Theme::BeginMenu("gameover");   // W/S or the arrows move, Enter picks
        if (Theme::Item("TRY AGAIN##go")) {
            if (ctx.retryRun) {
                ctx.retryRun();
            } else {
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
                if(ctx.bot03) ctx.bot03->Reset();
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
                SaveData::current.startingUpgrade = -1;
                SaveData::current.Save();
            }
        }
        PlayHoverSound();
        if (Theme::Item("BACK TO TITLE##go"))
            SceneSwitcher::Request(GameScene::GAME);
        PlayHoverSound();
        if (Theme::Item("EXIT##go")) {
            SDL_Event e{}; e.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&e);
        }
        PlayHoverSound();
        Theme::EndMenu();
        ImGui::Spacing();
        Theme::Hint("W/S SELECT   ENTER CONFIRM");
        ImGui::End();
        Theme::PopWindowStyle();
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

void HUDRenderer::resetUpgradeMenu() {
    upgradeMenuTime = 0.0f;
    selectedUpgrade = UpgradeTree::Upgrade::MAX_HP;
}

bool HUDRenderer::DrawUpgradeMenu() {
    if (!ctx.upgradeTree || !ctx.shardCount || !ctx.tryPurchaseUpgrade) return true;

    const UpgradeTree &upgradeTree = *ctx.upgradeTree;
    const int shardCount = *ctx.shardCount;
    bool closeRequested = false;

    constexpr float duration = 0.22f;
    using Upgrade = UpgradeTree::Upgrade;
    constexpr int upgradeCount = static_cast<int>(Upgrade::COUNT);
    constexpr int maxColumns = 4;
    constexpr int pipsPerRow = 5;
    
    upgradeMenuTime = std::min(upgradeMenuTime + ImGui::GetIO().DeltaTime, duration);
    const bool ready = upgradeMenuTime >= duration;
    const float remaining = 1.0f - upgradeMenuTime / duration;
    const float progress = 1.0f - remaining * remaining * remaining;
    const float scale = 0.40f + 0.60f * progress;
    
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float themeTextSize = Theme::MenuTextSize();
    const float menuTextSize = Theme::Current() == Theme::SMOOTH
        ? std::clamp(themeTextSize * 1.4f, 26.0f, 46.0f)
        : std::clamp(themeTextSize + 16.0f, 32.0f, 48.0f);
    const float width = std::min(std::max(1120.0f, menuTextSize * 32.0f), viewport->WorkSize.x * 0.94f);
    const float height = std::min(760.0f, viewport->WorkSize.y * 0.94f);
    ImGui::GetBackgroundDrawList()->AddRectFilled(
        viewport->Pos, ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
        IM_COL32(0, 0, 0, static_cast<int>(160.0f * progress)));
    ImGui::SetNextWindowPos(viewport->GetWorkCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width * scale, height * scale));
    Theme::PushWindowStyle();
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, progress);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f * scale, 18.0f * scale));
    ImGui::PushFont(Fonts::body, menuTextSize * scale);
    
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (!ready)
        flags |= ImGuiWindowFlags_NoInputs;
    
    if (ImGui::Begin("##Upgrades", nullptr, flags)) {
        Theme::DecorateWindow();
        const auto& palette = Theme::Pal();
        ImDrawList* panelDraw = ImGui::GetWindowDrawList();
        const ImVec2 header = ImGui::GetCursorScreenPos();
        const float contentWidth = ImGui::GetContentRegionAvail().x;
        const float closeSize = 42.0f * scale;
        const float gap = 11.0f * scale;
        const float titleWidth = std::max(1.0f, contentWidth - 2.0f * (closeSize + gap));
        const float titleHeight = Theme::Header(panelDraw, header.x + contentWidth * 0.5f,
            header.y, "UPGRADES", progress, titleWidth, 50.0f * scale);
        
        ImGui::SetCursorScreenPos(ImVec2(header.x + contentWidth - closeSize, header.y));
        const bool closeClicked = ready && 
            ImGui::InvisibleButton("Close upgrade menu##corner", ImVec2(closeSize, closeSize));
        
        if (!ready)
            ImGui::Dummy(ImVec2(closeSize, closeSize));
        const bool closeHot = ready && ImGui::IsItemHovered();
        const ImVec2 closeMin = ImGui::GetItemRectMin();
        const ImVec2 closeMax = ImGui::GetItemRectMax();
        panelDraw->AddRectFilled(closeMin, closeMax,
            Theme::Fade(closeHot ? palette.selBg : palette.bg, progress));
        panelDraw->AddRect(closeMin, closeMax,
            Theme::Fade(closeHot ? palette.accent : palette.border, progress));
        const float inset = closeSize * 0.30f;
        const ImU32 crossColor = Theme::Fade(closeHot ? palette.selText : palette.text, progress);
        panelDraw->AddLine(ImVec2(closeMin.x + inset, closeMin.y + inset),
            ImVec2(closeMax.x - inset, closeMax.y - inset), crossColor, 2.0f * scale);
        panelDraw->AddLine(ImVec2(closeMin.x + inset, closeMax.y - inset),
            ImVec2(closeMax.x - inset, closeMin.y + inset), crossColor, 2.0f * scale);
        if (ready)
            ImGui::SetItemTooltip("Continue warp  [Esc]");
        
        const auto centerText = [](const char* text) {
            const float room = ImGui::GetContentRegionAvail().x;
            const float textWidth = ImGui::CalcTextSize(text).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (room - textWidth) * 0.5f));
        };
        ImGui::SetCursorScreenPos(ImVec2(header.x, header.y + std::max(titleHeight, closeSize) + gap));
        char shardLabel[40];
        std::snprintf(shardLabel, sizeof(shardLabel), "Shards: %d", shardCount);
        centerText(shardLabel);
        ImGui::TextUnformatted(shardLabel);
        ImGui::Separator();

        ImFont* font = ImGui::GetFont();
        const float fontSize = ImGui::GetFontSize();
        const float padding = 12.0f * scale;
        const float availableWidth = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize;
        const float minCardWidth = std::max(210.0f * scale, 8.5f * fontSize);
        const int columns = std::clamp(static_cast<int>((availableWidth + gap) / (minCardWidth + gap)), 1, maxColumns);
        const float cardWidth = std::clamp((availableWidth - (columns - 1) * gap) / columns,
            1.0f, minCardWidth + 40.0f * scale);
        const float labelWidth = std::max(1.0f, cardWidth - 2.0f * padding);

        // Measure and draw with the same line breaks so the pips always clear the longest name.
        const auto cardLabel = [font, fontSize, labelWidth](const std::string& name,
            ImDrawList* draw = nullptr, ImVec2 top = ImVec2(), ImU32 color = 0) {
            const char* line = name.c_str();
            const char* end = line + name.size();
            float height = 0.0f;
            while (line < end) {
                const char* next = font->CalcWordWrapPosition(fontSize, line, end, labelWidth);
                const char* lineEnd = next;
                while (lineEnd > line && lineEnd[-1] == ' ')
                    --lineEnd;
                if (draw && lineEnd > line) {
                    const float width = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, line, lineEnd).x;
                    draw->AddText(font, fontSize, ImVec2(top.x - width * 0.5f, top.y + height),
                        color, line, lineEnd);
                }
                height += fontSize;
                line = next;
                while (line < end && *line == ' ')
                    ++line;
            }
            return height;
        };

        const float pipSize = 10.0f * scale;
        const float pipStep = 15.0f * scale;
        int maxLevels = 0;
        float labelHeight = fontSize;
        for (int index = 0; index < upgradeCount; ++index) {
            const auto& node = upgradeTree.getNode(static_cast<Upgrade>(index));
            maxLevels = std::max(maxLevels, node.maxLevel);
            labelHeight = std::max(labelHeight, cardLabel(node.name));
        }
        const int levelRows = (maxLevels + pipsPerRow - 1) / pipsPerRow;
        const float cardHeight = 2.0f * padding + labelHeight + fontSize + 10.0f * scale + levelRows * pipStep;
        
        const float actionHeight = std::max(ImGui::GetFrameHeight(), 1.5f * fontSize);
        const float footerHeight = 2.0f * ImGui::GetTextLineHeightWithSpacing() +
            actionHeight + 2.0f * ImGui::GetStyle().ItemSpacing.y + gap;
        const float gridHeight = std::max(1.0f, ImGui::GetContentRegionAvail().y - footerHeight);
        if (ImGui::BeginChild("##upgrade_grid", ImVec2(0.0f, gridHeight))) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const auto color = [progress](ImU32 rgba, float opacity = 1.0f) {
                return Theme::Fade(rgba, progress * opacity);
            };
            
            for (int first = 0; first < upgradeCount; first += columns) {
                const int inRow = std::min(columns, upgradeCount - first);
                const float rowWidth = inRow * cardWidth + (inRow - 1) * gap;
                const ImVec2 rowStart = ImGui::GetCursorScreenPos();
                const float left = rowStart.x + std::max(0.0f, (ImGui::GetContentRegionAvail().x - rowWidth) * 0.5f);
                
                for (int cell = 0; cell < inRow; ++cell) {
                    const int index = first + cell;
                    const auto id = static_cast<Upgrade>(index);
                    const auto& node = upgradeTree.getNode(id);
                    const ImVec2 lo(left + cell * (cardWidth + gap), rowStart.y);
                    const ImVec2 hi(lo.x + cardWidth, lo.y + cardHeight);
                    ImGui::SetCursorScreenPos(lo);
                    ImGui::PushID(index);
                    const bool clicked = ImGui::InvisibleButton("##card", ImVec2(cardWidth, cardHeight));
                    if (ready && clicked)
                        selectedUpgrade = id;
                    const bool highlighted = selectedUpgrade == id || ImGui::IsItemHovered();
                    ImGui::PopID();
                    
                    const float rounding = Theme::Current() == Theme::SMOOTH ? 4.0f * scale : 0.0f;
                    draw->AddRectFilled(lo, hi,
                        highlighted ? color(palette.selBg, 0.34f) : color(palette.accent, 0.07f),
                        rounding);
                    draw->AddRect(lo, hi, color(highlighted ? palette.accent : palette.border),
                        rounding, 0, (highlighted ? 2.0f : 1.0f) * scale);
                    draw->PushClipRect(lo, hi, true);
                    const float cardCenter = (lo.x + hi.x) * 0.5f;
                    cardLabel(node.name, draw, ImVec2(cardCenter, lo.y + padding), color(palette.text));
                    
                    const float pipTop = lo.y + padding + labelHeight + 6.0f * scale;
                    for (int level = 0; level < node.maxLevel; ++level) {
                        const int row = level / pipsPerRow;
                        const int inPipRow = std::min(pipsPerRow, node.maxLevel - row * pipsPerRow);
                        const float rowWidth = (inPipRow - 1) * pipStep + pipSize;
                        const ImVec2 pip(cardCenter - rowWidth * 0.5f + level % pipsPerRow * pipStep,
                            pipTop + row * pipStep);
                        const ImVec2 pipEnd(pip.x + pipSize, pip.y + pipSize);
                        if (level < node.currentLevel)
                             draw->AddRectFilled(pip, pipEnd, color(palette.accent));
                        else
                             draw->AddRect(pip, pipEnd, color(palette.border));
                        
                    }
                    
                    char status[40];
                    if (node.currentLevel >= node.maxLevel)
                        std::snprintf(status, sizeof(status), "MAX LEVEL");
                    else
                        std::snprintf(status, sizeof(status), "%d shards", ctx.upgradeTree->getCurrentCost(id));
                    const float statusWidth = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, status).x;
                    draw->AddText(font, fontSize, ImVec2(cardCenter - statusWidth * 0.5f, hi.y - padding - fontSize),
                        color(palette.text), status);
                    draw->PopClipRect();
                    
                }
                
                ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + cardHeight));
                ImGui::Dummy(ImVec2(1.0f, gap));
                
            }
            
        }
        ImGui::EndChild();
        ImGui::Separator();
        
        const auto& node = upgradeTree.getNode(selectedUpgrade);
        const int cost = upgradeTree.getCurrentCost(selectedUpgrade);
        const bool maxed = node.currentLevel >= node.maxLevel;
        const bool unlocked = upgradeTree.canUnlock(selectedUpgrade);
        const bool canBuy = !maxed && unlocked && shardCount >= cost;
        char selectedLabel[96];
        std::snprintf(selectedLabel, sizeof(selectedLabel), "%s  %d/%d",
            node.name.c_str(), node.currentLevel, node.maxLevel);
        centerText(selectedLabel);
        ImGui::TextUnformatted(selectedLabel);

        const char* status = nullptr;
        if (maxed)
            status = "MAX LEVEL";
        else if (!unlocked)
            status = "LOCKED";
        else if (shardCount < cost)
            status = "NOT ENOUGH SHARDS";

        if (status) {
            centerText(status);
            ImGui::TextDisabled("%s", status);
        } else {
            ImGui::Dummy(ImVec2(0.0f, fontSize));
        }
        
        const float actionSpacing = ImGui::GetStyle().ItemSpacing.x;
        const float actionWidth = std::max(1.0f, (ImGui::GetContentRegionAvail().x - actionSpacing) * 0.5f);
        const ImVec2 actionSize(actionWidth, actionHeight);
        ImGui::BeginDisabled(!ready || !canBuy);
        const bool buyClicked = ImGui::InvisibleButton("Upgrade##confirm", actionSize);
        Theme::DrawItem(panelDraw, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), "UPGRADE",
            ImGui::IsItemHovered(), progress, !ready || !canBuy, fontSize);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("Upgrade  [Enter]");
        
        ImGui::SameLine();
        const bool returnClicked = ImGui::InvisibleButton("Resume warp##upgrade", actionSize);
        Theme::DrawItem(panelDraw, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), "RETURN",
            ImGui::IsItemHovered(), progress, false, fontSize);
        ImGui::SetItemTooltip("Continue warp  [Esc]");

        closeRequested = closeClicked || returnClicked;
        if (!closeRequested && ready && canBuy && (buyClicked || ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
            ctx.tryPurchaseUpgrade(selectedUpgrade);
        
    }
    ImGui::End();
    
    ImGui::PopFont();
    ImGui::PopStyleVar(2);
    Theme::PopWindowStyle();
    
    return closeRequested;
}

void HUDRenderer::DrawUpgradeDebug() const {
    if (!ctx.upgradeTree || !ctx.shardCount || !ctx.player)
            return;
    
    ImGui::Separator();
    constexpr auto maxHealthUpgrade = UpgradeTree::Upgrade::MAX_HP;
    const auto& healthNode = ctx.upgradeTree->getNode(maxHealthUpgrade);
    const int healthUpgradeCost = ctx.upgradeTree->getCurrentCost(maxHealthUpgrade);
    ImGui::Text("%s Lv %d/%d  |  Max HP %.0f", healthNode.name.c_str(),
        healthNode.currentLevel, healthNode.maxLevel, ctx.player->GetMaxHealth());
    ImGui::Text("Shards: %d", *ctx.shardCount);
    if (healthNode.currentLevel == healthNode.maxLevel)
        ImGui::TextDisabled("Max Health upgrade complete");
    else
        ImGui::TextDisabled("Next cost: %d shards", healthUpgradeCost);
    ImGui::TextDisabled("I: Set shards to 9999 for testing");
    
}