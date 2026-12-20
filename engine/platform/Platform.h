#pragma once

#include <cstdint>
#include <string>

namespace axiom::platform {

struct PlatformConfig {
    std::string title = "AXIOM // FOLD";
    int width = 1024;
    int height = 768;
    bool vsync = true;
    bool hiddenWindow = false;
};

struct InputState {
    // Normalized movement intent in [-1, +1]: +X right, +Y forward.
    float moveX = 0.0f;
    float moveY = 0.0f;

    // Mouse / stick look deltas for the current frame.
    // Mouse deltas are already scaled to radians; stick rates are in [-1, +1].
    float mouseYawDelta = 0.0f;
    float mousePitchDelta = 0.0f;
    float stickLookX = 0.0f;
    float stickLookY = 0.0f;

    // Orbit camera drag & zoom inputs.
    bool mouseLeftDown = false;
    bool mouseRightDown = false;
    bool mouseMiddleDown = false;
    bool shiftDown = false;
    float zoomDelta = 0.0f; // Wheel detents. Positive pushes cargo away, or zooms in in Orbit.
    float zoomAxis = 0.0f;  // Continuous Q/E and triggers, integrated by simulation time.

    // Object manipulation rotation (D-pad / Arrow keys / Z,C).
    float rotateYawInput = 0.0f;
    float rotatePitchInput = 0.0f;
    float rotateRollInput = 0.0f;

    // Actions (edge-triggered this poll + held state).
    bool jumpPressed = false;
    bool jumpHeld = false;

    bool grabPressed = false;
    bool grabReleased = false;
    bool grabHeld = false;

    bool secondaryPressed = false; // Sightline lock (FPS) / Zoom-To-Fit (Orbit)
    bool secondaryHeld = false;

    bool toggleCameraModePressed = false; // SELECT+L1 / F1 / Tab
    bool screenshotPressed = false;       // FN+R1 / F12
    bool exportObjPressed = false;        // O / F9
    bool toggleWireframePressed = false;  // F3 / V
    bool resetLevelPressed = false;       // R / SELECT+Y
    bool undoPressed = false;             // Backspace / SELECT+B

    int requestedLevelIndex = -1; // 0 for Act 0-1, 1 for Act 0-2
    bool nextLevelPressed = false;
    bool prevLevelPressed = false;

    bool quitRequested = false;
};

class Platform {
public:
    Platform();
    ~Platform();

    Platform(const Platform&) = delete;
    Platform& operator=(const Platform&) = delete;

    bool init(const PlatformConfig& config = {});
    void shutdown();

    void pollEvents(InputState& outInput);
    void swapBuffers();

    void setRelativeMouseCapture(bool enabled);
    bool isRelativeMouseCaptured() const { return relativeMouseCaptured_; }

    int drawableWidth() const { return drawableWidth_; }
    int drawableHeight() const { return drawableHeight_; }
    int glMajorVersion() const { return glMajor_; }
    int depthBits() const { return depthBits_; }
    int stencilBits() const { return stencilBits_; }

    double nowSeconds() const;

    // TrimUI Brick Pro ambient LED ring hook (safe no-op on desktop).
    void setAmbientLedRgb(float r, float g, float b);

    std::string resolveAssetPath(const std::string& relativeAssetPath) const;
    std::string screenshotDirectory() const;
    std::string exportDirectory() const;

    static bool ensureDirectory(const std::string& path);

private:
    struct Impl;
    Impl* impl_ = nullptr;

    int drawableWidth_ = 1024;
    int drawableHeight_ = 768;
    int glMajor_ = 3;
    int depthBits_ = 24;
    int stencilBits_ = 8;
    bool relativeMouseCaptured_ = false;
    std::string basePath_;
};

} // namespace axiom::platform
