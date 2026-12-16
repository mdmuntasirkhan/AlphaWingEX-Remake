#ifndef BOT03_H
#define BOT03_H

#include "Enemy.h"
#include <vector>
#include "ShieldFx.h"

enum class Bot03WaveType { STANDARD, PINCER, SHIELDED, DASH};

struct Bot03WaveDesc {
    Bot03WaveType type;
    int           count;
    float         interval;   // seconds between standard spawns (0 = all spawn at once)
};

class Bot03 : public Enemy {
private:
    // Meshes
    Mesh* bot03Mesh;
    Mesh* bot03ThrustMesh;
    Mesh* fragmentMesh;     // asteroid mesh shape reused for debris fragments
    Mesh* shieldMesh;       // same OBJ as player shield, rendered orange on shielded bots
    float thrustTimer;

    // Per bot instance data, all vectors stay in sync by index
    std::vector<Vec3>  bot03Positions;
    std::vector<float> bot03XVelocities;
    std::vector<float> bot03YVelocities;
    std::vector<float> bot03XKnockbackVels;
    std::vector<int>   bot03HP;
    std::vector<float> bot03HitTimers;

    // Per bot instance shield state, only bots with hasShield==true use them
    std::vector<bool>  bot03HasShield;
    std::vector<bool>  bot03CanDash;
    std::vector<bool>  bot03ShieldActive;
    std::vector<bool>  bot03ShieldOnCooldown;
    std::vector<float> bot03ShieldTimer;
    std::vector<float> bot03ShieldCooldownTimer;
    std::vector<float> bot03Ages;        // seconds since it came in (it leaves after a while)

    // shield FX
    std::vector<ShieldFx> bot03ShieldFx;

    // Tuning Constants
    static constexpr int   kHP              = 10;    // health points per bot
    static constexpr float kScale           = 0.17f; // uniform render scale
    static constexpr float kKnockbackDecay  = 9.0f;  // exponential decay rate for X knockback

    // Shield attributes
    static constexpr float kShieldDuration  = 5.0f;   // shield stays up for 5 s
    static constexpr float kShieldCooldown  = 10.0f;  // 10 s recharge (2x player's cooldown for now)
    static constexpr float kShieldProximity = 3.0f;   // activate when missile within 3 world units

    // Steering
    float bot03SteerForce;
    float bot03YDamping;
    float bot03YMaxSpeed;
    float bot03Speed;

    // Spawn and Wave state
    float bot03SpawnTimer;
    float bot03SpawnInterval;
    float totalTime;
    bool  spawningEnabled;
    bool  returnEnabled = true;   // a dasher that flies off the left side comes back in from the right
    std::vector<Bot03WaveDesc> pendingWaves;   // waves that wait for their turn: only one Bot03 is on screen at a time
    int waveSize;
    int waveSpawned;
    int currentWaveIndex;
    Bot03WaveType currentWaveType;

    // pushes one bot to all parallel vectors
    void SpawnBot03(float x, float y, bool hasShield, bool canDash);
    float SpreadY() const;   // a spawn height away from the bots already on screen

    struct DashState {
        bool enabled;
        float timeUntilDash;
        float remaining = 0.0f;
        float afterImageTimer = 0.0f;
        float direction = 1.0f;
    };
    std::vector<DashState> bot03DashState;

    static constexpr float kDashSpeed = 15.0f;
    static constexpr float kDashDuration = 0.25f;
    static constexpr float kMinDashCoolDown = 3.5f;

    float NextDashInterval();

    struct AfterImage
    {
        Vec3 Position;
        float lifeTime;
    };

    static constexpr float kAfterimageLifeTime = 0.25f;
    static constexpr float kAfterimageInterval = 0.05f;

    std::vector<AfterImage> bot03AfterImages;

public:
    Bot03();
    ~Bot03();

    // Lifecycle
    bool OnCreate(const char* meshFile, const char* fragmentMeshFile);
    void OnDestroy() override;
    void Update(float deltaTime, float playerX = 0.0f, float playerY = 0.0f) override;
    void UpdateShields(float deltaTime, const std::vector<Vec3>& missilePositions);
    void Render(Shader* shader, const Matrix4& projectionMatrix, const Matrix4& viewMatrix) const override;
    void Reset() override;

    // Getters
    std::vector<Vec3>& GetBot03Positions() { return bot03Positions; }
    int   GetCount()    const { return (int)bot03Positions.size(); }
    float GetBot03Speed() const { return bot03Speed; }
    int   GetHP(int i)    const { return (i >= 0 && i < (int)bot03HP.size()) ? bot03HP[i] : 0; }   // for the targeting readout
    static int GetMaxHP() { return kHP; }
    float GetTotalTime()  const { return totalTime; }
    void  SetTotalTime(float t)  { totalTime = t; }

    // Wave Control, IsWaveComplete: true when all waveSize bots have spawned AND all are gone
    bool IsWaveComplete() const { return waveSpawned >= waveSize && bot03Positions.empty(); }
    void ResetWave();   // advances to next wave in the cycle table
    void SetSpawningEnabled(bool enabled) { spawningEnabled = enabled; }
    void SetReturnEnabled(bool enabled)   { returnEnabled = enabled; }   // false during the boss: a dasher that flies off stays gone
    void TriggerWave(Bot03WaveType type, int count, float interval);

    // Shield query
    bool IsBot03ShieldActive(int i) const {
        return i >= 0 && i < (int)bot03ShieldActive.size() && bot03ShieldActive[i];
    }

    // Damage, removal, knockback. DamageBot03 returns true if the bot was destroyed
    bool DamageBot03(int index, int amount = 1);
    void RemoveBot03(int index);
    void PushX(int index, float impulse) {
        if (index >= 0 && index < (int)bot03XKnockbackVels.size())
            bot03XKnockbackVels[index] += impulse;
    }
    void PushY(int index, float impulse) {
        if (index >= 0 && index < (int)bot03YVelocities.size())
            bot03YVelocities[index] += impulse;
    }

    void DrawShieldFx(ImDrawList* drawList, const Matrix4& projectionMatrix, const Matrix4& viewMatrix);
};

#endif // BOT03_H
