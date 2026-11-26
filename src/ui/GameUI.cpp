#include "ui/GameUI.hpp"
#include "core/Configuration.hpp"

#include <GL/freeglut.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>

namespace dw {

namespace {

std::string FormatClock(float sec) {
    const int total = std::max(0, static_cast<int>(std::ceil(sec)));
    const int m = total / 60;
    const int s = total % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", m, s);
    return buf;
}

std::string FormatFloat(float v, int prec = 1) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(prec) << v;
    return oss.str();
}

bool ProjectToScreen(const glm::vec3& worldPos, const glm::mat4& viewProj,
                     float screenW, float screenH, glm::vec2& outPos) {
    const glm::vec4 clip = viewProj * glm::vec4(worldPos, 1.0f);
    if (clip.w <= 0.05f) return false;
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    if (ndc.x < -1.1f || ndc.x > 1.1f || ndc.y < -1.1f || ndc.y > 1.1f) return false;
    outPos.x = (ndc.x * 0.5f + 0.5f) * screenW;
    outPos.y = (1.0f - (ndc.y * 0.5f + 0.5f)) * screenH;
    return true;
}

} // namespace

void GameUI::Render(GameState state,
                    GameStateManager& stateManager,
                    GameConfig& config,
                    GameConfig& pendingSettings,
                    bool& hasPendingSettings,
                    const CareerStats& careerStats,
                    const MatchManager& match,
                    const Camera& camera,
                    CameraMode cameraMode,
                    EmitterType selectedEmitter,
                    bool showScoreboard,
                    bool expandedMinimap,
                    bool showDebugOverlay,
                    uint32_t lastDrawCalls,
                    uint32_t lastCulledCount,
                    size_t activeParticles,
                    const Time& time,
                    const InputManager& input,
                    UIRenderer& ui,
                    UIActionRequests& outActions) {
    outActions = UIActionRequests{};
    const glm::vec2 mouse = input.MousePosition();
    const bool mouseDown = input.IsMouseDown(GLUT_LEFT_BUTTON);
    const bool clicked = input.WasMousePressed(GLUT_LEFT_BUTTON);

    ui.BeginFrame();

    switch (state) {
        case GameState::Splash:
            DrawSplash(ui, stateManager, config);
            break;
        case GameState::MainMenu:
            DrawMainMenu(ui, stateManager, config, mouse, clicked, outActions);
            break;
        case GameState::Hangar:
            DrawHangar(ui, stateManager, config, mouse, clicked, outActions);
            break;
        case GameState::MatchConfiguration:
            DrawMatchConfig(ui, stateManager, config, mouse, clicked, outActions);
            break;
        case GameState::Loading:
            DrawLoading(ui);
            break;
        case GameState::Countdown:
        case GameState::Playing:
            DrawGameplayHUD(ui, state, match, camera, cameraMode, selectedEmitter, expandedMinimap, config);
            if (showScoreboard) {
                DrawScoreboardOverlay(ui, match, ui.Height() * 0.16f, ui.Height() * 0.66f, false);
            }
            break;
        case GameState::Paused:
            DrawGameplayHUD(ui, state, match, camera, cameraMode, selectedEmitter, false, config);
            DrawPauseMenu(ui, stateManager, mouse, clicked, outActions);
            break;
        case GameState::Settings:
            if (!hasPendingSettings) {
                pendingSettings = config;
                hasPendingSettings = true;
            }
            DrawSettings(ui, stateManager, pendingSettings, mouse, mouseDown, clicked, outActions);
            break;
        case GameState::Results:
            DrawResults(ui, stateManager, match, mouse, clicked, outActions);
            break;
        case GameState::Statistics:
            DrawStatistics(ui, stateManager, careerStats, mouse, clicked, outActions);
            break;
        case GameState::Exit:
            break;
    }

    if (showDebugOverlay) {
        DrawDebugOverlay(ui, state, match, lastDrawCalls, lastCulledCount, activeParticles, time);
    }

    ui.EndFrame();
}

