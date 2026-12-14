#include "world_bubble/core/Metrics.hpp"

#include <algorithm>

namespace world_bubble::core {

SavingsBreakdown computeSavings(const FrameTriangleCounts& counts) noexcept {
    SavingsBreakdown out{};
    if (counts.worldTotalTriangles == 0) {
        return out;
    }

    const uint64_t world = counts.worldTotalTriangles;
    const uint64_t grid = std::min(counts.activeGridTriangles, world);
    const uint64_t frustum = std::min(counts.afterFrustumTriangles, grid);
    const uint64_t occlusion = std::min(counts.afterOcclusionTriangles, frustum);
    const uint64_t rendered = std::min(counts.renderedTriangles, occlusion);

    out.gridSavedTriangles = world - grid;
    out.frustumSavedTriangles = grid - frustum;
    out.occlusionSavedTriangles = frustum - occlusion;
    out.lodSavedTriangles = occlusion - rendered;
    out.totalSavedTriangles = world - rendered;

    const double invWorld = 100.0 / static_cast<double>(world);
    out.gridSavedPct = static_cast<double>(out.gridSavedTriangles) * invWorld;
    out.frustumSavedPct = static_cast<double>(out.frustumSavedTriangles) * invWorld;
    out.occlusionSavedPct = static_cast<double>(out.occlusionSavedTriangles) * invWorld;
    out.lodSavedPct = static_cast<double>(out.lodSavedTriangles) * invWorld;
    out.totalSavedPct = static_cast<double>(out.totalSavedTriangles) * invWorld;

    if (grid > 0) {
        out.frustumLocalReductionPct =
            (static_cast<double>(out.frustumSavedTriangles) / static_cast<double>(grid)) * 100.0;
    }
    if (frustum > 0) {
        out.occlusionLocalReductionPct =
            (static_cast<double>(out.occlusionSavedTriangles) / static_cast<double>(frustum)) *
            100.0;
    }
    if (occlusion > 0) {
        out.lodLocalReductionPct =
            (static_cast<double>(out.lodSavedTriangles) / static_cast<double>(occlusion)) * 100.0;
    }

    return out;
}

} // namespace world_bubble::core
