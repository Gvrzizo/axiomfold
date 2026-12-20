#pragma once
#include "game/levels/PrintBuilder.h"

namespace axiom::game::eclipse {

// One set of exterior elevations, with a separate upright metric frame
// for each of the four sides. The seal hangs under the upper span.
struct Circuit {
    CellId right,upper,span,left;
    WhiteCourt hall;
    SplitBridge split;
    EntityId leaf=INVALID_ID;
};

Circuit buildCircuit(WorldState&,render::Illustration&);
EntityId seal(Builder&,bool handle=false);
void mountWalks(WorldState&,Circuit&);

} // namespace axiom::game::eclipse

namespace axiom::game::eclipse {
constexpr Vec3d hinge{15.2,0,-1.79};
constexpr double leafSide=3.80, leafHalf=.064;
Mat4d leafPose(double angle);
double sweepLeaf(double angle,double delta,Vec3d feet,double radius);
} // namespace axiom::game::eclipse
