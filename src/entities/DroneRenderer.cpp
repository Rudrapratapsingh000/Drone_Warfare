#include "entities/DroneRenderer.hpp"
#include "geometry/DroneMeshBuilder.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"
#include "renderer/MaterialMapper.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

void DroneRenderer::Initialize(ResourceManager& resources, const std::string& assetDir) {
    const std::array<DroneClass, 3> classes{DroneClass::Phantom, DroneClass::Vanguard, DroneClass::Titan};
    const std::array<const char*, 3> modelFiles{"phantom.obj", "vanguard.obj", "titan.obj"};

    for (size_t i = 0; i < classes.size(); ++i) {
        const std::string key = std::string("drone_") + ToString(classes[i]);
        classModels_[i] = resources.LoadModel(key, assetDir + "/models/drones/" + modelFiles[i]);

        // Always keep procedural meshes compiled as muzzle / guaranteed fallback
        const auto set = DroneMeshBuilder::Build(classes[i]);
        fallbackMeshes_[i].hull   = resources.UploadMesh(key + "_fallback_hull", set.hull);
        fallbackMeshes_[i].core   = resources.UploadMesh(key + "_fallback_core", set.core);
        fallbackMeshes_[i].rotor  = resources.UploadMesh(key + "_fallback_rotor", set.thrusterRotor);
        fallbackMeshes_[i].muzzle = resources.UploadMesh(key + "_fallback_muzzle", set.muzzleFlash);
    }

    crateModel_  = resources.LoadModel("env_crate_heavy", assetDir + "/models/environment/crate_heavy.obj");
    bannerModel_ = resources.LoadModel("env_banner",      assetDir + "/models/environment/banner.obj");

    pulseMesh_       = resources.UploadMesh("proj_pulse",   PrimitiveMeshGenerator::CreateCapsule(0.10f, 0.65f, 10, 4));
    orbMesh_         = resources.UploadMesh("proj_orb",     PrimitiveMeshGenerator::CreateUVSphere(0.32f, 18, 12));
    exhaustConeMesh_ = resources.UploadMesh("drone_exhaust_cone", PrimitiveMeshGenerator::CreateCone(1.0f, 1.0f, 16, false));
    muzzleMesh_      = resources.UploadMesh("drone_muzzle_flash", PrimitiveMeshGenerator::CreateUVSphere(0.14f, 10, 8));

    hangarFloorMesh_ = resources.UploadMesh("hangar_floor", PrimitiveMeshGenerator::CreateCuboid({18.0f, 0.25f, 18.0f}));
    hangarPadMesh_   = resources.UploadMesh("hangar_pad",   PrimitiveMeshGenerator::CreateCylinder(2.75f, 2.50f, 0.28f, 36, true));
    hangarRingMesh_  = resources.UploadMesh("hangar_ring",  PrimitiveMeshGenerator::CreateTorus(2.60f, 0.065f, 40, 12));
    hangarWallMesh_  = resources.UploadMesh("hangar_wall",  PrimitiveMeshGenerator::CreateBevelledPanel({0.5f, 0.5f, 0.5f}, 0.04f));
    lightBeamMesh_   = resources.UploadMesh("volumetric_cone", PrimitiveMeshGenerator::CreateCylinder(0.45f, 1.45f, 1.0f, 20, false));
}

glm::vec3 DroneRenderer::RotorOffset(DroneClass cls) {
    switch (cls) {
        case DroneClass::Phantom:  return {0.66f, -0.05f, 0.24f};
        case DroneClass::Vanguard: return {1.18f,  0.02f, 0.04f};
        case DroneClass::Titan:    return {1.38f,  0.295f, 0.04f};
    }
    return {1.18f, 0.02f, 0.04f};
}

