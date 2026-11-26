#pragma once

#include "ai/NavigationGraph.hpp"
#include "core/Types.hpp"
#include "entities/Drone.hpp"
#include "world/Arena.hpp"

#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace dw {

enum class AIState : uint8_t {
    Spawning = 0,
    Patrolling,
    Navigating,
    Engaging,
    Evading,
    Recovering,
    Respawning
};

inline const char* ToString(AIState s) {
    switch (s) {
        case AIState::Spawning:   return "Spawning";
        case AIState::Patrolling: return "Patrolling";
        case AIState::Navigating: return "Navigating";
        case AIState::Engaging:   return "Engaging";
        case AIState::Evading:    return "Evading";
        case AIState::Recovering: return "Recovering";
        case AIState::Respawning: return "Respawning";
    }
    return "Patrolling";
}

class AIController {
public:
    void Initialize(int droneIndex, uint32_t seed);

    // Tactical decision (can be staggered across frames for performance)
    void UpdateDecision(Drone& self, const std::vector<Drone>& allDrones,
                        const Arena& arena, const NavigationGraph& nav,
                        const AIDifficultyProfile& profile, float dt);

    // Smooth steering and firing executed every 60 Hz simulation step
    DroneControlInput ComputeControl(Drone& self, const std::vector<Drone>& allDrones,
                                     const Arena& arena, const AIDifficultyProfile& profile, float dt);

    AIState CurrentState() const { return state_; }
    const std::vector<glm::vec3>& CurrentPath() const { return path_; }
    int TargetDroneId() const { return targetId_; }

private:
    float RandFloat(float lo, float hi);
    glm::vec3 ChoosePatrolDestination(const Drone& self, const Arena& arena, const NavigationGraph& nav);

    int droneId_ = 0;
    uint32_t rng_ = 12345u;
    AIState state_ = AIState::Spawning;

    int targetId_ = -1;
    bool hasTargetLOS_ = false;
    float reactionTimer_ = 0.0f;
    float fireBurstTimer_ = 0.0f;
    float strafeSign_ = 1.0f;
    float strafeFlipTimer_ = 1.5f;
    float stuckTimer_ = 0.0f;
    float repathTimer_ = 0.0f;
    glm::vec3 lastCheckPos_{0.0f};
    glm::vec3 goalPos_{0.0f};
    std::vector<glm::vec3> path_;
    size_t pathIndex_ = 0;
    float aimYawOffset_ = 0.0f;
    float aimPitchOffset_ = 0.0f;
};

} // namespace dw
