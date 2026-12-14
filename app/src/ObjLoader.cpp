#include "ObjLoader.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <meshoptimizer.h>
#include <tiny_obj_loader.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

namespace world_bubble::app {

namespace {

GpuLodMesh uploadLodMesh(const std::vector<MeshVertex>& vertices,
                         const std::vector<uint32_t>& indices) {
    GpuLodMesh mesh;
    mesh.indexCount = static_cast<uint32_t>(indices.size());

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(MeshVertex)),
                 vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(),
                 GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, texCoord)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, color)));

    glBindVertexArray(0);
    return mesh;
}

std::vector<uint32_t> simplifyToRatio(const std::vector<MeshVertex>& vertices,
                                      const std::vector<uint32_t>& srcIndices, float targetRatio) {
    const size_t minIndices = 12u;
    const size_t targetIndices = std::max(
        minIndices,
        (static_cast<size_t>(static_cast<double>(srcIndices.size()) * targetRatio) / 3u) * 3u);

    std::vector<uint32_t> simplified(srcIndices.size());
    float error = 0.0f;
    size_t count = meshopt_simplify(simplified.data(), srcIndices.data(), srcIndices.size(),
                                    &vertices[0].position.x, vertices.size(), sizeof(MeshVertex),
                                    targetIndices, 0.08f, 0u, &error);

    // SketchUp exports often contain hard material/normal seams; fall back to sloppy simplifier
    // if strict topology preservation stops significantly above the target triangle ratio.
    if (count > targetIndices + targetIndices / 2u) {
        const size_t sloppyCount = meshopt_simplifySloppy(
            simplified.data(), srcIndices.data(), srcIndices.size(), &vertices[0].position.x,
            vertices.size(), sizeof(MeshVertex), targetIndices, 0.25f, &error);
        if (sloppyCount >= minIndices && sloppyCount < count) {
            count = sloppyCount;
        }
    }

    if (count < minIndices) {
        return srcIndices;
    }

    simplified.resize(count);
    meshopt_optimizeVertexCache(simplified.data(), simplified.data(), simplified.size(),
                                vertices.size());
    return simplified;
}

void bakeBillboardImpostor(ModelAsset& asset, const Shader& bakeShader) {
    constexpr int kTexSize = 256;

    GLint prevViewport[4]{};
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);

    GLuint fbo = 0;
    GLuint rboDepth = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glGenTextures(1, &asset.billboardTexture);
    glBindTexture(GL_TEXTURE_2D, asset.billboardTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kTexSize, kTexSize, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           asset.billboardTexture, 0);

    glGenRenderbuffers(1, &rboDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, rboDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kTexSize, kTexSize);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rboDepth);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        glViewport(0, 0, kTexSize, kTexSize);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);

        const float halfW = std::max(0.5f, asset.width * 0.55f);
        const float maxH = std::max(1.0f, asset.height * 1.05f);
        const glm::mat4 proj = glm::ortho(-halfW, halfW, 0.0f, maxH, 0.1f, 200.0f);
        const glm::mat4 view =
            glm::lookAt(glm::vec3(0.0f, maxH * 0.5f, 60.0f), glm::vec3(0.0f, maxH * 0.5f, 0.0f),
                        glm::vec3(0.0f, 1.0f, 0.0f));

        bakeShader.use();
        bakeShader.setMat4("uViewProj", proj * view);
        bakeShader.setMat4("uModel", glm::mat4(1.0f));
        bakeShader.setVec3("uCameraPos", glm::vec3(0.0f, maxH * 0.5f, 60.0f));
        bakeShader.setVec3("uSunDir", glm::normalize(glm::vec3(0.45f, 0.8f, 0.4f)));
        bakeShader.setVec3("uFogColor", glm::vec3(0.0f));
        bakeShader.setFloat("uFogStart", 1000.0f);
        bakeShader.setFloat("uFogEnd", 2000.0f);
        bakeShader.setVec3("uLodTint", glm::vec3(1.0f));
        bakeShader.setFloat("uLodTintStrength", 0.0f);
        bakeShader.setFloat("uEnableFog", 0.0f);

        glBindVertexArray(asset.lods[0].vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(asset.lods[0].indexCount),
                       GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);

        glBindTexture(GL_TEXTURE_2D, asset.billboardTexture);
        glGenerateMipmap(GL_TEXTURE_2D);
        glEnable(GL_CULL_FACE);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);

    glDeleteRenderbuffers(1, &rboDepth);
    glDeleteFramebuffers(1, &fbo);

    // Create unit-billboard quad: X in [-0.5, 0.5], Y in [0, 1].
    constexpr float quadVertices[] = {
        // posX, posY, u, v
        -0.5f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 1.0f, 0.0f, 0.5f,  1.0f, 1.0f, 1.0f,
        -0.5f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f, 1.0f, -0.5f, 1.0f, 0.0f, 1.0f,
    };

    glGenVertexArrays(1, &asset.billboardVao);
    glGenBuffers(1, &asset.billboardVbo);
    glBindVertexArray(asset.billboardVao);
    glBindBuffer(GL_ARRAY_BUFFER, asset.billboardVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<const void*>(2 * sizeof(float)));
    glBindVertexArray(0);
}

} // namespace

