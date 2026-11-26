#include "renderer/Renderer.hpp"
#include "core/Logger.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"

#include <GL/glew.h>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <stb_image_write.h>
#include <algorithm>

namespace dw {

namespace {
const char* kDebugLineVert = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
uniform mat4 uViewProj;
out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* kDebugLineFrag = R"(#version 330 core
in vec3 vColor;
out vec4 FragColor;
void main() {
    FragColor = vec4(vColor, 1.0);
}
)";
} // namespace

Renderer::~Renderer() {
    Shutdown();
}

bool Renderer::Initialize(const std::string& shaderDir, int width, int height, const GraphicsSettings& settings) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    settings_ = settings;

    sceneShader_     = resources_.LoadShader("scene",     shaderDir + "/scene.vert",       shaderDir + "/scene.frag");
    shadowShader_    = resources_.LoadShader("shadow",    shaderDir + "/shadow.vert",      shaderDir + "/shadow.frag");
    skyShader_       = resources_.LoadShader("sky",       shaderDir + "/sky.vert",         shaderDir + "/sky.frag");
    shieldShader_    = resources_.LoadShader("shield",    shaderDir + "/shield.vert",      shaderDir + "/shield.frag");
    particleShader_  = resources_.LoadShader("particle",  shaderDir + "/particle.vert",    shaderDir + "/particle.frag");
    brightShader_    = resources_.LoadShader("bright",    shaderDir + "/screen_quad.vert", shaderDir + "/post_bright.frag");
    blurShader_      = resources_.LoadShader("blur",      shaderDir + "/screen_quad.vert", shaderDir + "/post_blur.frag");
    compositeShader_ = resources_.LoadShader("composite", shaderDir + "/screen_quad.vert", shaderDir + "/post_composite.frag");

    if (!sceneShader_ || !skyShader_ || !shieldShader_ || !particleShader_) {
        DW_LOG_ERROR("Renderer", "Core shaders failed to load from " + shaderDir);
        return false;
    }

    debugLineShader_ = std::make_unique<Shader>();
    if (!debugLineShader_->CompileFromSource(kDebugLineVert, kDebugLineFrag, "debug_lines")) {
        debugLineShader_.reset();
    }

    skyMesh_ = resources_.UploadMesh("__skybox", PrimitiveMeshGenerator::CreateSkyboxCube());
    shieldSphereMesh_ = resources_.UploadMesh("__shield_sphere", PrimitiveMeshGenerator::CreateUVSphere(1.0f, 24, 16));

    InitDynamicBuffers();
    InitFramebuffers(width_, height_);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    return true;
}

void Renderer::Shutdown() {
    DestroyFramebuffers();
    DestroyDynamicBuffers();
    resources_.Clear();
    sceneShader_ = nullptr;
    shadowShader_ = nullptr;
    skyShader_ = nullptr;
    shieldShader_ = nullptr;
    particleShader_ = nullptr;
    brightShader_ = nullptr;
    blurShader_ = nullptr;
    compositeShader_ = nullptr;
    debugLineShader_.reset();
}

void Renderer::Resize(int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
    DestroyFramebuffers();
    InitFramebuffers(width_, height_);
}

void Renderer::ApplySettings(const GraphicsSettings& settings) {
    const bool sizeChanged = (settings.shadowMapSize != settings_.shadowMapSize);
    settings_ = settings;
    if (sizeChanged) {
        DestroyFramebuffers();
        InitFramebuffers(width_, height_);
    }
}

