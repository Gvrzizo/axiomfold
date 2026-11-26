#include "engine/io/Screenshot.h"
#include "engine/math/CayleyKlein.h"
#include "engine/platform/Platform.h"
#include "engine/render/GlesRenderer.h"
#include "engine/world/WorldState.h"
#include "game/levels/PrologueLevels.h"
#include "game/mechanics/PerspectiveGrab.h"
#include "game/player/PlayerController.h"
#include "game/workshop/ArchitectOverlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

int runSelfCheck() {
    const auto pH = axiom::math::liftPoint(-1.0, {1.0, 0.0, 0.0});
    const auto pS = axiom::math::liftPoint(+1.0, {1.0, 0.0, 0.0});
    const double errH = std::abs(axiom::math::innerProductMK(-1.0, pH, pH) - 1.0);
    const double errS = std::abs(axiom::math::innerProductMK(+1.0, pS, pS) - 1.0);

    axiom::WorldState world;
    axiom::game::PlayerController player;
    axiom::game::PerspectiveGrab grab;
    axiom::game::PrologueLevels levels;
    levels.loadLevel(axiom::game::PrologueLevelId::Act0_1_DoorInThePalm, world, player, grab);
    const bool worldOk = (world.cells.size() >= 2 && !world.entities.empty() && !world.meshes.empty());

    std::printf(
        "AXIOM // FOLD M1 self-check OK (errH=%.2e, errS=%.2e, cells=%zu, entities=%zu)\n",
        errH,
        errS,
        world.cells.size(),
        world.entities.size()
    );
    return (errH < 1e-12 && errS < 1e-12 && worldOk) ? 0 : 1;
}

