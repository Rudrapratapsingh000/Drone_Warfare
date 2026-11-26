#define STB_TRUETYPE_IMPLEMENTATION
#include "ui/UIRenderer.hpp"
#include "core/Logger.hpp"

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace dw {

namespace {
constexpr int kAtlasSize = 512;
} // namespace

UIRenderer::~UIRenderer() {
    Shutdown();
}

bool UIRenderer::Initialize(const std::string& shaderDir, const std::string& fontDir, int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);

    shader_ = std::make_unique<Shader>();
    if (!shader_->LoadFromFiles(shaderDir + "/ui.vert", shaderDir + "/ui.frag")) {
        DW_LOG_ERROR("UIRenderer", "Failed to load UI shaders.");
        return false;
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, 65536 * sizeof(UIVertex), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UIVertex), reinterpret_cast<void*>(offsetof(UIVertex, pos)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UIVertex), reinterpret_cast<void*>(offsetof(UIVertex, uv)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(UIVertex), reinterpret_cast<void*>(offsetof(UIVertex, color)));
    glBindVertexArray(0);

    if (!LoadFont(FontKind::Display, fontDir + "/Orbitron.ttf", 44.0f)) {
        LoadFont(FontKind::Display, "C:/Windows/Fonts/segoeui.ttf", 40.0f);
    }
    if (!LoadFont(FontKind::Mono, fontDir + "/ShareTechMono-Regular.ttf", 34.0f)) {
        LoadFont(FontKind::Mono, "C:/Windows/Fonts/consola.ttf", 34.0f);
    }

    return true;
}

bool UIRenderer::LoadFont(FontKind kind, const std::string& ttfPath, float bakedPx) {
    std::ifstream f(ttfPath, std::ios::binary | std::ios::ate);
    if (!f.is_open()) {
        DW_LOG_WARN("UIRenderer", "Font file missing: " + ttfPath);
        return false;
    }
    const std::streamsize sz = f.tellg();
    f.seekg(0, std::ios::beg);
    std::vector<unsigned char> ttfBuf(static_cast<size_t>(sz));
    if (!f.read(reinterpret_cast<char*>(ttfBuf.data()), sz)) {
        return false;
    }

    std::vector<unsigned char> bitmap(kAtlasSize * kAtlasSize, 0);
    FontAtlas& atlas = fonts_[static_cast<size_t>(kind)];
    const int res = stbtt_BakeFontBitmap(ttfBuf.data(), 0, bakedPx,
                                         bitmap.data(), kAtlasSize, kAtlasSize,
                                         32, 96, atlas.cdata.data());
    if (res <= 0) {
        DW_LOG_WARN("UIRenderer", "stbtt_BakeFontBitmap failed for: " + ttfPath);
        return false;
    }

    if (atlas.texId != 0) glDeleteTextures(1, &atlas.texId);
    glGenTextures(1, &atlas.texId);
    glBindTexture(GL_TEXTURE_2D, atlas.texId);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, kAtlasSize, kAtlasSize, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);

    atlas.bakedPixelSize = bakedPx;
    atlas.loaded = true;
    DW_LOG_INFO("UIRenderer", "Loaded font: " + ttfPath);
    return true;
}

void UIRenderer::Shutdown() {
    for (auto& a : fonts_) {
        if (a.texId != 0) {
            glDeleteTextures(1, &a.texId);
            a.texId = 0;
        }
        a.loaded = false;
    }
    if (vbo_) { glDeleteBuffers(1, &vbo_); vbo_ = 0; }
    if (vao_) { glDeleteVertexArrays(1, &vao_); vao_ = 0; }
    shader_.reset();
}

void UIRenderer::Resize(int width, int height) {
    width_ = std::max(width, 1);
    height_ = std::max(height, 1);
}

void UIRenderer::BeginFrame() {
    solidVerts_.clear();
    textVerts_[0].clear();
    textVerts_[1].clear();
}

