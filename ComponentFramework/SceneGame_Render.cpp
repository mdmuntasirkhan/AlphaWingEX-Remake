// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: drawing (background, 3D, ImGui).

#include "SceneGameShared.h"
#include "ShipCatalog.h"

// RenderBackground — pure OpenGL nebula drawn before 3D so it can't tint game objects
void SceneGame::RenderBackground() {
    gpuTimer.Mark(0, "Sky (planets, nebula)");
    // The whole game picture is drawn into the lens first (IntroPost). It is put on the screen at the end of Render(),
    // with the glow, the grain and the shake. Everything below draws into it as before.
    if (postReady && look.on) {
        GLint v[4];
        glGetIntegerv(GL_VIEWPORT, v);
        // pixel art: the off-screen picture is smaller than the screen (a third, with pixel size 3)
        const bool pixelGrid = look.style == 1 || look.style == 2;   // pixel and amber both draw the world small
        // ASCII draws the world at half size: the letters hide the detail anyway, and it is 4 times less work
        const float scale = pixelGrid ? 1.0f / (float)std::max(1, look.pixelSize) : (look.style == 3 ? 0.5f : Gfx::RenderScale());
        post.Begin(v[0], v[1], v[2], v[3], scale);
    }

    // Clear to black
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // The death rewind: the tape (the last seconds, backwards) is the whole picture, the pieces of the ship go on top in Render
    if (deathRewind.ShowsTape()) {
        rewindTape.Draw(deathRewind.TapeBack(), deathRewind.Smear(), deathRewind.Look(), 1.0f, 0.0f, 0.0f);
        return;
    }

    // Query actual viewport so this isn't hardcoded to 1920x1080
    GLint vp[4];
    glGetIntegerv(GL_VIEWPORT, vp);
    int W = vp[2], H = vp[3];

    // The sky: the space journey (random planets, a black hole, comets, the nebula) during the game.
    // The old blue nebula band stays for the title, or when the journey shader is missing.
    const bool skyByJourney = journeyReady && !shopWarp;   // the title shows the journey too (one space for the whole game)
    // the sky is soft, so it is drawn at half size and stretched (the pixel looks are already small: full size there)
    const bool pixelLook = postReady && look.on && (look.style == 1 || look.style == 2);
    // the slow part of the sky is drawn at about a third of the screen size in every look (the target is full size in Smooth,
    // half in ASCII, a third in the pixel looks), the stars and dust stay sharp
    const float skyScale = std::min(1.0f, (pixelLook ? 1.0f : ((postReady && look.on && look.style == 3) ? 0.67f : 0.34f)) * Gfx::SkyFactor());
    journey.SetSharpHole(SaveData::current.skyDetail >= 2);   // Sky High or Ultra: the sharp black hole
    if (skyByJourney) journey.Render(player->GetPosition().y, (float)W / (float)std::max(1, H), skyScale);
    // the first moments of the flight back: the tape's last picture fades out over the live sky
    if (deathRewind.FlightBlend() > 0.01f)
        rewindTape.Draw(rewindTape.Length(), 2.8f, 1.0f, 1.0f, 0.0f, 0.0f, deathRewind.FlightBlend());
    if (!skyByJourney) {
        // Nebula occupies the top 33% of screen.
        // GL y=0 is at bottom, so top-33% maps to GL y = H*0.67 .. H
        int solidBottom = (int)(H * 0.85f); // top 15%: solid blue
        int gradBottom  = (int)(H * 0.67f); // top 33%: gradient starts here

        glEnable(GL_SCISSOR_TEST);

        // Solid blue band (top 15%)
        glScissor(0, solidBottom, W, H - solidBottom);
        glClearColor(10.f/255.f, 30.f/255.f, 120.f/255.f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Gradient band (15%–33%): black at bottom, blue at top
        int gradH = solidBottom - gradBottom;
        const int steps = 24;
        for (int i = 0; i < steps; i++) {
            int y0 = gradBottom + (i * gradH) / steps;
            int y1 = gradBottom + ((i + 1) * gradH) / steps;
            float t = (float)i / (steps - 1); // 0=transparent(bottom), 1=solid(top)
            glScissor(0, y0, W, y1 - y0);
            glClearColor(10.f/255.f * t, 30.f/255.f * t, 120.f/255.f * t, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }

    }

    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // The gate and the arena floor are drawn over the nebula and still behind all the 3D objects
    if (!environment->IsWarpActive()) {
        if (bossEncounter->IsArenaVisible()) bossArena->RenderBackground();
        if (bossEncounter->IsGateVisible()) bossEncounter->GetGate().RenderBackground();   // the hull goes on top of the floor
    }
}

// Render
void SceneGame::Render() const {
    bool anyWarp = environment->IsWarpActive();
    gpuTimer.Mark(1, "3D world (ship, enemies, particles)");
    const bool tapeOn = deathRewind.ShowsTape();   // the death rewind: the tape is the world, only the pieces are drawn on it

    glEnable(GL_DEPTH_TEST);
    glClear(GL_DEPTH_BUFFER_BIT); // color already set by RenderBackground

    // The title shot: nebula and star streaks first, behind everything
    if (TitleOn()) titleShot->RenderWorld();

    if (drawInWireMode) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    else                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    glUseProgram(shader->GetProgram());

    glUniform3f(shader->GetUniformID("lightPos"), 0.0f, 50.0f, GameConst::kCameraZ);
    glUniform3f(shader->GetUniformID("viewPos"),  0.0f,  0.0f, GameConst::kCameraZ);

    // The rewind tape: what is around the ship, right before the ship (and the missiles under it) are drawn (RewindTape.h)
    if (tapeDue && !TitleOn()) {
        const Vec3 p = player->GetPosition();
        float r[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
        for (int i = 0; i < 4; i++) {
            const Vec4 c = projectionMatrix * viewMatrix * Vec4(p.x + ((i & 1) ? 1.3f : -1.3f), p.y + ((i & 2) ? 1.0f : -1.0f), p.z, 1.0f);
            if (std::fabs(c.w) < 1e-5f) continue;
            r[0] = std::min(r[0], c.x / c.w); r[1] = std::min(r[1], c.y / c.w);
            r[2] = std::max(r[2], c.x / c.w); r[3] = std::max(r[3], c.y / c.w);
        }
        rewindTape.CapturePatch(r);
    }
    // The missiles under the ship go first, so the shield glow of the player draws over them
    if (!TitleOn() && !deathRewind.Active() && !endCredits.Active()) missileDock.Render(shader, projectionMatrix, viewMatrix);   // (they go with the ship when it breaks)

    // Player always visible during any warp
    player->SetPixelArt(postReady && look.on && (look.style == 1 || look.style == 2));   // the pixel looks need the bigger shield hexagons
    {   // which ship flies: the equipped one, or in the title the one looked at in the Hangar (ShipCatalog.h)
        const int preview = TitleOn() ? titleShot->PreviewShip() : -1;
        player->SetShipModel(preview >= 0 ? preview : Ships::Equipped());
    }
    if (deathRewind.ShowsPieces() && !TitleOn()) DrawRewindShip();   // the ship in pieces (the death rewind)
    else player->Render(shader, projectionMatrix, viewMatrix);

    // The satellite the ship is chasing in the title (the real lost-shard beacon is drawn further down)
    if (TitleOn()) titleShot->RenderBeacon(shader, projectionMatrix, viewMatrix);

    // Enemies, bullets and level geometry hidden during any warp (and during the title)
    if (!anyWarp && !TitleOn() && !tapeOn && !endCredits.Active()) {
        glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 0.0f, 1.0f);
        bullet->Render(shader, projectionMatrix, viewMatrix);

        levelDirector->Render(shader, projectionMatrix, viewMatrix);
        asteroid->Render(shader, projectionMatrix, viewMatrix);
        bot01->Render(shader, projectionMatrix, viewMatrix);
        bot03->Render(shader, projectionMatrix, viewMatrix);
        bot02->Render(shader, projectionMatrix, viewMatrix);
        if (bossSpider) bossSpider->Render(shader, projectionMatrix, viewMatrix);
        if (bossBullets) bossBullets->Render(shader, projectionMatrix, viewMatrix);
    }

    // Power cells: cyan hex chips with a glowing middle, turning like coins (PowerCells.h). Their arcs are drawn with the enemy shots.
    if (!tapeOn && !endCredits.Active()) powerCells.Render(shader, projectionMatrix, viewMatrix, player->GetPosition(), shotTime);

    // Shard beacon — satellite marker at death position (manages its own GL state)
    if (!tapeOn && !endCredits.Active()) shardBeacon->Render(shader, projectionMatrix, viewMatrix);

    // The particles (explosions, sparks, shard twinkles): glowing dots on top of the world
    if (!tapeOn) {
        GLint v[4];
        glGetIntegerv(GL_VIEWPORT, v);
        particles.brightness = look.particles;
        particles.amount     = Gfx::ParticleAmount();
        particles.Render(projectionMatrix, viewMatrix, (float)v[3]);
    }

    // The enemy bullets go last in the world, on top of everything (you must always see them). The lens comes after,
    // so every look shows them its own way.
    if (!anyWarp && !TitleOn() && !tapeOn && !endCredits.Active())
    {
        // the arcs that lock power cells to the ship use the same lightning as the sparks
        powerCells.GetArcs(player->GetPosition(), cellLinks, shotTime);
        cellArcs.clear();
        for (const PowerCells::Arc& a : cellLinks)
            cellArcs.push_back({ a.a, a.b, 0.55f, 0.92f, 1.0f, a.strength, a.seed });
        if (shardBeacon->IsActive() && shardBeacon->GetLink() > 0.02f)   // the lost-cell beacon's magnetic arc
            cellArcs.push_back({ shardBeacon->GetPosition(), player->GetPosition(), 0.55f, 0.92f, 1.0f, shardBeacon->GetLink(),
                                 std::fmod(std::floor(shotTime * 20.0f) * 0.37f, 1.0f) });
        shotRenderer.Render(enemyShots, projectionMatrix, viewMatrix, player->GetPosition(), shotTime,
                            SaveData::current.glowQuality == 0 ? 0.5f : 1.0f,
                            timeScale * shieldTimeScale,   // slow motion shortens the trails
                            &cellArcs);
    }

    // The rewind tape: the whole world, without the HUD (the lens and the HUD come after)
    if (tapeDue && !TitleOn()) rewindTape.CaptureFrame(player->GetPosition());

    // The lens: the picture goes onto the real screen with the glow, grain, dark edges and the shake.
    // The HUD (the ships, numbers, rings) is drawn after this, so it does not shake or blur.
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);        // the wire mode (debug) must not reach the lens or the HUD
    gpuTimer.Mark(2, "Lens (glow, look, letters)");
    if (postReady && look.on) {
        IntroPost::Params p;
        p.glow           = look.glow;
        p.glowPasses     = Gfx::GlowPasses();
        p.bloomThreshold = look.threshold;
        p.grain          = look.grain;
        p.vignette       = look.vignette;
        p.fringe         = std::max(look.fringe, 0.004f * deathRewind.Look());   // the rewind look splits the colors a little
        p.time           = lookTime;
        p.shakeX         = shakeX;
        p.shakeY         = shakeY;
        p.zoom           = 0.0f;     // no zoom: the HUD rings are drawn for the normal picture, a zoom would move the ship away from them
        // the death's camera push (no HUD then): the lens zooms toward the ship. The read point is 0.5 + (uv - 0.5) * (1 - zoom) + shake,
        // so a zoom of 1 - 1/Z with this shift keeps the ship's point where it is and makes everything Z times bigger around it.
        if (deathRewind.Zoom() > 1.0001f) {
            const float k = 1.0f - 1.0f / deathRewind.Zoom();
            p.zoom    = k;
            p.shakeX += rewindZoomNdc[0] * 0.5f * k;
            p.shakeY += rewindZoomNdc[1] * 0.5f * k;
        }
        p.pixel          = (look.style == 1 || look.style == 2) ? 1.0f : 0.0f;
        p.colorSteps     = look.style == 1 ? look.colorSteps : 0.0f;
        p.dither         = look.dither;
        p.amber          = look.style == 2 ? 1.0f : 0.0f;
        p.ascii          = look.style == 3 ? 1.0f : 0.0f;
        p.asciiSize      = (float)look.asciiSize;
        p.asciiEdge      = look.asciiEdge;
        p.asciiWind      = look.asciiWind;
        post.End(p);
    }
    gpuTimer.Mark(3, "HUD meshes, old stars");
    glUseProgram(shader->GetProgram());

    // The top-left pictures (lives, shard, satellite) are real game meshes, on top of everything in the 3D world
    if (!TitleOn() && !environment->IsFullWarp() && !deathRewind.Active() && !endCredits.Active())
        hudRenderer->RenderCounterMeshes(shader, powerCells.BodyMesh(), powerCells.CoreMesh(), hudAssemble.Get(HudAssemble::COUNTERS), (float)ImGui::GetTime());

    glUseProgram(0);

    // The arena floor covers the stars, so only the open space above and below it shows them
    if (bossArena && bossEncounter->IsArenaVisible() && !anyWarp) {
        float maskTop, maskBottom, maskLeft, maskRight;
        bossArena->GetStarMask(maskTop, maskBottom, maskLeft, maskRight);
        environment->SetStarMask(maskTop, maskBottom, maskLeft, maskRight);

        // the corridor hull covers the whole height of the screen
        if (bossEncounter->IsGateVisible()) {
            bossEncounter->GetGate().GetStarMask(maskTop, maskBottom, maskLeft, maskRight);
            environment->SetStarMask2(maskTop, maskBottom, maskLeft, maskRight);
        }
    }
    else {
        environment->SetStarMask(0.0f, 0.0f);
    }

    // Stars — ImGui draws these on top of 3D (fine; they're small background dots)
    // The title has its own 3D stars, the normal ones take over near the end of the title move
    // During the game the journey has its own stars, so the old dots only show in the warp (the streaks)
    // the old 2D stars and streaks only for the Q warp (the shop) or when the journey shader is missing
    const bool oldStars = !journeyReady || shopWarp;
    if ((!TitleOn() || titleShot->Show2DStars()) && oldStars) environment->Render();
    gpuTimer.Mark(4, "end");
    gpuTimer.EndFrame();
}

// F8: the look tuner. Move the sliders while playing, then send the numbers so they become the defaults.
void SceneGame::DrawLookTuner() {
    ImGui::SetNextWindowPos(ImVec2(20.0f, 120.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Look and speed (F8)", &showLookTuner)) { ImGui::End(); return; }
    ImGui::Checkbox("Lens on (glow, grain, shake)", &look.on);
    ImGui::SliderFloat("Glow", &look.glow, 0.0f, 3.0f);
    ImGui::SliderFloat("Glow threshold", &look.threshold, 0.0f, 1.5f);
    ImGui::SliderFloat("Grain", &look.grain, 0.0f, 0.15f);
    ImGui::SliderFloat("Dark edges", &look.vignette, 0.0f, 1.0f);
    ImGui::SliderFloat("Color fringe", &look.fringe, 0.0f, 0.01f, "%.4f");
    ImGui::Separator();
    ImGui::Text("Look (P):");
    ImGui::SameLine(); if (ImGui::RadioButton("Smooth", look.style == 0)) look.style = 0;
    ImGui::SameLine(); if (ImGui::RadioButton("Pixel",  look.style == 1)) look.style = 1;
    ImGui::SameLine(); if (ImGui::RadioButton("Amber",  look.style == 2)) look.style = 2;
    ImGui::SameLine(); if (ImGui::RadioButton("ASCII",  look.style == 3)) look.style = 3;
    ImGui::SliderInt("Pixel size", &look.pixelSize, 2, 6);
    ImGui::SliderFloat("Color shades", &look.colorSteps, 0.0f, 16.0f, "%.0f");
    ImGui::SliderFloat("Dither", &look.dither, 0.0f, 1.0f);
    ImGui::SliderInt("ASCII letter size", &look.asciiSize, 1, 4);   // whole steps only, so every letter stays sharp (1 = 6x12, 4 = 24x48)
    ImGui::SliderFloat("Letter outlines", &look.asciiEdge, 0.05f, 0.6f);
    ImGui::SliderFloat("Letter wind", &look.asciiWind, 0.0f, 1.0f);
    ImGui::Separator();
    // Speed: what the graphics card spends its time on. Send me these numbers in Smooth (and the FPS).
    ImGui::Text("Speed:  %.0f FPS   (%.2f ms a frame)", ImGui::GetIO().Framerate, 1000.0f / std::max(1.0f, ImGui::GetIO().Framerate));
    ImGui::Text("Graphics card: %.2f ms in total", gpuTimer.Total());
    for (int i = 0; i < gpuTimer.Parts(); i++)
        ImGui::Text("  %-36s %6.2f ms", gpuTimer.Name(i), gpuTimer.Ms(i));
    if (ImGui::SliderFloat("Render scale (Smooth)", &SaveData::current.renderScale, 0.5f, 1.0f, "%.2f"))
        SaveData::current.gfxPreset = Gfx::MatchPreset(SaveData::current);
    ImGui::Separator();
    ImGui::SliderFloat("Shake", &look.shake, 0.0f, 3.0f);
    ImGui::SliderFloat("Kill pause", &look.hitStop, 0.0f, 3.0f);
    ImGui::SliderFloat("Particles", &look.particles, 0.0f, 3.0f);
    ImGui::Separator();
    if (ImGui::Button("Test explosion")) Boom(Vec3(player->GetPosition().x + 4.0f, player->GetPosition().y, GameConst::kWorldZ), 5);
    ImGui::SameLine();
    if (ImGui::Button("Boss explosion")) Boom(Vec3(player->GetPosition().x + 5.0f, player->GetPosition().y, GameConst::kWorldZ), 40);
    ImGui::Text("Particles alive: %d", particles.Count());
    ImGui::TextWrapped("Send me these numbers when it looks right.");
    ImGui::End();
}

// The look badge: after P is pressed, a small bar at the top shows the three looks with the one that is on lit up.
// It stays 2 seconds, then fades out in half a second.
void SceneGame::DrawLookBadge() {
    const float age = (float)(ImGui::GetTime() - lookBadgeTime);
    if (age < 0.0f || age > 2.5f) return;
    const float alpha = age < 2.0f ? 1.0f : 1.0f - (age - 2.0f) / 0.5f;

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font = Fonts::medium ? Fonts::medium : ImGui::GetFont();
    const float size = font->LegacySize;
    constexpr int kLooks = 4;
    const char* names[kLooks] = { "SMOOTH", "PIXEL", "AMBER", "ASCII" };
    const float gap = size * 1.4f;

    float widths[kLooks], total = 0.0f;
    for (int i = 0; i < kLooks; i++) {
        widths[i] = font->CalcTextSizeA(size, FLT_MAX, 0.0f, names[i]).x;
        total += widths[i] + (i < kLooks - 1 ? gap : 0.0f);
    }
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float padX = size * 0.9f, padY = size * 0.5f;
    const ImVec2 boxMin(screen.x * 0.5f - total * 0.5f - padX, screen.y * 0.08f);
    const ImVec2 boxMax(screen.x * 0.5f + total * 0.5f + padX, boxMin.y + size + padY * 2.0f + size * 0.75f);
    // the badge wears the colors of the look that is on
    const Theme::Palette& pal = Theme::Pal();
    dl->AddRectFilled(boxMin, boxMax, Theme::Fade(pal.bg, alpha));
    dl->AddRect(boxMin, boxMax, Theme::Fade(pal.border, alpha), 0.0f, 0, 2.0f);

    float x = boxMin.x + padX;
    const float y = boxMin.y + padY;
    for (int i = 0; i < kLooks; i++) {
        const bool on = (i == look.style);
        const ImU32 col = on ? Theme::Fade(look.style == 0 ? pal.accent : (look.style == 2 ? pal.border : pal.selBg == 0 ? pal.selText : pal.selBg), alpha)
                             : Theme::Fade(pal.text, alpha * 0.6f);
        dl->AddText(font, size, ImVec2(x, y), col, names[i]);
        if (on) dl->AddRectFilled(ImVec2(x, y + size + 3.0f), ImVec2(x + widths[i], y + size + 6.0f), col);   // a bar under the look that is on
        x += widths[i] + gap;
    }
    const char* hint = "P: change look";
    const float hs = size * 0.6f;
    const float hw = font->CalcTextSizeA(hs, FLT_MAX, 0.0f, hint).x;
    dl->AddText(font, hs, ImVec2(screen.x * 0.5f - hw * 0.5f, y + size + 9.0f), Theme::Fade(pal.hint, alpha), hint);
}

// The LOOK box in the top right corner: always on screen, in the colors of the look that is on.
// It shows the look's name and the key, and clicking it changes the look like P does.
void SceneGame::DrawLookWidget() {
    // The P key in the bottom left corner: a real keyboard key with the name of the look next to it.
    // Holding P (or the mouse button on it) pushes the key down, letting go makes it spring back up, in real time.
    // (the background layer: the pause menu and every other window are drawn over it)
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const Theme::Palette& pal = Theme::Pal();
    const ImGuiIO& io = ImGui::GetIO();
    ImFont* small = Fonts::body ? Fonts::body : ImGui::GetFont();
    ImFont* big   = Fonts::medium ? Fonts::medium : ImGui::GetFont();
    const float smallSize = small->LegacySize, bigSize = big->LegacySize;

    const float cap    = 52.0f;           // the key is a square this big
    const float depth  = 7.0f;            // how tall the side of the key is (how far it can go down)
    const float margin = 22.0f;
    const ImVec2 base(margin, io.DisplaySize.y - margin - cap - depth);   // top left of the key when it is up

    // is the key held? (the real P key, or the mouse button on the key)
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const bool mouseOver = io.MousePos.x >= base.x && io.MousePos.x <= base.x + cap &&
                           io.MousePos.y >= base.y && io.MousePos.y <= base.y + cap + depth;
    const bool held = (keys && keys[SDL_SCANCODE_P]) || (mouseOver && ImGui::IsMouseDown(ImGuiMouseButton_Left));
    if (mouseOver && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) Theme::RequestNextLook();

    // a small spring: goes down fast, comes back up with a tiny bounce
    const float dt = std::min(io.DeltaTime, 0.05f);
    keyVel += ((held ? 1.0f : 0.0f) - keyPress) * 900.0f * dt;
    keyVel *= std::exp(-28.0f * dt);
    keyPress = std::clamp(keyPress + keyVel * dt, -0.15f, 1.0f);
    // the key flashes for a moment after the look changes
    keyFlash = std::max(0.0f, keyFlash - dt * 2.5f);
    if (look.style != keyLastStyle) { if (keyLastStyle >= 0) keyFlash = 1.0f; keyLastStyle = look.style; }

    const float down = std::max(0.0f, keyPress) * (depth - 1.0f);
    const ImVec2 a(base.x, base.y + down), b(base.x + cap, base.y + down + cap);

    // colors from the look that is on, so the key is drawn in each look's own style
    const ImU32 nameCol = look.style == 0 ? pal.accent : (look.style == 2 ? pal.border : (look.style == 1 ? pal.selBg : pal.selText));
    const float lit = std::max(std::max(0.0f, keyPress), keyFlash);
    const ImVec4 up = Theme::V(pal.bg), on = Theme::V(look.style == 0 ? pal.accent : pal.selBg);
    const float m = lit * 0.55f;
    const ImVec4 face(up.x + (on.x - up.x) * m, up.y + (on.y - up.y) * m, up.z + (on.z - up.z) * m, 0.95f);

    // the side of the key (what you see under the cap), then the cap on top
    dl->AddRectFilled(ImVec2(base.x, base.y + depth), ImVec2(base.x + cap, base.y + depth + cap), Theme::Fade(pal.border, 0.45f));
    dl->AddRect(ImVec2(base.x, base.y + depth), ImVec2(base.x + cap, base.y + depth + cap), Theme::Fade(pal.border, 0.6f), 0.0f, 0, 1.5f);
    dl->AddRectFilled(a, b, ImGui::ColorConvertFloat4ToU32(face));
    dl->AddRect(a, b, pal.border, 0.0f, 0, 2.0f);
    dl->AddLine(ImVec2(a.x + 4.0f, a.y + 4.0f), ImVec2(b.x - 4.0f, a.y + 4.0f), Theme::Fade(pal.text, 0.25f * (1.0f - lit)), 1.0f);   // light on the top edge

    // the letter in the middle of the cap
    const char* letter = "P";
    const ImVec2 ls = big->CalcTextSizeA(bigSize, FLT_MAX, 0.0f, letter);
    const ImU32 letterCol = lit > 0.5f ? (look.style == 0 ? pal.bg : pal.selText) : nameCol;
    dl->AddText(big, bigSize, ImVec2(a.x + (cap - ls.x) * 0.5f, a.y + (cap - ls.y) * 0.5f), letterCol, letter);

    // next to the key: LOOK and the name of the look that is on
    const char* name = Theme::Name(look.style);
    const float tx = base.x + cap + 14.0f;
    const float ty = base.y + depth + cap * 0.5f - (smallSize + bigSize + 2.0f) * 0.5f;
    dl->AddText(small, smallSize, ImVec2(tx, ty), pal.hint, look.style == 3 ? "SYS> LOOK" : "LOOK");
    dl->AddText(big, bigSize, ImVec2(tx, ty + smallSize + 2.0f), Theme::Fade(nameCol, 0.75f + 0.25f * keyFlash), name);

    // Show FPS (graphics setting): a small counter in the top right corner, in the look's colors
    if (SaveData::current.showFps) {
        char fps[32];
        snprintf(fps, sizeof(fps), look.style == 3 ? "FPS:%.0f" : "%.0f FPS", io.Framerate);
        const ImVec2 fs = small->CalcTextSizeA(smallSize, FLT_MAX, 0.0f, fps);
        dl->AddText(small, smallSize, ImVec2(io.DisplaySize.x - fs.x - 14.0f, 10.0f), Theme::Fade(nameCol, 0.85f), fps);
    }
}


void SceneGame::DrawStartingUpgradeMenu() {
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float width = std::min(560.0f, screen.x * 0.9f);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f),
                            ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, screen.y * 0.95f));
    Theme::PushWindowStyle();
    ImGui::Begin("##startingupgrade", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar);
    Theme::DecorateWindow();
    Theme::Title("UPGRADE");
    Theme::Hint("CHOOSE ONE STARTING UPGRADE");
    ImGui::Spacing();

    Theme::BeginMenu("startingupgrade");
    for (const UpgradeTree::Upgrade id : startingUpgradeChoices) {
        const std::string label = upgradeTree.getNode(id).name + " (+" +
            std::to_string(kStartingUpgradeLevels) + " Levels)";
        if (Theme::Item(label.c_str()) && choosingStartingUpgrade) {
            upgradeTree.grantFreeLevels(id, kStartingUpgradeLevels, *player);
            SaveData::current.startingUpgrade = static_cast<int>(id);
            choosingStartingUpgrade = false;
            FMOD_manager->PlaySFXEvent(FxUIClick);
            SaveGame();
        }
    }
    Theme::EndMenu();
    Theme::Hint("ENTER CONFIRM");
    ImGui::End();
    Theme::PopWindowStyle();
}

