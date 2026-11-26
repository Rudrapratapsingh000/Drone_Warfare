#pragma once

#include "renderer/LightingSystem.hpp"
#include "renderer/Renderer.hpp"
#include "world/Arena.hpp"

namespace dw {

class ArenaRenderer {
public:
    void Initialize(ResourceManager& resources, const Arena& arena);
    void Render(const Arena& arena, Renderer& renderer, LightingState& lighting, float elapsedSeconds) const;

private:
    Mesh* unitBoxMesh_ = nullptr;
    Mesh* unitCylMesh_ = nullptr;
    Mesh* floorMesh_ = nullptr;
    Mesh* reactorCoreMesh_ = nullptr;
    Mesh* reactorRingMesh_ = nullptr;
    Mesh* padRingMesh_ = nullptr;
};

} // namespace dw
