#include "Bot03.h"
#include "MeshPaths.h"
#include "GameConstants.h"
#include <MMath.h>
#include <glew.h>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <algorithm>

// Wave cycle table — STANDARD (5-bot) → PINCER (top+bottom pair) → SHIELDED (missile-blocker)
static constexpr Bot03WaveDesc kWaves[] = {
    { Bot03WaveType::STANDARD, 5, 10.0f },
    { Bot03WaveType::PINCER,   2,  0.0f },
    { Bot03WaveType::SHIELDED, 1,  0.0f },
	{ Bot03WaveType::DASH,	   1,  0.0f },
};
static constexpr int kWaveCount = 4;

Bot03::Bot03() :
	bot03Mesh{ nullptr },
	bot03ThrustMesh{ nullptr },
	fragmentMesh{ nullptr },
	shieldMesh{ nullptr },
	thrustTimer{ 0.0f },
	bot03SteerForce{ 10.0f },
	bot03YDamping{ 1.5f },
	bot03YMaxSpeed{ 8.0f },
	bot03Speed{ 1.2f },
	bot03SpawnTimer{ 0.0f },
	bot03SpawnInterval{ 10.0f },
	totalTime{ 0.0f },
	waveSize{ 0 },
	waveSpawned{ 0 },
	currentWaveIndex{ 0 },
	currentWaveType{ Bot03WaveType::STANDARD },
	spawningEnabled{ true }
{
}

Bot03::~Bot03() {}

bool Bot03::OnCreate(const char* meshFile, const char* fragmentMeshFile) {
	bot03Mesh = new Mesh(meshFile);
	if (bot03Mesh->OnCreate() == false) {
		std::cout << "Bot03 mesh not found!\n";
		return false;
	}

	bot03ThrustMesh = new Mesh(MeshPath::kBot01Thrust);
	if (bot03ThrustMesh->OnCreate() == false) {
		std::cout << "Bot03 thrust mesh not found!\n";
		return false;
	}

	fragmentMesh = new Mesh(fragmentMeshFile);
	if (fragmentMesh->OnCreate() == false) {
		std::cout << "Bot03 fragment mesh not found!\n";
		return false;
	}

	shieldMesh = new Mesh(MeshPath::kPlayerShield);
	if (shieldMesh->OnCreate() == false) {
		std::cout << "Bot03 shield mesh not found!\n";
		return false;
	}

	return true;
}

void Bot03::OnDestroy() {
	if (bot03Mesh) {
		bot03Mesh->OnDestroy();
		delete bot03Mesh;
		bot03Mesh = nullptr;
	}
	if (bot03ThrustMesh) {
		bot03ThrustMesh->OnDestroy();
		delete bot03ThrustMesh;
		bot03ThrustMesh = nullptr;
	}
	if (fragmentMesh) {
		fragmentMesh->OnDestroy();
		delete fragmentMesh;
		fragmentMesh = nullptr;
	}
	if (shieldMesh) {
		shieldMesh->OnDestroy();
		delete shieldMesh;
		shieldMesh = nullptr;
	}
	bot03Positions.clear();
	bot03XVelocities.clear();
	bot03YVelocities.clear();
	bot03XKnockbackVels.clear();
	bot03HP.clear();
	bot03HitTimers.clear();
	bot03HasShield.clear();
	bot03ShieldActive.clear();
	bot03ShieldOnCooldown.clear();
	bot03ShieldTimer.clear();
	bot03ShieldCooldownTimer.clear();
	bot03Ages.clear();
	debris.clear();
	bot03CanDash.clear();
	bot03DashState.clear();
	bot03ShieldFx.clear();
	bot03AfterImages.clear();
}

