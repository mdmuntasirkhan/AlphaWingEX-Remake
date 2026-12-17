#ifndef SCENEGAME_H
#define SCENEGAME_H

#include "Scene.h"
#include "Vector.h"
#include <Matrix.h>
#include "Sound.h"
#include "Player.h"
#include "Asteroid.h"
#include "Bot01.h"
#include "Bot02.h"
#include "Bot03.h"          // Jacky's Bot03: the red bot that dashes (with after-images) or carries the electric shield
#include "BossSpider.h"
#include "BossBullets.h"
#include "BossArena.h"
#include "BossEncounter.h"
#include "Bullet.h"
#include "Environment.h"
#include "SaveData.h"
#include "SceneSwitcher.h"
#include "LevelDirector.h"
#include "ShardBeacon.h"
#include "DebugOverlay.h"
#include "HUDRenderer.h"
#include "TargetingSystem.h"
#include "CoreHeat.h"
#include "MissileDock.h"
#include "HudAssemble.h"
#include "ShieldFx.h"
#include "ShieldAudio.h"
#include "SoundManager.h"
#include "TitleShot.h"
#include "IntroPost.h"
#include "SpaceJourney.h"
#include "Particles.h"
#include "EnemyShots.h"      // the enemy bullet system (bullet hell)
#include "ShotRenderer.h"
#include "GpuTimer.h"
#include "PowerCells.h"      // the power cells you collect (the currency), each with its own magnetic field
#include "RewindTape.h"      // the last seconds of the game, kept for the death rewind
#include "ShipShatter.h"     // the equipped ship cut into pieces, for the death rewind
#include "DeathRewind.h"     // the death: the ship breaks, time rewinds, the ship rebuilds, RETRY before the jump
#include <array>
#include "CreditsRoll.h"     // the end credits after the Spider boss
#include "MusicCarry.h"      // the title theme on a music player above the scenes (no break when the scene changes)
#include "KeysWidget.h"      // the controls on screen, next to the P key
#include <vector>
#include <memory>
#include "UpgradeTree.h"

#include "Controls.h"

using namespace MATH;
 
union SDL_Event;
class Shader;
class FMOD_AudioManager;

class SceneGame : public Scene {
private:
	// Level scripting — environment mesh chunks, timeline events
	LevelDirector* levelDirector;


	// Assets
	Player* player;
	Asteroid* asteroid;
	Bot01* bot01;
	Bot02* bot02;
	Bot03* bot03;
	BossSpider* bossSpider;
	BossBullets* bossBullets;
	BossArena* bossArena;
	BossEncounter* bossEncounter;   // the flow of the boss section: gate, warning, fight, end
	Bullet* bullet;
	Environment* environment;


	// Shader and Camera
	Shader* shader;
	Matrix4 projectionMatrix;
	Matrix4 viewMatrix;
	bool drawInWireMode;

	// Game state
	bool gameOver;
	int score;

	// Power cells: the currency dropped by enemies (PowerCells.h). shardCount is how many you carry (the save file calls them shards).
	PowerCells powerCells;
	int   shardCount;
	std::vector<PowerCells::Event> cellsCollected;   // this frame (reused, so no new memory every frame)
	std::vector<Vec3>              cellsSnapped;
	mutable std::vector<ShotRenderer::ExtraArc> cellArcs;   // filled while drawing (Render is const)
	mutable std::vector<PowerCells::Arc>        cellLinks;
	// A collected cell flies from the ship to the counter on the HUD; the number only counts it when it lands, so it rolls up
	struct CellFlyer { Vec3 from; float t = 0.0f; int value = 1; };
	std::vector<CellFlyer> cellFlyers;
	float cellCounterPop = 0.0f;                     // 1 when a cell lands on the counter, then it settles
	static constexpr float kCellFlyTime = 0.55f;
	void UpdatePowerCells(float worldDt);                  // SceneGame_Update.cpp
	void DrawCellFlyers(ImDrawList* dl) const;              // SceneGame_Render.cpp


