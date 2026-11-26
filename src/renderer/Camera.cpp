#include "renderer/Camera.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace dw {

bool Frustum::SphereVisible(const glm::vec3& center, float radius) const {
    for (const auto& p : planes) {
        if (p.x * center.x + p.y * center.y + p.z * center.z + p.w < -radius) {
            return false;
        }
    }
    return true;
}

void Camera::SetPerspective(float fovDegrees, float aspect, float nearPlane, float farPlane) {
    fovDeg_ = std::clamp(fovDegrees, 30.0f, 120.0f);
    aspect_ = (aspect > 0.05f) ? aspect : (16.0f / 9.0f);
    near_ = nearPlane;
    far_ = farPlane;
}

void Camera::SetYawPitch(float yawRad, float pitchRad) {
    yaw_ = yawRad;
    pitch_ = std::clamp(pitchRad, -1.35f, 1.35f);
    customLookAt_ = false;
    forward_.x = std::cos(pitch_) * std::sin(yaw_);
    forward_.y = std::sin(pitch_);
    forward_.z = -std::cos(pitch_) * std::cos(yaw_);
    forward_ = glm::normalize(forward_);
    up_ = glm::vec3(0.0f, 1.0f, 0.0f);
}

void Camera::LookAt(const glm::vec3& eye, const glm::vec3& target, const glm::vec3& up) {
    position_ = eye;
    glm::vec3 dir = target - eye;
    if (glm::length(dir) > 1e-5f) {
        forward_ = glm::normalize(dir);
    }
    up_ = glm::normalize(up);
    customLookAt_ = true;
}

glm::vec3 Camera::Forward() const {
    return forward_;
}

glm::vec3 Camera::Right() const {
    glm::vec3 r = glm::cross(forward_, up_);
    const float len = glm::length(r);
    return (len > 1e-5f) ? (r / len) : glm::vec3(1.0f, 0.0f, 0.0f);
}

glm::vec3 Camera::Up() const {
    return glm::normalize(glm::cross(Right(), forward_));
}

glm::mat4 Camera::ViewMatrix() const {
    return glm::lookAt(position_, position_ + forward_, up_);
}

glm::mat4 Camera::ProjectionMatrix() const {
    return glm::perspective(glm::radians(fovDeg_), aspect_, near_, far_);
}

Frustum Camera::ComputeFrustum() const {
    const glm::mat4 m = ProjectionMatrix() * ViewMatrix();
    Frustum f;
    // Left
    f.planes[0] = glm::vec4(m[0][3] + m[0][0], m[1][3] + m[1][0], m[2][3] + m[2][0], m[3][3] + m[3][0]);
    // Right
    f.planes[1] = glm::vec4(m[0][3] - m[0][0], m[1][3] - m[1][0], m[2][3] - m[2][0], m[3][3] - m[3][0]);
    // Bottom
    f.planes[2] = glm::vec4(m[0][3] + m[0][1], m[1][3] + m[1][1], m[2][3] + m[2][1], m[3][3] + m[3][1]);
    // Top
    f.planes[3] = glm::vec4(m[0][3] - m[0][1], m[1][3] - m[1][1], m[2][3] - m[2][1], m[3][3] - m[3][1]);
    // Near
    f.planes[4] = glm::vec4(m[0][3] + m[0][2], m[1][3] + m[1][2], m[2][3] + m[2][2], m[3][3] + m[3][2]);
    // Far
    f.planes[5] = glm::vec4(m[0][3] - m[0][2], m[1][3] - m[1][2], m[2][3] - m[2][2], m[3][3] - m[3][2]);
    for (auto& p : f.planes) {
        const float len = glm::length(glm::vec3(p));
        if (len > 1e-6f) p /= len;
    }
    return f;
}

} // namespace dw
