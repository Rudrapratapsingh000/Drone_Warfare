#pragma once

#include "core/Types.hpp"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace dw {

enum class SoundId {
    PulseShot,
    OrbShot,
    ShieldActivate,
    ShieldImpact,
    HullImpact,
    Explosion,
    Respawn,
    UIClick,
    CountdownTick,
    CountdownGo,
    Victory,
    Defeat
};

class AudioManager {
public:
    AudioManager() = default;
    ~AudioManager();

    bool Initialize(const AudioSettings& settings);
    void Shutdown();

    void ApplySettings(const AudioSettings& settings);
    void SetFlightTelemetry(bool activeMatch, float speedNormalized, bool boosting);
    void Play(SoundId id, float pan = 0.0f);

    bool IsAvailable() const { return available_; }

    // Called from miniaudio audio thread
    void MixCallback(float* output, uint32_t frameCount);

private:
    struct Voice {
        SoundId type = SoundId::PulseShot;
        float age = 0.0f;
        float duration = 0.2f;
        float phase = 0.0f;
        float pan = 0.0f;
        float gain = 0.5f;
        bool active = false;
    };

    void TriggerVoice(SoundId id, float pan);

    bool available_ = false;
    void* devicePtr_ = nullptr; // opaque ma_device*

    AudioSettings settings_;
    std::atomic<bool> matchActive_{false};
    std::atomic<float> speedNorm_{0.0f};
    std::atomic<bool> boosting_{false};

    std::mutex voiceMutex_;
    std::vector<Voice> voices_;
    float musicPhase_ = 0.0f;
    float thrusterPhase_ = 0.0f;
    uint32_t noiseState_ = 0x91827364u;
};

} // namespace dw
