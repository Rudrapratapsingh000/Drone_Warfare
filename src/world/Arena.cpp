#include "world/Arena.hpp"
#include "core/Logger.hpp"

#include <nlohmann/json.hpp>
#include <fstream>

namespace dw {

using json = nlohmann::json;

bool Arena::LoadFromJson(const std::string& path) {
    LoadDefaultNeonFoundry();
    std::ifstream f(path);
    if (!f.is_open()) {
        DW_LOG_WARN("Arena", "Could not open '" + path + "', using built-in Neon Foundry layout.");
        return false;
    }

    try {
        json j;
        f >> j;
        name_ = j.value("name", name_);

        if (j.contains("bounds") && j["bounds"].is_object()) {
            const auto& b = j["bounds"];
            bounds_.min = {b.value("minX", -40.0f), b.value("minY", 0.6f), b.value("minZ", -30.0f)};
            bounds_.max = {b.value("maxX",  40.0f), b.value("maxY", 12.0f), b.value("maxZ",  30.0f)};
        }

        if (j.contains("reactor") && j["reactor"].is_object()) {
            const auto& r = j["reactor"];
            if (r.contains("position") && r["position"].size() == 3) {
                reactorPos_ = {r["position"][0], r["position"][1], r["position"][2]};
            }
            reactorRadius_ = r.value("radius", reactorRadius_);
            reactorHeight_ = r.value("height", reactorHeight_);
            reactorCoreRadius_ = r.value("coreRadius", reactorCoreRadius_);
        }

        if (j.contains("blueSpawns") && j["blueSpawns"].is_array() && !j["blueSpawns"].empty()) {
            blueSpawns_.clear();
            for (const auto& s : j["blueSpawns"]) {
                if (s.is_array() && s.size() == 3) {
                    blueSpawns_.push_back({s[0], s[1], s[2]});
                }
            }
        }
        if (j.contains("redSpawns") && j["redSpawns"].is_array() && !j["redSpawns"].empty()) {
            redSpawns_.clear();
            for (const auto& s : j["redSpawns"]) {
                if (s.is_array() && s.size() == 3) {
                    redSpawns_.push_back({s[0], s[1], s[2]});
                }
            }
        }

        if (j.contains("rechargeStations") && j["rechargeStations"].is_array()) {
            rechargeStations_.clear();
            for (const auto& rs : j["rechargeStations"]) {
                RechargeStation st;
                st.id = rs.value("id", "RECHARGE");
                if (rs.contains("position") && rs["position"].size() == 3) {
                    st.position = {rs["position"][0], rs["position"][1], rs["position"][2]};
                }
                st.radius = rs.value("radius", 3.6f);
                st.energyPerSec = rs.value("energyPerSec", 26.0f);
                st.shieldPerSec = rs.value("shieldPerSec", 7.0f);
                rechargeStations_.push_back(st);
            }
        }

        if (j.contains("boxes") && j["boxes"].is_array()) {
            boxes_.clear();
            for (const auto& bx : j["boxes"]) {
                const glm::vec3 c{bx["center"][0], bx["center"][1], bx["center"][2]};
                const glm::vec3 h{bx["halfExtents"][0], bx["halfExtents"][1], bx["halfExtents"][2]};
                boxes_.push_back({c - h, c + h, bx.value("tag", "barrier")});
            }
        }

        if (j.contains("cylinders") && j["cylinders"].is_array()) {
            cylinders_.clear();
            for (const auto& cy : j["cylinders"]) {
                CylinderObstacle obs;
                obs.baseCenter = {cy["position"][0], cy["position"][1], cy["position"][2]};
                obs.radius = cy.value("radius", 1.25f);
                obs.height = cy.value("height", 12.5f);
                obs.tag = cy.value("tag", "pillar");
                cylinders_.push_back(obs);
            }
        }

        GenerateVisualProps();
        DW_LOG_INFO("Arena", "Loaded arena '" + name_ + "' with " +
                             std::to_string(boxes_.size()) + " boxes and " +
                             std::to_string(cylinders_.size()) + " cylinders.");
        return true;
    } catch (const std::exception& e) {
        DW_LOG_WARN("Arena", std::string("JSON parse error, using default Neon Foundry: ") + e.what());
        LoadDefaultNeonFoundry();
        return false;
    }
}

void Arena::LoadDefaultNeonFoundry() {
    name_ = "NEON FOUNDRY";
    bounds_.min = {-40.0f, 0.6f, -30.0f};
    bounds_.max = { 40.0f, 12.0f, 30.0f};
    reactorPos_ = {0.0f, 0.0f, 0.0f};
    reactorRadius_ = 3.4f;
    reactorHeight_ = 12.5f;
    reactorCoreRadius_ = 1.15f;

    blueSpawns_ = {{-34.0f, 2.2f, -9.0f}, {-34.0f, 2.2f, -3.0f}, {-34.0f, 2.2f, 3.0f}, {-34.0f, 2.2f, 9.0f}};
    redSpawns_  = {{ 34.0f, 2.2f, -9.0f}, { 34.0f, 2.2f, -3.0f}, { 34.0f, 2.2f, 3.0f}, { 34.0f, 2.2f, 9.0f}};

    rechargeStations_ = {
        {"NORTH_PAD", {0.0f, 4.0f, -24.5f}, 3.6f, 26.0f, 7.0f},
        {"SOUTH_PAD", {0.0f, 4.0f,  24.5f}, 3.6f, 26.0f, 7.0f}
    };

    boxes_.clear();
    auto addBox = [&](const glm::vec3& c, const glm::vec3& h, const std::string& tag) {
        boxes_.push_back({c - h, c + h, tag});
    };
    addBox({  0.0f, 2.0f, -24.5f}, {17.0f, 2.0f, 4.5f}, "platform");
    addBox({  0.0f, 2.0f,  24.5f}, {17.0f, 2.0f, 4.5f}, "platform");
    addBox({-18.5f, 1.5f, -14.0f}, { 2.8f, 1.5f, 1.1f}, "barrier");
    addBox({-18.5f, 1.5f,  14.0f}, { 2.8f, 1.5f, 1.1f}, "barrier");
    addBox({ 18.5f, 1.5f, -14.0f}, { 2.8f, 1.5f, 1.1f}, "barrier");
    addBox({ 18.5f, 1.5f,  14.0f}, { 2.8f, 1.5f, 1.1f}, "barrier");
    addBox({-14.0f, 1.8f,   0.0f}, { 1.3f, 1.8f, 4.2f}, "barrier");
    addBox({ 14.0f, 1.8f,   0.0f}, { 1.3f, 1.8f, 4.2f}, "barrier");
    addBox({-26.5f, 1.2f,  -7.5f}, { 1.4f, 1.2f, 1.4f}, "crate");
    addBox({-26.5f, 1.2f,   7.5f}, { 1.4f, 1.2f, 1.4f}, "crate");
    addBox({ 26.5f, 1.2f,  -7.5f}, { 1.4f, 1.2f, 1.4f}, "crate");
    addBox({ 26.5f, 1.2f,   7.5f}, { 1.4f, 1.2f, 1.4f}, "crate");
    addBox({ -7.5f, 5.1f, -24.5f}, { 1.2f, 1.1f, 1.2f}, "crate");
    addBox({  7.5f, 5.1f, -24.5f}, { 1.2f, 1.1f, 1.2f}, "crate");
    addBox({ -7.5f, 5.1f,  24.5f}, { 1.2f, 1.1f, 1.2f}, "crate");
    addBox({  7.5f, 5.1f,  24.5f}, { 1.2f, 1.1f, 1.2f}, "crate");
    addBox({  0.0f, 11.4f, -15.0f}, {39.5f, 0.55f, 0.55f}, "pipe");
    addBox({  0.0f, 11.4f,  15.0f}, {39.5f, 0.55f, 0.55f}, "pipe");

    cylinders_ = {
        {reactorPos_, reactorRadius_, reactorHeight_, "reactor"},
        {{-10.0f, 0.0f, -13.0f}, 1.25f, 12.5f, "pillar"},
        {{ 10.0f, 0.0f, -13.0f}, 1.25f, 12.5f, "pillar"},
        {{-10.0f, 0.0f,  13.0f}, 1.25f, 12.5f, "pillar"},
        {{ 10.0f, 0.0f,  13.0f}, 1.25f, 12.5f, "pillar"}
    };

    GenerateVisualProps();
}

void Arena::GenerateVisualProps() {
    decorativeProps_.clear();

    const glm::vec3 wallMetal(0.11f, 0.16f, 0.24f);
    const glm::vec3 darkTrim(0.08f, 0.11f, 0.18f);
    decorativeProps_.push_back({{-41.2f, 6.2f,   0.0f}, {1.2f, 6.4f, 31.5f}, wallMetal, {}, 0.0f, true});
    decorativeProps_.push_back({{ 41.2f, 6.2f,   0.0f}, {1.2f, 6.4f, 31.5f}, wallMetal, {}, 0.0f, true});
    decorativeProps_.push_back({{  0.0f, 6.2f, -31.2f}, {41.5f, 6.4f, 1.2f}, wallMetal, {}, 0.0f, true});
    decorativeProps_.push_back({{  0.0f, 6.2f,  31.2f}, {41.5f, 6.4f, 1.2f}, wallMetal, {}, 0.0f, true});

    for (float x = -30.0f; x <= 30.0f; x += 15.0f) {
        decorativeProps_.push_back({{x, 12.6f, 0.0f}, {0.65f, 0.65f, 30.0f}, darkTrim, {}, 0.0f, false});
    }

    for (float z = -22.0f; z <= 22.0f; z += 11.0f) {
        decorativeProps_.push_back({{-39.7f, 4.5f, z}, {0.35f, 1.6f, 2.2f}, darkTrim, {}, 0.0f, false});
        decorativeProps_.push_back({{ 39.7f, 4.5f, z}, {0.35f, 1.6f, 2.2f}, darkTrim, {}, 0.0f, false});
    }

    decorativeProps_.push_back({{-39.8f, 6.8f, 0.0f}, {0.22f, 0.28f, 14.0f}, Palette::ElectricCyan, Palette::ElectricCyan, 1.9f, false});
    decorativeProps_.push_back({{ 39.8f, 6.8f, 0.0f}, {0.22f, 0.28f, 14.0f}, Palette::EnemyCrimson, Palette::EnemyCrimson, 1.9f, false});
    decorativeProps_.push_back({{  0.0f, 0.08f, -15.0f}, {26.0f, 0.06f, 0.14f}, Palette::ElectricCyan, Palette::ElectricCyan, 1.3f, false});
    decorativeProps_.push_back({{  0.0f, 0.08f,  15.0f}, {26.0f, 0.06f, 0.14f}, Palette::ElectricCyan, Palette::ElectricCyan, 1.3f, false});
    decorativeProps_.push_back({{-29.0f, 0.08f,   0.0f}, {0.18f, 0.06f, 13.0f}, Palette::ElectricCyan, Palette::ElectricCyan, 1.6f, false});
    decorativeProps_.push_back({{ 29.0f, 0.08f,   0.0f}, {0.18f, 0.06f, 13.0f}, Palette::EnemyCrimson, Palette::EnemyCrimson, 1.6f, false});
    decorativeProps_.push_back({{0.0f, 8.2f, -29.85f}, {36.0f, 0.14f, 0.15f}, Palette::EnergyViolet, Palette::EnergyViolet, 1.5f, false});
    decorativeProps_.push_back({{0.0f, 8.2f,  29.85f}, {36.0f, 0.14f, 0.15f}, Palette::EnergyViolet, Palette::EnergyViolet, 1.5f, false});
}

glm::vec3 Arena::GetSpawnPoint(Team team, size_t index) const {
    const auto& list = (team == Team::Blue) ? blueSpawns_ : redSpawns_;
    if (list.empty()) {
        return (team == Team::Blue) ? glm::vec3(-34.0f, 2.2f, 0.0f) : glm::vec3(34.0f, 2.2f, 0.0f);
    }
    return list[index % list.size()];
}

} // namespace dw
