// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  GpuTimer: measures how long the graphics card spends on each part of the frame (shown in the F8 window).
//
// How it works: at each Mark() we ask the GPU to write down the time when it reaches that point.
// The difference between two marks is how long that part took. The GPU is a few frames behind the CPU,
// so we keep 4 sets of marks and read the oldest one (its answers are ready, so nothing waits).
//
//   timer.Init();                 once, after OpenGL is ready
//   timer.Mark(0, "Start");       at each point of the frame, in order (0, 1, 2, ...)
//   timer.EndFrame();             once, at the end of the frame
//   timer.Ms(i)                   how long part i took (from mark i to mark i+1), in milliseconds, smoothed

#pragma once
#include <glew.h>
#include <algorithm>

struct GpuTimer {
    static const int kMarks  = 8;
    static const int kFrames = 4;

    bool on = true;

    void Init() {
        glGenQueries(kFrames * kMarks, &q[0][0]);
        ready = true;
    }

    void Destroy() {
        if (ready) glDeleteQueries(kFrames * kMarks, &q[0][0]);
        ready = false;
    }

    void Mark(int i, const char* name) {
        if (!ready || !on || i < 0 || i >= kMarks) return;
        glQueryCounter(q[frame][i], GL_TIMESTAMP);
        names[i] = name;
        used[frame] = std::max(used[frame], i + 1);
    }

    void EndFrame() {
        if (!ready) return;
        // read the oldest set (written 3 frames ago)
        const int old = (frame + 1) % kFrames;
        const int n = used[old];
        if (n >= 2) {
            GLint done = 0;
            glGetQueryObjectiv(q[old][n - 1], GL_QUERY_RESULT_AVAILABLE, &done);
            if (done) {
                GLuint64 t[kMarks] = {};
                for (int i = 0; i < n; i++) glGetQueryObjectui64v(q[old][i], GL_QUERY_RESULT, &t[i]);
                for (int i = 0; i + 1 < n; i++) {
                    const float now = (float)(t[i + 1] - t[i]) / 1.0e6f;   // nanoseconds to milliseconds
                    ms[i] = ms[i] * 0.9f + now * 0.1f;                     // smoothed, so the numbers are readable
                }
                count = n;
            }
        }
        frame = (frame + 1) % kFrames;
        used[frame] = 0;
    }

    int         Parts() const        { return std::max(0, count - 1); }
    float       Ms(int i) const      { return ms[i]; }
    const char* Name(int i) const    { return names[i] ? names[i] : "?"; }
    float       Total() const        { float s = 0.0f; for (int i = 0; i + 1 < count; i++) s += ms[i]; return s; }

private:
    GLuint      q[kFrames][kMarks] = {};
    int         used[kFrames] = {};
    const char* names[kMarks] = {};
    float       ms[kMarks] = {};
    int         frame = 0;
    int         count = 0;
    bool        ready = false;
};
