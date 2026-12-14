#include "world_bubble/core/WorldGenerator.hpp"

#include <FastNoiseLite.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace world_bubble::core {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

struct DeterministicRng {
    uint64_t state;

    explicit DeterministicRng(uint64_t seed) noexcept
        : state(seed != 0 ? seed : 0x9e3779b97f4a7c15ULL) {}

    uint32_t nextU32() noexcept {
        uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return static_cast<uint32_t>((z ^ (z >> 31)) & 0xffffffffULL);
    }

    float nextFloat01() noexcept {
        return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
    }

    float nextRange(float lo, float hi) noexcept { return lo + (hi - lo) * nextFloat01(); }
};

} // namespace

struct WorldGenerator::NoiseImpl {
    FastNoiseLite continent;
    FastNoiseLite ridges;
    FastNoiseLite detail;
    FastNoiseLite moisture;
    FastNoiseLite temperature;

    explicit NoiseImpl(uint32_t seed) {
        const int s = static_cast<int>(seed);

        continent.SetSeed(s);
        continent.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        continent.SetFractalType(FastNoiseLite::FractalType_FBm);
        continent.SetFractalOctaves(5);
        continent.SetFractalLacunarity(2.05f);
        continent.SetFractalGain(0.48f);
        continent.SetFrequency(0.00075f);

        ridges.SetSeed(s + 101);
        ridges.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        ridges.SetFractalType(FastNoiseLite::FractalType_Ridged);
        ridges.SetFractalOctaves(4);
        ridges.SetFrequency(0.0009f);

        detail.SetSeed(s + 202);
        detail.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        detail.SetFractalType(FastNoiseLite::FractalType_FBm);
        detail.SetFractalOctaves(3);
        detail.SetFrequency(0.0045f);

        moisture.SetSeed(s + 303);
        moisture.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        moisture.SetFractalType(FastNoiseLite::FractalType_FBm);
        moisture.SetFractalOctaves(3);
        moisture.SetFrequency(0.00045f);

        temperature.SetSeed(s + 404);
        temperature.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
        temperature.SetFractalType(FastNoiseLite::FractalType_FBm);
        temperature.SetFractalOctaves(3);
        temperature.SetFrequency(0.00038f);
    }
};

WorldGenerator::WorldGenerator(WorldConfig config)
    : config_(config), noise_(std::make_unique<NoiseImpl>(config.worldSeed)) {}

WorldGenerator::~WorldGenerator() = default;
WorldGenerator::WorldGenerator(WorldGenerator&&) noexcept = default;
WorldGenerator& WorldGenerator::operator=(WorldGenerator&&) noexcept = default;

uint32_t WorldGenerator::deriveChunkSeed(uint32_t worldSeed, ChunkCoord coord) noexcept {
    uint64_t h = static_cast<uint64_t>(worldSeed) * 0x9e3779b97f4a7c15ULL;
    h ^= static_cast<uint64_t>(static_cast<uint32_t>(coord.x)) * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 30)) * 0x94d049bb133111ebULL;
    h ^= static_cast<uint64_t>(static_cast<uint32_t>(coord.z)) * 0xd6e8feb86659fd93ULL;
    h ^= h >> 31;
    return static_cast<uint32_t>(h & 0xffffffffULL);
}

float WorldGenerator::sampleHeightAtWorldPos(float worldX, float worldZ) const noexcept {
    const float cont = noise_->continent.GetNoise(worldX, worldZ); // [-1, 1]
    const float ridgeRaw = noise_->ridges.GetNoise(worldX, worldZ);
    const float ridge = std::clamp(0.5f * (ridgeRaw + 1.0f), 0.0f, 1.0f);
    const float det = noise_->detail.GetNoise(worldX, worldZ);

    // Blend rolling plains with dramatic mountain ridges where continental value is positive.
    const float mountainMask = std::clamp((cont - 0.08f) * 1.8f, 0.0f, 1.0f);
    const float elevated = cont * 28.0f + mountainMask * mountainMask * ridge * 64.0f + det * 4.5f;
    return std::clamp(elevated, config_.minElevation, config_.maxElevation);
}

BiomeType WorldGenerator::sampleBiomeAtWorldPos(float worldX, float worldZ,
                                                float height) const noexcept {
    if (height < 0.5f) {
        return BiomeType::Water;
    }
    if (height > 48.0f) {
        return BiomeType::Mountains;
    }
    if (height > 26.0f) {
        return BiomeType::Hills;
    }

    const float moist = noise_->moisture.GetNoise(worldX, worldZ);
    const float temp = noise_->temperature.GetNoise(worldX, worldZ);

    if (temp > 0.25f && moist < -0.10f) {
        return BiomeType::Desert;
    }
    if (moist > 0.05f) {
        return BiomeType::Forest;
    }
    return BiomeType::Plains;
}

