#pragma once

#include "engine/world/WorldState.h"

namespace axiom::game::solstice {
constexpr double railZ = 0.47;
constexpr double leafWidth = 1.80;
constexpr double leafDepth = 0.22;
constexpr double leafHeight = 1.425;
constexpr double hubHeight = .77;
constexpr double travel = 2.16;
constexpr double avenue = 10.5;
constexpr double foldZ = -12;
constexpr Vec3d entrance{0, 0, 10.6};

// Return the sliding screen and optionally the separate rotating grip on its axle.
EntityId build(WorldState &world, EntityId *pull = nullptr);
} // namespace axiom::game::solstice
