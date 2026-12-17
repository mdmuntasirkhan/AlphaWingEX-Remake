# Alpha Wing EX Remake: Game Design Document

Living document. We update it every time something in the game changes.
Last updated: Dec 16, 2026 (from the code on branch Muntasir, commit 83dd6d1, after the merge with main).

---

## 1. What this game is

Alpha Wing EX Remake is a 2.5D side scrolling space shooter. It is a remake of Alpha Wing EX by Macrospace (2004, later Glu Mobile), a J2ME phone game I played as a kid. The game world is flat (the ship and enemies live on one plane), but everything is real 3D models seen through a perspective camera, so it has depth and lighting.

It is built from scratch in C++ with SDL3, OpenGL, ImGui for the menus and HUD, and FMOD for the music and sound effects. It runs on Windows, built with Visual Studio (x86).

It is my Midstone project (GAME 211) at Humber Polytechnic, made by Team MJO: Muntasir Khan, Jacky (Yaoqiang Yu) and Oliver McCormack. Instructor: Juriel Garcia Sanchez.

Where I want it to go after school: a space shooter that slowly turns into a first person ship management game at the end. That is the dream. The class version is the shooter part only.

## 2. The player's fantasy

You are the pilot of the Alpha Wing, a small fast ship, going through a hostile field of asteroids, bots and a boss. You shoot, you dodge, you manage your heat and your shield, and you spend the power cells you collect to make the ship better.

The feeling I want: fast, a bit risky, and always one more thing to manage (heat, shield, missiles). Not a bullet hell where you only dodge. You have tools and you have to use them at the right time.

## 3. How the game flows

