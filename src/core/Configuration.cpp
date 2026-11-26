#include "core/Configuration.hpp"
#include "core/Logger.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace dw {

using json = nlohmann::json;

namespace {

DroneClass ParseDroneClass(const std::string& s, DroneClass fallback) {
    if (s == "Phantom")  return DroneClass::Phantom;
    if (s == "Vanguard") return DroneClass::Vanguard;
    if (s == "Titan")    return DroneClass::Titan;
    return fallback;
}

AIDifficulty ParseDifficulty(const std::string& s, AIDifficulty fallback) {
    if (s == "Easy")   return AIDifficulty::Easy;
    if (s == "Normal") return AIDifficulty::Normal;
    if (s == "Hard")   return AIDifficulty::Hard;
    return fallback;
}

QualityLevel ParseQuality(const std::string& s, QualityLevel fallback) {
    if (s == "Low")    return QualityLevel::Low;
    if (s == "Medium") return QualityLevel::Medium;
    if (s == "High")   return QualityLevel::High;
    if (s == "Ultra")  return QualityLevel::Ultra;
    return fallback;
}

AntiAliasingMode ParseAntiAliasing(const std::string& s, AntiAliasingMode fallback) {
    if (s == "Off")                             return AntiAliasingMode::Off;
    if (s == "FXAA")                            return AntiAliasingMode::FXAA;
    if (s == "MSAA + FXAA" || s == "MSAA_FXAA") return AntiAliasingMode::MSAA_FXAA;
    return fallback;
}

bool ReadJsonFile(const std::string& path, json& out) {
    std::ifstream f(path);
    if (!f.is_open()) {
        return false;
    }
    try {
        f >> out;
        return true;
    } catch (const std::exception& e) {
        DW_LOG_WARN("Config", "Failed to parse JSON '" + path + "': " + e.what());
        return false;
    }
}

void ParseDroneEntry(const json& obj, DroneStats& stats) {
    if (!obj.is_object()) return;
    stats.role = obj.value("role", stats.role);
    stats.description = obj.value("description", stats.description);
    stats.maxHealth = obj.value("maxHealth", stats.maxHealth);
    stats.maxShield = obj.value("maxShield", stats.maxShield);
    stats.maxEnergy = obj.value("maxEnergy", stats.maxEnergy);
    stats.maxSpeed = obj.value("maxSpeed", stats.maxSpeed);
    stats.boostSpeed = obj.value("boostSpeed", stats.boostSpeed);
    stats.acceleration = obj.value("acceleration", stats.acceleration);
    stats.energyDamage = obj.value("energyDamage", stats.energyDamage);
    stats.collisionRadius = obj.value("collisionRadius", stats.collisionRadius);
    stats.boostEnergyPerSec = obj.value("boostEnergyPerSec", stats.boostEnergyPerSec);
}

void ParseWeaponEntry(const json& obj, WeaponStats& w) {
    if (!obj.is_object()) return;
    w.speed = obj.value("speed", w.speed);
    w.lifetime = obj.value("lifetime", w.lifetime);
    w.cooldown = obj.value("cooldown", w.cooldown);
    w.energyCost = obj.value("energyCost", w.energyCost);
    w.damageMultiplier = obj.value("damageMultiplier", w.damageMultiplier);
    w.radius = obj.value("radius", w.radius);
    w.splashRadius = obj.value("splashRadius", w.splashRadius);
}

void ParseAIProfile(const json& obj, AIDifficultyProfile& p) {
    if (!obj.is_object()) return;
    p.reactionDelay = obj.value("reactionDelay", p.reactionDelay);
    p.aimJitterDegrees = obj.value("aimJitterDegrees", p.aimJitterDegrees);
    p.fireIntervalMultiplier = obj.value("fireIntervalMultiplier", p.fireIntervalMultiplier);
    p.strafeIntensity = obj.value("strafeIntensity", p.strafeIntensity);
    p.evadeThreshold = obj.value("evadeThreshold", p.evadeThreshold);
    p.rechargeSeekThreshold = obj.value("rechargeSeekThreshold", p.rechargeSeekThreshold);
    p.abilityUsageChance = obj.value("abilityUsageChance", p.abilityUsageChance);
    p.detectionRange = obj.value("detectionRange", p.detectionRange);
}

} // namespace

