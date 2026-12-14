#include "world_bubble/core/ChunkSerializer.hpp"

#include <nlohmann/json.hpp>

#include <bit>
#include <cstring>
#include <fstream>
#include <system_error>

namespace world_bubble::core {

namespace {

void appendU8(std::vector<uint8_t>& buf, uint8_t v) {
    buf.push_back(v);
}

void appendU16(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffu));
}

void appendU32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xffu));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xffu));
}

void appendI32(std::vector<uint8_t>& buf, int32_t v) {
    appendU32(buf, static_cast<uint32_t>(v));
}

void appendF32(std::vector<uint8_t>& buf, float v) {
    appendU32(buf, std::bit_cast<uint32_t>(v));
}

uint8_t readU8(const uint8_t* ptr) noexcept {
    return ptr[0];
}

uint16_t readU16(const uint8_t* ptr) noexcept {
    return static_cast<uint16_t>(ptr[0]) | (static_cast<uint16_t>(ptr[1]) << 8);
}

uint32_t readU32(const uint8_t* ptr) noexcept {
    return static_cast<uint32_t>(ptr[0]) | (static_cast<uint32_t>(ptr[1]) << 8) |
           (static_cast<uint32_t>(ptr[2]) << 16) | (static_cast<uint32_t>(ptr[3]) << 24);
}

int32_t readI32(const uint8_t* ptr) noexcept {
    return static_cast<int32_t>(readU32(ptr));
}

float readF32(const uint8_t* ptr) noexcept {
    return std::bit_cast<float>(readU32(ptr));
}

} // namespace

uint32_t ChunkSerializer::computeFnv1a(const uint8_t* data, size_t size) noexcept {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) {
        hash ^= static_cast<uint32_t>(data[i]);
        hash *= 16777619u;
    }
    return hash;
}

std::filesystem::path ChunkSerializer::chunkFilePath(const std::filesystem::path& worldDir,
                                                     ChunkCoord coord) {
    return worldDir / "chunks" /
           ("chunk_" + std::to_string(coord.x) + "_" + std::to_string(coord.z) + ".bin");
}

std::filesystem::path ChunkSerializer::metadataFilePath(const std::filesystem::path& worldDir) {
    return worldDir / "world_meta.json";
}

SerializationResult ChunkSerializer::saveWorldMeta(const std::filesystem::path& worldDir,
                                                   const WorldMetadata& meta) {
    std::error_code ec;
    std::filesystem::create_directories(worldDir, ec);
    if (ec) {
        return {false, "Failed to create world directory: " + ec.message()};
    }

    nlohmann::json j = {
        {"formatVersion", meta.formatVersion},
        {"createdUtc", meta.createdUtc},
        {"savedChunksCount", meta.savedChunksCount},
        {"worldConfig",
         {
             {"worldSeed", meta.config.worldSeed},
             {"worldSizeMeters", meta.config.worldSizeMeters},
             {"chunkSizeMeters", meta.config.chunkSizeMeters},
             {"gridChunksX", meta.config.gridChunksX},
             {"gridChunksZ", meta.config.gridChunksZ},
             {"heightmapResolution", meta.config.heightmapResolution},
             {"minElevation", meta.config.minElevation},
             {"maxElevation", meta.config.maxElevation},
         }},
    };

    const std::filesystem::path path = metadataFilePath(worldDir);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return {false, "Failed to open world_meta.json for writing"};
    }
    const std::string dumped = j.dump(2);
    out.write(dumped.data(), static_cast<std::streamsize>(dumped.size()));
    if (!out.good()) {
        return {false, "Failed writing world_meta.json"};
    }
    return {true, {}};
}

