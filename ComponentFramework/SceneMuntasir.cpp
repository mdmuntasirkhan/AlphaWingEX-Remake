// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  Main gameplay scene — player, enemies, bullets, shards, level timeline, HUD.

#include <glew.h>
#include <iostream>
#include <cstdlib>
#include <cmath>
#include <SDL.h>
#include <SDL3/SDL_events.h>
#include "SceneMuntasir.h"
#include "GameConstants.h"
#include "Version.h"
#include "Fonts.h"
#include "Level01Script.h"
#include "Level02Script.h"
#include <MMath.h>
#include "Debug.h"
#include "Mesh.h"
#include "Shader.h"
#include "imgui.h"
#include "FMOD_AudioManager.h"

// Constructor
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

SceneMuntasir::SceneMuntasir(bool bossTestMode_) :
    levelDirector{ nullptr },
    player{ nullptr },
    asteroid{ nullptr },
    bot01{ nullptr },
    bot02{ nullptr },
    bossSpider{ nullptr },
    bossBullets{ nullptr },
    bossArena{ nullptr },
    bossEncounter{ nullptr },
    bullet{ nullptr },
    environment{ nullptr },
    shader{ nullptr },
    drawInWireMode{ false },
    gameOver{ false },
    score{ 0 },
    shardCount{ 0 },
    shardMesh{ nullptr },
    shardBeacon{ nullptr },
    beaconTriggerTime{ 0.0f },
    prevLives{ 3 },
    autoSaveTimer{ 0.0f },
    currentPhase{ 1 },
    bossTestMode{ bossTestMode_ },
    explosionCooldown{ 0.8f },
    explosionCooldownTimer{ 0.0f },
    shieldHitCooldownTimer{ 0.0f },
    soundManager{ nullptr },
    bgmPlayer{ nullptr },
    sfxPlayer{ nullptr },
    sfxLaserHitStream{ nullptr },
    sfxLaser{ nullptr },
    sfxLaserHit{ nullptr },
    sfxExplosion{ nullptr },
    sfxMissileHit{ nullptr },
    sfxShieldHit{ nullptr },
    bgmMusic{ nullptr },
    musicVolume{ 0.1f },
    sfxVolume{ 0.05f },
    gamePaused{ false },
    debugOverlay{ nullptr },
    showDebugOverlay{ true },
    Q_Held{ false },
    Q_HoldTimer{ 0.0f },
    prevWarping{ false },
    postWarpTimer{ 0.0f },
    showCameraDebug{ true },
    debugCameraFOV{ 48.0f },
    currentAspect{ 16.0f / 9.0f },
    hoverStream{ nullptr },
    uiClickSound{ nullptr },
    hudRenderer{ nullptr },
    targeting{ nullptr } {
    Debug::Info("Created SceneMuntasir: ", __FILE__, __LINE__);
}

// Destructor
SceneMuntasir::~SceneMuntasir() {
    Debug::Info("Deleted SceneMuntasir: ", __FILE__, __LINE__);
}

