#pragma once

#include "engine/platform/Platform.h"
#include "engine/world/WorldState.h"
#include "game/player/PlayerController.h"

namespace axiom::game {

class PerspectiveGrab {
public:
    void reset(WorldState& world);

    // Updates hover detection, cross-portal retinal-locked scaling (`s' = s * s_K(d') / s_K(d)`),
    // penetration-free OBB surface contact placement, and seamless cross-portal entity relocation.
    void step(
        WorldState& world,
        const PlayerController& player,
        const platform::InputState& input,
        double dt
    );

    bool isHolding() const { return heldEntity_ != INVALID_ID; }
    EntityId heldEntity() const { return heldEntity_; }
    EntityId hoveredEntity() const { return hoveredEntity_; }
    EntityId justReleasedEntity() const { return justReleasedEntity_; }

    double currentScaleRatio() const { return liveScaleRatio_; }
    double currentHoldDistance() const { return liveHoldDistance_; }

    // Programmatically grab or release (also useful for deterministic CPU unit tests).
    bool tryGrabHovered(WorldState& world, const PlayerController& player);
    void releaseHeld(WorldState& world);

private:
    EntityId hoveredEntity_ = INVALID_ID;
    EntityId heldEntity_ = INVALID_ID;
    EntityId justReleasedEntity_ = INVALID_ID;

    double grabInitialDist_ = 1.0;
    double grabInitialScaleInStart_ = 1.0;
    int grabInitialParityInStart_ = +1;
    Vec3d grabRayInEye_{0.0, 0.0, -1.0};
    Mat4d grabRotInEye_ = Mat4d::identity();
    Mat4d manualRotOffset_ = Mat4d::identity();

    double holdElapsed_ = 0.0;
    bool armedClickRelease_ = false;
    double liveScaleRatio_ = 1.0;
    double liveHoldDistance_ = 1.0;
};

} // namespace axiom::game
