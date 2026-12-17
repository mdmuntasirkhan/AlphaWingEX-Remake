# CONTROLS.md, Key Bindings

> Every key in the game: flying, menus and the developer keys.
> Update this file whenever a key is added or changed.
> Last checked against the code: Dec 16, 2026 (branch Muntasir, commit 83dd6d1).

---

## Flying

| Key / Input | What it does |
|---|---|
| `W` `A` `S` `D` | Move the ship (thrust and friction, not instant) |
| `Space` | Fire the laser (adds 4.5 heat) |
| `Left Click` | Fire the laser (adds 3.5 heat) |
| `Right Click` or `Shift` (left or right) | Fire a homing missile (3 in the dock, one comes back every 3 s, adds 15 heat). Holding Shift does not repeat |
| `E` | Shield on or off (up to 10 s from a full charge, adds 18 heat per second) |
| `Tab` | Switch the lock to the next enemy |
| `Shift` + `Tab` | Switch the lock to the previous enemy |
| `Q` (hold 3 s) | Hyperspace warp. At full warp speed the UPGRADES shop opens (Jacky). Let go before 3 s to cancel |
| `1` `2` `3` | Old quick upgrades: thrust, max health, health regen (see the note at the bottom) |
| `P` | Change the look: Smooth, Pixel, Amber, ASCII |
| `Caps Lock` | Show or hide the on-screen controls (the keys and the mouse in the bottom left). Saved in settings.dat |
| `Esc` | Pause menu (slow motion, the world keeps moving very slowly behind the menu) |

The on-screen controls hide by themselves while the game is paused. The `CAPS` and `P` keys stay on screen.

---

## Upgrade shop (inside the Q warp)

| Key / Input | What it does |
|---|---|
| Mouse | Click an upgrade to buy it with power cells |
| `Esc` or the X in the corner | Close the shop, the warp carries on and ends |

---

## Title and menus

| Key / Input | What it does |
|---|---|
| `W` `S` or the arrow keys | Move the highlight |
| `Enter` or `Space` | Choose |
| `Esc` (inside a page) | Back to the main list |
| `A` `D` or the left and right arrows | Switch the Settings tabs (AUDIO, VIDEO, GRAPHICS) |
| `Delete` (Load Game) | Delete the picked pilot (it asks first, like the X button) |
| `Esc` (during the credits) | Skip the credits |
| Mouse | Everything above also works with the mouse |

### Logo pages and the notice

| Key / Input | What it does |
|---|---|
| Any key or mouse button (logo pages) | Go to the next page |
| Hold any key or mouse button (notice) | Speed the notice up (slowly, then up to about 16 times). The square on the right shows it, with the name of the key you hold |

---

## Pause menu

| Item | What it does |
|---|---|
| RESUME | Back to the game |
| SETTINGS + / - | Opens or closes the settings inside the pause menu: music and SFX volume, video (resolution, fullscreen, sync, frame cap, APPLY VIDEO), graphics (quality, scale, glow, sky, particles, Show FPS, Show controls) |
| BACK TO TITLE | Save and go back to the title |
| QUIT GAME | Save and close the game |

Video changes only happen when you press APPLY VIDEO.

## Game over

| Item | What it does |
|---|---|
| TRY AGAIN | Start the level again from the beginning |
| BACK TO TITLE | Back to the title |
| EXIT | Close the game |

With the EX-S Star ship the last death is a rewind instead (RETRY or EXIT).

---

## Developer keys (remove or lock before the public release)

| Key | Where | What it does |
|---|---|---|
| `F1` | SceneManager | Asks for SceneSTG, which no longer exists. The scene is deleted and the game closes. **Do not press** |
| `F2` | SceneManager | Jacky's test scene (SceneJA) |
| `F3` | SceneManager | Restart SceneGame (starts on the title) |
| `F4` | SceneManager | Oliver's test scene (SceneTestOliver) |
| `F5` | SceneManager | SceneGame in boss test mode |
| `F6` | SceneManager | The old SceneMain. Note: SceneGame also has an F6 (start the boss section), but SceneManager switches scenes first, so SceneGame never gets it |
| `F7` | SceneGame | Kill the spider boss (to test the ending) |
| `F8` | SceneGame | Look and speed window (look sliders and GPU timings) |
| `F9` | SceneGame | Debug overlay: hidden, minimal, detailed |
| `F10` | SceneGame | Camera FOV window |
| `F12` | SceneGame | Wireframe |
| `I` | SceneGame | 9999 power cells (cheat) |

---

## Note on the upgrade keys

There are two ways to upgrade right now:

1. **The shop** (hold Q). It uses Oliver's UpgradeTree: 7 upgrades, each starts at 5 cells and costs 1.2 times more per level, up to level 10.
2. **The old 1, 2, 3 keys.** They have their own prices (5 times how many you bought) and do not count as shop levels.

Both work and they stack. Levels bought in the shop are not saved yet.
