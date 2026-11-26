#include "entities/DroneRenderer.hpp"
#include "geometry/DroneMeshBuilder.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

void DroneRenderer::Initialize(ResourceManager& resources) {
    const std::array<DroneClass, 3> classes{DroneClass::Phantom, DroneClass::Vanguard, DroneClass::Titan};
    for (size_t i = 0; i < classes.size(); ++i) {
        const auto set = DroneMeshBuilder::Build(classes[i]);
        const std::string prefix = std::string("drone_") + ToString(classes[i]);
        classMeshes_[i].hull   = resources.UploadMesh(prefix + "_hull", set.hull);
        classMeshes_[i].core   = resources.UploadMesh(prefix + "_core", set.core);
        classMeshes_[i].rotor  = resources.UploadMesh(prefix + "_rotor", set.thrusterRotor);
        classMeshes_[i].muzzle = resources.UploadMesh(prefix + "_muzzle", set.muzzleFlash);
    }

    pulseMesh_ = resources.UploadMesh("proj_pulse", PrimitiveMeshGenerator::CreateCapsule(0.11f, 0.55f, 10, 4));
    orbMesh_   = resources.UploadMesh("proj_orb", PrimitiveMeshGenerator::CreateUVSphere(0.32f, 16, 12));

    hangarFloorMesh_ = resources.UploadMesh("hangar_floor", PrimitiveMeshGenerator::CreateCuboid({14.0f, 0.25f, 14.0f}));
    hangarPadMesh_   = resources.UploadMesh("hangar_pad", PrimitiveMeshGenerator::CreateCylinder(2.5f, 2.3f, 0.26f, 32, true));
    hangarRingMesh_  = resources.UploadMesh("hangar_ring", PrimitiveMeshGenerator::CreateTorus(2.4f, 0.08f, 36, 12));
    hangarWallMesh_  = resources.UploadMesh("hangar_wall", PrimitiveMeshGenerator::CreateBevelledPanel({0.5f, 0.5f, 0.5f}, 0.04f));
}

glm::vec2 DroneRenderer::RotorOffset(DroneClass cls) {
    switch (cls) {
        case DroneClass::Phantom:  return {0.68f, 0.22f};
        case DroneClass::Vanguard: return {1.12f, 0.08f};
        case DroneClass::Titan:    return {1.36f, 0.08f};
    }
    return {1.12f, 0.08f};
}

