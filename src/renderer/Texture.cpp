#include "renderer/Texture.hpp"
#include "core/Logger.hpp"

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <stb_image.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace dw {

namespace {

float MaxAnisotropySupported() {
    static float cached = -1.0f;
    if (cached < 0.0f) {
        if (GLEW_EXT_texture_filter_anisotropic) {
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &cached);
            cached = std::clamp(cached, 1.0f, 8.0f);
        } else {
            cached = 1.0f;
        }
    }
    return cached;
}

void ApplyCommonTexParams(bool repeat, bool mipmapped) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmapped ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    const float aniso = MaxAnisotropySupported();
    if (mipmapped && aniso > 1.0f) {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
    }
}

} // namespace

Texture2D::~Texture2D() {
    Destroy();
}

Texture2D::Texture2D(Texture2D&& other) noexcept
    : id_(other.id_), width_(other.width_), height_(other.height_) {
    other.id_ = 0;
    other.width_ = 0;
    other.height_ = 0;
}

Texture2D& Texture2D::operator=(Texture2D&& other) noexcept {
    if (this != &other) {
        Destroy();
        id_ = other.id_;
        width_ = other.width_;
        height_ = other.height_;
        other.id_ = 0;
        other.width_ = 0;
        other.height_ = 0;
    }
    return *this;
}

void Texture2D::Destroy() {
    if (id_ != 0) {
        glDeleteTextures(1, &id_);
        id_ = 0;
    }
    width_ = 0;
    height_ = 0;
}

bool Texture2D::LoadFromFile(const std::string& path, bool srgb, bool repeat) {
    Destroy();
    stbi_set_flip_vertically_on_load(0);
    int w = 0, h = 0, ch = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &w, &h, &ch, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        return false;
    }

    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    const GLint internalFmt = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    ApplyCommonTexParams(repeat, true);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(pixels);
    width_ = w;
    height_ = h;
    return true;
}

bool Texture2D::CreateSolidRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    Destroy();
    const unsigned char px[4] = {r, g, b, a};
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    ApplyCommonTexParams(true, false);
    glBindTexture(GL_TEXTURE_2D, 0);
    width_ = 1;
    height_ = 1;
    return true;
}

bool Texture2D::CreatePackedORM(const std::string& aoPath,
                                const std::string& roughnessPath,
                                const std::string& metallicPath,
                                bool repeat) {
    Destroy();
    stbi_set_flip_vertically_on_load(0);

    int aw = 0, ah = 0, ac = 0;
    int rw = 0, rh = 0, rc = 0;
    int mw = 0, mh = 0, mc = 0;
    unsigned char* aoPx = stbi_load(aoPath.c_str(), &aw, &ah, &ac, 1);
    unsigned char* rPx  = stbi_load(roughnessPath.c_str(), &rw, &rh, &rc, 1);
    unsigned char* mPx  = stbi_load(metallicPath.c_str(), &mw, &mh, &mc, 1);

    if (!rPx && !aoPx && !mPx) {
        if (aoPx) stbi_image_free(aoPx);
        if (rPx)  stbi_image_free(rPx);
        if (mPx)  stbi_image_free(mPx);
        return false;
    }

    const int w = rPx ? rw : (mPx ? mw : aw);
    const int h = rPx ? rh : (mPx ? mh : ah);
    std::vector<unsigned char> packed(static_cast<size_t>(w) * static_cast<size_t>(h) * 3u);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t dstIdx = (static_cast<size_t>(y) * w + x) * 3u;
            unsigned char aoVal = 255;
            unsigned char rVal  = 115;
            unsigned char mVal  = 180;
            if (aoPx && aw > 0 && ah > 0) {
                const int ax = (aw == w) ? x : (x * aw) / w;
                const int ay = (ah == h) ? y : (y * ah) / h;
                aoVal = aoPx[static_cast<size_t>(ay) * aw + ax];
            }
            if (rPx && rw > 0 && rh > 0) {
                const int rx = (rw == w) ? x : (x * rw) / w;
                const int ry = (rh == h) ? y : (y * rh) / h;
                rVal = rPx[static_cast<size_t>(ry) * rw + rx];
            }
            if (mPx && mw > 0 && mh > 0) {
                const int mx = (mw == w) ? x : (x * mw) / w;
                const int my = (mh == h) ? y : (y * mh) / h;
                mVal = mPx[static_cast<size_t>(my) * mw + mx];
            }
            packed[dstIdx + 0] = aoVal;
            packed[dstIdx + 1] = rVal;
            packed[dstIdx + 2] = mVal;
        }
    }

    if (aoPx) stbi_image_free(aoPx);
    if (rPx)  stbi_image_free(rPx);
    if (mPx)  stbi_image_free(mPx);

    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, packed.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    ApplyCommonTexParams(repeat, true);
    glBindTexture(GL_TEXTURE_2D, 0);

    width_ = w;
    height_ = h;
    return true;
}

void Texture2D::Bind(unsigned int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, id_);
}

