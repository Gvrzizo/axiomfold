#pragma once

#include "engine/render/Illustration.h"

namespace axiom::game::eclipse {

constexpr double landing = 4.28212;
constexpr double deck = -13.15;
constexpr double lintel = -10.76;
constexpr double frameZ = 10;
constexpr double frameX = 1;
constexpr double pierOffset = 13.91;
constexpr double pierHalf = .59;
constexpr double crown = 14.91;

void buildCity(WorldState& world);

} // namespace axiom::game::eclipse
