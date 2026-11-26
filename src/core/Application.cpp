#include "core/Application.hpp"
#include "core/Logger.hpp"

#include <GL/freeglut.h>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace dw {

namespace {
std::string ResolveBaseDir() {
    namespace fs = std::filesystem;
    if (fs::exists("shaders/scene.vert") && fs::exists("config/game.json")) return ".";
    if (fs::exists("../../shaders/scene.vert")) return "../..";
    if (fs::exists("../shaders/scene.vert")) return "..";
    return ".";
}
} // namespace

bool Application::Initialize(int argc, char** argv, const AppOptions& options) {
    options_ = options;
    baseDir_ = ResolveBaseDir();

    Logger::Instance().SetLogFile(baseDir_ + "/drone_warfare.log");
    DW_LOG_INFO("App", "Starting DRONE WARFARE — Battle for the Core (BaseDir=" + baseDir_ + ")");

    configLoader_.LoadAll(baseDir_ + "/config", config_);
    configLoader_.LoadCareerStats(baseDir_ + "/config/career_stats.json", careerStats_);
    if (options_.botOnlyMode) {
        config_.match.botOnlyMode = true;
    }
    if (options_.disableVsync) {
        config_.graphics.vsync = false;
    }

    const std::string windowTitle = config_.title + " — " + config_.subtitle;
    if (!window_.Initialize(argc, argv, windowTitle,
                            config_.graphics.width, config_.graphics.height,
                            config_.graphics.fullscreen, config_.graphics.vsync,
                            &input_)) {
        return false;
    }

    if (!renderer_.Initialize(baseDir_ + "/shaders", window_.Width(), window_.Height(), config_.graphics)) {
        return false;
    }
    if (!uiRenderer_.Initialize(baseDir_ + "/shaders", baseDir_ + "/assets/fonts", window_.Width(), window_.Height())) {
        return false;
    }

    audio_.Initialize(config_.audio);

    // Load PBR texture sets & hard-surface 3D OBJ assets before initializing arena/drone renderers
    renderer_.Resources().LoadAllPBRMaterials(baseDir_ + "/assets/textures/pbr");

    // Pre-build reusable GPU meshes for all 3 drone classes and Neon Foundry
    match_.StartMatch(config_, baseDir_ + "/config/arena_neon_foundry.json");
    arenaRenderer_.Initialize(renderer_.Resources(), match_.GetArena(), baseDir_ + "/assets");
    droneRenderer_.Initialize(renderer_.Resources(), baseDir_ + "/assets");

    particles_.SetQuality(config_.graphics.particleQuality);
    smoothedFov_ = config_.graphics.fovDegrees;
    gameUI_.SetHangarPreviewClass(config_.match.playerDrone);
    showDebugOverlay_ = options_.enableDebug;

    // Optional CLI startup state (used for automated gameplay/UI verification)
    if (options_.startState == "menu") {
        stateManager_.ForceState(GameState::MainMenu);
    } else if (options_.startState == "hangar") {
        stateManager_.ForceState(GameState::Hangar);
    } else if (options_.startState == "settings") {
        stateManager_.ForceState(GameState::Settings);
    } else if (options_.startState == "gameplay" || options_.startState == "firstperson") {
        DeployNewMatch();
        stateManager_.ForceState(GameState::Playing);
        if (options_.startState == "firstperson") {
            cameraMode_ = CameraMode::FirstPerson;
        }
    } else if (options_.startState == "results") {
        DeployNewMatch();
        const bool prevBot = config_.match.botOnlyMode;
        config_.match.botOnlyMode = true;
        match_.StartMatch(config_, baseDir_ + "/config/arena_neon_foundry.json");
        for (int i = 0; i < 900; ++i) {
            if (match_.IsMatchFinished()) break;
            match_.UpdatePlaying(1.0f / 60.0f, DroneControlInput{}, playerYaw_, playerPitch_, selectedEmitter_);
        }
        config_.match.botOnlyMode = prevBot;
        stateManager_.ForceState(GameState::Results);
    } else if (options_.botOnlyMode) {
        DeployNewMatch();
        stateManager_.ForceState(GameState::Playing);
    }

    time_.Reset();
    initialized_ = true;
    return true;
}

