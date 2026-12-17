#include "SceneLogos.h"
#include "SpaceJourney.h"   // the one space goes on, dim, behind the logos
#include "SceneSwitcher.h"
#include "Fonts.h"
#include "imgui.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <cstdio>
#include <cctype>

namespace {

float Smooth(float x) { x = std::max(0.0f, std::min(1.0f, x)); return x * x * (3.0f - 2.0f * x); }

// A line of text, centered on x. Returns nothing, the caller moves y.
void CenterText(ImDrawList* dl, ImFont* font, float size, float cx, float y, const char* text, ImU32 col) {
    const ImVec2 sz = font->CalcTextSizeA(size, 100000.0f, 0.0f, text);
    dl->AddText(font, size, ImVec2(cx - sz.x * 0.5f, y), col, text);
}

ImU32 Col(int r, int g, int b, float alpha) {
    return IM_COL32(r, g, b, (int)(255.0f * std::max(0.0f, std::min(1.0f, alpha))));
}

}  // namespace

constexpr float SceneLogos::kPageSeconds[SceneLogos::PAGE_COUNT];

SceneLogos::SceneLogos() {}

SceneLogos::~SceneLogos() {}

bool SceneLogos::LoadLogo(Logo& logo, const char* path) {
    SDL_Surface* loaded = IMG_Load(path);
    if (!loaded) {
        std::cout << "SceneLogos: could not load " << path << "\n";
        return false;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (!rgba) return false;

    glGenTextures(1, &logo.tex);
    glBindTexture(GL_TEXTURE_2D, logo.tex);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rgba->pitch / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glGenerateMipmap(GL_TEXTURE_2D);                       // smooth when the logo is drawn smaller than the file
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    logo.aspect = (float)rgba->w / (float)rgba->h;
    SDL_DestroySurface(rgba);
    return true;
}

void SceneLogos::FreeLogo(Logo& logo) {
    if (logo.tex) glDeleteTextures(1, &logo.tex);
    logo = Logo();
}

bool SceneLogos::OnCreate() {
    std::cout << "Loading SceneLogos\n";
    // A missing logo only means an empty card, it never stops the game.
    LoadLogo(fmod, "textures/logos/fmod_white.png");
    LoadLogo(ableton, "textures/logos/ableton.png");
    const char* files[6] = {
        "textures/logos/visualstudio.png", "textures/logos/cpp.png", "textures/logos/cmake.png",
        "textures/logos/blender.png", "textures/logos/opengl.png", "textures/logos/sdl.png"
    };
    for (int i = 0; i < 6; i++) LoadLogo(logos[i], files[i]);
    t = 0.0f;
    leaving = false;
    skipping = false;
    skipT = 0.0f;
    if (SpaceJourney::Shared().Ensure()) SpaceJourney::Shared().SetFadeNow(0.0f);   // the intro ended on black: the sky comes up from black
    return true;
}

void SceneLogos::OnDestroy() {
    FreeLogo(fmod);
    FreeLogo(ableton);
    for (int i = 0; i < 6; i++) FreeLogo(logos[i]);
}

float SceneLogos::PageStart(int page) const {
    float s = 0.0f;
    for (int i = 0; i < page; i++) s += kPageSeconds[i] + kGapSeconds;
    return s;
}

// The last page (the notice) does not fade out and has no pause after it: the title is loaded while it is still on the screen,
// and the title fades it out (SceneSwitcher handoff), so the notice blends into the title.
float SceneLogos::TotalSeconds() const {
    return PageStart(PAGE_COUNT - 1) + kPageSeconds[PAGE_COUNT - 1];
}

int SceneLogos::CurrentPage() const {
    int p = 0;
    for (int i = 0; i < PAGE_COUNT; i++) if (t >= PageStart(i)) p = i;
    return p;
}

void SceneLogos::GoToTitle() {
    if (leaving) return;
    leaving = true;
    // The notice has faded to black (and the sky with it), so the title is loaded on a black screen: the short
    // pause while it loads is invisible, and the title comes up from black. No picture is handed over.
    SceneSwitcher::noHandoff = true;
    SceneSwitcher::Request(GameScene::GAME);
}

void SceneLogos::Update(const float deltaTime) {
    const float dt = std::min(deltaTime, 0.1f);
    const bool onNotice = t >= PageStart(PAGE_NOTICE);
    // Hold any key (or a mouse button) on the notice: it runs faster and faster, so the square fills up quickly.
    // Let go and it goes back to its normal pace.
    {
        int count = 0;
        const bool* keys = SDL_GetKeyboardState(&count);
        const bool mouse = SDL_GetMouseState(nullptr, nullptr) != 0;
        // which key: keep the one already shown while it is still held (no flicker with two keys), else the first one down
        int sc = -1;
        if (heldScancode >= 0 && heldScancode < count && keys[heldScancode]) sc = heldScancode;
        for (int i = 0; i < count && sc < 0; i++) if (keys[i]) sc = i;
        if (sc < 0 && mouse) sc = -2;
        const bool down = sc != -1;
        if (sc != heldScancode) {
            heldScancode = sc;
            heldName[0] = 0;
            if (sc == -2) {
                std::snprintf(heldName, sizeof(heldName), "MOUSE");
            } else if (sc >= 0) {
                // SDL's name for the key, made short and in capitals: "Left Shift" -> "L-SHIFT", "Return" -> "ENTER"
                std::string n = SDL_GetScancodeName((SDL_Scancode)sc);
                if (n.rfind("Left ", 0) == 0)  n = "L-" + n.substr(5);
                if (n.rfind("Right ", 0) == 0) n = "R-" + n.substr(6);
                if (n == "Return") n = "Enter";
                if (n == "Escape") n = "Esc";
                for (char& ch : n) ch = (char)std::toupper((unsigned char)ch);
                if (n.empty()) n = "KEY";
                std::snprintf(heldName, sizeof(heldName), "%s", n.c_str());
            }
        }
        holding = onNotice && down && !leaving;
        if (holding) holdBoost = std::min(kMaxHoldBoost, holdBoost + dt * kHoldRampPerSec * (0.3f + 0.15f * holdBoost));   // the longer, the faster
        else         holdBoost = 1.0f;
    }
    t += dt * (onNotice ? holdBoost : 1.0f);
    {   // the space journey keeps drifting behind the logos, dimmed so the logos and the notice stay easy to read
        SpaceJourney& sky = SpaceJourney::Shared();
        if (sky.Ensure()) {
            sky.SetWarp(0.0f);
            sky.SetBodiesVisible(false);
            // the sky fades in dim after the intro, and slowly to black when the notice comes (a calm black reading page;
            // the title then loads on black, so its loading pause cannot be seen, and it rises out of black into the space)
            sky.SetFadeRate(onNotice ? 1.2f : 0.8f);
            sky.SetFadeTarget(onNotice || skipping ? 0.0f : 0.35f);
            sky.Update(std::min(deltaTime, 0.1f), 0.6f);
        }
    }
    if (skipping && !leaving) {
        skipT += std::min(deltaTime, 0.1f);
        if (skipT >= kSkipFadeSeconds) {
            if (skipTarget >= (int)PAGE_COUNT) {   // skipped on the notice: black now, on to the title (it comes up from black)
                SceneSwitcher::noHandoff = true;
                GoToTitle();
            } else {                               // black now: the next page starts from its beginning
                skipping = false;
                skipT = 0.0f;
                t = PageStart(skipTarget);
            }
        }
    }
    if (t >= TotalSeconds() && !skipping) GoToTitle();
}

void SceneLogos::RenderBackground() {
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
    const SpaceJourney& sky = SpaceJourney::Shared();
    if (sky.Ready()) sky.Render(0.0f, (float)vp[2] / (float)std::max(1, vp[3]), 0.34f);
}

void SceneLogos::Render() const {}

void SceneLogos::HandleEvents(const SDL_Event& e) {
    bool pressed = false;
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) pressed = true;
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) pressed = true;
    if (!pressed) return;
    if (t < kNoSkipFmodSeconds) return;       // let the FMOD logo be seen first
    if (skipping || leaving) return;
    if (CurrentPage() == PAGE_NOTICE) return;  // the notice is not skipped with a tap: holding a key fills its square (Update)
    skipTarget = CurrentPage() + 1;           // on the notice this is past the last page: it leads to the title
    skipping = true;                          // fade to black first, then the next page starts (or the title)
}

