#ifndef FONTS_H
#define FONTS_H

#include "imgui.h"

// Font Registry. Loaded once in SceneManager::Initialize().
// There are two sets of the same five fonts:
//   smooth set: fonts/Exo2-Regular.ttf  (the Smooth look)
//   pixel set:  fonts/FSEX302.ttf       (Fixedsys Excelsior, a pixel font, for the Pixel and ASCII looks)
// The five pointers below always point at the set that is in use, so the rest of the code just uses Fonts::body etc.
// Fonts::Use(true) switches everything to the pixel set, Fonts::Use(false) back to smooth.
// A pixel font is only sharp at multiples of its own size (16), so the pixel set uses 16, 24, 32, 48 and 64.

namespace Fonts {
    extern ImFont* body;    // smooth 14 / pixel 16: general text
    extern ImFont* medium;  // smooth 22 / pixel 24: leaderboard header, subtitle
    extern ImFont* large;   // smooth 32 / pixel 32: timer MM:SS digits
    extern ImFont* title;   // smooth 40 / pixel 48: "ALPHA WING EX" banner
    extern ImFont* huge;    // smooth 72 / pixel 64: big title on the title screen

    struct Set { ImFont* body = nullptr; ImFont* medium = nullptr; ImFont* large = nullptr; ImFont* title = nullptr; ImFont* huge = nullptr; };
    extern Set smoothSet;
    extern Set pixelSet;    // if FSEX302.ttf is missing this stays a copy of the smooth set

    // Point the five fonts at the pixel set (true) or the smooth set (false). Cheap, can be called every frame.
    void Use(bool pixel);

    // The look of the game (0 = smooth, 1 = pixel, 2 = amber, 3 = ASCII), set by the game scene every frame (P key).
    // Picks the font set too. UI code can ask IsAscii() to draw its ASCII version (big titles as ASCII art, terminal style).
    extern int look;
    void SetLook(int style);
    inline bool IsAscii() { return look == 3; }
}

#endif // FONTS_H
