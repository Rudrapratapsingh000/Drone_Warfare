#pragma once

#include "core/Types.hpp"
#include "physics/CollisionSystem.hpp"
#include "world/Arena.hpp"

#include <glm/glm.hpp>
#include <array>
#include <string>

namespace dw {

struct DroneControlInput {
    float moveForward = 0.0f; // -1..1
    float moveRight = 0.0f;   // -1..1
    float moveUp = 0.0f;      // -1..1
    bool boost = false;
    bool fire = false;
    bool precisionAim = false;
    bool activateShield = false;
    bool activateSurge = false;
};

class Drone {
public:
    void Initialize(int id, const std::string& name, Team team, DroneClass cls,
                    bool isPlayer, const DroneStats& stats, const glm::vec3& spawnPos, float yawRad);

    void Respawn(const glm::vec3& spawnPos, float yawRad, float spawnProtectionSec);

    void StepPhysics(const DroneControlInput& input, float dt, const GameConfig& cfg, const Arena& arena);
    void StepTimersAndRegen(float dt, const GameConfig& cfg, const Arena& arena);
    void UpdateVisualAnimation(float dt, const DroneControlInput& input);

    // Returns actual total damage taken (shield + hull)
    float ApplyDamage(float rawAmount, int attackerId, float matchClock, bool& outHitShield, bool& outEliminated);

    // Orientation helpers (+Y up, -Z forward at yaw=0)
    glm::vec3 Forward() const;
    glm::vec3 FlatForward() const;
    glm::vec3 Right() const;
    glm::vec3 Up() const;
    glm::vec3 MuzzlePosition() const;
    glm::mat4 RenderWorldMatrix() const;

    // Public authoritative state (cleanly readable by renderer, AI, HUD, tests)
    int id = 0;
    std::string name;
    Team team = Team::Blue;
    DroneClass droneClass = DroneClass::Vanguard;
    bool isPlayer = false;
    DroneStats stats;

    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;

    float health = 100.0f;
    float shield = 60.0f;
    float energy = 100.0f;

    EmitterType activeEmitter = EmitterType::Pulse;
    float fireCooldown = 0.0f;
    float timeSinceDamage = 10.0f;
    float timeSinceEnergyUse = 10.0f;

    bool boosting = false;
    bool precisionAim = false;
    bool inRechargeZone = false;

    bool shieldAbilityActive = false;
    float shieldAbilityTimer = 0.0f;
    float shieldAbilityCooldown = 0.0f;

    bool surgeActive = false;
    float surgeTimer = 0.0f;
    float surgeCooldown = 0.0f;

    bool alive = true;
    float respawnTimer = 0.0f;
    float spawnProtectionTimer = 0.0f;

    // Match statistics
    int eliminations = 0;
    int deaths = 0;
    int assists = 0;
    float damageDealt = 0.0f;
    int shotsFired = 0;
    int shotsHit = 0;
    int score = 0;

    int lastAttackerId = -1;
    std::array<float, 8> damageTimestampByAttacker{{-99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f, -99.0f}};

    // Cosmetic animation state (separated from collision/gameplay transforms)
    float hoverPhase = 0.0f;
    float hoverOffsetY = 0.0f;
    float visualPitch = 0.0f;
    float visualBank = 0.0f;
    float thrusterSpin = 0.0f;
    float corePulsePhase = 0.0f;
    float damageFlash = 0.0f;
    float shieldHitPulse = 0.0f;
    float muzzleFlashTimer = 0.0f;
    float respawnMaterializeTimer = 0.0f;
    float thrusterIntensity = 0.4f;
};

} // namespace dw
