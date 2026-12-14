#include "TitleMenu.h"
#include "TitleUi.h"
#include "Fonts.h"
#include "TermUi.h"
#include "Theme.h"
#include "GraphicsSettings.h"
#include "SaveData.h"
#include "SceneSwitcher.h"
#include "ShipCatalog.h"
#include "ShipIcons.h"
#include "imgui.h"
#include <algorithm>
#include <cctype>
#include <cstring>

using namespace TitleUi;

namespace {

constexpr int kNameMax = 20;   // letters in a pilot name (the file name comes from it)

// A pilot name goes into a file name, so only letters, numbers, - and _ are allowed
int NameFilter(ImGuiInputTextCallbackData* data) {
    const ImWchar c = data->EventChar;
    return (c < 128 && (std::isalnum((int)c) || c == '_' || c == '-')) ? 0 : 1;
}

ImFont* Pick(ImFont* f) { return f ? f : ImGui::GetFont(); }

void CenterText(const char* text, const ImVec4& color) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float tw    = ImGui::CalcTextSize(text).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - tw) * 0.5f);
    ImGui::TextColored(color, "%s", text);
}

// The video values belong to this computer, not to a pilot. A profile file also stores them,
// so we keep the machine values and put them back after a profile is read.
struct MachineVideo {
    bool fullscreen; int resolutionIndex; int vsyncMode; int targetFPS;
    static MachineVideo Capture() {
        const SaveData& s = SaveData::current;
        return { s.fullscreen, s.resolutionIndex, s.vsyncMode, s.targetFPS };
    }
    void Restore() const {
        SaveData& s = SaveData::current;
        s.fullscreen = fullscreen; s.resolutionIndex = resolutionIndex; s.vsyncMode = vsyncMode; s.targetFPS = targetFPS;
    }
};

}  // namespace

TitleMenu::TitleMenu()
    : page(Page::MAIN), selected(0), lastSelected(0)
    , focusName(false), pendingDeleteIndex(-1)
    , pendingResIndex(0), pendingFullscreen(false), pendingVsync(-1), pendingTargetFPS(240)
    , lastHoveredId(0), lastHoverTime(0.0)
{
    std::memset(nameBuf, 0, sizeof(nameBuf));
}

void TitleMenu::Init(std::function<void()> hover, std::function<void()> select) {
    playHover  = hover;
    playSelect = select;
}

void TitleMenu::Reset() {
    page = Page::MAIN;
    selected = 0;
    lastSelected = 0;
    pendingDeleteIndex = -1;
    hangarView = -1;
    RefreshProfiles();
}

void TitleMenu::RefreshProfiles() {
    profiles    = SaveData::GetProfileList();
    leaderboard = SaveData::GetLeaderboard();
}

void TitleMenu::GoMain() {
    page = Page::MAIN;
    pendingDeleteIndex = -1;
}

// File names are not case sensitive on Windows, so "Rk" and "RK" are the same pilot
bool TitleMenu::NameTaken(const std::string& name) const {
    auto lower = [](std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; };
    const std::string n = lower(name);
    for (const std::string& p : profiles) if (lower(p) == n) return true;
    return false;
}

TitleMenu::Result TitleMenu::Draw(float alpha, bool canUse) {
    DrawHangarStrip(alpha, canUse);   // its own box at the bottom, on every page (it never touches the menu)
    switch (page) {
        case Page::MAIN:     return DrawMain(alpha, canUse);
        case Page::NEW_GAME: return DrawNewGame(alpha, canUse);
        case Page::LOAD:     return DrawLoad(alpha, canUse);
        case Page::SETTINGS: return DrawSettings(alpha, canUse);
        case Page::CREDITS:  DrawCredits(alpha, canUse); return Result::NONE;
    }
    return Result::NONE;
}

// ---------------------------------------------------------------------------------------------
// Sounds and the small widgets
// ---------------------------------------------------------------------------------------------
void TitleMenu::HoverSound() {
    if (!ImGui::IsItemHovered()) return;
    const unsigned int id  = ImGui::GetItemID();
    const double       now = ImGui::GetTime();
    if (id == lastHoveredId || now - lastHoverTime < 0.15) return;
    lastHoveredId = id;
    lastHoverTime = now;
    if (playHover) playHover();
}

bool TitleMenu::Button(const char* label, float w, float h) {
    const bool pressed = Theme::Item(label, ImVec2(w, h));   // drawn by the look that is on (Theme.h), works with W/S and Enter too
    HoverSound();
    if (pressed && playSelect) playSelect();
    return pressed;
}

