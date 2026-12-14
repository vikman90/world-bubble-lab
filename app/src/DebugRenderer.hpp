#pragma once

#include "Shader.hpp"
#include "world_bubble/core/Frustum.hpp"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <vector>

namespace world_bubble::app {

/// Immediate-style batched 3D line renderer for frustum cones and chunk AABBs.
class DebugRenderer {
public:
    DebugRenderer() = default;
    ~DebugRenderer();

    DebugRenderer(const DebugRenderer&) = delete;
    DebugRenderer& operator=(const DebugRenderer&) = delete;

    [[nodiscard]] bool initialize(std::string* errorOut = nullptr);
    void destroy() noexcept;

    void clear() noexcept;
    void addLine(const glm::vec3& a, const glm::vec3& b, const glm::vec3& color);
    void addBox(const core::AABB& box, const glm::vec3& color);
    void addFrustum(const glm::mat4& invViewProj, const glm::vec3& color);

    void flush(const glm::mat4& viewProj) noexcept;

private:
    struct LineVertex {
        glm::vec3 position;
        glm::vec3 color;
    };

    Shader shader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    size_t capacityBytes_ = 0;
    std::vector<LineVertex> vertices_;
};

} // namespace world_bubble::app
