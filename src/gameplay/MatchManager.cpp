#include "gameplay/MatchManager.hpp"
#include "core/Logger.hpp"

#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

float MatchManager::SafeKD(int elims, int deaths) {
    if (deaths <= 0) return static_cast<float>(elims);
    return static_cast<float>(elims) / static_cast<float>(deaths);
}

float MatchManager::SafeAccuracyPercent(int hits, int fired) {
    if (fired <= 0) return 0.0f;
    return (static_cast<float>(hits) / static_cast<float>(fired)) * 100.0f;
}

void MatchManager::StartMatch(const GameConfig& cfg, const std::string& arenaJsonPath) {
    config_ = cfg;
    arena_.LoadFromJson(arenaJsonPath);
    navGraph_.BuildFromArena(arena_);

    drones_.clear();
    aiControllers_.clear();
    projectiles_.clear();
    killFeed_.clear();
    events_.clear();

    drones_.resize(8);
    aiControllers_.resize(8);

    // Blue Team (IDs 0..3): ID 0 is human player (unless botOnlyMode), 1..3 are ECHO-01, NOVA-02, AXIS-03
    const bool humanActive = !cfg.match.botOnlyMode;
    drones_[0].Initialize(
        0,
        humanActive ? "PILOT (YOU)" : "APEX-00",
        Team::Blue,
        cfg.match.playerDrone,
        humanActive,
        cfg.droneClasses[static_cast<size_t>(cfg.match.playerDrone)],
        arena_.GetSpawnPoint(Team::Blue, 0),
        glm::half_pi<float>()); // face +X

    for (size_t i = 0; i < 3; ++i) {
        const size_t id = i + 1;
        const DroneClass cls = cfg.blueBotClasses[i];
        drones_[id].Initialize(
            static_cast<int>(id),
            cfg.blueBotNames[i],
            Team::Blue,
            cls,
            false,
            cfg.droneClasses[static_cast<size_t>(cls)],
            arena_.GetSpawnPoint(Team::Blue, id),
            glm::half_pi<float>());
    }

    // Red Team (IDs 4..7): RAVEN-01, VIPER-02, SPECTRE-03, OMEGA-04
    for (size_t i = 0; i < 4; ++i) {
        const size_t id = i + 4;
        const DroneClass cls = cfg.redBotClasses[i];
        drones_[id].Initialize(
            static_cast<int>(id),
            cfg.redBotNames[i],
            Team::Red,
            cls,
            false,
            cfg.droneClasses[static_cast<size_t>(cls)],
            arena_.GetSpawnPoint(Team::Red, i),
            -glm::half_pi<float>()); // face -X
    }

    for (size_t i = 0; i < 8; ++i) {
        aiControllers_[i].Initialize(static_cast<int>(i), static_cast<uint32_t>(0x102938u + i * 7919u));
    }

    nextProjectileId_ = 1;
    aiStaggerCursor_ = 0;
    matchClock_ = 0.0f;
    matchTimeRemaining_ = cfg.match.durationSeconds;
    countdownRemaining_ = cfg.match.countdownSeconds;
    lastCountdownInt_ = static_cast<int>(std::ceil(countdownRemaining_)) + 1;
    blueScore_ = 0;
    redScore_ = 0;
    scoreLimit_ = cfg.match.scoreLimit;
    matchFinished_ = false;
    winnerTeam_ = -1;
    mvpDroneId_ = 0;
    playerHitMarkerTimer_ = 0.0f;
    playerKillConfirmTimer_ = 0.0f;

    DW_LOG_INFO("Match", "Started 4v4 TDM match on " + arena_.Name() +
                         " | Difficulty=" + ToString(cfg.match.difficulty) +
                         " | ScoreLimit=" + std::to_string(scoreLimit_));
}

const Drone* MatchManager::PlayerDrone() const {
    if (drones_.empty()) return nullptr;
    return &drones_[0];
}

std::vector<MatchEvent> MatchManager::ConsumeEvents() {
    std::vector<MatchEvent> out;
    out.swap(events_);
    return out;
}

void MatchManager::UpdateCountdown(float dt) {
    if (countdownRemaining_ <= 0.0f) return;
    countdownRemaining_ = std::max(0.0f, countdownRemaining_ - dt);
    const int currInt = static_cast<int>(std::ceil(countdownRemaining_));
    if (currInt < lastCountdownInt_ && currInt > 0) {
        lastCountdownInt_ = currInt;
        events_.push_back({MatchEvent::Type::CountdownTick, drones_[0].position, {0, 1, 0}, Palette::ElectricCyan, 0});
    }
    for (auto& d : drones_) {
        d.UpdateVisualAnimation(dt, DroneControlInput{});
    }
}

