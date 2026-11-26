#pragma once

#include "core/Types.hpp"
#include <glm/glm.hpp>
#include <vector>

namespace dw {

struct DirectionalLight {
    glm::vec3 direction = glm::normalize(glm::vec3(-0.38f, -0.84f, -0.38f));
    glm::vec3 color{0.82f, 0.90f, 1.00f};
    float intensity = 1.05f;
    glm::vec3 skyAmbient{0.18f, 0.25f, 0.36f};
    glm::vec3 groundAmbient{0.07f, 0.10f, 0.16f};
};

struct PointLight {
    glm::vec3 position{0.0f};
    glm::vec3 color{Palette::ElectricCyan};
    float intensity = 2.0f;
    float radius = 18.0f;
};

struct LightingState {
    DirectionalLight directional;
    std::vector<PointLight> pointLights;
    glm::vec3 fogColor{Palette::VoidBlack};
    float fogDensity = 0.0105f;

    void ClearDynamicLights() { pointLights.clear(); }
    void AddPointLight(const PointLight& pl) {
        if (pointLights.size() < 16) {
            pointLights.push_back(pl);
        }
    }
};

} // namespace dw
