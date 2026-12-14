#ifndef HUDRENDERER_H
#define HUDRENDERER_H

#include <functional>
#include <string>
#include <SDL3/SDL_stdinc.h>
#include <Matrix.h>
#include "Upgradetree.h"

struct SDL_AudioStream;
class Player;
class Bullet;
class Environment;
class ShardBeacon;
class LevelDirector;
class Asteroid;
class Bot01;
class Bot02;
class Bot03;
class Sound;
class FMOD_AudioManager;
class ImVec2;
class Shader;
class Mesh;

// Draws the in-game HUD, pause menu, and game-over screen for SceneMuntasir.
// Owns only HUD-presentation state (pending settings, hover debounce, etc.);
// all game state is reached through Context pointers owned by SceneMuntasir.
class HUDRenderer {
public:
    struct Context {
        // Subsystems (not owned by HUDRenderer)
        Player*        player        = nullptr;
        Bullet*        bullet        = nullptr;
        Environment*   environment   = nullptr;
        ShardBeacon*   shardBeacon   = nullptr;
        LevelDirector* levelDirector = nullptr;
        Asteroid*      asteroid      = nullptr;
        Bot01*         bot01         = nullptr;
        Bot02*         bot02         = nullptr;
        Bot03*         bot03         = nullptr;

        // Audio (not owned by HUDRenderer)
        SDL_AudioStream* bgmPlayer         = nullptr;
        SDL_AudioStream* sfxPlayer         = nullptr;
        SDL_AudioStream* sfxLaserHitStream = nullptr;
        SDL_AudioStream* hoverStream       = nullptr;
        Sound*           uiClickSound      = nullptr;
        FMOD_AudioManager* fmod_manager     = nullptr;
        UpgradeTree* upgradeTree      = nullptr;

        MATH::Matrix4 projectionMatrix;
        MATH::Matrix4 viewMatrix;

        // Game-state fields — still owned by SceneMuntasir, HUDRenderer reads/writes via pointer
        bool*  gamePaused        = nullptr;
        bool*  gameOver          = nullptr;
        int*   score             = nullptr;
        int*   shardCount        = nullptr;
        int*   currentPhase      = nullptr;
        int*   prevLives         = nullptr;
        float* autoSaveTimer     = nullptr;
        float* beaconTriggerTime = nullptr;
        bool*  Q_Held            = nullptr;
        float* Q_HoldTimer       = nullptr;
        float* musicVolume       = nullptr;
        float* sfxVolume         = nullptr;
        float* heatLevel         = nullptr;
        float* upgradeMenuTime   = nullptr;


        std::function<bool(UpgradeTree::Upgrade)> tryPurchaseUpgrade;
        // SceneMuntasir::shards is a private std::vector<Shard>; this callback lets
        // DrawGameOver's "Try Again" button clear it without exposing the Shard type.
        std::function<void()> clearShards;

        // Called by "Try Again" so the scene can put the boss section back to the start.
        std::function<void()> resetBoss;
        std::function<void()> retryRun;
    };

    HUDRenderer();
    ~HUDRenderer();

    void Init(const Context& context);

    // The ring around the ship needs the camera of THIS frame. Init only keeps a copy, so a window resize,
    // full screen or a camera change would leave the ring using the old camera. Call this every frame before DrawSurroundingBars.
    void SetCamera(const MATH::Matrix4& view, const MATH::Matrix4& projection) { ctx.viewMatrix = view; ctx.projectionMatrix = projection; }

    // The forming at the start of the level (HudAssemble.h): the level timer grows out of the ship. 0 hides it, 1 is normal.
    void SetPanelFly(float timerP) { timerFly = timerP; }
    // The vertex count of the background draw list right after the health bar was drawn (DrawSurroundingBars sets it).
    int  GetHealthEndVertex() const { return healthEndVtx; }

