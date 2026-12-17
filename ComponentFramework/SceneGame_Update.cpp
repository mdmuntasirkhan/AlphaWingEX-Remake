// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: one frame of the game. Update() runs the steps in order.

#include "SceneGameShared.h"


#include <algorithm>

// Update
void SceneGame::Update(const float frameDt) {
    // frameDt is the real time of this frame. deltaTime becomes the WORLD time below (slowed down while paused).
    float deltaTime = frameDt;
    debugOverlay->Update(deltaTime);
    tapeDue = false;

    // The title shot: while it is on, it owns the camera and the ship and nothing of the game runs.
    // When it ends, the camera is exactly the game camera and the ship is in the left quarter, standing still.
    if (TitleOn()) {
        if (deathRewind.Active()) deathRewind.Tick(deltaTime, titleShot->IsHoldingBeforeJump());   // the flight back, then the wait before the jump
        titleShot->Update(deltaTime, currentAspect, debugCameraFOV, RewindFlightEndX());
        viewMatrix       = titleShot->GetView();
        projectionMatrix = titleShot->GetProjection();
        player->SetPresentationPose(titleShot->GetShipPos(), titleShot->GetShipBank(), titleShot->GetShipPitch(), deltaTime, titleShot->GetShipYaw());
        // The flight from the title into the game is the level's jump (TitleJump.h): the level must not start a second one
        if (titleShot->GetState() == TitleShot::State::TRANSITION) titleWarpStarted = true;
        if (titleShot->Show2DStars()) environment->Update(deltaTime);   // the normal stars come back near the end of the flight
        // The one space goes on behind the title: the planets drift, and when Start is pressed the jump builds up
        // in this same sky (the stars stretch into streaks), then the level's jump takes over at full speed.
        if (journeyReady) {
            journey.aspectGuess = currentAspect;
            // the sky goes away while the camera is behind the ship (it is a flat sky, it only fits the side view) and comes back after
            const bool flying = titleShot->GetState() == TitleShot::State::TRANSITION;
            journey.SetFadeTarget(titleShot->SkyAmount());
            journey.SetFadeRate(flying ? 4.0f : 0.8f);
            journey.SetBodiesVisible(true);   // the planets come in with the title
            // the title's own scene: a black hole and a gas giant that stay while the menu is up, and fly past when the pilot starts
            if (titleShot->IsTitle() && !titleSkyStaged) { journey.StageTitle(); titleSkyStaged = true; }
            if (!titleShot->IsTitle()) journey.ReleaseTitle();
            journey.SetWarp(0.0f);            // the flight draws its own light, the flat sky never stretches
            journey.Update(deltaTime, 1.0f);
        }
        if (FMOD_manager) FMOD_manager->Update();

        // The music: the theme plays on the title and fades out when the pilot starts, and the game music starts from its
        // beginning at that moment and fades in while the title flies into the game
        MusicCarry::Feed();                                                     // keeps the theme looping (MusicCarry.h)
        if (!gameMusicStarted && titleShot->GetState() == TitleShot::State::TRANSITION) {
            FMOD_manager->PlayBGMEvent(FxMainTheme);
            gameMusicStarted = true;
        }
        titleMusicGain = titleShot->TitleMusicGain();
        gameMusicGain  = titleShot->GameMusicGain();
        // right after the end credits the theme is still playing (it lives above the scenes, MusicCarry.h), so the title
        // keeps it at full volume instead of fading it in from silence (until the pilot starts, then the normal fade)
        if (titleMusicCarried) {
            if (titleShot->GetState() == TitleShot::State::TITLE) titleMusicGain = 1.0f;
            else titleMusicCarried = false;
        }
        ApplyMusicGains();
        return;
    }

    // The title is over: the theme is gone and the game music is at full volume
    // (not during the end credits: there the theme is back on purpose, StartEndCredits)
    if (MusicCarry::IsPlaying() && !endCredits.Active()) {
        MusicCarry::Stop();
        titleMusicGain = 0.0f;
        gameMusicGain  = 1.0f;
        if (!gameMusicStarted) { FMOD_manager->PlayBGMEvent(FxMainTheme); gameMusicStarted = true; }
        ApplyMusicGains();
    }

    if (choosingStartingUpgrade) {
        if (FMOD_manager) FMOD_manager->Update();
        return;
    }

    EnsureShatter();
    if (deathRewind.Active()) {
        Q_Held = false;
        Q_HoldTimer = 0.0f;
        if (!deathRewind.InBreak()) {
            UpdateDeathRewind(frameDt);
            return;
        }
    }

    if (endCredits.Active()) { UpdateEndCredits(frameDt); return; }

    if (Q_Held && !deathRewind.Active() && !gamePaused && !gameOver && !environment->IsWarpActive()) {
        Q_HoldTimer += frameDt;
        if (Q_HoldTimer >= 3.0f) {
            Q_Held = false;
            Q_HoldTimer = 0.0f;
            environment->TriggerWarp(10.0f, true);
            shopWarp = true;
            prevWarping = true;
            hudAssemble.Hide();
            hudRenderer->SetPanelFly(0.0f);
            missileDock.SetAssemble(0.0f);
        }

    }

    if (shopWarp) {
        // Advance the visual effects while the gameplay state stays in the original level.
        environment->Update(frameDt);
        lookTime += frameDt;
        FMOD_manager->Update();
        if (journeyReady) {
            journey.SetFadeTarget(0.0f);
            journey.SetFadeRate(0.8f);
            journey.SetWarp(0.0f);
            journey.Update(frameDt, 0.0f);
        }

        if (!environment->IsWarpActive()) {
            shopWarp = false;
        }
        else if (!upgradeMenuOpen && environment->IsWarpHodingAtPeak()) {
            hudRenderer->resetUpgradeMenu();
            upgradeMenuOpen = true;
        }
        return;

    }

    tapeDue = !deathRewind.Active() && !gameOver && rewindTape.Ready() && rewindTape.Due(frameDt);

    // Slow motion pause. timeScale slides toward its target a little every frame (an exponential ease:
    // fast at first, then gently settling), so the world glides into slow motion instead of stopping dead.
    {
        const float target = gamePaused ? kPauseTimeScale : 1.0f;
        const float rate   = gamePaused ? kSlowDownRate : kSpeedUpRate;
        timeScale += (target - timeScale) * (1.0f - std::exp(-rate * frameDt));
        if (!gamePaused && timeScale > 0.998f) timeScale = 1.0f;
        deltaTime = frameDt * timeScale;              // from here on, everything in the world uses the slowed time
        player->SetInputEnabled(!gamePaused);         // the ship does not steer behind the menu
        // the music: 0 = playing, 1 = fully paused. The FMOD Studio event can use a "paused" parameter for the
        // beat loop (see FMOD_PAUSE_LOOP.md); if the event does not have it yet, nothing happens.
        FMOD_manager->setBGMParameter("paused", (1.0f - timeScale) / (1.0f - kPauseTimeScale));
    }
    // The ship has just broken apart: the world runs very slowly, the ship takes no input
    if (deathRewind.InBreak()) {
        deltaTime *= DeathRewind::kBreakWorldSpeed;
        player->SetInputEnabled(false);
        UpdateDeathRewind(frameDt);
    }

    // Health regeneration (grows with the health upgrade), slowed with the world
    player->SetHealth(player->GetHealth() + player->GetHealthRegen() * timeScale);

    // After the player is hit the music pitch drops, then glides back up
    if (hitPitchTimeRemain > 0.0f) {
        hitPitchTimeRemain -= deltaTime;
        if (hitPitchTimeRemain <= FxHitRecovery) {
            float t = 1.0f - hitPitchTimeRemain / FxHitRecovery;
            float blend = t * t * (3.0f - 2.0f * t);
            FMOD_manager->setMasterPitch(FxHitPitch + (FxNormalPitch - FxHitPitch) * blend);
        }
    }

    // The music. In the normal level the level timeline decides it (MUSIC_PHASE events in Level01Script): the build with
    // its riser in the calm parts, and the beat drops when the action starts, like a DJ. Before, the beat only came
    // under half health, so a player who played well never heard it. The boss section keeps its music as it was:
    // under half health the music moves to its second phase. With health regeneration the health goes up and down
    // across the half line all the time, and every crossing told FMOD to switch again, so a riser could be cut off
    // and the beat came in off the grid. Now: phase 2 below 50 percent, back to phase 1 only above 65 percent,
    // and a phase always stays at least 8 seconds, so a riser always gets to finish into its beat.
    {
        const float hp = player->GetHealth(), maxHp = player->GetMaxHealth();
        musicPhaseHold = std::max(0.0f, musicPhaseHold - frameDt);
        if (musicPhaseHold <= 0.0f) {
            if (!musicPhase2 && hp <= maxHp * 0.50f)     { musicPhase2 = true;  musicPhaseHold = 8.0f; }
            else if (musicPhase2 && hp >= maxHp * 0.65f) { musicPhase2 = false; musicPhaseHold = 8.0f; }
        }
        if (bossEncounter->IsActive())
            FMOD_manager->setBGMintiensive(musicPhase2 ? FxPhase2 : FxPhase1);            // the boss: as before
        else
            FMOD_manager->setBGMintiensive(levelMusicPhase >= 2 ? FxPhase2 : FxPhase1);    // the normal level: the timeline
    }
    FMOD_manager->Update();

    // Cooldown timers
    if (explosionCooldownTimer > 0.0f)
        explosionCooldownTimer -= deltaTime;
    if (bossShockTimer > 0.0f) bossShockTimer -= deltaTime;   // the boss body's shock can come again
    if (shieldHitCooldownTimer > 0.0f)
        shieldHitCooldownTimer -= deltaTime;


    // Periodic auto-save (only while alive)
    if (!gameOver && !deathRewind.Active()) {
        autoSaveTimer += deltaTime;
        if (autoSaveTimer >= kAutoSaveInterval) {
            autoSaveTimer = 0.0f;
            SaveGame();
        }
    }

    // The look: the grain moves, the shake fades out, the particles fly (they keep going after a game over too)
    lookTime += deltaTime;
    shakeAmount = std::max(0.0f, shakeAmount - deltaTime * 0.06f);        // fades out in about a tenth of a second per 0.006
    if (shakeAmount > 0.0f) {
        shakeX = shakeAmount * ((float)rand() / RAND_MAX * 2.0f - 1.0f);
        shakeY = shakeAmount * ((float)rand() / RAND_MAX * 2.0f - 1.0f);
    } else {
        shakeX = shakeY = 0.0f;
    }

    // The tiny pause on a kill: the world stands still for a few hundredths of a second, so the hit feels heavy
    float worldDt = deltaTime;
    if (hitStopTimer > 0.0f) {
        hitStopTimer -= deltaTime;
        worldDt = 0.0f;
    }
    // Shield slow motion (SceneGame.h): the world glides into slow motion the moment the shield goes on, the player keeps the normal time.
    // The electric shield effect and the shield sounds follow the same shield use, so they move together with it.
    {
        float target = 1.0f;
        if (player->IsShieldActive() && !gamePaused && !gameOver) {
            const float used = 1.0f - player->GetShieldChargeFraction();             // 0 = full, 1 = empty
            float k = std::clamp((used - kShieldSlowDeepen) / (1.0f - kShieldSlowDeepen), 0.0f, 1.0f);
            k = k * k * (3.0f - 2.0f * k);                                           // smoothstep: a soft step from On to End
            target = kShieldSlowOn + (kShieldSlowEnd - kShieldSlowOn) * k;
        }
        const float rate = (target < shieldTimeScale) ? kShieldSlowFollow : kShieldSlowRecover;
        shieldTimeScale += (target - shieldTimeScale) * (1.0f - std::exp(-rate * frameDt));
        if (target >= 1.0f && shieldTimeScale > 0.998f) shieldTimeScale = 1.0f;
    }
    const float playerDt = worldDt;   // the player's time: paused slow motion and the hit stop, but not the shield slow motion
    worldDt *= shieldTimeScale;

    particles.Update(worldDt);

    // The space journey (the background): it moves with the world, stops and hides during the warp, fades in after it.
    // No black holes in the boss fight. A black hole pulls the player toward it.
    if (journeyReady) {
        const bool warp = environment->IsWarpActive();
        if (!warp) shopWarp = false;
        journey.aspectGuess = currentAspect;
        journey.SetAllowBlackHoles(!bossEncounter->IsActive());
        journey.SetQuiet(bossEncounter->IsActive());   // no new planets in the boss arena
        // The level's jumps (the start, the exit) happen in this same sky: the streaks follow the jump's speed.
        // The Q warp (Jacky's shop, later) keeps its own look for now: the sky hides and stops, like before.
        journey.SetFadeTarget(1.0f);
        journey.SetFadeRate(0.8f);
        journey.SetBodiesVisible(true);
        journey.SetWarp(environment->WarpAmount());
        journey.Update(worldDt, 1.0f);
        if (!warp && !gameOver) {
            const Vec3 p = player->GetPosition();
            const Vec3 g = journey.Gravity(p.x, p.y);
            player->ApplyImpulse(Vec3(g.x * worldDt, g.y * worldDt, 0.0f));
        }
    }

    // The missiles in flight: an engine flame and a vapor trail that follows the curve (warp hides them, so no trail then)
    if (worldDt > 0.0f && !environment->IsWarpActive() && !TitleOn()) {
        const std::vector<Vec3>& mp = bullet->GetMissilePositions();
        const std::vector<Vec3>& mv = bullet->GetMissileVelocities();
        const float back = 0.62f * MissileDock::kScale;          // from the middle of the missile to its back (mesh x -0.62)
        for (int i = 0; i < (int)mp.size(); i++) {
            const float spd = sqrtf(mv[i].x * mv[i].x + mv[i].y * mv[i].y);
            if (spd < 0.001f) continue;
            const Vec3 dir(mv[i].x / spd, mv[i].y / spd, 0.0f);
            const Vec3 nozzle(mp[i].x - dir.x * back, mp[i].y - dir.y * back, mp[i].z);
            const Vec3 prev(nozzle.x - mv[i].x * worldDt, nozzle.y - mv[i].y * worldDt, nozzle.z);   // where it was last frame
            particles.MissileExhaust(nozzle, prev, dir, worldDt);
        }
    }

    if (gameOver) return;

    UpdateWorld(worldDt, playerDt);      // level timeline, player, enemies, bullets, boss, stars
    UpdateEnemyShots(worldDt);           // the new enemy bullets: they move, and they hit the ship or the shield
    UpdateShardsAndBeacon(worldDt);      // shards, the lost shard beacon, game over check

    // Who hits whom (the order matters, it is the same as before)
    CollideShotsWithEnemies();
    CollideReflectedBullets();
    if (!deathRewind.Active()) {   // the ship in pieces (the death rewind) is not there: nothing crashes into it
        CollideShield();
        CollideBodiesWithPlayer();
        CollideBot02();
        CollideBoss();
    }

    // Phase 3 = Bot02 intro window — pause other spawning during the encounter
    // While the boss section runs there are no new asteroids or bots, only the boss
    bool bossFlowActive = bossEncounter->IsActive();
    bool asteroidsSpawning = !bossTestMode && !bossFlowActive && (currentPhase < 3 || currentPhase >= 4);
    bot01->SetSpawningEnabled(currentPhase != 3 && !bossFlowActive);
    bot03->SetSpawningEnabled(currentPhase != 3 && !bossFlowActive);
    bot03->SetReturnEnabled(!bossFlowActive);   // the dasher keeps coming back until it is killed, but not into the boss fight
    asteroid->SetSpawningEnabled(asteroidsSpawning);

    // Save on each life lost
    int currentLives = player->GetLives();
    if (currentLives < prevLives) {
        SaveGame();
    }
    prevLives = currentLives;
}

