#pragma once

#include "Camera.hpp"
#include "HudOverlay.hpp"
#include "WorldRenderer.hpp"
#include "world_bubble/core/WorldConfig.hpp"

#include <filesystem>

struct GLFWwindow;

namespace world_bubble::app {

/// Top-level application lifecycle owning GLFW, OpenGL 4.5 context, renderer, and ImGui HUD.
class Application {
public:
    Application() = default;
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    [[nodiscard]] int run(bool smokeTest);

private:
    void processInput(float deltaSeconds);
    void shutdown() noexcept;

    GLFWwindow* window_ = nullptr;
    core::WorldConfig config_{};
    std::filesystem::path worldDir_{"world_data"};
    Camera camera_{};
    WorldRenderer renderer_{};
    HudOverlay hud_{};
    RenderSettings settings_{};

    bool prevTabDown_ = false;
    bool prevDroneKeyDown_ = false;
    bool appliedVSync_ = true;
    bool firstMouse_ = true;
    double lastMouseX_ = 0.0;
    double lastMouseY_ = 0.0;
};

} // namespace world_bubble::app
