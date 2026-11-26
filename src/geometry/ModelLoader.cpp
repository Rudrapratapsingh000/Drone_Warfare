#include "geometry/ModelLoader.hpp"
#include "core/Logger.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace dw {

namespace {
struct FaceTriple {
    int v = 0;
    int vt = 0;
    int vn = 0;
    bool operator==(const FaceTriple& o) const {
        return v == o.v && vt == o.vt && vn == o.vn;
    }
};

struct FaceTripleHash {
    size_t operator()(const FaceTriple& t) const {
        return (static_cast<size_t>(t.v) * 73856093u) ^
               (static_cast<size_t>(t.vt) * 19349663u) ^
               (static_cast<size_t>(t.vn) * 83492791u);
    }
};

FaceTriple ParseToken(const std::string& tok) {
    FaceTriple res;
    const size_t s1 = tok.find('/');
    if (s1 == std::string::npos) {
        res.v = std::atoi(tok.c_str());
        return res;
    }
    res.v = std::atoi(tok.substr(0, s1).c_str());
    const size_t s2 = tok.find('/', s1 + 1);
    if (s2 == std::string::npos) {
        res.vt = std::atoi(tok.substr(s1 + 1).c_str());
        return res;
    }
    if (s2 > s1 + 1) {
        res.vt = std::atoi(tok.substr(s1 + 1, s2 - s1 - 1).c_str());
    }
    if (s2 + 1 < tok.size()) {
        res.vn = std::atoi(tok.substr(s2 + 1).c_str());
    }
    return res;
}
} // namespace

bool ModelLoader::LoadOBJ(const std::string& path, ModelData& outModel) {
    std::ifstream f(path);
    if (!f.is_open()) {
        DW_LOG_ERROR("ModelLoader", "Failed to open OBJ: " + path);
        return false;
    }

    outModel = ModelData{};
    outModel.name = path;

    std::vector<glm::vec3> positions;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec3> normals;

    struct Bucket {
        std::string group;
        std::string material;
        MeshData mesh;
        std::unordered_map<FaceTriple, uint32_t, FaceTripleHash> dedup;
    };
    std::vector<Bucket> buckets;
    std::unordered_map<std::string, size_t> bucketLookup;

    std::string curGroup = "default";
    std::string curMat = "titanium_armor";

    auto getBucket = [&](const std::string& g, const std::string& m) -> Bucket& {
        const std::string key = g + "\n" + m;
        auto it = bucketLookup.find(key);
        if (it != bucketLookup.end()) return buckets[it->second];
        bucketLookup[key] = buckets.size();
        buckets.push_back(Bucket{g, m, MeshData{}, {}});
        return buckets.back();
    };

    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        if (cmd == "v") {
            glm::vec3 p(0.0f);
            iss >> p.x >> p.y >> p.z;
            positions.push_back(p);
        } else if (cmd == "vt") {
            glm::vec2 t(0.0f);
            iss >> t.x >> t.y;
            uvs.push_back(t);
        } else if (cmd == "vn") {
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            iss >> n.x >> n.y >> n.z;
            const float len = glm::length(n);
            normals.push_back((len > 1e-6f) ? (n / len) : glm::vec3(0, 1, 0));
        } else if (cmd == "o" || cmd == "g") {
            iss >> curGroup;
        } else if (cmd == "usemtl") {
            iss >> curMat;
        } else if (cmd == "f") {
            std::vector<FaceTriple> poly;
            std::string tok;
            while (iss >> tok) {
                poly.push_back(ParseToken(tok));
            }
            if (poly.size() < 3) continue;

            Bucket& b = getBucket(curGroup, curMat);
            auto emitVertex = [&](const FaceTriple& ft) -> uint32_t {
                auto it = b.dedup.find(ft);
                if (it != b.dedup.end()) return it->second;

                Vertex v;
                const int pi = (ft.v > 0) ? (ft.v - 1) : (static_cast<int>(positions.size()) + ft.v);
                if (pi >= 0 && pi < static_cast<int>(positions.size())) v.position = positions[static_cast<size_t>(pi)];

                if (ft.vt != 0) {
                    const int ti = (ft.vt > 0) ? (ft.vt - 1) : (static_cast<int>(uvs.size()) + ft.vt);
                    if (ti >= 0 && ti < static_cast<int>(uvs.size())) v.uv = uvs[static_cast<size_t>(ti)];
                }
                if (ft.vn != 0) {
                    const int ni = (ft.vn > 0) ? (ft.vn - 1) : (static_cast<int>(normals.size()) + ft.vn);
                    if (ni >= 0 && ni < static_cast<int>(normals.size())) v.normal = normals[static_cast<size_t>(ni)];
                }
                const uint32_t idx = static_cast<uint32_t>(b.mesh.vertices.size());
                b.mesh.vertices.push_back(v);
                b.dedup[ft] = idx;
                return idx;
            };

            const uint32_t i0 = emitVertex(poly[0]);
            for (size_t k = 1; k + 1 < poly.size(); ++k) {
                const uint32_t i1 = emitVertex(poly[k]);
                const uint32_t i2 = emitVertex(poly[k + 1]);
                b.mesh.indices.push_back(i0);
                b.mesh.indices.push_back(i1);
                b.mesh.indices.push_back(i2);
            }
        }
    }

    for (auto& b : buckets) {
        if (!b.mesh.IsValid()) continue;
        b.mesh.ComputeTangents();
        outModel.subMeshes.push_back(ModelSubMesh{b.group, b.material, std::move(b.mesh)});
    }

    DW_LOG_INFO("ModelLoader", "Loaded '" + path + "' (" + std::to_string(outModel.subMeshes.size()) + " submeshes)");
    return !outModel.subMeshes.empty();
}

} // namespace dw
