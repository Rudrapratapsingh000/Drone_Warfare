#include "ai/AIController.hpp"
#include "physics/CollisionSystem.hpp"

#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace dw {

void AIController::Initialize(int droneIndex, uint32_t seed) {
    droneId_ = droneIndex;
    rng_ = (seed != 0u) ? seed : 0xA1B2C3D4u;
    state_ = AIState::Spawning;
    targetId_ = -1;
    hasTargetLOS_ = false;
    reactionTimer_ = 0.0f;
    fireBurstTimer_ = 0.0f;
    strafeSign_ = (droneIndex % 2 == 0) ? 1.0f : -1.0f;
    strafeFlipTimer_ = 1.2f + 0.3f * static_cast<float>(droneIndex % 3);
    stuckTimer_ = 0.0f;
    repathTimer_ = 0.0f;
    path_.clear();
    pathIndex_ = 0;
}

float AIController::RandFloat(float lo, float hi) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    const float t = static_cast<float>(rng_ & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return lo + (hi - lo) * t;
}

glm::vec3 AIController::ChoosePatrolDestination(const Drone& self, const Arena& arena, const NavigationGraph& nav) {
    // Prefer center reactor lanes or opposite flank with altitude band variation
    const float bandY = (self.droneClass == DroneClass::Phantom) ? 6.8f
                      : (self.droneClass == DroneClass::Titan)   ? 3.0f
                                                                 : 4.5f;
    const auto& nodes = nav.Nodes();
    if (!nodes.empty()) {
        for (int attempt = 0; attempt < 6; ++attempt) {
            const size_t idx = static_cast<size_t>(RandFloat(0.0f, static_cast<float>(nodes.size() - 1)));
            const glm::vec3 cand = nodes[idx].position;
            if (glm::length(cand - self.position) > 10.0f) {
                return cand;
            }
        }
    }
    const float laneZ = RandFloat(-18.0f, 18.0f);
    const float xBias = (self.team == Team::Blue) ? RandFloat(-6.0f, 18.0f) : RandFloat(-18.0f, 6.0f);
    return {xBias, std::clamp(bandY, arena.Bounds().min.y + 1.0f, arena.Bounds().max.y - 1.5f), laneZ};
}

