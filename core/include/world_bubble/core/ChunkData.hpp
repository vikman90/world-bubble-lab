#pragma once

#include "world_bubble/core/Frustum.hpp"

#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace world_bubble::core {

/// Biome classification assigned per heightmap sample and per chunk.
enum class BiomeType : uint8_t {
    Water = 0,
    Plains = 1,
    Forest = 2,
    Hills = 3,
    Mountains = 4,
    Desert = 5
};

/// Prop archetypes placed procedurally on chunks and backed by .obj models.
enum class PropType : uint16_t { Building = 0, Tree = 1 };

/// Integer grid coordinates identifying a 64 x 64 m chunk.
struct ChunkCoord {
    int32_t x = 0;
    int32_t z = 0;

    [[nodiscard]] bool operator==(const ChunkCoord&) const noexcept = default;
};

/// Hash functor for ChunkCoord so it can serve as an unordered_map/set key.
struct ChunkCoordHash {
    [[nodiscard]] size_t operator()(const ChunkCoord& c) const noexcept {
        const uint64_t ux = static_cast<uint64_t>(static_cast<uint32_t>(c.x));
        const uint64_t uz = static_cast<uint64_t>(static_cast<uint32_t>(c.z));
        uint64_t h = (ux << 32) | uz;
        h ^= h >> 30;
        h *= 0xbf58476d1ce4e5b9ULL;
        h ^= h >> 27;
        h *= 0x94d049bb133111ebULL;
        h ^= h >> 31;
        return static_cast<size_t>(h);
    }
};

/// Single instanced static prop inside a chunk.
struct PropInstance {
    PropType type = PropType::Tree;
    glm::vec3 position{0.0f, 0.0f, 0.0f};
    float yawRadians = 0.0f;
    float scale = 1.0f;
    uint32_t seed = 0;

    [[nodiscard]] bool operator==(const PropInstance&) const noexcept = default;
};

/// Complete procedural and serializable payload for one 64 x 64 m world chunk.
struct ChunkData {
    ChunkCoord coord{};
    uint32_t chunkSeed = 0;
    uint16_t resolution = 17;
    float chunkSizeMeters = 64.0f;
    BiomeType dominantBiome = BiomeType::Plains;
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    std::vector<float> heights;
    std::vector<uint8_t> biomes;
    std::vector<PropInstance> props;

    /// Samples the height grid at integer coordinates [0, resolution - 1].
    [[nodiscard]] inline float sampleHeight(uint16_t ix, uint16_t iz) const noexcept {
        if (heights.empty() || resolution == 0) {
            return 0.0f;
        }
        const uint16_t cx = std::min<uint16_t>(ix, static_cast<uint16_t>(resolution - 1));
        const uint16_t cz = std::min<uint16_t>(iz, static_cast<uint16_t>(resolution - 1));
        return heights[static_cast<size_t>(cz) * resolution + cx];
    }

    /// Computes the world-space AABB enclosing terrain and placed props.
    [[nodiscard]] inline AABB computeBounds(float propHeadroomMeters = 24.0f) const noexcept {
        const float originX = static_cast<float>(coord.x) * chunkSizeMeters;
        const float originZ = static_cast<float>(coord.z) * chunkSizeMeters;
        const float topPadding = props.empty() ? 1.0f : propHeadroomMeters;
        return AABB{
            {originX, minHeight - 0.5f, originZ},
            {originX + chunkSizeMeters, maxHeight + topPadding, originZ + chunkSizeMeters},
        };
    }
};

} // namespace world_bubble::core
