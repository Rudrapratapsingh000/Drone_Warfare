#pragma once

#include "core/Types.hpp"
#include "effects/ParticleSystem.hpp"
#include "entities/Drone.hpp"
#include "gameplay/Projectile.hpp"
#include "renderer/LightingSystem.hpp"
#include "renderer/Renderer.hpp"

#include <array>
#include <string>

namespace dw {

class DroneRenderer {
public:
    void Initialize(ResourceManager& resources, const std::string& assetDir = "assets");

    void RenderDrone(const Drone& drone, Renderer& renderer, bool hideLocalHull, float elapsedSeconds) const;
    void RenderProjectiles(const std::vector<Projectile>& projectiles, Renderer& renderer, LightingState& lighting) const;
    void RenderHangarStage(DroneClass cls, float turntableYaw, float elapsedSeconds,
                           Renderer& renderer, LightingState& lighting, ParticleSystem& particles) const;

    void EmitDroneParticles(const Drone& drone, ParticleSystem& particles, float dt) const;

private:
    struct FallbackMeshes {
        Mesh* hull = nullptr;
        Mesh* core = nullptr;
        Mesh* rotor = nullptr;
        Mesh* muzzle = nullptr;
    };

    static glm::vec3 RotorOffset(DroneClass cls);

    std::array<const ModelGPU*, 3> classModels_{};
    std::array<FallbackMeshes, 3> fallbackMeshes_{};
    const ModelGPU* crateModel_ = nullptr;
    const ModelGPU* bannerModel_ = nullptr;

    Mesh* pulseMesh_ = nullptr;
    Mesh* orbMesh_ = nullptr;
    Mesh* exhaustConeMesh_ = nullptr;
    Mesh* muzzleMesh_ = nullptr;
    Mesh* hangarPadMesh_ = nullptr;
    Mesh* hangarRingMesh_ = nullptr;
    Mesh* hangarFloorMesh_ = nullptr;
    Mesh* hangarWallMesh_ = nullptr;
    Mesh* lightBeamMesh_ = nullptr;
};

} // namespace dw
