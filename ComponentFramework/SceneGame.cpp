// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: building the scene (constructor, OnCreate) and tearing it down (OnDestroy).
//         The other parts are in SceneGame_Input, _Update, _Collisions, _Actions and _Render.

#include "SceneGameShared.h"
#include "MeshPaths.h"
#include <algorithm>

SceneGame::SceneGame(bool bossTestMode_) :
    levelDirector{ nullptr },
    player{ nullptr },
    asteroid{ nullptr },
    bot01{ nullptr },
    bot02{ nullptr },
    bot03{ nullptr },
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
    shardBeacon{ nullptr },
    beaconTriggerTime{ 0.0f },
    prevLives{ 3 },
    titleShot{ nullptr },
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
    musicVolume{ 0.2f },
    sfxVolume{ 0.15f },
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
    Debug::Info("Created SceneGame: ", __FILE__, __LINE__);
}

// Destructor
SceneGame::~SceneGame() {
    Debug::Info("Deleted SceneGame: ", __FILE__, __LINE__);
}

// OnCreate
bool SceneGame::OnCreate() {
    Debug::Info("Loading assets SceneGame: ", __FILE__, __LINE__);

    // Player
    player = new Player();
    if (player->OnCreate(MeshPath::kPlayerShip) == false) {
        std::cout << "Player failed to load!\n";
        return false;
    }

    // Asteroid
    asteroid = new Asteroid();
    if (asteroid->OnCreate(MeshPath::kAsteroid) == false) {
        std::cout << "Asteroid failed to load!\n";
        return false;
    }

    // Bot03 (Jacky): the same mesh as Bot01, drawn red; it dashes or carries the electric shield
    bot03 = new Bot03();
    if (bot03->OnCreate(MeshPath::kBot01, MeshPath::kAsteroid) == false) {
        std::cout << "Bot03 failed to load!\n";
        return false;
    }

    // Bot01
    bot01 = new Bot01();
    if (bot01->OnCreate(MeshPath::kBot01,
        MeshPath::kAsteroid) == false) {
        std::cout << "Bot01 failed to load!\n";
        return false;
    }

    // Bot02
    bot02 = new Bot02();
    if (bot02->OnCreate(
        MeshPath::kBot02,
        MeshPath::kBot02Cockpit,
        MeshPath::kBot02Fin,
        MeshPath::kBot02Thrust,
        MeshPath::kAsteroid,
        MeshPath::kBot02Bullet) == false) {
        std::cout << "Bot02 failed to load!\n";
        return false;
    }

    // Spider boss, its bullets, the steel floor and the gate. They are built in every game, so there is no loading stutter
    // when the boss section starts. The boss does nothing until the encounter activates it.
    bossBullets = new BossBullets();
    if (bossBullets->OnCreate(MeshPath::kBot02Bullet,
        MeshPath::kPlayerMissile) == false) {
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
    if (bullet->OnCreate(MeshPath::kPlayerBullet,
        MeshPath::kPlayerMissile) == false) {
        std::cout << "Bullet failed to load!\n";
        return false;
    }
    bullet->SetMissileScale(MissileDock::kScale);   // the flying missile is as big as the one on the ship
    if (missileDock.OnCreate(MeshPath::kPlayerMissile) == false) {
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

    // Power cell meshes (the currency, and the counter icon on the HUD)
    if (!powerCells.OnCreate()) {
        std::cout << "Power cell meshes not found (meshes/PowerCell)!\n";
        return false;
    }

    // Shader
    shader = new Shader("shaders/alphaWingVert.glsl", "shaders/alphaWingFrag.glsl");
    if (shader->OnCreate() == false) {
        std::cout << "Shader failed!\n";
        return false;
    }

    // The look: the camera lens (glow, grain) and the particles. If the lens can not be made, the game draws as before.
    postReady = post.OnCreate();
    if (!postReady) std::cout << "The glow (IntroPost) could not be made, the game draws without it\n";
    gpuTimer.Init();
    journeyReady = journey.Ensure();   // made once for the whole game (the intro may have made it already)   // if the shader is missing the old background stays
    if (!particles.OnCreate()) std::cout << "The particle shader could not be made, no particles\n";
    if (!shotRenderer.OnCreate()) std::cout << "The enemy bullet shader could not be made, enemy bullets are invisible\n";
    if (!rewindTape.Create()) std::cout << "The rewind tape could not be made, a death shows GAME OVER\n";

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

    // Audio Setup — streams are owned by soundManager; SceneGame just borrows pipes
    soundManager = new SoundManager();
    soundManager->OnCreate();

    static constexpr int kGeneralSfxPipe = 0; // sfxLaser, sfxExplosion, sfxMissileHit, sfxShieldHit, player shield sfx
    static constexpr int kLaserHitPipe   = 1; // cleared before each play for instant response
    static constexpr int kHoverPipe      = 2; // UI hover clicks

    // the volume the player has (settings.dat, never under 0.45 at the start, see SaveData::LoadMachineSettings)
    musicVolume = SaveData::current.musicVolume;
    sfxVolume   = SaveData::current.sfxVolume;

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

    // Music: the game music is the dynamic FMOD track below (no wav file is loaded)

    // FMOD: banks, dynamic music and sound events (same as SceneMain)
    FMOD_manager = std::make_unique<FMOD_AudioManager>();
    FMOD_manager->OnCreate();
    FMOD_manager->loadBank("Master", "audio/bank/Master.bank");
    FMOD_manager->loadBank("Master_String", "audio/bank/Master.strings.bank");
    FMOD_manager->loadBank("Master_Bus", "audio/bank/Bus.bank");
    FMOD_manager->loadBank(FxMainBank, "audio/bank/AlphaWingEX.bank");

    FMOD_manager->loadEvent(FxMainTheme, "event:/BGM/BGM-Dynamic");
    FMOD_manager->setMasterPitch(FxNormalPitch);
    FMOD_manager->SetBGMVolume(0.0f);
    if (bossTestMode) {
        // no title in the test scene: the game music starts at once (the title starts it when the pilot is ready)
        FMOD_manager->PlayBGMEvent(FxMainTheme);
        gameMusicStarted = true;
        gameMusicGain = 1.0f;
    } else {
        gameMusicGain = 0.0f;
    }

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

    // The shard beacon, then the pilot's saved state goes onto the world (also done again when a pilot is picked on the title)
    shardBeacon = new ShardBeacon();
    if (!shardBeacon->OnCreate()) return false;
    shardBeacon->SetScale(0.5f);   // twice the title's size: a lost bag of power cells must be easy to see
    ApplySaveToWorld();

    // Level director — loads all environment chunk meshes up front, no runtime stutter when events fire
    levelDirector = new LevelDirector();
    levelDirector->SetPhaseCallback([this](int id) { currentPhase = id; });
    levelDirector->SetBot01Callback([this](int count, float interval, bool shielded) {
        bot01->TriggerWave(shielded ? Bot01WaveType::SHIELDED : Bot01WaveType::STANDARD,
                           count, interval);
    });
    // MUSIC_PHASE: the level decides the music (build in the calm parts, the beat drops when the action starts)
    levelDirector->SetMusicCallback([this](int phase) { levelMusicPhase = phase; });
    levelDirector->SetBot01PincerCallback([this]() {
        bot01->TriggerWave(Bot01WaveType::PINCER, 2, 0.0f);
    });
    levelDirector->SetBot02Callback([this]() {
        if (bot02->GetCount() == 0)
            bot02->Spawn(player->GetPosition().y);
    });
    // SPAWN_BOT03: phaseId picks the kind (0 dash, 1 shielded, 2 pincer pair, 3 standard), scale = how many, scrollSpeed = seconds between them
    levelDirector->SetBot03Callback([this](int kind, int count, float interval) {
        static const Bot03WaveType kinds[4] = { Bot03WaveType::DASH, Bot03WaveType::SHIELDED, Bot03WaveType::PINCER, Bot03WaveType::STANDARD };
        bot03->TriggerWave(kinds[std::max(0, std::min(3, kind))], std::max(1, count), interval);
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
    hudCtx.bot03             = bot03;
    hudCtx.bgmPlayer         = bgmPlayer;
    hudCtx.sfxPlayer         = sfxPlayer;
    hudCtx.sfxLaserHitStream = sfxLaserHitStream;
    hudCtx.hoverStream       = hoverStream;
    hudCtx.uiClickSound      = uiClickSound;
    hudCtx.gamePaused        = &gamePaused;
    hudCtx.gameOver          = &gameOver;
    hudCtx.score             = &score;
    hudCtx.shardCount        = &shardCount;
    hudCtx.upgradeTree       = &upgradeTree;
    hudCtx.tryPurchaseUpgrade = [this](UpgradeTree::Upgrade id) {
            return upgradeMenuOpen && upgradeTree.purchaseUpgrade(id, shardCount, *player);
        };
    hudCtx.currentPhase      = &currentPhase;
    hudCtx.prevLives         = &prevLives;
    hudCtx.autoSaveTimer     = &autoSaveTimer;
    hudCtx.beaconTriggerTime = &beaconTriggerTime;
    hudCtx.Q_Held            = &Q_Held;
    hudCtx.Q_HoldTimer       = &Q_HoldTimer;
    hudCtx.musicVolume       = &musicVolume;
    hudCtx.sfxVolume         = &sfxVolume;
    hudCtx.clearShards       = [this]() { powerCells.Clear(); cellFlyers.clear(); };
    hudCtx.resetBoss         = [this]() { ResetBossFight(); };
    if (!bossTestMode) hudCtx.retryRun = [this]() { ResetRunForRetry(); };
    hudCtx.fmod_manager      = FMOD_manager.get();   // the pause menu sliders and UI clicks use FMOD
    hudCtx.viewMatrix        = viewMatrix;           // the ring around the ship needs the camera
    hudCtx.projectionMatrix  = projectionMatrix;
    hudRenderer->Init(hudCtx);

    targeting = new TargetingSystem();

    // The title as one continuous shot (not in the F5 boss test scene)
    if (!bossTestMode) {
        titleShot = new TitleShot();
        if (!titleShot->OnCreate()) return false;
        titleShot->SetExternalSky(journeyReady);   // the title shows the space journey (planets and all), not its own nebula
        titleShot->SetMenuSounds([this]() { FMOD_manager->PlaySFXEvent(FxUIClick); },
                                 [this]() { FMOD_manager->PlaySFXEvent(FxUIClick); });

        // The title music: the Alpha Wing EX theme on the music stream. Two copies are queued so the loop is seamless
        // (Update queues another one before they run out). It starts silent and fades up with the title.
        // It plays on MusicCarry (MusicCarry.h), a music player above the scenes: if the end credits are still playing
        // the theme, it simply carries on at full volume, with no break while this scene was loading.
        titleMusicCarried = MusicCarry::IsPlaying();
        titleMusicGain = titleMusicCarried ? 1.0f : 0.0f;
        ApplyMusicGains();
        MusicCarry::Start();
    }

    return true;
}

void SceneGame::OnVideoChanged(int w, int h) {
    currentAspect = static_cast<float>(w) / static_cast<float>(h);
    GameConst::ComputeWorldBounds(currentAspect);
    projectionMatrix = MMath::perspective(debugCameraFOV, currentAspect, 0.1f, 100.0f);
    environment->OnResize((float)w, (float)h);
}

// OnDestroy
void SceneGame::OnDestroy() {
    Debug::Info("Deleting assets SceneGame: ", __FILE__, __LINE__);
    post.OnDestroy();
    // (the shared journey is not destroyed here: it goes on in the next scene)
    gpuTimer.Destroy();
    particles.OnDestroy();
    shotRenderer.OnDestroy();
    rewindTape.Destroy();
    shipShatter.Destroy();
    enemyShots.Clear();
    Fonts::SetLook(0);   // other scenes (intro, logos) use the smooth look and fonts

    // On a complete death: reset only run-specific fields so the next load starts fresh.
    // highScore was committed at gameover detection; shard pile was saved at last life loss.
    // On a normal mid run exit: full mid session save so the player can resume.
    if (TitleOn()) {
        // quit from the title: nothing was played, keep the save exactly as it is
    } else if (gameOver) {
        SaveData::current.lives       = 3;
        SaveData::current.health      = 100.0f;
        SaveData::current.score       = 0;
        SaveData::current.shardCount  = 0;
        SaveData::current.posX        = 0.0f;
        SaveData::current.posY        = 0.0f;
        SaveData::current.waveTime    = 0.0f;
        SaveData::current.startingUpgrade = -1;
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

    // Power cells
    powerCells.OnDestroy();
    cellFlyers.clear();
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

    if (bot03) {
        bot03->OnDestroy();
        delete bot03;
        bot03 = nullptr;
    }
    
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
    if (titleTheme) {
        titleTheme->OnDestroy();
        delete titleTheme;
        titleTheme = nullptr;
    }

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

    if (titleShot) {
        titleShot->OnDestroy();
        delete titleShot;
        titleShot = nullptr;
    }
}