// The level timeline, warp, the player, targeting, every enemy and the boss section, the stars
void SceneGame::UpdateWorld(const float deltaTime, const float playerDt) {
    // Advance level timeline and scroll environment chunks
    levelDirector->Update(deltaTime);

    // Trigger warp animations requested by the level script
    if (levelDirector->PopWarpEnterRequest()) {
        // Coming from the title, the flight into the game already was the jump (TitleJump.h): no second jump, the HUD just forms.
        // Without the title (retry, test scenes) the level's own jump starts here.
        if (titleWarpStarted) { titleWarpStarted = false; hudAssemble.Begin(); }
        else if (environment->IsWarpActive()) hudAssemble.Begin(0.9f, 1.0f);
        else { environment->TriggerWarpEnter(6.0f); hudAssemble.Begin(); }
    }
    if (levelDirector->PopWarpExitRequest())  environment->TriggerWarpExit(8.0f);
    if (levelDirector->PopWarpFullRequest())  environment->TriggerWarp(8.0f);

    // The HUD fly-in. The cinematic warp hides the HUD, and it flies in again when that warp ends.
    // A level that does not start with a jump gets a short fly-in at its start.
    if (environment->IsFullWarp())          hudAssemble.Hide();
    else if (!hudAssemble.Started())        hudAssemble.Begin(2.2f);
    hudAssemble.Update(playerDt);
    hudRenderer->SetPanelFly(hudAssemble.Get(HudAssemble::TIMER));
    missileDock.SetAssemble(hudAssemble.Get(HudAssemble::MISSILES));
    targeting->SetAssemble(hudAssemble.Get(HudAssemble::RETICLE));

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
        postWarpTimer -= playerDt;
        if (postWarpTimer < 0.0f) postWarpTimer = 0.0f;
        float t    = 1.0f - (postWarpTimer / kPostWarpEaseDuration);
        float ease = t * t * (3.0f - 2.0f * t);     // smoothstep
        dtMult = 0.35f + ease * 0.65f;
    } else {
        dtMult = 1.0f;
    }
    // the ship and everything that belongs to it run on the player's time (the shield slow motion only slows the world)
    player->Update(dtMult * playerDt);
    const float heatPercent = 100.0f * player->GetHeatLevel() / player->GetMaxHeat();
    coreHeat.Update(playerDt, heatPercent, player->GetHeatLockdown());
    shieldFx.Update(playerDt, 1.0f - player->GetShieldChargeFraction(), player->IsShieldActive(), player->IsShieldRecharging());   // the electricity follows the shield use
    shieldAudio.Update(1.0f - player->GetShieldChargeFraction(), player->IsShieldActive(), sfxVolume);   // and so do the shield sounds
    missileDock.Update(playerDt, player->GetPosition(), bullet->GetMissileCount(), bullet->GetMaxMissiles(), bullet->GetReloadFraction());   // the missiles under the ship

    if (warping) {
        // During a jump nothing can be locked, but the reticle already floats in front of the ship (it flies in with the rest of the HUD).
        // Locking starts when the jump ends.
        targeting->SetMissileInfo(bullet->GetMissileCount(), bullet->GetMissileCooldownFraction());
        targeting->Update(playerDt, player->GetPosition(), std::vector<TargetingSystem::Candidate>());
        bullet->SetLock(false, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 0.0f));
    }

    if (!warping) {
        // The targeting reticle. First list every enemy that can be locked, then give the lock to the bullets.
        // radius is half the size of the model you can see (mesh size times its scale): asteroid 0.3, bot01 0.28, bot02 0.38. The boss is about its hit area.
        {
            std::vector<TargetingSystem::Candidate> candidates;
            const Vec3 noVel(0.0f, 0.0f, 0.0f);
            const Vec3 asteroidVel(-asteroid->GetAsteroidSpeed(), 0.0f, 0.0f);
            const Vec3 bot01Vel(-bot01->GetBot01Speed(), 0.0f, 0.0f);
            const Vec3 bot03Vel(-bot03->GetBot03Speed(), 0.0f, 0.0f);
            // hp and maxHp are only for the readout next to the reticle
            for (int i = 0; i < (int)asteroid->GetAsteroidPositions().size(); i++)
                candidates.push_back({ asteroid->GetAsteroidPositions()[i], asteroidVel, 0.30f, TargetingSystem::Kind::ASTEROID,
                                       asteroid->GetAsteroidHP(i), Asteroid::GetLargeMaxHP() });
            for (int i = 0; i < (int)bot01->GetBot01Positions().size(); i++)
                candidates.push_back({ bot01->GetBot01Positions()[i], bot01Vel, 0.28f, TargetingSystem::Kind::BOT01,
                                       bot01->GetHP(i), Bot01::GetMaxHP() });
            for (int i = 0; i < (int)bot03->GetBot03Positions().size(); i++)
                candidates.push_back({ bot03->GetBot03Positions()[i], bot03Vel, 0.28f, TargetingSystem::Kind::BOT03,
                                       bot03->GetHP(i), Bot03::GetMaxHP() });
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
            targeting->Update(playerDt, player->GetPosition(), candidates);   // the lock-on is the player's: it keeps the player's time
            bullet->SetLock(targeting->IsLocked(), targeting->GetLockPos(), targeting->GetLockVel());
        }

        // The player's missiles can lock on to the boss. It goes at the end of the Bot02 list, so no other code changes.
        std::vector<Vec3> bot02Targets = bot02->GetPositions();
        if (bossSpider && bossSpider->IsAlive()) bot02Targets.push_back(bossSpider->GetPosition());

        // the player's lasers and missiles slow down with the world too (like the pause), so you can watch them fly and aim
        bullet->Update(deltaTime,
            asteroid->GetAsteroidPositions(), Vec3(-asteroid->GetAsteroidSpeed(), 0.0f, 0.0f),
            bot01->GetBot01Positions(),       Vec3(-bot01->GetBot01Speed(), 0.0f, 0.0f),
            bot02Targets,                     Vec3(0.0f, 0.0f, 0.0f),
            bot03->GetBot03Positions(),       Vec3(-bot03->GetBot03Speed(), 0.0f, 0.0f));
        asteroid->Update(deltaTime);
        // the burning rock pieces: the asteroid's burn state machine says where fire is, the particles draw it
        for (const Asteroid::FireEvent& e : asteroid->GetFireEvents()) {
            switch (e.kind) {
            case Asteroid::FireKind::FLAME:      particles.RockFlame(e.pos, false); break;
            case Asteroid::FireKind::DIM_FLAME:  particles.RockFlame(e.pos, true);  break;
            case Asteroid::FireKind::CHIP_FLAME: particles.RockChipFlame(e.pos);    break;
            case Asteroid::FireKind::CHIP_SPARK: particles.RockChipSpark(e.pos);    break;
            case Asteroid::FireKind::CRACK:      particles.RockCrack(e.pos, e.sparks, e.flash); break;
            }
        }
        asteroid->GetFireEvents().clear();
        bot01->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);
        bot01->UpdateShields(deltaTime, bullet->GetMissilePositions());
        bot03->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);
        bot03->UpdateShields(deltaTime, bullet->GetMissilePositions());   // the electric shield comes up when a missile gets close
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
                shardCount += powerCells.TotalValue();
                powerCells.Clear();
                SaveGame();
            }

            // the section is over: the Spider boss is the end of the game, so the credits roll (the timeline stays held)
            if (bossEncounter->PopFinished()) StartEndCredits();
        }

        // The floor is faster while the arena slides in. The boss's legs follow it.
        bossArena->SetScrollSpeed(bossEncounter->GetFloorSpeed());
        bossSpider->SetFloorSpeed(bossArena->GetScrollSpeed());

        if (bossSpider) bossSpider->Update(deltaTime, player->GetPosition().x, player->GetPosition().y);
        if (bossBullets) bossBullets->Update(deltaTime, player->GetPosition(), player->GetVelocity());
        if (bossArena) bossArena->Update(deltaTime);
    }

    environment->Update(deltaTime);
}

