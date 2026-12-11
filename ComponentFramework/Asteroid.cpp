#include "Asteroid.h"
#include "GameConstants.h"
#include <MMath.h>
#include <glew.h>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include "MeshPaths.h"

namespace {
	// The middle of every break piece (in the rock's own space), measured when the pieces were cut.
	// A piece is placed so its middle sits exactly where it was in the whole rock, then it flies away from the rock's middle.
	const float kPieceCenter[Asteroid::kVariants][Asteroid::kPieces][3] = {
		{ {  0.2190f,  0.1702f,  0.2155f }, { -0.1105f, -0.1719f,  0.2979f }, {  0.1171f, -0.2037f, -0.1683f }, {  0.2165f,  0.2275f, -0.2431f }, { -0.4140f,  0.0137f, -0.0884f } },
		{ {  0.1341f, -0.3212f, -0.0286f }, { -0.3633f,  0.0572f,  0.0123f }, {  0.3844f,  0.0925f, -0.0448f }, { -0.0964f,  0.1671f, -0.2653f }, {  0.0922f,  0.0928f,  0.3504f } },
		{ { -0.2898f, -0.1161f, -0.1828f }, { -0.1568f,  0.0730f,  0.3482f }, {  0.3325f, -0.0798f, -0.2837f }, {  0.1289f,  0.3340f, -0.0095f }, {  0.2426f, -0.2972f,  0.1640f } },
	};
	float Rand01() { return (float)rand() / (float)RAND_MAX; }
}

Asteroid::Asteroid() :
	asteroidMesh{ nullptr },
	asteroidSpeed{ 0.9f },
	smallAsteroidSpeed{ 1.6f },
	asteroidSpawnTimer{ 0.0f },
	asteroidSpawnInterval{ 3.2f },
	smallAsteroidSpawnTimer{ 0.0f },
	smallAsteroidSpawnInterval{ 2.0f },
	spawningEnabled{ true }
{
}

Asteroid::~Asteroid() {}

// Loads a mesh only if its file is there (Mesh throws when a file is missing, which would end the game)
Mesh* Asteroid::LoadOptional(const char* path) {
	std::ifstream f(path);
	if (!f.good()) {
		std::cout << "Asteroid: " << path << " not found, using what is there instead\n";
		return nullptr;
	}
	Mesh* m = new Mesh(path);
	if (!m->OnCreate()) { delete m; return nullptr; }
	return m;
}

bool Asteroid::OnCreate(const char* meshFile) {
	asteroidMesh = new Mesh(meshFile);
	if (asteroidMesh->OnCreate() == false) {
		std::cout << "Asteroid mesh not found!\n";
		return false;
	}
	rockMesh[0] = asteroidMesh;
	rockMesh[1] = LoadOptional(MeshPath::kAsteroidB);
	rockMesh[2] = LoadOptional(MeshPath::kAsteroidC);
	const char letters[kVariants] = { 'A', 'B', 'C' };
	for (int v = 0; v < kVariants; v++)
		for (int p = 0; p < kPieces; p++) {
			const std::string path = std::string(MeshPath::kAsteroidPieceDir) + "Asteroid_" + letters[v] + "_Piece" + std::to_string(p + 1) + ".obj";
			pieceMesh[v][p] = LoadOptional(path.c_str());
		}
	return true;
}

void Asteroid::OnDestroy() {
	for (int v = 1; v < kVariants; v++)
		if (rockMesh[v]) { rockMesh[v]->OnDestroy(); delete rockMesh[v]; rockMesh[v] = nullptr; }
	rockMesh[0] = nullptr;                                     // the same as asteroidMesh, deleted just below
	for (int v = 0; v < kVariants; v++)
		for (int p = 0; p < kPieces; p++)
			if (pieceMesh[v][p]) { pieceMesh[v][p]->OnDestroy(); delete pieceMesh[v][p]; pieceMesh[v][p] = nullptr; }
	chunks.clear();
	asteroidVariant.clear();
	smallAsteroidVariant.clear();
	if (asteroidMesh) {
		asteroidMesh->OnDestroy();
		delete asteroidMesh;
		asteroidMesh = nullptr;
	}
	asteroidPositions.clear();
	asteroidAngles.clear();
	asteroidSpinSpeeds.clear();
	asteroidHP.clear();
	asteroidScales.clear();
	asteroidKnockVelX.clear();
	asteroidKnockVelY.clear();
	smallAsteroidPositions.clear();
	smallAsteroidAngles.clear();
	smallAsteroidSpinSpeeds.clear();
	smallAsteroidHP.clear();
	smallAsteroidScales.clear();
	smallAsteroidKnockVelX.clear();
	smallAsteroidKnockVelY.clear();
	debris.clear();
}

