#pragma once

#include "engine/render/Illustration.h"

namespace axiom::game::eclipse {

struct Opening {
    CellId cell;
    Vec3d foot, inward;
    double width=3, height=3.4;
};

struct WhiteCourt {
    CellId court,a,b,c,d;
    Opening entrance,aToE,dToE;
};
struct SplitBridge {
    CellId e;
    Opening toD,toA,toDeck;
};

CellId room(WorldState& world,const char* name);
void join(WorldState& world, Opening a, Opening b);
WhiteCourt buildWhiteCourt(WorldState& world);
SplitBridge buildSplitBridge(WorldState& world);

// Local right-handed building coordinates. Each run is baked to one indexed
// batch, with collision and illumination specified independently at finish().
class Builder {
public:
    WorldState& world;
    CellId cell;
    geometry::MeshData mesh;
    Builder(WorldState& w,CellId c) : world(w),cell(c) {}
    void box(Vec3d center,Vec3d size,render::Pigment m=render::Ivory,double yaw=0);
    void face(Vec3d a,Vec3d b,Vec3d c,Vec3d d,render::Pigment m=render::Ivory);
    void tower(Vec3d base,double radius,int sign=1,render::Pigment cap=render::Vermilion);
    void arcade(Vec3d firstPier,double span,int count,double depth,double legs,int sign=1,
                render::Pigment m=render::Ivory,double yaw=0);
    void flag(Vec3d top,double width,double height,double phase,double yaw=0,bool notch=false);
    void birds(Vec3d center,int count=10,double span=7);
    EntityId finish(const char* name,bool solid=true,bool shadow=true,bool moving=false);
};

void flight(Builder& b,Vec3d a,Vec3d end,int steps,double h=.76);
} // namespace axiom::game::eclipse
