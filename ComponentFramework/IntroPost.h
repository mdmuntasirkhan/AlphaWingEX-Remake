#pragma once
// IntroPost.h
// A small "camera lens" for the intro scenes. The scene is drawn into an off-screen picture first, then this class
// puts it on the screen with the things a real camera does:
//   - autofocus: the whole picture can be soft (a gaussian blur) and sharpen again
//   - glow: bright thin lines (the Tron lines) bleed light around them
//   - tiny color fringe at the edges, film grain, dark edges (vignette)
//   - fade to black
//
// The engine had no off-screen pictures (framebuffers) before this. Nothing else uses this class, so nothing else changes.
//
// How to use (see SceneIntro.cpp):
//   post.OnCreate();                       once
//   post.Begin(x, y, w, h, scale);         bind the off-screen picture (scale 1.5 = drawn 1.5x bigger, then shrunk = smoother edges)
//   ... draw the scene ...
//   post.End(params);                      blur, glow and put it on the real screen
//   post.OnDestroy();

#include <glew.h>
#include <cmath>
#include <algorithm>
#include <iostream>

namespace IntroGl {

// Compile and link a small shader program from two strings. Returns 0 when it fails (the reason is printed).
inline GLuint BuildProgram(const char* vs, const char* fs, const char* name) {
    GLuint v = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(v, 1, &vs, nullptr);
    glCompileShader(v);
    GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(f, 1, &fs, nullptr);
    glCompileShader(f);

    GLint okV = 0, okF = 0;
    glGetShaderiv(v, GL_COMPILE_STATUS, &okV);
    glGetShaderiv(f, GL_COMPILE_STATUS, &okF);
    if (!okV || !okF) {
        char log[1024] = {};
        glGetShaderInfoLog(okV ? f : v, 1023, nullptr, log);
        std::cout << "Intro shader '" << name << "' did not compile: " << log << "\n";
        glDeleteShader(v);
        glDeleteShader(f);
        return 0;
    }

    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetProgramInfoLog(p, 1023, nullptr, log);
        std::cout << "Intro shader '" << name << "' did not link: " << log << "\n";
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

}  // namespace IntroGl

class IntroPost {
public:
    struct Params {
        float focusSigma = 0.0f;       // softness of the picture, in screen heights (0.007 = 7 pixels on a 1000 pixel tall screen). 0 = sharp
        float glow       = 1.0f;       // strength of the glow around bright lines
        float grain      = 0.06f;      // film grain
        float vignette   = 0.45f;      // dark edges
        float fringe     = 0.0035f;    // color fringe at the edges
        float fade       = 0.0f;       // 0 = normal, 1 = black
        float time       = 0.0f;       // moves the grain
        float bloomThreshold = 0.22f;  // only light brighter than this makes glow
        int   glowPasses = 2;          // graphics setting: 0 = no glow (no blur work at all), 1 = soft (tight blur only), 2 = full
        float shakeX = 0.0f;           // moves the picture (screen shake), in parts of the screen (0.01 = 1 percent)
        float shakeY = 0.0f;
        float zoom   = 0.0f;           // enlarges the picture a little (0.02 = 2 percent), so a shake never shows the edge
        // Pixel art. Begin() must be called with a small scale for this (0.33 = the picture is a third of the screen size).
        float pixel      = 0.0f;       // 0 = smooth (the intro scenes), 1 = big sharp pixels: no smoothing when the picture is blown up
        float colorSteps = 0.0f;       // shades per color (8 = 8 reds x 8 greens x 8 blues, like an old console). 0 = all colors
        float dither     = 0.0f;       // 0..1, a fixed checker pattern between two shades, so faint light (the glass shield) does not vanish
        float amber      = 0.0f;       // 1 = the whole picture in only 4 shades of amber, like an old amber monitor or handheld (pixel art only).
                                       // Strong red, pink and purple things (the enemies and their shots) stay red, so danger still stands out.
        // ASCII art. The picture is turned into letters: each small box of the screen becomes one letter, picked by how bright
        // the box is (. : - = + * % # @), or a line letter (| / _ \) when the box sits on the edge of a shape. Begin() with scale 1.
        float ascii      = 0.0f;       // 0 = off, 1 = on
        float asciiSize  = 1.0f;       // 1 = small letters (6 x 12 screen pixels), 2 = twice as big
        float asciiEdge  = 0.22f;      // how strong an edge must be to get a line letter (lower = more outlines)
        float asciiWind  = 1.0f;       // 0..1, the letters keep moving: waves run through them and specks of space dust blow past
    };

