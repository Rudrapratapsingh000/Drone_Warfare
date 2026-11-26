#pragma once

#include "core/Types.hpp"
#include "effects/ParticleSystem.hpp"
#include "renderer/Camera.hpp"
#include "renderer/LightingSystem.hpp"
#include "renderer/Material.hpp"
#include "renderer/Mesh.hpp"
#include "renderer/ResourceManager.hpp"

#include <glm/glm.hpp>
#include <memory>
#include <vector>

namespace dw {

struct RenderCommand {
    const Mesh* mesh = nullptr;
    glm::mat4 model{1.0f};
    Material material;
    glm::vec3 boundsCenter{0.0f};
    float boundsRadius = 0.0f; // 0 = skip frustum cull
    bool castShadow = true;
};

struct ShieldRenderCommand {
    glm::mat4 model{1.0f};
    glm::vec3 color{Palette::ElectricCyan};
    float opacity = 0.75f;
    float hitPulse = 0.0f;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    bool Initialize(const std::string& shaderDir, int width, int height, const GraphicsSettings& settings);
    void Shutdown();

    void Resize(int width, int height);
    void ApplySettings(const GraphicsSettings& settings);

    ResourceManager& Resources() { return resources_; }
    const ResourceManager& Resources() const { return resources_; }

    void BeginScene(const Camera& camera, const LightingState& lighting, float elapsedSeconds);
    void SubmitMesh(const RenderCommand& cmd);
    void SubmitShield(const ShieldRenderCommand& cmd);
    void EndScene(const ParticleSystem& particles);

    // Optional debug line batch (world space)
    void SubmitDebugLine(const glm::vec3& a, const glm::vec3& b, const glm::vec3& color);

    uint32_t LastDrawCalls() const { return lastDrawCalls_; }
    uint32_t LastCulledCount() const { return lastCulledCount_; }

    // Capture current backbuffer/framebuffer RGBA8 pixels to PNG
    bool CaptureScreenshotPNG(const std::string& path) const;

private:
    bool InitFramebuffers(int width, int height);
    void DestroyFramebuffers();
    void InitDynamicBuffers();
    void DestroyDynamicBuffers();

    void RenderShadowPass(const glm::mat4& lightSpace);
    void RenderScenePass(const Camera& camera, const LightingState& lighting,
                         const glm::mat4& lightSpace, float elapsedSeconds);
    void RenderParticles(const Camera& camera, const ParticleSystem& particles);
    void RenderDebugLines(const Camera& camera);
    void RenderPostProcess();

    ResourceManager resources_;
    GraphicsSettings settings_;

    int width_ = 1280;
    int height_ = 720;

    // Shaders (owned by ResourceManager)
    Shader* sceneShader_ = nullptr;
    Shader* shadowShader_ = nullptr;
    Shader* skyShader_ = nullptr;
    Shader* shieldShader_ = nullptr;
    Shader* particleShader_ = nullptr;
    Shader* brightShader_ = nullptr;
    Shader* blurShader_ = nullptr;
    Shader* compositeShader_ = nullptr;
    std::unique_ptr<Shader> debugLineShader_;

    // Shared built-in meshes
    Mesh* skyMesh_ = nullptr;
    Mesh* shieldSphereMesh_ = nullptr;

    // Shadow FBO
    unsigned int shadowFbo_ = 0;
    unsigned int shadowDepthTex_ = 0;

    // Scene HDR/Color FBO & Bloom ping-pong FBOs
    unsigned int sceneFbo_ = 0;
    unsigned int sceneColorTex_ = 0;
    unsigned int sceneDepthRbo_ = 0;
    unsigned int pingPongFbo_[2]{0, 0};
    unsigned int pingPongTex_[2]{0, 0};
    unsigned int screenQuadVao_ = 0;
    unsigned int screenQuadVbo_ = 0;

    // Particle instancing GPU buffers
    unsigned int particleVao_ = 0;
    unsigned int particleQuadVbo_ = 0;
    unsigned int particleInstVbo_ = 0;

    // Debug line GPU buffers
    unsigned int debugLineVao_ = 0;
    unsigned int debugLineVbo_ = 0;

    Camera activeCamera_;
    LightingState activeLighting_;
    float elapsed_ = 0.0f;

    std::vector<RenderCommand> opaqueQueue_;
    std::vector<RenderCommand> transparentQueue_;
    std::vector<ShieldRenderCommand> shieldQueue_;

    struct DebugVertex {
        glm::vec3 pos;
        glm::vec3 col;
    };
    std::vector<DebugVertex> debugLines_;

    uint32_t drawCalls_ = 0;
    uint32_t lastDrawCalls_ = 0;
    uint32_t culledCount_ = 0;
    uint32_t lastCulledCount_ = 0;
};

} // namespace dw