void Asteroid::Update(float deltaTime, float /*playerX*/, float /*playerY*/) {
	// Large asteroids
	if (spawningEnabled) asteroidSpawnTimer += deltaTime;
	if (spawningEnabled && asteroidSpawnTimer >= asteroidSpawnInterval) {
		asteroidSpawnTimer = 0.0f;
		float randomY = ((rand() % 25) - 12) * 0.5f; // ±6.0, matches visible Y range
		asteroidPositions.push_back(Vec3(GameConst::kSpawnX, randomY, GameConst::kWorldZ));
		asteroidAngles.push_back(0.0f);
		asteroidSpinSpeeds.push_back((float)((rand() % 121) - 60));
		asteroidHP.push_back(kLargeHP);
		asteroidScales.push_back(kLargeScale);
		asteroidVariant.push_back(rand() % kVariants);
		asteroidKnockVelX.push_back(0.0f);
		asteroidKnockVelY.push_back(0.0f);
	}
	for (int i = 0; i < (int)asteroidPositions.size(); i++) {
		asteroidPositions[i].x += asteroidKnockVelX[i] * deltaTime;
		asteroidPositions[i].y += asteroidKnockVelY[i] * deltaTime;
		asteroidKnockVelX[i] *= expf(-kKnockbackDecay * deltaTime);
		asteroidKnockVelY[i] *= expf(-kKnockbackDecay * deltaTime);
		if (fabsf(asteroidKnockVelX[i]) < 0.01f) asteroidKnockVelX[i] = 0.0f;
		if (fabsf(asteroidKnockVelY[i]) < 0.01f) asteroidKnockVelY[i] = 0.0f;
		asteroidPositions[i].x -= asteroidSpeed * deltaTime;
		asteroidAngles[i]      += asteroidSpinSpeeds[i] * deltaTime;
	}
	for (int i = (int)asteroidPositions.size() - 1; i >= 0; i--) {
		if (asteroidPositions[i].x < GameConst::kCullX) {
			asteroidPositions.erase (asteroidPositions.begin()  + i);
			asteroidAngles.erase    (asteroidAngles.begin()     + i);
			asteroidSpinSpeeds.erase(asteroidSpinSpeeds.begin() + i);
			asteroidHP.erase        (asteroidHP.begin()         + i);
			asteroidScales.erase    (asteroidScales.begin()     + i);
			asteroidVariant.erase   (asteroidVariant.begin()    + i);
			asteroidKnockVelX.erase (asteroidKnockVelX.begin()  + i);
			asteroidKnockVelY.erase (asteroidKnockVelY.begin()  + i);
		}
	}

	// Small asteroids
	if (spawningEnabled) smallAsteroidSpawnTimer += deltaTime;
	if (spawningEnabled && smallAsteroidSpawnTimer >= smallAsteroidSpawnInterval) {
		smallAsteroidSpawnTimer = 0.0f;
		float randomY = ((rand() % 25) - 12) * 0.5f; // ±6.0, matches visible Y range
		smallAsteroidPositions.push_back(Vec3(GameConst::kSpawnX, randomY, GameConst::kWorldZ));
		smallAsteroidAngles.push_back(0.0f);
		smallAsteroidSpinSpeeds.push_back((float)((rand() % 181) - 90));
		smallAsteroidHP.push_back(kSmallHP);
		smallAsteroidScales.push_back(kSmallScale);
		smallAsteroidVariant.push_back(rand() % kVariants);
		smallAsteroidKnockVelX.push_back(0.0f);
		smallAsteroidKnockVelY.push_back(0.0f);
	}
	for (int i = 0; i < (int)smallAsteroidPositions.size(); i++) {
		smallAsteroidPositions[i].x += smallAsteroidKnockVelX[i] * deltaTime;
		smallAsteroidPositions[i].y += smallAsteroidKnockVelY[i] * deltaTime;
		smallAsteroidKnockVelX[i] *= expf(-8.0f * deltaTime);
		smallAsteroidKnockVelY[i] *= expf(-8.0f * deltaTime);
		if (fabsf(smallAsteroidKnockVelX[i]) < 0.01f) smallAsteroidKnockVelX[i] = 0.0f;
		if (fabsf(smallAsteroidKnockVelY[i]) < 0.01f) smallAsteroidKnockVelY[i] = 0.0f;
		smallAsteroidPositions[i].x -= smallAsteroidSpeed * deltaTime;
		smallAsteroidAngles[i]      += smallAsteroidSpinSpeeds[i] * deltaTime;
	}
	for (int i = (int)smallAsteroidPositions.size() - 1; i >= 0; i--) {
		if (smallAsteroidPositions[i].x < GameConst::kCullX) {
			smallAsteroidPositions.erase (smallAsteroidPositions.begin()  + i);
			smallAsteroidAngles.erase    (smallAsteroidAngles.begin()     + i);
			smallAsteroidSpinSpeeds.erase(smallAsteroidSpinSpeeds.begin() + i);
			smallAsteroidHP.erase        (smallAsteroidHP.begin()         + i);
			smallAsteroidScales.erase    (smallAsteroidScales.begin()     + i);
			smallAsteroidVariant.erase   (smallAsteroidVariant.begin()    + i);
			smallAsteroidKnockVelX.erase (smallAsteroidKnockVelX.begin()  + i);
			smallAsteroidKnockVelY.erase (smallAsteroidKnockVelY.begin()  + i);
		}
	}

	// The flying rock pieces and chips: they fly, slow down a little, tumble, and drift with the field
	for (int i = (int)chunks.size() - 1; i >= 0; i--) {
		RockChunk& c = chunks[i];
		c.life -= deltaTime;
		if (c.life <= 0.0f) { chunks[i] = chunks.back(); chunks.pop_back(); continue; }
		c.vel = c.vel * (1.0f / (1.0f + 1.2f * deltaTime));
		c.pos += (c.vel + Vec3(-asteroidSpeed, 0.0f, 0.0f)) * deltaTime;
		c.tumble += c.tumbleSpeed * deltaTime;
	}

	// Debris
	for (int i = (int)debris.size() - 1; i >= 0; i--) {
		debris[i].pos      += debris[i].vel * deltaTime;
		debris[i].angle    += debris[i].spinSpeed * deltaTime;
		debris[i].lifetime -= deltaTime;
		if (debris[i].lifetime <= 0.0f)
			debris.erase(debris.begin() + i);
	}
}