void SceneLogos::DrawGui() {
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float S = ds.y / 1080.0f;
    const float cx = ds.x * 0.5f;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* fBody  = Fonts::medium ? Fonts::medium : ImGui::GetFont();
    ImFont* fTitle = Fonts::title  ? Fonts::title  : ImGui::GetFont();

    // The scene is replaced in the middle of a frame and its logo pictures are deleted with it, so a frame that leaves must not
    // draw a picture. After a skip the leaving frame is only black.
    if (leaving) {
        dl->AddRectFilled(ImVec2(0.0f, 0.0f), ds, IM_COL32(0, 0, 0, 255));
        return;
    }

    for (int page = 0; page < PAGE_COUNT; page++) {
        const float local = t - PageStart(page);
        const float dur = kPageSeconds[page];
        const bool lastPage = (page == PAGE_COUNT - 1);
        if (local < 0.0f || local > dur) continue;
        // every page fades in and out (the notice too: the screen is black when the title starts loading)
        const float a = std::min(Smooth(local / kFadeSeconds), Smooth((dur - local) / kFadeSeconds));
        if (a <= 0.001f) continue;

        const ImU32 white = Col(235, 242, 255, a);
        const ImU32 soft  = Col(150, 175, 210, a);

        if (page == PAGE_FMOD) {
            const float w = 640.0f * S;
            const float h = w / std::max(0.1f, fmod.aspect);
            const float y = ds.y * 0.36f - h * 0.5f;
            if (fmod.tex) dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)fmod.tex), ImVec2(cx - w * 0.5f, y), ImVec2(cx + w * 0.5f, y + h), ImVec2(0, 0), ImVec2(1, 1), Col(255, 255, 255, a));
            CenterText(dl, fBody, 24.0f * S, cx, y + h + 46.0f * S, "FMOD Studio by Firelight Technologies Pty Ltd", soft);

            // Music line: "Music remixed with" and the Ableton Live logo on a wide light card, smaller than the FMOD logo.
            // Note: Ableton's brand rules ask people not to use their logo. For the school showcase it stays (same decision as the other logos), remove it before a public release.
            const float my = y + h + 150.0f * S;
            CenterText(dl, fBody, 22.0f * S, cx, my, "Music remixed with", soft);
            {
                const float cw = 520.0f * S, ch = 90.0f * S;
                const float cy0 = my + 44.0f * S;
                dl->AddRectFilled(ImVec2(cx - cw * 0.5f, cy0), ImVec2(cx + cw * 0.5f, cy0 + ch), Col(236, 241, 248, a * 0.95f));   // square corners, like the rest of the game
                if (ableton.tex) {
                    const float maxW = cw - 60.0f * S, maxH = ch - 34.0f * S;
                    float aw = maxW, ah = aw / ableton.aspect;
                    if (ah > maxH) { ah = maxH; aw = ah * ableton.aspect; }
                    const float ix = cx - aw * 0.5f, iy = cy0 + (ch - ah) * 0.5f;
                    dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)ableton.tex), ImVec2(ix, iy), ImVec2(ix + aw, iy + ah), ImVec2(0, 0), ImVec2(1, 1), Col(255, 255, 255, a));
                }
            }
        }

        else if (page == PAGE_BUILT_WITH) {
            CenterText(dl, fTitle, 34.0f * S, cx, ds.y * 0.20f, "BUILT WITH", white);
            dl->AddLine(ImVec2(cx - 60.0f * S, ds.y * 0.20f + 58.0f * S), ImVec2(cx + 60.0f * S, ds.y * 0.20f + 58.0f * S), Col(90, 210, 255, a), 1.5f * S);

            // six light cards, so the dark logos (SDL, CMake) can be read on the black screen
            const char* names[6] = { "Visual Studio", "C++", "CMake", "Blender", "OpenGL", "SDL3" };
            const float card = 190.0f * S, gap = 28.0f * S;
            const float rowW = 6.0f * card + 5.0f * gap;
            const float x0 = cx - rowW * 0.5f;
            const float y0 = ds.y * 0.40f;
            for (int i = 0; i < 6; i++) {
                const float x = x0 + i * (card + gap);
                dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + card, y0 + card), Col(236, 241, 248, a * 0.95f));   // square corners, like the rest of the game
                if (logos[i].tex) {
                    const float pad = 30.0f * S;
                    const float maxW = card - 2.0f * pad, maxH = card - 2.0f * pad;
                    float w = maxW, h = w / logos[i].aspect;
                    if (h > maxH) { h = maxH; w = h * logos[i].aspect; }
                    const float ix = x + (card - w) * 0.5f, iy = y0 + (card - h) * 0.5f;
                    dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)logos[i].tex), ImVec2(ix, iy), ImVec2(ix + w, iy + h), ImVec2(0, 0), ImVec2(1, 1), Col(255, 255, 255, a));
                }
                CenterText(dl, fBody, 22.0f * S, x + card * 0.5f, y0 + card + 16.0f * S, names[i], soft);
            }
            CenterText(dl, fBody, 20.0f * S, cx, y0 + card + 90.0f * S, "Also: Dear ImGui and tiny_obj_loader (MIT license), Exo 2 font (SIL Open Font License)", Col(110, 135, 170, a));
        }

        else if (page == PAGE_NOTICE) {
            float y = ds.y * 0.24f;
            CenterText(dl, fTitle, 34.0f * S, cx, y, "NOTICE", white);
            dl->AddLine(ImVec2(cx - 60.0f * S, y + 58.0f * S), ImVec2(cx + 60.0f * S, y + 58.0f * S), Col(90, 210, 255, a), 1.5f * S);
            y += 110.0f * S;
            const float step = 38.0f * S;
            const char* lines[] = {
                "Alpha Wing EX Remake is a student project, made at Humber College for learning.",
                "It is a fan remake of the mobile game Alpha Wing EX.",
                "It is not for sale and it is not made by the original creators.",
                "",
                "All names, logos and trademarks shown belong to their owners.",
                "They are shown only to say what the game was made with.",
                "",
                "This game has flashing lights and fast movement."
            };
            for (const char* line : lines) {
                if (line[0]) CenterText(dl, fBody, 26.0f * S, cx, y, line, white);
                y += step;
            }
            // A square in the bottom right that fills up (clockwise from the top middle) while the notice is on: when it
            // is full, the notice goes. Holding a key fills it faster and faster. The seconds left are in the middle.
            {
                // holding a key shows on the square itself: it lights up, its line gets thicker and its inside glows
                const float push = std::min(1.0f, (holdBoost - 1.0f) / (kMaxHoldBoost - 1.0f));   // 0 = not held, 1 = fastest
                const float side = 84.0f * S, thick = (6.0f + 4.0f * push) * S;
                const ImVec2 c(ds.x - 150.0f * S, ds.y - 190.0f * S);
                const float x0 = c.x - side * 0.5f, y0 = c.y - side * 0.5f, x1 = c.x + side * 0.5f, y1 = c.y + side * 0.5f;
                const float k = std::max(0.0f, std::min(1.0f, local / dur));
                if (holding) dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), Col(90, 210, 255, a * (0.10f + 0.25f * push)));
                dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), holding ? Col(70, 95, 130, a) : Col(45, 55, 75, a), 0.0f, 0, thick);
                // the filled part: walk the edge from the top middle, clockwise, for k of the way round
                const ImVec2 pts[6] = { ImVec2(c.x, y0), ImVec2(x1, y0), ImVec2(x1, y1), ImVec2(x0, y1), ImVec2(x0, y0), ImVec2(c.x, y0) };
                float left = 4.0f * side * k;
                for (int i = 0; i < 5 && left > 0.0f; i++) {
                    const ImVec2 p = pts[i], q = pts[i + 1];
                    const float len = std::fabs(q.x - p.x) + std::fabs(q.y - p.y);
                    const float f = std::min(1.0f, left / len);
                    dl->AddLine(p, ImVec2(p.x + (q.x - p.x) * f, p.y + (q.y - p.y) * f),
                                holding ? Col(150 + (int)(100 * push), 230, 255, a) : Col(90, 210, 255, a), thick);
                    left -= len;
                }
                // the key that is held, in the middle of the square: big for one letter, smaller for longer names so it fits
                if (holding && heldName[0]) {
                    const float maxW = side - 2.0f * thick - 14.0f * S;
                    float ks = (heldName[1] == 0 ? 30.0f : 22.0f) * S;
                    const float w1 = fBody->CalcTextSizeA(ks, 100000.0f, 0.0f, heldName).x;
                    if (w1 > maxW) ks *= maxW / w1;
                    const float kh = fBody->CalcTextSizeA(ks, 100000.0f, 0.0f, heldName).y;
                    CenterText(dl, fBody, ks, c.x, c.y - kh * 0.5f, heldName, Col(235, 245, 255, a));
                }
                const ImU32 hint = holding ? Col(150, 210, 255, a) : Col(110, 125, 150, a);
                CenterText(dl, fBody, 17.0f * S, c.x, y1 + 16.0f * S, "HOLD ANY KEY", hint);
                CenterText(dl, fBody, 17.0f * S, c.x, y1 + 38.0f * S, "TO CONTINUE", hint);
            }
        }

        // small hint, only after the FMOD logo had its time
        if (t >= kNoSkipFmodSeconds && page != PAGE_FMOD && page != PAGE_NOTICE)
            CenterText(dl, fBody, 18.0f * S, cx, ds.y * 0.95f, "Press any key to skip", Col(90, 105, 130, a));
    }

    // a skip fades the whole screen to black quickly
    if (skipping) {
        const float k = std::min(1.0f, skipT / kSkipFadeSeconds);
        dl->AddRectFilled(ImVec2(0.0f, 0.0f), ds, IM_COL32(0, 0, 0, (int)(255.0f * k)));
    }
}