// OnCreate
bool SceneMuntasir::OnCreate() {
    Debug::Info("Loading assets SceneMuntasir: ", __FILE__, __LINE__);

    // Player
    player = new Player();
    if (player->OnCreate("meshes/Temp_AlphaWingEX.obj") == false) {
        std::cout << "Player failed to load!\n";
        return false;
    }

    // Asteroid
    asteroid = new Asteroid();
    if (asteroid->OnCreate("meshes/Temp_Asteroid.obj") == false) {
        std::cout << "Asteroid failed to load!\n";
        return false;
    }

    // Bot01
    bot01 = new Bot01();
    if (bot01->OnCreate("meshes/Temp_AlphaWing_Enemy_Bot01.obj",
        "meshes/Temp_Asteroid.obj") == false) {
        std::cout << "Bot01 failed to load!\n";
        return false;
    }

    // Bot02
    bot02 = new Bot02();
    if (bot02->OnCreate(
        "meshes/Temp_AlphaWingEX_Bot02.obj",
        "meshes/Temp_AlphaWingEX_Bot02_Cockpit.obj",
        "meshes/Temp_AlphaWingEX_Bot02_Fin.obj",
        "meshes/Temp_AlphaWingEX_Bot02_Thrust.obj",
        "meshes/Temp_Asteroid.obj",
        "meshes/Temp_AlphaWingEX_Bot02_Bullet.obj") == false) {
        std::cout << "Bot02 failed to load!\n";
        return false;
    }

    // Spider boss, its bullets, the steel floor and the gate. They are built in every game, so there is no loading stutter
    // when the boss section starts. The boss does nothing until the encounter activates it.
    bossBullets = new BossBullets();
    if (bossBullets->OnCreate("meshes/Temp_AlphaWingEX_Bot02_Bullet.obj",
        "meshes/Temp_AlphaWing_PlayerShip_Missile.obj") == false) {
        std::cout << "BossBullets failed to load!\n";
        return false;
    }

    bossSpider = new BossSpider();
    if (bossSpider->OnCreate(bossBullets) == false) {
        std::cout << "BossSpider failed to load!\n";
        return false;
    }

    // The steel floor under the fight. The boss walks as if the floor really scrolls under its feet.
    bossArena = new BossArena();
    bossSpider->SetFloorSpeed(bossArena->GetScrollSpeed());

    // The flow of the whole boss section (it also owns the gate)
    bossEncounter = new BossEncounter();

    // Bullet - handles regular bullets and missiles
    bullet = new Bullet();
    if (bullet->OnCreate("meshes/Temp_AlphaWing_Bullet.obj",
        "meshes/Temp_AlphaWing_PlayerShip_Missile.obj") == false) {
        std::cout << "Bullet failed to load!\n";
        return false;
    }
    bullet->SetMissileScale(MissileDock::kScale);   // the flying missile is as big as the one on the ship
    if (missileDock.OnCreate("meshes/Temp_AlphaWing_PlayerShip_Missile.obj") == false) {
        std::cout << "Missile dock failed to load!\n";
        return false;
    }

    // Environment - starfield (use actual viewport pixel size, do not hardcode resolution here)
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    environment = new Environment();
    if (environment->OnCreate((float)vp[2], (float)vp[3]) == false) {
        std::cout << "Environment failed to load!\n";
        return false;
    }

    // Shard mesh
    shardMesh = new Mesh("meshes/Temp_AlphaWing_Bullet.obj");
    if (shardMesh->OnCreate() == false) {
        std::cout << "Shard mesh not found!\n";
        return false;
    }

    // Shader
    shader = new Shader("shaders/alphaWingVert.glsl", "shaders/alphaWingFrag.glsl");
    if (shader->OnCreate() == false) {
        std::cout << "Shader failed!\n";
        return false;
    }

    // Camera
    viewMatrix = MMath::lookAt(
        Vec3(0.0f, 0.0f, GameConst::kCameraZ),
        Vec3(0.0f, 0.0f, -1.0f),
        Vec3(0.0f, 1.0f,  0.0f)
    );
    currentAspect = static_cast<float>(SaveData::kResolutionW[SaveData::current.resolutionIndex]) /
                    static_cast<float>(SaveData::kResolutionH[SaveData::current.resolutionIndex]);
    GameConst::ComputeWorldBounds(currentAspect);
    projectionMatrix = MMath::perspective(48.0f, currentAspect, 0.1f, 100.0f);

    // Audio Setup — streams are owned by soundManager; SceneMuntasir just borrows pipes
    soundManager = new SoundManager();
    soundManager->OnCreate();

    static constexpr int kGeneralSfxPipe = 0; // sfxLaser, sfxExplosion, sfxMissileHit, sfxShieldHit, player shield sfx
    static constexpr int kLaserHitPipe   = 1; // cleared before each play for instant response
    static constexpr int kHoverPipe      = 2; // UI hover clicks

    // Music stream
    bgmPlayer = soundManager->GetBGMStream();
    if (!bgmPlayer) std::cout << "Failed to create music player\n";
    SDL_SetAudioStreamGain(bgmPlayer, musicVolume);

    // SFX stream
    sfxPlayer = soundManager->GetSFXPipe(kGeneralSfxPipe);
    if (!sfxPlayer) std::cout << "Failed to create SFX player\n";
    SDL_SetAudioStreamGain(sfxPlayer, sfxVolume);

    // Dedicated stream — cleared before each play for instant response
    sfxLaserHitStream = soundManager->GetSFXPipe(kLaserHitPipe);
    if (!sfxLaserHitStream) std::cout << "Failed to create laser hit stream\n";
    SDL_SetAudioStreamGain(sfxLaserHitStream, sfxVolume * 2.0f);

    // Music
    // The old wav music is not played any more: the music is the dynamic FMOD track below.
    bgmMusic = new Sound("audio/music/deadmou5-gg.wav");
    bgmMusic->OnCreate();

    // FMOD: banks, dynamic music and sound events (same as SceneMain)
    FMOD_manager = std::make_unique<FMOD_AudioManager>();
    FMOD_manager->OnCreate();
    FMOD_manager->loadBank("Master", "audio/bank/Master.bank");
    FMOD_manager->loadBank("Master_String", "audio/bank/Master.strings.bank");
    FMOD_manager->loadBank("Master_Bus", "audio/bank/Bus.bank");
    FMOD_manager->loadBank(FxMainBank, "audio/bank/AlphaWingEX.bank");

    FMOD_manager->loadEvent(FxMainTheme, "event:/BGM/BGM-Dynamic");
    FMOD_manager->PlayBGMEvent(FxMainTheme);
    FMOD_manager->setMasterPitch(FxNormalPitch);
    FMOD_manager->SetBGMVolume(0.0f);

    FMOD_manager->loadEvent(FxSFXLaser, "event:/SFX/SFX-LaserShoot");
    FMOD_manager->loadEvent(FxSFXLaserHit, "event:/SFX/SFX-LaserHit");
    FMOD_manager->loadEvent(FxSFXExplosion, "event:/SFX/SFX-LaserExplosion");
    FMOD_manager->loadEvent(FxSFXMissileHit, "event:/SFX/SFX-LaserMissileHit");
    FMOD_manager->loadEvent(FxSFXShieldHit, "event:/SFX/SFX-ShiledHit");
    FMOD_manager->loadEvent(FxUIClick, "event:/SFX/SFX-Hover");

    // SFX
    sfxLaser = new Sound("audio/sfx/LaserShoot.wav");
    sfxLaser->OnCreate();

    sfxLaserHit = new Sound("audio/sfx/AlphaWingEX_Laser_Hit.wav");
    sfxLaserHit->OnCreate();

    sfxExplosion = new Sound("audio/sfx/Explosion04.wav");
    sfxExplosion->OnCreate();

    sfxMissileHit = new Sound("audio/sfx/missileHit.wav");
    sfxMissileHit->OnCreate();

    sfxShieldHit = new Sound("audio/sfx/AWshieldDamageWarning.wav");
    sfxShieldHit->OnCreate();

    player->SetSFXStream(sfxPlayer);

    hoverStream = soundManager->GetSFXPipe(kHoverPipe);
    if (hoverStream) {
        SDL_SetAudioStreamGain(hoverStream, sfxVolume * GameConst::kHoverStreamGain);
    }
    uiClickSound = new Sound("audio/sfx/Select01.wav");
    uiClickSound->OnCreate();

    // Shield sounds. They use two pipes of their own (high numbers, so nothing else plays there).
    // The old checkpoint sounds from Player (phase 1, phase 2, drain) are off in this scene, the new sounds replace them.
    static constexpr int kShieldLinearPipe   = 9;
    static constexpr int kShieldElectricPipe = 10;
    player->SetShieldCheckpointSounds(false);
    player->SetShieldRechargeRates(kRechargeBase, kRecharge80, kRecharge90);   // a shorter wait while the shield comes back
    player->SetShieldLateDrainRate(kShieldLateDrainRate);     // the last 20 percent of the shield lasts longer
    player->SetHeatRates(kHeatCoolPerSecond, kHeatShieldPerSecond);   // heat per second, not per frame
    shieldAudio.OnCreate(soundManager->GetSFXPipe(kShieldLinearPipe), soundManager->GetSFXPipe(kShieldElectricPipe), kShieldLateDrainRate);

    SDL_Log("Music queued bytes: %d", SDL_GetAudioStreamQueued(bgmPlayer));
    SDL_Log("SFX queued bytes: %d", SDL_GetAudioStreamQueued(sfxPlayer));

    // Restore full game state from save (works for both New Game and Load Game)
    shardCount = SaveData::current.shardCount;
    score      = SaveData::current.score;

    player->SetHealth  (SaveData::current.health);
    player->SetLives   (SaveData::current.lives);
    player->SetPosition(SaveData::current.posX, SaveData::current.posY);

    bot01->SetTotalTime(SaveData::current.waveTime);

    // Shard beacon — satellite marker placed at death position
    shardBeacon = new ShardBeacon();
    if (!shardBeacon->OnCreate()) return false;
    if (SaveData::current.hasLostShards) {
        if (SaveData::current.deathLevelTime > 0.0f) {
            // Beacon is pending — activate when level timeline reaches the death moment
            beaconTriggerTime = SaveData::current.deathLevelTime;
        } else {
            // Beacon was already triggered last session — restore immediately
            shardBeacon->Place(
                Vec3(SaveData::current.lostShardPosX,
                     SaveData::current.lostShardPosY, -10.0f),
                SaveData::current.lostShardCount);
        }
    }

    prevLives = player->GetLives();

    // Apply saved audio preferences
    SDL_SetAudioStreamGain(bgmPlayer, SaveData::current.musicVolume);
    SDL_SetAudioStreamGain(sfxPlayer,   SaveData::current.sfxVolume);
    musicVolume = SaveData::current.musicVolume;
    sfxVolume   = SaveData::current.sfxVolume;
    FMOD_manager->SetBGMVolume(SaveData::current.musicVolume);
    FMOD_manager->SetSFXVolume(SaveData::current.sfxVolume);

    // Level director — loads all environment chunk meshes up front, no runtime stutter when events fire
    levelDirector = new LevelDirector();
    levelDirector->SetPhaseCallback([this](int id) { currentPhase = id; });
    levelDirector->SetBot01Callback([this](int count, float interval, bool shielded) {
        bot01->TriggerWave(shielded ? Bot01WaveType::SHIELDED : Bot01WaveType::STANDARD,
                           count, interval);
    });
    levelDirector->SetBot02Callback([this]() {
        if (bot02->GetCount() == 0)
            bot02->Spawn(player->GetPosition().y);
    });
    levelDirector->SetAsteroidCallback([this](float largeInterval, float smallInterval) {
        asteroid->SetSpawnRates(largeInterval, smallInterval);
    });
    // The BOSS_ENCOUNTER event in the level script starts the boss section.
    // If it was already played (dev key F6), the timeline is let go again right away.
    levelDirector->SetBossCallback([this]() {
        if (!bossEncounter->Start(4.0f)) levelDirector->ReleaseHold();
    });

    // In boss test mode (F5) no level script is added, so the section starts by itself after one second
    if (bossTestMode) bossEncounter->Start(1.0f);
    if (!bossTestMode) {
        levelDirector->AddScript(new Level01Script(), 0.0f);
        // Level02 starts at t=180s. Bring offset down to ~158s for a 22s overlap window
        // where both zones' chunks scroll on screen simultaneously (seamless transition).
        levelDirector->AddScript(new Level02Script(), 180.0f);
    }
    debugOverlay = new DebugOverlay();

    // HUD / pause menu / game-over screen
    hudRenderer = new HUDRenderer();
    HUDRenderer::Context hudCtx;
    hudCtx.player            = player;
    hudCtx.bullet            = bullet;
    hudCtx.environment       = environment;
    hudCtx.shardBeacon       = shardBeacon;
    hudCtx.levelDirector     = levelDirector;
    hudCtx.asteroid          = asteroid;
    hudCtx.bot01             = bot01;
    hudCtx.bot02             = bot02;
    hudCtx.bgmPlayer         = bgmPlayer;
    hudCtx.sfxPlayer         = sfxPlayer;
    hudCtx.sfxLaserHitStream = sfxLaserHitStream;
    hudCtx.hoverStream       = hoverStream;
    hudCtx.uiClickSound      = uiClickSound;
    hudCtx.gamePaused        = &gamePaused;
    hudCtx.gameOver          = &gameOver;
    hudCtx.score             = &score;
    hudCtx.shardCount        = &shardCount;
    hudCtx.currentPhase      = &currentPhase;
    hudCtx.prevLives         = &prevLives;
    hudCtx.autoSaveTimer     = &autoSaveTimer;
    hudCtx.beaconTriggerTime = &beaconTriggerTime;
    hudCtx.Q_Held            = &Q_Held;
    hudCtx.Q_HoldTimer       = &Q_HoldTimer;
    hudCtx.musicVolume       = &musicVolume;
    hudCtx.sfxVolume         = &sfxVolume;
    hudCtx.clearShards       = [this]() { shards.clear(); };
    hudCtx.resetBoss         = [this]() { ResetBossFight(); };
    hudCtx.fmod_manager      = FMOD_manager.get();   // the pause menu sliders and UI clicks use FMOD
    hudCtx.viewMatrix        = viewMatrix;           // the ring around the ship needs the camera
    hudCtx.projectionMatrix  = projectionMatrix;
    hudRenderer->Init(hudCtx);

    targeting = new TargetingSystem();

    return true;
}

void SceneMuntasir::OnVideoChanged(int w, int h) {
    currentAspect = static_cast<float>(w) / static_cast<float>(h);
    GameConst::ComputeWorldBounds(currentAspect);
    projectionMatrix = MMath::perspective(debugCameraFOV, currentAspect, 0.1f, 100.0f);
    environment->OnResize((float)w, (float)h);
}

