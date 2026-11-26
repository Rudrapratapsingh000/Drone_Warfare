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

void DrawMiniDroneSilhouette(UIRenderer& ui, DroneClass cls, float cx, float cy, const glm::vec4& col) {
    if (cls == DroneClass::Phantom) {
        ui.DrawTriangle({cx, cy - 11.0f}, {cx + 6.0f, cy + 7.0f}, {cx - 6.0f, cy + 7.0f}, col);
        ui.DrawTriangle({cx - 3.0f, cy - 2.0f}, {cx - 24.0f, cy + 8.0f}, {cx - 5.0f, cy + 6.0f}, col);
        ui.DrawTriangle({cx + 3.0f, cy - 2.0f}, {cx + 24.0f, cy + 8.0f}, {cx + 5.0f, cy + 6.0f}, col);
    } else if (cls == DroneClass::Vanguard) {
        ui.DrawRect(cx - 8.0f, cy - 7.0f, 16.0f, 14.0f, col);
        ui.DrawRing(cx - 17.0f, cy, 7.0f, 2.2f, 14, col);
        ui.DrawRing(cx + 17.0f, cy, 7.0f, 2.2f, 14, col);
        ui.DrawCircle(cx, cy - 1.0f, 3.2f, 10, {Palette::InterfaceWhite, 0.9f});
    } else {
        ui.DrawRect(cx - 11.0f, cy - 9.0f, 22.0f, 18.0f, col);
        ui.DrawRect(cx - 25.0f, cy - 8.0f, 11.0f, 16.0f, col);
        ui.DrawRect(cx + 14.0f, cy - 8.0f, 11.0f, 16.0f, col);
        ui.DrawCircle(cx, cy - 1.0f, 4.0f, 10, {Palette::InterfaceWhite, 0.9f});
    }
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
    ui.DrawWingEmblem(cx, cy - 82.0f, 1.25f, {Palette::ElectricCyan, 0.95f});
    ui.DrawRing(cx, cy, 136.0f, 4.0f, 48, {Palette::MetallicSteel, 0.6f}, 1.0f);
    ui.DrawRing(cx, cy, 136.0f, 5.0f, 48, {Palette::ElectricCyan, 0.95f}, 0.65f, t * 2.2f);
    ui.DrawRing(cx, cy, 108.0f, 3.0f, 40, {Palette::EnergyViolet, 0.85f}, 0.45f, -t * 1.6f);

    ui.DrawString(FontKind::Display, cfg.title, cx, cy + 6.0f, 52.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, cfg.subtitle, cx, cy + 44.0f, 20.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    const float progress = std::clamp(t / 2.2f, 0.0f, 1.0f);
    ui.DrawProgressBar(cx - 210.0f, h * 0.74f, 420.0f, 12.0f, progress,
                       {Palette::ElectricCyan, 1.0f}, {0.07f, 0.11f, 0.18f, 1.0f}, {Palette::MetallicSteel, 1.0f});
    ui.DrawString(FontKind::Mono, "INITIALIZING PBR SHADER & ASSET PIPELINE...", cx, h * 0.80f, 15.0f,
                {0.62f, 0.76f, 0.90f, 0.9f}, TextAlign::Center);
}

void GameUI::DrawMainMenu(UIRenderer& ui, GameStateManager& gsm, const GameConfig& cfg,
                          const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();

    // Smooth left gradient backdrop matching ref_01 & ref_07 panel 01
    ui.DrawHorizontalGradientRect(0, 0, w * 0.48f, h,
                                  {0.025f, 0.048f, 0.092f, 0.92f},
                                  {0.025f, 0.048f, 0.092f, 0.00f});

    // Winged futuristic logo emblem + DRONE WARFARE header
    ui.DrawWingEmblem(214.0f, 44.0f, 0.85f, {Palette::ElectricCyan, 0.95f});
    ui.DrawString(FontKind::Display, cfg.title, 54.0f, 98.0f, 38.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawLine(54.0f, 112.0f, 108.0f, 112.0f, 2.0f, {Palette::ElectricCyan, 0.9f});
    ui.DrawString(FontKind::Mono, cfg.subtitle, 214.0f, 120.0f, 16.5f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawLine(320.0f, 112.0f, 374.0f, 112.0f, 2.0f, {Palette::ElectricCyan, 0.9f});

    // Top-right Mode Pill
    ui.DrawBevelPanel(w - 270.0f, 34.0f, 224.0f, 38.0f, 8.0f,
                      {0.045f, 0.085f, 0.155f, 0.88f}, {Palette::ElectricCyan, 0.65f});
    ui.DrawCircle(w - 248.0f, 53.0f, 5.0f, 12, {Palette::RecoveryGreen, 1.0f});
    ui.DrawString(FontKind::Mono, "MODE: OFFLINE TDM", w - 232.0f, 59.0f, 15.0f, {Palette::InterfaceWhite, 1.0f});

    // Left Navigation Stack with crisp vector icons (ref_07 panel 01)
    const float bx = 54.0f;
    const float bw = 320.0f;
    const float bh = 52.0f;
    const float gap = 13.0f;
    float by = 160.0f;

    if (ui.DrawButton("PLAY MATCH", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, true, false, UIconKind::Play)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MatchConfiguration);
    }
    by += bh + gap;
    if (ui.DrawButton("DRONE HANGAR", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Hangar)) {
        act.requestSoundClick = true;
        hangarPreviewClass_ = cfg.match.playerDrone;
        gsm.TransitionTo(GameState::Hangar);
    }
    by += bh + gap;
    if (ui.DrawButton("ARENA SELECT", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Arena)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MatchConfiguration);
    }
    by += bh + gap;
    if (ui.DrawButton("SETTINGS", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Gear)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Settings);
    }
    by += bh + gap;
    if (ui.DrawButton("STATISTICS", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Stats)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Statistics);
    }
    by += bh + gap;
    if (ui.DrawButton("EXIT GAME", bx, by, bw, bh, mouse, clicked, Palette::EnemyCrimson, false, true, UIconKind::Exit)) {
        act.requestSoundClick = true;
        act.requestExitGame = true;
    }

    // Bottom Footer & Corner HUD Accent
    ui.DrawLine(54.0f, h - 54.0f, w - 54.0f, h - 54.0f, 1.0f, {Palette::MetallicSteel, 0.85f});
    ui.DrawString(FontKind::Mono, "VERSION " + cfg.version + " // PBR OPENGL 3.3 CORE", 54.0f, h - 26.0f, 14.5f,
                {0.62f, 0.76f, 0.88f, 0.92f});
    ui.DrawString(FontKind::Mono,
                std::string("ACTIVE CHASSIS: ") + ToString(cfg.match.playerDrone) + " [" +
                    cfg.droneClasses[static_cast<size_t>(cfg.match.playerDrone)].role + "]",
                w - 54.0f, h - 26.0f, 14.5f, {Palette::ElectricCyan, 1.0f}, TextAlign::Right);
}

