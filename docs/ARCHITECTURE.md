# ARCHITECTURE.md, Engine Structure

> How the engine is built and how data flows through it.
> Read this first before touching any code.
> For system detail, see [SYSTEMS.md](SYSTEMS.md). For step by step recipes, see [HOW_TO_ADD.md](HOW_TO_ADD.md).
> Last checked against the code: Dec 16, 2026 (branch Muntasir, commit 83dd6d1).

---

## Table of Contents

1. [Tech Stack](#1-tech-stack)
2. [Entry Point and Startup](#2-entry-point-and-startup)
3. [The Game Loop](#3-the-game-loop)
4. [Scene Lifecycle](#4-scene-lifecycle)
5. [The Scenes](#5-the-scenes)
6. [Scene Switching](#6-scene-switching)
7. [SceneGame, the main scene](#7-scenegame-the-main-scene)
8. [The Rendering Pipeline](#8-the-rendering-pipeline)
9. [Two Clocks](#9-two-clocks)
10. [World Coordinate System](#10-world-coordinate-system)
11. [Camera](#11-camera)
12. [Folders](#12-folders)

---

## 1. Tech Stack

| Layer | Technology |
|---|---|
| Language | C++17 (MSVC, x86) |
| Graphics | OpenGL through GLEW, GLSL shaders |
| Window, input, sound streams | SDL3, SDL3_image |
| Music and sound effects | FMOD Studio (banks in `audio/bank`) |
| UI, HUD and menus | Dear ImGui (SDL3 and OpenGL3 backends, in the project folder) |
| Math | Scott Fielder's GameDev library (`C:\GameDev`): `MATH::Vec3`, `Matrix4`, `MMath`, `Quaternion` |
| 3D models | `tiny_obj_loader.h` (OBJ files exported from Blender) |
| Build | Visual Studio solution, `ComponentFramework.vcxproj` |

---

## 2. Entry Point and Startup

```
Main.cpp
  ├── Debug::DebugInit("GameEngineLog.txt")
  ├── new SceneManager
  ├── SceneManager::Initialize("Alpha wing EX - Remake", 1920, 1080)
  │     ├── window, OpenGL context, ImGui, fonts
  │     ├── loads settings.dat (video, graphics, volume)
  │     └── builds the first scene: SceneIntro
  │           (or SceneGame if IntroSettings::kPlayAtStart is false, in SceneIntro.h)
  ├── SceneManager::Run()        the game loop
  └── on exit: delete, _CrtDumpMemoryLeaks()
```

---

## 3. The Game Loop

`SceneManager::Run()`. One loop is one frame.

```
1. HandleEvents()
     SDL events go to ImGui, then to the F1 to F6 dev keys, then to currentScene->HandleEvents()
2. timer->UpdateFrameTicks()
3. ImGui new frame
4. currentScene->Update(dt)          dt is capped at 0.1 s, so a loading frame never jumps the scene forward
5. currentScene->RenderBackground()
6. currentScene->Render()            3D world, lens, HUD meshes
7. currentScene->DrawGui()           ImGui: HUD, menus, title, credits, debug windows
8. Scene switch request?             SceneSwitcher::hasPending → BuildNewScene()
9. Video change request?             fullscreen, size, vsync, then SaveMachineSettings()
10. ImGui::Render()
11. CaptureHandoff()                  only on a scene change: keeps the last picture so the new scene can fade it out
12. SDL_GL_SwapWindow
13. Frame cap                         only when vsync is off (targetFPS, 0 = uncapped)
```

**Rule:** a scene never deletes itself. It asks with `SceneSwitcher::Request()` and the switch happens at step 8, after the frame is drawn.

---

## 4. Scene Lifecycle

Every scene inherits from `Scene` (Scene.h):

```
OnCreate()            load meshes, shaders, sounds
HandleEvents(event)   once per SDL event
Update(dt)            game logic
RenderBackground()    clear and background
Render() const        drawing only, no state changes
DrawGui()             ImGui windows
OnVideoChanged(w, h)  the window size changed (also called right after OnCreate)
OnDestroy()           free everything from OnCreate()
```

`Render()` is `const`: it cannot change the scene. State changes go in `Update()` or `DrawGui()`.

---

## 5. The Scenes

The game plays three scenes in order:

```
SceneIntro  ──►  SceneLogos  ──►  SceneGame
(opening shot)   (FMOD logo,      (title, jump, level, boss,
                  software logos,   credits, THE END, back to title)
                  the notice)
```

| Scene class | How you get there | Purpose |
|---|---|---|
| `SceneIntro` | Start of the game | The opening shot |
| `SceneLogos` | After the intro | Logo pages and the notice |
| `SceneGame` | After the logos, BACK TO TITLE, the end of the credits, F3 | The whole game: title, level, boss, credits. Split into 6 files (section 7) |
| `SceneGame(true)` | F5 | Boss test mode |
| `SceneJA` (SceneTestJacky) | F2 | Jacky's test scene |
| `SceneTestOliver` | F4 | Oliver's test scene |
| `SceneMain` | F6 | An older copy of the game scene |

`SceneTitle.cpp` is still in the project but no scene switch builds it any more (the title lives inside SceneGame). F1 asks for `SceneSTG`, which has no case in `BuildNewScene()`, so the scene is deleted and the game closes.

---

## 6. Scene Switching

`SceneSwitcher` is a small static relay (SceneSwitcher.h) so scenes don't need to include `SceneManager.h`.

```
any scene:      SceneSwitcher::Request(GameScene::GAME)
                    hasPending = true, pending = GAME
end of frame:   SceneManager sees hasPending
                    BuildNewScene(SceneID::GAME)
                        currentScene->OnDestroy(), delete
                        currentScene = new SceneGame()
                        OnCreate(), OnVideoChanged(w, h)
```

`GameScene` values: `GAME, STG, JA, OLI, BOSS, MAIN, INTRO, LOGOS`.

Video changes use the same relay: `SceneSwitcher::RequestVideo(fullscreen, w, h, vsync)`.

Things that must survive a scene change live outside the scenes:
- `SaveData::current` (the pilot and the settings)
- `SpaceJourney::Shared()` (the one sky for the whole game)
- `MusicCarry` (the title theme stream)
- the handoff picture (the last frame of the old scene)

---

## 7. SceneGame, the main scene

| File | What is in it |
|---|---|
| `SceneGame.h` | Members, tuning constants |
| `SceneGameShared.h` | Shared constants: heat values, FMOD event names, music phases |
| `SceneGame.cpp` | Constructor, OnCreate (meshes, FMOD banks, LevelDirector callbacks), OnDestroy |
| `SceneGame_Update.cpp` | The frame: clocks, title, warp and shop, level, enemies, boss, music |
| `SceneGame_Collisions.cpp` | Every hit: lasers, missiles, shield, bullets, the boss body |
| `SceneGame_Input.cpp` | Keys and mouse |
| `SceneGame_Actions.cpp` | Firing, saving, reset, upgrades, death |
| `SceneGame_Render.cpp` | Render(), DrawGui(), the look widget, the starting upgrade menu |

What SceneGame owns (the main parts):

```
SceneGame
 ├── Player, Bullet (lasers and missiles), TargetingSystem, MissileDock
 ├── Asteroid, Bot01, Bot02, Bot03, BossSpider, BossBullets, EnemyShots   (enemies, Enemy base class)
 ├── LevelDirector  ◄── Level01Script, Level02Script                     (the timeline)
 ├── BossEncounter, BossArena, BossGate                                  (the boss section)
 ├── Environment (warp streaks), SpaceJourney (the sky)
 ├── TitleShot, TitleMenu, TitleJump, CreditsRoll, DeathRewind, RewindTape
 ├── HUDRenderer (pause, game over, shop), HeatGauge, ShieldBars, HudAssemble, KeysWidget
 ├── PowerCells, ShardBeacon, Particles, LaserBolts
 ├── UpgradeTree
 ├── IntroPost (the lens and the four looks), Theme, Fonts
 └── FMOD_AudioManager, MusicCarry, ShieldAudio
```

---

## 8. The Rendering Pipeline

One frame of `SceneGame`:

```
RenderBackground()
  SpaceJourney sky, two passes of the same shader:
    pass 0: slow parts (nebula, sun glow, black hole) at a small size
    pass 1: stretched over the screen, plus sharp stars, dust and the textured planets

Render()
  into the lens target (IntroPost):
    title shot (when on)
    missile dock, player and shield
    lasers, level chunks, asteroids, Bot01, Bot03, Bot02, spider boss, boss bullets
    power cells, the beacon, particles
    enemy shots and lightning arcs (last, so they are always seen)
  the lens: glow, grain, dark edges, shake, and the look (Smooth, Pixel, Amber, ASCII)
  after the lens (no shake, no blur):
    the HUD meshes (life ships, cell, beacon), arena floor and corridor, warp streaks

DrawGui()
  ImGui: HUD, title menu, QR codes, credits, pause, game over, shop, look key, on-screen controls, debug windows
```

Shaders live in `shaders/`. The main one is `alphaWingVert.glsl` and `alphaWingFrag.glsl` (Phong lighting; `emissive` picks special looks such as the shield). The sky is `spaceJourneyFrag.glsl`.

The HUD widgets that must sit under the pause menu (the look key, the on-screen controls) draw on ImGui's background draw list.

---

## 9. Two Clocks

All in `SceneGame_Update.cpp`:

- `frameDt`: the real frame time.
- `deltaTime = frameDt * timeScale`. `timeScale` slides to 0.05 while paused and back to 1 after.
- `playerDt = deltaTime`, and 0 during a kill hit stop. The ship, its shots, heat and the shield use it.
- `worldDt = playerDt * shieldTimeScale`. Enemies, enemy bullets, asteroids, the sky and the level timer use it. The shield slows the world down to 0.25, and to 0.18 near the end of the shield, but never the player, so the shield never lasts longer.
- Effects that should not slow (the title, the shop warp, the lens) use `frameDt`.

---

## 10. World Coordinate System

```
        +Y (up)
         │        Camera at Z = +5.7, looking toward -Z
─────────┼──────── +X (right)
         │        All game objects at Z = -10 (GameConst::kWorldZ)
        -Y
```

- Enemies spawn at the right edge (`kSpawnX`) and are removed past the left edge (`kCullX`).
- The player is kept inside `±kWorldBoundX` and `±kWorldBoundY`.
- All four are worked out at run time by `GameConst::ComputeWorldBounds(aspect)` from the field of view and the window shape, so every resolution works.

---

## 11. Camera

Fixed perspective camera, built in `OnCreate()` and again on a resolution change.

```cpp
viewMatrix       = MMath::lookAt(Vec3(0, 0, kCameraZ), Vec3(0, 0, -1), Vec3(0, 1, 0));
projectionMatrix = MMath::perspective(48.0f, aspect, 0.1f, 100.0f);
```

| Property | Value | Why |
|---|---|---|
| FOV | 48° vertical | Telephoto: same visible area as the old 70°, less corner stretch |
| Camera Z | 5.7 | Pulled back to keep the same world bounds |
| Near / far | 0.1 / 100 | |

The title shot and the jump move their own camera and land exactly on this one. F10 opens the FOV window for testing. `viewPos` in the shader must match `kCameraZ` for the specular highlights.

---

## 12. Folders

| Folder | What is in it |
|---|---|
| `meshes/` | OBJ models, all paths in `MeshPaths.h` |
| `shaders/` | GLSL |
| `textures/` | Planet maps (`textures/space`), UI images (`textures/ui`) |
| `audio/bank/` | FMOD banks (Master, strings, Bus, AlphaWingEX) |
| `audio/sfx/`, `audio/music/` | WAV files (title theme for MusicCarry, UI click) |
| `fonts/` | Exo 2, Fixedsys Excelsior |
| `docs/` | These documents |
