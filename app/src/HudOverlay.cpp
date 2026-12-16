#include "HudOverlay.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cstdio>
#include <string>

namespace world_bubble::app {

namespace {

std::string formatCount(uint64_t value) {
    std::string raw = std::to_string(value);
    std::string out;
    out.reserve(raw.size() + raw.size() / 3);
    int group = 0;
    for (auto it = raw.rbegin(); it != raw.rend(); ++it) {
        if (group > 0 && group % 3 == 0) {
            out.push_back(',');
        }
        out.push_back(*it);
        ++group;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

void drawSavingsBar(const char* label, double pct, uint64_t savedTris, const ImVec4& color) {
    const float fraction = static_cast<float>(std::clamp(pct / 100.0, 0.0, 1.0));
    char overlay[96];
    std::snprintf(overlay, sizeof(overlay), "%.2f%%  (-%s tris)", pct,
                  formatCount(savedTris).c_str());

    ImGui::TextUnformatted(label);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, color);
    ImGui::ProgressBar(fraction, ImVec2(-1.0f, 18.0f), overlay);
    ImGui::PopStyleColor();
}

} // namespace

HudOverlay::~HudOverlay() {
    destroy();
}

bool HudOverlay::initialize(GLFWwindow* window) {
    if (initialized_) {
        return true;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.08f, 0.10f, 0.13f, 0.88f);

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) {
        return false;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 450")) {
        ImGui_ImplGlfw_Shutdown();
        return false;
    }

