#ifndef ASTEROID_H
#define ASTEROID_H

#include "Enemy.h"
#include <vector>

// Manages two parallel pools of scrolling hazards: large orange asteroids and small grey ones.
// There are 3 rock shapes (A, B, C), each asteroid gets one at random. Asteroids keep their size when hit
// (the hitbox always matches the rock). Every hit knocks off small rock chips, and the last hit breaks the
// rock into its 5 real pieces (cut from the same rock in Blender style, closed solids) that fly apart and spin.
// Supports physics-based knockback and configurable spawn rates driven by the level script via SetSpawnRates().
class Asteroid : public Enemy {
public:
	static constexpr int kVariants = 3;            // rock shapes A, B, C
	static constexpr int kPieces   = 5;            // break pieces per rock

	// Hitboxes (ellipse half sizes, world units) for shots, matched to the rock. The rock is 1.47 x about 1.2 at scale 1,
	// so a large one (scale 0.4) is about 0.59 x 0.48 on screen. The boxes are a little bigger, so a shot at the edge counts.
	static constexpr float kLargeHitRX = 0.40f, kLargeHitRY = 0.34f;
	static constexpr float kSmallHitRX = 0.21f, kSmallHitRY = 0.18f;
	static constexpr float kMissileExtra = 0.06f;  // a missile (and a Bot02 shot) hits a little earlier, it is bigger

private:
	Mesh* asteroidMesh;								// rock A (kept for the old glowing debris draw)
	Mesh* rockMesh[kVariants]  = {};                // the 3 rock shapes (B and C fall back to A if a file is missing)
	Mesh* pieceMesh[kVariants][kPieces] = {};       // the break pieces (nullptr if a file is missing: then only chips)

	// A flying piece of rock: a break piece, or a small chip (a tiny copy of a rock) when piece is -1
	struct RockChunk {
		int   variant = 0, piece = -1;
		Vec3  pos;                 // where its middle is
		Vec3  vel;
		Vec3  axis;                // it tumbles around this
		float angleZ = 0.0f;       // the rock's turn on the screen when it broke
		float tumble = 0.0f, tumbleSpeed = 0.0f;
		float scale = 1.0f;
		float life = 0.0f, maxLife = 1.0f;
		bool  large = true;        // orange or gray
	};
	std::vector<RockChunk> chunks;
	std::vector<int> asteroidVariant, smallAsteroidVariant;

	void BreakApart(const Vec3& pos, float angleDeg, float scale, int variant, float knockX, float knockY, bool large);
	void Chip(const Vec3& pos, float scale, int variant, bool large, int count);
	static Mesh* LoadOptional(const char* path);

	static constexpr int   kLargeHP        = 6;     // hits to kill a large asteroid
	static constexpr int   kSmallHP        = 3;     // hits to kill a small asteroid
	static constexpr float kLargeScale     = 0.4f;  // initial uniform scale for large asteroids
	static constexpr float kSmallScale     = 0.2f;  // initial uniform scale for small asteroids
	static constexpr float kKnockbackDecay = 8.0f;  // exponential decay rate for knockback velocity

	// Large Asteroid
	std::vector<Vec3>  asteroidPositions;
	std::vector<float> asteroidAngles;
	std::vector<float> asteroidSpinSpeeds;
	std::vector<int>   asteroidHP;
	std::vector<float> asteroidScales;              // stays at kLargeScale now (asteroids no longer shrink)
	std::vector<float> asteroidKnockVelX;
	std::vector<float> asteroidKnockVelY;

	// Small Asteroids
	std::vector<Vec3>  smallAsteroidPositions;
	std::vector<float> smallAsteroidAngles;
	std::vector<float> smallAsteroidSpinSpeeds;
	std::vector<int>   smallAsteroidHP;
	std::vector<float> smallAsteroidScales;         // stays at kSmallScale now
	std::vector<float> smallAsteroidKnockVelX;
	std::vector<float> smallAsteroidKnockVelY;

	// Spawn Control
	float asteroidSpeed;
	float asteroidSpawnTimer;
	float asteroidSpawnInterval;

	float smallAsteroidSpeed;
	float smallAsteroidSpawnTimer;
	float smallAsteroidSpawnInterval;

	bool  spawningEnabled;

public:
	Asteroid();
	~Asteroid();

	// Lifecycle
	bool OnCreate(const char* meshFile);
	void OnDestroy() override;
	void Update(float deltaTime, float playerX = 0.0f, float playerY = 0.0f) override;
	void Render(Shader* shader,
		const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const override;
	void Reset() override;

	// Getters for collision check in SceneMuntasir
	std::vector<Vec3>& GetAsteroidPositions()      { return asteroidPositions; }
	std::vector<Vec3>& GetSmallAsteroidPositions() { return smallAsteroidPositions; }
	float GetAsteroidSpeed()      const { return asteroidSpeed; }
	float GetSmallAsteroidSpeed() const { return smallAsteroidSpeed; }
	int   GetAsteroidHP(int i) const { return (i >= 0 && i < (int)asteroidHP.size()) ? asteroidHP[i] : 0; }   // for the targeting readout
	static int GetLargeMaxHP() { return kLargeHP; }

	// Level Script Control
	void SetSpawningEnabled(bool enabled) { spawningEnabled = enabled; }
	void SetSpawnRates(float largeInterval, float smallInterval) {
		asteroidSpawnInterval      = largeInterval;
		smallAsteroidSpawnInterval = smallInterval;
	}

	// Damage and removal, returns true if the asteroid was destroyed. 
	bool DamageAsteroid(int index, int amount = 1);
	bool DamageSmallAsteroid(int index, int amount = 1);
	void RemoveAsteroid(int index);
	void RemoveSmallAsteroid(int index);

	// Knockback
	void PushAsteroid(int index, float dx, float dy) {
		if (index >= 0 && index < (int)asteroidKnockVelX.size()) {
			asteroidKnockVelX[index] += dx;
			asteroidKnockVelY[index] += dy;
		}
	}
	void PushSmallAsteroid(int index, float dx, float dy) {
		if (index >= 0 && index < (int)smallAsteroidKnockVelX.size()) {
			smallAsteroidKnockVelX[index] += dx;
			smallAsteroidKnockVelY[index] += dy;
		}
	}
};

#endif // ASTEROID_H
