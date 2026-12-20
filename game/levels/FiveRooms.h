#pragma once

#include "engine/geometry/ArchBuilder.h"
#include "engine/world/WorldState.h"

namespace axiom::game::meridian {

struct Rooms {
    CellId a, b, c, d, e;
    // Local +Z points into E. The other ends of these openings belong to the exterior.
    geometry::PortalAnchor feed, press, terrace;
};

// The outside walk in cell 0 meets the wall centre lines at x,z = +/-10.
Rooms buildFiveRooms(WorldState &world);

} // namespace axiom::game::meridian