// OnDestroy
void SceneMuntasir::OnDestroy() {
    Debug::Info("Deleting assets SceneMuntasir: ", __FILE__, __LINE__);

    // On a complete death: reset only run-specific fields so the next load starts fresh.
    // highScore was committed at gameover detection; shard pile was saved at last life loss.
    // On a normal mid run exit: full mid session save so the player can resume.
    if (gameOver) {
        SaveData::current.lives       = 3;
        SaveData::current.health      = 100.0f;
        SaveData::current.score       = 0;
        SaveData::current.shardCount  = 0;
        SaveData::current.posX        = 0.0f;
        SaveData::current.posY        = 0.0f;
        SaveData::current.waveTime    = 0.0f;
        SaveData::current.Save();
    } else {
        SaveGame();
    }

    // Level director
    if (levelDirector) {
        levelDirector->OnDestroy();
        delete levelDirector;
        levelDirector = nullptr;
    }

    // Shards
    shards.clear();
    if (shardMesh) {
        shardMesh->OnDestroy();
        delete shardMesh;
        shardMesh = nullptr;
    }
    if (shardBeacon) {
        shardBeacon->OnDestroy();
        delete shardBeacon;
        shardBeacon = nullptr;
    }

    // Game classes
    player->OnDestroy();
    delete player;
    player = nullptr;

    asteroid->OnDestroy();
    delete asteroid;
    asteroid = nullptr;

    bot01->OnDestroy();
    delete bot01;
    bot01 = nullptr;

    bot02->OnDestroy();
    delete bot02;
    bot02 = nullptr;

    if (bossSpider) {
        bossSpider->OnDestroy();
        delete bossSpider;
        bossSpider = nullptr;
    }

    if (bossBullets) {
        bossBullets->OnDestroy();
        delete bossBullets;
        bossBullets = nullptr;
    }

    if (bossArena) {
        delete bossArena;
        bossArena = nullptr;
    }

    if (bossEncounter) {
        delete bossEncounter;
        bossEncounter = nullptr;
    }

    bullet->OnDestroy();
    delete bullet;
    bullet = nullptr;

    environment->OnDestroy();
    delete environment;
    environment = nullptr;

    shader->OnDestroy();
    delete shader;

    sfxLaser->OnDestroy();
    delete sfxLaser;

    sfxLaserHit->OnDestroy();
    delete sfxLaserHit;

    sfxExplosion->OnDestroy();
    delete sfxExplosion;

    sfxMissileHit->OnDestroy();
    delete sfxMissileHit;

    sfxShieldHit->OnDestroy();
    delete sfxShieldHit;

    shieldAudio.OnDestroy();    // before the sound manager, because the pipes belong to it
    missileDock.OnDestroy();

    if (uiClickSound) {
        uiClickSound->OnDestroy();
        delete uiClickSound;
        uiClickSound = nullptr;
    }
    hoverStream = nullptr; // owned by soundManager, destroyed below

    bgmMusic->OnDestroy();
    delete bgmMusic;

    // Audio — soundManager owns bgmPlayer/sfxPlayer/sfxLaserHitStream/hoverStream
    if (soundManager) {
        soundManager->OnDestroy();
        delete soundManager;
        soundManager = nullptr;
    }
    bgmPlayer         = nullptr;
    sfxPlayer         = nullptr;
    sfxLaserHitStream = nullptr;

    // FMOD
    if (FMOD_manager) {
        FMOD_manager->OnDestroy();
        FMOD_manager.reset();
    }

    delete debugOverlay;
    debugOverlay = nullptr;

    delete targeting;
    targeting = nullptr;

    delete hudRenderer;
    hudRenderer = nullptr;
}

// HandleEvents
void SceneMuntasir::HandleEvents(const SDL_Event& sdlEvent) {
    switch (sdlEvent.type) {
    case SDL_EVENT_KEY_DOWN:
        switch (sdlEvent.key.scancode) {
        case SDL_SCANCODE_ESCAPE:
            if (!gameOver) gamePaused = !gamePaused;
            break;
        case SDL_SCANCODE_F9:
            if (!showDebugOverlay) {
                showDebugOverlay = true;
                debugOverlay->SetMode(DebugOverlay::Mode::MINIMAL);
            } else if (debugOverlay->GetMode() == DebugOverlay::Mode::MINIMAL) {
                debugOverlay->SetMode(DebugOverlay::Mode::DETAILED);
            } else {
                showDebugOverlay = false;
            }
            break;
        case SDL_SCANCODE_F10:
            showCameraDebug = !showCameraDebug;
            break;
        case SDL_SCANCODE_F6:
            // dev key: start the boss section now, or skip the gate and go straight to the fight
            if (bossEncounter->GetStage() == BossEncounter::Stage::WAITING) bossEncounter->Start(0.5f);
            else bossEncounter->SkipToFight();
            break;
        case SDL_SCANCODE_F7:
            // dev key: kills the boss, to test the ending
            if (bossSpider->IsAlive()) bossSpider->TakeDamage(100000.0f);
            break;
        case SDL_SCANCODE_I:
            shardCount = 9999; // 9999 currency cheat
            break;
        case SDL_SCANCODE_1: // upgrade Thrust Power
            if (shardCount >= 5 * upgradeThrustPowerCount) {
                shardCount -= 5 * upgradeThrustPowerCount;
                upgradeThrustPowerCount++;
                player->SetThrustPower(player->GetThrustPower() * 1.05f);
            }
            break;
        case SDL_SCANCODE_2: // upgrade Max Health
            if (shardCount >= 5 * upgradeMaxHealthCount) {
                shardCount -= 5 * upgradeMaxHealthCount;
                upgradeMaxHealthCount++;
                player->SetMaxHealth(player->GetMaxHealth() + 50);
                player->SetHealth(player->GetHealth() + 50);
            }
            break;
        case SDL_SCANCODE_3: // upgrade Health Regen
            if (shardCount >= 5 * upgradeHealthRegenCount) {
                shardCount -= 5 * upgradeHealthRegenCount;
                upgradeHealthRegenCount++;
                player->SetHealthRegen(player->GetHealthRegen() + 0.005f);
            }
            break;
        case SDL_SCANCODE_Q:
            Q_Held = true;
            break;
        case SDL_SCANCODE_F12:
            drawInWireMode = !drawInWireMode;
            break;
        case SDL_SCANCODE_SPACE:
            FireLaser(kHeatLaserSpace);
            break;
        case SDL_SCANCODE_TAB:
            // switch the lock to the next enemy (Shift + Tab: the previous one)
            if (!gamePaused && !gameOver)
                targeting->CycleTarget((sdlEvent.key.mod & SDL_KMOD_SHIFT) ? -1 : 1);
            break;
        default:
            player->HandleEvents(sdlEvent);
            break;
        }
        break;

    case SDL_EVENT_KEY_UP:
        if (sdlEvent.key.scancode == SDL_SCANCODE_Q) {
            Q_Held      = false;
            Q_HoldTimer = 0.0f;   // release before 3 s cancels the charge
        }
        break;

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (sdlEvent.button.button == SDL_BUTTON_LEFT) {
            if (!ImGui::GetIO().WantCaptureMouse) {
                FireLaser(kHeatLaserClick);
            }
        }
        // Right click - homing missile
        if (sdlEvent.button.button == SDL_BUTTON_RIGHT) {
            // no missile while overheated (the lasers already work like this)
            if (!ImGui::GetIO().WantCaptureMouse && !player->GetHeatLockdown() && bullet->GetMissileCount() > 0) {
                const int missilesBefore = bullet->GetMissileCount();
                // the missile that leaves is the last loaded one, and it starts at its own slot under the ship
                const Vec3 muzzle = MissileDock::SlotPos(missilesBefore - 1, player->GetPosition());
                auto nearestIdx = [&](const std::vector<Vec3>& pool) -> int {
                    Vec3 p = player->GetPosition();
                    int best = 0;
                    float bestDist = -1.0f;
                    for (int i = 0; i < (int)pool.size(); i++) {
                        float dx = pool[i].x - p.x, dy = pool[i].y - p.y;
                        float d = dx*dx + dy*dy;
                        if (bestDist < 0.0f || d < bestDist) { bestDist = d; best = i; }
                    }
                    return best;
                };

                // Missiles go for bots and the boss first. A lock on an asteroid only counts for a missile
                // when the player picked it by hand with Tab.
                if (targeting->IsLocked() &&
                    (targeting->GetLockKind() != TargetingSystem::Kind::ASTEROID || targeting->IsManualPick())) {
                    // locked: the missile chases the locked enemy. The type and index are only the
                    // fallback, used if the lock is lost while the missile is flying.
                    switch (targeting->GetLockKind()) {
                    case TargetingSystem::Kind::ASTEROID:
                        bullet->SpawnHoming(muzzle, MissileTargetType::ASTEROID,
                            nearestIdx(asteroid->GetAsteroidPositions()), true);
                        break;
                    case TargetingSystem::Kind::BOT01:
                        bullet->SpawnHoming(muzzle, MissileTargetType::BOT01,
                            nearestIdx(bot01->GetBot01Positions()), true);
                        break;
                    case TargetingSystem::Kind::BOT02:
                        bullet->SpawnHoming(muzzle, MissileTargetType::BOT02,
                            nearestIdx(bot02->GetPositions()), true);
                        break;
                    case TargetingSystem::Kind::BOSS:
                        // the boss is the last one in the Bot02 target list, after the real Bot02s
                        bullet->SpawnHoming(muzzle, MissileTargetType::BOT02,
                            (int)bot02->GetPositions().size(), true);
                        break;
                    }
                }
                else if (bossSpider && bossSpider->IsAlive() && bossSpider->IsOnScreen()) {
                    // the boss is the last one in the Bot02 target list (see Update), so its index comes after the real Bot02s
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::BOT02, (int)bot02->GetPositions().size());
                }
                else if (!bot02->GetPositions().empty()) {
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::BOT02, nearestIdx(bot02->GetPositions()));
                }
                else if (!bot01->GetBot01Positions().empty()) {
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::BOT01, nearestIdx(bot01->GetBot01Positions()));
                }
                else if (!asteroid->GetAsteroidPositions().empty()) {
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::ASTEROID, nearestIdx(asteroid->GetAsteroidPositions()));
                }
                // SpawnHoming says nothing when it refuses (cooldown or empty), so check that a missile really left.
                // Before this, every click added heat and recoil even when no missile was fired.
                if (bullet->GetMissileCount() < missilesBefore) {
                    player->IncreaseHeatLevel(kHeatMissile);           // every missile heats the ship
                    player->ApplyImpulse(Vec3(-3.5f, 0.0f, 0.0f)); // heavier recoil than laser
                }
            }
        }
        break;
    }
}