1. **Intro** (SceneIntro): the opening shot in the shared space sky.
2. **Logos** (SceneLogos): the FMOD logo, the software logos, then the notice. Any key goes to the next logo page. On the notice, holding a key speeds it up and the square on the right shows the key you hold.
3. **Title** (inside SceneGame): the ship flies in, the menu is on the right: NEW GAME, LOAD GAME, SETTINGS, CREDITS, EXIT. Under the menu, on the main page only, are three QR codes: GITHUB (the game's repo), PORTFOLIO and LINKEDIN. A hangar strip at the bottom shows the three ships (only Alpha Wing EX can be flown in Release builds).
4. **The jump**: when a pilot is ready, the title flies into the game in one shot with no cut (the slipstream tunnel), and the HUD forms around the ship.
5. **The level** (Level01Script): about 2 minutes 10 seconds of asteroids and bots, with the music building and dropping on the timeline.
6. **The boss section**: lead in, the corridor through the arena hull, WARNING, then the spider boss fight.
7. **The ending**: after the boss, the end credits roll over the space sky with the music, then THE END card ("returning to title"), then the title fades back in.
8. **Game over**: TRY AGAIN (from the start of the level), BACK TO TITLE, EXIT. With the EX-S Star the last death is a rewind instead (see 5).

## 4. Controls

| Input | What it does |
|---|---|
| W A S D | Move the ship |
| Space or left click | Fire laser |
| Right click or Shift | Fire homing missile (3 in the dock, reloads on its own) |
| E | Shield on or off |
| Tab (Shift+Tab) | Switch the lock to the next (previous) enemy |
| Q (hold 3 seconds) | Hyperspace warp, opens the upgrade shop at full speed |
| 1 / 2 / 3 | Old quick upgrades: thrust, max health, health regen |
| P | Change the look: Smooth, Pixel, Amber, ASCII |
| Caps Lock | Show or hide the on-screen controls |
| Esc | Pause menu |

The full list, with menus and developer keys, is in CONTROLS.md.

## 5. Core systems

### Ship and movement
The ship has thrust and friction, not instant movement. It has a speed cap and it stops at the edge of the screen. It rolls a little when you go up or down. The screen edge is worked out from the window aspect ratio, so it works on wide and normal screens.

### Health, lives and death
100 health to start, 3 lives. When health hits zero you lose a life and health refills. When lives hit zero it is game over. Health can regen slowly after you buy the regen upgrade.

When you die you drop your power cells in a beacon (the satellite). Fly near it and an electric arc reels it in and gives the cells back. Die again before you get it and those cells are gone.

With the EX-S Star the last death is a rewind instead of a game over screen: time slows, the ship breaks into pieces, the last seconds play backwards while the ship rebuilds, and you get RETRY or EXIT.

### Weapons
- **Laser**: small blue crescent bolts that fire from under the nose. If you are locked on an enemy, the laser curves toward it a little.
- **Missiles**: 3 in the dock, one comes back every 3 seconds. They launch straight, slow down, then steer to the target and speed up for the hit. Right click or Shift fires one.
- **Lock on** (TargetingSystem): the reticle searches in front of the ship and locks after 0.7 s. Tab picks the next target. It is the only cursor while flying.

### Heat
Every shot adds heat. Laser with Space is 4.5, click is 3.5, missile is 15. The shield adds 18 per second while it is on. Heat cools by 12 per second. If heat reaches the maximum the ship overheats and locks down: no shield, no weapons, until it cools down. This is the main thing that stops you from just holding fire. Built by Oliver.

### Shield
10 seconds of shield from a full charge. How fast it recharges depends on how much you used: under 80 percent used is fast, 80 percent and up is half speed, 90 percent or running dry is the slowest (0.15). While the shield is on you take no damage and it can reflect bullets.

While the shield is on, the world slows down (to a quarter of its speed, and lower near the end of the shield). Only the world slows: the ship, its shots, heat and the shield itself keep normal time, so the shield never lasts longer.

### Power cells (currency)
Enemies drop power cells (the save file still calls them shards). They are cyan hex chips that turn like coins. Fly close and an electric arc locks them to the ship and reels them in. Pull away too hard and the arc snaps. Kills worth 5 or more drop big cells worth 5.

### Upgrades
Oliver built the upgrade system (UpgradeTree). There are 7 upgrades:

| Upgrade | What one level does |
|---|---|
| Max Health | +50 max health (and +50 health) |
| Movement Speed | thrust x 1.05 |
| Health Regeneration | +0.005 regen |
| Max Heat Capacity | +20 max heat |
| Heat Recovery Rate | +0.05 heat recovery |
| Max Shield Duration | max shield x 1.1 |
| Shield Recovery Rate | shield recharge x 1.1 |

Each one starts at 5 cells, costs 1.2 times more per level, and goes up to level 10.

Jacky built the shop: hold Q for 3 seconds, the warp starts, and at full speed the UPGRADES menu opens. You buy with your cells and Esc closes it.

There is also a "pick one starting upgrade" screen (3 random upgrades, the one you pick gets 5 free levels and is saved). It is switched off for now (`enableStartingUpgradeMenu = false` in SceneGame.h).

To decide: the old 1, 2, 3 keys still buy upgrades with their own prices, and shop levels are not saved yet.

### Warp
The level timeline uses warp events (the jump in at the start, the jump out after the boss). Hold Q for 3 seconds for a cinematic warp that opens the shop. During the Q warp the world does not move on.

### Pause
Escape does not freeze the world. The world slides into very slow motion (5 percent speed) behind the menu, and comes back when you resume. The ship does not steer and nothing fires behind the menu.

### Kill feel
Every kill explodes (flash, shock ring, fireball, embers), shakes the screen a little and pauses the world for a few hundredths of a second (longer for the boss). Laser effects are cold (blue, white), explosions and missiles are warm.

## 6. Enemies

| Enemy | Health | Score | What it does |
|---|---|---|---|
| Large asteroid | 6 | 50 | Spins, chips when hit, breaks into 5 burning pieces |
| Small asteroid | 3 | 25 | Same, smaller |
| Bot01 | 10 | 100 | Comes in waves: standard, pincer (top and bottom at once), shielded. Hovers about 5 units in front of you, keeps its distance from other bots, leaves after 10 s (12 s if shielded) |
| Bot03 (Jacky) | 10 | 100 | The red bot. Kinds: dash (with after-images, comes back from the right until killed), shielded (electric shield), pincer pair, standard. Only one Bot03 on screen at a time, the rest wait in a queue |
| Bot02 | 20 | 300 | The mini boss. Hovers and shoots gold orbs at you |
| Spider boss | 400 | 2000 | Walks in, moves between set points while its head follows you, fires one attack at each stop. Three phases: 100 to 60 percent, 60 to 30, under 30. Its body is solid: touching it shocks you (15 damage, every 0.6 s) and pushes you out |

A kill with the shield (ramming) scores 10 (bots) or 5 (asteroids).

## 7. Levels and the level director

A level is a list of timed events (a script). The LevelDirector walks that list while the level time runs. Events can spawn environment chunks, change phase, spawn bot waves, set the asteroid rate, change the music phase, start a warp, or start the boss encounter. When the boss encounter starts the timeline waits (holds) until the boss is done.

The Level 1 timeline (Level01Script.cpp):

| Time | What happens |
|---|---|
| 0:00 | Warp in. Only asteroids (a few more than usual) to learn the HUD and shooting. Music: the build |
| 0:08 | Music: the riser, the beat drops as the first bots come |
| 0:15 | Two Bot01s, 3 seconds apart. Asteroids back to normal |
| 0:30 | Bot03 dasher |
| 0:47 | Bot01 pincer (top and bottom) |
| 1:02 | Bot03 with the electric shield |
| 1:10 | Music back to the build, then the riser at 1:14 |
| 1:18 | Bot02's moment: nothing else comes for 20 seconds |
| 1:40 | A dasher, then a shielded Bot01 at 1:46 |
| 1:58 | A breather: fewer rocks, music back to the build |
| 2:06 | The boss section starts (the spider walks in at about 2:10) |
| after the boss | Warp out, 10 seconds after the boss section ends (the timeline holds during the fight) |

Level02Script is registered at 180 seconds but has no events yet.

## 8. Audio

FMOD runs the music and the sound effects (Jacky's FMOD_AudioManager). The main theme event has one parameter, "intensive": 0 is the build (the riser), 3 is the beat. In the normal level the timeline sets it (MUSIC_PHASE events). In the boss fight the boss health sets it: the beat comes at 50 percent health or lower, goes back above 65 percent, and holds at least 8 seconds before it can change.

The global "PitchLevel" parameter drops the pitch when the player is hit.

The title theme (the Alpha Wing EX theme, remixed) plays on MusicCarry, an SDL stream that lives above the scenes, so it does not stop when a scene is rebuilt. The end credits use "Hidden T" by Enrico Sangiuliano (released on Drumcode), remixed for this game in Ableton Live.

Music and sound effects start at 0.45 volume and never load quieter than that.

The game also sets a "paused" parameter for a beat loop during the pause (see FMOD_PAUSE_LOOP.md). The FMOD Studio side of it is not built yet.

## 9. Save system

Profiles are saved as profile_<name>.dat (cells, high score, health, lives, score, position, level time, the lost-cell beacon, the starting upgrade). Machine settings are in settings.dat (video, graphics, Show FPS, Show controls, volume). The game autosaves every 10 seconds and when you lose a life, quit, or go back to the title. The high score is updated when a run is saved, including a win.

## 10. Look and feel

- World plane at z = -10, camera at z = 5.7, field of view 48 degrees.
- **Four looks** (P): Smooth, Pixel, Amber, ASCII. Every menu and the HUD follow the look (Theme.h). The text is Exo 2 in Smooth and the Fixedsys pixel font in the others. No rounded corners anywhere.
- **The lens** (IntroPost): glow, film grain, soft dark edges, shake. The HUD is drawn after it, so it does not shake or blur.
- **The space journey** (SpaceJourney): one sky for the whole game, made in a shader: nebula, stars, textured planets, a black hole, comets. A sky director picks what crosses the screen.
- **The HUD forms around the ship** during the opening jump: health and shield bars, heat trace, missile dock, the lock-on reticle, lives, cells and the timer.
- **On-screen controls** (KeysWidget.h): the keys (WASD, arrows, Q, E, Tab, Space, Shift) and the mouse in the bottom left light up as you press them. Caps Lock or the settings turn them on and off. They hide while paused.
- **Graphics settings**: quality preset, render scale, glow, sky detail, particles, Show FPS, Show controls.
- At least 60 FPS in every look.

## 10b. Credits and who did what

- **Muntasir Khan**: created and directed. Game design, programming, UI and HUD, 3D art, visual effects, sound and music.
- **Jacky (Yaoqiang Yu)**: FMOD audio, linker setup, merging, the first HUD concept, Bot03, the upgrade shop.
- **Oliver McCormack**: heat system and upgrade system.
- **Playtesters** (GAME 211 classmates): Eren Ayaz, Miguel Domingues, Colin Wuthmann.
- **Scott Fielder**: the framework and math library.
- **Instructor**: Juriel Garcia Sanchez, GAME 211, Humber Polytechnic.
- **Development assistant**: Claude by Anthropic (research, prototyping and debugging support). All design, direction and final decisions made in-house.

The full list (music, sounds, textures, fonts, technology) is in the end credits (CreditsRoll.h).

## 11. What is done and what is not

Done and running: intro, logos, title with menu and QR codes, the jump, ship, laser, missiles, lock on, heat, shield, power cells, the beacon, upgrades and the shop, asteroids, Bot01, Bot02, Bot03, level director with the music timeline, spider boss, credits and THE END, pause menu, settings, save and load, four looks, on-screen controls.

Before the release (itch.io):
- Release build (x86, C++17), with the DLLs and folders, tested on another PC.
- Remove or lock the developer keys (F1 closes the game, I gives 9999 cells).
- Decide the 1, 2, 3 keys and saving the shop levels.
- Permissions: Enrico Sangiuliano (Hidden T) and the Humber logo.

Later (after class): Level 2, the FMOD pause loop, death rewind for the other ships, and the first person ship management part.

## 12. Change log

| Date | What changed |
|---|---|
| Dec 3, 2026 | First draft of this document. |
| Dec 2026 | SceneMuntasir renamed to SceneGame and split into 6 files. Title shot added. |
| Dec 3, 2026 | Mesh files moved into folders, all paths now live in MeshPaths.h. The 88 MB deadmou5 wave is no longer loaded. |
| Dec 3, 2026 | One title only. Old title scene removed. New menu (TitleMenu) inside the title shot: NEW GAME, LOAD GAME, SETTINGS, CREDITS, EXIT. Pilot names are limited to letters, numbers, - and _. A new pilot cannot reuse an existing name. |
| Dec 3, 2026 | HUD fly-in (HudAssemble.h) during the opening jump. The autofocus reticle no longer draws before it is placed (it showed a plus sign in the middle of the screen). Lock on starts after the jump. The Windows arrow is hidden while flying. |
| Dec 3, 2026 | HUD pieces fly in separately, no rotation. The notice (last logo page) no longer fades to black: it stays while the game loads and the title fades it out (a copy of the last picture is kept when a scene changes). Title menu comes in sooner and the ship flies in from the far back. Long frames are clamped to 0.1 s, so a loading scene no longer jumps the new scene forward. |
| Dec 3, 2026 | The HUD now forms from inside the ship (grows outward) instead of flying in from the sides. One long opening hyper jump: it starts during the title move and continues into the level (before there were two jumps with a pause between them). The notice page is one second shorter. |
| Dec 3, 2026 | The notice now goes see-through over about 3 s while the title comes up from black behind it (the title view is tighter and the ship starts closer, so it reads through the notice). Title music: the Alpha Wing EX theme loops on the title menu and fades out when NEW GAME starts, while the game music (FMOD BGM-Dynamic) starts and fades in during the opening jump. Both follow the saved music volume. |
| Dec 3, 2026 | Fixed the glitch when a logo page is skipped (cards stayed but the icons were missing). The scene was replaced in the middle of a frame and its logo pictures were deleted while the frame still pointed at them. A skip now fades to black first, and the frame that leaves draws only black. |
| Dec 3, 2026 | Logo pages: each key press goes to the next page (after a quick fade to black), and on the notice it goes on to the title. Before, a key skipped everything. The satellite on the title is now placed by screen fraction, so it stays in view. |
| Dec 3, 2026 | A key on the notice now works: it fades to black and goes to the title, which comes up from black (no picture of the notice is kept in that case). The title shows only the title and the menu: the bottom key hint on the main menu and the debug windows (F9, F10) are hidden while the title is on. |
| Dec 3, 2026 | Fixed a one frame flash of the pilot box, timer and missiles when the title ends (their start values said fully shown, and the frame is drawn before the HUD forming starts). They now start hidden. |
| Dec 3, 2026 | The top-left pilot box (ImGui window) is removed. New left side readouts without windows: all the pictures are the real game meshes, drawn live: three small Alpha Wing ships at the very top for the lives (a lost life is a dark ship), the shard mesh (same as the shards in the level) next to the shard number, and the real satellite beacon (slowly turning, with its glow) next to the lost shard number, only while shards are lost. They grow out of the ship with the rest of the HUD. Gone from the screen with the box: score and high score, pilot name, the beacon text, the warp drive bar and the ESC hint. The top center timer, the top right debug window and the camera window stay. |
| Dec 11, 2026 | The look, part 1. The whole game picture now goes through the camera lens of the intro (IntroPost): bright things glow, light film grain, soft dark edges. New glowing particles (Particles.h): every kill explodes (flash, shock ring, fireball, embers, sized by the enemy), laser hits spark, the player hit sprays red sparks, shards twinkle when picked up, and the engine leaves a trail. Kills shake the screen a little and pause the world for a few hundredths of a second (longer for the boss). The HUD does not shake. F8 opens a look tuner with sliders for all of it. |
| Dec 11, 2026 | Engine: the fire trail and the heat haze were tried and removed (they looked wrong), the engine keeps its original flame. The shield has no outline or opening rings any more, only the bubble and the electricity. The HUD ring lines up with the shield again (the lens no longer zooms). Particles draw as small camera-facing squares (points drew nothing in the game's OpenGL mode). |
| Dec 11, 2026 | New shield look (shader, emissive 3): a clear blue metal shell with an energy field in it. A faint hexagon grid with waves of light running through its lines and single cells flashing,. (Crawling electric arcs on the shell were tried and removed.) The lightning bolts around the edge stay. |
| Dec 11, 2026 | Laser feel, step 1: the laser shots are small blue crescent bolts like the original Alpha Wing (LaserBolts.h): a thin crescent with a bright front edge and three short cyan streaks behind it, turned to the flight direction. The shape changes while it flies: at the gun a long flat arrowhead with a long trail, then over a third of a second it settles into a crescent that stays a little stretched, with a shorter trail that shimmers. Laser effects stay cold (blue, white) and explosions warm (orange, red), so they never look alike. If the bolt shader fails, the old sphere is drawn. |
| Dec 11, 2026 | Missiles look heavy now. A small flash and a vapor puff at launch, a bright white-orange engine glow with a short flame, and a smooth gray-blue vapor trail that follows the homing curve and fades after about a second. Every missile hit adds a fast white shock ring and heavy hot debris on top of the explosion, with a stronger shake and a slightly longer pause. Laser = cold and quick, missile = heavy and warm. |
| Dec 11, 2026 | Laser feel, step 2: a laser hit that does not kill shows a sharp cold blue-white spark at the exact hit point (gone in about a tenth of a second), on all enemies and the boss. Bot02 had no hit spark before. A killing shot shows only the explosion, so the two never stack. |
| Dec 11, 2026 | Laser feel, step 3: every laser shot makes a quick small blue-white muzzle flash at the nose with a few tiny sparks thrown forward (gone in about 0.05 s). |
| Dec 11, 2026 | Laser shots now leave from the tip of the ship, not its middle, so they are seen leaving the gun. A new shot's trail is never longer than the way it has flown (no trail over the ship). The muzzle flash is bigger and lasts 0.09 s. |
| Dec 11, 2026 | Asteroids reworked. New rock meshes made in Blender (3 shapes: Temp_Asteroid.obj is A, Asteroid_B.obj, Asteroid_C.obj; low-poly broken faces, craters on the side the camera sees, shading painted into vertex colors; the old mesh is kept as Temp_Asteroid_OLD.obj). Each asteroid gets a random shape. They no longer shrink when hit, and the shot hitboxes now match the rock (they were about 3 times wider than the rock). Every hit knocks off small tumbling rock chips; the last hit breaks the rock into its 5 real pieces (closed solids cut from that rock, darker fresh rock inside), which start exactly where they were and fly apart tumbling. Missing mesh files fall back to rock A instead of crashing. |
| Dec 11, 2026 | Burning rock pieces. When an asteroid (large or small) breaks, its 5 pieces catch fire: they heat from rock color to glowing hot with flames rising off them, then each cracks into small burning chips that burn white-hot to red, spit sparks and go out. Built as a small finite state machine per piece (FLYING, BURNING, CRACKED) driven by a table of 4 burn styles: Crumble, Slow burn, Flash pop, Smolder. Every broken rock picks a style at random and every piece varies a little (heat speed, crack time, chip count), so no two breaks look the same. Small asteroids burn smaller. Visual only: no collisions. |
| Dec 11, 2026 | The burning pieces fall: gravity pulls the pieces and chips down while they burn (with air drag they settle at about 3.7 units a second), so they arc out of the break and fall like burning meteors with their flames trailing up. The pieces also shrink to 55 percent right after the break (covered by the flash). |
| Dec 11, 2026 | The laser gun port moved under the nose, behind the red magnet tip (0.42 in front of the ship's middle, a little below it: SceneGame::kGunX, kGunY). The muzzle flash is about half its old size. |
| Dec 11, 2026 | Pixel art look, step 1: the game world is drawn at a third of the screen size and blown up with sharp square pixels (IntroPost pixel mode), with 8 shades per color and a fixed checker dither so faint light like the glass shield stays visible. The HUD and text stay sharp. P toggles it, the F8 Look tuner has Pixel size, Color shades and Dither. |
| Dec 11, 2026 | ASCII art look: a third look on the P key (smooth, pixel, ASCII). The world picture is cut into 6 x 12 pixel boxes and every box becomes a letter in its own color: brightness picks the letter ( . : - = + * % # @ ) and boxes on the edge of a shape get a line letter that follows the edge ( | / _ \ ), so the ship keeps its outline. The letters never stand still: soft waves and flickers run through them and specks of space dust blow past. The 14 letters are drawn by hand in code (IntroPost::MakeGlyphs), no font file. A badge at the top shows which look is on for 2 seconds after P. F8 has Letter size, Letter outlines and Letter wind. |
| Dec 11, 2026 | ASCII letter size now goes from 1 to 4 (6 x 12 up to 24 x 48 screen pixels per letter), in whole steps so the letters never get distorted. |
| Dec 11, 2026 | The shield hexagons show in pixel art mode: there the grid is 2 times bigger with hard lines about one pixel thick and a little brighter (new shader uniform pixelArt, set by Player::SetPixelArt from the scene). Smooth and ASCII keep the normal fine grid. |
| Dec 11, 2026 | The text follows the look: Exo 2 in Smooth, the FSEX302 pixel font (Fixedsys Excelsior, already in the fonts folder) in Pixel and ASCII. Fonts.h keeps two sets of the five sizes and Fonts::Use(pixel) switches the pointers; pixel sizes are 16, 24, 32, 48 and 64 so the letters stay sharp. |
| Dec 11, 2026 | ASCII look, part 1 of the text: big titles become ASCII art in ASCII mode (AsciiBanner.h: a hand made 5 x 7 letter grid, every filled square drawn as '#' with a dim ':' shadow, a bright band sweeping across and a few squares flickering). Used for ALPHA WING EX on the title, PAUSED and GAME OVER. Fonts::SetLook / Fonts::IsAscii tell the UI which look is on. Smooth and Pixel are unchanged. |
| Dec 11, 2026 | ASCII look, part 2, the ship computer (only in ASCII mode, TermUi.h): menus become a terminal (square corners, dark screen, cyan border, buttons as "[ RESUME ]" and "> [ RESUME ] _" with a blinking cursor under the mouse, the title list the same); banners and the boss warning show their title as ASCII art and type the line under it letter by letter; attack warnings type themselves out on one line; the boss bar becomes "SPIDER BOSS [####::..] PHASE 2" (only while the boss is on screen, as before); the health and shield bars around the ship become one thin row of letters along the same curves, '#' at the back, '=' in the middle, '-' at the tip, dim dots for the used part, with HP and SH labels (ShieldBars::DrawAscii). The life ships, shard count, lost shards, heat trace and docked missiles stay as they are. |
| Dec 11, 2026 | Pixel look, amber screen (to try the feel): in Pixel mode the whole world is shown in only 4 shades of amber, like an old amber monitor or handheld. Only how bright a pixel is counts; the checker dither goes between the shades. IntroPost amber uniform, F8 "Amber screen (pixel)" checkbox, on by default. |
| Dec 11, 2026 | Four looks, each with its own theme (Theme.h). P cycles Smooth, Pixel (full color), Amber (pixel art in 4 shades of amber, strong red/pink/purple things such as the enemies stay red so danger stands out) and ASCII. Every menu is drawn by the look that is on: Smooth = clean flight display (dark see-through box, thin border with bright corner marks, spaced Exo 2, the picked item a white bar); Pixel = bright arcade (purple box, pink and cyan pixel border, yellow title with pink shadow, the picked item a cyan bar with a pixel arrow); Amber = old amber screen (amber title band, the picked item an amber bar with >); ASCII = ship computer (+ - | border, ASCII art title, > [ ITEM ] _). No rounded corners, menu text at 32 pixels, and every menu works with W/S or the arrows and Enter as well as the mouse. Used by the pause menu, game over, the title list, all title pages and the look badge. The F8 amber checkbox is gone (Amber is its own look now). |
| Dec 11, 2026 | The space journey (SpaceJourney.h + shaders/spaceJourneyFrag.glsl): the background of the whole level, made only from math. A swirling nebula whose colors change now and then, two star layers, dust streaks, and random bodies drifting past from the right after random gaps: lava worlds with pulsing cracks, gas giants with a turning storm and two orbiting moons, ice worlds with an aurora, ringed planets with sparkling rings, and sometimes a black hole with a swirling disk that bends the space around it. Every planet rotates. Size, height, spin, ring tilt and colors are random, and the order is never the same (no kind twice in a row). Comets at random times. Big bodies bend the stars and dust (gravity), and a black hole pulls the player toward it (Gravity(), not during the boss). Hidden during the warp, fades in after. Replaces the old blue band and the 2D star dots during the game (the warp streaks stay). In Amber only bright strong colors count as danger now. |
| Dec 11, 2026 | Speed fix for Smooth and ASCII. The sky is drawn at half size and stretched (it is soft), noise has 4 layers instead of 5. ASCII is now two passes: a small cell pass works out each letter box once (letter and color, one texel per box), then every screen pixel only reads its box and the letter (2 reads instead of about 26), and the ASCII world is drawn at half size. The pixel looks draw the sky at their own small size. |
| Dec 11, 2026 | Speed fix 2 (Smooth was 45 FPS): the sky is two passes of the same shader. Pass 0 draws the slow part (nebula, planets, black hole, comet) at a third of the screen size, with alpha = where a planet covers the stars. Pass 1 stretches it over the screen and adds the stars and the dust at full size, so they stay sharp. Every look now pays about the same small cost for the sky. |
| Dec 11, 2026 | The look is always on screen: a LOOK box in the top right corner (from the title on), in the colors of the look that is on, with its name and [P]; clicking it changes the look. The title list has a LOOK row (before EXIT) and the pause menu a LOOK item; picking them switches to the next look. Menus ask through Theme::RequestNextLook, the game scene picks it up once a frame. |
| Dec 11, 2026 | Speed readout (GpuTimer.h): the F8 window shows the FPS and how many milliseconds the graphics card spends on each part of the frame (sky, 3D world, lens, HUD meshes), measured with GPU timestamp queries read 3 frames late so nothing waits. New "Render scale (Smooth)" slider: the Smooth picture can be drawn smaller and stretched (0.5 to 1). |
| Dec 12, 2026 | The P key: the top right LOOK box is replaced by a keyboard key in the bottom left corner with the look name beside it, drawn in the colors of the look that is on. Holding P (or the mouse on it) pushes the key down, letting go springs it back up with a small bounce, and the key flashes when the look changes. The F8 window is renamed "Look and speed (F8)" so it opens at its full size and shows the speed numbers. |
| Dec 12, 2026 | Smooth speed fix 3, from the F8 numbers (lens 7.8 ms, sky 4.3 ms, 47 FPS): the glow is worked out on a picture no bigger than a quarter of the screen (Smooth used half, 4 times the work); its first pass reads 2 rows so thin bright lines still glow. The final screen pass reads the picture once when the color fringe is off (it read it 3 times, plus the focus picture 3 more times even with no focus blur). |
| Dec 12, 2026 | Real textured planets: the sky uses the Solar System Scope 2K maps (textures/space, CC BY 4.0) instead of noise. Lava (Venus surface) and desert (Mars) worlds, gas giants (Jupiter) with two textured moons, ice giants (Neptune or Uranus), ringed planets (Saturn and its ring map, with the planet shadow on the back of the ring), and a textured, boiling sun. Soft day and night line, air glow on the rim, smooth edges, mipmaps picked from the size on screen. The planets moved to the full size pass (sharp, one texture read each); the small pass keeps the nebula, the sun glow and the ray traced black hole (its disk clumps now visibly travel around). The comet is now a dark, lumpy, tumbling asteroid. |
| Dec 12, 2026 | Stronger black hole pull: 1 / distance instead of 1 / distance squared, reaches 13 units (fades in over the last 3), up to 11 units/s2. Close to the hole the ship only just escapes at full power. |
| Dec 12, 2026 | Graphics settings (GraphicsSettings.h), in the title Settings page and the pause menu: Quality preset (Low, Medium, High, Ultra, Custom when changed by hand), Render scale (Smooth), Glow (Off, Soft, Full: 0, 2 or 4 blur passes), Sky detail (size of the small sky picture, Low 0.65x to Ultra 1.45x), Particles (Low keeps about a third of the small sparks, big flashes always stay), Show FPS (top right). Saved in settings.dat, applied live. Default High = the look before. |
| Dec 12, 2026 | Bigger menu text: every title menu page (settings, profiles, credits) and the pause settings use Theme::MenuTextSize() (about 32 px at 1080p, the pixel font kept at a multiple of 8) with bigger boxes (Theme::PushMenuSpacing). Pages are at least a third of the screen wide, centered up and down on the right, and the settings page is wider (40 percent). The main title menu items grew from 3.6 to 4.6 percent of the screen height. The GRAPHICS choice rows line up. |
| Dec 12, 2026 | One menu text size: Theme::MenuTextSize() (2.35 percent of the screen height: 24 px at 1080p, 32 at 1440p, pixel fonts at a multiple of 8) is used by the main title list, every button (Theme::DrawItem and Theme::Item no longer stop at 32 px) and the text inside the pages, so they all match. The main list rows are closer (row 1.9x the text, gap 12 percent). Pages start at 27 percent of the screen height (below the game title) and scroll past 60 percent. The LOOK row is removed from the title menu and the pause menu: the look has its own P key on screen. |
| Dec 12, 2026 | Load Game page rebuilt: always the same size as Settings, a list that always shows 5 big pilot rows (menu text size, 1.9x tall) with a square X to delete, scrolling inside its own area for more pilots, the picked row stays in view with W/S, a "1-5 of 8" line, Delete key asks like the X, the high scores list removed. Theme::LastItemHot() tells if the last item is the picked one. Title list rows 2.4x the text with a 22 percent gap. |
| Dec 12, 2026 | Load Game like the approved mockup: PILOT and BEST SCORE column names, the best score on each row (in the row text color), a red outlined square X to delete (the mouse fills it a little). Menu pages have more room inside the border on the left and right (window padding 1.9x the menu text size). Pilot names keep their capital letters as typed; two names that only differ in capitals are still not allowed (Windows sees them as the same file). |
| Dec 12, 2026 | Slow motion pause (like Cyberpunk): Escape no longer freezes the world. SceneGame::timeScale slides to 0.05 (exponential ease, rate 7) while paused and back to 1 (rate 4) after; Update works with deltaTime = frameDt * timeScale for the whole world (health regen too). Behind the menu the ship does not steer (Player::SetInputEnabled), and Space, Q, mouse clicks and the ship keys do nothing. The music event gets a "paused" parameter every frame (FMOD_AudioManager::setBGMParameter, warns once if the event has none) for the beat loop, set up in FMOD Studio (docs/FMOD_PAUSE_LOOP.md). |
| Dec 12, 2026 | Sky director (SpaceJourney::Direct): the sky plays beats. FEATURE: one big body crosses the screen in 25 to 35 s, half the time with a small companion on the other side. CLUSTER: 2 or 3 small planets, 3 to 6 s apart, alternating sides, each crossing in 16 to 24 s. CALM: 7 to 13 s with nothing new. A calm after every show, the next show starts when the last big one is about half way across, mostly alternating FEATURE and CLUSTER. Drift speed is worked out from the crossing time. Black hole = 16 percent of features. SetQuiet (boss on): no new bodies. CurrentBeat() for the level director later. |
| Dec 12, 2026 | Menu pages size to their content: widths follow the menu text size (New Game 17x, Load 19x, Credits 20x, Settings 26x the text size, at most half the screen), the Load list is only as tall as the pilots it has (up to 5 rows, then it scrolls), the sky director gives a big planet first and mostly big planets (about 7 before the boss). |
| Dec 12, 2026 | Planet decks (SpaceJourney::DrawBig, DrawSmall): every kind is shown before any repeats, shuffled each run. Big deck: gas giant, ringed, Neptune, Uranus, lava, desert, black hole (the first black hole is the 2nd or 3rd big planet). Small deck: lava, desert, cratered (new Mercury look), Neptune, Uranus. The look is picked through the seed (VariantSeed). Small planets get random heights (never the same height as the last one) and sizes 0.6 to 1.5. Every planet spins at 0.14 to 0.34 rad/s. Saturn ring clumps travel around (inner part faster). Boss moved from 170 s to 210 s in Level01Script (170 to 210 free for enemies). |
| Dec 12, 2026 | One space for the whole game: SpaceJourney::Shared() is made once (Ensure) and drawn by the intro (instead of its own sky), the logos (dimmed to 35 percent), the title (TitleShot::SetExternalSky: its own nebula, light and streaks are off) and the level, so the sky never restarts. The jump is inside this sky: SpaceJourney::SetWarp (0..1) stretches the stars into long blue-white streaks (more of them), lengthens the dust lines, smears the nebula and fades the planets out; no new planets during a jump. Title: the jump builds up while the title flies into the game (TitleShot::JumpAmount), then follows the level jump speed (Environment::WarpAmount). The level exit jump works the same. The Q warp (Jacky shop, later) is untouched: it keeps the old 2D streaks (SceneGame::shopWarp). |
| Dec 12, 2026 | Intro to title, smooth: the intro and the logos show only the stars and the nebula of the shared space (SpaceJourney::SetBodiesVisible(false): no sun, no planets, the satellite and the logos are the show; the planets wait and fade in with the title). The logos sky comes up from black after the intro (SetFadeNow) and dim (35 percent). The notice now fades out like the other pages and the sky fades to black with it (SetFadeRate 4), then the title loads on a black screen (noHandoff), so the loading pause is invisible and the title comes up from black. A ring on the right of the notice fills up while it is on, with the seconds left. Logo cards have square corners. |
| Dec 12, 2026 | Notice page: the shared sky fades to black when the notice comes in (a calm reading page); the title loads on black so its loading pause cannot be seen. A square in the bottom right fills clockwise during the notice. Holding any key or a mouse button speeds the notice up, slowly then faster (up to 9x), and the square shows it: it lights up, its line gets thicker and its inside glows. Tapping no longer skips the notice. "HOLD ANY KEY / TO CONTINUE" under the square, no numbers. |
| Dec 12, 2026 | Title scene in the space journey (SpaceJourney::StageTitle): no sun; a black hole (Gargantua) top middle and a gas giant with its moons bottom left, held in place while the menu is up (only turning, swirling, moons going round), so the title can sit for hours with no cut. When the pilot starts, ReleaseTitle sends them off the left in about 3.5 s, the jump fades them, and they are removed at full jump (no pull in the level). The notice reads for 30 s (slow readers), holding a key gets through it in about 2 s (kMaxHoldBoost 16, ramp 10). |
| Dec 12, 2026 | Calmer title sky: only a corner (about a quarter) of the gas giant shows, bottom left; the black hole crosses the screen very slowly, once every 15 minutes (kTitleHoleCycle), and comes back from the right while off screen. |
| Dec 12, 2026 | Sharp black hole: with Sky High or Ultra it is ray traced at full screen size in pass 1, only for the pixels around it (SpaceJourney::SetSharpHole); Low and Medium keep the cheap small picture. The disk pattern is long smooth bands (less grain). The title black hole is 25 percent smaller. Title layout (Theme::TitleLayout): the game name (5 percent of the screen height, pixel looks at a multiple of 16), REMAKE, the line and the menu box are one group centered up and down on the right; the box is about as wide as the name, rows 2.1x the menu text, 10 percent gap. Measured from the screen height, so 1080p, 1440p and 4K look the same. Theme::Header takes a size. |
| Dec 12, 2026 | Title layout fixed in every look: the name is MEASURED as it is really drawn in the look that is on (Theme::Header with no draw list: Smooth letters, pixel letters with their shadow, or the taller ASCII banner), so REMAKE, the line and the menu box always sit under it with the same gap, and the box is as wide as the name. Pixel looks: REMAKE at a multiple of 8, the pink shadow offset grows with the letters. The notice reads for 17 s (was 30). |
| Dec 12, 2026 | Title menu pages fixed in all four looks, checked with a test program that draws the real menu code (1080p and 4K): the game name never moves, every page opens where the main menu box starts; New Game and Load are the same width (START MISSION no longer cut), Credits is wide enough for its longest line, Settings has three tabs (AUDIO, VIDEO, GRAPHICS; A/D or the arrows switch them) so it never runs off the screen, Video labels in a column (no overlap), page titles and credits text grow with the screen, the pixel shadow stays tight at 4K, the Quality box ends at the right edge. The notice reads for 8 s. |
| Dec 12, 2026 | Menu pages can no longer hide their title: the page title is outside a body area (an auto-height child) that is limited to the room left on the screen; only the body scrolls, with a scroll bar, on very small screens. Graphics settings are one row each with one label column (Quality, Scale, Glow, Sky, Particles), the hint line moved to 95.5 percent of the height and pages may reach 93 percent. A row with no height no longer draws text at size 0 (that stopped ImGui with an assert on the Load page). Menu text can go down to 16 px on small screens. Checked with the test program at 720p, 900p, 1080p, 1440p and 4K in all four looks, full pages. |
| Dec 12, 2026 | Hangar strip on the title: its own see-through box at the bottom (the menu and its layout are untouched), three ship cards in every look. Alpha Wing EX is yours; two new ships made in Blender (EX-F Fighter, EX-S Star, meshes/AlphaWingEX/Options) are OUT OF STOCK: players see them, not fly them. Click a card and the title ship turns into it. Debug builds can TEST FLY them (click the picked card again), Release builds always fly Alpha Wing EX (ShipCatalog.h). The new ships keep their colors in the mesh and have glowing parts (engine cores, energy lines) drawn on top. |
| Dec 12, 2026 | Pause menu fits every look and resolution: its width follows the menu text (it was a fixed 540, so ASCII cut "1920 x 1080", "VSync", "Medium"), never narrower than the PAUSED title, the hint line or the Graphics Sky row; with Settings open, only the settings part scrolls, so BACK TO TITLE and QUIT GAME always stay on screen (HUDRenderer.cpp, Jacky file, marked). |
| Dec 12, 2026 | Title group on the right: the name and the menu box keep the same small distance (3 percent of the width) from the right edge in every look, so Smooth, Pixel, Amber and ASCII line up; the name keeps its size. The title Settings page is wide enough for the Graphics Sky row in the pixel fonts. |
| Dec 12, 2026 | Hangar strip: smaller, at the bottom middle, and each card shows its ship as a Tron wireframe on a faint grid (ShipIcons.h, made from the real Blender meshes: every hard edge, near lines bright, far lines dim). |
| Dec 12, 2026 | Shield slow motion: the longer the shield is held, the slower the world gets (nothing until a third of the shield is used, then down to 40 percent speed at the very end); letting go brings it back in about 1.5 s while the shield recharges. Only the world slows (enemies, enemy bullets, asteroids, sky, level timer); the ship, its shield, heat, lasers, missiles and lock-on keep the normal time, so the shield never lasts longer. |
| Dec 12, 2026 | Power cells replace the shards you collect (the save file still says shards): cyan hex chips with a glowing middle that burst out of a kill and turn like coins. Each cell has its own magnetic field: fly into it and an electric arc locks the cell to the ship and reels it in; pull away too hard and the arc snaps and the cell stays behind. Kills worth 5 or more drop big cells worth 5. A collected cell flies to the counter (a cyan hex under the lives), which pops and rolls the number up. PowerCells.h, meshes/PowerCell. |
| Dec 12, 2026 | Title to game is one shot with no cut (Slipstream, TitleJump.h): the camera swings round behind the ship (third person, low, from an angle), a thin line of light opens into a gate ahead, the ship flies through a tunnel of thin white light threads (the view opens up with the speed), then the threads become stars and the camera swings round to the side and lands exactly on the game camera. The ship never shakes, it floats with its own sway and roll. This flight is the level's jump (no second jump after it). |
| Dec 12, 2026 | The black hole is now a huge swirl of fog and light (made only from noise in the sky shader, no image): a wide disk seen almost from the side, hot orange and white on the left, cold blue and violet on the right, layered bands and thin fibers, the inside turns faster; the far half of the disk bends over the top and under the bottom of the hole, the near half crosses in front. In the level it is big (the hole alone is about 3 ship lengths across, the swirl fills the screen) and the stars and nebula bend around it. Same look on the title. |
| Dec 12, 2026 | The lost-cell beacon (the satellite you drop when you die) is twice as big in the game and glows cyan like the power cells it holds. It has a magnetic field: fly within about 3 units and an electric arc locks it to the ship and reels it in (heavy at first, then it comes); pull away too hard and the arc snaps and it drifts back to where it was dropped. When it reaches the ship it opens with a ring of light and its cells stream one by one into the counter, which rolls up. |
| Dec 12, 2026 | Death rewind for the EX-S Star (RewindTape.h, ShipShatter.h, DeathRewind.h, TitleShot rewind mode). The last life lost: slow motion, the ship breaks into 14 pieces, the last 2.8 seconds play backwards while the ship rebuilds, the slipstream plays backwards and stops before the jump, then RETRY or EXIT. The other ships keep GAME OVER for now. |
| Dec 2026 | On-screen controls (KeysWidget.h): WASD as one block with the arrows, Q and E on top, Tab, Space and Shift, plus a small square mouse with LASER and MISSILE on its buttons. They light up and spring when pressed. |
| Dec 2026 | Title: "A MUNTASIR KHAN GAME" over the name, the same size in the credits opening card. |
| Dec 2026 | End credits (CreditsRoll.h): the full team, playtesters, instructor in their own section, music, sounds, textures, fonts, technology, the development assistant credit and the Humber Polytechnic logo at the end. No blackout at the end: the title fades back in. Esc skips. |
| Dec 2026 | Three QR codes (QrCodes.h) under the title menu, main page only: GITHUB (the game's repo), PORTFOLIO, LINKEDIN. |
| Dec 2026 | Volume: music and sound effects start at 0.45 and never load quieter than that. Pilot files no longer carry the volume. |
| Dec 2026 | Logos: the notice square shows the name of the key that is held. |
| Dec 2026 | Bot03 (Jacky's red bot) added to the game: dash, shielded, pincer and standard kinds, new events SPAWN_BOT01_PINCER and SPAWN_BOT03. Bots hover about 5 units in front of the player, keep their distance from each other, and leave after 10 s (12 s with a shield). New level timeline, about 2:10 to the boss, with 15 seconds of only asteroids at the start. |
| Dec 2026 | The dasher comes back from the right until killed. Only one Bot03 on screen at a time (the rest wait in a queue). Bots spawn at spread heights. |
| Dec 2026 | High score is saved on a win too. MusicCarry: the title theme lives above the scenes, so the music no longer stops after the credits. |
| Dec 2026 | Music timeline: new MUSIC_PHASE event, the level drives the build and the beat. The boss keeps its health rule (beat at 50 percent, back above 65, 8 s hold). |
| Dec 2026 | Hit sounds fixed: laser on Bot02, Bot02 kill, reflected bullets, missiles blocked by a shield. |
| Dec 2026 | The spider boss body is solid: touching it shocks the ship (15 damage every 0.6 s) and pushes it out. After the credits a THE END card, then back to the title. |
| Dec 16, 2026 | Merge with main: Oliver's UpgradeTree and Jacky's upgrade shop (hold Q, the shop opens at full warp) are in the game. |
| Dec 16, 2026 | Caps Lock shows or hides the on-screen controls (also in the graphics settings, saved in settings.dat). The CAPS key sits above P. The controls hide while the game is paused, so they never sit under the pause menu. |
| Dec 16, 2026 | README with screenshots and every system, and all docs brought up to date with the code. |
