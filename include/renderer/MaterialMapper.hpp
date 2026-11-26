#pragma once

#include "core/Types.hpp"
#include "renderer/Material.hpp"
#include <glm/glm.hpp>
#include <string>

namespace dw {

// Maps OBJ material identifiers (usemtl) to physically based material properties & PBR texture sets.
Material ResolveObjMaterial(const std::string& matName,
                            Team teamContext,
                            float emissivePulseScale = 1.0f,
                            bool tintTeamArmor = false);

} // namespace dw
