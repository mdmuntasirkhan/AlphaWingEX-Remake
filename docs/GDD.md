# Alpha Wing EX Remake: Game Design Document

Living document. We update it every time something in the game changes.
Last updated: Dec 3, 2026 (from the code on branch Muntasir, commit 3f0d67f, plus the changes in the change log)

Anything marked TO DECIDE is something Muntasir has not answered yet. Nothing here is a promise until it is crossed off.

---

## 1. What this game is

Alpha Wing EX Remake is a 2.5D side scrolling space shooter. It is a remake of Alpha Wing EX by Microspace, a J2ME phone game I played as a kid. The game world is flat (the ship and enemies live on one plane), but everything is real 3D models seen through a perspective camera, so it has depth and lighting.

It is built from scratch in C++ with SDL3, OpenGL, ImGui for the menus and FMOD for the music. It runs on Windows, built with Visual Studio.

It is my midstone project at Humber College and it will be shown in class in the middle of December 2026.

Where I want it to go after school: a space shooter that slowly turns into a first person ship management game at the end. That is the dream. The class version is the shooter part only.

## 2. The player's fantasy

You are the pilot of the Alpha Wing, a small fast ship, going through a hostile field of asteroids, bots and a boss. You shoot, you dodge, you manage your heat and your shield, and you spend the shards you collect to make the ship better.

The feeling I want: fast, a bit risky, and always one more thing to manage (heat, shield, missiles). Not a bullet hell where you only dodge. You have tools and you have to use them at the right time.

## 3. How the game flows

1. Logos scene (FMOD logo, software logos, notice).
2. Intro scene.
3. Title. There is one title only. The notice fades into it (the last logo page stays on screen while the game loads, then fades out over the title). The ship flies in from the far back. When a pilot is ready, the title flies into the game and starts ONE long hyper jump (about 14 seconds in all) that goes on into the level without a pause: the 2D stars take over at full jump speed and slow down to normal while the HUD forms around the ship. It is one continuous camera shot inside the game scene, with the menu on the right: NEW GAME, LOAD GAME, SETTINGS, CREDITS, EXIT. NEW GAME asks for a pilot name, LOAD GAME lists the saved pilots (and the high scores), SETTINGS has sound and video, CREDITS shows who made the game. When a pilot is ready the camera flows into gameplay, no scene cut. The old title scene was removed.
4. Level 1, then Level 2 (starts at 180 seconds on the level timeline).
5. Boss section: warning, gate, spider boss fight, ending.
6. Game over screen: TRY AGAIN (rewinds the level), TITLE, EXIT.

## 4. Controls

| Input | What it does |
|---|---|
| W A S D | Move the ship |
| Space or left click | Fire laser |
| Right click | Fire homing missile (limited, reloads on its own) |
| E | Turn the shield on or off |
| Q (hold 3 seconds) | Hyperspace warp |
| Tab (Shift+Tab) | Switch the lock to the next (previous) enemy |
| 1 / 2 / 3 | Buy upgrades: thrust, max health, health regen |
| Esc | Pause menu |
| P | Change the look: smooth, pixel art, amber screen, ASCII art |

Dev keys (not for the final demo): F3 jump to game, F5 boss test, F6 start boss section, F7 kill boss, I gives 9999 shards, F9 debug overlay, F10 camera window, F12 wireframe.

## 5. Core systems

### Ship and movement
The ship has thrust and friction, not instant movement. It has a speed cap and it stops at the edge of the screen. It rolls a little when you go up or down. The screen edge is worked out from the window aspect ratio so it works on wide and normal screens.

### Health and lives
100 health to start, 3 lives. When health hits zero you lose a life and health refills. When lives hit zero it is game over. Health can regen slowly after you buy the regen upgrade.

### Weapons
- Laser: fires fast, small random spread. If you fire while locked on an enemy, the laser curves toward it a little.
- Missiles: 3 in the dock, one comes back every 3 seconds. They launch straight, slow down and then steer to the target, and speed up for the hit. Right click fires one.
- Lock on (targeting system): Tab picks a target. Priority for auto picks is Bot02, then Bot01, then asteroids.

### Heat
Every shot adds heat. Laser with Space is 4.5, click is 3.5, missile is 15. The shield adds heat too (18 per second while it is on). Heat cools by 12 per second. If heat reaches 100 the ship overheats and locks down: no shield, no weapons, the ship flashes red until it cools to zero. This is the main thing that stops you from just holding fire.

