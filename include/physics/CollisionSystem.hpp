#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

namespace dw {

struct AABB {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};
    std::string tag;

    glm::vec3 Center() const { return (min + max) * 0.5f; }
    glm::vec3 HalfExtents() const { return (max - min) * 0.5f; }
};

struct CylinderObstacle {
    glm::vec3 baseCenter{0.0f}; // bottom center (x, minY, z)
    float radius = 1.0f;
    float height = 10.0f;
    std::string tag;
};

struct ArenaBounds {
    glm::vec3 min{-40.0f, 0.6f, -30.0f};
    glm::vec3 max{ 40.0f, 12.0f, 30.0f};
};

struct RayHit {
    bool hit = false;
    float t = 1.0f; // normalized 0..1 along segment
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
};

class CollisionSystem {
public:
    static bool ResolveSphereAABB(glm::vec3& center, float radius, glm::vec3& velocity, const AABB& box);
    static bool ResolveSphereCylinder(glm::vec3& center, float radius, glm::vec3& velocity, const CylinderObstacle& cyl);
    static bool ClampSphereToBounds(glm::vec3& center, float radius, glm::vec3& velocity, const ArenaBounds& bounds);

    static void ResolveDroneWorld(glm::vec3& center, float radius, glm::vec3& velocity,
                                  const ArenaBounds& bounds,
                                  const std::vector<AABB>& boxes,
                                  const std::vector<CylinderObstacle>& cylinders);

    static RayHit IntersectSegmentAABB(const glm::vec3& a, const glm::vec3& b, const AABB& box);
    static RayHit IntersectSegmentCylinder(const glm::vec3& a, const glm::vec3& b, const CylinderObstacle& cyl);
    static RayHit IntersectSegmentSphere(const glm::vec3& a, const glm::vec3& b,
                                         const glm::vec3& sphereCenter, float radius);

    static RayHit RaycastWorld(const glm::vec3& a, const glm::vec3& b,
                               const ArenaBounds& bounds,
                               const std::vector<AABB>& boxes,
                               const std::vector<CylinderObstacle>& cylinders);

    static bool HasLineOfSight(const glm::vec3& a, const glm::vec3& b,
                               const std::vector<AABB>& boxes,
                               const std::vector<CylinderObstacle>& cylinders);

    static bool PointInsideAnyObstacle(const glm::vec3& p, float padding,
                                       const std::vector<AABB>& boxes,
                                       const std::vector<CylinderObstacle>& cylinders);
};

} // namespace dw