void GameUI::DrawHangar(UIRenderer& ui, GameStateManager& gsm, GameConfig& cfg,
                        const glm::vec2& mouse, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();

    // Header Bar matching ref_07 panel 07
    ui.DrawRect(0, 0, w, 70.0f, {0.035f, 0.07f, 0.135f, 0.94f});
    ui.DrawLine(0, 70.0f, w, 70.0f, 1.5f, {Palette::ElectricCyan, 0.65f});
    ui.DrawWingEmblem(34.0f, 35.0f, 0.35f, {Palette::ElectricCyan, 0.95f});
    ui.DrawString(FontKind::Display, "DRONE HANGAR // CHASSIS SELECTION", 68.0f, 45.0f, 23.0f, {Palette::InterfaceWhite, 1.0f});

    if (ui.DrawButton("BACK", w - 196.0f, 14.0f, 152.0f, 42.0f, mouse, clicked)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::MainMenu);
    }

    // Left Chassis Selection Stack with mini drone schematics
    const float cardX = 44.0f;
    const float cardW = 316.0f;
    const float cardH = 128.0f;
    for (int i = 0; i < 3; ++i) {
        const auto cls = static_cast<DroneClass>(i);
        const auto& st = cfg.droneClasses[static_cast<size_t>(i)];
        const float cy = 102.0f + static_cast<float>(i) * (cardH + 18.0f);
        const bool selected = (hangarPreviewClass_ == cls);
        const bool equipped = (cfg.match.playerDrone == cls);
        const glm::vec3 accent = (i == 0) ? Palette::ElectricCyan : (i == 2) ? Palette::EnergyViolet : Palette::WarningAmber;
        const bool hov = (mouse.x >= cardX && mouse.x <= cardX + cardW && mouse.y >= cy && mouse.y <= cy + cardH);

        ui.DrawBevelPanel(cardX, cy, cardW, cardH, 10.0f,
                          selected ? glm::vec4(accent * 0.24f + glm::vec3(0.02f), 0.93f)
                                   : (hov ? glm::vec4(accent * 0.14f + glm::vec3(0.04f), 0.90f)
                                          : glm::vec4(0.05f, 0.09f, 0.16f, 0.88f)),
                          (selected || hov) ? glm::vec4(accent, 0.96f) : glm::vec4(Palette::MetallicSteel, 0.95f),
                          (selected || hov) ? 2.2f : 1.3f);
        ui.DrawRect(cardX, cy, 5.0f, cardH - 10.0f, glm::vec4(accent, (selected || hov) ? 1.0f : 0.55f));
        if (hov && clicked) {
            act.requestSoundClick = true;
            hangarPreviewClass_ = cls;
        }

        DrawMiniDroneSilhouette(ui, cls, cardX + 42.0f, cy + 44.0f, {accent, 0.95f});
        ui.DrawString(FontKind::Display, st.name, cardX + 82.0f, cy + 40.0f, 21.0f, {Palette::InterfaceWhite, 1.0f});
        ui.DrawString(FontKind::Mono, st.role, cardX + 82.0f, cy + 62.0f, 13.5f, {accent, 1.0f});
        if (equipped) {
            ui.DrawBevelPanel(cardX + cardW - 96.0f, cy + 12.0f, 84.0f, 22.0f, 4.0f,
                              {Palette::RecoveryGreen * 0.25f, 0.9f}, {Palette::RecoveryGreen, 0.9f}, 1.0f);
            ui.DrawString(FontKind::Mono, "EQUIPPED", cardX + cardW - 54.0f, cy + 28.0f, 11.5f,
                          {Palette::RecoveryGreen, 1.0f}, TextAlign::Center);
        }

        // Compact Armor / Speed / Damage indicator bars
        const float armorF = st.maxHealth / 160.0f;
        const float spdF   = st.maxSpeed / 20.0f;
        const float dmgF   = st.energyDamage / 28.0f;
        ui.DrawProgressBar(cardX + 20.0f, cy + 88.0f, 84.0f, 7.0f, armorF, {Palette::RecoveryGreen, 1.0f}, {0.08f, 0.12f, 0.2f, 1.0f}, {Palette::MetallicSteel, 0.6f});
        ui.DrawProgressBar(cardX + 114.0f, cy + 88.0f, 84.0f, 7.0f, spdF,   {Palette::ElectricCyan, 1.0f}, {0.08f, 0.12f, 0.2f, 1.0f}, {Palette::MetallicSteel, 0.6f});
        ui.DrawProgressBar(cardX + 208.0f, cy + 88.0f, 84.0f, 7.0f, dmgF,   {Palette::WarningAmber, 1.0f}, {0.08f, 0.12f, 0.2f, 1.0f}, {Palette::MetallicSteel, 0.6f});
        ui.DrawString(FontKind::Mono, "ARMOR       SPEED       DAMAGE", cardX + 20.0f, cy + 112.0f, 11.0f, {0.72f, 0.84f, 0.96f, 0.88f});
    }

    // Right Telemetry Panel
    const auto& selStats = cfg.droneClasses[static_cast<size_t>(hangarPreviewClass_)];
    const float rx = w - 356.0f;
    ui.DrawBevelPanel(rx, 102.0f, 312.0f, 446.0f, 12.0f,
                      {0.045f, 0.085f, 0.15f, 0.92f}, {Palette::ElectricCyan, 0.75f});
    ui.DrawString(FontKind::Display, selStats.name + " TELEMETRY", rx + 20.0f, 136.0f, 18.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawLine(rx + 20.0f, 150.0f, rx + 292.0f, 150.0f, 1.0f, {Palette::MetallicSteel, 1.0f});

    auto drawStatBar = [&](const std::string& name, float val, float maxVal, const std::string& unit,
                           const glm::vec3& col, float y) {
        ui.DrawString(FontKind::Mono, name, rx + 20.0f, y, 14.0f, {Palette::InterfaceWhite, 0.95f});
        ui.DrawString(FontKind::Mono, FormatFloat(val, 0) + " " + unit, rx + 292.0f, y, 14.0f, {col, 1.0f}, TextAlign::Right);
        ui.DrawProgressBar(rx + 20.0f, y + 8.0f, 272.0f, 12.0f, val / maxVal,
                           {col, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.8f});
    };

    drawStatBar("HULL INTEGRITY", selStats.maxHealth, 160.0f, "HP", Palette::RecoveryGreen, 182.0f);
    drawStatBar("SHIELD CAPACITY", selStats.maxShield, 110.0f, "SP", Palette::ElectricCyan, 238.0f);
    drawStatBar("MAX FLIGHT SPEED", selStats.maxSpeed, 20.0f, "M/S", Palette::EnergyViolet, 294.0f);
    drawStatBar("ENERGY DAMAGE", selStats.energyDamage, 28.0f, "DMG", Palette::WarningAmber, 350.0f);

    ui.DrawString(FontKind::Mono, "ROLE: " + selStats.role, rx + 20.0f, 410.0f, 14.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Mono, "[1] PULSE EMITTER (RAPID)", rx + 20.0f, 442.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[2] CHARGED ORB (SPLASH)", rx + 20.0f, 466.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[Q] ENERGY SHIELD DOME", rx + 20.0f, 490.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});
    ui.DrawString(FontKind::Mono, "[E] CORE OVERCHARGE SURGE", rx + 20.0f, 514.0f, 13.5f, {0.80f, 0.90f, 0.96f, 0.9f});

    const bool alreadyEquipped = (cfg.match.playerDrone == hangarPreviewClass_);
    const std::string equipLabel = alreadyEquipped ? "EQUIPPED" : ("EQUIP " + selStats.name);
    if (ui.DrawButton(equipLabel, rx, 566.0f, 312.0f, 56.0f, mouse, clicked,
                      alreadyEquipped ? Palette::RecoveryGreen : Palette::ElectricCyan, true)) {
        act.requestSoundClick = true;
        cfg.match.playerDrone = hangarPreviewClass_;
        act.requestSaveSelectedDrone = true;
    }

    ui.DrawString(FontKind::Mono, "DRAG LEFT MOUSE TO ROTATE 3D DRONE PREVIEW", w * 0.5f, h - 28.0f, 14.0f,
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

    const float lx = 64.0f, ly = 112.0f, lw = 540.0f, lh = 460.0f;
    ui.DrawBevelPanel(lx, ly, lw, lh, 14.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::ElectricCyan, 0.85f}, 1.8f);
    ui.DrawString(FontKind::Display, "ARENA: NEON FOUNDRY", lx + 24.0f, ly + 38.0f, 20.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Mono, "80M x 60M x 12M // SYMMETRICAL 4v4 TDM", lx + 24.0f, ly + 62.0f, 14.0f, {0.75f, 0.86f, 0.95f, 1.0f});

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

    if (ui.DrawButton("DEPLOY TO ARENA", w * 0.5f - 180.0f, h - 102.0f, 360.0f, 58.0f, mouse, clicked, Palette::ElectricCyan, true, false, UIconKind::Play)) {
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

    // 1. Projected World-Space Nameplates & Health Bars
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

    // 2. First-Person Cockpit/Sensor Visor Bezel
    if (camMode == CameraMode::FirstPerson && player->alive && state == GameState::Playing) {
        DrawFirstPersonOverlay(ui, *player, match);
    }

    // 3. Top-Center Team Scoreboard & Match Timer (ref_07 panel 05/06)
    const float scW = 410.0f, scX = w * 0.5f - scW * 0.5f;
    ui.DrawBevelPanel(scX, 14.0f, scW, 52.0f, 10.0f, {0.035f, 0.068f, 0.135f, 0.88f}, {Palette::ElectricCyan, 0.65f});
    ui.DrawRect(scX + 14.0f, 22.0f, 118.0f, 36.0f, {0.02f, 0.22f, 0.36f, 0.92f});
    ui.DrawString(FontKind::Display, "BLUE " + std::to_string(match.BlueScore()), scX + 73.0f, 47.0f, 19.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, FormatClock(match.MatchTimeRemaining()), w * 0.5f, 48.0f, 23.0f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);
    ui.DrawRect(scX + scW - 132.0f, 22.0f, 118.0f, 36.0f, {0.32f, 0.06f, 0.14f, 0.92f});
    ui.DrawString(FontKind::Display, "RED " + std::to_string(match.RedScore()), scX + scW - 73.0f, 47.0f, 19.0f, {Palette::EnemyCrimson, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, "TARGET SCORE: " + std::to_string(match.ScoreLimit()), w * 0.5f, 82.0f, 12.5f, {0.72f, 0.84f, 0.96f, 0.9f}, TextAlign::Center);

    // 4. Top-Left Circular Radar Minimap (ref_07 panels 05/06) + Top-Right Kill Feed & K/D
    DrawMinimap(ui, match, *player, expandedMinimap);

    ui.DrawBevelPanel(w - 280.0f, 16.0f, 258.0f, 36.0f, 8.0f, {0.04f, 0.075f, 0.14f, 0.86f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono,
                "ELIMS: " + std::to_string(player->eliminations) + "  |  DEATHS: " + std::to_string(player->deaths),
                w - 151.0f, 39.0f, 14.5f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Center);

    float kfY = 60.0f;
    for (const auto& kf : match.KillFeed()) {
        ui.DrawRect(w - 298.0f, kfY, 276.0f, 22.0f, {0.03f, 0.06f, 0.11f, 0.75f});
        const glm::vec3 kCol = (kf.killerTeam == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
        const glm::vec3 vCol = (kf.victimTeam == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
        ui.DrawString(FontKind::Mono, kf.killerName, w - 290.0f, kfY + 15.5f, 12.0f, {kCol, 1.0f});
        ui.DrawString(FontKind::Mono, (kf.weapon == EmitterType::ChargedOrb) ? "[ORB]" : "[PLS]",
                    w - 160.0f, kfY + 15.5f, 11.0f, {Palette::WarningAmber, 0.95f}, TextAlign::Center);
        ui.DrawString(FontKind::Mono, kf.victimName, w - 28.0f, kfY + 15.5f, 12.0f, {vCol, 1.0f}, TextAlign::Right);
        kfY += 25.0f;
    }

    // 5. Dynamic Crosshair & Hit Marker
    if (player->alive && state == GameState::Playing) {
        const float cx = w * 0.5f, cy = h * 0.5f;
        const glm::vec3 retCol = (emitter == EmitterType::ChargedOrb) ? Palette::EnergyViolet : Palette::ElectricCyan;
        const float spread = player->boosting ? 22.0f : (player->precisionAim ? 10.5f : 14.5f);
        ui.DrawRing(cx, cy, spread, 1.6f, 24, {retCol, 0.82f});
        ui.DrawCircle(cx, cy, 2.2f, 10, {Palette::InterfaceWhite, 0.95f});
        ui.DrawLine(cx - spread - 7.0f, cy, cx - spread - 2.0f, cy, 1.8f, {retCol, 0.92f});
        ui.DrawLine(cx + spread + 2.0f, cy, cx + spread + 7.0f, cy, 1.8f, {retCol, 0.92f});

        if (match.PlayerHitMarkerTimer() > 0.0f) {
            const float a = std::clamp(match.PlayerHitMarkerTimer() / 0.24f, 0.0f, 1.0f);
            ui.DrawLine(cx - 12, cy - 12, cx - 5, cy - 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx + 12, cy - 12, cx + 5, cy - 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx - 12, cy + 12, cx - 5, cy + 5, 2.4f, {Palette::WarningAmber, a});
            ui.DrawLine(cx + 12, cy + 12, cx + 5, cy + 5, 2.4f, {Palette::WarningAmber, a});
        }
        if (match.PlayerKillConfirmTimer() > 0.0f) {
            ui.DrawString(FontKind::Display, "ELIMINATION CONFIRMED +100", cx, cy + 50.0f, 16.0f,
                        {Palette::EnemyCrimson, std::min(1.0f, match.PlayerKillConfirmTimer())}, TextAlign::Center);
        }
    }

    // 6. Bottom-Left: Hull / Shield / Energy Stacked Telemetry Bars (ref_07 panel 05)
    const float blY = h - 122.0f;
    ui.DrawBevelPanel(22.0f, blY, 316.0f, 104.0f, 10.0f, {0.035f, 0.068f, 0.135f, 0.88f}, {Palette::ElectricCyan, 0.60f});
    const float hpPct = player->health / std::max(player->stats.maxHealth, 1.0f);
    const float shPct = player->shield / std::max(player->stats.maxShield, 1.0f);
    const float enPct = player->energy / std::max(player->stats.maxEnergy, 1.0f);

    ui.DrawString(FontKind::Mono, "HULL", 36.0f, blY + 26.0f, 14.0f, {Palette::RecoveryGreen, 1.0f});
    ui.DrawProgressBar(104.0f, blY + 14.0f, 168.0f, 13.0f, hpPct, {Palette::RecoveryGreen, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(hpPct * 100.0f, 0) + "%", 322.0f, blY + 26.0f, 13.5f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    ui.DrawString(FontKind::Mono, "SHIELD", 36.0f, blY + 56.0f, 14.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawProgressBar(104.0f, blY + 44.0f, 168.0f, 13.0f, shPct, {Palette::ElectricCyan, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(shPct * 100.0f, 0) + "%", 322.0f, blY + 56.0f, 13.5f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    ui.DrawString(FontKind::Mono, "ENERGY", 36.0f, blY + 86.0f, 14.0f, {Palette::WarningAmber, 1.0f});
    ui.DrawProgressBar(104.0f, blY + 74.0f, 168.0f, 13.0f, enPct, {Palette::WarningAmber, 1.0f}, {0.09f, 0.14f, 0.22f, 1.0f}, {Palette::MetallicSteel, 0.9f});
    ui.DrawString(FontKind::Mono, FormatFloat(enPct * 100.0f, 0) + "%", 322.0f, blY + 86.0f, 13.5f, {Palette::InterfaceWhite, 1.0f}, TextAlign::Right);

    // 7. Bottom-Center: [Q] Shield / [E] Surge / [LShift] Boost Ability Modules (ref_07 panel 05)
    const float modW = 78.0f, modH = 66.0f, modGap = 12.0f;
    const float modStartX = w * 0.5f - (3.0f * modW + 2.0f * modGap) * 0.5f;
    const float modY = h - 84.0f;

    auto drawAbilityMod = [&](int slotIdx, const std::string& keyTag, UIconKind icon,
                              bool active, float cdRemain, float cdTotal, const glm::vec3& col) {
        const float mx = modStartX + static_cast<float>(slotIdx) * (modW + modGap);
        const bool ready = (cdRemain <= 0.01f);
        const glm::vec4 borderCol = active ? glm::vec4(Palette::InterfaceWhite, 1.0f)
                                  : ready  ? glm::vec4(col, 0.95f)
                                           : glm::vec4(Palette::MetallicSteel, 0.7f);
        const glm::vec4 bgCol = active ? glm::vec4(col * 0.35f, 0.92f) : glm::vec4(0.035f, 0.068f, 0.135f, 0.88f);
        ui.DrawBevelPanel(mx, modY, modW, modH, 8.0f, bgCol, borderCol, (active || ready) ? 1.8f : 1.1f);
        ui.DrawIcon(icon, mx + modW * 0.5f, modY + 25.0f, 24.0f, ready || active ? glm::vec4(col, 1.0f) : glm::vec4(0.55f, 0.65f, 0.75f, 0.8f));
        if (!ready && cdTotal > 0.1f) {
            ui.DrawRing(mx + modW * 0.5f, modY + 25.0f, 16.0f, 2.5f, 20, {Palette::WarningAmber, 0.9f},
                        std::clamp(1.0f - cdRemain / cdTotal, 0.0f, 1.0f));
            ui.DrawString(FontKind::Mono, FormatFloat(cdRemain, 1) + "s", mx + modW * 0.5f, modY + 56.0f, 12.0f,
                          {Palette::WarningAmber, 1.0f}, TextAlign::Center);
        } else {
            ui.DrawString(FontKind::Mono, keyTag, mx + modW * 0.5f, modY + 56.0f, 12.0f,
                          {Palette::InterfaceWhite, 0.95f}, TextAlign::Center);
        }
    };

    drawAbilityMod(0, "Q SHIELD", UIconKind::Shield, player->shieldAbilityActive, player->shieldAbilityCooldown, cfg.shieldAbility.cooldown, Palette::ElectricCyan);
    drawAbilityMod(1, "E SURGE",  UIconKind::Surge,  player->surgeActive,         player->surgeCooldown,         cfg.surgeAbility.cooldown,  Palette::EnergyViolet);
    drawAbilityMod(2, "LShift",   UIconKind::Boost,  player->boosting,            0.0f,                          1.0f,                       Palette::RecoveryGreen);

    // 8. Bottom-Right: Active Weapon Emitter Module & Camera Badge (ref_07 panel 05)
    const float brX = w - 294.0f, brY = h - 102.0f;
    const glm::vec3 emCol = (emitter == EmitterType::ChargedOrb) ? Palette::EnergyViolet : Palette::ElectricCyan;
    ui.DrawBevelPanel(brX, brY, 272.0f, 84.0f, 10.0f, {0.035f, 0.068f, 0.135f, 0.88f}, {emCol, 0.75f});
    ui.DrawIcon((emitter == EmitterType::ChargedOrb) ? UIconKind::Orb : UIconKind::Pulse, brX + 32.0f, brY + 34.0f, 26.0f, {emCol, 1.0f});
    ui.DrawString(FontKind::Display,
                (emitter == EmitterType::Pulse) ? "Pulse Emitter" : "Charged Orb",
                brX + 60.0f, brY + 38.0f, 18.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawString(FontKind::Mono,
                (emitter == EmitterType::Pulse) ? "[1] PULSE  |  [2] ORB" : "[2] ORB    |  [1] PULSE",
                brX + 60.0f, brY + 62.0f, 12.0f, {emCol, 0.95f});
    ui.DrawString(FontKind::Mono, (camMode == CameraMode::ThirdPerson) ? "CAM [V]: 3RD" : "CAM [V]: 1ST",
                brX + 258.0f, brY + 20.0f, 11.5f, {0.72f, 0.86f, 0.98f, 0.9f}, TextAlign::Right);

    // 9. Status Banners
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
                    w * 0.5f, h - 104.0f, 13.5f, {Palette::RecoveryGreen, 1.0f}, TextAlign::Center);
    } else if (player->inRechargeZone) {
        ui.DrawString(FontKind::Mono, "RECHARGE STATION ACTIVE // +ENERGY & +SHIELD",
                    w * 0.5f, h - 104.0f, 13.5f, {Palette::RecoveryGreen, 1.0f}, TextAlign::Center);
    }

    if (cfg.match.botOnlyMode) {
        ui.DrawString(FontKind::Mono, "[BOT-ONLY SPECTATOR MODE ACTIVE]", w * 0.5f, 134.0f, 13.5f,
                    {Palette::WarningAmber, 1.0f}, TextAlign::Center);
    }
}

void GameUI::DrawFirstPersonOverlay(UIRenderer& ui, const Drone& player, const MatchManager& /*match*/) {
    const float w = ui.Width(), h = ui.Height();
    const glm::vec4 cyan(Palette::ElectricCyan, 0.62f);
    const glm::vec4 bezelFill(0.025f, 0.045f, 0.085f, 0.72f);

    // Sleek angular cockpit canopy bezel (top & bottom corners matching ref_07 panel 06)
    ui.DrawTriangle({0, 0}, {w * 0.24f, 0}, {0, h * 0.14f}, bezelFill);
    ui.DrawTriangle({w, 0}, {w, h * 0.14f}, {w * 0.76f, 0}, bezelFill);
    ui.DrawTriangle({0, h}, {0, h * 0.78f}, {w * 0.26f, h}, bezelFill);
    ui.DrawTriangle({w, h}, {w * 0.74f, h}, {w, h * 0.78f}, bezelFill);
    ui.DrawLine(0, h * 0.14f, w * 0.24f, 0, 1.8f, cyan);
    ui.DrawLine(w, h * 0.14f, w * 0.76f, 0, 1.8f, cyan);
    ui.DrawLine(0, h * 0.78f, w * 0.26f, h, 1.8f, cyan);
    ui.DrawLine(w, h * 0.78f, w * 0.74f, h, 1.8f, cyan);

    // Visor corner brackets
    ui.DrawLine(34, 80, 34, 34, 2.2f, cyan); ui.DrawLine(34, 34, 98, 34, 2.2f, cyan);
    ui.DrawLine(w - 34, 80, w - 34, 34, 2.2f, cyan); ui.DrawLine(w - 34, 34, w - 98, 34, 2.2f, cyan);

    // Speed & Altitude Tapes
    ui.DrawBevelPanel(46.0f, h * 0.5f - 76.0f, 92.0f, 152.0f, 8.0f, {0.03f, 0.06f, 0.12f, 0.70f}, cyan, 1.2f);
    ui.DrawString(FontKind::Mono, "SPD M/S", 58.0f, h * 0.5f - 46.0f, 12.5f, {0.72f, 0.86f, 0.96f, 0.92f});
    ui.DrawString(FontKind::Display, FormatFloat(glm::length(player.velocity), 1), 92.0f, h * 0.5f + 12.0f, 22.0f,
                  {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    ui.DrawBevelPanel(w - 138.0f, h * 0.5f - 76.0f, 92.0f, 152.0f, 8.0f, {0.03f, 0.06f, 0.12f, 0.70f}, cyan, 1.2f);
    ui.DrawString(FontKind::Mono, "ALT (M)", w - 126.0f, h * 0.5f - 46.0f, 12.5f, {0.72f, 0.86f, 0.96f, 0.92f});
    ui.DrawString(FontKind::Display, FormatFloat(player.position.y, 1), w - 92.0f, h * 0.5f + 12.0f, 22.0f,
                  {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    int deg = static_cast<int>(std::round(glm::degrees(player.yaw))) % 360;
    if (deg < 0) deg += 360;
    ui.DrawBevelPanel(w * 0.5f - 78.0f, 94.0f, 156.0f, 24.0f, 5.0f, {0.03f, 0.06f, 0.12f, 0.76f}, cyan, 1.0f);
    ui.DrawString(FontKind::Mono, "HDG " + std::to_string(deg) + " DEG", w * 0.5f, 111.0f, 13.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);

    const float pitchOff = std::clamp(player.pitch * 90.0f, -60.0f, 60.0f);
    ui.DrawLine(w * 0.5f - 148.0f, h * 0.5f + pitchOff, w * 0.5f - 86.0f, h * 0.5f + pitchOff, 1.8f, cyan);
    ui.DrawLine(w * 0.5f + 86.0f, h * 0.5f + pitchOff, w * 0.5f + 148.0f, h * 0.5f + pitchOff, 1.8f, cyan);
}

void GameUI::DrawMinimap(UIRenderer& ui, const MatchManager& match, const Drone& player, bool expanded) {
    const float w = ui.Width(), h = ui.Height();
    if (!expanded) {
        // Top-Left Circular Radar Minimap matching ref_07 panel 05 & 06
        const float r = 74.0f;
        const float cx = 24.0f + r;
        const float cy = 22.0f + r;

        ui.DrawCircle(cx, cy, r, 36, {0.03f, 0.06f, 0.12f, 0.82f});
        ui.DrawRing(cx, cy, r, 2.2f, 36, {Palette::ElectricCyan, 0.80f});
        ui.DrawRing(cx, cy, r * 0.62f, 1.0f, 28, {Palette::ElectricCyan, 0.28f});
        ui.DrawRing(cx, cy, r * 0.30f, 1.0f, 20, {Palette::ElectricCyan, 0.25f});
        ui.DrawLine(cx - r + 4.0f, cy, cx + r - 4.0f, cy, 1.0f, {Palette::MetallicSteel, 0.5f});
        ui.DrawLine(cx, cy - r + 4.0f, cx, cy + r - 4.0f, 1.0f, {Palette::MetallicSteel, 0.5f});

        auto worldToRadar = [&](const glm::vec3& p) -> glm::vec2 {
            // Map arena [-40..40, -30..30] normalized into circular radar disk
            glm::vec2 off((p.x / 42.0f) * (r * 0.90f), (p.z / 32.0f) * (r * 0.90f));
            const float len = glm::length(off);
            if (len > r - 6.0f) off *= (r - 6.0f) / len;
            return {cx + off.x, cy + off.y};
        };

        const glm::vec2 rc = worldToRadar(match.GetArena().ReactorPos());
        ui.DrawCircle(rc.x, rc.y, 6.0f, 14, {Palette::ElectricCyan, 0.85f});
        for (const auto& rs : match.GetArena().RechargeStations()) {
            const glm::vec2 rp = worldToRadar(rs.position);
            ui.DrawCircle(rp.x, rp.y, 4.0f, 10, {Palette::RecoveryGreen, 0.92f});
        }
        for (const auto& d : match.Drones()) {
            if (!d.alive) continue;
            const glm::vec2 dp = worldToRadar(d.position);
            if (d.id == player.id) {
                ui.DrawCircle(dp.x, dp.y, 4.6f, 12, {Palette::InterfaceWhite, 1.0f});
                const glm::vec3 f = player.FlatForward();
                ui.DrawLine(dp.x, dp.y, dp.x + f.x * 11.0f, dp.y + f.z * 11.0f, 2.0f, {Palette::ElectricCyan, 1.0f});
            } else {
                const glm::vec3 c = (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
                ui.DrawCircle(dp.x, dp.y, 3.6f, 10, {c, 1.0f});
            }
        }
        ui.DrawString(FontKind::Mono, "RADAR [M]", cx, cy + r + 15.0f, 11.5f, {0.72f, 0.85f, 0.96f, 0.88f}, TextAlign::Center);
        return;
    }

    const float mw = 360.0f, mh = 270.0f;
    const float mx = w * 0.5f - mw * 0.5f;
    const float my = h * 0.5f - mh * 0.5f;

    ui.DrawBevelPanel(mx, my, mw, mh, 12.0f, {0.035f, 0.065f, 0.125f, 0.90f}, {Palette::ElectricCyan, 0.85f});
    auto worldToMap = [&](const glm::vec3& p) -> glm::vec2 {
        const float nx = (p.x + 40.0f) / 80.0f;
        const float nz = (p.z + 30.0f) / 60.0f;
        return {mx + 10.0f + nx * (mw - 20.0f), my + 10.0f + nz * (mh - 20.0f)};
    };
    for (const auto& box : match.GetArena().StaticBoxes()) {
        if (box.tag == "pipe") continue;
        const glm::vec2 tl = worldToMap(box.min);
        const glm::vec2 br = worldToMap(box.max);
        ui.DrawRect(tl.x, tl.y, std::max(2.0f, br.x - tl.x), std::max(2.0f, br.y - tl.y), {Palette::MetallicSteel, 0.8f});
    }
    const glm::vec2 rc = worldToMap(match.GetArena().ReactorPos());
    ui.DrawCircle(rc.x, rc.y, 13.0f, 18, {Palette::ElectricCyan, 0.9f});
    for (const auto& rs : match.GetArena().RechargeStations()) {
        const glm::vec2 rp = worldToMap(rs.position);
        ui.DrawCircle(rp.x, rp.y, 7.5f, 12, {Palette::RecoveryGreen, 0.95f});
    }
    for (const auto& d : match.Drones()) {
        if (!d.alive) continue;
        const glm::vec2 dp = worldToMap(d.position);
        if (d.id == player.id) {
            ui.DrawCircle(dp.x, dp.y, 6.5f, 12, {Palette::InterfaceWhite, 1.0f});
            const glm::vec3 f = player.FlatForward();
            ui.DrawLine(dp.x, dp.y, dp.x + f.x * 18.0f, dp.y + f.z * 18.0f, 2.2f, {Palette::ElectricCyan, 1.0f});
        } else {
            const glm::vec3 c = (d.team == Team::Blue) ? Palette::ElectricCyan : Palette::EnemyCrimson;
            ui.DrawCircle(dp.x, dp.y, 5.2f, 10, {c, 1.0f});
        }
    }
    ui.DrawString(FontKind::Mono, "TACTICAL MAP [M]", mx + mw * 0.5f, my + mh + 16.0f, 12.5f, {Palette::InterfaceWhite, 0.95f}, TextAlign::Center);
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
    if (ui.DrawButton("RESUME MATCH", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, true, false, UIconKind::Play)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Playing);
    }
    by += 62.0f;
    if (ui.DrawButton("SETTINGS", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Gear)) {
        act.requestSoundClick = true;
        gsm.TransitionTo(GameState::Settings);
    }
    by += 62.0f;
    if (ui.DrawButton("RESTART MATCH", bx, by, bw, bh, mouse, clicked, Palette::WarningAmber, false, false, UIconKind::Arena)) {
        act.requestSoundClick = true;
        act.requestRestartMatch = true;
    }
    by += 62.0f;
    if (ui.DrawButton("RETURN TO LOBBY", bx, by, bw, bh, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Hangar)) {
        act.requestSoundClick = true;
        act.requestReturnToLobby = true;
    }
    by += 62.0f;
    if (ui.DrawButton("EXIT GAME", bx, by, bw, bh, mouse, clicked, Palette::EnemyCrimson, false, true, UIconKind::Exit)) {
        act.requestSoundClick = true;
        act.requestExitGame = true;
    }
}

void GameUI::DrawSettings(UIRenderer& ui, GameStateManager& gsm, GameConfig& pending,
                          const glm::vec2& mouse, bool mouseDown, bool clicked, UIActionRequests& act) {
    const float w = ui.Width(), h = ui.Height();
    ui.DrawRect(0, 0, w, h, {0.031f, 0.055f, 0.098f, 0.97f});
    ui.DrawRect(0, 0, w, 68.0f, {0.04f, 0.08f, 0.14f, 0.98f});
    ui.DrawLine(0, 68.0f, w, 68.0f, 1.5f, {Palette::ElectricCyan, 0.7f});
    ui.DrawString(FontKind::Display, "SETTINGS & GRAPHICS PIPELINE", 48.0f, 44.0f, 23.0f, {Palette::InterfaceWhite, 1.0f});

    // Main Bevelled Settings Frame with Left Category Rail (ref_07 panel 08)
    const float railW = 166.0f;
    const float boxW = std::min(1160.0f, w - 64.0f);
    const float boxX = w * 0.5f - boxW * 0.5f;
    const float boxY = 86.0f;
    const float boxH = h - 184.0f;
    ui.DrawBevelPanel(boxX, boxY, boxW, boxH, 12.0f, {0.042f, 0.078f, 0.14f, 0.94f}, {Palette::ElectricCyan, 0.65f});
    ui.DrawRect(boxX + 4.0f, boxY + 4.0f, railW, boxH - 8.0f, {0.032f, 0.058f, 0.105f, 0.92f});

    const std::array<std::string, 4> cats{"DISPLAY", "GRAPHICS", "CONTROLS", "AUDIO & AI"};
    for (size_t i = 0; i < cats.size(); ++i) {
        const float cy = boxY + 26.0f + static_cast<float>(i) * 54.0f;
        const bool isGfx = (i <= 1);
        ui.DrawBevelPanel(boxX + 14.0f, cy, railW - 24.0f, 40.0f, 6.0f,
                          isGfx ? glm::vec4(Palette::ElectricCyan * 0.22f, 0.85f) : glm::vec4(0.05f, 0.09f, 0.16f, 0.85f),
                          isGfx ? glm::vec4(Palette::ElectricCyan, 0.9f) : glm::vec4(Palette::MetallicSteel, 0.85f), 1.2f);
        ui.DrawString(FontKind::Mono, cats[i], boxX + 28.0f, cy + 25.0f, 14.0f,
                      isGfx ? glm::vec4(Palette::InterfaceWhite, 1.0f) : glm::vec4(0.75f, 0.86f, 0.95f, 0.9f));
    }

    const float contentX = boxX + railW + 28.0f;
    const float contentW = boxW - railW - 56.0f;
    const float colW = (contentW - 38.0f) * 0.5f;
    const float c1X = contentX;
    const float c2X = contentX + colW + 38.0f;

    ui.DrawString(FontKind::Display, "DISPLAY & RENDERING", c1X, boxY + 34.0f, 17.0f, {Palette::ElectricCyan, 1.0f});
    ui.DrawString(FontKind::Display, "CAMERA, CONTROLS & AUDIO", c2X, boxY + 34.0f, 17.0f, {Palette::EnergyViolet, 1.0f});

    int delta = 0;
    const float rowStep = 44.0f;
    float y1 = boxY + 52.0f;

    if (ui.DrawStepper("GRAPHICS QUALITY", ToString(pending.graphics.graphicsQuality), c1X, y1, colW, 38.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.graphics.graphicsQuality) + delta + 4) % 4;
        Configuration::ApplyQualityPreset(pending.graphics, static_cast<QualityLevel>(idx));
    }
    y1 += rowStep;

    const std::string resText = std::to_string(pending.graphics.width) + " x " + std::to_string(pending.graphics.height);
    if (ui.DrawStepper("RESOLUTION", resText, c1X, y1, colW, 38.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const std::array<std::pair<int, int>, 3> resOpts{{{1280, 720}, {1600, 900}, {1920, 1080}}};
        int pos = 0;
        for (int i = 0; i < 3; ++i) if (resOpts[i].first == pending.graphics.width) pos = i;
        pos = (pos + delta + 3) % 3;
        pending.graphics.width = resOpts[pos].first;
        pending.graphics.height = resOpts[pos].second;
    }
    y1 += rowStep;

    if (ui.DrawToggle("FULLSCREEN", pending.graphics.fullscreen, c1X, y1, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y1 += rowStep;

    if (ui.DrawStepper("ANTI-ALIASING", ToString(pending.graphics.antiAliasing), c1X, y1, colW, 38.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.graphics.antiAliasing) + delta + 3) % 3;
        pending.graphics.antiAliasing = static_cast<AntiAliasingMode>(idx);
    }
    y1 += rowStep;

    if (ui.DrawToggle("DYNAMIC SHADOWS", pending.graphics.enableShadows, c1X, y1, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y1 += rowStep;

    if (ui.DrawToggle("HDR BLOOM", pending.graphics.enableBloom, c1X, y1, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y1 += rowStep;

    if (ui.DrawToggle("AMBIENT OCCLUSION (SSAO)", pending.graphics.enableAO, c1X, y1, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y1 += rowStep;

    if (ui.DrawToggle("VOLUMETRIC FOG", pending.graphics.enableFog, c1X, y1, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y1 += rowStep;

    if (ui.DrawStepper("PARTICLE QUALITY", ToString(pending.graphics.particleQuality), c1X, y1, colW, 38.0f, mouse, clicked, delta)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.graphics.particleQuality) + delta + 4) % 4;
        pending.graphics.particleQuality = static_cast<QualityLevel>(idx);
    }

    // Right Column
    float y2 = boxY + 52.0f;
    ui.DrawSlider("FIELD OF VIEW", pending.graphics.fovDegrees, 60.0f, 100.0f,
                  FormatFloat(pending.graphics.fovDegrees, 0) + " DEG",
                  c2X, y2, colW, 38.0f, mouse, mouseDown);
    y2 += rowStep;

    if (ui.DrawToggle("COMBAT CAMERA SHAKE", pending.graphics.cameraShake, c2X, y2, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y2 += rowStep;

    ui.DrawSlider("MOUSE SENSITIVITY", pending.controls.mouseSensitivity, 0.2f, 3.0f,
                  FormatFloat(pending.controls.mouseSensitivity, 2) + "x",
                  c2X, y2, colW, 38.0f, mouse, mouseDown);
    y2 += rowStep;

    if (ui.DrawToggle("INVERT Y-AXIS", pending.controls.invertY, c2X, y2, colW, 36.0f, mouse, clicked)) {
        act.requestSoundClick = true;
    }
    y2 += rowStep;

    ui.DrawSlider("MASTER VOLUME", pending.audio.masterVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.masterVolume * 100.0f, 0) + "%",
                  c2X, y2, colW, 38.0f, mouse, mouseDown, Palette::RecoveryGreen);
    y2 += rowStep;

    ui.DrawSlider("MUSIC VOLUME", pending.audio.musicVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.musicVolume * 100.0f, 0) + "%",
                  c2X, y2, colW, 38.0f, mouse, mouseDown, Palette::EnergyViolet);
    y2 += rowStep;

    ui.DrawSlider("EFFECTS VOLUME", pending.audio.effectsVolume, 0.0f, 1.0f,
                  FormatFloat(pending.audio.effectsVolume * 100.0f, 0) + "%",
                  c2X, y2, colW, 38.0f, mouse, mouseDown, Palette::ElectricCyan);
    y2 += rowStep;

    if (ui.DrawStepper("AI DIFFICULTY", ToString(pending.match.difficulty), c2X, y2, colW, 38.0f, mouse, clicked, delta, Palette::WarningAmber)) {
        act.requestSoundClick = true;
        const int idx = (static_cast<int>(pending.match.difficulty) + delta + 3) % 3;
        pending.match.difficulty = static_cast<AIDifficulty>(idx);
    }

    ui.DrawString(FontKind::Mono,
                "CONTROLS: WASD FLY | SPACE/CTRL UP/DOWN | SHIFT BOOST | LMB FIRE | RMB AIM | Q SHIELD | E SURGE | V CAM | F3 DEBUG",
                w * 0.5f, h - 110.0f, 13.0f, {0.72f, 0.84f, 0.96f, 0.9f}, TextAlign::Center);

    const float btnY = h - 76.0f;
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

    ui.DrawRect(0, 0, w, 126.0f, {bannerCol * 0.16f, 0.95f});
    ui.DrawLine(0, 126.0f, w, 126.0f, 2.0f, {bannerCol, 1.0f});
    ui.DrawWingEmblem(w * 0.5f - 210.0f, 48.0f, 0.55f, {bannerCol, 0.9f});
    ui.DrawWingEmblem(w * 0.5f + 210.0f, 48.0f, 0.55f, {bannerCol, 0.9f});
    ui.DrawString(FontKind::Display, banner, w * 0.5f, 62.0f, 48.0f, {bannerCol, 1.0f}, TextAlign::Center);

    // Large BLUE vs RED Score Badges matching ref_07 panel 09
    ui.DrawBevelPanel(w * 0.5f - 170.0f, 76.0f, 130.0f, 38.0f, 6.0f, {0.03f, 0.18f, 0.30f, 0.95f}, {Palette::ElectricCyan, 0.95f});
    ui.DrawString(FontKind::Mono, std::to_string(match.BlueScore()), w * 0.5f - 105.0f, 105.0f, 26.0f, {Palette::ElectricCyan, 1.0f}, TextAlign::Center);
    ui.DrawString(FontKind::Mono, "VS", w * 0.5f, 102.0f, 16.0f, {Palette::InterfaceWhite, 0.95f}, TextAlign::Center);
    ui.DrawBevelPanel(w * 0.5f + 40.0f, 76.0f, 130.0f, 38.0f, 6.0f, {0.28f, 0.05f, 0.12f, 0.95f}, {Palette::EnemyCrimson, 0.95f});
    ui.DrawString(FontKind::Mono, std::to_string(match.RedScore()), w * 0.5f + 105.0f, 105.0f, 26.0f, {Palette::EnemyCrimson, 1.0f}, TextAlign::Center);

    const float cardW = std::min(520.0f, (w - 110.0f) * 0.5f);
    const float leftX = w * 0.5f - cardW - 12.0f;
    const float rightX = w * 0.5f + 12.0f;
    const Drone& mvp = match.Drones()[static_cast<size_t>(match.MvpDroneId())];
    const Drone* player = match.PlayerDrone();

    ui.DrawBevelPanel(leftX, 140.0f, cardW, 96.0f, 10.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::WarningAmber, 0.95f}, 1.8f);
    ui.DrawBevelPanel(leftX + 16.0f, 152.0f, 64.0f, 22.0f, 4.0f, {Palette::WarningAmber * 0.3f, 0.95f}, {Palette::WarningAmber, 1.0f}, 1.0f);
    ui.DrawString(FontKind::Display, "MVP", leftX + 48.0f, 169.0f, 13.0f, {Palette::WarningAmber, 1.0f}, TextAlign::Center);
    DrawMiniDroneSilhouette(ui, mvp.droneClass, leftX + cardW - 56.0f, 188.0f, {Palette::ElectricCyan, 0.95f});
    ui.DrawString(FontKind::Display, mvp.name + " [" + ToString(mvp.droneClass) + "]", leftX + 92.0f, 170.0f, 19.0f, {Palette::InterfaceWhite, 1.0f});
    ui.DrawString(FontKind::Mono,
                "ELIMS " + std::to_string(mvp.eliminations) + " | ASSISTS " + std::to_string(mvp.assists) +
                    " | SCORE " + std::to_string(mvp.score),
                leftX + 18.0f, 214.0f, 13.5f, {0.75f, 0.88f, 0.98f, 1.0f});

    if (player) {
        const float kd = MatchManager::SafeKD(player->eliminations, player->deaths);
        const float acc = MatchManager::SafeAccuracyPercent(player->shotsHit, player->shotsFired);
        ui.DrawBevelPanel(rightX, 140.0f, cardW, 96.0f, 10.0f, {0.05f, 0.09f, 0.16f, 0.94f}, {Palette::ElectricCyan, 0.9f});
        ui.DrawString(FontKind::Mono, "YOUR TELEMETRY", rightX + 20.0f, 166.0f, 13.5f, {Palette::ElectricCyan, 1.0f});
        ui.DrawString(FontKind::Display,
                    "K/D " + FormatFloat(kd, 2) + "  |  ACC " + FormatFloat(acc, 1) + "%",
                    rightX + 20.0f, 196.0f, 20.0f, {Palette::InterfaceWhite, 1.0f});
        ui.DrawString(FontKind::Mono,
                    "SHOTS " + std::to_string(player->shotsFired) + " | HITS " + std::to_string(player->shotsHit) +
                        " | DMG " + std::to_string(static_cast<int>(player->damageDealt)),
                    rightX + 20.0f, 220.0f, 13.5f, {0.75f, 0.88f, 0.98f, 1.0f});
    }

    DrawScoreboardOverlay(ui, match, 252.0f, std::max(236.0f, h - 354.0f), true);

    const float btnY = h - 82.0f;
    if (ui.DrawButton("PLAY AGAIN", w * 0.5f - 310.0f, btnY, 290.0f, 52.0f, mouse, clicked, Palette::ElectricCyan, true, false, UIconKind::Play)) {
        act.requestSoundClick = true;
        act.requestRestartMatch = true;
    }
    if (ui.DrawButton("RETURN TO HANGAR", w * 0.5f + 20.0f, btnY, 290.0f, 52.0f, mouse, clicked, Palette::ElectricCyan, false, false, UIconKind::Hangar)) {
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
    const float x = 16.0f, y = 200.0f;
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
