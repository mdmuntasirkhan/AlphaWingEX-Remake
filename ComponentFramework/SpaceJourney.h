#pragma once
// SpaceJourney.h: the background of the whole level, a journey through space that never repeats the same way.
//
// The sky is drawn by one shader (shaders/spaceJourneyFrag.glsl): a swirling nebula, two star layers, dust streaks
// close to the camera, and the "bodies" that drift past. The planets use real texture maps (textures/space, from
// Solar System Scope, CC BY 4.0): lava worlds and desert worlds, gas giants with two moons, ice giants, ringed planets,
// and now and then a black hole, ray traced like Gargantua in Interstellar. Every planet rotates.
//
// This file decides WHAT is in the sky, with a random number generator, so every run is different:
//   - a new body comes in from the right after a random gap, of a random kind (never the same kind twice in a row),
//     with a random size, height, spin, ring tilt and color
//   - an asteroid tumbles past at random times
//   - the nebula slowly changes color now and then
// Far things drift slowly and near things fast (parallax). Bigger bodies feel closer, so they drift faster.
//
// Gravity: a black hole also pulls the player (Gravity()), so it is a danger zone you have to fight against.
//
// Use (SceneGame): OnCreate, Update(dt, speed) every frame, Render(...) first thing in RenderBackground, OnDestroy.
#include <glew.h>
#include <Vector.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include "IntroPost.h"      // IntroGl::BuildProgram
#include <SDL3_image/SDL_image.h>

class SpaceJourney {
    using Vec3 = MATH::Vec3;   // (so this file works in any scene, with or without "using namespace MATH")
public:
    enum Kind { SUN = 0, LAVA = 1, GAS = 2, ICE = 3, RINGED = 4, BLACK_HOLE = 5 };

    // ---- numbers to tune ----
    static constexpr float kViewH        = 13.98f;  // the screen height in world units where the ship flies (camera 15.7 away, FOV 48)
    static constexpr float kSpeed        = 1.0f;    // journey units per second (the stars and dust use it, see the shader)
    // The sky director (see Direct): the sky plays "beats", one after another, never the same twice in a row:
    //   FEATURE: one big body (gas giant, ringed planet, a big rocky or ice world, sometimes a black hole) crosses
    //            the screen in about 25 to 35 seconds, with maybe one small planet keeping it company
    //   CLUSTER: two or three small planets drift past together
    //   CALM:    nothing new comes in, only the stars, the nebula and the odd asteroid (breathing room)
    // After every FEATURE or CLUSTER comes a CALM. The level director can use CurrentBeat() to match the enemies.
    // The level is about 2 and a half minutes before the boss, so the beats are short enough for 6 or 7 big planets.
    static constexpr float kFeatureTimeMin = 22.0f;   // seconds a big body takes to cross the screen
    static constexpr float kFeatureTimeMax = 30.0f;
    static constexpr float kSmallTimeMin   = 16.0f;   // seconds a small planet takes to cross the screen
    static constexpr float kSmallTimeMax   = 24.0f;
    // The title's black hole: it glides in from the right and settles into its place, then floats slowly around it forever
    static constexpr float kTitleHoleArrive = 9.0f;     // seconds it takes to come in and settle
    static constexpr float kTitleHoleRestX  = -2.0f;    // where it settles (world units, the middle of the screen is 0)
    static constexpr float kTitleHoleRestY  = 3.4f;
    static constexpr float kTitleHoleFloatX = 0.35f;    // how far it floats around that place, left and right...
    static constexpr float kTitleHoleFloatY = 0.18f;    // ...and up and down
    static constexpr float kTitleHolePeriodX = 70.0f;   // seconds for one float left and right (slow, calm)
    static constexpr float kTitleHolePeriodY = 45.0f;   // a different number up and down, so the loop never looks mechanical
    static constexpr float kCalmMin        = 3.0f;    // seconds of calm between two beats
    static constexpr float kCalmMax        = 6.0f;
    static constexpr float kFeatureShare   = 0.7f;    // how many of the shows are a big planet (the rest are small groups)
    static constexpr int   kMaxBodies    = 6;       // the shader takes up to 6
    static constexpr float kHoleChance   = 0.16f;   // how often a big feature is a black hole
    // The pull is felt against the ship's own engine: the ship's top speed is about thrust / friction = 15 / 8 = 1.9 units
    // a second, and a pull P drifts it at P / 8. The strongest pull (11) drifts it at 1.4, so close to the hole you only
    // just get away at full power, and farther out it is a steady lean you have to fight.
    static constexpr float kHolePull     = 22.0f;   // the black hole's pull on the player (drops off as 1 / distance)
    static constexpr float kHoleReach    = 13.0f;   // farther than this (world units) it does not pull (it fades out before)
    static constexpr float kHoleMaxPull  = 11.0f;   // the strongest pull (units per second, every second)