void Renderer::InitDynamicBuffers() {
    // Fullscreen quad
    const float quadVerts[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &screenQuadVao_);
    glGenBuffers(1, &screenQuadVbo_);
    glBindVertexArray(screenQuadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, screenQuadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindVertexArray(0);

    // Instanced particle quad
    const float pQuad[] = {
        -0.5f, -0.5f,
         0.5f, -0.5f,
         0.5f,  0.5f,
        -0.5f, -0.5f,
         0.5f,  0.5f,
        -0.5f,  0.5f
    };
    glGenVertexArrays(1, &particleVao_);
    glGenBuffers(1, &particleQuadVbo_);
    glGenBuffers(1, &particleInstVbo_);

    glBindVertexArray(particleVao_);
    glBindBuffer(GL_ARRAY_BUFFER, particleQuadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(pQuad), pQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), reinterpret_cast<void*>(0));

    glBindBuffer(GL_ARRAY_BUFFER, particleInstVbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(ParticleSystem::MaxParticles * sizeof(ParticleRenderInstance)),
                 nullptr, GL_STREAM_DRAW);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ParticleRenderInstance),
                          reinterpret_cast<void*>(offsetof(ParticleRenderInstance, position)));
    glVertexAttribDivisor(1, 1);

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ParticleRenderInstance),
                          reinterpret_cast<void*>(offsetof(ParticleRenderInstance, size)));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(ParticleRenderInstance),
                          reinterpret_cast<void*>(offsetof(ParticleRenderInstance, color)));
    glVertexAttribDivisor(3, 1);

    glBindVertexArray(0);

    // Debug line buffer
    glGenVertexArrays(1, &debugLineVao_);
    glGenBuffers(1, &debugLineVbo_);
    glBindVertexArray(debugLineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, debugLineVbo_);
    glBufferData(GL_ARRAY_BUFFER, 4096 * sizeof(DebugVertex), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DebugVertex), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(DebugVertex),
                          reinterpret_cast<void*>(offsetof(DebugVertex, col)));
    glBindVertexArray(0);
}

void Renderer::DestroyDynamicBuffers() {
    if (screenQuadVbo_) { glDeleteBuffers(1, &screenQuadVbo_); screenQuadVbo_ = 0; }
    if (screenQuadVao_) { glDeleteVertexArrays(1, &screenQuadVao_); screenQuadVao_ = 0; }
    if (particleInstVbo_) { glDeleteBuffers(1, &particleInstVbo_); particleInstVbo_ = 0; }
    if (particleQuadVbo_) { glDeleteBuffers(1, &particleQuadVbo_); particleQuadVbo_ = 0; }
    if (particleVao_) { glDeleteVertexArrays(1, &particleVao_); particleVao_ = 0; }
    if (debugLineVbo_) { glDeleteBuffers(1, &debugLineVbo_); debugLineVbo_ = 0; }
    if (debugLineVao_) { glDeleteVertexArrays(1, &debugLineVao_); debugLineVao_ = 0; }
}

