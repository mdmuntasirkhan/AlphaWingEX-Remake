#ifndef BULLET_H
#define BULLET_H

#include "Mesh.h"
#include "Shader.h"
#include <Matrix.h>
#include <Vector.h>
#include <vector>
#include "LaserBolts.h"

using namespace MATH;

// What a homing missile is currently locked onto — ordered by threat (highest first)
enum class MissileTargetType {
	NONE,
	ASTEROID,
	BOT01,
	BOT02,
	BOT03
};

class Bullet {
private:
	mutable LaserBolts bolts;   // draws the laser shots as crescent bolts (falls back to the sphere mesh if its shader fails)
	// Regular bullet
	Mesh* mesh;
	std::vector<Vec3>  positions;
	std::vector<Vec3>  bulletVelocities;   // each laser has its own velocity, so it can turn
	std::vector<float> bulletLifetimers;   // seconds since it was fired
	float speed;

	// Homing Missile
	Mesh* missileMesh;
	std::vector<Vec3> missilePositions;
	std::vector<Vec3> missileVelocities; // current heading*speed - drives PN steering
	std::vector<MissileTargetType> missileTargetTypes;
	std::vector<int> missileTargetIndices;
	std::vector<float> missileLaunchTimers;		// flies straight until this exceeds missileLaunchDuration
	std::vector<float>   missileLifetimers;		// missile dies on timeout, not screen edge
	std::vector<char>    missileFollowLock;		// 1 = this missile was fired while locked, it chases the locked enemy

	// Regular bullet fire rate
	float fireCooldown;
	float fireCooldownTimer;

	// Homing Missiles guidance tuning
	float missileLaunchDuration;	// seconds of straight flight before homing activates
	float missileSpeed;
	float missileNavigationGain;    // "N" in the PN law, higher = more aggressive turns
	float missileMaxLateralAccel;   // clamp so PN can't whip the missile around instantly
	float missileTerminalRange;     // distance at which terminal speed kicks in

	// Three-phase speed profile, burst, cruise, terminal
	float missileLaunchSpeed;       // initial burst speed (fast, exciting)
	float missileCruiseSpeed;       // slow hunting speed after decel (accurate, never misses)
	float missileTerminalSpeed;     // final sprint onto the target
	float missileDecelDuration;     // seconds to decelerate from launch to cruise speed
	float missileMaxLifetime;
	float missileScale = 0.3f;      // size of a flying missile (a scene can change it with SetMissileScale)
	
	// Homing missile supply system
	int   missileCount;
	int   maxMissiles;
	float missileReloadTimer;
	float missileReloadInterval;
	float missileCooldown;
	float missileCooldownTimer;

	static constexpr float kBulletSpreadY = 0.004f;  // Y spread per random unit (±0.2 u/s)

	// The lock from the targeting reticle. The scene sets it every frame with SetLock().
	// While it is valid, lasers fired during the lock curve toward it, and missiles
	// fired during the lock chase it instead of the nearest enemy of their type.
	bool  lockValid;
	Vec3  lockPos;
	Vec3  lockVel;
	std::vector<char> bulletHoming;                  // 1 = fired while locked, curves toward the lock

	static constexpr float kLaserTurnRate = 9.0f;    // radians per second a homing laser can turn
	static constexpr float kLaserMaxLife  = 6.0f;    // seconds, a laser that never hits is removed (long enough to cross a wide screen)

	// Re-acquire a target after the locked one is destroyed mid-flight. Priority is Bot02 > Bot01 > Asteroid. Within a tier, picks the nearest one.
	bool FindNearestTarget(const Vec3& fromPosition,
		const std::vector<Vec3>& asteroidPositions,
		const std::vector<Vec3>& bot01Positions,
		const std::vector<Vec3>& bot02Positions,
		const std::vector<Vec3>& bot03Positions,
		MissileTargetType& outType, int& outIndex) const;

public:
	Bullet();
	~Bullet();

	// Lifecycle
	bool OnCreate(const char* bulletMeshFile, const char* missileMeshFile);
	void OnDestroy();
	void Update(float deltaTime,
				const std::vector<Vec3>& asteroidPositions, const Vec3& asteroidVelocity,
				const std::vector<Vec3>& bot01Positions,   const Vec3& bot01Velocity,
				const std::vector<Vec3>& bot02Positions,   const Vec3& bot02Velocity,
				const std::vector<Vec3>& bot03Positions = {}, const Vec3& bot03Velocity = {0.0f, 0.0f, 0.0f});
	void Render(Shader* shader,
				const Matrix4& projectionMatrix,
				const Matrix4& viewMatrix) const;

	// Spawn, Regular bullet and Homing missile
	// Spawn() fires a homing laser when a lock is set (see SetLock), otherwise a straight one.
	void Spawn(Vec3 position);
	// followLock = true: the missile chases the locked enemy. targetType and targetIndex are the fallback
	// if the lock is lost while it flies.
	void SpawnHoming(Vec3 position, MissileTargetType targetType, int targetIndex, bool followLock = false);

	// Tell the bullets where the locked enemy is. Call it every frame, before Update().
	// valid = false means there is no lock (lasers go straight, lock missiles use their fallback).
	void SetLock(bool valid, const Vec3& position, const Vec3& velocity) {
		lockValid = valid;
		lockPos   = position;
		lockVel   = velocity;
	}

	// Getters for collision
	std::vector<Vec3>& GetPositions()         { return positions; }
	std::vector<Vec3>& GetMissilePositions()  { return missilePositions; }
	std::vector<Vec3>& GetMissileVelocities() { return missileVelocities; }

	// Remove by index
	void RemoveAt(int index);
	void RemoveMissileAt(int index);

	// HUD queries
	int   GetMissileCount()          const { return missileCount; }
	int   GetMaxMissiles()           const { return maxMissiles; }
	void  SetMissileScale(float s)         { missileScale = s; }   // default 0.3, the old size
	float GetReloadFraction()        const { return (missileReloadInterval > 0.0f) ? missileReloadTimer / missileReloadInterval : 0.0f; }
	float GetMissileCooldownFraction() const { return (missileCooldown > 0.0f) ? missileCooldownTimer / missileCooldown : 0.0f; }

};

#endif // BULLET_H
