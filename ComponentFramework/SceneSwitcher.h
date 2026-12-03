#ifndef SCENESWITCHER_H
#define SCENESWITCHER_H

// Scenes request a transition by calling SceneSwitcher::Request().
// SceneManager drains the request after DrawGui() each frame.
// No circular includes: this header has zero game-class dependencies.

enum class GameScene { GAME, STG, JA , OLI, BOSS, MAIN, INTRO, LOGOS};

struct SceneSwitcher {
    // Scene transition
    static GameScene pending;
    static bool      hasPending;
    static void Request(GameScene s) { pending = s; hasPending = true; }

    // The last picture of the old scene, kept when the scene changes (SceneManager takes it, the new scene may fade it out
    // so one scene blends into the next instead of cutting through black). 0 = none. The new scene must call TakeHandoff()
    // and delete the texture when it is done, or SceneManager deletes it at the next scene change.
    static unsigned int handoffTex;
    static int          handoffW;
    static int          handoffH;
    static bool         noHandoff;     // set by a scene that leaves through black: no picture is kept for the next scene
    static unsigned int TakeHandoff() { unsigned int t = handoffTex; handoffTex = 0; return t; }

    // Video settings — SceneManager applies after DrawGui each frame
    static bool hasVideoRequest;
    static bool videoFullscreen;
    static int  videoWidth;
    static int  videoHeight;
    static int  videoVsync;   // -1=adaptive, 1=vsync, 0=uncapped
    static void RequestVideo(bool full, int w, int h, int vsync) {
        hasVideoRequest = true;
        videoFullscreen = full;
        videoWidth      = w;
        videoHeight     = h;
        videoVsync      = vsync;
    }
};

#endif // SCENESWITCHER_H