void ModelAsset::destroy() noexcept {
    for (auto& lod : lods) {
        if (lod.ebo != 0) {
            glDeleteBuffers(1, &lod.ebo);
            lod.ebo = 0;
        }
        if (lod.vbo != 0) {
            glDeleteBuffers(1, &lod.vbo);
            lod.vbo = 0;
        }
        if (lod.vao != 0) {
            glDeleteVertexArrays(1, &lod.vao);
            lod.vao = 0;
        }
        lod.indexCount = 0;
    }
    if (billboardVbo != 0) {
        glDeleteBuffers(1, &billboardVbo);
        billboardVbo = 0;
    }
    if (billboardVao != 0) {
        glDeleteVertexArrays(1, &billboardVao);
        billboardVao = 0;
    }
    if (billboardTexture != 0) {
        glDeleteTextures(1, &billboardTexture);
        billboardTexture = 0;
    }
}

std::optional<ModelAsset> ObjLoader::loadModel(const std::filesystem::path& objPath,
                                               const Shader& bakeShader,
                                               const glm::vec3& fallbackColor,
                                               std::string* errorOut) {
    tinyobj::ObjReaderConfig readerConfig;
    readerConfig.triangulate = true;
    readerConfig.mtl_search_path = objPath.parent_path().string();

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(objPath.string(), readerConfig)) {
        if (errorOut) {
            *errorOut = reader.Error().empty() ? ("Failed to parse OBJ: " + objPath.string())
                                               : reader.Error();
        }
        return std::nullopt;
    }

    const auto& attrib = reader.GetAttrib();
    const auto& shapes = reader.GetShapes();
    const auto& materials = reader.GetMaterials();

    std::vector<MeshVertex> rawVertices;
    glm::vec3 minBounds(std::numeric_limits<float>::max());
    glm::vec3 maxBounds(std::numeric_limits<float>::lowest());

    for (const auto& shape : shapes) {
        size_t indexOffset = 0;
        for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); ++f) {
            const size_t fv = static_cast<size_t>(shape.mesh.num_face_vertices[f]);
            if (fv != 3) {
                indexOffset += fv;
                continue;
            }

            const int matId = f < shape.mesh.material_ids.size() ? shape.mesh.material_ids[f] : -1;
            glm::vec3 diffuse = fallbackColor;
            if (matId >= 0 && static_cast<size_t>(matId) < materials.size()) {
                const auto& m = materials[static_cast<size_t>(matId)];
                diffuse = {m.diffuse[0], m.diffuse[1], m.diffuse[2]};
            }

            std::array<MeshVertex, 3> tri{};
            bool hasAllNormals = true;

            for (size_t v = 0; v < 3; ++v) {
                const tinyobj::index_t idx = shape.mesh.indices[indexOffset + v];
                const size_t vx = static_cast<size_t>(3 * idx.vertex_index);
                tri[v].position = {
                    attrib.vertices[vx + 0],
                    attrib.vertices[vx + 1],
                    attrib.vertices[vx + 2],
                };

                if (idx.normal_index >= 0) {
                    const size_t nx = static_cast<size_t>(3 * idx.normal_index);
                    tri[v].normal = glm::normalize(glm::vec3{
                        attrib.normals[nx + 0],
                        attrib.normals[nx + 1],
                        attrib.normals[nx + 2],
                    });
                } else {
                    hasAllNormals = false;
                }

                if (idx.texcoord_index >= 0) {
                    const size_t tx = static_cast<size_t>(2 * idx.texcoord_index);
                    tri[v].texCoord = {
                        attrib.texcoords[tx + 0],
                        attrib.texcoords[tx + 1],
                    };
                }

                tri[v].color = diffuse;
                minBounds = glm::min(minBounds, tri[v].position);
                maxBounds = glm::max(maxBounds, tri[v].position);
            }

            if (!hasAllNormals) {
                const glm::vec3 e1 = tri[1].position - tri[0].position;
                const glm::vec3 e2 = tri[2].position - tri[0].position;
                const glm::vec3 cross = glm::cross(e1, e2);
                const float len = glm::length(cross);
                const glm::vec3 faceNormal = len > 1e-6f ? (cross / len) : glm::vec3(0, 1, 0);
                tri[0].normal = faceNormal;
                tri[1].normal = faceNormal;
                tri[2].normal = faceNormal;
            }

            rawVertices.push_back(tri[0]);
            rawVertices.push_back(tri[1]);
            rawVertices.push_back(tri[2]);
            indexOffset += fv;
        }
    }

    if (rawVertices.empty()) {
        if (errorOut) {
            *errorOut = "OBJ contained no triangles: " + objPath.string();
        }
        return std::nullopt;
    }

    // Center X/Z around 0 and rest base at y = 0 for terrain placement.
    const glm::vec3 centerOffset{
        (minBounds.x + maxBounds.x) * 0.5f,
        minBounds.y,
        (minBounds.z + maxBounds.z) * 0.5f,
    };
    for (MeshVertex& v : rawVertices) {
        v.position -= centerOffset;
    }
    minBounds -= centerOffset;
    maxBounds -= centerOffset;

    // Weld duplicate vertices and optimize cache/overdraw/fetch for LOD0.
    std::vector<uint32_t> remap(rawVertices.size());
    const size_t uniqueVerts =
        meshopt_generateVertexRemap(remap.data(), nullptr, rawVertices.size(), rawVertices.data(),
                                    rawVertices.size(), sizeof(MeshVertex));

    std::vector<MeshVertex> vertices(uniqueVerts);
    std::vector<uint32_t> lod0Indices(rawVertices.size());
    meshopt_remapVertexBuffer(vertices.data(), rawVertices.data(), rawVertices.size(),
                              sizeof(MeshVertex), remap.data());
    meshopt_remapIndexBuffer(lod0Indices.data(), nullptr, rawVertices.size(), remap.data());

    meshopt_optimizeVertexCache(lod0Indices.data(), lod0Indices.data(), lod0Indices.size(),
                                vertices.size());
    meshopt_optimizeOverdraw(lod0Indices.data(), lod0Indices.data(), lod0Indices.size(),
                             &vertices[0].position.x, vertices.size(), sizeof(MeshVertex), 1.05f);
    meshopt_optimizeVertexFetch(vertices.data(), lod0Indices.data(), lod0Indices.size(),
                                vertices.data(), vertices.size(), sizeof(MeshVertex));

    const std::vector<uint32_t> lod1Indices = simplifyToRatio(vertices, lod0Indices, 0.35f);
    const std::vector<uint32_t> lod2Indices = simplifyToRatio(vertices, lod0Indices, 0.10f);

    ModelAsset asset;
    asset.name = objPath.stem().string();
    asset.localBounds = core::AABB{minBounds, maxBounds};
    asset.width = std::max(maxBounds.x - minBounds.x, maxBounds.z - minBounds.z);
    asset.height = std::max(0.5f, maxBounds.y - minBounds.y);

    asset.lods[0] = uploadLodMesh(vertices, lod0Indices);
    asset.lods[1] = uploadLodMesh(vertices, lod1Indices);
    asset.lods[2] = uploadLodMesh(vertices, lod2Indices);

    bakeBillboardImpostor(asset, bakeShader);
    return asset;
}

} // namespace world_bubble::app