void UIRenderer::FlushBatch(bool textured, unsigned int texId) {
    const auto& verts = textured ? textVerts_[texId == fonts_[0].texId ? 0 : 1] : solidVerts_;
    if (verts.empty() || !shader_) return;

    shader_->SetInt("uUseTexture", textured ? 1 : 0);
    if (textured) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texId);
        shader_->SetInt("uFontTex", 0);
    }

    const size_t maxV = std::min<size_t>(verts.size(), 65536);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(maxV * sizeof(UIVertex)), verts.data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(maxV));
}

void UIRenderer::EndFrame() {
    if (!shader_ || vao_ == 0) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader_->Use();
    const glm::mat4 ortho = glm::ortho(0.0f, Width(), Height(), 0.0f, -1.0f, 1.0f);
    shader_->SetMat4("uOrtho", ortho);
    glBindVertexArray(vao_);

    FlushBatch(false, 0);
    if (fonts_[0].loaded && !textVerts_[0].empty()) FlushBatch(true, fonts_[0].texId);
    if (fonts_[1].loaded && !textVerts_[1].empty()) FlushBatch(true, fonts_[1].texId);

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void UIRenderer::DrawRect(float x, float y, float w, float h, const glm::vec4& color) {
    DrawGradientRect(x, y, w, h, color, color);
}

void UIRenderer::DrawGradientRect(float x, float y, float w, float h,
                                  const glm::vec4& topColor, const glm::vec4& botColor) {
    const UIVertex v0{{x,     y    }, {0, 0}, topColor};
    const UIVertex v1{{x + w, y    }, {1, 0}, topColor};
    const UIVertex v2{{x + w, y + h}, {1, 1}, botColor};
    const UIVertex v3{{x,     y + h}, {0, 1}, botColor};
    solidVerts_.insert(solidVerts_.end(), {v0, v1, v2, v0, v2, v3});
}

void UIRenderer::DrawHorizontalGradientRect(float x, float y, float w, float h,
                                            const glm::vec4& leftColor, const glm::vec4& rightColor) {
    const UIVertex v0{{x,     y    }, {0, 0}, leftColor};
    const UIVertex v1{{x + w, y    }, {1, 0}, rightColor};
    const UIVertex v2{{x + w, y + h}, {1, 1}, rightColor};
    const UIVertex v3{{x,     y + h}, {0, 1}, leftColor};
    solidVerts_.insert(solidVerts_.end(), {v0, v1, v2, v0, v2, v3});
}

void UIRenderer::DrawRectOutline(float x, float y, float w, float h, float t, const glm::vec4& color) {
    DrawRect(x, y, w, t, color);
    DrawRect(x, y + h - t, w, t, color);
    DrawRect(x, y + t, t, std::max(0.0f, h - 2.0f * t), color);
    DrawRect(x + w - t, y + t, t, std::max(0.0f, h - 2.0f * t), color);
}

void UIRenderer::DrawBevelPanel(float x, float y, float w, float h, float bevel,
                                const glm::vec4& fill, const glm::vec4& border, float borderThick) {
    const float b = std::min({bevel, w * 0.25f, h * 0.25f});
    // Cut top-right and bottom-left corners using a polygon fan
    const std::array<glm::vec2, 6> pts{
        glm::vec2{x,         y},
        glm::vec2{x + w - b, y},
        glm::vec2{x + w,     y + b},
        glm::vec2{x + w,     y + h},
        glm::vec2{x + b,     y + h},
        glm::vec2{x,         y + h - b}
    };
    const glm::vec2 c(x + w * 0.5f, y + h * 0.5f);
    for (size_t i = 0; i < pts.size(); ++i) {
        const glm::vec2& p0 = pts[i];
        const glm::vec2& p1 = pts[(i + 1) % pts.size()];
        solidVerts_.push_back({c, {0, 0}, fill});
        solidVerts_.push_back({p0, {0, 0}, fill});
        solidVerts_.push_back({p1, {0, 0}, fill});
    }
    if (borderThick > 0.0f) {
        for (size_t i = 0; i < pts.size(); ++i) {
            const glm::vec2& p0 = pts[i];
            const glm::vec2& p1 = pts[(i + 1) % pts.size()];
            DrawLine(p0.x, p0.y, p1.x, p1.y, borderThick, border);
        }
    }
}

void UIRenderer::DrawLine(float x0, float y0, float x1, float y1, float thickness, const glm::vec4& color) {
    const glm::vec2 d(x1 - x0, y1 - y0);
    const float len = glm::length(d);
    if (len < 1e-4f) return;
    const glm::vec2 n(-d.y / len * (thickness * 0.5f), d.x / len * (thickness * 0.5f));
    const UIVertex v0{{x0 - n.x, y0 - n.y}, {0, 0}, color};
    const UIVertex v1{{x1 - n.x, y1 - n.y}, {0, 0}, color};
    const UIVertex v2{{x1 + n.x, y1 + n.y}, {0, 0}, color};
    const UIVertex v3{{x0 + n.x, y0 + n.y}, {0, 0}, color};
    solidVerts_.insert(solidVerts_.end(), {v0, v1, v2, v0, v2, v3});
}

void UIRenderer::DrawCircle(float cx, float cy, float radius, int segments, const glm::vec4& color) {
    for (int i = 0; i < segments; ++i) {
        const float a0 = static_cast<float>(i) / segments * 6.2831853f;
        const float a1 = static_cast<float>(i + 1) / segments * 6.2831853f;
        solidVerts_.push_back({{cx, cy}, {0, 0}, color});
        solidVerts_.push_back({{cx + std::cos(a0) * radius, cy + std::sin(a0) * radius}, {0, 0}, color});
        solidVerts_.push_back({{cx + std::cos(a1) * radius, cy + std::sin(a1) * radius}, {0, 0}, color});
    }
}

void UIRenderer::DrawRing(float cx, float cy, float radius, float thickness, int segments,
                          const glm::vec4& color, float arcFraction, float startAngle) {
    const float rIn = std::max(0.5f, radius - thickness * 0.5f);
    const float rOut = radius + thickness * 0.5f;
    const float totalAng = std::clamp(arcFraction, 0.0f, 1.0f) * 6.2831853f;
    const int steps = std::max(1, static_cast<int>(std::ceil(segments * arcFraction)));
    for (int i = 0; i < steps; ++i) {
        const float a0 = startAngle + totalAng * (static_cast<float>(i) / steps);
        const float a1 = startAngle + totalAng * (static_cast<float>(i + 1) / steps);
        const glm::vec2 p0In(cx + std::cos(a0) * rIn, cy + std::sin(a0) * rIn);
        const glm::vec2 p0Out(cx + std::cos(a0) * rOut, cy + std::sin(a0) * rOut);
        const glm::vec2 p1Out(cx + std::cos(a1) * rOut, cy + std::sin(a1) * rOut);
        const glm::vec2 p1In(cx + std::cos(a1) * rIn, cy + std::sin(a1) * rIn);
        solidVerts_.push_back({p0In, {0, 0}, color});
        solidVerts_.push_back({p0Out, {0, 0}, color});
        solidVerts_.push_back({p1Out, {0, 0}, color});
        solidVerts_.push_back({p0In, {0, 0}, color});
        solidVerts_.push_back({p1Out, {0, 0}, color});
        solidVerts_.push_back({p1In, {0, 0}, color});
    }
}

void UIRenderer::DrawProgressBar(float x, float y, float w, float h, float fraction,
                                 const glm::vec4& fill, const glm::vec4& bg, const glm::vec4& border) {
    DrawRect(x, y, w, h, bg);
    const float f = std::clamp(fraction, 0.0f, 1.0f);
    if (f > 0.001f) {
        DrawGradientRect(x, y, w * f, h, fill, fill * glm::vec4(0.75f, 0.75f, 0.75f, 1.0f));
    }
    DrawRectOutline(x, y, w, h, 1.2f, border);
}

void UIRenderer::DrawTriangle(const glm::vec2& a, const glm::vec2& b, const glm::vec2& c, const glm::vec4& color) {
    solidVerts_.push_back({a, {0, 0}, color});
    solidVerts_.push_back({b, {0, 0}, color});
    solidVerts_.push_back({c, {0, 0}, color});
}

void UIRenderer::DrawWingEmblem(float cx, float cy, float scale, const glm::vec4& color) {
    // Winged futuristic drone logo emblem matching ref_01 & ref_07
    DrawTriangle({cx, cy - 16.0f * scale}, {cx + 12.0f * scale, cy}, {cx, cy + 20.0f * scale}, color);
    DrawTriangle({cx, cy - 16.0f * scale}, {cx, cy + 20.0f * scale}, {cx - 12.0f * scale, cy}, color);

    for (float s : {-1.0f, 1.0f}) {
        DrawTriangle({cx + s * 14.0f * scale, cy - 2.0f * scale},
                     {cx + s * 68.0f * scale, cy - 22.0f * scale},
                     {cx + s * 54.0f * scale, cy + 2.0f * scale}, color);
        DrawTriangle({cx + s * 14.0f * scale, cy - 2.0f * scale},
                     {cx + s * 54.0f * scale, cy + 2.0f * scale},
                     {cx + s * 18.0f * scale, cy + 8.0f * scale}, color);
        DrawLine(cx + s * 22.0f * scale, cy + 12.0f * scale,
                 cx + s * 46.0f * scale, cy + 6.0f * scale, 2.2f * scale, color);
    }
}

void UIRenderer::DrawIcon(UIconKind icon, float cx, float cy, float size, const glm::vec4& color) {
    const float r = size * 0.48f;
    switch (icon) {
        case UIconKind::None:
            break;
        case UIconKind::Play:
            DrawTriangle({cx - r * 0.65f, cy - r * 0.85f},
                         {cx + r * 0.90f, cy},
                         {cx - r * 0.65f, cy + r * 0.85f}, color);
            break;
        case UIconKind::Hangar:
            DrawLine(cx - r, cy - r * 0.55f, cx + r, cy + r * 0.55f, 2.0f, color);
            DrawLine(cx - r, cy + r * 0.55f, cx + r, cy - r * 0.55f, 2.0f, color);
            DrawCircle(cx, cy, r * 0.34f, 10, color);
            DrawRing(cx - r * 0.82f, cy - r * 0.45f, r * 0.30f, 1.5f, 12, color);
            DrawRing(cx + r * 0.82f, cy - r * 0.45f, r * 0.30f, 1.5f, 12, color);
            break;
        case UIconKind::Arena:
            DrawRing(cx, cy, r * 0.85f, 1.8f, 6, color);
            DrawCircle(cx, cy, r * 0.25f, 8, color);
            break;
        case UIconKind::Gear:
            DrawRing(cx, cy, r * 0.62f, 3.0f, 12, color);
            DrawCircle(cx, cy, r * 0.22f, 8, color);
            for (int k = 0; k < 6; ++k) {
                const float a = static_cast<float>(k) * 1.0471975f;
                DrawLine(cx + std::cos(a) * r * 0.55f, cy + std::sin(a) * r * 0.55f,
                         cx + std::cos(a) * r * 0.96f, cy + std::sin(a) * r * 0.96f, 2.6f, color);
            }
            break;
        case UIconKind::Stats:
            DrawRect(cx - r * 0.82f, cy + r * 0.1f, r * 0.42f, r * 0.72f, color);
            DrawRect(cx - r * 0.21f, cy - r * 0.45f, r * 0.42f, r * 1.27f, color);
            DrawRect(cx + r * 0.40f, cy - r * 0.82f, r * 0.42f, r * 1.64f, color);
            break;
        case UIconKind::Exit:
            DrawRectOutline(cx - r * 0.75f, cy - r * 0.75f, r * 1.1f, r * 1.5f, 1.8f, color);
            DrawLine(cx - r * 0.1f, cy, cx + r * 0.88f, cy, 2.0f, color);
            DrawTriangle({cx + r * 0.48f, cy - r * 0.40f},
                         {cx + r * 0.95f, cy},
                         {cx + r * 0.48f, cy + r * 0.40f}, color);
            break;
        case UIconKind::Shield:
            DrawRing(cx, cy, r * 0.82f, 2.0f, 6, color);
            DrawCircle(cx, cy, r * 0.32f, 6, {color.r, color.g, color.b, color.a * 0.6f});
            break;
        case UIconKind::Surge:
            DrawTriangle({cx + r * 0.25f, cy - r * 0.9f},
                         {cx - r * 0.55f, cy + r * 0.1f},
                         {cx + r * 0.10f, cy + r * 0.1f}, color);
            DrawTriangle({cx - r * 0.10f, cy - r * 0.1f},
                         {cx + r * 0.55f, cy - r * 0.1f},
                         {cx - r * 0.25f, cy + r * 0.9f}, color);
            break;
        case UIconKind::Boost:
            for (float yo : {-r * 0.25f, r * 0.35f}) {
                DrawLine(cx - r * 0.58f, cy + yo + r * 0.25f, cx, cy + yo - r * 0.35f, 2.4f, color);
                DrawLine(cx + r * 0.58f, cy + yo + r * 0.25f, cx, cy + yo - r * 0.35f, 2.4f, color);
            }
            break;
        case UIconKind::Pulse:
            DrawRing(cx, cy, r * 0.72f, 1.8f, 16, color);
            DrawCircle(cx, cy, r * 0.24f, 10, color);
            break;
        case UIconKind::Orb:
            DrawCircle(cx, cy, r * 0.52f, 14, color);
            DrawRing(cx, cy, r * 0.88f, 1.4f, 16, {color.r, color.g, color.b, color.a * 0.65f});
            break;
    }
}

float UIRenderer::MeasureTextWidth(FontKind font, const std::string& text, float pixelSize) const {
    const FontAtlas& atlas = fonts_[static_cast<size_t>(font)];
    if (!atlas.loaded) return static_cast<float>(text.size()) * pixelSize * 0.55f;
    const float scale = pixelSize / atlas.bakedPixelSize;
    float x = 0.0f, y = 0.0f;
    for (unsigned char c : text) {
        if (c >= 32 && c < 128) {
            stbtt_aligned_quad q;
            stbtt_GetBakedQuad(atlas.cdata.data(), kAtlasSize, kAtlasSize, c - 32, &x, &y, &q, 1);
        }
    }
    return x * scale;
}

void UIRenderer::DrawString(FontKind font, const std::string& text, float x, float y, float pixelSize,
                            const glm::vec4& color, TextAlign align) {
    const size_t idx = static_cast<size_t>(font);
    const FontAtlas& atlas = fonts_[idx];
    if (!atlas.loaded) return;

    const float scale = pixelSize / atlas.bakedPixelSize;
    float startX = x;
    if (align == TextAlign::Center) {
        startX -= MeasureTextWidth(font, text, pixelSize) * 0.5f;
    } else if (align == TextAlign::Right) {
        startX -= MeasureTextWidth(font, text, pixelSize);
    }

    float penX = 0.0f;
    float penY = 0.0f;
    auto& out = textVerts_[idx];

    for (unsigned char c : text) {
        if (c < 32 || c >= 128) continue;
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(atlas.cdata.data(), kAtlasSize, kAtlasSize, c - 32, &penX, &penY, &q, 1);
        const float x0 = startX + q.x0 * scale;
        const float y0 = y + q.y0 * scale;
        const float x1 = startX + q.x1 * scale;
        const float y1 = y + q.y1 * scale;
        out.push_back({{x0, y0}, {q.s0, q.t0}, color});
        out.push_back({{x1, y0}, {q.s1, q.t0}, color});
        out.push_back({{x1, y1}, {q.s1, q.t1}, color});
        out.push_back({{x0, y0}, {q.s0, q.t0}, color});
        out.push_back({{x1, y1}, {q.s1, q.t1}, color});
        out.push_back({{x0, y1}, {q.s0, q.t1}, color});
    }
}

bool UIRenderer::DrawButton(const std::string& label, float x, float y, float w, float h,
                            const glm::vec2& mousePos, bool mouseClicked,
                            const glm::vec3& accentColor, bool selected, bool destructive,
                            UIconKind icon) {
    const bool hovered = (mousePos.x >= x && mousePos.x <= x + w && mousePos.y >= y && mousePos.y <= y + h);
    const glm::vec3 baseCol = destructive ? Palette::EnemyCrimson : accentColor;

    glm::vec4 fill = selected ? glm::vec4(baseCol * 0.30f, 0.92f)
                   : hovered  ? glm::vec4(baseCol * 0.22f + glm::vec3(0.05f), 0.90f)
                              : glm::vec4(0.055f, 0.095f, 0.165f, 0.88f);
    glm::vec4 border = (hovered || selected) ? glm::vec4(baseCol, 0.95f)
                                             : glm::vec4(Palette::MetallicSteel, 0.95f);

    DrawBevelPanel(x, y, w, h, 10.0f, fill, border, (hovered || selected) ? 2.0f : 1.3f);
    DrawRect(x, y, 5.0f, h - 10.0f, glm::vec4(baseCol, (hovered || selected) ? 1.0f : 0.45f));

    const glm::vec4 textCol = destructive ? glm::vec4(Palette::EnemyCrimson, 1.0f)
                            : (hovered || selected) ? glm::vec4(Palette::InterfaceWhite, 1.0f)
                                                    : glm::vec4(0.80f, 0.90f, 0.96f, 1.0f);
    float textOffsetX = 22.0f;
    if (icon != UIconKind::None) {
        const glm::vec4 iconCol = destructive ? glm::vec4(Palette::EnemyCrimson, 1.0f)
                                : (hovered || selected) ? glm::vec4(baseCol, 1.0f)
                                                        : glm::vec4(baseCol, 0.82f);
        DrawIcon(icon, x + 28.0f, y + h * 0.5f, std::min(22.0f, h * 0.45f), iconCol);
        textOffsetX = 50.0f;
    }
    const float fontSize = std::clamp(h * 0.42f, 14.0f, 22.0f);
    DrawString(FontKind::Display, label, x + textOffsetX, y + h * 0.66f, fontSize, textCol, TextAlign::Left);

    return hovered && mouseClicked;
}

bool UIRenderer::DrawToggle(const std::string& label, bool& value,
                            float x, float y, float w, float h,
                            const glm::vec2& mousePos, bool mouseClicked,
                            const glm::vec3& accentColor) {
    const float swW = 78.0f;
    const float swH = 26.0f;
    const float swX = x + w - swW;
    const float swY = y + (h - swH) * 0.5f;

    DrawString(FontKind::Mono, label, x, y + h * 0.66f, 16.0f, glm::vec4(Palette::InterfaceWhite, 0.95f));
    const bool hov = (mousePos.x >= swX && mousePos.x <= swX + swW && mousePos.y >= y && mousePos.y <= y + h);
    if (hov && mouseClicked) {
        value = !value;
    }

    const glm::vec4 trackFill = value ? glm::vec4(accentColor * 0.35f, 0.95f) : glm::vec4(0.08f, 0.12f, 0.18f, 0.92f);
    const glm::vec4 trackBorder = value ? glm::vec4(accentColor, 1.0f) : glm::vec4(Palette::MetallicSteel, 0.95f);
    DrawBevelPanel(swX, swY, swW, swH, 6.0f, trackFill, trackBorder, hov ? 1.8f : 1.2f);
    const float knobX = value ? (swX + swW - 22.0f) : (swX + 4.0f);
    DrawRect(knobX, swY + 4.0f, 18.0f, swH - 8.0f, value ? glm::vec4(accentColor, 1.0f) : glm::vec4(0.55f, 0.65f, 0.78f, 0.9f));
    DrawString(FontKind::Mono, value ? "ON" : "OFF", value ? (swX + 26.0f) : (swX + 52.0f), swY + 19.0f,
               13.5f, value ? glm::vec4(Palette::InterfaceWhite, 1.0f) : glm::vec4(0.65f, 0.75f, 0.85f, 0.9f), TextAlign::Center);
    return hov && mouseClicked;
}

bool UIRenderer::DrawStepper(const std::string& label, const std::string& valueText,
                             float x, float y, float w, float h,
                             const glm::vec2& mousePos, bool mouseClicked, int& outDelta,
                             const glm::vec3& accentColor) {
    outDelta = 0;
    const float labelW = w * 0.48f;
    const float boxX = x + labelW;
    const float boxW = w - labelW;
    const float arrowW = 34.0f;

    DrawString(FontKind::Mono, label, x, y + h * 0.66f, 17.0f, glm::vec4(Palette::InterfaceWhite, 0.95f));
    DrawBevelPanel(boxX, y, boxW, h, 6.0f, {0.06f, 0.11f, 0.18f, 0.9f}, glm::vec4(Palette::MetallicSteel, 1.0f), 1.3f);

    const bool hovL = (mousePos.x >= boxX && mousePos.x <= boxX + arrowW && mousePos.y >= y && mousePos.y <= y + h);
    const bool hovR = (mousePos.x >= boxX + boxW - arrowW && mousePos.x <= boxX + boxW && mousePos.y >= y && mousePos.y <= y + h);

    DrawRect(boxX + 1.0f, y + 1.0f, arrowW, h - 2.0f, hovL ? glm::vec4(accentColor, 0.3f) : glm::vec4(0.08f, 0.14f, 0.24f, 0.8f));
    DrawRect(boxX + boxW - arrowW - 1.0f, y + 1.0f, arrowW, h - 2.0f, hovR ? glm::vec4(accentColor, 0.3f) : glm::vec4(0.08f, 0.14f, 0.24f, 0.8f));

    DrawString(FontKind::Mono, "<", boxX + arrowW * 0.5f, y + h * 0.66f, 18.0f, glm::vec4(accentColor, 1.0f), TextAlign::Center);
    DrawString(FontKind::Mono, ">", boxX + boxW - arrowW * 0.5f, y + h * 0.66f, 18.0f, glm::vec4(accentColor, 1.0f), TextAlign::Center);
    DrawString(FontKind::Mono, valueText, boxX + boxW * 0.5f, y + h * 0.66f, 16.5f, glm::vec4(Palette::InterfaceWhite, 1.0f), TextAlign::Center);

    if (mouseClicked) {
        if (hovL) { outDelta = -1; return true; }
        if (hovR) { outDelta =  1; return true; }
    }
    return false;
}

bool UIRenderer::DrawSlider(const std::string& label, float& value, float minVal, float maxVal,
                            const std::string& formattedValue,
                            float x, float y, float w, float h,
                            const glm::vec2& mousePos, bool mouseDown,
                            const glm::vec3& accentColor) {
    const float labelW = w * 0.48f;
    const float trackX = x + labelW;
    const float trackW = w - labelW - 64.0f;
    const float trackY = y + h * 0.5f - 4.0f;

    DrawString(FontKind::Mono, label, x, y + h * 0.66f, 17.0f, glm::vec4(Palette::InterfaceWhite, 0.95f));
    const float t = std::clamp((value - minVal) / std::max(maxVal - minVal, 1e-4f), 0.0f, 1.0f);

    DrawRect(trackX, trackY, trackW, 8.0f, {0.10f, 0.16f, 0.26f, 1.0f});
    DrawRect(trackX, trackY, trackW * t, 8.0f, glm::vec4(accentColor, 1.0f));
    DrawCircle(trackX + trackW * t, trackY + 4.0f, 8.0f, 14, glm::vec4(Palette::InterfaceWhite, 1.0f));
    DrawString(FontKind::Mono, formattedValue, x + w, y + h * 0.66f, 16.0f, glm::vec4(accentColor, 1.0f), TextAlign::Right);

    const bool inHitbox = (mousePos.x >= trackX - 8.0f && mousePos.x <= trackX + trackW + 8.0f &&
                           mousePos.y >= y && mousePos.y <= y + h);
    if (mouseDown && inHitbox) {
        const float nt = std::clamp((mousePos.x - trackX) / std::max(trackW, 1.0f), 0.0f, 1.0f);
        value = minVal + (maxVal - minVal) * nt;
        return true;
    }
    return false;
}

} // namespace dw
