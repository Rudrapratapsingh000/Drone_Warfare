#include "entities/Drone.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

void Drone::Initialize(int inId, const std::string& inName, Team inTeam, DroneClass cls,
                       bool inIsPlayer, const DroneStats& inStats, const glm::vec3& spawnPos, float yawRad) {
    id = inId;
    name = inName;
    team = inTeam;
    droneClass = cls;
    isPlayer = inIsPlayer;
    stats = inStats;

    eliminations = deaths = assists = shotsFired = shotsHit = score = 0;
    damageDealt = 0.0f;
    activeEmitter = EmitterType::Pulse;
    hoverPhase = static_cast<float>(inId) * 1.15f;
    corePulsePhase = static_cast<float>(inId) * 0.7f;

    Respawn(spawnPos, yawRad, 2.0f);
}

void Drone::Respawn(const glm::vec3& spawnPos, float yawRad, float spawnProtectionSec) {
    position = spawnPos;
    velocity = glm::vec3(0.0f);
    yaw = yawRad;
    pitch = 0.0f;

    health = stats.maxHealth;
    shield = stats.maxShield;
    energy = stats.maxEnergy;

    fireCooldown = 0.0f;
    timeSinceDamage = 10.0f;
    timeSinceEnergyUse = 10.0f;
    boosting = false;
    precisionAim = false;
    inRechargeZone = false;

    shieldAbilityActive = false;
    shieldAbilityTimer = 0.0f;
    shieldAbilityCooldown = 0.0f;
    surgeActive = false;
    surgeTimer = 0.0f;
    surgeCooldown = 0.0f;

    alive = true;
    respawnTimer = 0.0f;
    spawnProtectionTimer = spawnProtectionSec;

    lastAttackerId = -1;
    damageTimestampByAttacker.fill(-99.0f);

    visualPitch = 0.0f;
    visualBank = 0.0f;
    damageFlash = 0.0f;
    shieldHitPulse = 0.0f;
    muzzleFlashTimer = 0.0f;
    respawnMaterializeTimer = 1.0f;
}

glm::vec3 Drone::Forward() const {
    return glm::normalize(glm::vec3(
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        -std::cos(pitch) * std::cos(yaw)));
}

glm::vec3 Drone::FlatForward() const {
    return glm::normalize(glm::vec3(std::sin(yaw), 0.0f, -std::cos(yaw)));
}

glm::vec3 Drone::Right() const {
    return glm::normalize(glm::vec3(std::cos(yaw), 0.0f, std::sin(yaw)));
}

glm::vec3 Drone::Up() const {
    return glm::normalize(glm::cross(Right(), Forward()));
}

glm::vec3 Drone::MuzzlePosition() const {
    return position + Forward() * (stats.collisionRadius + 0.38f) + glm::vec3(0.0f, -0.05f, 0.0f);
}

glm::mat4 Drone::RenderWorldMatrix() const {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), position + glm::vec3(0.0f, hoverOffsetY, 0.0f));
    m = glm::rotate(m, -yaw, {0.0f, 1.0f, 0.0f});
    m = glm::rotate(m, pitch * 0.65f + visualPitch, {1.0f, 0.0f, 0.0f});
    m = glm::rotate(m, visualBank, {0.0f, 0.0f, 1.0f});
    if (respawnMaterializeTimer > 0.0f) {
        const float s = 1.0f - respawnMaterializeTimer * 0.25f;
        m = glm::scale(m, {s, 1.0f + respawnMaterializeTimer * 0.3f, s});
    }
    return m;
}

void Drone::StepPhysics(const DroneControlInput& input, float dt, const GameConfig& /*cfg*/, const Arena& arena) {
    if (!alive) return;

    const glm::vec3 fwd = FlatForward();
    const glm::vec3 right = Right();
    glm::vec3 wishDir = fwd * input.moveForward + right * input.moveRight + glm::vec3(0.0f, input.moveUp, 0.0f);
    const float wishLen = glm::length(wishDir);
    if (wishLen > 1.0f) {
        wishDir /= wishLen;
    }

    const bool wantsBoost = input.boost && wishLen > 0.1f && energy > 2.0f;
    boosting = wantsBoost;
    precisionAim = input.precisionAim;

    if (boosting) {
        energy = std::max(0.0f, energy - stats.boostEnergyPerSec * dt);
        timeSinceEnergyUse = 0.0f;
    }

    const float targetMaxSpeed = boosting ? stats.boostSpeed : stats.maxSpeed;
    const float accel = boosting ? (stats.acceleration * 1.45f) : stats.acceleration;

    if (wishLen > 0.05f) {
        velocity += wishDir * accel * dt;
    } else {
        // Responsive inertial damping when hovering
        const float damp = std::exp(-6.5f * dt);
        velocity *= damp;
    }

    const float speed = glm::length(velocity);
    if (speed > targetMaxSpeed) {
        // Soft bleed back toward speed cap
        const float excess = speed - targetMaxSpeed;
        const float clamped = targetMaxSpeed + excess * std::exp(-10.0f * dt);
        velocity = (velocity / speed) * clamped;
    }

    position += velocity * dt;
    CollisionSystem::ResolveDroneWorld(position, stats.collisionRadius, velocity,
                                       arena.Bounds(), arena.StaticBoxes(), arena.StaticCylinders());
}

