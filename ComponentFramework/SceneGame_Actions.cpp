// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: actions the scene takes (save, boss reset, shards, laser shot, player damage).

#include "SceneGameShared.h"
#include "ShipCatalog.h"
#include "MeshPaths.h"
#include <algorithm>
#include <random>

void SceneGame::RollStartingUpgrades() {
    if (!enableStartingUpgradeMenu) return; // disable starting upgrade if enable startinging upgrade menu = false

    std::array<UpgradeTree::Upgrade, static_cast<std::size_t>(UpgradeTree::Upgrade::COUNT)> pool{};
    static_assert(pool.size() >= std::tuple_size_v<decltype(startingUpgradeChoices)>);
    for (std::size_t i = 0; i < pool.size(); ++i) {
        pool[i] = static_cast<UpgradeTree::Upgrade>(i);
    }
    static std::mt19937 rng(std::random_device{}());
    std::shuffle(pool.begin(), pool.end(), rng);
    std::copy_n(pool.begin(), startingUpgradeChoices.size(), startingUpgradeChoices.begin());
    choosingStartingUpgrade = true;
}

void SceneGame::PrepareStartingUpgrade() {
    const int savedUpgrade = SaveData::current.startingUpgrade;
    if (savedUpgrade >= 0 && savedUpgrade < static_cast<int>(UpgradeTree::Upgrade::COUNT)) {
        upgradeTree.grantFreeLevels(static_cast<UpgradeTree::Upgrade>(savedUpgrade), kStartingUpgradeLevels, *player);
    } else if (SaveData::current.waveTime <= 0.0f) {
        RollStartingUpgrades();
    }
}

// Put the pilot in SaveData::current onto the world. Runs when the scene is built, and again when a pilot is
// picked on the title (New Game or Load Game).
void SceneGame::ApplySaveToWorld() {
    shardCount = SaveData::current.shardCount;
    score      = SaveData::current.score;

    player->SetHealth  (SaveData::current.health);
    player->SetLives   (SaveData::current.lives);
    player->SetPosition(SaveData::current.posX, SaveData::current.posY);

    bot01->SetTotalTime(SaveData::current.waveTime);

    // Shard beacon: satellite marker placed at the death position
    shardBeacon->Clear();
    beaconTriggerTime = 0.0f;
    if (SaveData::current.hasLostShards) {
        if (SaveData::current.deathLevelTime > 0.0f) {
            // Beacon is pending: activate when the level timeline reaches the death moment
            beaconTriggerTime = SaveData::current.deathLevelTime;
        } else {
            // Beacon was already triggered last session: restore immediately
            shardBeacon->Place(
                Vec3(SaveData::current.lostShardPosX,
                     SaveData::current.lostShardPosY, -10.0f),
                SaveData::current.lostShardCount);
        }
    }

    prevLives = player->GetLives();
    ApplyAudioPrefs();
}

// The music volume of the two tracks: the saved music volume times how far each one is faded in (title theme, then the game music)
void SceneGame::ApplyMusicGains() {
    MusicCarry::SetGain(musicVolume * titleMusicGain);   // the title theme plays on MusicCarry (above the scenes)
    if (FMOD_manager) FMOD_manager->SetBGMVolume(musicVolume * gameMusicGain);
}

void SceneGame::ApplyAudioPrefs() {
    SDL_SetAudioStreamGain(sfxPlayer, SaveData::current.sfxVolume);
    if (hoverStream) SDL_SetAudioStreamGain(hoverStream, SaveData::current.sfxVolume * GameConst::kHoverStreamGain);
    musicVolume = SaveData::current.musicVolume;
    sfxVolume   = SaveData::current.sfxVolume;
    ApplyMusicGains();
    FMOD_manager->SetSFXVolume(SaveData::current.sfxVolume);
}

