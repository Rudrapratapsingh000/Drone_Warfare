#pragma once

#include <string>

namespace dw {

class InputManager;

class Window {
public:
    Window() = default;
    ~Window();

    bool Initialize(int argc, char** argv, const std::string& title,
                    int width, int height, bool fullscreen, bool vsync,
                    InputManager* input);

    void SetSize(int width, int height);
    void SetFullscreen(bool fullscreen);
    void SetVSync(bool vsync);
    void SwapBuffers();
    void PollEvents();
    void Close();

    int Width() const { return width_; }
    int Height() const { return height_; }
    float AspectRatio() const { return (height_ > 0) ? static_cast<float>(width_) / static_cast<float>(height_) : 16.0f / 9.0f; }
    bool IsFullscreen() const { return fullscreen_; }
    bool ShouldClose() const { return shouldClose_; }
    bool IsOpenGLCore33() const { return coreProfile_; }

    // Called by FreeGLUT static callbacks
    void HandleReshape(int w, int h);
    void HandleClose();

private:
    int windowId_ = -1;
    int width_ = 1280;
    int height_ = 720;
    int windowedWidth_ = 1280;
    int windowedHeight_ = 720;
    bool fullscreen_ = false;
    bool vsync_ = true;
    bool shouldClose_ = false;
    bool coreProfile_ = false;
    InputManager* input_ = nullptr;
};

} // namespace dw
