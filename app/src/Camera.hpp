#pragma once

#include "world_bubble/core/Frustum.hpp"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace world_bubble::app {

/// Dual-mode camera supporting free-fly player navigation and frozen-frustum Drone inspection.
class Camera {
public:
    Camera();

    void setAspectRatio(float aspect) noexcept;
    void setPosition(const glm::vec3& pos) noexcept;

    /// Processes WASD + Space/Ctrl + Shift movement and mouse look delta.
    void updateMovement(float deltaSeconds, bool forward, bool backward, bool left, bool right,
                        bool up, bool down, bool fast, float mouseDeltaX, float mouseDeltaY,
                        bool lookActive) noexcept;

    /// Toggles Drone (top-down / orbital) camera mode, freezing or unfreezing the player frustum.
    void setDroneMode(bool enabled) noexcept;
    [[nodiscard]] bool isDroneMode() const noexcept { return droneMode_; }

    /// Active rendering view/projection/position (Drone when active, otherwise Player).
    [[nodiscard]] glm::mat4 activeViewMatrix() const noexcept;
    [[nodiscard]] glm::mat4 activeProjectionMatrix() const noexcept;
    [[nodiscard]] glm::mat4 activeViewProjectionMatrix() const noexcept;
    [[nodiscard]] glm::vec3 activePosition() const noexcept;
    [[nodiscard]] glm::vec3 activeRightVector() const noexcept;

    /// Player camera view/projection/position (frozen while Drone mode is active).
    [[nodiscard]] glm::mat4 playerViewProjectionMatrix() const noexcept;
    [[nodiscard]] glm::vec3 playerPosition() const noexcept;
    [[nodiscard]] core::Frustum playerFrustum() const noexcept;

    float fovDegrees = 60.0f;
    float nearPlane = 0.5f;
    float farPlane = 950.0f;
    float moveSpeed = 55.0f;
    float mouseSensitivity = 0.14f;

private:
    struct Pose {
        glm::vec3 position{5024.0f, 52.0f, 5024.0f};
        float yawDegrees = -90.0f;
        float pitchDegrees = -14.0f;
    };

    [[nodiscard]] static glm::vec3 forwardFromPose(const Pose& p) noexcept;
    [[nodiscard]] static glm::vec3 rightFromPose(const Pose& p) noexcept;
    [[nodiscard]] glm::mat4 viewFromPose(const Pose& p) const noexcept;
    [[nodiscard]] glm::mat4 projectionMatrix() const noexcept;

    float aspectRatio_ = 16.0f / 9.0f;
    Pose player_{};
    Pose drone_{};
    bool droneMode_ = false;
    glm::mat4 frozenPlayerViewProj_{1.0f};
};

} // namespace world_bubble::app
