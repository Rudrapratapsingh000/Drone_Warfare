#pragma once

#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace dw {

enum class Team : uint8_t {
    Blue = 0,
    Red  = 1
};

enum class DroneClass : uint8_t {
    Phantom  = 0,
    Vanguard = 1,
    Titan    = 2
};

enum class EmitterType : uint8_t {
    Pulse      = 0,
    ChargedOrb = 1
};

enum class AIDifficulty : uint8_t {
    Easy   = 0,
    Normal = 1,
    Hard   = 2
};

enum class QualityLevel : uint8_t {
    Low    = 0,
    Medium = 1,
    High   = 2,
    Ultra  = 3
};

enum class AntiAliasingMode : uint8_t {
    Off       = 0,
    FXAA      = 1,
    MSAA_FXAA = 2
};

enum class CameraMode : uint8_t {
    ThirdPerson = 0,
    FirstPerson = 1
};

enum class GameState : uint8_t {
    Splash = 0,
    MainMenu,
    Hangar,
    MatchConfiguration,
    Loading,
    Countdown,
    Playing,
    Paused,
    Results,
    Settings,
    Statistics,
    Exit
};

namespace Palette {
    inline constexpr glm::vec3 VoidBlack      {0.031f, 0.055f, 0.098f}; // #080E19
    inline constexpr glm::vec3 MetallicSteel  {0.149f, 0.208f, 0.282f}; // #263548
    inline constexpr glm::vec3 ElectricCyan   {0.000f, 0.851f, 1.000f}; // #00D9FF
    inline constexpr glm::vec3 EnemyCrimson   {1.000f, 0.212f, 0.365f}; // #FF365D
    inline constexpr glm::vec3 EnergyViolet   {0.596f, 0.357f, 1.000f}; // #985BFF
    inline constexpr glm::vec3 WarningAmber   {1.000f, 0.690f, 0.125f}; // #FFB020
    inline constexpr glm::vec3 InterfaceWhite {0.902f, 0.965f, 1.000f}; // #E6F6FF
    inline constexpr glm::vec3 RecoveryGreen  {0.290f, 0.871f, 0.502f}; // #4ADE80
}

struct DroneStats {
    DroneClass droneClass = DroneClass::Vanguard;
    std::string name = "Vanguard";
    std::string role = "Balanced Assault";
    std::string description;
    float maxHealth = 100.0f;
    float maxShield = 60.0f;
    float maxEnergy = 100.0f;
    float maxSpeed = 13.0f;
    float boostSpeed = 20.0f;
    float acceleration = 36.0f;
    float energyDamage = 18.0f;
    float collisionRadius = 1.05f;
    float boostEnergyPerSec = 16.0f;
};

struct WeaponStats {
    float speed = 62.0f;
    float lifetime = 1.6f;
    float cooldown = 0.17f;
    float energyCost = 6.5f;
    float damageMultiplier = 1.0f;
    float radius = 0.18f;
    float splashRadius = 0.0f;
};

struct ShieldAbilityConfig {
    float duration = 3.5f;
    float cooldown = 10.0f;
    float energyCost = 25.0f;
    float damageMitigation = 0.70f;
    float regenBoost = 12.0f;
};

struct SurgeAbilityConfig {
    float duration = 4.0f;
    float cooldown = 12.0f;
    float energyRestore = 35.0f;
    float fireRateMultiplier = 1.45f;
    float shockwaveRadius = 7.5f;
    float shockwaveForce = 18.0f;
};

struct AIDifficultyProfile {
    float reactionDelay = 0.22f;
    float aimJitterDegrees = 2.9f;
    float fireIntervalMultiplier = 1.15f;
    float strafeIntensity = 0.80f;
    float evadeThreshold = 0.35f;
    float rechargeSeekThreshold = 0.35f;
    float abilityUsageChance = 0.60f;
    float detectionRange = 52.0f;
};

struct MatchConfig {
    float durationSeconds = 300.0f;
    int scoreLimit = 25;
    float countdownSeconds = 3.0f;
    float respawnDelaySeconds = 3.0f;
    float spawnProtectionSeconds = 2.0f;
    bool friendlyFire = false;
    bool botOnlyMode = false;
    AIDifficulty difficulty = AIDifficulty::Normal;
    DroneClass playerDrone = DroneClass::Vanguard;
};

