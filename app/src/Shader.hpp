#pragma once

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <filesystem>
#include <string>
#include <unordered_map>

namespace world_bubble::app {

/// RAII wrapper around an OpenGL 4.5 GLSL shader program.
class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    [[nodiscard]] bool loadFromFiles(const std::filesystem::path& vertPath,
                                     const std::filesystem::path& fragPath,
                                     std::string* errorOut = nullptr);

    void use() const noexcept;
    [[nodiscard]] GLuint id() const noexcept { return programId_; }
    [[nodiscard]] bool valid() const noexcept { return programId_ != 0; }

    void setInt(const char* name, int value) const;
    void setFloat(const char* name, float value) const;
    void setVec2(const char* name, const glm::vec2& value) const;
    void setVec3(const char* name, const glm::vec3& value) const;
    void setMat4(const char* name, const glm::mat4& value) const;

private:
    [[nodiscard]] GLint uniformLocation(const char* name) const;
    void destroy() noexcept;

    GLuint programId_ = 0;
    mutable std::unordered_map<std::string, GLint> uniformCache_;
};

/// Resolves an asset path relative to executable dir, CWD, or compile-time source dir.
[[nodiscard]] std::filesystem::path resolveAssetPath(const std::filesystem::path& relativePath);

} // namespace world_bubble::app