void DroneRenderer::RenderDrone(const Drone& drone, Renderer& renderer, bool hideLocalHull, float elapsedSeconds) const {
    if (!drone.alive) return;

    const auto& meshes = classMeshes_[static_cast<size_t>(drone.droneClass)];
    const glm::mat4 world = drone.RenderWorldMatrix();
    const glm::vec3 teamColor = (drone.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
    const glm::vec3 armorTint = (drone.team == Team::Blue)
                                    ? glm::vec3(0.16f, 0.24f, 0.34f)
                                    : glm::vec3(0.28f, 0.16f, 0.22f);

    if (!hideLocalHull) {
        if (meshes.hull) {
            RenderCommand hullCmd;
            hullCmd.mesh = meshes.hull;
            hullCmd.model = world;
            hullCmd.boundsCenter = drone.position;
            hullCmd.boundsRadius = drone.stats.collisionRadius * 1.8f;
            hullCmd.material = Material::MetallicArmor(armorTint);
            hullCmd.material.emissiveColor = teamColor;
            hullCmd.material.emissiveStrength = 0.08f;
            hullCmd.material.damageFlash = drone.damageFlash;
            renderer.SubmitMesh(hullCmd);
        }

        if (meshes.core) {
            const float pulse = 1.6f + 0.55f * std::sin(drone.corePulsePhase) + (drone.boosting ? 0.9f : 0.0f);
            RenderCommand coreCmd;
            coreCmd.mesh = meshes.core;
            coreCmd.model = world;
            coreCmd.boundsCenter = drone.position;
            coreCmd.boundsRadius = drone.stats.collisionRadius * 1.5f;
            coreCmd.material = Material::Emissive(
                (drone.spawnProtectionTimer > 0.0f) ? Palette::RecoveryGreen : teamColor, pulse);
            coreCmd.material.damageFlash = drone.damageFlash;
            coreCmd.castShadow = false;
            renderer.SubmitMesh(coreCmd);
        }

        if (meshes.rotor) {
            const glm::vec2 off = RotorOffset(drone.droneClass);
            for (int side : {-1, 1}) {
                glm::mat4 rm = glm::translate(world, {off.x * static_cast<float>(side), 0.0f, off.y});
                rm = glm::rotate(rm, drone.thrusterSpin * static_cast<float>(side), {0.0f, 1.0f, 0.0f});
                RenderCommand rCmd;
                rCmd.mesh = meshes.rotor;
                rCmd.model = rm;
                rCmd.boundsCenter = drone.position;
                rCmd.boundsRadius = drone.stats.collisionRadius * 1.6f;
                rCmd.material = Material::MetallicArmor({0.45f, 0.55f, 0.65f});
                rCmd.castShadow = false;
                renderer.SubmitMesh(rCmd);
            }
        }

        if (meshes.muzzle && drone.muzzleFlashTimer > 0.0f) {
            RenderCommand mCmd;
            mCmd.mesh = meshes.muzzle;
            mCmd.model = glm::translate(glm::mat4(1.0f), drone.MuzzlePosition());
            mCmd.material = Material::Emissive(
                (drone.activeEmitter == EmitterType::ChargedOrb) ? Palette::EnergyViolet : teamColor, 3.2f);
            mCmd.castShadow = false;
            renderer.SubmitMesh(mCmd);
        }
    }

    // Active Shield Dome [Q] or 2.0s Spawn Protection Aura
    if (drone.shieldAbilityActive || drone.spawnProtectionTimer > 0.0f) {
        const float r = drone.stats.collisionRadius * 1.38f;
        glm::mat4 sMat = glm::translate(glm::mat4(1.0f), drone.position + glm::vec3(0.0f, drone.hoverOffsetY, 0.0f));
        sMat = glm::rotate(sMat, elapsedSeconds * 0.8f, {0.0f, 1.0f, 0.0f});
        sMat = glm::scale(sMat, {r, r * 0.82f, r});

        ShieldRenderCommand sCmd;
        sCmd.model = sMat;
        sCmd.color = drone.shieldAbilityActive ? teamColor : Palette::RecoveryGreen;
        sCmd.opacity = hideLocalHull ? 0.30f : (drone.shieldAbilityActive ? 0.85f : 0.55f);
        sCmd.hitPulse = drone.shieldHitPulse;
        renderer.SubmitShield(sCmd);
    }
}

void DroneRenderer::RenderProjectiles(const std::vector<Projectile>& projectiles,
                                      Renderer& renderer, LightingState& lighting) const {
    for (const auto& p : projectiles) {
        if (!p.active) continue;

        const glm::vec3 color = (p.type == EmitterType::ChargedOrb)
                                    ? ((p.team == Team::Blue) ? Palette::EnergyViolet : Palette::EnemyCrimson)
                                    : ((p.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson);

        glm::mat4 model = glm::translate(glm::mat4(1.0f), p.position);
        if (p.type == EmitterType::Pulse) {
            const float speed = glm::length(p.velocity);
            if (speed > 1e-3f) {
                const glm::vec3 dir = p.velocity / speed;
                const float yaw = std::atan2(dir.x, dir.z);
                const float pitch = std::asin(std::clamp(dir.y, -0.99f, 0.99f));
                model = glm::rotate(model, yaw, {0, 1, 0});
                model = glm::rotate(model, -pitch + glm::half_pi<float>(), {1, 0, 0});
            }
            RenderCommand cmd;
            cmd.mesh = pulseMesh_;
            cmd.model = model;
            cmd.material = Material::Emissive(color, 2.8f);
            cmd.castShadow = false;
            renderer.SubmitMesh(cmd);
        } else {
            RenderCommand cmd;
            cmd.mesh = orbMesh_;
            cmd.model = model;
            cmd.material = Material::Emissive(color, 3.4f);
            cmd.castShadow = false;
            renderer.SubmitMesh(cmd);
            lighting.AddPointLight({p.position, color, 1.5f, 8.0f});
        }
    }
}

void DroneRenderer::RenderHangarStage(DroneClass cls, float turntableYaw, float elapsedSeconds,
                                      Renderer& renderer, LightingState& lighting, ParticleSystem& particles) const {
    lighting.AddPointLight({{0.0f, 3.8f, 1.5f}, Palette::ElectricCyan, 2.8f, 16.0f});
    lighting.AddPointLight({{-4.0f, 2.5f, -3.5f}, Palette::EnergyViolet, 1.4f, 14.0f});

    if (hangarFloorMesh_) {
        RenderCommand fl;
        fl.mesh = hangarFloorMesh_;
        fl.model = glm::translate(glm::mat4(1.0f), {0.0f, -0.25f, 0.0f});
        fl.material = Material::FloorGrid();
        fl.castShadow = false;
        renderer.SubmitMesh(fl);
    }

    if (hangarPadMesh_) {
        RenderCommand pad;
        pad.mesh = hangarPadMesh_;
        pad.model = glm::translate(glm::mat4(1.0f), {0.0f, 0.13f, 0.0f});
        pad.material = Material::MetallicArmor({0.13f, 0.20f, 0.30f});
        renderer.SubmitMesh(pad);
    }

    if (hangarRingMesh_) {
        RenderCommand r1;
        r1.mesh = hangarRingMesh_;
        r1.model = glm::rotate(glm::translate(glm::mat4(1.0f), {0.0f, 0.34f, 0.0f}),
                               elapsedSeconds * 0.6f, {0, 1, 0});
        r1.material = Material::Emissive(Palette::ElectricCyan, 2.0f);
        r1.castShadow = false;
        renderer.SubmitMesh(r1);

        RenderCommand r2;
        r2.mesh = hangarRingMesh_;
        r2.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 0.35f, 0.0f}), {0.65f, 1.0f, 0.65f});
        r2.material = Material::Emissive(Palette::EnergyViolet, 1.6f);
        r2.castShadow = false;
        renderer.SubmitMesh(r2);
    }

    if (hangarWallMesh_) {
        // Industrial hangar pillars in background
        for (float x : {-5.5f, 5.5f}) {
            RenderCommand p;
            p.mesh = hangarWallMesh_;
            p.model = glm::scale(glm::translate(glm::mat4(1.0f), {x, 3.0f, -6.5f}), {0.9f, 6.0f, 0.9f});
            p.material = Material::MetallicArmor({0.10f, 0.15f, 0.24f});
            renderer.SubmitMesh(p);
        }
        RenderCommand beam;
        beam.mesh = hangarWallMesh_;
        beam.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 5.4f, -6.5f}), {12.0f, 0.6f, 0.8f});
        beam.material = Material::MetallicArmor({0.09f, 0.13f, 0.21f});
        renderer.SubmitMesh(beam);

        RenderCommand strip;
        strip.mesh = hangarWallMesh_;
        strip.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 4.95f, -6.1f}), {9.0f, 0.09f, 0.1f});
        strip.material = Material::Emissive(Palette::ElectricCyan, 1.7f);
        strip.castShadow = false;
        renderer.SubmitMesh(strip);
    }

    // Preview drone hovering above pad
    Drone preview;
    DroneStats dummy;
    dummy.droneClass = cls;
    dummy.collisionRadius = (cls == DroneClass::Phantom) ? 0.85f : (cls == DroneClass::Titan) ? 1.35f : 1.05f;
    preview.Initialize(0, ToString(cls), Team::Blue, cls, false, dummy,
                       {0.0f, 1.45f, 0.0f}, turntableYaw);
    preview.spawnProtectionTimer = 0.0f;
    preview.hoverOffsetY = 0.11f * std::sin(elapsedSeconds * 2.4f);
    preview.corePulsePhase = elapsedSeconds * 3.8f;
    preview.thrusterSpin = elapsedSeconds * 16.0f;
    RenderDrone(preview, renderer, false, elapsedSeconds);

    // Subtle thruster glow particles on hangar stage
    const glm::vec2 rOff = RotorOffset(cls);
    const glm::mat4 rot = glm::rotate(glm::mat4(1.0f), -turntableYaw, {0, 1, 0});
    for (int side : {-1, 1}) {
        const glm::vec3 worldThruster = preview.position + glm::vec3(0, preview.hoverOffsetY, 0) +
                                        glm::vec3(rot * glm::vec4(rOff.x * static_cast<float>(side), -0.15f, rOff.y, 0.0f));
        particles.EmitThrusterPlume(worldThruster, {0.0f, -1.0f, 0.0f}, Palette::ElectricCyan, false);
    }
}

void DroneRenderer::EmitDroneParticles(const Drone& drone, ParticleSystem& particles, float /*dt*/) const {
    if (!drone.alive) return;
    const glm::vec3 teamColor = (drone.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
    const glm::vec2 off = RotorOffset(drone.droneClass);
    const glm::mat4 world = drone.RenderWorldMatrix();

    for (int side : {-1, 1}) {
        const glm::vec3 p = glm::vec3(world * glm::vec4(off.x * static_cast<float>(side), -0.14f, off.y, 1.0f));
        const glm::vec3 dir = -drone.Forward() * (drone.boosting ? 1.0f : 0.45f) + glm::vec3(0.0f, -0.75f, 0.0f);
        particles.EmitThrusterPlume(p, glm::normalize(dir), teamColor, drone.boosting);
    }
}

} // namespace dw
