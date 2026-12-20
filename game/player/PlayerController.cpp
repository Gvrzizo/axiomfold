#include "game/player/PlayerController.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {

void PlayerController::reset(
    const WorldState& world,
    CellId startCell,
    const Vec3d& startFeetPos,
    double startYawRadians
) {
    mode_ = CameraMode::FirstPerson;
    capsule_ = spatial::CapsuleState{};
    capsule_.pose.cell = startCell;
    capsule_.pose.uniformScale = 1.0;
    capsule_.pose.parity = +1;
    const double K = (startCell < world.cells.size()) ? world.cells[startCell].curvatureK : 0.0;
    capsule_.pose.frame = math::orthonormalizeFrame(K, math::makePoseFrame(K, startFeetPos, math::rotationY(startYawRadians)));
    capsule_.velocity = {0.0, 0.0, 0.0};
    capsule_.grounded = true;
    pitch_ = 0.0;

    orbitCell_ = startCell;
    orbitTarget_ = startFeetPos + Vec3d{0.0, 1.4, -3.5};
    orbitYaw_ = startYawRadians + 0.45;
    orbitPitch_ = -0.45;
    orbitDistance_ = 11.0;
}

Vec3d PlayerController::eyePositionInCell() const {
    const Vec3d feet = capsule_.pose.frame.col(3).xyz();
    return feet + Vec3d{0.0, capsule_.baseEyeHeight * capsule_.pose.uniformScale, 0.0};
}

Mat4d PlayerController::eyeRotationInCell() const {
    Mat4d bodyRot = capsule_.pose.frame;
    bodyRot.setCol(3, {0.0, 0.0, 0.0, 1.0});
    return bodyRot * math::rotationX(pitch_);
}

Vec3d PlayerController::eyeForwardInCell() const {
    const Mat4d rot = eyeRotationInCell();
    // Right-handed OpenGL camera looks along -Z column.
    return (-rot.col(2).xyz()).normalized();
}

void PlayerController::setCameraMode(CameraMode mode, const WorldState& world, EntityId focusEntity) {
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    if (mode_ == CameraMode::Orbit) {
        orbitCell_ = capsule_.pose.cell;
        if (focusEntity < world.entities.size() && world.entities[focusEntity].pose.cell == orbitCell_) {
            zoomToFit(world, focusEntity);
        } else {
            orbitTarget_ = eyePositionInCell() + eyeForwardInCell() * (4.0 * capsule_.pose.uniformScale);
            orbitTarget_.y = std::max(orbitTarget_.y, 1.2);
            orbitDistance_ = 10.5 * capsule_.pose.uniformScale;
            orbitPitch_ = -0.45;
        }
    }
}

void PlayerController::toggleCameraMode(const WorldState& world, EntityId focusEntity) {
    setCameraMode(
        (mode_ == CameraMode::FirstPerson) ? CameraMode::Orbit : CameraMode::FirstPerson,
        world,
        focusEntity
    );
}

void PlayerController::zoomToFit(const WorldState& world, EntityId focusEntity) {
    if (orbitCell_ >= world.cells.size()) {
        return;
    }

    math::AABB box{};
    if (focusEntity < world.entities.size() &&
        world.entities[focusEntity].pose.cell == orbitCell_ &&
        world.entities[focusEntity].meshId < world.meshes.size()) {
        const Entity& ent = world.entities[focusEntity];
        const Mat4d M = ent.localModelMatrix();
        const math::AABB& lb = world.meshes[ent.meshId].localBounds;
        if (lb.valid()) {
            for (int m = 0; m < 8; ++m) {
                const Vec4d c{
                    (m & 1) ? lb.max.x : lb.min.x,
                    (m & 2) ? lb.max.y : lb.min.y,
                    (m & 4) ? lb.max.z : lb.min.z,
                    1.0,
                };
                box.expand(Vec3f::fromDouble((M * c).xyz()));
            }
        }
    } else {
        for (EntityId eid : world.cells[orbitCell_].entities) {
            if (eid == avatarEntityId_ || eid >= world.entities.size()) continue;
            const Entity& ent = world.entities[eid];
            if (!ent.visible || ent.backdrop || ent.meshId >= world.meshes.size()) continue;
            const Mat4d M = ent.localModelMatrix();
            const math::AABB& lb = world.meshes[ent.meshId].localBounds;
            if (!lb.valid()) continue;
            for (int m = 0; m < 8; ++m) {
                const Vec4d c{
                    (m & 1) ? lb.max.x : lb.min.x,
                    (m & 2) ? lb.max.y : lb.min.y,
                    (m & 4) ? lb.max.z : lb.min.z,
                    1.0,
                };
                box.expand(Vec3f::fromDouble((M * c).xyz()));
            }
        }
    }

    if (box.valid()) {
        orbitTarget_ = box.center().toDouble();
        const double radius = std::max<double>(box.boundingRadius(), 0.75);
        const double halfFov = math::degToRad(65.0) * 0.5;
        orbitDistance_ = std::clamp((radius / std::sin(halfFov)) * 1.10, 0.8, 65.0);
    }
}

