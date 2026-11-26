#pragma once

#include <glm/glm.hpp>
#include <array>

namespace dw {

class InputManager {
public:
    InputManager();

    void BeginFrame();
    void ClearAll();

    void SetWindowSize(int w, int h);
    void SetFocused(bool focused);
    bool IsFocused() const { return focused_; }

    // Keyboard
    void OnKeyDown(unsigned char key);
    void OnKeyUp(unsigned char key);
    void OnSpecialDown(int key);
    void OnSpecialUp(int key);

    bool IsKeyDown(unsigned char key) const;
    bool WasKeyPressed(unsigned char key) const;
    bool IsSpecialDown(int specialKey) const;
    bool WasSpecialPressed(int specialKey) const;

    bool IsShiftDown() const;
    bool IsCtrlDown() const;

    // Mouse
    void OnMouseButton(int button, int state, int x, int y);
    void OnMouseMove(int x, int y, bool cursorLocked);
    void SetCursorLocked(bool locked, int centerX, int centerY);
    bool IsCursorLocked() const { return cursorLocked_; }

    bool IsMouseDown(int button) const;
    bool WasMousePressed(int button) const;
    bool WasMouseReleased(int button) const;

    glm::vec2 MousePosition() const { return mousePos_; }
    glm::vec2 MouseDelta() const { return mouseDelta_; }

    // Poll async modifier keys on Windows so Shift/Ctrl work reliably with FreeGLUT
    void SyncModifierKeys();

private:
    static unsigned char NormalizeAscii(unsigned char k);

    std::array<bool, 256> keysDown_{};
    std::array<bool, 256> keysPrev_{};
    std::array<bool, 512> specialDown_{};
    std::array<bool, 512> specialPrev_{};
    std::array<bool, 8> mouseDown_{};
    std::array<bool, 8> mousePrev_{};

    glm::vec2 mousePos_{0.0f, 0.0f};
    glm::vec2 lastMousePos_{0.0f, 0.0f};
    glm::vec2 mouseDelta_{0.0f, 0.0f};
    bool firstMouse_ = true;
    bool cursorLocked_ = false;
    bool ignoreNextWarp_ = false;
    bool focused_ = true;
    int windowWidth_ = 1280;
    int windowHeight_ = 720;
};

} // namespace dw