void GameUI::DrawSplash(UIRenderer& ui, const GameStateManager& gsm, const GameConfig& cfg) {
    const float w = ui.Width(), h = ui.Height();
    const float t = gsm.TimeInState();
    ui.DrawGradientRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 1.0f}, {0.055f, 0.095f, 0.165f, 1.0f});

    const float cx = w * 0.5f, cy = h * 0.44f;
    ui.DrawRing(cx, cy, 130.0f, 4.0f, 48, {Palette::MetallicSteel, 0.6f}, 1.0f);
    ui.DrawRing(cx, cy, 130.0f, 5.0f, 48, {Palette::ElectricCyan, 0.95f}, 0.65f, t * 2.2f);
    ui.DrawRing(cx, cy, 102.0f, 3.0f, 40, {Palette::EnergyViolet, 0.85f}, 0.45f, -t * 1.6f);

    ui.DrawString(FontKind::Display, cfg.title, cx, cy - 6.0f, 54.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, cfg.subtitle, cx, cy + 34.0f, 20.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    const float progress = std::clamp(t / 2.2f, 0.0f, 1.0f);
    ui.DrawProgressBar(cx - 210.0f, h * 0.72f, 420.0f, 12.0f, progress,
                       {Palette::ElectricCyan, 1.0f}, {0.07f, 0.11f, 0.18f, 1.0f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Mono, "INITIALIZING PROCEDURAL COMBAT SYSTEMS...", cx, h * 0.78f, 15.0f,
                {0.62f, 0.76f, 0.90f, 0.9f}, TextAlign::Center);
}

void GameUI::DrawMainMenu(UIRenderer& ui, GameStateManager& gsm, const GameConfig& cfg,
                          const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();

    // Smooth horizontal vignette so left menu buttons pop without any hard seam
    ui.DrawHorizontalGradientRect(0, 0, w * 0.48f, h,
                                  {0.031f, 0.055f, 0.098f, 0.90f},
                                  {0.031f, 0.055f, 0.098f, 0.00f});

    // Header Title
    ui.DrawString(FontKind::Display, cfg.title, 54.0f, 76.0f, 42.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawString(FontKind::Mono, cfg.subtitle, 56.0f, 106.0f, 18.0f, {Palette::ElectricCyan, 1.0f});

    // Top-right Mode Pill
    ui.DrawBevelPanel(w - 270.0f, 36.0f, 224.0f, 38.0f, 8.0f,
                      {0.05f, 0.09f, 0.16f, 0.88f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawCircle(w - 248.0f, 55.0f, 5.0f, 12, {Palette::RecoveryGreen, 1.0f});
    ui.DrawString(FontKind::Mono, "MODE: OFFLINE TDM", w - 232.0f, 61.0f, 15.0f, {Palette::InterfaceWhite, 1.0f});

    // Left Navigation Stack
    const float bx = 54.0f;
    const float bw = 320.0f;
    const float bh = 52.0f;
    const float gap = 14.0f;
    float by = 172.0f;

    if (ui.DrawButton("PLAY MATCH", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MatchConfiguration);
    }
    by += bh + gap;
    if (ui.DrawButton("DRONE HANGAR", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        hangarPreviewClass_ = cfg.match.playerDrone;
        gsm.TransitionTo(GameState::Hangar);
    }
    by += bh + gap;
    if (ui.DrawButton("ARENA SELECT", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MatchConfiguration);
    }
    by += bh + gap;
    if (ui.DrawButton("SETTINGS", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Settings);
    }
    by += bh + gap;
    if (ui.DrawButton("STATISTICS", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Statistics);
    }
    by += bh + gap;
    if (ui.DrawButton("EXIT GAME", bx, by, bw, bh, mouse, clicked, Palette::EnemyCrimson, false, true)) {
        act.requestSoundClick = true;
        act.requestExitGame = true;
    }

    // Bottom Footer
    ui.DrawLine(54.0f, h - 54.0f, w - 54.0f, h - 54.0f, 1.0f, {Palette::MetallicSteel, 0.8f});
    ui.DrawString(FontKind::Mono, "VERSION " + cfg.version + " // OPENGL 3.3 CORE", 54.0f, h - 26.0f, 14.5f,
                {0.60f, 0.72f, 0.85f, 0.9f});
    ui.DrawString(FontKind::Mono,
                std::string("ACTIVE CHASSIS: ") + ToString(cfg.match.playerDrone) + " [" +
                    cfg.droneClasses[static_cast<size_t>(cfg.match.playerDrone)].role + "]",
                w - 54.0f, h - 26.0f, 14.5f, {Palette::ElectricCyan, 1.0f}, TextAlign::Right);
}

void GameUI::DrawHangar(UIRenderer& ui, GameStateManager& gsm, GameConfig& cfg,
                        const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();

    // Header Bar
    ui.DrawRect(0, 0, w, 70.0f, {0.04f, 0.08f, 0.14f, 0.92f});
    ui.DrawLine(0, 70.0f, w, 70.0f, 1.5f, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Display, "DRONE HANGAR // CHASSIS SELECTION", 44.0f, 45.0f, 24.0f, {Palette::InterfaceWhite, 1.0f});

    if (ui.DrawButton("BACK", w - 196.0f, 14.0f, 152.0f, 42.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MainMenu);
    }

    // Left Drone Cards
    const float cardX = 44.0f;
    const float cardW = 300.0f;
    const float cardH = 116.0f;
    for (int i = 0; i < 3; ++i) {
        const auto cls = static_cast<DroneClass>(i);
        const auto& st = cfg.droneClasses[static_cast<size_t>(i)];
        const float cy = 104.0f + static_cast<float>(i) * (cardH + 18.0f);
        const bool selected = (hangarPreviewClass_ == cls);
        const bool equipped = (cfg.match.playerDrone == cls);
        const glm::vec3 accent = (i == 0) ? Palette::EnergyViolet : (i == 2) ? Palette::WarningAmber : Palette::ElectricCyan;
        const bool hov = (mouse.x >= cardX && mouse.x <= cardX + cardW && mouse.y >= cy && mouse.y <= cy + cardH);

        ui.DrawBevelPanel(cardX, cy, cardW, cardH, 10.0f,
                          selected ? glm::vec4(accent * 0.25f, 0.92f)
                                   : (hov ? glm::vec4(accent * 0.16f + glm::vec3(0.04f), 0.90f)
                                          : glm::vec4(0.055f, 0.095f, 0.165f, 0.88f)),
                          (selected || hov) ? glm::vec4(accent, 0.95f) : glm::vec4(Palette::MetallicSteel, 0.95f),
                          (selected || hov) ? 2.0f : 1.3f);
        ui.DrawRect(cardX, cy, 5.0f, cardH - 10.0f, glm::vec4(accent, (selected || hov) ? 1.0f : 0.55f));
        if (hov && clicked) {
            act.requestSoundClick = true;
            hangarPreviewClass_ = cls;
        }

        ui.DrawString(FontKind::Display, st.name, cardX + 20.0f, cy + 40.0f, 22.0f, {Palette::InterfaceWhite, 1.0f});
        ui.DrawString(FontKind::Mono, st.role, cardX + cardW - 16.0f, cy + 36.0f, 13.5f,
                      equipped ? glm::vec4(Palette::RecoveryGreen, 1.0f) : glm::vec4(accent, 1.0f),
                      TextAlign::Right);
        if (equipped) {
            ui.DrawString(FontKind::Mono, "[EQUIPPED]", cardX + cardW - 16.0f, cy + 58.0f, 12.5f,
                          {Palette::RecoveryGreen, 1.0f}, TextAlign::Right);
        }
        ui.DrawString(FontKind::Mono,
                      "HP " + FormatFloat(st.maxHealth, 0) + " | SP " + FormatFloat(st.maxShield, 0) +
                          " | SPD " + FormatFloat(st.maxSpeed, 0) + " | DMG " + FormatFloat(st.energyDamage, 0),
                      cardX + 20.0f, cy + 94.0f, 13.0f, {0.75f, 0.88f, 0.98f, 0.95f});
    }

    // Right Telemetry Panel
    const auto& selStats = cfg.droneClasses[static_cast<size_t>(hangarPreviewClass_)];
    const float rx = w - 354.0f;
    ui.DrawBevelPanel(rx, 104.0f, 310.0f, 440.0f, 12.0f,
                      {0.045f, 0.085f, 0.15f, 0.90f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Display, selStats.name + " TELEMETRY", rx + 20.0f, 138.0f, 18.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawLine(rx + 20.0f, 152.0f, rx + 290.0f, 152.0f, 1.0f, {Palette::MetallicSteel, 1.0f});

    auto drawStatBar = [&](const std::string& name, float val, float maxVal, const std::string& unit,
                           const glm::vec3& col, float y) {
        ui.DrawString(FontKind::Mono, name, rx + 20.0f, y, 14.0f, {Palette::InterfaceWhite, 0.95f});
        ui.DrawString(FontKind::Mono, FormatFloat(val, 0) + " " + unit, rx + 290.0f, y, 14.0f, {col, 1.0f}, TextAlign::Right);
        ui.DrawProgressBar(rx + 20.0f, y + 8.0f, 270.0f, 12.0f, val / maxVal,
                           {col, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.8f});
    };

    drawStatBar("HULL INTEGRITY", selStats.maxHealth, 160.0f, "HP", Palette::RecoveryGreen, 184.0f);
    drawStatBar("SHIELD CAPACITY", selStats.maxShield, 110.0f, "SP", Palette::ElectricCyan, 240.0f);
    drawStatBar("MAX FLIGHT SPEED", selStats.maxSpeed, 20.0f, "M/S", Palette::EnergyViolet, 296.0f);
    drawStatBar("ENERGY DAMAGE", selStats.energyDamage, 28.0f, "DMG", Palette::WarningAmber, 352.0f);

    ui.DrawString(FontKind::Mono, "ROLE: " + selStats.role, rx + 20.0f, 412.0f, 14.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Mono, "[1] PULSE EMITTER (RAPID)", rx + 20.0f, 444.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[2] CHARGED ORB (SPLASH)", rx + 20.0f, 468.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[Q] ENERGY SHIELD DOME", rx + 20.0f, 492.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[E] CORE OVERCHARGE SURGE", rx + 20.0f, 516.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});

    // Bottom Equip Button & Hint
    const bool alreadyEquipped = (cfg.match.playerDrone == hangarPreviewClass_);
    const std::string equipLabel = alreadyEquipped ? "EQUIPPED" : ("EQUIP " + selStats.name);
    if (ui.DrawButton(equipLabel, rx, 566.0f, 310.0f, 56.0f, mouse, clicked,
                      alreadyEquipped ? Palette::RecoveryGreen : Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        cfg.match.playerDrone = hangarPreviewClass_;
        act.requestSaveSelectedDrone = true;
    }

    ui.DrawString(FontKind::Mono, "DRAG LEFT MOUSE TO ROTATE 3D DRONE PREVIEW", w * 0.5f, h - 32.0f, 14.0f,
                {0.62f, 0.76f, 0.90f, 0.85f}, TextAlign::Center);
}

void GameUI::DrawMatchConfig(UIRenderer& ui, GameStateManager& gsm, GameConfig& cfg,
                             const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 0.94f});
    ui.DrawRect(0, 0, w, 70.0f, {0.04f, 0.08f, 0.14f, 0.96f});
    ui.DrawString(FontKind::Display, "ARENA & MATCH CONFIGURATION", 48.0f, 45.0f, 24.0f, {Palette::InterfaceWhite, 1.0f});

    if (ui.DrawButton("BACK", w - 196.0f, 14.0f, 152.0f, 42.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MainMenu);
    }

    // Left: Neon Foundry Map Preview Card
    const float lx = 64.0f, ly = 112.0f, lw = 540.0f, lh = 460.0f;
    ui.DrawBevelPanel(lx, ly, lw, lh, 14.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::ElectricCyan, 0.85f}, 1.8f);
    ui.DrawString(FontKind::Display, "ARENA: NEON FOUNDRY", lx + 24.0f, ly + 38.0f, 20.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Mono, "80M x 60M x 12M // SYMMETRICAL 4v4 TDM", lx + 24.0f, ly + 62.0f, 14.0f, {0.75f, 0.86f, 0.95f, 1.0f});

    // Schematic Map Diagram inside preview card
    const float mx = lx + 50.0f, my = ly + 92.0f, mw = 440.0f, mh = 280.0f;
    ui.DrawRect(mx, my, mw, mh, {0.03f, 0.055f, 0.10f, 1.0f});
    ui.DrawRectOutline(mx, my, mw, mh, 2.0f, {Palette::ElectricCyan, 0.8f});
    ui.DrawRect(mx + 12.0f, my + 70.0f, 64.0f, 140.0f, {Palette::ElectricCyan, 0.25f});
    ui.DrawRect(mx + mw - 76.0f, my + 70.0f, 64.0f, 140.0f, {Palette::EnemyCrimson, 0.25f});
    ui.DrawRect(mx + 95.0f, my + 10.0f, 250.0f, 42.0f, {Palette::MetallicSteel, 0.7f});
    ui.DrawRect(mx + 95.0f, my + mh - 52.0f, 250.0f, 42.0f, {Palette::MetallicSteel, 0.7f});
    ui.DrawCircle(mx + mw * 0.5f, my + 31.0f, 12.0f, 16, {Palette::RecoveryGreen, 0.9f});
    ui.DrawCircle(mx + mw * 0.5f, my + mh - 31.0f, 12.0f, 16, {Palette::RecoveryGreen, 0.9f});
    ui.DrawCircle(mx + mw * 0.5f, my + mh * 0.5f, 26.0f, 24, {Palette::ElectricCyan, 0.75f});
    ui.DrawString(FontKind::Mono, "BLUE BASE", mx + 44.0f, my + 145.0f, 12.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, "REACTOR", mx + mw * 0.5f, my + mh * 0.5f + 4.0f, 12.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, "RED BASE", mx + mw - 44.0f, my + 145.0f, 12.0f, {Palette::EnemyCrimson, 1.0f}, TextAlign::Center);

    ui.DrawString(FontKind::Mono, "GAME MODE: OFFLINE TEAM DEATHMATCH (4v4)", lx + 24.0f, ly + 412.0f, 15.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawString(FontKind::Mono, "ROSTER: YOU + 3 AI ALLIES VS 4 AI OPPONENTS", lx + 24.0f, ly + 436.0f, 14.0f, {0.70f, 0.84f, 0.94f, 1.0f});

    // Right: Match Parameters
    const float rx = 640.0f, ry = 112.0f, rw = w - 704.0f;
    ui.DrawBevelPanel(rx, ry, rw, 460.0f, 14.0f, {0.05f, 0.09f, 0.16f, 0.92f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Display, "MATCH PARAMETERS", rx + 26.0f, ry + 38.0f, 20.0f, {Palette::InterfaceWhite, 1.0f});

    int delta = 0;
    if (ui.DrawStepper("AI DIFFICULTY", ToString(cfg.match.difficulty), rx + 26.0f, ry + 86.0f, rw - 52.0f, 44.0f, mouse, clicked, delta, Palette::WarningAmber)) {
        act.requestSoundClick = true;
        int idx = (static_cast<int>(cfg.match.difficulty) + delta + 3) % 3;
        cfg.match.difficulty = static_cast<AIDifficulty>(idx);
    }

    const int durMin = static_cast<int>(std::round(cfg.match.durationSeconds / 60.0f));
    if (ui.DrawStepper("MATCH DURATION", std::to_string(durMin) + " MINUTES", rx + 26.0f, ry + 154.0f, rw - 52.0f, 44.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const std::array<int, 5> opts{2, 3, 5, 8, 10};
        int pos = 2;
        for (int i = 0; i < 5; ++i) if (opts[i] == durMin) pos = i;
        pos = (pos + delta + 5) % 5;
        cfg.match.durationSeconds = static_cast<float>(opts[pos] * 60);
    }

    if (ui.DrawStepper("SCORE LIMIT", std::to_string(cfg.match.scoreLimit) + " ELIMS", rx + 26.0f, ry + 222.0f, rw - 52.0f, 44.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const std::array<int, 5> opts{10, 15, 25, 35, 50};
        int pos = 2;
        for (int i = 0; i < 5; ++i) if (opts[i] == cfg.match.scoreLimit) pos = i;
        pos = (pos + delta + 5) % 5;
        cfg.match.scoreLimit = opts[pos];
    }

    if (ui.DrawStepper("YOUR DRONE", ToString(cfg.match.playerDrone), rx + 26.0f, ry + 290.0f, rw - 52.0f, 44.0f, mouse, clicked, delta, Palette::ElectricCyan)) {
        act.requestSoundClick = true;
        int idx = (static_cast<int>(cfg.match.playerDrone) + delta + 3) % 3;
        cfg.match.playerDrone = static_cast<DroneClass>(idx);
    }

    if (ui.DrawStepper("BOT-ONLY TEST", cfg.match.botOnlyMode ? "ON (SPECTATE)" : "OFF (PILOT)", rx + 26.0f, ry + 358.0f, rw - 52.0f, 44.0f, mouse, clicked, delta, Palette::EnergyViolet)) {
        act.requestSoundClick = true;
        cfg.match.botOnlyMode = !cfg.match.botOnlyMode;
    }

    // Deploy CTA
    if (ui.DrawButton("DEPLOY TO ARENA", w * 0.5f - 180.0f, h - 102.0f, 360.0f, 58.0f, mouse, clicked, Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        act.requestStartDeploy = true;
    }
}

void GameUI::DrawLoading(UIRenderer& ui) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {Palette::VoidBlack, 1.0f});
    ui.DrawString(FontKind::Display, "DEPLOYING TO NEON FOUNDRY...", w * 0.5f, h * 0.5f, 28.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
}

void GameUI::DrawGameplayHUD(UIRenderer& ui, GameState state, const MatchManager& match,
                             const Camera& camera, CameraMode camMode, EmitterType emitter,
                             bool expandedMinimap, const GameConfig& cfg) {
    const float w = ui.Width(), h = ui.Height();
    const Drone* player = match.PlayerDrone();
    if (!player) return;

    // 1. Projected World-Space Nameplates & Health Bars for visible drones
    const glm::mat4 viewProj = camera.ProjectionMatrix() * camera.ViewMatrix();
    for (const auto& d : match.Drones()) {
        if (!d.alive || d.isPlayer || d.id == player->id) continue;
        const float dist = glm::length(d.position - camera.Position());
        if (dist > 55.0f) continue;

        glm::vec2 sp;
        if (ProjectToScreen(d.position + glm::vec3(0.0f, 1.35f, 0.0f), viewProj, w, h, sp)) {
            const glm::vec3 col = (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
            ui.DrawString(FontKind::Mono, d.name, sp.x, sp.y - 12.0f, 12.5f, {col, 0.95f}, TextAlign::Center);
            const float hpFrac = d.health / std::max(d.stats.maxHealth, 1.0f);
            const float shFrac = d.shield / std::max(d.stats.maxShield, 1.0f);
            ui.DrawProgressBar(sp.x - 28.0f, sp.y - 6.0f, 56.0f, 5.0f, hpFrac,
                               {col, 0.95f}, {0.05f, 0.08f, 0.14f, 0.8f}, {0.2f, 0.3f, 0.4f, 0.6f});
            if (d.stats.maxShield > 0.0f) {
                ui.DrawRect(sp.x - 28.0f, sp.y - 10.0f, 56.0f * shFrac, 3.0f, {Palette::InterfaceWhite, 0.85f});
            }
        }
    }

    // 2. First-Person Sensor Overlay if in First-Person Mode
    if (camMode == CameraMode::FirstPerson && player->alive && state == GameState::Playing) {
        DrawFirstPersonOverlay(ui, *player, match);
    }

    // 3. Top-Center Team Scoreboard & Match Timer
    const float scW = 376.0f, scX = w * 0.5f - scW * 0.5f;
    ui.DrawBevelPanel(scX, 14.0f, scW, 50.0f, 10.0f, {0.04f, 0.075f, 0.14f, 0.86f}, {Palette::MetallicSteel, 0.95f});
    ui.DrawRect(scX + 16.0f, 22.0f, 102.0f, 34.0f, {0.03f, 0.19f, 0.31f, 0.9f});
    ui.DrawString(FontKind::Display, "BLUE " + std::to_string(match.BlueScore()), scX + 67.0f, 46.0f, 19.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, FormatClock(match.MatchTimeRemaining()), w * 0.5f, 47.0f, 22.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    ui.DrawRect(scX + scW - 118.0f, 22.0f, 102.0f, 34.0f, {0.28f, 0.06f, 0.13f, 0.9f});
    ui.DrawString(FontKind::Display, "RED " + std::to_string(match.RedScore()), scX + scW - 67.0f, 46.0f, 19.0f, {Palette::EnemyCrimson, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, "TARGET SCORE: " + std::to_string(match.ScoreLimit()), w * 0.5f, 80.0f, 12.5f, {0.72f, 0.84f, 0.96f, 0.9f}, TextAlign::Center);

    // 4. Top-Left Player Stats & Kill Feed
    ui.DrawBevelPanel(20.0f, 16.0f, 245.0f, 40.0f, 8.0f, {0.04f, 0.075f, 0.14f, 0.84f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono,
                "ELIMS: " + std::to_string(player->eliminations) + "  |  DEATHS: " + std::to_string(player->deaths),
                34.0f, 42.0f, 15.0f, {Palette::InterfaceWhite, 1.0f});

    float kfY = 66.0f;
    for (const auto& kf : match.KillFeed()) {
        ui.DrawRect(20.0f, kfY, 278.0f, 22.0f, {0.03f, 0.06f, 0.11f, 0.72f});
        const glm::vec3 kCol = (kf.killerTeam == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
        const glm::vec3 vCol = (kf.victimTeam == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
        ui.DrawString(FontKind::Mono, kf.killerName, 28.0f, kfY + 16.0f, 12.5f, {kCol, 1.0f});
        ui.DrawString(FontKind::Mono, (kf.weapon == EmitterType::ChargedOrb) ? "[ORB]" : "[PULSE]",
                    138.0f, kfY + 16.0f, 11.5f, {Palette::WarningAmber, 0.95f}, TextAlign::Center);
        ui.DrawString(FontKind::Mono, kf.victimName, 290.0f, kfY + 16.0f, 12.5f, {vCol, 1.0f}, TextAlign::Right);
        kfY += 25.0f;
    }

    // 5. Minimap
    DrawMinimap(ui, match, *player, expandedMinimap);

    // 6. Dynamic Crosshair & Hit Marker
    if (player->alive && state == GameState::Playing) {
        const float cx = w * 0.5f, cy = h * 0.5f;
        const glm::vec3 retCol = (emitter == EmitterType::ChargedOrb) ? Palette::EnergyViolet : Palette::ElectricCyan;
        const float spread = player->boosting ? 22.0f : (player->precisionAim ? 11.0f : 15.0f);
        ui.DrawRing(cx, cy, spread, 1.6f, 24, {retCol, 0.80f});
        ui.DrawCircle(cx, cy, 2.2f, 10, {Palette::InterfaceWhite, 0.95f});
        ui.DrawLine(cx - spread - 7.0f, cy, cx - spread - 2.0f, cy, 1.8f, {retCol, 0.9f});
        ui.DrawLine(cx + spread + 2.0f, cy, cx + spread + 7.0f, cy, 1.8f, {retCol, 0.9f});

        if (match.PlayerHitMarkerTimer() > 0.0f) {
            const float a = std::clamp(match.PlayerHitMarkerTimer() / 0.24f, 0.0f, 1.0f);
            ui.DrawLine(cx - 12, cy - 12, cx - 5, cy - 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx + 12, cy - 12, cx + 5, cy - 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx - 12, cy + 12, cx - 5, cy + 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx + 12, cy + 12, cx + 5, cy + 5, 2.4f, {Palette::WarningAmber, a});
        }
        if (match.PlayerKillConfirmTimer() > 0.0f) {
            ui.DrawString(FontKind::Display, "ELIMINATION CONFIRMED +100", cx, cy + 48.0f, 16.0f,
                        {Palette::EnemyCrimson, std::min(1.0f, match.PlayerKillConfirmTimer())}, TextAlign::Center);
        }
    }

    // 7. Bottom-Left: Hull, Shield, Boost, Camera
    const float blY = h - 130.0f;
    ui.DrawBevelPanel(20.0f, blY, 336.0f, 112.0f, 10.0f, {0.04f, 0.075f, 0.14f, 0.88f}, {Palette::MetallicSteel, 1.0f});
    const float hpPct = player->health / std::max(player->stats.maxHealth, 1.0f);
    const float shPct = player->shield / std::max(player->stats.maxShield, 1.0f);
    ui.DrawString(FontKind::Mono, "HULL", 34.0f, blY + 28.0f, 14.5f, {Palette::RecoveryGreen, 1.0f});
    ui.DrawProgressBar(110.0f, blY + 15.0f, 178.0f, 14.0f, hpPct, {Palette::RecoveryGreen, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(hpPct * 100.0f, 0) + "%", 342.0f, blY + 28.0f, 14.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    ui.DrawString(FontKind::Mono, "SHIELD", 34.0f, blY + 58.0f, 14.5f, {Palette::ElectricCyan, 1.0f});
    ui.DrawProgressBar(110.0f, blY + 45.0f, 178.0f, 14.0f, shPct, {Palette::ElectricCyan, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(shPct * 100.0f, 0) + "%", 342.0f, blY + 58.0f, 14.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    ui.DrawRect(34.0f, blY + 76.0f, 146.0f, 24.0f, player->boosting ? glm::vec4(Palette::ElectricCyan, 0.35f) : glm::vec4(0.08f, 0.14f, 0.22f, 0.9f));
    ui.DrawString(FontKind::Mono, player->boosting ? "BOOSTING [SHIFT]" : "BOOST READY", 107.0f, blY + 93.0f, 12.5f,
                {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawRect(190.0f, blY + 76.0f, 152.0f, 24.0f, {0.10f, 0.11f, 0.22f, 0.9f});
    ui.DrawString(FontKind::Mono, (camMode == CameraMode::ThirdPerson) ? "3RD PERSON [V]" : "1ST PERSON [V]",
                266.0f, blY + 93.0f, 12.5f, {Palette::EnergyViolet, 1.0f}, TextAlign::Center);

    // 8. Bottom-Right: Emitter, Energy, Abilities [Q] & [E]
    const float brX = w - 356.0f, brY = h - 130.0f;
    ui.DrawBevelPanel(brX, brY, 336.0f, 112.0f, 10.0f, {0.04f, 0.075f, 0.14f, 0.88f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Mono,
                (emitter == EmitterType::Pulse) ? "PULSE EMITTER [1] | ORB [2]" : "CHARGED ORB [2] | PULSE [1]",
                brX + 16.0f, brY + 28.0f, 14.0f, {Palette::InterfaceWhite, 1.0f});

    const float enPct = player->energy / std::max(player->stats.maxEnergy, 1.0f);
    ui.DrawString(FontKind::Mono, "ENERGY", brX + 16.0f, brY + 58.0f, 14.5f, {Palette::EnergyViolet, 1.0f});
    ui.DrawProgressBar(brX + 94.0f, brY + 45.0f, 178.0f, 14.0f, enPct, {Palette::EnergyViolet, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(enPct * 100.0f, 0) + "%", brX + 322.0f, brY + 58.0f, 14.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    const std::string qText = player->shieldAbilityActive ? ("SHIELD ON " + FormatFloat(player->shieldAbilityTimer, 1) + "s")
                            : (player->shieldAbilityCooldown > 0.0f) ? ("[Q] CD " + FormatFloat(player->shieldAbilityCooldown, 1) + "s")
                                                                     : "[Q] SHIELD READY";
    const std::string eText = player->surgeActive ? ("SURGE ON " + FormatFloat(player->surgeTimer, 1) + "s")
                            : (player->surgeCooldown > 0.0f) ? ("[E] CD " + FormatFloat(player->surgeCooldown, 1) + "s")
                                                             : "[E] SURGE READY";
    ui.DrawRect(brX + 16.0f, brY + 76.0f, 146.0f, 24.0f,
                player->shieldAbilityActive ? glm::vec4(Palette::ElectricCyan, 0.35f) : glm::vec4(0.07f, 0.15f, 0.22f, 0.9f));
    ui.DrawString(FontKind::Mono, qText, brX + 89.0f, brY + 93.0f, 12.5f,
                (player->shieldAbilityCooldown <= 0.0f) ? glm::vec4(Palette::ElectricCyan, 1.0f) : glm::vec4(0.7f, 0.78f, 0.88f, 1.0f),
                TextAlign::Center);
    ui.DrawRect(brX + 174.0f, brY + 76.0f, 146.0f, 24.0f,
                player->surgeActive ? glm::vec4(Palette::EnergyViolet, 0.35f) : glm::vec4(0.14f, 0.10f, 0.16f, 0.9f));
    ui.DrawString(FontKind::Mono, eText, brX + 247.0f, brY + 93.0f, 12.5f,
                (player->surgeCooldown <= 0.0f) ? glm::vec4(Palette::WarningAmber, 1.0f) : glm::vec4(0.7f, 0.78f, 0.88f, 1.0f),
                TextAlign::Center);

    // 9. Status Banners (Countdown, Respawn, Spawn Protection, Recharge Pad)
    if (state == GameState::Countdown) {
        const int cdNum = std::max(1, static_cast<int>(std::ceil(match.CountdownRemaining())));
        ui.DrawRing(w * 0.5f, h * 0.42f, 70.0f, 5.0f, 36, {Palette::ElectricCyan, 0.95f},
                    std::fmod(match.CountdownRemaining(), 1.0f));
        ui.DrawString(FontKind::Display, std::to_string(cdNum), w * 0.5f, h * 0.42f + 22.0f, 64.0f,
                    {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
        ui.DrawString(FontKind::Mono, "SYSTEMS CALIBRATING // PREPARE FOR LAUNCH", w * 0.5f, h * 0.56f, 18.0f,
                    {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    } else if (!player->alive) {
        ui.DrawBevelPanel(w * 0.5f - 210.0f, h * 0.36f, 420.0f, 92.0f, 12.0f,
                          {0.12f, 0.04f, 0.08f, 0.88f}, {Palette::EnemyCrimson, 1.0f});
        ui.DrawString(FontKind::Display, "DRONE DESTROYED", w * 0.5f, h * 0.36f + 36.0f, 24.0f, {Palette::EnemyCrimson, 1.0f}, TextAlign::Center);
        ui.DrawString(FontKind::Mono, "RECONSTRUCTING IN " + FormatFloat(player->respawnTimer, 1) + " SECONDS",
                    w * 0.5f, h * 0.36f + 68.0f, 16.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    } else if (player->spawnProtectionTimer > 0.0f) {
        ui.DrawString(FontKind::Mono, "SPAWN PROTECTION: " + FormatFloat(player->spawnProtectionTimer, 1) + "S",
                    w * 0.5f, h - 146.0f, 14.0f, {Palette::RecoveryGreen, 1.0f}, TextAlign::Center);
    } else if (player->inRechargeZone) {
        ui.DrawString(FontKind::Mono, "RECHARGE STATION ACTIVE // +ENERGY & +SHIELD",
                    w * 0.5f, h - 146.0f, 14.0f, {Palette::RecoveryGreen, 1.0f}, TextAlign::Center);
    }

    if (cfg.match.botOnlyMode) {
        ui.DrawString(FontKind::Mono, "[BOT-ONLY SPECTATOR MODE ACTIVE]", w * 0.5f, 102.0f, 14.0f,
                    {Palette::WarningAmber, 1.0f}, TextAlign::Center);
    }
}

void GameUI::DrawFirstPersonOverlay(UIRenderer& ui, const Drone& player, const MatchManager& /*match*/) {
    const float w = ui.Width(), h = ui.Height();
    const glm::vec4 cyan(Palette::ElectricCyan, 0.55f);

    // Visor corner brackets
    ui.DrawLine(34, 80, 34, 34, 2.5f, cyan); ui.DrawLine(34, 34, 100, 34, 2.5f, cyan);
    ui.DrawLine(w - 34, 80, w - 34, 34, 2.5f, cyan); ui.DrawLine(w - 34, 34, w - 100, 34, 2.5f, cyan);
    ui.DrawLine(34, h - 80, 34, h - 34, 2.5f, cyan); ui.DrawLine(34, h - 34, 100, h - 34, 2.5f, cyan);
    ui.DrawLine(w - 34, h - 80, w - 34, h - 34, 2.5f, cyan); ui.DrawLine(w - 34, h - 34, w - 100, h - 34, 2.5f, cyan);

    // Speed & Altitude Tapes
    ui.DrawRect(54.0f, h * 0.5f - 80.0f, 88.0f, 160.0f, {0.03f, 0.06f, 0.12f, 0.65f});
    ui.DrawString(FontKind::Mono, "SPD m/s", 64.0f, h * 0.5f - 54.0f, 13.0f, {0.7f, 0.85f, 0.95f, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(glm::length(player.velocity), 1), 64.0f, h * 0.5f + 6.0f, 22.0f, {Palette::ElectricCyan, 1.0f});

    ui.DrawRect(w - 142.0f, h * 0.5f - 80.0f, 88.0f, 160.0f, {0.03f, 0.06f, 0.12f, 0.65f});
    ui.DrawString(FontKind::Mono, "ALT (m)", w - 132.0f, h * 0.5f - 54.0f, 13.0f, {0.7f, 0.85f, 0.95f, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(player.position.y, 1), w - 132.0f, h * 0.5f + 6.0f, 22.0f, {Palette::ElectricCyan, 1.0f});

    // Heading readout & artificial horizon ticks
    int deg = static_cast<int>(std::round(glm::degrees(player.yaw))) % 360;
    if (deg < 0) deg += 360;
    ui.DrawRect(w * 0.5f - 80.0f, 92.0f, 160.0f, 24.0f, {0.03f, 0.06f, 0.12f, 0.72f});
    ui.DrawString(FontKind::Mono, "HDG " + std::to_string(deg) + " DEG", w * 0.5f, 109.0f, 13.5f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    const float pitchOff = std::clamp(player.pitch * 90.0f, -60.0f, 60.0f);
    ui.DrawLine(w * 0.5f - 150.0f, h * 0.5f + pitchOff, w * 0.5f - 90.0f, h * 0.5f + pitchOff, 1.8f, cyan);
    ui.DrawLine(w * 0.5f + 90.0f, h * 0.5f + pitchOff, w * 0.5f + 150.0f, h * 0.5f + pitchOff, 1.8f, cyan);
}

void GameUI::DrawMinimap(UIRenderer& ui, const MatchManager& match, const Drone& player, bool expanded) {
    const float w = ui.Width(), h = ui.Height();
    const float mw = expanded ? 320.0f : 168.0f;
    const float mh = expanded ? 240.0f : 126.0f;
    const float mx = expanded ? (w * 0.5f - mw * 0.5f) : (w - mw - 20.0f);
    const float my = expanded ? (h * 0.5f - mh * 0.5f) : 18.0f;

    ui.DrawBevelPanel(mx, my, mw, mh, 10.0f, {0.035f, 0.065f, 0.125f, 0.86f}, {Palette::ElectricCyan, 0.75f});

    auto worldToMap = [&](const glm::vec3& p) -> glm::vec2 {
        const float nx = (p.x + 40.0f) / 80.0f;
        const float nz = (p.z + 30.0f) / 60.0f;
        return {mx + 8.0f + nx * (mw - 16.0f), my + 8.0f + nz * (mh - 16.0f)};
    };

    // Obstacles & Reactor
    for (const auto& box : match.GetArena().StaticBoxes()) {
        if (box.tag == "pipe") continue;
        const glm::vec2 tl = worldToMap(box.min);
        const glm::vec2 br = worldToMap(box.max);
        ui.DrawRect(tl.x, tl.y, std::max(2.0f, br.x - tl.x), std::max(2.0f, br.y - tl.y), {Palette::MetallicSteel, 0.75f});
    }
    const glm::vec2 rc = worldToMap(match.GetArena().ReactorPos());
    ui.DrawCircle(rc.x, rc.y, expanded ? 12.0f : 6.0f, 16, {Palette::ElectricCyan, 0.85f});
    for (const auto& rs : match.GetArena().RechargeStations()) {
        const glm::vec2 rp = worldToMap(rs.position);
        ui.DrawCircle(rp.x, rp.y, expanded ? 7.0f : 4.0f, 12, {Palette::RecoveryGreen, 0.9f});
    }

    // Drones
    for (const auto& d : match.Drones()) {
        if (!d.alive) continue;
        const glm::vec2 dp = worldToMap(d.position);
        if (d.id == player.id) {
            ui.DrawCircle(dp.x, dp.y, expanded ? 6.5f : 4.5f, 12, {Palette::InterfaceWhite, 1.0f});
            const glm::vec3 f = player.FlatForward();
            ui.DrawLine(dp.x, dp.y, dp.x + f.x * (expanded ? 18.0f : 10.0f), dp.y + f.z * (expanded ? 18.0f : 10.0f),
                        2.0f, {Palette::ElectricCyan, 1.0f});
        } else {
            const glm::vec3 c = (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
            ui.DrawCircle(dp.x, dp.y, expanded ? 5.0f : 3.4f, 10, {c, 1.0f});
        }
    }
    ui.DrawString(FontKind::Mono, expanded ? "TACTICAL MAP [M]" : "RADAR [M]", mx + mw * 0.5f, my + mh + 15.0f,
                11.5f, {0.72f, 0.85f, 0.96f, 0.85f}, TextAlign::Center);
}

void GameUI::DrawScoreboardOverlay(UIRenderer& ui, const MatchManager& match, float yStart, float panelH, bool /*isResults*/) {
    const float w = ui.Width();
    const float panelW = std::min(1080.0f, w - 80.0f);
    const float px = w * 0.5f - panelW * 0.5f;
    const float halfW = (panelW - 24.0f) * 0.5f;

    auto drawTeamTable = [&](Team team, float tx) {
        const glm::vec3 tCol = (team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
        const std::string title = (team == Team::Blue) ? "BLUE TEAM" : "RED TEAM";
        ui.DrawBevelPanel(tx, yStart, halfW, panelH, 10.0f, {0.035f, 0.065f, 0.125f, 0.92f}, {tCol, 0.9f}, 1.6f);
        ui.DrawRect(tx, yStart, halfW, 36.0f, {tCol * 0.25f, 0.95f});
        ui.DrawString(FontKind::Display, title, tx + 16.0f, yStart + 24.0f, 16.0f, {tCol, 1.0f});
        ui.DrawString(FontKind::Mono, "E   D   A   DMG   SCORE", tx + halfW - 14.0f, yStart + 24.0f, 13.0f,
                    {Palette::InterfaceWhite, 0.9f}, TextAlign::Right);

        std::vector<const Drone*> teamDrones;
        for (const auto& d : match.Drones()) {
            if (d.team == team) teamDrones.push_back(&d);
        }
        std::sort(teamDrones.begin(), teamDrones.end(), [](const Drone* a, const Drone* b) {
            return (a->score != b->score) ? (a->score > b->score) : (a->eliminations > b->eliminations);
        });

        float ry = yStart + 46.0f;
        const float rowH = std::min(52.0f, (panelH - 58.0f) / 4.0f);
        for (const Drone* d : teamDrones) {
            const glm::vec4 rowBg = d->isPlayer ? glm::vec4(0.08f, 0.22f, 0.34f, 0.95f)
                                                : glm::vec4(0.055f, 0.09f, 0.16f, 0.85f);
            ui.DrawRect(tx + 8.0f, ry, halfW - 16.0f, rowH - 6.0f, rowBg);
            if (d->isPlayer) {
                ui.DrawRectOutline(tx + 8.0f, ry, halfW - 16.0f, rowH - 6.0f, 1.2f, {Palette::ElectricCyan, 1.0f});
            }
            ui.DrawString(FontKind::Mono, d->name + " [" + ToString(d->droneClass) + "]",
                        tx + 18.0f, ry + rowH * 0.56f, 13.5f, {Palette::InterfaceWhite, 1.0f});

            char statsBuf[64];
            std::snprintf(statsBuf, sizeof(statsBuf), "%2d  %2d  %2d  %4d   %4d",
                          d->eliminations, d->deaths, d->assists, static_cast<int>(d->damageDealt), d->score);
            ui.DrawString(FontKind::Mono, statsBuf, tx + halfW - 16.0f, ry + rowH * 0.56f, 13.5f,
                        {tCol, 1.0f}, TextAlign::Right);
            ry += rowH;
        }
    };

    drawTeamTable(Team::Blue, px);
    drawTeamTable(Team::Red, px + halfW + 24.0f);
}

void GameUI::DrawPauseMenu(UIRenderer& ui, GameStateManager& gsm,
                           const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.02f, 0.04f, 0.08f, 0.72f});

    const float pw = 380.0f, ph = 420.0f;
    const float px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f;
    ui.DrawBevelPanel(px, py, pw, ph, 14.0f, {0.045f, 0.085f, 0.15f, 0.96f}, {Palette::ElectricCyan, 0.9f}, 2.0f);
    ui.DrawString(FontKind::Display, "MATCH PAUSED", w * 0.5f, py + 44.0f, 24.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);

    float by = py + 76.0f;
    const float bw = pw - 56.0f, bh = 50.0f, bx = px + 28.0f;
    if (ui.DrawButton("RESUME MATCH", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Playing);
    }
    by += 62.0f;
    if (ui.DrawButton("SETTINGS", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Settings);
    }
    by += 62.0f;
    if (ui.DrawButton("RESTART MATCH", bx, by, bw, bh, mouse, clicked, Palette::WarningAmber)) {
        act.requestSoundClick = true;
        act.requestRestartMatch = true;
    }
    by += 62.0f;
    if (ui.DrawButton("RETURN TO LOBBY", bx, by, bw, bh, mouse, clicked)) {
        act.requestSoundClick = true;
        act.requestReturnToLobby = true;
    }
    by += 62.0f;
    if (ui.DrawButton("EXIT GAME", bx, by, bw, bh, mouse, clicked, Palette::EnemyCrimson, false, true)) {
        act.requestSoundClick = true;
        act.requestExitGame = true;
    }
}

void GameUI::DrawSettings(UIRenderer& ui, GameStateManager& gsm, GameConfig& pending,
                          const glm::vec2& mouse, bool mouseDown, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 0.96f});
    ui.DrawRect(0, 0, w, 70.0f, {0.04f, 0.08f, 0.14f, 0.98f});
    ui.DrawString(FontKind::Display, "SETTINGS & PREFERENCES", 48.0f, 45.0f, 24.0f, {Palette::InterfaceWhite, 1.0f});

    const float boxW = std::min(1080.0f, w - 80.0f);
    const float boxX = w * 0.5f - boxW * 0.5f;
    ui.DrawBevelPanel(boxX, 94.0f, boxW, h - 196.0f, 14.0f, {0.045f, 0.085f, 0.15f, 0.92f}, {Palette::MetallicSteel, 1.0f});

    const float colW = (boxW - 96.0f) * 0.5f;
    const float c1X = boxX + 32.0f;
    const float c2X = boxX + 64.0f + colW;

    ui.DrawString(FontKind::Display, "DISPLAY & GRAPHICS", c1X, 134.0f, 17.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Display, "CONTROLS, AUDIO & AI", c2X, 134.0f, 17.0f, {Palette::EnergyViolet, 1.0f});

    int delta = 0;
    const std::string resText = std::to_string(pending.graphics.width) + " x " + std::to_string(pending.graphics.height);
    if (ui.DrawStepper("RESOLUTION", resText, c1X, 158.0f, colW, 40.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const std::array<std::pair<int, int>, 3> resOpts{{{1280, 720}, {1600, 900}, {1920, 1080}}};
        int pos = 0;
        for (int i = 0; i < 3; ++i) if (resOpts[i].first == pending.graphics.width) pos = i;
        pos = (pos + delta + 3) % 3;
        pending.graphics.width = resOpts[pos].first;
        pending.graphics.height = resOpts[pos].second;
    }

    if (ui.DrawStepper("FULLSCREEN", pending.graphics.fullscreen ? "ON" : "OFF", c1X, 214.0f, colW, 40.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        pending.graphics.fullscreen = !pending.graphics.fullscreen;
    }

    if (ui.DrawStepper("GRAPHICS QUALITY", ToString(pending.graphics.graphicsQuality), c1X, 270.0f, colW, 40.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.graphics.graphicsQuality) + delta + 3) % 3;
        Configuration::ApplyQualityPreset(pending.graphics, static_cast<QualityLevel>(idx));
    }

    if (ui.DrawStepper("PARTICLE QUALITY", ToString(pending.graphics.particleQuality), c1X, 326.0f, colW, 40.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.graphics.particleQuality) + delta + 3) % 3;
        pending.graphics.particleQuality = static_cast<QualityLevel>(idx);
    }

    ui.DrawSlider("FIELD OF VIEW", pending.graphics.fovDegrees, 60.0f, 100.0f,
                  FormatFloat(pending.graphics.fovDegrees, 0) + " DEG",
                  c1X, 382.0f, colW, 40.0f, mouse, mouseDown);

    // Right column
    ui.DrawSlider("MOUSE SENSITIVITY", pending.controls.mouseSensitivity, 0.2f, 3.0f,
                  FormatFloat(pending.controls.mouseSensitivity, 2) + "x",
                  c2X, 158.0f, colW, 40.0f, mouse, mouseDown);

    ui.DrawSlider("MASTER VOLUME", pending.audio.masterVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.masterVolume * 100.0f, 0) + "%",
                  c2X, 214.0f, colW, 40.0f, mouse, mouseDown, Palette::RecoveryGreen);

    ui.DrawSlider("MUSIC VOLUME", pending.audio.musicVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.musicVolume * 100.0f, 0) + "%",
                  c2X, 270.0f, colW, 40.0f, mouse, mouseDown, Palette::EnergyViolet);

    ui.DrawSlider("EFFECTS VOLUME", pending.audio.effectsVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.effectsVolume * 100.0f, 0) + "%",
                  c2X, 326.0f, colW, 40.0f, mouse, mouseDown, Palette::ElectricCyan);

    if (ui.DrawStepper("AI DIFFICULTY", ToString(pending.match.difficulty), c2X, 382.0f, colW, 40.0f, mouse, clicked, delta, Palette::WarningAmber)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.match.difficulty) + delta + 3) % 3;
        pending.match.difficulty = static_cast<AIDifficulty>(idx);
    }

    ui.DrawString(FontKind::Mono,
                "CONTROLS: WASD FLY | SPACE/CTRL UP/DOWN | SHIFT BOOST | LMB FIRE | RMB AIM | Q SHIELD | E SURGE | V CAM | F3 DEBUG",
                w * 0.5f, h - 122.0f, 13.0f, {0.72f, 0.84f, 0.96f, 0.9f}, TextAlign::Center);

    // Action Buttons
    const float btnY = h - 82.0f;
    if (ui.DrawButton("APPLY", w * 0.5f - 390.0f, btnY, 220.0f, 50.0f, mouse, clicked, Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        act.requestApplySettings = true;
    }
    if (ui.DrawButton("RESET DEFAULTS", w * 0.5f - 135.0f, btnY, 270.0f, 50.0f, mouse, clicked, Palette::WarningAmber)) {
        act.requestSoundClick = true;
        act.requestResetSettings = true;
    }
    if (ui.DrawButton("BACK", w * 0.5f + 170.0f, btnY, 220.0f, 50.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(gsm.SettingsReturnTarget());
    }
}

void GameUI::DrawResults(UIRenderer& ui, GameStateManager& gsm, const MatchManager& match,
                         const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 0.96f});

    const int winner = match.WinnerTeam();
    const std::string banner = (winner == 0) ? "VICTORY" : (winner == 1) ? "DEFEAT" : "DRAW";
    const glm::vec3 bannerCol = (winner == 0) ? Palette::ElectricCyan : (winner == 1) ? Palette::EnemyCrimson : Palette::WarningAmber;

    ui.DrawRect(0, 0, w, 120.0f, {bannerCol * 0.16f, 0.95f});
    ui.DrawLine(0, 120.0f, w, 120.0f, 2.0f, {bannerCol, 1.0f});
    ui.DrawString(FontKind::Display, banner, w * 0.5f, 64.0f, 46.0f, {bannerCol, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono,
                "FINAL SCORE: BLUE " + std::to_string(match.BlueScore()) + "  -  RED " + std::to_string(match.RedScore()),
                w * 0.5f, 102.0f, 18.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);

    // Summary Cards: MVP & Player Precision
    const float cardW = std::min(520.0f, (w - 110.0f) * 0.5f);
    const float leftX = w * 0.5f - cardW - 12.0f;
    const float rightX = w * 0.5f + 12.0f;
    const Drone& mvp = match.Drones()[static_cast<size_t>(match.MvpDroneId())];
    const Drone* player = match.PlayerDrone();

    ui.DrawBevelPanel(leftX, 138.0f, cardW, 92.0f, 10.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::WarningAmber, 0.9f});
    ui.DrawString(FontKind::Mono, "MATCH MVP", leftX + 20.0f, 164.0f, 13.5f, {Palette::WarningAmber, 1.0f});
    ui.DrawString(FontKind::Display, mvp.name + " [" + ToString(mvp.droneClass) + "]", leftX + 20.0f, 194.0f, 20.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawString(FontKind::Mono,
                "ELIMS " + std::to_string(mvp.eliminations) + " | ASSISTS " + std::to_string(mvp.assists) +
                    " | SCORE " + std::to_string(mvp.score),
                leftX + 20.0f, 218.0f, 13.5f, {0.75f, 0.88f, 0.98f, 1.0f});

    if (player) {
        const float kd = MatchManager::SafeKD(player->eliminations, player->deaths);
        const float acc = MatchManager::SafeAccuracyPercent(player->shotsHit, player->shotsFired);
        ui.DrawBevelPanel(rightX, 138.0f, cardW, 92.0f, 10.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::ElectricCyan, 0.9f});
        ui.DrawString(FontKind::Mono, "YOUR TELEMETRY", rightX + 20.0f, 164.0f, 13.5f, {Palette::ElectricCyan, 1.0f});
        ui.DrawString(FontKind::Display,
                    "K/D " + FormatFloat(kd, 2) + "  |  ACC " + FormatFloat(acc, 1) + "%",
                    rightX + 20.0f, 194.0f, 20.0f, {Palette::InterfaceWhite, 1.0f});
        ui.DrawString(FontKind::Mono,
                    "SHOTS " + std::to_string(player->shotsFired) + " | HITS " + std::to_string(player->shotsHit) +
                        " | DMG " + std::to_string(static_cast<int>(player->damageDealt)),
                    rightX + 20.0f, 218.0f, 13.5f, {0.75f, 0.88f, 0.98f, 1.0f});
    }

    DrawScoreboardOverlay(ui, match, 248.0f, std::max(240.0f, h - 350.0f), true);

    const float btnY = h - 82.0f;
    if (ui.DrawButton("PLAY AGAIN", w * 0.5f - 280.0f, btnY, 260.0f, 52.0f, mouse, clicked, Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        act.requestRestartMatch = true;
    }
    if (ui.DrawButton("RETURN TO HANGAR", w * 0.5f + 20.0f, btnY, 260.0f, 52.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Hangar);
    }
}

void GameUI::DrawStatistics(UIRenderer& ui, GameStateManager& gsm, const CareerStats& stats,
                            const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 0.96f});
    ui.DrawRect(0, 0, w, 70.0f, {0.04f, 0.08f, 0.14f, 0.98f});
    ui.DrawString(FontKind::Display, "CAREER PILOT STATISTICS", 48.0f, 45.0f, 24.0f, {Palette::InterfaceWhite, 1.0f});

    if (ui.DrawButton("BACK", w - 196.0f, 14.0f, 152.0f, 42.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MainMenu);
    }

    const float kd = MatchManager::SafeKD(stats.totalEliminations, stats.totalDeaths);
    const float acc = MatchManager::SafeAccuracyPercent(stats.totalShotsHit, stats.totalShotsFired);

    const std::array<std::pair<std::string, std::string>, 8> cards{{
        {"TOTAL MATCHES", std::to_string(stats.totalMatches)},
        {"WINS / LOSSES / DRAWS", std::to_string(stats.wins) + " / " + std::to_string(stats.losses) + " / " + std::to_string(stats.draws)},
        {"TOTAL ELIMINATIONS", std::to_string(stats.totalEliminations)},
        {"TOTAL DEATHS", std::to_string(stats.totalDeaths)},
        {"CAREER K/D RATIO", FormatFloat(kd, 2)},
        {"CAREER ACCURACY", FormatFloat(acc, 1) + "%"},
        {"BEST MATCH ELIMS", std::to_string(stats.bestMatchEliminations)},
        {"BEST MATCH SCORE", std::to_string(stats.bestMatchScore)}
    }};

    const float cols = 2.0f;
    const float cardW = std::min(480.0f, (w - 140.0f) / cols);
    const float cardH = 98.0f;
    const float startX = w * 0.5f - cardW - 14.0f;

    for (size_t i = 0; i < cards.size(); ++i) {
        const size_t col = i % 2;
        const size_t row = i / 2;
        const float cx = startX + static_cast<float>(col) * (cardW + 28.0f);
        const float cy = 112.0f + static_cast<float>(row) * (cardH + 18.0f);
        ui.DrawBevelPanel(cx, cy, cardW, cardH, 10.0f, {0.05f, 0.09f, 0.16f, 0.92f}, {Palette::MetallicSteel, 1.0f});
        ui.DrawString(FontKind::Mono, cards[i].first, cx + 24.0f, cy + 34.0f, 14.5f, {Palette::ElectricCyan, 1.0f});
        ui.DrawString(FontKind::Display, cards[i].second, cx + 24.0f, cy + 74.0f, 26.0f, {Palette::InterfaceWhite, 1.0f});
    }

    if (ui.DrawButton("RESET CAREER STATS", w * 0.5f - 140.0f, h - 84.0f, 280.0f, 48.0f, mouse, clicked, Palette::EnemyCrimson, false, true)) {
        act.requestSoundClick = true;
        act.requestResetCareerStats = true;
    }
}

void GameUI::DrawDebugOverlay(UIRenderer& ui, GameState state, const MatchManager& match,
                              uint32_t drawCalls, uint32_t culled, size_t particles, const Time& time) {
    const float x = 16.0f, y = 116.0f;
    ui.DrawRect(x, y, 340.0f, 260.0f, {0.02f, 0.04f, 0.08f, 0.85f});
    ui.DrawRectOutline(x, y, 340.0f, 260.0f, 1.0f, {Palette::WarningAmber, 0.9f});

    float ty = y + 20.0f;
    auto line = [&](const std::string& s, const glm::vec3& c = Palette::InterfaceWhite) {
        ui.DrawString(FontKind::Mono, s, x + 10.0f, ty, 13.0f, {c, 1.0f});
        ty += 17.5f;
    };

    line("F3 DEVELOPER DIAGNOSTICS", Palette::WarningAmber);
    line("FPS: " + FormatFloat(static_cast<float>(time.SmoothedFps()), 1) +
         "  (" + FormatFloat(static_cast<float>(time.SmoothedFrameMs()), 2) + " ms)");
    line("STATE: " + std::string(ToString(state)) + "  |  DRAW CALLS: " + std::to_string(drawCalls) +
         " (CULLED: " + std::to_string(culled) + ")");
    line("ACTIVE PROJECTILES: " + std::to_string(match.Projectiles().size()) +
         " | PARTICLES: " + std::to_string(particles));

    if (const Drone* p = match.PlayerDrone()) {
        line("PLAYER POS: (" + FormatFloat(p->position.x, 1) + ", " +
             FormatFloat(p->position.y, 1) + ", " + FormatFloat(p->position.z, 1) + ")");
    }

    int activeDrones = 0;
    for (const auto& d : match.Drones()) if (d.alive) ++activeDrones;
    line("ALIVE DRONES: " + std::to_string(activeDrones) + "/8");

    const auto& ais = match.AIControllers();
    for (size_t i = 0; i < match.Drones().size() && i < ais.size(); ++i) {
        if (match.Drones()[i].isPlayer) continue;
        line("  " + match.Drones()[i].name + ": " + ToString(ais[i].CurrentState()),
             (match.Drones()[i].team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson);
    }
}

} // namespace dw