void AIController::UpdateDecision(Drone& self, const std::vector<Drone>& allDrones,
                                  const Arena& arena, const NavigationGraph& nav,
                                  const AIDifficultyProfile& profile, float dt) {
    if (!self.alive) {
        state_ = AIState::Respawning;
        targetId_ = -1;
        hasTargetLOS_ = false;
        path_.clear();
        return;
    }

    repathTimer_ = std::max(0.0f, repathTimer_ - dt);
    strafeFlipTimer_ -= dt;
    if (strafeFlipTimer_ <= 0.0f) {
        strafeSign_ = -strafeSign_;
        strafeFlipTimer_ = RandFloat(1.1f, 2.4f);
    }

    // 1. Perception: scan enemies within detection range using strict LOS (never see through walls!)
    int bestTarget = -1;
    float bestScore = std::numeric_limits<float>::max();
    for (const auto& other : allDrones) {
        if (!other.alive || other.team == self.team || other.id == self.id) continue;
        if (other.spawnProtectionTimer > 0.25f) continue;

        const float dist = glm::length(other.position - self.position);
        if (dist > profile.detectionRange) continue;

        if (CollisionSystem::HasLineOfSight(self.position, other.position,
                                            arena.StaticBoxes(), arena.StaticCylinders())) {
            const float healthFactor = (other.health + other.shield) * 0.15f;
            const float score = dist + healthFactor;
            if (score < bestScore) {
                bestScore = score;
                bestTarget = other.id;
            }
        }
    }

    if (bestTarget != targetId_) {
        targetId_ = bestTarget;
        reactionTimer_ = profile.reactionDelay;
        aimYawOffset_ = glm::radians(RandFloat(-profile.aimJitterDegrees, profile.aimJitterDegrees));
        aimPitchOffset_ = glm::radians(RandFloat(-profile.aimJitterDegrees * 0.7f, profile.aimJitterDegrees * 0.7f));
    }
    hasTargetLOS_ = (targetId_ >= 0);

    // 2. Resource & health assessment
    const float hpRatio = self.health / std::max(self.stats.maxHealth, 1.0f);
    const float shRatio = self.shield / std::max(self.stats.maxShield, 1.0f);
    const float enRatio = self.energy / std::max(self.stats.maxEnergy, 1.0f);

    // 3. FSM transitions
    if (self.spawnProtectionTimer > 1.4f && state_ == AIState::Spawning) {
        state_ = AIState::Navigating;
    }

    if (enRatio < profile.rechargeSeekThreshold || (hpRatio < profile.evadeThreshold && shRatio < 0.2f)) {
        if (state_ != AIState::Recovering && !arena.RechargeStations().empty()) {
            state_ = AIState::Recovering;
            // Pick nearest recharge station
            float bestD = std::numeric_limits<float>::max();
            for (const auto& rs : arena.RechargeStations()) {
                const glm::vec3 padTarget = rs.position + glm::vec3(0.0f, 1.8f, 0.0f);
                const float d = glm::length(padTarget - self.position);
                if (d < bestD) {
                    bestD = d;
                    goalPos_ = padTarget;
                }
            }
            path_ = nav.FindPath(self.position, goalPos_, arena);
            pathIndex_ = 0;
            repathTimer_ = 0.8f;
        } else if (hasTargetLOS_ && hpRatio < profile.evadeThreshold) {
            state_ = AIState::Evading;
        }
    } else if (hasTargetLOS_) {
        state_ = (hpRatio < profile.evadeThreshold && self.timeSinceDamage < 1.5f)
                     ? AIState::Evading
                     : AIState::Engaging;
    } else {
        // Patrol or navigate toward enemy territory / reactor
        if (state_ == AIState::Recovering && enRatio > 0.78f && shRatio > 0.65f) {
            state_ = AIState::Patrolling;
            path_.clear();
        }
        if (state_ != AIState::Patrolling && state_ != AIState::Navigating) {
            state_ = AIState::Patrolling;
        }
        if (path_.empty() || pathIndex_ >= path_.size() || repathTimer_ <= 0.0f) {
            if (path_.empty() || pathIndex_ >= path_.size()) {
                goalPos_ = ChoosePatrolDestination(self, arena, nav);
            }
            path_ = nav.FindPath(self.position, goalPos_, arena);
            pathIndex_ = 0;
            repathTimer_ = 1.6f;
        }
    }

    // Check stuck detection
    if (glm::length(self.position - lastCheckPos_) < 0.4f && !path_.empty()) {
        stuckTimer_ += dt;
        if (stuckTimer_ > 1.0f) {
            stuckTimer_ = 0.0f;
            goalPos_ = ChoosePatrolDestination(self, arena, nav);
            path_ = nav.FindPath(self.position, goalPos_, arena);
            pathIndex_ = 0;
        }
    } else {
        stuckTimer_ = 0.0f;
    }
    lastCheckPos_ = self.position;
}