    bool OnCreate() {
        const char* fsVert =
            "#version 450 core\n"
            "out vec2 uv;\n"
            "void main(){\n"
            "  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"   // a triangle that covers the whole screen
            "  uv = p;\n"
            "  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
            "}\n";

        const char* blurFrag =
            "#version 450 core\n"
            "in vec2 uv;\n"
            "out vec4 fragColor;\n"
            "uniform sampler2D src;\n"
            "uniform vec2 stepUV;\n"        // distance between two samples, in picture units
            "uniform float thr;\n"          // only light above this goes in (used for the glow, 0 for the focus blur)
            "void main(){\n"
            "  vec3 sum = vec3(0.0);\n"
            "  float wsum = 0.0;\n"
            "  vec2 dy = vec2(0.0, 1.0 / float(textureSize(src, 0).y));\n"   // the first glow pass reads the big picture: 2 rows (4 with the smoothing),
            "  for (int i = -4; i <= 4; i++) {\n"                              // so thin bright lines between the small rows still glow and do not flicker
            "    float w = exp(-float(i * i) / 8.0);\n"   // a gaussian: the outer taps count less
            "    vec2 q = uv + stepUV * float(i);\n"
            "    vec3 c = thr > 0.0 ? (texture(src, q + dy).rgb + texture(src, q - dy).rgb) * 0.5 : texture(src, q).rgb;\n"
            "    c = max(c - vec3(thr), vec3(0.0));\n"
            "    sum += c * w;\n"
            "    wsum += w;\n"
            "  }\n"
            "  fragColor = vec4(sum / wsum, 1.0);\n"
            "}\n";

        const char* compFrag =
            "#version 450 core\n"
            "in vec2 uv;\n"
            "out vec4 fragColor;\n"
            "uniform sampler2D scene;\n"
            "uniform sampler2D focus;\n"
            "uniform sampler2D bloom;\n"
            "uniform float focusMix;\n"
            "uniform float glow;\n"
            "uniform float grain;\n"
            "uniform float vig;\n"
            "uniform float fringe;\n"
            "uniform float fade;\n"
            "uniform float time;\n"
            "uniform vec2 res;\n"
            "uniform vec2 shake;\n"
            "uniform float zoom;\n"
            "uniform float pixel;\n"
            "uniform float steps;\n"
            "uniform float dither;\n"
            "uniform float amber;\n"
            "uniform vec2 srcRes;\n"        // size of the off-screen picture, in its own pixels
            "uniform float ascii;\n"
            "uniform float asciiSize;\n"
            "uniform float asciiEdge;\n"
            "uniform float asciiWind;\n"
            "uniform sampler2D glyphs;\n"
            "uniform sampler2D cells;\n"     // the ASCII cell pass result (one texel per letter box)   // the letters, side by side, 6 x 12 pixels each (made in MakeGlyphs)
            "const float bayer[16] = float[16](0.0,8.0,2.0,10.0, 12.0,4.0,14.0,6.0, 3.0,11.0,1.0,9.0, 15.0,7.0,13.0,5.0);\n"
            "float hash(vec2 p){ return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }\n"
            "vec3 pic(vec2 p){ vec3 a = texture(scene, p).rgb; return focusMix > 0.0 ? mix(a, texture(focus, p).rgb, focusMix) : a; }\n"
            "float bright(vec3 c){ return max(c.r, max(c.g, c.b)); }\n"
            // the average color of one letter box (9 samples), with a little of the glow so bright things get bigger
            // ASCII: the letter and its color for every box were worked out once per box by the cell pass (cellFrag).
            // Here every screen pixel only reads its box and the letter picture (2 reads instead of about 26).
            "vec3 asciiArt(){\n"
            "  vec2 cellPx = vec2(6.0, 12.0) * asciiSize;\n"            // one letter box, in screen pixels
            "  vec2 fc = uv * res;\n"
            "  vec2 id = floor(fc / cellPx);\n"                          // which letter box this pixel is in
            "  vec4 cellData = texelFetch(cells, ivec2(id), 0);\n"       // rgb = the letter color, a = which letter
            "  int g = int(cellData.a + 0.5);\n"
            "  ivec2 lp = ivec2(mod(fc, cellPx) / asciiSize);\n"         // the pixel inside the letter
            "  float ink = texelFetch(glyphs, ivec2(g * 6 + lp.x, lp.y), 0).r;\n"
            "  vec3 col = ink * cellData.rgb;\n"
            "  vec2 c = (id + 0.5) * cellPx / res - 0.5;\n"
            "  col *= 1.0 - vig * smoothstep(0.35, 1.0, length(c * vec2(res.x / res.y, 1.0)));\n"
            "  return col * (1.0 - fade);\n"
            "}\n"
            "void main(){\n"
            "  if (ascii > 0.5) { fragColor = vec4(clamp(asciiArt(), 0.0, 1.0), 1.0); return; }\n"
            "  vec2 c = uv - 0.5;\n"
            "  vec2 s = 0.5 + c * (1.0 - zoom) + shake;\n"              // where to read the picture (shake and zoom)
            "  vec2 cell = floor(s * srcRes);\n"                         // which big pixel we are in
            "  if (pixel > 0.5) { s = (cell + 0.5) / srcRes; c = s - 0.5; }\n"   // the whole big pixel reads one spot, so it is one flat color
            "  vec2 o = c * fringe * (0.3 + 4.0 * dot(c, c)) * (1.0 - pixel);\n"  // red and blue slide apart toward the edges, like a real lens (not in pixel art)
            "  vec3 col = pic(s);\n"                                     // one read when the color fringe is off (it is, by default)
            "  if (dot(o, o) > 1e-10) { col.r = pic(s + o).r; col.b = pic(s - o).b; }\n"
            "  col += texture(bloom, s).rgb * glow;\n"
            "  float d = length(c * vec2(res.x / res.y, 1.0));\n"
            "  col *= 1.0 - vig * smoothstep(0.35, 1.0, d);\n"
            "  if (pixel < 0.5) col += (hash(uv * res + fract(time) * 91.7) - 0.5) * grain;\n"   // film grain (pixel art has the dither instead)
            "  if (pixel > 0.5 && amber > 0.5) {\n"                      // the amber screen: only how bright a pixel is counts,
            "    ivec2 q = ivec2(mod(cell, 4.0));\n"                     // and it picks one of 4 shades (with the checker pattern between them)
            "    float d = mix(0.5, (bayer[q.y * 4 + q.x] + 0.5) / 16.0, dither);\n"
            "    float L = pow(clamp(dot(col, vec3(0.35, 0.5, 0.15)) * 1.4, 0.0, 1.0), 0.8);\n"
            "    int k = int(clamp(floor(L * 3.0 + d), 0.0, 3.0));\n"
            "    vec3 shade[4] = vec3[4](vec3(0.078, 0.039, 0.016), vec3(0.353, 0.157, 0.024), vec3(0.745, 0.392, 0.078), vec3(1.0, 0.745, 0.314));\n"
            // danger: a strong color between purple and red (the enemy colors), not the orange of rocks and fire
            "    float mx = max(col.r, max(col.g, col.b)), mn = min(col.r, min(col.g, col.b));\n"
            "    float sat = (mx - mn) / max(mx, 0.0001);\n"
            "    float hue = 0.0;\n"
            "    if (mx - mn > 0.0001) {\n"
            "      if (mx == col.r) hue = mod((col.g - col.b) / (mx - mn), 6.0);\n"
            "      else if (mx == col.g) hue = (col.b - col.r) / (mx - mn) + 2.0;\n"
            "      else hue = (col.r - col.g) / (mx - mn) + 4.0;\n"
            "      hue *= 60.0;\n"
            "    }\n"
            "    bool danger = sat > 0.6 && mx > 0.3 && (hue < 10.0 || hue > 260.0);\n"   // bright only, so a faint purple nebula stays amber
            "    col = danger ? (k >= 2 ? vec3(1.0, 0.25, 0.2) : vec3(0.62, 0.08, 0.06)) : shade[k];\n"
            "  } else if (steps > 0.5) {\n"                              // fewer shades: round each color to its step,
            "    ivec2 q = ivec2(mod(cell, 4.0));\n"                     // the checker pattern decides which way the in between shades go
            "    float d = (bayer[q.y * 4 + q.x] + 0.5) / 16.0;\n"
            "    d = mix(0.5, d, dither);\n"
            "    col = floor(clamp(col, 0.0, 1.0) * steps + d) / steps;\n"
            "  }\n"
            "  col *= 1.0 - fade;\n"
            "  fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);\n"
            "}\n";

        // The ASCII cell pass: ONE pixel per letter box. It works out which letter the box gets and its color,
        // so the expensive part (about 26 reads of the picture) runs once per box instead of once per screen pixel.
        const char* cellFrag =
            "#version 450 core\n"
            "out vec4 fragColor;\n"
            "uniform sampler2D scene;\n"
            "uniform sampler2D bloom;\n"
            "uniform float glow;\n"
            "uniform float time;\n"
            "uniform vec2 res;\n"
            "uniform vec2 shake;\n"
            "uniform float zoom;\n"
            "uniform float asciiSize;\n"
            "uniform float asciiEdge;\n"
            "uniform float asciiWind;\n"
            "float hash(vec2 p){ return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }\n"
            "float bright(vec3 c){ return max(c.r, max(c.g, c.b)); }\n"
            "vec3 box9(vec2 p, vec2 b){ vec3 a = vec3(0.0); for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) a += texture(scene, p + vec2(i, j) * b * 0.33).rgb; return a / 9.0 + texture(bloom, p).rgb * glow * 0.5; }\n"
            "float box4(vec2 p, vec2 b){ return bright(texture(scene, p + b * vec2(-0.25, -0.25)).rgb + texture(scene, p + b * vec2(0.25, -0.25)).rgb + texture(scene, p + b * vec2(-0.25, 0.25)).rgb + texture(scene, p + b * vec2(0.25, 0.25)).rgb) * 0.25; }\n"
            "void main(){\n"
            "  vec2 cellPx = vec2(6.0, 12.0) * asciiSize;\n"
            "  vec2 id = floor(gl_FragCoord.xy);\n"                     // this pixel IS one letter box
            "  vec2 b  = cellPx / res;\n"
            "  vec2 cc = (id + 0.5) * b;\n"
            "  vec2 s  = 0.5 + (cc - 0.5) * (1.0 - zoom) + shake;\n"
            "  vec3 avg = box9(s, b);\n"
            "  float L = bright(avg);\n"
            "  float gx = box4(s + vec2(b.x, 0.0), b) - box4(s - vec2(b.x, 0.0), b);\n"
            "  float gy = box4(s + vec2(0.0, b.y), b) - box4(s - vec2(0.0, b.y), b);\n"
            "  float t = clamp((L - 0.1) / 0.9, 0.0, 1.0);\n"
            "  float wave = sin(id.x * 0.35 + id.y * 0.18 - time * 4.0) * 0.5 + sin(id.x * 0.11 - id.y * 0.27 - time * 2.3) * 0.5;\n"
            "  float flick = hash(id + floor(time * 7.0)) > 0.93 ? 0.12 : 0.0;\n"
            "  float tw = t + (wave * 0.08 + flick) * asciiWind * step(0.001, t);\n"
            "  int g = int(min(sqrt(clamp(tw, 0.0, 1.0)) * 13.0, 9.0));\n"
            "  if (length(vec2(gx, gy)) > asciiEdge && L > 0.15) {\n"
            "    float a = mod(degrees(atan(gy, gx)) + 180.0, 180.0);\n"
            "    g = 10 + int(mod(a + 22.5, 180.0) / 45.0);\n"
            "  }\n"
            "  vec3 hue = avg / max(L, 0.001);\n"
            "  float k = min(1.0, 0.5 + L * 1.5);\n"
            "  if (g == 0 && asciiWind > 0.0) {\n"
            "    float lane = hash(vec2(id.y, 7.0));\n"
            "    float x = id.x + floor(time * (6.0 + lane * 14.0));\n"
            "    if (hash(vec2(x, id.y)) > 0.996) { g = 1 + int(lane * 2.0); hue = vec3(0.45, 0.55, 0.9); k = 0.55 * asciiWind; }\n"
            "  }\n"
            "  fragColor = vec4(hue * k, float(g));\n"
            "}\n";

        MakeGlyphs();
        blurProg = IntroGl::BuildProgram(fsVert, blurFrag, "blur");
        compProg = IntroGl::BuildProgram(fsVert, compFrag, "composite");
        cellProg = IntroGl::BuildProgram(fsVert, cellFrag, "asciiCells");
        glGenVertexArrays(1, &emptyVao);
        return blurProg != 0 && compProg != 0;
    }

