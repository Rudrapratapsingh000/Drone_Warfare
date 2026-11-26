#pragma once

#include "geometry/MeshData.hpp"
#include <string>
#include <vector>

namespace dw {

struct ModelSubMesh {
    std::string groupName;
    std::string materialName;
    MeshData mesh;
};

struct ModelData {
    std::string name;
    std::vector<ModelSubMesh> subMeshes;
    bool IsValid() const { return !subMeshes.empty(); }
};

class ModelLoader {
public:
    static bool LoadOBJ(const std::string& path, ModelData& outModel);
};

} // namespace dw
