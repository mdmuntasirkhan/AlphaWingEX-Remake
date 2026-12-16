#ifndef SCENELOGOS_H
#define SCENELOGOS_H

// SceneLogos: the screens between the team intro and the title.
//   1. FMOD logo (required by the FMOD license, shown before the player does anything), and under it the Ableton Live logo (music remixed with)
//   2. "Built with": the logos of the software used for the game, all together
//   3. The notice (student project, trademarks)
// Each page fades in and out slowly. A key or a click skips to the next page (on the notice, to the title),
// but not while the FMOD page is still coming in.
//
// Everything is drawn with ImGui on a black screen. The logo images are in textures/logos/.

#include "Scene.h"
#include <glew.h>

union SDL_Event;

class SceneLogos : public Scene {
private:
    struct Logo {
        GLuint tex = 0;
        float  aspect = 1.0f;     // width / height
    };

    enum Page { PAGE_FMOD = 0, PAGE_BUILT_WITH, PAGE_NOTICE, PAGE_COUNT };

    // seconds each page stays (including the fades), and the black pause between pages
    // The notice: 8 seconds (he asked for 8); a fast reader holds a key and is through in about 2 seconds.
    static constexpr float kPageSeconds[PAGE_COUNT] = { 4.4f, 4.8f, 8.0f };
    static constexpr float kFadeSeconds = 0.8f;
    static constexpr float kGapSeconds  = 0.3f;
    static constexpr float kSkipFadeSeconds = 0.45f;    // the quick fade to black when a page is skipped
    static constexpr float kNoSkipFmodSeconds = 1.8f;   // the FMOD logo cannot be skipped before it has been on screen this long

    Logo   fmod;
    Logo   ableton;               // black on transparent, drawn on a light card
    Logo   logos[6];              // Visual Studio, C++, CMake, Blender, OpenGL, SDL
    float  t = 0.0f;              // seconds since this scene started
    bool   leaving = false;
    bool   skipping = false;      // a key was pressed: the screen fades to black, then the next page starts
    // The notice: holding any key (or a mouse button) makes its square fill faster and faster (1x up to kMaxHoldBoost)
    float  holdBoost = 1.0f;
    bool   holding = false;
    int    heldScancode = -1;      // the key that is held on the notice (-1 = none, -2 = a mouse button), its name shows in the square
    char   heldName[24] = {};
    static constexpr float kMaxHoldBoost = 16.0f;   // the fastest the notice runs while a key is held (about 2 s to the end)
    static constexpr float kHoldRampPerSec = 10.0f; // how fast it speeds up while held (slowly at first, then faster)
    int    skipTarget = 0;        // the page that starts after the skip fade
    float  skipT = 0.0f;          // seconds since the skip started

    bool   LoadLogo(Logo& logo, const char* path);
    void   FreeLogo(Logo& logo);
    float  PageStart(int page) const;
    float  TotalSeconds() const;
    int    CurrentPage() const;    // the page on screen (during the pause after a page, still that page)
    void   GoToTitle();

public:
    SceneLogos();
    virtual ~SceneLogos();

    virtual bool OnCreate() override;
    virtual void OnDestroy() override;
    virtual void Update(const float deltaTime) override;
    virtual void RenderBackground() override;
    virtual void Render() const override;
    virtual void HandleEvents(const SDL_Event& sdlEvent) override;
    virtual void DrawGui() override;
};

#endif // SCENELOGOS_H
