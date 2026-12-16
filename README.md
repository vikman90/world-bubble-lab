# world-bubble-lab

[![Windows CI](https://github.com/vikman90/world-bubble-lab/actions/workflows/ci.yml/badge.svg)](https://github.com/vikman90/world-bubble-lab/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C.svg)](https://en.cppreference.com/w/cpp/20)
[![OpenGL](https://img.shields.io/badge/OpenGL-4.5%20Core-5586A4.svg)](https://www.khronos.org/opengl/)

A **C++20 / CMake / Windows OpenGL 4.5 Core Profile** graphics engineering sandbox demonstrating real-time open-world spatial streaming, culling, and LOD optimization techniques across a $10 \times 10\text{ km}$ procedural world partitioned into $64 \times 64\text{ m}$ chunks ($157 \times 157 = 24{,}649$ chunks).

| Player View & Telemetry HUD | Drone Camera (Frozen Frustum & Chunk AABBs) |
| :---: | :---: |
| ![Player View](docs/images/hero-hud.png) | ![Drone Camera](docs/images/drone-frustum.png) |
| *Procedural terrain, `meshoptimizer` LODs, FBO billboards, and live triangle-savings breakdown.* | *Top-down inspection of the frozen player frustum (cyan) and visible / frustum-culled / occluded chunk AABBs.* |

---

## Architecture Pipeline

```mermaid
flowchart LR
    Cam["Player / Drone Camera"] --> Stream["ChunkStreamer (Worker Thread)<br/>WorldGenerator + ChunkSerializer"]
    Stream -->|"Ready ChunkData"| Upload["WorldRenderer GPU Upload<br/>(VBO + DelayedLodState)"]
    Upload --> Frustum["6-Plane Frustum Culling<br/>(Gribb-Hartmann + AABB p-vertex)"]
    Frustum --> Sort["Front-to-Back Sort"]
    Sort --> Occlusion["Hardware Occlusion Queries<br/>(Non-blocking GL_ANY_SAMPLES_PASSED)"]
    Occlusion --> LOD["Dynamic LOD Selector<br/>(LOD0 / LOD1 / LOD2 / FBO Billboard)"]
    LOD --> Draw["OpenGL 4.5 Forward Pass + SkyDome"]
    Draw --> HUD["Dear ImGui Telemetry HUD (TAB)"]
```

---

## Key Features

- **Strict Target Separation**:
  - `world_bubble_core`: Pure C++20 static library (zero OpenGL/GLFW/GLAD/ImGui dependencies) containing procedural world generation (`FastNoiseLite`), binary chunk persistence (`nlohmann_json` + `chunk_X_Z.bin`), Gribb-Hartmann frustum math, delayed LOD state machines, and telescoping triangle-savings math.
  - `world_bubble_app`: OpenGL 4.5 Core executable using `GLFW`, `GLAD`, `Dear ImGui`, `tinyobjloader`, and `meshoptimizer`.
  - `world_bubble_tests`: `Catch2` v3 unit test suite registered with `CTest`.
- **Automatic `.obj` LOD Chain & Billboard Baking**: `ObjLoader` parses `.obj`/`.mtl` models with `tinyobjloader`, generates `LOD0` (100%), `LOD1` (~35%), and `LOD2` (~10%) meshes with `meshoptimizer`, and renders a 2D impostor texture into an offscreen FBO at startup.
- **Real-Time Telemetry & Controls**: Adjust the unified **Streaming Bubble Radius** (`2–78` chunks, where `78` loads the entire $10 \times 10\text{ km}$ world), toggle culling and LOD stages independently (`Frustum Culling`, `Occlusion Queries`, `Dynamic LOD`), inject artificial streaming or LOD popping delays, save/load chunks to `world_data/`, or switch to **Drone Camera (Top-Down View)** to freeze the player frustum and inspect the active bubble from above.

---

## Building on Windows

### Prerequisites

- **Visual Studio 2022 / Build Tools** with MSVC C++20 compiler, Windows SDK, CMake 3.24+, and Ninja (or MSBuild)
- Internet access on the first CMake configure step (`FetchContent` fetches `GLM`, `FastNoiseLite`, `nlohmann_json`, `Catch2`, `GLFW`, `GLAD`, `Dear ImGui`, `tinyobjloader`, and `meshoptimizer`)
- OpenGL 4.5-capable GPU driver

### Configure, Build, and Test

From a **Visual Studio Developer PowerShell** (or after running `vcvars64.bat`):

```powershell
# Configure (Ninja + MSVC Release)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build all targets
cmake --build build

# Run unit tests
ctest --test-dir build --output-on-failure

# Run headless-friendly OpenGL 4.5 smoke test
.\build\world_bubble_app.exe --smoke-test

# Launch interactive sandbox
.\build\world_bubble_app.exe
```

---

## Controls & HUD

| Input | Action |
|---|---|
| `W` / `A` / `S` / `D` | Move camera forward / left / backward / right |
| `Space` / `Left Ctrl` | Ascend / descend vertically |
| `Left Shift` | 3.2x movement speed boost |
| `Right Mouse Drag` | Rotate camera view |
| `TAB` | Show / hide Dear ImGui Telemetry HUD |
| `C` | Toggle **Drone Camera (Top-Down View)** (freezes player frustum) |
| `ESC` | Exit application |

### Interactive HUD Panels

- **Performance & Streaming**: FPS, frame time (ms) sparkline, loaded chunks (`loaded / 24,649`), visible/culled chunk counts, and worker queue depth.
- **Triangle Savings Telemetry**: Total world baseline (`LOD0`) vs rendered triangles, with world-relative progress bars for **Grid Streaming**, **Frustum Culling**, **Hardware Occlusion**, **Dynamic LOD**, and **Total Savings**.
- **World Persistence (`world_data/`)**: Seed input with **Generate World**, **Save World**, and **Load World** buttons.
- **Optimization Toggles & Sliders**: Live checkboxes for `Frustum Culling`, `Occlusion Queries` (CHC++ temporal cooldown & 64/frame cap), `Dynamic LOD`, `VSync (60 Hz Cap)`, `Show Chunk AABBs`, and `Color by LOD Level`, plus sliders for **Streaming Bubble Radius** (`2–78` chunks; `78 = Full World` with dynamic view-distance & fog scaling), streaming delay (`0–500 ms`), LOD distance scale (`0.25x–2.50x`), and LOD popping delay (`0–2000 ms`).

---

## Exporting `.obj` Models from SketchUp

`ObjLoader` supports standard Wavefront `.obj` + `.mtl` exports produced by SketchUp (and includes two starter models in `assets/models/`: `building.obj` and `tree.obj`):

1. Model in **meters**, oriented **Y-up** (if SketchUp exports Z-up, enable axis swap / Y-up in export options).
2. In SketchUp: **File -> Export -> 3D Model...** and choose **OBJ File (`*.obj`)**.
3. Enable **Triangulate all faces**, **Export two-sided faces** (optional), and **Export texture maps / materials** (`*.mtl`).
4. Place your `.obj` and `.mtl` files inside `assets/models/` (replacing `building.obj` or `tree.obj`, or wiring an additional `ObjLoader::loadModel(...)` call in `WorldRenderer::initialize`).
5. On load, `ObjLoader` automatically centers the model on `X/Z`, grounds `min.y` to `0.0`, generates face normals if omitted, optimizes vertex caches, simplifies `LOD1` (~35%) and `LOD2` (~10%), and bakes the 256×256 FBO billboard impostor.

---

## Technical Documentation

- [Architecture & Threading Pipeline](docs/architecture.md)
- [Binary Chunk & World Metadata Format](docs/chunk-format.md)
- [Culling, LOD & Triangle-Savings Math](docs/optimization-math.md)

---

## License

Released under the [MIT License](LICENSE).