void PlayerController::step(
    WorldState& world,
    const platform::InputState& input,
    double dt,
    EntityId heldEntityIgnore,
    EntityId focusEntityForFit
) {
    if (dt <= 0.0) {
        return;
    }

    if (mode_ == CameraMode::FirstPerson) {
        const double stickLookSpeed = 2.45;
        const double yawDelta = static_cast<double>(input.mouseYawDelta) +
                                static_cast<double>(input.stickLookX) * stickLookSpeed * dt;
        const double pitchDelta = static_cast<double>(input.mousePitchDelta) +
                                  static_cast<double>(input.stickLookY) * stickLookSpeed * dt;

        // Apply yaw in player's local tangent frame (parity-aware so mirror portals reverse right/left naturally!).
        if (std::abs(yawDelta) > 1e-9) {
            capsule_.pose.frame = capsule_.pose.frame * math::rotationY(static_cast<double>(capsule_.pose.parity) * yawDelta);
        }
        const double maxPitch = math::degToRad(87.0);
        pitch_ = std::clamp(pitch_ + pitchDelta, -maxPitch, +maxPitch);

        const Vec3d right = capsule_.pose.frame.col(0).xyz().normalized();
        const Vec3d forward = (-capsule_.pose.frame.col(2).xyz()).normalized();

        const double moveSpeed = 5.4 * capsule_.pose.uniformScale;
        const Vec3d wishVel = (right * static_cast<double>(input.moveX) +
                               forward * static_cast<double>(input.moveY)) * moveSpeed;

        capsule_.velocity.x = wishVel.x;
        capsule_.velocity.z = wishVel.z;

        const double gravity = 15.5 * capsule_.pose.uniformScale;
        const double jumpSpeed = 6.2 * capsule_.pose.uniformScale;
        if (capsule_.grounded && input.jumpPressed) {
            capsule_.velocity.y = jumpSpeed;
            capsule_.grounded = false;
        } else {
            capsule_.velocity.y = std::max(capsule_.velocity.y - gravity * dt, -28.0 * capsule_.pose.uniformScale);
        }

        spatial::PortalSweep::stepCapsule(world, capsule_, dt, heldEntityIgnore);
        orbitCell_ = capsule_.pose.cell;
    } else {
        // Architect Overlay Orbit / Pan / ZoomToFit inspection controller.
        const double stickOrbitSpeed = 2.2;
        const bool panDrag = input.mouseMiddleDown || (input.mouseLeftDown && input.shiftDown);
        const bool orbitDrag = input.mouseLeftDown && !input.shiftDown;

        if (orbitDrag) {
            orbitYaw_ += static_cast<double>(input.mouseYawDelta) * 1.35;
            orbitPitch_ = std::clamp(
                orbitPitch_ + static_cast<double>(input.mousePitchDelta) * 1.35,
                -math::degToRad(86.0),
                math::degToRad(86.0)
            );
        }
        orbitYaw_ += static_cast<double>(input.stickLookX) * stickOrbitSpeed * dt;
        orbitPitch_ = std::clamp(
            orbitPitch_ + static_cast<double>(input.stickLookY) * stickOrbitSpeed * dt,
            -math::degToRad(86.0),
            math::degToRad(86.0)
        );

        const double zoom = input.zoomDelta + input.zoomAxis * 4.8 * dt;
        if (std::abs(zoom) > 1e-5) {
            orbitDistance_ = std::clamp(
                orbitDistance_ * std::exp(-zoom * 0.16),
                0.65,
                65.0
            );
        }

        const Mat4d camRot = math::rotationY(orbitYaw_) * math::rotationX(orbitPitch_);
        const Vec3d camRight = camRot.col(0).xyz();
        const Vec3d camUp = camRot.col(1).xyz();
        Vec3d flatForward = (-camRot.col(2).xyz());
        flatForward.y = 0.0;
        if (flatForward.lengthSq() > 1e-6) {
            flatForward = flatForward.normalized();
        } else {
            flatForward = {0.0, 0.0, -1.0};
        }

        const double panSpeed = std::max(3.0, orbitDistance_ * 0.75);
        orbitTarget_ += (camRight * static_cast<double>(input.moveX) +
                         flatForward * static_cast<double>(input.moveY)) * (panSpeed * dt);

        if (panDrag) {
            const double dragScale = orbitDistance_ * 0.45;
            orbitTarget_ += camRight * static_cast<double>(input.mouseYawDelta) * dragScale;
            orbitTarget_ -= camUp * static_cast<double>(input.mousePitchDelta) * dragScale;
        }

        if (input.secondaryPressed) {
            zoomToFit(world, focusEntityForFit);
        }
    }

    // Update FPS player avatar visibility/pose so Orbit camera shows where the player is standing!
    if (avatarEntityId_ < world.entities.size()) {
        Entity& avatar = world.entities[avatarEntityId_];
        avatar.visible = (mode_ == CameraMode::Orbit);
        if (avatar.pose.cell != capsule_.pose.cell) {
            world.relocateEntityCell(avatarEntityId_, capsule_.pose.cell);
        }
        avatar.pose = capsule_.pose;
        const Vec3d feet = capsule_.pose.frame.col(3).xyz();
        Mat4d rot = capsule_.pose.frame;
        rot.setCol(3, {0.0, 0.0, 0.0, 1.0});
        const double K = (capsule_.pose.cell < world.cells.size()) ? world.cells[capsule_.pose.cell].curvatureK : 0.0;
        avatar.pose.frame = math::makePoseFrame(
            K,
            feet + Vec3d{0.0, 0.85 * capsule_.pose.uniformScale, 0.0},
            rot
        );
    }
}