GameConfig Configuration::CreateDefaults() {
    GameConfig cfg;

    // Drone classes
    cfg.droneClasses[0] = DroneStats{
        DroneClass::Phantom, "Phantom", "Scout",
        "High-speed interceptor built for flanking and rapid pursuit.",
        80.0f, 40.0f, 100.0f, 18.0f, 26.5f, 46.0f, 12.0f, 0.85f, 18.0f
    };
    cfg.droneClasses[1] = DroneStats{
        DroneClass::Vanguard, "Vanguard", "Balanced Assault",
        "Versatile tactical frame balancing armor, shields, and agility.",
        100.0f, 60.0f, 100.0f, 13.0f, 20.0f, 36.0f, 18.0f, 1.05f, 16.0f
    };
    cfg.droneClasses[2] = DroneStats{
        DroneClass::Titan, "Titan", "Heavy",
        "Reinforced armored gunship engineered to hold reactor lanes.",
        150.0f, 100.0f, 120.0f, 9.0f, 14.5f, 26.0f, 25.0f, 1.35f, 14.0f
    };

    // Weapons
    cfg.pulse = WeaponStats{62.0f, 1.6f, 0.17f, 6.5f, 1.0f, 0.18f, 0.0f};
    cfg.orb = WeaponStats{34.0f, 2.4f, 0.65f, 22.0f, 2.1f, 0.36f, 3.0f};

    // AI difficulty presets
    cfg.aiProfiles[0] = AIDifficultyProfile{0.45f, 6.5f, 1.55f, 0.45f, 0.25f, 0.22f, 0.25f, 42.0f};
    cfg.aiProfiles[1] = AIDifficultyProfile{0.22f, 2.9f, 1.15f, 0.80f, 0.35f, 0.35f, 0.60f, 52.0f};
    cfg.aiProfiles[2] = AIDifficultyProfile{0.09f, 1.1f, 1.00f, 1.15f, 0.45f, 0.45f, 0.90f, 62.0f};

    return cfg;
}

