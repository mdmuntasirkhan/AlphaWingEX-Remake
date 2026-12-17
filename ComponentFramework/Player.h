#pragma once
#ifndef PLAYER_H
#define PLAYER_H

#include "Mesh.h"
#include "Shader.h"
#include "Sound.h"
#include <Matrix.h>
#include <Vector.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_audio.h>

using namespace MATH;

union SDL_Event;

class Player {
private:
	Mesh* mesh;
	Mesh* cockpitMesh;
	Mesh* attachmentMesh;
	Mesh* thrustMesh;
	Matrix4 modelMatrix;

	Vec3 pos;
	float speed;

	Mesh* damageFlashMesh;
	float health;
	float maxHealth;
	float regenHealth;
	int lives;
	float maxHeat;
	float heatLevel;
	float heatRecovery;
	bool heatLockdown;

	// Attributes
	Vec3 velocity;
	float thrustPower;
	float friction;
	float maxSpeed;

	// Shield
	Mesh* shieldMesh;
	bool  shieldActive;
	float shieldTimer;       // 0 = full charge; counts up while active, down while recharging
	float shieldDuration;    // seconds to fully deplete from full charge
	float shieldRechargeRate; // multiplier on recharge speed; locked in when shield turns off
	//  < 80% used → kBaseRechargeRate  (fast)
	// ≥ 80% used → kRecharge80Rate    (medium penalty)
	// ≥ 90% or expired → kRecharge90Rate (heavy penalty)
	static constexpr float kBaseRechargeRate  = 1.0f;
	static constexpr float kRecharge80Rate    = 0.5f;
	static constexpr float kRecharge90Rate    = 0.15f;
	float shieldRechargeMultiplier = 1.0f;

	// A scene can change how fast the shield comes back (a bigger number = a shorter wait). These start at the three numbers above.
	float rechargeRateBase = kBaseRechargeRate;
	float rechargeRate80   = kRecharge80Rate;
	float rechargeRate90   = kRecharge90Rate;

	// A scene can slow the shield down for its last 20 percent, so the warning phases last longer.
	// 1.0 = like before (default). 0.4 = the last 20 percent takes 5 s instead of 2 s.
	static constexpr float kLateDrainFrom = 0.8f;   // used amount where the slower part starts
	float shieldLateDrainRate = 1.0f;
	// A scene can turn off the old checkpoint sounds (phase 1 at 80 percent, phase 2 at 90 percent, drain when it runs out).
	bool  shieldCheckpointSounds = true;
	// Heat per SECOND (the old code used a number per frame, so a 144 Hz screen cooled and heated 2.4 times faster).
	// The defaults are the old 60 fps numbers: 0.2 per frame = 12 per second, 0.25 per frame = 15 per second.
	float heatCoolPerSecond   = 12.0f;
	float shieldHeatPerSecond = 15.0f;

	float shieldSweepTimer;
	float shieldSweepPeriod;
	float shieldYRadius;
	float shieldZRadius;
	float shieldGlowRadius;

	// Shield audio
	SDL_AudioStream* sfxStream;
	Sound* sfxShieldPhase01;
	Sound* sfxShieldPhase02;
	Sound* sfxShieldRecharged;
	Sound* sfxShieldDrain;
	float  prevShieldCharge;
	bool   prevShieldRecharging;
	float  shieldPhase01Cooldown;
	float  shieldPhase02Cooldown;
	float  shieldRechargedCooldown;
	static constexpr float kShieldPhaseCooldown     = 1.0f;
	static constexpr float kShieldRechargedCooldown = 2.0f;

	static constexpr float flashDuration = 0.1f;

	static constexpr float kBaseHeatRecovery = 0.1f;

	float rollAngle;
	float rollVelocity;
	float rollStiffness;
	float rollDamping;
	float maxRollAngle;

	float thrustTimer;

	bool isGotHit;
	float flashTimeRemain;

	float damageFlashTimer;
	const float kFlashDuration = 0.25f;
	bool pixelArt = false;   // pixel art mode (P key): bigger hexagons on the shield

	// The Hangar ships (ShipCatalog.h). Index 1 and 2 = ship 1 and 2 (0 is the normal mesh above). A missing file stays nullptr.
	Mesh* hangarMesh[3] = { nullptr, nullptr, nullptr };
	Mesh* hangarGlow[3] = { nullptr, nullptr, nullptr };
	int   shipModel = 0;   // which ship is drawn: 0 Alpha Wing EX
	void  RenderHangarShip(Shader* shader, float tintR, float tintG, float tintB, float shade, bool glow) const;
	bool inputEnabled = true;   // W A S D steer the ship (off while paused)
public:
	Player();
	~Player();

