#include "core/GameStateManager.hpp"
#include "core/Logger.hpp"

namespace dw {

bool GameStateManager::CanTransition(GameState from, GameState to) const {
    if (from == to) return false;
    if (to == GameState::Exit) return true;

    switch (from) {
        case GameState::Splash:
            return to == GameState::MainMenu;
        case GameState::MainMenu:
            return to == GameState::Hangar ||
                   to == GameState::MatchConfiguration ||
                   to == GameState::Settings ||
                   to == GameState::Statistics ||
                   to == GameState::Loading;
        case GameState::Hangar:
            return to == GameState::MainMenu || to == GameState::MatchConfiguration;
        case GameState::MatchConfiguration:
            return to == GameState::MainMenu || to == GameState::Hangar || to == GameState::Loading;
        case GameState::Loading:
            return to == GameState::Countdown || to == GameState::MainMenu;
        case GameState::Countdown:
            return to == GameState::Playing || to == GameState::Paused || to == GameState::MainMenu;
        case GameState::Playing:
            return to == GameState::Paused || to == GameState::Results || to == GameState::MainMenu;
        case GameState::Paused:
            return to == GameState::Playing || to == GameState::Settings ||
                   to == GameState::Countdown || to == GameState::Loading ||
                   to == GameState::MainMenu;
        case GameState::Results:
            return to == GameState::Countdown || to == GameState::Loading ||
                   to == GameState::Hangar || to == GameState::MainMenu;
        case GameState::Settings:
            return to == GameState::MainMenu || to == GameState::Paused;
        case GameState::Statistics:
            return to == GameState::MainMenu;
        case GameState::Exit:
            return false;
    }
    return false;
}

bool GameStateManager::TransitionTo(GameState next) {
    if (!CanTransition(current_, next)) {
        DW_LOG_WARN("State", std::string("Rejected transition ") + ToString(current_) + " -> " + ToString(next));
        return false;
    }
    if (next == GameState::Settings) {
        settingsReturnTarget_ = (current_ == GameState::Paused) ? GameState::Paused : GameState::MainMenu;
    }
    previous_ = current_;
    current_ = next;
    timeInState_ = 0.0f;
    DW_LOG_INFO("State", std::string("Transitioned ") + ToString(previous_) + " -> " + ToString(current_));
    return true;
}

void GameStateManager::Update(float dt) {
    timeInState_ += dt;
}

void GameStateManager::ForceState(GameState state) {
    previous_ = current_;
    current_ = state;
    timeInState_ = 0.0f;
}

} // namespace dw
