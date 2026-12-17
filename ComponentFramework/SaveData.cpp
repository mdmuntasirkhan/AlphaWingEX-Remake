#include "SaveData.h"
#include <fstream>
#include <algorithm>   // std::sort
#include <cstdio>      // std::remove
#include <io.h>        // _findfirst / _findnext (MSVC)

SaveData SaveData::current;

bool SaveData::FileExists() const {
    std::ifstream f(GetFilePath());
    return f.good();
}

bool SaveData::Save() const {
    std::ofstream f(GetFilePath());
    if (!f) return false;
    f << "profile "        << profileName    << "\n"
      << "shards "         << shardCount     << "\n"
      << "highscore "      << highScore      << "\n"
      << "health "         << health         << "\n"
      << "lives "          << lives          << "\n"
      << "score "          << score          << "\n"
      << "posx "           << posX           << "\n"
      << "posy "           << posY           << "\n"
      << "wavetime "       << waveTime       << "\n"
      << "startingupgrade " << startingUpgrade << "\n"
      << "haslostshards "  << (hasLostShards ? 1 : 0) << "\n"
      << "lostshardposx "  << lostShardPosX  << "\n"
      << "lostshardposy "  << lostShardPosY  << "\n"
      << "lostshardcount " << lostShardCount << "\n"
      << "deathleveltime " << deathLevelTime << "\n"
      << "musicvolume "    << musicVolume    << "\n"
      << "sfxvolume "      << sfxVolume      << "\n"
      << "fullscreen "     << (fullscreen ? 1 : 0) << "\n"
      << "resindex "       << resolutionIndex      << "\n"
      << "vsyncmode "      << vsyncMode            << "\n";
    return true;
}

bool SaveData::Load(const std::string& name) {
    profileName = name;
    std::ifstream f(GetFilePath());
    if (!f) return false;
    startingUpgrade = -1;
    std::string key;
    while (f >> key) {
        if      (key == "profile")        f >> profileName;
        else if (key == "shards")         f >> shardCount;
        else if (key == "highscore")      f >> highScore;
        else if (key == "health")         f >> health;
        else if (key == "lives")          f >> lives;
        else if (key == "score")          f >> score;
        else if (key == "posx")           f >> posX;
        else if (key == "posy")           f >> posY;
        else if (key == "wavetime")       f >> waveTime;
        else if (key == "startingupgrade") f >> startingUpgrade;
        else if (key == "haslostshards")  { int v; f >> v; hasLostShards = (v != 0); }
        else if (key == "lostshardposx")  f >> lostShardPosX;
        else if (key == "lostshardposy")  f >> lostShardPosY;
        else if (key == "lostshardcount") f >> lostShardCount;
        else if (key == "deathleveltime") f >> deathLevelTime;
        // the volume is a setting of this computer (settings.dat), not of the pilot: old pilot files still have it, so it is read and ignored
        else if (key == "musicvolume" || key == "sfxvolume") { float ignored; f >> ignored; }
        else if (key == "fullscreen")     { int v; f >> v; fullscreen = (v != 0); }
        else if (key == "resindex")       f >> resolutionIndex;
        else if (key == "vsyncmode")      f >> vsyncMode;
    }
    return true;
}

void SaveData::Reset() {
    shardCount      = 0;
    highScore       = 0;
    health          = 100.0f;
    lives           = 3;
    score           = 0;
    posX            = 0.0f;
    posY            = 0.0f;
    waveTime        = 0.0f;
    startingUpgrade = -1;
    hasLostShards   = false;
    lostShardPosX   = 0.0f;
    lostShardPosY   = 0.0f;
    lostShardCount  = 0;
    deathLevelTime  = 0.0f;
    // (the volume is not reset here: it belongs to this computer, settings.dat, and stays what the player picked)
}

std::vector<std::pair<std::string, int>> SaveData::GetLeaderboard() {
    std::vector<std::pair<std::string, int>> board;
    auto names = GetProfileList();
    for (const auto& name : names) {
        std::ifstream f("profile_" + name + ".dat");
        int hs = 0;
        if (f) {
            std::string key;
            while (f >> key) {
                if (key == "highscore") { f >> hs; break; }
                std::string skip; f >> skip; // consume this key's value
            }
        }
        board.push_back({ name, hs });
    }
    std::sort(board.begin(), board.end(),
        [](const std::pair<std::string, int>& a,
           const std::pair<std::string, int>& b) {
            return a.second > b.second;
        });
    return board;
}

bool SaveData::DeleteProfile(const std::string& name) {
    std::string path = "profile_" + name + ".dat";
    return std::remove(path.c_str()) == 0;
}

void SaveData::SaveMachineSettings() const {
    std::ofstream f("settings.dat");
    if (!f) return;
    f << "musicvolume " << musicVolume              << "\n"
      << "sfxvolume "   << sfxVolume                << "\n"
      << "fullscreen "  << (fullscreen ? 1 : 0)     << "\n"
      << "resindex "    << resolutionIndex           << "\n"
      << "vsyncmode "   << vsyncMode                 << "\n"
      << "targetfps "   << targetFPS                 << "\n"
      << "gfxpreset "   << gfxPreset                 << "\n"
      << "renderscale " << renderScale               << "\n"
      << "glow "        << glowQuality               << "\n"
      << "skydetail "   << skyDetail                 << "\n"
      << "particles "   << particles                 << "\n"
      << "showfps "     << (showFps ? 1 : 0)         << "\n"
      << "showcontrols " << (showControls ? 1 : 0)   << "\n"
      << "ship "        << equippedShip              << "\n";
}

void SaveData::LoadMachineSettings() {
    std::ifstream f("settings.dat");
    if (!f) return;
    std::string key;
    while (f >> key) {
        if      (key == "musicvolume") f >> musicVolume;
        else if (key == "sfxvolume")   f >> sfxVolume;
        else if (key == "fullscreen")  { int v; f >> v; fullscreen = (v != 0); }
        else if (key == "resindex")    f >> resolutionIndex;
        else if (key == "vsyncmode")   f >> vsyncMode;
        else if (key == "targetfps")   f >> targetFPS;
        else if (key == "gfxpreset")   f >> gfxPreset;
        else if (key == "renderscale") f >> renderScale;
        else if (key == "glow")        f >> glowQuality;
        else if (key == "skydetail")   f >> skyDetail;
        else if (key == "particles")   f >> particles;
        else if (key == "showfps")     { int v; f >> v; showFps = (v != 0); }
        else if (key == "showcontrols") { int v; f >> v; showControls = (v != 0); }
        else if (key == "ship")        f >> equippedShip;
        else { std::string skip; f >> skip; }
    }
    // The game always starts with the music and the sound effects at 0.45 or louder: an older settings.dat
    // (0.10 and 0.05 from before) or a lower saved value is raised to 0.45 every time the game starts.
    const float start = kStartVolume;
    musicVolume = std::max(musicVolume, start);
    sfxVolume   = std::max(sfxVolume, start);
}

std::vector<std::string> SaveData::GetProfileList() {
    std::vector<std::string> list;
    struct _finddata_t fd;
    intptr_t h = _findfirst("profile_*.dat", &fd);
    if (h == -1) return list;
    do {
        std::string fname = fd.name;
        // Strip "profile_" (8 chars) prefix and ".dat" (4 chars) suffix
        if (fname.size() > 12)
            list.push_back(fname.substr(8, fname.size() - 12));
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
    return list;
}