    bool OnCreate() {
        std::ifstream file("shaders/spaceJourneyFrag.glsl");
        if (!file) { std::cout << "SpaceJourney: shaders/spaceJourneyFrag.glsl is missing, the old background stays\n"; return false; }
        std::stringstream ss; ss << file.rdbuf();
        const std::string frag = ss.str();
        const char* vert =
            "#version 450 core\n"
            "out vec2 uv;\n"
            "void main(){\n"
            "  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"   // one triangle that covers the whole screen
            "  uv = p;\n"
            "  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
            "}\n";
        prog = IntroGl::BuildProgram(vert, frag.c_str(), "spaceJourney");
        if (!prog) return false;
        glGenVertexArrays(1, &vao);
        LoadTextures();
        rng.seed(std::random_device{}());   // a new sky every run
        Reset();
        return true;
    }

    void OnDestroy() {
        FreeSky();
        for (Tex& t : textures) { if (t.id) glDeleteTextures(1, &t.id); t.id = 0; }
        if (vao)      { glDeleteVertexArrays(1, &vao); vao = 0; }
        if (prog)     { glDeleteProgram(prog); prog = 0; }
    }

    bool Ready() const { return prog != 0; }

    // ONE space for the whole game: the intro, the logos, the title and the level all draw this same journey,
    // so the sky never starts again (a planet behind the title menu is still drifting when the level begins).
    // It is made the first time a scene asks for it and lives until the game closes.
    static SpaceJourney& Shared() { static SpaceJourney j; return j; }
    bool Ensure() { if (!created) { created = true; ready = OnCreate(); } return ready; }

    // The hyperspace jump inside this sky: 0 = normal, 1 = full jump (long streaks, the planets left behind).
    // While it is up the journey flies much faster and no new planets come in.
    void SetWarp(float w) { warp = std::clamp(w, 0.0f, 1.0f); }
    // Sky detail High or Ultra: the black hole is traced at full screen size (sharp). Low or Medium: on the small picture (cheap).
    void SetSharpHole(bool on) { sharpHole = on; }
    float Warp() const { return warp; }

    // Back to the start of a journey: the sun behind you, the first planet soon.
    void Reset() {
        bodies.clear();
        Body sun; sun.kind = SUN; sun.x = -7.5f; sun.y = 2.8f; sun.r = 1.0f; sun.drift = 0.25f;
        bodies.push_back(sun);
        beat = CALM; beatTimer = Rand(1.5f, 3.0f); lastShow = CLUSTER; pending.clear();   // a big planet comes first, right away
        bigDeck.clear(); smallDeck.clear(); firstDeck = true; lastSmallY = 0.0f;
        lastKind = SUN;
        nebFrom = nebTo = (int)Rand(0.0f, 5.99f);
        nebMix = 1.0f; nebTimer = Rand(35.0f, 60.0f);
        nebSeed = Rand(0.0f, 50.0f);
        cometOn = false; cometTimer = Rand(8.0f, 20.0f);
    }

    // No black holes while the boss is on (a pull there would not be fair)
    void SetAllowBlackHoles(bool on) { allowHoles = on; }
    // Quiet: no new planets come in (the boss arena stays clean); what is on screen drifts away
    void SetQuiet(bool on) { quiet = on; }

