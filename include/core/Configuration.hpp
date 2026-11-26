#pragma once

#include "core/Types.hpp"
#include <string>

namespace dw {

class Configuration {
public:
    static GameConfig CreateDefaults();

    bool LoadAll(const std::string& configDir, GameConfig& outConfig) const;
    bool LoadUserSettings(const std::string& path, GameConfig& ioConfig) const;
    bool SaveUserSettings(const std::string& path, const GameConfig& config) const;

    bool LoadCareerStats(const std::string& path, CareerStats& outStats) const;
    bool SaveCareerStats(const std::string& path, const CareerStats& stats) const;

    static void ApplyQualityPreset(GraphicsSettings& graphics, QualityLevel level);
};

} // namespace dw