void Bot03::SpawnBot03(float x, float y, bool hasShield, bool canDash) {
	bot03Positions.push_back(Vec3(x, y, GameConst::kWorldZ));
	bot03XVelocities.push_back(0.0f);
	bot03YVelocities.push_back(0.0f);
	bot03XKnockbackVels.push_back(0.0f);
	bot03HP.push_back(kHP);
	bot03HitTimers.push_back(0.0f);
	bot03HasShield.push_back(hasShield);
	bot03ShieldActive.push_back(false);
	bot03ShieldOnCooldown.push_back(false);
	bot03ShieldTimer.push_back(0.0f);
	bot03ShieldCooldownTimer.push_back(0.0f);
	bot03Ages.push_back(0.0f);
	bot03CanDash.push_back(canDash);
	bot03DashState.push_back({ canDash, canDash ? NextDashInterval() : 0.0f });
	bot03ShieldFx.emplace_back();
}

void Bot03::Update(float deltaTime, float playerX, float playerY) {
	totalTime   += deltaTime;
	thrustTimer += deltaTime;

	for (auto& image : bot03AfterImages) {
		image.lifeTime -= deltaTime;
	}

	bot03AfterImages.erase(std::remove_if(bot03AfterImages.begin(), bot03AfterImages.end(), 
		[](const AfterImage& image) {return image.lifeTime <= 0.0f; }), bot03AfterImages.end());

	// the next waiting wave starts when the screen has no Bot03 left
	if (spawningEnabled && waveSpawned >= waveSize && bot03Positions.empty() && !pendingWaves.empty()) {
		const Bot03WaveDesc w = pendingWaves.front();
		pendingWaves.erase(pendingWaves.begin());
		currentWaveType    = w.type;
		waveSize           = w.count;
		waveSpawned        = 0;
		bot03SpawnTimer    = 0.0f;
		bot03SpawnInterval = w.interval;
	}

	if (spawningEnabled && waveSpawned < waveSize) {
		if (currentWaveType == Bot03WaveType::PINCER) {
			// Spawn top and bottom simultaneously on first tick of the wave
			if (waveSpawned == 0) {
				SpawnBot03(GameConst::kSpawnX,  4.5f, false, false);
				SpawnBot03(GameConst::kSpawnX, -4.5f, false, false);
				waveSpawned = 2;
			}
		} else if (currentWaveType == Bot03WaveType::SHIELDED) {
			if (waveSpawned == 0) {
				float spawnY = SpreadY();
				SpawnBot03(GameConst::kSpawnX, spawnY, true, false);
				waveSpawned = 1;
			}
		}
		else if (currentWaveType == Bot03WaveType::DASH) {
			if (waveSpawned == 0) {
				float spawnY = SpreadY();
				SpawnBot03(GameConst::kSpawnX, spawnY, false, true);
				waveSpawned = 1;
			}
		}
		else {
			// STANDARD: timer-based, one bot per interval
			bot03SpawnTimer += deltaTime;
			if (bot03SpawnTimer >= bot03SpawnInterval) {
				bot03SpawnTimer = 0.0f;
				float spawnY = SpreadY();
				SpawnBot03(GameConst::kSpawnX, spawnY, false, false);
				waveSpawned++;
			}
		}
	}

	for (int i = 0; i < (int)bot03Positions.size(); i++) {
		// Missile knockback — decays fast, kept separate so it doesn't fight the chase spring
		bot03Positions[i].x += bot03XKnockbackVels[i] * deltaTime;
		bot03XKnockbackVels[i] *= expf(-kKnockbackDecay * deltaTime);
		if (fabsf(bot03XKnockbackVels[i]) < 0.01f) bot03XKnockbackVels[i] = 0.0f;

		// Every bot keeps its distance: it flies in, then hovers in front of the player (about 5 units to the
		// right), following the player up and down, so there is time to see what it does and to fight it.
		// After kStayTime seconds it gives up and flies off to the left, so the screen never fills up.
		// Bots also push away from each other a little, so they never fly inside one another.
		static constexpr float kSlowingRadius  = 14.0f;
		static constexpr float kStandoffX      = 5.0f;    // how far in front of the player it hovers
		static constexpr float kStayTime       = 10.0f;   // seconds before it leaves
		static constexpr float kSeparation     = 2.6f;    // bots closer than this push apart (clearly one above the other)
		bot03Ages[i] += deltaTime;
		const bool leaving = bot03Ages[i] > kStayTime + (bot03HasShield[i] ? 2.0f : 0.0f);
		float targetX = leaving ? GameConst::kCullX - 5.0f : playerX + kStandoffX + (bot03HasShield[i] ? 0.5f : 0.0f);
		float farSpd  = leaving ? 6.0f : (bot03HasShield[i] ? 5.0f : 7.0f);
		float nearSpd = leaving ? 6.0f : (bot03HasShield[i] ? 0.3f : 0.6f);
		float dx   = targetX - bot03Positions[i].x;
		float dy   = playerY - bot03Positions[i].y;
		// the push away from the other bots
		for (int j = 0; j < (int)bot03Positions.size(); j++) {
			if (j == i) continue;
			const float sx = bot03Positions[i].x - bot03Positions[j].x, sy = bot03Positions[i].y - bot03Positions[j].y;
			const float d = sqrtf(sx * sx + sy * sy);
			if (d < kSeparation && d > 0.0001f) {
				const float k = (kSeparation - d) / kSeparation * 14.0f * deltaTime;
				bot03XVelocities[i] += sx / d * k;
				bot03YVelocities[i] += sy / d * k * 2.2f;   // mostly up and down, so they spread over the height
			}
		}
		float dist = sqrtf(dx * dx + dy * dy);
		float t    = dist / kSlowingRadius;
		if (t > 1.0f) t = 1.0f;
		float dynamicMaxSpeed = nearSpd + (farSpd - nearSpd) * t;

		// X spring chase + gentle leftward drift so bots eventually leave the screen
		float xForce = bot03SteerForce * dx
		             - bot03YDamping   * bot03XVelocities[i]
		             - 1.5f;
		bot03XVelocities[i] += xForce * deltaTime;
		if (bot03XVelocities[i] >  dynamicMaxSpeed) bot03XVelocities[i] =  dynamicMaxSpeed;
		if (bot03XVelocities[i] < -dynamicMaxSpeed) bot03XVelocities[i] = -dynamicMaxSpeed;
		bot03Positions[i].x += bot03XVelocities[i] * deltaTime;

		// Dashes
		DashState& dash = bot03DashState[i];
		float steeringTime = deltaTime;
		if (dash.enabled) {
			float dashFrameTime = deltaTime;
			const float wait = dash.timeUntilDash;
			dash.timeUntilDash -= deltaTime;
			if (dash.remaining <= 0.0f && dash.timeUntilDash <= 0.0f) {
				dashFrameTime = deltaTime - std::max(0.0f, wait);
				dash.remaining = kDashDuration;
				dash.afterImageTimer = 0.0f;
				dash.timeUntilDash += NextDashInterval();
				bot03YVelocities[i] = 0.0f;
			}
			if (dash.remaining > 0.0f) { // make sure the bot03 doesn't dash out of bound
				const float dashTime = std::min(dash.remaining, dashFrameTime);
				const float bound = GameConst::kWorldBoundY;

				while (dash.afterImageTimer < dashTime) {
					Vec3 imagePos = bot03Positions[i];
					imagePos.y = std::clamp(imagePos.y + dash.direction * kDashSpeed * dash.afterImageTimer, -bound, bound);

					bot03AfterImages.push_back({ imagePos, kAfterimageLifeTime });
					dash.afterImageTimer += kAfterimageInterval;
				}
				dash.afterImageTimer -= dashTime;

				bot03Positions[i].y = std::clamp(bot03Positions[i].y + dash.direction * kDashSpeed * dashTime, -bound, bound);
				dash.remaining -= dashTime;
				if (dash.remaining > 0.0f) continue;
				dash.direction = -dash.direction;
				steeringTime = dashFrameTime - dashTime;
			}
		}

		// Y spring chase
		float yForce = bot03SteerForce * dy
		             - bot03YDamping   * bot03YVelocities[i];
		bot03YVelocities[i] += yForce * steeringTime;
		if (bot03YVelocities[i] >  dynamicMaxSpeed) bot03YVelocities[i] =  dynamicMaxSpeed;
		if (bot03YVelocities[i] < -dynamicMaxSpeed) bot03YVelocities[i] = -dynamicMaxSpeed;
		bot03Positions[i].y += bot03YVelocities[i] * steeringTime;
	}
	for (int i = (int)bot03Positions.size() - 1; i >= 0; i--) {
		// The dasher does not just leave: when it flies off the left side it comes back in from the right
		// and hovers again, over and over, until the player kills it (not during the boss, then it leaves for good).
		if (bot03Positions[i].x < GameConst::kCullX && bot03CanDash[i] && returnEnabled && pendingWaves.empty()) {
			bot03Positions[i].x     = GameConst::kSpawnX;
			bot03XVelocities[i]     = 0.0f;
			bot03XKnockbackVels[i]  = 0.0f;
			bot03Ages[i]            = 0.0f;   // a fresh stay in front of the player
			continue;
		}
		if (bot03Positions[i].x < GameConst::kCullX) {
			bot03Positions          .erase(bot03Positions.begin()          + i);
			bot03XVelocities        .erase(bot03XVelocities.begin()        + i);
			bot03YVelocities        .erase(bot03YVelocities.begin()        + i);
			bot03XKnockbackVels     .erase(bot03XKnockbackVels.begin()     + i);
			bot03HP                 .erase(bot03HP.begin()                 + i);
			bot03HitTimers          .erase(bot03HitTimers.begin()          + i);
			bot03HasShield          .erase(bot03HasShield.begin()          + i);
			bot03ShieldActive       .erase(bot03ShieldActive.begin()       + i);
			bot03ShieldOnCooldown   .erase(bot03ShieldOnCooldown.begin()   + i);
			bot03ShieldTimer        .erase(bot03ShieldTimer.begin()        + i);
			bot03ShieldCooldownTimer.erase(bot03ShieldCooldownTimer.begin() + i);
			bot03Ages.erase(bot03Ages.begin() + i);
			bot03CanDash			.erase(bot03CanDash.begin()				+ i);
			bot03DashState			.erase(bot03DashState.begin()			+ i);
			bot03ShieldFx			.erase(bot03ShieldFx.begin()			+ i);
		}
	}

	for (int i = 0; i < (int)bot03HitTimers.size(); i++) {
		if (bot03HitTimers[i] > 0.0f) {
			bot03HitTimers[i] -= deltaTime;
			if (bot03HitTimers[i] < 0.0f) bot03HitTimers[i] = 0.0f;
		}
	}

	for (int i = (int)debris.size() - 1; i >= 0; i--) {
		debris[i].pos      += debris[i].vel * deltaTime;
		debris[i].angle    += debris[i].spinSpeed * deltaTime;
		debris[i].lifetime -= deltaTime;
		if (debris[i].lifetime <= 0.0f)
			debris.erase(debris.begin() + i);
	}
}

