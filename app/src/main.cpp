#include "Camera.hpp"
#include "WorldRenderer.hpp"
#include "world_bubble/core/WorldConfig.hpp"

#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include <chrono>
#include <iostream>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    bool smokeTest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") {
            smokeTest = true;
        }
    }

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

    GLFWwindow* window = glfwCreateWindow(1280, 720, "world-bubble-lab", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create OpenGL 4.5 Core window\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    if (!GLAD_GL_VERSION_4_5) {
        std::cerr << "OpenGL 4.5 Core Profile not supported\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    world_bubble::core::WorldConfig config;
    world_bubble::app::WorldRenderer renderer;
    std::string err;
    if (!renderer.initialize(config, "world_data", &err)) {
        std::cerr << "Renderer initialization failed: " << err << "\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    world_bubble::app::Camera camera;
    camera.setPosition(config.worldCenter() + glm::vec3{0.0f, 52.0f, 0.0f});
    world_bubble::app::RenderSettings settings;

    int frame = 0;
    auto prevTime = std::chrono::steady_clock::now();
    world_bubble::app::RenderTelemetry lastTelemetry{};

    while (!glfwWindowShouldClose(window)) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;

        int fbW = 1280;
        int fbH = 720;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        if (fbW > 0 && fbH > 0) {
            glViewport(0, 0, fbW, fbH);
            camera.setAspectRatio(static_cast<float>(fbW) / static_cast<float>(fbH));
        }

        glClearColor(0.58f, 0.72f, 0.86f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        lastTelemetry = renderer.renderFrame(camera, settings, dt);
        glfwSwapBuffers(window);
        glfwPollEvents();

        if (smokeTest) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            if (++frame >= 15 && lastTelemetry.loadedChunks > 0) {
                break;
            }
            if (frame >= 60) {
                break;
            }
        }
    }

    const GLenum glErr = glGetError();
    if (smokeTest) {
        std::cout << "Smoke test rendered " << frame
                  << " frames | loadedChunks=" << lastTelemetry.loadedChunks
                  << " | visibleChunks=" << lastTelemetry.visibleChunks
                  << " | renderedTris=" << lastTelemetry.counts.renderedTriangles
                  << " | totalSaved=" << lastTelemetry.savings.totalSavedPct << "%\n";
    }

    renderer.destroy();
    glfwDestroyWindow(window);
    glfwTerminate();

    if (glErr != GL_NO_ERROR) {
        std::cerr << "OpenGL error detected: " << glErr << "\n";
        return 1;
    }
    return 0;
}
