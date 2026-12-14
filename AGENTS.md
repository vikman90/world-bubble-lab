# Agent & Engineering Guidelines (`world-bubble-lab`)

## Project Overview

`world-bubble-lab` is a C++20 / CMake / Windows OpenGL 4.5 Core Profile graphics engineering sandbox demonstrating real-time open-world spatial streaming, culling, and LOD optimization techniques across a $10 \times 10\text{ km}$ procedural world partitioned into $64 \times 64\text{ m}$ chunks.

## Architecture & Target Separation

Code MUST remain strictly separated into two CMake targets:

1. **`world_bubble_core` (`STATIC` library)**
   - Location: `core/include/world_bubble/core/` and `core/src/`
   - Dependencies: C++20 STL, `GLM`, `FastNoiseLite`, `nlohmann_json`
   - **Strict Rule:** `world_bubble_core` MUST NOT include or link against OpenGL, GLAD, GLFW, Dear ImGui, `tinyobjloader`, or `meshoptimizer`. It contains pure spatial math (Gribb-Hartmann frustum extraction, AABB intersection), procedural world generation, binary chunk serialization (`world_meta.json` + `chunks/chunk_X_Z.bin`), LOD state selection, and triangle-savings telemetry math.

2. **`world_bubble_app` (Executable)**
   - Location: `app/src/`, shaders in `assets/shaders/`, models in `assets/models/`
   - Dependencies: `world_bubble_core`, `GLFW`, `GLAD` (OpenGL 4.5+ Core), `Dear ImGui`, `tinyobjloader`, `meshoptimizer`
   - Responsibilities: Window/context management, `.obj` asset loading & simplification, FBO billboard baking, async chunk streaming worker, non-blocking `GL_ANY_SAMPLES_PASSED` hardware occlusion queries, procedural sky-dome, Drone Camera mode, and Dear ImGui telemetry HUD.

3. **`world_bubble_tests` (Unit Test Executable)**
   - Location: `tests/`
   - Dependencies: `world_bubble_core`, `Catch2::Catch2WithMain`
   - Registered with `CTest` via `catch_discover_tests`.

## Code Style & Compiler Standards

- **Standard:** C++20 (`CMAKE_CXX_STANDARD 20`, extensions disabled).
- **Warnings:** `/W4 /permissive-` on MSVC; `-Wall -Wextra -Wpedantic` on GCC/Clang.
- **Formatting:** Enforced via `.clang-format` (LLVM base, 4-space indentation, 100-column limit, C++20 standard, case-sensitive sorted includes).

## Git & Commit Policy

- Use **Conventional Commits** (`chore:`, `build:`, `feat:`, `test:`, `ci:`, `docs:`) with concise English commit messages.
- Work incrementally by phase. Never advance to the next phase until the current phase compiles cleanly, passes `ctest --output-on-failure`, passes `clang-format --dry-run --Werror` (for C++ files), and is recorded in atomic commits.
- Never commit build artifacts (`build/`), IDE state (`.vs/`, `.vscode/`), or runtime world storage (`world_data/`).

## Build, Test & Format Commands (Windows)

Run from a Visual Studio Developer / `vcvars64.bat` environment (or ensure `cmake`, `ninja`, `cl`, and `clang-format` are on `PATH`):

```powershell
# Configure (Ninja + MSVC Release)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build all targets
cmake --build build

# Run unit tests
ctest --test-dir build --output-on-failure

# Run OpenGL smoke test
.\build\world_bubble_app.exe --smoke-test

# Verify formatting
clang-format --dry-run --Werror (Get-ChildItem core, app, tests -Recurse -Include *.hpp,*.cpp)
```