void SceneGame::DrawGui() {
    // a menu or the corner box asked for the next look (the same as pressing P)
    if (const int n = Theme::TakeLookRequests()) { look.style = (look.style + n) % 4; lookBadgeTime = ImGui::GetTime(); }
    Fonts::SetLook(look.style);   // the text follows the look: Exo 2 when Smooth, the pixel font when Pixel or ASCII (and ASCII titles)

    if (upgradeMenuOpen) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
        if (hudRenderer->DrawUpgradeMenu())
            CloseUpgradeMenu();
        return;
        
    }

    if (showLookTuner) DrawLookTuner();
    DrawLookBadge();
    DrawLookWidget();
    // the title shows only the title and the menu: no debug window
    if (showDebugOverlay && !TitleOn()) debugOverlay->Draw();

    // One cursor in the game: the autofocus reticle. The Windows arrow only shows where there is a menu to click
    // (the title menu, the pause menu, the game over screen and the F10 window).
    const bool menuUp = (TitleOn() && titleShot->IsTitle()) || gamePaused || gameOver || showCameraDebug || showLookTuner ||
        choosingStartingUpgrade || deathRewind.IsHolding();
    if (!menuUp) ImGui::SetMouseCursor(ImGuiMouseCursor_None);

    // The end credits after the Spider boss (CreditsRoll.h): no HUD, only the credits over the sky
    if (endCredits.Active()) {
        endCredits.Draw(ImGui::GetIO().DeltaTime);
        return;
    }

    // The controls next to the P key: only in the game (not on the title, in the death rewind or on game over)
    if (!TitleOn() && !deathRewind.Active() && !gameOver) keysWidget.Draw(look.style, gamePaused);   // the keys hide while the pause menu is open

    // The death rewind: no HUD, only the rewind look; RETRY and EXIT once it has stopped before the jump
    if (deathRewind.Active()) {
        const Vec3 sp = TitleOn() ? titleShot->GetShipPos() : rewindShipPos;
        const Vec4 c = projectionMatrix * viewMatrix * Vec4(sp.x, sp.y, sp.z, 1.0f);
        const ImVec2 ds = ImGui::GetIO().DisplaySize;
        const float iw = std::fabs(c.w) > 1e-5f ? 1.0f / c.w : 1.0f;
        const DeathRewind::Choice pick = deathRewind.DrawGui((c.x * iw * 0.5f + 0.5f) * ds.x, (0.5f - c.y * iw * 0.5f) * ds.y);
        if (pick == DeathRewind::Choice::RETRY) {
            titleShot->ResumeFromRewind();   // the jump plays forward into the level (it was put back to its start)
            deathRewind.Finish();
            rewindTape.Clear();
        } else if (pick == DeathRewind::Choice::EXIT) {
            SceneSwitcher::Request(GameScene::GAME);   // back to the title, the same as the Escape menu
        }
        return;
    }

    // The title menu replaces the HUD while the title is on
    if (TitleOn()) {
        const TitleShot::Action act = titleShot->DrawMenu();
        if (act == TitleShot::Action::GAME_STARTED) {
            PrepareStartingUpgrade();   // restore the maximum health before loading the saved health
            ApplySaveToWorld();   // the pilot that was picked (new or loaded) goes onto the world
            EnsureShatter();      // the ship is cut into pieces now, at the start of the flight (not at the first death)
        } else if (act == TitleShot::Action::VOLUMES_CHANGED) {
            ApplyAudioPrefs();
        } else if (act == TitleShot::Action::QUIT) {
            SDL_Event quitEvent{};
            quitEvent.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&quitEvent);
        }
        return;
    }

    if (choosingStartingUpgrade && enableStartingUpgradeMenu) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
        DrawStartingUpgradeMenu();
        return;
    }


    // Camera Debug
    if (showCameraDebug && !TitleOn()) {
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 20.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(0.88f);
        ImGui::Begin("##camdbg", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize   |
            ImGuiWindowFlags_NoMove     | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_AlwaysAutoResize);

        ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "CAMERA DEBUG  [F10]");
        ImGui::Separator();

        bool changed = ImGui::SliderFloat("FOV", &debugCameraFOV, 25.0f, 75.0f, "%.1f deg");

        // Preset buttons
        ImGui::Spacing();
        static const char*  presetLabels[] = { "30deg", "40deg", "48deg", "50deg", "60deg", "70deg" };
        static const float  presetFOVs[]   = {  30.0f,   40.0f,   48.0f,   50.0f,   60.0f,   70.0f };
        for (int i = 0; i < 6; i++) {
            if (ImGui::Button(presetLabels[i])) { debugCameraFOV = presetFOVs[i]; changed = true; }
            ImGui::SameLine();
        }
        ImGui::NewLine();

        // Show derived camera Z
        float halfFov  = debugCameraFOV * GameConst::kPi / 180.0f * 0.5f;
        float dist     = 7.0f / tanf(halfFov);
        float camZ     = GameConst::kWorldZ + dist;
        ImGui::TextDisabled("Camera Z: %.2f   Dist to objects: %.2f", camZ, dist);

        hudRenderer->DrawUpgradeDebug();

        // Dev key reference — collapsed by default, click to expand
        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::CollapsingHeader("DEV KEYS")) {
            ImGui::TextDisabled("F1   SceneSTG (placeholder)");
            ImGui::TextDisabled("F2   SceneJA  (Jacky test scene)");
            ImGui::TextDisabled("F3   SceneGame (skip title)");
            ImGui::TextDisabled("F5   Spider boss test scene");
            ImGui::TextDisabled("F6   Start boss section / skip the gate");
            ImGui::TextDisabled("F7   Kill the spider boss");
            ImGui::TextDisabled("F9   Debug overlay  (Minimal / Detailed)");
            ImGui::TextDisabled("F10  This window");
            ImGui::TextDisabled("Q    Hold 3s — trigger full warp and open upgrade shop");
            ImGui::TextDisabled("F12  Wireframe toggle");
        }

        ImGui::End();

        // Apply live — rebuild matrices whenever slider or button changed
        if (changed) {
            viewMatrix       = MMath::lookAt(Vec3(0.0f, 0.0f, camZ), Vec3(0.0f, 0.0f, -1.0f), Vec3(0.0f, 1.0f, 0.0f));
            projectionMatrix = MMath::perspective(debugCameraFOV, currentAspect, 0.1f, 100.0f);
            glUseProgram(shader->GetProgram());
            glUniform3f(shader->GetUniformID("viewPos"), 0.0f, 0.0f, camZ);
        }
    }

    if (environment->IsFullWarp()) return;       // hide all HUD during cinematic warp
    hudRenderer->SetCamera(viewMatrix, projectionMatrix);   // the ring must use this frame's camera (full screen and resize change it)

    // The pieces around the ship form at the start of the level (HudAssemble.h): they are drawn as always,
    // then everything that was just added to the draw list is squeezed into the ship and grows out by how far the piece is.
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    const int ringStart = bg->VtxBuffer.Size;
    hudRenderer->DrawSurroundingBars();                     // health and shield bars
    const int healthEnd = hudRenderer->GetHealthEndVertex();    // the health bar is first, the shield bar comes after it
    float sx = 0.0f, sy = 0.0f, srx = 0.0f, sry = 0.0f;
    const bool haveShield = hudRenderer->GetShieldEllipse(sx, sy, srx, sry);
    if (!gameOver && haveShield)
        shieldFx.Draw(bg, ImVec2(sx, sy), srx, sry);        // electricity around the shield
    // Bot03's electric shield, the same electricity as the player's (only while its shield is up)
    if (!environment->IsWarpActive() && !TitleOn()) {
        bot01->DrawShieldFx(ImGui::GetBackgroundDrawList(), projectionMatrix, viewMatrix);
        bot03->DrawShieldFx(ImGui::GetBackgroundDrawList(), projectionMatrix, viewMatrix);
    }
    if (haveShield && healthEnd >= ringStart) {
        // Two pieces, each grows out of the ship on its own: the health bar (first in the list), then the shield bar with its electricity (the rest)
        HudAssemble::Fly(bg, ringStart, hudAssemble.Get(HudAssemble::HEALTH), ImVec2(sx, sy), healthEnd);
        HudAssemble::Fly(bg, healthEnd, hudAssemble.Get(HudAssemble::SHIELD), ImVec2(sx, sy));
    }
    hudRenderer->DrawHUD();                                 // the level timer
    {
        // the number counts a cell only when its little copy lands on the counter, so it rolls up as they arrive
        int inFlight = 0;
        for (const CellFlyer& f : cellFlyers) inFlight += f.value;
        hudRenderer->SetCellCounter(shardCount - inFlight, cellCounterPop);
    }
    hudRenderer->DrawCounters(hudAssemble.Get(HudAssemble::COUNTERS));   // power cells, and the lost ones (the lives are 3D ships, drawn in Render)
    if (!gameOver) DrawCellFlyers(bg);
    if (!gamePaused && !gameOver && !shopWarp)
        targeting->Draw(ImGui::GetBackgroundDrawList(), projectionMatrix, viewMatrix);
    if (!gameOver) {
        const int heatStart = bg->VtxBuffer.Size;
        if (haveShield)
            coreHeat.DrawTraceUnder(bg, ImVec2(sx, sy), sry);   // under the bars, close to the ship
        else
            coreHeat.DrawTrace(bg);                             // no ship position: the old corner
        coreHeat.DrawOverlay(bg);
        HudAssemble::Fly(bg, heatStart, hudAssemble.Get(HudAssemble::HEAT), haveShield ? ImVec2(sx, sy) : ImGui::GetMainViewport()->GetCenter());
    }
    if (bossSpider && bossSpider->IsOnScreen()) {
        hudRenderer->DrawBossBar("SPIDER BOSS", bossSpider->GetHealthFraction(), bossSpider->GetHealthTrailFraction(),
            BossSpider::kPhase2At, BossSpider::kPhase3At);
    }

    // The dash: a red lane and a WARNING at the top while the boss gets ready
    float laneY, laneX, laneStrength;
    if (bossSpider && bossSpider->GetDashLane(laneY, laneX, laneStrength)) {
        hudRenderer->DrawDashLane(laneY, laneX, BossSpider::kDashLaneHalf, laneStrength);
        hudRenderer->DrawAttackWarning("SPIDER BOSS DASH INCOMING", bossSpider->GetDashWarningTime());
    }

    // The big WARNING, after the corridor, right before the boss arrives
    if (bossEncounter->GetStage() == BossEncounter::Stage::WARNING) {
        hudRenderer->DrawBossWarning(bossEncounter->GetWarningTime());
    }

    hudRenderer->DrawPauseMenu();
    hudRenderer->DrawGameOver();

    // The fade and the banner go last, so they cover everything
    hudRenderer->DrawFade(bossEncounter->GetFade());
    hudRenderer->DrawBanner("SPIDER BOSS DEFEATED", "CHECKPOINT", bossEncounter->GetBannerAlpha());
}

