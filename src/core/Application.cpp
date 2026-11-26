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

    // Pre-build reusable GPU meshes for all 3 drone classes and Neon Foundry
    match_.StartMatch(config_, baseDir_ + "/config/arena_neon_foundry.json");
    arenaRenderer_.Initialize(renderer_.Resources(), match_.GetArena());
    droneRenderer_.Initialize(renderer_.Resources());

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
        // Run a few simulation ticks and finish to show results cleanly
        for (int i = 0; i < 60; ++i) {
            match_.UpdatePlaying(1.0f / 60.0f, DroneControlInput{}, playerYaw_, playerPitch_, selectedEmitter_);
        }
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
    for (const auto& ev : events) {
        switch (ev.type) {
            case MatchEvent::Type::ShotPulse:
                audio_.Play(SoundId::PulseShot);
                particles_.EmitBurst(ev.position, 4, ev.color, 1.5f, 4.0f, 0.14f, 0.12f, true);
                break;
            case MatchEvent::Type::ShotOrb:
                audio_.Play(SoundId::OrbShot);
                particles_.EmitBurst(ev.position, 8, ev.color, 2.0f, 6.0f, 0.22f, 0.18f, true);
                break;
            case MatchEvent::Type::ShieldImpact:
                audio_.Play(SoundId::ShieldImpact);
                particles_.EmitShieldImpact(ev.position, ev.normal, ev.color);
                break;
            case MatchEvent::Type::HullImpact:
                audio_.Play(SoundId::HullImpact);
                particles_.EmitBurst(ev.position, 10, Palette::WarningAmber, 3.0f, 9.0f, 0.20f, 0.25f, true);
                break;
            case MatchEvent::Type::WorldImpact:
                particles_.EmitBurst(ev.position, 8, ev.color, 2.5f, 8.0f, 0.18f, 0.25f, true);
                break;
            case MatchEvent::Type::DroneDestroyed:
                audio_.Play(SoundId::Explosion);
                particles_.EmitDestruction(ev.position, ev.color);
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
        camera_.LookAt({-1.65f, 2.95f, 4.95f}, {-0.60f, 1.30f, 0.0f});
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

        if (cameraMode_ == CameraMode::FirstPerson && target->alive) {
            const glm::vec3 fpEye = target->position + fwd * 0.65f + glm::vec3(0.0f, 0.22f, 0.0f);
            camera_.LookAt(fpEye, fpEye + fwd * 12.0f);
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
            camera_.LookAt(smoothedCamPos_, droneFocus + fwd * 16.0f);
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
            const bool hideLocal = (d.isPlayer && cameraMode_ == CameraMode::FirstPerson && st == GameState::Playing);
            droneRenderer_.RenderDrone(d, renderer_, hideLocal, t);
        }
        droneRenderer_.RenderProjectiles(match_.Projectiles(), renderer_, lighting_);
        RenderDebugVolumes();
    }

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