DroneControlInput AIController::ComputeControl(Drone& self, const std::vector<Drone>& allDrones,
                                               const Arena& arena, const AIDifficultyProfile& profile, float dt) {
    DroneControlInput cmd;
    if (!self.alive) return cmd;

    reactionTimer_ = std::max(0.0f, reactionTimer_ - dt);
    fireBurstTimer_ = std::max(0.0f, fireBurstTimer_ - dt);

    auto smoothLookAt = [&](const glm::vec3& targetPt, float turnRate) {
        const glm::vec3 dir = targetPt - self.position;
        const float horiz = std::sqrt(dir.x * dir.x + dir.z * dir.z);
        if (horiz < 1e-4f && std::abs(dir.y) < 1e-4f) return;

        const float desiredYaw = std::atan2(dir.x, -dir.z) + aimYawOffset_;
        const float desiredPitch = std::clamp(std::atan2(dir.y, std::max(horiz, 0.01f)) + aimPitchOffset_, -1.0f, 1.0f);

        float dy = desiredYaw - self.yaw;
        while (dy >  glm::pi<float>()) dy -= glm::two_pi<float>();
        while (dy < -glm::pi<float>()) dy += glm::two_pi<float>();

        const float step = std::min(1.0f, turnRate * dt);
        self.yaw += dy * step;
        self.pitch += (desiredPitch - self.pitch) * step;
    };

    // Steering along A* path
    auto followPath = [&]() {
        if (pathIndex_ < path_.size()) {
            const glm::vec3 wp = path_[pathIndex_];
            const glm::vec3 delta = wp - self.position;
            const float dist = glm::length(delta);
            if (dist < 2.2f) {
                ++pathIndex_;
                return;
            }
            const glm::vec3 dir = delta / dist;
            const glm::vec3 fwd = self.FlatForward();
            const glm::vec3 right = self.Right();
            cmd.moveForward = std::clamp(glm::dot(dir, fwd), -1.0f, 1.0f);
            cmd.moveRight = std::clamp(glm::dot(dir, right), -1.0f, 1.0f);
            cmd.moveUp = std::clamp(dir.y * 1.4f, -1.0f, 1.0f);
            if (!hasTargetLOS_) {
                smoothLookAt(wp, 5.5f);
                if (dist > 14.0f && self.energy > 55.0f) {
                    cmd.boost = true;
                }
            }
        }
    };

    if (state_ == AIState::Engaging || state_ == AIState::Evading) {
        const Drone* target = nullptr;
        if (targetId_ >= 0 && targetId_ < static_cast<int>(allDrones.size())) {
            if (allDrones[static_cast<size_t>(targetId_)].alive) {
                target = &allDrones[static_cast<size_t>(targetId_)];
            }
        }
        if (target) {
            const float dist = glm::length(target->position - self.position);
            // Simple lead prediction
            const float leadTime = std::clamp(dist / 58.0f, 0.0f, 0.55f);
            const glm::vec3 aimPt = target->position + target->velocity * leadTime;

            // Refresh small aim jitter periodically
            if (fireBurstTimer_ <= 0.0f) {
                aimYawOffset_ = glm::radians(RandFloat(-profile.aimJitterDegrees, profile.aimJitterDegrees));
                aimPitchOffset_ = glm::radians(RandFloat(-profile.aimJitterDegrees * 0.7f, profile.aimJitterDegrees * 0.7f));
            }
            smoothLookAt(aimPt, 8.5f);

            // Combat spacing + lateral strafing
            const float idealDist = (self.droneClass == DroneClass::Phantom) ? 11.0f
                                  : (self.droneClass == DroneClass::Titan)   ? 18.0f
                                                                             : 14.5f;
            if (state_ == AIState::Evading) {
                cmd.moveForward = -0.8f;
                cmd.moveRight = strafeSign_ * 1.0f;
                cmd.moveUp = (self.position.y < 6.0f) ? 0.6f : -0.5f;
                if (self.energy > 35.0f) cmd.boost = true;
            } else {
                cmd.moveForward = (dist > idealDist + 3.0f) ? 0.75f : ((dist < idealDist - 3.5f) ? -0.65f : 0.0f);
                cmd.moveRight = strafeSign_ * profile.strafeIntensity;
                const float desiredAlt = std::clamp(target->position.y + 0.8f, arena.Bounds().min.y + 1.2f, arena.Bounds().max.y - 1.5f);
                cmd.moveUp = std::clamp((desiredAlt - self.position.y) * 0.5f, -0.7f, 0.7f);
            }

            // Switch between Pulse and Charged Orb fairly
            if (self.energy > 45.0f && dist < 24.0f && target->droneClass == DroneClass::Titan) {
                self.activeEmitter = EmitterType::ChargedOrb;
            } else {
                self.activeEmitter = EmitterType::Pulse;
            }

            // Fire only after reaction delay and within angular cone
            if (reactionTimer_ <= 0.0f && fireBurstTimer_ <= 0.0f && self.energy > 12.0f) {
                cmd.fire = true;
                fireBurstTimer_ = 0.16f * profile.fireIntervalMultiplier;
            }

            // Fair ability usage
            if (self.timeSinceDamage < 0.7f && self.shield < self.stats.maxShield * 0.45f &&
                self.shieldAbilityCooldown <= 0.0f && self.energy >= 25.0f &&
                RandFloat(0.0f, 1.0f) < profile.abilityUsageChance) {
                cmd.activateShield = true;
            }
            if (self.energy < 28.0f && self.surgeCooldown <= 0.0f &&
                RandFloat(0.0f, 1.0f) < profile.abilityUsageChance) {
                cmd.activateSurge = true;
            }
        } else {
            followPath();
        }
    } else {
        followPath();
        if (self.inRechargeZone) {
            cmd.moveForward *= 0.2f;
            cmd.moveRight *= 0.2f;
        }
    }

    // Simple forward obstacle nudge to prevent corner brushing
    const glm::vec3 ahead = self.position + self.FlatForward() * 2.6f;
    if (CollisionSystem::PointInsideAnyObstacle(ahead, self.stats.collisionRadius,
                                                arena.StaticBoxes(), arena.StaticCylinders())) {
        cmd.moveUp = (self.position.y < 7.5f) ? 0.85f : -0.5f;
        cmd.moveRight = strafeSign_;
    }

    return cmd;
}

} // namespace dw
