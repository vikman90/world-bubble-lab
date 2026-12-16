#include "OcclusionSystem.hpp"

namespace world_bubble::app {

OcclusionSystem::~OcclusionSystem() {
    destroy();
}

bool OcclusionSystem::initialize(std::string* errorOut) {
    if (!shader_.loadFromFiles(resolveAssetPath("shaders/occlusion.vert"),
                               resolveAssetPath("shaders/occlusion.frag"), errorOut)) {
        return false;
    }

    constexpr float kUnitBoxVertices[] = {
        0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f,
    };

    constexpr unsigned int kUnitBoxIndices[] = {
        0, 1, 2, 2, 3, 0, // -Z
        4, 5, 6, 6, 7, 4, // +Z
        0, 4, 7, 7, 3, 0, // -X
        1, 5, 6, 6, 2, 1, // +X
        3, 2, 6, 6, 7, 3, // +Y
        0, 1, 5, 5, 4, 0, // -Y
    };

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ebo_);

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kUnitBoxVertices), kUnitBoxVertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(kUnitBoxIndices), kUnitBoxIndices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    return true;
}

void OcclusionSystem::destroy() noexcept {
    if (ebo_ != 0) {
        glDeleteBuffers(1, &ebo_);
        ebo_ = 0;
    }
    if (vbo_ != 0) {
        glDeleteBuffers(1, &vbo_);
        vbo_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
}

bool OcclusionSystem::pollResult(ChunkOcclusionState& state,
                                 uint32_t visibleCooldownFrames) const noexcept {
    if (!state.queryPending || state.queryId == 0) {
        return false;
    }

    GLuint available = GL_FALSE;
    glGetQueryObjectuiv(state.queryId, GL_QUERY_RESULT_AVAILABLE, &available);
    if (available == GL_TRUE) {
        GLuint anySamples = GL_TRUE;
        glGetQueryObjectuiv(state.queryId, GL_QUERY_RESULT, &anySamples);
        state.occluded = (anySamples == GL_FALSE);
        state.queryPending = false;
        state.cooldownFrames = state.occluded ? 1u : visibleCooldownFrames;
        return true;
    }
    return false;
}

void OcclusionSystem::beginProxyPass(const glm::mat4& viewProj) const noexcept {
    shader_.use();
    shader_.setMat4("uViewProj", viewProj);

    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(vao_);
}

bool OcclusionSystem::issueBoxQuery(ChunkOcclusionState& state,
                                    const core::AABB& box) const noexcept {
    if (state.queryPending) {
        return false;
    }
    if (state.queryId == 0) {
        glGenQueries(1, &state.queryId);
    }

    shader_.setVec3("uBoxMin", box.min);
    shader_.setVec3("uBoxMax", box.max);

    glBeginQuery(GL_ANY_SAMPLES_PASSED, state.queryId);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    glEndQuery(GL_ANY_SAMPLES_PASSED);

    state.queryPending = true;
    return true;
}

void OcclusionSystem::endProxyPass() const noexcept {
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}

} // namespace world_bubble::app
