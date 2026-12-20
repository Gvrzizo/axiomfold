#pragma once

#include "game/levels/Colophon.h"
#include <array>

namespace axiom::game::eclipse {

// Each cell has its own walkable +Y. A common exterior chart keeps both
// faces of each bridge, including the moving gate, in one elevation.
struct Crossing {
    CellId top,side,bottom,pool;
    std::array<CellId,5> bays;
    CellId window,edge,span,returnBend;
    Vec3d start{};
    double bearing=0, pitch=0;
    Opening toPool{},fromBridge{},toWindow{},toReturn{},overlook{},fromBay{};
    EntityId leaf=INVALID_ID;
};

void buildWhiteBridge(WorldState&,render::Illustration&,Crossing&);
void buildPoolWalk(WorldState&,render::Illustration&,Crossing&);
Crossing buildCrossing(WorldState&,render::Illustration&);
double pushGate(double angle, double dt, Vec3d feet, double radius,
                Vec3d motion, int manual);
Mat4d gatePose(double angle);
} // namespace axiom::game::eclipse
