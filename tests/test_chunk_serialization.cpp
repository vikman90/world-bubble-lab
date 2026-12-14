#include "world_bubble/core/ChunkSerializer.hpp"
#include "world_bubble/core/WorldGenerator.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>

using world_bubble::core::ChunkCoord;
using world_bubble::core::ChunkData;
using world_bubble::core::ChunkSerializer;
using world_bubble::core::WorldConfig;
using world_bubble::core::WorldGenerator;
using world_bubble::core::WorldMetadata;

namespace {

struct TempDirGuard {
    std::filesystem::path path;

    explicit TempDirGuard(const std::string& tag) {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() /
               ("world_bubble_test_" + tag + "_" + std::to_string(stamp));
        std::filesystem::create_directories(path);
    }

    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

} // namespace

TEST_CASE("WorldGenerator produces seamless border heights between adjacent chunks",
          "[core][generator]") {
    WorldConfig cfg;
    cfg.worldSeed = 4242;
    WorldGenerator gen(cfg);

    const ChunkData center = gen.generateChunk({10, 20});
    const ChunkData east = gen.generateChunk({11, 20});
    const ChunkData south = gen.generateChunk({10, 21});

    const uint16_t maxIdx = static_cast<uint16_t>(cfg.heightmapResolution - 1);
    for (uint16_t iz = 0; iz < cfg.heightmapResolution; ++iz) {
        REQUIRE(center.sampleHeight(maxIdx, iz) == Catch::Approx(east.sampleHeight(0, iz)));
    }
    for (uint16_t ix = 0; ix < cfg.heightmapResolution; ++ix) {
        REQUIRE(center.sampleHeight(ix, maxIdx) == Catch::Approx(south.sampleHeight(ix, 0)));
    }
}

TEST_CASE("ChunkSerializer performs bit-exact round-trip for metadata and chunk binary",
          "[core][serialization]") {
    TempDirGuard temp("roundtrip");

    WorldConfig cfg;
    cfg.worldSeed = 9001;
    WorldGenerator gen(cfg);

    const ChunkCoord target{42, 77};
    const ChunkData generated = gen.generateChunk(target);

    WorldMetadata meta;
    meta.formatVersion = 1;
    meta.config = cfg;
    meta.createdUtc = "2026-12-14T20:00:00Z";
    meta.savedChunksCount = 1;

    const auto metaSave = ChunkSerializer::saveWorldMeta(temp.path, meta);
    REQUIRE(metaSave.ok);

    const auto chunkSave = ChunkSerializer::saveChunk(temp.path, generated);
    REQUIRE(chunkSave.ok);
    REQUIRE(std::filesystem::exists(ChunkSerializer::chunkFilePath(temp.path, target)));

    std::string err;
    const auto loadedMeta = ChunkSerializer::loadWorldMeta(temp.path, &err);
    REQUIRE(loadedMeta.has_value());
    REQUIRE(loadedMeta->config.worldSeed == cfg.worldSeed);
    REQUIRE(loadedMeta->config.chunkSizeMeters == Catch::Approx(cfg.chunkSizeMeters));
    REQUIRE(loadedMeta->savedChunksCount == 1);

    const auto loadedChunk = ChunkSerializer::loadChunk(temp.path, target, &err);
    REQUIRE(loadedChunk.has_value());
    REQUIRE(loadedChunk->coord == generated.coord);
    REQUIRE(loadedChunk->chunkSeed == generated.chunkSeed);
    REQUIRE(loadedChunk->resolution == generated.resolution);
    REQUIRE(loadedChunk->dominantBiome == generated.dominantBiome);
    REQUIRE(loadedChunk->minHeight == generated.minHeight);
    REQUIRE(loadedChunk->maxHeight == generated.maxHeight);
    REQUIRE(loadedChunk->heights == generated.heights);
    REQUIRE(loadedChunk->biomes == generated.biomes);
    REQUIRE(loadedChunk->props == generated.props);
}

TEST_CASE("ChunkSerializer detects corrupted magic bytes and payload checksum mismatches",
          "[core][serialization]") {
    TempDirGuard temp("corrupt");

    WorldConfig cfg;
    cfg.worldSeed = 777;
    WorldGenerator gen(cfg);
    const ChunkCoord coord{5, 8};
    const ChunkData chunk = gen.generateChunk(coord);

    REQUIRE(ChunkSerializer::saveChunk(temp.path, chunk).ok);
    const auto binPath = ChunkSerializer::chunkFilePath(temp.path, coord);

    // Flip a byte inside the payload and verify checksum catches it.
    {
        std::fstream file(binPath, std::ios::binary | std::ios::in | std::ios::out);
        REQUIRE(file.is_open());
        file.seekg(ChunkSerializer::kHeaderSizeBytes + 4);
        char byte = 0;
        file.read(&byte, 1);
        byte ^= 0x5A;
        file.seekp(ChunkSerializer::kHeaderSizeBytes + 4);
        file.write(&byte, 1);
    }

    std::string err;
    REQUIRE_FALSE(ChunkSerializer::loadChunk(temp.path, coord, &err).has_value());
    REQUIRE_FALSE(err.empty());

    // Corrupt magic bytes at offset 0.
    {
        std::fstream file(binPath, std::ios::binary | std::ios::in | std::ios::out);
        REQUIRE(file.is_open());
        file.seekp(0);
        const char badMagic[4] = {'B', 'A', 'D', '!'};
        file.write(badMagic, 4);
    }

    err.clear();
    REQUIRE_FALSE(ChunkSerializer::loadChunk(temp.path, coord, &err).has_value());
    REQUIRE_FALSE(err.empty());
}