void DroneRenderer::RenderDrone(const Drone& drone, Renderer& renderer, bool hideLocalHull, float elapsedSeconds) const {
    if (!drone.alive) return;

    const size_t idx = static_cast<size_t>(drone.droneClass);
    const ModelGPU* model = classModels_[idx];
    const glm::mat4 world = drone.RenderWorldMatrix();
    const glm::vec3 teamColor = (drone.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
    const float pulse = 1.05f + 0.28f * std::sin(drone.corePulsePhase) + (drone.boosting ? 0.55f : 0.0f);

    if (!hideLocalHull) {
        if (model && !model->subMeshes.empty()) {
            const glm::vec3 rOff = RotorOffset(drone.droneClass);
            const bool axialFan = (drone.droneClass == DroneClass::Phantom);

            for (const auto& sm : model->subMeshes) {
                if (!sm.mesh) continue;
                RenderCommand cmd;
                cmd.mesh = sm.mesh;
                cmd.boundsCenter = drone.position;
                cmd.boundsRadius = drone.stats.collisionRadius * 1.95f;

                if (sm.group == "rotor_left" || sm.group == "rotor_right") {
                    const float side = (sm.group == "rotor_left") ? -1.0f : 1.0f;
                    glm::mat4 rm = glm::translate(world, {rOff.x * side, rOff.y, rOff.z});
                    rm = glm::rotate(rm, drone.thrusterSpin * side,
                                     axialFan ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f));
                    cmd.model = rm;
                    cmd.castShadow = false;
                    cmd.material = ResolveObjMaterial(sm.material, drone.team, pulse, true);
                } else {
                    cmd.model = world;
                    const bool isGlow = (sm.group == "core_glow" || sm.material.rfind("emissive_", 0) == 0);
                    cmd.castShadow = !isGlow;
                    cmd.material = ResolveObjMaterial(sm.material, drone.team, pulse, true);
                    if (isGlow && drone.spawnProtectionTimer > 0.0f && sm.material == "emissive_team") {
                        cmd.material.emissiveColor = Palette::RecoveryGreen;
                        cmd.material.albedo = Palette::RecoveryGreen * 0.25f;
                    }
                    cmd.material.damageFlash = drone.damageFlash;
                }
                renderer.SubmitMesh(cmd);
            }
        } else {
            // Fallback procedural geometry if model assets unavailable
            const auto& meshes = fallbackMeshes_[idx];
            if (meshes.hull) {
                RenderCommand cmd{meshes.hull, world, Material::MetallicArmor(Palette::MetallicSteel),
                                  drone.position, drone.stats.collisionRadius * 1.8f, true};
                cmd.material.damageFlash = drone.damageFlash;
                renderer.SubmitMesh(cmd);
            }
            if (meshes.core) {
                RenderCommand cmd{meshes.core, world, Material::Emissive(teamColor, 2.0f),
                                  drone.position, drone.stats.collisionRadius * 1.5f, false};
                renderer.SubmitMesh(cmd);
            }
        }

        // Volumetric additive rear exhaust flame cones matching ref_06/ref_07/ref_08
        if (exhaustConeMesh_) {
            const float jetLen = (drone.boosting ? 1.45f : 0.72f) + 0.12f * std::sin(elapsedSeconds * 28.0f + float(drone.id));
            const float jetRad = drone.boosting ? 0.145f : 0.105f;
            auto submitJet = [&](const glm::vec3& nozzleLocalPos, float radMul, const glm::vec3& col) {
                // Cone apex at +Z (trailing rearward), base at thruster mouth
                glm::mat4 jm = glm::translate(world, nozzleLocalPos);
                jm = glm::rotate(jm, glm::half_pi<float>(), {1.0f, 0.0f, 0.0f});
                jm = glm::scale(jm, {jetRad * radMul, jetLen, jetRad * radMul});

                RenderCommand jCmd;
                jCmd.mesh = exhaustConeMesh_;
                jCmd.model = jm;
                jCmd.boundsCenter = drone.position;
                jCmd.boundsRadius = drone.stats.collisionRadius * 2.2f;
                jCmd.castShadow = false;
                jCmd.material = Material::Emissive(col, drone.boosting ? 3.8f : 2.3f);
                jCmd.material.additive = true;
                jCmd.material.alpha = drone.boosting ? 0.85f : 0.65f;
                renderer.SubmitMesh(jCmd);
            };

            if (drone.droneClass == DroneClass::Phantom) {
                submitJet({0.0f, 0.0f, 1.48f}, 0.92f, teamColor);
                submitJet({-0.66f, -0.05f, 0.92f}, 0.72f, teamColor);
                submitJet({ 0.66f, -0.05f, 0.92f}, 0.72f, teamColor);
            } else if (drone.droneClass == DroneClass::Vanguard) {
                submitJet({-0.30f, -0.05f, 1.44f}, 0.92f, teamColor);
                submitJet({ 0.30f, -0.05f, 1.44f}, 0.92f, teamColor);
            } else {
                submitJet({-0.44f, -0.06f, 1.58f}, 1.02f, teamColor);
                submitJet({ 0.44f, -0.06f, 1.58f}, 1.02f, teamColor);
                submitJet({-1.38f, -0.02f, 1.06f}, 0.85f, Palette::EnergyViolet);
                submitJet({ 1.38f, -0.02f, 1.06f}, 0.85f, Palette::EnergyViolet);
            }
        }

        if (muzzleMesh_ && drone.muzzleFlashTimer > 0.0f) {
            RenderCommand mCmd;
            mCmd.mesh = muzzleMesh_;
            mCmd.model = glm::scale(glm::translate(glm::mat4(1.0f), drone.MuzzlePosition()),
                                    glm::vec3(1.1f + 0.5f * (drone.muzzleFlashTimer / 0.07f)));
            mCmd.material = Material::Emissive(
                (drone.activeEmitter == EmitterType::ChargedOrb) ? Palette::EnergyViolet : teamColor, 4.2f);
            mCmd.material.additive = true;
            mCmd.material.alpha = 0.85f;
            mCmd.castShadow = false;
            renderer.SubmitMesh(mCmd);
        }
    }

    // Active Shield Dome [Q] or 2.0s Spawn Protection Aura (skip own camera eye in 1st-person)
    if (!hideLocalHull && (drone.shieldAbilityActive || drone.spawnProtectionTimer > 0.0f)) {
        const float r = drone.stats.collisionRadius * 1.42f;
        glm::mat4 sMat = glm::translate(glm::mat4(1.0f), drone.position + glm::vec3(0.0f, drone.hoverOffsetY, 0.0f));
        sMat = glm::rotate(sMat, elapsedSeconds * 0.8f, {0.0f, 1.0f, 0.0f});
        sMat = glm::scale(sMat, {r, r * 0.84f, r});

        ShieldRenderCommand sCmd;
        sCmd.model = sMat;
        sCmd.color = drone.shieldAbilityActive ? teamColor : Palette::RecoveryGreen;
        sCmd.opacity = drone.shieldAbilityActive ? 0.88f : 0.55f;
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
            cmd.material = Material::Emissive(color, 3.6f);
            cmd.castShadow = false;
            renderer.SubmitMesh(cmd);
        } else {
            RenderCommand cmd;
            cmd.mesh = orbMesh_;
            cmd.model = model;
            cmd.material = Material::Emissive(color, 4.4f);
            cmd.castShadow = false;
            renderer.SubmitMesh(cmd);
            lighting.AddPointLight({p.position, color, 1.9f, 9.5f});
        }
    }
}

