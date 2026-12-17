<p align="center">
  <img src="ComponentFramework/screenshots/Title_Pixel.png" alt="Alpha Wing EX Remake" width="100%">
</p>

<h1 align="center">Alpha Wing EX Remake</h1>

<p align="center">
  <b>A Muntasir Khan game</b><br>
  A 2.5D space shooter built from scratch in C++ and OpenGL,<br>
  a fan remake of the J2ME mobile classic <i>Alpha Wing EX</i> (Macrospace, 2004).
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white" alt="C++17">
  <img src="https://img.shields.io/badge/OpenGL-4.5-5586A4?logo=opengl&logoColor=white" alt="OpenGL">
  <img src="https://img.shields.io/badge/SDL-3-1E3A5F" alt="SDL3">
  <img src="https://img.shields.io/badge/Audio-FMOD%20Studio-000000" alt="FMOD Studio">
  <img src="https://img.shields.io/badge/Platform-Windows-0078D6?logo=windows&logoColor=white" alt="Windows">
  <img src="https://img.shields.io/badge/License-MIT-green" alt="MIT License">
</p>

<p align="center">
  <a href="#download-and-play">Download</a> &nbsp;·&nbsp;
  <a href="#controls">Controls</a> &nbsp;·&nbsp;
  <a href="#screenshots">Screenshots</a> &nbsp;·&nbsp;
  <a href="#every-system-in-the-game">Systems</a> &nbsp;·&nbsp;
  <a href="#how-the-engine-works">Engine</a> &nbsp;·&nbsp;
  <a href="#team-and-credits">Credits</a>
</p>

---

## About

Alpha Wing EX was one of my favorite games growing up. This remake rebuilds it from the ground up for modern hardware, on an engine of my own, with my own 3D models, my own effects and my own remix of the original theme.

It started as our team project for **GAME 211 Midstone** at **Humber Polytechnic** (Team MJO).

> This is a free, non-commercial student project. It is not for sale and it is not made by the original creators.

---

## Contents