void Asteroid::Render(Shader* shader,
	const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const {
	glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projectionMatrix);
	glUniformMatrix4fv(shader->GetUniformID("viewMatrix"), 1, GL_FALSE, viewMatrix);

	// Large asteroids — orange
	glUniform4f(shader->GetUniformID("color"), 1.0f, 0.3f, 0.0f, 1.0f);
	for (int i = 0; i < (int)asteroidPositions.size(); i++) {
		float s = asteroidScales[i];
		Matrix4 m = MMath::translate(asteroidPositions[i]) *
		            MMath::rotate(asteroidAngles[i], Vec3(0.0f, 0.0f, 1.0f)) *
		            MMath::scale(s, s, s);
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
		const Mesh* rock = rockMesh[asteroidVariant[i]] ? rockMesh[asteroidVariant[i]] : asteroidMesh;
		rock->Render();
	}

	// Small asteroids — grey
	glUniform4f(shader->GetUniformID("color"), 0.6f, 0.6f, 0.6f, 1.0f);
	for (int i = 0; i < (int)smallAsteroidPositions.size(); i++) {
		float s = smallAsteroidScales[i];
		Matrix4 m = MMath::translate(smallAsteroidPositions[i]) *
		            MMath::rotate(smallAsteroidAngles[i], Vec3(0.0f, 0.0f, 1.0f)) *
		            MMath::scale(s, s, s);
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
		const Mesh* rock = rockMesh[smallAsteroidVariant[i]] ? rockMesh[smallAsteroidVariant[i]] : asteroidMesh;
		rock->Render();
	}

	// The rock pieces and chips: solid and lit like the rocks. They shrink away in the last part of their life.
	for (const RockChunk& c : chunks) {
		const float t = c.life / c.maxLife;                          // 1 when born, 0 when gone
		const float s = c.scale * std::min(1.0f, t / 0.35f);
		if (c.large) glUniform4f(shader->GetUniformID("color"), 1.0f, 0.3f, 0.0f, 1.0f);
		else         glUniform4f(shader->GetUniformID("color"), 0.6f, 0.6f, 0.6f, 1.0f);
		Matrix4 m;
		const Mesh* mesh = nullptr;
		if (c.piece >= 0) {
			// a break piece: turn it around its own middle, then put its middle where the chunk is
			const float* pc = kPieceCenter[c.variant][c.piece];
			m = MMath::translate(c.pos) * MMath::rotate(c.angleZ, Vec3(0.0f, 0.0f, 1.0f)) * MMath::rotate(c.tumble, c.axis) *
			    MMath::scale(s, s, s) * MMath::translate(-pc[0], -pc[1], -pc[2]);
			mesh = pieceMesh[c.variant][c.piece];
		} else {
			m = MMath::translate(c.pos) * MMath::rotate(c.tumble, c.axis) * MMath::scale(s, s, s);
			mesh = rockMesh[c.variant] ? rockMesh[c.variant] : asteroidMesh;
		}
		if (!mesh) continue;
		glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, m);
		mesh->Render();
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
			asteroidMesh->Render();
		}
		glUniform1f(shader->GetUniformID("emissive"), 0.0f);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
}

