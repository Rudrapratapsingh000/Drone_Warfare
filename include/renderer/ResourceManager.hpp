#pragma once

#include "geometry/MeshData.hpp"
#include "geometry/ModelLoader.hpp"
#include "renderer/Mesh.hpp"
#include "renderer/Shader.hpp"
#include "renderer/Texture.hpp"

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace dw {

struct PBRMaterialSet {
    Texture2D* albedo = nullptr;
    Texture2D* normal = nullptr;
    Texture2D* orm = nullptr;       // R = AO, G = Roughness, B = Metallic
    Texture2D* emissive = nullptr;
};

struct ModelGPU {
    std::string name;
    struct SubMesh {
        Mesh* mesh = nullptr;
        std::string group;
        std::string material;
        glm::vec3 boundsMin{0.0f};
        glm::vec3 boundsMax{0.0f};
    };
    std::vector<SubMesh> subMeshes;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};
};

class ResourceManager {
public:
    Shader* LoadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath);
    Shader* GetShader(const std::string& name);

    Mesh* UploadMesh(const std::string& name, const MeshData& data);
    Mesh* GetMesh(const std::string& name);

    Texture2D* LoadTexture(const std::string& name, const std::string& path, bool srgb = false, bool repeat = true);
    Texture2D* GetTexture(const std::string& name);

    bool LoadPBRMaterialSet(const std::string& name, const std::string& dir, bool repeat = true);
    void LoadAllPBRMaterials(const std::string& pbrRootDir);
    const PBRMaterialSet* GetPBRMaterialSet(const std::string& name) const;

    const ModelGPU* LoadModel(const std::string& name, const std::string& objPath);
    const ModelGPU* GetModel(const std::string& name) const;

    void InitFallbacks();
    Texture2D* FallbackWhite() const { return fallbackWhite_; }
    Texture2D* FallbackNormal() const { return fallbackNormal_; }
    Texture2D* FallbackORM() const { return fallbackOrm_; }
    Texture2D* FallbackBlack() const { return fallbackBlack_; }
    Cubemap* EnvCubemap() const { return envCubemap_.get(); }

    void Clear();

private:
    std::unordered_map<std::string, std::unique_ptr<Shader>> shaders_;
    std::unordered_map<std::string, std::unique_ptr<Mesh>> meshes_;
    std::unordered_map<std::string, std::unique_ptr<Texture2D>> textures_;
    std::unordered_map<std::string, PBRMaterialSet> pbrSets_;
    std::unordered_map<std::string, ModelGPU> models_;

    Texture2D* fallbackWhite_ = nullptr;
    Texture2D* fallbackNormal_ = nullptr;
    Texture2D* fallbackOrm_ = nullptr;
    Texture2D* fallbackBlack_ = nullptr;
    std::unique_ptr<Cubemap> envCubemap_;
};

} // namespace dw
