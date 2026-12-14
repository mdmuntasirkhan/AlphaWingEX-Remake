// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: keyboard and mouse.

#include "SceneGameShared.h"

// HandleEvents
void SceneGame::HandleEvents(const SDL_Event& sdlEvent) {
    // While the title is on, the title menu owns the keyboard and the mouse (only the debug window keys still work)
    // (the same while the death rewind plays: the ship is in pieces, no pause, no shooting)
    if (TitleOn() || deathRewind.Active()) {
        const bool debugKey = sdlEvent.type == SDL_EVENT_KEY_DOWN &&
            (sdlEvent.key.scancode == SDL_SCANCODE_F8 || sdlEvent.key.scancode == SDL_SCANCODE_F9 || sdlEvent.key.scancode == SDL_SCANCODE_F10 ||
             sdlEvent.key.scancode == SDL_SCANCODE_P);
        if (!debugKey) return;
    }

    if (choosingStartingUpgrade) return;

    if (shopWarp) {
        if (upgradeMenuOpen && sdlEvent.type == SDL_EVENT_KEY_DOWN && !sdlEvent.key.repeat &&
            sdlEvent.key.scancode == SDL_SCANCODE_ESCAPE) {
            CloseUpgradeMenu();
        }
            return;
    }

    switch (sdlEvent.type) {
    case SDL_EVENT_KEY_DOWN:
        switch (sdlEvent.key.scancode) {
        case SDL_SCANCODE_ESCAPE:
            if (!gameOver && !sdlEvent.key.repeat) {
                gamePaused = !gamePaused;
                Q_Held = false;
                Q_HoldTimer = 0.0f;
            }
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
        case SDL_SCANCODE_F8:
            // dev key: the look tuner (glow, grain, shake, particles), to tune by eye
            showLookTuner = !showLookTuner;
            break;
        case SDL_SCANCODE_P:
            // the look of the world: smooth, then pixel art, then ASCII art, then back to smooth (the HUD stays sharp)
            look.style = (look.style + 1) % 4;
            lookBadgeTime = ImGui::GetTime();   // show the look badge at the top for a moment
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
            if (!sdlEvent.key.repeat && !gamePaused && !gameOver && !environment->IsWarpActive())
                Q_Held = true;
            break;
        case SDL_SCANCODE_F12:
            drawInWireMode = !drawInWireMode;
            break;
        case SDL_SCANCODE_SPACE:
            if (!gamePaused) FireLaser(kHeatLaserSpace);
            break;
        case SDL_SCANCODE_TAB:
            // switch the lock to the next enemy (Shift + Tab: the previous one)
            if (!gamePaused && !gameOver)
                targeting->CycleTarget((sdlEvent.key.mod & SDL_KMOD_SHIFT) ? -1 : 1);
            break;
        case SDL_SCANCODE_LSHIFT: // both shift for missle
        case SDL_SCANCODE_RSHIFT:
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
                        float d = dx * dx + dy * dy;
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
                    case TargetingSystem::Kind::BOT03:
                        bullet->SpawnHoming(muzzle, MissileTargetType::BOT03,
                            nearestIdx(bot03->GetBot03Positions()), true);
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
                else if (!bot03->GetBot03Positions().empty()) {
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::BOT03, nearestIdx(bot03->GetBot03Positions()));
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
            break;
        default:
            if (!gamePaused) player->HandleEvents(sdlEvent);   // the shield key and the rest of the ship keys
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
        if (gamePaused) break;   // clicks belong to the pause menu, they never fire behind it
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
                    case TargetingSystem::Kind::BOT03:
                        bullet->SpawnHoming(muzzle, MissileTargetType::BOT03,
                            nearestIdx(bot03->GetBot03Positions()), true);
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
                else if (!bot03->GetBot03Positions().empty()) {
                    bullet->SpawnHoming(muzzle,
                        MissileTargetType::BOT03, nearestIdx(bot03->GetBot03Positions()));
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
                    particles.MissileLaunch(muzzle);                    // a small flash and a puff of vapor
                    player->IncreaseHeatLevel(kHeatMissile);           // every missile heats the ship
                    player->ApplyImpulse(Vec3(-3.5f, 0.0f, 0.0f)); // heavier recoil than laser
                }
            }
        }
        break;
    }
}
