#include "physics/CollisionSystem.hpp"

#include <algorithm>
#include <cmath>

namespace dw {

bool CollisionSystem::ResolveSphereAABB(glm::vec3& center, float radius, glm::vec3& velocity, const AABB& box) {
    const glm::vec3 closest = glm::clamp(center, box.min, box.max);
    const glm::vec3 delta = center - closest;
    const float distSq = glm::dot(delta, delta);

    if (distSq >= radius * radius) {
        return false;
    }

    glm::vec3 normal(0.0f, 1.0f, 0.0f);
    float penetration = 0.0f;

    if (distSq > 1e-8f) {
        const float dist = std::sqrt(distSq);
        normal = delta / dist;
        penetration = radius - dist;
    } else {
        // Sphere center is inside box: push along shallowest face axis
        const float dxMin = std::abs(center.x - box.min.x);
        const float dxMax = std::abs(box.max.x - center.x);
        const float dyMin = std::abs(center.y - box.min.y);
        const float dyMax = std::abs(box.max.y - center.y);
        const float dzMin = std::abs(center.z - box.min.z);
        const float dzMax = std::abs(box.max.z - center.z);

        float best = dxMin;
        normal = {-1, 0, 0};
        if (dxMax < best) { best = dxMax; normal = { 1, 0, 0}; }
        if (dyMin < best) { best = dyMin; normal = { 0,-1, 0}; }
        if (dyMax < best) { best = dyMax; normal = { 0, 1, 0}; }
        if (dzMin < best) { best = dzMin; normal = { 0, 0,-1}; }
        if (dzMax < best) { best = dzMax; normal = { 0, 0, 1}; }
        penetration = radius + best;
    }

    center += normal * penetration;
    const float vn = glm::dot(velocity, normal);
    if (vn < 0.0f) {
        velocity -= normal * vn;
    }
    return true;
}

bool CollisionSystem::ResolveSphereCylinder(glm::vec3& center, float radius, glm::vec3& velocity, const CylinderObstacle& cyl) {
    const float minY = cyl.baseCenter.y;
    const float maxY = cyl.baseCenter.y + cyl.height;

    if (center.y + radius <= minY || center.y - radius >= maxY) {
        return false;
    }

    const float dx = center.x - cyl.baseCenter.x;
    const float dz = center.z - cyl.baseCenter.z;
    const float distXZSq = dx * dx + dz * dz;
    const float combinedR = radius + cyl.radius;

    if (distXZSq >= combinedR * combinedR) {
        return false;
    }

    // Check if clamping against top/bottom cap is shallower when above/below cylinder body
    const float distXZ = std::sqrt(std::max(distXZSq, 1e-8f));
    const float radialPen = combinedR - distXZ;
    const float topPen = (maxY + radius) - center.y;
    const float botPen = center.y - (minY - radius);

    if (center.y > maxY && topPen > 0.0f && topPen < radialPen) {
        center.y = maxY + radius;
        if (velocity.y < 0.0f) velocity.y = 0.0f;
        return true;
    }
    if (center.y < minY && botPen > 0.0f && botPen < radialPen) {
        center.y = minY - radius;
        if (velocity.y > 0.0f) velocity.y = 0.0f;
        return true;
    }

    glm::vec3 normal(1.0f, 0.0f, 0.0f);
    if (distXZSq > 1e-8f) {
        normal = glm::vec3(dx / distXZ, 0.0f, dz / distXZ);
    }
    center.x = cyl.baseCenter.x + normal.x * combinedR;
    center.z = cyl.baseCenter.z + normal.z * combinedR;

    const float vn = glm::dot(velocity, normal);
    if (vn < 0.0f) {
        velocity -= normal * vn;
    }
    return true;
}

bool CollisionSystem::ClampSphereToBounds(glm::vec3& center, float radius, glm::vec3& velocity, const ArenaBounds& bounds) {
    bool hit = false;
    if (center.x - radius < bounds.min.x) {
        center.x = bounds.min.x + radius;
        if (velocity.x < 0.0f) velocity.x = 0.0f;
        hit = true;
    } else if (center.x + radius > bounds.max.x) {
        center.x = bounds.max.x - radius;
        if (velocity.x > 0.0f) velocity.x = 0.0f;
        hit = true;
    }

    if (center.y - radius < bounds.min.y) {
        center.y = bounds.min.y + radius;
        if (velocity.y < 0.0f) velocity.y = 0.0f;
        hit = true;
    } else if (center.y + radius > bounds.max.y) {
        center.y = bounds.max.y - radius;
        if (velocity.y > 0.0f) velocity.y = 0.0f;
        hit = true;
    }

    if (center.z - radius < bounds.min.z) {
        center.z = bounds.min.z + radius;
        if (velocity.z < 0.0f) velocity.z = 0.0f;
        hit = true;
    } else if (center.z + radius > bounds.max.z) {
        center.z = bounds.max.z - radius;
        if (velocity.z > 0.0f) velocity.z = 0.0f;
        hit = true;
    }
    return hit;
}

void CollisionSystem::ResolveDroneWorld(glm::vec3& center, float radius, glm::vec3& velocity,
                                        const ArenaBounds& bounds,
                                        const std::vector<AABB>& boxes,
                                        const std::vector<CylinderObstacle>& cylinders) {
    for (int iter = 0; iter < 2; ++iter) {
        for (const auto& box : boxes) {
            ResolveSphereAABB(center, radius, velocity, box);
        }
        for (const auto& cyl : cylinders) {
            ResolveSphereCylinder(center, radius, velocity, cyl);
        }
        ClampSphereToBounds(center, radius, velocity, bounds);
    }
}

RayHit CollisionSystem::IntersectSegmentAABB(const glm::vec3& a, const glm::vec3& b, const AABB& box) {
    RayHit res;
    const glm::vec3 d = b - a;
    float tmin = 0.0f;
    float tmax = 1.0f;
    glm::vec3 hitNormal(0.0f, 1.0f, 0.0f);

    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(d[axis]) < 1e-7f) {
            if (a[axis] < box.min[axis] || a[axis] > box.max[axis]) {
                return res;
            }
        } else {
            const float invD = 1.0f / d[axis];
            float t1 = (box.min[axis] - a[axis]) * invD;
            float t2 = (box.max[axis] - a[axis]) * invD;
            glm::vec3 n1(0.0f), n2(0.0f);
            n1[axis] = -1.0f;
            n2[axis] =  1.0f;
            if (t1 > t2) {
                std::swap(t1, t2);
                std::swap(n1, n2);
            }
            if (t1 > tmin) {
                tmin = t1;
                hitNormal = n1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (tmin > tmax) {
                return res;
            }
        }
    }