void Bot03::UpdateShields(float deltaTime, const std::vector<Vec3>& missilePositions) {
	for (int i = 0; i < (int)bot03Positions.size(); i++) {
		if (!bot03HasShield[i]) continue;

		if (bot03ShieldActive[i]) {
			bot03ShieldTimer[i] += deltaTime;
			if (bot03ShieldTimer[i] >= kShieldDuration) {
				bot03ShieldActive[i]        = false;
				bot03ShieldOnCooldown[i]    = true;
				bot03ShieldCooldownTimer[i] = 0.0f;
				bot03ShieldTimer[i]         = 0.0f;
			}
		} else if (bot03ShieldOnCooldown[i]) {
			bot03ShieldCooldownTimer[i] += deltaTime;
			if (bot03ShieldCooldownTimer[i] >= kShieldCooldown) {
				bot03ShieldOnCooldown[i]    = false;
				bot03ShieldCooldownTimer[i] = 0.0f;
			}
		} else {
			// Activate when any missile enters proximity range
			const Vec3& pos = bot03Positions[i];
			for (const Vec3& mPos : missilePositions) {
				float dx = mPos.x - pos.x;
				float dy = mPos.y - pos.y;
				if (dx * dx + dy * dy < kShieldProximity * kShieldProximity) {
					bot03ShieldActive[i] = true;
					bot03ShieldTimer[i]  = 0.0f;
					break;
				}
			}
		}
		// the electricity is always there on a shielded bot (a faint crackle, so you can tell it has a shield),
		// and it flares up bright (amber to red) while the shield is really up
		const float usage = bot03ShieldTimer[i] / kShieldDuration;
		bot03ShieldFx[i].Update(deltaTime, bot03ShieldActive[i] ? 0.85f + 0.15f * usage : 0.12f, true, false);
	}
}