bool Configuration::LoadAll(const std::string& configDir, GameConfig& outConfig) const {
    outConfig = CreateDefaults();
    bool anyLoaded = false;

    json j;
    if (ReadJsonFile(configDir + "/game.json", j)) {
        anyLoaded = true;
        outConfig.title = j.value("title", outConfig.title);
        outConfig.subtitle = j.value("subtitle", outConfig.subtitle);
        outConfig.version = j.value("version", outConfig.version);
        if (j.contains("match") && j["match"].is_object()) {
            const auto& m = j["match"];
            outConfig.match.durationSeconds = m.value("durationSeconds", outConfig.match.durationSeconds);
            outConfig.match.scoreLimit = m.value("scoreLimit", outConfig.match.scoreLimit);
            outConfig.match.countdownSeconds = m.value("countdownSeconds", outConfig.match.countdownSeconds);
            outConfig.match.respawnDelaySeconds = m.value("respawnDelaySeconds", outConfig.match.respawnDelaySeconds);
            outConfig.match.spawnProtectionSeconds = m.value("spawnProtectionSeconds", outConfig.match.spawnProtectionSeconds);
            outConfig.match.friendlyFire = m.value("friendlyFire", outConfig.match.friendlyFire);
            outConfig.match.botOnlyMode = m.value("botOnlyMode", outConfig.match.botOnlyMode);
        }
        if (j.contains("combat") && j["combat"].is_object()) {
            const auto& c = j["combat"];
            if (c.contains("pulse")) ParseWeaponEntry(c["pulse"], outConfig.pulse);
            if (c.contains("orb"))   ParseWeaponEntry(c["orb"], outConfig.orb);
            if (c.contains("shieldAbility") && c["shieldAbility"].is_object()) {
                const auto& s = c["shieldAbility"];
                outConfig.shieldAbility.duration = s.value("duration", outConfig.shieldAbility.duration);
                outConfig.shieldAbility.cooldown = s.value("cooldown", outConfig.shieldAbility.cooldown);
                outConfig.shieldAbility.energyCost = s.value("energyCost", outConfig.shieldAbility.energyCost);
                outConfig.shieldAbility.damageMitigation = s.value("damageMitigation", outConfig.shieldAbility.damageMitigation);
                outConfig.shieldAbility.regenBoost = s.value("regenBoost", outConfig.shieldAbility.regenBoost);
            }
            if (c.contains("surgeAbility") && c["surgeAbility"].is_object()) {
                const auto& s = c["surgeAbility"];
                outConfig.surgeAbility.duration = s.value("duration", outConfig.surgeAbility.duration);
                outConfig.surgeAbility.cooldown = s.value("cooldown", outConfig.surgeAbility.cooldown);
                outConfig.surgeAbility.energyRestore = s.value("energyRestore", outConfig.surgeAbility.energyRestore);
                outConfig.surgeAbility.fireRateMultiplier = s.value("fireRateMultiplier", outConfig.surgeAbility.fireRateMultiplier);
                outConfig.surgeAbility.shockwaveRadius = s.value("shockwaveRadius", outConfig.surgeAbility.shockwaveRadius);
                outConfig.surgeAbility.shockwaveForce = s.value("shockwaveForce", outConfig.surgeAbility.shockwaveForce);
            }
            outConfig.energyRegenPerSecond = c.value("energyRegenPerSecond", outConfig.energyRegenPerSecond);
            outConfig.energyRegenDelay = c.value("energyRegenDelay", outConfig.energyRegenDelay);
            outConfig.shieldRegenPerSecond = c.value("shieldRegenPerSecond", outConfig.shieldRegenPerSecond);
            outConfig.shieldRegenDelay = c.value("shieldRegenDelay", outConfig.shieldRegenDelay);
        }
        if (j.contains("playerDefaults") && j["playerDefaults"].is_object()) {
            const auto& pd = j["playerDefaults"];
            outConfig.match.playerDrone = ParseDroneClass(pd.value("selectedDrone", "Vanguard"), outConfig.match.playerDrone);
            outConfig.match.difficulty = ParseDifficulty(pd.value("aiDifficulty", "Normal"), outConfig.match.difficulty);
        }
    }

    if (ReadJsonFile(configDir + "/drones.json", j) && j.contains("drones")) {
        anyLoaded = true;
        const auto& d = j["drones"];
        if (d.contains("Phantom"))  ParseDroneEntry(d["Phantom"], outConfig.droneClasses[0]);
        if (d.contains("Vanguard")) ParseDroneEntry(d["Vanguard"], outConfig.droneClasses[1]);
        if (d.contains("Titan"))    ParseDroneEntry(d["Titan"], outConfig.droneClasses[2]);
    }

    if (ReadJsonFile(configDir + "/ai.json", j)) {
        anyLoaded = true;
        if (j.contains("blueNames") && j["blueNames"].is_array()) {
            for (size_t i = 0; i < 3 && i < j["blueNames"].size(); ++i) {
                outConfig.blueBotNames[i] = j["blueNames"][i].get<std::string>();
            }
        }
        if (j.contains("redNames") && j["redNames"].is_array()) {
            for (size_t i = 0; i < 4 && i < j["redNames"].size(); ++i) {
                outConfig.redBotNames[i] = j["redNames"][i].get<std::string>();
            }
        }
        if (j.contains("blueClasses") && j["blueClasses"].is_array()) {
            for (size_t i = 0; i < 3 && i < j["blueClasses"].size(); ++i) {
                outConfig.blueBotClasses[i] = ParseDroneClass(j["blueClasses"][i].get<std::string>(), outConfig.blueBotClasses[i]);
            }
        }
        if (j.contains("redClasses") && j["redClasses"].is_array()) {
            for (size_t i = 0; i < 4 && i < j["redClasses"].size(); ++i) {
                outConfig.redBotClasses[i] = ParseDroneClass(j["redClasses"][i].get<std::string>(), outConfig.redBotClasses[i]);
            }
        }
        if (j.contains("difficulties") && j["difficulties"].is_object()) {
            const auto& diffs = j["difficulties"];
            if (diffs.contains("Easy"))   ParseAIProfile(diffs["Easy"], outConfig.aiProfiles[0]);
            if (diffs.contains("Normal")) ParseAIProfile(diffs["Normal"], outConfig.aiProfiles[1]);
            if (diffs.contains("Hard"))   ParseAIProfile(diffs["Hard"], outConfig.aiProfiles[2]);
        }
    }

    if (ReadJsonFile(configDir + "/graphics.json", j)) {
        anyLoaded = true;
        if (j.contains("window") && j["window"].is_object()) {
            const auto& w = j["window"];
            outConfig.graphics.width = std::clamp(w.value("width", outConfig.graphics.width), 800, 3840);
            outConfig.graphics.height = std::clamp(w.value("height", outConfig.graphics.height), 600, 2160);
            outConfig.graphics.fullscreen = w.value("fullscreen", outConfig.graphics.fullscreen);
            outConfig.graphics.vsync = w.value("vsync", outConfig.graphics.vsync);
        }
        if (j.contains("rendering") && j["rendering"].is_object()) {
            const auto& r = j["rendering"];
            outConfig.graphics.graphicsQuality = ParseQuality(r.value("graphicsQuality", "High"), outConfig.graphics.graphicsQuality);
            ApplyQualityPreset(outConfig.graphics, outConfig.graphics.graphicsQuality);
            outConfig.graphics.particleQuality = ParseQuality(r.value("particleQuality", "High"), outConfig.graphics.particleQuality);
            outConfig.graphics.antiAliasing = ParseAntiAliasing(r.value("antiAliasing", ToString(outConfig.graphics.antiAliasing)), outConfig.graphics.antiAliasing);
            outConfig.graphics.fovDegrees = std::clamp(r.value("fovDegrees", outConfig.graphics.fovDegrees), 55.0f, 110.0f);
            outConfig.graphics.boostFovDelta = r.value("boostFovDelta", outConfig.graphics.boostFovDelta);
            outConfig.graphics.precisionFovDegrees = r.value("precisionFovDegrees", outConfig.graphics.precisionFovDegrees);
            outConfig.graphics.shadowMapSize = r.value("shadowMapSize", outConfig.graphics.shadowMapSize);
            outConfig.graphics.enableShadows = r.value("enableShadows", outConfig.graphics.enableShadows);
            outConfig.graphics.enableBloom = r.value("enableBloom", outConfig.graphics.enableBloom);
            outConfig.graphics.enableAO = r.value("enableAO", outConfig.graphics.enableAO);
            outConfig.graphics.enableFog = r.value("enableFog", outConfig.graphics.enableFog);
            outConfig.graphics.cameraShake = r.value("cameraShake", outConfig.graphics.cameraShake);
            outConfig.graphics.fogDensity = r.value("fogDensity", outConfig.graphics.fogDensity);
        }
        if (j.contains("audio") && j["audio"].is_object()) {
            const auto& a = j["audio"];
            outConfig.audio.masterVolume = std::clamp(a.value("masterVolume", outConfig.audio.masterVolume), 0.0f, 1.0f);
            outConfig.audio.musicVolume = std::clamp(a.value("musicVolume", outConfig.audio.musicVolume), 0.0f, 1.0f);
            outConfig.audio.effectsVolume = std::clamp(a.value("effectsVolume", outConfig.audio.effectsVolume), 0.0f, 1.0f);
        }
    }

    if (ReadJsonFile(configDir + "/controls.json", j)) {
        anyLoaded = true;
        outConfig.controls.mouseSensitivity = std::clamp(j.value("mouseSensitivity", outConfig.controls.mouseSensitivity), 0.1f, 5.0f);
        outConfig.controls.precisionAimMultiplier = std::clamp(j.value("precisionAimMultiplier", outConfig.controls.precisionAimMultiplier), 0.1f, 1.0f);
        outConfig.controls.invertY = j.value("invertY", outConfig.controls.invertY);
    }

    LoadUserSettings(configDir + "/settings_user.json", outConfig);
    return anyLoaded;
}

