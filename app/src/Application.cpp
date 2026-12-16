#include "Application.hpp"

#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

namespace world_bubble::app {

Application::~Application() {
    shutdown();
}

void Application::shutdown() noexcept {
    hud_.destroy();
    renderer_.destroy();
    if (window_ != nullptr) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
    }
    glfwTerminate();
}

void Application::processInput(float deltaSeconds) {
    if (glfwGetKey(window_, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
    }

    const bool tabDown = glfwGetKey(window_, GLFW_KEY_TAB) == GLFW_PRESS;
    if (tabDown && !prevTabDown_) {
        hud_.toggleVisible();
    }
    prevTabDown_ = tabDown;

    const bool droneKeyDown = glfwGetKey(window_, GLFW_KEY_C) == GLFW_PRESS;
    if (droneKeyDown && !prevDroneKeyDown_ && !hud_.wantsKeyboard()) {
        camera_.setDroneMode(!camera_.isDroneMode());
    }
    prevDroneKeyDown_ = droneKeyDown;

    double mouseX = 0.0;
    double mouseY = 0.0;
    glfwGetCursorPos(window_, &mouseX, &mouseY);
    if (firstMouse_) {
        lastMouseX_ = mouseX;
        lastMouseY_ = mouseY;
        firstMouse_ = false;
    }
    const float deltaMouseX = static_cast<float>(mouseX - lastMouseX_);
    const float deltaMouseY = static_cast<float>(mouseY - lastMouseY_);
    lastMouseX_ = mouseX;
    lastMouseY_ = mouseY;

    const bool lookActive =
        !hud_.wantsMouse() && glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;

    const bool moveEnabled = !hud_.wantsKeyboard();
    const bool forward = moveEnabled && glfwGetKey(window_, GLFW_KEY_W) == GLFW_PRESS;
    const bool backward = moveEnabled && glfwGetKey(window_, GLFW_KEY_S) == GLFW_PRESS;
    const bool left = moveEnabled && glfwGetKey(window_, GLFW_KEY_A) == GLFW_PRESS;
    const bool right = moveEnabled && glfwGetKey(window_, GLFW_KEY_D) == GLFW_PRESS;
    const bool up = moveEnabled && glfwGetKey(window_, GLFW_KEY_SPACE) == GLFW_PRESS;
    const bool down = moveEnabled && glfwGetKey(window_, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    const bool fast = moveEnabled && glfwGetKey(window_, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;

    camera_.updateMovement(deltaSeconds, forward, backward, left, right, up, down, fast,
                           deltaMouseX, deltaMouseY, lookActive);
}

int Application::run(bool smokeTest) {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (smokeTest) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    }

    window_ =
        glfwCreateWindow(1440, 900, "world-bubble-lab | OpenGL 4.5 Sandbox", nullptr, nullptr);
    if (!window_) {
        std::cerr << "Failed to create OpenGL 4.5 Core window\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window_);
    appliedVSync_ = settings_.enableVSync;
    glfwSwapInterval(appliedVSync_ ? 1 : 0);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "Failed to initialize GLAD\n";
        shutdown();
        return 1;
    }

    if (!GLAD_GL_VERSION_4_5) {
        std::cerr << "OpenGL 4.5 Core Profile not supported on this GPU/driver\n";
        shutdown();
        return 1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    std::string err;
    if (!renderer_.initialize(config_, worldDir_, &err)) {
        std::cerr << "Renderer initialization failed: " << err << "\n";
        shutdown();
        return 1;
    }

    if (!hud_.initialize(window_)) {
        std::cerr << "Failed to initialize Dear ImGui HUD\n";
        shutdown();
        return 1;
    }

    camera_.setPosition(config_.worldCenter() + glm::vec3{0.0f, 52.0f, 0.0f});

    HudActions actions;
    actions.onGenerateWorld = [&](uint32_t seed) {
        settings_.worldSeed = static_cast<int>(seed);
        renderer_.regenerateWorld(seed);
        hud_.setStatusMessage("Generated new world (seed " + std::to_string(seed) + ")");
    };
    actions.onSaveWorld = [&]() {
        std::string saveErr;
        if (renderer_.saveWorld(worldDir_, &saveErr)) {
            hud_.setStatusMessage("World saved to world_data/");
        } else {
            hud_.setStatusMessage("Save failed: " + saveErr);
        }
    };
    actions.onLoadWorld = [&]() {
        uint32_t loadedSeed = 0;
        std::string loadErr;
        if (renderer_.loadWorld(worldDir_, loadedSeed, &loadErr)) {
            settings_.worldSeed = static_cast<int>(loadedSeed);
            hud_.setStatusMessage("World loaded (seed " + std::to_string(loadedSeed) + ")");
        } else {
            hud_.setStatusMessage("Load failed: " + loadErr);
        }
    };
    actions.onToggleDroneMode = [&](bool enabled) { camera_.setDroneMode(enabled); };

    int frame = 0;
    auto prevTime = std::chrono::steady_clock::now();
    RenderTelemetry lastTelemetry{};

    while (!glfwWindowShouldClose(window_)) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::min(0.1f, std::chrono::duration<float>(now - prevTime).count());
        prevTime = now;

        glfwPollEvents();
        processInput(dt);

        if (settings_.enableVSync != appliedVSync_) {
            appliedVSync_ = settings_.enableVSync;
            glfwSwapInterval(appliedVSync_ ? 1 : 0);
        }

        int fbW = 1440;
        int fbH = 900;
        glfwGetFramebufferSize(window_, &fbW, &fbH);
        if (fbW > 0 && fbH > 0) {
            glViewport(0, 0, fbW, fbH);
            camera_.setAspectRatio(static_cast<float>(fbW) / static_cast<float>(fbH));
        }

        glClearColor(0.58f, 0.72f, 0.86f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const float bubbleMeters =
            settings_.isFullWorld()
                ? (config_.worldSizeMeters * 1.15f)
                : (static_cast<float>(settings_.bubbleRadiusChunks) * config_.chunkSizeMeters +
                   200.0f);
        camera_.farPlane = std::clamp(bubbleMeters * 1.15f, 950.0f, 14000.0f);
        camera_.nearPlane = camera_.farPlane > 3000.0f ? 1.0f : 0.5f;

        lastTelemetry = renderer_.renderFrame(camera_, settings_, dt);

        bool droneMode = camera_.isDroneMode();
        hud_.beginFrame();
        hud_.draw(lastTelemetry, settings_, droneMode, dt, actions);
        hud_.endFrame();

        glfwSwapBuffers(window_);

        if (smokeTest) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            ++frame;
            if (frame == 15) {
                if (lastTelemetry.loadedChunks == 0) {
                    std::cerr << "Smoke test failed: no chunks streamed in phase 1\n";
                    shutdown();
                    return 1;
                }
                // Phase 2: expand bubble to Full World (78 chunks) and move +3 chunks on X
                settings_.bubbleRadiusChunks = RenderSettings::kMaxBubbleRadius;
                camera_.setPosition(camera_.playerPosition() + glm::vec3{192.0f, 0.0f, 0.0f});
            } else if (frame == 30) {
                if (lastTelemetry.loadedChunks <= 121) {
                    std::cerr << "Smoke test failed: Full World mode did not expand beyond 121 "
                                 "chunks (loaded="
                              << lastTelemetry.loadedChunks << ")\n";
                    shutdown();
                    return 1;
                }
                // Phase 3: shrink bubble back to radius 5 and move +4 chunks on X
                settings_.bubbleRadiusChunks = 5;
                camera_.setPosition(camera_.playerPosition() + glm::vec3{256.0f, 0.0f, 0.0f});
            } else if (frame >= 55) {
                if (lastTelemetry.loadedChunks == 0 || lastTelemetry.loadedChunks > 169 ||
                    lastTelemetry.pendingStreamChunks > 200) {
                    std::cerr << "Smoke test failed: bubble shrink recovery anomaly (loaded="
                              << lastTelemetry.loadedChunks
                              << ", pending=" << lastTelemetry.pendingStreamChunks << ")\n";
                    shutdown();
                    return 1;
                }
                break;
            }
        }
    }

    const GLenum glErr = glGetError();
    if (smokeTest) {
        std::cout << "Smoke test OK | OpenGL=" << glGetString(GL_VERSION) << " | frames=" << frame
                  << " | loadedChunks=" << lastTelemetry.loadedChunks
                  << " | visibleChunks=" << lastTelemetry.visibleChunks
                  << " | renderedTris=" << lastTelemetry.counts.renderedTriangles
                  << " | totalSaved=" << lastTelemetry.savings.totalSavedPct << "%\n";
    }

    shutdown();
    if (glErr != GL_NO_ERROR) {
        std::cerr << "OpenGL error detected: " << glErr << "\n";
        return 1;
    }
    return 0;
}

} // namespace world_bubble::app
