#include "world/ArenaRenderer.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"
#include "renderer/MaterialMapper.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>

namespace dw {

void ArenaRenderer::Initialize(ResourceManager& resources, const Arena& arena, const std::string& assetDir) {
    const std::string envDir = assetDir + "/models/environment/";
    reactorModel_     = resources.LoadModel("env_reactor",        envDir + "central_reactor.obj");
    reactorRingModel_ = resources.LoadModel("env_reactor_ring",   envDir + "reactor_ring.obj");
    crateModel_       = resources.LoadModel("env_crate_heavy",    envDir + "crate_heavy.obj");
    barrierModel_     = resources.LoadModel("env_barrier_hazard", envDir + "barrier_hazard.obj");
    fanHousingModel_  = resources.LoadModel("env_fan_housing",    envDir + "wall_fan_housing.obj");
    fanBladesModel_   = resources.LoadModel("env_fan_blades",     envDir + "wall_fan_blades.obj");
    portalGateModel_  = resources.LoadModel("env_portal_gate",    envDir + "portal_gate.obj");
    stairsModel_      = resources.LoadModel("env_catwalk_stairs", envDir + "catwalk_stairs.obj");
    bannerModel_      = resources.LoadModel("env_banner",         envDir + "banner.obj");
    rechargeModel_    = resources.LoadModel("env_recharge",       envDir + "recharge_station.obj");

    unitBoxMesh_     = resources.UploadMesh("arena_unit_box", PrimitiveMeshGenerator::CreateBevelledPanel({0.5f, 0.5f, 0.5f}, 0.04f));
    unitCylMesh_     = resources.UploadMesh("arena_unit_cyl", PrimitiveMeshGenerator::CreateCylinder(1.0f, 1.0f, 1.0f, 24, true));
    floorMesh_       = resources.UploadMesh("arena_floor", PrimitiveMeshGenerator::CreateCuboid({41.0f, 0.3f, 31.0f}));
    reactorCoreMesh_ = resources.UploadMesh("arena_reactor_core", PrimitiveMeshGenerator::CreateCylinder(
                                                arena.ReactorCoreRadius(), arena.ReactorCoreRadius(),
                                                arena.ReactorHeight(), 24, false));
    reactorRingMesh_ = resources.UploadMesh("arena_reactor_ring", PrimitiveMeshGenerator::CreateTorus(
                                                arena.ReactorRadius() + 0.55f, 0.24f, 36, 14));
    padRingMesh_     = resources.UploadMesh("arena_pad_ring", PrimitiveMeshGenerator::CreateCircularRing(1.5f, 2.4f, 0.14f, 28));
    helixArcMesh_    = resources.UploadMesh("arena_reactor_arc", PrimitiveMeshGenerator::CreateTorus(1.52f, 0.055f, 32, 8));
    lightBeamMesh_   = resources.UploadMesh("arena_vol_beam", PrimitiveMeshGenerator::CreateCylinder(0.65f, 2.4f, 1.0f, 18, false));
}

void ArenaRenderer::SubmitModelTransformed(const ModelGPU* model,
                                           const glm::mat4& transform,
                                           Team teamContext,
                                           float emissivePulse,
                                           const glm::vec3& boundsCenter,
                                           float boundsRadius,
                                           bool allowShadow,
                                           Renderer& renderer) {
    if (!model) return;
    for (const auto& sm : model->subMeshes) {
        if (!sm.mesh) continue;
        RenderCommand cmd;
        cmd.mesh = sm.mesh;
        cmd.model = transform;
        cmd.boundsCenter = boundsCenter;
        cmd.boundsRadius = boundsRadius;
        const bool isEmissive = (sm.material.rfind("emissive_", 0) == 0);
        const bool isGlass = (sm.material == "glass");
        cmd.castShadow = allowShadow && !isEmissive && !isGlass;
        cmd.material = ResolveObjMaterial(sm.material, teamContext, emissivePulse, false);
        renderer.SubmitMesh(cmd);
    }
}

void ArenaRenderer::Render(const Arena& arena, Renderer& renderer, LightingState& lighting, float elapsedSeconds) const {
    const float corePulse = 1.18f + 0.22f * std::sin(elapsedSeconds * 3.0f);

    // Contrasting Neon Foundry lighting (cool cyan core + violet plasma + base accents + warm amber catwalks)
    lighting.AddPointLight({{  0.0f, 5.5f,   0.0f}, Palette::ElectricCyan, 3.6f, 36.0f});
    lighting.AddPointLight({{  0.0f, 8.2f,   0.0f}, Palette::EnergyViolet, 2.4f, 22.0f});
    lighting.AddPointLight({{-34.5f, 5.0f,   0.0f}, Palette::ElectricCyan, 2.4f, 22.0f});
    lighting.AddPointLight({{ 34.5f, 5.0f,   0.0f}, Palette::EnemyCrimson, 2.4f, 22.0f});
    lighting.AddPointLight({{-21.0f, 6.2f, -22.5f}, Palette::WarningAmber, 1.9f, 20.0f});
    lighting.AddPointLight({{ 21.0f, 6.2f,  22.5f}, Palette::WarningAmber, 1.9f, 20.0f});
    lighting.AddPointLight({{ 21.0f, 6.2f, -22.5f}, Palette::WarningAmber, 1.6f, 18.0f});
    lighting.AddPointLight({{-21.0f, 6.2f,  22.5f}, Palette::WarningAmber, 1.6f, 18.0f});
    for (const auto& rs : arena.RechargeStations()) {
        lighting.AddPointLight({rs.position + glm::vec3(0.0f, 1.6f, 0.0f), Palette::RecoveryGreen, 2.1f, 14.0f});
    }

    // 1. Main reflective tiled foundry floor with cyan lane conduits
    if (floorMesh_) {
        RenderCommand floorCmd;
        floorCmd.mesh = floorMesh_;
        floorCmd.model = glm::translate(glm::mat4(1.0f), {0.0f, -0.3f, 0.0f});
        floorCmd.material = ResolveObjMaterial("foundry_floor", Team::Blue);
        floorCmd.material.uvTiling = {8.0f, 6.0f};
        floorCmd.material.gridScale = 0.0f;
        floorCmd.castShadow = false;
        renderer.SubmitMesh(floorCmd);
    }

    // 2. Gameplay Static Boxes (Crates, Hazard Barriers, Elevated Platforms + Safety Railings, Ceiling Pipes)
    for (const auto& box : arena.StaticBoxes()) {
        const glm::vec3 c = box.Center();
        const glm::vec3 s = box.HalfExtents() * 2.0f;
        const float rBound = glm::length(box.HalfExtents()) * 1.15f;

        if (box.tag == "crate" && crateModel_) {
            const glm::mat4 m = glm::scale(glm::translate(glm::mat4(1.0f), c), s);
            SubmitModelTransformed(crateModel_, m, Team::Blue, 1.1f, c, rBound, true, renderer);
        } else if (box.tag == "barrier" && barrierModel_) {
            const glm::mat4 m = glm::scale(glm::translate(glm::mat4(1.0f), c), s);
            SubmitModelTransformed(barrierModel_, m, Team::Blue, 1.1f, c, rBound, true, renderer);
        } else if (box.tag == "platform" && unitBoxMesh_) {
            // Industrial structural base + grated top catwalk deck
            RenderCommand sub;
            sub.mesh = unitBoxMesh_;
            sub.model = glm::scale(glm::translate(glm::mat4(1.0f), {c.x, c.y - 0.14f, c.z}),
                                   {s.x, std::max(0.2f, s.y - 0.28f), s.z});
            sub.boundsCenter = c;
            sub.boundsRadius = rBound;
            sub.material = Material::FromPBRSet("dark_gunmetal", {1.0f, 1.0f, 1.0f});
            sub.material.uvTiling = {6.0f, 2.0f};
            renderer.SubmitMesh(sub);

            RenderCommand deck;
            deck.mesh = unitBoxMesh_;
            deck.model = glm::scale(glm::translate(glm::mat4(1.0f), {c.x, box.max.y - 0.14f, c.z}),
                                    {s.x + 0.12f, 0.28f, s.z + 0.12f});
            deck.boundsCenter = c;
            deck.boundsRadius = rBound;
            deck.material = Material::FromPBRSet("floor_grating", {1.0f, 1.0f, 1.0f});
            deck.material.uvTiling = {8.0f, 2.5f};
            renderer.SubmitMesh(deck);

            // Warning-orange safety handrails & stanchions along arena-facing edge
            const float signZ = (c.z < 0.0f) ? 1.0f : -1.0f;
            const float railZ = c.z + signZ * (box.HalfExtents().z - 0.14f);
            const float railTopY = box.max.y + 0.92f;
            const float railMidY = box.max.y + 0.48f;

            for (float rx : {-9.2f, 9.2f}) {
                RenderCommand topRail{unitBoxMesh_,
                                      glm::scale(glm::translate(glm::mat4(1.0f), {rx, railTopY, railZ}), {12.8f, 0.07f, 0.07f}),
                                      Material::FromPBRSet("warning_orange"), {rx, railTopY, railZ}, 7.0f, false};
                RenderCommand midRail{unitBoxMesh_,
                                      glm::scale(glm::translate(glm::mat4(1.0f), {rx, railMidY, railZ}), {12.8f, 0.05f, 0.05f}),
                                      Material::FromPBRSet("warning_orange"), {rx, railMidY, railZ}, 7.0f, false};
                renderer.SubmitMesh(topRail);
                renderer.SubmitMesh(midRail);
            }
            for (float px = -15.5f; px <= 15.6f; px += 3.1f) {
                if (std::abs(px) < 2.2f) continue; // open center gap facing recharge pad
                RenderCommand post;
                post.mesh = unitBoxMesh_;
                post.model = glm::scale(glm::translate(glm::mat4(1.0f), {px, box.max.y + 0.48f, railZ}), {0.07f, 0.96f, 0.07f});
                post.material = Material::FromPBRSet("warning_orange");
                post.castShadow = false;
                renderer.SubmitMesh(post);
            }
        } else if (box.tag == "pipe" && unitCylMesh_) {
            RenderCommand pipe;
            pipe.mesh = unitCylMesh_;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), c);
            m = glm::rotate(m, glm::half_pi<float>(), {0.0f, 0.0f, 1.0f});
            m = glm::scale(m, {box.HalfExtents().y, s.x, box.HalfExtents().z});
            pipe.model = m;
            pipe.boundsCenter = c;
            pipe.boundsRadius = rBound;
            pipe.material = Material::FromPBRSet("painted_steel");
            pipe.material.uvTiling = {12.0f, 2.0f};
            pipe.castShadow = false;
            renderer.SubmitMesh(pipe);
        } else if (unitBoxMesh_) {
            RenderCommand cmd;
            cmd.mesh = unitBoxMesh_;
            cmd.model = glm::scale(glm::translate(glm::mat4(1.0f), c), s);
            cmd.boundsCenter = c;
            cmd.boundsRadius = rBound;
            cmd.material = Material::FromPBRSet("titanium_armor");
            renderer.SubmitMesh(cmd);
        }
    }

    // 3. Catwalk Stairs flanking North & South platforms (x = ±19.8, z = ±24.5)
    if (stairsModel_) {
        for (float sx : {-19.8f, 19.8f}) {
            for (float sz : {-24.5f, 24.5f}) {
                const float rotY = (sx < 0.0f) ? 0.0f : glm::pi<float>();
                const glm::mat4 m = glm::rotate(glm::translate(glm::mat4(1.0f), {sx, 0.0f, sz}), rotY, {0.0f, 1.0f, 0.0f});
                SubmitModelTransformed(stairsModel_, m, Team::Blue, 1.0f, {sx, 2.0f, sz}, 5.0f, true, renderer);
            }
        }
    }

    // 4. Perimeter Walls, Industrial Ceiling Trusses, Skylight Beams & Decorative Strips
    if (unitBoxMesh_) {
        for (const auto& prop : arena.DecorativeProps()) {
            RenderCommand cmd;
            cmd.mesh = unitBoxMesh_;
            cmd.model = glm::scale(glm::translate(glm::mat4(1.0f), prop.center), prop.halfExtents * 2.0f);
            cmd.boundsCenter = prop.center;
            cmd.boundsRadius = glm::length(prop.halfExtents);
            cmd.castShadow = prop.castShadow;
            if (prop.emissiveStrength > 0.0f) {
                cmd.material = Material::Emissive(prop.emissive, prop.emissiveStrength * 1.15f);
            } else if (prop.halfExtents.x > 25.0f || prop.halfExtents.z > 25.0f) {
                cmd.material = Material::FromPBRSet("industrial_concrete");
                cmd.material.uvTiling = {8.0f, 2.0f};
            } else {
                cmd.material = Material::FromPBRSet("painted_steel");
                cmd.material.uvTiling = {2.0f, 2.0f};
            }
            renderer.SubmitMesh(cmd);
        }

        // Overhead glowing industrial skylight ceiling strips & warm amber wall sconces
        for (float sx : {-24.0f, -12.0f, 12.0f, 24.0f}) {
            for (float sz : {-9.0f, 9.0f}) {
                RenderCommand sky;
                sky.mesh = unitBoxMesh_;
                sky.model = glm::scale(glm::translate(glm::mat4(1.0f), {sx, 12.55f, sz}), {5.2f, 0.18f, 1.4f});
                sky.material = Material::Emissive({0.62f, 0.92f, 1.0f}, 2.4f);
                sky.castShadow = false;
                renderer.SubmitMesh(sky);
            }
        }

        // Control panel kiosks flanking platforms
        for (float kx : {-13.5f, 13.5f}) {
            for (float kz : {-20.5f, 20.5f}) {
                const float rotY = (kz < 0.0f) ? 0.0f : glm::pi<float>();
                RenderCommand kiosk;
                kiosk.mesh = unitBoxMesh_;
                kiosk.model = glm::scale(glm::rotate(glm::translate(glm::mat4(1.0f), {kx, 4.95f, kz}), rotY, {0, 1, 0}),
                                         {1.3f, 1.5f, 0.35f});
                kiosk.boundsCenter = {kx, 4.95f, kz};
                kiosk.boundsRadius = 1.5f;
                kiosk.material = ResolveObjMaterial("control_panel", Team::Blue);
                renderer.SubmitMesh(kiosk);
            }
        }
    }

    // 5. Base Portal Archways, Suspended Team Banners & Rotating Exhaust Fans
    if (portalGateModel_) {
        const glm::mat4 blueGate = glm::scale(
            glm::rotate(glm::translate(glm::mat4(1.0f), {-39.1f, 0.0f, 0.0f}), glm::half_pi<float>(), {0, 1, 0}),
            glm::vec3(1.55f, 1.35f, 1.20f));
        SubmitModelTransformed(portalGateModel_, blueGate, Team::Blue, 1.35f, {-39.1f, 4.2f, 0.0f}, 9.0f, true, renderer);

        const glm::mat4 redGate = glm::scale(
            glm::rotate(glm::translate(glm::mat4(1.0f), {39.1f, 0.0f, 0.0f}), -glm::half_pi<float>(), {0, 1, 0}),
            glm::vec3(1.55f, 1.35f, 1.20f));
        SubmitModelTransformed(portalGateModel_, redGate, Team::Red, 1.35f, {39.1f, 4.2f, 0.0f}, 9.0f, true, renderer);
    }

    if (bannerModel_) {
        for (float bz : {-13.5f, 13.5f}) {
            const glm::mat4 bMat = glm::scale(
                glm::rotate(glm::translate(glm::mat4(1.0f), {-38.6f, 6.8f, bz}), glm::half_pi<float>(), {0, 1, 0}),
                glm::vec3(1.15f));
            SubmitModelTransformed(bannerModel_, bMat, Team::Blue, 1.0f, {-38.6f, 6.8f, bz}, 4.5f, false, renderer);

            const glm::mat4 rMat = glm::scale(
                glm::rotate(glm::translate(glm::mat4(1.0f), {38.6f, 6.8f, bz}), -glm::half_pi<float>(), {0, 1, 0}),
                glm::vec3(1.15f));
            SubmitModelTransformed(bannerModel_, rMat, Team::Red, 1.0f, {38.6f, 6.8f, bz}, 4.5f, false, renderer);
        }
    }

    if (fanHousingModel_ && fanBladesModel_) {
        const std::array<glm::vec3, 4> fanPos{{
            {-22.0f, 7.6f, -29.6f},
            { 22.0f, 7.6f, -29.6f},
            {-22.0f, 7.6f,  29.6f},
            { 22.0f, 7.6f,  29.6f}
        }};
        for (size_t i = 0; i < fanPos.size(); ++i) {
            const glm::vec3& fp = fanPos[i];
            const float faceRotY = (fp.z < 0.0f) ? 0.0f : glm::pi<float>();
            const glm::mat4 baseM = glm::rotate(glm::translate(glm::mat4(1.0f), fp), faceRotY, {0, 1, 0});
            SubmitModelTransformed(fanHousingModel_, baseM, Team::Blue, 1.0f, fp, 3.2f, false, renderer);

            const float bladeSpin = elapsedSeconds * (3.2f + 0.8f * static_cast<float>(i % 2)) * ((i % 2 == 0) ? 1.0f : -1.0f);
            const glm::mat4 bladeM = glm::rotate(baseM, bladeSpin, {0, 0, 1});
            SubmitModelTransformed(fanBladesModel_, bladeM, Team::Blue, 1.0f, fp, 3.0f, false, renderer);
        }
    }

    // 6. Arena Pillars & Central Reactor Assembly (model + counter-rotating rings + helix plasma + glass)
    if (unitCylMesh_) {
        for (const auto& cyl : arena.StaticCylinders()) {
            if (cyl.tag == "reactor") continue;
            const float midY = cyl.baseCenter.y + cyl.height * 0.5f;
            RenderCommand pCmd;
            pCmd.mesh = unitCylMesh_;
            pCmd.model = glm::scale(glm::translate(glm::mat4(1.0f), {cyl.baseCenter.x, midY, cyl.baseCenter.z}),
                                    {cyl.radius, cyl.height, cyl.radius});
            pCmd.boundsCenter = {cyl.baseCenter.x, midY, cyl.baseCenter.z};
            pCmd.boundsRadius = std::sqrt(cyl.radius * cyl.radius + (cyl.height * 0.5f) * (cyl.height * 0.5f));
            pCmd.material = Material::FromPBRSet("dark_gunmetal");
            pCmd.material.uvTiling = {2.0f, 4.0f};
            renderer.SubmitMesh(pCmd);

            // Illuminated pillar collar band
            RenderCommand band;
            band.mesh = unitCylMesh_;
            band.model = glm::scale(glm::translate(glm::mat4(1.0f), {cyl.baseCenter.x, 4.2f, cyl.baseCenter.z}),
                                    {cyl.radius * 1.07f, 0.28f, cyl.radius * 1.07f});
            band.material = Material::Emissive((cyl.baseCenter.x < 0.0f) ? Palette::ElectricCyan : Palette::WarningAmber, 1.5f);
            band.castShadow = false;
            renderer.SubmitMesh(band);
        }
    }

    const glm::vec3 rp = arena.ReactorPos();
    if (reactorModel_) {
        const glm::mat4 rMat = glm::translate(glm::mat4(1.0f), rp);
        SubmitModelTransformed(reactorModel_, rMat, Team::Blue, corePulse, rp + glm::vec3(0, 6.2f, 0), 8.5f, true, renderer);
    } else if (reactorCoreMesh_) {
        RenderCommand coreCmd{reactorCoreMesh_,
                              glm::translate(glm::mat4(1.0f), {rp.x, arena.ReactorHeight() * 0.5f, rp.z}),
                              Material::Emissive(Palette::ElectricCyan, corePulse * 2.0f)};
        coreCmd.castShadow = false;
        renderer.SubmitMesh(coreCmd);
    }

    if (reactorRingModel_) {
        const std::array<float, 3> heights{3.8f, 6.9f, 9.2f};
        const std::array<float, 3> scales{1.00f, 0.94f, 1.08f};
        for (size_t i = 0; i < heights.size(); ++i) {
            const float dir = (i % 2 == 0) ? 1.0f : -1.0f;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), {rp.x, heights[i], rp.z});
            m = glm::rotate(m, elapsedSeconds * (0.55f + 0.22f * static_cast<float>(i)) * dir, {0.0f, 1.0f, 0.0f});
            m = glm::rotate(m, 0.14f * dir, {1.0f, 0.0f, 0.0f});
            m = glm::scale(m, glm::vec3(scales[i]));
            SubmitModelTransformed(reactorRingModel_, m, Team::Blue, 1.25f, {rp.x, heights[i], rp.z}, 4.2f, false, renderer);
        }
    }

    // Orbiting helical plasma arcs inside containment cylinder
    if (helixArcMesh_) {
        for (int a = 0; a < 2; ++a) {
            const float dir = (a == 0) ? 1.0f : -1.0f;
            glm::mat4 hm = glm::translate(glm::mat4(1.0f), {rp.x, 5.4f + 1.4f * static_cast<float>(a), rp.z});
            hm = glm::rotate(hm, elapsedSeconds * 1.9f * dir + static_cast<float>(a) * 1.5f, {0.0f, 1.0f, 0.0f});
            hm = glm::rotate(hm, 0.55f * dir, {1.0f, 0.0f, 0.35f});
            RenderCommand arc;
            arc.mesh = helixArcMesh_;
            arc.model = hm;
            arc.material = Material::Emissive((a == 0) ? Palette::ElectricCyan : Palette::EnergyViolet, 2.8f);
            arc.material.additive = true;
            arc.material.alpha = 0.72f;
            arc.castShadow = false;
            renderer.SubmitMesh(arc);
        }
    }

    // Subtle volumetric light shafts under overhead skylights & reactor core halo
    if (lightBeamMesh_) {
        RenderCommand reactorHalo;
        reactorHalo.mesh = lightBeamMesh_;
        reactorHalo.model = glm::scale(glm::translate(glm::mat4(1.0f), {rp.x, 6.2f, rp.z}), {1.6f, 9.0f, 1.6f});
        reactorHalo.material = Material::Emissive(Palette::ElectricCyan, 0.22f);
        reactorHalo.material.additive = true;
        reactorHalo.material.alpha = 0.14f;
        reactorHalo.castShadow = false;
        renderer.SubmitMesh(reactorHalo);

        for (float sx : {-18.0f, 18.0f}) {
            for (float sz : {-11.0f, 11.0f}) {
                glm::mat4 bm = glm::translate(glm::mat4(1.0f), {sx, 7.0f, sz});
                bm = glm::rotate(bm, (sx < 0 ? -0.18f : 0.18f), {0.0f, 0.0f, 1.0f});
                bm = glm::scale(bm, {1.45f, 11.0f, 1.45f});
                RenderCommand beam;
                beam.mesh = lightBeamMesh_;
                beam.model = bm;
                beam.material = Material::Emissive({0.48f, 0.85f, 1.0f}, 0.09f);
                beam.material.additive = true;
                beam.material.alpha = 0.07f;
                beam.castShadow = false;
                renderer.SubmitMesh(beam);
            }
        }
    }

    // 7. Energy Recharge Stations & Spawn Pad Halos
    for (const auto& rs : arena.RechargeStations()) {
        if (rechargeModel_) {
            const glm::mat4 m = glm::translate(glm::mat4(1.0f), {rs.position.x, rs.position.y, rs.position.z});
            SubmitModelTransformed(rechargeModel_, m, Team::Blue, 1.2f, rs.position, 3.6f, false, renderer);
        }
        if (padRingMesh_) {
            RenderCommand pCmd;
            pCmd.mesh = padRingMesh_;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), rs.position + glm::vec3(0.0f, 0.34f, 0.0f));
            m = glm::rotate(m, elapsedSeconds * 1.4f, {0.0f, 1.0f, 0.0f});
            pCmd.model = m;
            pCmd.material = Material::Emissive(Palette::RecoveryGreen, 1.9f);
            pCmd.castShadow = false;
            renderer.SubmitMesh(pCmd);
        }
    }

    if (padRingMesh_) {
        for (const auto& sp : arena.BlueSpawns()) {
            RenderCommand sCmd{padRingMesh_,
                               glm::scale(glm::translate(glm::mat4(1.0f), {sp.x, 0.12f, sp.z}), {0.62f, 1.0f, 0.62f}),
                               Material::Emissive(Palette::ElectricCyan, 1.4f)};
            sCmd.castShadow = false;
            renderer.SubmitMesh(sCmd);
        }
        for (const auto& sp : arena.RedSpawns()) {
            RenderCommand sCmd{padRingMesh_,
                               glm::scale(glm::translate(glm::mat4(1.0f), {sp.x, 0.12f, sp.z}), {0.62f, 1.0f, 0.62f}),
                               Material::Emissive(Palette::EnemyCrimson, 1.4f)};
            sCmd.castShadow = false;
            renderer.SubmitMesh(sCmd);
        }
    }
}

} // namespace dw
