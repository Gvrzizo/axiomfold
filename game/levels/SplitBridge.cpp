#include "game/levels/PrintBuilder.h"

#include <cmath>

namespace axiom::game::eclipse {
namespace {
using namespace render;
using V = Vec3d;

// In E, -Z looks out across the cut. The balustrades at 12 and 34 m
// overlap by atan(.18/12)+atan(.10/34) near the centre of the window.
// The paths join well below this sightline and rise under the first arch.
constexpr double perch = .99;
constexpr double crossing = -6.40;
constexpr double soffit = -3.50;

void slab(Builder& b,double l,double r,double z0,double z1,double y,double thickness=.41) {
    b.box({(l+r)*.5,y-thickness*.5-.015,(z0+z1)*.5},{r-l,thickness-.03,z1-z0},Cobalt);
    b.box({(l+r)*.5,y-.02,(z0+z1)*.5},{r-l,.04,z1-z0});
}

// x0=x1 or z0=z1. The same continuous handrail stops the player from
// mounting a post, even when moving diagonally into a corner.
void rail(Builder& b,double x0,double z0,double x1,double z1,double y,double h=.76) {
    const double x=(x0+x1)*.5,z=(z0+z1)*.5,w=std::abs(x0-x1),d=std::abs(z0-z1);
    b.box({x,y+h*.5-.03,z},{w+.126,h-.03,d+.126},Cobalt);
    b.box({x,y+h-.022,z},{w+.14,.044,d+.14},Gold);
}

// The double band returns to the A room in a quarter circle. Matching
// radii on both sides of each seam give an unbroken floor in either order.
void pavement(Builder& b) {
    const auto bend=[&](double x,double z,double r,double w,int side,Pigment m) {
        const auto point=[&](double radius,int i) {
            const double t=math::kPi*i/32;
            return V{x+radius*std::sin(t),.019,z+side*radius*std::cos(t)};
        };
        for(int i=0;i<16;i++) {
            const int a=side<0?i:i+1, c=side<0?i+1:i;
            b.face(point(r-w/2,a),point(r-w/2,c),point(r+w/2,c),point(r+w/2,a),m);
        }
    };
    for(double sign:{-1.,1.}) for(int j=0;j<2;j++) {
        const auto m=j?Gold:Cobalt;
        const double r=2+sign*(1+j*.12), w=j?.065:.112;
        b.box({r-2,.009,3.5},{w,.020,3},m);
        b.box({-5,.009,2-r},{6,.020,w},m);
        bend(-2,2,r,w,-1,m);
    }
    for(double side:{-1.,1.}) {
        b.box({-6.24+side*1.13,.004,-2.86},{.047,.011,3.28},Gold);
        b.box({10.8+side*.98,.009,-3.25},{.047,.020,2.5},Gold);
        b.box({5.4,.009,side*.98},{6.8,.020,.047},Gold);
        bend(8.8,-2,2+side*.98,.047,1,Gold);
    }
    b.finish("E | Floor inlay",false);
}

void balcony(Builder& b) {
    slab(b,-8,12.30,-4.5,5,0);
    // Return to A through the middle bay. The fourth turn from D gives a
    // glimpse of this brass return before it reveals the two spans outside.
    for(double side:{-1.,1.}) {
        double length=side<0?6.5:10.8;
        b.box({side*(1.5+length*.5),2.38,4.76},{length,4.84,.48},Cobalt);
        b.box({side*1.55,1.70,4.48},{.095,3.40,.16},Gold);
        b.box({-7.77,2.38,side*3.00},{.46,4.84,3.00},Cobalt);
        b.box({-7.50,1.70,side*1.55},{.15,3.40,.095},Gold);
    }
    b.box({0,4.1,4.76},{3,1.4,.48},Cobalt);
    b.box({-7.77,4.1,0},{.46,1.4,3},Cobalt);
    // Three tall slots, so the right stair catches a sliver of day.
    b.box({12.07,3.99,.25},{.46,1.62,9.50},Cobalt);
    b.box({12.07,.34,.25},{.46,.72,9.50},Cobalt);
    b.box({11.84,.67,.25},{.10,.055,9.50},Gold);
    b.box({12.07,1.94,-3.50},{.46,2.48,2.00},Cobalt);
    b.box({12.07,1.94,3.75},{.46,2.48,2.50},Cobalt);
    for(double z:{-1.,1.}) b.box({12.07,1.94,z},{.46,2.48,1.00});
    for(double z:{-2.,0.,2.}) for(double s:{-1.,1.})
        b.box({11.84,1.94,z+s*.53},{.078,2.48,.058},Gold);
    b.box({2.15,4.68,.25},{20.3,.46,9.5},Cobalt);
    for(double x:{-6.9,-2.58,2.87,8.32,11.97}) {
        b.box({x,4.37,.23},{.26,.21,9.46});
        b.box({x,4.24,.23},{.13,.056,9.46},Gold);
    }
    b.finish("E | Hall and entrance seams");
    pavement(b);
    for(double x:{-6.83,-2.58,2.87,8.32,11.74}) {
        b.box({x,2.22,4.46},{.62,4.44,.40});
        for(double y:{.56,3.62}) b.box({x,y,4.46},{.79,.08,.53},Gold);
    }
    // Keep the last third of the opening free of the night plate. At
    // x=5 the far abutment crosses the gilded mullion into daylight.
    for(double s:{-1.,1.}) {
        b.box({2.87+s*5.45,2.2,-3.86},{1.12,4.8,1.46});
        b.box({2.87+s*4.92,2.2,-3.37},{.093,4.8,.18},Gold);
    }
    b.box({2.87,4.38,-3.88},{14,1.83,1.46},Cobalt);
    b.box({2.87,3.46,-3.87},{14,.085,1.63},Gold);
    b.box({2.87,.125,-3.68},{10.1,.25,.27},Gold);
    b.box({2.87,.33,-3.62},{10.1,.30,.24},Cobalt);
    b.box({2.87,.075,-4.13},{10.2,.21,.76},Cobalt);
    // The two painting styles meet exactly on this projecting brass edge.
    for(double x:{-3.66,6.44}) {
        b.box({x,1,-6.10},{.105,7.10,.153},Gold);
        b.box({x,4.55,-5.27},{.15,.13,1.73},Gold);
    }
    for(double y:{-2.55,4.55}) b.box({1.39,y,-6.10},{10.22,.12,.17},Gold);
    b.box({-3.92,2.25,-3.96},{1.64,4.66,1.08},Cobalt);
    for(double x:{9.02,12.07}) {
        b.box({x,2.25,-3.96},{.77,4.66,1.08},Cobalt);
        b.box({x,1.7,-3.40},{.59,.18,.076},Gold);
    }
    b.box({2.15,4.10,-4.04},{20.3,1.36,.94});
    b.finish("E | Bay of the two spans");
}

void nearWalk(Builder& b) {
    // The end nearest the sun is a real, fenced-off lookout. The lower
    // stair is beyond the entry stair so the visitor can walk round the cut.
    // Match the endpoints of each flight exactly, so the capsule sees
    // identical rim contacts from either triangle at a shallow crossing.
    constexpr double edges[]{-12.4,-9.4,-7.74,-4.74,.18};
    for(int i=0;i<4;i++) slab(b,edges[i],edges[i+1],-13.1,-10.9,perch,.08);
    for(double z:{-10.97,-13.03}) {
        double start=z>-12 ? -4.74:-9.4;
        rail(b,start,z,.11,z,perch,.46);
    }
    // Fine outer rails line up on the same sightline as the main profile.
    b.box({-2.28,1.50,-10.97},{4.92,.042,.062},Gold);
    for(double x:{-4.45,-2.43}) b.box({x,1.47,-10.97},{.05,.10,.054},Gold);
    rail(b,-12.33,-10.97,-7.74,-10.97,perch,.46);
    rail(b,.11,-13.03,.11,-10.97,perch,.46);
    rail(b,-12.33,-13.03,-12.33,-10.97,perch,.46);
    b.box({.115,perch+.224,-12},{.16,.448,2.16},Gold);
    for(double x:{-11.3,-7.5})
        b.box({x,perch-17.06,-12},{.81,34,1.81},Cobalt);
    b.finish("Twelve metre overlook");
    for(double z:{-12.63,-11.37})
        b.box({-6.14,perch+.003,z},{12.46,.012,.045},Gold);
    b.finish("Overlook inlay",false);
}

void lowWalk(Builder& b) {
    slab(b,-12.4,15.9,-25.5,-22.5,crossing);
    rail(b,-12.33,-25.43,12.90,-25.43,crossing);
    rail(b,-9.40,-22.57,9.30,-22.57,crossing);
    rail(b,12.30,-22.57,15.83,-22.57,crossing);
    for(double x:{-12.33,15.83}) rail(b,x,-25.43,x,-22.57,crossing);

    for(double x:{-10.9,2.,10.8,14.4}) {
        b.box({x,crossing-25.39,-24},{1.09,50,1.9});
        b.box({x,crossing-.74,-24},{1.49,.12,2.4},Gold);
    }
    b.finish("Lower passage");
    for(double z:{-22.97,-25.03})
        b.box({1.72,crossing+.004,z},{27.93,.012,.073},Gold);
    b.finish("Passage inlay",false);
    slab(b,12.9,15.9,-39.95,-36.95,soffit);
    rail(b,12.97,-39.88,12.97,-36.95,soffit);
    rail(b,12.97,-39.88,15.90,-39.88,soffit);
    b.finish("Beneath the arch");
    slab(b,23.40,26.4,-39.95,-35.70,0);
    rail(b,23.40,-39.88,26.33,-39.88,0);
    rail(b,26.33,-39.88,26.33,-35.7,0);
    rail(b,23.47,-36.95,23.47,-35.7,0);
    b.finish("Stair head");
}

void farWalk(Builder& b) {
    b.arcade({8.4,-6.03,-34},12,3,1.87,38);
    for(double x:{8.4,20.4,32.4,44.4}) {
        b.box({x,-1.24,-34},{2.01,2.2,2.17},Cobalt);
        b.box({x,-1.10,-32.91},{.91,1.73,.23});
        b.box({x,-1.08,-32.76},{.42,1.52,.10},Vermilion);
    }
    slab(b,-.1,44.9,-35.7,-32.3,0,.37);
    rail(b,-.03,-32.37,44.83,-32.37,0,1.24);
    rail(b,-.03,-35.63,12.9,-35.63,0,1.24);
    rail(b,15.9,-35.63,23.4,-35.63,0,1.24);
    rail(b,26.4,-35.63,44.83,-35.63,0,1.24);
    for(double x:{-.03,44.83}) rail(b,x,-35.63,x,-32.37,0,1.24);
    // Gilded uprights at the line of the returning stair. It can be seen
    // from the archway and from the reverse approach on the bridge.
    for(double x:{23.38,26.42}) {
        b.box({x,.64,-35.62},{.25,1.27,.26},Vermilion);
        b.box({x,1.24,-35.62},{.32,.072,.34},Gold);
    }
    b.box({22.4,1.10,-32.37},{45,.097,.19},Gold);
    b.box({22.4,1.39,-32.37},{45,.104,.12},Gold);
    for(double x=6.;x<45;x+=3.) b.box({x,1.31,-32.37},{.10,.24,.10},Cobalt);
    b.finish("Thirty four metre span");

    // The last return is carried by the same masonry as the first arch.
    // The door plane sits over a second, lower traversable passage.
    slab(b,12.90,15.90,-40,-35.70,0,.40);
    for(double x:{12.68,16.12}) {
        b.box({x,1.70,-37.85},{.44,3.4,4.3},Cobalt);
        b.box({x,1.70,-35.68},{.27,3.4,.11},Gold);
        for(double y:{.40,2.93}) b.box({x,y,-35.69},{.61,.18,.31},Vermilion);
    }
    b.box({14.4,3.74,-37.85},{3.88,.68,4.3},Cobalt);
    b.box({14.4,3.55,-35.68},{4.27,.08,.16},Gold);
    for(double z:{-35.91,-37.85,-39.78}) {
        b.box({14.4,3.41,z},{3,.09,.14},Gold);
        b.box({14.4,-.42,z},{3.13,.06,.12},Gold);
        for(double x:{12.92,15.88}) b.box({x,1.70,z},{.064,3.4,.076},Gold);
    }
    b.finish("Head of the keystone");
    for(double z:{-32.91,-35.08}) b.box({22.4,.004,z},{44.7,.012,.076},Gold);
    for(double x:{13.3,15.5}) b.box({x,.003,-37.54},{.06,.012,4.92},Gold);
    for(double x:{23.8,26.}) b.box({x,.003,-36.77},{.06,.012,3.38},Gold);
    b.finish("Keystone inlay",false);
}

void horizon(Builder& b) {
    // Close the horizon on all four sides. Keep the facades independent so
    // a narrow portal view can reject the arcades outside its own frustum.
    b.arcade({-65,-35.44,-59},10,13,2,50);
    b.arcade({-56,-21.14,-50},12.4,9,2,40);
    b.arcade({-55,22.06,-44},12.83,9,2,50,-1);
    b.tower({-12,-3.44,-35},1.32);
    b.tower({19.6,7.56,-40},.98,-1,Cobalt);
    b.finish("Beyond the gap",false,false);

    for(double x:{-56.,56.}) {
        b.arcade({x,-14,-50},10,7,2,50,1,Ivory,-math::kPi*.5);
        b.arcade({x,21,-44},10,7,2,58,-1,Ivory,-math::kPi*.5);
        if(x<0) {
            b.tower({-19,-4,-4},1.63);
            b.tower({-29,9,-28},1.96,-1,Cobalt);
        } else {
            b.tower({32,-4,0},1.76);
            b.tower({39,9,-21},2.38,-1);
            b.tower({64,-2.76,-37},1.58);
            b.tower({72,7.62,-58},1.33,-1,Cobalt);
        }
        b.finish("Side arcade",false,false);
    }
    b.arcade({-56,-14,20},11.2,10,2,45);
    b.arcade({-56,21,26},11.2,10,2,45,-1);
    b.tower({3,-7,11},1.72);
    b.finish("Return skyline",false,false);
    b.arcade({-7.52,-3.60,-1.6},6.36,3,5.37,34);
    b.box({-8.19,-12.53,-15.42},{.43,45,.43},Cobalt);
    b.box({-8.19,9.76,-15.42},{.58,.18,.58},Gold);
    b.box({-6.84,9.89,-15.42},{3.16,.11,.11},Gold);
    b.finish("Arcades beneath E",false,false);
    b.flag({-6.42,9.86,-15.42},1.42,11,1.);
    b.birds({-4.8,4.37,-31},9,7.5);
    b.finish("Wind through the arches",false,false,true);
}
} // namespace

SplitBridge buildSplitBridge(WorldState& world) {
    const auto id=room(world,"E | Split bridge");
    Builder b(world,id);
    // Submit the inclined faces first. Exactly at a shared edge the
    // sphere touches both faces; the slope supplies the descent tangent.
    flight(b,{-6.24,0,-4.5},{-6.24,perch,-10.9},5,.46);
    flight(b,{-10.90,perch,-13.1},{-10.90,crossing,-22.5},28);
    flight(b,{10.8,0,-4.5},{10.8,crossing,-22.5},28);
    flight(b,{14.40,crossing,-25.50},{14.40,soffit,-36.95},13);
    flight(b,{15.90,soffit,-38.45},{23.40,0,-38.45},15);
    balcony(b);
    nearWalk(b);
    lowWalk(b);
    farWalk(b);
    horizon(b);
    return {id, {id,{-8,0,0},{1,0,0}}, {id,{0,0,5},{0,0,-1}}, {id,{14.40,0,-40},{0,0,1}}};
}
} // namespace axiom::game::eclipse