void Application::DeployNewMatch() {
    particles_.Clear();
    match_.StartMatch(config_, baseDir_ + "/config/arena_neon_foundry.json");
    playerYaw_ = glm::half_pi<float>();
    playerPitch_ = 0.0f;
    selectedEmitter_ = EmitterType::Pulse;
    cameraMode_ = CameraMode::ThirdPerson;
    camInitialized_ = false;
    cameraShakeTimer_ = 0.0f;
    cameraShakeMagnitude_ = 0.0f;
    showScoreboard_ = false;
    expandedMinimap_ = false;
    matchStatsRecorded_ = false;
}

int Application::Run() {
    if (!initialized_) return 1;

    int frameCounter = 0;
    int lastWidth = window_.Width();
    int lastHeight = window_.Height();

    while (!window_.ShouldClose()) {
        input_.BeginFrame();
        window_.PollEvents();
        if (window_.ShouldClose() || stateManager_.Current() == GameState::Exit) break;

        if (window_.Width() != lastWidth || window_.Height() != lastHeight) {
            lastWidth = window_.Width();
            lastHeight = window_.Height();
            renderer_.Resize(lastWidth, lastHeight);
            uiRenderer_.Resize(lastWidth, lastHeight);
        }

        HandleGlobalInput();

        const double dt = time_.Tick();
        time_.AddAccumulator(dt);
        while (time_.ConsumeFixedStep()) {
            FixedUpdate(static_cast<float>(Time::FixedStep));
        }

        EmitContinuousParticles(static_cast<float>(dt));
        UpdateCamera(static_cast<float>(dt));
        RenderFrame(static_cast<float>(dt));

        ++frameCounter;
        if (!options_.captureModelsDir.empty()) {
            CaptureModelInspectionSheets();
            break;
        }
        if (options_.maxFrames > 0 && frameCounter >= options_.maxFrames) {
            if (!options_.capturePath.empty()) {
                renderer_.CaptureScreenshotPNG(options_.capturePath);
                DW_LOG_INFO("App", "Captured screenshot to: " + options_.capturePath);
            }
            window_.SwapBuffers();
            break;
        }
        window_.SwapBuffers();
    }

    DW_LOG_INFO("Perf", "Average FPS: " + std::to_string(time_.SmoothedFps()) +
                        " (" + std::to_string(time_.SmoothedFrameMs()) + " ms)");
    Shutdown();
    return 0;
}

