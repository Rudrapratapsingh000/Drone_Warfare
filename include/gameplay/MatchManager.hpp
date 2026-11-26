#pragma once

#include "ai/AIController.hpp"
#include "ai/NavigationGraph.hpp"
#include "core/Types.hpp"
#include "entities/Drone.hpp"
#include "gameplay/Projectile.hpp"
#include "world/Arena.hpp"

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace dw {

struct KillFeedEntry {
    std::string killerName;
    Team killerTeam = Team::Blue;
    std::string victimName;
    Team victimTeam = Team::Red;
    EmitterType weapon = EmitterType::Pulse;
    float timeRemaining = 5.0f;
};

struct MatchEvent {
    enum class Type {
        ShotPulse,
        ShotOrb,
        ShieldImpact,
        HullImpact,
        WorldImpact,
        DroneDestroyed,
        DroneRespawned,
        ShieldActivated,
        SurgeActivated,
        CountdownTick,
        MatchEnded
    };
    Type type = Type::ShotPulse;
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec3 color{Palette::ElectricCyan};
    int droneId = -1;
};

class MatchManager {
public:
    void StartMatch(const GameConfig& cfg, const std::string& arenaJsonPath = "config/arena_neon_foundry.json");
    void UpdateCountdown(float dt);
    void UpdatePlaying(float dt, const DroneControlInput& playerInput, float playerYaw, float playerPitch,
                       EmitterType playerEmitter);

    const Arena& GetArena() const { return arena_; }
    const NavigationGraph& GetNavGraph() const { return navGraph_; }
    const std::vector<Drone>& Drones() const { return drones_; }
    std::vector<Drone>& DronesMut() { return drones_; }
    const Drone* PlayerDrone() const;
    const std::vector<Projectile>& Projectiles() const { return projectiles_; }
    const std::vector<KillFeedEntry>& KillFeed() const { return killFeed_; }
    const std::vector<AIController>& AIControllers() const { return aiControllers_; }

    std::vector<MatchEvent> ConsumeEvents();

    int BlueScore() const { return blueScore_; }
    int RedScore() const { return redScore_; }
    int ScoreLimit() const { return scoreLimit_; }
    float MatchTimeRemaining() const { return matchTimeRemaining_; }
    float CountdownRemaining() const { return countdownRemaining_; }
    bool IsCountdownFinished() const { return countdownRemaining_ <= 0.0f; }
    bool IsMatchFinished() const { return matchFinished_; }
    int WinnerTeam() const { return winnerTeam_; } // 0 = Blue, 1 = Red, -1 = Draw
    int MvpDroneId() const { return mvpDroneId_; }
    float PlayerHitMarkerTimer() const { return playerHitMarkerTimer_; }
    float PlayerKillConfirmTimer() const { return playerKillConfirmTimer_; }
    bool IsBotOnlyMode() const { return config_.match.botOnlyMode; }

    // Helpers exposed for unit testing
    static float SafeKD(int elims, int deaths);
    static float SafeAccuracyPercent(int hits, int fired);

private:
    void TryFireDrone(Drone& d, EmitterType emitter);
    void TryActivateShield(Drone& d);
    void TryActivateSurge(Drone& d);
    void StepProjectiles(float dt);
    void HandleElimination(Drone& victim, int attackerId, EmitterType weapon);
    void FinalizeMatch();

    GameConfig config_;
    Arena arena_;
    NavigationGraph navGraph_;

    std::vector<Drone> drones_;
    std::vector<AIController> aiControllers_;
    std::vector<Projectile> projectiles_;
    std::vector<KillFeedEntry> killFeed_;
    std::vector<MatchEvent> events_;

    int nextProjectileId_ = 1;
    int aiStaggerCursor_ = 0;
    float matchClock_ = 0.0f;
    float matchTimeRemaining_ = 300.0f;
    float countdownRemaining_ = 3.0f;
    int lastCountdownInt_ = 4;

    int blueScore_ = 0;
    int redScore_ = 0;
    int scoreLimit_ = 25;
    bool matchFinished_ = false;
    int winnerTeam_ = -1;
    int mvpDroneId_ = 0;

    float playerHitMarkerTimer_ = 0.0f;
    float playerKillConfirmTimer_ = 0.0f;
};

} // namespace dw