// ---------------------------------------------------------------------------------------------
// The transparent box the pages sit in. It uses the same blue as the main list.
// ---------------------------------------------------------------------------------------------
// The colors come from the look that is on (Theme.h). The border is drawn by Theme::DecorateWindow, so ImGui's own is see-through.
void TitleMenu::PushStyle(float alpha) {
    const Theme::Palette& p = Theme::Pal();
    const ImVec4 accent = Theme::V(p.accent);
    auto a = [](ImVec4 c, float k) { c.w *= k; return c; };
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
    // room inside the border on the left and right, growing with the menu text (30 px was tight with the bigger text)
    const float S = Theme::MenuTextSize();
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(std::max(30.0f, S * 1.9f), std::max(28.0f, S * 1.2f)));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,         Theme::V(p.bg));
    ImGui::PushStyleColor(ImGuiCol_Border,           ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg,          Theme::V(p.bg));
    ImGui::PushStyleColor(ImGuiCol_Button,           a(accent, 0.20f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,    a(accent, 0.45f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,     a(accent, 0.65f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,          a(accent, 0.15f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,   a(accent, 0.28f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive,    a(accent, 0.40f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab,       accent);
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, accent);
    ImGui::PushStyleColor(ImGuiCol_CheckMark,        accent);
    ImGui::PushStyleColor(ImGuiCol_Header,           a(accent, 0.35f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,    a(accent, 0.55f));
    ImGui::PushStyleColor(ImGuiCol_Text,             Theme::V(Theme::Current() == Theme::SMOOTH ? IM_COL32(205, 225, 245, 255) : p.text));
}

void TitleMenu::PopStyle() {
    ImGui::PopStyleColor(15);
    ImGui::PopStyleVar(4);
}

bool TitleMenu::BeginPage(const char* id, const char* heading, float width) {
    ImGuiIO& io = ImGui::GetIO();
    // every page is as wide as its own content needs (it follows the text size), never wider than half the screen
    width = std::min(width, io.DisplaySize.x * 0.5f);
    // The game name above never moves: every page opens exactly where the main menu box starts (Theme::TitleLayout),
    // under the same middle line, never past the right edge. The bottom stays above the hint (a long page scrolls).
    const Theme::TitleLayoutInfo L = Theme::TitleLayout();
    const float top = L.rowsTop - L.pad;
    const float cx = std::min(L.cx, io.DisplaySize.x - width * 0.5f - std::max(24.0f, io.DisplaySize.x * 0.03f));   // a wide page keeps the same edge as the menu
    ImGui::SetNextWindowPos(ImVec2(cx, top), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, io.DisplaySize.y * kPageBottom - top));
    const bool open = ImGui::Begin(id, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (open) {
        Theme::DecorateWindow();   // the border of the look that is on
        Theme::Title(heading);     // the page title in that look: it is OUTSIDE the scrolling part, so it can never be hidden
        ImGui::Spacing();
        Theme::BeginMenu(id);      // the buttons on this page work with W/S (or the arrows) and Enter
        // everything inside the page in big, readable text
        ImGui::PushFont(Pick(Fonts::medium), Theme::MenuTextSize());
        Theme::PushMenuSpacing();
        // The body of the page: as tall as it needs, but never taller than the room left under the title. On a small
        // screen (or a very long page) only the body scrolls, with a scroll bar, and the title stays where it is.
        const float winMaxH = io.DisplaySize.y * kPageBottom - top;
        const float used = ImGui::GetCursorPosY() + ImGui::GetStyle().WindowPadding.y;
        ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, std::max(60.0f, winMaxH - used)));
        ImGui::BeginChild("##body", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoBackground);
        pageOpen = true;
    }
    return open;
}

void TitleMenu::EndPage() {
    if (pageOpen) { ImGui::EndChild(); Theme::PopMenuSpacing(); ImGui::PopFont(); pageOpen = false; }
    Theme::EndMenu();
    ImGui::End();
}

void TitleMenu::DrawHint(const char* text, float alpha) {
    ImGuiIO& io = ImGui::GetIO();
    const float H = io.DisplaySize.y;
    const float hintSize = H * 0.022f;
    DrawTracked(ImGui::GetForegroundDrawList(), Pick(Fonts::medium), hintSize, Theme::TitleLayout().cx, H * 0.955f,   // under every page (they end at kPageBottom), under the middle of the menu
                text, Theme::Fade(Theme::Pal().hint, alpha), hintSize * 0.12f);
}

// ---------------------------------------------------------------------------------------------
// MAIN: the list with the highlight bar (drawn by hand, big and clean)
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawMain(float alpha, bool canUse) {
    constexpr int kItems = 5;   // (the look is not here any more: it has its own key, P, always on screen)
    const char* labels[kItems] = { "NEW GAME", "LOAD GAME", "SETTINGS", "CREDITS", "EXIT" };

    Result result = Result::NONE;
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // the menu box is the bottom of one group with the game name (Theme::TitleLayout): same width, even rows, same middle
    const Theme::TitleLayoutInfo L = Theme::TitleLayout();
    const float cx       = L.cx;
    const float rowH     = L.rowH;
    const float step     = L.step;
    const float rowW     = L.boxW;
    const float y0       = L.rowsTop;
    const bool  hasProfiles = !profiles.empty();

    auto overRow = [&](int i) {
        const float ry = y0 + i * step;
        return io.MousePos.x >= cx - rowW * 0.5f && io.MousePos.x <= cx + rowW * 0.5f &&
               io.MousePos.y >= ry && io.MousePos.y <= ry + rowH;
    };

    if (selected >= kItems) selected = kItems - 1;
    bool activate = false;
    if (canUse) {
        // The mouse picks a row only when it really moves, so the keyboard keeps working
        if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)
            for (int i = 0; i < kItems; i++) if (overRow(i)) selected = i;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_S)) selected = (selected + 1) % kItems;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)   || ImGui::IsKeyPressed(ImGuiKey_W)) selected = (selected + kItems - 1) % kItems;
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
            ImGui::IsKeyPressed(ImGuiKey_Space, false)) activate = true;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && overRow(selected)) activate = true;
    }

    if (selected != lastSelected) {
        lastSelected = selected;
        if (canUse && playHover) playHover();
    }

    // the box behind the list, in the look that is on
    const float pad = L.pad;
    Theme::Frame(dl, ImVec2(cx - rowW * 0.5f - pad, y0 - pad), ImVec2(cx + rowW * 0.5f + pad, y0 + (kItems - 1) * step + rowH + pad), alpha);

    for (int i = 0; i < kItems; i++) {
        const float ry  = y0 + i * step;
        const bool  sel = (i == selected);
        const bool  off = (i == 1 && !hasProfiles);   // nothing to load yet
        // each row is drawn by the look that is on (Theme.h): white bar, cyan pixel bar, amber bar or "> [ NEW GAME ] _"
        Theme::DrawItem(dl, ImVec2(cx - rowW * 0.5f, ry), ImVec2(cx + rowW * 0.5f, ry + rowH), labels[i], sel, alpha, off);
    }

    if (activate) {
        if (playSelect) playSelect();
        switch (selected) {
            case 0:   // NEW GAME
                RefreshProfiles();
                std::memset(nameBuf, 0, sizeof(nameBuf));
                focusName = true;
                page = Page::NEW_GAME;
                break;
            case 1:   // LOAD GAME
                if (hasProfiles) { RefreshProfiles(); pendingDeleteIndex = -1; page = Page::LOAD; }
                break;
            case 2:   // SETTINGS (start from what is applied right now)
                pendingResIndex   = SaveData::current.resolutionIndex;
                pendingFullscreen = SaveData::current.fullscreen;
                pendingVsync      = SaveData::current.vsyncMode;
                pendingTargetFPS  = SaveData::current.targetFPS;
                page = Page::SETTINGS;
                break;
            case 3: page = Page::CREDITS; break;
            case 4: result = Result::QUIT; break;
        }
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// NEW GAME
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawNewGame(float alpha, bool canUse) {
    Result result = Result::NONE;
    const float W = ImGui::GetIO().DisplaySize.x;
    const Theme::TitleLayoutInfo L = Theme::TitleLayout();
    const float panW = std::max(L.boxW + 2.0f * L.pad, Theme::MenuTextSize() * 22.0f);   // START MISSION and BACK side by side fit
    const bool atCap = (int)profiles.size() >= SaveData::kMaxProfiles;

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_new", "NEW GAME", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;
        bool back = false;

        if (atCap) {
            CenterText("Profile limit reached.", ImVec4(1.0f, 0.55f, 0.20f, 1.0f));
            CenterText("Delete a pilot in LOAD GAME to free a slot.", ImVec4(0.75f, 0.80f, 0.90f, 1.0f));
            ImGui::Spacing();
        } else {
            CenterText("Enter pilot name", ImVec4(0.75f, 0.85f, 1.0f, 1.0f));
            ImGui::Spacing();
            ImGui::PushFont(Pick(Fonts::medium));
            ImGui::SetNextItemWidth(innerW);
            if (focusName) { ImGui::SetKeyboardFocusHere(); focusName = false; }
            ImGui::InputText("##pname", nameBuf, kNameMax + 1, ImGuiInputTextFlags_CallbackCharFilter, NameFilter);
            ImGui::PopFont();

            const bool taken = nameBuf[0] != '\0' && NameTaken(nameBuf);
            if (taken) CenterText("That pilot name is already used.", ImVec4(1.0f, 0.55f, 0.20f, 1.0f));
            else       CenterText("Letters, numbers, - and _", ImVec4(0.50f, 0.58f, 0.72f, 1.0f));
            ImGui::Spacing();

            const bool nameOk = nameBuf[0] != '\0' && !taken;
            ImGui::PushFont(Pick(Fonts::medium));
            if (!nameOk) ImGui::BeginDisabled();
            const bool enter = canUse && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
            if (Button("START MISSION", innerW * 0.60f, 44.0f) || (enter && nameOk)) {
                // a new pilot: everything resets, but the sound the player set stays
                const float mv = SaveData::current.musicVolume, sv = SaveData::current.sfxVolume;
                SaveData::current.Reset();
                SaveData::current.musicVolume = mv;
                SaveData::current.sfxVolume   = sv;
                SaveData::current.profileName = nameBuf;
                SaveData::current.Save();
                result = Result::START_GAME;
            }
            if (!nameOk) ImGui::EndDisabled();
            ImGui::SameLine();
            if (Button("BACK", -1.0f, 44.0f)) back = true;
            ImGui::PopFont();
        }

        if (atCap) {
            ImGui::PushFont(Pick(Fonts::medium));
            if (Button("BACK", innerW, 44.0f)) back = true;
            ImGui::PopFont();
        }
        if (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back && result == Result::NONE) GoMain();
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("ENTER: start     ESC: back", alpha);
    return result;
}

// ---------------------------------------------------------------------------------------------
// LOAD GAME
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawLoad(float alpha, bool canUse) {
    Result result = Result::NONE;
    ImGuiIO& io = ImGui::GetIO();
    const Theme::TitleLayoutInfo LL = Theme::TitleLayout();
    const float panW = std::max(LL.boxW + 2.0f * LL.pad, Theme::MenuTextSize() * 22.0f);   // the same width as New Game: a name, a score and the X

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_load", "LOAD GAME", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;
        const float S      = Theme::MenuTextSize();
        const float rowH   = S * 1.9f;                                  // one pilot row, with air around the name
        const float rowGap = ImGui::GetStyle().ItemSpacing.y;
        const float delW   = rowH;                                       // the X is a square
        const float loadW  = innerW - delW - ImGui::GetStyle().ItemSpacing.x - 14.0f;   // 14: room for the scroll bar
        constexpr int kVisible = 5;                                      // at most 5 rows; more pilots scroll
        const int shownRows = std::clamp((int)profiles.size(), 1, kVisible);   // with fewer pilots the list is shorter (no empty space)
        const float listH  = shownRows * (rowH + rowGap);

        // W/S (or the arrows) moved the pick this frame? Then the list scrolls to keep the picked row in view.
        const bool keyMoved = ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
                              (!io.WantTextInput && (ImGui::IsKeyPressed(ImGuiKey_S) || ImGui::IsKeyPressed(ImGuiKey_W)));
        int pickedRow = -1;
        const Theme::Palette& pal = Theme::Pal();
        const float scoreX = innerW * 0.62f;                             // where the BEST SCORE column starts
        auto bestScore = [&](const std::string& n) {
            for (const auto& e : leaderboard) if (e.first == n) return e.second;
            return 0;
        };

        // the column names
        ImGui::TextColored(Theme::V(pal.accent), "PILOT");
        ImGui::SameLine(scoreX);
        ImGui::TextColored(Theme::V(pal.accent), "BEST SCORE");

        ImGui::BeginChild("##tm_list", ImVec2(innerW, listH), false, ImGuiWindowFlags_NoBackground);
        for (int i = 0; i < (int)profiles.size(); i++) {
            const std::string name = profiles[i];
            if (pendingDeleteIndex == i) {
                // this row asks first: "Delete NAME?  YES  NO"
                ImGui::BeginGroup();
                const float askW = (innerW - 14.0f) * 0.5f;
                ImGui::Dummy(ImVec2(askW, rowH * 0.25f));
                ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.40f, 1.0f), "DELETE %s?", name.c_str());
                ImGui::EndGroup();
                ImGui::SameLine();
                const float yesNoW = (innerW - 14.0f - askW - ImGui::GetStyle().ItemSpacing.x * 2.0f) * 0.5f;
                const bool doDelete = Button(("YES##" + name).c_str(), yesNoW, rowH);
                ImGui::SameLine();
                const bool doCancel = Button(("NO##" + name).c_str(), yesNoW, rowH);
                if (doDelete) {
                    SaveData::DeleteProfile(name);
                    RefreshProfiles();
                    pendingDeleteIndex = -1;
                    break;
                }
                if (doCancel || (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) pendingDeleteIndex = -1;
                continue;
            }
            if (Button(name.c_str(), loadW, rowH)) {
                // a pilot's file also stores video values, but those belong to this computer
                const MachineVideo video = MachineVideo::Capture();
                SaveData::current.Load(name);
                video.Restore();
                result = Result::START_GAME;
            }
            const bool hot = Theme::LastItemHot();
            if (hot) { pickedRow = i; if (keyMoved) ImGui::SetScrollHereY(0.5f); }
            {   // the best score, on the same row, in the row's text color
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                const int sc = bestScore(name);
                char buf[24];
                if (sc > 0) snprintf(buf, sizeof(buf), "%d", sc); else snprintf(buf, sizeof(buf), "--");
                const float ty = (a.y + b.y - S) * 0.5f;
                ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), S, ImVec2(a.x + scoreX, ty), hot ? pal.selText : pal.text, buf);
            }
            ImGui::SameLine();
            {   // the delete box: a red outlined square with an X (the mouse fills it a little; the Delete key does the same)
                const float box = rowH * 0.72f;
                const float cy = ImGui::GetCursorPosY();
                ImGui::SetCursorPosY(cy + (rowH - box) * 0.5f);
                const bool del = ImGui::InvisibleButton(("##del" + name).c_str(), ImVec2(delW, box));
                const ImVec2 a = ImGui::GetItemRectMin();
                const ImVec2 c(a.x + (delW - box) * 0.5f, a.y);
                const ImU32 red = IM_COL32(255, 80, 80, 255);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                if (ImGui::IsItemHovered()) dl->AddRectFilled(c, ImVec2(c.x + box, c.y + box), IM_COL32(255, 80, 80, 70));
                dl->AddRect(c, ImVec2(c.x + box, c.y + box), red, 0.0f, 0, 3.0f);
                const ImVec2 xs = ImGui::GetFont()->CalcTextSizeA(S, FLT_MAX, 0.0f, "X");
                dl->AddText(ImGui::GetFont(), S, ImVec2(c.x + (box - xs.x) * 0.5f, c.y + (box - xs.y) * 0.5f), red, "X");
                if (del) { pendingDeleteIndex = i; if (playSelect) playSelect(); }
            }
        }
        const float scrollY = ImGui::GetScrollY();
        ImGui::EndChild();

        // Delete key on a picked pilot asks first, like the X
        if (canUse && pickedRow >= 0 && pendingDeleteIndex < 0 && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) pendingDeleteIndex = pickedRow;

        // "1-5 of 8": shows that the list goes on (only when there are more than 5 pilots)
        const int total = (int)profiles.size();
        if (total > kVisible) {
            const int first = std::clamp((int)(scrollY / (rowH + rowGap) + 0.5f), 0, total - kVisible);
            char line[48];
            snprintf(line, sizeof(line), "%s  %d-%d of %d  %s", first > 0 ? "^" : " ", first + 1, first + kVisible, total, first + kVisible < total ? "v" : " ");
            CenterText(line, Theme::V(Theme::Pal().hint));
        }

        ImGui::Spacing();
        bool back = Button("BACK", innerW, rowH);
        if (canUse && pendingDeleteIndex < 0 && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back && result == Result::NONE) GoMain();
        if (profiles.empty() && result == Result::NONE) GoMain();   // the last pilot was deleted
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("W/S: pick   ENTER: load   DEL: delete   ESC: back", alpha);
    return result;
}