void Application::HandleGlobalInput() {
    const GameState st = stateManager_.Current();

    // Cursor lock only active during active match flight (when not bot-only & not paused)
    const bool lockCursor = (st == GameState::Playing || st == GameState::Countdown) &&
                            !config_.match.botOnlyMode && input_.IsFocused() && !options_.smokeTest;
    input_.SetCursorLocked(lockCursor, window_.Width() / 2, window_.Height() / 2);

    if (input_.WasSpecialPressed(GLUT_KEY_F3)) {
        showDebugOverlay_ = !showDebugOverlay_;
    }

    if (st == GameState::Splash) {
        if (stateManager_.TimeInState() >= 2.2f ||
            input_.WasKeyPressed(' ') || input_.WasKeyPressed(13) ||
            input_.WasMousePressed(GLUT_LEFT_BUTTON)) {
            stateManager_.TransitionTo(GameState::MainMenu);
        }
        return;
    }

    if (st == GameState::Loading) {
        DeployNewMatch();
        stateManager_.TransitionTo(GameState::Countdown);
        audio_.Play(SoundId::CountdownTick);
        return;
    }

    if (input_.WasKeyPressed(27)) { // Escape
        audio_.Play(SoundId::UIClick);
        if (st == GameState::Playing || st == GameState::Countdown) {
            stateManager_.TransitionTo(GameState::Paused);
        } else if (st == GameState::Paused) {
            stateManager_.TransitionTo(GameState::Playing);
        } else if (st == GameState::Hangar || st == GameState::MatchConfiguration || st == GameState::Statistics) {
            stateManager_.TransitionTo(GameState::MainMenu);
        } else if (st == GameState::Settings) {
            hasPendingSettings_ = false;
            stateManager_.TransitionTo(stateManager_.SettingsReturnTarget());
        }
    }

    if (st == GameState::Playing) {
        if (input_.WasKeyPressed('v')) {
            cameraMode_ = (cameraMode_ == CameraMode::ThirdPerson)
                              ? CameraMode::FirstPerson
                              : CameraMode::ThirdPerson;
            audio_.Play(SoundId::UIClick);
        }
        if (input_.WasKeyPressed('1')) {
            selectedEmitter_ = EmitterType::Pulse;
        }
        if (input_.WasKeyPressed('2')) {
            selectedEmitter_ = EmitterType::ChargedOrb;
        }
        if (input_.WasKeyPressed('m')) {
            expandedMinimap_ = !expandedMinimap_;
        }
        showScoreboard_ = input_.IsKeyDown('\t');

        if (!config_.match.botOnlyMode) {
            const glm::vec2 md = input_.MouseDelta();
            const bool precision = input_.IsMouseDown(GLUT_RIGHT_BUTTON);
            const float sens = 0.0022f * config_.controls.mouseSensitivity *
                               (precision ? config_.controls.precisionAimMultiplier : 1.0f);
            const float ySign = config_.controls.invertY ? 1.0f : -1.0f;
            playerYaw_ += md.x * sens;
            playerPitch_ = std::clamp(playerPitch_ + md.y * sens * ySign, -1.25f, 1.25f);
        }
    } else {
        showScoreboard_ = false;
    }

    // Hangar turntable mouse drag
    if (st == GameState::Hangar) {
        if (input_.IsMouseDown(GLUT_LEFT_BUTTON)) {
            const glm::vec2 md = input_.MouseDelta();
            hangarYaw_ += md.x * 0.01f;
            hangarPitch_ = std::clamp(hangarPitch_ + md.y * 0.006f, 0.05f, 0.75f);
        } else {
            hangarYaw_ += static_cast<float>(time_.FrameDelta()) * 0.45f;
        }
    } else if (st == GameState::MainMenu) {
        hangarYaw_ += static_cast<float>(time_.FrameDelta()) * 0.42f;
    }
}

void Application::FixedUpdate(float dt) {
    stateManager_.Update(dt);
    const GameState st = stateManager_.Current();

    if (st == GameState::Countdown) {
        match_.UpdateCountdown(dt);
        if (match_.IsCountdownFinished()) {
            audio_.Play(SoundId::CountdownGo);
            stateManager_.TransitionTo(GameState::Playing);
        }
    } else if (st == GameState::Playing) {
        DroneControlInput pCmd;
        if (!config_.match.botOnlyMode) {
            if (input_.IsKeyDown('w')) pCmd.moveForward += 1.0f;
            if (input_.IsKeyDown('s')) pCmd.moveForward -= 1.0f;
            if (input_.IsKeyDown('d')) pCmd.moveRight += 1.0f;
            if (input_.IsKeyDown('a')) pCmd.moveRight -= 1.0f;
            if (input_.IsKeyDown(' ')) pCmd.moveUp += 1.0f;
            if (input_.IsCtrlDown())   pCmd.moveUp -= 1.0f;
            pCmd.boost = input_.IsShiftDown();
            pCmd.fire = input_.IsMouseDown(GLUT_LEFT_BUTTON);
            pCmd.precisionAim = input_.IsMouseDown(GLUT_RIGHT_BUTTON);
            pCmd.activateShield = input_.WasKeyPressed('q');
            pCmd.activateSurge = input_.WasKeyPressed('e');
        }

        match_.UpdatePlaying(dt, pCmd, playerYaw_, playerPitch_, selectedEmitter_);

        if (match_.IsMatchFinished()) {
            RecordCareerStatsIfEligible();
            audio_.Play((match_.WinnerTeam() == 0) ? SoundId::Victory : SoundId::Defeat);
            stateManager_.TransitionTo(GameState::Results);
        }
    }

    ProcessMatchEvents();
    particles_.Update(dt);

    // Update continuous audio telemetry
    if (st == GameState::Playing) {
        if (const Drone* p = match_.PlayerDrone()) {
            const float spdNorm = glm::length(p->velocity) / std::max(p->stats.maxSpeed, 1.0f);
            audio_.SetFlightTelemetry(p->alive, spdNorm, p->boosting);
        }
    } else {
        audio_.SetFlightTelemetry(false, 0.0f, false);
    }
}

