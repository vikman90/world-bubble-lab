#pragma once

#include "Shader.hpp"
#include "world_bubble/core/Frustum.hpp"

#include <glad/glad.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace world_bubble::app {

/// Interleaved vertex layout uploaded for .obj prop LOD meshes.
struct MeshVertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 texCoord{0.0f};
    glm::vec3 color{0.8f, 0.8f, 0.8f};
};

/// Single GPU mesh tier (VAO + VBO + EBO).
struct GpuLodMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    uint32_t indexCount = 0;

    [[nodiscard]] constexpr uint32_t triangleCount() const noexcept { return indexCount / 3u; }
};

/// Multi-LOD GPU asset bundle generated from a SketchUp-compatible .obj file.
struct ModelAsset {
    std::string name;
    std::array<GpuLodMesh, 3> lods{};
    GLuint billboardVao = 0;
    GLuint billboardVbo = 0;
    GLuint billboardTexture = 0;
    core::AABB localBounds{};
    float width = 1.0f;
    float height = 1.0f;

    [[nodiscard]] uint32_t trianglesForLod(uint8_t lod) const noexcept {
        if (lod < 3) {
            return lods[lod].triangleCount();
        }
        return 2u; // 2D billboard quad
    }

    void destroy() noexcept;
};

/// Loads .obj/.mtl assets via tinyobjloader, builds LOD0/LOD1/LOD2 with meshoptimizer,
/// and renders an orthographic FBO impostor texture for distant billboards.
class ObjLoader {
public:
    [[nodiscard]] static std::optional<ModelAsset> loadModel(const std::filesystem::path& objPath,
                                                             const Shader& bakeShader,
                                                             const glm::vec3& fallbackColor,
                                                             std::string* errorOut = nullptr);
};

} // namespace world_bubble::app