void Drone::StepTimersAndRegen(float dt, const GameConfig& cfg, const Arena& arena) {
    if (!alive) {
        respawnTimer = std::max(0.0f, respawnTimer - dt);
        return;
    }

    fireCooldown = std::max(0.0f, fireCooldown - dt);
    timeSinceDamage += dt;
    timeSinceEnergyUse += dt;
    spawnProtectionTimer = std::max(0.0f, spawnProtectionTimer - dt);
    shieldAbilityCooldown = std::max(0.0f, shieldAbilityCooldown - dt);
    surgeCooldown = std::max(0.0f, surgeCooldown - dt);

    if (shieldAbilityActive) {
        shieldAbilityTimer -= dt;
        shield = std::min(stats.maxShield, shield + cfg.shieldAbility.regenBoost * dt);
        if (shieldAbilityTimer <= 0.0f) {
            shieldAbilityActive = false;
            shieldAbilityTimer = 0.0f;
        }
    }

    if (surgeActive) {
        surgeTimer -= dt;
        if (surgeTimer <= 0.0f) {
            surgeActive = false;
            surgeTimer = 0.0f;
        }
    }

    // Passive energy regeneration
    if (timeSinceEnergyUse >= cfg.energyRegenDelay && !boosting) {
        energy = std::min(stats.maxEnergy, energy + cfg.energyRegenPerSecond * dt);
    }

    // Passive shield regeneration
    if (timeSinceDamage >= cfg.shieldRegenDelay) {
        shield = std::min(stats.maxShield, shield + cfg.shieldRegenPerSecond * dt);
    }

    // Arena recharge station recovery
    inRechargeZone = false;
    for (const auto& st : arena.RechargeStations()) {
        const float dXZ = glm::length(glm::vec2(position.x - st.position.x, position.z - st.position.z));
        const float dY = std::abs(position.y - (st.position.y + 1.5f));
        if (dXZ <= st.radius && dY <= 3.5f) {
            inRechargeZone = true;
            energy = std::min(stats.maxEnergy, energy + st.energyPerSec * dt);
            shield = std::min(stats.maxShield, shield + st.shieldPerSec * dt);
        }
    }
}

void Drone::UpdateVisualAnimation(float dt, const DroneControlInput& input) {
    hoverPhase += dt * 2.8f;
    corePulsePhase += dt * 4.2f;
    damageFlash = std::max(0.0f, damageFlash - dt * 5.5f);
    shieldHitPulse = std::max(0.0f, shieldHitPulse - dt * 4.0f);
    muzzleFlashTimer = std::max(0.0f, muzzleFlashTimer - dt);
    respawnMaterializeTimer = std::max(0.0f, respawnMaterializeTimer - dt * 1.4f);

    if (!alive) return;

    hoverOffsetY = 0.11f * std::sin(hoverPhase);

    const float speedNorm = std::clamp(glm::length(velocity) / std::max(stats.maxSpeed, 1.0f), 0.0f, 1.5f);
    const float targetPitch = -input.moveForward * 0.18f - (boosting ? 0.12f : 0.0f);
    const float targetBank  = -input.moveRight * 0.30f;

    const float smooth = 1.0f - std::exp(-10.0f * dt);
    visualPitch += (targetPitch - visualPitch) * smooth;
    visualBank += (targetBank - visualBank) * smooth;

    thrusterIntensity = std::clamp(0.35f + speedNorm * 0.45f + (boosting ? 0.65f : 0.0f), 0.25f, 1.6f);
    thrusterSpin += dt * (12.0f + thrusterIntensity * 22.0f);
}

float Drone::ApplyDamage(float rawAmount, int attackerId, float matchClock, bool& outHitShield, bool& outEliminated) {
    outHitShield = false;
    outEliminated = false;
    if (!alive || rawAmount <= 0.0f || spawnProtectionTimer > 0.0f) {
        return 0.0f;
    }

    // Active [Q] shield dome mitigates damage significantly
    float dmg = rawAmount;
    if (shieldAbilityActive) {
        dmg *= 0.30f; // 70% mitigation default
        shieldHitPulse = 1.0f;
    }

    timeSinceDamage = 0.0f;
    damageFlash = 1.0f;
    lastAttackerId = attackerId;
    if (attackerId >= 0 && attackerId < static_cast<int>(damageTimestampByAttacker.size())) {
        damageTimestampByAttacker[static_cast<size_t>(attackerId)] = matchClock;
    }

    float actualDealt = 0.0f;
    if (shield > 0.0f) {
        outHitShield = true;
        shieldHitPulse = 1.0f;
        const float absorbed = std::min(shield, dmg);
        shield -= absorbed;
        dmg -= absorbed;
        actualDealt += absorbed;
    }

    if (dmg > 0.0f) {
        const float hullDmg = std::min(health, dmg);
        health -= hullDmg;
        actualDealt += hullDmg;
    }

    if (health <= 0.0f) {
        health = 0.0f;
        alive = false;
        outEliminated = true;
    }

    return actualDealt;
}

} // namespace dw