void Application::ProcessMatchEvents() {
    const auto events = match_.ConsumeEvents();
    const Drone* player = match_.PlayerDrone();
    auto triggerShake = [&](float mag, float dur, const glm::vec3& evPos, float maxRange) {
        if (!config_.graphics.cameraShake || !player || !player->alive) return;
        const float d = glm::length(evPos - player->position);
        if (d <= maxRange) {
            const float att = 1.0f - (d / std::max(maxRange, 1.0f)) * 0.7f;
            if (mag * att >= cameraShakeMagnitude_ || cameraShakeTimer_ <= 0.01f) {
                cameraShakeMagnitude_ = mag * att;
                cameraShakeTimer_ = dur;
            }
        }
    };

    for (const auto& ev : events) {
        switch (ev.type) {
            case MatchEvent::Type::ShotPulse:
                audio_.Play(SoundId::PulseShot);
                particles_.EmitBurst(ev.position, 4, ev.color, 1.5f, 4.0f, 0.14f, 0.12f, true);
                break;
            case MatchEvent::Type::ShotOrb:
                audio_.Play(SoundId::OrbShot);
                particles_.EmitBurst(ev.position, 8, ev.color, 2.0f, 6.0f, 0.22f, 0.18f, true);
                triggerShake(0.06f, 0.12f, ev.position, 3.0f);
                break;
            case MatchEvent::Type::ShieldImpact:
                audio_.Play(SoundId::ShieldImpact);
                particles_.EmitShieldImpact(ev.position, ev.normal, ev.color);
                triggerShake(0.11f, 0.16f, ev.position, 4.0f);
                break;
            case MatchEvent::Type::HullImpact:
                audio_.Play(SoundId::HullImpact);
                particles_.EmitBurst(ev.position, 10, Palette::WarningAmber, 3.0f, 9.0f, 0.20f, 0.25f, true);
                triggerShake(0.18f, 0.22f, ev.position, 4.0f);
                break;
            case MatchEvent::Type::WorldImpact:
                particles_.EmitBurst(ev.position, 8, ev.color, 2.5f, 8.0f, 0.18f, 0.25f, true);
                break;
            case MatchEvent::Type::DroneDestroyed:
                audio_.Play(SoundId::Explosion);
                particles_.EmitDestruction(ev.position, ev.color);
                triggerShake(0.28f, 0.35f, ev.position, 28.0f);
                break;
            case MatchEvent::Type::DroneRespawned:
                audio_.Play(SoundId::Respawn);
                particles_.EmitRespawnRings(ev.position, ev.color);
                break;
            case MatchEvent::Type::ShieldActivated:
                audio_.Play(SoundId::ShieldActivate);
                particles_.EmitRespawnRings(ev.position, ev.color);
                break;
            case MatchEvent::Type::SurgeActivated:
                audio_.Play(SoundId::ShieldActivate);
                particles_.EmitBurst(ev.position, 24, Palette::EnergyViolet, 5.0f, 14.0f, 0.35f, 0.42f, true);
                particles_.EmitShockwaveRing(ev.position, Palette::EnergyViolet, 7.5f);
                triggerShake(0.20f, 0.24f, ev.position, 18.0f);
                break;
            case MatchEvent::Type::CountdownTick:
                audio_.Play(SoundId::CountdownTick);
                break;
            case MatchEvent::Type::MatchEnded:
                break;
        }
    }
}

