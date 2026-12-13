#include "ShardBeacon.h"
#include "MeshPaths.h"
#include <glew.h>
#include <MMath.h>
#include <cmath>

ShardBeacon::ShardBeacon()
    : dishMesh(nullptr)
    , computerMesh(nullptr)
    , solarMesh(nullptr)
    , pos{}
    , count(0)
    , active(false)
    , pulseTimer(0.0f)
    , spinAngle(0.0f)
{}

ShardBeacon::~ShardBeacon() {}

bool ShardBeacon::OnCreate() {
    dishMesh = new Mesh(MeshPath::kBeaconDish);
    if (!dishMesh->OnCreate()) return false;

    computerMesh = new Mesh(MeshPath::kBeaconComputer);
    if (!computerMesh->OnCreate()) return false;

    solarMesh = new Mesh(MeshPath::kBeaconSolar);
    if (!solarMesh->OnCreate()) return false;

    return true;
}

void ShardBeacon::OnDestroy() {
    if (dishMesh)     { dishMesh->OnDestroy();     delete dishMesh;     dishMesh     = nullptr; }
    if (computerMesh) { computerMesh->OnDestroy(); delete computerMesh; computerMesh = nullptr; }
    if (solarMesh)    { solarMesh->OnDestroy();    delete solarMesh;    solarMesh    = nullptr; }
}

void ShardBeacon::Place(const Vec3& position, int shardCount) {
    pos        = Vec3(position.x, position.y, -10.0f);
    home       = pos;
    vel        = Vec3(0.0f, 0.0f, 0.0f);
    locked     = false;
    link       = 0.0f;
    sinceSnap  = 99.0f;
    closeness       = 0.0f;
    count      = shardCount;
    active     = true;
    pulseTimer = 0.0f;
    spinAngle  = 0.0f;
}

void ShardBeacon::Clear() {
    active = false;
    count  = 0;
}

void ShardBeacon::Update(float deltaTime) {
    if (!active) return;
    pulseTimer += deltaTime;
    spinAngle  += kSpinSpeed * deltaTime;
    if (spinAngle >= 360.0f) spinAngle -= 360.0f;
}

bool ShardBeacon::UpdateMagnet(float deltaTime, const Vec3& playerPos) {
    if (!active || deltaTime <= 0.0f) return false;
    sinceSnap += deltaTime;
    const float dx = playerPos.x - pos.x, dy = playerPos.y - pos.y;
    const float dist = sqrtf(dx * dx + dy * dy);
    closeness = fminf(1.0f, fmaxf(0.0f, 1.0f - (dist - kField) / 3.0f));
    bool snapped = false;
    if (!locked && dist < kField && sinceSnap > 0.8f) locked = true;
    if (locked && dist > kSnap) { locked = false; sinceSnap = 0.0f; snapped = true; }
    if (locked) {
        link = fminf(1.0f, link + deltaTime * 3.0f);
        if (dist > 0.001f) {
            const float pull = kPull * (0.5f + link) * deltaTime;   // it builds up: heavy at first, then it comes
            vel.x += dx / dist * pull;
            vel.y += dy / dist * pull;
        }
        const float damp = expf(-2.2f * deltaTime);
        vel.x *= damp; vel.y *= damp;
    } else {
        link = fmaxf(0.0f, link - deltaTime * 4.0f);
        // free: it drifts back to where it was dropped, softly
        vel.x += (home.x - pos.x) * 1.2f * deltaTime;
        vel.y += (home.y - pos.y) * 1.2f * deltaTime;
        const float damp = expf(-2.5f * deltaTime);
        vel.x *= damp; vel.y *= damp;
    }
    pos.x += vel.x * deltaTime;
    pos.y += vel.y * deltaTime;
    return snapped;
}

int ShardBeacon::TryCollect(const Vec3& playerPos) {
    if (!active) return 0;
    float dx = playerPos.x - pos.x;
    float dy = playerPos.y - pos.y;
    if (dx * dx + dy * dy < kPickupRadius * kPickupRadius) {
        active = false;
        return count;
    }
    return 0;
}

void ShardBeacon::Render(Shader* shader,
                         const Matrix4& projection,
                         const Matrix4& view) const {
    if (!active) return;

    // Slow Y-axis tumble gives the satellite-in-orbit read
    Matrix4 model = MMath::translate(pos)
                  * MMath::rotate(spinAngle, Vec3(0.0f, 1.0f, 0.0f))
                  * MMath::scale(scale, scale, scale);

    RenderAt(shader, projection, view, model, pulseTimer);
}

void ShardBeacon::RenderAt(Shader* shader,
                           const Matrix4& projection,
                           const Matrix4& view,
                           const Matrix4& model,
                           float glowTime,
                           float shade) const {
    glUniformMatrix4fv(shader->GetUniformID("projectionMatrix"), 1, GL_FALSE, projection);
    glUniformMatrix4fv(shader->GetUniformID("viewMatrix"),       1, GL_FALSE, view);
    glUniformMatrix4fv(shader->GetUniformID("modelMatrix"), 1, GL_FALSE, model);
    glUniform1f(shader->GetUniformID("emissive"), 0.0f);

    // Computer module — dark hull panel
    glUniform4f(shader->GetUniformID("color"), 0.20f * shade, 0.22f * shade, 0.28f * shade, 1.0f);
    computerMesh->Render();

    // Dish module — brushed silver
    glUniform4f(shader->GetUniformID("color"), 0.75f * shade, 0.78f * shade, 0.86f * shade, 1.0f);
    dishMesh->Render();

    // Solar panels — deep gold, Phong-lit
    glUniform4f(shader->GetUniformID("color"), 0.82f * shade, 0.68f * shade, 0.08f * shade, 1.0f);
    solarMesh->Render();

    // Beacon glow: a pulse on the dish so it reads as a signal light. Cyan like the power cells it holds,
    // brighter and faster as the ship comes near its field and while the arc reels it in.
    const float excite = fmaxf(closeness, link);
    float pulse = 0.55f + 0.45f * sinf(glowTime * (4.5f + 5.0f * excite));
    pulse = fminf(1.0f, pulse + 0.5f * excite);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    glUniform1f(shader->GetUniformID("emissive"), 1.0f);
    glUniform4f(shader->GetUniformID("color"), 0.35f, 0.85f, 1.0f, pulse * 0.65f * shade);
    dishMesh->Render();
    glUniform1f(shader->GetUniformID("emissive"), 0.0f);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