void Bot03::Render(Shader* shader,
	const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const {
	glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
	glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);

	// Bot03 body — red, flashes white on hit
	for (int i = 0; i < (int)bot03Positions.size(); i++) {
		if (bot03HitTimers[i] > 0.0f)
			glUniform4f(shader->GetUniformID("color"), 1.0f, 1.0f, 1.0f, 1.0f);
		else
			glUniform4f(shader->GetUniformID("color"), 1.0f, 0.1f, 0.1f, 1.0f);
		Matrix4 m = MMath::translate(bot03Positions[i]) *
			MMath::rotate(180.0f, Vec3(0.0f, 1.0f, 0.0f)) *
			MMath::scale(kScale, kScale, kScale);
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
		bot03Mesh->Render();
	}

	// Bot03 thrust — additive blue electric pulse (faster than player's orange)
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glUniform1f(shader->GetUniformID("emissive"), 1.0f);
	float pulse = 0.65f + 0.25f * sinf(thrustTimer * 20.0f)
	                    + 0.10f * sinf(thrustTimer * 37.0f);
	glUniform4f(shader->GetUniformID("color"), 0.0f, 0.4f * pulse, 1.0f, pulse);
	for (int i = 0; i < (int)bot03Positions.size(); i++) {
		Matrix4 m = MMath::translate(bot03Positions[i]) *
			MMath::rotate(180.0f, Vec3(0.0f, 1.0f, 0.0f)) *
			MMath::scale(kScale, kScale, kScale);
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
		bot03ThrustMesh->Render();
	}
	glUniform1f(shader->GetUniformID("emissive"), 0.0f);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);

	// Shielded bot shields — Fresnel emissive bubble in orange (distinct from player's cyan)
	bool anyShield = false;
	for (int i = 0; i < (int)bot03ShieldActive.size(); i++)
		if (bot03ShieldActive[i]) { anyShield = true; break; }

	if (anyShield) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);
		glUniform1f(shader->GetUniformID("emissive"), 1.0f);
		glUniform4f(shader->GetUniformID("color"), 1.0f, 0.35f, 0.0f, 1.0f);
		for (int i = 0; i < (int)bot03Positions.size(); i++) {
			if (!bot03ShieldActive[i]) continue;
			Matrix4 sm = MMath::translate(bot03Positions[i]) *
			             MMath::rotate(180.0f, Vec3(0.0f, 1.0f, 0.0f)) *
			             MMath::scale(kScale, kScale, kScale);
			glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, sm);
			shieldMesh->Render();
		}
		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glDisable(GL_CULL_FACE);
		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
	}

	// Debris
	if (!debris.empty()) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glDepthMask(GL_FALSE);
		glUniform1f(shader->GetUniformID("emissive"), 1.0f);
		for (int i = 0; i < (int)debris.size(); i++) {
			float alpha = debris[i].lifetime / debris[i].maxLifetime;
			glUniform4f(shader->GetUniformID("color"),
				debris[i].color.x, debris[i].color.y, debris[i].color.z, alpha);
			float ps = debris[i].pieceScale;
			Matrix4 m = MMath::translate(debris[i].pos) *
			            MMath::rotate(debris[i].angle, Vec3(0.0f, 0.0f, 1.0f)) *
			            MMath::scale(ps, ps, ps);
			glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
			fragmentMesh->Render();
		}
		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}

	if (!bot03AfterImages.empty()) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);

		glUniform1f(shader->GetUniformID("emissive"), 2.0f);

		for (const AfterImage& image: bot03AfterImages) {
			const float fade = image.lifeTime / kAfterimageLifeTime;
			const float alpha = 0.3f * fade * fade;

			const Matrix4 im = MMath::translate(image.Position) *
				MMath::rotate(180.0f, Vec3(0.0f, 1.0f, 0.0f)) *
				MMath::scale(kScale, kScale, kScale);

			glUniform4f(shader->GetUniformID("color"), 1.0f, 0.25f, 0.12f, alpha);
			glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, im);
			bot03Mesh->Render();
		}

		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
}

