# SYSTEMS.md, How Each System Works

> Deep dives into each major system.
> Read [ARCHITECTURE.md](ARCHITECTURE.md) first for the big picture. For recipes, see [HOW_TO_ADD.md](HOW_TO_ADD.md).
> Last checked against the code: Dec 16, 2026 (branch Muntasir, commit 83dd6d1).

---

## Table of Contents

1. [Level Scripting](#1-level-scripting)
2. [Phases](#2-phases)
3. [Enemies](#3-enemies)
4. [Boss Section](#4-boss-section)
5. [Player](#5-player)
6. [Heat](#6-heat)
7. [Lasers, Missiles and Lock On](#7-lasers-missiles-and-lock-on)
8. [Collisions](#8-collisions)
9. [Warp and the Upgrade Shop](#9-warp-and-the-upgrade-shop)
10. [Power Cells, the Beacon and Upgrades](#10-power-cells-the-beacon-and-upgrades)
11. [Save and Load](#11-save-and-load)
12. [Audio](#12-audio)
13. [The Look: Lens, Themes and Fonts](#13-the-look-lens-themes-and-fonts)
14. [Sky: SpaceJourney](#14-sky-spacejourney)
15. [HUD](#15-hud)
16. [Title, Jump, Credits](#16-title-jump-credits)
17. [Death Rewind](#17-death-rewind)
18. [Debug Tools](#18-debug-tools)

---

## 1. Level Scripting

The level is data. No spawning is written into `SceneGame::Update()`; timed events fire from a timeline in `LevelDirector`.

```
LevelScript (abstract)
    GetEvents() returns LevelEvents with LOCAL times (from 0)

LevelDirector::AddScript(script, offset)
    shifts the times by offset, adds them to the master timeline, sorts it,
    and preloads the meshes of SPAWN_ENV_CHUNK events

LevelDirector::Update(worldDt)
    moves the level time on (not while holding)
    fires every event whose time has come
    scrolls and removes environment chunks
```

| Script | Offset | Content |
|---|---|---|
| `Level01Script` | 0 s | The whole level now: about 2:10 to the boss (timeline in GDD.md, section 7) |
| `Level02Script` | 180 s | No events yet |

### LevelEvent fields

```
{ time, type, position, meshFile, color, scale, scrollSpeed, phaseId }
```

### Event types (EventType.h)

| EventType | What it does | Fields used |
|---|---|---|
| `SPAWN_ENV_CHUNK` | A Blender mesh that scrolls through the level | position, meshFile, color, scale, scrollSpeed |
| `WARP_ENTER` | Jump in: peak speed down to normal (6 s) | none |
| `WARP_EXIT` | Jump out: normal up to peak speed (8 s) | none |
| `WARP_FULL` | Full warp: up, hold, down | none |
| `PHASE_CHANGE` | Sets `currentPhase` | phaseId |
| `SPAWN_BOT01_GROUP` | Standard Bot01 wave | scale = count, scrollSpeed = seconds between |
| `SPAWN_BOT01_SHIELDED` | Shielded Bot01 wave | scale = count, scrollSpeed = seconds between |
| `SPAWN_BOT01_PINCER` | Two Bot01s at once, top and bottom | none |
| `SPAWN_BOT02` | Bot02 (only if none is out) | none |
| `SPAWN_BOT03` | Bot03 wave | phaseId = kind (0 dash, 1 shielded, 2 pincer pair, 3 standard), scale = count and scrollSpeed = seconds between (standard only) |
| `SET_ASTEROID_RATE` | Asteroid spawn rate | scale = large interval, scrollSpeed = small interval |
| `MUSIC_PHASE` | The music: 1 = the build, 2 = the beat | phaseId |
| `BOSS_ENCOUNTER` | Starts the boss section, the timeline holds until it is done | none |

### Wiring (SceneGame::OnCreate)

Most events use callbacks:

```cpp
levelDirector->SetPhaseCallback([this](int id) { currentPhase = id; });
levelDirector->SetBot01Callback(...);        // standard and shielded waves
levelDirector->SetBot01PincerCallback(...);
levelDirector->SetBot02Callback(...);
levelDirector->SetBot03Callback(...);        // (kind, count, interval)
levelDirector->SetAsteroidCallback(...);
levelDirector->SetMusicCallback([this](int phase) { levelMusicPhase = phase; });
levelDirector->SetBossCallback([this]() { if (!bossEncounter->Start(4.0f)) levelDirector->ReleaseHold(); });
```

Warps use pop flags, read every frame: `PopWarpEnterRequest()`, `PopWarpExitRequest()`, `PopWarpFullRequest()`.

`LevelDirector::Reset()` rewinds the timeline to 0 without loading the meshes again (TRY AGAIN).

Good to know:
- A new Bot01 wave stops the one before it if that one is still spawning (same for Bot03).
- Shielded, pincer and Bot03 waves spawn right away. A standard wave's first bot comes one interval later.

---

## 2. Phases

`currentPhase` in SceneGame. Right now only phase 3 has a special rule:

| Phase | What it does |
|---|---|
| 3 | Bot02's moment: no new Bot01s, Bot03s or asteroids |
| 4 | Everything can come again |

During the boss section nothing new spawns either.

---

## 3. Enemies

### Class hierarchy

```
Enemy (Enemy.h, abstract)
    shared debris, SpawnHitDebris(), SpawnKillDebris()
    virtual Update, Render, OnDestroy, Reset
 ├── Asteroid     large (6 HP) and small (3 HP), 3 rock shapes, burning pieces
 ├── Bot01        10 HP, waves: standard, pincer, shielded
 ├── Bot02        20 HP, mini boss, shoots gold orbs
 ├── Bot03        10 HP (Jacky), dash, shielded, pincer, standard
 └── BossSpider   400 HP, animated mesh, three phases
```

Each enemy is a raw pointer in SceneGame, made in `OnCreate()` and deleted in `OnDestroy()`. Enemies keep their instances in parallel vectors (positions, health, hit timers, and so on).

### Asteroid
- Three rock meshes (A, B, C), one picked at random.
- Every hit knocks off small chips. The last hit breaks the rock into its 5 real pieces, which catch fire, crack into chips and fall (a small state machine per piece: FLYING, BURNING, CRACKED, with 4 burn styles).
- Spawn rate set by `SET_ASTEROID_RATE`.

### Bot01
- Waves: STANDARD (timer spaced), PINCER (top and bottom), SHIELDED.
- Flies in, then hovers about 5 units in front of the player, keeps a distance from other bots, and leaves after 10 s (12 s with a shield).
- Spawn heights are spread so two bots never come in at the same height.
- The shielded kind puts up its shield when a missile is near.

### Bot02
- One at a time, hovers and fires gold orbs at the player (EnemyShots).

### Bot03 (Jacky)
- DASH: crosses fast with after-images, then comes back in from the right until it is killed (not during the boss).
- SHIELDED: the electric shield (the same lightning as the player's), always crackling.
- PINCER: a pair. STANDARD: a timed group.
- Only one Bot03 on screen. Extra waves wait in `pendingWaves`.

### Knockback and hit flash
- Hits push enemies with their own velocity that decays with `expf(-8 * dt)`. Missiles push harder than lasers.
- A hit flashes the enemy white for `GameConst::kHitFlashDuration` (0.18 s).

---

## 4. Boss Section

`BossEncounter.h` runs the stages. The scene reads the stage every frame and does the work.

```
LEAD_IN    quiet, the enemies stop coming
ENTRY      the arena hull slides in, the player flies through the corridor (BossGate)
WARNING    3 seconds of WARNING
FIGHT      the spider walks in, the fight lasts until it dies
ARENA_OUT  the floor opens and slides away
FADE_OUT, BLACK (checkpoint save), FADE_IN
DONE       the timeline is let go, then the warp out, the credits, THE END, the title
```

`BossSpider`:
- Walks between set points, the head follows the player, one attack at each stop. The attack tables are in `BossSpider.cpp`.
- Phases change at 60 percent and 30 percent health.
- The body is solid: touching it does `kBossShockDamage` (15) every 0.6 s, pushes the ship out, sparks and plays the shield hit sound. Uses `HitRadiusX()` and `HitRadiusY()`.
- `BossBullets` holds its bullets and guided missiles.

---

## 5. Player

### Movement
WASD adds thrust, friction slows the ship. Speed cap, kept inside the world bounds. A 5° roll on W and S (a design choice, do not change without asking). Firing pushes the ship back a little.

### Health and lives
100 health, 3 lives. At 0 health a life is lost and health refills.

### Shield (E)
- Up to 10 s from a full charge.
- The collision shape is an ellipse.
- Recharge rate is picked when the shield goes off:
  - less than 80 percent used: 1.0 (fast)
  - 80 percent or more: 0.5
  - 90 percent or more, or empty: 0.15
- While it is on, the world slows (section 9 of ARCHITECTURE.md). The shield look is shader emissive 3: a glass shell with a hexagon grid and lightning around the edge (ShieldFx).
- `ShieldAudio` plays the warning sounds.

### Ships
`ShipCatalog.h`: Alpha Wing EX, EX-F Fighter, EX-S Star. Only Alpha Wing EX flies in Release builds.

---

## 6. Heat

Heat is on the player (Oliver's system). The numbers are in `SceneGameShared.h`:

| Source | Heat |
|---|---|
| Laser (Space) | 4.5 |
| Laser (left click) | 3.5 |
| Missile | 15 |
| Shield | 18 per second |
| Cooling | 12 per second |

At the maximum the ship overheats: no shield and no weapons until it cools down. The upgrades can raise the maximum (Max Heat Capacity) and the cooling (Heat Recovery Rate). Shown by the heat trace (`CoreHeat.h`) in the bottom left.

---

## 7. Lasers, Missiles and Lock On

All shots live in `Bullet.h` / `Bullet.cpp`.

### Laser
- Leaves from the gun port under the nose (`kGunX`, `kGunY`), small random spread.
- Drawn as blue crescent bolts (`LaserBolts.h`), with a muzzle flash.
- If a target is locked, the laser turns toward it a little (`kLaserTurnRate` 9 rad/s). A laser that never hits is removed after 6 s.

### Missile
- 3 slots in the dock (`MissileDock.h`), one comes back every 3 s (`missileReloadInterval`).
- Launch straight, slow down and steer (proportional navigation), then a fast last run at the target.
- Vapor trail, engine glow, heavy hit effects.

### Lock on (TargetingSystem.h)
- The idle box floats 5.5 units in front of the ship. An enemy within 7 units and inside the search cone gets focused, and locked after 0.7 s.
- Tab and Shift+Tab switch targets. After a manual switch the auto swap waits 2.2 s.
- Colors: cyan searching, amber focusing, green locked.
- It is the only cursor while flying. Lock on starts after the opening jump.

---

## 8. Collisions

All in `SceneGame_Collisions.cpp`. Every shape is an ellipse. On a hit:
- `DamageX(index, amount)` returns true on a kill.
- Knockback, hit spark or explosion, hit sound, screen shake and a short hit stop on kills.
- Score and power cells on a kill.

| Kill | Score |
|---|---|
| Large asteroid | 50 |
| Small asteroid | 25 |
| Bot01, Bot03 | 100 |
| Bot02 | 300 |
| Spider boss | 2000 |
| Shield ram: bot / asteroid | 10 / 5 |

The shield reflects enemy bullets. Reflected bullets can hit enemies. Missiles blocked by an enemy shield play a hit sound.

---

## 9. Warp and the Upgrade Shop

`Environment` runs the warp (the 2D streaks) and `SpaceJourney::SetWarp` stretches the sky.

| Mode | What it does | Started by |
|---|---|---|
| Enter | Peak speed down to normal (6 s) | `WARP_ENTER` |
| Exit | Normal up to peak speed (8 s) | `WARP_EXIT` |
| Full | Up, hold, down (10 s) | Hold Q for 3 s, or `WARP_FULL` |

All speed changes use smoothstep, so nothing pops.

**The Q warp is the shop** (Jacky). While `shopWarp` is on, the level does not move on: only the effects and FMOD update. When the warp holds at peak speed (`IsWarpHodingAtPeak()`), `upgradeMenuOpen` is set and `HUDRenderer::DrawUpgradeMenu()` shows the UPGRADES window. Esc or the X closes it and the warp ends. The player comes back to full control over 2.5 s.

---

## 10. Power Cells, the Beacon and Upgrades

### Power cells (PowerCells.h)
- Kills drop cells (the code and the save still call the count `shardCount`). Kills worth 5 or more drop big cells worth 5.
- Each cell has a magnetic field: inside 1.45 units an arc locks it and reels it in. Further than 2.4 the arc snaps. At 0.3 it is collected and flies to the counter.

### The beacon (ShardBeacon.h)
- On death all cells drop into the beacon at the death point.
- Within 3 units an arc locks it, beyond 4.6 it snaps. At the ship it opens and the cells stream into the counter.
- Die again before getting it and those cells are lost. `deathLevelTime` is saved so the beacon shows up at the right moment of the next run.

### Upgrades (UpgradeTree.h, Oliver)

```cpp
enum class Upgrade { MAX_HP, SPEED, HP_REGEN, MAX_HEAT_CAPACITY, HEAT_RECOVERY, MAX_SHIELD, SHIELD_RECOVERY, COUNT };
struct UpgradeNode { name, currentLevel, maxLevel, baseCost, costMultiplier, prerequisite };
```

- Every node: base cost 5, multiplier 1.2, max level 10. Cost = round(5 x 1.2^level).
- `canUnlock()` checks the max level and the prerequisite (prerequisites are not used yet).
- `purchaseUpgrade()` takes the cells and calls `upgradeStat()`, which changes the Player.
- `grantFreeLevels()` gives levels for free (the starting upgrade).

The starting upgrade menu (3 random choices, 5 free levels, saved as `startingUpgrade`) is switched off by `enableStartingUpgradeMenu = false` in SceneGame.h.

Still open: the old 1, 2, 3 keys (`upgradeThrustPowerCount` and the others) buy upgrades outside the tree, and the tree levels are not saved.

---

## 11. Save and Load

`SaveData::current` is one global. Two files, plain text, `key value` on each line.

### profile_<name>.dat
Pilot name, cells, high score, health, lives, score, position, level time (`waveTime`), the beacon (`hasLostShards`, position, count, `deathLevelTime`), `startingUpgrade`. It also still writes the volume and the video settings, but the volume is not read back from it (settings.dat wins).

Autosave every 10 s (`kAutoSaveInterval`), and on losing a life, quitting and going back to the title. The high score updates on every save, a win included.

### settings.dat
Music and SFX volume, fullscreen, resolution, vsync, frame cap (`targetfps`), graphics (preset, render scale, glow, sky, particles), `showfps`, `showcontrols`, equipped ship (`ship`).

Volume starts at 0.45 (`kStartVolume`) and `LoadMachineSettings()` never loads less than that. Pilot files do not load volume.

### Safety
- Unknown keys are skipped, missing keys keep their defaults, so old files still load.
- If you rename a key, also read the old name in the load function.
- Pilot names: letters, numbers, `-` and `_`. Two names that only differ in capitals are not allowed (Windows sees one file).
- The pilot list uses `_findfirst` / `_findnext` (Windows only).

### Video settings
Pages copy the settings into pending values. Nothing changes until APPLY. Then `SceneSwitcher::RequestVideo()` and SceneManager applies it at the end of the frame.

---

## 12. Audio

### FMOD (Jacky's FMOD_AudioManager)
Banks: `Master.bank`, `Master.strings.bank`, `Bus.bank`, `AlphaWingEX.bank` in `audio/bank`.

Event names are in `SceneGameShared.h`: `FxMainTheme`, `FxSFXLaser`, `FxSFXLaserHit`, `FxSFXExplosion`, `FxSFXMissileHit`, `FxSFXShieldHit`, `FxUIClick`.

| Parameter | Values | Who sets it |
|---|---|---|
| `intensive` (on the music event) | `FxPhase1` 0 = the build, `FxPhase2` 3 = the beat | Normal level: the `MUSIC_PHASE` events. Boss fight: health (beat at 50 percent or less, back above 65, at least 8 s between changes) |
| `PitchLevel` (global) | `FxNormalPitch` 0.5, `FxHitPitch` 0.25 | Drops when the player is hit, comes back over 1.25 s |
| `paused` (on the music event) | 0 to 1 | Every frame, from the pause slow motion. The bank does not have it yet (FMOD_PAUSE_LOOP.md) |

Sound effects are FMOD events: `FMOD_manager->PlaySFXEvent(FxSFXLaser)`.

### MusicCarry (MusicCarry.h)
The title theme (`audio/music/AlphaWing-MainTheme.wav`) plays on a static SDL device and stream that lives above the scenes, so it keeps playing when SceneGame is rebuilt (after the credits, BACK TO TITLE). It crossfades with the game music.

### SDL sounds
SceneGame still loads a few WAV files with `Sound` (laser, hits, explosion, shield, UI click). Most playing now goes through FMOD.

---

## 13. The Look: Lens, Themes and Fonts

- `IntroPost` is the lens: the world is drawn into a texture, then put on the screen with glow, grain, dark edges, shake and the look.
- Four looks (`look.style`, P key):
  - 0 Smooth: full picture, Exo 2.
  - 1 Pixel: a third of the size, blown up with sharp pixels, 8 shades, dither.
  - 2 Amber: pixel art in 4 shades of amber, danger colors stay red.
  - 3 ASCII: the picture becomes letters (hand drawn glyphs in code), titles become ASCII art (`AsciiBanner.h`), menus become a terminal (`TermUi.h`).
- `Theme.h` draws every menu in the look that is on (pause, game over, title pages, shop). No rounded corners. One menu text size (`Theme::MenuTextSize()`).
- `Fonts.h` keeps two font sets and switches them with the look.
- `GraphicsSettings.h`: quality preset, render scale (Smooth), glow, sky detail, particles, Show FPS, Show controls. Saved in settings.dat.
- `GpuTimer.h` measures each part of the frame for the F8 window.

---

## 14. Sky: SpaceJourney

- One sky for the whole game (`SpaceJourney::Shared()`), drawn by the intro, the logos, the title and the level, so it never restarts.
- Shader `spaceJourneyFrag.glsl`, two passes (small slow pass, full size sharp pass).
- Textured planets (Solar System Scope maps): lava, desert, cratered, gas giants with moons, ice giants, ringed planets, the sun, and a black hole that bends the stars and pulls the ship.
- A sky director plays beats (FEATURE, CLUSTER, CALM) and uses decks so every kind shows before any repeats.
- `SetWarp` stretches it into streaks during a jump. `SetQuiet` stops new bodies during the boss.

---

## 15. HUD

The HUD is drawn without ImGui windows, around the ship:

| Part | File |
|---|---|
| Health and shield bars around the ship | `ShieldBars.h` |
| Heat trace | `CoreHeat.h` / `HeatGauge.h` |
| Missile dock | `MissileDock.h` |
| Lock on reticle | `TargetingSystem.h` |
| Lives (three ships), cells, beacon count, timer | `SceneGame_Render.cpp`, `HUDRenderer` |
| The HUD forming out of the ship at the start | `HudAssemble.h` |
| Look key (P) with the look name | `SceneGame::DrawLookWidget()` |
| On-screen controls and the CAPS key | `KeysWidget.h` |
| Boss bar, banners, warnings | `HUDRenderer` |
| Pause menu, game over, upgrade shop | `HUDRenderer` (Jacky's file) |

The look key and the on-screen controls draw on ImGui's background draw list, so the pause menu always covers them. The keys and the mouse hide while paused.

ImGui rules for this project:
- Use `PushFont(font, size)`, never `SetWindowFontScale()` (it blurs).
- Every `PushStyleColor(n)` needs `PopStyleColor(n)`.
- `NoDecoration` blocks `AlwaysAutoResize`, do not mix them.
- Widgets in one window need unique IDs (`"##name"`).
- Open modal popups from the root, after the windows are closed.

---

## 16. Title, Jump, Credits

- `TitleShot.h`: the title camera and the ship flying in. `TitleMenu.h`: NEW GAME, LOAD GAME, SETTINGS (AUDIO, VIDEO, GRAPHICS tabs), CREDITS, EXIT. `Theme::TitleLayout` places the name and the menu the same way at every resolution.
- `QrCodes.h`: GITHUB, PORTFOLIO, LINKEDIN under the menu box, main page only.
- `ShipIcons.h`: the hangar strip with Tron wireframe ships.
- `TitleJump.h`: the slipstream. The camera swings behind the ship, through a tunnel of light, then lands on the game camera. This is the level's jump in.
- `CreditsRoll.h`: the end credits. `Begin(true)` after the boss adds THE END card and goes back to the title. From the menu it plays over the title. Esc skips.

---

## 17. Death Rewind

For the EX-S Star only. `RewindTape.h` records the last seconds while you play. On the last death `DeathRewind.h` slows time, `ShipShatter.h` breaks the ship into 14 pieces, then the tape plays backwards while the ship rebuilds, back through the slipstream. Then RETRY or EXIT.

---

## 18. Debug Tools

- **F9** `DebugOverlay`: hidden, minimal (FPS, CPU, GPU, RAM), detailed (with graphs). GPU uses Windows PDH.
- **F8** Look and speed window: look sliders and GPU milliseconds per pass.
- **F10** Camera FOV window.
- **F12** Wireframe.
- Debug windows are hidden while the title is on.
- `Version.h` holds the version shown in the corner (`AppVersion`).
