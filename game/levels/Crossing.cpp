#include "game/levels/Crossing.h"
#include <algorithm>
#include <cmath>

namespace axiom::game::eclipse {
using namespace render;

void buildNightBridge(WorldState&,Illustration&,Crossing&);

Crossing buildCrossing(WorldState& w,Illustration& ink) {
    for (auto name : {"ivory","cobalt","vermilion","gold","ink","ochre","silk","bird",
                      "water","porcelain","indigo"}) {
        Material m;
        m.name=name;
        m.gridStrength=0;
        m.shininess=36;
        w.addMaterial(m);
    }
    Crossing c{};
    c.top=room(w,"White bridge");
    c.side=room(w,"Pavilion side");
    c.bottom=room(w,"Reverse face");
    c.pool=room(w,"Pool");
    int i=0;
    for(auto name:{"West","North","East","South","Overlook"}) c.bays[i++]=room(w,name);
    c.window=room(w,"Long window");
    c.edge=room(w,"Edge of the bridge");
    c.span=room(w,"Underside");
    c.returnBend=room(w,"Return");
    ink.quiet=true;
    ink.charts.resize(w.cells.size());
    for(auto& p:ink.charts) p.solarSlope={5,5}; // clear daylight before the night hall
    for(auto id:{c.top,c.side,c.bottom}) {
        auto& p=ink.charts[id];
        p.exterior=true;
        p.city=c.top;
        p.lens=Lens::Estuary;
        w.cells[id].daylight=(id==c.top);
    }
    w.cells[c.top].sunShadowSize=1280;
    w.cells[c.top].sunDirection={.736f,.656f,-.485f};
    const auto sun=w.cells[c.top].sunDirection.toDouble().normalized();
    // Project the long eaves parallel to a texel column. Both coordinates
    // are constant along a sun ray. Height orders the blockers on that ray.
    const Vec3d u{1,-sun.x/sun.y,0}, v{0,-sun.z/sun.y,1};
    ink.lightProjection=math::scaleMatrix(1./25,1./27,1./80)*
        math::fromBasisAndOrigin(u,v,{0,-1,0},{}).transposed()*math::translation({6,0,18});
    buildWhiteBridge(w,ink,c);
    buildPoolWalk(w,ink,c);
    join(w,c.toPool,c.fromBridge);
    join(w,c.fromBay,c.overlook);
    buildNightBridge(w,ink,c);
    return c;
}

Mat4d gatePose(double a) {
    return math::translation(hinge)*math::rotationY(a);
}

double pushGate(double angle,double dt,Vec3d feet,double radius,Vec3d motion,int manual) {
    // Here the walk runs along +X. The earlier door swung toward -X.
    // Reflect the contact in the bearing plane to reuse its swept clearance.
    const Vec3d p=feet-hinge;
    double speed=manual*1.04;
    if(!manual) {
        const Vec3d normal{std::cos(angle),0,-std::sin(angle)};
        const Vec3d along{-normal.z,0,normal.x};
        const double arm=p.dot(along),gap=p.dot(normal);
        const double pushing=motion.dot(normal);
        // Press the broad face. Moving back, or walking parallel, does no work.
        if(arm<.25 || arm>leafSide || std::abs(gap)>radius+leafHalf+.016 ||
           gap*pushing>=0 || std::abs(pushing)<.02) return angle;
        speed=std::clamp(5.4*pushing/std::max(arm,.7),-1.55,1.55);
    }
    feet.x=2*hinge.x-feet.x;
    return sweepLeaf(angle,speed*dt,feet,radius);
}
} // namespace axiom::game::eclipse