// ---------------------------------------------------------------------------------------------
// SETTINGS (same options the pause menu has; the video waits for APPLY)
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawSettings(float alpha, bool canUse) {
    Result result = Result::NONE;
    const float S0   = Theme::MenuTextSize();
    const float padX = std::max(30.0f, S0 * 1.9f);   // PushStyle
    // the longest settings row fits: S x 26, or the Graphics Sky row with its four choices if the font is wider (the pixel fonts)
    const float panW = std::min(ImGui::GetIO().DisplaySize.x * 0.45f,
                                std::max(S0 * 26.0f, Gfx::NeededWidth(Pick(Fonts::medium), S0) + 2.0f * padX + ImGui::GetStyle().ScrollbarSize));

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_set", "SETTINGS", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;

        // Three tabs, so the page stays short and never runs off the screen: AUDIO, VIDEO, GRAPHICS.
        // Click a tab, or switch with the left and right arrows (or A and D). The tab that is open is underlined.
        {
            static const char* tabs[3] = { "AUDIO##t0", "VIDEO##t1", "GRAPHICS##t2" };
            const float sp = ImGui::GetStyle().ItemSpacing.x;
            const float tw = (innerW - 2.0f * sp) / 3.0f;
            for (int i = 0; i < 3; i++) {
                if (i > 0) ImGui::SameLine();
                if (Button(tabs[i], tw, 0.0f)) settingsTab = i;
                if (settingsTab == i) {
                    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x, b.y - 4.0f), b, Theme::Pal().accent);
                }
            }
            if (canUse && !ImGui::GetIO().WantTextInput) {
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_D)) settingsTab = (settingsTab + 1) % 3;
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)  || ImGui::IsKeyPressed(ImGuiKey_A)) settingsTab = (settingsTab + 2) % 3;
            }
            ImGui::Spacing();
        }

        if (settingsTab == 0) {
        ImGui::Text("Music Volume");
        ImGui::SetNextItemWidth(innerW);
        if (ImGui::SliderFloat("##mv", &SaveData::current.musicVolume, 0.0f, 1.0f)) result = Result::VOLUMES_CHANGED;
        ImGui::Text("SFX Volume");
        ImGui::SetNextItemWidth(innerW);
        if (ImGui::SliderFloat("##sv", &SaveData::current.sfxVolume, 0.0f, 1.0f)) result = Result::VOLUMES_CHANGED;
        }

        if (settingsTab == 1) {

        // the labels sit in a column, the boxes start after the longest label
        const float labelW = ImGui::GetCursorPosX() + std::max(ImGui::CalcTextSize("Resolution").x, ImGui::CalcTextSize("Frame Cap").x)
                           + ImGui::GetStyle().ItemSpacing.x * 2.0f;
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Resolution");
        ImGui::SameLine(labelW);
        ImGui::SetNextItemWidth(innerW - labelW + ImGui::GetStyle().WindowPadding.x);
        ImGui::Combo("##res", &pendingResIndex, SaveData::kResolutionLabels, SaveData::kResolutionCount);

        ImGui::Checkbox("Fullscreen", &pendingFullscreen);

        ImGui::AlignTextToFramePadding();
        ImGui::Text("Sync");
        ImGui::SameLine(labelW);
        if (ImGui::RadioButton("Adaptive##vs", pendingVsync == -1)) pendingVsync = -1;
        ImGui::SameLine();
        if (ImGui::RadioButton("VSync##vs",    pendingVsync ==  1)) pendingVsync =  1;
        ImGui::SameLine();
        if (ImGui::RadioButton("Off##vs",      pendingVsync ==  0)) pendingVsync =  0;

        // The frame cap only matters when Sync is Off
        ImGui::AlignTextToFramePadding();
        ImGui::Text("Frame Cap");
        ImGui::SameLine(labelW);
        {
            static const char* capLabels[] = { "Uncapped", "240 FPS", "144 FPS", "120 FPS", "60 FPS" };
            static const int   capValues[] = { 0, 240, 144, 120, 60 };
            int capIdx = 0;
            for (int ci = 0; ci < 5; ci++) if (capValues[ci] == pendingTargetFPS) { capIdx = ci; break; }
            ImGui::SetNextItemWidth(innerW - labelW + ImGui::GetStyle().WindowPadding.x);
            if (ImGui::Combo("##cap", &capIdx, capLabels, 5)) pendingTargetFPS = capValues[capIdx];
        }

        ImGui::Spacing();
        ImGui::PushFont(Pick(Fonts::medium));
        if (Button("APPLY VIDEO", innerW, 40.0f)) {
            SaveData::current.resolutionIndex = pendingResIndex;
            SaveData::current.fullscreen      = pendingFullscreen;
            SaveData::current.vsyncMode       = pendingVsync;
            SaveData::current.targetFPS       = pendingTargetFPS;
            SceneSwitcher::RequestVideo(pendingFullscreen,
                SaveData::kResolutionW[pendingResIndex], SaveData::kResolutionH[pendingResIndex], pendingVsync);
        }
        ImGui::PopFont();
        }

        // Graphics (shared with the pause menu): changes show at once, saved right away
        if (settingsTab == 2) {
            if (Gfx::Draw(-1.0f, innerW, Theme::Pal().accent, false)) SaveData::current.SaveMachineSettings();   // the tab already says GRAPHICS
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::PushFont(Pick(Fonts::medium));
        bool back = Button("BACK", innerW, 44.0f);
        ImGui::PopFont();
        if (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back) GoMain();
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("A/D: tab   ESC: back", alpha);
    return result;
}

