#pragma once

#include "audio/AudioManager.hpp"
#include "core/Configuration.hpp"
#include "core/GameStateManager.hpp"
#include "core/Time.hpp"
#include "core/Types.hpp"
#include "effects/ParticleSystem.hpp"
#include "entities/DroneRenderer.hpp"
#include "gameplay/MatchManager.hpp"
#include "platform/InputManager.hpp"
#include "platform/Window.hpp"
#include "renderer/Camera.hpp"
#include "renderer/LightingSystem.hpp"
#include "renderer/Renderer.hpp"
#include "ui/GameUI.hpp"
#include "ui/UIRenderer.hpp"
#include "world/ArenaRenderer.hpp"

#include <string>

namespace dw {

struct AppOptions {
    bool botOnlyMode = false;
    bool smokeTest = false;
    bool enableDebug = false;
    bool disableVsync = false;
    int maxFrames = 0;
    std::string capturePath;
    std::string captureModelsDir; // optional: renders 4-view verification sheets for Phantom/Vanguard/Titan
    std::string startState; // optional: menu, hangar, gameplay, firstperson, settings, results
};

class Application {
public:
    bool Initialize(int argc, char** argv, const AppOptions& options);
    int Run();
    void Shutdown();

private:
    void HandleGlobalInput();
    void FixedUpdate(float dt);
    void ProcessMatchEvents();
    void EmitContinuousParticles(float dt);
    void UpdateCamera(float dt);
    void RenderFrame(float dt);
    void RenderDebugVolumes();
    void HandleUIActions(const UIActionRequests& actions);
    void RecordCareerStatsIfEligible();
    void DeployNewMatch();
    void CaptureModelInspectionSheets();

    AppOptions options_;
    GameConfig config_;
    GameConfig pendingSettings_;
    bool hasPendingSettings_ = false;
    CareerStats careerStats_;
    Configuration configLoader_;
    GameStateManager stateManager_;
    Time time_;
    InputManager input_;
    Window window_;
    Renderer renderer_;
    UIRenderer uiRenderer_;
    GameUI gameUI_;
    AudioManager audio_;
    ParticleSystem particles_;
    MatchManager match_;
    ArenaRenderer arenaRenderer_;
    DroneRenderer droneRenderer_;
    Camera camera_;
    LightingState lighting_;

    CameraMode cameraMode_ = CameraMode::ThirdPerson;
    EmitterType selectedEmitter_ = EmitterType::Pulse;
    float playerYaw_ = 1.5707963f;
    float playerPitch_ = 0.0f;
    float smoothedFov_ = 75.0f;
    glm::vec3 smoothedCamPos_{0.0f, 3.0f, 8.0f};
    bool camInitialized_ = false;
    int camTargetDroneId_ = 0;
    float cameraShakeTimer_ = 0.0f;
    float cameraShakeMagnitude_ = 0.0f;

    float hangarYaw_ = 2.65f;
    float hangarPitch_ = 0.25f;
    bool showScoreboard_ = false;
    bool expandedMinimap_ = false;
    bool showDebugOverlay_ = false;
    bool matchStatsRecorded_ = false;

    std::string baseDir_ = ".";
    bool initialized_ = false;
};

} // namespace dw