bool Configuration::LoadUserSettings(const std::string& path, GameConfig& ioConfig) const {
    json j;
    if (!ReadJsonFile(path, j)) {
        return false;
    }
    ioConfig.graphics.width = std::clamp(j.value("width", ioConfig.graphics.width), 800, 3840);
    ioConfig.graphics.height = std::clamp(j.value("height", ioConfig.graphics.height), 600, 2160);
    ioConfig.graphics.fullscreen = j.value("fullscreen", ioConfig.graphics.fullscreen);
    ioConfig.graphics.graphicsQuality = ParseQuality(j.value("graphicsQuality", ToString(ioConfig.graphics.graphicsQuality)), ioConfig.graphics.graphicsQuality);
    ioConfig.graphics.particleQuality = ParseQuality(j.value("particleQuality", ToString(ioConfig.graphics.particleQuality)), ioConfig.graphics.particleQuality);
    ioConfig.graphics.fovDegrees = std::clamp(j.value("fovDegrees", ioConfig.graphics.fovDegrees), 55.0f, 110.0f);
    ApplyQualityPreset(ioConfig.graphics, ioConfig.graphics.graphicsQuality);
    ioConfig.graphics.antiAliasing = ParseAntiAliasing(j.value("antiAliasing", ToString(ioConfig.graphics.antiAliasing)), ioConfig.graphics.antiAliasing);
    ioConfig.graphics.enableShadows = j.value("enableShadows", ioConfig.graphics.enableShadows);
    ioConfig.graphics.enableBloom = j.value("enableBloom", ioConfig.graphics.enableBloom);
    ioConfig.graphics.enableAO = j.value("enableAO", ioConfig.graphics.enableAO);
    ioConfig.graphics.enableFog = j.value("enableFog", ioConfig.graphics.enableFog);
    ioConfig.graphics.cameraShake = j.value("cameraShake", ioConfig.graphics.cameraShake);

    ioConfig.controls.mouseSensitivity = std::clamp(j.value("mouseSensitivity", ioConfig.controls.mouseSensitivity), 0.1f, 5.0f);
    ioConfig.controls.invertY = j.value("invertY", ioConfig.controls.invertY);

    ioConfig.audio.masterVolume = std::clamp(j.value("masterVolume", ioConfig.audio.masterVolume), 0.0f, 1.0f);
    ioConfig.audio.musicVolume = std::clamp(j.value("musicVolume", ioConfig.audio.musicVolume), 0.0f, 1.0f);
    ioConfig.audio.effectsVolume = std::clamp(j.value("effectsVolume", ioConfig.audio.effectsVolume), 0.0f, 1.0f);

    ioConfig.match.difficulty = ParseDifficulty(j.value("aiDifficulty", ToString(ioConfig.match.difficulty)), ioConfig.match.difficulty);
    ioConfig.match.playerDrone = ParseDroneClass(j.value("selectedDrone", ToString(ioConfig.match.playerDrone)), ioConfig.match.playerDrone);
    ioConfig.match.durationSeconds = std::clamp(j.value("matchDuration", ioConfig.match.durationSeconds), 60.0f, 1800.0f);
    ioConfig.match.scoreLimit = std::clamp(j.value("scoreLimit", ioConfig.match.scoreLimit), 5, 100);
    return true;
}

