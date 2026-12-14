#include "Shader.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <sstream>
#include <vector>

namespace world_bubble::app {

namespace {

std::string readTextFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::in);
    if (!file) {
        return {};
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

GLuint compileStage(GLenum type, const std::string& source, std::string* errorOut) {
    const GLuint shader = glCreateShader(type);
    const char* srcPtr = source.c_str();
    glShaderSource(shader, 1, &srcPtr, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {
        GLint logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(std::max(1, logLen)), '\0');
        glGetShaderInfoLog(shader, logLen, nullptr, log.data());
        if (errorOut) {
            *errorOut = "Shader compile failed: " + log;
        }
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

} // namespace

Shader::~Shader() {
    destroy();
}

Shader::Shader(Shader&& other) noexcept
    : programId_(other.programId_), uniformCache_(std::move(other.uniformCache_)) {
    other.programId_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        destroy();
        programId_ = other.programId_;
        uniformCache_ = std::move(other.uniformCache_);
        other.programId_ = 0;
    }
    return *this;
}

void Shader::destroy() noexcept {
    if (programId_ != 0) {
        glDeleteProgram(programId_);
        programId_ = 0;
    }
    uniformCache_.clear();
}

bool Shader::loadFromFiles(const std::filesystem::path& vertPath,
                           const std::filesystem::path& fragPath, std::string* errorOut) {
    destroy();

    const std::string vertSrc = readTextFile(vertPath);
    if (vertSrc.empty()) {
        if (errorOut) {
            *errorOut = "Unable to read vertex shader: " + vertPath.string();
        }
        return false;
    }

    const std::string fragSrc = readTextFile(fragPath);
    if (fragSrc.empty()) {
        if (errorOut) {
            *errorOut = "Unable to read fragment shader: " + fragPath.string();
        }
        return false;
    }

    const GLuint vs = compileStage(GL_VERTEX_SHADER, vertSrc, errorOut);
    if (vs == 0) {
        return false;
    }

    const GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragSrc, errorOut);
    if (fs == 0) {
        glDeleteShader(vs);
        return false;
    }

    const GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        GLint logLen = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(std::max(1, logLen)), '\0');
        glGetProgramInfoLog(prog, logLen, nullptr, log.data());
        if (errorOut) {
            *errorOut = "Shader link failed: " + log;
        }
        glDeleteProgram(prog);
        return false;
    }

    programId_ = prog;
    return true;
}

void Shader::use() const noexcept {
    glUseProgram(programId_);
}

GLint Shader::uniformLocation(const char* name) const {
    const auto it = uniformCache_.find(name);
    if (it != uniformCache_.end()) {
        return it->second;
    }
    const GLint loc = glGetUniformLocation(programId_, name);
    uniformCache_.emplace(name, loc);
    return loc;
}

void Shader::setInt(const char* name, int value) const {
    glUniform1i(uniformLocation(name), value);
}

void Shader::setFloat(const char* name, float value) const {
    glUniform1f(uniformLocation(name), value);
}

void Shader::setVec2(const char* name, const glm::vec2& value) const {
    glUniform2fv(uniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::setVec3(const char* name, const glm::vec3& value) const {
    glUniform3fv(uniformLocation(name), 1, glm::value_ptr(value));
}

void Shader::setMat4(const char* name, const glm::mat4& value) const {
    glUniformMatrix4fv(uniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
}

std::filesystem::path resolveAssetPath(const std::filesystem::path& relativePath) {
    const std::filesystem::path localCandidate = std::filesystem::path("assets") / relativePath;
    if (std::filesystem::exists(localCandidate)) {
        return localCandidate;
    }
#ifdef WORLD_BUBBLE_SOURCE_ASSETS_DIR
    const std::filesystem::path sourceCandidate =
        std::filesystem::path(WORLD_BUBBLE_SOURCE_ASSETS_DIR) / relativePath;
    if (std::filesystem::exists(sourceCandidate)) {
        return sourceCandidate;
    }
#endif
    return localCandidate;
}

} // namespace world_bubble::app