// The rock breaks into its 5 pieces. Each piece starts exactly where it was in the whole rock (same turn on the screen),
// then flies away from the rock's middle and tumbles. knock is how the rock was moving (the hit pushes it).
void Asteroid::BreakApart(const Vec3& pos, float angleDeg, float scale, int variant, float knockX, float knockY, bool large) {
	const float a = angleDeg * 3.14159265f / 180.0f;
	const float ca = cosf(a), sa = sinf(a);
	for (int p = 0; p < kPieces; p++) {
		if (!pieceMesh[variant][p]) continue;
		const float* pc = kPieceCenter[variant][p];
		// the piece's middle on the screen: turned like the rock, scaled like the rock
		const Vec3 local(pc[0] * scale, pc[1] * scale, pc[2] * scale);
		const Vec3 off(local.x * ca - local.y * sa, local.x * sa + local.y * ca, local.z);
		const float len = sqrtf(off.x * off.x + off.y * off.y) + 0.0001f;
		const float speed = (large ? 2.4f : 1.8f) * (0.75f + 0.5f * Rand01());
		RockChunk c;
		c.variant = variant; c.piece = p; c.large = large;
		c.pos = Vec3(pos.x + off.x, pos.y + off.y, pos.z + off.z);
		c.vel = Vec3(off.x / len * speed + knockX * 0.5f, off.y / len * speed + knockY * 0.5f, 0.0f);
		c.axis = Vec3(Rand01() - 0.5f, Rand01() - 0.5f, Rand01() - 0.5f);
		if (c.axis.x * c.axis.x + c.axis.y * c.axis.y + c.axis.z * c.axis.z < 0.01f) c.axis = Vec3(0.0f, 0.0f, 1.0f);
		c.angleZ = angleDeg;
		c.tumbleSpeed = (Rand01() < 0.5f ? -1.0f : 1.0f) * (90.0f + 180.0f * Rand01());
		c.scale = scale;
		c.maxLife = c.life = 1.3f + 0.5f * Rand01();
		chunks.push_back(c);
	}
}

// Small chips knocked off by a hit: tiny tumbling copies of the rock, thrown back toward where the shot came from
void Asteroid::Chip(const Vec3& pos, float scale, int variant, bool large, int count) {
	for (int i = 0; i < count; i++) {
		const float ang = 3.14159265f * (0.6f + 0.8f * Rand01());          // mostly to the left (the shots come from the left)
		const float speed = 1.5f + 2.0f * Rand01();
		RockChunk c;
		c.variant = variant; c.piece = -1; c.large = large;
		c.pos = Vec3(pos.x - scale * 0.5f, pos.y + (Rand01() - 0.5f) * scale * 0.8f, pos.z);
		c.vel = Vec3(cosf(ang) * speed, sinf(ang) * speed, 0.0f);
		c.axis = Vec3(Rand01() - 0.5f, Rand01() - 0.5f, 0.3f);
		c.tumbleSpeed = 200.0f + 300.0f * Rand01();
		c.scale = scale * (0.10f + 0.06f * Rand01());
		c.maxLife = c.life = 0.5f + 0.4f * Rand01();
		chunks.push_back(c);
	}
}

bool Asteroid::DamageAsteroid(int index, int amount) {
	asteroidHP[index] -= amount;
	if (asteroidHP[index] > 0) {
		Chip(asteroidPositions[index], asteroidScales[index], asteroidVariant[index], true, amount > 1 ? 4 : 2);   // no shrinking: chips break off
		return false;
	}
	{
		BreakApart(asteroidPositions[index], asteroidAngles[index], asteroidScales[index], asteroidVariant[index],
		           asteroidKnockVelX[index], asteroidKnockVelY[index], true);
		asteroidPositions.erase (asteroidPositions.begin()  + index);
		asteroidAngles.erase    (asteroidAngles.begin()     + index);
		asteroidSpinSpeeds.erase(asteroidSpinSpeeds.begin() + index);
		asteroidHP.erase        (asteroidHP.begin()         + index);
		asteroidScales.erase    (asteroidScales.begin()     + index);
		asteroidVariant.erase   (asteroidVariant.begin()    + index);
		asteroidKnockVelX.erase (asteroidKnockVelX.begin()  + index);
		asteroidKnockVelY.erase (asteroidKnockVelY.begin()  + index);
		return true;
	}
}

