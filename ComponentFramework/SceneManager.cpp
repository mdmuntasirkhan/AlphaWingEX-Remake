#include <SDL.h>
#include "SceneManager.h"
#include "SaveData.h"
#include "Timer.h"
#include "Window.h"
#include "SceneTestJacky.h"
#include "SceneGame.h"
#include "SceneTestOliver.h"
#include "SceneIntro.h"
#include "SceneLogos.h"
#include "SceneMain.h"
#include "SceneSwitcher.h"



// ImGui
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_opengl3.h"
#include "Fonts.h"
#include <glew.h>
#include <algorithm>

// Keeps a copy of what is on the back buffer, as a texture. SceneManager calls it when the scene changes,
// so the new scene can fade the old picture out (see SceneSwitcher::handoffTex).
static void CaptureHandoff() {
	ImDrawData* dd = ImGui::GetDrawData();
	if (!dd) return;
	const int w = (int)(dd->DisplaySize.x * dd->FramebufferScale.x);
	const int h = (int)(dd->DisplaySize.y * dd->FramebufferScale.y);
	if (w <= 0 || h <= 0) return;
	if (SceneSwitcher::handoffTex) { glDeleteTextures(1, &SceneSwitcher::handoffTex); SceneSwitcher::handoffTex = 0; }
	if (SceneSwitcher::noHandoff) { SceneSwitcher::noHandoff = false; return; }     // the old scene left through black
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glReadBuffer(GL_BACK);
	glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 0, 0, w, h, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	SceneSwitcher::handoffTex = tex;
	SceneSwitcher::handoffW   = w;
	SceneSwitcher::handoffH   = h;
}







SceneManager::SceneManager()
    : currentScene{ nullptr }
    , window{ nullptr }
    , timer{ nullptr }
    , isRunning{ false }
    , vsyncActive{ false }
{
    Debug::Info("Starting the SceneManager", __FILE__, __LINE__);
}

SceneManager::~SceneManager() {
	Debug::Info("Deleting the SceneManager", __FILE__, __LINE__);

	if (currentScene) {
		currentScene->OnDestroy();
		delete currentScene;
		currentScene = nullptr;
	}
	
	if (timer) {
		delete timer;
		timer = nullptr;
	}

	if (window) {
		delete window;
		window = nullptr;
	}
	
}