// ---------------------------------------------------------------------------------------------
// HANGAR strip: a small see-through box floating at the bottom middle of the title, apart from the menu (it never moves it).
// Three ship cards, each with its ship as a Tron wireframe (ShipIcons.h, made from the real meshes).
// Click a card and the title ship turns into that ship (TitleShot asks PreviewShip).
// Click the picked card again: Alpha Wing EX is equipped. The others are OUT OF STOCK, players can look but not fly.
// A Debug build can fly them for playtests: click the picked card again (TEST FLY). ShipCatalog.h has the rules.
// Mouse only, so the W/S/A/D/Enter keys of the menu pages stay as they are.
// ---------------------------------------------------------------------------------------------
void TitleMenu::DrawHangarStrip(float alpha, bool canUse) {
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const Theme::Palette& pal = Theme::Pal();
    ImFont* font = Pick(Fonts::medium);
    const bool pixel = (Fonts::look != 0);

    // sizes follow the menu text, smaller (pixel fonts stay on a multiple of 8, so they are crisp; 16 is the smallest that reads well)
    const float S = Theme::MenuTextSize();
    float nameS = std::max(11.0f, S * 0.44f), tagS = std::max(10.0f, S * 0.36f);   // small: the Hangar is a side thing, the menu is the main thing
    if (pixel) { nameS = std::max(16.0f, std::round(nameS / 8.0f) * 8.0f); tagS = std::max(16.0f, std::round(tagS / 8.0f) * 8.0f); }
    const float pad = std::round(S * 0.25f), gap = std::round(S * 0.25f);
    float textW = 0.0f;
    for (int i = 0; i < Ships::kCount; i++) textW = std::max(textW, font->CalcTextSizeA(nameS, FLT_MAX, 0.0f, Ships::Get(i).name).x);
    textW = std::max(textW, font->CalcTextSizeA(tagS, FLT_MAX, 0.0f, "CLICK: TEST FLY").x);
    const float cardW = std::round(std::max(textW + pad * 2.0f, S * 3.6f));
    const float iconH = std::round(cardW * 0.5f);
    const float cardH = std::round(pad + iconH + pad * 0.5f + nameS + pad * 0.3f + tagS + pad);
    const float rowW  = Ships::kCount * cardW + (Ships::kCount - 1) * gap;
    const float headS = tagS;
    const float boxPad = pad + (pixel ? 8.0f : 0.0f);                    // the pixel looks draw a thick double border, the cards stay inside it
    const float headY  = boxPad + (pixel ? 4.0f : 0.0f);                 // clear of the inner border line of the pixel looks
    const float boxW = rowW + boxPad * 2.0f, boxH = headY + headS * 1.6f + cardH + boxPad + (pixel ? 6.0f : 0.0f);

    // the box: the bottom middle of the screen (the P key is in the corner on the left, the version and the hints on the right)
    const float x0 = std::round(W * 0.5f - boxW * 0.5f);
    const float y1 = std::round(H * 0.975f), y0 = y1 - boxH;

    Theme::Frame(dl, ImVec2(x0, y0), ImVec2(x0 + boxW, y1), alpha);
    DrawTracked(dl, font, headS, x0 + boxW * 0.5f, y0 + headY, "HANGAR", Theme::Fade(pal.text, alpha * 0.8f), headS * 0.35f);

    const int equipped = Ships::Equipped();
    const float cy0 = y0 + headY + headS * 1.6f;
    const float line = std::max(1.0f, std::round(H / 1080.0f));          // 1 px at 1080p, 2 px at 4K
    int over = -1;
    for (int i = 0; i < Ships::kCount; i++) {
        const ImVec2 a(x0 + boxPad + i * (cardW + gap), cy0), b(a.x + cardW, cy0 + cardH);
        const bool hot = canUse && io.MousePos.x >= a.x && io.MousePos.x <= b.x && io.MousePos.y >= a.y && io.MousePos.y <= b.y;
        if (hot) over = i;
        const bool picked = (hangarView == i) || (hangarView < 0 && equipped == i);
        const bool owned  = Ships::Owned(i);

        // The card (no rounded corners). Three states, easy to tell apart at a glance:
        //   EQUIPPED: a thick frame around the outside of the card and a filled EQUIPPED bar at the bottom (a stamped label)
        //   looked at, not equipped: a thin outline in the look's color
        //   the others: a dim thin border
        const bool isEquipped = (i == equipped);
        const bool viewing    = (hangarView == i) && !isEquipped;
        if (isEquipped || viewing || hot) dl->AddRectFilled(a, b, Theme::Fade(pal.accent, alpha * (isEquipped ? 0.16f : (viewing ? 0.10f : 0.06f))));
        if (isEquipped) {
            const float o = std::max(2.0f, std::round(gap * 0.5f));     // the outer frame sits in the gap around the card
            dl->AddRect(ImVec2(a.x - o, a.y - o), ImVec2(b.x + o, b.y + o), Theme::Fade(pal.accent, alpha), 0.0f, 0, std::max(2.0f, line * 2.0f));
            dl->AddRect(a, b, Theme::Fade(pal.accent, alpha * 0.8f), 0.0f, 0, 1.0f);
        } else {
            dl->AddRect(a, b, Theme::Fade(viewing ? pal.accent : pal.hint, alpha * (viewing ? 0.9f : 0.6f)), 0.0f, 0, viewing ? 1.5f : 1.0f);
        }

        // the icon: a faint Tron grid, and the ship on it as a wireframe (near lines bright, far lines dim)
        {
            const float sq = std::min(cardW - pad * 2.0f, iconH);
            const ImVec2 ia(std::round(a.x + (cardW - sq) * 0.5f), std::round(a.y + pad + (iconH - sq) * 0.5f));
            const ImVec2 ib(a.x + pad, a.y + pad), ie(b.x - pad, a.y + pad + iconH);   // the grid fills the whole icon area
            const ImU32 gridCol = Theme::Fade(pal.accent, alpha * 0.10f);
            const float cell = std::max(6.0f, std::round(iconH / 6.0f));
            for (float gx = ib.x; gx <= ie.x + 0.5f; gx += cell) dl->AddLine(ImVec2(std::round(gx), ib.y), ImVec2(std::round(gx), ie.y), gridCol, 1.0f);
            for (float gy = ie.y; gy >= ib.y - 0.5f; gy -= cell) dl->AddLine(ImVec2(ib.x, std::round(gy)), ImVec2(ie.x, std::round(gy)), gridCol, 1.0f);
            const ShipIcons::Icon& icon = ShipIcons::Get(i);
            const float bright = picked ? 1.0f : (hot ? 0.85f : 0.6f);
            for (int s = 0; s < icon.count; s++) {
                const ShipIcons::Seg& g = icon.segs[s];
                dl->AddLine(ImVec2(ia.x + g.x0 * sq, ia.y + g.y0 * sq), ImVec2(ia.x + g.x1 * sq, ia.y + g.y1 * sq),
                            Theme::Fade(pal.accent, alpha * g.a * bright), line);
            }
        }

        // the name, and under it where the ship stands
        const char* tag;
        if (i == equipped)                                tag = owned ? "EQUIPPED" : "TEST FLYING";
        else if (owned)                                   tag = (hangarView == i) ? "CLICK: EQUIP" : "READY";
        else if (Ships::kTestBuild && hangarView == i)    tag = "CLICK: TEST FLY";
        else                                              tag = "OUT OF STOCK";
        const ImU32 nameCol = Theme::Fade(picked ? pal.accent : pal.text, alpha);
        const float nw = font->CalcTextSizeA(nameS, FLT_MAX, 0.0f, Ships::Get(i).name).x;
        const float tw = font->CalcTextSizeA(tagS, FLT_MAX, 0.0f, tag).x;
        const float ty = a.y + pad + iconH + pad * 0.5f;
        dl->AddText(font, nameS, ImVec2(std::round(a.x + (cardW - nw) * 0.5f), std::round(ty)), nameCol, Ships::Get(i).name);
        const float tagTop = std::round(ty + nameS + pad * 0.15f);       // the bottom strip of the card holds the tag
        const float tagY   = std::round(tagTop + (b.y - tagTop - tagS) * 0.5f);
        if (isEquipped) {
            // the stamped label: a filled bar in the look's color, the word in the look's dark background color
            dl->AddRectFilled(ImVec2(a.x, tagTop), b, Theme::Fade(pal.accent, alpha));
            dl->AddText(font, tagS, ImVec2(std::round(a.x + (cardW - tw) * 0.5f), tagY), Theme::Fade(pal.bg, alpha) | IM_COL32_A_MASK, tag);
        } else {
            const ImU32 tagCol = Theme::Fade(pal.text, alpha * 0.75f);   // the text color, so it reads in every look (the amber hint is too dark)
            dl->AddText(font, tagS, ImVec2(std::round(a.x + (cardW - tw) * 0.5f), tagY), tagCol, tag);
        }
    }

    if (over != hangarHover) { hangarHover = over; if (over >= 0 && playHover) playHover(); }
    if (canUse && over >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (playSelect) playSelect();
        const bool picked = (hangarView == over) || (hangarView < 0 && equipped == over);
        if (!picked) hangarView = over;                                   // first click: show this ship on the title
        else if (over != equipped && Ships::Flyable(over)) {             // second click: fly it (yours, or a test flight in Debug)
            SaveData::current.equippedShip = over;
            SaveData::current.SaveMachineSettings();
            hangarView = over;
        }
    }
}

