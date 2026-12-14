#pragma once

#include <cstdint>

namespace world_bubble::core {

/// Raw triangle counts captured across each optimization stage in a frame.
struct FrameTriangleCounts {
    uint64_t worldTotalTriangles = 0;
    uint64_t activeGridTriangles = 0;
    uint64_t afterFrustumTriangles = 0;
    uint64_t afterOcclusionTriangles = 0;
    uint64_t renderedTriangles = 0;
};

/// Exact triangle deltas and percentage savings across all optimization stages.
struct SavingsBreakdown {
    uint64_t gridSavedTriangles = 0;
    uint64_t frustumSavedTriangles = 0;
    uint64_t occlusionSavedTriangles = 0;
    uint64_t lodSavedTriangles = 0;
    uint64_t totalSavedTriangles = 0;

    /// World-relative telescoping percentages whose sum equals totalSavedPct.
    double gridSavedPct = 0.0;
    double frustumSavedPct = 0.0;
    double occlusionSavedPct = 0.0;
    double lodSavedPct = 0.0;
    double totalSavedPct = 0.0;

    /// Stage-local reduction percentages relative to each stage's own input count.
    double frustumLocalReductionPct = 0.0;
    double occlusionLocalReductionPct = 0.0;
    double lodLocalReductionPct = 0.0;
};

/// Computes exact triangle savings and percentages with monotonic clamping and zero-safety.
[[nodiscard]] SavingsBreakdown computeSavings(const FrameTriangleCounts& counts) noexcept;

} // namespace world_bubble::core
