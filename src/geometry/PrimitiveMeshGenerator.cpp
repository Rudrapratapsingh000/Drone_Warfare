#include "geometry/PrimitiveMeshGenerator.hpp"

#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

namespace {

void PushQuad(MeshData& m,
              const glm::vec3& p0, const glm::vec3& p1,
              const glm::vec3& p2, const glm::vec3& p3,
              const glm::vec3& n) {
    const uint32_t b = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({p0, n, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}});
    m.vertices.push_back({p1, n, {1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}});
    m.vertices.push_back({p2, n, {1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}});
    m.vertices.push_back({p3, n, {0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}});
    m.indices.insert(m.indices.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
}

void PushTri(MeshData& m, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    glm::vec3 n = glm::cross(b - a, c - a);
    const float l = glm::length(n);
    n = (l > 1e-6f) ? (n / l) : glm::vec3(0.0f, 1.0f, 0.0f);
    const uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({a, n, {0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}});
    m.vertices.push_back({b, n, {1.0f, 0.0f}, {1.0f, 1.0f, 1.0f}});
    m.vertices.push_back({c, n, {0.5f, 1.0f}, {1.0f, 1.0f, 1.0f}});
    m.indices.insert(m.indices.end(), {base, base + 1, base + 2});
}

void PushFlatQuad(MeshData& m, const glm::vec3& a, const glm::vec3& b,
                  const glm::vec3& c, const glm::vec3& d) {
    glm::vec3 n = glm::cross(b - a, c - a);
    const float l = glm::length(n);
    n = (l > 1e-6f) ? (n / l) : glm::vec3(0.0f, 1.0f, 0.0f);
    PushQuad(m, a, b, c, d, n);
}

} // namespace

