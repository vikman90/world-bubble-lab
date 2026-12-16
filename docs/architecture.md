# Architecture & Data Flow

`world-bubble-lab` enforces strict separation between headless spatial simulation/math (`world_bubble_core`) and OpenGL 4.5 GPU rendering (`world_bubble_app`).

## CMake Targets

| Target | Type | Dependencies | Responsibility |
|---|---|---|---|
| `world_bubble_core` | Static Library | C++20 STL, `GLM`, `FastNoiseLite`, `nlohmann_json` | World config, procedural terrain/biomes, binary chunk serialization, Gribb-Hartmann frustum culling, delayed LOD state machine, triangle-savings math |
| `world_bubble_app` | Executable | `world_bubble_core`, `GLFW`, `GLAD`, `Dear ImGui`, `tinyobjloader`, `meshoptimizer` | Window/GL 4.5 context, `.obj` loading & simplification, FBO billboard baking, async streaming, non-blocking occlusion queries, sky-dome, Drone Camera, HUD |
| `world_bubble_tests` | Executable | `world_bubble_core`, `Catch2::Catch2WithMain` | Automated unit tests registered with `CTest` |

---

## Threading & Frame Execution Flow

```mermaid
sequenceDiagram
    participant Main as Main Thread (OpenGL 4.5)
    participant Worker as ChunkStreamer Worker Thread
    participant GPU as GPU (OpenGL 4.5)

    Main->>Worker: updateBubble(playerChunk, radius, loadedSet)
    Note over Worker: Pops closest missing ChunkCoord<br/>Optional artificial streamDelayMs<br/>Loads chunk_X_Z.bin or runs WorldGenerator
    Worker-->>Main: push to readyQueue_ (mutex)

    Main->>Main: consumeReadyChunks(max 6 / frame)
    Main->>GPU: uploadChunkToGpu (VAO + VBO)
    Main->>GPU: pollResult(GL_QUERY_RESULT_AVAILABLE) from previous frame
    Main->>Main: Frustum::intersects(chunkAABB) + front-to-back sort
    Main->>GPU: Render Terrain (LOD0..3) + Props (LOD0..2) + Billboards
    Main->>GPU: Render SkyDome (depth GL_LEQUAL)
    Main->>GPU: beginProxyPass -> glBeginQuery(GL_ANY_SAMPLES_PASSED) -> endProxyPass
    Main->>GPU: Render Debug Wireframes & Dear ImGui HUD
```

---

## Key Design Decisions

### 1. Asynchronous Chunk Streaming (`ChunkStreamer`)
- Terrain synthesis (`FastNoiseLite` multi-octave simplex + ridged noise) and disk deserialization (`ChunkSerializer::loadChunk`) run off the render thread inside `ChunkStreamer::workerLoop()`.
- `WorldRenderer::renderFrame()` bounds GPU uploads to **16 chunks per frame**, refreshes the streaming queue only when the player chunk, bubble radius, or world revision changes, and adds a `+1` chunk hysteresis ring before unloading chunks (`unloadMargin = effectiveRadius + 1`, disabled when radius is set to `78 = Full World`), preventing frame-time spikes or thrashing along chunk borders.
- An **epoch counter** (`std::atomic<uint64_t> epoch_`) invalidates in-flight jobs cleanly when the user clicks **Generate World** or **Load World**.

### 2. Non-Blocking Hardware Occlusion Queries (`OcclusionSystem` — CHC++ Style)
- Issuing a `GL_ANY_SAMPLES_PASSED` query and reading `GL_QUERY_RESULT` in the same frame stalls the CPU until the GPU finishes rasterizing.
- Instead, `OcclusionSystem` checks `GL_QUERY_RESULT_AVAILABLE` at the start of each frame:
  - If available, it reads the previous frame's result (`anySamples == GL_FALSE` marks the chunk occluded).
  - If not yet available, it keeps the previous visibility state with zero CPU-GPU stall.
- To avoid GPU pipeline-barrier overhead at large bubble radii, `WorldRenderer` applies **CHC++-style temporal coherence and cost-aware budgeting**:
  - **Temporal Cooldown**: Visible chunks wait **6–11 staggered frames** (`6 + chunkSeed % 6`) before re-querying; occluded chunks are re-tested after `1` frame so newly revealed terrain appears promptly.
  - **Cost-Aware Filtering**: Chunks near the camera (`< 96 m` or containing `playerPos`) and distant cheap `Billboard` chunks (`dist > lod2MaxDist` when Dynamic LOD is active) skip occlusion queries altogether.
  - **Per-Frame Budget**: At most **64** occlusion queries are issued per frame (prioritizing previously occluded and closest chunks).
- Proxy AABBs are drawn after the main terrain/prop depth pass with `glColorMask(GL_FALSE, ...)` and `glDepthMask(GL_FALSE)`.

### 3. Drone Camera Mode (`Camera::setDroneMode`)
- Activating **Drone Camera (Top-Down View)** snapshots `frozenPlayerViewProj_` and elevates the active viewport above the player's position.
- Streaming, frustum culling, occlusion proxy queries, and LOD selection continue evaluating against the **frozen player pose**, while `DebugRenderer` draws the 12 edges of the frozen frustum cone (`Frustum::computeCorners(inverse(playerVp))`) and color-coded chunk AABBs:
  - **Green**: Visible chunks
  - **Red**: Culled by 6-plane frustum check
  - **Orange**: Culled by hardware occlusion query
