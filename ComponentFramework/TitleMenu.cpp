#include "TitleMenu.h"
#include "TitleUi.h"
#include "Fonts.h"
#include "TermUi.h"
#include "SaveData.h"
#include "SceneSwitcher.h"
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
    const bool pressed = TermUi::Button(label, ImVec2(w, h));   // ASCII look: "> [ LABEL ] _", otherwise a normal button
    HoverSound();
    if (pressed && playSelect) playSelect();
    return pressed;
}

// ---------------------------------------------------------------------------------------------
// The transparent box the pages sit in. It uses the same blue as the main list.
// ---------------------------------------------------------------------------------------------
void TitleMenu::PushStyle(float alpha) {
    const bool term = TermUi::On();   // ASCII look: square corners, a dark terminal screen and a clear cyan border
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, term ? 0.0f : 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, term ? 0.0f : 2.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 16.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg,         term ? ImVec4(0.01f, 0.03f, 0.055f, 0.92f) : ImVec4(0.02f, 0.05f, 0.12f, 0.45f));
    ImGui::PushStyleColor(ImGuiCol_Border,           term ? ImVec4(0.00f, 0.85f, 1.00f, 0.85f) : ImVec4(0.35f, 0.80f, 1.00f, 0.25f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg,          ImVec4(0.03f, 0.06f, 0.14f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Button,           ImVec4(0.16f, 0.43f, 0.78f, 0.28f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,    ImVec4(0.20f, 0.50f, 0.90f, 0.50f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,     ImVec4(0.30f, 0.65f, 1.00f, 0.70f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,          ImVec4(0.05f, 0.10f, 0.22f, 0.55f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,   ImVec4(0.10f, 0.20f, 0.38f, 0.65f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive,    ImVec4(0.12f, 0.25f, 0.45f, 0.75f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab,       ImVec4(0.45f, 0.85f, 1.00f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0.70f, 0.95f, 1.00f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_CheckMark,        ImVec4(0.45f, 0.85f, 1.00f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_Header,           ImVec4(0.16f, 0.43f, 0.78f, 0.45f));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,    ImVec4(0.20f, 0.50f, 0.90f, 0.65f));
    ImGui::PushStyleColor(ImGuiCol_Text,             term ? ImVec4(0.67f, 0.92f, 1.00f, 1.00f) : ImVec4(0.86f, 0.93f, 1.00f, 1.00f));
}

void TitleMenu::PopStyle() {
    ImGui::PopStyleColor(15);
    ImGui::PopStyleVar(4);
}

bool TitleMenu::BeginPage(const char* id, const char* heading, float width) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.80f, io.DisplaySize.y * 0.33f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, io.DisplaySize.y * 0.62f));
    const bool open = ImGui::Begin(id, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (open) {
        ImGui::PushFont(Pick(Fonts::large));
        CenterText(heading, ImVec4(0.45f, 0.88f, 1.0f, 1.0f));
        ImGui::PopFont();
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
    }
    return open;
}

void TitleMenu::EndPage() { ImGui::End(); }

void TitleMenu::DrawHint(const char* text, float alpha) {
    ImGuiIO& io = ImGui::GetIO();
    const float H = io.DisplaySize.y;
    const float hintSize = H * 0.022f;
    DrawTracked(ImGui::GetForegroundDrawList(), Pick(Fonts::medium), hintSize, io.DisplaySize.x * 0.80f, H * 0.90f,
                text, Col(120, 150, 190, alpha * 0.8f), hintSize * 0.12f);
}

// ---------------------------------------------------------------------------------------------
// MAIN: the list with the highlight bar (drawn by hand, big and clean)
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawMain(float alpha, bool canUse) {
    constexpr int kItems = 5;
    static const char* labels[kItems] = { "NEW GAME", "LOAD GAME", "SETTINGS", "CREDITS", "EXIT" };

    Result result = Result::NONE;
    ImGuiIO& io = ImGui::GetIO();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    const float cx       = W * 0.80f;
    const float itemSize = H * 0.036f;
    const float rowH     = itemSize * 1.9f;
    const float step     = rowH * 1.2f;
    const float rowW     = W * 0.28f;
    const float y0       = H * 0.36f;
    const bool  hasProfiles = !profiles.empty();

    auto overRow = [&](int i) {
        const float ry = y0 + i * step;
        return io.MousePos.x >= cx - rowW * 0.5f && io.MousePos.x <= cx + rowW * 0.5f &&
               io.MousePos.y >= ry && io.MousePos.y <= ry + rowH;
    };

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

    for (int i = 0; i < kItems; i++) {
        const float ry  = y0 + i * step;
        const bool  sel = (i == selected);
        const bool  off = (i == 1 && !hasProfiles);   // nothing to load yet
        if (TermUi::On()) {
            // ASCII look: "> [ NEW GAME ] _" for the picked row, "[ LOAD GAME ]" in dim cyan for the others
            const std::string text = sel ? "> [ " + std::string(labels[i]) + " ]" + (TermUi::CursorOn() ? " _" : "  ")
                                         : "  [ " + std::string(labels[i]) + " ]  ";
            ImU32 color = sel ? Col(0, 217, 255, alpha) : Col(70, 130, 150, alpha);
            if (off) color = Col(50, 70, 80, alpha * 0.7f);
            DrawTracked(dl, Pick(Fonts::large), itemSize, cx, ry + (rowH - itemSize) * 0.5f, text.c_str(), color, 0.0f);
            continue;
        }
        if (sel) {
            dl->AddRectFilled(ImVec2(cx - rowW * 0.5f, ry), ImVec2(cx + rowW * 0.5f, ry + rowH), Col(40, 110, 200, alpha * 0.28f));
            dl->AddRectFilled(ImVec2(cx - rowW * 0.5f, ry), ImVec2(cx - rowW * 0.5f + H * 0.005f, ry + rowH), Col(120, 220, 255, alpha));
        }
        ImU32 color = sel ? Col(240, 248, 255, alpha) : Col(150, 178, 210, alpha * 0.85f);
        if (off) color = Col(95, 110, 130, alpha * 0.7f);
        DrawTracked(dl, Pick(Fonts::large), itemSize, cx, ry + (rowH - itemSize) * 0.5f, labels[i], color, itemSize * 0.08f);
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
    const float panW = std::max(420.0f, W * 0.26f);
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
    const float panW = std::max(420.0f, io.DisplaySize.x * 0.26f);

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_load", "LOAD GAME", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;
        const float delW   = 40.0f;
        const float loadW  = innerW - delW - ImGui::GetStyle().ItemSpacing.x;
        const float listH  = std::min(io.DisplaySize.y * 0.26f, std::max(1, (int)profiles.size()) * 48.0f);

        ImGui::PushFont(Pick(Fonts::medium));
        ImGui::BeginChild("##tm_list", ImVec2(innerW, listH), false, ImGuiWindowFlags_NoBackground);
        for (int i = 0; i < (int)profiles.size(); i++) {
            const std::string name = profiles[i];
            if (pendingDeleteIndex == i) {
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(ImVec4(1.0f, 0.40f, 0.40f, 1.0f), "Delete \"%s\"?", name.c_str());
                ImGui::SameLine(innerW - 170.0f);
                bool doDelete = Button(("Yes##" + name).c_str(), 78.0f, 38.0f);
                ImGui::SameLine();
                bool doCancel = Button(("No##" + name).c_str(), 78.0f, 38.0f);
                if (doDelete) {
                    SaveData::DeleteProfile(name);
                    RefreshProfiles();
                    pendingDeleteIndex = -1;
                    break;
                }
                if (doCancel) pendingDeleteIndex = -1;
            } else {
                if (Button(name.c_str(), loadW, 40.0f)) {
                    // a pilot's file also stores video values, but those belong to this computer
                    const MachineVideo video = MachineVideo::Capture();
                    SaveData::current.Load(name);
                    video.Restore();
                    result = Result::START_GAME;
                }
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.55f, 0.10f, 0.10f, 0.45f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.20f, 0.20f, 0.70f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(1.00f, 0.30f, 0.30f, 0.90f));
                if (Button(("X##" + name).c_str(), delW, 40.0f)) pendingDeleteIndex = i;
                ImGui::PopStyleColor(3);
            }
        }
        ImGui::EndChild();
        ImGui::PopFont();

        // High scores (the best five)
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        CenterText("HIGH SCORES", ImVec4(1.0f, 0.85f, 0.10f, 1.0f));
        const int shown = std::min(5, (int)leaderboard.size());
        for (int i = 0; i < shown; i++) {
            if (leaderboard[i].second > 0)
                ImGui::TextColored(ImVec4(0.85f, 0.90f, 1.0f, 1.0f), " %d.  %-14s %d", i + 1, leaderboard[i].first.c_str(), leaderboard[i].second);
            else
                ImGui::TextColored(ImVec4(0.45f, 0.50f, 0.60f, 1.0f), " %d.  %-14s --", i + 1, leaderboard[i].first.c_str());
        }

        ImGui::Spacing();
        ImGui::PushFont(Pick(Fonts::medium));
        bool back = Button("BACK", innerW, 44.0f);
        ImGui::PopFont();
        if (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back && result == Result::NONE) GoMain();
        if (profiles.empty() && result == Result::NONE) GoMain();   // the last pilot was deleted
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("ESC: back", alpha);
    return result;
}

// ---------------------------------------------------------------------------------------------
// SETTINGS (same options the pause menu has; the video waits for APPLY)
// ---------------------------------------------------------------------------------------------
TitleMenu::Result TitleMenu::DrawSettings(float alpha, bool canUse) {
    Result result = Result::NONE;
    const float panW = std::max(440.0f, ImGui::GetIO().DisplaySize.x * 0.27f);

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_set", "SETTINGS", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;

        ImGui::Text("Music Volume");
        ImGui::SetNextItemWidth(innerW);
        if (ImGui::SliderFloat("##mv", &SaveData::current.musicVolume, 0.0f, 1.0f)) result = Result::VOLUMES_CHANGED;
        ImGui::Text("SFX Volume");
        ImGui::SetNextItemWidth(innerW);
        if (ImGui::SliderFloat("##sv", &SaveData::current.sfxVolume, 0.0f, 1.0f)) result = Result::VOLUMES_CHANGED;

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.45f, 0.88f, 1.0f, 1.0f), "VIDEO");

        ImGui::Text("Resolution");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(innerW - 100.0f);
        ImGui::Combo("##res", &pendingResIndex, SaveData::kResolutionLabels, SaveData::kResolutionCount);

        ImGui::Checkbox("Fullscreen", &pendingFullscreen);

        ImGui::Text("Sync");
        ImGui::SameLine();
        if (ImGui::RadioButton("Adaptive##vs", pendingVsync == -1)) pendingVsync = -1;
        ImGui::SameLine();
        if (ImGui::RadioButton("VSync##vs",    pendingVsync ==  1)) pendingVsync =  1;
        ImGui::SameLine();
        if (ImGui::RadioButton("Off##vs",      pendingVsync ==  0)) pendingVsync =  0;

        // The frame cap only matters when Sync is Off
        ImGui::Text("Frame Cap");
        ImGui::SameLine();
        {
            static const char* capLabels[] = { "Uncapped", "240 FPS", "144 FPS", "120 FPS", "60 FPS" };
            static const int   capValues[] = { 0, 240, 144, 120, 60 };
            int capIdx = 0;
            for (int ci = 0; ci < 5; ci++) if (capValues[ci] == pendingTargetFPS) { capIdx = ci; break; }
            ImGui::SetNextItemWidth(innerW - 100.0f);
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
        ImGui::Spacing();
        bool back = Button("BACK", innerW, 44.0f);
        ImGui::PopFont();
        if (canUse && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) back = true;
        if (back) GoMain();
    }
    EndPage();
    if (!canUse) ImGui::EndDisabled();
    PopStyle();

    DrawHint("ESC: back", alpha);
    return result;
}

// ---------------------------------------------------------------------------------------------
// CREDITS
// ---------------------------------------------------------------------------------------------
void TitleMenu::DrawCredits(float alpha, bool canUse) {
    const float panW = std::max(440.0f, ImGui::GetIO().DisplaySize.x * 0.26f);

    PushStyle(alpha);
    if (!canUse) ImGui::BeginDisabled();
    if (BeginPage("##tm_cred", "CREDITS", panW)) {
        const float innerW = ImGui::GetContentRegionAvail().x;

        ImGui::PushFont(Pick(Fonts::title));
        CenterText("Muntasir Khan", ImVec4(0.95f, 0.95f, 1.0f, 1.0f));
        ImGui::PopFont();
        ImGui::Spacing();

        static const char* kRoles[] = { "Lead Programmer", "Game Designer", "3D Artist", "Composer & Audio Designer" };
        ImGui::PushFont(Pick(Fonts::medium));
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
