#include "game/workshop/ArchitectOverlay.h"

#include "engine/io/ObjCodec.h"
#include "engine/io/Screenshot.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

namespace axiom::game {

namespace {

std::string timestampTag() {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_POSIX_VERSION)
    localtime_r(&now, &tmBuf);
#else
    tmBuf = *std::localtime(&now);
#endif
    char buf[32]{};
    std::snprintf(
        buf,
        sizeof(buf),
        "%04d%02d%02d_%02d%02d%02d",
        tmBuf.tm_year + 1900,
        tmBuf.tm_mon + 1,
        tmBuf.tm_mday,
        tmBuf.tm_hour,
        tmBuf.tm_min,
        tmBuf.tm_sec
    );
    return buf;
}

std::string compactDisplayPath(const std::string& fullPath) {
    const size_t s1 = fullPath.find_last_of("/\\");
    if (s1 == std::string::npos || s1 == 0) {
        return fullPath;
    }
    const size_t s0 = fullPath.find_last_of("/\\", s1 - 1);
    if (s0 == std::string::npos) {
        return fullPath;
    }
    return fullPath.substr(s0 + 1);
}

} // namespace

void ArchitectOverlay::showToast(const std::string& msg, double durationSec) {
    toastMessage_ = msg;
    toastRemaining_ = durationSec;
}

void ArchitectOverlay::step(double dt, double currentFps) {
    if (toastRemaining_ > 0.0) {
        toastRemaining_ = std::max(0.0, toastRemaining_ - dt);
    }
    if (currentFps > 1.0 && currentFps < 1000.0) {
        smoothedFps_ = smoothedFps_ * 0.90 + currentFps * 0.10;
    }
}

bool ArchitectOverlay::exportCellObj(
    const WorldState& world,
    CellId cellId,
    const std::string& exportDir,
    const std::string& levelSlug,
    std::string* outSavedPath
) {
    platform::Platform::ensureDirectory(exportDir);

    geometry::MeshData bakedMesh;
    std::vector<io::ObjMaterial> bakedMats;
    world.bakeCellForObjExport(cellId, bakedMesh, bakedMats);
    if (bakedMesh.empty()) {
        showToast("OBJ EXPORT FAILED: EMPTY CELL");
        return false;
    }

    ++exportCounter_;
    char fileBuf[256]{};
    std::snprintf(
        fileBuf,
        sizeof(fileBuf),
        "%s/axiom_%s_cell%u_%03u.obj",
        exportDir.c_str(),
        levelSlug.c_str(),
        cellId,
        exportCounter_
    );
    const std::string fullPath = fileBuf;

    std::string err;
    if (!io::ObjCodec::saveFile(fullPath, bakedMesh, bakedMats, &err)) {
        showToast("OBJ EXPORT ERROR");
        std::fprintf(stderr, "[ArchitectOverlay] %s\n", err.c_str());
        return false;
    }

    if (outSavedPath) {
        *outSavedPath = fullPath;
    }
    std::printf("[AXIOM // FOLD] Exported Wavefront OBJ+MTL -> %s (%zu tris)\n",
                fullPath.c_str(), bakedMesh.triangleCount());
    showToast("EXPORTED OBJ+MTL: " + compactDisplayPath(fullPath), 3.8);
    return true;
}

bool ArchitectOverlay::captureScreenshotPng(
    const render::GlesRenderer& renderer,
    int width,
    int height,
    const std::string& screenshotDir,
    std::string* outSavedPath
) {
    platform::Platform::ensureDirectory(screenshotDir);

    std::vector<uint8_t> rgba;
    if (!renderer.captureFramebufferRgba8(width, height, rgba)) {
        showToast("SCREENSHOT CAPTURE FAILED");
        return false;
    }

    ++screenshotCounter_;
    char fileBuf[256]{};
    std::snprintf(
        fileBuf,
        sizeof(fileBuf),
        "%s/axiomfold_%s_%03u.png",
        screenshotDir.c_str(),
        timestampTag().c_str(),
        screenshotCounter_
    );
    const std::string fullPath = fileBuf;

    if (!io::Screenshot::savePngRgba8(fullPath, width, height, rgba.data(), true)) {
        showToast("PNG WRITE FAILED");
        return false;
    }

    if (outSavedPath) {
        *outSavedPath = fullPath;
    }
    std::printf("[AXIOM // FOLD] Saved %dx%d PNG screenshot -> %s\n", width, height, fullPath.c_str());
    showToast("SCREENSHOT SAVED: " + compactDisplayPath(fullPath), 3.5);
    return true;
}

