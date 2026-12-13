#include "Player.h"
#include "MeshPaths.h"
#include "Mesh.h"
#include "GameConstants.h"
#include <MMath.h>
#include <glew.h>
#include <iostream>
#include <stdexcept>

Player::Player() :  mesh { nullptr },
					cockpitMesh { nullptr },
					attachmentMesh { nullptr },
					thrustMesh { nullptr },
					damageFlashMesh { nullptr },
					speed { 5.0f }, 
					health { 100 }, 
					maxHealth { 100 }, 
					regenHealth {0.0f},
					lives { 3 },
					heatLevel { 0.0f },
					heatLockdown { false },
					velocity{ 0.0f, 0.0f, 0.0f },
					thrustPower { 15.0f },
					friction { 8.0f },
					maxSpeed { 10.0f },
					shieldActive { false },
					shieldTimer { 0.0f },
					shieldDuration { 10.0f },
					shieldRechargeRate { 1.0f },
					shieldMesh { nullptr },
					shieldSweepTimer { 0.0f },
					shieldSweepPeriod { 1.2f },
					shieldYRadius { 2.5f },
					shieldZRadius { 3.0f },
					shieldGlowRadius { 1.4f },
					rollAngle            { 0.0f },
					rollVelocity         { 0.0f },
					rollStiffness        { 100.0f },
					rollDamping          { 16.0f },
					maxRollAngle         { 5.0f },
					thrustTimer          { 0.0f },
					damageFlashTimer	 { 0.0f },
					sfxStream            { nullptr },
					sfxShieldPhase01     { nullptr },
					sfxShieldPhase02     { nullptr },
					sfxShieldRecharged   { nullptr },
					sfxShieldDrain       { nullptr },
					prevShieldCharge     { 1.0f },
					prevShieldRecharging { false },
					shieldPhase01Cooldown   { 0.0f },
					shieldPhase02Cooldown   { 0.0f },
					shieldRechargedCooldown { 0.0f },
					heatRecovery{ kBaseHeatRecovery },
					maxHeat{ 100.0f }
{
	// leave Empty
}

Player::~Player() {}

bool Player::OnCreate(const char* meshFile) {
	// Alpha Wing Mesh
	mesh = new Mesh(meshFile);
	if (mesh->OnCreate() == false) {
		std::cout << "Player mesh not found!\n";
		return false;
	}

	// Cockpit mesh
	cockpitMesh = new Mesh(MeshPath::kPlayerCockpit);
	if (cockpitMesh->OnCreate() == false) {
		std::cout << "Cockpit mesh not found!\n";
		return false;
	}

	// Magnet attachment mesh
	attachmentMesh = new Mesh(MeshPath::kPlayerAttachment);
	if (attachmentMesh->OnCreate() == false) {
		std::cout << "Attachment mesh not found!\n";
		return false;
	}

	// Shield Mesh
	shieldMesh = new Mesh(MeshPath::kPlayerShield);
	if (shieldMesh->OnCreate() == false) {
		std::cout << "Shield mesh not found!\n";
		return false;
	}

	// Thrust Mesh
	thrustMesh = new Mesh(MeshPath::kPlayerThrust);
	if (thrustMesh->OnCreate() == false) {
		std::cout << "Thrust mesh not found!\n";
		return false;
	}

	
	damageFlashMesh = new Mesh(MeshPath::kQuad);
	if (damageFlashMesh->OnCreate() == false) {
		std::cout << "Thrust mesh not found!\n";
		return false;
	}


	// The Hangar ships. They are extras: if a file is missing the game still runs with Alpha Wing EX.
	{
		const char* files[3][2] = { { nullptr, nullptr },
		                            { MeshPath::kShipFighter, MeshPath::kShipFighterGlow },
		                            { MeshPath::kShipStar,    MeshPath::kShipStarGlow } };
		for (int i = 1; i < 3; i++) {
			try {
				Mesh* m = new Mesh(files[i][0]);
				m->OnCreate();
				hangarMesh[i] = m;
				Mesh* g = new Mesh(files[i][1]);
				g->OnCreate();
				hangarGlow[i] = g;
			} catch (const std::exception&) {
				std::cout << "Hangar ship " << i << " not found, it stays locked to Alpha Wing EX\n";
			}
		}
	}

	pos = Vec3(0.0f, 0.0f, -10.0f);
	modelMatrix = MMath::translate(pos) *
				  MMath::scale(0.5f, 0.5f, 0.5f);

	sfxShieldPhase01 = new Sound("audio/sfx/AWshieldPhase01.wav");
	sfxShieldPhase01->OnCreate();
	sfxShieldPhase02 = new Sound("audio/sfx/AWshieldPhase02.wav");
	sfxShieldPhase02->OnCreate();
	sfxShieldRecharged = new Sound("audio/sfx/AWshieldRecharged.wav");
	sfxShieldRecharged->OnCreate();
	sfxShieldDrain = new Sound("audio/sfx/AWshieldDrain.wav");
	sfxShieldDrain->OnCreate();

	return true;
}