	// Lost shard beacon — satellite placed at death position, recoverable next run
	ShardBeacon* shardBeacon;
	float beaconTriggerTime;
	int  prevLives;


	// The title as one continuous shot: camera, ship pose, star streaks and the menu. Null in the F5 boss test scene.
	TitleShot* titleShot;
	bool TitleOn() const { return titleShot && titleShot->IsActive(); }

	// The death rewind (DeathRewind.h). Only for a ship that can break apart (the EX-S Star for now); the others keep GAME OVER.
	mutable RewindTape rewindTape;      // records about 30 times a second while you play (Render is const, so mutable)
	ShipShatter shipShatter;            // the equipped ship in pieces
	int         shatterShip = -1;       // which ship shipShatter holds (-1 = none)
	DeathRewind deathRewind;
	bool        tapeDue = false;        // this frame goes on the tape
	Vec3        rewindShipPos;          // where the pieces are this frame
	float       rewindZoomNdc[2] = { 0.0f, 0.0f };   // the point the camera push zooms toward (the ship)
	void EnsureShatter();               // cuts the equipped ship into pieces (once per ship)
	bool CanDeathRewind() const;
	void StartDeathRewind();
	void UpdateDeathRewind(float frameDt);   // the clock, the pieces, the point the camera push zooms to; puts the level back when the flight starts
	void ResetRunForRetry();            // the same as TRY AGAIN on the game over screen
	void DrawRewindShip() const;        // the pieces and their outlines

	// The end (CreditsRoll.h): the Spider boss is beaten, the HUD goes, the ship floats on the left, the sky keeps
	// moving and the credits roll. Then back to the title.
	CreditsRoll endCredits;
	Vec3        endCreditsFrom;         // where the ship was when the credits started (it glides to the left quarter)
	float       endCreditsTime = 0.0f;
	bool        endCreditsLeaving = false;
	void StartEndCredits();
	void UpdateEndCredits(float frameDt);
	float RewindFlightEndX() const;     // where the flight into the level leaves the ship (the left quarter)


	// Collecting radius
	static constexpr float kMagnetRadius  = 2.4f;
	static constexpr float kCollectRadius = 0.5f;


	void SpawnShards(const Vec3& pos, int count);
	void ResetBossFight();   // puts the boss section back to the start (Try Again)
	void SaveGame();
	void ApplySaveToWorld();   // puts SaveData::current (the pilot) onto the player, the score, the beacon and the sound
	void ApplyMusicGains();     // sets the title theme and the game music volume: the saved music volume times the fade of each
	void ApplyAudioPrefs();    // passes the saved music and sfx volume on to FMOD and the audio streams
	void Boom(const Vec3& pos, int shardCount);   // an explosion sized by the shards it drops, with a screen shake and a tiny pause
	// The laser gun port, from the middle of the ship: under the nose, behind the red magnet tip (the nose ends at 0.6, the magnet at 0.69)
	static constexpr float kGunX = 0.42f, kGunY = -0.06f;
	void MissileHit(const Vec3& pos);              // a missile hits something: its own heavy impact, a stronger shake and pause
	void AddShake(float amount);                    // amount in parts of the screen (0.006 = a normal kill)
	void DrawLookTuner();                           // F8: sliders for the glow, grain, shake and particles (to tune by eye)
	void DamagePlayer(float amount);   // hurts the player and drops the music pitch for a moment (FMOD)
	void FireLaser(float heat);        // one laser shot: heat, recoil, FMOD sound. Does nothing while overheated or on cooldown.
	void FireMissile();                // one homing missile (right click or Right Shift): heat, recoil. Nothing while overheated or empty.


