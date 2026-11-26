#include "world/ArenaRenderer.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>

namespace dw {

void ArenaRenderer::Initialize(ResourceManager& resources, const Arena& arena) {
    unitBoxMesh_     = resources.UploadMesh("arena_unit_box", PrimitiveMeshGenerator::CreateBevelledPanel({0.5f, 0.5f, 0.5f}, 0.04f));
    unitCylMesh_     = resources.UploadMesh("arena_unit_cyl", PrimitiveMeshGenerator::CreateCylinder(1.0f, 1.0f, 1.0f, 24, true));
    floorMesh_       = resources.UploadMesh("arena_floor", PrimitiveMeshGenerator::CreateCuboid({41.0f, 0.3f, 31.0f}));
    reactorCoreMesh_ = resources.UploadMesh("arena_reactor_core", PrimitiveMeshGenerator::CreateCylinder(
                                                arena.ReactorCoreRadius(), arena.ReactorCoreRadius(),
                                                arena.ReactorHeight(), 24, false));
    reactorRingMesh_ = resources.UploadMesh("arena_reactor_ring", PrimitiveMeshGenerator::CreateTorus(
                                                arena.ReactorRadius() + 0.55f, 0.24f, 36, 14));
    padRingMesh_     = resources.UploadMesh("arena_pad_ring", PrimitiveMeshGenerator::CreateCircularRing(1.5f, 2.4f, 0.18f, 28));
}

void ArenaRenderer::Render(const Arena& arena, Renderer& renderer, LightingState& lighting, float elapsedSeconds) const {
    const float corePulse = 2.6f + 0.55f * std::sin(elapsedSeconds * 3.0f);
    lighting.AddPointLight({{0.0f, 5.5f, 0.0f}, Palette::ElectricCyan, corePulse, 32.0f});
    lighting.AddPointLight({{-34.0f, 4.5f, 0.0f}, Palette::ElectricCyan, 1.6f, 20.0f});
    lighting.AddPointLight({{ 34.0f, 4.5f, 0.0f}, Palette::EnemyCrimson, 1.6f, 20.0f});
    for (const auto& rs : arena.RechargeStations()) {
        lighting.AddPointLight({rs.position + glm::vec3(0.0f, 1.5f, 0.0f), Palette::RecoveryGreen, 1.8f, 14.0f});
    }

    if (floorMesh_) {
        RenderCommand floorCmd;
        floorCmd.mesh = floorMesh_;
        floorCmd.model = glm::translate(glm::mat4(1.0f), {0.0f, -0.3f, 0.0f});
        floorCmd.material = Material::FloorGrid();
        floorCmd.castShadow = false;
        renderer.SubmitMesh(floorCmd);
    }

    if (unitBoxMesh_) {
        for (const auto& box : arena.StaticBoxes()) {
            const glm::vec3 c = box.Center();
            const glm::vec3 s = box.HalfExtents() * 2.0f;
            RenderCommand cmd;
            cmd.mesh = unitBoxMesh_;
            cmd.model = glm::scale(glm::translate(glm::mat4(1.0f), c), s);
            cmd.boundsCenter = c;
            cmd.boundsRadius = glm::length(box.HalfExtents());

            if (box.tag == "platform") {
                cmd.material = Material::MetallicArmor({0.13f, 0.19f, 0.27f});
                cmd.material.panelStrength = 0.35f;
            } else if (box.tag == "crate") {
                cmd.material = Material::MetallicArmor({0.20f, 0.26f, 0.34f});
                cmd.material.emissiveColor = Palette::WarningAmber;
                cmd.material.emissiveStrength = 0.08f;
            } else if (box.tag == "pipe") {
                cmd.material = Material::MetallicArmor({0.16f, 0.21f, 0.29f});
                cmd.castShadow = false;
            } else {
                cmd.material = Material::MetallicArmor(Palette::MetallicSteel);
            }
            renderer.SubmitMesh(cmd);

            if (box.tag == "barrier") {
                RenderCommand trim;
                trim.mesh = unitBoxMesh_;
                trim.model = glm::scale(glm::translate(glm::mat4(1.0f), c + glm::vec3(0.0f, s.y * 0.42f, 0.0f)),
                                        {s.x * 0.92f, 0.14f, s.z * 1.03f});
                trim.material = Material::Emissive(Palette::WarningAmber, 1.1f);
                trim.castShadow = false;
                renderer.SubmitMesh(trim);
            }
        }

        for (const auto& prop : arena.DecorativeProps()) {
            RenderCommand cmd;
            cmd.mesh = unitBoxMesh_;
            cmd.model = glm::scale(glm::translate(glm::mat4(1.0f), prop.center), prop.halfExtents * 2.0f);
            cmd.boundsCenter = prop.center;
            cmd.boundsRadius = glm::length(prop.halfExtents);
            cmd.castShadow = prop.castShadow;
            if (prop.emissiveStrength > 0.0f) {
                cmd.material = Material::Emissive(prop.emissive, prop.emissiveStrength);
            } else {
                cmd.material = Material::MetallicArmor(prop.albedo);
            }
            renderer.SubmitMesh(cmd);
        }
    }

    if (unitCylMesh_) {
        for (const auto& cyl : arena.StaticCylinders()) {
            if (cyl.tag == "reactor") {
                RenderCommand baseCap;
                baseCap.mesh = unitCylMesh_;
                baseCap.model = glm::scale(glm::translate(glm::mat4(1.0f), {cyl.baseCenter.x, 1.0f, cyl.baseCenter.z}),
                                           {cyl.radius, 2.0f, cyl.radius});
                baseCap.material = Material::MetallicArmor({0.15f, 0.22f, 0.32f});
                renderer.SubmitMesh(baseCap);

                RenderCommand topCap;
                topCap.mesh = unitCylMesh_;
                topCap.model = glm::scale(glm::translate(glm::mat4(1.0f), {cyl.baseCenter.x, cyl.height - 1.0f, cyl.baseCenter.z}),
                                          {cyl.radius, 2.0f, cyl.radius});
                topCap.material = Material::MetallicArmor({0.15f, 0.22f, 0.32f});
                renderer.SubmitMesh(topCap);
            } else {
                RenderCommand pCmd;
                pCmd.mesh = unitCylMesh_;
                const float midY = cyl.baseCenter.y + cyl.height * 0.5f;
                pCmd.model = glm::scale(glm::translate(glm::mat4(1.0f), {cyl.baseCenter.x, midY, cyl.baseCenter.z}),
                                        {cyl.radius, cyl.height, cyl.radius});
                pCmd.boundsCenter = {cyl.baseCenter.x, midY, cyl.baseCenter.z};
                pCmd.boundsRadius = std::sqrt(cyl.radius * cyl.radius + (cyl.height * 0.5f) * (cyl.height * 0.5f));
                pCmd.material = Material::MetallicArmor({0.16f, 0.22f, 0.30f});
                renderer.SubmitMesh(pCmd);
            }
        }
    }

    const glm::vec3 rp = arena.ReactorPos();
    if (reactorCoreMesh_) {
        RenderCommand coreCmd;
        coreCmd.mesh = reactorCoreMesh_;
        coreCmd.model = glm::translate(glm::mat4(1.0f), {rp.x, arena.ReactorHeight() * 0.5f, rp.z});
        coreCmd.material = Material::Emissive(Palette::ElectricCyan, corePulse);
        coreCmd.castShadow = false;
        renderer.SubmitMesh(coreCmd);
    }

    if (reactorRingMesh_) {
        const std::array<float, 3> heights{3.6f, 6.2f, 8.8f};
        for (size_t i = 0; i < heights.size(); ++i) {
            RenderCommand rCmd;
            rCmd.mesh = reactorRingMesh_;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), {rp.x, heights[i], rp.z});
            const float dir = (i % 2 == 0) ? 1.0f : -1.0f;
            m = glm::rotate(m, elapsedSeconds * (0.7f + 0.25f * static_cast<float>(i)) * dir, {0.0f, 1.0f, 0.0f});
            m = glm::rotate(m, 0.22f * dir, {1.0f, 0.0f, 0.0f});
            rCmd.model = m;
            rCmd.material = (i == 1) ? Material::Emissive(Palette::EnergyViolet, 1.6f)
                                     : Material::Emissive(Palette::ElectricCyan, 1.5f);
            rCmd.castShadow = false;
            renderer.SubmitMesh(rCmd);
        }
    }

    if (padRingMesh_) {
        for (const auto& rs : arena.RechargeStations()) {
            RenderCommand pCmd;
            pCmd.mesh = padRingMesh_;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), rs.position + glm::vec3(0.0f, 0.1f, 0.0f));
            m = glm::rotate(m, elapsedSeconds * 1.4f, {0.0f, 1.0f, 0.0f});
            pCmd.model = m;
            pCmd.material = Material::Emissive(Palette::RecoveryGreen, 1.8f);
            pCmd.castShadow = false;
            renderer.SubmitMesh(pCmd);
        }
        for (const auto& sp : arena.BlueSpawns()) {
            RenderCommand sCmd;
            sCmd.mesh = padRingMesh_;
            sCmd.model = glm::scale(glm::translate(glm::mat4(1.0f), {sp.x, 0.12f, sp.z}), {0.65f, 1.0f, 0.65f});
            sCmd.material = Material::Emissive(Palette::ElectricCyan, 1.2f);
            sCmd.castShadow = false;
            renderer.SubmitMesh(sCmd);
        }
        for (const auto& sp : arena.RedSpawns()) {
            RenderCommand sCmd;
            sCmd.mesh = padRingMesh_;
            sCmd.model = glm::scale(glm::translate(glm::mat4(1.0f), {sp.x, 0.12f, sp.z}), {0.65f, 1.0f, 0.65f});
            sCmd.material = Material::Emissive(Palette::EnemyCrimson, 1.2f);
            sCmd.castShadow = false;
            renderer.SubmitMesh(sCmd);
        }
    }
}

} // namespace dw
