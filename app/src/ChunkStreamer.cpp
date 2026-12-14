#include "ChunkStreamer.hpp"

#include "world_bubble/core/ChunkSerializer.hpp"

#include <algorithm>
#include <chrono>

namespace world_bubble::app {

ChunkStreamer::ChunkStreamer(core::WorldConfig config, std::filesystem::path worldDir)
    : config_(config), worldDir_(std::move(worldDir)),
      generator_(std::make_unique<core::WorldGenerator>(config_)) {
    worker_ = std::thread(&ChunkStreamer::workerLoop, this);
}

ChunkStreamer::~ChunkStreamer() {
    stopRequested_.store(true);
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

void ChunkStreamer::setStreamDelayMs(int delayMs) noexcept {
    streamDelayMs_.store(std::clamp(delayMs, 0, 500));
}

int ChunkStreamer::streamDelayMs() const noexcept {
    return streamDelayMs_.load();
}

size_t ChunkStreamer::pendingCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return requestQueue_.size() + readyQueue_.size();
}

const core::WorldConfig& ChunkStreamer::config() const noexcept {
    return config_;
}

void ChunkStreamer::updateBubble(
    core::ChunkCoord center, int radiusChunks,
    const std::unordered_set<core::ChunkCoord, core::ChunkCoordHash>& loadedSet) {
    struct Candidate {
        core::ChunkCoord coord;
        int distSq;
    };

    std::vector<Candidate> needed;
    const int r = std::max(1, radiusChunks);
    needed.reserve(static_cast<size_t>((2 * r + 1) * (2 * r + 1)));

    for (int dz = -r; dz <= r; ++dz) {
        for (int dx = -r; dx <= r; ++dx) {
            const int32_t cx = center.x + dx;
            const int32_t cz = center.z + dz;
            if (!config_.isValidChunk(cx, cz)) {
                continue;
            }
            const core::ChunkCoord c{cx, cz};
            if (loadedSet.contains(c)) {
                continue;
            }
            needed.push_back(Candidate{c, dx * dx + dz * dz});
        }
    }

    if (needed.empty()) {
        return;
    }

    std::sort(needed.begin(), needed.end(),
              [](const Candidate& a, const Candidate& b) { return a.distSq < b.distSq; });

    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const Candidate& cand : needed) {
            if (!queuedOrInFlight_.contains(cand.coord)) {
                queuedOrInFlight_.insert(cand.coord);
                requestQueue_.push_back(cand.coord);
            }
        }
    }
    cv_.notify_one();
}

std::vector<core::ChunkData> ChunkStreamer::consumeReadyChunks(size_t maxCount) {
    std::vector<core::ChunkData> out;
    std::lock_guard<std::mutex> lock(mutex_);
    while (!readyQueue_.empty() && out.size() < maxCount) {
        out.push_back(std::move(readyQueue_.front()));
        readyQueue_.pop_front();
    }
    return out;
}

void ChunkStreamer::resetWorld(core::WorldConfig newConfig, bool loadFromDisk,
                               const std::filesystem::path& worldDir) {
    epoch_.fetch_add(1);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        requestQueue_.clear();
        queuedOrInFlight_.clear();
        readyQueue_.clear();
        config_ = newConfig;
        loadFromDisk_ = loadFromDisk;
        worldDir_ = worldDir;
        generator_ = std::make_unique<core::WorldGenerator>(config_);
    }
    cv_.notify_all();
}

bool ChunkStreamer::saveWorldToDisk(const std::filesystem::path& worldDir,
                                    const std::vector<const core::ChunkData*>& chunks,
                                    std::string* errorOut) const {
    uint64_t savedCount = 0;
    for (const core::ChunkData* chunk : chunks) {
        if (!chunk) {
            continue;
        }
        const auto res = core::ChunkSerializer::saveChunk(worldDir, *chunk);
        if (!res.ok) {
            if (errorOut) {
                *errorOut = res.error;
            }
            return false;
        }
        ++savedCount;
    }

    core::WorldMetadata meta;
    meta.formatVersion = core::ChunkSerializer::kChunkFormatVersion;
    meta.config = config_;
    meta.createdUtc = "2026-12-14T00:00:00Z";
    meta.savedChunksCount = savedCount;

    const auto metaRes = core::ChunkSerializer::saveWorldMeta(worldDir, meta);
    if (!metaRes.ok) {
        if (errorOut) {
            *errorOut = metaRes.error;
        }
        return false;
    }
    return true;
}

void ChunkStreamer::workerLoop() {
    while (!stopRequested_.load()) {
        core::ChunkCoord target{};
        uint64_t jobEpoch = 0;
        bool useDisk = false;
        std::filesystem::path dir;
        std::unique_ptr<core::WorldGenerator> localGen;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] { return stopRequested_.load() || !requestQueue_.empty(); });
            if (stopRequested_.load()) {
                break;
            }
            target = requestQueue_.front();
            requestQueue_.pop_front();
            jobEpoch = epoch_.load();
            useDisk = loadFromDisk_;
            dir = worldDir_;
            // Snapshot generator config safely if needed
            localGen = std::make_unique<core::WorldGenerator>(config_);
        }

        const int delay = streamDelayMs_.load();
        if (delay > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        }

        if (stopRequested_.load() || jobEpoch != epoch_.load()) {
            continue;
        }

        std::optional<core::ChunkData> chunk;
        if (useDisk) {
            chunk = core::ChunkSerializer::loadChunk(dir, target);
        }
        if (!chunk.has_value()) {
            chunk = localGen->generateChunk(target);
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            queuedOrInFlight_.erase(target);
            if (jobEpoch == epoch_.load()) {
                readyQueue_.push_back(std::move(*chunk));
            }
        }
    }
}

} // namespace world_bubble::app