	// The steps of Update(), in the order Update() calls them (SceneGame_Update.cpp)
	// level timeline, warp, player, enemies, bullets, boss, stars. deltaTime = the world's time (slowed by the shield),
	// playerDt = the player's own time (the ship, its shield, heat and missiles never slow down)
	void UpdateWorld(const float deltaTime, const float playerDt);
	void UpdateShardsAndBeacon(const float deltaTime);   // shard physics, the lost shard beacon, game over check

	// Who hits whom, called in this order from Update() (SceneGame_Collisions.cpp)
	void CollideShotsWithEnemies();   // player lasers and missiles against Bot01 and the asteroids
	void CollideShield();             // the shield bubble: destroys small things, bounces Bot02 and boss bullets
	void CollideReflectedBullets();   // Bot02 bullets that the shield bounced back
	void CollideBodiesWithPlayer();   // asteroids and Bot01 crash into the player
	void CollideBot02();              // shots, crash and bullets around Bot02
	void CollideBoss();               // the spider boss: hits, bullets, dash, death


	// HUD, pause menu, and game-over screen — extracted into HUDRenderer
	HUDRenderer* hudRenderer;

	// The auto focus reticle. Locks onto enemies; lasers and missiles fired during a lock home in on it.
	TargetingSystem* targeting;

	// Core temperature display: the thermal trace in the corner (drawn with ImGui)
	CoreHeat coreHeat;

	// The three missiles as real meshes under the ship (replaces the missile bars in the left panel)
	MissileDock missileDock;

	// The HUD fly-in: nothing is on screen at the start, the pieces float in and snap onto the ship during the opening jump
	HudAssemble hudAssemble;
	bool titleWarpStarted = false;   // the title has started the one long opening jump
	bool titleSkyStaged = false;     // the title's black hole and gas giant are placed in the space journey

	// The look of the game: the whole picture goes through a camera lens (glow, grain, dark edges, the shake),
	// and the effects are glowing particles (Particles.h)
	mutable IntroPost post;
	bool  postReady = false;
	SpaceJourney& journey = SpaceJourney::Shared();   // the ONE space of the whole game (intro, logos, title, level): it never restarts
	bool  shopWarp = false;         // the Q warp is on (it becomes Jacky's shop): it keeps its old 2D streaks, the sky hides
	bool  journeyReady = false;
	mutable Particles particles;
	EnemyShots           enemyShots;     // every bullet of the new enemies (one pool)
	mutable ShotRenderer shotRenderer;   // draws them
	float                shotTime = 0.0f;   // seconds, for the bullets' flicker and spin
	void UpdateEnemyShots(float worldDt);   // moves them, the hits on the player (SceneGame_Update.cpp)
	struct Look {
		bool  on        = true;     // the lens on or off (F8 tuner), to compare
		float glow      = 0.85f;    // how strong the glow is
		float threshold = 0.55f;    // only light brighter than this glows (lower = more things glow)
		float grain     = 0.025f;   // film grain
		float vignette  = 0.35f;    // dark edges
		float fringe    = 0.0f;     // color fringe at the edges (off: it made red and blue ghost edges on the ship)
		float shake     = 1.0f;     // how strong the screen shake is (0 = off)
		float hitStop   = 1.0f;     // how long the tiny pause on a kill is (0 = off)
		float particles = 1.0f;     // brightness of the particles
		// The look of the game (P key cycles it): 0 = smooth, 1 = pixel art (full color), 2 = amber screen (pixel art in
		// 4 shades of amber, red for danger), 3 = ASCII art. Each look has its own menus too (Theme.h).
		int   style      = 1;
		// Pixel art: the world is drawn small, then blown up with sharp square pixels.
		int   pixelSize  = 3;       // how many screen pixels one big pixel covers (2 = fine, 6 = very chunky)
		float colorSteps = 8.0f;    // shades per color (8 = like an old console). 0 = all colors
		float dither     = 0.5f;    // checker pattern between two shades (keeps the glass shield and faint glow visible)
		// ASCII art: every small box of the screen becomes a letter (brightness picks the letter, edges get | / _ \)
		int   asciiSize  = 1;       // 1 to 4: 1 = small letters (6 x 12 pixels), 2, 3, 4 = 2, 3, 4 times bigger (whole steps keep them sharp)
		float asciiEdge  = 0.22f;   // lower = more outline letters
		float asciiWind  = 1.0f;    // how much the letters keep moving (waves, flicker, space dust)
	} look;
	mutable GpuTimer gpuTimer;      // F8: how many milliseconds the graphics card spends on each part of the frame
	double lookBadgeTime = -100.0;  // when P was last pressed (ImGui time), the look badge shows for a moment after that
	void DrawLookBadge();           // the small "SMOOTH  PIXEL  AMBER  ASCII" bar at the top that shows which look is on
	void DrawLookWidget();          // the P key in the bottom left corner, always on screen: it goes down when P is held (click it too)
	KeysWidget keysWidget;      // TAB Q W E / A S D R-SHIFT / SPACE next to the P key, each key goes down while held
	float keyPress = 0.0f, keyVel = 0.0f, keyFlash = 0.0f;   // the P key spring (0 = up, 1 = down) and the flash after a look change
	int   keyLastStyle = -1;
	bool  showLookTuner = false;
	float shakeAmount = 0.0f;       // how strong the shake is right now (it fades out by itself)
	float shakeX = 0.0f, shakeY = 0.0f;
	float hitStopTimer = 0.0f;      // while above 0 the world stands still (a kill feels heavy)
	// Slow motion pause (like Cyberpunk): pausing does not freeze the world, time slides down to 5 percent speed
	// and keeps crawling behind the menu; unpausing slides it back up to 1. Every world timer uses deltaTime * timeScale.
	float timeScale = 1.0f;
	static constexpr float kPauseTimeScale = 0.05f;   // how slow the world gets while paused (0.05 = 20 times slower)
	static constexpr float kSlowDownRate   = 7.0f;    // how fast it slides down when you pause (bigger = faster)
	static constexpr float kSpeedUpRate    = 4.0f;    // how fast it comes back when you unpause (a little softer)

