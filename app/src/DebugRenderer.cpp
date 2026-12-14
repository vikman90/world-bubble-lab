#include "DebugRenderer.hpp"

#include <array>
#include <cstddef>

namespace world_bubble::app {

DebugRenderer::~DebugRenderer() {
    destroy();
}

bool DebugRenderer::initialize(std::string* errorOut) {
    if (!shader_.loadFromFiles(resolveAssetPath("shaders/debug_line.vert"),
                               resolveAssetPath("shaders/debug_line.frag"), errorOut)) {
        return false;
    }

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex),
                          reinterpret_cast<const void*>(offsetof(LineVertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex),
                          reinterpret_cast<const void*>(offsetof(LineVertex, color)));
    glBindVertexArray(0);
    return true;
}

void DebugRenderer::destroy() noexcept {
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
    capacityBytes_ = 0;
}

void DebugRenderer::clear() noexcept {
    vertices_.clear();
}

void DebugRenderer::addLine(const glm::vec3& a, const glm::vec3& b, const glm::vec3& color) {
    vertices_.push_back(LineVertex{a, color});
    vertices_.push_back(LineVertex{b, color});
}

void DebugRenderer::addBox(const core::AABB& box, const glm::vec3& color) {
    const auto c = box.corners();
    constexpr std::array<std::pair<size_t, size_t>, 12> kEdges{{
        {0, 1},
        {1, 3},
        {3, 2},
        {2, 0},
        {4, 5},
        {5, 7},
        {7, 6},
        {6, 4},
        {0, 4},
        {1, 5},
        {2, 6},
        {3, 7},
    }};
    for (const auto& [i0, i1] : kEdges) {
        addLine(c[i0], c[i1], color);
    }
}

void DebugRenderer::addFrustum(const glm::mat4& invViewProj, const glm::vec3& color) {
    const auto c = core::Frustum::computeCorners(invViewProj);
    constexpr std::array<std::pair<size_t, size_t>, 12> kEdges{{
        {0, 1},
        {1, 2},
        {2, 3},
        {3, 0}, // Near face
        {4, 5},
        {5, 6},
        {6, 7},
        {7, 4}, // Far face
        {0, 4},
        {1, 5},
        {2, 6},
        {3, 7}, // Connecting rays
    }};
    for (const auto& [i0, i1] : kEdges) {
        addLine(c[i0], c[i1], color);
    }
}

void DebugRenderer::flush(const glm::mat4& viewProj) noexcept {
    if (vertices_.empty()) {
        return;
    }

    const size_t neededBytes = vertices_.size() * sizeof(LineVertex);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    if (neededBytes > capacityBytes_) {
        capacityBytes_ = neededBytes * 2u;
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(capacityBytes_), nullptr,
                     GL_DYNAMIC_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(neededBytes), vertices_.data());

    shader_.use();
    shader_.setMat4("uViewProj", viewProj);

    glBindVertexArray(vao_);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices_.size()));
    glBindVertexArray(0);
}

} // namespace world_bubble::app
