#pragma once

#include "Camera.hpp"
#include "ChunkStreamer.hpp"
#include "DebugRenderer.hpp"
#include "ObjLoader.hpp"
#include "OcclusionSystem.hpp"
#include "Shader.hpp"
#include "SkyDome.hpp"
#include "world_bubble/core/ChunkData.hpp"
#include "world_bubble/core/LodSystem.hpp"
#include "world_bubble/core/Metrics.hpp"

#include <glad/glad.h>
#include <glm/vec3.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace world_bubble::app {

/// Real-time toggles and parameters manipulated from the Dear ImGui HUD.
struct RenderSettings {
    static constexpr int kMinBubbleRadius = 2;
    static constexpr int kMaxBubbleRadius = 78; // Full 157x157 world (10 x 10 km)

    bool enableFrustumCulling = true;
    bool enableOcclusionQueries = true;
    bool enableDynamicLod = true;
    bool enableVSync = true;
    bool showDebugAabbs = false;
    bool colorByLod = false;
    int bubbleRadiusChunks = 5;
    int streamDelayMs = 0;
    float lodDistanceScale = 1.0f;
    float lodPoppingDelayMs = 0.0f;
    int worldSeed = 1337;

    [[nodiscard]] constexpr bool isFullWorld() const noexcept {
        return bubbleRadiusChunks >= kMaxBubbleRadius;
    }
};

/// Frame telemetry reported to the HUD and smoke-test harness.
struct RenderTelemetry {
    core::FrameTriangleCounts counts{};
    core::SavingsBreakdown savings{};
    size_t loadedChunks = 0;
    size_t visibleChunks = 0;
    size_t frustumCulledChunks = 0;
    size_t occlusionCulledChunks = 0;
    size_t occlusionQueriesIssued = 0;
    size_t pendingStreamChunks = 0;
    uint32_t totalWorldChunks = 0;
};

/// Orchestrates chunk streaming, GPU resource upload, culling, occlusion, LOD, and rendering.
class WorldRenderer {
public:
    WorldRenderer() = default;
    ~WorldRenderer();

    WorldRenderer(const WorldRenderer&) = delete;
    WorldRenderer& operator=(const WorldRenderer&) = delete;

    [[nodiscard]] bool initialize(const core::WorldConfig& config,
                                  const std::filesystem::path& worldDir,
                                  std::string* errorOut = nullptr);
    void destroy() noexcept;

    /// Streams, culls, renders one full frame, and returns exact triangle/chunk telemetry.
    [[nodiscard]] RenderTelemetry renderFrame(const Camera& camera, const RenderSettings& settings,
                                              float deltaSeconds);

    /// Generates a fresh procedural world with a new seed.
    void regenerateWorld(uint32_t seed);

    /// Saves world_meta.json and all currently loaded chunks into worldDir.
    [[nodiscard]] bool saveWorld(const std::filesystem::path& worldDir,
                                 std::string* errorOut = nullptr) const;

    /// Loads world_meta.json and streams serialized chunks from worldDir.
    [[nodiscard]] bool loadWorld(const std::filesystem::path& worldDir, uint32_t& outSeed,
                                 std::string* errorOut = nullptr);

    [[nodiscard]] const ModelAsset& buildingAsset() const noexcept { return buildingModel_; }
    [[nodiscard]] const ModelAsset& treeAsset() const noexcept { return treeModel_; }

private:
    struct TerrainVertex {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec3 color;
    };

    struct ChunkGpu {
        core::ChunkData data;
        core::AABB bounds{};
        GLuint vao = 0;
        GLuint vbo = 0;
        core::DelayedLodState lodState{};
        ChunkOcclusionState occlusion{};
        uint64_t lod0TotalTris = 0;
        glm::vec3 centerPos{0.0f};
    };

    void createTerrainIndexBuffers();
    void destroyAllChunks() noexcept;
    void uploadChunkToGpu(core::ChunkData&& chunkData);
    void unloadChunk(ChunkGpu& gpu) noexcept;
    [[nodiscard]] uint64_t chunkPropTrianglesForLod(const core::ChunkData& data,
                                                    core::LodLevel lod) const noexcept;
    [[nodiscard]] glm::vec3 lodDebugColor(core::LodLevel lod) const noexcept;

    core::WorldConfig config_{};
    std::filesystem::path worldDir_;
    std::unique_ptr<ChunkStreamer> streamer_;

    Shader terrainShader_;
    Shader propShader_;
    Shader billboardShader_;
    SkyDome skyDome_;
    OcclusionSystem occlusion_;
    DebugRenderer debug_;

    ModelAsset buildingModel_{};
    ModelAsset treeModel_{};

    std::array<GLuint, 4> terrainEbos_{};
    std::array<uint32_t, 4> terrainIndexCounts_{};

    std::unordered_map<core::ChunkCoord, ChunkGpu, core::ChunkCoordHash> chunks_;
    core::ChunkCoord lastStreamCenter_{std::numeric_limits<int32_t>::min(),
                                       std::numeric_limits<int32_t>::min()};
    int lastStreamRadius_ = -1;
    uint64_t worldRevision_ = 1;
    uint64_t lastStreamRevision_ = 0;
};

} // namespace world_bubble::app