void MatchManager::UpdatePlaying(float dt, const DroneControlInput& playerInput, float playerYaw, float playerPitch,
                                 EmitterType playerEmitter) {
    if (matchFinished_) return;

    matchClock_ += dt;
    matchTimeRemaining_ = std::max(0.0f, matchTimeRemaining_ - dt);
    playerHitMarkerTimer_ = std::max(0.0f, playerHitMarkerTimer_ - dt);
    playerKillConfirmTimer_ = std::max(0.0f, playerKillConfirmTimer_ - dt);

    // Fade kill feed
    for (auto& kf : killFeed_) {
        kf.timeRemaining -= dt;
    }
    killFeed_.erase(
        std::remove_if(killFeed_.begin(), killFeed_.end(),
                       [](const KillFeedEntry& e) { return e.timeRemaining <= 0.0f; }),
        killFeed_.end());

    const auto& aiProfile = config_.aiProfiles[static_cast<size_t>(config_.match.difficulty)];

    // Staggered AI tactical decisions (2 bots per tick => ~15 Hz per bot)
    for (int s = 0; s < 2; ++s) {
        const size_t idx = static_cast<size_t>(aiStaggerCursor_ % 8);
        aiStaggerCursor_ = (aiStaggerCursor_ + 1) % 8;
        if (!drones_[idx].isPlayer) {
            aiControllers_[idx].UpdateDecision(drones_[idx], drones_, arena_, navGraph_, aiProfile, dt * 4.0f);
        }
    }

    // 1..4: Controller inputs, movement, collisions, firing & abilities
    for (size_t i = 0; i < drones_.size(); ++i) {
        Drone& d = drones_[i];
        DroneControlInput cmd;
        if (d.isPlayer) {
            d.yaw = playerYaw;
            d.pitch = playerPitch;
            d.activeEmitter = playerEmitter;
            cmd = playerInput;
        } else {
            cmd = aiControllers_[i].ComputeControl(d, drones_, arena_, aiProfile, dt);
        }

        d.StepPhysics(cmd, dt, config_, arena_);
        d.StepTimersAndRegen(dt, config_, arena_);
        d.UpdateVisualAnimation(dt, cmd);

        if (d.alive) {
            if (cmd.activateShield) TryActivateShield(d);
            if (cmd.activateSurge)  TryActivateSurge(d);
            if (cmd.fire)           TryFireDrone(d, d.activeEmitter);
        } else if (d.respawnTimer <= 0.0f) {
            const size_t spawnIdx = (d.team == Team::Blue) ? i : (i - 4);
            const float spawnYaw = (d.team == Team::Blue) ? glm::half_pi<float>() : -glm::half_pi<float>();
            d.Respawn(arena_.GetSpawnPoint(d.team, spawnIdx), spawnYaw, config_.match.spawnProtectionSeconds);
            events_.push_back({MatchEvent::Type::DroneRespawned, d.position, {0, 1, 0},
                               (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson, d.id});
        }
    }

    // 5..7: Swept projectiles & damage
    StepProjectiles(dt);

    // 8: Win condition checks
    if (blueScore_ >= scoreLimit_ || redScore_ >= scoreLimit_ || matchTimeRemaining_ <= 0.0f) {
        FinalizeMatch();
    }
}

void MatchManager::TryActivateShield(Drone& d) {
    if (d.shieldAbilityCooldown > 0.0f || d.energy < config_.shieldAbility.energyCost) return;
    d.energy = std::max(0.0f, d.energy - config_.shieldAbility.energyCost);
    d.timeSinceEnergyUse = 0.0f;
    d.shieldAbilityActive = true;
    d.shieldAbilityTimer = config_.shieldAbility.duration;
    d.shieldAbilityCooldown = config_.shieldAbility.cooldown;
    events_.push_back({MatchEvent::Type::ShieldActivated, d.position, {0, 1, 0},
                       (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson, d.id});
}

void MatchManager::TryActivateSurge(Drone& d) {
    if (d.surgeCooldown > 0.0f) return;
    d.surgeActive = true;
    d.surgeTimer = config_.surgeAbility.duration;
    d.surgeCooldown = config_.surgeAbility.cooldown;
    d.energy = std::min(d.stats.maxEnergy, d.energy + config_.surgeAbility.energyRestore);

    // Knockback shockwave on nearby enemies
    for (auto& other : drones_) {
        if (!other.alive || other.team == d.team) continue;
        const glm::vec3 delta = other.position - d.position;
        const float dist = glm::length(delta);
        if (dist > 0.01f && dist <= config_.surgeAbility.shockwaveRadius) {
            const glm::vec3 pushDir = delta / dist;
            other.velocity += pushDir * config_.surgeAbility.shockwaveForce;
        }
    }

    events_.push_back({MatchEvent::Type::SurgeActivated, d.position, {0, 1, 0}, Palette::EnergyViolet, d.id});
}

void MatchManager::TryFireDrone(Drone& d, EmitterType emitter) {
    if (d.fireCooldown > 0.0f) return;
    const WeaponStats& w = (emitter == EmitterType::Pulse) ? config_.pulse : config_.orb;
    if (d.energy < w.energyCost) return;

    d.energy = std::max(0.0f, d.energy - w.energyCost);
    d.timeSinceEnergyUse = 0.0f;

    const float rateMult = d.surgeActive ? config_.surgeAbility.fireRateMultiplier : 1.0f;
    d.fireCooldown = w.cooldown / rateMult;
    d.muzzleFlashTimer = 0.08f;
    ++d.shotsFired;

    // Firing cancels remaining spawn protection fairly
    if (d.spawnProtectionTimer > 0.0f) {
        d.spawnProtectionTimer = 0.0f;
    }

    Projectile p;
    p.id = nextProjectileId_++;
    p.ownerId = d.id;
    p.team = d.team;
    p.type = emitter;
    p.position = d.MuzzlePosition();
    p.prevPosition = p.position;
    p.velocity = d.Forward() * w.speed;
    p.radius = w.radius;
    p.damage = d.stats.energyDamage * w.damageMultiplier;
    p.splashRadius = w.splashRadius;
    p.lifetime = w.lifetime;
    p.age = 0.0f;
    p.active = true;
    projectiles_.push_back(p);

    const glm::vec3 color = (emitter == EmitterType::ChargedOrb)
                                ? ((d.team == Team::Blue) ? Palette::EnergyViolet : Palette::EnemyCrimson)
                                : ((d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson);
    events_.push_back({(emitter == EmitterType::Pulse) ? MatchEvent::Type::ShotPulse : MatchEvent::Type::ShotOrb,
                       p.position, d.Forward(), color, d.id});
}

void MatchManager::StepProjectiles(float dt) {
    for (auto& p : projectiles_) {
        if (!p.active) continue;

        p.prevPosition = p.position;
        p.position += p.velocity * dt;
        p.age += dt;

        if (p.age >= p.lifetime) {
            p.active = false;
            continue;
        }

        // 1. Check swept world collision first
        const RayHit worldHit = CollisionSystem::RaycastWorld(
            p.prevPosition, p.position, arena_.Bounds(), arena_.StaticBoxes(), arena_.StaticCylinders());

        // 2. Check swept enemy drone spheres
        int hitDroneIdx = -1;
        RayHit bestDroneHit;
        bestDroneHit.t = worldHit.hit ? worldHit.t : 2.0f;

        for (size_t i = 0; i < drones_.size(); ++i) {
            const Drone& cand = drones_[i];
            if (!cand.alive || cand.id == p.ownerId) continue;
            if (!config_.match.friendlyFire && cand.team == p.team) continue;

            const RayHit dh = CollisionSystem::IntersectSegmentSphere(
                p.prevPosition, p.position, cand.position, cand.stats.collisionRadius + p.radius);
            if (dh.hit && dh.t < bestDroneHit.t) {
                bestDroneHit = dh;
                hitDroneIdx = static_cast<int>(i);
            }
        }

        auto applySplashIfOrb = [&](const glm::vec3& center, int directVictimId) {
            if (p.splashRadius <= 0.0f) return;
            for (auto& cand : drones_) {
                if (!cand.alive || cand.id == directVictimId) continue;
                if (!config_.match.friendlyFire && cand.team == p.team) continue;
                const float d = glm::length(cand.position - center);
                if (d <= p.splashRadius) {
                    const float falloff = 1.0f - (d / p.splashRadius) * 0.65f;
                    bool hitSh = false, elim = false;
                    const float dealt = cand.ApplyDamage(p.damage * 0.65f * falloff, p.ownerId, matchClock_, hitSh, elim);
                    if (dealt > 0.0f && p.ownerId >= 0 && p.ownerId < static_cast<int>(drones_.size())) {
                        drones_[static_cast<size_t>(p.ownerId)].damageDealt += dealt;
                        if (p.ownerId == 0 && drones_[0].isPlayer) playerHitMarkerTimer_ = 0.22f;
                    }
                    if (elim) HandleElimination(cand, p.ownerId, p.type);
                }
            }
        };

        if (hitDroneIdx >= 0) {
            p.active = false;
            Drone& victim = drones_[static_cast<size_t>(hitDroneIdx)];
            bool hitShield = false;
            bool eliminated = false;
            const float dealt = victim.ApplyDamage(p.damage, p.ownerId, matchClock_, hitShield, eliminated);

            if (p.ownerId >= 0 && p.ownerId < static_cast<int>(drones_.size())) {
                Drone& attacker = drones_[static_cast<size_t>(p.ownerId)];
                ++attacker.shotsHit;
                attacker.damageDealt += dealt;
                if (attacker.isPlayer) {
                    playerHitMarkerTimer_ = 0.24f;
                }
            }

            const glm::vec3 hitCol = (victim.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
            events_.push_back({hitShield ? MatchEvent::Type::ShieldImpact : MatchEvent::Type::HullImpact,
                               bestDroneHit.point, bestDroneHit.normal, hitCol, victim.id});

            if (eliminated) {
                HandleElimination(victim, p.ownerId, p.type);
            }
            applySplashIfOrb(bestDroneHit.point, victim.id);
        } else if (worldHit.hit) {
            p.active = false;
            const glm::vec3 sparkCol = (p.type == EmitterType::ChargedOrb) ? Palette::EnergyViolet : Palette::WarningAmber;
            events_.push_back({MatchEvent::Type::WorldImpact, worldHit.point, worldHit.normal, sparkCol, -1});
            applySplashIfOrb(worldHit.point, -1);
        }
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const Projectile& p) { return !p.active; }),
        projectiles_.end());
}

void MatchManager::HandleElimination(Drone& victim, int attackerId, EmitterType weapon) {
    // Guarantee elimination registers only once
    if (victim.respawnTimer > 0.0f) return;

    victim.alive = false;
    victim.respawnTimer = config_.match.respawnDelaySeconds;
    ++victim.deaths;

    std::string killerName = "REACTOR";
    Team killerTeam = (victim.team == Team::Blue) ? Team::Red : Team::Blue;

    if (attackerId >= 0 && attackerId < static_cast<int>(drones_.size()) && attackerId != victim.id) {
        Drone& killer = drones_[static_cast<size_t>(attackerId)];
        killerName = killer.name;
        killerTeam = killer.team;
        if (killer.team != victim.team) {
            ++killer.eliminations;
            killer.score += 100;
            if (killer.team == Team::Blue) {
                ++blueScore_;
            } else {
                ++redScore_;
            }
            if (killer.isPlayer) {
                playerKillConfirmTimer_ = 1.4f;
            }
        }
    }

    // Credit assists to teammates who damaged victim within last 6.0s
    for (size_t i = 0; i < drones_.size(); ++i) {
        if (static_cast<int>(i) == attackerId || static_cast<int>(i) == victim.id) continue;
        if (drones_[i].team == victim.team) continue;
        if ((matchClock_ - victim.damageTimestampByAttacker[i]) <= 6.0f) {
            ++drones_[i].assists;
            drones_[i].score += 50;
        }
    }

    // Update all scores safely
    for (auto& d : drones_) {
        d.score = d.eliminations * 100 + d.assists * 50 + static_cast<int>(d.damageDealt * 0.1f);
    }

    killFeed_.insert(killFeed_.begin(), {killerName, killerTeam, victim.name, victim.team, weapon, 5.5f});
    if (killFeed_.size() > 5) {
        killFeed_.resize(5);
    }

    events_.push_back({MatchEvent::Type::DroneDestroyed, victim.position, {0, 1, 0},
                       (victim.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson, victim.id});
}

void MatchManager::FinalizeMatch() {
    if (matchFinished_) return;
    matchFinished_ = true;

    if (blueScore_ > redScore_) {
        winnerTeam_ = 0;
    } else if (redScore_ > blueScore_) {
        winnerTeam_ = 1;
    } else {
        winnerTeam_ = -1; // Draw
    }

    int bestId = 0;
    int bestScore = -1;
    for (const auto& d : drones_) {
        if (d.score > bestScore || (d.score == bestScore && d.eliminations > drones_[static_cast<size_t>(bestId)].eliminations)) {
            bestScore = d.score;
            bestId = d.id;
        }
    }
    mvpDroneId_ = bestId;
    events_.push_back({MatchEvent::Type::MatchEnded, {0, 0, 0}, {0, 1, 0}, Palette::ElectricCyan, mvpDroneId_});
    DW_LOG_INFO("Match", "Match ended: BLUE " + std::to_string(blueScore_) + " - RED " + std::to_string(redScore_) +
                         " | Winner=" + std::to_string(winnerTeam_) + " | MVP=" + drones_[static_cast<size_t>(mvpDroneId_)].name);
}

} // namespace dw
