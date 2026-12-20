#pragma once

#include "game/levels/FiveRooms.h"

namespace axiom::game::meridian {

struct Harbour {
    EntityId beam, seal;
    PortalId feed, press, terrace;
};

// A single exterior cell surrounds all four bays. The foot of the workshop
// and both openings on the high quay are independent views into room E.
Harbour buildHarbour(WorldState &world, const Rooms &rooms);

} // namespace axiom::game::meridian
