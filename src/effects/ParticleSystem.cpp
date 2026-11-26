#include "effects/ParticleSystem.hpp"

#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

ParticleSystem::ParticleSystem() {
    pool_.resize(MaxParticles);
    additiveBatch_.reserve(MaxParticles);
    alphaBatch_.reserve(MaxParticles);
}

void ParticleSystem::Clear() {
    for (auto& p : pool_) {
        p.alive = false;
    }
    writeCursor_ = 0;
    activeCount_ = 0;
    additiveBatch_.clear();
    alphaBatch_.clear();
}

float ParticleSystem::QualityScale() const {
    switch (quality_) {
        case QualityLevel::Low:    return 0.35f;
        case QualityLevel::Medium: return 0.65f;
        case QualityLevel::High:   return 1.0f;
    }
    return 1.0f;
}

int ParticleSystem::ScaledCount(int count) const {
    return std::max(1, static_cast<int>(std::round(static_cast<float>(count) * QualityScale())));
}

float ParticleSystem::RandFloat(float minVal, float maxVal) {
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    const float t = static_cast<float>(rngState_ & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return minVal + (maxVal - minVal) * t;
}

glm::vec3 ParticleSystem::RandUnitVec() {
    const float z = RandFloat(-1.0f, 1.0f);
    const float theta = RandFloat(0.0f, glm::two_pi<float>());
    const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
    return glm::vec3(r * std::cos(theta), z, r * std::sin(theta));
}

void ParticleSystem::Emit(const ParticleEmitParams& params) {
    Particle& slot = pool_[writeCursor_];
    writeCursor_ = (writeCursor_ + 1) % MaxParticles;

    slot.position = params.position;
    slot.velocity = params.velocity;
    slot.acceleration = params.acceleration;
    slot.startColor = params.startColor;
    slot.endColor = params.endColor;
    slot.startSize = params.startSize;
    slot.endSize = params.endSize;
    slot.age = 0.0f;
    slot.lifetime = std::max(params.lifetime, 0.03f);
    slot.additive = params.additive;
    slot.alive = true;
}

void ParticleSystem::EmitBurst(const glm::vec3& origin, int count, const glm::vec3& color,
                               float speedMin, float speedMax, float size, float life, bool additive) {
    const int n = ScaledCount(count);
    for (int i = 0; i < n; ++i) {
        ParticleEmitParams p;
        p.position = origin + RandUnitVec() * (size * 0.25f);
        p.velocity = RandUnitVec() * RandFloat(speedMin, speedMax);
        p.acceleration = additive ? glm::vec3(0.0f, -1.5f, 0.0f) : glm::vec3(0.0f, 0.8f, 0.0f);
        p.startColor = glm::vec4(color, additive ? 0.95f : 0.70f);
        p.endColor = glm::vec4(color * 0.5f, 0.0f);
        p.startSize = size * RandFloat(0.7f, 1.3f);
        p.endSize = additive ? (size * 0.1f) : (size * 1.8f);
        p.lifetime = life * RandFloat(0.65f, 1.25f);
        p.additive = additive;
        Emit(p);
    }
}

void ParticleSystem::EmitThrusterPlume(const glm::vec3& pos, const glm::vec3& dir,
                                         const glm::vec3& color, bool boost) {
    if (quality_ == QualityLevel::Low && RandFloat(0.0f, 1.0f) > 0.45f) return;
    ParticleEmitParams p;
    p.position = pos + RandUnitVec() * 0.06f;
    p.velocity = dir * (boost ? RandFloat(8.0f, 12.0f) : RandFloat(3.5f, 6.0f)) + RandUnitVec() * 0.6f;
    p.acceleration = glm::vec3(0.0f);
    p.startColor = glm::vec4(boost ? Palette::InterfaceWhite : color, boost ? 0.95f : 0.72f);
    p.endColor = glm::vec4(color, 0.0f);
    p.startSize = boost ? 0.42f : 0.24f;
    p.endSize = 0.04f;
    p.lifetime = boost ? 0.22f : 0.14f;
    p.additive = true;
    Emit(p);
}

void ParticleSystem::EmitProjectileTrail(const glm::vec3& pos, const glm::vec3& color, float size) {
    if (quality_ == QualityLevel::Low && RandFloat(0.0f, 1.0f) > 0.40f) return;
    ParticleEmitParams p;
    p.position = pos + RandUnitVec() * 0.04f;
    p.velocity = RandUnitVec() * 0.5f;
    p.startColor = glm::vec4(color, 0.85f);
    p.endColor = glm::vec4(color * 0.4f, 0.0f);
    p.startSize = size;
    p.endSize = 0.03f;
    p.lifetime = 0.16f;
    p.additive = true;
    Emit(p);
}

void ParticleSystem::EmitShieldImpact(const glm::vec3& pos, const glm::vec3& normal, const glm::vec3& color) {
    const int n = ScaledCount(14);
    for (int i = 0; i < n; ++i) {
        glm::vec3 d = glm::normalize(normal + RandUnitVec() * 0.8f);
        ParticleEmitParams p;
        p.position = pos;
        p.velocity = d * RandFloat(4.0f, 11.0f);
        p.acceleration = glm::vec3(0.0f, -4.0f, 0.0f);
        p.startColor = glm::vec4(Palette::InterfaceWhite, 0.95f);
        p.endColor = glm::vec4(color, 0.0f);
        p.startSize = 0.22f;
        p.endSize = 0.04f;
        p.lifetime = RandFloat(0.20f, 0.38f);
        p.additive = true;
        Emit(p);
    }
}

void ParticleSystem::EmitDestruction(const glm::vec3& pos, const glm::vec3& teamColor) {
    // Core flash + amber fire sparks
    EmitBurst(pos, 32, Palette::WarningAmber, 4.0f, 16.0f, 0.65f, 0.65f, true);
    EmitBurst(pos, 22, teamColor, 3.0f, 12.0f, 0.52f, 0.55f, true);
    // Expanding dark industrial smoke
    EmitBurst(pos, 16, glm::vec3(0.22f, 0.25f, 0.30f), 1.5f, 6.0f, 0.95f, 1.15f, false);
}

void ParticleSystem::EmitRespawnRings(const glm::vec3& pos, const glm::vec3& teamColor) {
    const int n = ScaledCount(28);
    for (int i = 0; i < n; ++i) {
        const float ang = static_cast<float>(i) / static_cast<float>(n) * glm::two_pi<float>();
        const float r = 1.25f;
        ParticleEmitParams p;
        p.position = pos + glm::vec3(std::cos(ang) * r, -0.5f, std::sin(ang) * r);
        p.velocity = glm::vec3(0.0f, RandFloat(2.2f, 4.0f), 0.0f);
        p.startColor = glm::vec4(Palette::RecoveryGreen, 0.92f);
        p.endColor = glm::vec4(teamColor, 0.0f);
        p.startSize = 0.28f;
        p.endSize = 0.06f;
        p.lifetime = 0.65f;
        p.additive = true;
        Emit(p);
    }
}

void ParticleSystem::Update(float dt) {
    additiveBatch_.clear();
    alphaBatch_.clear();
    activeCount_ = 0;

    for (auto& p : pool_) {
        if (!p.alive) continue;
        p.age += dt;
        if (p.age >= p.lifetime) {
            p.alive = false;
            continue;
        }
        p.velocity += p.acceleration * dt;
        p.position += p.velocity * dt;

        const float t = p.age / p.lifetime;
        const float size = p.startSize + (p.endSize - p.startSize) * t;
        const glm::vec4 col = glm::mix(p.startColor, p.endColor, t);

        ParticleRenderInstance inst{p.position, size, col};
        if (p.additive) {
            additiveBatch_.push_back(inst);
        } else {
            alphaBatch_.push_back(inst);
        }
        ++activeCount_;
    }
}

} // namespace dw
