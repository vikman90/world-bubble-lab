#pragma once

#include "Shader.hpp"
#include "world_bubble/core/Frustum.hpp"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>

namespace world_bubble::app {

/// Per-chunk non-blocking hardware occlusion query state with CHC++ cooldown.
struct ChunkOcclusionState {
    GLuint queryId = 0;
    bool queryPending = false;
    bool occluded = false;
    uint32_t cooldownFrames = 0;
};

/// Issues asynchronous GL_ANY_SAMPLES_PASSED occlusion queries over chunk AABB proxies.
class OcclusionSystem {
public:
    OcclusionSystem() = default;
    ~OcclusionSystem();

    OcclusionSystem(const OcclusionSystem&) = delete;
    OcclusionSystem& operator=(const OcclusionSystem&) = delete;

    [[nodiscard]] bool initialize(std::string* errorOut = nullptr);
    void destroy() noexcept;

    /// Polls query completion from the previous frame without stalling the GPU pipeline.
    /// Returns true if a pending query resolved this frame.
    bool pollResult(ChunkOcclusionState& state, uint32_t visibleCooldownFrames) const noexcept;

    /// Begins occlusion proxy pass (disables color & depth writes).
    void beginProxyPass(const glm::mat4& viewProj) const noexcept;

    /// Issues GL_ANY_SAMPLES_PASSED query for the chunk's bounding box.
    /// Returns true if a new query was issued.
    bool issueBoxQuery(ChunkOcclusionState& state, const core::AABB& box) const noexcept;

    /// Restores color and depth writes after occlusion proxy pass.
    void endProxyPass() const noexcept;

private:
    Shader shader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLuint ebo_ = 0;
};

} // namespace world_bubble::app
