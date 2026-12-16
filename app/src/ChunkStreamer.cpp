#include "ChunkStreamer.hpp"

#include "world_bubble/core/ChunkSerializer.hpp"
#include "world_bubble/core/WorldGenerator.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace world_bubble::app {

ChunkStreamer::ChunkStreamer(core::WorldConfig config, std::filesystem::path worldDir)
    : config_(config), worldDir_(std::move(worldDir)) {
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
    return requestQueue_.size() + readyQueue_.size() + (inFlight_.has_value() ? 1u : 0u);
}

const core::WorldConfig& ChunkStreamer::config() const noexcept {
    return config_;
}

void ChunkStreamer::updateBubble(
    core::ChunkCoord center, int radiusChunks, bool fullWorld,
    const std::unordered_set<core::ChunkCoord, core::ChunkCoordHash>& loadedSet) {
    struct Candidate {
        core::ChunkCoord coord;
        int distSq;
    };

    const int r = std::max(1, radiusChunks);
    std::vector<Candidate> needed;

    if (fullWorld) {
        needed.reserve(config_.totalChunks());
        for (int32_t cz = 0; cz < config_.gridChunksZ; ++cz) {
            for (int32_t cx = 0; cx < config_.gridChunksX; ++cx) {
                const core::ChunkCoord c{cx, cz};
                if (loadedSet.contains(c)) {
                    continue;
                }
                const int dx = cx - center.x;
                const int dz = cz - center.z;
                needed.push_back(Candidate{c, dx * dx + dz * dz});
            }
        }
    } else {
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
    }

    std::sort(needed.begin(), needed.end(),
              [](const Candidate& a, const Candidate& b) { return a.distSq < b.distSq; });

    bool shouldNotify = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);

        // Prune stale out-of-bubble entries from readyQueue_ when bubble radius shrinks
        // so old far chunks do not waste main-thread upload budget.
        if (!fullWorld) {
            const int keepMargin = r + 1;
            for (auto it = readyQueue_.begin(); it != readyQueue_.end();) {
                const int dx = std::abs(it->coord.x - center.x);
                const int dz = std::abs(it->coord.z - center.z);
                if (dx > keepMargin || dz > keepMargin) {
                    readySet_.erase(it->coord);
                    it = readyQueue_.erase(it);
                } else {
                    ++it;
                }
            }
        }

        // Replace pending queue with current closest-first targets excluding in-flight and ready.
        requestQueue_.clear();
        for (const Candidate& cand : needed) {
            if ((inFlight_.has_value() && *inFlight_ == cand.coord) ||
                readySet_.contains(cand.coord)) {
                continue;
            }
            requestQueue_.push_back(cand.coord);
        }
        shouldNotify = !requestQueue_.empty();
    }

    if (shouldNotify) {
        cv_.notify_one();
    }
}

std::vector<core::ChunkData> ChunkStreamer::consumeReadyChunks(size_t maxCount) {
    std::vector<core::ChunkData> out;
    std::lock_guard<std::mutex> lock(mutex_);
    while (!readyQueue_.empty() && out.size() < maxCount) {
        readySet_.erase(readyQueue_.front().coord);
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
        inFlight_.reset();
        readySet_.clear();
        readyQueue_.clear();
        config_ = newConfig;
        loadFromDisk_ = loadFromDisk;
        worldDir_ = worldDir;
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
    uint64_t workerEpoch = 0;
    std::unique_ptr<core::WorldGenerator> localGen;

    while (!stopRequested_.load()) {
        core::ChunkCoord target{};
        uint64_t jobEpoch = 0;
        bool useDisk = false;
        std::filesystem::path dir;
        core::WorldConfig localConfig{};

        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] { return stopRequested_.load() || !requestQueue_.empty(); });
            if (stopRequested_.load()) {
                break;
            }
            target = requestQueue_.front();
            requestQueue_.pop_front();
            inFlight_ = target;
            jobEpoch = epoch_.load();
            useDisk = loadFromDisk_;
            dir = worldDir_;
            localConfig = config_;
        }

        if (!localGen || jobEpoch != workerEpoch) {
            localGen = std::make_unique<core::WorldGenerator>(localConfig);
            workerEpoch = jobEpoch;
        }

        const int delay = streamDelayMs_.load();
        if (delay > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        }

        if (stopRequested_.load() || jobEpoch != epoch_.load()) {
            std::lock_guard<std::mutex> lock(mutex_);
            inFlight_.reset();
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
            inFlight_.reset();
            if (jobEpoch == epoch_.load() && !readySet_.contains(target)) {
                readySet_.insert(target);
                readyQueue_.push_back(std::move(*chunk));
            }
        }
    }
}

} // namespace world_bubble::app
