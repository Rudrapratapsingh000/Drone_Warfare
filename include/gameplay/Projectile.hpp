#pragma once

#include "core/Types.hpp"
#include <glm/glm.hpp>

namespace dw {

struct Projectile {
    int id = 0;
    int ownerId = -1;
    Team team = Team::Blue;
    EmitterType type = EmitterType::Pulse;
    glm::vec3 position{0.0f};
    glm::vec3 prevPosition{0.0f};
    glm::vec3 velocity{0.0f};
    float radius = 0.18f;
    float damage = 18.0f;
    float splashRadius = 0.0f;
    float age = 0.0f;
    float lifetime = 1.6f;
    bool active = false;
};

} // namespace dw