    enum Beat { CALM = 0, FEATURE = 1, CLUSTER = 2 };
    Beat CurrentBeat() const { return beat; }   // for the level director: fight harder in CALM, let the player look in FEATURE
    // 0 = hidden, 1 = full (the sky fades in after the warp)
    void SetFadeTarget(float f) { fadeTarget = f; }
    void SetFadeNow(float f)    { fade = fadeTarget = f; }       // jump straight to a brightness (a scene that starts from black)
    void SetFadeRate(float r)   { fadeRate = r; }                // how fast the fade moves (0.8 = slow and soft, 3 = quick)
    // The planets, the sun, the black hole and the asteroid. Off in the intro and the logos (the satellite and the logos
    // are what you look at), on from the title. They fade in and out; while they are off they wait (nothing drifts away).
    void SetBodiesVisible(bool on) { bodiesTarget = on ? 1.0f : 0.0f; }

    // The title's own scene: the first thing the player meets is a black hole (Gargantua) with a gas giant and its
    // moons below it. They stay where they are (only turning, the disk swirling, the moons going round), so the title
    // can sit for hours with no cut and no repeat. When the pilot starts, ReleaseTitle sends them flying past, the
    // jump takes over, and they are gone before the level (no pull on the ship in the game).
    void StageTitle() {
        bodies.clear(); pending.clear();
        Body hole; hole.kind = BLACK_HOLE; hole.r = 0.72f; hole.x = kTitleHoleRestX; hole.y = kTitleHoleRestY; hole.drift = 0.0f;   // smaller: far away, calm
        hole.spin = 0.2f; hole.tilt = 0.0f; hole.seed = Rand(0.0f, 100.0f); hole.hue = 0.0f;
        // only a corner of the gas giant shows (about a quarter of it), so the title stays calm
        Body giant; giant.kind = GAS; giant.r = 3.6f; giant.x = -HalfWidth() + 0.25f * 3.6f; giant.y = -kViewH * 0.5f + 0.25f * 3.6f; giant.drift = 0.0f;
        giant.spin = 0.18f; giant.tilt = 0.12f; giant.seed = Rand(0.0f, 100.0f); giant.hue = 0.0f;
        bodies.push_back(giant);
        bodies.push_back(hole);
        lastKind = BLACK_HOLE;
        titleHold = true; titleStaged = true;
        titleClock = 0.0f;   // the black hole's arrival starts when the title planets show (Update)
        beat = CALM; beatTimer = 4.0f; lastShow = CLUSTER;
    }
    void ReleaseTitle() {
        if (!titleHold) return;
        titleHold = false;
        const float halfW = HalfWidth();
        for (Body& b : bodies) b.drift = (b.x + halfW + Extent(b) + 1.0f) / (3.5f * kSpeed);   // gone off the left in about 3.5 s
    }
    bool TitleHeld() const { return titleHold; }

    // speed: 1 = normal, 0 = stopped (for example during the warp)
    void Update(float dt, float speed) {
        time += dt;
        fade += (fadeTarget - fade) * std::min(1.0f, dt * fadeRate);
        bodyFade += (bodiesTarget - bodyFade) * std::min(1.0f, dt * 0.7f);
        const float step = dt * kSpeed * speed;
        journey += step * (1.0f + warp * warp * 30.0f);   // the stars rush past in the jump
        if (bodiesTarget < 0.5f) return;                  // the planets wait until they are shown (the stars still move)
        if (titleHold) {
            // The title scene: the gas giant stays in its corner. The black hole comes in from the right (from off screen,
            // a little higher), on a gentle curve, slowing down as it arrives (ease out), and settles into its place in
            // kTitleHoleArrive seconds. Then it floats slowly around that place forever (two slow waves, real time, no jump).
            titleClock += dt;
            const float halfW = HalfWidth();
            for (Body& b : bodies) {
                if (b.kind != BLACK_HOLE) continue;
                const float sx = halfW + Extent(b) + 0.5f, sy = kTitleHoleRestY + 1.4f;   // the start: just off the right edge
                const float k = std::min(1.0f, titleClock / kTitleHoleArrive);
                const float e = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);             // fast at first, very soft at the end
                const float bow = std::sin(3.14159265f * e) * 0.8f;                     // the path bends a little (not a straight line)
                const float idle = std::max(0.0f, titleClock - kTitleHoleArrive);
                const float fx = kTitleHoleFloatX * std::sin(6.2831853f * idle / kTitleHolePeriodX);
                const float fy = kTitleHoleFloatY * std::sin(6.2831853f * idle / kTitleHolePeriodY);
                b.x = sx + (kTitleHoleRestX - sx) * e + fx;
                b.y = sy + (kTitleHoleRestY - sy) * e - bow + fy;
            }
            return;
        }
        if (titleStaged && warp > 0.95f) { bodies.clear(); titleStaged = false; }   // the title planets are left behind in the jump