void DroneRenderer::RenderHangarStage(DroneClass cls, float turntableYaw, float elapsedSeconds,
                                      Renderer& renderer, LightingState& lighting, ParticleSystem& particles) const {
    lighting.AddPointLight({{ 0.0f, 4.4f,  1.8f}, Palette::ElectricCyan, 3.2f, 18.0f});
    lighting.AddPointLight({{-4.8f, 3.2f, -3.5f}, Palette::ElectricCyan, 2.0f, 16.0f});
    lighting.AddPointLight({{ 4.6f, 2.2f,  1.2f}, Palette::WarningAmber, 2.4f, 14.0f});

    // 1. Dark wet industrial foundry hangar floor deck
    if (hangarFloorMesh_) {
        RenderCommand fl;
        fl.mesh = hangarFloorMesh_;
        fl.model = glm::translate(glm::mat4(1.0f), {0.0f, -0.25f, 0.0f});
        fl.material = ResolveObjMaterial("foundry_floor", Team::Blue);
        fl.material.uvTiling = {3.5f, 3.5f};
        fl.material.gridScale = 0.0f;
        fl.castShadow = false;
        renderer.SubmitMesh(fl);
    }

    // 2. Stepped circular launch platform with Cyan + Warning Amber perimeter rim arcs (ref_01 & ref_07)
    if (hangarPadMesh_) {
        RenderCommand pad;
        pad.mesh = hangarPadMesh_;
        pad.model = glm::translate(glm::mat4(1.0f), {0.0f, 0.14f, 0.0f});
        pad.material = Material::FromPBRSet("dark_gunmetal", {0.95f, 0.98f, 1.05f});
        renderer.SubmitMesh(pad);

        RenderCommand upperPad;
        upperPad.mesh = hangarPadMesh_;
        upperPad.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 0.28f, 0.0f}), {0.82f, 0.50f, 0.82f});
        upperPad.material = Material::FromPBRSet("titanium_armor", {0.9f, 0.95f, 1.0f});
        renderer.SubmitMesh(upperPad);
    }

    if (hangarRingMesh_) {
        RenderCommand r1;
        r1.mesh = hangarRingMesh_;
        r1.model = glm::rotate(glm::translate(glm::mat4(1.0f), {0.0f, 0.34f, 0.0f}),
                               elapsedSeconds * 0.45f, {0, 1, 0});
        r1.material = Material::Emissive(Palette::ElectricCyan, 2.4f);
        r1.castShadow = false;
        renderer.SubmitMesh(r1);

        RenderCommand r2;
        r2.mesh = hangarRingMesh_;
        r2.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 0.36f, 0.0f}), {0.66f, 1.0f, 0.66f});
        r2.material = Material::Emissive(Palette::ElectricCyan, 1.9f);
        r2.castShadow = false;
        renderer.SubmitMesh(r2);

        RenderCommand rAmber;
        rAmber.mesh = hangarRingMesh_;
        rAmber.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 0.14f, 0.0f}), {1.04f, 0.85f, 1.04f});
        rAmber.material = Material::Emissive(Palette::WarningAmber, 1.6f);
        rAmber.castShadow = false;
        renderer.SubmitMesh(rAmber);
    }

    // 3. Detailed hangar bay architecture: pillars, gantry overhead trusses, catwalk rail, skylights
    if (hangarWallMesh_) {
        auto boxCmd = [&](const glm::vec3& pos, const glm::vec3& scale, const std::string& pbr, const glm::vec2& uv = {1.0f, 1.0f}) {
            RenderCommand c;
            c.mesh = hangarWallMesh_;
            c.model = glm::scale(glm::translate(glm::mat4(1.0f), pos), scale);
            c.material = Material::FromPBRSet(pbr);
            c.material.uvTiling = uv;
            renderer.SubmitMesh(c);
        };

        // Back wall panels
        boxCmd({0.0f, 4.5f, -9.2f}, {22.0f, 9.5f, 0.6f}, "industrial_concrete", {4.0f, 2.0f});
        boxCmd({-10.5f, 4.5f, -2.0f}, {0.6f, 9.5f, 16.0f}, "industrial_concrete", {3.0f, 2.0f});
        boxCmd({ 10.5f, 4.5f, -2.0f}, {0.6f, 9.5f, 16.0f}, "industrial_concrete", {3.0f, 2.0f});

        // Heavy structural steel pillars & horizontal catwalks
        for (float x : {-6.2f, 6.2f}) {
            boxCmd({x, 3.6f, -7.2f}, {1.05f, 7.2f, 1.05f}, "dark_gunmetal");
            boxCmd({x * 0.92f, 3.8f, -2.5f}, {0.85f, 7.6f, 0.85f}, "painted_steel");
        }
        boxCmd({0.0f, 6.2f, -7.2f}, {16.0f, 0.75f, 1.1f}, "dark_gunmetal");
        boxCmd({0.0f, 7.1f, -2.2f}, {18.0f, 0.65f, 0.95f}, "painted_steel");
        boxCmd({0.0f, 3.4f, -8.3f}, {15.0f, 0.25f, 1.4f}, "floor_grating", {5.0f, 1.0f});

        // Overhead cyan skylight strip & warning orange handrail accents
        for (float bx : {-3.6f, 0.0f, 3.6f}) {
            RenderCommand skyStrip;
            skyStrip.mesh = hangarWallMesh_;
            skyStrip.model = glm::scale(glm::translate(glm::mat4(1.0f), {bx, 6.85f, -2.2f}), {2.4f, 0.12f, 0.35f});
            skyStrip.material = Material::Emissive(Palette::ElectricCyan, 2.8f);
            skyStrip.castShadow = false;
            renderer.SubmitMesh(skyStrip);
        }

        RenderCommand rail;
        rail.mesh = hangarWallMesh_;
        rail.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 4.15f, -7.65f}), {14.0f, 0.08f, 0.08f});
        rail.material = Material::FromPBRSet("warning_orange");
        renderer.SubmitMesh(rail);

        // Background glowing telemetry holographic panel on upper right (ref_01 & ref_07)
        RenderCommand holo;
        holo.mesh = hangarWallMesh_;
        holo.model = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), {4.1f, 3.65f, -6.4f}),
                                            -0.25f, {0, 1, 0}),
                                {2.6f, 1.4f, 0.05f});
        holo.material = Material::FromPBRSet("control_panel");
        holo.castShadow = false;
        renderer.SubmitMesh(holo);
    }

    // 4. Suspended Blue Winged Banner on background wall (ref_01 & ref_07)
    if (bannerModel_) {
        const glm::mat4 bMat = glm::scale(glm::translate(glm::mat4(1.0f), {-1.75f, 4.35f, -6.9f}), glm::vec3(0.62f));
        for (const auto& sm : bannerModel_->subMeshes) {
            if (!sm.mesh) continue;
            RenderCommand bCmd;
            bCmd.mesh = sm.mesh;
            bCmd.model = bMat;
            bCmd.material = ResolveObjMaterial(sm.material, Team::Blue);
            bCmd.castShadow = true;
            renderer.SubmitMesh(bCmd);
        }
    }

    // 5. Heavy industrial crates & subtle hangar mist/volumetric skylight beam
    if (crateModel_) {
        const std::array<glm::vec4, 4> cratePlacements{{
            {-5.6f, 0.58f, -3.8f,  0.32f},
            {-4.3f, 0.58f, -4.6f, -0.18f},
            { 5.4f, 0.58f, -4.2f, -0.45f},
            { 4.1f, 0.58f, -5.4f,  0.22f},
        }};
        for (const auto& cp : cratePlacements) {
            const glm::mat4 cMat = glm::scale(
                glm::rotate(glm::translate(glm::mat4(1.0f), {cp.x, cp.y, cp.z}), cp.w, {0, 1, 0}),
                glm::vec3(0.75f));
            for (const auto& sm : crateModel_->subMeshes) {
                if (!sm.mesh) continue;
                RenderCommand cCmd;
                cCmd.mesh = sm.mesh;
                cCmd.model = cMat;
                cCmd.material = ResolveObjMaterial(sm.material, Team::Blue);
                cCmd.castShadow = true;
                renderer.SubmitMesh(cCmd);
            }
        }
    }

    if (lightBeamMesh_) {
        RenderCommand beam;
        beam.mesh = lightBeamMesh_;
        beam.model = glm::scale(glm::translate(glm::mat4(1.0f), {0.0f, 3.6f, 0.0f}), {1.5f, 6.2f, 1.5f});
        beam.material = Material::Emissive(Palette::ElectricCyan, 0.055f);
        beam.material.additive = true;
        beam.material.alpha = 0.06f;
        beam.castShadow = false;
        renderer.SubmitMesh(beam);
    }

    // 6. Preview drone hovering above pad
    Drone preview;
    DroneStats dummy;
    dummy.droneClass = cls;
    dummy.collisionRadius = (cls == DroneClass::Phantom) ? 0.85f : (cls == DroneClass::Titan) ? 1.35f : 1.05f;
    preview.Initialize(0, ToString(cls), Team::Blue, cls, false, dummy,
                       {0.0f, 1.52f, 0.0f}, turntableYaw);
    preview.spawnProtectionTimer = 0.0f;
    preview.respawnMaterializeTimer = 0.0f;
    preview.hoverOffsetY = 0.10f * std::sin(elapsedSeconds * 2.4f);
    preview.corePulsePhase = elapsedSeconds * 3.8f;
    preview.thrusterSpin = elapsedSeconds * 16.0f;
    RenderDrone(preview, renderer, false, elapsedSeconds);

    const glm::vec3 rOff = RotorOffset(cls);
    const glm::mat4 rot = glm::rotate(glm::mat4(1.0f), -turntableYaw, {0, 1, 0});
    for (int side : {-1, 1}) {
        const glm::vec3 worldThruster = preview.position + glm::vec3(0, preview.hoverOffsetY, 0) +
                                        glm::vec3(rot * glm::vec4(rOff.x * static_cast<float>(side), -0.15f, rOff.z, 0.0f));
        particles.EmitThrusterPlume(worldThruster, {0.0f, -1.0f, 0.0f}, Palette::ElectricCyan, false);
    }
}

void DroneRenderer::EmitDroneParticles(const Drone& drone, ParticleSystem& particles, float /*dt*/) const {
    if (!drone.alive) return;
    const glm::vec3 teamColor = (drone.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
    const glm::vec3 off = RotorOffset(drone.droneClass);
    const glm::mat4 world = drone.RenderWorldMatrix();

    for (int side : {-1, 1}) {
        const glm::vec3 p = glm::vec3(world * glm::vec4(off.x * static_cast<float>(side), -0.12f, off.z, 1.0f));
        const glm::vec3 dir = -drone.Forward() * (drone.boosting ? 1.25f : 0.65f) + glm::vec3(0.0f, -0.55f, 0.0f);
        particles.EmitThrusterPlume(p, glm::normalize(dir), teamColor, drone.boosting);
    }
}

} // namespace dw
