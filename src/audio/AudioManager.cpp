#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

#include "audio/AudioManager.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cmath>

namespace dw {

namespace {
constexpr float kSampleRate = 44100.0f;
constexpr float kTwoPi = 6.2831853f;

void AudioDataCallback(ma_device* pDevice, void* pOutput, const void* /*pInput*/, ma_uint32 frameCount) {
    auto* mgr = static_cast<AudioManager*>(pDevice->pUserData);
    if (mgr) {
        mgr->MixCallback(static_cast<float*>(pOutput), static_cast<uint32_t>(frameCount));
    }
}
} // namespace

AudioManager::~AudioManager() {
    Shutdown();
}

bool AudioManager::Initialize(const AudioSettings& settings) {
    settings_ = settings;
    voices_.resize(24);

    auto* dev = new ma_device();
    ma_device_config config = ma_device_config_init(ma_device_type_playback);
    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = static_cast<ma_uint32>(kSampleRate);
    config.dataCallback = AudioDataCallback;
    config.pUserData = this;

    if (ma_device_init(nullptr, &config, dev) != MA_SUCCESS) {
        DW_LOG_WARN("Audio", "No audio output device initialized; continuing in silent fallback mode.");
        delete dev;
        return false;
    }

    if (ma_device_start(dev) != MA_SUCCESS) {
        DW_LOG_WARN("Audio", "Failed to start audio device; continuing silently.");
        ma_device_uninit(dev);
        delete dev;
        return false;
    }

    devicePtr_ = dev;
    available_ = true;
    DW_LOG_INFO("Audio", "Initialized procedural miniaudio synthesizer (44.1 kHz stereo).");
    return true;
}

void AudioManager::Shutdown() {
    if (devicePtr_) {
        auto* dev = static_cast<ma_device*>(devicePtr_);
        ma_device_uninit(dev);
        delete dev;
        devicePtr_ = nullptr;
    }
    available_ = false;
}

void AudioManager::ApplySettings(const AudioSettings& settings) {
    std::lock_guard<std::mutex> lock(voiceMutex_);
    settings_ = settings;
}

void AudioManager::SetFlightTelemetry(bool activeMatch, float speedNormalized, bool boosting) {
    matchActive_.store(activeMatch, std::memory_order_relaxed);
    speedNorm_.store(std::clamp(speedNormalized, 0.0f, 1.5f), std::memory_order_relaxed);
    boosting_.store(boosting, std::memory_order_relaxed);
}

void AudioManager::Play(SoundId id, float pan) {
    if (!available_) return;
    TriggerVoice(id, std::clamp(pan, -1.0f, 1.0f));
}

void AudioManager::TriggerVoice(SoundId id, float pan) {
    std::lock_guard<std::mutex> lock(voiceMutex_);
    Voice* slot = nullptr;
    for (auto& v : voices_) {
        if (!v.active) { slot = &v; break; }
    }
    if (!slot) slot = &voices_[0];

    slot->type = id;
    slot->age = 0.0f;
    slot->phase = 0.0f;
    slot->pan = pan;
    slot->active = true;

    switch (id) {
        case SoundId::PulseShot:      slot->duration = 0.12f; slot->gain = 0.30f; break;
        case SoundId::OrbShot:        slot->duration = 0.28f; slot->gain = 0.42f; break;
        case SoundId::ShieldActivate: slot->duration = 0.36f; slot->gain = 0.34f; break;
        case SoundId::ShieldImpact:   slot->duration = 0.14f; slot->gain = 0.28f; break;
        case SoundId::HullImpact:     slot->duration = 0.14f; slot->gain = 0.32f; break;
        case SoundId::Explosion:      slot->duration = 0.65f; slot->gain = 0.55f; break;
        case SoundId::Respawn:        slot->duration = 0.45f; slot->gain = 0.30f; break;
        case SoundId::UIClick:        slot->duration = 0.06f; slot->gain = 0.25f; break;
        case SoundId::CountdownTick:  slot->duration = 0.16f; slot->gain = 0.34f; break;
        case SoundId::CountdownGo:    slot->duration = 0.32f; slot->gain = 0.42f; break;
        case SoundId::Victory:        slot->duration = 0.90f; slot->gain = 0.38f; break;
        case SoundId::Defeat:         slot->duration = 0.90f; slot->gain = 0.38f; break;
    }
}

void AudioManager::MixCallback(float* output, uint32_t frameCount) {
    std::lock_guard<std::mutex> lock(voiceMutex_);
    const float master = settings_.masterVolume;
    const float musicGain = settings_.musicVolume * master;
    const float sfxGain = settings_.effectsVolume * master;
    const bool inMatch = matchActive_.load(std::memory_order_relaxed);
    const float spd = speedNorm_.load(std::memory_order_relaxed);
    const bool boost = boosting_.load(std::memory_order_relaxed);

    const float dt = 1.0f / kSampleRate;

    for (uint32_t i = 0; i < frameCount; ++i) {
        float mixL = 0.0f;
        float mixR = 0.0f;

        // Ambient synth pad + rhythmic pulse
        musicPhase_ += dt;
        const float beat = std::fmod(musicPhase_, 0.5f) / 0.5f;
        const float bassFreq = (std::fmod(musicPhase_, 8.0f) < 4.0f) ? 55.0f : 65.41f;
        const float pad = (std::sin(kTwoPi * bassFreq * musicPhase_) * 0.5f +
                           std::sin(kTwoPi * (bassFreq * 1.5f) * musicPhase_) * 0.25f +
                           std::sin(kTwoPi * (bassFreq * 2.0f) * musicPhase_) * (0.15f + 0.12f * (1.0f - beat))) *
                          (inMatch ? 0.16f : 0.10f) * musicGain;
        mixL += pad;
        mixR += pad;

        // Dynamic hover thruster hum during active flight
        if (inMatch && sfxGain > 0.01f) {
            const float humFreq = 72.0f + spd * 55.0f + (boost ? 48.0f : 0.0f);
            thrusterPhase_ += humFreq * dt;
            if (thrusterPhase_ > 1.0f) thrusterPhase_ -= 1.0f;
            const float hum = (std::sin(kTwoPi * thrusterPhase_) * 0.6f +
                               std::sin(kTwoPi * thrusterPhase_ * 2.0f) * 0.25f) *
                              (0.035f + spd * 0.045f + (boost ? 0.055f : 0.0f)) * sfxGain;
            mixL += hum;
            mixR += hum;
        }

        // Procedural SFX voices
        for (auto& v : voices_) {
            if (!v.active) continue;
            v.age += dt;
            if (v.age >= v.duration) {
                v.active = false;
                continue;
            }
            const float t = v.age / v.duration;
            const float env = (1.0f - t) * (1.0f - t);

            noiseState_ ^= noiseState_ << 13;
            noiseState_ ^= noiseState_ >> 17;
            noiseState_ ^= noiseState_ << 5;
            const float white = (static_cast<float>(noiseState_ & 0xFFFFu) / 32768.0f) - 1.0f;

            float freq = 440.0f;
            float sample = 0.0f;
            switch (v.type) {
                case SoundId::PulseShot:
                    freq = 1280.0f - 1020.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.75f + white * 0.12f;
                    break;
                case SoundId::OrbShot:
                    freq = 380.0f - 270.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.65f + std::sin(kTwoPi * v.phase * 0.5f) * 0.45f;
                    break;
                case SoundId::ShieldActivate:
                    freq = 320.0f + 420.0f * t;
                    v.phase += freq * dt;
                    sample = (std::sin(kTwoPi * v.phase) + std::sin(kTwoPi * v.phase * 1.5f)) * 0.5f;
                    break;
                case SoundId::ShieldImpact:
                    freq = 920.0f - 360.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.7f + white * 0.25f;
                    break;
                case SoundId::HullImpact:
                    freq = 180.0f - 110.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.65f + white * 0.35f;
                    break;
                case SoundId::Explosion:
                    freq = 115.0f - 85.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.55f + white * 0.75f;
                    break;
                case SoundId::Respawn:
                    freq = (t < 0.25f) ? 440.0f : (t < 0.5f) ? 554.37f : (t < 0.75f) ? 659.25f : 880.0f;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) * 0.7f;
                    break;
                case SoundId::UIClick:
                    freq = 1100.0f - 400.0f * t;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase);
                    break;
                case SoundId::CountdownTick:
                    v.phase += 660.0f * dt;
                    sample = std::sin(kTwoPi * v.phase);
                    break;
                case SoundId::CountdownGo:
                    v.phase += 990.0f * dt;
                    sample = std::sin(kTwoPi * v.phase) + 0.3f * std::sin(kTwoPi * v.phase * 1.5f);
                    break;
                case SoundId::Victory:
                    freq = (t < 0.33f) ? 440.0f : (t < 0.66f) ? 554.37f : 659.25f;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) + 0.4f * std::sin(kTwoPi * v.phase * 2.0f);
                    break;
                case SoundId::Defeat:
                    freq = (t < 0.33f) ? 392.0f : (t < 0.66f) ? 349.23f : 293.66f;
                    v.phase += freq * dt;
                    sample = std::sin(kTwoPi * v.phase) + 0.35f * std::sin(kTwoPi * v.phase * 0.5f);
                    break;
            }

            const float val = sample * env * v.gain * sfxGain;
            const float gainL = 0.5f * (1.0f - v.pan * 0.7f);
            const float gainR = 0.5f * (1.0f + v.pan * 0.7f);
            mixL += val * gainL;
            mixR += val * gainR;
        }

        // Soft limiter
        output[i * 2 + 0] = std::tanh(mixL);
        output[i * 2 + 1] = std::tanh(mixR);
    }
}

} // namespace dw
