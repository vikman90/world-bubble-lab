#include "world_bubble/core/Frustum.hpp"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <cmath>

namespace world_bubble::core {

glm::vec3 AABB::center() const noexcept {
    return (min + max) * 0.5f;
}

glm::vec3 AABB::extents() const noexcept {
    return (max - min) * 0.5f;
}

std::array<glm::vec3, 8> AABB::corners() const noexcept {
    return {{
        {min.x, min.y, min.z},
        {max.x, min.y, min.z},
        {min.x, max.y, min.z},
        {max.x, max.y, min.z},
        {min.x, min.y, max.z},
        {max.x, min.y, max.z},
        {min.x, max.y, max.z},
        {max.x, max.y, max.z},
    }};
}

bool AABB::containsPoint(const glm::vec3& point) const noexcept {
    return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y &&
           point.z >= min.z && point.z <= max.z;
}

float Plane::signedDistance(const glm::vec3& point) const noexcept {
    return glm::dot(normal, point) + distance;
}

void Plane::normalize() noexcept {
    const float len = glm::length(normal);
    if (len > 1e-8f) {
        const float invLen = 1.0f / len;
        normal *= invLen;
        distance *= invLen;
    }
}

namespace {

glm::vec4 matrixRow(const glm::mat4& m, int row) noexcept {
    return {m[0][row], m[1][row], m[2][row], m[3][row]};
}

Plane planeFromVec4(const glm::vec4& v) noexcept {
    Plane p;
    p.normal = {v.x, v.y, v.z};
    p.distance = v.w;
    p.normalize();
    return p;
}

} // namespace

Frustum Frustum::fromViewProjection(const glm::mat4& vp) noexcept {
    const glm::vec4 r0 = matrixRow(vp, 0);
    const glm::vec4 r1 = matrixRow(vp, 1);
    const glm::vec4 r2 = matrixRow(vp, 2);
    const glm::vec4 r3 = matrixRow(vp, 3);

    Frustum frustum;
    frustum.planes[static_cast<size_t>(PlaneIndex::Left)] = planeFromVec4(r3 + r0);
    frustum.planes[static_cast<size_t>(PlaneIndex::Right)] = planeFromVec4(r3 - r0);
    frustum.planes[static_cast<size_t>(PlaneIndex::Bottom)] = planeFromVec4(r3 + r1);
    frustum.planes[static_cast<size_t>(PlaneIndex::Top)] = planeFromVec4(r3 - r1);
    frustum.planes[static_cast<size_t>(PlaneIndex::Near)] = planeFromVec4(r3 + r2);
    frustum.planes[static_cast<size_t>(PlaneIndex::Far)] = planeFromVec4(r3 - r2);
    return frustum;
}

bool Frustum::intersects(const AABB& box) const noexcept {
    for (const Plane& plane : planes) {
        const glm::vec3 pVertex{
            plane.normal.x >= 0.0f ? box.max.x : box.min.x,
            plane.normal.y >= 0.0f ? box.max.y : box.min.y,
            plane.normal.z >= 0.0f ? box.max.z : box.min.z,
        };
        if (plane.signedDistance(pVertex) < 0.0f) {
            return false;
        }
    }
    return true;
}

bool Frustum::containsPoint(const glm::vec3& point) const noexcept {
    for (const Plane& plane : planes) {
        if (plane.signedDistance(point) < 0.0f) {
            return false;
        }
    }
    return true;
}

std::array<glm::vec3, 8> Frustum::computeCorners(const glm::mat4& invViewProjection) noexcept {
    constexpr std::array<glm::vec3, 8> ndcCorners{{
        {-1.0f, -1.0f, -1.0f},
        {1.0f, -1.0f, -1.0f},
        {1.0f, 1.0f, -1.0f},
        {-1.0f, 1.0f, -1.0f},
        {-1.0f, -1.0f, 1.0f},
        {1.0f, -1.0f, 1.0f},
        {1.0f, 1.0f, 1.0f},
        {-1.0f, 1.0f, 1.0f},
    }};

    std::array<glm::vec3, 8> worldCorners{};
    for (size_t i = 0; i < ndcCorners.size(); ++i) {
        const glm::vec4 h = invViewProjection * glm::vec4(ndcCorners[i], 1.0f);
        const float invW = std::abs(h.w) > 1e-7f ? (1.0f / h.w) : 1.0f;
        worldCorners[i] = glm::vec3(h) * invW;
    }
    return worldCorners;
}

} // namespace world_bubble::core