std::optional<WorldMetadata> ChunkSerializer::loadWorldMeta(const std::filesystem::path& worldDir,
                                                            std::string* errorOut) {
    const std::filesystem::path path = metadataFilePath(worldDir);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (errorOut) {
            *errorOut = "world_meta.json does not exist";
        }
        return std::nullopt;
    }

    try {
        nlohmann::json j = nlohmann::json::parse(in);
        WorldMetadata meta;
        meta.formatVersion = j.at("formatVersion").get<uint32_t>();
        meta.createdUtc = j.value("createdUtc", "");
        meta.savedChunksCount = j.value("savedChunksCount", uint64_t{0});

        const auto& cfg = j.at("worldConfig");
        meta.config.worldSeed = cfg.at("worldSeed").get<uint32_t>();
        meta.config.worldSizeMeters = cfg.at("worldSizeMeters").get<float>();
        meta.config.chunkSizeMeters = cfg.at("chunkSizeMeters").get<float>();
        meta.config.gridChunksX = cfg.at("gridChunksX").get<int32_t>();
        meta.config.gridChunksZ = cfg.at("gridChunksZ").get<int32_t>();
        meta.config.heightmapResolution = cfg.at("heightmapResolution").get<uint16_t>();
        meta.config.minElevation = cfg.at("minElevation").get<float>();
        meta.config.maxElevation = cfg.at("maxElevation").get<float>();
        return meta;
    } catch (const std::exception& e) {
        if (errorOut) {
            *errorOut = std::string("Invalid world_meta.json: ") + e.what();
        }
        return std::nullopt;
    }
}

SerializationResult ChunkSerializer::saveChunk(const std::filesystem::path& worldDir,
                                               const ChunkData& chunk) {
    const size_t expectedHeights =
        static_cast<size_t>(chunk.resolution) * static_cast<size_t>(chunk.resolution);
    if (chunk.resolution < 2 || chunk.heights.size() != expectedHeights ||
        chunk.biomes.size() != expectedHeights) {
        return {false, "ChunkData grid dimensions do not match height/biome buffer sizes"};
    }

    const std::filesystem::path filePath = chunkFilePath(worldDir, chunk.coord);
    std::error_code ec;
    std::filesystem::create_directories(filePath.parent_path(), ec);
    if (ec) {
        return {false, "Failed to create chunks directory: " + ec.message()};
    }

    // Build payload first so we can compute the FNV-1a checksum before writing the 48-byte header.
    const size_t payloadBytes = expectedHeights * sizeof(float) +
                                expectedHeights * sizeof(uint8_t) +
                                chunk.props.size() * kPropRecordSizeBytes;

    std::vector<uint8_t> payload;
    payload.reserve(payloadBytes);

    for (float h : chunk.heights) {
        appendF32(payload, h);
    }
    for (uint8_t b : chunk.biomes) {
        appendU8(payload, b);
    }
    for (const PropInstance& prop : chunk.props) {
        appendU16(payload, static_cast<uint16_t>(prop.type));
        appendU16(payload, 0u);
        appendF32(payload, prop.position.x);
        appendF32(payload, prop.position.y);
        appendF32(payload, prop.position.z);
        appendF32(payload, prop.yawRadians);
        appendF32(payload, prop.scale);
        appendU32(payload, prop.seed);
    }

    const uint32_t checksum = computeFnv1a(payload.data(), payload.size());

    std::vector<uint8_t> header;
    header.reserve(kHeaderSizeBytes);
    for (char c : kChunkMagic) {
        appendU8(header, static_cast<uint8_t>(c));
    }
    appendU32(header, kChunkFormatVersion);
    appendI32(header, chunk.coord.x);
    appendI32(header, chunk.coord.z);
    appendU32(header, chunk.chunkSeed);
    appendU16(header, chunk.resolution);
    appendU8(header, static_cast<uint8_t>(chunk.dominantBiome));
    appendU8(header, 0u);
    appendF32(header, chunk.chunkSizeMeters);
    appendF32(header, chunk.minHeight);
    appendF32(header, chunk.maxHeight);
    appendU32(header, static_cast<uint32_t>(expectedHeights));
    appendU32(header, static_cast<uint32_t>(chunk.props.size()));
    appendU32(header, checksum);

    std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
    if (!out) {
        return {false, "Failed to open chunk binary file for writing"};
    }
    out.write(reinterpret_cast<const char*>(header.data()),
              static_cast<std::streamsize>(header.size()));
    out.write(reinterpret_cast<const char*>(payload.data()),
              static_cast<std::streamsize>(payload.size()));
    if (!out.good()) {
        return {false, "I/O error while writing chunk binary file"};
    }
    return {true, {}};
}

