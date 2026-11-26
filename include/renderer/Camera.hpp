#pragma once

#include <glm/glm.hpp>
#include <array>

namespace dw {

struct Frustum {
    std::array<glm::vec4, 6> planes{};
    bool SphereVisible(const glm::vec3& center, float radius) const;
};

class Camera {
public:
    void SetPerspective(float fovDegrees, float aspect, float nearPlane, float farPlane);
    void SetPosition(const glm::vec3& pos) { position_ = pos; }
    void SetYawPitch(float yawRad, float pitchRad);
    void LookAt(const glm::vec3& eye, const glm::vec3& target, const glm::vec3& up = {0.0f, 1.0f, 0.0f});

    const glm::vec3& Position() const { return position_; }
    float Yaw() const { return yaw_; }
    float Pitch() const { return pitch_; }
    float FovDegrees() const { return fovDeg_; }

    glm::vec3 Forward() const;
    glm::vec3 Right() const;
    glm::vec3 Up() const;

    glm::mat4 ViewMatrix() const;
    glm::mat4 ProjectionMatrix() const;
    Frustum ComputeFrustum() const;

private:
    glm::vec3 position_{0.0f, 3.0f, 8.0f};
    glm::vec3 forward_{0.0f, 0.0f, -1.0f};
    glm::vec3 up_{0.0f, 1.0f, 0.0f};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float fovDeg_ = 75.0f;
    float aspect_ = 16.0f / 9.0f;
    float near_ = 0.12f;
    float far_ = 220.0f;
    bool customLookAt_ = false;
};

} // namespace dw
