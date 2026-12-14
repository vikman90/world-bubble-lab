#pragma once

#include <cstdint>
#include <optional>

namespace world_bubble::core {

/// Discrete detail levels shared across terrain grids and .obj props.
enum class LodLevel : uint8_t { Lod0 = 0, Lod1 = 1, Lod2 = 2, Billboard = 3 };

/// Distance thresholds (in meters) and hysteresis band controlling LOD selection.
struct LodThresholds {
    float lod0MaxDist = 90.0f;
    float lod1MaxDist = 190.0f;
    float lod2MaxDist = 340.0f;
    float hysteresis = 8.0f;

    /// Returns a scaled copy of thresholds for interactive HUD distance tuning.
    [[nodiscard]] constexpr LodThresholds scaled(float factor) const noexcept {
        const float clamped = factor < 0.1f ? 0.1f : factor;
        return LodThresholds{
            lod0MaxDist * clamped,
            lod1MaxDist * clamped,
            lod2MaxDist * clamped,
            hysteresis * clamped,
        };
    }
};

/// Selects the desired LOD level given Euclidean camera distance and optional hysteresis state.
[[nodiscard]] LodLevel selectLod(float distanceMeters, const LodThresholds& thresholds,
                                 std::optional<LodLevel> currentLod = std::nullopt) noexcept;

/// State machine that delays LOD transitions to simulate or inspect popping artifacts.
struct DelayedLodState {
    LodLevel activeLod = LodLevel::Lod0;
    LodLevel pendingLod = LodLevel::Lod0;
    float pendingTimerSeconds = 0.0f;

    /// Advances the timer and returns the LOD level that should be rendered this frame.
    LodLevel update(LodLevel desiredLod, float deltaSeconds, float poppingDelaySeconds) noexcept;

    /// Immediately resets both active and pending LOD to the specified tier.
    void reset(LodLevel level = LodLevel::Lod0) noexcept;
};

} // namespace world_bubble::core
