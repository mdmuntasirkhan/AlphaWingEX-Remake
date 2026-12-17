// AlphaWingEX-Remake
// Author: Muntasir
// Brief:  SceneGame: who hits whom. Each function is one group of hits, called in order from Update().

#include "SceneGameShared.h"

// Player lasers and missiles hit Bot01 and the asteroids
void SceneGame::CollideShotsWithEnemies() {
    // Ellipse helper: (dx/rx)^2 + (dy/ry)^2 < 1
    // rx = front/back extent, ry = top/bottom extent

    // Bullet hits Bot01
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int e = bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetPositions()[b].x - bot01->GetBot01Positions()[e].x;
            float dy = bullet->GetPositions()[b].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.6f*0.6f) + (dy*dy)/(0.32f*0.32f) < 1.0f) {
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                Vec3 hitPos = bullet->GetPositions()[b];          // where the laser hit (for the spark)
                bullet->RemoveAt(b);
                bot01->PushX(e, 1.0f);
                bot01->PushY(e, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (bot01->DamageBot01(e)) {
                    SpawnShards(deathPos, 5);
                    Boom(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    particles.HitSparks(hitPos);   // a hit that does not kill: a sharp cold spark (a kill shows only the explosion)
                }
                break;
            }
        }
    }

    // Bullet hits Bot03 (Jacky's red bot, the same hits as Bot01)
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int e = bot03->GetBot03Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetPositions()[b].x - bot03->GetBot03Positions()[e].x;
            float dy = bullet->GetPositions()[b].y - bot03->GetBot03Positions()[e].y;
            if ((dx*dx)/(0.6f*0.6f) + (dy*dy)/(0.32f*0.32f) < 1.0f) {
                Vec3 deathPos = bot03->GetBot03Positions()[e];
                Vec3 hitPos = bullet->GetPositions()[b];          // where the laser hit (for the spark)
                bullet->RemoveAt(b);
                bot03->PushX(e, 1.0f);
                bot03->PushY(e, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (bot03->DamageBot03(e)) {
                    SpawnShards(deathPos, 5);
                    Boom(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    particles.HitSparks(hitPos);   // a hit that does not kill: a sharp cold spark (a kill shows only the explosion)
                }
                break;
            }
        }
    }

    // Bullet hits large asteroid
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int a = asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetPositions()[b].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bullet->GetPositions()[b].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/(Asteroid::kLargeHitRX*Asteroid::kLargeHitRX) + (dy*dy)/(Asteroid::kLargeHitRY*Asteroid::kLargeHitRY) < 1.0f) {   // matches the rock
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                Vec3 hitPos = bullet->GetPositions()[b];          // where the laser hit (for the spark)
                bullet->RemoveAt(b);
                asteroid->PushAsteroid(a, 1.5f, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (asteroid->DamageAsteroid(a)) {
                    SpawnShards(deathPos, 3);
                    Boom(deathPos, 3);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    particles.HitSparks(hitPos);   // a hit that does not kill: a sharp cold spark (a kill shows only the explosion)
                }
                break;
            }
        }
    }

    // Bullet hits small asteroid
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int a = asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetPositions()[b].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bullet->GetPositions()[b].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/(Asteroid::kSmallHitRX*Asteroid::kSmallHitRX) + (dy*dy)/(Asteroid::kSmallHitRY*Asteroid::kSmallHitRY) < 1.0f) {   // matches the rock
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                Vec3 hitPos = bullet->GetPositions()[b];          // where the laser hit (for the spark)
                bullet->RemoveAt(b);
                asteroid->PushSmallAsteroid(a, 2.5f, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (asteroid->DamageSmallAsteroid(a)) {
                    SpawnShards(deathPos, 2);
                    Boom(deathPos, 2);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    particles.HitSparks(hitPos);   // a hit that does not kill: a sharp cold spark (a kill shows only the explosion)
                }
                break;
            }
        }
    }

    // Missile hits Bot01 — 4x damage, knockback, SFX+shards on every hit
    // Shielded bots absorb the missile without taking damage (shield blocks it)
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetMissilePositions()[m].x - bot01->GetBot01Positions()[e].x;
            float dy = bullet->GetMissilePositions()[m].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                if (bot01->IsBot01ShieldActive(e)) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);   // the missile hits the bot's shield: a shield hit sound
                    MissileHit(bullet->GetMissilePositions()[m]);
                    bullet->RemoveMissileAt(m);
                    break;
                }
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                // Derive impact direction from missile velocity at moment of hit.
                // normalize(vel) gives the true 3D approach angle — diagonal curve
                // hits split force across X and Y naturally (industry standard).
                Vec3  mVel   = bullet->GetMissileVelocities()[m];
                float mSpd   = sqrtf(mVel.x*mVel.x + mVel.y*mVel.y);
                float iDirX  = (mSpd > 0.001f) ? mVel.x / mSpd : 1.0f;
                float iDirY  = (mSpd > 0.001f) ? mVel.y / mSpd : 0.0f;
                bot01->PushX(e, iDirX * 3.0f); // backward push proportional to X angle
                bot01->PushY(e, iDirY * 5.5f); // Y push proportional to actual curve angle
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                if (bot01->DamageBot01(e, 4)) {
                    SpawnShards(deathPos, 7);
                    Boom(deathPos, 7);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    Boom(deathPos, 2);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Missile hits Bot03 — 4x damage, knockback, SFX+shards on every hit
    // Shielded bots absorb the missile without taking damage (shield blocks it)
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int e = (int)bot03->GetBot03Positions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetMissilePositions()[m].x - bot03->GetBot03Positions()[e].x;
            float dy = bullet->GetMissilePositions()[m].y - bot03->GetBot03Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                if (bot03->IsBot03ShieldActive(e)) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);   // the missile hits the bot's shield: a shield hit sound
                    MissileHit(bullet->GetMissilePositions()[m]);
                    bullet->RemoveMissileAt(m);
                    break;
                }
                Vec3 deathPos = bot03->GetBot03Positions()[e];
                // Derive impact direction from missile velocity at moment of hit.
                // normalize(vel) gives the true 3D approach angle — diagonal curve
                // hits split force across X and Y naturally (industry standard).
                Vec3  mVel   = bullet->GetMissileVelocities()[m];
                float mSpd   = sqrtf(mVel.x*mVel.x + mVel.y*mVel.y);
                float iDirX  = (mSpd > 0.001f) ? mVel.x / mSpd : 1.0f;
                float iDirY  = (mSpd > 0.001f) ? mVel.y / mSpd : 0.0f;
                bot03->PushX(e, iDirX * 3.0f); // backward push proportional to X angle
                bot03->PushY(e, iDirY * 5.5f); // Y push proportional to actual curve angle
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                if (bot03->DamageBot03(e, 4)) {
                    SpawnShards(deathPos, 7);
                    Boom(deathPos, 7);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    SpawnShards(deathPos, 2);
                    Boom(deathPos, 2);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Missile hits large asteroid — 3x damage, SFX+shards on every hit
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetMissilePositions()[m].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bullet->GetMissilePositions()[m].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/((Asteroid::kLargeHitRX + Asteroid::kMissileExtra)*(Asteroid::kLargeHitRX + Asteroid::kMissileExtra)) + (dy*dy)/((Asteroid::kLargeHitRY + Asteroid::kMissileExtra)*(Asteroid::kLargeHitRY + Asteroid::kMissileExtra)) < 1.0f) {
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                Vec3  mVelA  = bullet->GetMissileVelocities()[m];
                float mSpdA  = sqrtf(mVelA.x*mVelA.x + mVelA.y*mVelA.y);
                float iDirAX = (mSpdA > 0.001f) ? mVelA.x / mSpdA : 1.0f;
                float iDirAY = (mSpdA > 0.001f) ? mVelA.y / mSpdA : 0.0f;
                asteroid->PushAsteroid(a, iDirAX * 2.5f, iDirAY * 1.5f);
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                if (asteroid->DamageAsteroid(a, 3)) {
                    SpawnShards(deathPos, 5);
                    Boom(deathPos, 5);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    Boom(deathPos, 2);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Missile hits small asteroid — 3x damage (instant kill), SFX+shards
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = bullet->GetMissilePositions()[m].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bullet->GetMissilePositions()[m].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/((Asteroid::kSmallHitRX + Asteroid::kMissileExtra)*(Asteroid::kSmallHitRX + Asteroid::kMissileExtra)) + (dy*dy)/((Asteroid::kSmallHitRY + Asteroid::kMissileExtra)*(Asteroid::kSmallHitRY + Asteroid::kMissileExtra)) < 1.0f) {
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                Vec3  mVelS  = bullet->GetMissileVelocities()[m];
                float mSpdS  = sqrtf(mVelS.x*mVelS.x + mVelS.y*mVelS.y);
                float iDirSX = (mSpdS > 0.001f) ? mVelS.x / mSpdS : 1.0f;
                float iDirSY = (mSpdS > 0.001f) ? mVelS.y / mSpdS : 0.0f;
                asteroid->PushSmallAsteroid(a, iDirSX * 4.0f, iDirSY * 2.5f);
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                if (asteroid->DamageSmallAsteroid(a, 3)) {
                    SpawnShards(deathPos, 3);
                    Boom(deathPos, 3);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                } else {
                    Boom(deathPos, 1);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }
}

// The shield bubble: destroys small things, bounces Bot02 and boss bullets
void SceneGame::CollideShield() {
    // Shield bubble collision — anything entering the ellipse is destroyed
    // Ellipse shape matches the rendered mesh exactly: X half-axis 1.05, Y 0.75 world units.
    if (player->IsShieldActive()) {
        const Vec3  sp  = player->GetPosition();
        const float srx = player->GetShieldRadiusX();
        const float sry = player->GetShieldRadiusY();
        const float srx2 = srx * srx;
        const float sry2 = sry * sry;

        // Large asteroids
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = asteroid->GetAsteroidPositions()[a].x - sp.x;
            float dy = asteroid->GetAsteroidPositions()[a].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = asteroid->GetAsteroidPositions()[a];
                if (asteroid->DamageAsteroid(a, 999)) {
                    SpawnShards(pos, 3);
                    Boom(pos, 3);
                    score += 10;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 2.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Small asteroids
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
            float dx = asteroid->GetSmallAsteroidPositions()[a].x - sp.x;
            float dy = asteroid->GetSmallAsteroidPositions()[a].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = asteroid->GetSmallAsteroidPositions()[a];
                if (asteroid->DamageSmallAsteroid(a, 999)) {
                    SpawnShards(pos, 2);
                    Boom(pos, 2);
                    score += 5;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 1.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Bot01
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
            float dx = bot01->GetBot01Positions()[e].x - sp.x;
            float dy = bot01->GetBot01Positions()[e].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = bot01->GetBot01Positions()[e];
                if (bot01->DamageBot01(e, 999)) {
                    SpawnShards(pos, 5);
                    Boom(pos, 5);
                    score += 50;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 4.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }

        // Bot03
        for (int e = (int)bot03->GetBot03Positions().size() - 1; e >= 0; e--) {
            float dx = bot03->GetBot03Positions()[e].x - sp.x;
            float dy = bot03->GetBot03Positions()[e].y - sp.y;
            if ((dx*dx)/srx2 + (dy*dy)/sry2 < 1.0f) {
                Vec3 pos = bot03->GetBot03Positions()[e];
                if (bot03->DamageBot03(e, 999)) {
                    SpawnShards(pos, 5);
                    Boom(pos, 5);
                    score += 50;
                    float shield_t = player->GetShieldTimer();
                    player->SetShieldTimer(shield_t + 4.0f);
                    if (explosionCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                        explosionCooldownTimer = explosionCooldown;
                    }
                }
            }
        }
        // Bot02 bullets — moving-reflector ricochet.
        //
        // Why bullets always returned to Bot02 before: Bot02 fires straight at the
        // player, so the incoming direction is antiparallel to the ellipse normal at
        // contact — pure elastic reflection sends it exactly back. Adding the shield's
        // own velocity (player velocity) breaks that symmetry: the reflection is
        // computed in the shield's moving reference frame, so lateral movement "spins"
        // the outgoing angle, making deflection skill-based rather than automatic.
        //
        // Steps (moving-wall / pool-cue physics):
        //   1. Express bullet velocity relative to the moving shield: v_rel = v - v_shield
        //   2. Reflect v_rel elastically off the ellipse normal
        //   3. Add the shield velocity back to return to world frame
        //   4. Scale v_shield contribution by kVelInfluence so even slow movement
        //      visibly steers the shot without feeling random at high speed
        //   5. Normalize and lock to kRicochetSpeed for consistent punch
        static constexpr float kRicochetSpeed  = 7.5f;
        static constexpr float kVelInfluence   = 0.3f; // how much shield motion steers the shot
        const Vec3 pVel = player->GetVelocity();
        for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
            Vec3& bPos = bot02->GetBulletPositions()[b];
            Vec3& bVel = bot02->GetBulletVelocities()[b];
            float rx = bPos.x - sp.x;
            float ry = bPos.y - sp.y;
            if ((rx*rx)/srx2 + (ry*ry)/sry2 < 1.0f) {
                // Ellipse outward normal: gradient of x²/a² + y²/b²
                float nx = rx / srx2;
                float ny = ry / sry2;
                float nlen = sqrtf(nx*nx + ny*ny);
                if (nlen > 0.0001f) { nx /= nlen; ny /= nlen; }

                // Bullet velocity in shield's reference frame
                float rvx = bVel.x - pVel.x;
                float rvy = bVel.y - pVel.y;
                float relDotN = rvx * nx + rvy * ny;

                if (relDotN < 0.0f) { // moving inward relative to shield — valid bounce
                    // Elastic reflection in shield frame
                    rvx -= 2.0f * relDotN * nx;
                    rvy -= 2.0f * relDotN * ny;

                    // Back to world frame, with scaled player velocity contribution
                    float outVx = rvx + pVel.x * kVelInfluence;
                    float outVy = rvy + pVel.y * kVelInfluence;

                    // Normalize and set fixed punch speed
                    float spd = sqrtf(outVx*outVx + outVy*outVy);
                    if (spd > 0.001f) {
                        bVel.x = outVx / spd * kRicochetSpeed;
                        bVel.y = outVy / spd * kRicochetSpeed;
                    }
                    bot02->MarkBulletReflected(b);

                    if (shieldHitCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                        shieldHitCooldownTimer = kShieldHitCooldown;
                    }
                }
            }
        }

        // Boss bullets bounce off the shield the same way. A bounced bullet turns light blue, stops hurting the
        // player and flies back at the boss.
        if (bossBullets) {
            for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
                BossBullet& bb = bossBullets->GetBullets()[b];
                if (bb.reflected) continue;

                float rx = bb.pos.x - sp.x;
                float ry = bb.pos.y - sp.y;
                if ((rx*rx)/srx2 + (ry*ry)/sry2 >= 1.0f) continue;

                // the same moving-wall bounce as the Bot02 bullets above
                float nx = rx / srx2;
                float ny = ry / sry2;
                float nlen = sqrtf(nx*nx + ny*ny);
                if (nlen > 0.0001f) { nx /= nlen; ny /= nlen; }

                float rvx = bb.vel.x - pVel.x;
                float rvy = bb.vel.y - pVel.y;
                float relDotN = rvx * nx + rvy * ny;
                if (relDotN >= 0.0f) continue;   // moving away from the shield already

                rvx -= 2.0f * relDotN * nx;
                rvy -= 2.0f * relDotN * ny;
                float outVx = rvx + pVel.x * kVelInfluence;
                float outVy = rvy + pVel.y * kVelInfluence;
                float spd = sqrtf(outVx*outVx + outVy*outVy);
                if (spd > 0.001f) {
                    bb.vel.x = outVx / spd * kRicochetSpeed;
                    bb.vel.y = outVy / spd * kRicochetSpeed;
                }

                bb.reflected = true;
                bb.accel = 0.0f;                    // no more speeding up
                bb.health = 0;                      // lasers pass through it now
                bb.color = Vec3(0.5f, 0.95f, 1.0f);   // light blue, so it is clear it is the player's now

                if (shieldHitCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                    shieldHitCooldownTimer = kShieldHitCooldown;
                }
            }
        }
    }
}

// Bot02 bullets that the shield bounced back hurt what they touch
void SceneGame::CollideReflectedBullets() {
    // Reflected Bot02 bullets hit any destructible — consumed on first hit
    for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
        if (!bot02->IsBulletReflected(b)) continue;
        bool hit = false;

        // Bot02 — 2 damage
        for (int e = (int)bot02->GetPositions().size() - 1; e >= 0 && !hit; e--) {
            float dx = bot02->GetBulletPositions()[b].x - bot02->GetPositions()[e].x;
            float dy = bot02->GetBulletPositions()[b].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                bot02->RemoveBullet(b);
                if (bot02->DamageBot02(e, 2)) {
                    SpawnShards(deathPos, 8);
                    Boom(deathPos, 8);
                    score += 300;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                } else {
                    FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // a bounced bullet that hits but does not kill
                }
                hit = true;
            }
        }

        // Bot01 — 2 damage
        for (int e = (int)bot01->GetBot01Positions().size() - 1; e >= 0 && !hit; e--) {
            float dx = bot02->GetBulletPositions()[b].x - bot01->GetBot01Positions()[e].x;
            float dy = bot02->GetBulletPositions()[b].y - bot01->GetBot01Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                Vec3 deathPos = bot01->GetBot01Positions()[e];
                bot02->RemoveBullet(b);
                if (bot01->DamageBot01(e, 2)) {
                    SpawnShards(deathPos, 5);
                    Boom(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                } else {
                    FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // a bounced bullet that hits but does not kill
                }
                hit = true;
            }
        }

        // Bot03 — 2 damage
        for (int e = (int)bot03->GetBot03Positions().size() - 1; e >= 0 && !hit; e--) {
            float dx = bot02->GetBulletPositions()[b].x - bot03->GetBot03Positions()[e].x;
            float dy = bot02->GetBulletPositions()[b].y - bot03->GetBot03Positions()[e].y;
            if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                Vec3 deathPos = bot03->GetBot03Positions()[e];
                bot02->RemoveBullet(b);
                if (bot03->DamageBot03(e, 2)) {
                    SpawnShards(deathPos, 5);
                    Boom(deathPos, 5);
                    score += 100;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                } else {
                    FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // a bounced bullet that hits but does not kill
                }
                hit = true;
            }
        }

        // Large asteroid — 3 damage
        for (int a = (int)asteroid->GetAsteroidPositions().size() - 1; a >= 0 && !hit; a--) {
            float dx = bot02->GetBulletPositions()[b].x - asteroid->GetAsteroidPositions()[a].x;
            float dy = bot02->GetBulletPositions()[b].y - asteroid->GetAsteroidPositions()[a].y;
            if ((dx*dx)/((Asteroid::kLargeHitRX + Asteroid::kMissileExtra)*(Asteroid::kLargeHitRX + Asteroid::kMissileExtra)) + (dy*dy)/((Asteroid::kLargeHitRY + Asteroid::kMissileExtra)*(Asteroid::kLargeHitRY + Asteroid::kMissileExtra)) < 1.0f) {
                Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
                bot02->RemoveBullet(b);
                if (asteroid->DamageAsteroid(a, 3)) {
                    SpawnShards(deathPos, 3);
                    Boom(deathPos, 3);
                    score += 50;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                } else {
                    FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // a bounced bullet that hits but does not kill
                }
                hit = true;
            }
        }

        // Small asteroid — 3 damage (instant kill)
        for (int a = (int)asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0 && !hit; a--) {
            float dx = bot02->GetBulletPositions()[b].x - asteroid->GetSmallAsteroidPositions()[a].x;
            float dy = bot02->GetBulletPositions()[b].y - asteroid->GetSmallAsteroidPositions()[a].y;
            if ((dx*dx)/((Asteroid::kSmallHitRX + Asteroid::kMissileExtra)*(Asteroid::kSmallHitRX + Asteroid::kMissileExtra)) + (dy*dy)/((Asteroid::kSmallHitRY + Asteroid::kMissileExtra)*(Asteroid::kSmallHitRY + Asteroid::kMissileExtra)) < 1.0f) {
                Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
                bot02->RemoveBullet(b);
                if (asteroid->DamageSmallAsteroid(a, 3)) {
                    SpawnShards(deathPos, 2);
                    Boom(deathPos, 2);
                    score += 25;
                    if (explosionCooldownTimer <= 0.0f) { FMOD_manager->PlaySFXEvent(FxSFXExplosion); explosionCooldownTimer = explosionCooldown; }
                } else {
                    FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // a bounced bullet that hits but does not kill
                }
                hit = true;
            }
        }
    }
}

