#include "Camera.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace world_bubble::app {

Camera::Camera() = default;

void Camera::setAspectRatio(float aspect) noexcept {
    aspectRatio_ = std::max(0.1f, aspect);
}

void Camera::setPosition(const glm::vec3& pos) noexcept {
    if (droneMode_) {
        drone_.position = pos;
    } else {
        player_.position = pos;
    }
}

glm::vec3 Camera::forwardFromPose(const Pose& p) noexcept {
    const float yawRad = glm::radians(p.yawDegrees);
    const float pitchRad = glm::radians(p.pitchDegrees);
    return glm::normalize(glm::vec3{
        std::cos(yawRad) * std::cos(pitchRad),
        std::sin(pitchRad),
        std::sin(yawRad) * std::cos(pitchRad),
    });
}

glm::vec3 Camera::rightFromPose(const Pose& p) noexcept {
    return glm::normalize(glm::cross(forwardFromPose(p), glm::vec3{0.0f, 1.0f, 0.0f}));
}

glm::mat4 Camera::viewFromPose(const Pose& p) const noexcept {
    const glm::vec3 fwd = forwardFromPose(p);
    return glm::lookAt(p.position, p.position + fwd, glm::vec3{0.0f, 1.0f, 0.0f});
}

glm::mat4 Camera::projectionMatrix() const noexcept {
    return glm::perspective(glm::radians(fovDegrees), aspectRatio_, nearPlane, farPlane);
}

void Camera::updateMovement(float deltaSeconds, bool forward, bool backward, bool left, bool right,
                            bool up, bool down, bool fast, float mouseDeltaX, float mouseDeltaY,
                            bool lookActive) noexcept {
    Pose& target = droneMode_ ? drone_ : player_;

    if (lookActive) {
        target.yawDegrees += mouseDeltaX * mouseSensitivity;
        target.pitchDegrees =
            std::clamp(target.pitchDegrees - mouseDeltaY * mouseSensitivity, -88.0f, 88.0f);
    }

    const glm::vec3 fwd = forwardFromPose(target);
    const glm::vec3 rgt = rightFromPose(target);
    glm::vec3 vel{0.0f};
    if (forward) {
        vel += fwd;
    }
    if (backward) {
        vel -= fwd;
    }
    if (right) {
        vel += rgt;
    }
    if (left) {
        vel -= rgt;
    }
    if (up) {
        vel.y += 1.0f;
    }
    if (down) {
        vel.y -= 1.0f;
    }

    const float len = glm::length(vel);
    if (len > 1e-5f) {
        const float speed = moveSpeed * (fast ? 3.2f : 1.0f);
        target.position += (vel / len) * (speed * deltaSeconds);
    }
}

void Camera::setDroneMode(bool enabled) noexcept {
    if (enabled == droneMode_) {
        return;
    }
    if (enabled) {
        frozenPlayerViewProj_ = projectionMatrix() * viewFromPose(player_);
        // Place the drone in an elevated top-down / angled vantage point overlooking the player.
        drone_.position = player_.position + glm::vec3{0.0f, 260.0f, 120.0f};
        const glm::vec3 toPlayer = glm::normalize(player_.position - drone_.position);
        drone_.pitchDegrees = glm::degrees(std::asin(std::clamp(toPlayer.y, -0.99f, 0.99f)));
        drone_.yawDegrees = glm::degrees(std::atan2(toPlayer.z, toPlayer.x));
    }
    droneMode_ = enabled;
}

glm::mat4 Camera::activeViewMatrix() const noexcept {
    return viewFromPose(droneMode_ ? drone_ : player_);
}

glm::mat4 Camera::activeProjectionMatrix() const noexcept {
    return projectionMatrix();
}

glm::mat4 Camera::activeViewProjectionMatrix() const noexcept {
    return projectionMatrix() * activeViewMatrix();
}

glm::vec3 Camera::activePosition() const noexcept {
    return droneMode_ ? drone_.position : player_.position;
}

glm::vec3 Camera::activeRightVector() const noexcept {
    return rightFromPose(droneMode_ ? drone_ : player_);
}

glm::mat4 Camera::playerViewProjectionMatrix() const noexcept {
    if (droneMode_) {
        return frozenPlayerViewProj_;
    }
    return projectionMatrix() * viewFromPose(player_);
}

glm::vec3 Camera::playerPosition() const noexcept {
    return player_.position;
}

core::Frustum Camera::playerFrustum() const noexcept {
    return core::Frustum::fromViewProjection(playerViewProjectionMatrix());
}

} // namespace world_bubble::app
