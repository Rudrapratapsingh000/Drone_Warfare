#pragma once

#include "renderer/LightingSystem.hpp"
#include "renderer/Renderer.hpp"
#include "world/Arena.hpp"

#include <string>

namespace dw {

class ArenaRenderer {
public:
    void Initialize(ResourceManager& resources, const Arena& arena, const std::string& assetDir = "assets");
    void Render(const Arena& arena, Renderer& renderer, LightingState& lighting, float elapsedSeconds) const;

private:
    static void SubmitModelTransformed(const ModelGPU* model,
                                       const glm::mat4& transform,
                                       Team teamContext,
                                       float emissivePulse,
                                       const glm::vec3& boundsCenter,
                                       float boundsRadius,
                                       bool allowShadow,
                                       Renderer& renderer);

    const ModelGPU* reactorModel_ = nullptr;
    const ModelGPU* reactorRingModel_ = nullptr;
    const ModelGPU* crateModel_ = nullptr;
    const ModelGPU* barrierModel_ = nullptr;
    const ModelGPU* fanHousingModel_ = nullptr;
    const ModelGPU* fanBladesModel_ = nullptr;
    const ModelGPU* portalGateModel_ = nullptr;
    const ModelGPU* stairsModel_ = nullptr;
    const ModelGPU* bannerModel_ = nullptr;
    const ModelGPU* rechargeModel_ = nullptr;

    Mesh* unitBoxMesh_ = nullptr;
    Mesh* unitCylMesh_ = nullptr;
    Mesh* floorMesh_ = nullptr;
    Mesh* reactorCoreMesh_ = nullptr;
    Mesh* reactorRingMesh_ = nullptr;
    Mesh* padRingMesh_ = nullptr;
    Mesh* helixArcMesh_ = nullptr;
    Mesh* lightBeamMesh_ = nullptr;
};

} // namespace dw
