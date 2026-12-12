#pragma once
#ifndef TITLEMENU_H
#define TITLEMENU_H

#include <functional>
#include <string>
#include <utility>
#include <vector>

// The one menu of the game, drawn on the right side of the title shot.
//
//   MAIN      NEW GAME, LOAD GAME, SETTINGS, CREDITS, EXIT (a clean list, a highlight bar on the choice)
//   NEW GAME  type a pilot name, START MISSION
//   LOAD GAME pick a pilot (X deletes one), the high scores sit under the list
//   SETTINGS  sound, resolution, fullscreen, sync, frame cap
//   CREDITS   who made the game
//
// TitleMenu only draws and reads the mouse and keys. It does not start anything by itself: when a pilot
// is ready it fills SaveData::current and returns START_GAME, and the game scene does the rest.
class TitleMenu {
public:
    enum class Result {
        NONE,
        START_GAME,        // SaveData::current holds the pilot (new or loaded). The scene starts the flight.
        QUIT,              // EXIT was chosen
        VOLUMES_CHANGED    // a sound slider moved, the scene must pass the new volumes on
    };

    TitleMenu();

    // The scene gives the two UI sounds (hover and select)
    void Init(std::function<void()> playHover, std::function<void()> playSelect);

    // Back to the main list with fresh profile data (called when the title starts)
    void Reset();

    // alpha: how visible the menu is (0 to 1). canUse: the menu may take mouse and keys.
    Result Draw(float alpha, bool canUse);

private:
    enum class Page { MAIN, NEW_GAME, LOAD, SETTINGS, CREDITS };
    bool pageOpen = false;   // BeginPage pushed the big menu text (EndPage pops it)
    static constexpr float kPageBottom = 0.93f;   // a page never goes lower than this (part of the screen height); the hint is under it
    int  settingsTab = 0;    // the Settings page: 0 AUDIO, 1 VIDEO, 2 GRAPHICS

    Result DrawMain(float alpha, bool canUse);
    Result DrawNewGame(float alpha, bool canUse);
    Result DrawLoad(float alpha, bool canUse);
    Result DrawSettings(float alpha, bool canUse);
    void   DrawCredits(float alpha, bool canUse);

    // Page window helpers (the transparent box the pages sit in)
    void PushStyle(float alpha);
    void PopStyle();
    bool BeginPage(const char* id, const char* heading, float width);
    void EndPage();
    void DrawHint(const char* text, float alpha);

    void GoMain();
    void RefreshProfiles();
    bool NameTaken(const std::string& name) const;

    // Button that plays the hover and select sounds
    bool Button(const char* label, float w, float h);
    void HoverSound();

    Page page;
    int  selected;
    int  lastSelected;

    std::vector<std::string>                  profiles;
    std::vector<std::pair<std::string, int>>  leaderboard;

    char nameBuf[24];
    bool focusName;
    int  pendingDeleteIndex;

    // settings (video waits for APPLY)
    int  pendingResIndex;
    bool pendingFullscreen;
    int  pendingVsync;
    int  pendingTargetFPS;

    unsigned int lastHoveredId;
    double       lastHoverTime;

    std::function<void()> playHover;
    std::function<void()> playSelect;
};

#endif // TITLEMENU_H
