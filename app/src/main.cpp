#include "ObjLoader.hpp"
#include "Shader.hpp"

#include <GLFW/glfw3.h>
#include <glad/glad.h>

#include <iostream>
#include <string>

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

    world_bubble::app::Shader propShader;
    std::string err;
    if (!propShader.loadFromFiles(world_bubble::app::resolveAssetPath("shaders/prop.vert"),
                                  world_bubble::app::resolveAssetPath("shaders/prop.frag"), &err)) {
        std::cerr << err << "\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    auto building = world_bubble::app::ObjLoader::loadModel(
        world_bubble::app::resolveAssetPath("models/building.obj"), propShader,
        glm::vec3(0.8f, 0.78f, 0.72f), &err);
    if (!building) {
        std::cerr << "Building load failed: " << err << "\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    auto tree = world_bubble::app::ObjLoader::loadModel(
        world_bubble::app::resolveAssetPath("models/tree.obj"), propShader,
        glm::vec3(0.22f, 0.52f, 0.22f), &err);
    if (!tree) {
        std::cerr << "Tree load failed: " << err << "\n";
        building->destroy();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    std::cout << "GL Renderer: " << glGetString(GL_RENDERER) << "\n";
    std::cout << "building.obj tris -> LOD0: " << building->lods[0].triangleCount()
              << ", LOD1: " << building->lods[1].triangleCount()
              << ", LOD2: " << building->lods[2].triangleCount()
              << ", Billboard: " << building->trianglesForLod(3) << "\n";
    std::cout << "tree.obj tris     -> LOD0: " << tree->lods[0].triangleCount()
              << ", LOD1: " << tree->lods[1].triangleCount()
              << ", LOD2: " << tree->lods[2].triangleCount()
              << ", Billboard: " << tree->trianglesForLod(3) << "\n";

    const GLenum glErr = glGetError();
    building->destroy();
    tree->destroy();
    glfwDestroyWindow(window);
    glfwTerminate();

    if (glErr != GL_NO_ERROR) {
        std::cerr << "OpenGL error detected: " << glErr << "\n";
        return 1;
    }
    return 0;
}