// Pack current full game state into SaveData::current then write to disk
void SceneMuntasir::SaveGame() {
    SaveData::current.shardCount      = shardCount;
    SaveData::current.score           = score;
    SaveData::current.health          = player->GetHealth();
    SaveData::current.lives           = player->GetLives();
    SaveData::current.posX            = player->GetPosition().x;
    SaveData::current.posY            = player->GetPosition().y;
    SaveData::current.waveTime        = bot01->GetTotalTime();
    if (shardBeacon->IsActive()) {
        // Beacon is visible — sync from beacon object; reload should show it immediately
        SaveData::current.hasLostShards  = true;
        SaveData::current.lostShardPosX  = shardBeacon->GetPosition().x;
        SaveData::current.lostShardPosY  = shardBeacon->GetPosition().y;
        SaveData::current.lostShardCount = shardBeacon->GetCount();
        SaveData::current.deathLevelTime = 0.0f;
    } else if (beaconTriggerTime > 0.0f) {
        // Beacon is pending — level hasn't reached the death time yet; keep pos/count as-is
        SaveData::current.hasLostShards  = true;
        SaveData::current.deathLevelTime = beaconTriggerTime;
    } else {
        SaveData::current.hasLostShards  = false;
        SaveData::current.lostShardPosX  = 0.0f;
        SaveData::current.lostShardPosY  = 0.0f;
        SaveData::current.lostShardCount = 0;
        SaveData::current.deathLevelTime = 0.0f;
    }
    SaveData::current.musicVolume     = musicVolume;
    SaveData::current.sfxVolume       = sfxVolume;
    SaveData::current.Save();
}

// Puts the whole boss section back to the start. Try Again calls this.
void SceneMuntasir::ResetBossFight() {
    targeting->Reset();
    bossEncounter->Reset();
    bossSpider->Reset();
    bossBullets->Clear();
    bossArena->SetExtent(-1000.0f, 1000.0f);

    // in the F5 test scene the section starts by itself
    if (bossTestMode) bossEncounter->Start(1.0f);
}

void SceneMuntasir::SpawnShards(const Vec3& pos, int count) {
    for (int i = 0; i < count; i++) {
        Shard s;
        s.pos = pos;
        float angle = (float)(rand() % 360) * 3.14159f / 180.0f;
        float spd   = 0.3f + (rand() % 50) * 0.01f;   // 0.30 .. 0.80 units/s drift
        s.vel       = Vec3(cosf(angle) * spd, sinf(angle) * spd, 0.0f);
        s.angle     = (float)(rand() % 360);
        s.spinSpeed = (float)((rand() % 241) - 120);    // -120..+120 deg/s
        shards.push_back(s);
    }
}