bool Bot03::DamageBot03(int index, int amount) {
	bot03HP[index] -= amount;
	if (bot03HP[index] <= 0) {
		SpawnKillDebris(bot03Positions[index], Vec3(1.0f, 0.2f, 0.2f), amount > 1 ? 10 : 6);
		bot03Positions          .erase(bot03Positions.begin()          + index);
		bot03XVelocities        .erase(bot03XVelocities.begin()        + index);
		bot03YVelocities        .erase(bot03YVelocities.begin()        + index);
		bot03XKnockbackVels     .erase(bot03XKnockbackVels.begin()     + index);
		bot03HP                 .erase(bot03HP.begin()                 + index);
		bot03HitTimers          .erase(bot03HitTimers.begin()          + index);
		bot03HasShield          .erase(bot03HasShield.begin()          + index);
		bot03ShieldActive       .erase(bot03ShieldActive.begin()       + index);
		bot03ShieldOnCooldown   .erase(bot03ShieldOnCooldown.begin()   + index);
		bot03ShieldTimer        .erase(bot03ShieldTimer.begin()        + index);
		bot03ShieldCooldownTimer.erase(bot03ShieldCooldownTimer.begin() + index);
		bot03Ages.erase(bot03Ages.begin() + index);
		bot03CanDash			.erase(bot03CanDash.begin()				+ index);
		bot03DashState			.erase(bot03DashState.begin()			+ index);
		bot03ShieldFx			.erase(bot03ShieldFx.begin()			+ index);
		return true;
	}
	bot03HitTimers[index] = GameConst::kHitFlashDuration;
	SpawnHitDebris(bot03Positions[index], Vec3(1.0f, 0.95f, 0.3f), amount > 1 ? 6 : 3);
	return false;
}