void Player::OnDestroy() {
	// Alpha Wing Mesh
	if (mesh) {
		mesh->OnDestroy();
		delete mesh;
		mesh = nullptr;
	}
	if (cockpitMesh) {
		cockpitMesh->OnDestroy();
		delete cockpitMesh;
		cockpitMesh = nullptr;
	}
	if (attachmentMesh) {
		attachmentMesh->OnDestroy();
		delete attachmentMesh;
		attachmentMesh = nullptr;
	}
	// Shield Mesh
	if (shieldMesh) {
		shieldMesh->OnDestroy();
		delete shieldMesh;
		shieldMesh = nullptr;
	}

	// Thrust Mesh
	if (thrustMesh) {
		thrustMesh->OnDestroy();
		delete thrustMesh;
		thrustMesh = nullptr;
	}

	for (int i = 0; i < 3; i++) {
		if (hangarMesh[i]) { hangarMesh[i]->OnDestroy(); delete hangarMesh[i]; hangarMesh[i] = nullptr; }
		if (hangarGlow[i]) { hangarGlow[i]->OnDestroy(); delete hangarGlow[i]; hangarGlow[i] = nullptr; }
	}
	shipModel = 0;

	if (damageFlashMesh) {
		damageFlashMesh->OnDestroy();
		delete damageFlashMesh;
		damageFlashMesh = nullptr;
	}

	if (sfxShieldPhase01)   { sfxShieldPhase01->OnDestroy();   delete sfxShieldPhase01;   sfxShieldPhase01   = nullptr; }
	if (sfxShieldPhase02)   { sfxShieldPhase02->OnDestroy();   delete sfxShieldPhase02;   sfxShieldPhase02   = nullptr; }
	if (sfxShieldRecharged) { sfxShieldRecharged->OnDestroy(); delete sfxShieldRecharged; sfxShieldRecharged = nullptr; }
	if (sfxShieldDrain)     { sfxShieldDrain->OnDestroy();     delete sfxShieldDrain;     sfxShieldDrain     = nullptr; }
}

void Player::HandleEvents(const SDL_Event& sdlEvent) {
	if (sdlEvent.type == SDL_EVENT_KEY_DOWN) {
		switch (sdlEvent.key.scancode) {
		case SDL_SCANCODE_E:
			if (!GetHeatLockdown())
			{
				ActivateShield();
			}
			break;
		default:
			break;
		}
	}
}

