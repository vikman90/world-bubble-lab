#include "world_bubble/core/LodSystem.hpp"
#include "world_bubble/core/Metrics.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using world_bubble::core::computeSavings;
using world_bubble::core::DelayedLodState;
using world_bubble::core::FrameTriangleCounts;
using world_bubble::core::LodLevel;
using world_bubble::core::LodThresholds;
using world_bubble::core::SavingsBreakdown;
using world_bubble::core::selectLod;

TEST_CASE("selectLod classifies distance bands and applies hysteresis", "[core][lod]") {
    const LodThresholds thresholds{90.0f, 190.0f, 340.0f, 10.0f};

    REQUIRE(selectLod(45.0f, thresholds) == LodLevel::Lod0);
    REQUIRE(selectLod(120.0f, thresholds) == LodLevel::Lod1);
    REQUIRE(selectLod(250.0f, thresholds) == LodLevel::Lod2);
    REQUIRE(selectLod(420.0f, thresholds) == LodLevel::Billboard);

    // Within hysteresis band [90, 100], stays at Lod0 if already at Lod0.
    REQUIRE(selectLod(95.0f, thresholds, LodLevel::Lod0) == LodLevel::Lod0);
    // Past hysteresis band (> 100), upgrades to Lod1.
    REQUIRE(selectLod(101.0f, thresholds, LodLevel::Lod0) == LodLevel::Lod1);
    // Moving back within [80, 90] from Lod1 stays at Lod1 until < 80.
    REQUIRE(selectLod(85.0f, thresholds, LodLevel::Lod1) == LodLevel::Lod1);
    REQUIRE(selectLod(79.0f, thresholds, LodLevel::Lod1) == LodLevel::Lod0);
}

TEST_CASE("DelayedLodState delays transitions when poppingDelaySeconds > 0", "[core][lod]") {
    DelayedLodState state;
    REQUIRE(state.activeLod == LodLevel::Lod0);

    // Holds Lod0 while accumulated time < 0.5 s.
    REQUIRE(state.update(LodLevel::Lod2, 0.2f, 0.5f) == LodLevel::Lod0);
    REQUIRE(state.update(LodLevel::Lod2, 0.2f, 0.5f) == LodLevel::Lod0);

    // Commits once timer reaches >= 0.5 s.
    REQUIRE(state.update(LodLevel::Lod2, 0.15f, 0.5f) == LodLevel::Lod2);

    // Immediate snap when popping delay is 0.
    REQUIRE(state.update(LodLevel::Billboard, 0.01f, 0.0f) == LodLevel::Billboard);
}

TEST_CASE("computeSavings calculates exact telescoping and local reduction percentages",
          "[core][metrics]") {
    FrameTriangleCounts counts;
    counts.worldTotalTriangles = 1000000;
    counts.activeGridTriangles = 200000;    // Grid saves 800,000 (80%)
    counts.afterFrustumTriangles = 80000;   // Frustum saves 120,000 (12% world, 60% local)
    counts.afterOcclusionTriangles = 50000; // Occlusion saves 30,000 (3% world, 37.5% local)
    counts.renderedTriangles = 15000;       // LOD saves 35,000 (3.5% world, 70% local)

    const SavingsBreakdown s = computeSavings(counts);

    REQUIRE(s.gridSavedTriangles == 800000);
    REQUIRE(s.frustumSavedTriangles == 120000);
    REQUIRE(s.occlusionSavedTriangles == 30000);
    REQUIRE(s.lodSavedTriangles == 35000);
    REQUIRE(s.totalSavedTriangles == 985000);

    REQUIRE(s.gridSavedPct == Catch::Approx(80.0));
    REQUIRE(s.frustumSavedPct == Catch::Approx(12.0));
    REQUIRE(s.occlusionSavedPct == Catch::Approx(3.0));
    REQUIRE(s.lodSavedPct == Catch::Approx(3.5));
    REQUIRE(s.totalSavedPct == Catch::Approx(98.5));

    const double sumStages =
        s.gridSavedPct + s.frustumSavedPct + s.occlusionSavedPct + s.lodSavedPct;
    REQUIRE(sumStages == Catch::Approx(s.totalSavedPct).margin(1e-9));

    REQUIRE(s.frustumLocalReductionPct == Catch::Approx(60.0));
    REQUIRE(s.occlusionLocalReductionPct == Catch::Approx(37.5));
    REQUIRE(s.lodLocalReductionPct == Catch::Approx(70.0));
}

TEST_CASE("computeSavings handles zero world triangles safely", "[core][metrics]") {
    const FrameTriangleCounts empty{};
    const SavingsBreakdown s = computeSavings(empty);
    REQUIRE(s.totalSavedPct == 0.0);
    REQUIRE(s.gridSavedPct == 0.0);
    REQUIRE(s.frustumSavedPct == 0.0);
    REQUIRE(s.occlusionSavedPct == 0.0);
    REQUIRE(s.lodSavedPct == 0.0);
}
