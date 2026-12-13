#ifndef TITLESHOT_H
#define TITLESHOT_H

#include <Matrix.h>
#include <Vector.h>
#include <SDL3/SDL_events.h>
#include <glew.h>
#include <vector>
#include "ShardBeacon.h"
#include "TitleMenu.h"
#include "TitleJump.h"     // the flight from the title into the game (Slipstream)
#include <functional>

using namespace MATH;

class Shader;

// The title as ONE continuous shot inside the game scene (no scene cut between the title and level 1).
//
//   TITLE       the camera floats around the ship in a living 3D space, the menu fades in on the right.
//               It never loops. The world keeps evolving until the player presses Start or quits.
//   TRANSITION  Start was pressed. One shot with no cut (TitleJump.h): the camera swings round behind the ship,
//               a gate of light opens, the ship flies through a slipstream of white light, then the camera swings
//               round to the side and lands exactly on the game camera, with the ship in the left quarter.
//   DONE        the camera is exactly the gameplay camera and the scene takes over (control is handed over).
//
// This class only makes the camera, the ship pose, the 3D star streaks and the menu. The game scene
// decides what to update and draw while the title is on.
class TitleShot {
public:
    enum class State { TITLE, TRANSITION, DONE };
    // What the game scene has to do after the menu was drawn
    enum class Action {
        NONE,
        QUIT,              // EXIT was chosen
        GAME_STARTED,      // a pilot is ready (SaveData::current), the flight into the game has begun
        VOLUMES_CHANGED    // a sound slider moved
    };

    static constexpr float kTransitionSeconds = TitleJump::kTotal;

    TitleShot();
    ~TitleShot();

    bool OnCreate();
    void OnDestroy();

    // The scene gives the two menu sounds (hover and select)
    void SetMenuSounds(std::function<void()> playHover, std::function<void()> playSelect) { menu.Init(playHover, playSelect); }

    // Start again from black (called when the scene is created)
    void Begin();

    // aspect: screen width / height. gameFovDeg: the FOV the gameplay camera uses.
    // shipFinalX: where the ship ends up (the left quarter of the screen, in world units).
    void Update(float dt, float aspect, float gameFovDeg, float shipFinalX);

    // ImGui: the header, the menu, the black fade in. Call from DrawGui.
    // When a pilot is chosen it starts the transition by itself and returns GAME_STARTED.
    Action DrawMenu();

    // OpenGL: nebula and star streaks (drawn first, behind the ship)
    void RenderWorld() const;
    // The satellite beacon that the ship chases (drawn with the game shader, after the ship)
    void RenderBeacon(Shader* shader, const Matrix4& projection, const Matrix4& view) const;

    // Camera and ship for this frame
    const Matrix4& GetView() const { return view; }
    const Matrix4& GetProjection() const { return projection; }
    Vec3  GetShipPos()   const { return shipPos; }
    float GetShipBank()  const { return shipBank; }
    float GetShipPitch() const { return shipPitch; }
    float GetShipYaw()   const { return shipYaw; }
    // The music: the Alpha Wing EX theme plays on the title and fades out when the pilot starts, then the game music fades in.
    // Both are 0 to 1 and are multiplied by the music volume.
    float TitleMusicGain() const {
        if (state == State::DONE) return 0.0f;
        const float in = Sm(time / 4.0f);
        return (state == State::TITLE) ? in : std::min(in, 1.0f - Sm(transTime / 3.0f));
    }
    float GameMusicGain() const {
        if (state == State::TITLE) return 0.0f;
        return (state == State::DONE) ? 1.0f : Sm((transTime - 1.5f) / 3.5f);
    }    // degrees, turn around the up axis (0 = nose to the right)

    // The ship the title shows: the one picked in the Hangar strip at the bottom, or -1 (the equipped ship)
    int   PreviewShip() const { return state == State::TITLE ? menu.PreviewShip() : -1; }

    State GetState() const { return state; }
    bool  IsActive() const { return state != State::DONE; }
    bool  IsTitle()  const { return state == State::TITLE; }
    // The normal 2D stars come back with the sky near the end of the flight (they only fit the side view)
    bool  Show2DStars() const { return state == State::DONE || (state == State::TRANSITION && transTime > 10.8f); }
    // How much of the normal sky shows (1 in the title and at the end, 0 while the camera is behind the ship)
    float SkyAmount() const { return state == State::TRANSITION ? TitleJump::Sky(transTime) : 1.0f; }
    // The shared space journey draws the sky: the title's own nebula, light and streaks are not drawn
    void  SetExternalSky(bool on) { externalSky = on; }
    // How deep in the slipstream the ship is (0 to 1). The level does not start a second jump: this flight is the jump.
    float JumpAmount() const { return state == State::TRANSITION ? TitleJump::Jump(transTime) : 0.0f; }

