cmake_minimum_required(VERSION 3.24)

# Allow older FetchContent subprojects to configure cleanly on CMake 4.x
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)

project(
    world-bubble-lab
    VERSION 0.1.0
    DESCRIPTION "C++20 OpenGL 4.5 open-world streaming, culling, and LOD optimization sandbox"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

option(WORLD_BUBBLE_BUILD_APP "Build OpenGL 4.5 application executable" ON)
option(WORLD_BUBBLE_BUILD_TESTS "Build Catch2 unit tests" ON)

include(FetchContent)

# -----------------------------------------------------------------------------
# Third-party dependencies via FetchContent
# -----------------------------------------------------------------------------

# 1. GLM (core math)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
    GIT_SHALLOW TRUE
)

# 2. FastNoiseLite (procedural terrain/biome noise, header-only)
FetchContent_Declare(
    FastNoiseLite
    GIT_REPOSITORY https://github.com/Auburn/FastNoiseLite.git
    GIT_TAG v1.1.1
    GIT_SHALLOW TRUE
)

# 3. nlohmann_json (world_meta.json serialization)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)

# 4. Catch2 v3 (unit testing)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.8.1
    GIT_SHALLOW TRUE
)

# 5. GLFW (window & input)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# 6. GLAD (pre-generated OpenGL 4.6 Core loader, Python-free)
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/rtryan98/glad.git
    GIT_TAG c4595e55f68fc0c4216f8c57c91bacd55f193953
    GIT_SHALLOW TRUE
)

# 7. Dear ImGui (HUD overlay)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.8
    GIT_SHALLOW TRUE
)

# 8. tinyobjloader (.obj / .mtl parser)
set(TINYOBJLOADER_BUILD_TEST_EXTRAS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    tinyobjloader
    GIT_REPOSITORY https://github.com/syoyo/tinyobjloader.git
    GIT_TAG v2.0.0rc13
    GIT_SHALLOW TRUE
)

# 9. meshoptimizer (LOD mesh simplification & vertex cache optimization)
set(MESHOPT_BUILD_DEMO OFF CACHE BOOL "" FORCE)
set(MESHOPT_BUILD_GLTFPACK OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    meshoptimizer
    GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git
    GIT_TAG v0.22
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(
    glm
    FastNoiseLite
    nlohmann_json
    Catch2
    glfw
    glad
    imgui
    tinyobjloader
    meshoptimizer
)

# Wrap FastNoiseLite header-only C++ interface if no target was created
if(NOT TARGET FastNoiseLite)
    add_library(FastNoiseLite INTERFACE)
    target_include_directories(FastNoiseLite INTERFACE "${fastnoiselite_SOURCE_DIR}/Cpp")
endif()

# Wrap Dear ImGui static library with GLFW + OpenGL3 backends
if(NOT TARGET imgui)
    add_library(imgui STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp"
    )
    target_include_directories(imgui PUBLIC
        "${imgui_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}/backends"
    )
    target_link_libraries(imgui PUBLIC glfw glad)
endif()

# Helper function for strict project warnings (applied only to our own targets)
function(world_bubble_set_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive- /Zc:__cplusplus)
        target_compile_definitions(${target_name} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

# -----------------------------------------------------------------------------
# Target 1: world_bubble_core (decoupled C++20 static library, zero GL/GLFW deps)
# -----------------------------------------------------------------------------
add_library(world_bubble_core STATIC
    core/src/WorldGenerator.cpp
    core/src/ChunkSerializer.cpp
    core/src/Frustum.cpp
    core/src/LodSystem.cpp
    core/src/Metrics.cpp
)

target_include_directories(world_bubble_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
)

target_link_libraries(world_bubble_core
    PUBLIC
        glm::glm
    PRIVATE
        FastNoiseLite
        nlohmann_json::nlohmann_json
)

target_compile_features(world_bubble_core PUBLIC cxx_std_20)
world_bubble_set_warnings(world_bubble_core)

# -----------------------------------------------------------------------------
# Target 2: world_bubble_tests (Catch2 unit tests + CTest)
# -----------------------------------------------------------------------------
if(WORLD_BUBBLE_BUILD_TESTS)
    include(CTest)
    list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    include(Catch)

    add_executable(world_bubble_tests
        tests/test_chunk_serialization.cpp
        tests/test_frustum_culling.cpp
        tests/test_lod_and_metrics.cpp
    )

    target_link_libraries(world_bubble_tests
        PRIVATE
            world_bubble_core
            Catch2::Catch2WithMain
    )

    world_bubble_set_warnings(world_bubble_tests)
    catch_discover_tests(world_bubble_tests)
endif()

# -----------------------------------------------------------------------------
# Target 3: world_bubble_app (OpenGL 4.5 Core executable)
# -----------------------------------------------------------------------------
if(WORLD_BUBBLE_BUILD_APP AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app/src/main.cpp")
    file(GLOB_RECURSE WORLD_BUBBLE_APP_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/app/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/app/src/*.hpp"
    )

    add_executable(world_bubble_app ${WORLD_BUBBLE_APP_SOURCES})

    target_include_directories(world_bubble_app
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/app/src"
    )

    target_link_libraries(world_bubble_app
        PRIVATE
            world_bubble_core
            glfw
            glad
            imgui
            tinyobjloader
            meshoptimizer
    )

    if(WIN32)
        target_link_libraries(world_bubble_app PRIVATE opengl32)
        set_target_properties(world_bubble_app PROPERTIES WIN32_EXECUTABLE TRUE)
        if(MSVC)
            target_link_options(world_bubble_app PRIVATE /ENTRY:mainCRTStartup)
        endif()
    endif()

    target_compile_definitions(world_bubble_app
        PRIVATE
            WORLD_BUBBLE_SOURCE_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    )

    world_bubble_set_warnings(world_bubble_app)

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_custom_command(TARGET world_bubble_app POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                "$<TARGET_FILE_DIR:world_bubble_app>/assets"
            COMMENT "Copying assets directory next to world_bubble_app"
        )
    endif()
endif()