std::optional<ChunkData> ChunkSerializer::loadChunk(const std::filesystem::path& worldDir,
                                                    ChunkCoord coord, std::string* errorOut) {
    const std::filesystem::path filePath = chunkFilePath(worldDir, coord);
    std::ifstream in(filePath, std::ios::binary | std::ios::ate);
    if (!in) {
        if (errorOut) {
            *errorOut = "Chunk binary file not found";
        }
        return std::nullopt;
    }

    const std::streamsize totalSize = in.tellg();
    if (totalSize < static_cast<std::streamsize>(kHeaderSizeBytes)) {
        if (errorOut) {
            *errorOut = "Chunk binary file truncated (< header size)";
        }
        return std::nullopt;
    }

    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(totalSize));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), totalSize)) {
        if (errorOut) {
            *errorOut = "Failed to read chunk binary file";
        }
        return std::nullopt;
    }

    const uint8_t* h = bytes.data();
    for (size_t i = 0; i < kChunkMagic.size(); ++i) {
        if (h[i] != static_cast<uint8_t>(kChunkMagic[i])) {
            if (errorOut) {
                *errorOut = "Invalid chunk magic header";
            }
            return std::nullopt;
        }
    }

    const uint32_t version = readU32(h + 4);
    if (version != kChunkFormatVersion) {
        if (errorOut) {
            *errorOut = "Unsupported chunk format version";
        }
        return std::nullopt;
    }

    ChunkData chunk;
    chunk.coord.x = readI32(h + 8);
    chunk.coord.z = readI32(h + 12);
    chunk.chunkSeed = readU32(h + 16);
    chunk.resolution = readU16(h + 20);
    chunk.dominantBiome = static_cast<BiomeType>(readU8(h + 22));
    chunk.chunkSizeMeters = readF32(h + 24);
    chunk.minHeight = readF32(h + 28);
    chunk.maxHeight = readF32(h + 32);
    const uint32_t heightCount = readU32(h + 36);
    const uint32_t propCount = readU32(h + 40);
    const uint32_t expectedChecksum = readU32(h + 44);

    const uint64_t expectedHeightCount =
        static_cast<uint64_t>(chunk.resolution) * static_cast<uint64_t>(chunk.resolution);
    if (chunk.resolution < 2 || heightCount != expectedHeightCount) {
        if (errorOut) {
            *errorOut = "Corrupted chunk grid dimensions";
        }
        return std::nullopt;
    }

    const size_t expectedPayloadBytes = static_cast<size_t>(heightCount) * sizeof(float) +
                                        static_cast<size_t>(heightCount) * sizeof(uint8_t) +
                                        static_cast<size_t>(propCount) * kPropRecordSizeBytes;
    if (bytes.size() != kHeaderSizeBytes + expectedPayloadBytes) {
        if (errorOut) {
            *errorOut = "Chunk binary payload size mismatch";
        }
        return std::nullopt;
    }

    const uint8_t* payload = bytes.data() + kHeaderSizeBytes;
    const uint32_t actualChecksum = computeFnv1a(payload, expectedPayloadBytes);
    if (actualChecksum != expectedChecksum) {
        if (errorOut) {
            *errorOut = "Chunk payload checksum mismatch";
        }
        return std::nullopt;
    }

    size_t offset = 0;
    chunk.heights.resize(heightCount);
    for (uint32_t i = 0; i < heightCount; ++i) {
        chunk.heights[i] = readF32(payload + offset);
        offset += 4;
    }

    chunk.biomes.resize(heightCount);
    std::memcpy(chunk.biomes.data(), payload + offset, heightCount);
    offset += heightCount;

    chunk.props.resize(propCount);
    for (uint32_t i = 0; i < propCount; ++i) {
        PropInstance prop;
        prop.type = static_cast<PropType>(readU16(payload + offset));
        prop.position.x = readF32(payload + offset + 4);
        prop.position.y = readF32(payload + offset + 8);
        prop.position.z = readF32(payload + offset + 12);
        prop.yawRadians = readF32(payload + offset + 16);
        prop.scale = readF32(payload + offset + 20);
        prop.seed = readU32(payload + offset + 24);
        chunk.props[i] = prop;
        offset += kPropRecordSizeBytes;
    }

    return chunk;
}

} // namespace world_bubble::core