struct GraphicsSettings {
    int width = 1280;
    int height = 720;
    bool fullscreen = false;
    bool vsync = true;
    QualityLevel graphicsQuality = QualityLevel::High;
    QualityLevel particleQuality = QualityLevel::High;
    AntiAliasingMode antiAliasing = AntiAliasingMode::FXAA;
    float fovDegrees = 75.0f;
    float boostFovDelta = 8.0f;
    float precisionFovDegrees = 50.0f;
    int shadowMapSize = 2048;
    bool enableShadows = true;
    bool enableBloom = true;
    bool enableAO = true;
    bool enableFog = true;
    bool cameraShake = true;
    float fogDensity = 0.0105f;
};

struct AudioSettings {
    float masterVolume = 0.80f;
    float musicVolume = 0.55f;
    float effectsVolume = 0.85f;
};

struct ControlSettings {
    float mouseSensitivity = 1.0f;
    float precisionAimMultiplier = 0.45f;
    bool invertY = false;
};

struct CareerStats {
    int totalMatches = 0;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    int totalEliminations = 0;
    int totalDeaths = 0;
    int totalAssists = 0;
    int totalShotsFired = 0;
    int totalShotsHit = 0;
    int bestMatchEliminations = 0;
    int bestMatchScore = 0;
};

struct GameConfig {
    std::string title = "DRONE WARFARE";
    std::string subtitle = "BATTLE FOR THE CORE";
    std::string version = "1.0.0";

    MatchConfig match;
    WeaponStats pulse;
    WeaponStats orb;
    ShieldAbilityConfig shieldAbility;
    SurgeAbilityConfig surgeAbility;

    float energyRegenPerSecond = 15.0f;
    float energyRegenDelay = 0.55f;
    float shieldRegenPerSecond = 10.0f;
    float shieldRegenDelay = 3.5f;

    std::array<DroneStats, 3> droneClasses;
    std::array<AIDifficultyProfile, 3> aiProfiles;
    std::array<std::string, 3> blueBotNames{"ECHO-01", "NOVA-02", "AXIS-03"};
    std::array<std::string, 4> redBotNames{"RAVEN-01", "VIPER-02", "SPECTRE-03", "OMEGA-04"};
    std::array<DroneClass, 3> blueBotClasses{DroneClass::Phantom, DroneClass::Vanguard, DroneClass::Titan};
    std::array<DroneClass, 4> redBotClasses{DroneClass::Phantom, DroneClass::Vanguard, DroneClass::Phantom, DroneClass::Titan};

    GraphicsSettings graphics;
    AudioSettings audio;
    ControlSettings controls;
};

inline const char* ToString(DroneClass c) {
    switch (c) {
        case DroneClass::Phantom:  return "Phantom";
        case DroneClass::Vanguard: return "Vanguard";
        case DroneClass::Titan:    return "Titan";
    }
    return "Vanguard";
}

inline const char* ToString(AIDifficulty d) {
    switch (d) {
        case AIDifficulty::Easy:   return "Easy";
        case AIDifficulty::Normal: return "Normal";
        case AIDifficulty::Hard:   return "Hard";
    }
    return "Normal";
}

inline const char* ToString(QualityLevel q) {
    switch (q) {
        case QualityLevel::Low:    return "Low";
        case QualityLevel::Medium: return "Medium";
        case QualityLevel::High:   return "High";
        case QualityLevel::Ultra:  return "Ultra";
    }
    return "High";
}

inline const char* ToString(AntiAliasingMode aa) {
    switch (aa) {
        case AntiAliasingMode::Off:       return "Off";
        case AntiAliasingMode::FXAA:      return "FXAA";
        case AntiAliasingMode::MSAA_FXAA: return "MSAA + FXAA";
    }
    return "FXAA";
}

inline const char* ToString(GameState s) {
    switch (s) {
        case GameState::Splash:             return "Splash";
        case GameState::MainMenu:           return "MainMenu";
        case GameState::Hangar:             return "Hangar";
        case GameState::MatchConfiguration: return "MatchConfiguration";
        case GameState::Loading:            return "Loading";
        case GameState::Countdown:          return "Countdown";
        case GameState::Playing:            return "Playing";
        case GameState::Paused:             return "Paused";
        case GameState::Results:            return "Results";
        case GameState::Settings:           return "Settings";
        case GameState::Statistics:         return "Statistics";
        case GameState::Exit:               return "Exit";
    }
    return "Unknown";
}

} // namespace dw
