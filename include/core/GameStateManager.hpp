#pragma once

#include "core/Types.hpp"
#include <vector>

namespace dw {

class GameStateManager {
public:
    GameStateManager() = default;

    GameState Current() const { return current_; }
    GameState Previous() const { return previous_; }
    GameState SettingsReturnTarget() const { return settingsReturnTarget_; }
    float TimeInState() const { return timeInState_; }

    bool CanTransition(GameState from, GameState to) const;
    bool TransitionTo(GameState next);
    void Update(float dt);
    void ForceState(GameState state);

private:
    GameState current_ = GameState::Splash;
    GameState previous_ = GameState::Splash;
    GameState settingsReturnTarget_ = GameState::MainMenu;
    float timeInState_ = 0.0f;
};

} // namespace dw
