#include "renderer/MaterialMapper.hpp"
#include <algorithm>

namespace dw {

Material ResolveObjMaterial(const std::string& matName,
                            Team teamContext,
                            float emissivePulseScale,
                            bool tintTeamArmor) {
    const glm::vec3 teamColor = (teamContext == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;

    if (matName == "emissive_team") {
        return Material::Emissive(teamColor, 2.2f * emissivePulseScale);
    }
    if (matName == "emissive_cyan") {
        return Material::Emissive(Palette::ElectricCyan, 2.2f * emissivePulseScale);
    }
    if (matName == "emissive_violet") {
        return Material::Emissive(Palette::EnergyViolet, 2.3f * emissivePulseScale);
    }
    if (matName == "emissive_amber") {
        return Material::Emissive(Palette::WarningAmber, 1.9f * emissivePulseScale);
    }
    if (matName == "emissive_green") {
        return Material::Emissive(Palette::RecoveryGreen, 2.0f * emissivePulseScale);
    }

    if (matName == "team_banner") {
        Material m = Material::FromPBRSet((teamContext == Team::Blue) ? "team_banner_blue" : "team_banner_red",
                                          {1.0f, 1.0f, 1.0f}, 1.0f, 1.0f);
        m.doubleSided = true;
        return m;
    }

    if (matName == "control_panel") {
        Material m = Material::FromPBRSet("control_panel", {1.0f, 1.0f, 1.0f}, 0.8f, 0.5f);
        m.emissiveStrength = 0.0f; // driven by control_panel/emissive.png
        return m;
    }

    if (matName == "glass") {
        Material m = Material::FromPBRSet("glass", {0.70f, 0.94f, 1.0f}, 0.55f, 0.4f);
        m.alpha = 0.34f;
        m.doubleSided = true;
        m.emissiveColor = Palette::ElectricCyan;
        m.emissiveStrength = 0.14f;
        return m;
    }

    if (matName == "warning_orange") {
        return Material::FromPBRSet("warning_orange", {1.0f, 1.0f, 1.0f}, 0.95f, 0.85f);
    }
    if (matName == "hazard_stripes") {
        return Material::FromPBRSet("hazard_stripes", {1.0f, 1.0f, 1.0f}, 0.95f, 0.70f);
    }

    glm::vec3 armorTint(1.0f);
    if (tintTeamArmor) {
        armorTint = (teamContext == Team::Blue)
                        ? glm::vec3(0.96f, 0.99f, 1.04f)
                        : glm::vec3(1.04f, 0.78f, 0.80f);
    }

    if (matName == "dark_gunmetal") {
        return Material::FromPBRSet("dark_gunmetal", armorTint, 0.95f, 1.0f);
    }
    if (matName == "painted_steel") {
        return Material::FromPBRSet("painted_steel", armorTint, 0.95f, 1.0f);
    }
    if (matName == "carbon_fiber") {
        return Material::FromPBRSet("carbon_fiber", {1.0f, 1.0f, 1.0f}, 0.92f, 0.85f);
    }
    if (matName == "industrial_concrete") {
        Material m = Material::FromPBRSet("industrial_concrete", {1.0f, 1.0f, 1.0f}, 1.0f, 0.3f);
        m.uvTiling = {2.0f, 2.0f};
        return m;
    }
    if (matName == "floor_grating") {
        return Material::FromPBRSet("floor_grating", {1.0f, 1.0f, 1.0f}, 0.95f, 1.0f);
    }
    if (matName == "foundry_floor") {
        Material m = Material::FromPBRSet("foundry_floor", {1.0f, 1.0f, 1.0f}, 0.92f, 1.0f);
        m.uvTiling = {6.0f, 5.0f};
        return m;
    }
    if (matName == "rubber") {
        return Material::FromPBRSet("rubber", {1.0f, 1.0f, 1.0f}, 1.0f, 0.2f);
    }

    // Default: titanium_armor
    return Material::FromPBRSet("titanium_armor", armorTint, 0.90f, 1.0f);
}

} // namespace dw