// The new enemy bullets (EnemyShots.h). They move in world time, so the shield slow motion and the pause slow them down.
// The shield eats them (a spark and the shield sound), without the shield they hurt. Nothing moves during a jump.
void SceneGame::UpdateEnemyShots(const float worldDt) {
    shotTime += worldDt;
    if (environment->IsWarpActive() || TitleOn()) return;
    const Vec3 p = player->GetPosition();
    enemyShots.Update(worldDt, p, GameConst::kWorldBoundX + 3.0f, GameConst::kWorldBoundY + 3.0f);

    const EnemyShots::HitReport r = enemyShots.CollidePlayer(p, player->IsShieldActive(),
                                                           player->GetShieldRadiusX(), player->GetShieldRadiusY());
    for (const Vec3& at : r.absorbed) particles.HitSparks(at);
    if (!r.absorbed.empty() && shieldHitCooldownTimer <= 0.0f) {
        FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
        shieldHitCooldownTimer = kShieldHitCooldown;
    }
    if (r.hits > 0) {
        DamagePlayer(r.damage);
        particles.PlayerHit(p);
    }
}

// Shard physics, the lost shard beacon and the game over check
void SceneGame::UpdateShardsAndBeacon(const float deltaTime) {
    // While the death rewind plays, the ship is in pieces: it picks nothing up, and the beacon of the cells it just lost
    // must not come out yet. (Before this, the slow motion moved the level clock past the death moment, the beacon came
    // out at once right where the ship broke, the dead ship "collected" it, and RETRY then set the cells back to 0.)
    if (deathRewind.Active()) return;

    UpdatePowerCells(deltaTime);   // the power cells: magnetic fields, arcs, collect
    const Vec3 ppos = player->GetPosition();

    // Shard beacon — activate when level timeline reaches recorded death moment
    if (!shardBeacon->IsActive() && beaconTriggerTime > 0.0f &&
        levelDirector->GetTime() >= beaconTriggerTime) {
        shardBeacon->Place(
            Vec3(SaveData::current.lostShardPosX,
                 SaveData::current.lostShardPosY, -10.0f),
            SaveData::current.lostShardCount);
        beaconTriggerTime = 0.0f;
    }

    // Update animation, the magnetic field (an arc reels it to the ship, it snaps if you pull away), then check pickup
    shardBeacon->Update(deltaTime);
    const EnemyShots::Color cyan{ PowerCells::kBody[0], PowerCells::kBody[1], PowerCells::kBody[2] };
    if (shardBeacon->UpdateMagnet(deltaTime, ppos)) {
        const Vec3 b = shardBeacon->GetPosition();
        enemyShots.Pop(Vec3((b.x + ppos.x) * 0.5f, (b.y + ppos.y) * 0.5f, b.z), cyan, 0.8f);   // the arc broke
    }
    const Vec3 beaconAt = shardBeacon->GetPosition();
    int recovered = shardBeacon->TryCollect(ppos);
    if (recovered > 0) {
        shardCount += recovered;
        // it opens: a ring of light, and the cells it held stream into the counter one after the other (the number rolls up)
        enemyShots.Ripple(beaconAt, cyan, 2.2f);
        enemyShots.Pop(beaconAt, EnemyShots::Color{ 0.8f, 0.95f, 1.0f }, 1.4f);
        particles.Explosion(beaconAt, 0.6f);
        int left = recovered, i = 0;
        while (left > 0) {
            const int v = left >= 5 ? 5 : 1;
            cellFlyers.push_back({ beaconAt, -0.06f * (float)i, v });
            left -= v; i++;
        }
        SaveData::current.hasLostShards  = false;
        SaveData::current.lostShardPosX  = 0.0f;
        SaveData::current.lostShardPosY  = 0.0f;
        SaveData::current.lostShardCount = 0;
        SaveData::current.deathLevelTime = 0.0f;
        beaconTriggerTime = 0.0f;
        SaveGame();
    }

    // Check game over
    if (player->IsGameOver() && !deathRewind.Active()) {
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
        // A ship that can break apart rewinds time (DeathRewind.h); the others show GAME OVER
        if (CanDeathRewind()) StartDeathRewind();
        else gameOver = true;
    }
}