// Asteroids and Bot01 crash into the player
void SceneGame::CollideBodiesWithPlayer() {
    // Asteroid hits player
    for (int a = asteroid->GetAsteroidPositions().size() - 1; a >= 0; a--) {
        float dx = player->GetPosition().x - asteroid->GetAsteroidPositions()[a].x;
        float dy = player->GetPosition().y - asteroid->GetAsteroidPositions()[a].y;
        if ((dx*dx)/(1.0f*1.0f) + (dy*dy)/(0.5f*0.5f) < 1.0f) {
            Vec3 deathPos = asteroid->GetAsteroidPositions()[a];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 4.0f, dy/len * 4.0f, 0.0f));
            asteroid->RemoveAsteroid(a);
            SpawnShards(deathPos, 3);
            Boom(deathPos, 3);
            DamagePlayer(25.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Small asteroid hits player
    for (int a = asteroid->GetSmallAsteroidPositions().size() - 1; a >= 0; a--) {
        float dx = player->GetPosition().x - asteroid->GetSmallAsteroidPositions()[a].x;
        float dy = player->GetPosition().y - asteroid->GetSmallAsteroidPositions()[a].y;
        if ((dx*dx)/(0.65f*0.65f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
            Vec3 deathPos = asteroid->GetSmallAsteroidPositions()[a];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 2.5f, dy/len * 2.5f, 0.0f));
            asteroid->RemoveSmallAsteroid(a);
            SpawnShards(deathPos, 2);
            Boom(deathPos, 2);
            DamagePlayer(10.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bot01 hits player
    for (int e = bot01->GetBot01Positions().size() - 1; e >= 0; e--) {
        float dx = player->GetPosition().x - bot01->GetBot01Positions()[e].x;
        float dy = player->GetPosition().y - bot01->GetBot01Positions()[e].y;
        if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
            Vec3 deathPos = bot01->GetBot01Positions()[e];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 5.0f, dy/len * 5.0f, 0.0f));
            bot01->RemoveBot01(e);
            SpawnShards(deathPos, 5);
            Boom(deathPos, 5);
            DamagePlayer(40.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bot03 hits player
    for (int e = bot03->GetBot03Positions().size() - 1; e >= 0; e--) {
        float dx = player->GetPosition().x - bot03->GetBot03Positions()[e].x;
        float dy = player->GetPosition().y - bot03->GetBot03Positions()[e].y;
        if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
            Vec3 deathPos = bot03->GetBot03Positions()[e];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 5.0f, dy/len * 5.0f, 0.0f));
            bot03->RemoveBot03(e);
            SpawnShards(deathPos, 5);
            Boom(deathPos, 5);
            DamagePlayer(40.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }
}

// Everything between the player and Bot02 (shots, crash, its bullets)
void SceneGame::CollideBot02() {
    // Bullet hits Bot02
    for (int b = bullet->GetPositions().size() - 1; b >= 0; b--) {
        for (int e = bot02->GetPositions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetPositions()[b].x - bot02->GetPositions()[e].x;
            float dy = bullet->GetPositions()[b].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.7f*0.7f) + (dy*dy)/(0.35f*0.35f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                Vec3 hitPos = bullet->GetPositions()[b];          // where the laser hit (for the spark)
                bullet->RemoveAt(b);
                bot02->PushBot02(e, 0.5f, 0.0f);
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);   // the hit sound (it was missing for Bot02)
                if (bot02->DamageBot02(e)) {
                    SpawnShards(deathPos, 8);
                    Boom(deathPos, 8);
                    score += 300;
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);   // Bot02 is a big kill: its explosion always sounds
                    explosionCooldownTimer = explosionCooldown;
                } else {
                    particles.HitSparks(hitPos);   // a hit that does not kill: a sharp cold spark (a kill shows only the explosion)
                }
                break;
            }
        }
    }

    // Missile hits Bot02 — 4x damage, SFX+shards on every hit
    for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0; m--) {
        for (int e = (int)bot02->GetPositions().size() - 1; e >= 0; e--) {
            float dx = bullet->GetMissilePositions()[m].x - bot02->GetPositions()[e].x;
            float dy = bullet->GetMissilePositions()[m].y - bot02->GetPositions()[e].y;
            if ((dx*dx)/(0.75f*0.75f) + (dy*dy)/(0.4f*0.4f) < 1.0f) {
                Vec3 deathPos = bot02->GetPositions()[e];
                Vec3  mVel2  = bullet->GetMissileVelocities()[m];
                float mSpd2  = sqrtf(mVel2.x*mVel2.x + mVel2.y*mVel2.y);
                float iDirX2 = (mSpd2 > 0.001f) ? mVel2.x / mSpd2 : 1.0f;
                float iDirY2 = (mSpd2 > 0.001f) ? mVel2.y / mSpd2 : 0.0f;
                bot02->PushBot02(e, iDirX2 * 2.0f, iDirY2 * 3.5f);
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                if (bot02->DamageBot02(e, 4)) {
                    SpawnShards(deathPos, 10);
                    Boom(deathPos, 10);
                    score += 300;
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);   // Bot02 is a big kill: its explosion always sounds
                    explosionCooldownTimer = explosionCooldown;
                } else {
                    Boom(deathPos, 3);
                    FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
                }
                break;
            }
        }
    }

    // Bot02 hits player
    for (int e = bot02->GetPositions().size() - 1; e >= 0; e--) {
        float dx = player->GetPosition().x - bot02->GetPositions()[e].x;
        float dy = player->GetPosition().y - bot02->GetPositions()[e].y;
        if ((dx*dx)/(0.8f*0.8f) + (dy*dy)/(0.45f*0.45f) < 1.0f) {
            Vec3 deathPos = bot02->GetPositions()[e];
            float len = sqrtf(dx*dx + dy*dy);
            if (len > 0.001f) player->ApplyImpulse(Vec3(dx/len * 6.0f, dy/len * 6.0f, 0.0f));
            bot02->RemoveBot02(e);
            SpawnShards(deathPos, 8);
            Boom(deathPos, 8);
            DamagePlayer(50.0f);
            if (explosionCooldownTimer <= 0.0f) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                explosionCooldownTimer = explosionCooldown;
            }
        }
    }

    // Bot02 bullet hits player — slow, precise, heavy impact
    for (int b = (int)bot02->GetBulletPositions().size() - 1; b >= 0; b--) {
        float dx = player->GetPosition().x - bot02->GetBulletPositions()[b].x;
        float dy = player->GetPosition().y - bot02->GetBulletPositions()[b].y;
        if (dx*dx + dy*dy < 0.35f * 0.35f) {
            if (player->IsShieldActive()) {
                bot02->RemoveBullet(b);
                if (shieldHitCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                    shieldHitCooldownTimer = kShieldHitCooldown;
                }
            } else {
                Vec3 vel = bot02->GetBulletVelocities()[b];
                float vlen = sqrtf(vel.x*vel.x + vel.y*vel.y);
                if (vlen > 0.001f)
                    player->ApplyImpulse(Vec3(vel.x/vlen * -5.0f, vel.y/vlen * -5.0f, 0.0f));
                bot02->RemoveBullet(b);
                DamagePlayer(25.0f);
                if (explosionCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    explosionCooldownTimer = explosionCooldown;
                }
            }
        }
    }
}