void Bot03::RemoveBot03(int index) {
	SpawnKillDebris(bot03Positions[index], Vec3(1.0f, 0.2f, 0.2f), 6);
	bot03Positions          .erase(bot03Positions.begin()          + index);
	bot03XVelocities        .erase(bot03XVelocities.begin()        + index);
	bot03YVelocities        .erase(bot03YVelocities.begin()        + index);
	bot03XKnockbackVels     .erase(bot03XKnockbackVels.begin()     + index);
	bot03HP                 .erase(bot03HP.begin()                 + index);
	bot03HitTimers          .erase(bot03HitTimers.begin()          + index);
	bot03HasShield          .erase(bot03HasShield.begin()          + index);
	bot03ShieldActive       .erase(bot03ShieldActive.begin()       + index);
	bot03ShieldOnCooldown   .erase(bot03ShieldOnCooldown.begin()   + index);
	bot03ShieldTimer        .erase(bot03ShieldTimer.begin()        + index);
	bot03ShieldCooldownTimer.erase(bot03ShieldCooldownTimer.begin() + index);
	bot03Ages.erase(bot03Ages.begin() + index);
	bot03CanDash			.erase(bot03CanDash.begin()				+ index);
	bot03DashState			.erase(bot03DashState.begin()			+ index);
	bot03ShieldFx			.erase(bot03ShieldFx.begin()			+ index);
}

void Bot03::ResetWave() {
	currentWaveIndex = (currentWaveIndex + 1) % kWaveCount;
	const Bot03WaveDesc& w = kWaves[currentWaveIndex];
	currentWaveType = w.type;
	waveSize        = w.count;
	waveSpawned     = 0;
	bot03SpawnTimer = 0.0f;
}

