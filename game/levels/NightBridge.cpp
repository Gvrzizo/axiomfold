#include "game/levels/Crossing.h"
#include <algorithm>
#include <cmath>

namespace axiom::game::eclipse {
namespace {
using namespace render;
using V=Vec3d;
constexpr V east{1,0,0},west{-1,0,0},north{0,0,-1},south{0,0,1},up{0,1,0};
constexpr double pi=math::kPi;
constexpr double low=-8, rise=-2.84, terrace=1.01, nearHeight=1.204;
constexpr double front=-3.5, entry=2.5;
constexpr double axleX=3.2, soffit=1.04, axisZ=-34;
constexpr double spanX=axleX-hinge.x;
constexpr double deckStart=-2.12-spanX, gateEnd=19.55-spanX;

void slab(Builder& b,double l,double r,double z,double d,double y=0,Pigment m=Ivory,double h=.34) {
    b.box({(l+r)/2,y-h*.5,(z+d)/2},{r-l,h,d-z},m);
}
void wall(Builder& b,V a,V d,double h=3.4,Pigment m=Cobalt,double width=.22) {
    const auto v=d-a;
    b.box((a+d)*.5+up*(h*.5),{v.length(),h,width},m,std::atan2(-v.z,v.x));
}
void rail(Builder& b,V a,V d,double h=.79,bool closed=false) {
    const auto v=d-a;
    if(closed) wall(b,a,d,h-.055,Cobalt,.14);
    else {
        wall(b,a,d,.13,Cobalt,.14);
        wall(b,a+up*(h-.11),d+up*(h-.11),.075,Cobalt,.085);
        int spans=int(std::ceil(v.length()/3));
        for(int i=0;i<=spans;i++)
            b.box(a+v*(double(i)/spans)+up*(h*.5),{.073,h,.073},Cobalt);
    }
    wall(b,a+up*(h-.055),d+up*(h-.055),.055,Gold,.107);
}

// A narrow night entrance and a much wider sunlit loggia share the
// same foreground, so the distinctive repair is visible from both paths.
void window(Builder& b) {
    slab(b,-7.75,11,front,entry);
    wall(b,{-7.63,0,front},{-7.63,0,entry},5.5);
    wall(b,{10.88,0,front},{10.88,0,entry},5.5);
    wall(b,{-7.75,0,entry-.12},{-4.82,0,entry-.12},5.5);
    wall(b,{-1.82,0,entry-.12},{-1.72,0,entry-.12},5.5);
    wall(b,{6.8,0,entry-.12},{11,0,entry-.12},5.5);
    b.box({-3.32,4.45,entry-.12},{3.12,2.1,.25});
    b.box({1.5,5.65,-.5},{19,.4,6.3},Cobalt);
    // The balustrade is low enough to see the route below.
    rail(b,{-4.75,0,-3.39},{8,0,-3.39},.52,true);
    for(double x:{-4.51,7.74}) {
        b.box({x,2.75,-3.28},{.48,5.5,.46},Cobalt);
        b.box({x,2.74,-3.036},{.094,5.48,.042},Gold);
    }
    b.box({1.6,5.12,-3.32},{12.6,.8,.51},Cobalt);
    for(double x : {-4.71,7.94}) {
        b.box({x,2.54,-3.59},{.35,5.1,.21},Porcelain);
        b.box({x,1.20,-3.70},{.39,.078,.08},Gold);
    }
    b.box({1.62,5.14,-3.57},{13.03,.89,.22},Porcelain);
    b.box({1.62,4.69,-3.65},{12.96,.086,.12},Gold);
    b.finish("Inner face of the long window");
    b.box({.32,.347,-3.39},{1.59,.472,.36},Indigo);
    for(double x:{.02,.62}) b.box({x,.347,-3.39},{.118,.49,.393},Gold);
    // A wider foot on the outward face catches the light through the diamond.
    b.box({1.59,.19,-3.56},{12.42,.45,.14},Cobalt);
    b.box({1.59,.445,-3.58},{12.48,.10,.15},Gold);
    b.box({1.59,-.05,-3.59},{12.44,.29,.14},Porcelain);
    b.box({.32,.12,-3.66},{2.13,.86,.096},Indigo);
    for(double x:{-.06,.70}) b.box({x,.12,-3.68},{.18,.88,.10},Gold);
    b.finish("Indigo sill repair",false,false);
    for(double side:{-1.,1.}) {
        const double x=side>0 ? 9.5 : -6.25;
        for(double i:{-1.,1.}) {
            b.box({x+1.19*i,.006,-2.43},{.047,.013,2.14},Gold);
            b.box({x+1.28*i,.003,-2.43},{.056,.008,2.14},Cobalt);
        }
        b.box({1.56,.006,side*1.15},{12.5,.012,.029},Cobalt);
    }
    b.finish("Tiles beneath the window",false,false);
    // The last turn faces directly into the wide opening. A recess to
    // the right of the player leads back into the pool court.
    slab(b,-2.0,7.0,6.5,11.75,terrace);
    b.face({-2,0,entry},{-2,terrace,6.5},{7,terrace,6.5},{7,0,entry});
    wall(b,{-1.88,0,entry},{-1.88,0,11.75},5.7,Ivory);
    wall(b,{6.88,0,entry},{6.88,0,11.75},5.7,Ivory);
    wall(b,{-2,0,11.63},{-.8,0,11.63},5.7,Ivory);
    wall(b,{2.2,0,11.63},{3.6,0,11.63},5.7,Ivory);
    wall(b,{6.6,0,11.63},{7,0,11.63},5.7,Ivory);
    b.box({2.5,5.26,11.63},{9,1,.24});
    for(double x:{-1.82,6.72}) b.box({x,2.83,2.82},{.47,5.66,.65});
    b.box({2.4,5.06,2.81},{8.74,1.42,.66});
    for(double x:{-1.52,4.76}) {
        b.box({x,2.8,4.45},{.84,5.6,.82});
        b.box({x,2.80,4.88},{.89,5.55,.08},Cobalt);
        b.box({x,2.80,4.98},{.81,5.55,.19});
    }
    b.box({1.62,5.05,4.45},{6.10,1.1,.84});
    b.box({1.62,4.56,4.78},{6.16,.16,.30},Cobalt);
    b.box({1.62,4.64,4.91},{6.14,.04,.07},Gold);
    // The stair catches the light. The two outer pillars mask the
    // secondary opening until the window has come fully into view.
    for(double x:{-1.78,6.78}) {
        b.box({x,.98,7.24},{.34,1.48,8.36},Cobalt);
        b.box({x,1.72,7.24},{.36,.068,8.36},Gold);
        for(double z:{7.36,10.78}) {
            b.box({x,3.17,z},{.64,4.56,.58});
            b.box({x,4.87,z},{.79,.17,.66},Porcelain);
            b.box({x,4.75,z},{.72,.069,.63},Cobalt);
        }
    }
    b.box({2.49,5.34,10.78},{8.55,.46,.64});
    b.box({2.49,5.34,7.36},{8.55,.46,.64});
    b.box({2.55,5.62,4.48},{9.12,.24,.97});
    b.finish("Return loggia");
    for(int i=0;i<4;i++) {
        b.box({2.5,.2525*i+.0625,3.+i},{8.65,.38,1.});
        b.box({2.5,.2525*i+.2265,2.52+i},{8.65,.041,.06},Gold);
    }
    for(double x:{-.39,2.86}) {
        b.box({x,terrace+.003,9.1},{.074,.012,5.19},Cobalt);
        b.box({x+.074,terrace+.003,9.1},{.035,.012,5.19},Gold);
    }
    for(double x:{-.87,2.31,3.50,6.62}) b.box({x,3.10,11.46},{.17,4.18,.15},Cobalt);
    b.box({2.51,4.57,11.44},{8.84,.33,.24},Cobalt);
    b.box({2.51,4.40,11.41},{8.84,.045,.31},Gold);
    b.finish("Ivory stairs",false);
}

void paths(Builder& b) {
    // The short left way really ends at a curb in space.
    flight(b,{-6.25,0,front},{-6.25,nearHeight,-10.5},5,.66);
    slab(b,-7.75,-.54,-13.5,-10.5,nearHeight,Cobalt,.092);
    rail(b,{-7.68,nearHeight,-10.5},{-7.68,nearHeight,-13.43},.498,true);
    rail(b,{-7.68,nearHeight,-13.43},{-.61,nearHeight,-13.43},.498,true);
    rail(b,{-4.82,nearHeight,-10.57},{-.61,nearHeight,-10.57},.498,true);
    rail(b,{-.61,nearHeight,-13.43},{-.61,nearHeight,-10.57},.498,true);
    b.finish("Blind landing");
    b.box({-.536,1.406,-12},{.035,.59,3.066},Gold);
    b.finish("Brass end grain",false,false);

    flight(b,{9.5,0,front},{9.5,low,-21.5},32);
    slab(b,8,11,-37.5,-21.5,low);
    for(double x:{8.07,10.93}) rail(b,{x,low,-21.5},{x,low,-37.5});
    slab(b,-15.25,11,-40.5,-37.5,low);
    rail(b,{-15.18,low,-40.43},{10.93,low,-40.43});
    rail(b,{-12.25,low,-37.57},{8,low,-37.57});
    for(double x:{-15.18,10.93}) rail(b,{x,low,-40.43},{x,low,-37.48});
    slab(b,-15.25,-12.25,-37.5,-32.5,low);
    rail(b,{-15.18,low,-37.5},{-15.18,low,-32.57});
    rail(b,{-12.32,low,-37.5},{-12.32,low,-35.5});
    rail(b,{-15.18,low,-32.57},{-12.25,low,-32.57});
    b.finish("Underpass",true,false);
    flight(b,{-12.25,low,axisZ},{-3.58,rise,axisZ},22);
    slab(b,-3.58,-2.12,-35.5,-32.5,rise);
    for(double z:{-35.77,-32.23}) {
        wall(b,{-3.58,rise,z},{-2.12,rise,z},3.84,Cobalt,.54);
        wall(b,{-3.58,rise+.77,z},{-2.12,rise+.77,z},.066,Gold,.616);
    }
    b.box({-2.85,.78,axisZ},{1.46,.44,4.08},Cobalt);
    b.finish("Head of the stairs",true,false);
    // Both vertical approaches enter the same stone pier. The narrow
    // bridge and the stair meet on opposite sides of its copper belt.
    b.box({-2.85,-17,axisZ},{1.42,28,3.83});
    for(double y:{-3.24,-2.98,.94})
        b.box({-2.85,y,axisZ},{1.55,.102,4.18},Gold);
    b.box({-2.85,1.34,axisZ},{1.46,.86,4.08},Cobalt);
    b.box({-13.8,-26,-34.2},{2.31,35.36,2.45});
    b.box({-13.8,-8.50,-34.2},{2.88,.36,2.92},Gold);
    b.box({-11.58,-27,-49.31},{5.5,50,4.7},Cobalt);
    b.box({-11.58,-2,-49.31},{5.67,.26,4.86},Gold);
    b.box({-5.5,-26,-12.13},{1.68,53.74,2.2},Cobalt);
    b.box({-5.5,.78,-12.13},{1.86,.164,2.42},Gold);
    b.box({1.72,-14,-2},{17.2,27.31,2.7},Ivory);
    b.box({1.72,-.61,-2},{17.46,.221,3.13},Gold);
    // The lower walkway returns within sight of the stairs and the leaf.
    b.box({-13.76,-25.3,-39.02},{2.59,34.1,2.62});
    b.box({-13.76,-8.61,-39.02},{2.82,.24,2.86},Gold);
    b.box({-4.66,-23,-39},{1.29,29.51,2.16},Cobalt);
    b.box({-4.66,-8.51,-39},{1.55,.274,2.54},Gold);
    b.box({17.66,-16,-31.66},{4.15,34.1,.47},Cobalt);
    for(double x:{15.85,19.53}) b.box({x,-1.11,-31.388},{.067,5.16,.078},Gold);
    b.box({17.66,.99,-31.59},{4.21,.11,.63},Gold);
    b.box({17.66,-3.07,-31.59},{4.21,.11,.63},Gold);
    b.box({17.86,-19,-34},{3.18,26,4.71},Cobalt);
    b.box({23.08,-17.74,-34},{6.91,25.7,4.54},Cobalt);
    for(double h:{-5.17,1.19}) b.box({23.,h,-34},{7.5,.18,4.14},Gold);
    b.arcade({7.77,-6.14,-27.42},6.21,1,2.1,22);
    b.finish("Vault over the descent",false,false);
    // The edges of the stone treads show even when viewed broadside.
    for(int k=0;k<22;k++) {
        const double h=low+(rise-low)*(k+.5)/22;
        b.box({-12.25+8.67*(k+.5)/22,h+.24,-32.49},{.038,.41,.032},Gold);
    }
    b.finish("Return flight joints",false,false);
}

void handrail(Builder& b,V a,V d) {
    wall(b,a+up*.69,d+up*.69,.105,Cobalt,.118);
    wall(b,a+up*.785,d+up*.785,.054,Gold,.122);
    wall(b,a,d,.152,Ivory,.133);
}
void returnCoping(Builder& b,double sign) {
    handrail(b,{1.43*sign,0,-1.42*sign},{1.43*sign,0,4});
    handrail(b,{1.43*sign,0,-1.42*sign},{-5.,0,-1.42*sign});
}

// A paper-thin slit in a thick elbow shows the real bridge on its side.
void edgePass(Builder& b) {
    slab(b,-1.5,1.5,-1.5,5);
    slab(b,1.5,5,-1.5,1.5);
    wall(b,{-1.61,0,-1.5},{-1.61,0,5});
    wall(b,{1.61,0,1.5},{1.61,0,5});
    wall(b,{1.5,0,1.59},{5,0,1.59});
    wall(b,{1.5,0,-1.61},{5,0,-1.61});
    rail(b,{-1.5,0,-1.61},{1.5,0,-1.61});
    b.box({0,3.50,1.75},{3.33,.2,6.5});
    b.box({3.25,3.50,0},{3.5,.2,3.34});
    b.finish("Lateral slit");
    for(double side:{-1.,1.}) {
        handrail(b,{1.43*side,0,1.49*side},{1.43*side,0,5});
        handrail(b,{1.43,0,side*1.46},{5,0,side*1.46});
        for(double x:{1.66,4.75}) b.box({x,1.70,side*1.48},{.21,3.41,.15},Ivory);
        b.box({1.4*side,1.76,-1.47},{.17,3.48,.16},Cobalt);
        b.box({1.36*side,1.8,-1.38},{.05,3.4,.05},Gold);
    }
    b.box({0,3.08,-1.44},{3.2,.65,.19},Cobalt);
    b.box({0,2.73,-1.33},{3.2,.057,.12},Gold);
    b.finish("Handrails at the slit",false);
}

// A radiused archivolt standing on either face of the destination.
void archivolt(Builder& b,V o,double yaw,double inner,double spring,double width,
                double depth,Pigment m) {
    auto at=[&](double r,double a,double z){
        return o+math::rotationY(yaw).col(0).xyz()*(r*std::cos(a))
            +up*(spring+r*std::sin(a))+math::rotationY(yaw).col(2).xyz()*z;
    };
    for(int i=0;i<28;++i) {
        double a=i*pi/28,d=(i+1)*pi/28;
        for(double z:{depth,-depth}) {
            b.face(at(inner,a,z),at(inner,d,z),at(inner+width,d,z),at(inner+width,a,z),m);
        }
        for(double r:{inner,inner+width})
            b.face(at(r,a,depth),at(r,d,depth),at(r,d,-depth),at(r,a,-depth),m);
    }
    for(double s:{1.,-1.})
        b.box(o+up*(spring*.5)+math::rotationY(yaw).col(0).xyz()*(s*(inner+.5*width)),
              {width,spring,2*depth},m,yaw);
}

void trueSpan(WorldState& w,Crossing& c) {
    Builder b(w,c.span);
    c.leaf=seal(b,true);
    slab(b,deckStart,gateEnd,-2.05,2.05,0,Cobalt,.72);
    slab(b,16,20,2.05,3.10,0,Cobalt,.72);
    rail(b,{deckStart,0,-1.99},{gateEnd,0,-1.99},.73,true);
    rail(b,{deckStart,0,1.99},{14.94,0,1.99},.73,true);
    rail(b,{14.94,0,1.99},{14.94,0,2.14},.73,true);
    rail(b,{14.94,0,2.14},{16,0,2.14},.73,true);
    slab(b,14.90,16,2.05,2.20,0,Cobalt,.72);
    rail(b,{20,0,1.99},{gateEnd,0,1.99},.73,true);
    rail(b,{16,0,3.04},{20,0,3.04},.73,true);
    for(double x:{16.,20.}) rail(b,{x,0,1.99},{x,0,3.04},.73,true);
    for(double z:{-1.78,1.78})
        b.box({deckStart+.08,.36,z},{.16,.72,.56},Cobalt);
    {
        const double z=hinge.z;
        b.box({hinge.x,1.92,z},{.166,3.98,.166},Gold);
        for(double h:{.44,1.73,3.28})
            b.box({hinge.x,h,z},{.235,.096,.235},Vermilion);
    }
    archivolt(b,{gateEnd-.94,0,0},pi*.5,1.42,2.10,.63,.46,Porcelain);
    archivolt(b,{gateEnd-1.42,0,0},pi*.5,1.50,2.10,.051,.025,Gold);
    for(double z:{-1.78,1.78})
        b.box({gateEnd-.23,1.72,z},{.46,3.44,.56},Cobalt);
    b.box({gateEnd-.22,3.51,0},{.45,.22,3.72},Cobalt);
    // The upper opening of the same pier crowns the far end of the parapet.
    Builder upper(w,c.window);
    archivolt(upper,{17.45,1.76,axisZ},0,1.27,2.32,.64,.72,Porcelain);
    upper.finish("Pale voussoirs",false,false);
    b.finish("Bridge soffit and bearings");
    for(double z:{-2.046,2.046}) {
        b.box({(gateEnd+deckStart)/2,-.62,z},{gateEnd-deckStart,.075,.045},Gold);
        b.box({(gateEnd+deckStart)/2,-.099,z},{gateEnd-deckStart,.046,.045},Gold);
    }
    for(double z:{-1.52,1.52}) {
        b.box({(gateEnd+deckStart)/2,.006,z},{gateEnd-deckStart,.012,.045},Gold);
        for(double x:{13.61,20.20,25.6}) b.box({x,.01,z},{.26,.012,.26},Cobalt,pi*.25);
    }
    for(double y:{.44,1.73,3.28}) {
        b.box({hinge.x,y,hinge.z+.11},{.208,.086,.13},Vermilion);
        b.box({hinge.x,y-.077,hinge.z},{.23,.04,.23},Gold);
    }
    for(double x:{16.38,18.46}) b.box({x,.005,2.20},{.079,.015,1.58},Gold);
    b.box({17.42,.010,2.85},{2.16,.018,.074},Gold);
    b.box({14.90,.44,2.02},{.20,1.03,.19},Gold);
    b.box({19.16,.38,-1.852},{.22,.76,.115},Gold);
    b.box({19.16,.78,-1.85},{.22,.085,.185},Vermilion);
    b.finish("Soffit curb and buffer",false,false);
}

void elbow(Builder& b) {
    slab(b,-1.5,1.5,-1.5,4);
    slab(b,-5,-1.5,-1.5,1.5);
    wall(b,{1.61,0,-1.5},{1.61,0,4});
    wall(b,{-1.53,0,1.5},{-1.53,0,4});
    wall(b,{-5,0,1.54},{-1.5,0,1.54});
    wall(b,{-5,0,-1.61},{1.5,0,-1.61});
    b.box({0,3.50,1.25},{3.3,.2,5.5});
    b.box({-3.25,3.50,0},{3.5,.2,3.34});
    b.finish("Shaded elbow");
    for(double side:{-1.,1.}) {
        returnCoping(b,side);
        for(double x:{-4.4,-2.65}) {
            b.box({x,1.7,side*1.44},{.24,3.4,.16},Ivory);
            b.box({x,2.85,side*1.40},{.29,.11,.18},Gold);
        }
        b.box({1.42*side,1.77,3.30},{.24,3.56,.18},Ivory);
        b.box({1.38*side,1.7,3.61},{.069,3.4,.13},Gold);
    }
    b.box({-1.55,3.06,0},{.23,.14,3.20},Ivory);
    b.box({0,3.06,1.62},{3.20,.14,.23},Ivory);
    b.finish("Last length of copper",false);
}
} // namespace

void buildNightBridge(WorldState& w,render::Illustration& ink,Crossing& c) {
    for(auto id:{c.window,c.edge,c.span}) {
        auto& p=ink.charts[id];
        p.exterior=true;
        p.city=c.window;
        p.lens=Lens::Quay;
        p.center={.90,2.3,2.5};
        p.secondCenter={1.6,1.8,-3.53};
        p.secondHalf={6.1,3.1};
        p.half={6.25,2.65};
        p.solarSlope={.112f,-.039f};
        p.solarRadius=.161f;
        p.silhouetteZ=-8.9f;
        w.cells[id].daylight=(id==c.window);
    }
    w.cells[c.window].sunShadowSize=1024;
    w.cells[c.window].sunDirection={.59f,.71f,.72f};
    ink.charts[c.edge].toCity=math::fromBasisAndOrigin({0,1,0},{.6,0,-.8},{-.8,0,-.6},{-11,.15,-48});
    ink.charts[c.span].toCity=math::translation({spanX,soffit,axisZ})*math::rotationX(pi);
    // Set the rotated shell 25 cm inside the pier. Its end caps would
    // otherwise coincide with the stencil aperture and flicker across
    // the floor. The two local thresholds still coincide through join().
    auto& back=ink.charts[c.returnBend];
    back.exterior=true;
    back.city=c.window;
    back.toCity=math::fromBasisAndOrigin(east,south,-up,
        {spanX+gateEnd+5.25,soffit-1.70,axisZ-1.70});
    w.cells[c.returnBend].daylight=false;
    Builder b(w,c.window),e(w,c.edge),r(w,c.returnBend);
    paths(b);
    window(b);
    // Leave the centre free for the disc. The city steps back on both banks.
    for(double s:{-1.,1.}) {
        b.arcade({s<0 ? -67. : 25.,-14,-60},10,5,2.2,42);
        b.arcade({s<0 ? -79. : 36.,-1,-77},11,5,2.8,68);
        b.arcade({s*27,-12,-47},10,8,2.2,52,1,Ivory,-pi*.5);
        b.box({s*23.,-24,-48},{4.2,52,5.3});
        b.box({s*23.,1.6,-48},{4.6,.29,5.6},Gold);
    }
    b.arcade({-78,-29,-83},16,10,3,39);
    b.finish("Banks beyond the night span",false,false);
    edgePass(e);
    trueSpan(w,c);
    elbow(r);
    join(w,c.toWindow,{c.window,{-3.32,0,entry},north});
    join(w,c.toReturn,{c.window,{5.10,terrace,11.75},north});
    join(w,{c.window,{-2.12,rise,axisZ},west},{c.edge,{0,0,5},north});
    join(w,{c.edge,{5,0,0},west},{c.span,{deckStart,0,0},east});
    join(w,{c.span,{gateEnd,0,0},west},{c.returnBend,{-5,0,0},east});
    join(w,{c.returnBend,{0,0,4},north},{c.window,{.7,terrace,11.75},north});
}
} // namespace axiom::game::eclipse