// The spider boss: hits on it, its bullets, its dash, its death
void SceneGame::CollideBoss() {
    // Player lasers and missiles hurt the spider boss
    if (bossSpider && bossSpider->IsAlive()) {
        static constexpr float kLaserHitRadius = 0.15f;
        static constexpr float kMissileHitRadius = 0.2f;

        for (int l = (int)bullet->GetPositions().size() - 1; l >= 0; l--) {
            if (bossSpider->IsHit(bullet->GetPositions()[l], kLaserHitRadius)) {
                const Vec3 hitPos = bullet->GetPositions()[l];      // where the laser hit (for the spark)
                bullet->RemoveAt(l);
                bool killed = bossSpider->TakeDamage(BossSpider::kLaserDamage);
                if (!killed) particles.HitSparks(hitPos);          // a sharp cold spark (the kill shows only the explosion)
                FMOD_manager->PlaySFXEvent(FxSFXLaserHit);
                if (killed) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    break;
                }
            }
        }

        for (int m = (int)bullet->GetMissilePositions().size() - 1; m >= 0 && bossSpider->IsAlive(); m--) {
            if (bossSpider->IsHit(bullet->GetMissilePositions()[m], kMissileHitRadius)) {
                MissileHit(bullet->GetMissilePositions()[m]);
                bullet->RemoveMissileAt(m);
                bool killed = bossSpider->TakeDamage(BossSpider::kMissileDamage);
                Boom(bossSpider->GetPosition(), 3);
                if (killed) FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                else FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
            }
        }
    }

    // Boss bullets that the shield bounced back hurt the boss
    if (bossBullets && bossSpider && bossSpider->IsAlive()) {
        for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
            BossBullet& bb = bossBullets->GetBullets()[b];
            if (!bb.reflected) continue;
            if (!bossSpider->IsHit(bb.pos, bb.radius)) continue;

            Vec3 hitPos = bb.pos;
            float damage = bb.guided ? BossSpider::kReflectMissileDamage : BossSpider::kReflectDamage;
            bossBullets->RemoveAt(b);   // bb is gone after this

            bool killed = bossSpider->TakeDamage(damage);
            Boom(hitPos, 2);
            FMOD_manager->PlaySFXEvent(FxSFXMissileHit);
            if (killed) {
                FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                break;   // the boss cleared all its bullets when it died
            }
        }
    }

    // The running boss hurts the player when it touches him. The shield stops the damage and bounces him off.
    if (bossSpider && bossSpider->CheckDashHit(player->GetPosition(), 0.3f)) {
        float side = (player->GetPosition().y >= bossSpider->GetPosition().y) ? 1.0f : -1.0f;
        player->ApplyImpulse(Vec3(0.0f, side * 7.0f, 0.0f));
        DamagePlayer(BossSpider::kDashDamage);
        if (explosionCooldownTimer <= 0.0f) {
            FMOD_manager->PlaySFXEvent(FxSFXExplosion);
            explosionCooldownTimer = explosionCooldown;
        }
    }

    // Touching the boss body (when it is not charging): it is solid and electric. The ship is pushed out of it every
    // frame it overlaps, and it gets a shock (damage, sparks, a shake and an electric sound) at most every 0.6 s.
    // Before, the ship could fly right through the boss and nothing happened, only the charge hurt.
    if (bossSpider && bossSpider->IsAlive() && bossSpider->IsOnScreen() && !deathRewind.Active() &&
        bossSpider->IsHit(player->GetPosition(), 0.3f)) {
        const Vec3 bp = bossSpider->GetPosition(), pp = player->GetPosition();
        float nx = (pp.x - bp.x) / (BossSpider::HitRadiusX() + 0.3f);
        float ny = (pp.y - bp.y) / (BossSpider::HitRadiusY() + 0.3f);
        float len = sqrtf(nx * nx + ny * ny);
        if (len < 0.001f) { nx = -1.0f; ny = 0.0f; len = 1.0f; }   // right in the middle: out to the left
        nx /= len; ny /= len;
        player->ApplyImpulse(Vec3(nx * 9.0f, ny * 9.0f, 0.0f));   // pushed out, away from the body
        if (bossShockTimer <= 0.0f) {
            bossShockTimer = 0.6f;
            const Vec3 contact(bp.x + nx * BossSpider::HitRadiusX(), bp.y + ny * BossSpider::HitRadiusY(), pp.z);
            particles.HitSparks(contact, nx < 0.0f ? -1.0f : 1.0f);
            particles.HitSparks(pp, nx < 0.0f ? -1.0f : 1.0f);
            AddShake(0.015f);
            DamagePlayer(kBossShockDamage);                 // the shield stops it, like every hit
            FMOD_manager->PlaySFXEvent(FxSFXShieldHit);     // an electric zap
        }
    }

    // The boss finished dying: a pile of shards, points and a big bang
    if (bossSpider && bossSpider->PopDeathRequest()) {
        SpawnShards(bossSpider->GetPosition(), 40);
        Boom(bossSpider->GetPosition(), 40);
        score += 2000;
        FMOD_manager->PlaySFXEvent(FxSFXExplosion);
        bossEncounter->OnBossDefeated();   // starts the ending
    }

    // Player lasers shoot down the boss bullets that have health (the seekers)
    if (bossBullets) {
        static constexpr float kLaserRadius = 0.15f;
        for (int l = (int)bullet->GetPositions().size() - 1; l >= 0; l--) {
            Vec3 laser = bullet->GetPositions()[l];
            for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
                BossBullet& bb = bossBullets->GetBullets()[b];
                if (bb.health <= 0) continue;   // plain bullets can't be shot

                float dx = bb.pos.x - laser.x;
                float dy = bb.pos.y - laser.y;
                float reach = bb.radius + kLaserRadius;
                if (dx * dx + dy * dy < reach * reach) {
                    bullet->RemoveAt(l);
                    bb.health--;
                    if (bb.health <= 0) {
                        bossBullets->RemoveAt(b);   // bb is gone after this, so nothing touches it again
                        if (explosionCooldownTimer <= 0.0f) {
                            FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                            explosionCooldownTimer = explosionCooldown;
                        }
                    }
                    break;   // this laser is used up, go to the next laser
                }
            }
        }
    }

    // Boss bullets hit player. The shield destroys them, otherwise they hurt.
    if (bossBullets) {
        static constexpr float kPlayerHitRadius = 0.2f;    // smaller than the ship, so close calls feel fair
        for (int b = (int)bossBullets->GetBullets().size() - 1; b >= 0; b--) {
            const BossBullet& bb = bossBullets->GetBullets()[b];
            if (bb.reflected) continue;   // bounced back by the shield, it belongs to the player now
            float dx = bb.pos.x - player->GetPosition().x;
            float dy = bb.pos.y - player->GetPosition().y;

            if (player->IsShieldActive()) {
                float sx = dx / player->GetShieldRadiusX();
                float sy = dy / player->GetShieldRadiusY();
                if (sx * sx + sy * sy < 1.0f) {
                    bossBullets->RemoveAt(b);
                    if (shieldHitCooldownTimer <= 0.0f) {
                        FMOD_manager->PlaySFXEvent(FxSFXShieldHit);
                        shieldHitCooldownTimer = kShieldHitCooldown;
                    }
                }
            }
            else if (dx * dx + dy * dy < (bb.radius + kPlayerHitRadius) * (bb.radius + kPlayerHitRadius)) {
                float damage = bb.damage;   // read it first, bb is gone after RemoveAt
                bossBullets->RemoveAt(b);
                DamagePlayer(damage);
                if (explosionCooldownTimer <= 0.0f) {
                    FMOD_manager->PlaySFXEvent(FxSFXExplosion);
                    explosionCooldownTimer = explosionCooldown;
                }
            }
        }
    }
}
