#pragma once

#include "engine/geometry/MeshData.h"

namespace axiom::game {

// Origin at the bridge deck, looking north (-Z) at the face of the dial.
// The bridge itself is built by the court. Its 2.6 m width is clear through the dial.
geometry::MeshData makeHeliograph(const std::string& white, const std::string& blue, const std::string& gold);

} // namespace axiom::game