        // everything drifts left, at its own speed, and is dropped when it is gone
        for (Body& b : bodies) b.x -= step * b.drift;
        const float halfW = HalfWidth();
        for (int i = (int)bodies.size() - 1; i >= 0; i--)
            if (bodies[i].x < -halfW - Extent(bodies[i])) bodies.erase(bodies.begin() + i);

        if (warp < 0.3f) Direct(step, halfW);   // no new planets during a jump

        // an asteroid at random times (still called "comet" in the code and the shader)
        if (cometOn) {
            cometPos.x += cometDir.x * 2.2f * dt * std::max(speed, 0.3f);
            cometPos.y += cometDir.y * 2.2f * dt * std::max(speed, 0.3f);
            if (cometPos.x < -halfW - 16.0f || std::fabs(cometPos.y) > 12.0f) cometOn = false;
        } else if ((cometTimer -= dt * speed) <= 0.0f) {
            cometOn = true;
            const float side = Rand(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
            cometPos = Vec3(halfW + 1.0f, side * Rand(2.0f, 6.0f), 0.0f);
            const float dy = -side * Rand(0.0f, 0.3f);
            const float l = std::sqrt(1.0f + dy * dy);
            cometDir = Vec3(-1.0f / l, dy / l, 0.0f);
            cometTimer = Rand(10.0f, 30.0f);
        }

        // the nebula slowly turns into another color now and then
        nebMix = std::min(1.0f, nebMix + dt / 12.0f);
        if ((nebTimer -= dt) <= 0.0f && nebMix >= 1.0f) {
            nebFrom = nebTo;
            do { nebTo = (int)Rand(0.0f, 5.99f); } while (nebTo == nebFrom);
            nebMix = 0.0f;
            nebTimer = Rand(35.0f, 60.0f);
        }
    }

    // Draws the sky over the whole picture. Call it right after the clear, before anything else.
    // Two passes with the same shader:
    //   pass 0: the slow part (nebula, planets, comet) into a SMALL picture (resScale of the target, it is soft anyway)
    //   pass 1: at full size, that picture stretched over the target, plus the stars and the dust, which stay sharp
    // resScale 0.34 = a third: 9 times less work for the slow part.
    void Render(float shipY, float aspect, float resScale = 0.34f) const {
        if (!prog) return;
        const GLboolean depthOn = glIsEnabled(GL_DEPTH_TEST);
        const GLboolean blendOn = glIsEnabled(GL_BLEND);
        GLboolean depthWrite = GL_TRUE; glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
        GLint prevFbo = 0; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFbo);
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        const int w = std::max(2, (int)(vp[2] * resScale)), h = std::max(2, (int)(vp[3] * resScale));
        if (w != skyW || h != skyH) MakeSky(w, h);

        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glUseProgram(prog);
        glBindVertexArray(vao);
        SetUniforms(shipY, aspect);