	bool OnCreate(const char* meshFile);
	void OnDestroy();
	void Update(float deltaTime);
	// The ship as a small icon (the lives on the HUD): body, cockpit and magnet, no glow and no shield. shade 0 to 1 darkens it.
	void RenderLifeIcon(Shader* shader, const Matrix4& projectionMatrix, const Matrix4& viewMatrix, const Matrix4& model, float shade) const;
	void Render(Shader* shader,
		const Matrix4& projectionMatrix,
		const Matrix4& viewMatrix) const;
	void HandleEvents(const SDL_Event& sdlEvent);

	// The scene tells the ship when the game is in pixel art mode, so the shield draws hexagons big enough to see
	void SetPixelArt(bool on) { pixelArt = on; }
	void SetInputEnabled(bool on) { inputEnabled = on; }   // off while the game is paused (slow motion behind the menu)
	// Which ship is drawn (ShipCatalog.h). A ship whose mesh did not load falls back to Alpha Wing EX.
	void SetShipModel(int ship) { shipModel = (ship > 0 && ship < 3 && hangarMesh[ship]) ? ship : 0; }
	int  GetShipModel() const { return shipModel; }

	// Getters
	Vec3 GetPosition() const { return pos; }

	float GetHealth() const { return health; }
	float GetThrustPower() const { return thrustPower; }
	float GetMaxHealth() const { return maxHealth; }
	float GetHealthRegen() const { return regenHealth; }
	int GetLives() const { return lives; }
	float GetMaxHeat() const { return maxHeat; }
	float GetHeatLevel() const { return heatLevel; }
	float GetHeatRecovery() const { return heatRecovery; }
	bool GetHeatLockdown() const { return heatLockdown; }
	bool IsHit() const { return isGotHit; }
	float GetMaxShield() const{ return shieldDuration; }
	float GetShieldTimer() const { return shieldTimer; }
	float GetShieldRechargeMult() const { return shieldRechargeMultiplier; }
	bool IsGameOver() const { return lives <= 0; }

	// Damage and Reset
	void TakeDamage(float amount);
	void ApplyImpulse(const Vec3& impulse) { velocity += impulse; }
	Vec3 GetVelocity() const { return velocity; }
	void Reset();

	// State restore (used by save/load system)
	void SetHealth(float h) { health = (h > maxHealth ? maxHealth : h); }
	void SetThrustPower(float tp) { thrustPower = tp; }
	void SetMaxHealth(float maxhp) { maxHealth = maxhp; }
	void SetHealthRegen(float r) { regenHealth = r; }
	void SetLives(int l) { lives  = l; }
	void SetPosition(float x, float y) { pos    = Vec3(x, y, -10.0f); velocity = Vec3(0,0,0); }
	void SetMaxShield(float maxs) { shieldDuration = maxs; }
	void SetShieldTimer(float st) { shieldTimer = st; }
	void SetShieldRechargeMult(float smult) { shieldRechargeMultiplier = smult; }
	void SetMaxHeat(float maxh) { maxHeat = maxh; }
	void SetHeatRecovery(float hr) { heatRecovery = hr; }

	// The title shot places the ship with a free bank and pitch (degrees), without input or physics
	void SetPresentationPose(const Vec3& p, float bankDeg, float pitchDeg, float deltaTime, float yawDeg = 0.0f);

	// Shield
	void SetSFXStream(SDL_AudioStream* stream) { sfxStream = stream; }
	void SetShieldLateDrainRate(float rate)    { shieldLateDrainRate = rate; }          // 1.0 = normal, lower = the last 20 percent lasts longer
	void SetShieldRechargeRates(float base, float used80, float used90) { rechargeRateBase = base; rechargeRate80 = used80; rechargeRate90 = used90; }
	void SetShieldCheckpointSounds(bool on)    { shieldCheckpointSounds = on; }        // the old phase 1, phase 2 and drain sounds
	void SetHeatRates(float coolPerSecond, float shieldPerSecond) { heatCoolPerSecond = coolPerSecond; shieldHeatPerSecond = shieldPerSecond; }
	void  ActivateShield();
	bool  IsShieldActive()     const { return shieldActive; }
	bool  IsShieldRecharging() const { return !shieldActive && shieldTimer > 0.0f; }
	float GetShieldChargeFraction()  const { return 1.0f - (shieldTimer / shieldDuration); }
	// Elliptical collision half-axes: mesh bounds (±3.5 X, ±2.5 Y) × render scale 0.3
	float GetShieldRadiusX() const { return 1.05f; }
	float GetShieldRadiusY() const { return 0.75f; }

	// Heat Level Increase
	void IncreaseHeatLevel(float heatIncrease) { heatLevel += heatIncrease; }

	void MoveTo(float x, float y) { pos = Vec3(x, y, -10.0f); }
	void LoseLife() { if (lives > 0) { lives--; health = maxHealth; } }
};

#endif // !PLAYER_H