    res.hit = true;
    res.t = tmin;
    res.point = a + d * tmin;
    res.normal = hitNormal;
    return res;
}

RayHit CollisionSystem::IntersectSegmentCylinder(const glm::vec3& a, const glm::vec3& b, const CylinderObstacle& cyl) {
    RayHit res;
    const glm::vec3 d = b - a;
    const float dx = d.x;
    const float dz = d.z;
    const float fx = a.x - cyl.baseCenter.x;
    const float fz = a.z - cyl.baseCenter.z;

    const float qa = dx * dx + dz * dz;
    const float qb = 2.0f * (fx * dx + fz * dz);
    const float qc = fx * fx + fz * fz - cyl.radius * cyl.radius;

    if (qa < 1e-8f) {
        // Vertical segment inside cylinder XZ footprint
        if (qc <= 0.0f) {
            const float minY = cyl.baseCenter.y;
            const float maxY = minY + cyl.height;
            if (a.y >= minY && a.y <= maxY) {
                res.hit = true;
                res.t = 0.0f;
                res.point = a;
                res.normal = {0, 1, 0};
            }
        }
        return res;
    }

    const float disc = qb * qb - 4.0f * qa * qc;
    if (disc < 0.0f) return res;

    const float sqrtDisc = std::sqrt(disc);
    const float t0 = (-qb - sqrtDisc) / (2.0f * qa);
    const float t1 = (-qb + sqrtDisc) / (2.0f * qa);

    for (float tCand : {t0, t1}) {
        if (tCand >= 0.0f && tCand <= 1.0f) {
            const glm::vec3 p = a + d * tCand;
            if (p.y >= cyl.baseCenter.y && p.y <= cyl.baseCenter.y + cyl.height) {
                res.hit = true;
                res.t = tCand;
                res.point = p;
                const glm::vec2 radial(p.x - cyl.baseCenter.x, p.z - cyl.baseCenter.z);
                const float len = glm::length(radial);
                res.normal = (len > 1e-6f) ? glm::vec3(radial.x / len, 0.0f, radial.y / len) : glm::vec3(1, 0, 0);
                return res;
            }
        }
    }
    return res;
}