// ---------------------------------------------------------------------------------------------
// CREDITS
// ---------------------------------------------------------------------------------------------
void TitleMenu::DrawCredits(float alpha, bool canUse) {
    const float panW = Theme::MenuTextSize() * 27.0f;   // the longest credits line fits in every font

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_cred", "CREDITS", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;

        const float S = Theme::MenuTextSize();   // every line follows the menu text size (sharp and readable at 4K too)
        ImGui::PushFont(Pick(Fonts::title), S * 1.5f);
        CenterText("Muntasir Khan", ImVec4(0.95f, 0.95f, 1.0f, 1.0f));
        ImGui::PopFont();
        ImGui::Spacing();

        static const char* kRoles[] = { "Lead Programmer", "Game Designer", "3D Artist", "Composer & Audio Designer" };
        ImGui::PushFont(Pick(Fonts::medium), S);
        for (const char* role : kRoles) CenterText(role, ImVec4(0.70f, 0.72f, 0.85f, 1.0f));
        ImGui::PopFont();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        CenterText("Personal Project Showcase", ImVec4(0.50f, 0.55f, 0.65f, 1.0f));
        CenterText("Game Development Program, Humber College 2026", ImVec4(0.50f, 0.55f, 0.65f, 1.0f));
        ImGui::Spacing();

        ImGui::PushFont(Pick(Fonts::medium));
        bool back = Button("BACK", innerW, 44.0f);
        ImGui::PopFont();
        if (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back) GoMain();
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("ESC: back", alpha);
}
