#pragma once

#include "world_bubble/core/ChunkData.hpp"
#include "world_bubble/core/WorldConfig.hpp"

#include <memory>

namespace world_bubble::core {

/// Deterministic seeded generator for terrain heights, biomes, and chunk props.
class WorldGenerator {
public:
    explicit WorldGenerator(WorldConfig config = {});
    ~WorldGenerator();

    WorldGenerator(const WorldGenerator&) = delete;
    WorldGenerator& operator=(const WorldGenerator&) = delete;
    WorldGenerator(WorldGenerator&&) noexcept;
    WorldGenerator& operator=(WorldGenerator&&) noexcept;

    /// Returns the world configuration used by this generator.
    [[nodiscard]] const WorldConfig& config() const noexcept { return config_; }

    /// Samples continuous world height at any world (x, z) meter coordinate.
    [[nodiscard]] float sampleHeightAtWorldPos(float worldX, float worldZ) const noexcept;

    /// Classifies biome at any world (x, z) coordinate given its terrain height.
    [[nodiscard]] BiomeType sampleBiomeAtWorldPos(float worldX, float worldZ,
                                                  float height) const noexcept;

    /// Generates an entire 64 x 64 m chunk with seamless border heights and props.
    [[nodiscard]] ChunkData generateChunk(ChunkCoord coord) const;

    /// Derives a deterministic 32-bit chunk seed from the world seed and chunk coordinates.
    [[nodiscard]] static uint32_t deriveChunkSeed(uint32_t worldSeed, ChunkCoord coord) noexcept;

private:
    struct NoiseImpl;

    WorldConfig config_{};
    std::unique_ptr<NoiseImpl> noise_;
};

} // namespace world_bubble::core
