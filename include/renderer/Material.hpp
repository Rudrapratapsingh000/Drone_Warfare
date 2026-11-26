#pragma once

#include "core/Types.hpp"
#include <glm/glm.hpp>

namespace dw {

struct Material {
    glm::vec3 albedo{Palette::MetallicSteel};
    glm::vec3 specular{0.65f, 0.78f, 0.90f};
    float shininess = 48.0f;
    float metallic = 0.72f;
    glm::vec3 emissiveColor{0.0f};
    float emissiveStrength = 0.0f;
    float alpha = 1.0f;
    float gridScale = 0.0f;
    float panelStrength = 0.25f;
    float damageFlash = 0.0f;
    bool doubleSided = false;

    static Material MetallicArmor(const glm::vec3& tint = Palette::MetallicSteel) {
        Material m;
        m.albedo = tint;
        m.specular = glm::vec3(0.70f, 0.82f, 0.94f);
        m.shininess = 64.0f;
        m.metallic = 0.85f;
        m.panelStrength = 0.30f;
        return m;
    }

    static Material Emissive(const glm::vec3& color, float strength = 1.8f) {
        Material m;
        m.albedo = color * 0.25f;
        m.specular = color;
        m.shininess = 32.0f;
        m.metallic = 0.2f;
        m.emissiveColor = color;
        m.emissiveStrength = strength;
        m.panelStrength = 0.0f;
        return m;
    }

    static Material FloorGrid() {
        Material m;
        m.albedo = glm::vec3(0.11f, 0.15f, 0.22f);
        m.specular = glm::vec3(0.35f, 0.45f, 0.60f);
        m.shininess = 36.0f;
        m.metallic = 0.55f;
        m.emissiveColor = Palette::ElectricCyan;
        m.emissiveStrength = 0.0f;
        m.gridScale = 0.5f; // 2m major grid visual
        m.panelStrength = 0.0f;
        return m;
    }
};

} // namespace dw