Cubemap::~Cubemap() {
    Destroy();
}

Cubemap::Cubemap(Cubemap&& other) noexcept : id_(other.id_) {
    other.id_ = 0;
}

Cubemap& Cubemap::operator=(Cubemap&& other) noexcept {
    if (this != &other) {
        Destroy();
        id_ = other.id_;
        other.id_ = 0;
    }
    return *this;
}

void Cubemap::Destroy() {
    if (id_ != 0) {
        glDeleteTextures(1, &id_);
        id_ = 0;
    }
}

namespace {
glm::vec3 FaceDirection(int face, float u, float v) {
    // OpenGL cubemap face coordinate convention (+X,-X,+Y,-Y,+Z,-Z)
    switch (face) {
        case 0: return glm::normalize(glm::vec3( 1.0f,   -v,   -u));
        case 1: return glm::normalize(glm::vec3(-1.0f,   -v,    u));
        case 2: return glm::normalize(glm::vec3(   u,  1.0f,    v));
        case 3: return glm::normalize(glm::vec3(   u, -1.0f,   -v));
        case 4: return glm::normalize(glm::vec3(   u,   -v,  1.0f));
        case 5: return glm::normalize(glm::vec3(  -u,   -v, -1.0f));
        default: return glm::vec3(0.0f, 1.0f, 0.0f);
    }
}

glm::vec3 SampleFoundryEnv(const glm::vec3& dir) {
    // Dark industrial Neon Foundry interior skybox/IBL approximation
    const float y = dir.y;
    const float horizon = std::exp(-std::abs(y) * 5.2f);
    glm::vec3 col = glm::mix(glm::vec3(0.025f, 0.045f, 0.085f), glm::vec3(0.08f, 0.14f, 0.24f),
                             std::clamp(y * 0.5f + 0.5f, 0.0f, 1.0f));

    // Overhead cool cyan industrial skylight panels (rows along X and Z)
    if (y > 0.35f) {
        const float px = std::abs(std::sin(dir.x * 7.5f));
        const float pz = std::abs(std::sin(dir.z * 5.5f));
        const float strip = std::pow(std::clamp(px * 0.85f + pz * 0.15f, 0.0f, 1.0f), 10.0f);
        const float roofMask = glm::smoothstep(0.42f, 0.88f, y);
        col += glm::vec3(0.45f, 0.92f, 1.35f) * (strip * roofMask * 1.4f);
    }

    // Cool cyan vs warm amber directional bounce (matching ref_08 foundry contrast)
    const float blueSide = std::clamp(-dir.x, 0.0f, 1.0f);
    const float redWarmSide = std::clamp(dir.x, 0.0f, 1.0f);
    col += glm::vec3(0.02f, 0.36f, 0.55f) * (horizon * (0.45f + 0.55f * blueSide));
    col += glm::vec3(0.48f, 0.24f, 0.06f) * (horizon * (0.25f + 0.75f * redWarmSide));

    // Subtle ground reflection bounce
    if (y < 0.0f) {
        col = glm::mix(col, glm::vec3(0.02f, 0.06f, 0.10f), std::clamp(-y * 1.4f, 0.0f, 0.85f));
    }
    return glm::clamp(col, glm::vec3(0.0f), glm::vec3(3.0f));
}
} // namespace

bool Cubemap::CreateProceduralEnvironment(int resolution) {
    Destroy();
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_CUBE_MAP, id_);

    std::vector<unsigned char> faceData(static_cast<size_t>(resolution) * static_cast<size_t>(resolution) * 3u);
    for (int f = 0; f < 6; ++f) {
        for (int y = 0; y < resolution; ++y) {
            const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(resolution) * 2.0f - 1.0f;
            for (int x = 0; x < resolution; ++x) {
                const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(resolution) * 2.0f - 1.0f;
                const glm::vec3 dir = FaceDirection(f, u, v);
                // Tone-compressed into RGB8 with 0..2 range mapped softly via sqrt(col / 2) or linear normalized
                const glm::vec3 hdr = SampleFoundryEnv(dir);
                const glm::vec3 srgbApprox = glm::clamp(hdr / 2.2f, glm::vec3(0.0f), glm::vec3(1.0f));
                const size_t idx = (static_cast<size_t>(y) * resolution + x) * 3u;
                faceData[idx + 0] = static_cast<unsigned char>(std::clamp(srgbApprox.r * 255.0f, 0.0f, 255.0f));
                faceData[idx + 1] = static_cast<unsigned char>(std::clamp(srgbApprox.g * 255.0f, 0.0f, 255.0f));
                faceData[idx + 2] = static_cast<unsigned char>(std::clamp(srgbApprox.b * 255.0f, 0.0f, 255.0f));
            }
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGB8, resolution, resolution, 0,
                     GL_RGB, GL_UNSIGNED_BYTE, faceData.data());
    }

    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return true;
}

void Cubemap::Bind(unsigned int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, id_);
}

} // namespace dw