    void OnDestroy() {
        FreeTarget(scene);
        FreeTarget(focusA);
        FreeTarget(focusB);
        FreeTarget(bloomA);
        FreeTarget(bloomB);
        FreeTarget(cells);
        if (cellProg)  { glDeleteProgram(cellProg);          cellProg = 0; }
        if (glyphTex)  { glDeleteTextures(1, &glyphTex);     glyphTex = 0; }
        if (blurProg)  { glDeleteProgram(blurProg);          blurProg = 0; }
        if (compProg)  { glDeleteProgram(compProg);          compProg = 0; }
        if (emptyVao)  { glDeleteVertexArrays(1, &emptyVao); emptyVao = 0; }
    }

    int Width()  const { return scene.w; }
    int Height() const { return scene.h; }

    // Start drawing into the off-screen picture. (x, y, w, h) is the real viewport, scale is how much bigger the picture is drawn.
    void Begin(int x, int y, int w, int h, float scale) {
        vpX = x; vpY = y; vpW = w; vpH = h;
        const int fw = std::max(2, (int)(w * scale));
        const int fh = std::max(2, (int)(h * scale));
        if (fw != scene.w || fh != scene.h) {
            MakeTarget(scene,  fw, fh, true);
            MakeTarget(focusA, fw, fh, false);
            MakeTarget(focusB, fw, fh, false);
            // the glow is soft, so it is worked out on a small picture: never bigger than a quarter of the screen
            // (Smooth was half the screen, 4 times more work for a glow that looks the same)
            const int bw = std::max(2, std::min(fw / 2, w / 4));
            const int bh = std::max(2, std::min(fh / 2, h / 4));
            MakeTarget(bloomA, bw, bh, false);
            MakeTarget(bloomB, bw, bh, false);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, scene.fbo);
        glViewport(0, 0, scene.w, scene.h);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    // Finish: blur, glow and draw the picture onto the real screen.
    void End(const Params& p) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(emptyVao);
        glUseProgram(blurProg);
        glUniform1i(glGetUniformLocation(blurProg, "src"), 0);

        // autofocus blur (full size). The sample spacing is half of the blur size, which makes a smooth gaussian with 9 samples.
        const float sigmaPx = p.focusSigma * (float)scene.h;
        const bool useFocus = sigmaPx > 0.4f;
        if (useFocus) {
            const float step = sigmaPx * 0.5f;
            Blur(scene.tex, focusA, step / (float)scene.w, 0.0f, 0.0f);
            Blur(focusA.tex, focusB, 0.0f, step / (float)scene.h, 0.0f);
        }

        // glow: a tight blur first, then a wide one on top of it
        const float tight = 0.004f * (float)scene.h * 0.5f;
        const float wide  = 0.010f * (float)scene.h * 0.5f;
        if (p.glowPasses >= 1) {
            Blur(scene.tex, bloomA, tight / (float)scene.w, 0.0f, p.bloomThreshold);
            Blur(bloomA.tex, bloomB, 0.0f, tight / (float)scene.h, 0.0f);
        }
        if (p.glowPasses >= 2) {
            Blur(bloomB.tex, bloomA, wide / (float)scene.w, 0.0f, 0.0f);
            Blur(bloomA.tex, bloomB, 0.0f, wide / (float)scene.h, 0.0f);
        }
        const float glowUsed = p.glowPasses <= 0 ? 0.0f : p.glow;   // no glow: the old glow picture is not added

        // ASCII: work out every letter box once (a small picture, one pixel per box)
        const bool doAscii = p.ascii > 0.5f && cellProg != 0;
        if (doAscii) {
            const float size = std::max(1.0f, std::floor(p.asciiSize));
            const int cw = std::max(1, (int)std::ceil(vpW / (6.0f * size)));
            const int ch = std::max(1, (int)std::ceil(vpH / (12.0f * size)));
            if (cw != cells.w || ch != cells.h) {
                MakeTarget(cells, cw, ch, false);
                glBindTexture(GL_TEXTURE_2D, cells.tex);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, cells.fbo);
            glViewport(0, 0, cells.w, cells.h);
            glUseProgram(cellProg);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene.tex);
            glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, bloomB.tex);
            glUniform1i(glGetUniformLocation(cellProg, "scene"), 0);
            glUniform1i(glGetUniformLocation(cellProg, "bloom"), 2);
            glUniform1f(glGetUniformLocation(cellProg, "glow"), glowUsed);
            glUniform1f(glGetUniformLocation(cellProg, "time"), p.time);
            glUniform2f(glGetUniformLocation(cellProg, "res"), (float)vpW, (float)vpH);
            glUniform2f(glGetUniformLocation(cellProg, "shake"), p.shakeX, p.shakeY);
            glUniform1f(glGetUniformLocation(cellProg, "zoom"), p.zoom);
            glUniform1f(glGetUniformLocation(cellProg, "asciiSize"), size);
            glUniform1f(glGetUniformLocation(cellProg, "asciiEdge"), p.asciiEdge);
            glUniform1f(glGetUniformLocation(cellProg, "asciiWind"), p.asciiWind);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // onto the real screen
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(vpX, vpY, vpW, vpH);
        glUseProgram(compProg);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, scene.tex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, useFocus ? focusB.tex : scene.tex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, bloomB.tex);
        glUniform1i(glGetUniformLocation(compProg, "scene"), 0);
        glUniform1i(glGetUniformLocation(compProg, "focus"), 1);
        glUniform1i(glGetUniformLocation(compProg, "bloom"), 2);
        glUniform1f(glGetUniformLocation(compProg, "focusMix"), useFocus ? std::min(1.0f, sigmaPx / 0.8f) : 0.0f);
        glUniform1f(glGetUniformLocation(compProg, "glow"), glowUsed);
        glUniform1f(glGetUniformLocation(compProg, "grain"), p.grain);
        glUniform1f(glGetUniformLocation(compProg, "vig"), p.vignette);
        glUniform1f(glGetUniformLocation(compProg, "fringe"), p.fringe);
        glUniform1f(glGetUniformLocation(compProg, "fade"), p.fade);
        glUniform1f(glGetUniformLocation(compProg, "time"), p.time);
        glUniform2f(glGetUniformLocation(compProg, "res"), (float)vpW, (float)vpH);
        glUniform2f(glGetUniformLocation(compProg, "shake"), p.shakeX, p.shakeY);
        glUniform1f(glGetUniformLocation(compProg, "zoom"), p.zoom);
        glUniform1f(glGetUniformLocation(compProg, "pixel"), p.pixel);
        glUniform1f(glGetUniformLocation(compProg, "steps"), p.colorSteps);
        glUniform1f(glGetUniformLocation(compProg, "dither"), p.dither);
        glUniform1f(glGetUniformLocation(compProg, "amber"), p.amber);
        glUniform2f(glGetUniformLocation(compProg, "srcRes"), (float)scene.w, (float)scene.h);
        glUniform1f(glGetUniformLocation(compProg, "ascii"), p.ascii);
        glUniform1f(glGetUniformLocation(compProg, "asciiSize"), std::max(1.0f, std::floor(p.asciiSize)));
        glUniform1f(glGetUniformLocation(compProg, "asciiEdge"), p.asciiEdge);
        glUniform1f(glGetUniformLocation(compProg, "asciiWind"), p.asciiWind);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, glyphTex);
        glUniform1i(glGetUniformLocation(compProg, "glyphs"), 3);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, cells.tex);
        glUniform1i(glGetUniformLocation(compProg, "cells"), 4);
        if (!doAscii) glUniform1f(glGetUniformLocation(compProg, "ascii"), 0.0f);   // no cell pass, no letters
        // pixel art: blow the small picture up with hard edges (no smoothing between pixels)
        const GLint filter = p.pixel > 0.5f ? GL_NEAREST : GL_LINEAR;
        glActiveTexture(GL_TEXTURE0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (p.pixel > 0.5f) {   // back to smooth, the glow passes read this picture next frame
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }

        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);
        glUseProgram(0);
        glEnable(GL_DEPTH_TEST);   // the engine's default
    }