void Player::Update(float deltaTime) {

	// Movement Logic read keyboard everyframe
	const bool* keys = SDL_GetKeyboardState(nullptr);

	Vec3 inputDir(0.0f, 0.0f, 0.0f);
	if (!inputEnabled) keys = nullptr;   // paused: no steering, the ship just drifts with the slowed world
	if (keys && keys[SDL_SCANCODE_W]) inputDir.y += 1.0f;
	if (keys && keys[SDL_SCANCODE_S]) inputDir.y -= 1.0f;
	if (keys && keys[SDL_SCANCODE_A]) inputDir.x -= 1.0f;
	if (keys && keys[SDL_SCANCODE_D]) inputDir.x += 1.0f;

	// Push the ship
	velocity += inputDir * thrustPower * deltaTime;

	// Friction
	velocity -= velocity * friction * deltaTime;

	// Speed cap and Normalized
	float currentSpeed = sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
	if (currentSpeed > maxSpeed) {
		velocity = velocity * (maxSpeed / currentSpeed) ;
	}

	// Move the position
	pos += velocity * deltaTime;

	// Screen Boundary — dynamic bounds computed from the current aspect ratio via GameConst::ComputeWorldBounds()
	if (pos.x < -GameConst::kWorldBoundX) { pos.x = -GameConst::kWorldBoundX; velocity.x = 0.0f; }
	if (pos.x >  GameConst::kWorldBoundX) { pos.x =  GameConst::kWorldBoundX; velocity.x = 0.0f; }
	if (pos.y < -GameConst::kWorldBoundY) { pos.y = -GameConst::kWorldBoundY; velocity.y = 0.0f; }
	if (pos.y >  GameConst::kWorldBoundY) { pos.y =  GameConst::kWorldBoundY; velocity.y = 0.0f; }

	// flash the screen red briefly when damaged
	if (damageFlashTimer > 0.0f) {
		damageFlashTimer -= deltaTime;
		if (damageFlashTimer < 0.0f) {
			damageFlashTimer = 0.0f;
		}
	}


	thrustTimer += deltaTime;

	float targetRoll = inputDir.y * maxRollAngle;
	rollVelocity += (-rollStiffness * (rollAngle - targetRoll) - rollDamping * rollVelocity) * deltaTime;
	rollAngle    += rollVelocity * deltaTime;

	modelMatrix = MMath::translate(pos) *
				  MMath::rotate(rollAngle, Vec3(0.0f, 0.0f, 1.0f)) *
				  MMath::scale(0.3f, 0.3f, 0.3f);

	if (shieldActive) {
		// the last 20 percent can run slower (a scene sets this), so the warning phases last longer
		const float drain = (shieldTimer >= kLateDrainFrom * shieldDuration) ? shieldLateDrainRate : 1.0f;
		shieldTimer += deltaTime * drain;
		IncreaseHeatLevel(shieldHeatPerSecond * deltaTime);   // per second now, not per frame
		if (shieldTimer >= shieldDuration) {
			shieldTimer        = shieldDuration;
			shieldActive       = false;
			shieldRechargeRate = rechargeRate90 * shieldRechargeMultiplier; // expired = worst penalty
		}

		else if (GetHeatLockdown())
		{
			shieldActive = false;
		}
	} else if (shieldTimer > 0.0f) {
		shieldTimer -= deltaTime * shieldRechargeRate * shieldRechargeMultiplier;
		if (shieldTimer <= 0.0f) {
			shieldTimer        = 0.0f;
			shieldRechargeRate = rechargeRateBase * shieldRechargeMultiplier; // fully recharged, reset rate
		}
	}

	// Shield phase transition sounds
	if (sfxStream) {
		float curCharge     = GetShieldChargeFraction();
		bool  curRecharging = IsShieldRecharging();

		if (shieldPhase01Cooldown    > 0.0f) shieldPhase01Cooldown    -= deltaTime;
		if (shieldPhase02Cooldown    > 0.0f) shieldPhase02Cooldown    -= deltaTime;
		if (shieldRechargedCooldown  > 0.0f) shieldRechargedCooldown  -= deltaTime;

		// Phase sounds — drain direction only (charge falling through threshold)
		if (shieldCheckpointSounds && shieldPhase01Cooldown <= 0.0f &&
			prevShieldCharge > 0.20f && curCharge <= 0.20f) {
			sfxShieldPhase01->Play(sfxStream);
			shieldPhase01Cooldown = kShieldPhaseCooldown;
		}
		if (shieldCheckpointSounds && shieldPhase02Cooldown <= 0.0f &&
			prevShieldCharge > 0.10f && curCharge <= 0.10f) {
			sfxShieldPhase02->Play(sfxStream);
			shieldPhase02Cooldown = kShieldPhaseCooldown;
		}
		// Fully depleted — shield expired (charge hit 0)
		if (shieldCheckpointSounds && prevShieldCharge > 0.01f && curCharge <= 0.01f) {
			sfxShieldDrain->Play(sfxStream);
		}
		if (shieldRechargedCooldown <= 0.0f &&
			prevShieldRecharging && !curRecharging && !shieldActive) {
			sfxShieldRecharged->Play(sfxStream);
			shieldRechargedCooldown = kShieldRechargedCooldown;
		}

		prevShieldCharge     = curCharge;
		prevShieldRecharging = curRecharging;
	}

	// heatLevel over 100 = lockdown
	if (heatLevel >= maxHeat)
	{
		heatLevel = maxHeat;
		heatLockdown = true;
	}

	// heatLevel cooldown
	if (heatLevel > 0.0f)
	{
		heatLevel -= heatCoolPerSecond * (heatRecovery / kBaseHeatRecovery) * deltaTime;           // per second now, not per frame

		if (heatLevel <= 0.0f) {
			heatLevel = 0.0f;
			heatLockdown = false;
		}
	}

	flashTimeRemain -= deltaTime;
	if (flashTimeRemain < 0.0f) {
		isGotHit = false;
		flashTimeRemain = 0.0f;
	}
}


