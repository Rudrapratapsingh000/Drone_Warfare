#include "ai/NavigationGraph.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_map>

namespace dw {

void NavigationGraph::BuildFromArena(const Arena& arena) {
    nodes_.clear();

    const std::vector<float> xs{-34.0f, -24.0f, -15.0f, -7.0f, 0.0f, 7.0f, 15.0f, 24.0f, 34.0f};
    const std::vector<float> zs{-24.5f, -15.5f, -6.5f, 0.0f, 6.5f, 15.5f, 24.5f};
    const std::vector<float> ys{2.4f, 5.8f, 8.2f};

    for (float y : ys) {
        for (float z : zs) {
            for (float x : xs) {
                const glm::vec3 p(x, y, z);
                if (!CollisionSystem::PointInsideAnyObstacle(p, 1.5f, arena.StaticBoxes(), arena.StaticCylinders())) {
                    NavNode node;
                    node.id = static_cast<int>(nodes_.size());
                    node.position = p;
                    nodes_.push_back(node);
                }
            }
        }
    }

    // Connect nearby unobstructed nodes
    constexpr float kMaxEdgeDist = 14.5f;
    for (size_t i = 0; i < nodes_.size(); ++i) {
        for (size_t j = i + 1; j < nodes_.size(); ++j) {
            const float d = glm::length(nodes_[j].position - nodes_[i].position);
            if (d <= kMaxEdgeDist &&
                CollisionSystem::HasLineOfSight(nodes_[i].position, nodes_[j].position,
                                                arena.StaticBoxes(), arena.StaticCylinders())) {
                nodes_[i].neighbors.push_back(static_cast<int>(j));
                nodes_[j].neighbors.push_back(static_cast<int>(i));
            }
        }
    }
}

int NavigationGraph::FindNearestAccessibleNode(const glm::vec3& pos, const Arena& arena) const {
    int bestLos = -1;
    float bestLosDist = std::numeric_limits<float>::max();
    int bestAny = -1;
    float bestAnyDist = std::numeric_limits<float>::max();

    for (const auto& node : nodes_) {
        const float d = glm::length(node.position - pos);
        if (d < bestAnyDist) {
            bestAnyDist = d;
            bestAny = node.id;
        }
        if (d < bestLosDist &&
            CollisionSystem::HasLineOfSight(pos, node.position, arena.StaticBoxes(), arena.StaticCylinders())) {
            bestLosDist = d;
            bestLos = node.id;
        }
    }
    return (bestLos >= 0) ? bestLos : bestAny;
}

std::vector<glm::vec3> NavigationGraph::FindPath(const glm::vec3& start, const glm::vec3& goal,
                                                 const Arena& arena) const {
    if (CollisionSystem::HasLineOfSight(start, goal, arena.StaticBoxes(), arena.StaticCylinders())) {
        return {goal};
    }
    if (nodes_.empty()) {
        return {goal};
    }

    const int startId = FindNearestAccessibleNode(start, arena);
    const int goalId = FindNearestAccessibleNode(goal, arena);
    if (startId < 0 || goalId < 0) {
        return {goal};
    }
    if (startId == goalId) {
        return {nodes_[startId].position, goal};
    }

    const size_t n = nodes_.size();
    std::vector<float> gScore(n, std::numeric_limits<float>::infinity());
    std::vector<int> cameFrom(n, -1);
    std::vector<bool> closed(n, false);

    using PQEntry = std::pair<float, int>;
    std::priority_queue<PQEntry, std::vector<PQEntry>, std::greater<PQEntry>> open;

    gScore[startId] = 0.0f;
    const float h0 = glm::length(nodes_[goalId].position - nodes_[startId].position);
    open.push({h0, startId});

    bool found = false;
    while (!open.empty()) {
        const int curr = open.top().second;
        open.pop();
        if (closed[curr]) continue;
        closed[curr] = true;

        if (curr == goalId) {
            found = true;
            break;
        }

        for (int nb : nodes_[curr].neighbors) {
            if (closed[nb]) continue;
            const float stepCost = glm::length(nodes_[nb].position - nodes_[curr].position);
            const float tentativeG = gScore[curr] + stepCost;
            if (tentativeG < gScore[nb]) {
                cameFrom[nb] = curr;
                gScore[nb] = tentativeG;
                const float f = tentativeG + glm::length(nodes_[goalId].position - nodes_[nb].position);
                open.push({f, nb});
            }
        }
    }

    if (!found) {
        return {goal};
    }

    std::vector<glm::vec3> raw;
    for (int cur = goalId; cur != -1; cur = cameFrom[cur]) {
        raw.push_back(nodes_[cur].position);
    }
    std::reverse(raw.begin(), raw.end());
    raw.push_back(goal);

    // String-pulling smoothing (skip unnecessary intermediate waypoints with clear LOS)
    std::vector<glm::vec3> smoothed;
    glm::vec3 anchor = start;
    size_t i = 0;
    while (i < raw.size()) {
        size_t furthest = i;
        for (size_t j = i + 1; j < raw.size(); ++j) {
            if (CollisionSystem::HasLineOfSight(anchor, raw[j], arena.StaticBoxes(), arena.StaticCylinders())) {
                furthest = j;
            }
        }
        smoothed.push_back(raw[furthest]);
        anchor = raw[furthest];
        i = furthest + 1;
    }
    return smoothed;
}

} // namespace dw
