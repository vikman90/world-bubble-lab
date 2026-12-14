#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>

namespace world_bubble::core {

/// Axis-aligned bounding box in world coordinates.
struct AABB {
    glm::vec3 min{0.0f, 0.0f, 0.0f};
    glm::vec3 max{0.0f, 0.0f, 0.0f};

    [[nodiscard]] glm::vec3 center() const noexcept;
    [[nodiscard]] glm::vec3 extents() const noexcept;
    [[nodiscard]] std::array<glm::vec3, 8> corners() const noexcept;
    [[nodiscard]] bool containsPoint(const glm::vec3& point) const noexcept;
};

/// Plane equation in Hessian normal form: dot(normal, p) + distance = 0.
struct Plane {
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float distance = 0.0f;

    [[nodiscard]] float signedDistance(const glm::vec3& point) const noexcept;
    void normalize() noexcept;
};

/// 6-plane viewing frustum extracted via the Gribb-Hartmann method.
class Frustum {
public:
    enum class PlaneIndex : size_t { Left = 0, Right = 1, Bottom = 2, Top = 3, Near = 4, Far = 5 };

    std::array<Plane, 6> planes{};

    /// Extracts and normalizes all 6 frustum planes from a combined View-Projection matrix.
    [[nodiscard]] static Frustum fromViewProjection(const glm::mat4& viewProjection) noexcept;

    /// Returns true if the AABB intersects or lies completely inside the frustum.
    [[nodiscard]] bool intersects(const AABB& box) const noexcept;

    /// Returns true if a point lies inside all 6 frustum planes.
    [[nodiscard]] bool containsPoint(const glm::vec3& point) const noexcept;

    /// Reconstructs the 8 world-space frustum corners from an inverse View-Projection matrix.
    [[nodiscard]] static std::array<glm::vec3, 8>
    computeCorners(const glm::mat4& invViewProjection) noexcept;
};

} // namespace world_bubble::core