// Pack current full game state into SaveData::current then write to disk
void SceneGame::SaveGame() {
    SaveData::current.shardCount      = shardCount;
    SaveData::current.score           = score;
    // the best score is kept on every save, not only at game over: beating the Spider boss (the end credits)
    // saves here too, and before this a win never counted as a high score
    if (score > SaveData::current.highScore) SaveData::current.highScore = score;
    SaveData::current.health          = player->GetHealth();
    SaveData::current.lives           = player->GetLives();
    SaveData::current.posX            = player->GetPosition().x;
    SaveData::current.posY            = player->GetPosition().y;
    SaveData::current.waveTime        = bot01->GetTotalTime();
    if (shardBeacon->IsActive()) {
        // Beacon is visible — sync from beacon object; reload should show it immediately
        SaveData::current.hasLostShards  = true;
        SaveData::current.lostShardPosX  = shardBeacon->GetHome().x;   // where it was dropped (not where the arc pulled it)
        SaveData::current.lostShardPosY  = shardBeacon->GetHome().y;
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
void SceneGame::ResetBossFight() {
    targeting->Reset();
    bossEncounter->Reset();
    bossSpider->Reset();
    bossBullets->Clear();
    enemyShots.Clear();
    bossArena->SetExtent(-1000.0f, 1000.0f);

    // in the F5 test scene the section starts by itself
    if (bossTestMode) bossEncounter->Start(1.0f);
}

// A kill drops power cells (PowerCells.h). Only kills call this, never a hit that does not kill.
// `count` is the old shard number for the thing (1 or 2 small asteroid, 3 asteroid, 5 bot, 8 big bot, 40 the boss).
// Far fewer cells come out than that, so the screen stays clean: a small asteroid drops one about half the time,
// an asteroid or a Bot01 one, a Bot02 two, a big one three, the boss ten (two big cells worth 5).
void SceneGame::SpawnShards(const Vec3& pos, int count) {
    int cells;
    if      (count <= 2)  cells = (rand() % 2);
    else if (count <= 4)  cells = 1;
    else if (count <= 6)  cells = 2;
    else if (count <= 10) cells = 3;
    else                  cells = 10;
    if (cells > 0) powerCells.Spawn(pos, cells);
}

// An explosion sized by how many shards the thing drops (that already says how big it was):
// 1 or 2 = a small asteroid, 3 = an asteroid, 5 = a bot, 8 = a big bot, 40 = the boss
void SceneGame::Boom(const Vec3& pos, int shardCount) {
    float size;
    if      (shardCount <= 2)  size = 0.55f;
    else if (shardCount <= 3)  size = 0.8f;
    else if (shardCount <= 5)  size = 1.0f;
    else if (shardCount <= 8)  size = 1.4f;
    else                       size = 3.5f;     // the boss
    particles.Explosion(pos, size);
    AddShake(0.0045f * size);
    // the tiny pause: only for real kills (bigger than a small asteroid), longer for the boss
    if (size >= 0.8f) hitStopTimer = std::max(hitStopTimer, (size > 3.0f ? 0.18f : 0.035f) * look.hitStop);
}

void SceneGame::MissileHit(const Vec3& pos) {
    particles.MissileImpact(pos);
    AddShake(0.012f);
    hitStopTimer = std::max(hitStopTimer, 0.05f * look.hitStop);
}

void SceneGame::AddShake(float amount) {
    shakeAmount = std::min(0.03f, std::max(shakeAmount, amount * look.shake));
}

// One laser shot. Heat, recoil and the FMOD sound only happen when a laser really leaves the ship.
void SceneGame::FireLaser(float heat) {
    if (player->GetHeatLockdown()) return;                       // overheated
    const size_t before = bullet->GetPositions().size();
    const Vec3 p = player->GetPosition();
    const Vec3 nose(p.x + kGunX, p.y + kGunY, p.z);              // the gun port: under the nose, behind the magnet tip
    bullet->Spawn(nose);                                         // the shot leaves from the gun, so it is seen leaving it
    if (bullet->GetPositions().size() == before) return;         // still on cooldown
    player->IncreaseHeatLevel(heat);
    player->ApplyImpulse(Vec3(-1.5f, 0.0f, 0.0f));               // recoil
    particles.MuzzleFlash(nose);                                 // at the tip
    FMOD_manager->PlaySFXEvent(FxSFXLaser);
}

// Damage Player: hurts the ship and drops the music pitch for a moment
void SceneGame::DamagePlayer(float amount) {
    if (deathRewind.Active()) return;   // the ship is already in pieces
    if (!player->IsShieldActive()) {
        particles.PlayerHit(player->GetPosition());
        AddShake(0.010f);
    }
    player->TakeDamage(amount);
    FMOD_manager->setMasterPitch(FxHitPitch);
    hitPitchTimeRemain = FxHitDuration + FxHitRecovery;
}

void SceneGame::CloseUpgradeMenu() {
    upgradeMenuOpen = false;
    environment->ReleaseWarpHold();
}

// ---------------------------------------------------------------------------------------------
// The death rewind (DeathRewind.h, RewindTape.h, ShipShatter.h)
// ---------------------------------------------------------------------------------------------

float SceneGame::RewindFlightEndX() const { return -(GameConst::kWorldBoundX + 0.5f) * 0.5f; }

// Cuts the equipped ship into pieces, once per ship. Only the EX-S Star for now (the others come after it is right).
void SceneGame::EnsureShatter() {
    const int ship = Ships::Equipped();
    if (ship == shatterShip) return;
    shatterShip = ship;
    shipShatter.Destroy();
    if (ship == 2) shipShatter.Load(MeshPath::kShipStar, MeshPath::kShipStarGlow);
}

// A death can rewind when the ship can break apart and the tape has something on it
bool SceneGame::CanDeathRewind() const {
    return shatterShip == Ships::Equipped() && shipShatter.Ready() && rewindTape.Count() > 10 && titleShot != nullptr;
}

// The last life is gone: the ship blows apart and time slows down
void SceneGame::StartDeathRewind() {
    const Vec3 p = player->GetPosition();
    rewindShipPos = p;
    deathRewind.Begin(p, rewindTape.Length());
    Boom(p, 8);   // the explosion, a shake and a tiny pause
}

// Start a fresh run from either the game-over menu or the death rewind.
void SceneGame::ResetRunForRetry() {
    gameOver      = false;
    score         = 0;
    shardCount    = 0;
    powerCells.Clear();
    cellFlyers.clear();
    autoSaveTimer = 0.0f;
    currentPhase  = 1;
    const Player baseShip;
    player->SetMaxHealth(baseShip.GetMaxHealth());
    player->SetThrustPower(baseShip.GetThrustPower());
    player->SetHealthRegen(baseShip.GetHealthRegen());
    player->SetMaxHeat(baseShip.GetMaxHeat());
    player->SetHeatRecovery(baseShip.GetHeatRecovery());
    player->SetMaxShield(baseShip.GetMaxShield());
    player->SetShieldRechargeMult(baseShip.GetShieldRechargeMult());
    upgradeTree = UpgradeTree{};
    upgradeThrustPowerCount = upgradeMaxHealthCount = upgradeHealthRegenCount = 1;
    player->Reset();
    asteroid->Reset();
    bot01->Reset();
    bot02->Reset();
    bot03->Reset();
    levelDirector->Reset();
    ResetBossFight();          // also clears the enemy bullets
    particles.Clear();
    hitStopTimer = 0.0f;
    shakeAmount  = 0.0f;
    shieldTimeScale = 1.0f;
    prevLives = player->GetLives();
    // The beacon with the lost cells comes back at the moment of the death, the same as loading the save
    shardBeacon->Clear();
    beaconTriggerTime = 0.0f;
    if (SaveData::current.hasLostShards) {
        if (SaveData::current.deathLevelTime > 0.0f) beaconTriggerTime = SaveData::current.deathLevelTime;
        else shardBeacon->Place(Vec3(SaveData::current.lostShardPosX, SaveData::current.lostShardPosY, -10.0f),
                                SaveData::current.lostShardCount);
    }
    SaveData::current.lives      = 3;
    SaveData::current.health     = 100.0f;
    SaveData::current.score      = 0;
    SaveData::current.posX       = 0.0f;
    SaveData::current.posY       = 0.0f;
    SaveData::current.waveTime   = 0.0f;
    SaveData::current.shardCount = 0;
    SaveData::current.startingUpgrade = -1;
    SaveData::current.Save();
    RollStartingUpgrades();
}
