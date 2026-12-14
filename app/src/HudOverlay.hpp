#pragma once

#include "WorldRenderer.hpp"

#include <array>
#include <functional>
#include <string>

struct GLFWwindow;

namespace world_bubble::app {

/// Callbacks invoked by interactive HUD buttons for world persistence and camera mode.
struct HudActions {
    std::function<void(uint32_t seed)> onGenerateWorld;
    std::function<void()> onSaveWorld;
    std::function<void()> onLoadWorld;
    std::function<void(bool droneEnabled)> onToggleDroneMode;
};

/// Dear ImGui telemetry and interactive optimization control panel (toggled via TAB).
class HudOverlay {
public:
    HudOverlay() = default;
    ~HudOverlay();

    HudOverlay(const HudOverlay&) = delete;
    HudOverlay& operator=(const HudOverlay&) = delete;

    [[nodiscard]] bool initialize(GLFWwindow* window);
    void destroy() noexcept;

    void setVisible(bool visible) noexcept { visible_ = visible; }
    [[nodiscard]] bool isVisible() const noexcept { return visible_; }
    void toggleVisible() noexcept { visible_ = !visible_; }

    void setStatusMessage(std::string msg);

    void beginFrame() noexcept;
    void draw(const RenderTelemetry& telemetry, RenderSettings& settings, bool& droneMode,
              float deltaSeconds, const HudActions& actions);
    void endFrame() noexcept;

    [[nodiscard]] bool wantsKeyboard() const noexcept;
    [[nodiscard]] bool wantsMouse() const noexcept;

private:
    bool initialized_ = false;
    bool visible_ = true;
    std::array<float, 120> frameTimeHistory_{};
    size_t historyOffset_ = 0;
    std::string statusMessage_;
};

} // namespace world_bubble::app
