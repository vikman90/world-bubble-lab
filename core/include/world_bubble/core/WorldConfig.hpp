#pragma once

#include <glm/vec3.hpp>

#include <cstdint>

namespace world_bubble::core {

/// Configuration parameters defining the 10 x 10 km procedural world grid.
struct WorldConfig {
    uint32_t worldSeed = 1337;
    float worldSizeMeters = 10000.0f;
    float chunkSizeMeters = 64.0f;
    int32_t gridChunksX = 157;
    int32_t gridChunksZ = 157;
    uint16_t heightmapResolution = 17;
    float minElevation = -12.0f;
    float maxElevation = 96.0f;

    /// Total number of chunks across the entire world grid.
    [[nodiscard]] constexpr uint32_t totalChunks() const noexcept {
        return static_cast<uint32_t>(gridChunksX) * static_cast<uint32_t>(gridChunksZ);
    }

    /// Number of terrain triangles produced for a chunk at a given LOD tier (0..3).
    [[nodiscard]] constexpr uint32_t terrainTrianglesForLod(uint8_t lod) const noexcept {
        const uint32_t quadsPerSide =
            heightmapResolution > 1 ? static_cast<uint32_t>(heightmapResolution - 1) : 1u;
        const uint32_t divisor = 1u << (lod > 3 ? 3u : static_cast<uint32_t>(lod));
        const uint32_t lodQuads = quadsPerSide >= divisor ? (quadsPerSide / divisor) : 1u;
        return lodQuads * lodQuads * 2u;
    }

    /// Returns true if (cx, cz) lies inside [0, gridChunksX) x [0, gridChunksZ).
    [[nodiscard]] constexpr bool isValidChunk(int32_t cx, int32_t cz) const noexcept {
        return cx >= 0 && cx < gridChunksX && cz >= 0 && cz < gridChunksZ;
    }

    /// World-space coordinates of the center of the 10 x 10 km grid.
    [[nodiscard]] inline glm::vec3 worldCenter() const noexcept {
        return {static_cast<float>(gridChunksX) * chunkSizeMeters * 0.5f, 0.0f,
                static_cast<float>(gridChunksZ) * chunkSizeMeters * 0.5f};
    }
};

} // namespace world_bubble::core