// The collected power cells flying from the ship to the counter on the HUD (small cyan hexes on a curve, a short trail).
// The number on the counter only counts a cell when it lands (SetCellCounter), so it rolls up as they arrive.
void SceneGame::DrawCellFlyers(ImDrawList* dl) const {
    if (cellFlyers.empty()) return;
    const ImGuiIO& io = ImGui::GetIO();
    float ex = 0.0f, ey = 0.0f;
    hudRenderer->GetCellIconPos(ex, ey);
    const float S = io.DisplaySize.y / 1080.0f;
    auto toScreen = [&](const Vec3& w) {
        const Vec4 c = projectionMatrix * viewMatrix * Vec4(w.x, w.y, w.z, 1.0f);
        const float iw = (std::fabs(c.w) > 1e-5f) ? 1.0f / c.w : 1.0f;
        return ImVec2((c.x * iw * 0.5f + 0.5f) * io.DisplaySize.x, (0.5f - c.y * iw * 0.5f) * io.DisplaySize.y);
    };
    auto hex = [&](ImVec2 at, float r, ImU32 col) {
        ImVec2 pts[6];
        for (int k = 0; k < 6; k++) {
            const float a = 0.5236f + 1.0472f * (float)k;
            pts[k] = ImVec2(at.x + r * cosf(a), at.y + r * sinf(a));
        }
        dl->AddConvexPolyFilled(pts, 6, col);
    };
    for (const CellFlyer& f : cellFlyers) {
        if (f.t < 0.0f) continue;                                                // still waiting its turn
        const ImVec2 s = toScreen(f.from);
        const ImVec2 mid((s.x + ex) * 0.5f, std::min(s.y, ey) - 120.0f * S);   // it arcs up on its way
        auto at = [&](float t) {
            const float e = t * t;                                               // starts slow, lands fast
            const float a = (1.0f - e) * (1.0f - e), b = 2.0f * (1.0f - e) * e, c = e * e;
            return ImVec2(a * s.x + b * mid.x + c * ex, a * s.y + b * mid.y + c * ey);
        };
        const float r = (f.value > 1 ? 9.0f : 6.0f) * S;
        for (int k = 3; k >= 1; k--) {                                           // the trail
            const float tt = std::max(0.0f, f.t - 0.05f * (float)k);
            hex(at(tt), r * (1.0f - 0.18f * (float)k), IM_COL32(40, 190, 255, 120 - 30 * k));
        }
        hex(at(f.t), r, IM_COL32(150, 240, 255, 255));
    }
}

// The death rewind: the ship in pieces, at rewindShipPos (the pieces fly apart, then come home one by one), and their outlines
void SceneGame::DrawRewindShip() const {
    float home[ShipShatter::kPieces], light[ShipShatter::kPieces];
    deathRewind.Pieces(shipShatter, home, light);
    const Matrix4 base = MMath::translate(rewindShipPos);
    const float explode = deathRewind.Explode(), tumble = deathRewind.Tumble();
    glUseProgram(shader->GetProgram());
    glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
    glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);
    shipShatter.Draw(shader, base, explode, tumble, home, deathRewind.ShipGlow(), lookTime);
    shipShatter.DrawEdges(projectionMatrix, viewMatrix, base, explode, tumble, home, light);
}