### Shield
10 seconds of shield from a full charge. How fast it recharges depends on how much you used: under 80 percent used is fast, 80 percent and up is slower, 90 percent or running dry is the slowest. Sounds play at the warning points. While the shield is on you take no damage and it can reflect bullets.

### Shards (currency) and upgrades
Enemies drop shards. Upgrades cost 5 times how many you already bought of that upgrade. Thrust gives 5 percent more power, health gives 50 more max health, regen adds a little more per second.

### Warp
Hold Q for 3 seconds to trigger a hyperspace warp. It runs for 10 seconds. The level timeline can also trigger warp by itself with events.

## 6. Enemies

- Asteroids: big and small, they spin, break and get knocked back. Spawn rate is set by the level script.
- Bot01: chases the player with a spring style steer. Comes in waves: standard (one at a time), pincer (top and bottom at once), shielded (hovers at distance, shield goes on and off).
- Bot02: the mini boss. Shoots gold orbs at you.
- Spider boss (BossSpider): animated mesh (creep, walk, skitter), has its own arena, bullets and guided missiles, and a second phase under half health.

## 7. Levels and the level director

A level is a list of timed events (a script). The LevelDirector walks that list while the level time runs. Events spawn environment chunks, change phase, spawn bot groups, set the asteroid rate, start warp, or start the boss encounter. When the boss encounter starts the timeline waits (holds) until the boss is done.

Level 1 and Level 2 each have their own script file. Adding a new level means adding a new script and registering it in the game scene.

## 8. Audio

FMOD runs the dynamic music (BGM-Dynamic). The pitch drops when the player gets hit, and it changes for phase 2 of the boss. Sound effects (laser, explosions, missile hits, shield) are played through SDL audio pipes. Jackie owns the audio side.

I am also making my own remixes of the original chords in Ableton. The deadmau5 track that is in the repo is an experiment and has to go before any public release.

## 9. Save system

Profiles are saved as profile_<name>.dat, machine settings (video, volume) are in settings.dat. The game autosaves every 10 seconds and when you lose a life, quit, or go back to the title. Default profile name is "Player".

## 10. Look and feel

- World plane at z = -10, camera at z = 5.7, field of view 48 degrees.
- Phong lit models, with additive glow for thrust and shield.
- Red flash on hit, ship flashes red when overheated.
- HUD in ImGui: health, lives, heat gauge, shield, missile dock, targeting, shard count.
- The HUD forms around the ship. At the start of a level nothing of the HUD is on screen. During the opening hyper jump every piece starts hidden inside the ship and grows outward from it into its own place, one after the other, with no spinning: the health bar, the shield bar, the heat trace, the three missiles, the four brackets of the autofocus, and last the shard numbers with the three life ships, and the timer. They are all in place before the jump ends. After the cinematic warp (hold Q) the same forming plays again, faster.
- One cursor. The autofocus reticle is the only cursor while flying. The Windows arrow is hidden in the game and only shows where there is a menu (title, pause, game over). The reticle draws nothing until it has a place in front of the ship, so no stray crosshair shows at the start.
- Lock on starts when the jump ends. During the jump the reticle floats in front of the ship but cannot lock.
- Title shot: 3D star streaks, camera flows into the game view, ship eases to the left side of the screen.

## 10b. Credits and who did what

- Muntasir: core game scene, player, heat, shield, targeting, title shot, level system, refactor.
- Jackie: audio (FMOD) and HUD/UI, door and laser boss.
- Oliver: gameplay feel, the spider boss and Level 2.

## 11. What is done and what is not

Done and running: ship, laser, missiles, lock on, heat, shield, shards and upgrades, asteroids, Bot01, Bot02, level director with two levels, spider boss, pause menu, settings, save and load, title shot.

Still to do before the class demo: see claude/AUDIT_AND_REFACTOR_PLAN.md and the review notes. The big ones are cleaning the old scenes out, removing cheat and dev keys from the demo build, and deciding where NEW GAME goes.

Later (after class): glow and lens look on the title, shard bag and death with the Echo (lost shard beacon) and rewind, autofocus hints, on-screen key hints (a keyboard layout that appears in the HUD style, with W A S D, the shoot key, the shield key and so on lit up live while the player presses them, used to teach the controls), credits scene, music remixes, logo cleanup, and the first person ship management part.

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
