#pragma once

#include "geometry/MeshData.hpp"
#include "renderer/Mesh.hpp"
#include "renderer/Shader.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace dw {

class ResourceManager {
public:
    Shader* LoadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath);
    Shader* GetShader(const std::string& name);

    Mesh* UploadMesh(const std::string& name, const MeshData& data);
    Mesh* GetMesh(const std::string& name);

    void Clear();

private:
    std::unordered_map<std::string, std::unique_ptr<Shader>> shaders_;
    std::unordered_map<std::string, std::unique_ptr<Mesh>> meshes_;
};

} // namespace dw