- [Download and play](#download-and-play)
- [Controls](#controls)
- [Screenshots](#screenshots)
- [Every system in the game](#every-system-in-the-game)
- [How the engine works](#how-the-engine-works)
- [Build it from source](#build-it-from-source)
- [Team and credits](#team-and-credits)
- [Contact](#contact)
- [License](#license)

---

## Download and play

1. Download the Windows build from **itch.io**: [mdmuntasirkhan.itch.io/alpha-wing-ex-remake](https://mdmuntasirkhan.itch.io/alpha-wing-ex-remake)
2. Unzip it anywhere and run the game's `.exe`. Keep the folders that come with it next to the `.exe`.
3. If the game does not start, install the latest [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

---

## Controls

| Action | Keyboard | Mouse |
|---|---|---|
| Move | `W` `A` `S` `D` | |
| Laser | `Space` | Left click |
| Homing missile | `Right Shift` | Right click |
| Shield | `E` | |
| Lock on to a target | `Tab` (next), `Shift` + `Tab` (previous) | |
| Upgrades: thrust, max health, regeneration | `1` `2` `3` | |
| Hyperspace warp (hold for 3 seconds) | `Q` | |
| Change the look | `P` | |
| Pause menu | `Esc` | |

The keys and the mouse are also shown at the bottom of the screen while you play, and they light up as you press them.

---

## Screenshots

Grouped by part of the game, in the order you see them: intro, title menu, settings, new game, gameplay, the Spider boss and the outro.

### 1. Intro

<table>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Intro_MJO.png" alt="Team MJO"><br>Team MJO</td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Intro_BuiltWith.png" alt="Built with"><br>Built with</td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/Intro_FMOD.png" alt="FMOD"><br>Music and sound by FMOD Studio</td>
    <td align="center"><img src="ComponentFramework/screenshots/Intro_Notice.png" alt="Notice"><br>The notice: hold any key</td>
  </tr>
</table>

### 2. Title menu

The title in all four looks. Press **P** at any time to switch the whole game between them: the picture, the menus, the HUD and the credits all change together.

<table>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Title_Smooth.png" alt="Smooth"><br><b>Smooth</b></td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Title_Pixel.png" alt="Pixel"><br><b>Pixel</b></td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/Title_Amber.png" alt="Amber"><br><b>Amber</b></td>
    <td align="center"><img src="ComponentFramework/screenshots/Title_ASCII.png" alt="ASCII"><br><b>ASCII</b></td>
  </tr>
</table>

### 3. Settings

<table>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/TitleSettings_Smooth.png" alt="Settings, Smooth"><br>Smooth</td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/TitleSettings_Pixel.png" alt="Settings, Pixel"><br>Pixel</td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/TitleSettings_Amber.png" alt="Settings, Amber"><br>Amber</td>
    <td align="center"><img src="ComponentFramework/screenshots/TitleSettings_ASCII.png" alt="Settings, ASCII"><br>ASCII</td>
  </tr>
</table>

### 4. New game

<p align="center">
  <img src="ComponentFramework/screenshots/Title_NewGame.png" alt="New game" width="70%"><br>
  Starting a new pilot
</p>

### 5. Gameplay

<table>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Gameplay_Bot1.png" alt="Bot01"><br>The first bots: Bot01</td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/Gameplay_Bot3.png" alt="Bot03"><br>Bot03, the dasher</td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/Gameplay_Missile.png" alt="Missile"><br>Homing missiles</td>
    <td align="center"><img src="ComponentFramework/screenshots/Gameplay_Shield.png" alt="Shield"><br>The shield</td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/Gameplay_Bot2.png" alt="Bot02"><br>Bot02</td>
    <td align="center"><img src="ComponentFramework/screenshots/Gameplay_ASCII.png" alt="ASCII look"><br>The same level in the ASCII look</td>
  </tr>
</table>

### 6. Spider boss

<table>
  <tr>
    <td align="center" colspan="2"><img src="ComponentFramework/screenshots/SpiderBoss_Enrrance.png" alt="The entrance"><br>The entrance</td>
  </tr>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/SpiderBoss_P1.png" alt="Phase 1"><br>Phase 1</td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/SpiderBoss_P3.png" alt="Phase 3"><br>Phase 3</td>
  </tr>
</table>

### 7. Outro: the end credits

<table>
  <tr>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/CreditScene_Smooth.png" alt="Credits, Smooth"><br>The credits roll</td>
    <td align="center" width="50%"><img src="ComponentFramework/screenshots/CreditScene_ASCII.png" alt="Credits, ASCII"><br>The same roll in ASCII</td>
  </tr>
  <tr>
    <td align="center"><img src="ComponentFramework/screenshots/CreditScene_Director.png" alt="Created and directed by"><br>Created and directed by</td>
    <td align="center"><img src="ComponentFramework/screenshots/CreditScene_ThanksForPlaying.png" alt="Thank you for playing"><br>Thank you for playing</td>
  </tr>
</table>

---

## Every system in the game

Each system below says **what it is**, **how it works**, and **why it is in the game**. The file names point to where it lives in `ComponentFramework/`.

### 1. The start of the game

<details open>
<summary><b>Team intro</b> &nbsp;<code>SceneIntro</code>, <code>IntroTimeline.h</code></summary>

- **What:** the Team MJO intro, where a satellite builds itself piece by piece in glowing Tron lines.
- **How:** the whole animation is pure math on one clock, so the same time always gives the same picture. A debug window can pause and scrub it.
- **Why:** the first seconds set the tone. A team logo that builds itself says "this was made with care" before the game even starts.
</details>

<details open>
<summary><b>Logos and the notice</b> &nbsp;<code>SceneLogos</code></summary>

- **What:** the "built with" and FMOD screens, then a notice that explains this is a fan remake and warns about flashing lights.
- **How:** each page fades in and out. On the notice, holding any key fills a square faster and faster, and the key you hold appears inside it.
- **Why:** the notice has to be read once, but nobody should be forced to wait through it. Holding a key is a fair middle ground, and showing the key tells you the game heard you.
</details>

<details open>
<summary><b>The title as one continuous shot</b> &nbsp;<code>TitleShot</code>, <code>TitleMenu</code>, <code>TitleJump.h</code></summary>

- **What:** the title screen lives inside the game scene. When you start, the camera swings behind your ship, space tears open into a gate, the ship flies through threads of light, and the camera lands on the game view.
- **How:** a timed sequence ("Slipstream") moves the camera and fades the sky, with no scene cut between the title and level 1.
- **Why:** no loading screen between the menu and the action. You press start and you are flying.
</details>

<details open>
<summary><b>Pilot profiles, the Hangar and settings</b> &nbsp;<code>SaveData</code>, <code>ShipCatalog.h</code>, <code>GraphicsSettings.h</code></summary>

- **What:** create or load a pilot (with high scores), look at other ships in the Hangar, and change audio, video and graphics settings.
- **How:** each pilot is saved in its own file, and the computer's settings in another. Graphics have presets (Low to Ultra) and every change shows at once, no restart. The game always starts with the music and sound effects at 0.45 or louder.
- **Why:** players expect to keep their progress and tune the game to their PC. The Hangar shows ships that a future shop can sell.
</details>

<details open>
<summary><b>QR codes on the title</b> &nbsp;<code>QrCodes.h</code></summary>

- **What:** three QR codes under the menu: the project on GitHub, my portfolio and my LinkedIn.
- **How:** the codes are stored as grids of squares and drawn with the UI, so there are no image files. Each one was scan-tested.
- **Why:** anyone who plays the game, at a showcase or on itch.io, can find the code and me with their phone in a second.
</details>

### 2. The look

<details open>
<summary><b>Four looks</b> &nbsp;<code>Theme.h</code>, <code>Fonts</code>, <code>TermUi.h</code>, <code>AsciiBanner.h</code></summary>

- **What:** Smooth, Pixel, Amber and ASCII, switched with **P**.
- **How:** every menu asks the theme how to draw itself, so one key changes the colors, the fonts, the frames and the titles of the whole game together.
- **Why:** the original was a phone game with a pixel look. The four looks let the remake honor that, or look modern, or look like an old ship computer, without making four games.
</details>

<details open>
<summary><b>The camera lens</b> &nbsp;<code>IntroPost.h</code></summary>

- **What:** a "lens" every frame goes through: glow, autofocus blur, a little color fringe, film grain and dark edges, plus the pixel, amber and ASCII filters.
- **How:** the scene is drawn into an off-screen picture first, then shaders turn that picture into the final image. The ASCII look turns every cell of the screen into a character from a small glyph texture.
- **Why:** it gives everything one consistent, cinematic finish, and it is what makes the four looks possible.
</details>

<details open>
<summary><b>The space sky and the black hole</b> &nbsp;<code>SpaceJourney.h</code></summary>

- **What:** the background of the whole game: planets that turn, nebulas, and now and then a black hole.
- **How:** the sky shows every kind of planet before any repeats, in a different order every run. The black hole is ray traced in a shader, bending the light of the stars behind it.
- **Why:** a space shooter lives in its background. A sky that keeps changing makes the level feel like a journey, not a loop.
</details>

<details open>
<summary><b>Particles and hit effects</b> &nbsp;<code>Particles.h</code>, <code>LaserBolts.h</code>, <code>ShotRenderer.h</code></summary>

- **What:** explosions, sparks, burning rock, missile trails and the crescent-shaped laser bolts of the original game.
- **How:** thousands of small glowing points are sent to the graphics card in one go. Kills also add a tiny pause (hit stop) and a little screen shake.
- **Why:** hits have to feel like hits. Small pauses, sparks and shake make every shot satisfying.
</details>

<details open>
<summary><b>The HUD</b> &nbsp;<code>HUDRenderer</code>, <code>HudAssemble.h</code>, <code>ShieldBars.h</code>, <code>HeatGauge.h</code>, <code>CoreHeat.h</code>, <code>MissileDock.h</code>, <code>KeysWidget.h</code></summary>

- **What:** health and shield bars that wrap around the ship, a heat gauge and trace, missiles hanging under the ship, the on-screen keys and mouse, and the pause menu.
- **How:** during the opening jump, every HUD piece grows out of the ship into its place. The missiles are real 3D models that fly back into their slots when they reload.
- **Why:** the important information sits around the ship, where your eyes already are, instead of in the corners of the screen.
</details>

### 3. Flying and fighting

<details open>
<summary><b>The ship</b> &nbsp;<code>Player</code></summary>

- **What:** your ship, Alpha Wing EX.
- **How:** smooth, weighty movement with thrust and damping, knockback when you are hit, health and lives.
- **Why:** everything else is built on how the ship feels. It has to be quick, but with enough weight that dodging feels earned.
</details>

<details open>
<summary><b>Lasers, homing missiles and the lock-on</b> &nbsp;<code>Bullet</code>, <code>TargetingSystem</code></summary>

- **What:** fast lasers, three homing missiles that reload, and a reticle that locks on to enemies.
- **How:** the reticle picks the most important target, and you can switch with Tab. It aims ahead of moving targets, so missiles meet the enemy instead of chasing its tail.
- **Why:** lasers are for skill, missiles are for pressure. The lock-on makes missiles feel smart and lets you choose your fight.
</details>

<details open>
<summary><b>The shield</b> &nbsp;<code>ShieldFx.h</code>, <code>ShieldAudio.h</code></summary>

- **What:** a shield that blocks damage, bounces enemy bullets back and slows time while it is up.
- **How:** the electricity around it grows as you use it up, with warning sounds at 80 and 90 percent, and a recharge you can watch.
- **Why:** it is your panic button and your counter-attack in one. The slow motion and the warnings let you use it with skill, not just as a free hit.
</details>

<details open>
<summary><b>Heat</b> &nbsp;by Oliver McCormack</summary>

- **What:** every shot builds heat in the ship's core. Too much heat and the weapons shut down until the ship cools.
- **How:** heat rises with each shot and falls over time. The gauge and the trace show it as it happens.
- **Why:** without heat you would hold the trigger forever. Heat makes you choose when to shoot.
</details>

<details open>
<summary><b>Power cells, the beacon and upgrades</b> &nbsp;<code>PowerCells.h</code>, <code>ShardBeacon</code>, upgrades by Oliver McCormack</summary>

- **What:** enemies drop power cells. Fly close and an electric arc reels them in. Spend them on upgrades with keys 1, 2 and 3.
- **How:** each cell has its own magnetic field, and the arc snaps if you pull away too hard. When you lose a life, your cells drop at a beacon, and you can fly back for them.
- **Why:** collecting gives you a reason to move around the screen, and the beacon turns a loss into a small chase instead of plain punishment.
</details>

<details open>
<summary><b>Slow motion and the two clocks</b> &nbsp;<code>SceneGame_Update.cpp</code></summary>

- **What:** the pause menu slows the world down instead of freezing it, the shield slows time, and kills add tiny hit stops.
- **How:** the world runs on a scaled clock that eases in and out of slow motion. The player keeps a separate clock, so the ship stays responsive.
- **Why:** a frozen pause feels dead. A world that keeps drifting in slow motion behind the menu feels alive.
</details>

<details open>
<summary><b>The death rewind</b> &nbsp;<code>DeathRewind.h</code>, <code>RewindTape.h</code>, <code>ShipShatter.h</code></summary>

- **What:** when your ship is destroyed, it breaks into pieces, time rewinds the last seconds, and the ship rebuilds itself before you choose to retry or exit.
- **How:** while you play, the game keeps the last seconds as small pictures on the graphics card. On death they play backwards, while the ship's pieces (cut from the real 3D model) fly home, outer parts first, core last.
- **Why:** a game over usually breaks the flow. This turns it into a moment worth watching and gets you back into the game fast.
</details>

### 4. Enemies and the level

<details open>
<summary><b>The level director</b> &nbsp;<code>LevelDirector</code>, <code>Level01Script.cpp</code></summary>

- **What:** the timeline of the level: when each enemy comes, how many asteroids there are, when the music builds and drops, and when the boss arrives.
- **How:** a level script is a simple list of timed events. The director plays them in order and calls the right part of the game for each one.
- **Why:** the level is designed, not random. The first 15 seconds are only asteroids to learn the controls, then each part brings something new, with breathers in between, and about 2:10 to the boss.
</details>

<details open>
<summary><b>Asteroids</b> &nbsp;<code>Asteroid</code></summary>

- **What:** big and small rocks that crack, catch fire and break apart.
- **How:** every rock has its own health and burn state, and pieces split off as it takes damage.
- **Why:** they are the first thing you shoot, so they teach aiming and make the screen feel full without being unfair.
</details>

<details open>
<summary><b>Bot01, Bot02 and Bot03</b> &nbsp;<code>Bot01</code>, <code>Bot02</code>, <code>Bot03</code> (Bot03 by Jacky)</summary>

- **What:**
  - **Bot01:** comes in lines, in pincers (top and bottom at once) or with a shield.
  - **Bot02:** a pair that fires slow, heavy shots you can bounce back with your shield.
  - **Bot03:** a red bot that dashes sideways leaving after-images, or carries the same electric shield as your ship.
- **How:** bots fly in, then hover in front of you at a distance and follow you up and down. They keep apart from each other, and they leave after a while. Only one Bot03 is on screen at a time, and the dasher keeps coming back until you destroy it.
- **Why:** each enemy asks for something different: aim, movement, timing your missiles around shields, using your shield to reflect. Few enemies with clear behavior are more fun than a crowd.
</details>

<details open>
<summary><b>The Spider boss</b> &nbsp;<code>BossEncounter.h</code>, <code>BossGate</code>, <code>BossArena</code>, <code>BossSpider</code>, <code>BossBullets</code></summary>

- **What:** the end of the level: the enemies stop, a station slides in, you fly down a stepped corridor into an arena, and the Spider attacks.
- **How:** the boss picks attacks from tables that change with its phases: bullets, guided missiles and charges across the screen with a warning lane. Its body is solid and electric, so touching it shocks you and pushes you away.
- **Why:** a boss is the test of everything the level taught. The corridor entrance gives a moment of calm and scale before the fight.
</details>

### 5. Sound, music and the ending

<details open>
<summary><b>Dynamic music</b> &nbsp;<code>FMOD_AudioManager</code> (by Jacky), <code>SceneGame_Update.cpp</code></summary>

- **What:** the game music is an FMOD Studio event with a build-up (with a riser) and a beat.
- **How:** in the level, the timeline tells FMOD when to build and when to drop the beat: the beat drops as the first bots arrive and again as Bot02 comes in. In the boss fight, the music follows your health, with a gap between the switch points so a riser always finishes into its beat.
- **Why:** music that reacts to the game feels like a DJ set: calm when it is calm, and the drop lands with the action.
</details>

<details open>
<summary><b>Sound effects</b> &nbsp;<code>FMOD_AudioManager</code>, <code>SoundManager</code></summary>

- **What:** lasers, hits, missile hits, explosions, shield hits and UI clicks.
- **How:** every kind of hit on every enemy has its own sound, and big kills always play their explosion.
- **Why:** sound is half of how a hit feels. Every hit you land should be heard.
</details>

<details open>
<summary><b>The ending and the credits</b> &nbsp;<code>CreditsRoll.h</code>, <code>MusicCarry.h</code></summary>

- **What:** after the Spider dies, the game music fades into the title theme, the credits roll over the sky while your ship floats, and THE END holds while the title loads.
- **How:** the title theme plays on a music player that lives above the scenes, so it keeps playing with no break when the game goes back to the title. The same credits can be watched from the title menu.
- **Why:** an ending should feel like an ending. The credits thank everyone who helped, and the music carrying on makes the return to the title feel smooth.
</details>

### 6. Tools for development

<details>
<summary><b>Debug windows</b> &nbsp;<code>DebugOverlay</code>, <code>GpuTimer.h</code></summary>

- **What:** live graphs of frame time and GPU time, a camera tuner and a look tuner.
- **How:** small ImGui windows, opened with the function keys in a development build.
- **Why:** to keep the game above 60 frames per second and to tune the feel without rebuilding.
</details>

---

## How the engine works

The game runs on its own small engine, written in C++ on top of four libraries:

| Library | What it does in the game |
|---|---|
| **SDL3** | The window, the keyboard and mouse, and the sound streams |
| **OpenGL** | Everything you see: the ships, the sky, the effects and the four looks |
| **Dear ImGui** | The menus, the HUD and the credits |
| **FMOD Studio** | The dynamic music and the sound effects |

### The big picture

- **The SceneManager** opens the window, keeps the clock and runs the game loop. Every frame it hands the input to the current scene, updates it and draws it.
- **A Scene** is one part of the game. The game plays three in a row: **SceneIntro** (the team intro), **SceneLogos** (the logos and the notice) and **SceneGame** (the title, the level, the boss and the credits, all in one continuous shot). The other scenes in the project are test scenes from development.
- **SceneGame** owns everything in the level: the player, the enemies, the level timeline, the boss, the HUD, the sky and the sound.
- **The LevelDirector** plays a **level script**, a list of timed events such as "two Bot01s at 0:15", "Bot02 at 1:18" or "the boss at 2:06".
- **Every enemy** comes from one base class, **Enemy**, so the scene can update, draw and reset all of them the same way.

### Class diagrams

The diagrams show the two relationships from the course: **is a subclass of** (a line with a hollow triangle) and **has an instance of** (a line with a diamond).

#### The engine and the scenes

```mermaid
classDiagram
    class SceneManager {
        -Scene currentScene
        -Window window
        -Timer timer
        -bool isRunning
        +Initialize() bool
        +Run() void
        -BuildNewScene(SceneID) bool
    }
    class Scene {
        <<abstract>>
        +OnCreate() bool
        +OnDestroy() void
        +Update(deltaTime) void
        +Render() void
        +HandleEvents(SDL_Event) void
        +DrawGui() void
    }
    class SceneIntro {
        +Update(deltaTime) void
    }
    class SceneLogos {
        -float t
        -bool holding
        +Update(deltaTime) void
    }
    class SceneGame {
        -float timeScale
        -int score
        -bool gamePaused
        +Update(deltaTime) void
        +Render() void
        +HandleEvents(SDL_Event) void
    }
    SceneManager o-- Scene
    SceneManager *-- Window
    SceneManager *-- Timer
    Scene <|-- SceneIntro
    Scene <|-- SceneLogos
    Scene <|-- SceneGame
```

#### What the game scene is made of

```mermaid
classDiagram
    class SceneGame
    class Player {
        -Vec3 position
        -float health
        -int lives
        +Update(deltaTime) void
        +TakeDamage(amount) void
    }
    class Bullet {
        +SpawnHoming(muzzle, target) void
        +Update(deltaTime) void
    }
    class LevelDirector {
        -float levelTime
        -vector~LevelEvent~ timeline
        +AddScript(script, timeOffset) void
        +Update(deltaTime) void
    }
    class BossEncounter {
        +Start(delay) bool
        +IsActive() bool
    }
    class TitleShot {
        -TitleMenu menu
        +DrawMenu() Action
    }
    class TitleMenu {
        -CreditsRoll creditsRoll
        +Draw(alpha, canUse) Result
    }
    class HUDRenderer {
        +DrawSurroundingBars() void
    }
    class FMOD_AudioManager {
        +PlayBGMEvent(name) bool
        +PlaySFXEvent(name) bool
    }
    SceneGame *-- Player
    SceneGame *-- Bullet
    SceneGame *-- LevelDirector
    SceneGame *-- Asteroid
    SceneGame *-- Bot01
    SceneGame *-- Bot02
    SceneGame *-- Bot03
    SceneGame *-- BossSpider
    SceneGame *-- BossEncounter
    SceneGame *-- BossArena
    SceneGame *-- BossBullets
    SceneGame *-- Environment
    SceneGame *-- TitleShot
    SceneGame *-- HUDRenderer
    SceneGame *-- TargetingSystem
    SceneGame *-- DeathRewind
    SceneGame *-- CreditsRoll
    SceneGame *-- PowerCells
    SceneGame *-- ShardBeacon
    SceneGame *-- Particles
    SceneGame *-- IntroPost
    SceneGame *-- SoundManager
    SceneGame *-- FMOD_AudioManager
    TitleShot *-- TitleMenu
    TitleMenu *-- CreditsRoll
```

#### Enemies and the level

```mermaid
classDiagram
    class Enemy {
        <<abstract>>
        #vector~Debris~ debris
        +Update(deltaTime, playerX, playerY) void
        +Render(shader, projection, view) void
        +Reset() void
        +OnDestroy() void
    }
    class Asteroid {
        +DamageAsteroid(index, amount) bool
        +SetSpawnRates(large, small) void
    }
    class Bot01 {
        +TriggerWave(type, count, interval) void
        +DamageBot01(index, amount) bool
    }
    class Bot02 {
        +Spawn(playerY) void
        +DamageBot02(index, amount) bool
    }
    class Bot03 {
        +TriggerWave(type, count, interval) void
        +DamageBot03(index, amount) bool
    }
    class BossSpider {
        +TakeDamage(amount) bool
        +CheckDashHit(point, radius) bool
    }
    class LevelScript {
        <<abstract>>
        +GetEvents() vector~LevelEvent~
    }
    Enemy <|-- Asteroid
    Enemy <|-- Bot01
    Enemy <|-- Bot02
    Enemy <|-- Bot03
    Enemy <|-- BossSpider
    LevelScript <|-- Level01Script
    LevelScript <|-- Level02Script
    LevelDirector o-- LevelScript
```

---

## Build it from source

1. Install **Visual Studio 2022** with the **Desktop development with C++** workload.
2. Extract `GameDev.7z` straight to your C drive, so you have `C:\GameDev`. It holds the framework and the math library.
3. Clone this repository and open `ComponentFramework.sln`.
4. Choose **x86** and **Debug** or **Release**, then build and run.

> The project uses **C++17**. If Release does not build, open *Project Properties > C/C++ > Language* and set *C++ Language Standard* to *ISO C++17* for Release too.

SDL3, GLEW, Dear ImGui and the FMOD API are already included in the repository.

---

## Team and credits

<p align="center">
  <b>Created and directed by Muntasir Khan</b><br>
  Game design, programming, UI and HUD, 3D art, visual effects, sound and music
</p>

### Team MJO, GAME 211 Midstone

| Name | Role |
|---|---|
| **Muntasir Khan** | Director, game design, programming, art, effects, music |
| **Jacky (Yaoqiang Yu)** | FMOD audio and banks, linker setup, merging, HUD concept, Bot03 enemy |
| **Oliver McCormack** | Heat system and upgrade system |

### With thanks to

| | |
|---|---|
| **Playtesters** (GAME 211 classmates) | Eren Ayaz, Miguel Domingues, Colin Wuthmann |
| **Instructor** | Juriel Garcia Sanchez, GAME 211, Humber Polytechnic |
| **Framework and math library** | Scott Fielder, Humber Polytechnic |
| **Development assistant** | Claude by Anthropic, for research, prototyping and debugging support. All design, direction and final decisions were made in-house. |
| **Special thanks** | My family and my wife, for their support |

### Third-party work

| | |
|---|---|
| **Music** | The title theme is a remix of the Alpha Wing EX theme. "Hidden T" by Enrico Sangiuliano, released on Drumcode, remixed for this game in Ableton Live. All rights belong to the artist. |
| **Sound** | Additional sound by craigsmith, Freesound (CC0) |
| **Planet textures** | [Solar System Scope](https://www.solarsystemscope.com/textures/) (CC BY 4.0) |
| **Fonts** | Exo 2 by Natanael Gama (SIL Open Font License), Fixedsys Excelsior by Darien Valentine |
| **Technology** | Made with FMOD Studio by Firelight Technologies Pty Ltd. SDL3, OpenGL, GLEW, Dear ImGui by Omar Cornut, tiny_obj_loader by Syoyo Fujita, Blender, Visual Studio |
| **Based on** | Alpha Wing EX, Macrospace, London, 2004 (later Glu Mobile). All names, logos and trademarks belong to their owners and are shown only to say what the game is based on and made with. |

---

## Contact

<p align="center">
  <a href="https://github.com/mdmuntasirkhan"><b>GitHub</b></a> &nbsp;·&nbsp;
  <a href="https://mdmuntasirkhan.github.io/"><b>Portfolio</b></a> &nbsp;·&nbsp;
  <a href="https://www.linkedin.com/in/mdmuntasirkhan99"><b>LinkedIn</b></a>
</p>

---

## License

The code is released under the **MIT License** (see [`LICENSE`](LICENSE)).

The music, textures, fonts and the original Alpha Wing EX name belong to their owners, as listed above, and are not covered by that license.