        // pass 0: the small picture
        glBindFramebuffer(GL_FRAMEBUFFER, skyFbo);
        glViewport(0, 0, skyW, skyH);
        glUniform1i(glGetUniformLocation(prog, "passMode"), 0);
        glUniform1f(glGetUniformLocation(prog, "pixWorld"), kViewH / (float)skyH);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // pass 1: full size
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, skyTex);
        glUniform1i(glGetUniformLocation(prog, "sky"), 0);
        glUniform1i(glGetUniformLocation(prog, "passMode"), 1);
        glUniform1f(glGetUniformLocation(prog, "pixWorld"), kViewH / (float)std::max(1, vp[3]));
        for (int i = 0; i < kTexCount; i++) {   // the planet textures on units 1 to 10
            glActiveTexture(GL_TEXTURE1 + i);
            glBindTexture(GL_TEXTURE_2D, textures[i].id);
            glUniform1i(glGetUniformLocation(prog, textures[i].uniform), 1 + i);
        }
        glDrawArrays(GL_TRIANGLES, 0, 3);

        for (int i = kTexCount - 1; i >= 0; i--) { glActiveTexture(GL_TEXTURE1 + i); glBindTexture(GL_TEXTURE_2D, 0); }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);
        glUseProgram(0);
        glDepthMask(depthWrite);
        if (depthOn) glEnable(GL_DEPTH_TEST);
        if (blendOn) glEnable(GL_BLEND);
    }

    // The pull of the black holes at a point (world units). Add it to the player's speed every frame: v += Gravity * dt.
    Vec3 Gravity(float x, float y) const {
        Vec3 g(0.0f, 0.0f, 0.0f);
        if (fade < 0.5f) return g;
        for (const Body& b : bodies) {
            if (b.kind != BLACK_HOLE) continue;
            const float dx = b.x - x, dy = b.y - y;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d > kHoleReach || d < 0.001f) continue;
            const float edge = std::clamp((kHoleReach - d) / 3.0f, 0.0f, 1.0f);   // fades in over the last 3 units, no sudden tug
            const float pull = std::min(kHoleMaxPull, kHolePull / std::max(d, 1.2f)) * edge;
            g.x += dx / d * pull;
            g.y += dy / d * pull;
        }
        return g;
    }

