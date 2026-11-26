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

    void Append(const MeshData& other,
                const glm::mat4& transform = glm::mat4(1.0f),
                const glm::vec3& colorMask = glm::vec3(1.0f)) {
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        const glm::mat3 normalMat = glm::mat3(glm::inverseTranspose(transform));
        vertices.reserve(vertices.size() + other.vertices.size());
        for (const auto& v : other.vertices) {
            Vertex tv;
            tv.position = glm::vec3(transform * glm::vec4(v.position, 1.0f));
            glm::vec3 n = normalMat * v.normal;
            const float len = glm::length(n);
            tv.normal = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
            tv.uv = v.uv;
            tv.colorMask = v.colorMask * colorMask;
            vertices.push_back(tv);
        }
        indices.reserve(indices.size() + other.indices.size());
        for (uint32_t idx : other.indices) {
            indices.push_back(base + idx);
        }
    }
};

} // namespace dw
