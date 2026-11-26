#pragma once

#include "physics/CollisionSystem.hpp"
#include "world/Arena.hpp"

#include <glm/glm.hpp>
#include <vector>

namespace dw {

struct NavNode {
    int id = 0;
    glm::vec3 position{0.0f};
    std::vector<int> neighbors;
};

class NavigationGraph {
public:
    void BuildFromArena(const Arena& arena);

    std::vector<glm::vec3> FindPath(const glm::vec3& start, const glm::vec3& goal,
                                    const Arena& arena) const;

    int FindNearestAccessibleNode(const glm::vec3& pos, const Arena& arena) const;
    const std::vector<NavNode>& Nodes() const { return nodes_; }

private:
    std::vector<NavNode> nodes_;
};

} // namespace dw