private:
    struct Body {
        int   kind = LAVA;
        float x = 0.0f, y = 0.0f, r = 1.0f;
        float drift = 0.5f;   // how fast it drifts left (parallax)
        float spin = 0.15f;   // how fast it rotates
        float tilt = 0.25f;   // ring tilt
        float seed = 0.0f;    // its own pattern
        float hue = 0.0f;     // its own colors
    };

    float Rand(float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); }
    float HalfWidth() const { return kViewH * aspectGuess * 0.5f; }
    static float Extent(const Body& b) {   // how far it reaches from its center (rings, moons, the hole's disk)
        switch (b.kind) {
            case GAS: case RINGED: return b.r * 1.9f;
            case BLACK_HOLE:       return b.r * 3.6f;
            case SUN:              return b.r * 4.0f;
            default:               return b.r * 1.3f;
        }
    }
    float RightmostEdge() const {
        float e = -1.0e9f;
        for (const Body& b : bodies) e = std::max(e, b.x + Extent(b));
        return e;
    }

    // ---- the decks: every kind of planet is shown before any kind repeats ----
    // Like a deck of cards: all the kinds go in, shuffled, and are drawn one by one; when the deck is empty it is
    // shuffled again. So in one level the player sees every planet, in a different order every run.
    // A "card" is a kind plus its look (the shader picks the look from the seed: see VariantSeed).
    struct Card { int kind; float look; };   // look: 0..1, which texture of that kind (lava, desert, cratered / Neptune, Uranus)
    std::vector<Card> bigDeck, smallDeck;
    bool  firstDeck = true;
    float lastSmallY = 0.0f;

    void Shuffle(std::vector<Card>& d) { std::shuffle(d.begin(), d.end(), rng); }
    Card DrawBig() {
        if (bigDeck.empty()) {
            bigDeck = { { GAS, 0.5f }, { RINGED, 0.5f }, { ICE, 0.25f }, { ICE, 0.75f }, { LAVA, 0.17f }, { LAVA, 0.5f } };
            if (allowHoles) bigDeck.push_back({ BLACK_HOLE, 0.5f });
            Shuffle(bigDeck);
            // the first black hole comes early (the 2nd or 3rd big planet), so the player meets it soon
            if (firstDeck && allowHoles) {
                auto it = std::find_if(bigDeck.begin(), bigDeck.end(), [](const Card& c) { return c.kind == BLACK_HOLE; });
                const int at = Rand(0.0f, 1.0f) < 0.5f ? 1 : 2;
                std::iter_swap(it, bigDeck.end() - 1 - at);   // cards are drawn from the back
            }
            firstDeck = false;
            // never the same kind twice in a row across two decks
            if (bigDeck.back().kind == lastKind) std::swap(bigDeck.back(), bigDeck.front());
        }
        Card c = bigDeck.back(); bigDeck.pop_back();
        if (c.kind == BLACK_HOLE && !allowHoles) return DrawBig();
        return c;
    }
    Card DrawSmall() {
        if (smallDeck.empty()) {
            smallDeck = { { LAVA, 0.17f }, { LAVA, 0.5f }, { LAVA, 0.84f }, { ICE, 0.25f }, { ICE, 0.75f } };
            Shuffle(smallDeck);
        }
        Card c = smallDeck.back(); smallDeck.pop_back();
        return c;
    }
    // A seed that makes the shader pick this look: the shader uses fract(seed * 0.618) as the look,
    // so seed = (look + a whole number) / 0.618. A little jitter keeps every planet different.
    float VariantSeed(float look, float spread) {
        const float l = std::clamp(look + Rand(-spread, spread), 0.01f, 0.99f);
        return (l + std::floor(Rand(0.0f, 60.0f))) / 0.618f;
    }

    // ---- the sky director ----
    // pending: small planets waiting to come in (a companion or the rest of a cluster), each after its own delay
    struct Pending { float delay; bool small; float side; };

    void Direct(float step, float halfW) {
        // the small planets that were planned come in one by one
        for (int i = (int)pending.size() - 1; i >= 0; i--) {
            pending[i].delay -= step;
            if (pending[i].delay <= 0.0f) {
                if (!quiet && (int)bodies.size() < kMaxBodies) Spawn(halfW, true, pending[i].side);
                pending.erase(pending.begin() + i);
            }
        }
        beatTimer -= step;
        if (beatTimer > 0.0f) return;

        if (beat != CALM || quiet) {   // a show is over (or the boss wants it quiet): breathing room
            beat = CALM;
            beatTimer = Rand(kCalmMin, kCalmMax);
            return;
        }
        // the calm is over: the next show, never the same kind twice in a row
        // mostly big planets, a small group now and then, never two small groups in a row
        beat = (lastShow == CLUSTER || Rand(0.0f, 1.0f) < kFeatureShare) ? FEATURE : CLUSTER;
        lastShow = beat;
        if (beat == FEATURE) {
            const float side = Spawn(halfW, false, 0.0f);
            beatTimer = lastCross * 0.42f;   // the next calm starts when the big one is a bit before half way across
            if (Rand(0.0f, 1.0f) < 0.5f) pending.push_back({ Rand(4.0f, 9.0f), true, -side });   // a small companion on the other side
        } else {
            const int n = Rand(0.0f, 1.0f) < 0.5f ? 2 : 3;
            float side = Rand(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
            Spawn(halfW, true, side);
            float when = 0.0f;
            for (int i = 1; i < n; i++) { when += Rand(3.0f, 6.0f); side = -side; pending.push_back({ when, true, side }); }
            beatTimer = when + lastCross * 0.45f;
        }
    }

    // A new body comes in from the right. small: a small rocky, lava or ice world. Else a big feature.
    // side: 1 = upper half, -1 = lower half, 0 = pick. Returns the side it used.
    float Spawn(float halfW, bool small, float side) {
        Body b;
        const Card card = small ? DrawSmall() : DrawBig();
        b.kind = card.kind;
        if (small) {
            b.r = Rand(0.6f, 1.5f);
        } else {
            lastKind = b.kind;
            switch (b.kind) {
                case LAVA:       b.r = Rand(1.8f, 2.6f); break;
                case GAS:        b.r = Rand(2.8f, 4.0f); break;
                case ICE:        b.r = Rand(1.8f, 2.6f); break;
                case RINGED:     b.r = Rand(2.2f, 3.0f); break;
                case BLACK_HOLE: b.r = Rand(0.7f, 1.1f); break;
            }
        }
        // how fast it drifts: so it crosses the whole screen (edge to edge) in the time picked for its size
        const float cross = small ? Rand(kSmallTimeMin, kSmallTimeMax) : Rand(kFeatureTimeMin, kFeatureTimeMax);
        lastCross = cross;
        b.drift = (2.0f * halfW + 2.0f * Extent(b) + 0.5f) / (cross * kSpeed);
        if (side == 0.0f) side = Rand(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
        if (b.kind == BLACK_HOLE) b.y = Rand(-3.0f, 3.0f);
        else if (!small)          b.y = side * Rand(0.6f, 4.2f);
        else {
            // small planets: anywhere in their half, but never at the same height as the last small one
            for (int tries = 0; tries < 8; tries++) {
                b.y = side * Rand(1.0f, 5.8f);
                if (std::fabs(b.y - lastSmallY) > 2.2f) break;
            }
            lastSmallY = b.y;
        }
        b.spin = (Rand(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f) * Rand(0.14f, 0.34f);   // every planet turns, fast enough to see
        b.tilt = (Rand(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f) * Rand(0.05f, 0.5f);
        b.seed = VariantSeed(card.look, b.kind == LAVA ? 0.12f : 0.18f);
        b.hue  = Rand(0.0f, 1.0f) < 0.4f ? 0.0f : Rand(-1.2f, 1.2f);   // some keep their natural colors
        b.x = halfW + Extent(b) + 0.5f;
        bodies.push_back(b);
        return side;
    }

    static const Vec3& Palette(int i, int which) {
        static const Vec3 p[6][2] = {
            { Vec3(0.32f, 0.10f, 0.48f), Vec3(0.05f, 0.22f, 0.48f) },   // violet and blue
            { Vec3(0.50f, 0.10f, 0.30f), Vec3(0.05f, 0.38f, 0.40f) },   // rose and teal
            { Vec3(0.10f, 0.35f, 0.25f), Vec3(0.45f, 0.32f, 0.08f) },   // green and gold
            { Vec3(0.45f, 0.18f, 0.05f), Vec3(0.30f, 0.05f, 0.35f) },   // orange and purple
            { Vec3(0.05f, 0.30f, 0.50f), Vec3(0.25f, 0.45f, 0.55f) },   // deep blue and ice
            { Vec3(0.40f, 0.05f, 0.10f), Vec3(0.10f, 0.10f, 0.30f) },   // dark red and night blue
        };
        return p[i < 0 ? 0 : (i > 5 ? 5 : i)][which];
    }

    GLuint prog = 0, vao = 0;

    void SetUniforms(float shipY, float aspect) const {
        glUniform1f(glGetUniformLocation(prog, "time"), time);
        glUniform1f(glGetUniformLocation(prog, "journey"), journey);
        glUniform1f(glGetUniformLocation(prog, "shipY"), shipY);
        glUniform2f(glGetUniformLocation(prog, "view"), kViewH * aspect, kViewH);
        glUniform1f(glGetUniformLocation(prog, "fade"), fade);
        glUniform1f(glGetUniformLocation(prog, "warp"), warp);
        glUniform1f(glGetUniformLocation(prog, "bodyFade"), bodyFade);
        glUniform1f(glGetUniformLocation(prog, "holeSharp"), sharpHole ? 1.0f : 0.0f);

        float a[kMaxBodies * 4] = {}, b[kMaxBodies * 4] = {};
        const int n = std::min((int)bodies.size(), kMaxBodies);
        for (int i = 0; i < n; i++) {
            const Body& o = bodies[i];
            a[i * 4 + 0] = o.x;    a[i * 4 + 1] = o.y;    a[i * 4 + 2] = o.r;    a[i * 4 + 3] = (float)o.kind;
            b[i * 4 + 0] = o.spin; b[i * 4 + 1] = o.tilt; b[i * 4 + 2] = o.seed; b[i * 4 + 3] = o.hue;
        }
        glUniform1i(glGetUniformLocation(prog, "bodyCount"), n);
        glUniform4fv(glGetUniformLocation(prog, "bodyA"), kMaxBodies, a);
        glUniform4fv(glGetUniformLocation(prog, "bodyB"), kMaxBodies, b);

        const float k = nebMix * nebMix * (3.0f - 2.0f * nebMix);   // smooth change of colors
        const Vec3& a1 = Palette(nebFrom, 0); const Vec3& a2 = Palette(nebTo, 0);
        const Vec3& b1 = Palette(nebFrom, 1); const Vec3& b2 = Palette(nebTo, 1);
        glUniform3f(glGetUniformLocation(prog, "nebA"), a1.x + (a2.x - a1.x) * k, a1.y + (a2.y - a1.y) * k, a1.z + (a2.z - a1.z) * k);
        glUniform3f(glGetUniformLocation(prog, "nebB"), b1.x + (b2.x - b1.x) * k, b1.y + (b2.y - b1.y) * k, b1.z + (b2.z - b1.z) * k);
        glUniform1f(glGetUniformLocation(prog, "nebSeed"), nebSeed);
        glUniform4f(glGetUniformLocation(prog, "comet"), cometPos.x, cometPos.y, cometDir.x, cometDir.y);
        glUniform1f(glGetUniformLocation(prog, "cometOn"), cometOn ? 1.0f : 0.0f);
    }
    // The planet textures. The file names are the ones from solarsystemscope.com/textures (2K versions).
    static constexpr int kTexCount = 10;
    struct Tex { const char* uniform; const char* file; GLuint id; };
    Tex textures[kTexCount] = {
        { "texSun",     "textures/space/2k_sun.jpg",               0 },
        { "texVenus",   "textures/space/2k_venus_surface.jpg",     0 },
        { "texMars",    "textures/space/2k_mars.jpg",              0 },
        { "texGas",     "textures/space/2k_jupiter.jpg",           0 },
        { "texNeptune", "textures/space/2k_neptune.jpg",           0 },
        { "texUranus",  "textures/space/2k_uranus.jpg",            0 },
        { "texSaturn",  "textures/space/2k_saturn.jpg",            0 },
        { "texRing",    "textures/space/2k_saturn_ring_alpha.png", 0 },
        { "texMoon",    "textures/space/2k_moon.jpg",              0 },
        { "texMercury", "textures/space/2k_mercury.jpg",           0 },
    };
    void LoadTextures() {
        for (Tex& t : textures) {
            SDL_Surface* raw = IMG_Load(t.file);
            if (!raw) { std::cout << "SpaceJourney: " << t.file << " is missing (that planet will be dark)\n"; continue; }
            SDL_Surface* s = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32);   // always 4 bytes a pixel, top row first
            SDL_DestroySurface(raw);
            if (!s) continue;
            glGenTextures(1, &t.id);
            glBindTexture(GL_TEXTURE_2D, t.id);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, s->pitch / 4);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, s->w, s->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
            glGenerateMipmap(GL_TEXTURE_2D);   // smaller copies, so far away planets do not shimmer
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);           // around the planet
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);    // the poles
            SDL_DestroySurface(s);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    // the small sky picture (made when the size changes, so it is mutable in the const Render)
    mutable GLuint skyFbo = 0, skyTex = 0;
    mutable int skyW = 0, skyH = 0;
    void MakeSky(int w, int h) const {
        FreeSky();
        skyW = w; skyH = h;
        glGenTextures(1, &skyTex);
        glBindTexture(GL_TEXTURE_2D, skyTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);   // 16 bit: the sun can be brighter than white (glow)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &skyFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, skyFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, skyTex, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    void FreeSky() const {
        if (skyFbo) { glDeleteFramebuffers(1, &skyFbo); skyFbo = 0; }
        if (skyTex) { glDeleteTextures(1, &skyTex); skyTex = 0; }
        skyW = skyH = 0;
    }
    std::mt19937 rng;
    std::vector<Body> bodies;
    float time = 0.0f, journey = 0.0f;
    float fade = 0.0f, fadeTarget = 1.0f;
    float warp = 0.0f;
    float fadeRate = 0.8f;
    float bodyFade = 0.0f, bodiesTarget = 1.0f;
    bool  created = false, ready = false;
    bool  titleHold = false, titleStaged = false;
    float titleClock = 0.0f;   // seconds the title planets have been showing (the black hole's arrival and float)
    bool  sharpHole = true;
    Beat  beat = CALM, lastShow = CALM;
    float beatTimer = 6.0f, lastCross = 30.0f;
    std::vector<Pending> pending;
    int   lastKind = SUN;
    bool  allowHoles = true;
    bool  quiet = false;
    int   nebFrom = 0, nebTo = 0;
    float nebMix = 1.0f, nebTimer = 40.0f, nebSeed = 0.0f;
    bool  cometOn = false;
    float cometTimer = 15.0f;
    Vec3  cometPos = Vec3(0.0f, 0.0f, 0.0f), cometDir = Vec3(-1.0f, 0.0f, 0.0f);
public:
    float aspectGuess = 16.0f / 9.0f;   // set from the scene, so new bodies start just off the right edge
};
