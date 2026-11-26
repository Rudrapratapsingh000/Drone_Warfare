#pragma once

#include <glm/glm.hpp>
#include <string>

namespace dw {

class Texture2D {
public:
    Texture2D() = default;
    ~Texture2D();

    Texture2D(const Texture2D&) = delete;
    Texture2D& operator=(const Texture2D&) = delete;
    Texture2D(Texture2D&& other) noexcept;
    Texture2D& operator=(Texture2D&& other) noexcept;

    bool LoadFromFile(const std::string& path, bool srgb = false, bool repeat = true);
    bool CreateSolidRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
    bool CreatePackedORM(const std::string& aoPath,
                         const std::string& roughnessPath,
                         const std::string& metallicPath,
                         bool repeat = true);
    void Destroy();

    void Bind(unsigned int unit) const;
    unsigned int Id() const { return id_; }
    int Width() const { return width_; }
    int Height() const { return height_; }
    bool Valid() const { return id_ != 0; }

private:
    unsigned int id_ = 0;
    int width_ = 0;
    int height_ = 0;
};

class Cubemap {
public:
    Cubemap() = default;
    ~Cubemap();

    Cubemap(const Cubemap&) = delete;
    Cubemap& operator=(const Cubemap&) = delete;
    Cubemap(Cubemap&& other) noexcept;
    Cubemap& operator=(Cubemap&& other) noexcept;

    // Generates a 6-face sci-fi hangar/foundry IBL cubemap with mipmaps
    bool CreateProceduralEnvironment(int resolution = 128);
    void Destroy();

    void Bind(unsigned int unit) const;
    unsigned int Id() const { return id_; }
    bool Valid() const { return id_ != 0; }

private:
    unsigned int id_ = 0;
};

} // namespace dw