bool Configuration::SaveUserSettings(const std::string& path, const GameConfig& config) const {
    try {
        const auto parent = std::filesystem::path(path).parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent);
        }
        json j{
            {"width", config.graphics.width},
            {"height", config.graphics.height},
            {"fullscreen", config.graphics.fullscreen},
            {"graphicsQuality", ToString(config.graphics.graphicsQuality)},
            {"particleQuality", ToString(config.graphics.particleQuality)},
            {"antiAliasing", ToString(config.graphics.antiAliasing)},
            {"enableShadows", config.graphics.enableShadows},
            {"enableBloom", config.graphics.enableBloom},
            {"enableAO", config.graphics.enableAO},
            {"enableFog", config.graphics.enableFog},
            {"cameraShake", config.graphics.cameraShake},
            {"fovDegrees", config.graphics.fovDegrees},
            {"mouseSensitivity", config.controls.mouseSensitivity},
            {"invertY", config.controls.invertY},
            {"masterVolume", config.audio.masterVolume},
            {"musicVolume", config.audio.musicVolume},
            {"effectsVolume", config.audio.effectsVolume},
            {"aiDifficulty", ToString(config.match.difficulty)},
            {"selectedDrone", ToString(config.match.playerDrone)},
            {"matchDuration", config.match.durationSeconds},
            {"scoreLimit", config.match.scoreLimit}
        };
        std::ofstream f(path, std::ios::out | std::ios::trunc);
        if (!f.is_open()) return false;
        f << j.dump(2) << '\n';
        return true;
    } catch (const std::exception& e) {
        DW_LOG_ERROR("Config", std::string("Failed to save settings: ") + e.what());
        return false;
    }
}