bool Asteroid::DamageSmallAsteroid(int index, int amount) {
	smallAsteroidHP[index] -= amount;
	if (smallAsteroidHP[index] > 0) {
		Chip(smallAsteroidPositions[index], smallAsteroidScales[index], smallAsteroidVariant[index], false, amount > 1 ? 3 : 1);
		return false;
	}
	{
		BreakApart(smallAsteroidPositions[index], smallAsteroidAngles[index], smallAsteroidScales[index], smallAsteroidVariant[index],
		           smallAsteroidKnockVelX[index], smallAsteroidKnockVelY[index], false);
		smallAsteroidPositions.erase (smallAsteroidPositions.begin()  + index);
		smallAsteroidAngles.erase    (smallAsteroidAngles.begin()     + index);
		smallAsteroidSpinSpeeds.erase(smallAsteroidSpinSpeeds.begin() + index);
		smallAsteroidHP.erase        (smallAsteroidHP.begin()         + index);
		smallAsteroidScales.erase    (smallAsteroidScales.begin()     + index);
		smallAsteroidVariant.erase   (smallAsteroidVariant.begin()    + index);
		smallAsteroidKnockVelX.erase (smallAsteroidKnockVelX.begin()  + index);
		smallAsteroidKnockVelY.erase (smallAsteroidKnockVelY.begin()  + index);
		return true;
	}
}

void Asteroid::RemoveAsteroid(int index) {
	BreakApart(asteroidPositions[index], asteroidAngles[index], asteroidScales[index], asteroidVariant[index],
	           asteroidKnockVelX[index], asteroidKnockVelY[index], true);
	asteroidVariant.erase(asteroidVariant.begin() + index);
	asteroidPositions.erase (asteroidPositions.begin()  + index);
	asteroidAngles.erase    (asteroidAngles.begin()     + index);
	asteroidSpinSpeeds.erase(asteroidSpinSpeeds.begin() + index);
	asteroidHP.erase        (asteroidHP.begin()         + index);
	asteroidScales.erase    (asteroidScales.begin()     + index);
	asteroidKnockVelX.erase (asteroidKnockVelX.begin()  + index);
	asteroidKnockVelY.erase (asteroidKnockVelY.begin()  + index);
}

void Asteroid::RemoveSmallAsteroid(int index) {
	BreakApart(smallAsteroidPositions[index], smallAsteroidAngles[index], smallAsteroidScales[index], smallAsteroidVariant[index],
	           smallAsteroidKnockVelX[index], smallAsteroidKnockVelY[index], false);
	smallAsteroidVariant.erase(smallAsteroidVariant.begin() + index);
	smallAsteroidPositions.erase (smallAsteroidPositions.begin()  + index);
	smallAsteroidAngles.erase    (smallAsteroidAngles.begin()     + index);
	smallAsteroidSpinSpeeds.erase(smallAsteroidSpinSpeeds.begin() + index);
	smallAsteroidHP.erase        (smallAsteroidHP.begin()         + index);
	smallAsteroidScales.erase    (smallAsteroidScales.begin()     + index);
	smallAsteroidKnockVelX.erase (smallAsteroidKnockVelX.begin()  + index);
	smallAsteroidKnockVelY.erase (smallAsteroidKnockVelY.begin()  + index);
}

void Asteroid::Reset() {
	asteroidPositions.clear();
	asteroidAngles.clear();
	asteroidSpinSpeeds.clear();
	asteroidHP.clear();
	asteroidScales.clear();
	asteroidKnockVelX.clear();
	asteroidKnockVelY.clear();
	smallAsteroidPositions.clear();
	smallAsteroidAngles.clear();
	smallAsteroidSpinSpeeds.clear();
	smallAsteroidHP.clear();
	smallAsteroidScales.clear();
	smallAsteroidKnockVelX.clear();
	smallAsteroidKnockVelY.clear();
	asteroidVariant.clear();
	smallAsteroidVariant.clear();
	chunks.clear();
	debris.clear();
	asteroidSpawnTimer      = 0.0f;
	smallAsteroidSpawnTimer = 0.0f;
}