    // Where the shield is on the screen, in pixels (set by DrawSurroundingBars, so call that first each frame).
    // A scene can use it to draw effects around the shield. Returns false if the bars were not drawn yet.
    bool GetShieldEllipse(float& centerX, float& centerY, float& radiusX, float& radiusY) const {
        centerX = shieldCx; centerY = shieldCy; radiusX = shieldRx; radiusY = shieldRy; return shieldValid;
    }

    // The top-left readouts, no windows. The numbers (power cells, and lost ones while there are any) are drawn here.
    // p is the forming at the start of the level (0 to 1, HudAssemble::COUNTERS).
    void DrawCounters(float p);
    // The pictures next to them are the real game meshes, drawn after the 3D world with the game shader: the three ships (lives),
    // the power cell (the same meshes as the cells in the level) and the satellite (the real beacon). p as above, time in seconds.
    void RenderCounterMeshes(Shader* shader, Mesh* cellBody, Mesh* cellCore, float p, float time) const;
    // The power cell counter: the number to show (it rolls up as collected cells land on it) and the pop (1 when one lands)
    void SetCellCounter(int shown, float pop) { cellShown = shown; cellPop = pop; }
    // Where the power cell icon is on the screen (pixels), so the collected cells can fly to it
    void GetCellIconPos(float& x, float& y) const;

    void DrawHUD();
    void DrawPauseMenu();
    void DrawGameOver();

    // Boss health bar at the bottom right. health and healthTrail go from 0 to 1.
    // phase2At and phase3At are where the little phase marks go on the bar.
    void DrawBossBar(const char* name, float health, float healthTrail, float phase2At, float phase3At);

    // The WARNING before the boss. seconds is the time since it started, it makes the text flash.
    void DrawBossWarning(float seconds);

    // The red lane that shows where the boss will dash. y and fromX are world units, strength goes from 0 to 1.
    void DrawDashLane(float y, float fromX, float halfHeight, float strength);

    // A smaller WARNING at the top of the screen for one attack, for example the dash. seconds makes it flash.
    void DrawAttackWarning(const char* text, float seconds);

    // A black screen on top of everything. alpha goes from 0 (clear) to 1 (black).
    void DrawFade(float alpha);

    // Big text in the middle of the screen, for example when the boss is defeated.
    void DrawBanner(const char* title, const char* subtitle, float alpha);

    void DrawSurroundingBars();

    void resetUpgradeMenu();
    bool DrawUpgradeMenu();
    void DrawUpgradeDebug() const;

private:
    int   cellShown = -1;     // -1: show the real count
    float cellPop = 0.0f;
    void PlayHoverSound();
    bool LostShards(int& lost) const;     // true while shards are lost (the beacon is coming or can be picked up), lost is how many

    // ASCII look: messages type themselves out. Each slot remembers which text it shows and since when,
    // so a new text starts typing from the first letter. Slot 0 = banners and boss warning, slot 1 = attack warnings.
    double TypedSeconds(int slot, const char* key);
    std::string typedKey[2];
    double typedStart[2] = { 0.0, 0.0 };
    double typedLastSeen[2] = { -100.0, -100.0 };

    Context ctx;

    // HUD-only presentation state (not needed anywhere outside these draw calls)
    float timerFly = 0.0f;     // 0 to 1: how far the level timer has flown in (0 until the HUD forming starts, so nothing flashes on the first frame)
    int   healthEndVtx = 0;
    float shieldCx = 0.0f, shieldCy = 0.0f;   // the shield on screen, in pixels (floats here, because this header does not include imgui.h)
    float shieldRx = 0.0f, shieldRy = 0.0f;
    bool shieldValid = false;
    bool pauseShowSettings;
    int  pendingResIndex;
    bool pendingFullscreen;
    int  pendingVsync;
    int  pendingTargetFPS;
    bool musicPaused;

    float upgradeMenuTime = 0.0f;
    UpgradeTree::Upgrade selectedUpgrade = UpgradeTree::Upgrade::MAX_HP;

    unsigned int lastHoveredId;
    Uint64       lastHoverTick;
};

#endif // HUDRENDERER_H
