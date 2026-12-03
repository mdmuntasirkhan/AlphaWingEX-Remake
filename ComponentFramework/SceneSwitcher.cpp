#include "SceneSwitcher.h"

GameScene SceneSwitcher::pending    = GameScene::GAME;
bool      SceneSwitcher::hasPending = false;

bool         SceneSwitcher::noHandoff  = false;
unsigned int SceneSwitcher::handoffTex = 0;
int          SceneSwitcher::handoffW   = 0;
int          SceneSwitcher::handoffH   = 0;

bool SceneSwitcher::hasVideoRequest = false;
bool SceneSwitcher::videoFullscreen = false;
int  SceneSwitcher::videoWidth      = 1280;
int  SceneSwitcher::videoHeight     = 720;
int  SceneSwitcher::videoVsync      = -1;