    void StartGame();   // begins the flight from the title into the game

    // The death rewind (DeathRewind.h): the flight plays BACKWARDS from the game view (fast, then easing to a stop),
    // and waits just before the jump: the ship floats behind the camera, the thin tear of light ahead shimmers.
    // RETRY calls ResumeFromRewind(): the flight goes on forward from there, through the jump, into the level.
    void BeginRewind();
    bool IsRewinding() const { return rewinding; }
    bool IsHoldingBeforeJump() const { return holding; }
    void ResumeFromRewind() { rewinding = false; holding = false; }

private:
    struct F3 { float x, y, z; };
    struct Star { float x, y, z, speed, bright; };
    struct Blob { float x, y, z, radius; float r, g, b; };

    static constexpr float kStarsFrom = 4.8f;
    bool externalSky = false;
    bool  rewinding = false;     // the flight is playing backwards (the death rewind)
    bool  holding   = false;     // it has stopped just before the jump and waits for RETRY
    bool  rewound   = false;     // this flight came from a death: the title's satellite is not shown
    float rewindClock = 0.0f;
    static constexpr float kRewindSeconds = 4.0f;    // how long the flight takes to play backwards
    static constexpr float kHoldAt        = 4.0f;    // where it waits: behind the ship, the sky gone, the gate a thin line of light
    static constexpr float kHandoffSeconds = 3.0f;   // how long the picture of the old scene (the notice) takes to fade out over the title

    // Math helpers
    static float Sm(float x);
    static float Seg(float t, float a, float b);
    static float Lerp(float a, float b, float k) { return a + (b - a) * k; }
    static F3    Lerp3(const F3& a, const F3& b, float k);
    static F3    Norm(const F3& v);
    static F3    Cross(const F3& a, const F3& b);
    static float Dot(const F3& a, const F3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    // The title shot as a function of time
    F3 ShipRestPos(float tt) const;        // where the ship floats once it has arrived (the camera is built around this)
    F3 ShipTitlePos(float tt) const;       // the ship on its way in from the far back, then floating
    float ShipArrival(float tt) const;     // 0 = far away, 1 = arrived
    void TitleCamera(float tt, const F3& ship, F3& pos, F3& dir, float& fov) const;
    F3 BeaconTitlePos(float tt) const;

    // Drawing helpers (own small shader: soft sprites and streak ribbons, additive)
    void AddSprite(std::vector<float>& v, float cx, float cy, float rx, float ry, float r, float g, float b, float a) const;
    void AddStreak(std::vector<float>& v, float x0, float y0, float x1, float y1, float widthPx, float tailU, float r, float g, float b, float a) const;

    State state;
    float time;        // seconds since Begin (never loops)
    float transTime;   // seconds since Start was pressed
    float startTime;   // value of time when Start was pressed
    float scroll;      // how far the stars have moved (grows faster during the transition)
    float aspect;
    float gameFov;
    float menuAlpha;
    float blackFade;   // 1 = black, 0 = visible

    // The last picture of the scene before this one (the notice), fading out over the title. 0 = none.
    unsigned int handoffTex;
    bool         handoffChecked;
    float        handoffAlpha;
    void FreeHandoff();

    // Camera and ship this frame
    Matrix4 view;
    Matrix4 projection;
    F3    camPos;
    F3    camDir;
    float camFov;
    Vec3  shipPos;
    float shipBank;
    float shipPitch;
    float shipYaw;
    float streakAlpha;   // the 3D streaks fade out when the 2D stars take over
    float lightAlpha;    // the far blue light and the nebula go away with the camera move

    // Satellite beacon (decoration in the title, the real one is the scene's ShardBeacon)
    ShardBeacon beacon;
    bool        beaconReady;
    F3          beaconStart;   // where it was when Start was pressed

    std::vector<Star> stars;
    std::vector<Blob> blobs;

    // GL
    GLuint program;
    GLuint vao;
    GLuint vbo;
    mutable std::vector<float> verts;
    mutable float drawW;
    mutable float drawH;

    // Menu (NEW GAME, LOAD GAME, SETTINGS, CREDITS, EXIT)
    TitleMenu menu;

    // The flight into the game (TitleJump.h) and the light it draws
    TitleJump jump;
    mutable std::vector<TitleJump::Piece> jumpPieces;
    void DrawJumpLight(float W, float H) const;   // the gate, the threads and the far stars (into verts)
    void FlushVerts() const;                      // draws verts (soft additive streaks and sprites) and empties it
};

#endif // TITLESHOT_H
