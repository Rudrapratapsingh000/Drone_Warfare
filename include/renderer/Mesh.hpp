#pragma once

#include "geometry/MeshData.hpp"

namespace dw {

class Mesh {
public:
    Mesh() = default;
    ~Mesh();

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    bool Upload(const MeshData& data);
    void Draw() const;

    bool IsValid() const { return vao_ != 0 && indexCount_ > 0; }
    uint32_t VertexCount() const { return vertexCount_; }
    uint32_t IndexCount() const { return indexCount_; }

private:
    void Destroy();

    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
    unsigned int ebo_ = 0;
    uint32_t vertexCount_ = 0;
    uint32_t indexCount_ = 0;
};

} // namespace dw
