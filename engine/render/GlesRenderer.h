#pragma once

#include "engine/render/PortalPass.h"
#include "engine/world/WorldState.h"

#include <cstdint>
#include <string>
#include <vector>

namespace axiom::render {

struct UiRectCmd {
    float x = 0.0f; // pixels from top-left
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    Vec4f color{1.0f, 1.0f, 1.0f, 1.0f};
};

struct UiTextCmd {
    float x = 0.0f; // pixels from top-left
    float y = 0.0f;
    float scale = 2.0f;
    Vec4f color{1.0f, 1.0f, 1.0f, 1.0f};
    std::string text;
};

struct HudDrawList {
    std::vector<UiRectCmd> rects;
    std::vector<UiTextCmd> texts;

    void clear() {
        rects.clear();
        texts.clear();
    }
};

struct RenderStats {
    uint32_t drawCalls = 0;
    uint32_t trianglesSubmitted = 0;
    uint32_t visiblePortals = 0;
    std::string gpuRenderer;
    std::string glVersion;
};

// Sole module in AxiomEngine permitted to include and invoke OpenGL ES (`<GLES3/gl3.h>`).
class GlesRenderer {
public:
    GlesRenderer();
    ~GlesRenderer();

    GlesRenderer(const GlesRenderer&) = delete;
    GlesRenderer& operator=(const GlesRenderer&) = delete;

    bool init(int glMajorVersion, const std::string& vertShaderPath, const std::string& fragShaderPath);
    void shutdown();

    void setWireframeOverlay(bool enabled) { wireframeOverlay_ = enabled; }
    bool wireframeOverlay() const { return wireframeOverlay_; }

    // Executes the complete single-FBO TBDR frame:
    //   1. Single full-frame glClear(COLOR | DEPTH | STENCIL)
    //   2. Root cell opaque pass (stencil == 0)
    //   3. Single-FBO Stencil + Scissor + Oblique Portal recursion (zero RTT, zero mid-frame glClear)
    //   4. Optional debug wireframe overlay
    //   5. Batched 2D HUD / Architect telemetry pass
    void renderFrame(
        const WorldState& world,
        const CameraRenderParams& camera,
        const HudDrawList& hud,
        EntityId playerAvatarIgnoreId = INVALID_ID
    );

    // Captures RGBA8 pixels from the default framebuffer (call BEFORE finishFrameTBDR / SwapBuffers).
    bool captureFramebufferRgba8(int width, int height, std::vector<uint8_t>& outRgbaPixels) const;

    // PowerVR Rogue GE8300 Golden Rule: explicitly invalidate transient DEPTH + STENCIL tile buffers
    // right before SDL_GL_SwapWindow so 1024x768x4B D24S8 is never flushed back to LPDDR3 DRAM.
    void invalidateDepthStencilAttachments();

    const RenderStats& stats() const { return stats_; }

private:
    struct Impl;
    Impl* impl_ = nullptr;
    int glMajor_ = 3;
    bool wireframeOverlay_ = false;
    RenderStats stats_{};

    void renderCellEntities(
        const WorldState& world,
        CellId cellId,
        const Mat4d& view,
        const Mat4d& proj,
        const Vec3d& camPosInCell,
        int parity,
        EntityId ignoreEntityId,
        bool architecturalCutaway = false
    );

    void renderPortalNode(
        const WorldState& world,
        const VisiblePortalNode& node
    );

    void renderHudPass(const HudDrawList& hud, int viewportW, int viewportH);
};

} // namespace axiom::render
