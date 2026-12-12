#include "Fonts.h"

namespace Fonts {
    ImFont* body   = nullptr;
    ImFont* medium = nullptr;
    ImFont* large  = nullptr;
    ImFont* title  = nullptr;
    ImFont* huge   = nullptr;

    Set smoothSet;
    Set pixelSet;
    int look = 0;

    void SetLook(int style) {
        look = style;
        Use(style != 0);   // smooth look: Exo 2, pixel and ASCII: the pixel font
    }

    void Use(bool pixel) {
        const Set& s = pixel ? pixelSet : smoothSet;
        if (!s.body) return;   // fonts not loaded (files missing): keep what ImGui has
        body = s.body; medium = s.medium; large = s.large; title = s.title; huge = s.huge;
        ImGui::GetIO().FontDefault = s.body;   // plain ImGui windows (F8, debug) follow too, from the next frame
    }
}
