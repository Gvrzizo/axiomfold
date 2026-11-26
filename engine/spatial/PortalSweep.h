#pragma once

#include "engine/world/WorldState.h"

namespace axiom::spatial {

struct CapsuleState {
    ManifoldPose pose{};      // Authoritative cell, frame (col 3 = feet position in cell), scale, parity
    Vec3d velocity{0.0, 0.0, 0.0};
    double baseRadius = 0.32;
    double baseHeight = 1.70;
    double baseEyeHeight = 1.56;
    bool grounded = false;
    bool crossedPortalThisStep = false;
    PortalId lastCrossedPortal = INVALID_ID;
};

class PortalSweep {
public:
    // Advances a character capsule over `dt` seconds with collide-and-slide against cell geometry,
    // step-up assist over low architectural ledges/bridges, and seamless portal plane traversal.
    static void stepCapsule(
        const WorldState& world,
        CapsuleState& state,
        double dt,
        EntityId ignoreEntity = INVALID_ID
    );
};

} // namespace axiom::spatial
