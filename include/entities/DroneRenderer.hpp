#pragma once

#include "core/Types.hpp"
#include "effects/ParticleSystem.hpp"
#include "entities/Drone.hpp"
#include "gameplay/Projectile.hpp"
#include "renderer/LightingSystem.hpp"
#include "renderer/Renderer.hpp"

#include <array>

namespace dw {

class DroneRenderer {
public:
    void Initialize(ResourceManager& resources);

    void RenderDrone(const Drone& drone, Renderer& renderer, bool hideLocalHull, float elapsedSeconds) const;
    void RenderProjectiles(const std::vector<Projectile>& projectiles, Renderer& renderer, LightingState& lighting) const;
    void RenderHangarStage(DroneClass cls, float turntableYaw, float elapsedSeconds,
                           Renderer& renderer, LightingState& lighting, ParticleSystem& particles) const;

    void EmitDroneParticles(const Drone& drone, ParticleSystem& particles, float dt) const;

private:
    struct ClassMeshes {
        Mesh* hull = nullptr;
        Mesh* core = nullptr;
        Mesh* rotor = nullptr;
        Mesh* muzzle = nullptr;
    };

    static glm::vec2 RotorOffset(DroneClass cls);

    std::array<ClassMeshes, 3> classMeshes_{};
    Mesh* pulseMesh_ = nullptr;
    Mesh* orbMesh_ = nullptr;
    Mesh* hangarPadMesh_ = nullptr;
    Mesh* hangarRingMesh_ = nullptr;
    Mesh* hangarFloorMesh_ = nullptr;
    Mesh* hangarWallMesh_ = nullptr;
};

} // namespace dw
