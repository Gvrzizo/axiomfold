#pragma once

#include "engine/platform/Platform.h"
#include "engine/render/GlesRenderer.h"
#include "engine/world/WorldState.h"
#include "game/mechanics/PerspectiveGrab.h"
#include "game/player/PlayerController.h"

#include <string>

namespace axiom::game {

class ArchitectOverlay {
public:
    void showToast(const std::string& msg, double durationSec = 3.2);
    void step(double dt, double currentFps);

    // Exports all visible geometry & materials in `cellId` as standard Wavefront `.obj + .mtl`.
    bool exportCellObj(
        const WorldState& world,
        CellId cellId,
        const std::string& exportDir,
        const std::string& levelSlug,
        std::string* outSavedPath = nullptr
    );

    // Captures `1024x768` RGBA8 pixels from `renderer` and writes a lossless PNG file.
    bool captureScreenshotPng(
        const render::GlesRenderer& renderer,
        int width,
        int height,
        const std::string& screenshotDir,
        std::string* outSavedPath = nullptr
    );

    void buildHud(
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
    ) const;

private:
    std::string toastMessage_;
    double toastRemaining_ = 0.0;
    double smoothedFps_ = 60.0;
    uint32_t screenshotCounter_ = 0;
    uint32_t exportCounter_ = 0;
};

} // namespace axiom::game
