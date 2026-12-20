#pragma once

#include "engine/render/PortalPass.h"
#include "engine/render/Illustration.h"
#include "engine/world/WorldState.h"

#include <cstdint>
#include <functional>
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
    uint32_t surveySegments = 0;
    std::string gpuRenderer;
    std::string glVersion;
};

// Homogeneous clipping keeps boxes that straddle the eye or an oblique portal plane.
// The support point gives the maximum signed distance over the entire local AABB.
struct ViewClip {
    double left = -1, bottom = -1, right = 1, top = 1;

    static ViewClip scissor(const math::IntRect& rect, int width, int height) {
        if (width <= 0 || height <= 0) return {};
        // One pixel extra for line rasterization and scissor rounding.
        return {2.0*(rect.x-1)/width - 1, 2.0*(rect.y-1)/height - 1,
                2.0*(rect.x+rect.w+1)/width - 1, 2.0*(rect.y+rect.h+1)/height - 1};
    }

    bool excludes(const math::AABB& bounds, const Mat4d& mvp) const {
        if (!bounds.valid()) return false;
        auto outside = [&](Vec4d p) {
            const double x = p.x * (p.x > 0 ? bounds.max.x : bounds.min.x);
            const double y = p.y * (p.y > 0 ? bounds.max.y : bounds.min.y);
            const double z = p.z * (p.z > 0 ? bounds.max.z : bounds.min.z);
            const double tolerance = 1e-5 * (1 + std::abs(x) + std::abs(y) + std::abs(z) + std::abs(p.w));
            return x + y + z + p.w < -tolerance;
        };
        const auto x = math::matRow(mvp, 0), y = math::matRow(mvp, 1);
        const auto z = math::matRow(mvp, 2), w = math::matRow(mvp, 3);
        return outside(x - w*left) || outside(w*right - x) ||
               outside(y - w*bottom) || outside(w*top - y) || outside(w+z) || outside(w-z);
    }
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

    void setStructureDrawing(bool enabled) { structureDrawing_ = enabled; }
    bool structureDrawing() const { return structureDrawing_; }

    // Refresh changed static sunlight maps before the single-FBO TBDR frame:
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

    // Optional native-resolution normal/depth and relief-print passes.
    // No buffers or programs allocated until the first illustrated frame.
    bool renderIllustration(const WorldState& world, const CameraRenderParams& camera,
                            const Illustration& print);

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
    bool structureDrawing_ = false;
    RenderStats stats_{};

    void prepareDaylight(const WorldState& world, const Mat4d* projection = nullptr);
    void renderBackground(const Cell& cell, const Mat4d& view, const Mat4d& proj);

    void renderCellEntities(
        const WorldState& world,
        CellId cellId,
        const Mat4d& view,
        const Mat4d& proj,
        const Vec3d& camPosInCell,
        int parity,
        EntityId ignoreEntityId,
        bool architecturalCutaway = false,
        ViewClip clip = {},
        int stencilDepth = 0
    );

    struct Pane { EntityId entity; uint32_t start, count; };
    void renderSurvey(const WorldState& world, const Cell& cell, const Mat4d& viewProjection,
                      const Vec3d& camera, const std::vector<Pane>& panes, int depth,
                      ViewClip clip, int parity);

    using PrintPortal = std::function<void(const VisiblePortalNode&)>;
    void renderPortalNode(
        const WorldState& world,
        const VisiblePortalNode& node,
        const CameraRenderParams& camera, const PrintPortal* print = nullptr
    );

    void renderHudPass(const HudDrawList& hud, int viewportW, int viewportH);
};

} // namespace axiom::render
