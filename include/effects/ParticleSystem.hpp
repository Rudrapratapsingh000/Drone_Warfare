#pragma once

#include "core/Types.hpp"
#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace dw {

struct ParticleEmitParams {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 acceleration{0.0f};
    glm::vec4 startColor{1.0f};
    glm::vec4 endColor{1.0f, 1.0f, 1.0f, 0.0f};
    float startSize = 0.25f;
    float endSize = 0.05f;
    float lifetime = 0.5f;
    bool additive = true;
};

struct ParticleRenderInstance {
    glm::vec3 position;
    float size;
    glm::vec4 color;
};

class ParticleSystem {
public:
    static constexpr size_t MaxParticles = 4096;

    ParticleSystem();

    void Clear();
    void SetQuality(QualityLevel q) { quality_ = q; }
    QualityLevel Quality() const { return quality_; }

    void Emit(const ParticleEmitParams& p);
    void EmitBurst(const glm::vec3& origin, int count, const glm::vec3& color,
                   float speedMin, float speedMax, float size, float life, bool additive = true);
    void EmitThrusterPlume(const glm::vec3& pos, const glm::vec3& dir, const glm::vec3& color, bool boost);
    void EmitProjectileTrail(const glm::vec3& pos, const glm::vec3& color, float size);
    void EmitShieldImpact(const glm::vec3& pos, const glm::vec3& normal, const glm::vec3& color);
    void EmitDestruction(const glm::vec3& pos, const glm::vec3& teamColor);
    void EmitRespawnRings(const glm::vec3& pos, const glm::vec3& teamColor);
    void EmitShockwaveRing(const glm::vec3& pos, const glm::vec3& color, float radius = 6.5f);

    void Update(float dt);

    size_t ActiveCount() const { return activeCount_; }
    const std::vector<ParticleRenderInstance>& AdditiveInstances() const { return additiveBatch_; }
    const std::vector<ParticleRenderInstance>& AlphaInstances() const { return alphaBatch_; }

private:
    struct Particle {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        glm::vec3 acceleration{0.0f};
        glm::vec4 startColor{1.0f};
        glm::vec4 endColor{1.0f};
        float startSize = 0.2f;
        float endSize = 0.05f;
        float age = 0.0f;
        float lifetime = 1.0f;
        bool additive = true;
        bool alive = false;
    };

    float QualityScale() const;
    int ScaledCount(int count) const;

    std::vector<Particle> pool_;
    size_t writeCursor_ = 0;
    size_t activeCount_ = 0;
    QualityLevel quality_ = QualityLevel::High;
    uint32_t rngState_ = 0x51A7F00Du;

    std::vector<ParticleRenderInstance> additiveBatch_;
    std::vector<ParticleRenderInstance> alphaBatch_;

    float RandFloat(float minVal, float maxVal);
    glm::vec3 RandUnitVec();
};

} // namespace dw