// Update
void SceneMuntasir::Update(const float deltaTime) {
    debugOverlay->Update(deltaTime);

    if (gamePaused) return;

    // Health regeneration (grows with the health upgrade)
    player->SetHealth(player->GetHealth() + player->GetHealthRegen());

    // After the player is hit the music pitch drops, then glides back up
    if (hitPitchTimeRemain > 0.0f) {
        hitPitchTimeRemain -= deltaTime;
        if (hitPitchTimeRemain <= FxHitRecovery) {
            float t = 1.0f - hitPitchTimeRemain / FxHitRecovery;
            float blend = t * t * (3.0f - 2.0f * t);
            FMOD_manager->setMasterPitch(FxHitPitch + (FxNormalPitch - FxHitPitch) * blend);
        }
    }

    // Under half health the music moves to its second phase
    FMOD_manager->setBGMintiensive(player->GetHealth() <= player->GetMaxHealth() / 2 ? FxPhase2 : FxPhase1);
    FMOD_manager->Update();

    // Cooldown timers
    if (explosionCooldownTimer > 0.0f)
        explosionCooldownTimer -= deltaTime;
    if (shieldHitCooldownTimer > 0.0f)
        shieldHitCooldownTimer -= deltaTime;


    // Periodic auto-save (only while alive)
    if (!gameOver) {
        autoSaveTimer += deltaTime;
        if (autoSaveTimer >= kAutoSaveInterval) {
            autoSaveTimer = 0.0f;
            SaveGame();
        }
    }

    if (gameOver) return;

    // Advance level timeline and scroll environment chunks
    levelDirector->Update(deltaTime);

    // Trigger warp animations requested by the level script
    if (levelDirector->PopWarpEnterRequest()) environment->TriggerWarpEnter(6.0f);
    if (levelDirector->PopWarpExitRequest())  environment->TriggerWarpExit(8.0f);
    if (levelDirector->PopWarpFullRequest())  environment->TriggerWarp(8.0f);

    // Q hold-to-warp — charge for 3 s then fire
    if (Q_Held && !environment->IsWarpActive()) {
        Q_HoldTimer += deltaTime;
        if (Q_HoldTimer >= 3.0f) {
            environment->TriggerWarp(10.0f);
            Q_Held      = false;
            Q_HoldTimer = 0.0f;
        }
    } else if (!Q_Held) {
        Q_HoldTimer = 0.0f;
    }

    // During a hyperspace warp the world freezes — enemies and bullets pause
    bool warping = environment->IsWarpActive();

    // Detect warp end — kick off the post-warp ease-in timer
    if (prevWarping && !warping) postWarpTimer = kPostWarpEaseDuration;
    prevWarping = warping;

    // Compute player speed multiplier: dampened during warp, smoothly eases to full after
    float dtMult;
    if (warping) {
        dtMult = 0.35f;
    } else if (postWarpTimer > 0.0f) {
        postWarpTimer -= deltaTime;
        if (postWarpTimer < 0.0f) postWarpTimer = 0.0f;
        float t    = 1.0f - (postWarpTimer / kPostWarpEaseDuration);
        float ease = t * t * (3.0f - 2.0f * t);     // smoothstep
        dtMult = 0.35f + ease * 0.65f;
    } else {
        dtMult = 1.0f;
    }
    player->Update(dtMult * deltaTime);
    coreHeat.Update(deltaTime, player->GetHeatLevel(), player->GetHeatLockdown());   // the thermal trace follows the heat
    shieldFx.Update(deltaTime, 1.0f - player->GetShieldChargeFraction(), player->IsShieldActive(), player->IsShieldRecharging());   // the electricity follows the shield use
    shieldAudio.Update(1.0f - player->GetShieldChargeFraction(), player->IsShieldActive(), sfxVolume);   // and so do the shield sounds
    missileDock.Update(deltaTime, player->GetPosition(), bullet->GetMissileCount(), bullet->GetMaxMissiles(), bullet->GetReloadFraction());   // the missiles under the ship

    if (!warping) {
        // The targeting reticle. First list every enemy that can be locked, then give the lock to the bullets.
        // radius is half the size of the model you can see (mesh size times its scale): asteroid 0.3, bot01 0.28, bot02 0.38. The boss is about its hit area.
        {
            std::vector<TargetingSystem::Candidate> candidates;
            const Vec3 noVel(0.0f, 0.0f, 0.0f);
            const Vec3 asteroidVel(-asteroid->GetAsteroidSpeed(), 0.0f, 0.0f);
            const Vec3 bot01Vel(-bot01->GetBot01Speed(), 0.0f, 0.0f);
            // hp and maxHp are only for the readout next to the reticle
            for (int i = 0; i < (int)asteroid->GetAsteroidPositions().size(); i++)
                candidates.push_back({ asteroid->GetAsteroidPositions()[i], asteroidVel, 0.30f, TargetingSystem::Kind::ASTEROID,
                                       asteroid->GetAsteroidHP(i), Asteroid::GetLargeMaxHP() });
            for (int i = 0; i < (int)bot01->GetBot01Positions().size(); i++)
                candidates.push_back({ bot01->GetBot01Positions()[i], bot01Vel, 0.28f, TargetingSystem::Kind::BOT01,
                                       bot01->GetHP(i), Bot01::GetMaxHP() });
            for (int i = 0; i < (int)bot02->GetPositions().size(); i++)
                candidates.push_back({ bot02->GetPositions()[i], noVel, 0.38f, TargetingSystem::Kind::BOT02,
                                       bot02->GetHP(i), Bot02::GetMaxHP() });
            if (bossSpider && bossSpider->IsAlive() && bossSpider->IsOnScreen()) {
                TargetingSystem::Candidate boss = { bossSpider->GetPosition(), noVel, 1.2f, TargetingSystem::Kind::BOSS };
                boss.hpFrac = bossSpider->GetHealthFraction();     // the boss shows a percent, not hit points
                boss.phase  = bossSpider->GetPhase();
                candidates.push_back(boss);
            }

            targeting->SetMissileInfo(bullet->GetMissileCount(), bullet->GetMissileCooldownFraction());
            targeting->Update(deltaTime, player->GetPosition(), candidates);
            bullet->SetLock(targeting->IsLocked(), targeting->GetLockPos(), targeting->GetLockVel());
        }

        // The player's missiles can lock on to the boss. It goes at the end of the Bot02 list, so no other code changes.
        std::vector<Vec3> bot02Targets = bot02->GetPositions();
        if (bossSpider && bossSpider->IsAlive()) bot02Targets.push_back(bossSpider->GetPosition());

        bullet->Update(deltaTime,
            asteroid->GetAsteroidPositions(), Vec3(-asteroid->GetAsteroidSpeed(), 0.0f, 0.0f),
            bot01->GetBot01Positions(),       Vec3(-bot01->GetBot01Speed(), 0.0f, 0.0f),
            bot02Targets,                     Vec3(0.0f, 0.0f, 0.0f));
        asteroid->Update(deltaTime);
        bot01->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);
        bot01->UpdateShields(deltaTime, bullet->GetMissilePositions());
        bot02->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);

        // The boss section: the corridor, the warning, the fight, the ending
        if (bossEncounter->IsActive()) {
            bossEncounter->Update(deltaTime);

            if (bossEncounter->PopSpawnBoss()) bossSpider->Activate();

            // The hull of the arena corridor pushes the player. Pushed into the left edge of the screen,
            // he is crushed: he loses a life and the corridor starts coming in again from the beginning.
            if (bossEncounter->IsGateVisible() && bossEncounter->GetGate().PushPlayer(player)) {
                player->LoseLife();
                player->SetPosition(0.0f, 0.0f);
                bossEncounter->RestartEntry();   // does nothing once the fight has started
                if (bossEncounter->GetStage() == BossEncounter::Stage::ENTRY) {
                    bossSpider->Reset();
                    bossBullets->Clear();
                }
                if (explosionCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    explosionCooldownTimer = explosionCooldown;
                }
            }

            // the steel floor slides in and out
            float arenaLeft, arenaRight;
            bossEncounter->GetArenaExtent(arenaLeft, arenaRight);
            bossArena->SetExtent(arenaLeft, arenaRight);
            bossArena->SetLeftCap(!bossEncounter->IsGateVisible());   // the corridor hull covers the left end

            // The screen is black now: bank every shard on the screen and save. This is the checkpoint.
            if (bossEncounter->PopCheckpoint()) {
                bossBullets->Clear();
                shardCount += (int)shards.size();
                shards.clear();
                SaveGame();
            }

            // the section is over, the level timeline carries on
            if (bossEncounter->PopFinished()) levelDirector->ReleaseHold();
        }

        // The floor is faster while the arena slides in. The boss's legs follow it.
        bossArena->SetScrollSpeed(bossEncounter->GetFloorSpeed());
        bossSpider->SetFloorSpeed(bossArena->GetScrollSpeed());

        if (bossSpider) bossSpider->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);
        if (bossBullets) bossBullets->Update(deltaTime, player->GetPosition(), player->GetVelocity());
        if (bossArena) bossArena->Update(deltaTime);
    }

    environment->Update(deltaTime);

    // Shard physics — drift, magnet pull, collect, cull
    Vec3 ppos = player->GetPosition();
    for (int i = (int)shards.size() - 1; i >= 0; i--) {

        shards[i].pos   += shards[i].vel * deltaTime;
        shards[i].angle += shards[i].spinSpeed * deltaTime;

        // Magnet attachment pull (inverse linear. closer = stronger)
        float dx   = ppos.x - shards[i].pos.x;
        float dy   = ppos.y - shards[i].pos.y;
        float dist = sqrtf(dx*dx + dy*dy);
        if (dist < kMagnetRadius && dist > 0.01f) {
            float pull = 5.0f / dist;
            shards[i].vel.x += (dx / dist) * pull * deltaTime;
            shards[i].vel.y += (dy / dist) * pull * deltaTime;
            // Clamp so they don't rocket past the ship
            float vspd = sqrtf(shards[i].vel.x * shards[i].vel.x +
                               shards[i].vel.y * shards[i].vel.y);
            if (vspd > 6.0f) {
                shards[i].vel.x = shards[i].vel.x / vspd * 6.0f;
                shards[i].vel.y = shards[i].vel.y / vspd * 6.0f;
            }
        }

        // Collect
        if (dx*dx + dy*dy < kCollectRadius * kCollectRadius) {
            shardCount++;
            shards.erase(shards.begin() + i);
            continue;
        }

        // Cull off-screen
        if (shards[i].pos.x < GameConst::kCullX || shards[i].pos.x > GameConst::kSpawnX ||
            shards[i].pos.y < -10.0f || shards[i].pos.y >  10.0f) {
            shards.erase(shards.begin() + i);
        }
    }

    // Shard beacon — activate when level timeline reaches recorded death moment
    if (!shardBeacon->IsActive() && beaconTriggerTime > 0.0f &&
        levelDirector->GetTime() >= beaconTriggerTime) {
        shardBeacon->Place(
            Vec3(SaveData::current.lostShardPosX,
                 SaveData::current.lostShardPosY, -10.0f),
            SaveData::current.lostShardCount);
        beaconTriggerTime = 0.0f;
    }

    // Update animation, then check pickup
    shardBeacon->Update(deltaTime);
    int recovered = shardBeacon->TryCollect(ppos);
    if (recovered > 0) {
        shardCount += recovered;
        SaveData::current.hasLostShards  = false;
        SaveData::current.lostShardPosX  = 0.0f;
        SaveData::current.lostShardPosY  = 0.0f;
        SaveData::current.lostShardCount = 0;
        SaveData::current.deathLevelTime = 0.0f;
        beaconTriggerTime = 0.0f;
        SaveGame();
    }

    // Check game over
    if (player->IsGameOver()) {
        if (score > SaveData::current.highScore)
            SaveData::current.highScore = score;
        if (shardCount > 0) {
            // Drop ALL shards at final death position — replaces any existing beacon
            shardBeacon->Clear();
            SaveData::current.hasLostShards  = true;
            SaveData::current.lostShardPosX  = player->GetPosition().x;
            SaveData::current.lostShardPosY  = player->GetPosition().y;
            SaveData::current.lostShardCount = shardCount;
            SaveData::current.deathLevelTime = levelDirector->GetTime();
            SaveData::current.shardCount     = 0;
            beaconTriggerTime = SaveData::current.deathLevelTime;
            shardCount = 0;
        }
        // shardCount == 0: any existing beacon from a prior run survives untouched
        gameOver = true;
    }

    // Ellipse helper: (dx/rx)^2 + (dy/ry)^2 < 1
    // rx = front/back extent, ry = top/bottom extent

    // Bullet hits Bot01
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int e = bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetPositions()[b].x - bot01->GetBot01Positions()[e].x;
            float dy = bullet->GetPositions()[b].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.6f*0.6f) + (dy*dy)/(0.32f*0.32f) < 1.0f) {
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                bullet->RemoveAt(b);
                bot01->PushX(e, 1.0f);
                bot01->PushY(e, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (bot01->DamageBot01(e)) {
                    SpawnShards(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
                break;
            }
        }
    }

    // Bullet hits large asteroid
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int a = asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetPositions()[b].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bullet->GetPositions()[b].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/(0.85f*0.85f) + (dy*dy)/(0.7f*0.7f) < 1.0f) {
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                bullet->RemoveAt(b);
                asteroid->PushAsteroid(a, 1.5f, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (asteroid->DamageAsteroid(a)) {
                    SpawnShards(deathPos, 3);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
                break;
            }
        }
    }

    // Bullet hits small asteroid
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int a = asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetPositions()[b].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bullet->GetPositions()[b].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/(0.45f*0.45f) + (dy*dy)/(0.38f*0.38f) < 1.0f) {
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                bullet->RemoveAt(b);
                asteroid->PushSmallAsteroid(a, 2.5f, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (asteroid->DamageSmallAsteroid(a)) {
                    SpawnShards(deathPos, 2);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
                break;
            }
        }
    }

    // Missile hits Bot01 — 4x damage, knockback, SFX+shards on every hit
    // Shielded bots absorb the missile without taking damage (shield blocks it)
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetMissilePositions()[m].x - bot01->GetBot01Positions()[e].x;
            float dy = bullet->GetMissilePositions()[m].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                if (bot01->IsBot01ShieldActive(e)) {
                    bullet->RemoveMissileAt(m);
                    break;
                }
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                // Derive impact direction from missile velocity at moment of hit.
                // normalize(vel) gives the true 3D approach angle — diagonal curve
                // hits split force across X and Y naturally (industry standard).
                Vec3  mVel   = bullet->GetMissileVelocities()[m];
                float mSpd   = sqrtf(mVel.x*mVel.x + mVel.y*mVel.y);
                float iDirX  = (mSpd > 0.001f) ? mVel.x / mSpd : 1.0f;
                float iDirY  = (mSpd > 0.001f) ? mVel.y / mSpd : 0.0f;
                bot01->PushX(e, iDirX * 3.0f); // backward push proportional to X angle
                bot01->PushY(e, iDirY * 5.5f); // Y push proportional to actual curve angle
                bullet->RemoveMissileAt(m);
                if (bot01->DamageBot01(e, 4)) {
                    SpawnShards(deathPos, 7);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    SpawnShards(deathPos, 2);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Missile hits large asteroid — 3x damage, SFX+shards on every hit
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetMissilePositions()[m].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bullet->GetMissilePositions()[m].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/(0.9f*0.9f) + (dy*dy)/(0.75f*0.75f) < 1.0f) {
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                Vec3  mVelA  = bullet->GetMissileVelocities()[m];
                float mSpdA  = sqrtf(mVelA.x*mVelA.x + mVelA.y*mVelA.y);
                float iDirAX = (mSpdA > 0.001f) ? mVelA.x / mSpdA : 1.0f;
                float iDirAY = (mSpdA > 0.001f) ? mVelA.y / mSpdA : 0.0f;
                asteroid->PushAsteroid(a, iDirAX * 2.5f, iDirAY * 1.5f);
                bullet->RemoveMissileAt(m);
                if (asteroid->DamageAsteroid(a, 3)) {
                    SpawnShards(deathPos, 5);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    SpawnShards(deathPos, 2);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Missile hits small asteroid — 3x damage (instant kill), SFX+shards
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetMissilePositions()[m].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bullet->GetMissilePositions()[m].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/(0.5f*0.5f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                Vec3  mVelS  = bullet->GetMissileVelocities()[m];
                float mSpdS  = sqrtf(mVelS.x*mVelS.x + mVelS.y*mVelS.y);
                float iDirSX = (mSpdS > 0.001f) ? mVelS.x / mSpdS : 1.0f;
                float iDirSY = (mSpdS > 0.001f) ? mVelS.y / mSpdS : 0.0f;
                asteroid->PushSmallAsteroid(a, iDirSX * 4.0f, iDirSY * 2.5f);
                bullet->RemoveMissileAt(m);
                if (asteroid->DamageSmallAsteroid(a, 3)) {
                    SpawnShards(deathPos, 3);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    SpawnShards(deathPos, 1);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Shield bubble collision — anything entering the ellipse is destroyed
    // Ellipse shape matches the rendered mesh exactly: X half-axis 1.05, Y 0.75 world units.
    if (player->IsShieldActive()) {
        const Vec3  sp  = player->GetPosition();
        const float srx = player->GetShieldRadiusX();
        const float sry = player->GetShieldRadiusY();
        const float srx2 = srx * srx;
        const float sry2 = sry * sry;

        // Large asteroids
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = asteroid->GetAsteroidPositions()[a].x - sp.x;
            float dy = asteroid->GetAsteroidPositions()[a].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = asteroid->GetAsteroidPositions()[a];
                if (asteroid->DamageAsteroid(a, 999)) {
                    SpawnShards(pos, 3);
                    score += 10;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 2.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Small asteroids
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = asteroid->GetSmallAsteroidPositions()[a].x - sp.x;
            float dy = asteroid->GetSmallAsteroidPositions()[a].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = asteroid->GetSmallAsteroidPositions()[a];
                if (asteroid->DamageSmallAsteroid(a, 999)) {
                    SpawnShards(pos, 2);
                    score += 5;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 1.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Bot01
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bot01->GetBot01Positions()[e].x - sp.x;
            float dy = bot01->GetBot01Positions()[e].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = bot01->GetBot01Positions()[e];
                if (bot01->DamageBot01(e, 999)) {
                    SpawnShards(pos, 5);
                    score += 50;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 4.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Bot02 bullets — moving-reflector ricochet.
        //
        // Why bullets always returned to Bot02 before: Bot02 fires straight at the
        // player, so the incoming direction is antiparallel to the ellipse normal at
        // contact — pure elastic reflection sends it exactly back. Adding the shield's
        // own velocity (player velocity) breaks that symmetry: the reflection is
        // computed in the shield's moving reference frame, so lateral movement "spins"
        // the outgoing angle, making deflection skill-based rather than automatic.
        //
        // Steps (moving-wall / pool-cue physics):
        //   1. Express bullet velocity relative to the moving shield: v_rel = v - v_shield
        //   2. Reflect v_rel elastically off the ellipse normal
        //   3. Add the shield velocity back to return to world frame
        //   4. Scale v_shield contribution by kVelInfluence so even slow movement
        //      visibly steers the shot without feeling random at high speed
        //   5. Normalize and lock to kRicochetSpeed for consistent punch
        static constexpr float kRicochetSpeed  = 7.5f;
        static constexpr float kVelInfluence   = 0.3f; // how much shield motion steers the shot
        const Vec3 pVel = player->GetVelocity();
        for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
            Vec3& bPos = bot02->GetBulletPositions()[b];
            Vec3& bVel = bot02->GetBulletVelocities()[b];
            float rx = bPos.x - sp.x;
            float ry = bPos.y - sp.y;
            if ((rx*rx)/srx2 + (ry*ry)/sry2 < 1.0f) {
                // Ellipse outward normal: gradient of x²/a² + y²/b²
                float nx = rx / srx2;
                float ny = ry / sry2;
                float nlen = sqrtf(nx*nx + ny*ny);
                if (nlen > 0.0001f) { nx /= nlen; ny /= nlen; }

                // Bullet velocity in shield's reference frame
                float rvx = bVel.x - pVel.x;
                float rvy = bVel.y - pVel.y;
                float relDotN = rvx * nx + rvy * ny;

                if (relDotN < 0.0f) { // moving inward relative to shield — valid bounce
                    // Elastic reflection in shield frame
                    rvx -= 2.0f * relDotN * nx;
                    rvy -= 2.0f * relDotN * ny;

                    // Back to world frame, with scaled player velocity contribution
                    float outVx = rvx + pVel.x * kVelInfluence;
                    float outVy = rvy + pVel.y * kVelInfluence;

                    // Normalize and set fixed punch speed
                    float spd = sqrtf(outVx*outVx + outVy*outVy);
                    if (spd > 0.001f) {
                        bVel.x = outVx / spd * kRicochetSpeed;
                        bVel.y = outVy / spd * kRicochetSpeed;
                    }
                    bot02->MarkBulletReflected(b);

                    if (shieldHitCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                        shieldHitCooldownTimer = kShieldHitCooldown;
                    }
                }
            }
        }

        // Boss bullets bounce off the shield the same way. A bounced bullet turns light blue, stops hurting the
        // player and flies back at the boss.
        if (bossBullets) {
            for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
                BossBullet& bb = bossBullets->GetBullets()[b];
                if (bb.reflected) continue;

                float rx = bb.pos.x - sp.x;
                float ry = bb.pos.y - sp.y;
                if ((rx*rx)/srx2 + (ry*ry)/sry2 >= 1.0f) continue;

                // the same moving-wall bounce as the Bot02 bullets above
                float nx = rx / srx2;
                float ny = ry / sry2;
                float nlen = sqrtf(nx*nx + ny*ny);
                if (nlen > 0.0001f) { nx /= nlen; ny /= nlen; }

                float rvx = bb.vel.x - pVel.x;
                float rvy = bb.vel.y - pVel.y;
                float relDotN = rvx * nx + rvy * ny;
                if (relDotN >= 0.0f) continue;   // moving away from the shield already

                rvx -= 2.0f * relDotN * nx;
                rvy -= 2.0f * relDotN * ny;
                float outVx = rvx + pVel.x * kVelInfluence;
                float outVy = rvy + pVel.y * kVelInfluence;
                float spd = sqrtf(outVx*outVx + outVy*outVy);
                if (spd > 0.001f) {
                    bb.vel.x = outVx / spd * kRicochetSpeed;
                    bb.vel.y = outVy / spd * kRicochetSpeed;
                }

                bb.reflected = true;
                bb.accel = 0.0f;                    // no more speeding up
                bb.health = 0;                      // lasers pass through it now
                bb.color = Vec3(0.5f, 0.95f, 1.0f);   // light blue, so it is clear it is the player's now

                if (shieldHitCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                    shieldHitCooldownTimer = kShieldHitCooldown;
                }
            }
        }
    }

    // Reflected Bot02 bullets hit any destructible — consumed on first hit
    for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
        if (!bot02->IsBulletReflected(b)) continue;
        bool hit = false;

        // Bot02 — 2 damage
        for (int e = (int)bot02->GetPositions().size() - 1; e >= 0 && !hit; e--) {
            float dx = bot02->GetBulletPositions()[b].x - bot02->GetPositions()[e].x;
            float dy = bot02->GetBulletPositions()[b].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                bot02->RemoveBullet(b);
                if (bot02->DamageBot02(e, 2)) {
                    SpawnShards(deathPos, 8);
                    score += 300;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                }
                hit = true;
            }
        }

        // Bot01 — 2 damage
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0 && !hit; e--) {
            float dx = bot02->GetBulletPositions()[b].x - bot01->GetBot01Positions()[e].x;
            float dy = bot02->GetBulletPositions()[b].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                bot02->RemoveBullet(b);
                if (bot01->DamageBot01(e, 2)) {
                    SpawnShards(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                }
                hit = true;
            }
        }

        // Large asteroid — 3 damage
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0 && !hit; a--) {
            float dx = bot02->GetBulletPositions()[b].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bot02->GetBulletPositions()[b].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/(0.9f*0.9f) + (dy*dy)/(0.75f*0.75f) < 1.0f) {
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                bot02->RemoveBullet(b);
                if (asteroid->DamageAsteroid(a, 3)) {
                    SpawnShards(deathPos, 3);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                }
                hit = true;
            }
        }

        // Small asteroid — 3 damage (instant kill)
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0 && !hit; a--) {
            float dx = bot02->GetBulletPositions()[b].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bot02->GetBulletPositions()[b].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/(0.5f*0.5f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                bot02->RemoveBullet(b);
                if (asteroid->DamageSmallAsteroid(a, 3)) {
                    SpawnShards(deathPos, 2);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                }
                hit = true;
            }
        }
    }

    // Asteroid hits player
    for (int a = asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
        float dx = player->GetPosition().x - asteroid->GetAsteroidPositions()[a].x;
        float dy = player->GetPosition().y - asteroid->GetAsteroidPositions()[a].y;
        if ((dx*dx)/(1.0f*1.0f) + (dy*dy)/(0.5f*0.5f) < 1.0f) {
            Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 4.0f, dy/len * 4.0f, 0.0f));
            asteroid->RemoveAsteroid(a);
            SpawnShards(deathPos, 3);
            DamagePlayer(25.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Small asteroid hits player
    for (int a = asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
        float dx = player->GetPosition().x - asteroid->GetSmallAsteroidPositions()[a].x;
        float dy = player->GetPosition().y - asteroid->GetSmallAsteroidPositions()[a].y;
        if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
            Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 2.5f, dy/len * 2.5f, 0.0f));
            asteroid->RemoveSmallAsteroid(a);
            SpawnShards(deathPos, 2);
            DamagePlayer(10.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bot01 hits player
    for (int e = bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
        float dx = player->GetPosition().x - bot01->GetBot01Positions()[e].x;
        float dy = player->GetPosition().y - bot01->GetBot01Positions()[e].y;
        if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
            Vec3 deathPos = bot01->GetBot01Positions()[e];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 5.0f, dy/len * 5.0f, 0.0f));
            bot01->RemoveBot01(e);
            SpawnShards(deathPos, 5);
            DamagePlayer(40.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bullet hits Bot02
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int e = bot02->GetPositions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetPositions()[b].x - bot02->GetPositions()[e].x;
            float dy = bullet->GetPositions()[b].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.7f*0.7f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                bullet->RemoveAt(b);
                bot02->PushBot02(e, 0.5f, 0.0f);
                if (bot02->DamageBot02(e)) {
                    SpawnShards(deathPos, 8);
                    score += 300;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
                break;
            }
        }
    }

    // Missile hits Bot02 — 4x damage, SFX+shards on every hit
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int e = (int)bot02->GetPositions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetMissilePositions()[m].x - bot02->GetPositions()[e].x;
            float dy = bullet->GetMissilePositions()[m].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                Vec3  mVel2  = bullet->GetMissileVelocities()[m];
                float mSpd2  = sqrtf(mVel2.x*mVel2.x + mVel2.y*mVel2.y);
                float iDirX2 = (mSpd2 > 0.001f) ? mVel2.x / mSpd2 : 1.0f;
                float iDirY2 = (mSpd2 > 0.001f) ? mVel2.y / mSpd2 : 0.0f;
                bot02->PushBot02(e, iDirX2 * 2.0f, iDirY2 * 3.5f);
                bullet->RemoveMissileAt(m);
                if (bot02->DamageBot02(e, 4)) {
                    SpawnShards(deathPos, 10);
                    score += 300;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    SpawnShards(deathPos, 3);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Bot02 hits player
    for (int e = bot02->GetPositions().size() - 1; e >= 0; e--) {
        float dx = player->GetPosition().x - bot02->GetPositions()[e].x;
        float dy = player->GetPosition().y - bot02->GetPositions()[e].y;
        if ((dx*dx)/(0.8f*0.8f) + (dy*dy)/(0.45f*0.45f) < 1.0f) {
            Vec3 deathPos = bot02->GetPositions()[e];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 6.0f, dy/len * 6.0f, 0.0f));
            bot02->RemoveBot02(e);
            SpawnShards(deathPos, 8);
            DamagePlayer(50.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bot02 bullet hits player — slow, precise, heavy impact
    for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
        float dx = player->GetPosition().x - bot02->GetBulletPositions()[b].x;
        float dy = player->GetPosition().y - bot02->GetBulletPositions()[b].y;
        if (dx*dx + dy*dy < 0.35f * 0.35f) {
            if (player->IsShieldActive()) {
                bot02->RemoveBullet(b);
                if (shieldHitCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                    shieldHitCooldownTimer = kShieldHitCooldown;
                }
            } else {
                Vec3 vel = bot02->GetBulletVelocities()[b];
                float vlen = sqrtf(vel.x*vel.x + vel.y*vel.y);
                if (vlen > 0.001f)
                    player->ApplyImpulse(Vec3(vel.x/vlen * -5.0f, vel.y/vlen * -5.0f, 0.0f));
                bot02->RemoveBullet(b);
                DamagePlayer(25.0f);
                if (explosionCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    explosionCooldownTimer = explosionCooldown;
                }
            }
        }
    }


    // Player lasers and missiles hurt the spider boss
    if (bossSpider && bossSpider->IsAlive()) {
        static constexpr float kLaserHitRadius = 0.15f;
        static constexpr float kMissileHitRadius = 0.2f;

        for (int l = (int)bullet->GetPositions().size() - 1; l >= 0; l--) {
            if (bossSpider->IsHit(bullet->GetPositions()[l], kLaserHitRadius)) {
                bullet->RemoveAt(l);
                bool killed = bossSpider->TakeDamage(BossSpider::kLaserDamage);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (killed) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    break;
                }
            }
        }

        for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0 && bossSpider->IsAlive(); m--) {
            if (bossSpider->IsHit(bullet->GetMissilePositions()[m], kMissileHitRadius)) {
                bullet->RemoveMissileAt(m);
                bool killed = bossSpider->TakeDamage(BossSpider::kMissileDamage);
                SpawnShards(bossSpider->GetPosition(), 3);
                if (killed) FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                else FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
            }
        }
    }

    // Boss bullets that the shield bounced back hurt the boss
    if (bossBullets && bossSpider && bossSpider->IsAlive()) {
        for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
            BossBullet& bb = bossBullets->GetBullets()[b];
            if (!bb.reflected) continue;
            if (!bossSpider->IsHit(bb.pos, bb.radius)) continue;

            Vec3 hitPos = bb.pos;
            float damage = bb.guided ? BossSpider::kReflectMissileDamage : BossSpider::kReflectDamage;
            bossBullets->RemoveAt(b);   // bb is gone after this

            bool killed = bossSpider->TakeDamage(damage);
            SpawnShards(hitPos, 2);
            FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
            if (killed) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                break;   // the boss cleared all its bullets when it died
            }
        }
    }

    // The running boss hurts the player when it touches him. The shield stops the damage and bounces him off.
    if (bossSpider && bossSpider->CheckDashHit(player->GetPosition(), 0.3f)) {
        float side = (player->GetPosition().y >= bossSpider->GetPosition().y) ? 1.0f : -1.0f;
        player->ApplyImpulse(Vec3(0.0f, side * 7.0f, 0.0f));
        DamagePlayer(BossSpider::kDashDamage);
        if (explosionCooldownTimer <= 0.0f) {
            FMOD_manager->PlaySFXEvent(FxSFXExplosion);
            explosionCooldownTimer = explosionCooldown;
        }
    }

    // The boss finished dying: a pile of shards, points and a big bang
    if (bossSpider && bossSpider->PopDeathRequest()) {
        SpawnShards(bossSpider->GetPosition(), 40);
        score += 2000;
        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
        bossEncounter->OnBossDefeated();   // starts the ending
    }

    // Player lasers shoot down the boss bullets that have health (the seekers)
    if (bossBullets) {
        static constexpr float kLaserRadius = 0.15f;
        for (int l = (int)bullet->GetPositions().size() - 1; l >= 0; l--) {
            Vec3 laser = bullet->GetPositions()[l];
            for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
                BossBullet& bb = bossBullets->GetBullets()[b];
                if (bb.health <= 0) continue;   // plain bullets can't be shot

                float dx = bb.pos.x - laser.x;
                float dy = bb.pos.y - laser.y;
                float reach = bb.radius + kLaserRadius;
                if (dx * dx + dy * dy < reach * reach) {
                    bullet->RemoveAt(l);
                    bb.health--;
                    if (bb.health <= 0) {
                        bossBullets->RemoveAt(b);   // bb is gone after this, so nothing touches it again
                        if (explosionCooldownTimer <= 0.0f) {
                            FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                            explosionCooldownTimer = explosionCooldown;
                        }
                    }
                    break;   // this laser is used up, go to the next laser
                }
            }
        }
    }

    // Boss bullets hit player. The shield destroys them, otherwise they hurt.
    if (bossBullets) {
        static constexpr float kPlayerHitRadius = 0.2f;    // smaller than the ship, so close calls feel fair
        for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
            const BossBullet& bb = bossBullets->GetBullets()[b];
            if (bb.reflected) continue;   // bounced back by the shield, it belongs to the player now
            float dx = bb.pos.x - player->GetPosition().x;
            float dy = bb.pos.y - player->GetPosition().y;

            if (player->IsShieldActive()) {
                float sx = dx / player->GetShieldRadiusX();
                float sy = dy / player->GetShieldRadiusY();
                if (sx * sx + sy * sy < 1.0f) {
                    bossBullets->RemoveAt(b);
                    if (shieldHitCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                        shieldHitCooldownTimer = kShieldHitCooldown;
                    }
                }
            }
            else if (dx * dx + dy * dy < (bb.radius + kPlayerHitRadius) * (bb.radius + kPlayerHitRadius)) {
                float damage = bb.damage;   // read it first, bb is gone after RemoveAt
                bossBullets->RemoveAt(b);
                DamagePlayer(damage);
                if (explosionCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    explosionCooldownTimer = explosionCooldown;
                }
            }
        }
    }

    // Phase 3 = Bot02 intro window — pause other spawning during the encounter
    // While the boss section runs there are no new asteroids or bots, only the boss
    bool bossFlowActive = bossEncounter->IsActive();
    bool asteroidsSpawning = !bossTestMode && !bossFlowActive && (currentPhase < 3 || currentPhase >= 4);
    bot01->SetSpawningEnabled(currentPhase != 3 && !bossFlowActive);
    asteroid->SetSpawningEnabled(asteroidsSpawning);

    // Save on each life lost
    int currentLives = player->GetLives();
    if (currentLives < prevLives) {
        SaveGame();
    }
    prevLives = currentLives;
}