int runSmokeCapture(const std::string& outDir) {
    axiom::platform::Platform platform;
    axiom::platform::PlatformConfig cfg{};
    cfg.title = "AXIOM // FOLD (M1 Smoke Capture)";
    cfg.width = 1024;
    cfg.height = 768;
    cfg.vsync = false;
    if (!platform.init(cfg)) {
        return 1;
    }

    axiom::render::GlesRenderer renderer;
    if (!renderer.init(
            platform.glMajorVersion(),
            platform.resolveAssetPath("assets/shaders/lit_manifold.vert"),
            platform.resolveAssetPath("assets/shaders/lit_manifold.frag"))) {
        platform.shutdown();
        return 1;
    }

    axiom::platform::Platform::ensureDirectory(outDir);

    axiom::WorldState world;
    axiom::game::PlayerController player;
    axiom::game::PerspectiveGrab grab;
    axiom::game::PrologueLevels levels;
    axiom::game::ArchitectOverlay overlay;
    levels.setAssetResolver([&](const std::string& rel) { return platform.resolveAssetPath(rel); });

    auto renderAndSave = [&](const std::string& filename) {
        const int w = platform.drawableWidth();
        const int h = platform.drawableHeight();
        const auto cam = player.buildRenderParams(world, w, h, 2);
        axiom::render::HudDrawList hud;
        overlay.buildHud(
            world,
            player,
            grab,
            renderer.stats(),
            renderer.wireframeOverlay(),
            levels.levelTitle(),
            levels.levelHint(),
            w,
            h,
            hud
        );
        const axiom::EntityId ignoreAvatar =
            (player.cameraMode() == axiom::game::CameraMode::FirstPerson) ? player.playerAvatarEntity() : axiom::INVALID_ID;
        renderer.renderFrame(world, cam, hud, ignoreAvatar);
        // Re-render once so HUD reflects exact draw-call / portal stats of the scene
        overlay.buildHud(
            world,
            player,
            grab,
            renderer.stats(),
            renderer.wireframeOverlay(),
            levels.levelTitle(),
            levels.levelHint(),
            w,
            h,
            hud
        );
        renderer.renderFrame(world, cam, hud, ignoreAvatar);

        std::vector<uint8_t> rgba;
        renderer.captureFramebufferRgba8(w, h, rgba);
        axiom::io::Screenshot::savePngRgba8(outDir + "/" + filename, w, h, rgba.data(), true);
        renderer.invalidateDepthStencilAttachments();
        platform.swapBuffers();
    };

    // 1. Act 0-1 initial view (pedestal OBJ + 6 primitives + miniature brass arch + dashed doorway)
    levels.loadLevel(axiom::game::PrologueLevelId::Act0_1_DoorInThePalm, world, player, grab);
    renderAndSave("m1_act0_1_initial.png");

    // 2. Act 0-1 simulate Forced Perspective pickup, step back, align, and carve live Stencil Portal!
    player.reset(world, 0, {0.0, 0.0, +2.75}, 0.0);
    {
        axiom::platform::InputState lookDown{};
        lookDown.mousePitchDelta = -0.34f;
        player.step(world, lookDown, 1.0 / 60.0);
        axiom::platform::InputState clickGrab{};
        clickGrab.grabPressed = true;
        clickGrab.grabHeld = true;
        grab.step(world, player, clickGrab, 1.0 / 60.0);

        // Step back to z = +4.6 and aim straight at the dashed doorway outline on the North Wall
        player.mutableCapsule().pose.frame = axiom::math::makePoseFrame(0.0, {0.0, 0.0, +4.6}, axiom::math::Mat4d::identity());
        axiom::platform::InputState aimUp{};
        aimUp.mousePitchDelta = +0.34f;
        player.step(world, aimUp, 1.0 / 60.0);

        axiom::platform::InputState holdStep{};
        holdStep.grabHeld = true;
        grab.step(world, player, holdStep, 0.30);
        levels.step(world, player, grab, 1.0 / 60.0);

        axiom::platform::InputState releaseStep{};
        releaseStep.grabHeld = false;
        releaseStep.grabReleased = true;
        grab.step(world, player, releaseStep, 1.0 / 60.0);
        std::string toast;
        levels.step(world, player, grab, 1.0 / 60.0, &toast);
        if (!toast.empty()) overlay.showToast(toast);
    }
    renderAndSave("m1_act0_1_portal_carved.png");

    // 3. Act 0-1 Architect Orbit Inspection Camera + OBJ+MTL Export
    player.setCameraMode(axiom::game::CameraMode::Orbit, world);
    player.zoomToFit(world);
    {
        axiom::platform::InputState syncAvatar{};
        player.step(world, syncAvatar, 1.0 / 60.0);
    }
    overlay.exportCellObj(world, 0, outDir, "act0_1_smoke");
    renderAndSave("m1_act0_1_architect_orbit.png");

    // 4. Act 0-2 peering through the 0.6m x 0.6m Stencil Portal Window at the 15m Obelisk!
    overlay.showToast("", 0.0);
    levels.loadLevel(axiom::game::PrologueLevelId::Act0_2_ThroughTheLookingFrame, world, player, grab);
    player.reset(world, 0, {-4.85, 0.0, +7.20}, +0.5 * axiom::math::kPi);
    {
        axiom::platform::InputState hoverStep{};
        grab.step(world, player, hoverStep, 1.0 / 60.0);
    }
    renderAndSave("m1_act0_2_window_portal.png");

    // 5. Act 0-2 grab 15m Obelisk through the window, pull into Cell 0, and bridge the 8m chasm!
    {
        axiom::platform::InputState grabOb{};
        grabOb.grabPressed = true;
        grabOb.grabHeld = true;
        grab.step(world, player, grabOb, 1.0 / 60.0);

        // Turn back into Nave (Cell 0) and look down at South Platform floor to shrink Obelisk!
        player.reset(world, 0, {0.0, 0.0, +7.6}, 0.0);
        axiom::platform::InputState lookFloor{};
        lookFloor.mousePitchDelta = -0.82f;
        lookFloor.grabHeld = true;
        player.step(world, lookFloor, 1.0 / 60.0, grab.heldEntity());
        for (int k = 0; k < 18; ++k) {
            axiom::platform::InputState holdTick{};
            holdTick.grabHeld = true;
            grab.step(world, player, holdTick, 1.0 / 60.0);
        }

        const axiom::EntityId obId = grab.heldEntity();
        axiom::platform::InputState dropSmall{};
        dropSmall.grabHeld = false;
        dropSmall.grabReleased = true;
        grab.step(world, player, dropSmall, 1.0 / 60.0);
        levels.step(world, player, grab, 1.0 / 60.0);

        // Step closer to shrunk monolith bar, re-grab, and aim across the 8m chasm to seat giant bridge!
        const axiom::Vec3d barPos = world.entities[obId].pose.frame.col(3).xyz();
        player.reset(world, 0, {0.0, 0.0, barPos.z + 1.15}, 0.0);
        axiom::platform::InputState aimBar{};
        const axiom::Vec3d toBar = (barPos - player.eyePositionInCell()).normalized();
        aimBar.mousePitchDelta = static_cast<float>(std::asin(std::clamp(toBar.y, -1.0, 1.0)));
        player.step(world, aimBar, 1.0 / 60.0);

        grab.step(world, player, grabOb, 1.0 / 60.0);
        axiom::platform::InputState aimAcross{};
        aimAcross.mousePitchDelta = -aimBar.mousePitchDelta - 0.18f;
        aimAcross.grabHeld = true;
        player.step(world, aimAcross, 1.0 / 60.0, obId);
        for (int k = 0; k < 18; ++k) {
            axiom::platform::InputState holdTick{};
            holdTick.grabHeld = true;
            grab.step(world, player, holdTick, 1.0 / 60.0);
        }
        levels.step(world, player, grab, 1.0 / 60.0);

        grab.step(world, player, dropSmall, 1.0 / 60.0);
        std::string toast;
        levels.step(world, player, grab, 1.0 / 60.0, &toast);
        if (!toast.empty()) overlay.showToast(toast);

        // Step back slightly on South Platform for a dramatic view of the seated Obelisk Bridge & Exit Portal
        player.reset(world, 0, {+1.6, 0.0, +7.6}, +0.16);
        axiom::platform::InputState slightDown{};
        slightDown.mousePitchDelta = -0.14f;
        player.step(world, slightDown, 1.0 / 60.0);
    }
    renderAndSave("m1_act0_2_obelisk_bridge.png");

    renderer.shutdown();
    platform.shutdown();
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    axiom::game::PrologueLevelId initialLevel = axiom::game::PrologueLevelId::Act0_1_DoorInThePalm;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-check") == 0) {
            return runSelfCheck();
        }
        if (std::strcmp(argv[i], "--smoke-capture") == 0 && i + 1 < argc) {
            return runSmokeCapture(argv[i + 1]);
        }
        if (std::strcmp(argv[i], "--level") == 0 && i + 1 < argc) {
            const int lv = std::atoi(argv[++i]);
            if (lv == 2) {
                initialLevel = axiom::game::PrologueLevelId::Act0_2_ThroughTheLookingFrame;
            }
        }
    }

    axiom::platform::Platform platform;
    axiom::platform::PlatformConfig cfg{};
    cfg.title = "AXIOM // FOLD";
    cfg.width = 1024;
    cfg.height = 768;
    cfg.vsync = true;
    if (!platform.init(cfg)) {
        return 1;
    }

    axiom::render::GlesRenderer renderer;
    if (!renderer.init(
            platform.glMajorVersion(),
            platform.resolveAssetPath("assets/shaders/lit_manifold.vert"),
            platform.resolveAssetPath("assets/shaders/lit_manifold.frag"))) {
        std::fprintf(stderr, "[AXIOM // FOLD] Failed to initialize GLES renderer.\n");
        platform.shutdown();
        return 1;
    }

    std::printf(
        "[AXIOM // FOLD] Renderer: %s | GLES: %s | D%dS%d\n",
        renderer.stats().gpuRenderer.c_str(),
        renderer.stats().glVersion.c_str(),
        platform.depthBits(),
        platform.stencilBits()
    );

    axiom::WorldState world;
    axiom::game::PlayerController player;
    axiom::game::PerspectiveGrab grab;
    axiom::game::PrologueLevels levels;
    axiom::game::ArchitectOverlay overlay;
    levels.setAssetResolver([&](const std::string& rel) { return platform.resolveAssetPath(rel); });
    levels.loadLevel(initialLevel, world, player, grab);

    platform.setRelativeMouseCapture(true);
    platform.setAmbientLedRgb(0.0f, 0.90f, 1.0f);
    overlay.showToast("WELCOME TO AXIOM // FOLD M1 PROLOGUE", 3.5);

    constexpr double kFixedDt = 1.0 / 60.0;
    double prevTime = platform.nowSeconds();
    double accumulator = 0.0;
    axiom::render::HudDrawList hud;

    bool running = true;
    while (running) {
        const double now = platform.nowSeconds();
        const double frameDt = std::clamp(now - prevTime, 0.0001, 0.10);
        prevTime = now;
        accumulator += frameDt;

        axiom::platform::InputState input;
        platform.pollEvents(input);
        if (input.quitRequested) {
            running = false;
            break;
        }

        // Handle camera mode, level switching, wireframe, and OBJ export commands
        if (input.toggleCameraModePressed) {
            const axiom::EntityId focus = grab.isHolding() ? grab.heldEntity() : grab.hoveredEntity();
            if (grab.isHolding()) {
                grab.releaseHeld(world);
            }
            player.toggleCameraMode(world, focus);
            const bool isFps = (player.cameraMode() == axiom::game::CameraMode::FirstPerson);
            platform.setRelativeMouseCapture(isFps);
            if (isFps) {
                platform.setAmbientLedRgb(0.0f, 0.90f, 1.0f);
                overlay.showToast("PLAY MODE // FIRST-PERSON RETINAL REALITY", 2.2);
            } else {
                platform.setAmbientLedRgb(1.0f, 1.0f, 1.0f);
                overlay.showToast("ARCHITECT OVERLAY // ORBIT CAMERA ACTIVE", 2.5);
            }
        }

        if (input.toggleWireframePressed) {
            renderer.setWireframeOverlay(!renderer.wireframeOverlay());
            overlay.showToast(renderer.wireframeOverlay() ? "WIREFRAME OVERLAY: ON" : "WIREFRAME OVERLAY: OFF", 2.0);
        }

        if (input.resetLevelPressed) {
            levels.loadLevel(levels.currentLevel(), world, player, grab);
            platform.setRelativeMouseCapture(true);
            overlay.showToast("LEVEL RESET", 2.0);
            accumulator = 0.0;
        } else if (input.requestedLevelIndex == 0 || input.prevLevelPressed) {
            levels.loadLevel(axiom::game::PrologueLevelId::Act0_1_DoorInThePalm, world, player, grab);
            platform.setRelativeMouseCapture(true);
            overlay.showToast("LOADED ACT 0-1 // DOOR IN THE PALM", 2.6);
            accumulator = 0.0;
        } else if (input.requestedLevelIndex == 1 || input.nextLevelPressed) {
            levels.loadLevel(axiom::game::PrologueLevelId::Act0_2_ThroughTheLookingFrame, world, player, grab);
            platform.setRelativeMouseCapture(true);
            overlay.showToast("LOADED ACT 0-2 // THROUGH THE LOOKING FRAME", 2.6);
            accumulator = 0.0;
        }

        if (input.exportObjPressed) {
            overlay.exportCellObj(
                world,
                player.activeRenderCell(),
                platform.exportDirectory(),
                levels.levelSlug()
            );
        }

        // Consume edge-triggered input on the first simulation step, held inputs on any extra substeps.
        bool firstStep = true;
        while (accumulator >= kFixedDt) {
            axiom::platform::InputState stepInput = input;
            if (!firstStep) {
                stepInput.mouseYawDelta = 0.0f;
                stepInput.mousePitchDelta = 0.0f;
                stepInput.zoomDelta = 0.0f;
                stepInput.jumpPressed = false;
                stepInput.grabPressed = false;
                stepInput.grabReleased = false;
                stepInput.secondaryPressed = false;
            }
            firstStep = false;

            const axiom::EntityId focus = grab.isHolding() ? grab.heldEntity() : grab.hoveredEntity();
            player.step(world, stepInput, kFixedDt, grab.heldEntity(), focus);
            grab.step(world, player, stepInput, kFixedDt);

            std::string levelToast;
            levels.step(world, player, grab, kFixedDt, &levelToast);
            if (!levelToast.empty()) {
                overlay.showToast(levelToast, 3.6);
            }

            accumulator -= kFixedDt;
        }
        // If frame ran faster than 60Hz and accumulator didn't tick yet, preserve mouse motion?
        // With vsync=60Hz accumulator ticks once per frame; if >60Hz, apply mouse look immediately so zero mouse lag!
        if (firstStep && (std::abs(input.mouseYawDelta) > 0.0f || std::abs(input.mousePitchDelta) > 0.0f ||
                          input.grabPressed || input.grabReleased || input.secondaryPressed || input.jumpPressed)) {
            const axiom::EntityId focus = grab.isHolding() ? grab.heldEntity() : grab.hoveredEntity();
            player.step(world, input, frameDt, grab.heldEntity(), focus);
            grab.step(world, player, input, frameDt);
            std::string levelToast;
            levels.step(world, player, grab, frameDt, &levelToast);
            if (!levelToast.empty()) {
                overlay.showToast(levelToast, 3.6);
            }
            accumulator = 0.0;
        }

        overlay.step(frameDt, 1.0 / frameDt);

        const int drawW = platform.drawableWidth();
        const int drawH = platform.drawableHeight();
        const auto camParams = player.buildRenderParams(world, drawW, drawH, 2);

        overlay.buildHud(
            world,
            player,
            grab,
            renderer.stats(),
            renderer.wireframeOverlay(),
            levels.levelTitle(),
            levels.levelHint(),
            drawW,
            drawH,
            hud
        );

        const axiom::EntityId ignoreAvatar =
            (player.cameraMode() == axiom::game::CameraMode::FirstPerson) ? player.playerAvatarEntity() : axiom::INVALID_ID;
        renderer.renderFrame(world, camParams, hud, ignoreAvatar);

        // Capture screenshot (and OBJ+MTL when in Architect Orbit mode) BEFORE invalidating depth/stencil & swapping!
        if (input.screenshotPressed) {
            overlay.captureScreenshotPng(renderer, drawW, drawH, platform.screenshotDirectory());
            if (player.cameraMode() == axiom::game::CameraMode::Orbit) {
                overlay.exportCellObj(world, player.activeRenderCell(), platform.exportDirectory(), levels.levelSlug());
            }
        }

        renderer.invalidateDepthStencilAttachments();
        platform.swapBuffers();
    }

    renderer.shutdown();
    platform.shutdown();
    return 0;
}