// The power cells (PowerCells.h): each one locks to the ship with an arc when you fly into its field, and the arc
// snaps if you pull away too hard. A collected cell counts right away (so it is never lost), and a small copy flies
// to the counter on the HUD, where the number rolls up when it lands.
void SceneGame::UpdatePowerCells(const float worldDt) {
    const Vec3 ppos = player->GetPosition();
    powerCells.Update(worldDt, ppos, GameConst::kCullX, GameConst::kSpawnX, 10.0f, cellsCollected, cellsSnapped);
    const EnemyShots::Color cyan{ PowerCells::kBody[0], PowerCells::kBody[1], PowerCells::kBody[2] };
    for (const PowerCells::Event& e : cellsCollected) {
        shardCount += e.value;
        cellFlyers.push_back({ ppos, 0.0f, e.value });
        enemyShots.Ripple(ppos, cyan, e.value > 1 ? 1.1f : 0.7f);   // a ring of light on the ship
    }
    for (const Vec3& at : cellsSnapped) {                              // the arc broke: a little burst of sparks where it was
        enemyShots.Pop(at, cyan, 0.5f);
        enemyShots.Muzzle(at, EnemyShots::Color{ 0.8f, 0.95f, 1.0f }, 0.35f);
    }
    for (int i = (int)cellFlyers.size() - 1; i >= 0; i--) {
        cellFlyers[i].t += worldDt / kCellFlyTime;   // a flyer can start below 0: it waits its turn (the beacon's cells go one by one)
        if (cellFlyers[i].t >= 1.0f) { cellCounterPop = 1.0f; cellFlyers.erase(cellFlyers.begin() + i); }
    }
    cellCounterPop = std::max(0.0f, cellCounterPop - worldDt * 3.5f);
}