RayHit CollisionSystem::IntersectSegmentSphere(const glm::vec3& a, const glm::vec3& b,
                                               const glm::vec3& sphereCenter, float radius) {
    RayHit res;
    const glm::vec3 d = b - a;
    const glm::vec3 f = a - sphereCenter;
    const float qa = glm::dot(d, d);
    const float qc = glm::dot(f, f) - radius * radius;
    if (qc <= 0.0f) {
        res.hit = true;
        res.t = 0.0f;
        res.point = a;
        const float len = glm::length(f);
        res.normal = (len > 1e-6f) ? (f / len) : glm::vec3(0, 1, 0);
        return res;
    }
    if (qa < 1e-8f) return res;

    const float qb = 2.0f * glm::dot(f, d);
    const float disc = qb * qb - 4.0f * qa * qc;
    if (disc < 0.0f) return res;

    const float t = (-qb - std::sqrt(disc)) / (2.0f * qa);
    if (t >= 0.0f && t <= 1.0f) {
        res.hit = true;
        res.t = t;
        res.point = a + d * t;
        const glm::vec3 n = res.point - sphereCenter;
        const float len = glm::length(n);
        res.normal = (len > 1e-6f) ? (n / len) : glm::vec3(0, 1, 0);
    }
    return res;
}

RayHit CollisionSystem::RaycastWorld(const glm::vec3& a, const glm::vec3& b,
                                     const ArenaBounds& bounds,
                                     const std::vector<AABB>& boxes,
                                     const std::vector<CylinderObstacle>& cylinders) {
    RayHit best;
    best.t = 2.0f;

    // Floor plane at Y=0 and perimeter bounds
    const glm::vec3 d = b - a;
    auto checkPlane = [&](float pos, int axis, float normalSign) {
        if (std::abs(d[axis]) < 1e-6f) return;
        const float t = (pos - a[axis]) / d[axis];
        if (t >= 0.0f && t <= 1.0f && t < best.t) {
            best.hit = true;
            best.t = t;
            best.point = a + d * t;
            best.normal = glm::vec3(0.0f);
            best.normal[axis] = normalSign;
        }
    };
    checkPlane(0.0f, 1, 1.0f); // floor
    checkPlane(bounds.min.x, 0,  1.0f);
    checkPlane(bounds.max.x, 0, -1.0f);
    checkPlane(bounds.max.y, 1, -1.0f);
    checkPlane(bounds.min.z, 2,  1.0f);
    checkPlane(bounds.max.z, 2, -1.0f);

    for (const auto& box : boxes) {
        const RayHit h = IntersectSegmentAABB(a, b, box);
        if (h.hit && h.t < best.t) best = h;
    }
    for (const auto& cyl : cylinders) {
        const RayHit h = IntersectSegmentCylinder(a, b, cyl);
        if (h.hit && h.t < best.t) best = h;
    }
    return best;
}

bool CollisionSystem::HasLineOfSight(const glm::vec3& a, const glm::vec3& b,
                                     const std::vector<AABB>& boxes,
                                     const std::vector<CylinderObstacle>& cylinders) {
    for (const auto& box : boxes) {
        if (IntersectSegmentAABB(a, b, box).hit) return false;
    }
    for (const auto& cyl : cylinders) {
        if (IntersectSegmentCylinder(a, b, cyl).hit) return false;
    }
    return true;
}

bool CollisionSystem::PointInsideAnyObstacle(const glm::vec3& p, float padding,
                                             const std::vector<AABB>& boxes,
                                             const std::vector<CylinderObstacle>& cylinders) {
    for (const auto& box : boxes) {
        if (p.x >= box.min.x - padding && p.x <= box.max.x + padding &&
            p.y >= box.min.y - padding && p.y <= box.max.y + padding &&
            p.z >= box.min.z - padding && p.z <= box.max.z + padding) {
            return true;
        }
    }
    for (const auto& cyl : cylinders) {
        if (p.y >= cyl.baseCenter.y - padding && p.y <= cyl.baseCenter.y + cyl.height + padding) {
            const float dx = p.x - cyl.baseCenter.x;
            const float dz = p.z - cyl.baseCenter.z;
            const float r = cyl.radius + padding;
            if (dx * dx + dz * dz <= r * r) return true;
        }
    }
    return false;
}

} // namespace dw
