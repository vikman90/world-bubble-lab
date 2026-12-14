#pragma once

#include "world_bubble/core/ChunkData.hpp"
#include "world_bubble/core/WorldConfig.hpp"
#include "world_bubble/core/WorldGenerator.hpp"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

namespace world_bubble::app {

/// Background worker thread that loads serialized chunks from disk or generates them procedurally.
class ChunkStreamer {
public:
    ChunkStreamer(core::WorldConfig config, std::filesystem::path worldDir);
    ~ChunkStreamer();

    ChunkStreamer(const ChunkStreamer&) = delete;
    ChunkStreamer& operator=(const ChunkStreamer&) = delete;

    /// Schedules missing chunks within the active bubble around `center`.
    void updateBubble(core::ChunkCoord center, int radiusChunks,
                      const std::unordered_set<core::ChunkCoord, core::ChunkCoordHash>& loadedSet);

    /// Moves up to `maxCount` completed chunks to the main OpenGL thread.
    [[nodiscard]] std::vector<core::ChunkData> consumeReadyChunks(size_t maxCount);

    /// Resets the world generator with a new config/seed and optionally reads chunks from disk.
    void resetWorld(core::WorldConfig newConfig, bool loadFromDisk,
                    const std::filesystem::path& worldDir);

    /// Persists world_meta.json and all provided ChunkData buffers to disk.
    [[nodiscard]] bool saveWorldToDisk(const std::filesystem::path& worldDir,
                                       const std::vector<const core::ChunkData*>& chunks,
                                       std::string* errorOut = nullptr) const;

    void setStreamDelayMs(int delayMs) noexcept;
    [[nodiscard]] int streamDelayMs() const noexcept;
    [[nodiscard]] size_t pendingCount() const noexcept;
    [[nodiscard]] const core::WorldConfig& config() const noexcept;

private:
    void workerLoop();

    core::WorldConfig config_{};
    std::filesystem::path worldDir_;
    std::unique_ptr<core::WorldGenerator> generator_;
    bool loadFromDisk_ = false;
    std::atomic<int> streamDelayMs_{0};
    std::atomic<uint64_t> epoch_{1};
    std::atomic<bool> stopRequested_{false};

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<core::ChunkCoord> requestQueue_;
    std::unordered_set<core::ChunkCoord, core::ChunkCoordHash> queuedOrInFlight_;
    std::deque<core::ChunkData> readyQueue_;

    std::thread worker_;
};

} // namespace world_bubble::app
