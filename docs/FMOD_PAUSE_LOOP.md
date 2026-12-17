# The pause beat loop (FMOD Studio setup)

> Status, Dec 16, 2026: **not built in FMOD Studio yet.** The game code is done and sends the parameter,
> but the bank (AlphaWingEX.bank) has no `paused` parameter, so right now the music just keeps playing
> while paused. This is Jacky's part (the FMOD project). Nothing breaks without it.

When the game is paused, the music falls into a loop of the bars that are playing (like a DJ loop roll),
and when the game unpauses it carries on from the end of that loop, on the beat. No cut notes.

The game code is already done: every frame it sets the music event's parameter `paused`
(0 = playing, 1 = fully paused; it slides between them with the slow motion). If the event does not
have the parameter yet, the game says so once in the console and keeps going.

Everything below is done in FMOD Studio, on the music event the game plays as its main theme:
`event:/BGM/BGM-Dynamic` (called `FxMainTheme` in SceneGameShared.h). The code is in SceneGame_Update.cpp:

```cpp
FMOD_manager->setBGMParameter("paused", (1.0f - timeScale) / (1.0f - kPauseTimeScale));
```

## 1. Tell FMOD the tempo
1. Open the music event.
2. Right-click the timeline ruler at the very start and choose **Add Tempo Marker**.
3. Set the song's **BPM** and **4/4**. Now the ruler shows bars and beats, and regions snap to them.

## 2. Add the `paused` parameter
1. In the event, add a new parameter: **Continuous**, **Local**, named exactly `paused`.
2. Range **0 to 1**, initial value **0**.
(The game already sets `intensive` on the same event, 0 = the build and 3 = the beat, so it works like that one.
The loop regions must not break the build and beat sections that `intensive` switches between.)

## 3. Lay loop regions over the whole song
1. Right-click the logic track and choose **Add Loop Region**.
2. Make it exactly **2 bars** long (or 1 bar for a tighter loop), starting on a bar line.
3. Select it and, in its properties, add a **Condition**: parameter `paused`, from **0.5** to **1**.
4. Copy it and paste it end to end across the whole song, so every 2 bars have one.

How it behaves: while playing, `paused` is 0, the condition is false, and the song plays straight
through. When you pause, `paused` passes 0.5 and the region the playhead is in starts looping:
those 2 bars repeat. When you unpause, the condition turns false, and the playhead simply runs out
of the end of the region onto the next bar line. That is the on-the-beat exit.

## 4. (Optional) the muffled pause sound
1. On the event's master track, add a **Lowpass** (or Multiband EQ) effect.
2. Right-click its cutoff and **Add Automation**, then automate it on `paused`:
   0 = fully open (22 kHz), 1 = closed (about 800 Hz).
3. You can also automate the volume a little lower at 1.

## 5. Build and copy
Build the banks (File, Build) and copy them into `audio/bank` as usual.

## Test
Pause during a strong part of the song: it should keep looping the same 2 bars, muffled.
Unpause: it should go on at the next bar line, no cut.