void Bot03::Reset() {
	pendingWaves.clear();
	waveSize    = 0;
	waveSpawned = 0;
	bot03Positions.clear();
	bot03XVelocities.clear();
	bot03YVelocities.clear();
	bot03XKnockbackVels.clear();
	bot03HP.clear();
	bot03HitTimers.clear();
	bot03HasShield.clear();
	bot03ShieldActive.clear();
	bot03ShieldOnCooldown.clear();
	bot03ShieldTimer.clear();
	bot03ShieldCooldownTimer.clear();
	bot03Ages.clear();
	debris.clear();
	bot03CanDash.clear();
	bot03DashState.clear();
	bot03ShieldFx.clear();
	bot03AfterImages.clear();
	bot03SpawnTimer  = 0.0f;
	totalTime        = 0.0f;
	waveSpawned      = 0;
	currentWaveIndex = 0;
	currentWaveType  = Bot03WaveType::STANDARD;
	waveSize         = 0;
}

void Bot03::TriggerWave(Bot03WaveType type, int count, float interval) {
	// One Bot03 on screen at a time: while one is still there (or a wave is still spawning) the new wave waits
	// its turn (Update starts it when the screen is clear). A waiting wave also stops the dasher from coming back.
	if (!bot03Positions.empty() || waveSpawned < waveSize || !pendingWaves.empty()) {
		pendingWaves.push_back({ type, count, interval });
		return;
	}
	currentWaveType    = type;
	waveSize           = count;
	waveSpawned        = 0;
	bot03SpawnTimer    = 0.0f;
	bot03SpawnInterval = interval;
}

void Bot03::DrawShieldFx(ImDrawList* drawList, const Matrix4& projectionMatrix, const Matrix4& viewMatrix) {
	const ImGuiViewport* viewPort = ImGui::GetMainViewport();
	const Matrix4 vp = projectionMatrix * viewMatrix;

	auto toScreen = [viewPort](const Vec4& clip) {
		return ImVec2(
			viewPort->Pos.x + (0.5f + 0.5f * clip.x / clip.w) * viewPort->Size.x,
			viewPort->Pos.y + (0.5f - 0.5f * clip.y / clip.w) * viewPort->Size.y
		);
	};

	// Use the same shiled like player but with the bot03 scale
	float shieldRadiusX = 3.5f * kScale * 1.06f;
	float shieldRadiusY = 2.5f * kScale * 1.06f;

	for (int i = 0; i < GetCount(); ++i) {
		if (bot03HasShield[i]) {   // every shielded bot shows its electricity (bright while the shield is up)
			Vec4 centerClip = vp * Vec4(bot03Positions[i], 1.0f);
			if (centerClip.w <= 0.0f) continue;

			ImVec2 center = toScreen(centerClip);
			ImVec2 right = toScreen(vp * Vec4(bot03Positions[i] + Vec3(shieldRadiusX, 0.0f, 0.0f), 1.0f));
			ImVec2 top = toScreen(vp * Vec4(bot03Positions[i] + Vec3(0.0f, shieldRadiusY, 0.0f), 1.0f));

			bot03ShieldFx[i].Draw(drawList, center, std::abs(right.x - center.x), std::abs(top.y - center.y));
			
		}
	}
}

float Bot03::NextDashInterval() {
	return kMinDashCoolDown + (std::rand() % 1001) / 1000.0f;
}
// A height for a new bot, away from the bots already on screen: of 10 random heights it takes the one
// that is furthest from all of them, so two bots never come in at about the same height.
float Bot03::SpreadY() const {
	float bestY = -3.5f + (rand() % 701) / 100.0f, bestGap = -1.0f;
	for (int k = 0; k < 10; k++) {
		const float y = -3.5f + (rand() % 701) / 100.0f;
		float gap = 99.0f;
		for (const Vec3& p : bot03Positions) gap = std::min(gap, std::fabs(p.y - y));
		if (gap > bestGap) { bestGap = gap; bestY = y; }
	}
	return bestY;
}
