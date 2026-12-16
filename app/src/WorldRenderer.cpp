#include "WorldRenderer.hpp"

#include "world_bubble/core/ChunkSerializer.hpp"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace world_bubble::app {

namespace {

glm::vec3 biomeBaseColor(core::BiomeType b) noexcept {
    switch (b) {
    case core::BiomeType::Water:
        return {0.16f, 0.42f, 0.64f};
    case core::BiomeType::Plains:
        return {0.36f, 0.60f, 0.28f};
    case core::BiomeType::Forest:
        return {0.22f, 0.46f, 0.22f};
    case core::BiomeType::Hills:
        return {0.48f, 0.54f, 0.30f};
    case core::BiomeType::Mountains:
        return {0.50f, 0.49f, 0.47f};
    case core::BiomeType::Desert:
        return {0.78f, 0.68f, 0.44f};
    }
    return {0.4f, 0.5f, 0.3f};
}

} // namespace

WorldRenderer::~WorldRenderer() {
    destroy();
}

bool WorldRenderer::initialize(const core::WorldConfig& config,
                               const std::filesystem::path& worldDir, std::string* errorOut) {
    config_ = config;
    worldDir_ = worldDir;

    if (!terrainShader_.loadFromFiles(resolveAssetPath("shaders/terrain.vert"),
                                      resolveAssetPath("shaders/terrain.frag"), errorOut)) {
        return false;
    }
    if (!propShader_.loadFromFiles(resolveAssetPath("shaders/prop.vert"),
                                   resolveAssetPath("shaders/prop.frag"), errorOut)) {
        return false;
    }
    if (!billboardShader_.loadFromFiles(resolveAssetPath("shaders/billboard.vert"),
                                        resolveAssetPath("shaders/billboard.frag"), errorOut)) {
        return false;
    }
    if (!skyDome_.initialize(errorOut)) {
        return false;
    }
    if (!occlusion_.initialize(errorOut)) {
        return false;
    }
    if (!debug_.initialize(errorOut)) {
        return false;
    }

    auto building = ObjLoader::loadModel(resolveAssetPath("models/building.obj"), propShader_,
                                         glm::vec3{0.82f, 0.78f, 0.72f}, errorOut);
    if (!building) {
        return false;
    }
    buildingModel_ = std::move(*building);

    auto tree = ObjLoader::loadModel(resolveAssetPath("models/tree.obj"), propShader_,
                                     glm::vec3{0.22f, 0.52f, 0.22f}, errorOut);
    if (!tree) {
        return false;
    }
    treeModel_ = std::move(*tree);

    createTerrainIndexBuffers();
    streamer_ = std::make_unique<ChunkStreamer>(config_, worldDir_);
    return true;
}

void WorldRenderer::destroy() noexcept {
    streamer_.reset();
    destroyAllChunks();

    for (GLuint& ebo : terrainEbos_) {
        if (ebo != 0) {
            glDeleteBuffers(1, &ebo);
            ebo = 0;
        }
    }
    terrainIndexCounts_.fill(0);

    buildingModel_.destroy();
    treeModel_.destroy();
    debug_.destroy();
    occlusion_.destroy();
    skyDome_.destroy();
}

void WorldRenderer::createTerrainIndexBuffers() {
    const uint16_t res = config_.heightmapResolution;
    constexpr std::array<uint16_t, 4> kStrides{1, 2, 4, 8};

    glGenBuffers(4, terrainEbos_.data());
    for (size_t lod = 0; lod < kStrides.size(); ++lod) {
        const uint16_t stride = kStrides[lod];
        std::vector<uint32_t> indices;
        for (uint16_t z = 0; z + stride < res; z = static_cast<uint16_t>(z + stride)) {
            for (uint16_t x = 0; x + stride < res; x = static_cast<uint16_t>(x + stride)) {
                const uint32_t i00 = static_cast<uint32_t>(z) * res + x;
                const uint32_t i10 = static_cast<uint32_t>(z) * res + (x + stride);
                const uint32_t i01 = static_cast<uint32_t>(z + stride) * res + x;
                const uint32_t i11 = static_cast<uint32_t>(z + stride) * res + (x + stride);
                indices.push_back(i00);
                indices.push_back(i01);
                indices.push_back(i11);
                indices.push_back(i00);
                indices.push_back(i11);
                indices.push_back(i10);
            }
        }
        terrainIndexCounts_[lod] = static_cast<uint32_t>(indices.size());
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrainEbos_[lod]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)), indices.data(),
                     GL_STATIC_DRAW);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void WorldRenderer::unloadChunk(ChunkGpu& gpu) noexcept {
    if (gpu.occlusion.queryId != 0) {
        glDeleteQueries(1, &gpu.occlusion.queryId);
        gpu.occlusion.queryId = 0;
    }
    if (gpu.vbo != 0) {
        glDeleteBuffers(1, &gpu.vbo);
        gpu.vbo = 0;
    }
    if (gpu.vao != 0) {
        glDeleteVertexArrays(1, &gpu.vao);
        gpu.vao = 0;
    }
}

