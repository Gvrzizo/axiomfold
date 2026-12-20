#include "game/levels/Crossing.h"

#include <cmath>

namespace axiom::game::eclipse {
namespace {
using namespace render;
using V = Vec3d;
constexpr V north{0,0,-1}, east{1,0,0}, south{0,0,1}, west{-1,0,0};
constexpr double pi = math::kPi;
constexpr double channel = -5.8, threshold = -8, nightFloor = -1.5;
constexpr double overlookSill = .575;

// Draw each wall from the actual aperture. Where two rooms touch, each
// owns just the half of the wall on its own side of the crossing plane.
void wall(Builder& b, Opening o, double span, double h=5.6) {
    const auto n=o.inward, r=V{n.z,0,-n.x};
    const auto yaw=std::atan2(n.x,n.z);
    const double w=(span-o.width)/2, sill=o.foot.y;
    auto at=[&](double x,double y,double z, double dx,double dy,double dz,Pigment m=Ivory) {
        b.box(o.foot+r*x+V{0,y,0}+n*z,{dx,dy,dz},m,yaw);
    };
    if(o.width==0) {
        at(0,h*.5,.15,span,h,.3);
        return;
    }
    for(int s:{-1,1}) {
        at(s*(w+o.width)*.5,h*.5-sill,.15,w,h,.3);
        at(s*(.5*o.width+.073),o.height*.5,.328,.15,o.height,.06,Cobalt);
    }
    if(sill>0) {
        at(0,-sill*.5,.15,o.width,sill,.3);
        at(0,-.066,.31,o.width+.34,.133,.31,Cobalt);
        at(0,-.025,.47,o.width+.35,.05,.046,Gold);
    }
    const auto lintel=h-sill-o.height;
    at(0,o.height+lintel*.5,.15,o.width,lintel,.3);
    at(0,o.height+.081,.331,o.width+.30,.163,.067,Cobalt);
}

void paving(Builder& b,double x0,double x1,double z0,double z1,double y=0) {
    b.box({(x0+x1)*.5,y-.25,(z0+z1)*.5},{x1-x0,.50,z1-z0});
}

// A hand-cut spout feeds both the large cistern and the tiny basin
// inside the first bay. A short ribbon of water follows a parabola.
void spout(Builder& b,double x,double z,double h) {
    b.box({x,h*.50,z},{.58,h,.36},Cobalt);
    b.box({x,h-.048,z},{.67,.10,.44},Ivory);
    b.box({x,h-.122,z},{.63,.046,.42},Gold);
    b.box({x,h-.29,z+.23},{.36,.17,.41},Gold);
    b.box({x,h-.28,z+.438},{.27,.10,.01},Ink);
    b.finish("Cut stone drinking spout");
    auto stream=[&](double u,int side) {
        return V{x+side*(.113-.073*u),h-.28-u*u*(h-.465),z+.436+.394*u};
    };
    for(int i=0;i<12;i++) {
        const double u=i/12.,v=(i+1)/12.;
        b.face(stream(u,1),stream(u,-1),stream(v,-1),stream(v,1),Water);
    }
    b.finish("A thin sheet of water",false,false);
}

// The pool is open to the sky. The wall between the two landings keeps
// the return walk behind the player on arrival from the lower bridge.
void cistern(Builder& b,const Crossing& c) {
    paving(b,-9,10.4,-8,-3);
    paving(b,-9,10.4,3,8.4);
    paving(b,-9,-3.7,-3,3);
    paving(b,3.7,10.4,-3,3);
    for(int s:{-1,1}) {
        b.box({3.7*s,.16,0},{.22,.64,6.23});
        b.box({0,.16,3.*s},{7.18,.64,.22});
        b.box({3.7*s,.381,0},{.24,.071,6.24},Indigo);
        b.box({0,.381,3.*s},{7.16,.071,.24},Indigo);
        b.box({3.7*s,.485,0},{.295,.066,6.30});
        b.box({0,.485,3.*s},{7.11,.066,.295});
    }
    wall(b,c.fromBridge,5.2);
    wall(b,c.toReturn,5.2);
    b.box({-4.4,2.8,8.24},{9.2,5.6,.32});
    b.box({5.4,2.8,5.87},{.60,5.6,4.5});
    b.box({10.2,2.8,-5.0},{.4,5.6,6.0});
    b.box({10.2,2.8,5.2},{.4,5.6,6.4});
    b.box({10.2,4.72,0},{.4,1.76,4.01});
    b.box({-8.44,.286,.12},{1.12,.572,16.18});
    b.box({-8.44,.595,.12},{1.19,.083,16.18},Cobalt);
    b.box({-.21,4.18,7.19},{17.15,.48,2.35});
    b.box({-.21,3.94,6.12},{17.17,.16,.27},Cobalt);
    // Beside the passage, a washing bench sits in the shade.
    b.box({-4.28,.26,7.67},{6.33,.52,.89});
    b.box({-4.28,.49,7.67},{6.45,.12,.97},Porcelain);
    b.box({-4.28,.89,7.97},{6.32,.87,.25},Cobalt);
    b.arcade({-7.68,2.05,7.76},3.4,2,.58,2.05);
    // The two walls stop at the real jamb. Shadow and surface style
    // change exactly at its centre, without a separate transition floor.
    b.box({-11.86,2.8,-8},{7.88,5.6,.29});
    b.box({3.36,2.8,-7.71},{14.08,5.6,.58});
    b.box({channel,4.95,-7.71},{4.24,1.30,.58});
    for(int s:{-1,1}) {
        b.box({channel+s*2.29,2.15,-8},{.42,4.3,.23},Cobalt);
        b.box({channel+s*2.30,2.15,-7.855},{.39,4.3,.092},Indigo);
        b.box({channel+s*2.08,2.15,-7.968},{.042,4.3,.052},Gold);
        b.box({channel+s*2.29,.285,-7.922},{.54,.57,.49},Cobalt);
    }
    b.box({channel,4.49,-7.80},{5.04,.38,1.20},Cobalt);
    b.box({channel,4.32,-7.19},{4.82,.071,.08},Gold);
    b.box({channel,4.76,-7.81},{5.32,.16,1.52});
    b.finish("Courtyard of the lower gate");
    spout(b,-.66,-3,1.47);
    b.box({0,.245,0},{7.31,.04,5.94},Water);
    b.finish("Shallow pool",false,false);

    // The shade falls diagonally across the terrace and the water.
    b.arcade({-2.84,2.64,-6.61},4.07,3,.92,2.64);
    b.box({3.265,5.21,-6.71},{12.74,.86,1.47});
    b.box({3.265,5.63,-6.73},{12.89,.13,1.66},Cobalt);
    b.arcade({5.91,3.21,-6.60},5.21,2,.88,3.21,1,Ivory,-pi/2);
    b.box({7.87,5.54,.37},{4.75,.42,15.84});
    b.box({5.78,5.67,.37},{.68,.24,15.85},Cobalt);
    // A pair of open ledges admits light across the clear centre.
    for(double z:{-4.27,-.68,3.62}) {
        b.box({-1.32,5.27,z},{14.58,.33,.39});
        b.box({-8.38,2.67,z},{.58,5.36,.70});
        b.box({-8.38,4.73,z},{.74,.72,1.45});
    }
    b.box({-8.39,5.36,.20},{.69,.41,15.93},Cobalt);
    b.finish("Slant light over the cistern");
    // Matching arcs seen in light and dark when looking along the sill.
    b.arcade({-14.72,.86,-26},3.6,12,.82,84,1,Ivory,-pi/2);
    b.finish("The colonnade spans both skies",false,false);
    // Two slim tile borders, with no breaks in the walking surface.
    for(int s:{-1,1}) {
        b.box({s*4.06,.002,0},{.046,.012,6.78},Cobalt);
        b.box({0,.002,s*3.37},{8.14,.012,.046},Cobalt);
        b.box({channel+s*1.395,.002,-6.44},{.054,.012,6.12},Cobalt);
    }
    b.finish("Waterline and guide joints",false,false);
}

// A pair of grippable rails straddles the cut between the two prints.
// Inclined members share end sections with the two level parts.
void rail(Builder& b,double x,double z0,double y0,double z1,double y1) {
    auto length=[&](double h,double w,double t,Pigment m) {
        const V p{x,y0+h,z0}, q{x,y1+h,z1}, r{w*.5,0,0}, a{0,t*.5,0};
        b.face(p-r+a,p+r+a,q+r+a,q-r+a,m);
        b.face(p-r-a,q-r-a,q+r-a,p+r-a,m);
        b.face(p+r+a,p+r-a,q+r-a,q+r+a,m);
        b.face(p-r+a,q-r+a,q-r-a,p-r-a,m);
        b.face(p-r+a,p-r-a,p+r-a,p+r+a,m);
        b.face(q-r+a,q+r+a,q+r-a,q-r-a,m);
    };
    length(.064,.18,.19,Cobalt);
    length(.811,.174,.122,Cobalt);
    length(.896,.19,.052,Gold);
    const int count=int(std::ceil((z0-z1)/2.2));
    for(int i=0;i<count;i++) {
        const double u=double(i)/count;
        b.box({x,y0+.43+u*(y1-y0),z0+u*(z1-z0)},{.102,.86,.105},Cobalt);
    }
}

void crossing(Builder& b) {
    Builder trim(b.world,b.cell);
    b.face({-7.92,0,-9.5},{-3.68,0,-9.5},{-3.68,nightFloor,-14.5},{-7.92,nightFloor,-14.5});
    paving(b,-7.92,-3.68,-9.5,-8);
    for(int i=0;i<10;i++) {
        const V p{channel,-.225-.15*i,-9.75-.5*i};
        trim.box(p,{4.24,.45,.50});
        for(int side:{-1,1}) trim.box(p+V{side*1.395,.226,0},{.046,.012,.50},Gold);
    }
    paving(b,-7.92,-3.68,-16.5,-14.5,nightFloor);
    paving(b,-7.92,-1.5,-19.5,-16.5,nightFloor);
    for(int s:{-1,1}) {
        const double x=channel+s*1.73;
        rail(b,x,-4.9,0,-9.5,0);
        rail(b,x,-9.5,0,-14.5,nightFloor);
        rail(b,x,-14.5,nightFloor,s>0?-16.45:-19.45,nightFloor);
        // One copper collar centred on the physical cut. A single
        // rivet straddles the two styles, visible from the rail or stairs.
        // The rail crown carries the capsule. Projecting millimetres of
        // metal stay in the trim mesh to avoid catching a sliding player.
        trim.box({x,.84,threshold},{.20,.247,.58},Gold);
        for(int edge:{-1,1}) trim.box({x,.84,threshold+edge*.167},{.212,.258,.041},Cobalt);
        for(int k=0;k<12;k+=2) {
            auto ring=[&](int n) {
                const auto a=n*pi/6.;
                return V{x-s*.106,.84+.060*std::sin(a),threshold+.060*std::cos(a)};
            };
            const V mid{x-s*.116,.84,threshold};
            trim.face(ring(k),ring(k+1),ring(k+2),mid,Ink);
        }
    }
    // Last landing, then a turn toward the long window.
    b.box({-5.8,nightFloor+.38,-19.39},{4.24,.76,.22},Cobalt);
    b.box({-2.84,nightFloor+1.75,-19.71},{2.68,3.50,.42},Cobalt);
    b.box({-2.84,nightFloor+1.75,-16.29},{2.68,3.50,.42},Cobalt);
    b.box({-2.84,nightFloor+3.59,-18},{2.68,.38,3.84},Cobalt);
    b.box({-3.01,nightFloor+3.89,-18},{3.02,.23,4.33},Ivory);
    b.box({-3.02,nightFloor+3.72,-18},{3.04,.09,4.25},Gold);
    for(int s:{-1,1}) {
        const double z=-18+s*1.65;
        b.box({-4.165,nightFloor+1.72,z},{.33,3.44,.32});
        b.box({-4.165,nightFloor+3.19,z},{.43,.38,.45},Cobalt);
        b.box({-4.165,nightFloor+3.01,z},{.45,.06,.47},Gold);
        b.box({-2.92,nightFloor+.84,z-s*.183},{2.84,.076,.059},Gold);
    }
    b.box({channel,nightFloor+.80,-19.39},{4.24,.09,.26},Gold);
    // The outside inlay turns the same corner as the walking line.
    trim.box({channel-1.395,nightFloor+.002,-16.85},{.046,.012,4.7},Gold);
    trim.box({-4.3475,nightFloor+.002,-19.2},{5.695,.012,.046},Gold);
    trim.box({channel+1.395,nightFloor+.002,-15.65},{.046,.012,2.3},Gold);
    trim.box({-2.9525,nightFloor+.002,-16.8},{2.905,.012,.046},Gold);
    b.finish("Continuous rail and turning stair");
    trim.finish("Tread surfaces and copper sleeves",false,false);
    b.arcade({-32.8,-1.17,-28},6.,9,1.3,84);
    b.finish("Beyond the turn",false,false);
    // Close the back of the landing where it meets the portal plane.
    // The stone extends below the visible flight to the haze.
    b.box({-3.01,-42.0,-18},{2.94,80.88,3.84},Cobalt);
    b.box({.34,-40.92,-18},{3.6,86.42,3.94},Cobalt);
    b.box({.34,2.42,-18},{3.76,.30,4.33},Ivory);
    b.finish("Rear pier of the landing",false,false);
    // The reverse face of the cistern and its foundations are visible
    // over the rails, particularly looking up from the lower landing.
    b.box({3.36,-42,-7.61},{14.08,84,.59},Cobalt);
    b.box({-11.86,-42,-7.79},{7.88,84,.31},Cobalt);
    for(int s:{-1,1}) {
        b.box({channel+s*2.39,-39.2,-8.13},{.45,89.5,.31},Cobalt);
        b.box({channel+s*2.26,-39.2,-8.29},{.052,89.5,.063},Gold);
        b.box({channel+s*2.40,3.88,-8.16},{.62,.10,.44},Gold);
    }
    b.box({channel,4.69,-8.02},{5.32,.12,.59},Gold);
    b.finish("Back of the picture frame",false,false);
}

void perimeter(Builder& b) {
    // One accessible door and three sills, one opening on each elevation.
    paving(b,10.4,14,-7,15);
    paving(b,14,30,-7,-4);
    paving(b,14,30,12,15);
    paving(b,30,33,-7,15);
    b.box({21.7,.40,-6.91},{22.6,.80,.18});
    b.box({21.7,.40,14.91},{22.6,.80,.18});
    b.box({32.91,.40,4},{.18,.80,22.});
    b.box({10.50,.40,11.7},{.20,.80,6.60});
    b.finish("The outside walk");

    // Four matching sides. A single bay on each facade lets the visitor
    // trace the whole perimeter before looking for the fifth window.
    for(int i=0;i<4;i++) {
        const double yaw=i*pi/2;
        const V dir{std::cos(yaw),0,-std::sin(yaw)}, out{std::sin(yaw),0,std::cos(yaw)};
        auto at=[&](double x,double y,double z,V size,Pigment material=Ivory) {
            b.box(V{22,y,4}+dir*x+out*(8+z),size,material,yaw);
        };
        at(0,5.31,.34,{17.06,.34,.69},Cobalt);
        at(0,5.53,.39,{17.34,.16,.79});
        at(0,5.15,.42,{17.24,.05,.68},Gold);
        for(double x:{-7.67,0.,7.67}) {
            at(x,2.61,.34,{.51,5.22,.46});
            at(x,.24,.34,{.69,.48,.67},Cobalt);
            at(x,4.94,.34,{.67,.45,.67},Ivory);
            at(x,4.69,.34,{.72,.055,.72},Cobalt);
        }
        // Recessed key stones identify the unbroken half of each face.
        const double blind=(i==3?4.:-4.);
        for(double x:{-1.44,0.,1.44}) {
            at(blind+x,3.49,.31,{.64,1.32,.075},Cobalt);
            at(blind+x,2.83,.35,{.75,.093,.17},Ivory);
        }
    }
    b.finish("The four cornices");

    // The return arcade is visible in daylight from outside the tower
    // and engraved in gold from the flight on the far side of the frame.
    b.arcade({9.68,-.56,-25},5.67,3,.93,84,1,Ivory,-pi/2);
    b.finish("Return of the upper aqueduct",false,false);
    b.arcade({11,-.34,-21},4.5,7,1.,84);
    b.finish("Northern terraces",false,false);
    b.arcade({42,-1.46,-21},7.7,6,1.3,84,1,Ivory,-pi/2);
    b.finish("Eastern terraces",false,false);
    b.arcade({7,.26,25},5.,7,1.24,84);
    b.finish("Southern terraces",false,false);
}

// Each bay has a different silhouette under the same high cornice.
void gallery(Builder& b,int i) {
    if(i!=3) paving(b,-4,4,-4,4);
    for(int s:{-1,1}) {
        b.box({s*3.3,5.4,0},{1.4,.4,8});
        b.box({0,5.4,s*3.3},{5.2,.4,1.4});
        b.box({s*3.35,4.84,0},{.72,.32,7.45},Cobalt);
        b.box({0,4.84,s*3.35},{5.96,.32,.72},Cobalt);
    }
    if(i==0) {
        // A smaller echo of the pool outside.
        b.box({-.44,.17,-2.88},{2.56,.34,1.34},Ivory);
        b.box({-.44,.40,-2.88},{2.60,.12,1.38},Porcelain);
        b.box({-.44,.48,-2.88},{2.38,.08,1.16},Cobalt);
        b.finish("Washstand");
        spout(b,-.44,-3.34,1.56);
        b.box({-.44,.524,-2.88},{2.28,.014,1.05},Water);
        b.finish("Second spring",false,false);
    } else if(i==1) {
        b.arcade({3.29,2.84,-3.36},2.24,3,.53,2.84,1,Ivory,-pi/2);
        b.box({3.29,4.37,0},{.56,.47,7.34});
    } else if(i==2) {
        // A timber screen cuts the light into thin strips.
        for(int k=-2;k<=2;k++)
            b.box({1.03*k,5.29,0},{.32,.32,5.23},Cobalt);
        for(int s:{-1,1}) {
            b.box({1.77*s,2.57,3.39},{.31,3.53,.26},Cobalt);
            b.box({1.77*s,.96,3.39},{.47,.32,.36},Ivory);
        }
        b.box({0,.39,3.15},{3.84,.78,.59});
        b.box({0,.74,3.15},{4.,.12,.66},Porcelain);
    } else if(i==3) {
        // A real shaft with an open throat. The coping is a solid guard.
        paving(b,-4,-3.33,-4,4);
        paving(b,-1.78,4,-4,4);
        paving(b,-3.33,-1.78,-4,-1.1);
        paving(b,-3.33,-1.78,1.1,4);
        for(int s:{-1,1}) {
            b.box({-2.555+.82*s,-3.30,0},{.17,8.,2.55},Cobalt);
            b.box({-2.555,-3.30,1.185*s},{1.48,8.,.17},Cobalt);
            for(double y:{.71,-1.22,-3.2,-5.21}) {
                b.box({-2.555+.82*s,y,0},{.28,.125,2.65},Ivory);
                b.box({-2.555,y,1.185*s},{1.37,.125,.28},Ivory);
            }
        }
        b.box({-2.555,-7.04,0},{1.61,.34,2.42},Ink);
        b.box({-3.49,4.01,0},{.55,.43,4.24});
        for(double z:{-1.88,1.88}) b.box({-3.49,2.,z},{.52,4.,.52});
    } else {
        // The last window faces the actual bridge. The bench stays below
        // the guard so that it does not cut across the hanging flag.
        b.box({-3.37,.24,-.32},{.66,.48,4.34},Cobalt);
        b.box({-3.34,.50,-.32},{.78,.12,4.38},Porcelain);
        b.box({-3.62,.82,-.32},{.18,.67,4.34},Cobalt);
        for(int s:{-1,1})
            b.box({-3.37,.72,-.32+2.12*s},{.68,.36,.16});
        b.box({0,overlookSill+.01,-3.48},{6.66,.094,.18},Gold);
        b.box({0,overlookSill-.14,-3.47},{6.66,.23,.13},Cobalt);
    }
}

void sideTower(WorldState& world,const Crossing& c) {
    constexpr std::array<V,4> stations={V{18,0,0},V{26,0,0},V{26,0,8},V{18,0,8}};
    constexpr std::array<V,4> compass={west,north,east,south};
    constexpr const char* names[]={"Spring","Arches","Screen","Well","Lookout"};
    Builder street(world,c.pool);
    perimeter(street);
    std::array<Opening,5> enter{},leave{};
    for(int i=0;i<5;i++) {
        const auto id=c.bays[i];
        Builder b(world,id);
        gallery(b,i);
        for(int j=0;j<4;j++) {
            const V n=compass[j];
            Opening hole{id,n*4,-n};
            if(j==(i+3)%4) enter[i]=hole;
            else if(j==(i+2)%4) leave[i]=hole;
            else if(i==4) {
                if(j==1) hole=c.fromBay;
                else hole.width=0;
            } else {
                if(j==i+1) {
                    hole.width=4.24; hole.foot.y=.82; hole.height=3.5;
                } else if(i!=0||j!=0) hole.width=0;
                const Opening face{c.pool,stations[i]+hole.foot,n,hole.width,hole.height};
                wall(street,face,8);
                if(hole.width>0) join(world,face,hole);
            }
            wall(b,hole,8);
        }
        b.finish(names[i]);
    }
    for(int i=0;i<5;i++) join(world,leave[i],enter[(i+1)%5]);
    street.finish("Four outer faces");
}
} // namespace

void buildPoolWalk(WorldState& w,Illustration& ink,Crossing& c) {
    c.fromBridge={c.pool,{2.8,0,8.4},north};
    c.toReturn={c.pool,{8,0,8.4},north};
    c.toWindow={c.pool,{-1.5,nightFloor,-18},west};
    c.fromBay={c.bays[4],{0,overlookSill,-4},south,6.6,3.5};
    auto& day=ink.charts[c.pool];
    day.lens=Lens::Threshold;
    day.center={-5.8f,2.0f,-8.f};
    day.half={2.14f,2.32f};
    day.solarSlope={5,5};
    // Concentrate shadow texels along the long oblique pool banks. The
    // five much smaller rooms need less coverage per map.
    w.cells[c.pool].sunShadowSize=1280;
    w.cells[c.pool].sunDirection={.593f,.703f,.395f};
    for(auto id:c.bays) {
        ink.charts[id].solarSlope={5,5};
        w.cells[id].sunDirection=w.cells[c.pool].sunDirection;
        w.cells[id].sunShadowSize=384;
    }
    Builder b(w,c.pool);
    cistern(b,c);
    crossing(b);
    sideTower(w,c);
}
} // namespace axiom::game::eclipse