void Player::RenderLifeIcon(Shader* shader, const Matrix4& projectionMatrix, const Matrix4& viewMatrix,
							const Matrix4& model, float shade) const {
	glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
	glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);
	glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, model);
	glUniform1f(shader->GetUniformID("emissive"), 0.0f);
	if (shipModel != 0) { RenderHangarShip(shader, 1.0f, 1.0f, 1.0f, shade, false); return; }   // a Hangar ship: its colors are in the mesh
	glUniform4f(shader->GetUniformID("color"), 0.72f * shade, 0.76f * shade, 0.82f * shade, 1.0f);
	mesh->Render();
	glUniform4f(shader->GetUniformID("color"), 0.10f * shade, 0.45f * shade, 1.0f * shade, 1.0f);
	cockpitMesh->Render();
	glUniform4f(shader->GetUniformID("color"), 0.72f * shade, 0.05f * shade, 0.08f * shade, 1.0f);
	attachmentMesh->Render();
}

void Player::Render(Shader* shader,
					const Matrix4& projectionMatrix,
					const Matrix4& viewMatrix) const {

	// Send matrices to shader
	glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
	glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);
	glUniformMatrix4fv(shader->GetUniformID("modelMatrix"),	1, GL_FALSE, modelMatrix);

	float shipBodyR = 0.72f;
	float shipBodyG = 0.76f;
	float shipBodyB = 0.82f;

	float overheatedR = 1.0f;
	float overheatedG = 0.1f;
	float overheatedB = 0.1f;
	
	// Flash the ship red if it is overheated, otherwise display its color as normal
	// Uses the sine waves for the pulsing red flash
	if (GetHeatLockdown())
	{
		float t = (std::sin(heatLevel * 0.25f) + 1.0f) * 0.5f;

		shipBodyR = shipBodyR + (overheatedR - shipBodyR) * t;
		shipBodyG = shipBodyG + (overheatedG - shipBodyG) * t;
		shipBodyB = shipBodyB + (overheatedB - shipBodyB) * t;
	}
	else if (IsHit() && !GetHeatLockdown()) {
		float t = flashTimeRemain / flashDuration;
		shipBodyR = shipBodyR + (overheatedR - shipBodyR) * t;
		shipBodyG = shipBodyG + (overheatedG - shipBodyG) * t;
		shipBodyB = shipBodyB + (overheatedB - shipBodyB) * t;
	}

	if (shipModel != 0) {
		// A Hangar ship: one mesh with its own colors, so the uniform color is only the tint (white = as built).
		// The heat and hit flashes tint it the same way they tint the silver body.
		RenderHangarShip(shader, shipBodyR / 0.72f, shipBodyG / 0.76f, shipBodyB / 0.82f, 1.0f, true);
	} else {
	// Ship body — cool metallic silver (Phong shading)
	glUniform4f(shader->GetUniformID("color"), shipBodyR, shipBodyG, shipBodyB, 1.0f);
	mesh->Render();

	// Cockpit — electric blue (Phong)
	glUniform4f(shader->GetUniformID("color"), 0.10f, 0.45f, 1.0f, 1.0f);
	cockpitMesh->Render();

	// Magnet attachment — deep crimson body (Phong)
	glUniform4f(shader->GetUniformID("color"), 0.72f, 0.05f, 0.08f, 1.0f);
	attachmentMesh->Render();

	// Attachment magnetic field — faint cyan additive glow (idle state)
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glUniform1f(shader->GetUniformID("emissive"), 1.0f);
	glUniform4f(shader->GetUniformID("color"), 0.0f, 0.7f, 1.0f, 0.18f);
	attachmentMesh->Render();
	glUniform1f(shader->GetUniformID("emissive"), 0.0f);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	}   // end of Alpha Wing EX (cockpit and magnet are its own parts)

	// Thrust glow — additive blend so it lights up rather than paints over.
	// Only Alpha Wing EX has this flame: the Hangar ships have their own glowing engines (their glow mesh).
	if (shipModel == 0) {
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	// Two overlapping sine waves give an organic, non-repeating flicker
	float pulse = 0.75f + 0.15f * sinf(thrustTimer * 11.0f)
	                    + 0.10f * sinf(thrustTimer *  7.3f);
	glUniform1f(shader->GetUniformID("emissive"), 1.0f);
	glUniform4f(shader->GetUniformID("color"), 1.0f, 0.45f * pulse, 0.05f, pulse);
	thrustMesh->Render();
	glUniform1f(shader->GetUniformID("emissive"), 0.0f);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	}

	// Shield Mesh
	if (shieldActive) {
		// Turn ON transparency;
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);

		glUniform1f(shader->GetUniformID("emissive"), 3.0f);        // 3 = the shield look: clear metal shell with a hexagon energy grid
		glUniform1f(shader->GetUniformID("fxTime"), thrustTimer);   // moves the waves (thrustTimer just counts seconds)
		glUniform1f(shader->GetUniformID("pixelArt"), pixelArt ? 1.0f : 0.0f);   // pixel art: bigger hexagons, so they do not vanish
		glUniform4f(shader->GetUniformID("color"), 0.0f, 0.9f, 1.0f, 1.0f);

		Matrix4 shieldMatrix = MMath::translate(pos) *
							   MMath::rotate(rollAngle, Vec3(0.0f, 0.0f, 1.0f)) *
							   MMath::scale(0.3f, 0.3f, 0.3f);

		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"),
							   1, GL_FALSE, shieldMatrix);
		
		//glUniform1f(shader->GetUniformID("alphaValue"), 0.2f);	// 20% visible

		// Shield Mesh
		shieldMesh->Render();

		// Reset alpha back to 1.0 for everything else
		//glUniform1f(shader->GetUniformID("alphaValue"), 1.0f);
		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glUniform1f(shader->GetUniformID("pixelArt"), 0.0f);

		// Restore state
		glDisable(GL_CULL_FACE);
		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
	}

	if (damageFlashTimer > 0.0f && damageFlashMesh != nullptr) {
		float maxAlpha = 0.4f;
		float currentAlpha = (damageFlashTimer / kFlashDuration) * maxAlpha;

		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);
		glDisable(GL_DEPTH_TEST);

		// using the identity matrix to have the quad fill the screen
		Matrix4 identity;
		glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, identity);
		glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, identity);
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, identity);

		glUniform1f(shader->GetUniformID("emissive"), 2.0f); // enters the 1.5f condition in the frag shader
		glUniform4f(shader->GetUniformID("color"), 1.0f, 0.0f, 0.0f, currentAlpha);

		damageFlashMesh->Render();

		// restore previous state so anything rendered after Player doesnt get messed up
		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glEnable(GL_DEPTH_TEST);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
}