bool Renderer::InitFramebuffers(int width, int height) {
    // 1. Directional shadow map
    const int sSize = std::clamp(settings_.shadowMapSize, 512, 4096);
    glGenFramebuffers(1, &shadowFbo_);
    glGenTextures(1, &shadowDepthTex_);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, sSize, sSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepthTex_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 2. HDR Scene FBO (RGB16F)
    glGenFramebuffers(1, &sceneFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    glGenTextures(1, &sceneColorTex_);
    glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColorTex_, 0);

    glGenRenderbuffers(1, &sceneDepthRbo_);
    glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthRbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, sceneDepthRbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 3. Half-resolution bloom ping-pong FBOs
    const int bw = std::max(width / 2, 1);
    const int bh = std::max(height / 2, 1);
    glGenFramebuffers(2, pingPongFbo_);
    glGenTextures(2, pingPongTex_);
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, pingPongFbo_[i]);
        glBindTexture(GL_TEXTURE_2D, pingPongTex_[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, bw, bh, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingPongTex_[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void Renderer::DestroyFramebuffers() {
    if (shadowDepthTex_) { glDeleteTextures(1, &shadowDepthTex_); shadowDepthTex_ = 0; }
    if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
    if (sceneDepthRbo_) { glDeleteRenderbuffers(1, &sceneDepthRbo_); sceneDepthRbo_ = 0; }
    if (sceneColorTex_) { glDeleteTextures(1, &sceneColorTex_); sceneColorTex_ = 0; }
    if (sceneFbo_) { glDeleteFramebuffers(1, &sceneFbo_); sceneFbo_ = 0; }
    for (int i = 0; i < 2; ++i) {
        if (pingPongTex_[i]) { glDeleteTextures(1, &pingPongTex_[i]); pingPongTex_[i] = 0; }
        if (pingPongFbo_[i]) { glDeleteFramebuffers(1, &pingPongFbo_[i]); pingPongFbo_[i] = 0; }
    }
}

void Renderer::BeginScene(const Camera& camera, const LightingState& lighting, float elapsedSeconds) {
    activeCamera_ = camera;
    activeLighting_ = lighting;
    elapsed_ = elapsedSeconds;
    opaqueQueue_.clear();
    transparentQueue_.clear();
    shieldQueue_.clear();
    debugLines_.clear();
    drawCalls_ = 0;
    culledCount_ = 0;
}

void Renderer::SubmitMesh(const RenderCommand& cmd) {
    if (!cmd.mesh || !cmd.mesh->IsValid()) return;
    if (cmd.material.alpha < 0.99f) {
        transparentQueue_.push_back(cmd);
    } else {
        opaqueQueue_.push_back(cmd);
    }
}

void Renderer::SubmitShield(const ShieldRenderCommand& cmd) {
    shieldQueue_.push_back(cmd);
}

void Renderer::SubmitDebugLine(const glm::vec3& a, const glm::vec3& b, const glm::vec3& color) {
    debugLines_.push_back({a, color});
    debugLines_.push_back({b, color});
}

void Renderer::RenderShadowPass(const glm::mat4& lightSpace) {
    if (!settings_.enableShadows || !shadowShader_ || !shadowFbo_) return;

    const int sSize = std::clamp(settings_.shadowMapSize, 512, 4096);
    glViewport(0, 0, sSize, sSize);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glClear(GL_DEPTH_BUFFER_BIT);
    glCullFace(GL_FRONT);

    shadowShader_->Use();
    shadowShader_->SetMat4("uLightSpaceMatrix", lightSpace);

    for (const auto& cmd : opaqueQueue_) {
        if (!cmd.castShadow) continue;
        shadowShader_->SetMat4("uModel", cmd.model);
        cmd.mesh->Draw();
        ++drawCalls_;
    }

    glCullFace(GL_BACK);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::RenderScenePass(const Camera& camera, const LightingState& lighting,
                               const glm::mat4& lightSpace, float elapsedSeconds) {
    const glm::mat4 view = camera.ViewMatrix();
    const glm::mat4 proj = camera.ProjectionMatrix();
    const Frustum frustum = camera.ComputeFrustum();

    // 1. Sky dome
    if (skyShader_ && skyMesh_) {
        glDepthFunc(GL_LEQUAL);
        glCullFace(GL_FRONT);
        skyShader_->Use();
        skyShader_->SetMat4("uViewNoTranslate", glm::mat4(glm::mat3(view)));
        skyShader_->SetMat4("uProj", proj);
        skyShader_->SetFloat("uTime", elapsedSeconds);
        skyMesh_->Draw();
        ++drawCalls_;
        glCullFace(GL_BACK);
        glDepthFunc(GL_LESS);
    }

    // 2. Main lit geometry
    sceneShader_->Use();
    sceneShader_->SetMat4("uView", view);
    sceneShader_->SetMat4("uProj", proj);
    sceneShader_->SetMat4("uLightSpaceMatrix", lightSpace);
    sceneShader_->SetVec3("uCameraPos", camera.Position());

    sceneShader_->SetVec3("uDirLightDir", lighting.directional.direction);
    sceneShader_->SetVec3("uDirLightColor", lighting.directional.color);
    sceneShader_->SetFloat("uDirLightIntensity", lighting.directional.intensity);
    sceneShader_->SetVec3("uSkyAmbient", lighting.directional.skyAmbient);
    sceneShader_->SetVec3("uGroundAmbient", lighting.directional.groundAmbient);

    const int numPts = static_cast<int>(std::min<size_t>(lighting.pointLights.size(), 8));
    sceneShader_->SetInt("uNumPointLights", numPts);
    for (int i = 0; i < numPts; ++i) {
        const std::string idx = "[" + std::to_string(i) + "]";
        sceneShader_->SetVec3("uPointPos" + idx, lighting.pointLights[i].position);
        sceneShader_->SetVec3("uPointColor" + idx, lighting.pointLights[i].color);
        sceneShader_->SetFloat("uPointIntensity" + idx, lighting.pointLights[i].intensity);
        sceneShader_->SetFloat("uPointRadius" + idx, lighting.pointLights[i].radius);
    }

    sceneShader_->SetVec3("uFogColor", lighting.fogColor);
    sceneShader_->SetFloat("uFogDensity", settings_.fogDensity);
    sceneShader_->SetInt("uEnableShadows", (settings_.enableShadows && shadowDepthTex_ != 0) ? 1 : 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTex_);
    sceneShader_->SetInt("uShadowMap", 0);

    auto drawCmd = [&](const RenderCommand& cmd) {
        if (cmd.boundsRadius > 0.0f && !frustum.SphereVisible(cmd.boundsCenter, cmd.boundsRadius)) {
            ++culledCount_;
            return;
        }
        sceneShader_->SetMat4("uModel", cmd.model);
        sceneShader_->SetMat3("uNormalMatrix", glm::mat3(glm::inverseTranspose(cmd.model)));
        sceneShader_->SetVec3("uAlbedo", cmd.material.albedo);
        sceneShader_->SetVec3("uSpecular", cmd.material.specular);
        sceneShader_->SetFloat("uShininess", cmd.material.shininess);
        sceneShader_->SetFloat("uMetallic", cmd.material.metallic);
        sceneShader_->SetVec3("uEmissiveColor", cmd.material.emissiveColor);
        sceneShader_->SetFloat("uEmissiveStrength", cmd.material.emissiveStrength);
        sceneShader_->SetFloat("uAlpha", cmd.material.alpha);
        sceneShader_->SetFloat("uGridScale", cmd.material.gridScale);
        sceneShader_->SetFloat("uPanelStrength", cmd.material.panelStrength);
        sceneShader_->SetFloat("uDamageFlash", cmd.material.damageFlash);
        if (cmd.material.doubleSided) glDisable(GL_CULL_FACE);
        cmd.mesh->Draw();
        if (cmd.material.doubleSided) glEnable(GL_CULL_FACE);
        ++drawCalls_;
    };

    for (const auto& cmd : opaqueQueue_) {
        drawCmd(cmd);
    }

    if (!transparentQueue_.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        for (const auto& cmd : transparentQueue_) {
            drawCmd(cmd);
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    // 3. Shield domes (additive Fresnel + hex grid)
    if (!shieldQueue_.empty() && shieldShader_ && shieldSphereMesh_) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        shieldShader_->Use();
        shieldShader_->SetMat4("uView", view);
        shieldShader_->SetMat4("uProj", proj);
        shieldShader_->SetVec3("uCameraPos", camera.Position());
        shieldShader_->SetFloat("uTime", elapsedSeconds);

        for (const auto& s : shieldQueue_) {
            shieldShader_->SetMat4("uModel", s.model);
            shieldShader_->SetMat3("uNormalMatrix", glm::mat3(glm::inverseTranspose(s.model)));
            shieldShader_->SetVec3("uColor", s.color);
            shieldShader_->SetFloat("uOpacity", s.opacity);
            shieldShader_->SetFloat("uHitPulse", s.hitPulse);
            shieldSphereMesh_->Draw();
            ++drawCalls_;
        }

        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
}

void Renderer::RenderParticles(const Camera& camera, const ParticleSystem& particles) {
    if (!particleShader_ || particleVao_ == 0) return;

    const auto& alphaList = particles.AlphaInstances();
    const auto& addList = particles.AdditiveInstances();
    if (alphaList.empty() && addList.empty()) return;

    particleShader_->Use();
    particleShader_->SetMat4("uView", camera.ViewMatrix());
    particleShader_->SetMat4("uProj", camera.ProjectionMatrix());
    particleShader_->SetVec3("uCamRight", camera.Right());
    particleShader_->SetVec3("uCamUp", camera.Up());

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(particleVao_);
    glBindBuffer(GL_ARRAY_BUFFER, particleInstVbo_);

    if (!alphaList.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(alphaList.size() * sizeof(ParticleRenderInstance)),
                        alphaList.data());
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(alphaList.size()));
        ++drawCalls_;
    }

    if (!addList.empty()) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glBufferSubData(GL_ARRAY_BUFFER, 0,
                        static_cast<GLsizeiptr>(addList.size() * sizeof(ParticleRenderInstance)),
                        addList.data());
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(addList.size()));
        ++drawCalls_;
    }

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::RenderDebugLines(const Camera& camera) {
    if (debugLines_.empty() || !debugLineShader_ || !debugLineShader_->IsValid()) return;

    const size_t count = std::min<size_t>(debugLines_.size(), 4096);
    debugLineShader_->Use();
    debugLineShader_->SetMat4("uViewProj", camera.ProjectionMatrix() * camera.ViewMatrix());

    glBindVertexArray(debugLineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, debugLineVbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(count * sizeof(DebugVertex)), debugLines_.data());
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(count));
    glBindVertexArray(0);
    ++drawCalls_;
}

void Renderer::RenderPostProcess() {
    const int bw = std::max(width_ / 2, 1);
    const int bh = std::max(height_ / 2, 1);
    bool bloomReady = settings_.enableBloom && brightShader_ && blurShader_ && compositeShader_;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(screenQuadVao_);

    if (bloomReady) {
        glViewport(0, 0, bw, bh);
        glBindFramebuffer(GL_FRAMEBUFFER, pingPongFbo_[0]);
        brightShader_->Use();
        brightShader_->SetFloat("uThreshold", 0.92f);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
        brightShader_->SetInt("uSceneTex", 0);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        ++drawCalls_;

        bool horizontal = true;
        blurShader_->Use();
        blurShader_->SetInt("uImage", 0);
        for (int pass = 0; pass < 4; ++pass) {
            glBindFramebuffer(GL_FRAMEBUFFER, pingPongFbo_[horizontal ? 1 : 0]);
            blurShader_->SetInt("uHorizontal", horizontal ? 1 : 0);
            glBindTexture(GL_TEXTURE_2D, pingPongTex_[horizontal ? 0 : 1]);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            ++drawCalls_;
            horizontal = !horizontal;
        }
    }

    glViewport(0, 0, width_, height_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (compositeShader_) {
        compositeShader_->Use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColorTex_);
        compositeShader_->SetInt("uSceneTex", 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, pingPongTex_[0]);
        compositeShader_->SetInt("uBloomTex", 1);
        compositeShader_->SetInt("uEnableBloom", bloomReady ? 1 : 0);
        compositeShader_->SetFloat("uBloomStrength", 0.62f);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        ++drawCalls_;
    }

    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::EndScene(const ParticleSystem& particles) {
    // Directional light ortho frustum spanning Neon Foundry
    const glm::vec3 lightPos = -activeLighting_.directional.direction * 42.0f;
    const glm::mat4 lightView = glm::lookAt(lightPos, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 lightProj = glm::ortho(-46.0f, 46.0f, -38.0f, 38.0f, 5.0f, 110.0f);
    const glm::mat4 lightSpace = lightProj * lightView;

    RenderShadowPass(lightSpace);

    const bool useOffscreenFbo = (sceneFbo_ != 0 && compositeShader_ != nullptr);
    if (useOffscreenFbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    glViewport(0, 0, width_, height_);
    glClearColor(Palette::VoidBlack.r, Palette::VoidBlack.g, Palette::VoidBlack.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    RenderScenePass(activeCamera_, activeLighting_, lightSpace, elapsed_);
    RenderParticles(activeCamera_, particles);
    RenderDebugLines(activeCamera_);

    if (useOffscreenFbo) {
        RenderPostProcess();
    }

    lastDrawCalls_ = drawCalls_;
    lastCulledCount_ = culledCount_;
}

bool Renderer::CaptureScreenshotPNG(const std::string& path) const {
    std::vector<unsigned char> pixels(static_cast<size_t>(width_) * height_ * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    stbi_flip_vertically_on_write(1);
    return stbi_write_png(path.c_str(), width_, height_, 4, pixels.data(), width_ * 4) != 0;
}

} // namespace dw