// RenderBackground — pure OpenGL nebula drawn before 3D so it can't tint game objects
void SceneMuntasir::RenderBackground() {
    // Clear to black
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Query actual viewport so this isn't hardcoded to 1920x1080
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    int W = vp[2], H = vp[3];

    // Nebula occupies the top 33% of screen.
    // GL y=0 is at bottom, so top-33% maps to GL y = H*0.67 .. H
    int solidBottom = (int)(H * 0.85f); // top 15%: solid blue
    int gradBottom  = (int)(H * 0.67f); // top 33%: gradient starts here

    glEnable(GL_SCISSOR_TEST);

    // Solid blue band (top 15%)
    glScissor(0, solidBottom, W, H - solidBottom);
    glClearColor(10.f/255.f, 30.f/255.f, 120.f/255.f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // Gradient band (15%–33%): black at bottom, blue at top
    int gradH = solidBottom - gradBottom;
    const int steps = 24;
    for (int i = 0; i < steps; i++) {
        int y0 = gradBottom + (i * gradH) / steps;
        int y1 = gradBottom + ((i + 1) * gradH) / steps;
        float t = (float)i / (steps - 1); // 0=transparent(bottom), 1=solid(top)
        glScissor(0, y0, W, y1 - y0);
        glClearColor(10.f/255.f * t, 30.f/255.f * t, 120.f/255.f * t, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // The gate and the arena floor are drawn over the nebula and still behind all the 3D objects
    if (!environment->IsWarpActive()) {
        if (bossEncounter->IsArenaVisible()) bossArena->RenderBackground();
        if (bossEncounter->IsGateVisible()) bossEncounter->GetGate().RenderBackground();   // the hull goes on top of the floor
    }
}

// Render
void SceneMuntasir::Render() const {
    bool anyWarp = environment->IsWarpActive();

    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT); // color already set by RenderBackground

    if (drawInWireMode) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    else                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glUseProgram(shader->GetProgram());

    glUniform3f(shader->GetUniformID("lightPos"), 0.0f, 50.0f, GameConst::kCameraZ);
    glUniform3f(shader->GetUniformID("viewPos"),  0.0f,  0.0f, GameConst::kCameraZ);

    // The missiles under the ship go first, so the shield glow of the player draws over them
    missileDock.Render(shader, projectionMatrix, viewMatrix);

    // Player always visible during any warp
    player->Render(shader, projectionMatrix, viewMatrix);

    // Enemies, bullets and level geometry hidden during any warp
    if (!anyWarp) {
        glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 0.0f, 1.0f);
        bullet->Render(shader, projectionMatrix, viewMatrix);

        levelDirector->Render(shader, projectionMatrix, viewMatrix);
        asteroid->Render(shader, projectionMatrix, viewMatrix);
        bot01->Render(shader, projectionMatrix, viewMatrix);
        bot02->Render(shader, projectionMatrix, viewMatrix);
        if (bossSpider) bossSpider->Render(shader, projectionMatrix, viewMatrix);
        if (bossBullets) bossBullets->Render(shader, projectionMatrix, viewMatrix);
    }

    // Energy shards — additive emissive spinning orbs
    if (!shards.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glUniform1f(shader->GetUniformID("emissive"), 1.0f);
        glUniform4f(shader->GetUniformID("color"), 1.0f, 0.85f, 0.1f, 0.9f);
        for (int i = 0; i < (int)shards.size(); i++) {
            Matrix4 m = MMath::translate(shards[i].pos) *
                        MMath::rotate(shards[i].angle, Vec3(0.0f, 0.0f, 1.0f)) *
                        MMath::scale(0.12f, 0.12f, 0.12f);
            glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
            shardMesh->Render();
        }
        glUniform1f(shader->GetUniformID("emissive"), 0.0f);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // Shard beacon — satellite marker at death position (manages its own GL state)
    shardBeacon->Render(shader, projectionMatrix, viewMatrix);

    glUseProgram(0);

    // The arena floor covers the stars, so only the open space above and below it shows them
    if (bossArena && bossEncounter->IsArenaVisible() && !anyWarp) {
        float maskTop, maskBottom, maskLeft, maskRight;
        bossArena->GetStarMask(maskTop, maskBottom, maskLeft, maskRight);
        environment->SetStarMask(maskTop, maskBottom, maskLeft, maskRight);

        // the corridor hull covers the whole height of the screen
        if (bossEncounter->IsGateVisible()) {
            bossEncounter->GetGate().GetStarMask(maskTop, maskBottom, maskLeft, maskRight);
            environment->SetStarMask2(maskTop, maskBottom, maskLeft, maskRight);
        }
    }
    else {
        environment->SetStarMask(0.0f, 0.0f);
    }

    // Stars — ImGui draws these on top of 3D (fine; they're small background dots)
    environment->Render();
}

void SceneMuntasir::DrawGui() {
    if (showDebugOverlay) debugOverlay->Draw();

    // Camera Debug
    if (showCameraDebug) {
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 20.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.88f);
        ImGui::Begin("##camdbg", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize   |
            ImGuiWindowFlags_NoMove     | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_AlwaysAutoResize);

        ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "CAMERA DEBUG  [F10]");
        ImGui::Separator();

        bool changed = ImGui::SliderFloat("FOV", &debugCameraFOV, 25.0f, 75.0f, "%.1f deg");

        // Preset buttons
        ImGui::Spacing();
        static const char*  presetLabels[] = { "30deg", "40deg", "48deg", "50deg", "60deg", "70deg" };
        static const float  presetFOVs[]   = {  30.0f,   40.0f,   48.0f,   50.0f,   60.0f,   70.0f };
        for (int i = 0; i < 6; i++) {
            if (ImGui::Button(presetLabels[i])) { debugCameraFOV = presetFOVs[i]; changed = true; }
            ImGui::SameLine();
        }
        ImGui::NewLine();

        // Show derived camera Z
        float halfFov  = debugCameraFOV * GameConst::kPi / 180.0f * 0.5f;
        float dist     = 7.0f / tanf(halfFov);
        float camZ     = GameConst::kWorldZ + dist;
        ImGui::TextDisabled("Camera Z: %.2f   Dist to objects: %.2f", camZ, dist);

        // Dev key reference — collapsed by default, click to expand
        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::CollapsingHeader("DEV KEYS")) {
            ImGui::TextDisabled("F1   SceneSTG (placeholder)");
            ImGui::TextDisabled("F2   SceneJA  (Jacky test scene)");
            ImGui::TextDisabled("F3   SceneMuntasir (skip title)");
            ImGui::TextDisabled("F5   Spider boss test scene");
            ImGui::TextDisabled("F6   Start boss section / skip the gate");
            ImGui::TextDisabled("F7   Kill the spider boss");
            ImGui::TextDisabled("F9   Debug overlay  (Minimal / Detailed)");
            ImGui::TextDisabled("F10  This window");
            ImGui::TextDisabled("Q    Hold 3s — trigger full warp");
            ImGui::TextDisabled("F12  Wireframe toggle");
        }

        ImGui::End();

        // Apply live — rebuild matrices whenever slider or button changed
        if (changed) {
            viewMatrix       = MMath::lookAt(Vec3(0.0f, 0.0f, camZ), Vec3(0.0f, 0.0f, -1.0f), Vec3(0.0f, 1.0f, 0.0f));
            projectionMatrix = MMath::perspective(debugCameraFOV, currentAspect, 0.1f, 100.0f);
            glUseProgram(shader->GetProgram());
            glUniform3f(shader->GetUniformID("viewPos"), 0.0f, 0.0f, camZ);
        }
    }

    if (environment->IsFullWarp()) return;       // hide all HUD during cinematic warp
    hudRenderer->SetCamera(viewMatrix, projectionMatrix);   // the ring must use this frame's camera (full screen and resize change it)
    hudRenderer->SetShowMissileBars(false);                 // the missiles show on the ship now
    hudRenderer->SetShowHeatBar(false);                     // the thermal trace replaces the old bar in the top-left panel
    hudRenderer->DrawSurroundingBars();                     // health and shield bars
    if (!gameOver) {
        float sx, sy, srx, sry;
        if (hudRenderer->GetShieldEllipse(sx, sy, srx, sry))
            shieldFx.Draw(ImGui::GetBackgroundDrawList(), ImVec2(sx, sy), srx, sry);   // electricity around the shield
    }
    hudRenderer->DrawHUD();
    if (!gamePaused && !gameOver)
        targeting->Draw(ImGui::GetBackgroundDrawList(), projectionMatrix, viewMatrix);
    if (!gameOver) {
        float hx, hy, hrx, hry;
        if (hudRenderer->GetShieldEllipse(hx, hy, hrx, hry))
            coreHeat.DrawTraceUnder(ImGui::GetBackgroundDrawList(), ImVec2(hx, hy), hry);   // under the bars, close to the ship
        else
            coreHeat.DrawTrace(ImGui::GetBackgroundDrawList());                             // no ship position: the old corner
        coreHeat.DrawOverlay(ImGui::GetBackgroundDrawList());
    }
    if (bossSpider && bossSpider->IsOnScreen()) {
        hudRenderer->DrawBossBar("SPIDER BOSS", bossSpider->GetHealthFraction(), bossSpider->GetHealthTrailFraction(),
            BossSpider::kPhase2At, BossSpider::kPhase3At);
    }

    // The dash: a red lane and a WARNING at the top while the boss gets ready
    float laneY, laneX, laneStrength;
    if (bossSpider && bossSpider->GetDashLane(laneY, laneX, laneStrength)) {
        hudRenderer->DrawDashLane(laneY, laneX, BossSpider::kDashLaneHalf, laneStrength);
        hudRenderer->DrawAttackWarning("SPIDER BOSS DASH INCOMING", bossSpider->GetDashWarningTime());
    }

    // The big WARNING, after the corridor, right before the boss arrives
    if (bossEncounter->GetStage() == BossEncounter::Stage::WARNING) {
        hudRenderer->DrawBossWarning(bossEncounter->GetWarningTime());
    }

    hudRenderer->DrawPauseMenu();
    hudRenderer->DrawGameOver();

    // The fade and the banner go last, so they cover everything
    hudRenderer->DrawFade(bossEncounter->GetFade());
    hudRenderer->DrawBanner("SPIDER BOSS DEFEATED", "CHECKPOINT", bossEncounter->GetBannerAlpha());
}

// One laser shot. Heat, recoil and the FMOD sound only happen when a laser really leaves the ship.
void SceneMuntasir::FireLaser(float heat) {
    if (player->GetHeatLockdown()) return;                       // overheated
    const size_t before = bullet->GetPositions().size();
    bullet->Spawn(player->GetPosition());
    if (bullet->GetPositions().size() == before) return;         // still on cooldown
    player->IncreaseHeatLevel(heat);
    player->ApplyImpulse(Vec3(-1.5f, 0.0f, 0.0f));               // recoil
    FMOD_manager->PlaySFXEvent(FxSFXLaser);
}

// Damage Player: hurts the ship and drops the music pitch for a moment
void SceneMuntasir::DamagePlayer(float amount) {
    player->TakeDamage(amount);
    FMOD_manager->setMasterPitch(FxHitPitch);
    hitPitchTimeRemain = FxHitDuration + FxHitRecovery;
}
