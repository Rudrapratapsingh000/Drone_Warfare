#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <cstdint>
#include <vector>

namespace dw {

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 uv{0.0f};
    glm::vec3 colorMask{1.0f};
    glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f}; // xyz tangent, w handedness
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void Clear() {
        vertices.clear();
        indices.clear();
    }

    bool IsValid() const {
        if (vertices.empty() || indices.empty()) return false;
        const size_t vCount = vertices.size();
        for (uint32_t idx : indices) {
            if (idx >= vCount) return false;
        }
        return true;
    }

    void ComputeTangents() {
        if (vertices.empty() || indices.size() < 3) return;
        std::vector<glm::vec3> tan1(vertices.size(), glm::vec3(0.0f));
        std::vector<glm::vec3> tan2(vertices.size(), glm::vec3(0.0f));

        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            const uint32_t i0 = indices[i];
            const uint32_t i1 = indices[i + 1];
            const uint32_t i2 = indices[i + 2];
            const glm::vec3& p0 = vertices[i0].position;
            const glm::vec3& p1 = vertices[i1].position;
            const glm::vec3& p2 = vertices[i2].position;
            const glm::vec2& w0 = vertices[i0].uv;
            const glm::vec2& w1 = vertices[i1].uv;
            const glm::vec2& w2 = vertices[i2].uv;

            const glm::vec3 e1 = p1 - p0;
            const glm::vec3 e2 = p2 - p0;
            const float x1 = w1.x - w0.x, x2 = w2.x - w0.x;
            const float y1 = w1.y - w0.y, y2 = w2.y - w0.y;
            const float denom = x1 * y2 - x2 * y1;
            const float r = (std::abs(denom) > 1e-8f) ? (1.0f / denom) : 0.0f;

            const glm::vec3 sdir = (e1 * y2 - e2 * y1) * r;
            const glm::vec3 tdir = (e2 * x1 - e1 * x2) * r;
            tan1[i0] += sdir; tan1[i1] += sdir; tan1[i2] += sdir;
            tan2[i0] += tdir; tan2[i1] += tdir; tan2[i2] += tdir;
        }

        for (size_t i = 0; i < vertices.size(); ++i) {
            const glm::vec3& n = vertices[i].normal;
            const glm::vec3& t = tan1[i];
            if (glm::length(t) > 1e-6f) {
                glm::vec3 ortho = t - n * glm::dot(n, t);
                const float len = glm::length(ortho);
                if (len > 1e-6f) {
                    ortho /= len;
                    const float w = (glm::dot(glm::cross(n, t), tan2[i]) < 0.0f) ? -1.0f : 1.0f;
                    vertices[i].tangent = glm::vec4(ortho, w);
                    continue;
                }
            }
            // Fallback orthogonal tangent
            glm::vec3 up = (std::abs(n.y) < 0.9f) ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
            vertices[i].tangent = glm::vec4(glm::normalize(glm::cross(up, n)), 1.0f);
        }
    }

    void Append(const MeshData& other,
                const glm::mat4& transform = glm::mat4(1.0f),
                const glm::vec3& colorMask = glm::vec3(1.0f)) {
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        const glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(transform));
        const glm::mat3 linearMat = glm::mat3(transform);
        vertices.reserve(vertices.size() + other.vertices.size());
        for (const auto& v : other.vertices) {
            Vertex tv;
            tv.position = glm::vec3(transform * glm::vec4(v.position, 1.0f));
            glm::vec3 n = normalMat * v.normal;
            const float len = glm::length(n);
            tv.normal = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
            tv.uv = v.uv;
            tv.colorMask = v.colorMask * colorMask;
            glm::vec3 t = linearMat * glm::vec3(v.tangent);
            const float tlen = glm::length(t);
            tv.tangent = glm::vec4((tlen > 1e-6f) ? (t / tlen) : glm::vec3(1, 0, 0), v.tangent.w);
            vertices.push_back(tv);
        }
        indices.reserve(indices.size() + other.indices.size());
        for (uint32_t idx : other.indices) {
            indices.push_back(base + idx);
        }
    }
};

} // namespace dw