	// Shield slow motion: the moment the shield goes on, the WORLD glides into slow motion (enemies, bullets, asteroids, the sky)
	// and stays slow the whole time the shield is held, a little deeper near the end, when the shield is almost empty.
	// Everything slows like the pause slow motion, your lasers and missiles too, so you can watch them fly and aim.
	// Only the ship itself (steering, shield, heat, lock-on) keeps the normal time, so the shield does not last longer.
	// When the shield goes off, the world eases back to normal speed while the shield recharges.
	float shieldTimeScale = 1.0f;
	static constexpr float kShieldSlowOn      = 0.25f;   // the world's speed while the shield is on (0.25 = four times slower)
	static constexpr float kShieldSlowEnd     = 0.18f;   // and at the very end, when the shield is almost empty
	static constexpr float kShieldSlowDeepen  = 0.60f;   // how much of the shield is used before it starts to go from On to End
	static constexpr float kShieldSlowFollow  = 5.0f;    // how fast it glides in when the shield goes on (5 = most of the way in half a second)
	static constexpr float kShieldSlowRecover = 1.8f;    // how fast the world comes back when the shield goes off (about 1.5 seconds)
	float lookTime = 0.0f;          // seconds, moves the grain

	// Electricity around the shield. It follows how much of the shield is used (not the heat).
	ShieldFx shieldFx;

	// The shield sounds (ShieldUseLinear, Electricity, Explode), in step with shieldFx
	ShieldAudio shieldAudio;

	// FMOD audio (dynamic music and sound effects), same setup as SceneMain
	std::unique_ptr<FMOD_AudioManager> FMOD_manager = nullptr;
	float hitPitchTimeRemain = 0.0f;

	// Shard upgrades (keys 1, 2, 3). Each upgrade costs 5 shards times its count, so every count starts at 1.
	int upgradeThrustPowerCount = 1;
	int upgradeMaxHealthCount = 1;
	int upgradeHealthRegenCount = 1;