void WorldRenderer::destroyAllChunks() noexcept {
    for (auto& [coord, gpu] : chunks_) {
        unloadChunk(gpu);
    }
    chunks_.clear();
}

uint64_t WorldRenderer::chunkPropTrianglesForLod(const core::ChunkData& data,
                                                 core::LodLevel lod) const noexcept {
    const uint8_t idx = static_cast<uint8_t>(lod);
    uint64_t total = 0;
    for (const core::PropInstance& prop : data.props) {
        total += (prop.type == core::PropType::Building) ? buildingModel_.trianglesForLod(idx)
                                                         : treeModel_.trianglesForLod(idx);
    }
    return total;
}

void WorldRenderer::uploadChunkToGpu(core::ChunkData&& chunkData) {
    const uint16_t res = chunkData.resolution;
    const float originX = static_cast<float>(chunkData.coord.x) * chunkData.chunkSizeMeters;
    const float originZ = static_cast<float>(chunkData.coord.z) * chunkData.chunkSizeMeters;
    const float step = chunkData.chunkSizeMeters / static_cast<float>(res - 1);

    std::vector<TerrainVertex> vertices(static_cast<size_t>(res) * res);
    for (uint16_t iz = 0; iz < res; ++iz) {
        for (uint16_t ix = 0; ix < res; ++ix) {
            const float h = chunkData.sampleHeight(ix, iz);
            const uint16_t xm = ix > 0 ? static_cast<uint16_t>(ix - 1) : ix;
            const uint16_t xp = ix + 1 < res ? static_cast<uint16_t>(ix + 1) : ix;
            const uint16_t zm = iz > 0 ? static_cast<uint16_t>(iz - 1) : iz;
            const uint16_t zp = iz + 1 < res ? static_cast<uint16_t>(iz + 1) : iz;

            const float dx = (chunkData.sampleHeight(xp, iz) - chunkData.sampleHeight(xm, iz)) /
                             (static_cast<float>(xp - xm) * step + 1e-5f);
            const float dz = (chunkData.sampleHeight(ix, zp) - chunkData.sampleHeight(ix, zm)) /
                             (static_cast<float>(zp - zm) * step + 1e-5f);

            const size_t vIdx = static_cast<size_t>(iz) * res + ix;
            const auto biome = static_cast<core::BiomeType>(chunkData.biomes[vIdx]);

            TerrainVertex& v = vertices[vIdx];
            v.position = {originX + static_cast<float>(ix) * step, h,
                          originZ + static_cast<float>(iz) * step};
            v.normal = glm::normalize(glm::vec3{-dx, 1.0f, -dz});
            v.color = biomeBaseColor(biome);
        }
    }

    ChunkGpu gpu;
    gpu.bounds = chunkData.computeBounds(22.0f);
    gpu.centerPos = gpu.bounds.center();
    gpu.lod0TotalTris = config_.terrainTrianglesForLod(0) +
                        chunkPropTrianglesForLod(chunkData, core::LodLevel::Lod0);
    gpu.data = std::move(chunkData);

    glGenVertexArrays(1, &gpu.vao);
    glGenBuffers(1, &gpu.vbo);
    glBindVertexArray(gpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(TerrainVertex)),
                 vertices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                          reinterpret_cast<const void*>(offsetof(TerrainVertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                          reinterpret_cast<const void*>(offsetof(TerrainVertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                          reinterpret_cast<const void*>(offsetof(TerrainVertex, color)));
    glBindVertexArray(0);

    const core::ChunkCoord key = gpu.data.coord;
    if (auto it = chunks_.find(key); it != chunks_.end()) {
        unloadChunk(it->second);
        it->second = std::move(gpu);
    } else {
        chunks_.emplace(key, std::move(gpu));
    }
}

glm::vec3 WorldRenderer::lodDebugColor(core::LodLevel lod) const noexcept {
    switch (lod) {
    case core::LodLevel::Lod0:
        return {0.20f, 0.92f, 0.35f}; // Green
    case core::LodLevel::Lod1:
        return {0.95f, 0.85f, 0.20f}; // Yellow
    case core::LodLevel::Lod2:
        return {0.98f, 0.50f, 0.15f}; // Orange
    case core::LodLevel::Billboard:
        return {0.25f, 0.65f, 0.98f}; // Blue
    }
    return {1.0f, 1.0f, 1.0f};
}

RenderTelemetry WorldRenderer::renderFrame(const Camera& camera, const RenderSettings& settings,
                                           float deltaSeconds) {
    // 1. Update async chunk streamer & consume ready chunks within per-frame upload budget.
    const glm::vec3 playerPos = camera.playerPosition();
    const core::ChunkCoord playerChunk{
        static_cast<int32_t>(std::floor(playerPos.x / config_.chunkSizeMeters)),
        static_cast<int32_t>(std::floor(playerPos.z / config_.chunkSizeMeters)),
    };

    const int effectiveRadius =
        std::clamp(settings.bubbleRadiusChunks, RenderSettings::kMinBubbleRadius,
                   RenderSettings::kMaxBubbleRadius);
    const bool fullWorld = settings.isFullWorld();

    streamer_->setStreamDelayMs(settings.streamDelayMs);

    if (playerChunk != lastStreamCenter_ || effectiveRadius != lastStreamRadius_ ||
        worldRevision_ != lastStreamRevision_) {
        std::unordered_set<core::ChunkCoord, core::ChunkCoordHash> loadedKeys;
        loadedKeys.reserve(chunks_.size());
        for (const auto& [coord, _] : chunks_) {
            loadedKeys.insert(coord);
        }

        streamer_->updateBubble(playerChunk, effectiveRadius, fullWorld, loadedKeys);
        lastStreamCenter_ = playerChunk;
        lastStreamRadius_ = effectiveRadius;
        lastStreamRevision_ = worldRevision_;
    }

    // Unload chunks that fell outside the active bubble (with +1 hysteresis ring).
    if (!fullWorld) {
        const int unloadMargin = effectiveRadius + 1;
        for (auto it = chunks_.begin(); it != chunks_.end();) {
            const int dx = std::abs(it->first.x - playerChunk.x);
            const int dz = std::abs(it->first.z - playerChunk.z);
            if (dx > unloadMargin || dz > unloadMargin) {
                unloadChunk(it->second);
                it = chunks_.erase(it);
            } else {
                ++it;
            }
        }
    }

    auto ready = streamer_->consumeReadyChunks(16);
    for (core::ChunkData& chunk : ready) {
        const int dx = std::abs(chunk.coord.x - playerChunk.x);
        const int dz = std::abs(chunk.coord.z - playerChunk.z);
        if (fullWorld || (dx <= effectiveRadius + 1 && dz <= effectiveRadius + 1)) {
            uploadChunkToGpu(std::move(chunk));
        }
    }

    // 2. Evaluate visibility & LOD across loaded chunks.
    const core::Frustum playerFrustum = camera.playerFrustum();
    const core::LodThresholds thresholds = core::LodThresholds{}.scaled(settings.lodDistanceScale);
    const float poppingDelaySeconds = std::max(0.0f, settings.lodPoppingDelayMs) * 0.001f;

    struct VisibleChunkEntry {
        ChunkGpu* gpu = nullptr;
        float distance = 0.0f;
        core::LodLevel lod = core::LodLevel::Lod0;
    };

    std::vector<VisibleChunkEntry> visibleChunks;
    visibleChunks.reserve(chunks_.size());

    RenderTelemetry telemetry{};
    telemetry.loadedChunks = chunks_.size();
    telemetry.pendingStreamChunks = streamer_->pendingCount();
    telemetry.totalWorldChunks = config_.totalChunks();

    uint64_t sumLoadedLod0 = 0;

    debug_.clear();
    const bool drawDebug = settings.showDebugAabbs || camera.isDroneMode();

    for (auto& [coord, gpu] : chunks_) {
        sumLoadedLod0 += gpu.lod0TotalTris;
        telemetry.counts.activeGridTriangles += gpu.lod0TotalTris;

        const bool inFrustum =
            !settings.enableFrustumCulling || playerFrustum.intersects(gpu.bounds);
        if (!inFrustum) {
            ++telemetry.frustumCulledChunks;
            if (drawDebug) {
                debug_.addBox(gpu.bounds, {0.90f, 0.22f, 0.22f});
            }
            continue;
        }
        telemetry.counts.afterFrustumTriangles += gpu.lod0TotalTris;

        const float dist = glm::length(gpu.centerPos - playerPos);
        const bool nearCamera = gpu.bounds.containsPoint(playerPos) || dist < 96.0f;
        const bool eligibleForOcclusion =
            settings.enableOcclusionQueries && !nearCamera &&
            (!settings.enableDynamicLod || dist <= thresholds.lod2MaxDist);

        if (eligibleForOcclusion) {
            const uint32_t staggeredCooldown = 6u + (gpu.data.chunkSeed % 6u);
            occlusion_.pollResult(gpu.occlusion, staggeredCooldown);
            if (!gpu.occlusion.queryPending && gpu.occlusion.cooldownFrames > 0) {
                --gpu.occlusion.cooldownFrames;
            }
        } else {
            gpu.occlusion.occluded = false;
            gpu.occlusion.queryPending = false;
            gpu.occlusion.cooldownFrames = 0;
        }

        const bool isOccluded = eligibleForOcclusion && gpu.occlusion.occluded;

        if (isOccluded) {
            ++telemetry.occlusionCulledChunks;
            if (drawDebug) {
                debug_.addBox(gpu.bounds, {0.95f, 0.58f, 0.15f});
            }
            continue;
        }
        telemetry.counts.afterOcclusionTriangles += gpu.lod0TotalTris;

        core::LodLevel activeLod = core::LodLevel::Lod0;
        if (settings.enableDynamicLod) {
            const core::LodLevel desired =
                core::selectLod(dist, thresholds, gpu.lodState.activeLod);
            activeLod = gpu.lodState.update(desired, deltaSeconds, poppingDelaySeconds);
        } else {
            gpu.lodState.reset(core::LodLevel::Lod0);
        }

        if (drawDebug) {
            debug_.addBox(gpu.bounds, {0.20f, 0.88f, 0.36f});
        }

        visibleChunks.push_back(VisibleChunkEntry{&gpu, dist, activeLod});
    }

    // Sort front-to-back so depth buffer occludes distant chunks and helps occlusion queries.
    std::sort(visibleChunks.begin(), visibleChunks.end(),
              [](const VisibleChunkEntry& a, const VisibleChunkEntry& b) {
                  return a.distance < b.distance;
              });

    telemetry.visibleChunks = visibleChunks.size();

    // Baseline total triangles across the entire 10 x 10 km world (157 x 157 = 24,649 chunks).
    const uint64_t avgLod0PerChunk = chunks_.empty()
                                         ? static_cast<uint64_t>(config_.terrainTrianglesForLod(0))
                                         : (sumLoadedLod0 / static_cast<uint64_t>(chunks_.size()));
    telemetry.counts.worldTotalTriangles =
        std::max(telemetry.counts.activeGridTriangles,
                 static_cast<uint64_t>(config_.totalChunks()) * avgLod0PerChunk);

    // 3. Render terrain, props, billboards, sky-dome, occlusion queries, and debug lines.
    const glm::mat4 activeView = camera.activeViewMatrix();
    const glm::mat4 activeProj = camera.activeProjectionMatrix();
    const glm::mat4 activeViewProj = activeProj * activeView;
    const glm::vec3 activeCamPos = camera.activePosition();
    const glm::vec3 activeRight = camera.activeRightVector();
    const glm::vec3 sunDir = glm::normalize(glm::vec3{0.48f, 0.72f, 0.50f});
    const glm::vec3 horizonColor{0.68f, 0.78f, 0.88f};
    const float bubbleMeters =
        fullWorld ? (config_.worldSizeMeters * 0.85f)
                  : (static_cast<float>(effectiveRadius) * config_.chunkSizeMeters + 128.0f);
    const float fogStart = std::max(280.0f, bubbleMeters * 0.45f);
    const float fogEnd = std::max(820.0f, bubbleMeters * 1.05f);

    // 3a. Terrain pass
    terrainShader_.use();
    terrainShader_.setMat4("uViewProj", activeViewProj);
    terrainShader_.setVec3("uCameraPos", activeCamPos);
    terrainShader_.setVec3("uSunDir", sunDir);
    terrainShader_.setVec3("uFogColor", horizonColor);
    terrainShader_.setFloat("uFogStart", fogStart);
    terrainShader_.setFloat("uFogEnd", fogEnd);
    terrainShader_.setFloat("uLodTintStrength", settings.colorByLod ? 0.55f : 0.0f);

    for (const VisibleChunkEntry& entry : visibleChunks) {
        const size_t lodIdx = static_cast<size_t>(entry.lod);
        terrainShader_.setVec3("uLodTint", lodDebugColor(entry.lod));

        glBindVertexArray(entry.gpu->vao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrainEbos_[lodIdx]);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(terrainIndexCounts_[lodIdx]),
                       GL_UNSIGNED_INT, nullptr);
        telemetry.counts.renderedTriangles += terrainIndexCounts_[lodIdx] / 3u;
    }
    glBindVertexArray(0);

    // 3b. 3D Prop pass (LOD0 / LOD1 / LOD2)
    propShader_.use();
    propShader_.setMat4("uViewProj", activeViewProj);
    propShader_.setVec3("uCameraPos", activeCamPos);
    propShader_.setVec3("uSunDir", sunDir);
    propShader_.setVec3("uFogColor", horizonColor);
    propShader_.setFloat("uFogStart", fogStart);
    propShader_.setFloat("uFogEnd", fogEnd);
    propShader_.setFloat("uLodTintStrength", settings.colorByLod ? 0.55f : 0.0f);
    propShader_.setFloat("uEnableFog", 1.0f);

    for (const VisibleChunkEntry& entry : visibleChunks) {
        if (entry.lod == core::LodLevel::Billboard) {
            continue;
        }
        const uint8_t lodIdx = static_cast<uint8_t>(entry.lod);
        propShader_.setVec3("uLodTint", lodDebugColor(entry.lod));

        for (const core::PropInstance& prop : entry.gpu->data.props) {
            const ModelAsset& asset =
                (prop.type == core::PropType::Building) ? buildingModel_ : treeModel_;
            const GpuLodMesh& mesh = asset.lods[lodIdx];

            glm::mat4 model(1.0f);
            model = glm::translate(model, prop.position);
            model = glm::rotate(model, prop.yawRadians, glm::vec3{0.0f, 1.0f, 0.0f});
            model = glm::scale(model, glm::vec3{prop.scale});
            propShader_.setMat4("uModel", model);

            glBindVertexArray(mesh.vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indexCount), GL_UNSIGNED_INT,
                           nullptr);
            telemetry.counts.renderedTriangles += mesh.triangleCount();
        }
    }
    glBindVertexArray(0);

    // 3c. 2D Billboard pass (distant LOD)
    billboardShader_.use();
    billboardShader_.setMat4("uViewProj", activeViewProj);
    billboardShader_.setVec3("uCameraRight", activeRight);
    billboardShader_.setVec3("uCameraPos", activeCamPos);
    billboardShader_.setVec3("uFogColor", horizonColor);
    billboardShader_.setFloat("uFogStart", fogStart);
    billboardShader_.setFloat("uFogEnd", fogEnd);
    billboardShader_.setFloat("uLodTintStrength", settings.colorByLod ? 0.55f : 0.0f);
    billboardShader_.setVec3("uLodTint", lodDebugColor(core::LodLevel::Billboard));
    billboardShader_.setInt("uBillboardTex", 0);

    glDisable(GL_CULL_FACE);
    for (const VisibleChunkEntry& entry : visibleChunks) {
        if (entry.lod != core::LodLevel::Billboard) {
            continue;
        }
        for (const core::PropInstance& prop : entry.gpu->data.props) {
            const ModelAsset& asset =
                (prop.type == core::PropType::Building) ? buildingModel_ : treeModel_;

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, asset.billboardTexture);

            billboardShader_.setVec3("uWorldBase", prop.position);
            billboardShader_.setVec2(
                "uSize", glm::vec2{asset.width * prop.scale, asset.height * prop.scale});

            glBindVertexArray(asset.billboardVao);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            telemetry.counts.renderedTriangles += 2u;
        }
    }
    glBindVertexArray(0);
    glEnable(GL_CULL_FACE);

    // 3d. Sky-dome pass (rendered last at depth 1.0 so terrain occludes sky fragments)
    skyDome_.render(activeView, activeProj, sunDir, horizonColor);

    // 3e. Non-blocking CHC++-style hardware occlusion queries (cost-aware, staggered, budgeted)
    if (settings.enableOcclusionQueries) {
        struct OcclusionCandidate {
            ChunkGpu* gpu = nullptr;
            float dist = 0.0f;
            bool wasOccluded = false;
        };

        std::vector<OcclusionCandidate> candidates;
        candidates.reserve(chunks_.size());
        for (auto& [coord, gpu] : chunks_) {
            if (settings.enableFrustumCulling && !playerFrustum.intersects(gpu.bounds)) {
                continue;
            }
            const float dist = glm::length(gpu.centerPos - playerPos);
            const bool nearCamera = gpu.bounds.containsPoint(playerPos) || dist < 96.0f;
            if (nearCamera || (settings.enableDynamicLod && dist > thresholds.lod2MaxDist)) {
                continue;
            }
            if (gpu.occlusion.queryPending || gpu.occlusion.cooldownFrames > 0) {
                continue;
            }
            candidates.push_back(OcclusionCandidate{&gpu, dist, gpu.occlusion.occluded});
        }

        std::sort(candidates.begin(), candidates.end(),
                  [](const OcclusionCandidate& a, const OcclusionCandidate& b) {
                      if (a.wasOccluded != b.wasOccluded) {
                          return a.wasOccluded > b.wasOccluded;
                      }
                      return a.dist < b.dist;
                  });

        constexpr size_t kMaxQueriesPerFrame = 64;
        const size_t queryBudget = std::min(kMaxQueriesPerFrame, candidates.size());
        if (queryBudget > 0) {
            const glm::mat4 playerVp = camera.playerViewProjectionMatrix();
            occlusion_.beginProxyPass(playerVp);
            for (size_t i = 0; i < queryBudget; ++i) {
                if (occlusion_.issueBoxQuery(candidates[i].gpu->occlusion,
                                             candidates[i].gpu->bounds)) {
                    ++telemetry.occlusionQueriesIssued;
                }
            }
            occlusion_.endProxyPass();
        }
    }

    // 3f. Debug wireframes (frozen player frustum + color-coded chunk AABBs)
    if (camera.isDroneMode()) {
        debug_.addFrustum(glm::inverse(camera.playerViewProjectionMatrix()),
                          glm::vec3{0.15f, 0.95f, 0.98f});
    }
    if (drawDebug) {
        debug_.flush(activeViewProj);
    }

    telemetry.savings = core::computeSavings(telemetry.counts);
    return telemetry;
}

void WorldRenderer::regenerateWorld(uint32_t seed) {
    config_.worldSeed = seed;
    ++worldRevision_;
    destroyAllChunks();
    streamer_->resetWorld(config_, false, worldDir_);
}

bool WorldRenderer::saveWorld(const std::filesystem::path& worldDir, std::string* errorOut) const {
    std::vector<const core::ChunkData*> ptrs;
    ptrs.reserve(chunks_.size());
    for (const auto& [_, gpu] : chunks_) {
        ptrs.push_back(&gpu.data);
    }
    return streamer_->saveWorldToDisk(worldDir, ptrs, errorOut);
}

bool WorldRenderer::loadWorld(const std::filesystem::path& worldDir, uint32_t& outSeed,
                              std::string* errorOut) {
    const auto meta = core::ChunkSerializer::loadWorldMeta(worldDir, errorOut);
    if (!meta.has_value()) {
        return false;
    }
    config_ = meta->config;
    outSeed = config_.worldSeed;
    worldDir_ = worldDir;
    ++worldRevision_;
    destroyAllChunks();
    streamer_->resetWorld(config_, true, worldDir_);
    return true;
}

} // namespace world_bubble::app
