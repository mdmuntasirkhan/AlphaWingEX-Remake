#ifndef SHARDBEACON_H
#define SHARDBEACON_H

#include "Mesh.h"
#include "Shader.h"
#include <Matrix.h>
#include <Vector.h>

using namespace MATH;

// Satellite beacon placed at the player's death position when power cells (shards) are dropped.
// Composed of three Blender exported mesh parts that render together as one object.
// Slowly rotates on the Y-axis and pulses a cyan glow (the color of the cells it holds).
// In the game it has a magnetic field (UpdateMagnet): fly in and an arc reels it to the ship. TryCollect() picks it up.
class ShardBeacon {
private:
    Mesh* dishMesh;
    Mesh* computerMesh;
    Mesh* solarMesh;

    Vec3  pos;
    int   count;
    bool  active;
    float pulseTimer;
    float spinAngle;

    static constexpr float kSpinSpeed = 28.0f;
    static constexpr float kBeaconScale = 0.25f;   // the size in the title (the game sets its own, SetScale)
    float scale = kBeaconScale;

    // Its magnetic field (the game only, UpdateMagnet): fly inside and an arc locks it to the ship and reels it in.
    // Pull away too hard and the arc snaps; it then drifts slowly back to where it was dropped.
    Vec3  home;          // where it was dropped
    Vec3  vel;
    bool  locked = false;
    float link = 0.0f;   // 0 to 1, grows while locked (the pull and the arc grow with it)
    float sinceSnap = 99.0f;
    float closeness = 0.0f;   // 0 to 1, how close the ship is to the field (the glow gets brighter)

public:
    ShardBeacon();
    ~ShardBeacon();

    bool OnCreate();
    void OnDestroy();

    // Drop the beacon at a world position with the given shard count.
    // Calling Place() again while active replaces the previous pile (same as DS rules).
    void Place(const Vec3& position, int shardCount);

    // Move the beacon without restarting its animation (the title shot flies it around)
    void MoveTo(const Vec3& position) { pos = position; }

    // Deactivate and clear without collection (old beacon replaced by a new death).
    void Clear();

    // Call each frame while the beacon is active.
    void Update(float deltaTime);

    // Check whether the player is close enough to collect. Returns the shard count
    // and deactivates the beacon on success; returns 0 if out of range or inactive.
    int TryCollect(const Vec3& playerPos);

    void Render(Shader* shader,
                const Matrix4& projection,
                const Matrix4& view) const;

    // The same satellite with a model matrix of the caller (the HUD draws it small next to the lost shard number).
    // It does not need to be active. glowTime drives the pulse of the glow, shade 0 to 1 darkens everything.
    void RenderAt(Shader* shader,
                  const Matrix4& projection,
                  const Matrix4& view,
                  const Matrix4& model,
                  float glowTime,
                  float shade = 1.0f) const;

    bool IsActive()    const { return active; }
    int  GetCount()    const { return count; }
    Vec3 GetPosition() const { return pos; }
    Vec3 GetHome()     const { return home; }     // where it was dropped (saved with the game)

    // The game's beacon is bigger than the title's (a lost bag of power cells must be easy to see)
    void SetScale(float s) { scale = s; }

    // The magnetic field. Call every frame in the game (after Update). Returns true on the frame the arc snaps.
    bool UpdateMagnet(float deltaTime, const Vec3& playerPos);
    bool  IsLocked() const { return active && locked; }
    float GetLink()  const { return link; }

    static constexpr float kField        = 3.0f;   // inside this the arc locks on (world units from its middle)
    static constexpr float kSnap         = 4.6f;   // a locked beacon further than this: the arc snaps
    static constexpr float kPull         = 9.0f;   // how hard it is reeled in
    static constexpr float kPickupRadius = 0.7f;   // it reaches the ship (about where the meshes touch)
};

#endif // SHARDBEACON_H
