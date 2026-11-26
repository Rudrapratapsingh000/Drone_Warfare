#include "renderer/ResourceManager.hpp"

namespace dw {

Shader* ResourceManager::LoadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath) {
    auto shader = std::make_unique<Shader>();
    if (!shader->LoadFromFiles(vertPath, fragPath)) {
        return nullptr;
    }
    Shader* ptr = shader.get();
    shaders_[name] = std::move(shader);
    return ptr;
}

Shader* ResourceManager::GetShader(const std::string& name) {
    auto it = shaders_.find(name);
    return (it != shaders_.end()) ? it->second.get() : nullptr;
}

Mesh* ResourceManager::UploadMesh(const std::string& name, const MeshData& data) {
    auto mesh = std::make_unique<Mesh>();
    if (!mesh->Upload(data)) {
        return nullptr;
    }
    Mesh* ptr = mesh.get();
    meshes_[name] = std::move(mesh);
    return ptr;
}

Mesh* ResourceManager::GetMesh(const std::string& name) {
    auto it = meshes_.find(name);
    return (it != meshes_.end()) ? it->second.get() : nullptr;
}

void ResourceManager::Clear() {
    meshes_.clear();
    shaders_.clear();
}

} // namespace dw