// A Hangar ship: the body (lit, colors from the mesh), then its glowing parts on top (engine cores, energy lines)
void Player::RenderHangarShip(Shader* shader, float tintR, float tintG, float tintB, float shade, bool glow) const {
	glUniform4f(shader->GetUniformID("color"), tintR * shade, tintG * shade, tintB * shade, 1.0f);
	hangarMesh[shipModel]->Render();
	if (!glow || !hangarGlow[shipModel]) return;

	// The glow parts sit exactly on the body, so they are added on top (additive, depth equal passes, no depth write)
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glDepthFunc(GL_LEQUAL);
	const float pulse = 0.80f + 0.12f * sinf(thrustTimer * 9.0f) + 0.08f * sinf(thrustTimer * 5.3f);   // the same kind of flicker as the flame
	glUniform1f(shader->GetUniformID("emissive"), 2.0f);   // flat color times the mesh colors (alphaWingFrag.glsl)
	glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 1.0f, pulse);
	hangarGlow[shipModel]->Render();
	glUniform1f(shader->GetUniformID("emissive"), 0.0f);
	glDepthFunc(GL_LESS);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

void Player::TakeDamage(float amount) {
	if (shieldActive)
	{
		return;
	}
	if (lives <= 0) return;

	damageFlashTimer = kFlashDuration;

	health -= amount;
	if (health <= 0.0f) {
		lives--;
		health = maxHealth;
	}

	isGotHit = true;
	flashTimeRemain = flashDuration;
}