ChunkData WorldGenerator::generateChunk(ChunkCoord coord) const {
    ChunkData chunk;
    chunk.coord = coord;
    chunk.chunkSeed = deriveChunkSeed(config_.worldSeed, coord);
    chunk.resolution = config_.heightmapResolution;
    chunk.chunkSizeMeters = config_.chunkSizeMeters;

    const size_t res = static_cast<size_t>(chunk.resolution);
    const size_t totalSamples = res * res;
    chunk.heights.resize(totalSamples);
    chunk.biomes.resize(totalSamples);

    const float originX = static_cast<float>(coord.x) * chunk.chunkSizeMeters;
    const float originZ = static_cast<float>(coord.z) * chunk.chunkSizeMeters;
    const float step = chunk.chunkSizeMeters / static_cast<float>(chunk.resolution - 1);

    float minH = config_.maxElevation;
    float maxH = config_.minElevation;
    std::array<uint32_t, 6> biomeHistogram{};

    for (size_t iz = 0; iz < res; ++iz) {
        const float wz = originZ + static_cast<float>(iz) * step;
        for (size_t ix = 0; ix < res; ++ix) {
            const float wx = originX + static_cast<float>(ix) * step;
            const float h = sampleHeightAtWorldPos(wx, wz);
            const BiomeType biome = sampleBiomeAtWorldPos(wx, wz, h);

            const size_t idx = iz * res + ix;
            chunk.heights[idx] = h;
            chunk.biomes[idx] = static_cast<uint8_t>(biome);

            minH = std::min(minH, h);
            maxH = std::max(maxH, h);
            biomeHistogram[static_cast<size_t>(biome)] += 1;
        }
    }

    chunk.minHeight = minH;
    chunk.maxHeight = maxH;

    size_t bestBiome = 0;
    for (size_t b = 1; b < biomeHistogram.size(); ++b) {
        if (biomeHistogram[b] > biomeHistogram[bestBiome]) {
            bestBiome = b;
        }
    }
    chunk.dominantBiome = static_cast<BiomeType>(bestBiome);

    // Deterministic prop scattering inside chunk bounds (away from water and steep cliffs).
    DeterministicRng rng(chunk.chunkSeed);

    const auto sampleLocalBilinear = [&](float localX, float localZ, float& outSlope) -> float {
        const float u = std::clamp(localX / chunk.chunkSizeMeters, 0.0f, 1.0f) *
                        static_cast<float>(chunk.resolution - 1);
        const float v = std::clamp(localZ / chunk.chunkSizeMeters, 0.0f, 1.0f) *
                        static_cast<float>(chunk.resolution - 1);
        const uint16_t x0 = static_cast<uint16_t>(std::floor(u));
        const uint16_t z0 = static_cast<uint16_t>(std::floor(v));
        const uint16_t x1 = std::min<uint16_t>(x0 + 1, static_cast<uint16_t>(chunk.resolution - 1));
        const uint16_t z1 = std::min<uint16_t>(z0 + 1, static_cast<uint16_t>(chunk.resolution - 1));
        const float fx = u - static_cast<float>(x0);
        const float fz = v - static_cast<float>(z0);

        const float h00 = chunk.sampleHeight(x0, z0);
        const float h10 = chunk.sampleHeight(x1, z0);
        const float h01 = chunk.sampleHeight(x0, z1);
        const float h11 = chunk.sampleHeight(x1, z1);

        const float hx0 = h00 + (h10 - h00) * fx;
        const float hx1 = h01 + (h11 - h01) * fx;

        const float dx = std::abs(h10 - h00) / step;
        const float dz = std::abs(h01 - h00) / step;
        outSlope = std::max(dx, dz);

        return hx0 + (hx1 - hx0) * fz;
    };

    const uint32_t candidateTrees = chunk.dominantBiome == BiomeType::Forest   ? 14u
                                    : chunk.dominantBiome == BiomeType::Plains ? 6u
                                    : chunk.dominantBiome == BiomeType::Hills  ? 5u
                                                                               : 2u;

    for (uint32_t i = 0; i < candidateTrees; ++i) {
        const float lx = rng.nextRange(4.0f, chunk.chunkSizeMeters - 4.0f);
        const float lz = rng.nextRange(4.0f, chunk.chunkSizeMeters - 4.0f);
        float slope = 0.0f;
        const float h = sampleLocalBilinear(lx, lz, slope);
        const BiomeType b = sampleBiomeAtWorldPos(originX + lx, originZ + lz, h);

        if (h > 1.0f && slope < 0.65f && b != BiomeType::Water && b != BiomeType::Desert &&
            b != BiomeType::Mountains) {
            PropInstance prop;
            prop.type = PropType::Tree;
            prop.position = {originX + lx, h, originZ + lz};
            prop.yawRadians = rng.nextRange(0.0f, kTwoPi);
            prop.scale = rng.nextRange(0.8f, 1.35f);
            prop.seed = rng.nextU32();
            chunk.props.push_back(prop);
        }
    }

    // Place 0-2 architectural buildings on flat Plains/Hills chunks for rich multi-LOD demos.
    if (chunk.dominantBiome == BiomeType::Plains || chunk.dominantBiome == BiomeType::Hills ||
        chunk.dominantBiome == BiomeType::Desert) {
        const uint32_t buildingTries = 2u;
        for (uint32_t i = 0; i < buildingTries; ++i) {
            if (rng.nextFloat01() > 0.55f) {
                continue;
            }
            const float lx = rng.nextRange(10.0f, chunk.chunkSizeMeters - 10.0f);
            const float lz = rng.nextRange(10.0f, chunk.chunkSizeMeters - 10.0f);
            float slope = 0.0f;
            const float h = sampleLocalBilinear(lx, lz, slope);
            if (h > 1.5f && slope < 0.28f) {
                PropInstance prop;
                prop.type = PropType::Building;
                prop.position = {originX + lx, h, originZ + lz};
                prop.yawRadians = static_cast<float>(rng.nextU32() % 4u) * (kTwoPi * 0.25f);
                prop.scale = rng.nextRange(0.85f, 1.25f);
                prop.seed = rng.nextU32();
                chunk.props.push_back(prop);
            }
        }
    }

    return chunk;
}

} // namespace world_bubble::core
