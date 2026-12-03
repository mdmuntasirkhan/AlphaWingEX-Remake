#ifndef SCENEINTRO_H
#define SCENEINTRO_H

// SceneIntro: the team intro, drawn live by the engine (not a video).
//
// Three satellite parts fly in as glowing Tron lines, tumble a little, click together, turn solid, and then the
// team name comes up. Then the game goes to SceneLogos (FMOD, software logos, notice) and then the title.
//
//   - Any key or click skips it (after the first moment).
//   - F10 opens the tuner window: pause, scrub, and sliders for the arrival, the spin, the autofocus, the glow and so on.
//     "Copy numbers" puts the slider values on the clipboard so they can be pasted into IntroTune (IntroTimeline.h).
//   - The timing lives in IntroTimeline.h, the lens (blur, glow, grain) in IntroPost.h.
//
// To turn the intro off while testing, set IntroSettings::kPlayAtStart to false.

#include "Scene.h"
#include "IntroTimeline.h"
#include "IntroPost.h"
#include "Mesh.h"
#include "Shader.h"
#include <glew.h>
#include <vector>

union SDL_Event;

namespace IntroSettings {
    constexpr bool kPlayAtStart = true;     // false = the game starts on the title like before
}

class SceneIntro : public Scene {
private:
    // One satellite part: the solid mesh, and its glowing outline (feature edges drawn as thin ribbons)
    struct Part {
        Mesh*            mesh = nullptr;
        GLuint           vao = 0, vbo = 0;
        GLsizei          vertCount = 0;
        IntroMath::V3    center;              // middle of the part, in the satellite's own size (see normScale)
        float            rawMin[3] = { 0, 0, 0 };
        float            rawMax[3] = { 0, 0, 0 };
    };

    Part    parts[3];                         // 0 computer, 1 dish, 2 solar panels
    float   normScale = 1.0f;                 // makes the whole satellite a fixed size, whatever size the OBJ files have
    float   normMid[3] = { 0, 0, 0 };         // middle of the whole satellite in the OBJ files
    bool    meshesReady = false;

    Shader* solidShader = nullptr;            // the same shader as the ship (alphaWing)
    GLuint  wireProg = 0;
    GLuint  skyProg  = 0;
    GLuint  starProg = 0;
    GLuint  starVao = 0, starVbo = 0;
    GLuint  emptyVao = 0;
    int     starCount = 0;
    bool    fxReady = false;

    // mutable because Render() is const but the lens has to bind and resize its off-screen pictures
    mutable IntroPost post;

    // time
    float   t = 0.0f;                         // seconds since the intro started (real time, before the lock time shift)
    bool    paused = false;
    bool    leaving = false;                  // already asked for the next scene
    bool    showTuner = false;

    IntroTune  tune;
    float   lockAt = 3.85f;                   // when the parts click together, in seconds. A music hit can be matched with this.
    float   renderScale = 1.5f;               // the picture is drawn this much bigger, then shrunk (smooth edges)
    float   satelliteY = 0.42f;               // where the satellite sits on the screen, from the top (0..1)
    float   lineY = 0.70f, nameY = 0.80f, subY = 0.90f;   // where the line, the team name and the three names sit

    IntroState st;                            // the state at time t, filled in Update()

    float   TimelineTime() const;             // t after the lock time shift
    float   TotalSeconds() const;
    bool    BuildPart(Part& part, const char* file);
    void    DestroyPart(Part& part);
    bool    BuildFx();
    void    DrawSky() const;
    void    DrawStars(int w, int h) const;
    void    GoToNextScene();

public:
    SceneIntro();
    virtual ~SceneIntro();

    virtual bool OnCreate() override;
    virtual void OnDestroy() override;
    virtual void Update(const float deltaTime) override;
    virtual void RenderBackground() override;
    virtual void Render() const override;
    virtual void HandleEvents(const SDL_Event& sdlEvent) override;
    virtual void DrawGui() override;
};

#endif // SCENEINTRO_H