// The death rewind: the clock, where the pieces are, and the point the camera push zooms toward (the lens does the zoom).
// When the flight into the level starts playing backwards, the level is put back to its start (you cannot see it then).
void SceneGame::UpdateDeathRewind(const float frameDt) {
    if (deathRewind.Tick(frameDt, false)) {
        ResetRunForRetry();
        titleShot->BeginRewind();
        Update(0.0f);   // the title takes the camera and the ship on this same frame
        return;
    }
    rewindShipPos = deathRewind.ShipPos(rewindTape, Vec3(RewindFlightEndX(), 0.0f, GameConst::kWorldZ));
    const Vec4 c = projectionMatrix * viewMatrix * Vec4(rewindShipPos.x, rewindShipPos.y, rewindShipPos.z, 1.0f);
    if (std::fabs(c.w) > 1e-5f) { rewindZoomNdc[0] = c.x / c.w; rewindZoomNdc[1] = c.y / c.w; }
    if (!deathRewind.InBreak()) {   // the rest of Update does not run while the tape plays: keep the sound and the grain going
        if (FMOD_manager) FMOD_manager->Update();
        lookTime += frameDt;
    }
}

// The end credits start: no more input, no HUD (DrawGui), the ship starts to glide to the left quarter
void SceneGame::StartEndCredits() {
    endCredits.Begin(true);   // with THE END at the end, which holds on screen while the title loads
    endCreditsFrom    = player->GetPosition();
    endCreditsTime    = 0.0f;
    endCreditsLeaving = false;
    player->SetInputEnabled(false);
    SaveGame();
    // The music of the ending: the game music fades out and the title theme (the Alpha Wing EX remix) fades in
    // over the first seconds of the credits, so the game ends on the theme and the title can carry it on.
    // (it plays on MusicCarry, the music player above the scenes, so it keeps going when the title is loaded)
    titleMusicGain = 0.0f;
    ApplyMusicGains();
    MusicCarry::Start();
}

