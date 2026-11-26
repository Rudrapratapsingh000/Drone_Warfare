#pragma once

#include "core/Types.hpp"
#include <glm/glm.hpp>
#include <string>

namespace dw {

struct Material {
    glm::vec3 albedo{Palette::MetallicSteel};
    glm::vec3 specular{0.65f, 0.78f, 0.90f};
    float shininess = 48.0f;
    float metallic = 0.72f;
    float roughness = 0.35f;
    float aoStrength = 1.0f;
    float normalStrength = 1.0f;
    float iblStrength = 1.0f;
    glm::vec2 uvTiling{1.0f, 1.0f};
    glm::vec3 emissiveColor{0.0f};
    float emissiveStrength = 0.0f;
    float alpha = 1.0f;
    float gridScale = 0.0f;
    float panelStrength = 0.25f;
    float damageFlash = 0.0f;
    bool doubleSided = false;
    bool additive = false;
    std::string pbrSetName; // Optional lookup key in ResourceManager PBR set cache

    static Material MetallicArmor(const glm::vec3& tint = Palette::MetallicSteel) {
        Material m;
        m.albedo = tint;
        m.specular = glm::vec3(0.70f, 0.82f, 0.94f);
        m.shininess = 64.0f;
        m.metallic = 0.85f;
        m.roughness = 0.28f;
        m.panelStrength = 0.30f;
        m.pbrSetName = "titanium_armor";
        return m;
    }

    static Material Emissive(const glm::vec3& color, float strength = 1.8f) {
        Material m;
        m.albedo = color * 0.25f;
        m.specular = color;
        m.shininess = 32.0f;
        m.metallic = 0.15f;
        m.roughness = 0.22f;
        m.emissiveColor = color;
        m.emissiveStrength = strength;
        m.panelStrength = 0.0f;
        return m;
    }

    static Material FloorGrid() {
        Material m;
        m.albedo = glm::vec3(0.85f, 0.90f, 0.96f);
        m.specular = glm::vec3(0.35f, 0.45f, 0.60f);
        m.shininess = 36.0f;
        m.metallic = 0.55f;
        m.roughness = 0.38f;
        m.emissiveColor = Palette::ElectricCyan;
        m.emissiveStrength = 0.0f;
        m.gridScale = 0.5f; // 2m major grid visual
        m.panelStrength = 0.0f;
        m.pbrSetName = "foundry_floor";
        return m;
    }

    static Material FromPBRSet(const std::string& setName, const glm::vec3& tint = glm::vec3(1.0f),
                               float roughMul = 1.0f, float metalMul = 1.0f) {
        Material m;
        m.albedo = tint;
        m.metallic = metalMul;
        m.roughness = roughMul;
        m.panelStrength = 0.0f;
        m.pbrSetName = setName;
        return m;
    }
};

} // namespace dw