bool SceneManager::Initialize(std::string name, int width, int height) {

    window = new Window();
    if (!window->OnCreate(name, width, height)) {
        Debug::FatalError("Failed to initialize Window object", __FILE__, __LINE__);
        return false;
    }

    timer = new Timer();

    // ImGui
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGui::StyleColorsDark();

	// Two font sets (see Fonts.h): Exo 2 for the Smooth look, the FSEX302 pixel font for the Pixel and ASCII looks.
	// Falls back to the built-in ImGui default if Exo 2 is missing, and to Exo 2 if the pixel font is missing.
	{
		ImGuiIO& io = ImGui::GetIO();
		Fonts::Set& s = Fonts::smoothSet;
		s.body = io.Fonts->AddFontFromFileTTF("fonts/Exo2-Regular.ttf", 14.0f);
		if (!s.body) {
			io.Fonts->AddFontDefault();
		} else {
			s.medium = io.Fonts->AddFontFromFileTTF("fonts/Exo2-Regular.ttf", 22.0f);
			s.large  = io.Fonts->AddFontFromFileTTF("fonts/Exo2-Regular.ttf", 32.0f);
			s.title  = io.Fonts->AddFontFromFileTTF("fonts/Exo2-Regular.ttf", 40.0f);
			s.huge   = io.Fonts->AddFontFromFileTTF("fonts/Exo2-Regular.ttf", 72.0f);
		}
		Fonts::Set& p = Fonts::pixelSet;
		p.body = io.Fonts->AddFontFromFileTTF("fonts/FSEX302.ttf", 16.0f);
		if (p.body) {
			p.medium = io.Fonts->AddFontFromFileTTF("fonts/FSEX302.ttf", 24.0f);
			p.large  = io.Fonts->AddFontFromFileTTF("fonts/FSEX302.ttf", 32.0f);
			p.title  = io.Fonts->AddFontFromFileTTF("fonts/FSEX302.ttf", 48.0f);
			p.huge   = io.Fonts->AddFontFromFileTTF("fonts/FSEX302.ttf", 64.0f);
		} else {
			p = s;   // no pixel font file: the pixel looks use Exo 2 too
		}
		Fonts::Use(false);   // start smooth (the intro); the game scene switches to its look
	}

	ImGui_ImplSDL3_InitForOpenGL(window->getWindow(), SDL_GL_GetCurrentContext());
	ImGui_ImplOpenGL3_Init("#version 450");

	// Restore machine-level video/audio prefs before the first scene starts.
	// This must come before ApplyVsync so the loaded vsyncMode is used.
	SaveData::current.LoadMachineSettings();

	// Resize window to match saved resolution so OnCreate() projection matrices
	// are never computed against the default 1280x720 startup size.
	// Ultrawide resolutions (5K2K/8K2K) have a different aspect ratio than 16:9
	// and will stretch if the viewport doesn't match the projection on startup.
	window->SetFullscreen(SaveData::current.fullscreen);
	if (!SaveData::current.fullscreen) {
		window->SetSize(
			SaveData::kResolutionW[SaveData::current.resolutionIndex],
			SaveData::kResolutionH[SaveData::current.resolutionIndex]);
	}

	// Adaptive sync (FreeSync / G-Sync) → standard vsync → uncapped
	ApplyVsync(SaveData::current.vsyncMode);

    // The game opens with the team intro (SceneIntro). It goes to the title when it ends or is skipped.
    BuildNewScene(IntroSettings::kPlayAtStart ? SceneID::INTRO : SceneID::GAME);
    return true;
}

void SceneManager::Run() {
	timer->Start();
	isRunning = true;
	while (isRunning) {
		Uint64 frameStart = SDL_GetTicks();

		HandleEvents();
		timer->UpdateFrameTicks();

		// Start ImGui frame
		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplSDL3_NewFrame();
		ImGui::NewFrame();

		// A long frame (a scene that was just loaded, a window drag) must not push the new scene forward in one jump
		currentScene->Update(std::min(timer->GetDeltaTime(), 0.1f));
		currentScene->RenderBackground();
		currentScene->Render();
		currentScene->DrawGui();

		// Drain scene-switch request
		bool sceneChanged = false;
		if (SceneSwitcher::hasPending) {
			sceneChanged = true;
			GameScene gs = SceneSwitcher::pending;
			SceneSwitcher::hasPending = false;
			switch (gs) {
			case GameScene::GAME:   BuildNewScene(SceneID::GAME);   break;
			case GameScene::STG:   BuildNewScene(SceneID::STG);   break;
			case GameScene::JA:    BuildNewScene(SceneID::JA);    break;
			case GameScene::OLI:    BuildNewScene(SceneID::OLI);    break;
			case GameScene::BOSS:   BuildNewScene(SceneID::BOSS);   break;
			case GameScene::MAIN:	BuildNewScene(SceneID::MAIN);	break;
			case GameScene::INTRO:  BuildNewScene(SceneID::INTRO);  break;
			case GameScene::LOGOS:  BuildNewScene(SceneID::LOGOS);  break;
			}
		}

		// Drain video settings request
		if (SceneSwitcher::hasVideoRequest) {
			SceneSwitcher::hasVideoRequest = false;
			// Exit fullscreen BEFORE resizing — SDL glitches if you resize
			// a window that is still in fullscreen mode.
			window->SetFullscreen(SceneSwitcher::videoFullscreen);
			if (!SceneSwitcher::videoFullscreen)
				window->SetSize(SceneSwitcher::videoWidth, SceneSwitcher::videoHeight);
			ApplyVsync(SceneSwitcher::videoVsync);
			// Write ONLY to settings.dat — never to a profile file.
			// Without this, the default profileName="Player" caused
			// profile_Player.dat to be created whenever video was changed
			// on the title screen before any profile was loaded.
			SaveData::current.SaveMachineSettings();
			currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		}

		// Render ImGui
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
		if (sceneChanged) CaptureHandoff();     // the last picture of the old scene, for the new one to fade out

		SDL_GL_SwapWindow(window->getWindow());

		// Frame pacing:
		// When vsync is active, SwapWindow already blocks for the display interval.
		// When vsync is off, cap to targetFPS (0 = uncapped).
		if (!vsyncActive && SaveData::current.targetFPS > 0) {
			Uint64 targetMs = 1000 / (Uint64)SaveData::current.targetFPS;
			Uint64 elapsed  = SDL_GetTicks() - frameStart;
			if (elapsed < targetMs)
				SDL_Delay(static_cast<Uint32>(targetMs - elapsed));
		}
	}
}