    initialized_ = true;
    return true;
}

void HudOverlay::destroy() noexcept {
    if (!initialized_) {
        return;
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    initialized_ = false;
}

void HudOverlay::setStatusMessage(std::string msg) {
    statusMessage_ = std::move(msg);
}

void HudOverlay::beginFrame() noexcept {
    if (!initialized_) {
        return;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void HudOverlay::draw(const RenderTelemetry& telemetry, RenderSettings& settings, bool& droneMode,
                      float deltaSeconds, const HudActions& actions) {
    if (!initialized_) {
        return;
    }

    const float ms = std::max(0.001f, deltaSeconds * 1000.0f);
    frameTimeHistory_[historyOffset_] = ms;
    historyOffset_ = (historyOffset_ + 1) % frameTimeHistory_.size();

    if (!visible_) {
        ImGui::SetNextWindowPos(ImVec2(14.0f, 14.0f), ImGuiCond_Always);
        ImGui::Begin("##HudHint", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                         ImGuiWindowFlags_NoNav);
        ImGui::Text("HUD hidden (press TAB to show) | %.1f FPS (%.2f ms)", 1000.0f / ms, ms);
        ImGui::End();
        return;
    }

    ImGui::SetNextWindowPos(ImVec2(14.0f, 14.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(410.0f, 680.0f), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("world-bubble-lab | Telemetry & Controls (TAB)")) {
        const float fps = 1000.0f / ms;
        ImGui::Text("FPS: %.1f   |   Frame Time: %.2f ms", fps, ms);
        ImGui::PlotLines(
            "##FrameTime", frameTimeHistory_.data(), static_cast<int>(frameTimeHistory_.size()),
            static_cast<int>(historyOffset_), nullptr, 0.0f, 33.3f, ImVec2(-1.0f, 44.0f));

        ImGui::SeparatorText("Streaming & Chunks");
        ImGui::Text("Loaded chunks: %zu / %u   (Queue: %zu)", telemetry.loadedChunks,
                    telemetry.totalWorldChunks, telemetry.pendingStreamChunks);
        ImGui::Text("Visible: %zu   |   Frustum culled: %zu   |   Occlusion culled: %zu",
                    telemetry.visibleChunks, telemetry.frustumCulledChunks,
                    telemetry.occlusionCulledChunks);
        ImGui::Text("Occlusion queries/frame: %zu", telemetry.occlusionQueriesIssued);

        ImGui::SeparatorText("Triangle & Savings Telemetry");
        ImGui::Text("World Total (LOD0): %s tris",
                    formatCount(telemetry.counts.worldTotalTriangles).c_str());
        ImGui::Text("Rendered Triangles: %s tris",
                    formatCount(telemetry.counts.renderedTriangles).c_str());

        drawSavingsBar("Grid Streaming (Bubble)", telemetry.savings.gridSavedPct,
                       telemetry.savings.gridSavedTriangles, ImVec4(0.24f, 0.56f, 0.86f, 1.0f));
        drawSavingsBar("Frustum Culling", telemetry.savings.frustumSavedPct,
                       telemetry.savings.frustumSavedTriangles, ImVec4(0.30f, 0.75f, 0.45f, 1.0f));
        drawSavingsBar(
            "Hardware Occlusion (GL_ANY_SAMPLES_PASSED)", telemetry.savings.occlusionSavedPct,
            telemetry.savings.occlusionSavedTriangles, ImVec4(0.92f, 0.58f, 0.18f, 1.0f));
        drawSavingsBar("Dynamic LOD + Billboards", telemetry.savings.lodSavedPct,
                       telemetry.savings.lodSavedTriangles, ImVec4(0.70f, 0.42f, 0.88f, 1.0f));
        drawSavingsBar("TOTAL SAVINGS", telemetry.savings.totalSavedPct,
                       telemetry.savings.totalSavedTriangles, ImVec4(0.16f, 0.82f, 0.72f, 1.0f));

        ImGui::Text("Local reduction: Frustum %.1f%% | Occlusion %.1f%% | LOD %.1f%%",
                    telemetry.savings.frustumLocalReductionPct,
                    telemetry.savings.occlusionLocalReductionPct,
                    telemetry.savings.lodLocalReductionPct);

        ImGui::SeparatorText("World Persistence (world_data/)");
        ImGui::InputInt("Seed", &settings.worldSeed);
        if (ImGui::Button("Generate World")) {
            if (actions.onGenerateWorld) {
                actions.onGenerateWorld(static_cast<uint32_t>(std::max(1, settings.worldSeed)));
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Save World")) {
            if (actions.onSaveWorld) {
                actions.onSaveWorld();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Load World")) {
            if (actions.onLoadWorld) {
                actions.onLoadWorld();
            }
        }
        if (!statusMessage_.empty()) {
            ImGui::TextColored(ImVec4(0.55f, 0.90f, 0.65f, 1.0f), "%s", statusMessage_.c_str());
        }

        ImGui::SeparatorText("Real-Time Optimizations");
        ImGui::Checkbox("Frustum Culling (6 Planes)", &settings.enableFrustumCulling);
        ImGui::Checkbox("Occlusion Queries (CHC++ Budget)", &settings.enableOcclusionQueries);
        ImGui::Checkbox("Dynamic LOD (LOD0/1/2 + Billboard)", &settings.enableDynamicLod);
        ImGui::Checkbox("VSync (60 Hz Cap)", &settings.enableVSync);
        ImGui::Checkbox("Show Chunk AABBs", &settings.showDebugAabbs);
        ImGui::Checkbox("Color by LOD Level", &settings.colorByLod);

        const char* radiusFmt =
            settings.isFullWorld() ? "78 (Full World - Streaming Off)" : "%d chunks";
        ImGui::SliderInt("Streaming Bubble Radius", &settings.bubbleRadiusChunks,
                         RenderSettings::kMinBubbleRadius, RenderSettings::kMaxBubbleRadius,
                         radiusFmt);
        if (settings.isFullWorld()) {
            ImGui::TextDisabled("Active window: Full World 157x157 (24,649 chunks, 10x10 km)");
        } else {
            const int side = settings.bubbleRadiusChunks * 2 + 1;
            const int maxChunks = side * side;
            const float diameterKm = (static_cast<float>(side) * 64.0f) * 0.001f;
            ImGui::TextDisabled("Active window: %dx%d (max %d chunks, %.2f km)", side, side,
                                maxChunks, diameterKm);
        }
        ImGui::SliderInt("Streaming Delay (ms)", &settings.streamDelayMs, 0, 500);
        ImGui::SliderFloat("LOD Distance Scale", &settings.lodDistanceScale, 0.25f, 2.50f, "%.2fx");
        ImGui::SliderFloat("LOD Popping Delay (ms)", &settings.lodPoppingDelayMs, 0.0f, 2000.0f,
                           "%.0f ms");

        ImGui::SeparatorText("Spatial Inspection");
        const ImVec4 btnColor =
            droneMode ? ImVec4(0.10f, 0.68f, 0.72f, 1.0f) : ImVec4(0.22f, 0.34f, 0.52f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, btnColor);
        if (ImGui::Button("Drone Camera (Top-Down View)", ImVec2(-1.0f, 34.0f))) {
            droneMode = !droneMode;
            if (actions.onToggleDroneMode) {
                actions.onToggleDroneMode(droneMode);
            }
        }
        ImGui::PopStyleColor();

        if (droneMode) {
            ImGui::TextColored(ImVec4(0.20f, 0.95f, 0.98f, 1.0f),
                               "FRUSTUM FROZEN: inspecting view cone and active bubble");
        } else {
            ImGui::TextDisabled(
                "Controls: WASD move | Space/Ctrl up/down | Right-Drag look | TAB HUD");
        }
    }
    ImGui::End();
}

void HudOverlay::endFrame() noexcept {
    if (!initialized_) {
        return;
    }
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool HudOverlay::wantsKeyboard() const noexcept {
    return initialized_ && ImGui::GetIO().WantTextInput;
}

bool HudOverlay::wantsMouse() const noexcept {
    return initialized_ && ImGui::GetIO().WantCaptureMouse;
}

} // namespace world_bubble::app