render::CameraRenderParams PlayerController::buildRenderParams(
    const WorldState& world,
    int viewportWidth,
    int viewportHeight,
    int maxPortalDepth
) const {
    render::CameraRenderParams params{};
    params.viewportWidth = std::max(viewportWidth, 1);
    params.viewportHeight = std::max(viewportHeight, 1);
    params.fovYRadians = math::degToRad(65.0);
    params.maxPortalDepth = maxPortalDepth;

    const double aspect = static_cast<double>(params.viewportWidth) / static_cast<double>(params.viewportHeight);

    if (mode_ == CameraMode::FirstPerson) {
        params.cell = capsule_.pose.cell;
        params.parity = capsule_.pose.parity;
        const double K = (params.cell < world.cells.size()) ? world.cells[params.cell].curvatureK : 0.0;
        const double s = capsule_.pose.uniformScale;
        const Vec3d eye = eyePositionInCell();
        const Mat4d eyeRot = eyeRotationInCell();
        const Mat4d camFrame = math::makePoseFrame(K, eye, eyeRot) * math::scaleMatrix(s, s, s);

        params.cameraPosInCell = eye;
        params.nearDist = 0.07;
        // viewMatrix measures distances in body lengths. Keep the whole building in
        // range even when a repeated scale loop makes the viewer very small.
        const bool outdoor = params.cell < world.cells.size() && world.cells[params.cell].daylight;
        params.farDist = (outdoor ? 180.0 : 90.0) / std::min(1.0, s);
        params.viewMatrix = math::invert4x4(camFrame);
        params.projMatrix = math::curvedPerspective(K, params.fovYRadians, aspect, params.nearDist, params.farDist);
    } else {
        params.cell = orbitCell_;
        params.parity = +1;
        const double K = (params.cell < world.cells.size()) ? world.cells[params.cell].curvatureK : 0.0;
        const Mat4d orbitRot = math::rotationY(orbitYaw_) * math::rotationX(orbitPitch_);
        const Vec3d camPos = orbitTarget_ + orbitRot.col(2).xyz() * orbitDistance_;
        const Mat4d camFrame = math::makePoseFrame(K, camPos, orbitRot);

        params.cameraPosInCell = camPos;
        params.nearDist = 0.08;
        params.farDist = 140.0;
        params.architecturalCutaway = true;
        params.viewMatrix = math::invert4x4(camFrame);
        params.projMatrix = math::curvedPerspective(K, params.fovYRadians, aspect, params.nearDist, params.farDist);
    }

    return params;
}

} // namespace axiom::game
