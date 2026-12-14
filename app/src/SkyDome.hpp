#pragma once

#include "Shader.hpp"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace world_bubble::app {

/// Procedural atmospheric sky-dome with sun disc and layered horizon mountains.
class SkyDome {
public:
    SkyDome() = default;
    ~SkyDome();

    SkyDome(const SkyDome&) = delete;
    SkyDome& operator=(const SkyDome&) = delete;

    [[nodiscard]] bool initialize(std::string* errorOut = nullptr);
    void destroy() noexcept;

    void render(const glm::mat4& viewMatrix, const glm::mat4& projMatrix, const glm::vec3& sunDir,
                const glm::vec3& horizonColor) const noexcept;

private:
    Shader shader_;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
};

} // namespace world_bubble::app
