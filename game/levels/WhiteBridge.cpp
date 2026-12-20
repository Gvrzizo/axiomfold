#include "game/levels/Crossing.h"

#include <algorithm>
#include <cmath>

namespace axiom::game::eclipse {
namespace {

using namespace render;
using V=Vec3d;
constexpr V up{0,1,0}, right{1,0,0}, north{0,0,-1}, south{0,0,1};
constexpr double pi=math::kPi;
constexpr double depth=1.15, bank=-30, front=-1.5, width=2.2;
constexpr double clothZ=-19.2;

void slab(Builder& b,double l,double r,double a,double d,double h=.36) {
    b.box({(l+r)/2,-h*.5,(a+d)/2},{r-l,h,d-a});
}

void edge(Builder& b,V a,V d) {
    auto v=d-a;
    const double len=v.length(),yaw=std::atan2(-v.z,v.x);
    b.box((a+d)*.5+up*.11,{len,.22,.16},Ivory,yaw);
    b.box((a+d)*.5+up*.776,{len,.105,.135},Cobalt,yaw);
    b.box((a+d)*.5+up*.839,{len,.032,.143},Gold,yaw);
    int n=std::max(1,int(std::ceil(len/2.8)));
    for(int i=0;i<=n;++i)
        b.box(a+v*(double(i)/n)+up*.46,{.096,.79,.096},Cobalt);
}

// A masonry arch and its soffit. Coordinates are relative to the
// springing line; each opening leaves a rectangular passage at the base.
void arch(Builder& b,V o,double r,double trim,double deep,double head,
          Pigment rim=Cobalt,Pigment wall=Ivory) {
    auto point=[&](double a,double dr,double z){
        return o+V{std::cos(a)*(r+dr),std::sin(a)*(r+dr),z};
    };
    for(int i=0;i<20;++i) {
        const double a=i*pi/20,d=(i+1)*pi/20;
        const auto l=point(d,0,0),h=point(a,0,0);
        b.face(l,h,point(a,0,deep),point(d,0,deep),rim);
        b.face(l,h,{h.x,o.y+head,h.z},{l.x,o.y+head,l.z},wall);
        b.face(point(a,0,-.027),point(d,0,-.027),point(d,trim,-.027),point(a,trim,-.027),rim);
        b.face(point(d,0,-.027),point(a,0,-.027),h,l,rim);
    }
}

void jambs(Builder& b,V pos,double r,double y,double w,Pigment m) {
    for(int sign:{-1,1}) {
        V a=pos+right*(sign*(r+w*.5));
        b.box(a+up*(y*.5),{w,y,.17},m);
        b.box(a+up*.18,{w+.11,.36,.31},m);
        b.box(a+up*.37,{w+.14,.043,.34},Gold);
        b.box(a+up*y,{w+.14,.105,.26},m);
        b.box(a+up*(y+.055),{w+.15,.035,.27},Gold);
    }
}

void stripe(Builder& b,V a,V d,double w=.056,Pigment m=Cobalt) {
    V v=d-a;
    b.box((a+d)*.5,{v.length()+.009,.012,w},m,std::atan2(-v.z,v.x));
}

void crossing(Builder& b,bool below) {
    // Each tread has its own support plane. A single dark course is
    // sandwiched between the two layers of paving stone.
    slab(b,-width,width,bank,front,.23);
    if(!below) b.box({0,-depth*.5,(bank+front)*.5},{4.4,depth-.46,front-bank},Cobalt);
    for(double s:{-1.,1.}) {
        edge(b,{s*2.10,0,bank},{s*2.10,0,front});
        b.box({1.995*s,1.72,.3},{.99,3.44,3.4});
    }
    b.box({0,3.60,.31},{4.98,.38,3.38},Ivory);
    slab(b,-2.2,2.2,front,2);
    if(!below) b.box({0,1.7,1.94},{3.1,3.4,.12},Cobalt);
    b.finish(below?"Paving on the reverse":"Paving and spindle balustrade");
    arch(b,{0,2.15,front-.18},1.49,.245,.385,1.63);
    jambs(b,{0,0,front-.134},1.49,2.15,.245,Cobalt);
    b.box({0,3.78,front-.245},{.24,.25,.16},Gold);
    for(double x:{-1.87,1.87}) {
        stripe(b,{x,.008,bank},{x,.008,front},.086,Cobalt);
        stripe(b,{x*.935,.008,bank},{x*.935,.008,front},.026,Gold);
    }
    for(int i=1;i<18;++i) {
        const double z=bank+i*((front-bank)/18);
        stripe(b,{-1.74,.003,z},{1.74,.003,z},.018,Porcelain);
    }
    for(double z:{clothZ,-10.6}) for(double i:{-1.,1.}) {
        b.box({0,.004,z+i*.136},{4.415,.018,.118},Gold);
        for(double s:{-1.,1.}) {
            if(!below) b.box({2.206*s,-depth*.5,z+i*.136},{.041,depth,.118},Gold);
            b.box({2.1*s,.76,z+i*.136},{.167,.166,.118},Gold);
            b.box({2.1*s,.125,z+i*.136},{.216,.243,.118},Gold);
        }
    }
    b.finish("Paired brass hoops",false,false);
}

// One flag, two tails. The lower half hangs clear of the returning path.
void flag(Builder& b) {
    V pole{-2.12,2.87,clothZ};
    b.box(pole-up*1.37,{.087,3.07,.087},Cobalt);
    b.box(pole+V{-.34,0,0},{.76,.087,.087},Gold);
    b.box(pole+V{-.64,0,0},{2.14,.091,.11},Cobalt,1.035);
    b.box(pole+up*.095,{.125,.28,.125},Gold);
    for(double h:{.12,.27,2.73,2.77}) b.box(pole-up*h,{.145,.071,.145},Gold);
    auto p=[&](double u,double v) {
        const double height=8.5-1.29*(1-std::abs(2*u-1));
        return pole+V{-.64+(u-.5)*.96,-height*v,(u-.5)*-1.62};
    };
    for(int i=0;i<38;i++) for(int j=0;j<16;j++) {
        const float u=j/16.f,v=i/38.f,w=(j+1)/16.f,h=(i+1)/38.f;
        auto k=b.mesh.vertices.size();
        b.face(p(u,v),p(w,v),p(w,h),p(u,h),Silk);
        for(auto uv:{Vec2f{u,v},Vec2f{w,v},Vec2f{w,h},Vec2f{u,h}}) {
            auto& t=b.mesh.vertices[k++];
            t.uv=uv;
            t.cavityAO=-32;
        }
    }
    b.finish("Swallowtail standard",false,false,true);
}

void tower(Builder& b) {
    for(double s:{-1.,1.}) b.box({s*3.27,-.5,1.56},{1.57,15.10,6.1});
    b.box({0,5.35,1.56},{4.97,3.35,6.08});
    b.box({0,-6.39,1.56},{4.97,3.13,6.08});

    b.box({0,7,1.56},{9.1,.43,7.32},Cobalt);
    b.box({0,-8,1.56},{9.1,.43,7.32},Cobalt);
    V tip{0,12.4,1.56};
    for(int i=0;i<4;++i) {
        auto at=[](int k){ return V{4.66*std::cos(k*pi*.5+pi*.25)*1.4142,7.19,1.56+3.73*std::sin(k*pi*.5+pi*.25)*1.4142}; };
        b.face(at(i+1),at(i),tip,tip,Cobalt);
    }
    b.box({0,12.6,1.56},{.123,1.32,.123},Gold);
    // The spire, three openings, and broad lip read in each orientation.
    b.box({0,13.25,1.56},{.31,.31,.31},Gold,pi*.25);
    b.box({0,7.21,1.56},{9.29,.072,7.54},Gold);
    b.box({0,6.66,1.56},{8.40,.26,6.46},Ivory);
    b.box({0,6.42,1.56},{8.23,.15,6.2},Cobalt);
    b.box({0,-8.18,1.56},{9.20,.11,7.51},Gold);
    b.box({0,-7.71,1.56},{8.33,.21,6.25},Ivory);
    b.box({0,-depth*.5,1.73},{8.44,depth+.01,6.41},Cobalt);
    for(double y:{.023,-depth-.023}) b.box({0,y,1.74},{8.47,.092,6.46},Gold);
    for(int i=-1;i<=1;++i) {
        const double x=i*1.18;
        b.box({x,5,front-.022},{.78,.97,.092},Ink);
        arch(b,{x,5.48,front-.07},.385,.065,.080,.501,Cobalt);
        b.box({x,5.48,front-.015},{.78,.95,.059},Ink);
        b.box({x,4.54,front-.050},{.95,.096,.14},Cobalt);
        for(double s:{-1.,1.})
            b.box({4.065*s,5.25,1.56+x},{.087,1.41,.72},Ink);
    }
    for(double x:{-3.51,3.51}) {
        b.box({x,-.59,front-.02},{.245,14.0,.203});
        b.box({x,6.23,front-.02},{.405,.275,.27},Cobalt);
        b.box({x,-7.48,front-.02},{.405,.275,.27},Cobalt);
    }
    b.finish("The two mouths of the belfry",false);
}

void upper(Builder& b) {
    // An offset pier makes the window the continuation of the bench
    // path. There is no straight line between the bridge and the fold.
    slab(b,-14,3.38,-37.2,bank);
    slab(b,-20.8,-14,-34,-31);
    b.box({3.31,2.4,-33.6},{.18,4.8,7.2});
    b.box({-4,2.24,-31.85},{3.36,4.48,3.7});
    b.box({-13,2.24,-35.44},{2,4.48,3.52});
    b.box({-10,2.24,-37.12},{4.18,4.48,.16});
    b.box({-5.72,2.24,-37.12},{4.64,4.48,.16});
    b.box({2.67,2.24,-37.12},{1.36,4.48,.16});
    b.box({-.70,.235,-37.12},{5.40,.47,.16});
    b.box({-.70,.50,-37.12},{5.40,.075,.17},Gold);
    b.box({-.61,.245,-36.44},{2.42,.49,.44});
    b.box({-.61,.53,-36.36},{3.25,.075,.78},Cobalt);
    b.box({-13.70,2.24,-30.5},{.60,4.48,1});
    b.box({-13.70,3.96,-32.5},{.60,1.12,3});
    b.box({-5.34,2.24,-30.25},{.68,4.48,.50},Cobalt);
    edge(b,{-13.4,0,-30.08},{-5.6,0,-30.08});
    b.box({-5.25,4.68,-31.44},{17.62,.43,3.51});
    b.box({-5.25,4.68,-36.73},{17.62,.43,1.57});
    b.box({-10.86,4.68,-34.57},{6.4,.43,2.89});
    b.box({.67,4.68,-34.57},{5.72,.43,2.89});
    for(int i=0;i<=3;++i)
        b.box({-7.67+i*1.72,4.68,-34.57},{.79,.43,2.89});
    b.box({2.67,2.23,-30.26},{1.31,4.47,.52});
    b.box({-2.34,2.23,-30.26},{.64,4.47,.52});
    for(double s:{-1.,1.}) {
        b.box({-17.4,1.7,-32.5+s*1.62},{6.8,3.4,.24});
        b.box({-17.4,.79,-32.5+s*1.47},{6.8,.11,.091},Gold);
    }
    b.box({-17.4,3.53,-32.5},{6.8,.26,3.44},Cobalt);
    b.finish("Waterside bench and first bay");
    arch(b,{-.02,2.18,-29.968},1.97,.154,.04,2.293,Cobalt,Porcelain);
    jambs(b,{-.02,0,-29.97},1.97,2.18,.29,Cobalt);
    b.box({-5.25,4.69,-29.69},{17.96,.528,.33},Cobalt);
    b.box({-5.25,4.88,-29.49},{17.95,.083,.076},Gold);
    b.box({-5.25,4.34,-29.95},{17.92,.22,.23},Porcelain);
    b.box({-5.25,4.96,-33.53},{17.95,.166,7.96},Cobalt);
    for(double x:{-12.92,-5.77,-2.16,2.23}) {
        b.box({x,2.1,-29.89},{.34,4.27,.35},Porcelain);
        b.box({x,.39,-29.89},{.45,.78,.48},Cobalt);
        b.box({x,3.98,-29.89},{.56,.44,.56},Cobalt);
        b.box({x,3.74,-29.89},{.60,.056,.59},Gold);
    }
    b.box({-.61,.574,-36.32},{3.28,.062,.75},Porcelain);
    b.box({-.61,.422,-35.97},{3.01,.071,.061},Gold);
    for(double x : {-1.95,.73}) b.box({x,.263,-36.01},{.228,.526,.40},Porcelain);
    for(double x:{-2.41,1.91}) {
        b.box({x,2.21,-36.81},{.27,4.49,.25},Cobalt);
        b.box({x,.56,-36.81},{.43,1.12,.38},Ivory);
    }
    for(double z:{-35.92,-33.20}) {
        b.box({-5.25,4.34,z},{17.52,.25,.24},Cobalt);
        b.box({-5.25,4.21,z},{17.52,.061,.23},Gold);
    }
    b.box({-5.44,2.23,-33.69},{.44,4.5,.28},Cobalt);
    b.box({-5.44,.81,-33.69},{.48,.13,.32},Gold);
    b.box({-5.5,.18,-37.03},{4.3,.36,.14},Cobalt);
    b.box({-10.67,.18,-37.03},{6.04,.36,.14},Cobalt);
    // The edge of the bench continues around the folded window bay.
    stripe(b,{-2.23,.008,-35.98},{-9.59,.008,-35.98});
    stripe(b,{-9.59,.008,-35.98},{-9.59,.008,-31.11});
    stripe(b,{-9.59,.008,-31.11},{-20.80,.008,-31.11});
    for(int i=0;i<4;++i) {
        double x=-19.95+i*1.68;
        stripe(b,{x,.003,-31},{x,.003,-34},.022,Porcelain);
    }
    for(double x:{-13.25,-5.67}) b.box({x,2.31,-30.18},{.22,4.31,.16},Cobalt);
    b.box({-9.40,4.17,-30.2},{7.6,.28,.28},Cobalt);
    b.box({-9.40,4.0,-30.2},{7.6,.056,.25},Gold);
    b.finish("Balcony, seat and brass cap",false,false);
}

void sideways(Builder& b) {
    // Two matched eaves, and a short look-out whose railing leaves the
    // lower paving course unobstructed. The inner rail continues west.
    slab(b,-8.3,4.4,-2,2);
    slab(b,-1.5,1.5,-7,-2);
    slab(b,-1.97,1.97,2,5.14);
    for(double s:{-1.,1.}) {
        b.box({1.62*s,1.7,-4.5},{.24,3.4,5});
        b.box({1.47*s,.79,-4.5},{.091,.11,5},Gold);
        if(s<0) b.box({-6.3,1.7,-1.62},{4,3.4,.24});
        else {
            b.box({-6.3,.52,1.62},{4,1.04,.24});
            b.box({-6.3,2.81,1.62},{4,1.18,.24});
            for(double x:{-7.89,-4.71}) b.box({x,1.63,1.62},{.82,1.18,.24});
        }
        b.box({-6.3,.79,1.47*s},{4,.11,.091},Gold);
        b.box({3.0*s,2.24,1.92},{.38,4.48,.31},Cobalt);
        b.box({2.93*s,2.24,-1.92},{2.88,4.48,.16});
        edge(b,{s*1.87,0,1.94},{s*1.87,0,5.04});
        edge(b,{s*4.3,0,1.92},{s*1.87,0,1.92});
    }
    edge(b,{-1.87,0,5.04},{1.87,0,5.04});
    b.box({0,3.53,-4.5},{3.4,.26,5},Cobalt);
    b.box({0,3.96,-2.10},{3.3,1.12,.26});
    b.box({-6.3,3.53,0},{4,.26,3.44},Cobalt);
    b.box({-4.30,3.96,0},{.31,1.12,3.64});
    b.box({4.31,2.24,0},{.18,4.48,4.02});
    b.box({0,4.68,0},{8.95,.43,4.35});
    b.finish("Sideways court and blind pier");
    stripe(b,{-1.39,.008,-7},{-1.39,.008,1.38});
    stripe(b,{-1.39,.008,1.38},{-8.3,.008,1.38});
    for(double s : {-1.,1.}) {
        b.box({s*3.04,4.0,1.92},{.50,.47,.41},Porcelain);
        b.box({s*3.04,3.76,1.92},{.56,.063,.45},Gold);
    }
    b.box({0,4.17,1.92},{7.6,.28,.28},Cobalt);
    b.box({0,4.0,1.92},{7.6,.056,.25},Gold);
    for(int i=0;i<4;++i) {
        double z=-6.16+i*1.68;
        stripe(b,{-1.5,.003,z},{1.5,.003,z},.022,Porcelain);
    }
    b.box({-2.91,.79,-1.81},{2.85,.11,.091},Gold);
    b.box({-6.3,1.02,1.62},{2.4,.11,.31},Cobalt);
    b.box({4.18,.22,0},{.1,.44,3.89},Cobalt);
    b.box({4.18,.45,0},{.11,.05,3.89},Gold);
    for(double z : {-1.66,1.66}) b.box({4.18,2.23,z},{.12,4.43,.24},Cobalt);
    b.finish("The continuing ceramic fillet",false,false);
}

void lower(Builder& b) {
    slab(b,-2.30,14,-35,bank);
    slab(b,9.5,12.5,-38.8,-35);
    b.box({3.62,1.74,-34.9},{11.82,3.48,.20});
    b.box({13.25,1.74,-34.9},{1.50,3.48,.20});
    b.box({13.9,1.74,-32.5},{.2,3.48,5});
    b.box({-2.18,1.78,-32.5},{.25,3.56,5});
    b.box({5.8,3.60,-32.5},{16.62,.36,5.22});
    b.box({4.0,1.74,-30.3},{4.02,3.48,.6});
    edge(b,{6,0,-30.08},{13.9,0,-30.08});
    for(double s:{-1.,1.}) {
        b.box({11+s*1.62,1.7,-36.9},{.24,3.4,3.8});
        b.box({11+s*1.47,.79,-36.9},{.091,.11,3.8},Gold);
        b.box({s*2.15,1.52,-27},{.21,3.23,6.3});
    }
    b.box({0,2.96,-27},{4.6,.35,6.3});
    b.box({11,3.53,-36.9},{3.44,.26,3.8},Cobalt);
    b.finish("The low eaves");
    stripe(b,{9.61,.008,-38.8},{9.61,.008,-31.09});
    stripe(b,{9.61,.008,-31.09},{1.87,.008,-31.09});
    stripe(b,{1.87,.008,-31.09},{1.87,.008,-30});
    b.box({9.9,3.25,-30.04},{8.12,.27,.28},Cobalt);
    b.box({9.9,3.09,-30.04},{8.12,.056,.27},Gold);
    for(double x : {6.13,13.7}) b.box({x,1.72,-30.04},{.32,3.44,.35},Cobalt);
    b.box({3.73,.79,-34.76},{11.5,.11,.091},Gold);
    b.box({-2.01,.79,-29.29},{.091,.11,10.86},Gold);
    b.box({2.01,.79,-27.25},{.091,.11,6.73},Gold);
    for(double x:{-1.81,1.81,5.91,9.64}) {
        b.box({x,1.68,-34.72},{.27,3.41,.22},Cobalt);
        b.box({x,3.03,-34.72},{.31,.095,.26},Gold);
        b.box({x,.79,-34.72},{.31,.12,.26},Gold);
    }
    for(double z : {-33.58,-29.71,-24.12}) {
        b.box({0,2.69,z},{4.11,.21,.29},Cobalt);
        b.box({0,2.57,z},{4.11,.055,.25},Gold);
    }
    b.finish("Copper around the third window",false,false);
}

void landscape(Builder& b) {
    b.box({4.5,-.64,-16},{4.55,.13,30},Water);
    b.box({0,-.64,-43.2},{13,.13,12.4},Water);
    b.box({0,-.54,-49.2},{14,.67,.56});
    b.box({-4.22,-.44,-46.5},{3,.8,4.5});
    b.box({-4.22,.03,-46.5},{2.28,.25,2.28},Cobalt);
    b.box({-4.22,.19,-46.5},{2.43,.09,2.43},Porcelain);
    b.box({-4.22,.315,-46.5},{1.13,.18,1.13},Water);
    b.box({4.53,-.94,-15.5},{4.63,.49,31});
    b.box({4.53,-1.175,-15.5},{4.69,.086,31},Cobalt);
    b.box({0,-1.36,-43.2},{13.2,1.31,12.43});
    b.box({-5.25,-.61,-33.6},{17.0,.86,7.11},Cobalt);
    b.box({-5.25,-.88,-30.02},{17.1,.118,.092},Gold);
    b.finish("Pools",false,false);
    b.box({6.85,-.41,-15.5},{1.07,2.10,33});
    b.box({6.86,.64,-15.5},{1.14,.12,33},Cobalt);
    b.arcade({6.8,3.08,-31},6.,6,.84,3.83,1,Ivory,-pi*.5);
    b.arcade({-14.5,1.78,-49.24},5.8,5,.85,9.11,1,Ivory);
    for(double x:{-20.35,-17.3,-14.40}) {
        b.box({x,1.74,-30.68},{.30,3.48,.34});
        b.box({x,2.02,-30.48},{.23,2.84,.093},Cobalt);
        b.box({x,.48,-30.48},{.48,.22,.12},Gold);
    }
    b.box({-17.35,-.43,-32.3},{6.9,.64,3.64},Cobalt);
    b.box({-17.35,3.61,-32.3},{7.18,.23,3.87},Cobalt);
    b.box({-17.35,3.51,-30.32},{7.18,.086,.13},Gold);
    b.box({-19.36,-8.41,-32.4},{2.77,15.4,3.54});
    b.box({-19.36,-1.71,-32.4},{3.44,.65,3.82},Cobalt);
    b.box({-19.36,-2.01,-32.4},{3.34,.184,3.74},Gold);
    // Masonry around the optional bay leaves a clear sightline to both decks.
    for(double z:{-18.95,-9.05}) b.box({-20.55,.36,z},{1.1,4.78,3.29});
    b.box({-20.55,2.6,-14},{1.1,1.,13.2});
    b.box({-20.55,-1.88,-14},{1.1,.96,13.2});
    b.box({-20.55,-2.13,-14},{1.42,.34,13.56},Cobalt);
    b.box({-20.55,3.08,-14},{1.42,.34,13.56},Cobalt);
    for(double z:{-17.42,-10.58}) b.box({-19.91,.35,z},{.23,3.66,.23},Cobalt);
    for(double h:{-1.5,2.19}) b.box({-19.91,h,-14},{.23,.19,7.08},Gold);
    b.arcade({-20.6,-7.75,-20},12.,1,1.07,19.,1,Ivory,-pi*.5);
    for(double z:{-20.,-8.}) {
        b.box({-19.99,.34,z},{.36,5.42,.38},Ivory);
        b.box({-19.99,2.76,z},{.43,.44,.54},Cobalt);
        b.box({-19.99,2.52,z},{.47,.07,.56},Gold);
        b.box({-19.99,-1.58,z},{.43,.77,.54},Cobalt);
    }
    b.finish("The high bank",false);
    b.arcade({-39,-14,17},11.,8,2,20,1,Ivory);
    b.arcade({-60,-21,34},14.,9,2,28,1,Ivory);
    b.arcade({13,-10.3,25},9.,7,2,21,1,Ivory,pi*.5);
    b.arcade({26,-15,26},13.,6,3,29,1,Ivory,pi*.5);
    b.arcade({47,-20,53},13.,9,2,33,1,Ivory,pi*.5);
    for(int i=0;i<7;++i) {
        const double z=29.-i*12.3,h=4+std::abs((i*19)%11);
        b.box({18.3,-19.5-h,z},{4.82,28,7.1});
        b.box({18.3,-5.5-h,z},{5.1,.72,7.4},Cobalt);
        b.box({18.3,-6.1-h,z},{5.04,.15,7.3},Gold);
        b.box({18.3,-6.3-h,z},{4.15,3.8,6.6});
        b.box({32.6,-18.8-h,z+5},{8.76,36.,7.2});
        b.box({32.6,-1.-h,z+5},{8.94,.68,7.36},Cobalt);
    }

    b.tower({12.7,-7.5,-5},1.27,1,Cobalt);
    b.finish("Distant spans",false,false);
    b.birds({10.4,-5.16,-6.87},6,7.8);
    b.finish("Swifts over the port",false,false,true);
}

} // namespace

void buildWhiteBridge(WorldState& w,Illustration& ink,Crossing& c) {
    c.start={0,0,.15};
    c.bearing=0;
    c.pitch=-.08;
    ink.charts[c.side].toCity=math::translation({-26,-7.7,-30.4})*math::rotationY(.70)*math::rotationZ(-pi/2);
    ink.charts[c.bottom].toCity=math::translation({0,-depth,0})*math::rotationZ(pi);
    ink.charts[c.bottom].exposedEntrance=true;
    ink.charts[c.top].exposedEntrance=true;
    Builder top(w,c.top),side(w,c.side),bottom(w,c.bottom);
    crossing(top,false);
    crossing(bottom,true);
    tower(top);
    upper(top);
    sideways(side);
    lower(bottom);
    landscape(top);
    flag(top);
    join(w,{c.top,{-20.8,0,-32.5},right},{c.side,{0,0,-7},south});
    join(w,{c.side,{-8.3,0,0},right},{c.bottom,{11,0,-38.8},south});
    c.toPool={c.bottom,{0,0,2},north};
    c.overlook={c.top,{-20,-1.4,-14},right,6.6,3.50};
}
} // namespace axiom::game::eclipse