private:
    struct Target {
        GLuint fbo = 0, tex = 0, depth = 0;
        int w = 0, h = 0;
    };

    Target scene, focusA, focusB, bloomA, bloomB;
    Target cells;          // ASCII: one texel per letter box (the letter and its color)
    GLuint blurProg = 0, compProg = 0, emptyVao = 0;
    GLuint cellProg = 0;
    GLuint glyphTex = 0;   // the ASCII letters

    // The 14 ASCII letters, drawn by hand as tiny 6 x 12 pixel pictures (no font file needed).
    // One number per row, bottom row first, the 6 bits are the 6 pixels (left pixel = 0x20).
    // Order: the brightness ramp " .:-=+*%#@", then the edge letters | \ _ /
    void MakeGlyphs() {
        static const unsigned char rows[14 * 12] = {
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,   // ' '
        0x00,0x00,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,   // '.'
        0x00,0x00,0x0C,0x00,0x00,0x00,0x00,0x0C,0x00,0x00,0x00,0x00,   // ':'
        0x00,0x00,0x00,0x00,0x00,0x1E,0x00,0x00,0x00,0x00,0x00,0x00,   // '-'
        0x00,0x00,0x00,0x1E,0x00,0x00,0x1E,0x00,0x00,0x00,0x00,0x00,   // '='
        0x00,0x00,0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00,0x00,0x00,   // '+'
        0x00,0x00,0x00,0x2D,0x1E,0x3F,0x1E,0x2D,0x00,0x00,0x00,0x00,   // '*'
        0x00,0x00,0x00,0x23,0x13,0x08,0x08,0x04,0x32,0x31,0x00,0x00,   // '%'
        0x00,0x00,0x12,0x3F,0x3F,0x12,0x12,0x3F,0x3F,0x12,0x00,0x00,   // '#'
        0x00,0x00,0x1E,0x20,0x2F,0x2D,0x2B,0x2D,0x21,0x1E,0x00,0x00,   // '@'
        0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,   // '|'
        0x01,0x01,0x03,0x03,0x06,0x06,0x0C,0x0C,0x18,0x18,0x30,0x30,   // '\\'
        0x00,0x00,0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00,0x00,0x00,   // '_'
        0x20,0x20,0x30,0x30,0x18,0x18,0x0C,0x0C,0x06,0x06,0x03,0x03,   // '/'
        };
        unsigned char pixels[14 * 6 * 12];
        for (int g = 0; g < 14; g++)
            for (int y = 0; y < 12; y++)
                for (int x = 0; x < 6; x++)
                    pixels[y * 84 + g * 6 + x] = (rows[g * 12 + y] & (0x20 >> x)) ? 255 : 0;
        glGenTextures(1, &glyphTex);
        glBindTexture(GL_TEXTURE_2D, glyphTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 84, 12, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    int vpX = 0, vpY = 0, vpW = 1, vpH = 1;

    void Blur(GLuint srcTex, const Target& dst, float sx, float sy, float thr) {
        glBindFramebuffer(GL_FRAMEBUFFER, dst.fbo);
        glViewport(0, 0, dst.w, dst.h);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, srcTex);
        glUniform2f(glGetUniformLocation(blurProg, "stepUV"), sx, sy);
        glUniform1f(glGetUniformLocation(blurProg, "thr"), thr);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    static void FreeTarget(Target& t) {
        if (t.fbo)   glDeleteFramebuffers(1, &t.fbo);
        if (t.tex)   glDeleteTextures(1, &t.tex);
        if (t.depth) glDeleteRenderbuffers(1, &t.depth);
        t = Target();
    }

    static void MakeTarget(Target& t, int w, int h, bool withDepth) {
        FreeTarget(t);
        t.w = w;
        t.h = h;
        glGenTextures(1, &t.tex);
        glBindTexture(GL_TEXTURE_2D, t.tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);   // 16 bit, so light can go brighter than white (glow)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &t.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
        if (withDepth) {
            glGenRenderbuffers(1, &t.depth);
            glBindRenderbuffer(GL_RENDERBUFFER, t.depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, t.depth);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cout << "IntroPost: off-screen picture " << w << "x" << h << " is not complete\n";
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
};
