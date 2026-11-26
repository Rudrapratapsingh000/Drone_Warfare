#include "platform/InputManager.hpp"

#include <GL/freeglut.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include <cctype>

namespace dw {

InputManager::InputManager() {
    ClearAll();
}

void InputManager::BeginFrame() {
    keysPrev_ = keysDown_;
    specialPrev_ = specialDown_;
    mousePrev_ = mouseDown_;
    mouseDelta_ = glm::vec2(0.0f);
    SyncModifierKeys();
}

void InputManager::ClearAll() {
    keysDown_.fill(false);
    keysPrev_.fill(false);
    specialDown_.fill(false);
    specialPrev_.fill(false);
    mouseDown_.fill(false);
    mousePrev_.fill(false);
    mouseDelta_ = glm::vec2(0.0f);
    firstMouse_ = true;
}

void InputManager::SetWindowSize(int w, int h) {
    windowWidth_ = (w > 0) ? w : 1;
    windowHeight_ = (h > 0) ? h : 1;
}

void InputManager::SetFocused(bool focused) {
    focused_ = focused;
    if (!focused) {
        ClearAll();
    }
}

unsigned char InputManager::NormalizeAscii(unsigned char k) {
    // Ctrl+A..Ctrl+Z produce ASCII 1..26 in FreeGLUT; map back to 'a'..'z'
    if (k >= 1 && k <= 26) {
        return static_cast<unsigned char>('a' + (k - 1));
    }
    return static_cast<unsigned char>(std::tolower(k));
}

void InputManager::OnKeyDown(unsigned char key) {
    if (key == 27 || key == 9 || key == 13 || key == 8 || key == ' ') {
        keysDown_[key] = true;
        return;
    }
    keysDown_[NormalizeAscii(key)] = true;
}

void InputManager::OnKeyUp(unsigned char key) {
    if (key == 27 || key == 9 || key == 13 || key == 8 || key == ' ') {
        keysDown_[key] = false;
        return;
    }
    const unsigned char norm = NormalizeAscii(key);
    keysDown_[norm] = false;
    // Also clear upper/ctrl variants in case Shift/Ctrl changed mid-press
    if (norm >= 'a' && norm <= 'z') {
        keysDown_[norm] = false;
    }
}

void InputManager::OnSpecialDown(int key) {
    if (key >= 0 && key < static_cast<int>(specialDown_.size())) {
        specialDown_[static_cast<size_t>(key)] = true;
    }
}

void InputManager::OnSpecialUp(int key) {
    if (key >= 0 && key < static_cast<int>(specialDown_.size())) {
        specialDown_[static_cast<size_t>(key)] = false;
    }
}

bool InputManager::IsKeyDown(unsigned char key) const {
    const unsigned char k = (key == 27 || key == 9 || key == 13 || key == 8 || key == ' ')
                                ? key
                                : static_cast<unsigned char>(std::tolower(key));
    return keysDown_[k];
}

bool InputManager::WasKeyPressed(unsigned char key) const {
    const unsigned char k = (key == 27 || key == 9 || key == 13 || key == 8 || key == ' ')
                                ? key
                                : static_cast<unsigned char>(std::tolower(key));
    return keysDown_[k] && !keysPrev_[k];
}

bool InputManager::IsSpecialDown(int specialKey) const {
    if (specialKey < 0 || specialKey >= static_cast<int>(specialDown_.size())) return false;
    return specialDown_[static_cast<size_t>(specialKey)];
}

bool InputManager::WasSpecialPressed(int specialKey) const {
    if (specialKey < 0 || specialKey >= static_cast<int>(specialDown_.size())) return false;
    const size_t idx = static_cast<size_t>(specialKey);
    return specialDown_[idx] && !specialPrev_[idx];
}

bool InputManager::IsShiftDown() const {
    return IsSpecialDown(GLUT_KEY_SHIFT_L) || IsSpecialDown(GLUT_KEY_SHIFT_R);
}

bool InputManager::IsCtrlDown() const {
    return IsSpecialDown(GLUT_KEY_CTRL_L) || IsSpecialDown(GLUT_KEY_CTRL_R);
}

void InputManager::OnMouseButton(int button, int state, int x, int y) {
    mousePos_ = glm::vec2(static_cast<float>(x), static_cast<float>(y));
    if (button >= 0 && button < static_cast<int>(mouseDown_.size())) {
        mouseDown_[static_cast<size_t>(button)] = (state == GLUT_DOWN);
    }
}

void InputManager::OnMouseMove(int x, int y, bool cursorLocked) {
    const glm::vec2 pos(static_cast<float>(x), static_cast<float>(y));
    mousePos_ = pos;

    if (!focused_) {
        lastMousePos_ = pos;
        return;
    }

    if (cursorLocked) {
        const float cx = static_cast<float>(windowWidth_ / 2);
        const float cy = static_cast<float>(windowHeight_ / 2);
        if (ignoreNextWarp_) {
            ignoreNextWarp_ = false;
            lastMousePos_ = glm::vec2(cx, cy);
            return;
        }
        const float dx = pos.x - cx;
        const float dy = pos.y - cy;
        if (std::abs(dx) > 0.0f || std::abs(dy) > 0.0f) {
            mouseDelta_.x += dx;
            mouseDelta_.y += dy;
            ignoreNextWarp_ = true;
            glutWarpPointer(windowWidth_ / 2, windowHeight_ / 2);
        }
        lastMousePos_ = glm::vec2(cx, cy);
    } else {
        if (firstMouse_) {
            firstMouse_ = false;
            lastMousePos_ = pos;
        }
        mouseDelta_ += (pos - lastMousePos_);
        lastMousePos_ = pos;
    }
}

void InputManager::SetCursorLocked(bool locked, int centerX, int centerY) {
    if (cursorLocked_ == locked) return;
    cursorLocked_ = locked;
    firstMouse_ = true;
    mouseDelta_ = glm::vec2(0.0f);
    if (locked) {
        glutSetCursor(GLUT_CURSOR_NONE);
        ignoreNextWarp_ = true;
        glutWarpPointer(centerX, centerY);
        lastMousePos_ = glm::vec2(static_cast<float>(centerX), static_cast<float>(centerY));
    } else {
        glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
    }
}

bool InputManager::IsMouseDown(int button) const {
    if (button < 0 || button >= static_cast<int>(mouseDown_.size())) return false;
    return mouseDown_[static_cast<size_t>(button)];
}

bool InputManager::WasMousePressed(int button) const {
    if (button < 0 || button >= static_cast<int>(mouseDown_.size())) return false;
    const size_t idx = static_cast<size_t>(button);
    return mouseDown_[idx] && !mousePrev_[idx];
}

bool InputManager::WasMouseReleased(int button) const {
    if (button < 0 || button >= static_cast<int>(mouseDown_.size())) return false;
    const size_t idx = static_cast<size_t>(button);
    return !mouseDown_[idx] && mousePrev_[idx];
}

void InputManager::SyncModifierKeys() {
#ifdef _WIN32
    if (!focused_) return;
    auto isVkDown = [](int vk) -> bool {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    };
    specialDown_[GLUT_KEY_SHIFT_L] = isVkDown(VK_LSHIFT) || isVkDown(VK_SHIFT);
    specialDown_[GLUT_KEY_SHIFT_R] = isVkDown(VK_RSHIFT);
    specialDown_[GLUT_KEY_CTRL_L]  = isVkDown(VK_LCONTROL) || isVkDown(VK_CONTROL);
    specialDown_[GLUT_KEY_CTRL_R]  = isVkDown(VK_RCONTROL);
    keysDown_['w'] = isVkDown('W') || keysDown_['w'];
    keysDown_['a'] = isVkDown('A') || keysDown_['a'];
    keysDown_['s'] = isVkDown('S') || keysDown_['s'];
    keysDown_['d'] = isVkDown('D') || keysDown_['d'];
    // Release if key is physically up
    if (!isVkDown('W')) keysDown_['w'] = false;
    if (!isVkDown('A')) keysDown_['a'] = false;
    if (!isVkDown('S')) keysDown_['s'] = false;
    if (!isVkDown('D')) keysDown_['d'] = false;
    if (!isVkDown(VK_SPACE)) keysDown_[' '] = false;
    if (!isVkDown(VK_TAB))   keysDown_['\t'] = false;
#endif
}

} // namespace dw
