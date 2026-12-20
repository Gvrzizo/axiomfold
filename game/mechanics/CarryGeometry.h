#pragma once

#include "engine/spatial/PortalSweep.h"

namespace axiom::game::cargo {

struct Placement {
    ManifoldPose pose;
    PortalId split = INVALID_ID;
};

ManifoldPose through(const ManifoldPose &pose, const PortalEdge &edge);
Vec4d boundary(const PortalEdge &edge);

// Translation in the item's current cell, yaw around the centre. Only an
// actual centre crossing can transfer the authoritative pose to a new cell.
struct Motion {
    Placement placement;
    std::vector<PortalId> crossings;
    bool blocked = false;
};

struct Environment {
    const WorldState &world;
    const spatial::CapsuleState &body;
    EntityId id, other;
    Vec3d half;

    Motion move(Placement start, Vec3d travel, double yaw = 0) const;
    bool balanced(Placement at, bool fixedOnly = false) const;
    bool underfoot(Placement at) const;
    bool clear(Placement at) const;
};

} // namespace axiom::game::cargo
