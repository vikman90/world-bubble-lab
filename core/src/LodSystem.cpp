#include "world_bubble/core/LodSystem.hpp"

#include <algorithm>

namespace world_bubble::core {

LodLevel selectLod(float distanceMeters, const LodThresholds& thresholds,
                   std::optional<LodLevel> currentLod) noexcept {
    const float d = std::max(0.0f, distanceMeters);
    const float h = std::max(0.0f, thresholds.hysteresis);

    if (!currentLod.has_value()) {
        if (d <= thresholds.lod0MaxDist) {
            return LodLevel::Lod0;
        }
        if (d <= thresholds.lod1MaxDist) {
            return LodLevel::Lod1;
        }
        if (d <= thresholds.lod2MaxDist) {
            return LodLevel::Lod2;
        }
        return LodLevel::Billboard;
    }

    switch (*currentLod) {
    case LodLevel::Lod0:
        if (d <= thresholds.lod0MaxDist + h) {
            return LodLevel::Lod0;
        }
        return selectLod(d, thresholds, std::nullopt);
    case LodLevel::Lod1:
        if (d < thresholds.lod0MaxDist - h) {
            return LodLevel::Lod0;
        }
        if (d <= thresholds.lod1MaxDist + h) {
            return LodLevel::Lod1;
        }
        return selectLod(d, thresholds, std::nullopt);
    case LodLevel::Lod2:
        if (d < thresholds.lod1MaxDist - h) {
            return selectLod(d, thresholds, std::nullopt);
        }
        if (d <= thresholds.lod2MaxDist + h) {
            return LodLevel::Lod2;
        }
        return LodLevel::Billboard;
    case LodLevel::Billboard:
        if (d < thresholds.lod2MaxDist - h) {
            return selectLod(d, thresholds, std::nullopt);
        }
        return LodLevel::Billboard;
    }

    return LodLevel::Lod0;
}

LodLevel DelayedLodState::update(LodLevel desiredLod, float deltaSeconds,
                                 float poppingDelaySeconds) noexcept {
    if (poppingDelaySeconds <= 0.0f) {
        activeLod = desiredLod;
        pendingLod = desiredLod;
        pendingTimerSeconds = 0.0f;
        return activeLod;
    }

    if (desiredLod == activeLod) {
        pendingLod = activeLod;
        pendingTimerSeconds = 0.0f;
        return activeLod;
    }

    if (desiredLod != pendingLod) {
        pendingLod = desiredLod;
        pendingTimerSeconds = 0.0f;
    }

    pendingTimerSeconds += std::max(0.0f, deltaSeconds);
    if (pendingTimerSeconds >= poppingDelaySeconds) {
        activeLod = pendingLod;
        pendingTimerSeconds = 0.0f;
    }
    return activeLod;
}

void DelayedLodState::reset(LodLevel level) noexcept {
    activeLod = level;
    pendingLod = level;
    pendingTimerSeconds = 0.0f;
}

} // namespace world_bubble::core
