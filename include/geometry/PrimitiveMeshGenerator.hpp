#pragma once

#include "geometry/MeshData.hpp"
#include <vector>

namespace dw {

class PrimitiveMeshGenerator {
public:
    static MeshData CreateCuboid(const glm::vec3& halfExtents = glm::vec3(0.5f));
    static MeshData CreateBevelledPanel(const glm::vec3& halfExtents, float bevel = 0.08f);
    static MeshData CreateUVSphere(float radius = 0.5f, int sectors = 24, int stacks = 16);
    static MeshData CreateCylinder(float radiusBottom, float radiusTop, float height, int slices = 24, bool capped = true);
    static MeshData CreateCone(float radius, float height, int slices = 24, bool capped = true);
    static MeshData CreateTorus(float majorRadius, float minorRadius, int majorSegments = 28, int minorSegments = 14);
    static MeshData CreateCapsule(float radius, float cylinderHeight, int slices = 18, int stacks = 8);
    static MeshData CreateCircularRing(float innerRadius, float outerRadius, float thickness, int segments = 32);
    static MeshData CreateCustomPolygon(const std::vector<glm::vec2>& profileXZ, float height);
    static MeshData CreateSkyboxCube();
};

} // namespace dw
