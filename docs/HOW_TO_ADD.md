# HOW_TO_ADD.md, Developer Recipes

> Step by step guides for adding new content to the engine.
> For how the systems work, see [SYSTEMS.md](SYSTEMS.md). For the engine structure, see [ARCHITECTURE.md](ARCHITECTURE.md).
> Last checked against the code: Dec 16, 2026 (branch Muntasir, commit 83dd6d1).

The main scene is `SceneGame`, split into 6 files:
`SceneGame.h`, `SceneGame.cpp` (OnCreate, OnDestroy), `SceneGame_Update.cpp`, `SceneGame_Render.cpp`, `SceneGame_Input.cpp`, `SceneGame_Collisions.cpp`, `SceneGame_Actions.cpp`.

Every new `.h` / `.cpp` must also be added to `ComponentFramework.vcxproj` and `ComponentFramework.vcxproj.filters`, **once each** (a file listed twice gives "two or more files with the name").

---

## Table of Contents

1. [Add an Enemy Wave to the Level](#1-add-an-enemy-wave-to-the-level)
2. [Add a New Event Type](#2-add-a-new-event-type)
3. [Add a New Enemy Class](#3-add-a-new-enemy-class)
4. [Add a New Weapon or Projectile](#4-add-a-new-weapon-or-projectile)
5. [Add a New HUD Element](#5-add-a-new-hud-element)
6. [Add a New Save Field or Setting](#6-add-a-new-save-field-or-setting)
7. [Add a New Sound](#7-add-a-new-sound)
8. [Add a New Environment Mesh](#8-add-a-new-environment-mesh)
9. [Add a New Level](#9-add-a-new-level)
10. [Add a New Upgrade](#10-add-a-new-upgrade)
11. [Add a Warp to a Level](#11-add-a-warp-to-a-level)
12. [Add a New Debug Key or Window](#12-add-a-new-debug-key-or-window)
13. [Add a New Scene](#13-add-a-new-scene)
14. [Add a New Menu That Works in All Four Looks](#14-add-a-new-menu-that-works-in-all-four-looks)

---

## 1. Add an Enemy Wave to the Level

**File:** `Level01Script.cpp`, inside `GetEvents()`. The script uses `using E = EventType;`.

```cpp
//  time   type                    pos nullptr color  scale  speed  phaseId
{  60.0f, E::SPAWN_BOT01_GROUP,    {}, nullptr, {},   2.0f,  3.0f,  0 },   // 2 Bot01s, 3 s apart
{  70.0f, E::SPAWN_BOT01_SHIELDED, {}, nullptr, {},   1.0f,  0.0f,  0 },   // 1 shielded Bot01
{  80.0f, E::SPAWN_BOT01_PINCER,   {}, nullptr, {},   0.0f,  0.0f,  0 },   // top and bottom at once
{  90.0f, E::SPAWN_BOT03,          {}, nullptr, {},   1.0f,  0.0f,  0 },   // Bot03 dasher (phaseId 0)
{  95.0f, E::SPAWN_BOT03,          {}, nullptr, {},   1.0f,  0.0f,  1 },   // Bot03 shielded (phaseId 1)
{ 100.0f, E::SPAWN_BOT02,          {}, nullptr, {},   0.0f,  0.0f,  0 },   // Bot02
{ 110.0f, E::SET_ASTEROID_RATE,    {}, nullptr, {},   3.2f,  2.0f,  0 },   // large every 3.2 s, small every 2 s
{ 120.0f, E::MUSIC_PHASE,          {}, nullptr, {},   0.0f,  0.0f,  2 },   // the beat (1 = the build)
```

| Field | Meaning |
|---|---|
| `time` | Seconds from the start of this script |
| `scale` | Bot waves: count. Asteroid rate: large interval |
| `scrollSpeed` | Bot waves: seconds between. Asteroid rate: small interval |
| `phaseId` | PHASE_CHANGE: the phase. SPAWN_BOT03: the kind (0 dash, 1 shielded, 2 pincer, 3 standard). MUSIC_PHASE: 1 or 2 |

Times are local. `LevelDirector::AddScript(script, offset)` moves them onto the master timeline, and sorts them, so the order in the list does not matter.

Keep the level readable: the bots leave after about 10 s, a new wave of the same bot stops the one before it, and only one Bot03 is on screen (the others wait).

---

## 2. Add a New Event Type

**Files:** `EventType.h`, `LevelEvent.h` (the comment table), `LevelDirector.h`, `LevelDirector.cpp`, `SceneGame.cpp`, your script.

The newer events use a callback (like `MUSIC_PHASE`). Example: a `SPAWN_POWERUP` event.

**Step 1: `EventType.h`**
```cpp
enum class EventType {
    // ...
    SPAWN_POWERUP,   // what it does, and which fields it uses
};
```

**Step 2: `LevelDirector.h`**
```cpp
public:
    void SetPowerupCallback(std::function<void(int)> cb) { powerupCallback = cb; }
private:
    std::function<void(int)> powerupCallback;
```

**Step 3: `LevelDirector.cpp`, in the function that fires events**
```cpp
else if (e.type == EventType::SPAWN_POWERUP) { if (powerupCallback) powerupCallback(e.phaseId); }
```

**Step 4: `SceneGame.cpp`, in `OnCreate()` next to the other callbacks**
```cpp
levelDirector->SetPowerupCallback([this](int kind) { /* spawn it */ });
```

**Step 5: your script**
```cpp
{ 50.0f, E::SPAWN_POWERUP, {}, nullptr, {}, 0.0f, 0.0f, 1 },
```

For something that must happen on the scene's own frame (like the warps), use a pop flag instead: a bool set in `FireEvent`, and a `PopXxxRequest()` read in `SceneGame_Update.cpp`.

---

## 3. Add a New Enemy Class

**Files:** `NewEnemy.h` / `.cpp` (new), the vcxproj and filters, `SceneGame.h`, `SceneGame.cpp`, `SceneGame_Update.cpp`, `SceneGame_Render.cpp`, `SceneGame_Collisions.cpp`, `TargetingSystem` (if it can be locked), and an event (recipe 2).

Bot03 is the newest and best example to copy.

**Step 1: the header**
```cpp
#pragma once
#include "Enemy.h"

class NewEnemy : public Enemy {
public:
    bool OnCreate(const char* meshFile, const char* fragmentMeshFile);
    void OnDestroy() override;
    void Update(float deltaTime, float playerX = 0.0f, float playerY = 0.0f) override;
    void Render(Shader* shader, const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const override;
    void Reset() override;

    bool Damage(int index, int amount);          // true on a kill
    std::vector<Vec3> GetPositions() const;
    static int GetMaxHP() { return kHP; }

private:
    static constexpr int kHP = 10;
    std::vector<Vec3>  positions;                // all vectors stay in step by index
    std::vector<int>   health;
    std::vector<float> hitTimers;
};
```

**Step 2: the class.** Knockback decays with `expf(-8 * dt)`, hit flash uses `GameConst::kHitFlashDuration`, `SpawnKillDebris()` on a kill.

**Step 3: SceneGame**
- `SceneGame.h`: `NewEnemy* newEnemy;` and `newEnemy{ nullptr }` in the constructor list.
- `OnCreate()`: `new`, `OnCreate(...)` with paths from `MeshPaths.h`. `OnDestroy()`: `OnDestroy()` and `delete`.
- `UpdateWorld()` in `SceneGame_Update.cpp`: `newEnemy->Update(deltaTime, px, py);` with the other enemies (that `deltaTime` is the world time, so slow motion works).
- `Render()`: next to `bot03->Render(...)`, inside the block that hides enemies during the warp and the title.
- `Reset` it where the others are reset (TRY AGAIN, back to title).

**Step 4: collisions** in `SceneGame_Collisions.cpp`: copy the Bot03 blocks (lasers, missiles, shield ram, the player touching it). Give score and cells on a kill, play `FxSFXLaserHit` / `FxSFXExplosion`.

**Step 5:** if the lock on should see it, add it to the target list the same way Bot03 is passed to `TargetingSystem`.

---

## 4. Add a New Weapon or Projectile

All player shots live in `Bullet.h` / `Bullet.cpp`. Enemy shots live in `EnemyShots.h` (Bot02 orbs) and `BossBullets.h` (the spider).

**Step 1: a new pool in `Bullet.h`**
```cpp
std::vector<Vec3> spreadPositions, spreadVelocities;
void SpawnSpread(Vec3 origin);
const std::vector<Vec3>& GetSpreadPositions() const { return spreadPositions; }
void RemoveSpread(int index);
```

**Step 2: spawn, move and remove it in `Bullet.cpp`** (remove past `GameConst::kSpawnX`).

**Step 3: fire it** from `SceneGame_Actions.cpp` (next to `FireLaser` / `FireMissile`) and call it from `SceneGame_Input.cpp`. Add heat with a new constant in `SceneGameShared.h`, and play a sound.

**Step 4: collisions** in `SceneGame_Collisions.cpp`, the same ellipse loop as the lasers.

**Step 5:** if it needs its own look, draw it like `LaserBolts.h` does, before the lens, so every look shows it.

---

## 5. Add a New HUD Element

The HUD does not use ImGui windows any more. It draws straight onto a draw list in `SceneGame::DrawGui()` (`SceneGame_Render.cpp`) or in a small header like `KeysWidget.h`.

```cpp
ImDrawList* dl = ImGui::GetBackgroundDrawList();   // under the menus (the pause menu covers it)
// ImGui::GetForegroundDrawList()                  // over everything, only for things that must never be covered

const Theme::Palette& pal = Theme::Pal();          // the colors of the look that is on
ImFont* font = Fonts::body;
dl->AddRectFilled(min, max, pal.bg);
dl->AddText(font, size, pos, pal.text, "LABEL");
```

Rules:
- Size things from the screen height (or `/ 1480` "demo pixels" like the other HUD parts), so 720p to 4K look the same.
- Make it work in all four looks (`look.style` 0 Smooth, 1 Pixel, 2 Amber, 3 ASCII). Use the Theme colors, square corners only.
- If it should grow out of the ship at the start, read the value from `hudAssemble`.
- Hide it on the title (`TitleOn()`) and during the credits.
- Use `PushFont(font, size)`, never `SetWindowFontScale()`.

---

## 6. Add a New Save Field or Setting

**Files:** `SaveData.h`, `SaveData.cpp`.

**A pilot value** (profile_<name>.dat):
```cpp
// SaveData.h
int newField = 0;
// SaveData.cpp, the profile save
<< "newfield " << newField << "\n"
// SaveData.cpp, the profile load
else if (key == "newfield") f >> newField;
// SaveData.cpp, the reset for a new pilot
newField = 0;
```

**A machine setting** (settings.dat): the same, but in `SaveMachineSettings()` / `LoadMachineSettings()`. Example: `showControls`, key `showcontrols`.

Old files without the key keep the default, nothing breaks. If you rename a key, also read the old name.

For a graphics setting, add its row in `GraphicsSettings.h` too (it is shared by the title Settings page and the pause menu).

---

## 7. Add a New Sound

Sound effects are FMOD events in Jacky's bank.

**Step 1:** Jacky adds the event in FMOD Studio and builds the banks into `audio/bank`.

**Step 2:** add its name in `SceneGameShared.h`:
```cpp
const std::string FxSFXNew = "SFXNew";
```

**Step 3:** load it in `SceneGame::OnCreate()` next to the other events, with the event path from FMOD Studio:
```cpp
FMOD_manager->loadEvent(FxSFXNew, "event:/SFX/SFX-New");
```

**Step 4:** play it:
```cpp
FMOD_manager->PlaySFXEvent(FxSFXNew);
```

Volume follows `SaveData::current.sfxVolume`.

A plain WAV (not FMOD) can still use `Sound` on an `SDL_AudioStream`: load it in `OnCreate()`, `Play(stream)`, `delete` it in `OnDestroy()`. For fast repeating sounds, `SDL_ClearAudioStream()` first so they do not pile up.

---

## 8. Add a New Environment Mesh

**Step 1:** export from Blender as OBJ into `meshes/` (in its own folder). Add the path to `MeshPaths.h`.

**Step 2:** one event in the level script:
```cpp
{ 5.0f, E::SPAWN_ENV_CHUNK,
  Vec3(15.0f, 0.0f, -10.0f),      // spawn: X 15 = right edge, Z must be -10
  "meshes/yourchunk.obj",
  Vec3(0.6f, 0.6f, 0.7f),         // color
  1.0f,                           // scale
  1.5f,                           // scroll speed (units per second to the left)
  0 },
```

LevelDirector preloads the mesh, spawns it on time, scrolls it and removes it.

---

## 9. Add a New Level

**Step 1:** `Level03Script.h` / `.cpp`:
```cpp
#pragma once
#include "LevelScript.h"
class Level03Script : public LevelScript {
public:
    std::vector<LevelEvent> GetEvents() const override;
};
```
```cpp
#include "Level03Script.h"
std::vector<LevelEvent> Level03Script::GetEvents() const {
    using E = EventType;
    return {
        { 0.0f, E::SET_ASTEROID_RATE, {}, nullptr, {}, 3.2f, 2.0f, 0 },
        { 0.0f, E::MUSIC_PHASE,       {}, nullptr, {}, 0.0f, 0.0f, 1 },
        // ... local times from 0
    };
}
```

**Step 2:** vcxproj and filters.

**Step 3:** register it in `SceneGame::OnCreate()` next to Level01 and Level02:
```cpp
levelDirector->AddScript(new Level03Script(), 360.0f);   // where it starts on the master timeline
```

Remember the boss holds the timeline at 126 s (Level01). Anything after it only plays once the boss section is done.

---

## 10. Add a New Upgrade

**Files:** `UpgradeTree.h`, `UpgradeTree.cpp` (Oliver's), maybe `Player.h`.

**Step 1:** add it before `COUNT`:
```cpp
enum class Upgrade : std::size_t { MAX_HP, SPEED, ..., SHIELD_RECOVERY, MISSILE_RELOAD, COUNT };
```

**Step 2:** its node in the constructor:
```cpp
nodes[toIndex(Upgrade::MISSILE_RELOAD)] = { "Missile Reload", 0, 10, 5, 1.2f, std::nullopt };
//                                          name            level max base mult prerequisite
```

**Step 3:** what it does, in `upgradeStat()`:
```cpp
else if (id == Upgrade::MISSILE_RELOAD) { /* change the player or the bullet */ }
```

The shop (`HUDRenderer::DrawUpgradeMenu()`) loops over every upgrade up to `COUNT`, so it shows up by itself. Check that it still fits on screen.

---

## 11. Add a Warp to a Level

```cpp
{   0.0f, E::WARP_ENTER, {}, nullptr, {}, 0.0f, 0.0f, 0 },   // jump in: peak speed to normal (6 s)
{ 136.0f, E::WARP_EXIT,  {}, nullptr, {}, 0.0f, 0.0f, 0 },   // jump out: normal to peak speed (8 s)
{  50.0f, E::WARP_FULL,  {}, nullptr, {}, 0.0f, 0.0f, 0 },   // full warp: up, hold, down
```

The durations are in `SceneGame_Update.cpp` (`TriggerWarpEnter(6.0f)`, `TriggerWarpExit(8.0f)`, the Q warp `TriggerWarp(10.0f, true)`). The Q warp opens the upgrade shop; a `WARP_FULL` from the level does not.

After a warp the player gets full control back over 2.5 s (`kPostWarpEaseDuration`).

---

## 12. Add a New Debug Key or Window

**Step 1:** a toggle in `SceneGame.h`:
```cpp
bool showMyDebugWindow = false;
```

**Step 2:** the key in `SceneGame_Input.cpp`, in the `SDL_EVENT_KEY_DOWN` switch:
```cpp
case SDL_SCANCODE_F11:
    showMyDebugWindow = !showMyDebugWindow;
    break;
```
Do not use F1 to F6: `SceneManager` takes those first and switches scenes.

**Step 3:** draw it in `DrawGui()` (`SceneGame_Render.cpp`). Hide it while the title is on (`!TitleOn()`), like the other debug windows:
```cpp
if (showMyDebugWindow && !TitleOn()) {
    ImGui::SetNextWindowPos(ImVec2(10, io.DisplaySize.y - 10), ImGuiCond_Always, ImVec2(0, 1));
    ImGui::Begin("My debug (F11)", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Text("Value: %.2f", myValue);
    ImGui::End();
}
```

Debug keys should be removed or put behind `#ifdef _DEBUG` before a public release.

---

## 13. Add a New Scene

**Files:** `NewScene.h` / `.cpp`, vcxproj and filters, `SceneSwitcher.h`, `SceneManager.h`, `SceneManager.cpp`.

**Step 1:** the class:
```cpp
#pragma once
#include "Scene.h"
class NewScene : public Scene {
public:
    bool OnCreate() override;
    void OnDestroy() override;
    void Update(const float deltaTime) override;
    void RenderBackground() override;
    void Render() const override;
    void HandleEvents(const SDL_Event& sdlEvent) override;
    void DrawGui() override;
};
```
(Check `Scene.h` for the exact signatures.)

**Step 2:** `SceneSwitcher.h`, add to `GameScene`:
```cpp
enum class GameScene { GAME, STG, JA, OLI, BOSS, MAIN, INTRO, LOGOS, NEWSCENE };
```

**Step 3:** `SceneManager.h`, add `NEWSCENE` to `SceneID`.

**Step 4:** `SceneManager.cpp`:
- in `Run()`, the switch that reads `SceneSwitcher::pending`: `case GameScene::NEWSCENE: BuildNewScene(SceneID::NEWSCENE); break;`
- in `BuildNewScene()`:
```cpp
case SceneID::NEWSCENE:
    currentScene = new NewScene();
    status = currentScene->OnCreate();
    currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
    break;
```
Every `SceneID` you can ask for must have a case here. Without one the old scene is deleted and the game closes (this is what F1 does now).

**Step 5:** switch to it from anywhere: `SceneSwitcher::Request(GameScene::NEWSCENE);`

If the scene should keep the sky, use `SpaceJourney::Shared()`. If it should keep the title music, leave MusicCarry alone.

---

## 14. Add a New Menu That Works in All Four Looks

Use `Theme.h`, the same as the pause menu and the title pages:

```cpp
Theme::PushWindowStyle();
ImGui::Begin("##mymenu", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar);
Theme::DecorateWindow();
Theme::Title("MY MENU");
Theme::BeginMenu("mymenu");                 // W/S, arrows and Enter work by themselves
if (Theme::Item("FIRST"))  { /* ... */ }
if (Theme::Item("SECOND")) { /* ... */ }
Theme::EndMenu();
Theme::Hint("ENTER CONFIRM");
ImGui::End();
Theme::PopWindowStyle();
```

Text size comes from `Theme::MenuTextSize()`. Test it in Smooth, Pixel, Amber and ASCII, at 720p and 4K.