MeshData PrimitiveMeshGenerator::CreateCuboid(const glm::vec3& h) {
    MeshData m;
    const float x = h.x, y = h.y, z = h.z;
    // +Z front
    PushQuad(m, {-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z}, {0, 0, 1});
    // -Z back
    PushQuad(m, {x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z}, {0, 0, -1});
    // +X right
    PushQuad(m, {x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z}, {1, 0, 0});
    // -X left
    PushQuad(m, {-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z}, {-1, 0, 0});
    // +Y top
    PushQuad(m, {-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z}, {0, 1, 0});
    // -Y bottom
    PushQuad(m, {-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z}, {0, -1, 0});
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateBevelledPanel(const glm::vec3& h, float bevel) {
    const float bx = std::min(bevel, h.x * 0.45f);
    const float by = std::min(bevel, h.y * 0.45f);
    const float bz = std::min(bevel, h.z * 0.45f);

    const float ix = h.x - bx;
    const float iy = h.y - by;
    const float iz = h.z - bz;

    MeshData m;
    // Main flat faces (inset by bevel)
    PushQuad(m, {-ix, -iy,  h.z}, { ix, -iy,  h.z}, { ix,  iy,  h.z}, {-ix,  iy,  h.z}, {0, 0, 1});
    PushQuad(m, { ix, -iy, -h.z}, {-ix, -iy, -h.z}, {-ix,  iy, -h.z}, { ix,  iy, -h.z}, {0, 0, -1});
    PushQuad(m, { h.x, -iy,  iz}, { h.x, -iy, -iz}, { h.x,  iy, -iz}, { h.x,  iy,  iz}, {1, 0, 0});
    PushQuad(m, {-h.x, -iy, -iz}, {-h.x, -iy,  iz}, {-h.x,  iy,  iz}, {-h.x,  iy, -iz}, {-1, 0, 0});
    PushQuad(m, {-ix,  h.y,  iz}, { ix,  h.y,  iz}, { ix,  h.y, -iz}, {-ix,  h.y, -iz}, {0, 1, 0});
    PushQuad(m, {-ix, -h.y, -iz}, { ix, -h.y, -iz}, { ix, -h.y,  iz}, {-ix, -h.y,  iz}, {0, -1, 0});

    // 12 chamfered edges
    // Top 4 edges
    PushFlatQuad(m, {-ix, iy, h.z}, {ix, iy, h.z}, {ix, h.y, iz}, {-ix, h.y, iz});
    PushFlatQuad(m, {ix, iy, -h.z}, {-ix, iy, -h.z}, {-ix, h.y, -iz}, {ix, h.y, -iz});
    PushFlatQuad(m, {h.x, iy, iz}, {h.x, iy, -iz}, {ix, h.y, -iz}, {ix, h.y, iz});
    PushFlatQuad(m, {-h.x, iy, -iz}, {-h.x, iy, iz}, {-ix, h.y, iz}, {-ix, h.y, -iz});

    // Bottom 4 edges
    PushFlatQuad(m, {-ix, -h.y, iz}, {ix, -h.y, iz}, {ix, -iy, h.z}, {-ix, -iy, h.z});
    PushFlatQuad(m, {ix, -h.y, -iz}, {-ix, -h.y, -iz}, {-ix, -iy, -h.z}, {ix, -iy, -h.z});
    PushFlatQuad(m, {ix, -h.y, iz}, {ix, -h.y, -iz}, {h.x, -iy, -iz}, {h.x, -iy, iz});
    PushFlatQuad(m, {-ix, -h.y, -iz}, {-ix, -h.y, iz}, {-h.x, -iy, iz}, {-h.x, -iy, -iz});

    // Vertical 4 edges
    PushFlatQuad(m, {ix, -iy, h.z}, {h.x, -iy, iz}, {h.x, iy, iz}, {ix, iy, h.z});
    PushFlatQuad(m, {-h.x, -iy, iz}, {-ix, -iy, h.z}, {-ix, iy, h.z}, {-h.x, iy, iz});
    PushFlatQuad(m, {h.x, -iy, -iz}, {ix, -iy, -h.z}, {ix, iy, -h.z}, {h.x, iy, -iz});
    PushFlatQuad(m, {-ix, -iy, -h.z}, {-h.x, -iy, -iz}, {-h.x, iy, -iz}, {-ix, iy, -h.z});

    // 8 corner triangles
    PushTri(m, {ix, iy, h.z}, {h.x, iy, iz}, {ix, h.y, iz});
    PushTri(m, {-h.x, iy, iz}, {-ix, iy, h.z}, {-ix, h.y, iz});
    PushTri(m, {h.x, iy, -iz}, {ix, iy, -h.z}, {ix, h.y, -iz});
    PushTri(m, {-ix, iy, -h.z}, {-h.x, iy, -iz}, {-ix, h.y, -iz});

    PushTri(m, {h.x, -iy, iz}, {ix, -iy, h.z}, {ix, -h.y, iz});
    PushTri(m, {-ix, -iy, h.z}, {-h.x, -iy, iz}, {-ix, -h.y, iz});
    PushTri(m, {ix, -iy, -h.z}, {h.x, -iy, -iz}, {ix, -h.y, -iz});
    PushTri(m, {-h.x, -iy, -iz}, {-ix, -iy, -h.z}, {-ix, -h.y, -iz});

    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateUVSphere(float radius, int sectors, int stacks) {
    MeshData m;
    const float pi = glm::pi<float>();
    for (int i = 0; i <= stacks; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(stacks);
        const float phi = pi * 0.5f - v * pi;
        const float cosPhi = std::cos(phi);
        const float sinPhi = std::sin(phi);
        for (int j = 0; j <= sectors; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(sectors);
            const float theta = u * glm::two_pi<float>();
            const glm::vec3 n(cosPhi * std::cos(theta), sinPhi, cosPhi * std::sin(theta));
            m.vertices.push_back({n * radius, n, {u, v}, {1.0f, 1.0f, 1.0f}});
        }
    }
    const int stride = sectors + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < sectors; ++j) {
            const uint32_t k1 = static_cast<uint32_t>(i * stride + j);
            const uint32_t k2 = k1 + static_cast<uint32_t>(stride);
            if (i != 0) {
                m.indices.insert(m.indices.end(), {k1, k1 + 1, k2});
            }
            if (i != stacks - 1) {
                m.indices.insert(m.indices.end(), {k1 + 1, k2 + 1, k2});
            }
        }
    }
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateCylinder(float rBot, float rTop, float height, int slices, bool capped) {
    MeshData m;
    const float halfH = height * 0.5f;
    const float slope = (rBot - rTop) / std::max(height, 1e-4f);

    const uint32_t sideStart = 0;
    for (int i = 0; i <= slices; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(slices);
        const float theta = u * glm::two_pi<float>();
        const float c = std::cos(theta);
        const float s = std::sin(theta);
        const glm::vec3 n = glm::normalize(glm::vec3(c, slope, s));
        m.vertices.push_back({{c * rBot, -halfH, s * rBot}, n, {u, 0.0f}, {1.0f, 1.0f, 1.0f}});
        m.vertices.push_back({{c * rTop,  halfH, s * rTop}, n, {u, 1.0f}, {1.0f, 1.0f, 1.0f}});
    }
    for (int i = 0; i < slices; ++i) {
        const uint32_t b0 = sideStart + static_cast<uint32_t>(i * 2);
        const uint32_t t0 = b0 + 1;
        const uint32_t b1 = b0 + 2;
        const uint32_t t1 = b0 + 3;
        m.indices.insert(m.indices.end(), {b0, t1, b1, b0, t0, t1});
    }

    if (capped) {
        if (rTop > 1e-4f) {
            const uint32_t centerIdx = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({{0.0f, halfH, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f}, {1, 1, 1}});
            for (int i = 0; i <= slices; ++i) {
                const float theta = static_cast<float>(i) / slices * glm::two_pi<float>();
                const float c = std::cos(theta), s = std::sin(theta);
                m.vertices.push_back({{c * rTop, halfH, s * rTop}, {0, 1, 0}, {c * 0.5f + 0.5f, s * 0.5f + 0.5f}, {1, 1, 1}});
            }
            for (int i = 0; i < slices; ++i) {
                m.indices.insert(m.indices.end(), {centerIdx, centerIdx + 1 + static_cast<uint32_t>(i + 1), centerIdx + 1 + static_cast<uint32_t>(i)});
            }
        }
        if (rBot > 1e-4f) {
            const uint32_t centerIdx = static_cast<uint32_t>(m.vertices.size());
            m.vertices.push_back({{0.0f, -halfH, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f}, {1, 1, 1}});
            for (int i = 0; i <= slices; ++i) {
                const float theta = static_cast<float>(i) / slices * glm::two_pi<float>();
                const float c = std::cos(theta), s = std::sin(theta);
                m.vertices.push_back({{c * rBot, -halfH, s * rBot}, {0, -1, 0}, {c * 0.5f + 0.5f, s * 0.5f + 0.5f}, {1, 1, 1}});
            }
            for (int i = 0; i < slices; ++i) {
                m.indices.insert(m.indices.end(), {centerIdx, centerIdx + 1 + static_cast<uint32_t>(i), centerIdx + 1 + static_cast<uint32_t>(i + 1)});
            }
        }
    }
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateCone(float radius, float height, int slices, bool capped) {
    return CreateCylinder(radius, 0.0f, height, slices, capped);
}

MeshData PrimitiveMeshGenerator::CreateTorus(float majorR, float minorR, int majorSegs, int minorSegs) {
    MeshData m;
    for (int i = 0; i <= majorSegs; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(majorSegs);
        const float theta = u * glm::two_pi<float>();
        const float ct = std::cos(theta), st = std::sin(theta);
        for (int j = 0; j <= minorSegs; ++j) {
            const float v = static_cast<float>(j) / static_cast<float>(minorSegs);
            const float phi = v * glm::two_pi<float>();
            const float cp = std::cos(phi), sp = std::sin(phi);
            const float r = majorR + minorR * cp;
            const glm::vec3 pos(r * ct, minorR * sp, r * st);
            const glm::vec3 norm(cp * ct, sp, cp * st);
            m.vertices.push_back({pos, glm::normalize(norm), {u, v}, {1.0f, 1.0f, 1.0f}});
        }
    }
    const int stride = minorSegs + 1;
    for (int i = 0; i < majorSegs; ++i) {
        for (int j = 0; j < minorSegs; ++j) {
            const uint32_t a = static_cast<uint32_t>(i * stride + j);
            const uint32_t b = a + static_cast<uint32_t>(stride);
            m.indices.insert(m.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateCapsule(float radius, float cylHeight, int slices, int stacks) {
    MeshData m;
    const float halfH = cylHeight * 0.5f;
    const int halfStacks = std::max(2, stacks);
    const int totalRings = halfStacks * 2 + 1;

    for (int r = 0; r <= totalRings; ++r) {
        float yOff = 0.0f;
        float phi = 0.0f;
        if (r <= halfStacks) {
            const float t = static_cast<float>(r) / static_cast<float>(halfStacks);
            phi = -glm::half_pi<float>() + t * glm::half_pi<float>();
            yOff = -halfH;
        } else {
            const float t = static_cast<float>(r - halfStacks - 1) / static_cast<float>(halfStacks);
            phi = t * glm::half_pi<float>();
            yOff = halfH;
        }
        const float cp = std::cos(phi);
        const float sp = std::sin(phi);
        const float v = static_cast<float>(r) / static_cast<float>(totalRings);
        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float theta = u * glm::two_pi<float>();
            const glm::vec3 n(cp * std::cos(theta), sp, cp * std::sin(theta));
            const glm::vec3 p(n.x * radius, n.y * radius + yOff, n.z * radius);
            m.vertices.push_back({p, n, {u, v}, {1.0f, 1.0f, 1.0f}});
        }
    }

    const int stride = slices + 1;
    for (int r = 0; r < totalRings; ++r) {
        for (int j = 0; j < slices; ++j) {
            const uint32_t a = static_cast<uint32_t>(r * stride + j);
            const uint32_t b = a + static_cast<uint32_t>(stride);
            m.indices.insert(m.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateCircularRing(float innerR, float outerR, float thickness, int segments) {
    MeshData m;
    const float halfT = thickness * 0.5f;
    for (int i = 0; i < segments; ++i) {
        const float t0 = static_cast<float>(i) / segments * glm::two_pi<float>();
        const float t1 = static_cast<float>(i + 1) / segments * glm::two_pi<float>();
        const float c0 = std::cos(t0), s0 = std::sin(t0);
        const float c1 = std::cos(t1), s1 = std::sin(t1);

        const glm::vec3 in0T(c0 * innerR, halfT, s0 * innerR);
        const glm::vec3 out0T(c0 * outerR, halfT, s0 * outerR);
        const glm::vec3 out1T(c1 * outerR, halfT, s1 * outerR);
        const glm::vec3 in1T(c1 * innerR, halfT, s1 * innerR);

        const glm::vec3 in0B(c0 * innerR, -halfT, s0 * innerR);
        const glm::vec3 out0B(c0 * outerR, -halfT, s0 * outerR);
        const glm::vec3 out1B(c1 * outerR, -halfT, s1 * outerR);
        const glm::vec3 in1B(c1 * innerR, -halfT, s1 * innerR);

        // Top & Bottom
        PushQuad(m, out0T, out1T, in1T, in0T, {0, 1, 0});
        PushQuad(m, in0B, in1B, out1B, out0B, {0, -1, 0});
        // Outer & Inner walls
        PushFlatQuad(m, out0B, out1B, out1T, out0T);
        PushFlatQuad(m, in1B, in0B, in0T, in1T);
    }
    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateCustomPolygon(const std::vector<glm::vec2>& profileXZ, float height) {
    MeshData m;
    const size_t n = profileXZ.size();
    if (n < 3) return m;

    const float halfH = height * 0.5f;
    glm::vec2 centroid(0.0f);
    for (const auto& p : profileXZ) centroid += p;
    centroid /= static_cast<float>(n);

    // Ensure CCW winding in XZ plane when viewed from +Y
    float signedArea = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        const auto& a = profileXZ[i];
        const auto& b = profileXZ[(i + 1) % n];
        signedArea += (a.x * b.y - b.x * a.y);
    }
    std::vector<glm::vec2> pts = profileXZ;
    if (signedArea > 0.0f) {
        std::reverse(pts.begin(), pts.end());
    }

    // Top fan
    const uint32_t topCenter = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{centroid.x, halfH, centroid.y}, {0, 1, 0}, {0.5f, 0.5f}, {1, 1, 1}});
    for (size_t i = 0; i < n; ++i) {
        m.vertices.push_back({{pts[i].x, halfH, pts[i].y}, {0, 1, 0}, {0.5f + pts[i].x * 0.5f, 0.5f + pts[i].y * 0.5f}, {1, 1, 1}});
    }
    for (size_t i = 0; i < n; ++i) {
        const uint32_t v0 = topCenter + 1 + static_cast<uint32_t>(i);
        const uint32_t v1 = topCenter + 1 + static_cast<uint32_t>((i + 1) % n);
        m.indices.insert(m.indices.end(), {topCenter, v0, v1});
    }

    // Bottom fan
    const uint32_t botCenter = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({{centroid.x, -halfH, centroid.y}, {0, -1, 0}, {0.5f, 0.5f}, {1, 1, 1}});
    for (size_t i = 0; i < n; ++i) {
        m.vertices.push_back({{pts[i].x, -halfH, pts[i].y}, {0, -1, 0}, {0.5f + pts[i].x * 0.5f, 0.5f + pts[i].y * 0.5f}, {1, 1, 1}});
    }
    for (size_t i = 0; i < n; ++i) {
        const uint32_t v0 = botCenter + 1 + static_cast<uint32_t>(i);
        const uint32_t v1 = botCenter + 1 + static_cast<uint32_t>((i + 1) % n);
        m.indices.insert(m.indices.end(), {botCenter, v1, v0});
    }

    // Sides (flat normals)
    for (size_t i = 0; i < n; ++i) {
        const glm::vec2& a = pts[i];
        const glm::vec2& b = pts[(i + 1) % n];
        PushFlatQuad(m,
                     {a.x, -halfH, a.y},
                     {b.x, -halfH, b.y},
                     {b.x,  halfH, b.y},
                     {a.x,  halfH, a.y});
    }

    m.ComputeTangents();
    return m;
}

MeshData PrimitiveMeshGenerator::CreateSkyboxCube() {
    MeshData m;
    const float s = 1.0f;
    // Inward-facing unit cube for sky dome shader
    PushQuad(m, {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s}, {0, 0, 1});
    PushQuad(m, { s, -s,  s}, {-s, -s,  s}, {-s,  s,  s}, { s,  s,  s}, {0, 0, -1});
    PushQuad(m, {-s, -s,  s}, {-s, -s, -s}, {-s,  s, -s}, {-s,  s,  s}, {1, 0, 0});
    PushQuad(m, { s, -s, -s}, { s, -s,  s}, { s,  s,  s}, { s,  s, -s}, {-1, 0, 0});
    PushQuad(m, {-s,  s, -s}, { s,  s, -s}, { s,  s,  s}, {-s,  s,  s}, {0, -1, 0});
    PushQuad(m, {-s, -s,  s}, { s, -s,  s}, { s, -s, -s}, {-s, -s, -s}, {0, 1, 0});
    return m;
}

} // namespace dw