// While the credits roll: the sky keeps moving, the particles finish, the ship floats where the title leaves it.
// Nothing else of the game runs (no enemies, no timeline). When the credits end, back to the title.
void SceneGame::UpdateEndCredits(const float frameDt) {
    endCreditsTime += frameDt;
    lookTime += frameDt;
    shakeAmount = 0.0f; shakeX = shakeY = 0.0f;
    particles.Update(frameDt);
    environment->Update(frameDt);
    if (journeyReady) {
        journey.aspectGuess = currentAspect;
        journey.SetAllowBlackHoles(true);
        journey.SetQuiet(false);
        journey.SetFadeTarget(1.0f);
        journey.SetFadeRate(0.8f);
        journey.SetBodiesVisible(true);
        journey.SetWarp(0.0f);
        journey.Update(frameDt, 1.0f);
    }
    // the ship glides to the left quarter in 3 s, then floats (a slow bob and a little roll)
    const float k = std::min(1.0f, endCreditsTime / 3.0f);
    const float e = k * k * (3.0f - 2.0f * k);
    const Vec3 to(RewindFlightEndX(), 0.0f, GameConst::kWorldZ);
    const Vec3 p(endCreditsFrom.x + (to.x - endCreditsFrom.x) * e,
                 endCreditsFrom.y + (to.y - endCreditsFrom.y) * e + 0.06f * sinf(endCreditsTime * 1.3f) * e,
                 to.z);
    player->SetPresentationPose(p, 4.0f * sinf(endCreditsTime * 0.75f), 0.0f, frameDt);
    if (FMOD_manager) FMOD_manager->Update();
    // the music: the game music fades out and the title theme fades in over 4 s, and the theme keeps looping
    MusicCarry::Feed();
    {
        const float m = std::min(1.0f, endCreditsTime / 4.0f);
        const float s = m * m * (3.0f - 2.0f * m);
        titleMusicGain = s;
        gameMusicGain  = 1.0f - s;
        ApplyMusicGains();
    }
    if (endCredits.Done() && !endCreditsLeaving) {
        endCreditsLeaving = true;
        SceneSwitcher::Request(GameScene::GAME);   // back to the title, the same way as the Escape menu
    }
}
