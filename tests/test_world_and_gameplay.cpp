#include "engine/render/PortalPass.h"
#include "engine/spatial/GeodesicRay.h"
#include "engine/world/WorldState.h"
#include "game/levels/PrologueLevels.h"
#include "game/mechanics/PerspectiveGrab.h"
#include "game/player/PlayerController.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace axiom;

int g_failures = 0;

void checkTrue(const char* name, bool cond) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", name);
        ++g_failures;
    }
}

void checkNear(const char* name, double actual, double expected, double tol = 1e-6) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tol) {
        std::fprintf(stderr, "[FAIL] %s: actual=%.9f expected=%.9f\n", name, actual, expected);
        ++g_failures;
    }
}

void testPortalMatricesAndVisibilityPruning() {
    WorldState world;
    const CellId c0 = world.addCell("room0", 0.0);
    const CellId c1 = world.addCell("room1", 0.0);

    const Mat4d f0 = math::translation({0.0, 1.5, -4.0});
    const Mat4d f1 = math::makePoseFrame(0.0, {3.0, 1.5, +5.0}, math::rotationY(math::kPi));
    const auto pair = world.addPortalPair(c0, c1, f0, f1, {1.0f, 1.5f}, {}, 1.0, +1, true);

    const PortalEdge& e01 = world.portals[pair.first];
    const Mat4d prod = e01.srcToDstMatrix * e01.dstToSrcMatrix;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            checkNear("Portal srcToDst * dstToSrc == I", prod(r, c), (r == c) ? 1.0 : 0.0, 1e-11);
        }
    }

    // Verify PortalPass finds the visible portal when looking toward -Z, and prunes it when looking +Z!
    render::CameraRenderParams cam{};
    cam.cell = c0;
    cam.cameraPosInCell = {0.0, 1.5, 0.0};
    cam.viewMatrix = Mat4d::identity();
    cam.projMatrix = math::curvedPerspective(0.0, math::degToRad(65.0), 4.0 / 3.0, 0.08, 60.0);
    cam.viewportWidth = 1024;
    cam.viewportHeight = 768;
    cam.maxPortalDepth = 2;

    const auto visibleFwd = render::PortalPass::collectVisiblePortals(world, cam);
    checkTrue("Portal visible when looking at it", visibleFwd.size() == 1);
    checkTrue("Portal scissor fits inside viewport",
              visibleFwd[0].scissorRect.area() >= 16 &&
              visibleFwd[0].scissorRect.w < 1024 &&
              visibleFwd[0].scissorRect.h < 768);

    // Rotate camera 180 deg to look away (+Z)
    cam.viewMatrix = math::rotationY(math::kPi);
    const auto visibleBack = render::PortalPass::collectVisiblePortals(world, cam);
    checkTrue("Portal culled when behind camera", visibleBack.empty());

    // Move camera eye right inside the doorway threshold (2 cm before crossing, < nearDist = 8 cm)
    // and verify Portal Pocket activates without near-plane culling!
    cam.cameraPosInCell = {0.0, 1.5, -3.98};
    cam.viewMatrix = math::invert4x4(math::translation(cam.cameraPosInCell));
    const auto visiblePocket = render::PortalPass::collectVisiblePortals(world, cam);
    checkTrue("Portal Pocket keeps portal visible at 2cm (< nearDist)",
              visiblePocket.size() == 1 && visiblePocket[0].usePortalPocket &&
              visiblePocket[0].scissorRect.w == 1024 && visiblePocket[0].scissorRect.h == 768);
}

