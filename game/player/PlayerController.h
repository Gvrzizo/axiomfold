#pragma once

#include "engine/platform/Platform.h"
#include "engine/render/PortalPass.h"
#include "engine/spatial/PortalSweep.h"
#include "engine/world/WorldState.h"

namespace axiom::game {

enum class CameraMode : uint8_t {
    FirstPerson = 0,
    Orbit = 1,
};

class PlayerController {
public:
    void reset(const WorldState& world, CellId startCell, const Vec3d& startFeetPos, double startYawRadians = 0.0);

    CameraMode cameraMode() const { return mode_; }
    void setCameraMode(CameraMode mode, const WorldState& world, EntityId focusEntity = INVALID_ID);
    void toggleCameraMode(const WorldState& world, EntityId focusEntity = INVALID_ID);

    // Executes one fixed-timestep simulation tick (`dt` seconds).
    void step(
        WorldState& world,
        const platform::InputState& input,
        double dt,
        EntityId heldEntityIgnore = INVALID_ID,
        EntityId focusEntityForFit = INVALID_ID
    );

    // Fits Orbit camera around `focusEntity` (if valid) or the entire current Cell.
    void zoomToFit(const WorldState& world, EntityId focusEntity = INVALID_ID);

    // FPS eye origin and unit forward (-Z) ray in the player's authoritative Cell.
    Vec3d eyePositionInCell() const;
    Vec3d eyeForwardInCell() const;
    Mat4d eyeRotationInCell() const;

    const spatial::CapsuleState& capsule() const { return capsule_; }
    spatial::CapsuleState& mutableCapsule() { return capsule_; }

    double orbitDistance() const { return orbitDistance_; }
    CellId activeRenderCell() const {
        return (mode_ == CameraMode::Orbit) ? orbitCell_ : capsule_.pose.cell;
    }

    render::CameraRenderParams buildRenderParams(
        const WorldState& world,
        int viewportWidth,
        int viewportHeight,
        int maxPortalDepth = 2
    ) const;

    void setPlayerAvatarEntity(EntityId avatarId) { avatarEntityId_ = avatarId; }
    EntityId playerAvatarEntity() const { return avatarEntityId_; }

private:
    CameraMode mode_ = CameraMode::FirstPerson;
    spatial::CapsuleState capsule_{};
    double pitch_ = 0.0; // [-87 deg, +87 deg]

    // Orbit / Pan / ZoomToFit inspection camera state
    CellId orbitCell_ = 0;
    Vec3d orbitTarget_{0.0, 1.5, 0.0};
    double orbitYaw_ = 0.45;
    double orbitPitch_ = -0.42;
    double orbitDistance_ = 10.0;

    EntityId avatarEntityId_ = INVALID_ID;
};

} // namespace axiom::game
