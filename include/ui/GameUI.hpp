#pragma once

#include "core/GameStateManager.hpp"
#include "core/Time.hpp"
#include "core/Types.hpp"
#include "gameplay/MatchManager.hpp"
#include "platform/InputManager.hpp"
#include "renderer/Camera.hpp"
#include "ui/UIRenderer.hpp"

#include <glm/glm.hpp>
#include <string>

namespace dw {

struct UIActionRequests {
    bool requestPlayMatch = false;
    bool requestStartDeploy = false;
    bool requestRestartMatch = false;
    bool requestReturnToLobby = false;
    bool requestApplySettings = false;
    bool requestResetSettings = false;
    bool requestSaveSelectedDrone = false;
    bool requestResetCareerStats = false;
    bool requestExitGame = false;
    bool requestSoundClick = false;
};

class GameUI {
public:
    void Render(GameState state,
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
                UIActionRequests& outActions);

    DroneClass HangarPreviewClass() const { return hangarPreviewClass_; }
    void SetHangarPreviewClass(DroneClass c) { hangarPreviewClass_ = c; }

private:
    void DrawSplash(UIRenderer& ui, const GameStateManager& gsm, const GameConfig& cfg);
    void DrawMainMenu(UIRenderer& ui, GameStateManager& gsm, const GameConfig& cfg,
                      const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawHangar(UIRenderer& ui, GameStateManager& gsm, GameConfig& cfg,
                    const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawMatchConfig(UIRenderer& ui, GameStateManager& gsm, GameConfig& cfg,
                         const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawLoading(UIRenderer& ui);
    void DrawGameplayHUD(UIRenderer& ui, GameState state, const MatchManager& match,
                         const Camera& camera, CameraMode camMode, EmitterType emitter,
                         bool expandedMinimap, const GameConfig& cfg);
    void DrawFirstPersonOverlay(UIRenderer& ui, const Drone& player, const MatchManager& match);
    void DrawMinimap(UIRenderer& ui, const MatchManager& match, const Drone& player, bool expanded);
    void DrawScoreboardOverlay(UIRenderer& ui, const MatchManager& match, float yStart, float panelH, bool isResults);
    void DrawPauseMenu(UIRenderer& ui, GameStateManager& gsm,
                       const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawSettings(UIRenderer& ui, GameStateManager& gsm, GameConfig& pending,
                      const glm::vec2& mouse, bool mouseDown, bool clicked, UIActionRequests& act);
    void DrawResults(UIRenderer& ui, GameStateManager& gsm, const MatchManager& match,
                     const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawStatistics(UIRenderer& ui, GameStateManager& gsm, const CareerStats& stats,
                        const glm::vec2& mouse, bool clicked, UIActionRequests& act);
    void DrawDebugOverlay(UIRenderer& ui, GameState state, const MatchManager& match,
                          uint32_t drawCalls, uint32_t culled, size_t particles, const Time& time);

    DroneClass hangarPreviewClass_ = DroneClass::Vanguard;
};

} // namespace dw
