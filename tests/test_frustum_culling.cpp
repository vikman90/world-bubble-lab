#include "world_bubble/core/Frustum.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

using world_bubble::core::AABB;
using world_bubble::core::Frustum;

namespace {

glm::mat4 makeTestViewProjection() {
    const glm::mat4 proj = glm::perspective(glm::radians(60.0f), 16.0f / 9.0f, 1.0f, 100.0f);
    const glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f),
                                       glm::vec3(0.0f, 1.0f, 0.0f));
    return proj * view;
}

} // namespace

TEST_CASE("Frustum AABB intersection classifies inside, straddling, and all 6 outside sides",
          "[core][frustum]") {
    const glm::mat4 vp = makeTestViewProjection();
    const Frustum frustum = Frustum::fromViewProjection(vp);

    // Strictly inside centered at z = -25.
    const AABB insideBox{{-2.0f, -2.0f, -27.0f}, {2.0f, 2.0f, -23.0f}};
    REQUIRE(frustum.intersects(insideBox));
    REQUIRE(frustum.containsPoint(insideBox.center()));

    // Outside Near plane (behind camera / in front of near = 1.0).
    const AABB behindCamera{{-2.0f, -2.0f, 2.0f}, {2.0f, 2.0f, 8.0f}};
    REQUIRE_FALSE(frustum.intersects(behindCamera));

    // Outside Far plane (beyond z = -100).
    const AABB beyondFar{{-2.0f, -2.0f, -120.0f}, {2.0f, 2.0f, -105.0f}};
    REQUIRE_FALSE(frustum.intersects(beyondFar));

    // Outside Left and Right planes at z = -20 (half-width at z=-20 is ~20.5m).
    const AABB outsideLeft{{-40.0f, -2.0f, -22.0f}, {-25.0f, 2.0f, -18.0f}};
    const AABB outsideRight{{25.0f, -2.0f, -22.0f}, {40.0f, 2.0f, -18.0f}};
    REQUIRE_FALSE(frustum.intersects(outsideLeft));
    REQUIRE_FALSE(frustum.intersects(outsideRight));

    // Outside Bottom and Top planes at z = -20 (half-height at z=-20 is ~11.55m).
    const AABB outsideBottom{{-2.0f, -25.0f, -22.0f}, {2.0f, -15.0f, -18.0f}};
    const AABB outsideTop{{-2.0f, 15.0f, -22.0f}, {2.0f, 25.0f, -18.0f}};
    REQUIRE_FALSE(frustum.intersects(outsideBottom));
    REQUIRE_FALSE(frustum.intersects(outsideTop));

    // Straddling the Right frustum plane at z = -20 must return true.
    const AABB straddlingRight{{18.0f, -1.0f, -21.0f}, {28.0f, 1.0f, -19.0f}};
    REQUIRE(frustum.intersects(straddlingRight));
}

TEST_CASE("Frustum::computeCorners unprojects accurate near and far world bounds",
          "[core][frustum]") {
    const glm::mat4 vp = makeTestViewProjection();
    const auto corners = Frustum::computeCorners(glm::inverse(vp));

    // Near corners (indices 0..3) at z = -1.0; Far corners (indices 4..7) at z = -100.0.
    for (size_t i = 0; i < 4; ++i) {
        REQUIRE(corners[i].z == Catch::Approx(-1.0f).margin(1e-3f));
    }
    for (size_t i = 4; i < 8; ++i) {
        REQUIRE(corners[i].z == Catch::Approx(-100.0f).margin(1e-2f));
    }

    const float expectedFarHalfH = 100.0f * std::tan(glm::radians(30.0f));
    const float expectedFarHalfW = expectedFarHalfH * (16.0f / 9.0f);
    REQUIRE(std::abs(corners[6].y) == Catch::Approx(expectedFarHalfH).margin(1e-2f));
    REQUIRE(std::abs(corners[6].x) == Catch::Approx(expectedFarHalfW).margin(1e-2f));
}
