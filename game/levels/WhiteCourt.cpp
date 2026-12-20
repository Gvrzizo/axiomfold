#include "game/levels/PrintBuilder.h"

#include <array>
#include <cmath>

namespace axiom::game::eclipse {
namespace {

using namespace render;
using V = Vec3d;
constexpr V north{0,0,-1}, east{1,0,0}, south{0,0,1}, west{-1,0,0}, up{0,1,0};
constexpr double pi = math::kPi;
constexpr double roof = 5.70;

// The same contour cuts the stone reveal on both sides and supplies the
// walking and viewing aperture. Each wall occupies 30 cm of its own cell.
void reveal(Builder& b, Opening o, double span=10, double height=roof) {
    const auto n=o.inward, right=up.cross(n);
    const double yaw=std::atan2(n.x,n.z);
    auto block=[&](double x,double y,double z,double w,double h,double d,Pigment pigment=Ivory) {
        if (w<=0 || h<=0) return;
        b.box(o.foot+right*x+up*y+n*z,{w,h,d},pigment,yaw);
    };
    const double sill=o.foot.y, side=.5*(span-o.width), wallTop=height-sill;
    // Reliefs keep the open bays legible from the outer walk and
    // give scale to the blank sides of the light well.
    for(int s:{-1,1}) {
        const double x=s*(side+o.width)*.5;
        block(x,.21-sill,.347,side,.42,.147,Cobalt);
        block(x,.42-sill,.349,side,.053,.18,Gold);
        block(s*(span*.5-.74),height*.5-sill,.32,.42,height,.25);
        block(s*(span*.5-.74),.4-sill,.37,.60,.8,.31);
        block(s*(span*.5-.74),height-.65-sill,.38,.68,.22,.32,Cobalt);
        block(s*(span*.5-.74),height-.76-sill,.38,.72,.046,.36,Gold);
    }
    block(0,height-.145-sill,.38,span,.29,.24,Cobalt);
    block(0,height-.29-sill,.38,span,.038,.31,Gold);
    if (o.width==0) {
        block(0,height*.5,.15,span,height,.30);
        for(int j=-1;j<=1;j++) {
            const double x=j*.77, drop=4.25-std::abs(j)*.61;
            block(x,5.32-drop*.5,.36,.29,drop,.22,Cobalt);
            block(x,5.20-drop*.5,.481,.048,drop-.31,.044,Gold);
            block(x,5.31-drop,.36,.36,.082,.32,Gold);
        }
        return;
    }
    for (int s : {-1,1}) {
        block(s*.5*(o.width+side),height*.5-sill,.15,side,height,.30);
        block(s*(o.width*.5+.102),o.height*.5,.332,.20,o.height,.076,Cobalt);
        block(s*(o.width*.5+.046),o.height*.5,.379,.052,o.height,.040,Gold);
    }
    block(0,-sill*.5,.15,o.width,sill,.30);
    if (sill>0) {
        block(0,-.104,.312,o.width+.62,.22,.41,Cobalt);
        block(0,-.021,.501,o.width+.64,.07,.068,Gold);
    }
    block(0,(wallTop+o.height)*.5,.15,o.width,wallTop-o.height,.30);
    block(0,o.height+.14,.346,o.width+.81,.28,.12,Cobalt);
    block(0,o.height+.061,.415,o.width+.54,.054,.04,Gold);
}

void slab(Builder& b,double x0,double x1,double z0,double z1) {
    b.box({(x0+x1)*.5,-.25,(z0+z1)*.5},{x1-x0,.50,z1-z0});
}

void rail(Builder& b,V a,V d) {
    const auto v=d-a, middle=(a+d)*.5;
    const double yaw=std::atan2(-v.z,v.x), len=v.length();
    // No step under an overhanging rail. The entire height is masonry.
    b.box(middle+up*.355,{len,.71,.205},Cobalt,yaw);
    b.box(middle+up*.727,{len,.043,.213},Gold,yaw);
}

// Tall lantern over the first paving square. Keep the ground storey open
// so a visitor can see the white court and the arches from the entrance.
void lantern(Builder& b) {
    for(int level=0;level<6;level++) {
        const double h=7.16+6.3*level, w=5.42;
        for(int s : {-1,1}) {
            b.box({s*w,h,0},{1.61,.74,11.84});
            b.box({0,h,s*w},{11.84,.74,1.61});
            for(double edge : {h-.39,h+.39}) {
                b.box({s*(w-.04),edge,0},{1.73,.057,11.84},Gold);
                b.box({0,edge,s*(w-.04)},{11.84,.057,1.73},Gold);
            }
            if(level==0) continue;
            for(double x : {-4.92,-2.04,2.04,4.92}) {
                const Pigment m=level%2 ? Cobalt : Ivory;
                b.box({x,h-3.05,s*w},{.44,6.35,1.46},m);
                b.box({s*w,h-3.05,x},{1.46,6.35,.44},m);
            }
            const Pigment shell=level%3==1 ? Ivory : Cobalt;
            if(s<0) b.box({s*(w+1.82),h-2.8,0},{.54,6.45,15},shell);
            b.box({0,h-2.8,s*(w+1.82)},{15,6.45,.54},shell);
        }
    }
    for(double x : {-4.66,4.66}) for(double z : {-4.66,4.66}) {
        b.box({x,.34,z},{1.38,.68,1.41});
        b.box({x,3.45,z},{1.03,6.9,1.04});
        b.box({x,6.48,z},{1.53,.16,1.57},Gold);
    }
    constexpr V westHoist{-3.60,19.76,-3.80}, eastHoist{1.45,19.76,3.0};
    for(V hook : {westHoist,eastHoist}) {
        const double dz=std::copysign(4.86,hook.z)-hook.z;
        b.box(hook,{2.22,.085,.09},Gold);
        for(int s:{-1,1}) b.box(hook+V{1.05*s,0,dz*.5},{.074,.085,std::abs(dz)},Gold);
    }
    b.finish("Six open tiers");
    b.flag(westHoist,1.49,13.10,.36);
    b.flag(eastHoist,1.55,9.85,.63);
    b.finish("Well pennants",false,false,true);
    // The ordinary flying birds read from the side. Here the tails sweep
    // back in plan, so their two wings can also be seen from directly below.
    auto swift=[&](V body,float phase) {
        for(int s:{-1,1}) {
            auto start=b.mesh.vertices.size();
            b.face(body,body+V{s*.17,.08,.125},body+V{s*.35,.105,.144},
                   body+V{0,-.024,-.075},Bird);
            for(float fraction : {0.f,.53f,1.f,0.f}) {
                auto& v=b.mesh.vertices[start++];
                v.uv={fraction,0};
                v.cavityAO=phase;
            }
        }
    };
    for(int i=0;i<11;i++) {
        const double a=2.4*i, r=.31+.147*i;
        swift({r*std::cos(a),16.82+.55*i,r*std::sin(a)+.25},-1.f-i);
    }
    // The three lower birds clear the beams. Their second set of vertices
    // shares the same wing motion, projected onto the stone by print.vert.
    for(int i=0;i<3;i++) {
        const V p{3.33+1.11*i,4.48+.18*i,1.61-.85*i};
        swift(p,-12.f-i);
        swift(p,-524.f-i);
    }
    b.finish("Swifts in the lantern",false,false,true);
}

void garden(Builder& b, Opening entry) {
    // A single continuous exterior walk around four ten-metre bays.
    slab(b,-9.8,10,-17.2,6);
    slab(b,10,33.7,-17.2,-12);
    slab(b,30,33.7,-12,8);
    slab(b,6.3,33.7,8,11.7);
    slab(b,6.3,10,6,8);
    b.box({-.42,.24,-17.06},{18.5,.48,.24},Cobalt);
    b.box({-.42,.48,-17.06},{18.5,.04,.25},Gold);
    rail(b,{8.82,0,-17.06},{33.56,0,-17.06});
    rail(b,{33.56,0,-17.06},{33.56,0,11.56});
    rail(b,{33.56,0,11.56},{6.44,0,11.56});
    rail(b,{6.44,0,11.56},{6.44,0,5.8});
    rail(b,{-9.66,0,-17.06},{-9.66,0,6});
    reveal(b,entry,13.2,6.1);
    b.box({-8.2,3,5.79},{3.2,6,.42});
    b.box({6.44,2.98,8.75},{.30,6,5.8});
    b.box({6.52,5.75,8.75},{.42,.15,5.8},Gold);
    b.box({-8.94,.34,-5.7},{1.62,.68,19.8});
    b.box({-8.91,.68,-5.7},{1.73,.06,19.8},Gold);
    b.box({-8.94,6.72,-5.7},{1.62,4.98,19.8});
    b.box({-8.61,4.9,-5.66},{1.44,1.3,20},Cobalt);
    for(double z : {-12.82,1.42}) b.box({-8.94,2.41,z},{1.62,3.74,5.62});
    for(int i=0;i<4;i++) {
        const double z=-10.10+i*2.92;
        b.box({-8.94,2.41,z},{1.62,3.74,.46});
        b.box({-8.1,2.37,z},{.09,3.74,.06},Gold);
    }

    b.arcade({-12,3.20,-14.13},6,4,1.69,3.2);
    b.box({0,7.18,-14.1},{24.0,1.98,1.63});
    b.arcade({-10.5,9.14,-14.12},3.52,6,1.53,1.21);
    for(int i=0;i<6;i++) b.box({-8+i*3.26,7.74,-9.38},{.72,.70,10.3});
    b.box({-1.88,7.42,-10.6},{5.54,.12,.15},Gold);
    b.finish("Court paving and double arcade");

    for(int s : {-1,1}) for(double dist : {4.22,4.37}) {
        Pigment pigment=dist<4.3?Gold:Cobalt;
        b.box({0,.007,-6.90+s*dist},{16.8,.018,.085},pigment);
        b.box({s*(8.39+dist-4.36),.007,-6.90},{.086,.018,8.38},pigment);
    }
    b.finish("Paving keylines",false,false);
    b.flag({-2.34,7.42,-10.6},1.14,6.10,2.3,0,true);
    b.birds({-2.8,4.06,-24.91},8,6.4);
    b.finish("Notched streamer and distant flight",false,false,true);
    b.tower({-6.2,-3.5,-89},3.1);
    b.tower({26.7,16.4,-98},3.1,-1);
    b.arcade({-46,-7.4,-43},10,11,2,38);
    b.arcade({15.2,2.25,-25},7.6,4,2,36);
    b.tower({25,-1.12,19.5},1.08);
    b.tower({47.5,7.35,-9.4},1.32,-1,Cobalt);
    b.arcade({45,-7,-29},9,10,2,43,1,Ivory,-pi/2);
    b.arcade({-52,-8,30},9,13,2,30);
    b.arcade({-55,18,41},7,16,2,28,-1);
    b.tower({-33,-1,19},1.46);
    b.tower({-38.5,-.96,-5.9},1.39);
    b.arcade({-51,-6,-30},9,7,1.83,35,1,Ivory,-pi/2);
    b.arcade({-52,15,-34},8,8,1.83,30,-1,Ivory,-pi/2);
    b.tower({39,5,27},1.44,-1,Cobalt);
    b.finish("Towers beyond the cloister",false,false);
}

// Two courses of stone bend ninety degrees in every bay. Their tangents
// coincide at the actual openings, including at the extra turn through E.
void turn(Builder& b,int index) {
    const double yaw=-index*pi/2;
    auto point=[&](double x,double z) {
        return V{x*std::cos(yaw)+z*std::sin(yaw),.009,z*std::cos(yaw)-x*std::sin(yaw)};
    };
    for(double offset : {-1.,1.}) for(int line=0;line<2;line++) {
        const double r=2+offset*(1.+line*.12), w=line?.065:.112;
        const Pigment m=line?Gold:Cobalt;
        b.box(point(2-r,3.5),{w,.020,3},m,yaw);
        b.box(point(3.5,2-r),{3,.020,w},m,yaw);
        auto edge=[&](double radius,int i) {
            const double t=pi*i/32;
            return point(2-radius*std::cos(t),2-radius*std::sin(t))+up*.010;
        };
        for(int i=0;i<16;i++)
            b.face(edge(r-w/2,i),edge(r-w/2,i+1),edge(r+w/2,i+1),edge(r+w/2,i),m);
    }
    b.finish("Turning bands",false,false);
}

// The rim is low enough to see several receding courses, but too high to
// mount. Keeping the well west of centre leaves the full turn clear.
void shaft(Builder& b) {
    constexpr double x=-2.55, z=0, r=1.45;
    slab(b,-5,5,-5,z-r);
    slab(b,-5,5,z+r,5);
    slab(b,-5,x-r,z-r,z+r);
    slab(b,x+r,5,z-r,z+r);
    for(int s : {-1,1}) {
        b.box({x+s*r,-7.75,z},{.17,16.5,2*r+.17},Cobalt);
        b.box({x,-7.75,z+s*r},{2*r+.17,16.5,.17},Cobalt);
        for(double level : {.51,-.16,-.95,-1.81,-2.85,-4.1,-6.55,-9.,-11.45,-13.9}) {
            b.box({x+s*r,level,z},{.217,.051,2*r+.20},Gold);
            b.box({x,level,z+s*r},{2*r+.20,.051,.217},Gold);
        }
        b.box({x,4.44,z+s*r},{3.28,.40,.28});
        b.box({x,4.23,z+s*r},{3.41,.067,.32},Gold);
        b.box({x+s*r,4.44,z},{.28,.40,3.28});
        b.box({x+s*r,4.23,z},{.32,.067,3.41},Gold);
        for(int t:{-1,1}) {
            b.box({x+s*r,2.33,z+t*r},{.13,3.84,.13},Cobalt);
            b.box({x+s*r,.64,z+t*r},{.22,.24,.22},Gold);
            b.box({x+s*r,4.11,z+t*r},{.22,.24,.22},Gold);
        }
    }
    b.box({x,-15.81,z},{2*r,.12,2*r},Ink);
}

} // namespace

WhiteCourt buildWhiteCourt(WorldState& w) {
    WhiteCourt plan{};
    plan.court=room(w,"White court");
    // print.vert projects the three low birds along this same direction.
    w.cells[plan.court].sunDirection={.654f,.691f,.315f};
    w.cells[plan.court].sunShadowSize=1024;
    plan.entrance={plan.court,{0,0,6},north};
    Builder outside(w,plan.court);
    garden(outside,plan.entrance);
    lantern(outside);

    // In plan the four bays occupy a square from (10,-12) to (30,8).
    // Every exterior opening leads to the real interior or vice versa.
    constexpr std::array<V,4> centres={V{15,0,-7},V{25,0,-7},V{25,0,3},V{15,0,3}};
    constexpr std::array<V,4> walls={west,north,east,south};
    constexpr const char* names[]={"Pennant window","Arch shadows","Spire","Hollow well"};
    std::array<CellId,4> cells{};
    std::array<Opening,4> enter{},leave{};
    for(int i=0;i<4;i++) {
        const auto id=cells[i]=room(w,names[i]);
        w.cells[id].sunDirection=w.cells[plan.court].sunDirection;
        Builder inside(w,id);
        if(i==3) shaft(inside);
        else slab(inside,-5,5,-5,5);
        for(int j=0;j<4;j++) {
            const V n=walls[j];
            Opening o{id,n*5,-n};
            if(j==(i+3)%4) enter[i]=o;
            else if(j==(i+2)%4) leave[i]=o;
            else {
                if(j==i+1) { // North pennant, east arcade, south spire.
                    o.width=i==1 ? 5.52 : i==2 ? 3.60 : 4.75;
                    o.foot.y=.81;
                    o.height=i==1 ? 3.84 : i==2 ? 4.10 : 3.78;
                } else if(i!=0 || j!=0) o.width=0;
                const Opening ext{plan.court,o.foot+centres[i],n,o.width,o.height};
                reveal(outside,ext);
                if(o.width>0) join(w,ext,o);
            }
            reveal(inside,o);
        }
        // Wide skylights keep the four daylight turns distinct from
        // the fully covered fifth bay. The empty centres remain open.
        for(int s : {-1,1}) {
            inside.box({s*4.27,5.51,0},{1.46,.38,10});
            inside.box({0,5.51,s*4.27},{7.08,.38,1.46});
            inside.box({s*3.54,5.33,0},{.12,.09,7.18},Gold);
            inside.box({0,5.33,s*3.54},{7.18,.09,.12},Gold);
        }
        if(i==0) {
            inside.box({-1.60,2.65,2.16},{.77,5.30,.78},Cobalt);
            inside.box({-1.6,5.16,2.46},{.77,.32,2.69});
            inside.box({-1.6,5.00,2.46},{.81,.063,2.72},Gold);
            inside.box({-1.60,3.68,2.16},{.96,.14,.96},Gold);
            inside.box({-.61,4.61,-3.23},{3.74,.12,.14},Gold);
            for(double x:{-2.34,1.12}) {
                inside.box({x,4.68,-3.93},{.11,.14,1.53},Gold);
                inside.box({x,4.94,-3.57},{.08,.90,.08},Cobalt);
            }
        } else if(i==1) {
            inside.arcade({4.37,1.98,-2.82},5.64,1,.51,1.98,1,Ivory,-pi/2);
            inside.arcade({1.2,2.04,-3.12},6.24,1,.72,2.04,1,Ivory,-pi/2);
        } else if(i==2) {
            for(int s : {-1,1}) {
                inside.box({s*2.15,2.65,4.08},{.52,5.3,.88});
                inside.box({s*2.15,1.26,4.08},{.71,.11,1.04},Gold);
                inside.box({s*2.15,4.36,4.08},{.71,.12,1.04},Gold);
            }
        }
        inside.finish(names[i]);
        turn(inside,i);
        if(i==0) {
            inside.flag({-1.15,4.61,-3.23},1.32,3.74,2.3,0,true);
            inside.finish("Pennant at the turn",false,false,true);
        }
        for(int s : {-1,1}) for(int t : {-1,1}) {
            outside.box(centres[i]+V{4.71*s,5.70,4.71*t},{.82,.46,.82},Cobalt);
        }
    }
    plan.a=cells[0]; plan.b=cells[1]; plan.c=cells[2]; plan.d=cells[3];
    for(int i=0;i<3;i++) join(w,leave[i],enter[i+1]);
    plan.aToE=enter[0]; plan.dToE=leave[3];
    // The cornice covers only the outside edge. The four open lanterns
    // inside are also open to the sky when seen from the perimeter.
    for(int s:{-1,1}) {
        outside.box({20+s*9.75,5.73,-2},{1.5,.14,21},Gold);
        outside.box({20,5.73,-2+s*9.75},{18.,.14,1.5},Gold);
        outside.box({20+s*9.75,5.91,-2},{1.31,.22,20.81},Cobalt);
        outside.box({20,5.91,-2+s*9.75},{18.,.22,1.31},Cobalt);
    }
    // A shallow canopy above the only walk-through opening.
    outside.box({9.15,3.91,-7},{1.93,.32,4.43});
    outside.box({9.15,3.74,-7},{2.10,.08,4.60},Gold);
    for(int s:{-1,1}) {
        outside.box({9.35,1.82,-7+1.94*s},{.62,3.64,.52});
        outside.box({9.35,3.22,-7+1.94*s},{.75,.06,.63},Gold);
        outside.box({9.17,3.48,-7+1.94*s},{1.22,.37,.62},Cobalt);
    }
    outside.finish("Four outer bays");
    return plan;
}
} // namespace axiom::game::eclipse
