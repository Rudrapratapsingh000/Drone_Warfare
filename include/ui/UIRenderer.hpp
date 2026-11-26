#pragma once

#include "core/Types.hpp"
#include "renderer/Shader.hpp"

#include <glm/glm.hpp>
#include <stb_truetype.h>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace dw {

enum class FontKind {
    Display = 0, // Orbitron
    Mono    = 1  // Share Tech Mono
};

enum class TextAlign {
    Left,
    Center,
    Right
};

enum class UIconKind {
    None = 0,
    Play,
    Hangar,
    Arena,
    Gear,
    Stats,
    Exit,
    Shield,
    Surge,
    Boost,
    Pulse,
    Orb
};

class UIRenderer {
public:
    UIRenderer() = default;
    ~UIRenderer();

    bool Initialize(const std::string& shaderDir, const std::string& fontDir, int width, int height);
    void Shutdown();
    void Resize(int width, int height);

    void BeginFrame();
    void EndFrame();

    float Width() const { return static_cast<float>(width_); }
    float Height() const { return static_cast<float>(height_); }

    // Drawing primitives (coordinates in pixels, origin top-left)
    void DrawRect(float x, float y, float w, float h, const glm::vec4& color);
    void DrawGradientRect(float x, float y, float w, float h, const glm::vec4& topColor, const glm::vec4& botColor);
    void DrawHorizontalGradientRect(float x, float y, float w, float h, const glm::vec4& leftColor, const glm::vec4& rightColor);
    void DrawRectOutline(float x, float y, float w, float h, float thickness, const glm::vec4& color);
    void DrawBevelPanel(float x, float y, float w, float h, float bevel,
                        const glm::vec4& fill, const glm::vec4& border, float borderThick = 1.5f);
    void DrawLine(float x0, float y0, float x1, float y1, float thickness, const glm::vec4& color);
    void DrawCircle(float cx, float cy, float radius, int segments, const glm::vec4& color);
    void DrawRing(float cx, float cy, float radius, float thickness, int segments,
                  const glm::vec4& color, float arcFraction = 1.0f, float startAngle = -1.5708f);
    void DrawProgressBar(float x, float y, float w, float h, float fraction,
                         const glm::vec4& fill, const glm::vec4& bg, const glm::vec4& border);
    void DrawTriangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c, const glm::vec4& color);
    void DrawWingEmblem(float cx, float cy, float scale, const glm::vec4& color);
    void DrawIcon(UIconKind icon, float cx, float cy, float size, const glm::vec4& color);

    float MeasureTextWidth(FontKind font, const std::string& text, float pixelSize) const;
    void DrawString(FontKind font, const std::string& text, float x, float y, float pixelSize,
                    const glm::vec4& color, TextAlign align = TextAlign::Left);

    // Interactive widgets
    bool DrawButton(const std::string& label, float x, float y, float w, float h,
                    const glm::vec2& mousePos, bool mouseClicked,
                    const glm::vec3& accentColor = Palette::ElectricCyan,
                    bool selected = false, bool destructive = false,
                    UIconKind icon = UIconKind::None);

    bool DrawToggle(const std::string& label, bool& value,
                    float x, float y, float w, float h,
                    const glm::vec2& mousePos, bool mouseClicked,
                    const glm::vec3& accentColor = Palette::ElectricCyan);

    bool DrawStepper(const std::string& label, const std::string& valueText,
                     float x, float y, float w, float h,
                     const glm::vec2& mousePos, bool mouseClicked, int& outDelta,
                     const glm::vec3& accentColor = Palette::ElectricCyan);

    bool DrawSlider(const std::string& label, float& value, float minVal, float maxVal,
                    const std::string& formattedValue,
                    float x, float y, float w, float h,
                    const glm::vec2& mousePos, bool mouseDown,
                    const glm::vec3& accentColor = Palette::ElectricCyan);

private:
    struct UIVertex {
        glm::vec2 pos;
        glm::vec2 uv;
        glm::vec4 color;
    };

    struct FontAtlas {
        unsigned int texId = 0;
        float bakedPixelSize = 40.0f;
        std::array<stbtt_bakedchar, 96> cdata{};
        bool loaded = false;
    };

    bool LoadFont(FontKind kind, const std::string& ttfPath, float bakedPx);
    void FlushBatch(bool textured, unsigned int texId);

    int width_ = 1280;
    int height_ = 720;
    std::unique_ptr<Shader> shader_;
    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;

    std::array<FontAtlas, 2> fonts_;
    std::vector<UIVertex> solidVerts_;
    std::array<std::vector<UIVertex>, 2> textVerts_;
};

} // namespace dw
