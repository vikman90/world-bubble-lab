#pragma once

#include "world_bubble/core/ChunkData.hpp"
#include "world_bubble/core/WorldConfig.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace world_bubble::core {

/// World-level metadata persisted in world_meta.json.
struct WorldMetadata {
    uint32_t formatVersion = 1;
    WorldConfig config{};
    std::string createdUtc;
    uint64_t savedChunksCount = 0;
};

/// Result descriptor returned by serialization write operations.
struct SerializationResult {
    bool ok = false;
    std::string error;
};

/// Binary chunk and JSON world-metadata serializer.
class ChunkSerializer {
public:
    static constexpr std::array<char, 4> kChunkMagic{'W', 'B', 'C', 'K'};
    static constexpr uint32_t kChunkFormatVersion = 1;
    static constexpr size_t kHeaderSizeBytes = 48;
    static constexpr size_t kPropRecordSizeBytes = 28;

    /// Returns the canonical path <worldDir>/chunks/chunk_<X>_<Z>.bin.
    [[nodiscard]] static std::filesystem::path chunkFilePath(const std::filesystem::path& worldDir,
                                                             ChunkCoord coord);

    /// Returns the canonical path <worldDir>/world_meta.json.
    [[nodiscard]] static std::filesystem::path
    metadataFilePath(const std::filesystem::path& worldDir);

    /// Writes world metadata to world_meta.json.
    [[nodiscard]] static SerializationResult saveWorldMeta(const std::filesystem::path& worldDir,
                                                           const WorldMetadata& meta);

    /// Reads world metadata from world_meta.json.
    [[nodiscard]] static std::optional<WorldMetadata>
    loadWorldMeta(const std::filesystem::path& worldDir, std::string* errorOut = nullptr);

    /// Serializes a ChunkData payload to <worldDir>/chunks/chunk_<X>_<Z>.bin.
    [[nodiscard]] static SerializationResult saveChunk(const std::filesystem::path& worldDir,
                                                       const ChunkData& chunk);

    /// Deserializes and checksum-verifies <worldDir>/chunks/chunk_<X>_<Z>.bin.
    [[nodiscard]] static std::optional<ChunkData> loadChunk(const std::filesystem::path& worldDir,
                                                            ChunkCoord coord,
                                                            std::string* errorOut = nullptr);

    /// Computes a 32-bit FNV-1a checksum over a byte buffer.
    [[nodiscard]] static uint32_t computeFnv1a(const uint8_t* data, size_t size) noexcept;
};

} // namespace world_bubble::core