void SceneManager::ApplyVsync(int mode) {
	// Try the requested mode; if adaptive (-1) isn't supported, fall back.
	if (SDL_GL_SetSwapInterval(mode)) {
		vsyncActive = (mode != 0);
		SaveData::current.vsyncMode = mode;
	} else if (mode == -1 && SDL_GL_SetSwapInterval(1)) {
		vsyncActive = true;
		SaveData::current.vsyncMode = 1;
	} else {
		SDL_GL_SetSwapInterval(0);
		vsyncActive = false;
		SaveData::current.vsyncMode = 0;
	}
}

void SceneManager::HandleEvents() {
	SDL_Event sdlEvent;
	while (SDL_PollEvent(&sdlEvent)) {
		ImGui_ImplSDL3_ProcessEvent(&sdlEvent);

		if (sdlEvent.type == SDL_EventType::SDL_EVENT_QUIT) {
			isRunning = false;
			return;
		}
		else if (sdlEvent.type == SDL_EVENT_KEY_DOWN) {
			switch (sdlEvent.key.scancode) {
			case SDL_SCANCODE_F1: BuildNewScene(SceneID::STG);   break;
			case SDL_SCANCODE_F2: BuildNewScene(SceneID::JA);    break;
			case SDL_SCANCODE_F3: BuildNewScene(SceneID::GAME);   break;
			case SDL_SCANCODE_F4: BuildNewScene(SceneID::OLI);   break;
			case SDL_SCANCODE_F5: BuildNewScene(SceneID::BOSS);  break;
			case SDL_SCANCODE_F6: BuildNewScene(SceneID::MAIN);  break;
			default: break;
			}
		}
		if (currentScene == nullptr) {
			Debug::FatalError("No currentScene", __FILE__, __LINE__);
			isRunning = false;
			return;
		}
		currentScene->HandleEvents(sdlEvent);
	}
}

bool SceneManager::BuildNewScene(SceneID id) {
    bool status = false;

    if (currentScene != nullptr) {
        currentScene->OnDestroy();
        delete currentScene;
        currentScene = nullptr;
    }

    switch (id) {
    case SceneID::JA:
        currentScene = new SceneJA();
        status = currentScene->OnCreate();
        currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
        break;

    case SceneID::GAME:
        currentScene = new SceneGame();
        status = currentScene->OnCreate();
        currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
        break;

	case SceneID::BOSS:
		currentScene = new SceneGame(true);
		status = currentScene->OnCreate();
		currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		break;

	case SceneID::OLI:
		currentScene = new SceneTestOliver();
		status = currentScene->OnCreate();
		currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		break;

	case SceneID::MAIN:
		currentScene = new SceneMain();
		status = currentScene->OnCreate();
		currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		break;

	case SceneID::INTRO:
		currentScene = new SceneIntro();
		status = currentScene->OnCreate();
		currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		break;

	case SceneID::LOGOS:
		currentScene = new SceneLogos();
		status = currentScene->OnCreate();
		currentScene->OnVideoChanged(window->getWidth(), window->getHeight());
		break;

    default:
        Debug::Error("Unknown scene ID in BuildNewScene", __FILE__, __LINE__);
        currentScene = nullptr;
		return false;
	}

	return true;
}