void ArchitectOverlay::buildHud(
    const WorldState& world,
    const PlayerController& player,
    const PerspectiveGrab& grab,
    const render::RenderStats& renderStats,
    bool wireframeOn,
    const std::string& levelTitle,
    const std::string& levelHint,
    int viewportW,
    int viewportH,
    render::HudDrawList& outHud
) const {
    outHud.clear();
    const float w = static_cast<float>(viewportW);
    const float h = static_cast<float>(viewportH);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;

    const Vec4f kCyan{0.0f, 0.90f, 1.0f, 0.95f};
    const Vec4f kEmerald{0.0f, 0.90f, 0.46f, 0.95f};
    const Vec4f kAmber{1.0f, 0.72f, 0.0f, 0.95f};
    const Vec4f kWhite{0.94f, 0.96f, 0.98f, 0.92f};
    const Vec4f kDimText{0.72f, 0.78f, 0.86f, 0.85f};
    const Vec4f kPanelBg{0.04f, 0.05f, 0.08f, 0.72f};

    // 1. Top status bar
    const CellId activeCell = player.activeRenderCell();
    const double curvK = (activeCell < world.cells.size()) ? world.cells[activeCell].curvatureK : 0.0;

    if (player.cameraMode() == CameraMode::FirstPerson) {
        outHud.rects.push_back({16.0f, 14.0f, w - 32.0f, 44.0f, kPanelBg});
        outHud.rects.push_back({16.0f, 14.0f, 4.0f, 44.0f, kCyan});
        outHud.texts.push_back({28.0f, 21.0f, 2.0f, kWhite, levelTitle});

        char statBuf[160]{};
        std::snprintf(
            statBuf,
            sizeof(statBuf),
            "FPS %.0f | CELL %u (K=%.2f) | DC %u | TRIS %u | PORTALS %u",
            smoothedFps_,
            activeCell,
            curvK,
            renderStats.drawCalls,
            renderStats.trianglesSubmitted,
            renderStats.visiblePortals
        );
        outHud.texts.push_back({28.0f, 40.0f, 1.5f, kDimText, statBuf});

        // Subtle bottom control & puzzle hint bar
        outHud.rects.push_back({16.0f, h - 50.0f, w - 32.0f, 36.0f, kPanelBg});
        outHud.texts.push_back({26.0f, h - 44.0f, 1.5f, kCyan, levelHint});
        outHud.texts.push_back({
            26.0f,
            h - 28.0f,
            1.4f,
            kDimText,
            "[LMB/R1] GRAB   [SPACE/B] JUMP   [F1/SEL+L1] ARCHITECT ORBIT   [F12/FN+R1] SCREENSHOT   [1/2] LEVEL   [R] RESET"
        });

        // Center Reticle (reacts to grabbable hover & active retinal lock!)
        if (grab.isHolding()) {
            const float r = 11.0f;
            outHud.rects.push_back({cx - r, cy - r, 2.0f * r, 2.0f, kEmerald});
            outHud.rects.push_back({cx - r, cy + r - 2.0f, 2.0f * r, 2.0f, kEmerald});
            outHud.rects.push_back({cx - r, cy - r, 2.0f, 2.0f * r, kEmerald});
            outHud.rects.push_back({cx + r - 2.0f, cy - r, 2.0f, 2.0f * r, kEmerald});
            outHud.rects.push_back({cx - 2.0f, cy - 2.0f, 4.0f, 4.0f, kEmerald});

            char scaleBuf[64]{};
            const EntityId hid = grab.heldEntity();
            const double physScale = (hid < world.entities.size()) ? world.entities[hid].pose.uniformScale : 1.0;
            std::snprintf(scaleBuf, sizeof(scaleBuf), "RETINAL LOCK  %.2fX  (D=%.1fM)", physScale, grab.currentHoldDistance());
            outHud.texts.push_back({cx + 18.0f, cy - 6.0f, 1.6f, kEmerald, scaleBuf});
        } else if (grab.hoveredEntity() != INVALID_ID) {
            const float r = 8.0f;
            outHud.rects.push_back({cx - r, cy - 1.0f, 2.0f * r, 2.0f, kCyan});
            outHud.rects.push_back({cx - 1.0f, cy - r, 2.0f, 2.0f * r, kCyan});
            outHud.texts.push_back({cx + 14.0f, cy - 5.0f, 1.5f, kCyan, "GRAB [LMB / R1]"});
        } else {
            outHud.rects.push_back({cx - 3.0f, cy - 1.0f, 6.0f, 2.0f, kWhite});
            outHud.rects.push_back({cx - 1.0f, cy - 3.0f, 2.0f, 6.0f, kWhite});
        }
    } else {
        // Architect Overlay / Orbit Inspection Mode UI
        outHud.rects.push_back({16.0f, 14.0f, w - 32.0f, 68.0f, {0.03f, 0.06f, 0.10f, 0.84f}});
        outHud.rects.push_back({16.0f, 14.0f, 5.0f, 68.0f, kAmber});

        outHud.texts.push_back({
            30.0f,
            22.0f,
            2.0f,
            kAmber,
            "ARCHITECT OVERLAY // ORBIT INSPECTION MODE  (WORLD FROZEN)"
        });

        char teleBuf[192]{};
        std::snprintf(
            teleBuf,
            sizeof(teleBuf),
            "CELL %u | ORBIT DIST %.1fM | FPS %.0f | DRAW CALLS %u/120 | TRIS %u/80K | WIREFRAME %s",
            activeCell,
            player.orbitDistance(),
            smoothedFps_,
            renderStats.drawCalls,
            renderStats.trianglesSubmitted,
            wireframeOn ? "ON" : "OFF"
        );
        outHud.texts.push_back({30.0f, 44.0f, 1.5f, kWhite, teleBuf});
        outHud.texts.push_back({
            30.0f,
            62.0f,
            1.34f,
            kCyan,
            "[LMB/RSTICK] ORBIT  [WASD/MMB] PAN  [WHEEL/Q,E] ZOOM  [RMB/L1] FIT  [O] EXPORT OBJ  [F3] WIRE  [F12] SHOT  [F1] PLAY"
        });
    }

    // Toast notification banner (dynamically sized to message length)
    if (toastRemaining_ > 0.0 && !toastMessage_.empty()) {
        const float alpha = static_cast<float>(std::clamp(toastRemaining_ * 1.5, 0.0, 1.0));
        const float textScale = 1.6f;
        const size_t maxChars = static_cast<size_t>(std::max(20.0f, (w - 64.0f) / (6.0f * textScale)));
        const std::string clippedToast = (toastMessage_.size() <= maxChars)
                                             ? toastMessage_
                                             : toastMessage_.substr(0, maxChars);
        const float boxW = std::clamp(
            static_cast<float>(clippedToast.size()) * 6.0f * textScale + 28.0f,
            320.0f,
            w - 32.0f
        );
        outHud.rects.push_back({16.0f, 92.0f, boxW, 28.0f, {0.02f, 0.14f, 0.12f, 0.86f * alpha}});
        outHud.rects.push_back({16.0f, 92.0f, 4.0f, 28.0f, {0.0f, 0.92f, 0.50f, alpha}});
        outHud.texts.push_back({28.0f, 100.0f, textScale, {0.85f, 1.0f, 0.92f, alpha}, clippedToast});
    }
}

} // namespace axiom::game