bool Configuration::LoadCareerStats(const std::string& path, CareerStats& outStats) const {
    outStats = CareerStats{};
    json j;
    if (!ReadJsonFile(path, j)) {
        return false;
    }
    outStats.totalMatches = std::max(0, j.value("totalMatches", 0));
    outStats.wins = std::max(0, j.value("wins", 0));
    outStats.losses = std::max(0, j.value("losses", 0));
    outStats.draws = std::max(0, j.value("draws", 0));
    outStats.totalEliminations = std::max(0, j.value("totalEliminations", 0));
    outStats.totalDeaths = std::max(0, j.value("totalDeaths", 0));
    outStats.totalAssists = std::max(0, j.value("totalAssists", 0));
    outStats.totalShotsFired = std::max(0, j.value("totalShotsFired", 0));
    outStats.totalShotsHit = std::max(0, j.value("totalShotsHit", 0));
    outStats.bestMatchEliminations = std::max(0, j.value("bestMatchEliminations", 0));
    outStats.bestMatchScore = std::max(0, j.value("bestMatchScore", 0));
    return true;
}

bool Configuration::SaveCareerStats(const std::string& path, const CareerStats& stats) const {
    try {
        const auto parent = std::filesystem::path(path).parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent);
        }
        json j{
            {"totalMatches", stats.totalMatches},
            {"wins", stats.wins},
            {"losses", stats.losses},
            {"draws", stats.draws},
            {"totalEliminations", stats.totalEliminations},
            {"totalDeaths", stats.totalDeaths},
            {"totalAssists", stats.totalAssists},
            {"totalShotsFired", stats.totalShotsFired},
            {"totalShotsHit", stats.totalShotsHit},
            {"bestMatchEliminations", stats.bestMatchEliminations},
            {"bestMatchScore", stats.bestMatchScore}
        };
        std::ofstream f(path, std::ios::out | std::ios::trunc);
        if (!f.is_open()) return false;
        f << j.dump(2) << '\n';
        return true;
    } catch (const std::exception& e) {
        DW_LOG_ERROR("Config", std::string("Failed to save career stats: ") + e.what());
        return false;
    }
}

void Configuration::ApplyQualityPreset(GraphicsSettings& graphics, QualityLevel level) {
    graphics.graphicsQuality = level;
    switch (level) {
        case QualityLevel::Low:
            graphics.enableShadows = false;
            graphics.enableBloom = false;
            graphics.enableAO = false;
            graphics.shadowMapSize = 1024;
            graphics.antiAliasing = AntiAliasingMode::Off;
            break;
        case QualityLevel::Medium:
            graphics.enableShadows = true;
            graphics.enableBloom = false;
            graphics.enableAO = false;
            graphics.shadowMapSize = 1024;
            graphics.antiAliasing = AntiAliasingMode::FXAA;
            break;
        case QualityLevel::High:
            graphics.enableShadows = true;
            graphics.enableBloom = true;
            graphics.enableAO = true;
            graphics.shadowMapSize = 2048;
            graphics.antiAliasing = AntiAliasingMode::FXAA;
            break;
        case QualityLevel::Ultra:
            graphics.enableShadows = true;
            graphics.enableBloom = true;
            graphics.enableAO = true;
            graphics.shadowMapSize = 2048;
            graphics.antiAliasing = AntiAliasingMode::MSAA_FXAA;
            break;
    }
}

} // namespace dw