void testPlaythroughAct01AndAct02() {
    WorldState world;
    game::PlayerController player;
    game::PerspectiveGrab grab;
    game::PrologueLevels levels;

    // =========================================================================
    // PART 1: Complete Act 0-1 ("Door in the Palm")
    // =========================================================================
    levels.loadLevel(game::PrologueLevelId::Act0_1_DoorInThePalm, world, player, grab);
    checkTrue("Act 0-1 starts with sealed north wall", !levels.isDoorCarved01());

    // Move near central pedestal (z = +2.75), pitch down slightly to aim at the miniature brass arch
    player.reset(world, 0, {0.0, 0.0, +2.75}, 0.0);
    {
        platform::InputState aimDown{};
        aimDown.mousePitchDelta = -0.34f;
        player.step(world, aimDown, 1.0 / 60.0);

        platform::InputState pressGrab{};
        pressGrab.grabPressed = true;
        pressGrab.grabHeld = true;
        grab.step(world, player, pressGrab, 1.0 / 60.0);
        checkTrue("Grabbed palm-sized brass arch in Act 0-1", grab.isHolding());

        // Step back to z = +4.6 and pitch back level toward the North Wall dashed target outline
        player.mutableCapsule().pose.frame = math::makePoseFrame(0.0, {0.0, 0.0, +4.6}, Mat4d::identity());
        platform::InputState aimLevel{};
        aimLevel.mousePitchDelta = +0.34f;
        aimLevel.grabHeld = true;
        player.step(world, aimLevel, 1.0 / 60.0, grab.heldEntity());
        grab.step(world, player, aimLevel, 0.30);
        levels.step(world, player, grab, 1.0 / 60.0);

        const double archScale = (grab.heldEntity() < world.entities.size())
                                     ? world.entities[grab.heldEntity()].pose.uniformScale
                                     : 0.0;
        checkTrue("Retinal Forced Perspective enlarged mini-arch > 7x", archScale > 7.0);

        // Release to carve the North Wall via ArchBuilder & open the Stencil Portal!
        platform::InputState release{};
        release.grabHeld = false;
        release.grabReleased = true;
        grab.step(world, player, release, 1.0 / 60.0);
        levels.step(world, player, grab, 1.0 / 60.0);
        checkTrue("Act 0-1 North Wall carved & Stencil Portal activated", levels.isDoorCarved01());
    }

    // Walk forward (+moveY) straight through the newly carved North Wall portal into Cell 1 until Act 0-2 loads!
    bool transitionedTo02 = false;
    for (int tick = 0; tick < 240; ++tick) {
        platform::InputState walkFwd{};
        walkFwd.moveY = 1.0f;
        player.step(world, walkFwd, 1.0 / 60.0);
        grab.step(world, player, walkFwd, 1.0 / 60.0);
        if (levels.step(world, player, grab, 1.0 / 60.0)) {
            transitionedTo02 = true;
            break;
        }
    }
    checkTrue("Walking through carved portal transitions to Act 0-2",
              transitionedTo02 && levels.currentLevel() == game::PrologueLevelId::Act0_2_ThroughTheLookingFrame);

    // =========================================================================
    // PART 2: Complete Act 0-2 ("Through the Looking Frame")
    // =========================================================================
    // Position player in front of the 0.6m x 0.6m observation window on West Wall (-6.0, 1.56, +7.2) looking West (-X)
    player.reset(world, 0, {-4.85, 0.0, +7.20}, +0.5 * math::kPi);

    // Verify cross-portal GeodesicRay hits the 15m Obelisk inside Cell 1!
    const auto crossHit = spatial::GeodesicRay::cast(world, 0, player.eyePositionInCell(), player.eyeForwardInCell());
    checkTrue("GeodesicRay traverses 0.6m x 0.6m window into Cell 1",
              crossHit.hit && crossHit.portalHops == 1 && crossHit.hitCell == 1);

    // Grab the 15m Obelisk through the window!
    {
        platform::InputState pressGrab{};
        pressGrab.grabPressed = true;
        pressGrab.grabHeld = true;
        grab.step(world, player, pressGrab, 1.0 / 60.0);
        checkTrue("Grabbed 15m Obelisk through small window", grab.isHolding());
        const EntityId obId = grab.heldEntity();
        checkTrue("Obelisk initially in Cell 1", world.entities[obId].pose.cell == 1);

        // Turn into Cell 0 South Platform and look down at floor to pull & shrink Obelisk into Cell 0!
        player.reset(world, 0, {0.0, 0.0, +7.6}, 0.0);
        platform::InputState lookFloor{};
        lookFloor.mousePitchDelta = -0.82f;
        lookFloor.grabHeld = true;
        player.step(world, lookFloor, 1.0 / 60.0, obId);
        for (int k = 0; k < 18; ++k) {
            platform::InputState holdTick{};
            holdTick.grabHeld = true;
            grab.step(world, player, holdTick, 1.0 / 60.0);
        }

        checkTrue("Obelisk seamlessly relocated into Cell 0", world.entities[obId].pose.cell == 0);
        checkTrue("Obelisk shrunk into portable bar (< 0.22x)", world.entities[obId].pose.uniformScale < 0.22);

        platform::InputState release{};
        release.grabHeld = false;
        release.grabReleased = true;
        grab.step(world, player, release, 1.0 / 60.0);
        levels.step(world, player, grab, 1.0 / 60.0);

        // Step slightly forward to the shrunk bar, re-grab it, and aim across the 8m chasm to enlarge into a bridge!
        const Vec3d barPos = world.entities[obId].pose.frame.col(3).xyz();
        player.reset(world, 0, {0.0, 0.0, barPos.z + 1.15}, 0.0);
        platform::InputState aimAtBar{};
        const Vec3d toBar = (barPos - player.eyePositionInCell()).normalized();
        aimAtBar.mousePitchDelta = static_cast<float>(std::asin(std::clamp(toBar.y, -1.0, 1.0)));
        player.step(world, aimAtBar, 1.0 / 60.0);

        grab.step(world, player, pressGrab, 1.0 / 60.0);
        checkTrue("Re-grabbed shrunk monolith bar", grab.isHolding());

        // Aim straight ahead across the 8m chasm toward the North Sanctuary doorway!
        platform::InputState aimAcrossChasm{};
        aimAcrossChasm.mousePitchDelta = -aimAtBar.mousePitchDelta - 0.04f;
        aimAcrossChasm.grabHeld = true;
        player.step(world, aimAcrossChasm, 1.0 / 60.0, obId);
        for (int k = 0; k < 18; ++k) {
            platform::InputState holdTick{};
            holdTick.grabHeld = true;
            grab.step(world, player, holdTick, 1.0 / 60.0);
        }
        levels.step(world, player, grab, 1.0 / 60.0);

        checkTrue("Monolith enlarged across chasm (> 8.2m)", 15.0 * world.entities[obId].pose.uniformScale > 8.2);

        grab.step(world, player, release, 1.0 / 60.0);
        levels.step(world, player, grab, 1.0 / 60.0);
        checkTrue("Monolith seated as chasm bridge", levels.isBridgePlaced02());
    }

    // Level player pitch and walk straight north across the 8m chasm bridge into Cell 2 Victory Sanctuary!
    player.reset(world, 0, {0.0, 0.15, +6.2}, 0.0);
    for (int tick = 0; tick < 320 && !levels.isPrologueCompleted(); ++tick) {
        platform::InputState walkNorth{};
        walkNorth.moveY = 1.0f;
        player.step(world, walkNorth, 1.0 / 60.0);
        grab.step(world, player, walkNorth, 1.0 / 60.0);
        levels.step(world, player, grab, 1.0 / 60.0);
    }
    checkTrue("Walked across Obelisk bridge into Cell 2 & completed M1 Prologue",
              levels.isPrologueCompleted() && player.capsule().pose.cell == 2);

    // Verify Orbit / Pan / ZoomToFit camera switching works cleanly
    player.toggleCameraMode(world);
    checkTrue("Switched to Architect Orbit camera mode", player.cameraMode() == game::CameraMode::Orbit);
    player.zoomToFit(world);
    checkTrue("ZoomToFit produces finite positive orbit distance",
              std::isfinite(player.orbitDistance()) && player.orbitDistance() > 0.8);
}

} // namespace

int main() {
    testPortalMatricesAndVisibilityPruning();
    testPlaythroughAct01AndAct02();

    if (g_failures != 0) {
        std::fprintf(stderr, "World & Gameplay test suite failed with %d error(s).\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("[PASS] All M1 World, PortalPass, GeodesicRay, Forced Perspective & Act 0-1/0-2 playthrough tests verified.\n");
    return EXIT_SUCCESS;
}
