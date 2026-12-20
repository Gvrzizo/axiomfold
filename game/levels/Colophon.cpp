#include "game/levels/Colophon.h"
#include "game/levels/EclipseCity.h"
#include <algorithm>
#include <cmath>

namespace axiom::game::eclipse {
using namespace render;

// Eight straight segments around the outside and eight around the aperture.
// Each face has its own two inlays. The cut edge has real thickness.
EntityId seal(Builder& b,bool handle) {
    // The new lintel is above eye level. Drop the sight-line slightly so
    // the sill can be seen even from the back of the lateral recess.
    const double opening=handle ? .59 : .495;
    auto at=[handle](int i,double r,double depth,bool hole) {
        double a=i*math::kPi/4, x=std::cos(a), y=std::sin(a);
        double norm=hole ? std::abs(x)+std::abs(y) : std::max(std::abs(x),std::abs(y));
        const double drop=hole && handle ? .174 : 0.;
        return Vec3d{depth,leafSide*.5*(1+r*y/norm)-drop,leafSide*.5*(1+r*x/norm)};
    };
    for(int i=0;i<8;++i) {
        const int j=i+1;
        for(int s:{-1,1}) {
            const int l=s>0?j:i, r=s>0?i:j;
            auto q=[&](int k,double radius,bool hole,bool inlay=false) {
                return at(k,radius,s*(leafHalf+(inlay?.004:0)),hole);
            };
            b.face(q(l,1,false),q(r,1,false),q(r,opening,true),q(l,opening,true),Cobalt);
            for(bool inner:{true,false}) for(double border:{0.,1.}) {
                const double outer=inner ? opening+.125-border*.060 : .95-border*.070;
                const double edge=outer-(inner?.034:.026);
                b.face(q(l,outer,inner,true),q(r,outer,inner,true),
                       q(r,edge,inner,true),q(l,edge,inner,true),Gold);
            }
        }
        for(bool hole:{false,true}) {
            const double r=hole?opening:1.;
            const int l=hole?j:i, k=hole?i:j;
            b.face(at(l,r,-leafHalf,hole),at(l,r,leafHalf,hole),
                   at(k,r,leafHalf,hole),at(k,r,-leafHalf,hole),Gold);
        }
    }
    if(handle) {
        // The plate is flush with the raised rim on both faces.
        for(double s:{-1.,1.}) {
            b.box({s*.066,1.45,3.46},{.009,1.32,.32},Porcelain);
            b.box({s*.071,1.45,3.56},{.005,1.27,.041},Gold);
            for(double h:{.90,2.00}) b.box({s*.071,h,3.425},{.006,.065,.065},Gold);
        }
    }
    return b.finish("Cobalt leaf with a diamond opening",true,false);
}

Circuit buildCircuit(WorldState& w,Illustration& print) {
    Circuit c{};
    c.right=room(w,"East turn");
    c.upper=room(w,"Crown walk");
    c.hall=buildWhiteCourt(w);
    c.split=buildSplitBridge(w);
    c.span=room(w,"Under the high bridge");
    c.left=room(w,"West turn");
    join(w,c.hall.aToE,c.split.toA);
    join(w,c.hall.dToE,c.split.toD);
    print.charts.assign(w.cells.size(),{});
    auto& court=print.charts[c.hall.court];
    court.lens=Lens::Well;
    court.center={0,31,0};
    for(auto id:{c.hall.court,c.hall.a,c.hall.b,c.hall.c,c.hall.d}) {
        print.charts[id].solarSlope={-.32f,.311f};
        print.charts[id].solarRadius=.051f;
    }
    court.half={4.55f,4.55f};
    auto& split=print.charts[c.split.e];
    split.lens=Lens::Split;
    split.center={1.39f,1,-6.1f};
    split.half={5.05f,3.55f};
    split.solarSlope={0,-.029f};
    split.solarRadius=.158f;
    split.silhouetteZ=split.center.z;
    w.cells[c.split.e].sunShadowSize=1024;
    const auto outside=[&](CellId id,Mat4d frame,Lens lens) {
        auto& p=print.charts[id];
        p.exterior=true;
        p.toCity=frame;
        p.lens=lens;
        const double top=crown-pierHalf;
        p.center=Vec3f::fromDouble({frameX,(top+deck)*.5,-frameZ});
        p.half={float(pierOffset-pierHalf),float((top-deck)*.5)};
        if(id) w.cells[id].daylight=false; // city coordinates share the exterior shadow map
    };
    outside(0,Mat4d::identity(),Lens::Window);
    outside(c.right,math::translation({21.25,4.5,-10})*math::rotationZ(math::kPi*.5),Lens::Window);
    auto& side=print.charts[c.right];
    side.center={19,1,-15.38f};
    side.half={4.5,15};
    outside(c.upper,math::translation({18.59,14.9,-10})*math::rotationZ(math::kPi),Lens::Window);
    auto& arch=print.charts[c.upper];
    arch.center={18.59f,11.5f,-21.57f};
    arch.half={32,23};
    arch.exposedEntrance=true;
    arch.silhouetteZ=-32.12f;
    outside(c.span,math::translation({0,6.85,-46})*math::rotationX(math::kPi),Lens::Reverse);
    auto& span=print.charts[c.span];
    span.silhouetteZ=-55.5f;
    span.secondCenter={-30.8f,0,-26.3f};
    span.secondHalf={15.15f,19.46f};
    outside(c.left,math::translation({-17.9,1,-10})*math::rotationZ(-math::kPi*.5),Lens::Reverse);
    auto& west=print.charts[c.left];
    west.center={-16.3f,1,-5.46f};
    west.half={4.f,6.f};
    west.silhouetteZ=-12.f;
    // The frame is set behind the deepest sill, clear of the walkway.
    print.charts[0].center.z=-11.24f;
    mountWalks(w,c);
    return c;
}

Mat4d leafPose(double angle) {
    return math::translation(hinge)*math::rotationY(-angle);
}

double sweepLeaf(double angle,double delta,Vec3d feet,double radius) {
    const auto p=feet-hinge;
    // The diamond starts above the step limit. At the player's shins the
    // whole width is solid. Measure distance to that rectangle, including
    // the raised metal edging. A contact can always move *away* again.
    const auto clearance=[&](double a) {
        double x=p.x*std::cos(a)+p.z*std::sin(a);
        double z=p.z*std::cos(a)-p.x*std::sin(a);
        return std::hypot(std::max(0.,std::abs(x)-leafHalf-.005),
                          z-std::clamp(z,0.,leafSide));
    };
    double before=clearance(angle);
    // Reach belongs to the fixed bearing. A swinging face otherwise
    // recedes out of range halfway through a perfectly stationary push.
    if(std::hypot(p.x,p.z)>5.50 || delta==0) return angle;
    const double end=std::clamp(angle+delta,0.,math::kPi*.5);
    // Bound travel at the far corner to 4 mm per trial. The 6 mm guard
    // is larger than that travel, even on a long render frame.
    const int steps=std::max(1,int(std::ceil(std::abs(end-angle)*leafSide/.004)));
    const double da=(end-angle)/steps;
    for(int i=0;i<steps;++i) {
        const double after=clearance(angle+da);
        if(after<radius+.006 && after<before-1.e-10) return angle;
        angle+=da;
        before=after;
    }
    return end;
}
} // namespace axiom::game::eclipse