void Application::EmitContinuousParticles(float dt) {
    const GameState st = stateManager_.Current();
    if (st != GameState::Playing && st != GameState::Countdown) return;

    for (const auto& d : match_.Drones()) {
        droneRenderer_.EmitDroneParticles(d, particles_, dt);
    }
    for (const auto& p : match_.Projectiles()) {
        if (!p.active) continue;
        const glm::vec3 c = (p.type == EmitterType::ChargedOrb)
                                ? ((p.team == Team::Blue) ? Palette::EnergyViolet : Palette::EnemyCrimson)
                                : ((p.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson);
        particles_.EmitProjectileTrail(p.position, c, (p.type == EmitterType::ChargedOrb) ? 0.34f : 0.16f);
    }

    // Central reactor ambient rising ions & foundry dust
    const float t = static_cast<float>(time_.TotalElapsed());
    const float ang = t * 5.0f;
    particles_.Emit({
        {std::cos(ang) * 1.6f, 0.8f, std::sin(ang) * 1.6f},
        {0.0f, 3.6f, 0.0f},
        {0.0f, 0.2f, 0.0f},
        {Palette::ElectricCyan, 0.7f},
        {Palette::EnergyViolet, 0.0f},
        0.24f, 0.06f, 1.8f, true
    });
}

void Application::UpdateCamera(float dt) {
    const GameState st = stateManager_.Current();
    const float aspect = window_.AspectRatio();

    if (st == GameState::MainMenu) {
        camera_.SetPerspective(46.0f, aspect, 0.12f, 160.0f);
        camera_.LookAt({-1.75f, 2.65f, 5.35f}, {-0.65f, 1.38f, -0.45f});
        return;
    }

    if (st == GameState::Hangar) {
        camera_.SetPerspective(45.0f, aspect, 0.12f, 160.0f);
        const float dist = 5.2f;
        const glm::vec3 eye(0.0f, 1.55f + std::sin(hangarPitch_) * dist * 0.85f, std::cos(hangarPitch_) * dist);
        camera_.LookAt(eye, {0.0f, 1.40f, 0.0f});
        return;
    }

    if (st == GameState::Countdown || st == GameState::Playing || st == GameState::Paused || st == GameState::Results) {
        const Drone* target = match_.PlayerDrone();
        if (!target) return;

        // If bot-only and drone 0 is respawning, focus center reactor or active drone
        if (config_.match.botOnlyMode && !target->alive) {
            for (const auto& d : match_.Drones()) {
                if (d.alive) { target = &d; break; }
            }
        }
        camTargetDroneId_ = target->id;

        const float targetFov = target->precisionAim
                                    ? config_.graphics.precisionFovDegrees
                                    : (config_.graphics.fovDegrees + (target->boosting ? config_.graphics.boostFovDelta : 0.0f));
        smoothedFov_ += (targetFov - smoothedFov_) * (1.0f - std::exp(-10.0f * dt));
        camera_.SetPerspective(smoothedFov_, aspect, 0.12f, 220.0f);

        const glm::vec3 droneFocus = target->position + glm::vec3(0.0f, 0.35f, 0.0f);
        const glm::vec3 fwd = config_.match.botOnlyMode ? target->Forward()
                            : glm::normalize(glm::vec3(std::cos(playerPitch_) * std::sin(playerYaw_),
                                                       std::sin(playerPitch_),
                                                       -std::cos(playerPitch_) * std::cos(playerYaw_)));

        glm::vec3 shakeOffset(0.0f);
        if (cameraShakeTimer_ > 0.0f) {
            cameraShakeTimer_ = std::max(0.0f, cameraShakeTimer_ - dt);
            if (config_.graphics.cameraShake) {
                const float tSec = static_cast<float>(time_.TotalElapsed());
                const float env = cameraShakeMagnitude_ * std::min(1.0f, cameraShakeTimer_ * 4.0f);
                shakeOffset = glm::vec3(std::sin(tSec * 57.0f) * env,
                                        std::cos(tSec * 63.0f) * env * 0.8f,
                                        std::sin(tSec * 49.0f) * env * 0.5f);
            }
        }

        if (cameraMode_ == CameraMode::FirstPerson && target->alive) {
            const glm::vec3 fpEye = target->position + fwd * 0.65f + glm::vec3(0.0f, 0.22f, 0.0f) + shakeOffset * 0.45f;
            camera_.LookAt(fpEye, fpEye + fwd * 12.0f + shakeOffset * 0.35f);
            smoothedCamPos_ = fpEye;
            camInitialized_ = true;
        } else {
            const glm::vec3 idealEye = droneFocus - fwd * 4.8f + glm::vec3(0.0f, 1.25f, 0.0f);
            const RayHit hit = CollisionSystem::RaycastWorld(
                droneFocus, idealEye, match_.GetArena().Bounds(),
                match_.GetArena().StaticBoxes(), match_.GetArena().StaticCylinders());
            glm::vec3 safeEye = idealEye;
            if (hit.hit) {
                safeEye = droneFocus + (idealEye - droneFocus) * std::max(0.18f, hit.t - 0.08f);
            }
            safeEye.y = std::max(safeEye.y, 0.85f);

            if (!camInitialized_) {
                smoothedCamPos_ = safeEye;
                camInitialized_ = true;
            } else {
                const float smooth = 1.0f - std::exp(-16.0f * dt);
                smoothedCamPos_ += (safeEye - smoothedCamPos_) * smooth;
            }
            camera_.LookAt(smoothedCamPos_ + shakeOffset, droneFocus + fwd * 16.0f + shakeOffset * 0.5f);
        }
    }
}

void Application::RenderDebugVolumes() {
    if (!showDebugOverlay_) return;

    // Arena boundary box
    const auto& b = match_.GetArena().Bounds();
    auto drawBoxWire = [&](const glm::vec3& mn, const glm::vec3& mx, const glm::vec3& col) {
        renderer_.SubmitDebugLine({mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, col);
        renderer_.SubmitDebugLine({mx.x, mn.y, mn.z}, {mx.x, mn.y, mx.z}, col);
        renderer_.SubmitDebugLine({mx.x, mn.y, mx.z}, {mn.x, mn.y, mx.z}, col);
        renderer_.SubmitDebugLine({mn.x, mn.y, mx.z}, {mn.x, mn.y, mn.z}, col);
        renderer_.SubmitDebugLine({mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z}, col);
        renderer_.SubmitDebugLine({mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, col);
        renderer_.SubmitDebugLine({mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}, col);
        renderer_.SubmitDebugLine({mn.x, mx.y, mx.z}, {mn.x, mx.y, mn.z}, col);
        renderer_.SubmitDebugLine({mn.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, col);
        renderer_.SubmitDebugLine({mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, col);
        renderer_.SubmitDebugLine({mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, col);
        renderer_.SubmitDebugLine({mn.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, col);
    };

    drawBoxWire(b.min, b.max, Palette::EnemyCrimson);
    for (const auto& box : match_.GetArena().StaticBoxes()) {
        drawBoxWire(box.min, box.max, Palette::WarningAmber);
    }

    // Active AI paths
    const auto& ais = match_.AIControllers();
    for (size_t i = 0; i < match_.Drones().size() && i < ais.size(); ++i) {
        const auto& path = ais[i].CurrentPath();
        if (path.empty() || !match_.Drones()[i].alive) continue;
        glm::vec3 prev = match_.Drones()[i].position;
        for (const auto& wp : path) {
            renderer_.SubmitDebugLine(prev, wp, Palette::RecoveryGreen);
            prev = wp;
        }
    }
}

void Application::RenderFrame(float /*dt*/) {
    const float t = static_cast<float>(time_.TotalElapsed());
    const GameState st = stateManager_.Current();

    lighting_.ClearDynamicLights();
    renderer_.BeginScene(camera_, lighting_, t);

    if (st == GameState::MainMenu) {
        droneRenderer_.RenderHangarStage(config_.match.playerDrone, hangarYaw_, t, renderer_, lighting_, particles_);
    } else if (st == GameState::Hangar) {
        droneRenderer_.RenderHangarStage(gameUI_.HangarPreviewClass(), hangarYaw_, t, renderer_, lighting_, particles_);
    } else if (st == GameState::Countdown || st == GameState::Playing ||
               st == GameState::Paused || st == GameState::Results) {
        arenaRenderer_.Render(match_.GetArena(), renderer_, lighting_, t);
        for (const auto& d : match_.Drones()) {
            const bool hideLocal = (d.id == camTargetDroneId_ && cameraMode_ == CameraMode::FirstPerson &&
                                    (st == GameState::Playing || st == GameState::Countdown));
            droneRenderer_.RenderDrone(d, renderer_, hideLocal, t);
        }
        droneRenderer_.RenderProjectiles(match_.Projectiles(), renderer_, lighting_);
        RenderDebugVolumes();
    }

    renderer_.SetLighting(lighting_);
    renderer_.EndScene(particles_);

    UIActionRequests actions;
    gameUI_.Render(st, stateManager_, config_, pendingSettings_, hasPendingSettings_,
                   careerStats_, match_, camera_, cameraMode_, selectedEmitter_,
                   showScoreboard_, expandedMinimap_, showDebugOverlay_,
                   renderer_.LastDrawCalls(), renderer_.LastCulledCount(),
                   particles_.ActiveCount(), time_, input_, uiRenderer_, actions);

    HandleUIActions(actions);
}

void Application::HandleUIActions(const UIActionRequests& actions) {
    if (actions.requestSoundClick) {
        audio_.Play(SoundId::UIClick);
    }
    if (actions.requestStartDeploy) {
        configLoader_.SaveUserSettings(baseDir_ + "/config/settings_user.json", config_);
        stateManager_.TransitionTo(GameState::Loading);
    }
    if (actions.requestRestartMatch) {
        DeployNewMatch();
        stateManager_.TransitionTo(GameState::Countdown);
    }
    if (actions.requestReturnToLobby) {
        stateManager_.TransitionTo(GameState::MainMenu);
    }
    if (actions.requestSaveSelectedDrone) {
        configLoader_.SaveUserSettings(baseDir_ + "/config/settings_user.json", config_);
    }
    if (actions.requestApplySettings) {
        config_.graphics = pendingSettings_.graphics;
        config_.controls = pendingSettings_.controls;
        config_.audio = pendingSettings_.audio;
        config_.match.difficulty = pendingSettings_.match.difficulty;
        window_.SetSize(config_.graphics.width, config_.graphics.height);
        window_.SetFullscreen(config_.graphics.fullscreen);
        renderer_.ApplySettings(config_.graphics);
        particles_.SetQuality(config_.graphics.particleQuality);
        audio_.ApplySettings(config_.audio);
        configLoader_.SaveUserSettings(baseDir_ + "/config/settings_user.json", config_);
        hasPendingSettings_ = false;
        stateManager_.TransitionTo(stateManager_.SettingsReturnTarget());
    }
    if (actions.requestResetSettings) {
        const auto defaults = Configuration::CreateDefaults();
        pendingSettings_.graphics = defaults.graphics;
        pendingSettings_.controls = defaults.controls;
        pendingSettings_.audio = defaults.audio;
        pendingSettings_.match.difficulty = defaults.match.difficulty;
    }
    if (actions.requestResetCareerStats) {
        careerStats_ = CareerStats{};
        configLoader_.SaveCareerStats(baseDir_ + "/config/career_stats.json", careerStats_);
    }
    if (actions.requestExitGame) {
        stateManager_.TransitionTo(GameState::Exit);
        window_.Close();
    }
}

void Application::RecordCareerStatsIfEligible() {
    if (matchStatsRecorded_ || config_.match.botOnlyMode) return;
    matchStatsRecorded_ = true;

    const Drone* p = match_.PlayerDrone();
    if (!p) return;

    ++careerStats_.totalMatches;
    const int win = match_.WinnerTeam();
    if (win == 0) ++careerStats_.wins;
    else if (win == 1) ++careerStats_.losses;
    else ++careerStats_.draws;

    careerStats_.totalEliminations += p->eliminations;
    careerStats_.totalDeaths += p->deaths;
    careerStats_.totalAssists += p->assists;
    careerStats_.totalShotsFired += p->shotsFired;
    careerStats_.totalShotsHit += p->shotsHit;
    careerStats_.bestMatchEliminations = std::max(careerStats_.bestMatchEliminations, p->eliminations);
    careerStats_.bestMatchScore = std::max(careerStats_.bestMatchScore, p->score);

    configLoader_.SaveCareerStats(baseDir_ + "/config/career_stats.json", careerStats_);
}

void Application::CaptureModelInspectionSheets() {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(options_.captureModelsDir, ec);

    const std::array<DroneClass, 3> classes{DroneClass::Phantom, DroneClass::Vanguard, DroneClass::Titan};
    const std::array<const char*, 5> viewNames{"persp", "front", "rear", "side", "top"};
    const std::array<glm::vec3, 5> camOffsets{{
        {-2.8f, 1.35f, -3.1f}, // 3/4 Hero perspective (front-left)
        { 0.0f, 0.25f, -3.7f}, // Front ortho-style perspective
        { 0.0f, 0.45f,  3.8f}, // Rear ortho-style perspective
        {-3.8f, 0.20f,  0.0f}, // Left side view
        { 0.0f, 4.10f,  0.08f} // Top-down silhouette view
    }};

    for (size_t c = 0; c < classes.size(); ++c) {
        const DroneClass cls = classes[c];
        Drone sample;
        DroneStats st = config_.droneClasses[c];
        sample.Initialize(0, ToString(cls), Team::Blue, cls, false, st, {0.0f, 0.0f, 0.0f}, 0.0f);
        sample.spawnProtectionTimer = 0.0f;
        sample.respawnMaterializeTimer = 0.0f;
        sample.hoverOffsetY = 0.0f;
        sample.thrusterSpin = 0.8f;

        for (size_t v = 0; v < 5; ++v) {
            LightingState ls;
            ls.fogDensity = 0.0f;
            ls.directional.color = {0.96f, 0.98f, 1.00f};
            ls.directional.intensity = 1.25f;
            ls.AddPointLight({{ 3.0f, 3.0f, -3.0f}, {0.82f, 0.95f, 1.0f}, 2.0f, 14.0f});
            ls.AddPointLight({{-3.0f, 2.0f,  2.5f}, {1.0f, 0.84f, 0.62f}, 1.5f, 12.0f});

            Camera cam;
            cam.SetPerspective(42.0f, window_.AspectRatio(), 0.1f, 80.0f);
            cam.LookAt(camOffsets[v], {0.0f, 0.0f, 0.0f}, (v == 4) ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(0.0f, 1.0f, 0.0f));

            particles_.Clear();
            renderer_.BeginScene(cam, ls, 1.5f);
            droneRenderer_.RenderDrone(sample, renderer_, false, 1.5f);
            renderer_.EndScene(particles_);

            const std::string outFile = options_.captureModelsDir + "/" + ToString(cls) + "_" + viewNames[v] + ".png";
            renderer_.CaptureScreenshotPNG(outFile);
            window_.SwapBuffers();
        }
    }

    // Also capture Neon Foundry arena & Central Reactor architectural overview
    {
        LightingState ls;
        Camera cam;
        cam.SetPerspective(52.0f, window_.AspectRatio(), 0.15f, 200.0f);
        cam.LookAt({-26.0f, 10.2f, 21.0f}, {0.0f, 4.6f, 0.0f});
        particles_.Clear();
        renderer_.BeginScene(cam, ls, 2.5f);
        arenaRenderer_.Render(match_.GetArena(), renderer_, ls, 2.5f);
        renderer_.SetLighting(ls);
        renderer_.EndScene(particles_);
        renderer_.CaptureScreenshotPNG(options_.captureModelsDir + "/arena_overview.png");
        window_.SwapBuffers();
    }
    DW_LOG_INFO("App", "Captured 3D model inspection renders to " + options_.captureModelsDir);
}

void Application::Shutdown() {
    if (!initialized_) return;
    audio_.Shutdown();
    particles_.Clear();
    uiRenderer_.Shutdown();
    renderer_.Shutdown();
    window_.Close();
    initialized_ = false;
    DW_LOG_INFO("App", "Shutdown complete.");
}

} // namespace dw