void Player::ActivateShield() {
	if (shieldActive) {
		// Deactivate — lock in recharge rate based on usage at this moment
		float usagePct = shieldTimer / shieldDuration;
		if      (usagePct >= 0.9f) shieldRechargeRate = rechargeRate90 * shieldRechargeMultiplier;
		else if (usagePct >= 0.8f) shieldRechargeRate = rechargeRate80 * shieldRechargeMultiplier;
		else                       shieldRechargeRate = rechargeRateBase * shieldRechargeMultiplier;
		shieldActive = false;
	} else if (shieldTimer < shieldDuration) {
		// Activate — any charge remaining is enough
		shieldActive     = true;
		shieldSweepTimer = 0.0f;
	}
}

void Player::Reset() {
	health = maxHealth;
	lives = 3;
	pos = Vec3(0.0f, 0.0f, -10.0f);
	velocity = Vec3(0.0f, 0.0f, 0.0f);
	rollAngle = 0.0f;
	rollVelocity = 0.0f;
	shieldActive       = false;
	shieldTimer        = 0.0f;
	shieldRechargeRate = rechargeRateBase * shieldRechargeMultiplier;
	thrustTimer = 0.0f;
}

// Used by the title shot: the ship floats where the title wants it, banked and pitched, with its engine glow alive
void Player::SetPresentationPose(const Vec3& p, float bankDeg, float pitchDeg, float deltaTime, float yawDeg) {
	pos = p;
	velocity = Vec3(0.0f, 0.0f, 0.0f);
	rollAngle = 0.0f;
	rollVelocity = 0.0f;
	thrustTimer += deltaTime;
	modelMatrix = MMath::translate(pos) *
				  MMath::rotate(yawDeg,   Vec3(0.0f, 1.0f, 0.0f)) *
				  MMath::rotate(pitchDeg, Vec3(0.0f, 0.0f, 1.0f)) *
				  MMath::rotate(bankDeg,  Vec3(1.0f, 0.0f, 0.0f)) *
				  MMath::scale(0.3f, 0.3f, 0.3f);
}