	// Auto save
	float autoSaveTimer;
	static constexpr float kAutoSaveInterval = 10.0f;


	// Phase-based enemy progression — driven by PHASE_CHANGE events in the level script
	int currentPhase;

	// Boss test mode F5 skips the normal level script so only the boss is tested
	bool bossTestMode;

	// Explosion cooldown
	float explosionCooldown;
	float explosionCooldownTimer;


	// Audio — streams are borrowed from soundManager, not owned here
	SoundManager* soundManager;
	SDL_AudioStream* bgmPlayer;
	Sound*           titleTheme = nullptr;   // (not used any more: the title theme plays on MusicCarry)
	bool             titleMusicCarried = false;   // the theme was still playing from the end credits when this title started
	bool             musicPhase2 = false;         // the game music's phase (FMOD "intensive"), with a gap between the switch points
	float            musicPhaseHold = 0.0f;       // seconds before the music phase may switch again
	float            bossShockTimer = 0.0f;       // the boss body shocks the ship at most every 0.6 s (SceneGame_Collisions)
	static constexpr float kBossShockDamage = 15.0f;   // one shock from touching the boss body
	int              levelMusicPhase = 1;         // the normal level's music, set by MUSIC_PHASE events: 1 build (riser), 2 beat
	float            titleMusicGain = 0.0f;  // 0 to 1, how loud the title theme is (the title sets it)
	float            gameMusicGain  = 1.0f;  // 0 to 1, how loud the FMOD game music is (1 when there is no title)
	bool             gameMusicStarted = false;
	SDL_AudioStream* sfxPlayer;
	SDL_AudioStream* sfxLaserHitStream;
	Sound* sfxLaser;
	Sound* sfxLaserHit;
	Sound* sfxExplosion;
	Sound* sfxMissileHit;
	Sound* sfxShieldHit;
	float musicVolume;
	float sfxVolume;


	// Cooldown prevents sound spam when bullets bounce rapidly off shield
	float shieldHitCooldownTimer;
	static constexpr float kShieldHitCooldown = 0.4f;


	// Pause
	bool gamePaused;


	// Debug overlay — toggled with F9
	DebugOverlay* debugOverlay;
	bool          showDebugOverlay;


	// Hold Q to warp
	bool  Q_Held;
	float Q_HoldTimer;


	// Smoothly restores full player speed after warp ends
	bool  prevWarping;
	float postWarpTimer;
	static constexpr float kPostWarpEaseDuration = 2.5f;


	// F10 toggles Camera debug window
	bool  showCameraDebug;
	float debugCameraFOV;
	float currentAspect;


	// Hover — selectSound played on a low-gain stream
	SDL_AudioStream* hoverStream;
	Sound*           uiClickSound;

	UpgradeTree upgradeTree;
	static constexpr int kStartingUpgradeLevels = 5;
	std::array<UpgradeTree::Upgrade, 3> startingUpgradeChoices{};
	bool choosingStartingUpgrade = false;
	void RollStartingUpgrades();
	void PrepareStartingUpgrade();
	void DrawStartingUpgradeMenu();
	bool upgradeMenuOpen = false;
	float upgradeMenuTime = 0.0f;
	void CloseUpgradeMenu();

	// for starting upgrade menu
	static constexpr bool enableStartingUpgradeMenu = false;

public:
	// bossTestMode defaults to false, so the normal game is built the same way as before
	explicit SceneGame(bool bossTestMode_ = false);
	virtual ~SceneGame();

	virtual bool OnCreate() override;
	virtual void OnDestroy() override;
	virtual void Update(const float deltaTime) override;
	virtual void RenderBackground() override;
	virtual void Render() const override;
	virtual void HandleEvents(const SDL_Event& sdlEvent) override;
	virtual void OnVideoChanged(int w, int h) override;
	virtual void DrawGui() override;
};

#endif // SCENEGAME_H
