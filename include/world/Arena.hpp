#pragma once

#include "core/Types.hpp"
#include "physics/CollisionSystem.hpp"

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace dw {

struct RechargeStation {
    std::string id;
    glm::vec3 position{0.0f};
    float radius = 3.6f;
    float energyPerSec = 26.0f;
    float shieldPerSec = 7.0f;
};

struct VisualBoxProp {
    glm::vec3 center{0.0f};
    glm::vec3 halfExtents{1.0f};
    glm::vec3 albedo{Palette::MetallicSteel};
    glm::vec3 emissive{0.0f};
    float emissiveStrength = 0.0f;
    bool castShadow = true;
};

class Arena {
public:
    bool LoadFromJson(const std::string& path);
    void LoadDefaultNeonFoundry();

    const std::string& Name() const { return name_; }
    const ArenaBounds& Bounds() const { return bounds_; }
    const glm::vec3& ReactorPos() const { return reactorPos_; }
    float ReactorRadius() const { return reactorRadius_; }
    float ReactorHeight() const { return reactorHeight_; }
    float ReactorCoreRadius() const { return reactorCoreRadius_; }

    const std::vector<AABB>& StaticBoxes() const { return boxes_; }
    const std::vector<CylinderObstacle>& StaticCylinders() const { return cylinders_; }
    const std::vector<RechargeStation>& RechargeStations() const { return rechargeStations_; }
    const std::vector<glm::vec3>& BlueSpawns() const { return blueSpawns_; }
    const std::vector<glm::vec3>& RedSpawns() const { return redSpawns_; }
    const std::vector<VisualBoxProp>& DecorativeProps() const { return decorativeProps_; }

    glm::vec3 GetSpawnPoint(Team team, size_t index) const;

private:
    void GenerateVisualProps();

    std::string name_ = "NEON FOUNDRY";
    ArenaBounds bounds_;
    glm::vec3 reactorPos_{0.0f, 0.0f, 0.0f};
    float reactorRadius_ = 3.4f;
    float reactorHeight_ = 12.5f;
    float reactorCoreRadius_ = 1.15f;

    std::vector<AABB> boxes_;
    std::vector<CylinderObstacle> cylinders_;
    std::vector<RechargeStation> rechargeStations_;
    std::vector<glm::vec3> blueSpawns_;
    std::vector<glm::vec3> redSpawns_;
    std::vector<VisualBoxProp> decorativeProps_;
};

} // namespace dw
