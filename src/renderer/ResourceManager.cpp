#include "renderer/ResourceManager.hpp"
#include "core/Logger.hpp"

#include <filesystem>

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

void ResourceManager::InitFallbacks() {
    if (fallbackWhite_) return;

    auto mkSolid = [&](const std::string& key, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
        auto tex = std::make_unique<Texture2D>();
        tex->CreateSolidRGBA(r, g, b, a);
        Texture2D* ptr = tex.get();
        textures_[key] = std::move(tex);
        return ptr;
    };

    fallbackWhite_  = mkSolid("__fallback_white",  255, 255, 255, 255);
    fallbackNormal_ = mkSolid("__fallback_normal", 128, 128, 255, 255);
    fallbackOrm_    = mkSolid("__fallback_orm",    255, 110, 180, 255); // AO=1, Rough=0.43, Metal=0.71
    fallbackBlack_  = mkSolid("__fallback_black",  0,   0,   0,   255);

    envCubemap_ = std::make_unique<Cubemap>();
    envCubemap_->CreateProceduralEnvironment(128);
}

Texture2D* ResourceManager::LoadTexture(const std::string& name, const std::string& path, bool srgb, bool repeat) {
    auto it = textures_.find(name);
    if (it != textures_.end()) {
        return it->second.get();
    }
    auto tex = std::make_unique<Texture2D>();
    if (!tex->LoadFromFile(path, srgb, repeat)) {
        return nullptr;
    }
    Texture2D* ptr = tex.get();
    textures_[name] = std::move(tex);
    return ptr;
}

Texture2D* ResourceManager::GetTexture(const std::string& name) {
    auto it = textures_.find(name);
    return (it != textures_.end()) ? it->second.get() : nullptr;
}

bool ResourceManager::LoadPBRMaterialSet(const std::string& name, const std::string& dir, bool repeat) {
    InitFallbacks();
    namespace fs = std::filesystem;
    if (!fs::exists(dir)) {
        return false;
    }

    PBRMaterialSet set;
    set.albedo = LoadTexture(name + "/albedo", dir + "/albedo.png", true, repeat);
    if (!set.albedo) set.albedo = fallbackWhite_;

    set.normal = LoadTexture(name + "/normal", dir + "/normal.png", false, repeat);
    if (!set.normal) set.normal = fallbackNormal_;

    const std::string ormKey = name + "/orm";
    if (auto existingOrm = GetTexture(ormKey)) {
        set.orm = existingOrm;
    } else {
        auto ormTex = std::make_unique<Texture2D>();
        if (ormTex->CreatePackedORM(dir + "/ao.png", dir + "/roughness.png", dir + "/metallic.png", repeat)) {
            set.orm = ormTex.get();
            textures_[ormKey] = std::move(ormTex);
        } else {
            set.orm = fallbackOrm_;
        }
    }

    if (fs::exists(dir + "/emissive.png")) {
        set.emissive = LoadTexture(name + "/emissive", dir + "/emissive.png", true, repeat);
    }
    if (!set.emissive) set.emissive = fallbackBlack_;

    pbrSets_[name] = set;
    return true;
}

void ResourceManager::LoadAllPBRMaterials(const std::string& pbrRootDir) {
    InitFallbacks();
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::exists(pbrRootDir, ec)) {
        DW_LOG_WARN("ResourceManager", "PBR root directory not found: " + pbrRootDir);
        return;
    }
    int count = 0;
    for (const auto& entry : fs::directory_iterator(pbrRootDir, ec)) {
        if (!entry.is_directory(ec)) continue;
        const std::string matName = entry.path().filename().string();
        const bool repeat = (matName.rfind("team_banner", 0) != 0 && matName != "control_panel");
        if (LoadPBRMaterialSet(matName, entry.path().string(), repeat)) {
            ++count;
        }
    }
    DW_LOG_INFO("ResourceManager", "Loaded " + std::to_string(count) + " PBR material sets from " + pbrRootDir);
}

const PBRMaterialSet* ResourceManager::GetPBRMaterialSet(const std::string& name) const {
    auto it = pbrSets_.find(name);
    return (it != pbrSets_.end()) ? &it->second : nullptr;
}

const ModelGPU* ResourceManager::LoadModel(const std::string& name, const std::string& objPath) {
    auto existing = models_.find(name);
    if (existing != models_.end()) {
        return &existing->second;
    }
    ModelData data;
    if (!ModelLoader::LoadOBJ(objPath, data)) {
        return nullptr;
    }
    ModelGPU gpu;
    gpu.name = name;
    glm::vec3 overallMin(1e9f);
    glm::vec3 overallMax(-1e9f);
    for (size_t i = 0; i < data.subMeshes.size(); ++i) {
        const auto& sm = data.subMeshes[i];
        const std::string key = "__model::" + name + "::" + sm.groupName + "::" + sm.materialName + "#" + std::to_string(i);
        Mesh* m = UploadMesh(key, sm.mesh);
        if (!m) continue;
        glm::vec3 bMin(1e9f);
        glm::vec3 bMax(-1e9f);
        for (const auto& v : sm.mesh.vertices) {
            bMin = glm::min(bMin, v.position);
            bMax = glm::max(bMax, v.position);
        }
        overallMin = glm::min(overallMin, bMin);
        overallMax = glm::max(overallMax, bMax);
        gpu.subMeshes.push_back(ModelGPU::SubMesh{m, sm.groupName, sm.materialName, bMin, bMax});
    }
    if (!gpu.subMeshes.empty()) {
        gpu.boundsMin = overallMin;
        gpu.boundsMax = overallMax;
    }
    auto [it, inserted] = models_.emplace(name, std::move(gpu));
    DW_LOG_INFO("ResourceManager", "Loaded model '" + name + "' (" + std::to_string(it->second.subMeshes.size()) + " submeshes)");
    return &it->second;
}

const ModelGPU* ResourceManager::GetModel(const std::string& name) const {
    auto it = models_.find(name);
    return (it != models_.end()) ? &it->second : nullptr;
}

void ResourceManager::Clear() {
    models_.clear();
    pbrSets_.clear();
    textures_.clear();
    envCubemap_.reset();
    meshes_.clear();
    shaders_.clear();
    fallbackWhite_ = nullptr;
    fallbackNormal_ = nullptr;
    fallbackOrm_ = nullptr;
    fallbackBlack_ = nullptr;
}

} // namespace dw
