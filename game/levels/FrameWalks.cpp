#include "game/levels/Colophon.h"
#include "game/levels/EclipseCity.h"
#include <cmath>
#include <algorithm>

namespace axiom::game::eclipse {
namespace {
using namespace render;
using V = Vec3d;

// The handrail runs along the actual edge. The low curb and continuous
// upper bar keep horizontal contact smooth between stanchions.
void rail(Builder& b,V a,V end,bool light=false) {
    const V v=end-a, mid=(a+end)*.5;
    const double d=v.length(),yaw=std::atan2(-v.z,v.x);
    b.box(mid+V{0,.071,0},{d,.142,.17},Cobalt,yaw);
    b.box(mid+V{0,.731,0},{d,.06,.078},Cobalt,yaw);
    b.box(mid+V{0,.788,0},{d,.058,.08},Gold,yaw);
    int spans=int(std::ceil(d/(light?4.6:2.5)));
    for(int i=0;i<=spans;i++) {
        auto p=a+v*(double(i)/spans);
        b.box(p+V{0,.42,0},{.074,.82,.078},Cobalt);
        b.box(p+V{0,.65,0},{.09,.065,.09},Gold);
    }
}

void ribbon(Builder& b,V a,V end,double width) {
    const auto mid=(a+end)*.5, v=end-a;
    const double d=v.length(),yaw=std::atan2(-v.z,v.x);
    b.box(mid+V{0,.006,0},{d,.014,width},Ivory,yaw);
    for(double s:{-1.,1.}) for(double t:{.08,.24}) {
        const V p=mid+V{-v.z,0,v.x}*(s*(width*.5+t)/d);
        b.box(p+V{0,.014,0},{d,.023,.052},Gold,yaw);
    }
}

// Walk under the same viaduct that crosses the disc from the terrace.
// In this chart the soles lie at y=0 and +Z runs away from the terrace.
void underBridge(WorldState& w,Circuit& c) {
    Builder b(w,c.span), trim(w,c.span);
    c.leaf=seal(b);
    b.box({11.3,-.295,0},{85,.59,4.2},Cobalt);
    for(double h:{-.59,-.06}) b.box({11.3,h,-2.132},{85,.064,.10},Gold);
    for(int i=-3;i<=4;i++) {
        if(i==0) continue;
        double x=5+15.6*i;
        b.box({x,1.38,-1.96},{.28,2.8,.28},Cobalt);
        b.box({x,2.85,-1.96},{.46,.24,.46},Gold);
    }
    // Beyond the sweep, the player turns left and climbs the stepped
    // back of the bridge. From here the entire window fits between posts.
    constexpr double rise=1.8;
    b.face({5.17,0,2.1},{5.17,rise,5.70},{8.85,rise,5.70},{8.85,0,2.1});
    for(int i=0;i<9;++i) {
        trim.box({7.01,.2*i-.03,2.30+.4*i},{3.68,.46,.40},Ivory);
        trim.box({7.01,.2*i+.16,2.12+.4*i},{3.70,.055,.05},Gold);
        for(double x:{5.21,8.81}) {
            b.box({x,.2*i+.34,2.30+.4*i},{.16,1.3,.4},Cobalt);
            b.box({x,.2*i+1,2.30+.4*i},{.18,.06,.41},Gold);
        }
    }
    b.box({3.2,rise-.245,7.56},{11.4,.49,3.72},Cobalt);
    ribbon(trim,{7.05,rise,5.73},{7.05,rise,9.29},2.1);
    ribbon(trim,{-2.5,rise,7.56},{5.72,rise,7.56},1.65);
    rail(b,{.5,rise,5.79},{5.21,rise,5.79});
    rail(b,{.5,rise,9.33},{8.81,rise,9.33});
    rail(b,{8.81,rise,5.77},{8.81,rise,9.33});
    rail(b,{4.22,0,-2.01},{25.8,0,-2.01},true);
    rail(b,{8.80,0,2.01},{25.8,0,2.01},true);
    rail(b,{4.22,0,2.01},{5.21,0,2.01});
    rail(b,{4.22,0,-2.01},{4.22,0,2.01});
    ribbon(trim,{4.47,0,0},{26,0,0},2.82);
    for(double z:{hinge.z,2.13}) {
        b.box({hinge.x,1.90,z},{.193,3.92,.193},Gold);
        for(double y:{.48,.76,1.04,3.40}) b.box({hinge.x,y,z},{.285,.135,.285},Vermilion);
    }
    for(double x:{22.3}) {
        for(double z:{-1.92,1.92}) b.box({x,2.3,z},{.32,4.6,.32},Ivory);
        b.box({x,4.6,0},{.53,.29,4.19},Cobalt);
        b.box({x,4.43,0},{.56,.045,4.22},Gold);
    }
    // Both covered thresholds have solid reveals, with daylight around the
    // last turn and a clear recess on the pull side of the hinge.
    for(double s:{-1.,1.}) {
        b.box({24.9,1.8,s*1.77},{2.2,3.6,.54},Cobalt);
        b.box({-1,rise+1.8,7.56+s*1.65},{3,3.6,.30},Cobalt);
    }
    b.box({24.9,3.53,0},{2.2,.26,4.08},Ivory);
    b.box({-1,rise+3.53,7.56},{3,.26,3.60},Ivory);
    trim.finish("Gilt pavement",false,false);
    b.finish("High viaduct, brass bearings and overlook");
    b.tower({-2.30,4.18,0},1.31,1,Vermilion);
    for(auto& v:b.mesh.vertices) v.position.y=std::max(v.position.y,-.42f);
    b.finish("Scarlet campanile through the leaf",false,false);
    join(w,c.split.toDeck,{c.span,{26,0,0},{-1,0,0}});
}
// At the foot of the frame the square east window is a dead end. The
// continuation is on the day side, between staggered enameled cheeks.
void landings(WorldState& w,Circuit& c) {
    Builder b(w,0), trim(w,0);
    constexpr double x=16.85;
    b.box({17.0,deck-.175,-10},{3,.35,2.46},Cobalt);
    b.box({x,deck-.175,-6.94},{3.5,.35,4.1},Cobalt);
    b.box({17.0,deck+2.29,-10},{3,.28,2.55},Cobalt);
    b.box({x,deck+3.54,-6.95},{3.48,.28,4.1},Ivory);
    b.box({16.87,deck+1.72,-11.19},{3.5,3.46,.23},Cobalt);
    b.box({18.49,deck+.39,-10},{.26,.78,2.44},Cobalt);
    b.box({18.49,deck+2.05,-10},{.26,.48,2.44},Cobalt);
    for(double s:{-1.,1.}) {
        b.box({18.49,deck+1.31,-10+.869*s},{.26,1.07,.68},Cobalt);
        b.box({18.34,deck+1.31,-10+.535*s},{.035,1.12,.041},Gold);
        b.box({x+s*1.61,deck+1.70,-6.91},{.22,3.4,4.16},Cobalt);
        b.box({x+s*1.48,deck+.67,-6.91},{.054,.082,4.16},Gold);
    }
    b.box({16.1,deck+1.22,-8.68},{1.55,2.44,.31},Cobalt);
    b.box({18.04,deck+1.74,-6.52},{.84,3.48,.27},Cobalt);
    for(double s:{-1.,1.}) {
        trim.box({16.3,deck+.012,-10+s*.68},{3.56,.024,.065},Gold);
        trim.box({17.23+.29*s,deck+.014,-7.64},{.055,.028,3.40},Gold);
    }
    // The return vestibule opens into the middle arch of the terrace.
    const double a=-4.64;
    b.box({a,landing-.29,47.6},{3.44,.58,5.22},Ivory);
    b.box({a,landing+3.54,47.6},{3.44,.28,5.22},Cobalt);
    for(double s:{-1.,1.}) {
        b.box({a+s*1.61,landing+1.7,47.6},{.22,3.4,5.22},Cobalt);
        b.box({a+s*1.475,landing+.71,47.6},{.055,.073,5.22},Gold);
        trim.box({a+s*.58,landing+.006,47.5},{.05,.02,5.00},Gold);
        b.box({a+s*1.35,landing+1.71,45.42},{.45,3.44,.60},Ivory);
        b.box({a+s*1.35,landing+2.96,45.42},{.54,.12,.74},Gold);
    }
    for(int i=0;i<6;++i) trim.box({a,landing+.004,44.6-i*1.12},{2.6,.012,.028},Cobalt);
    trim.box({x,deck+1.7,-4.77},{3.44,3.4,.27},Cobalt);
    for(double s:{-1.,1.}) {
        trim.box({x+s*1.57,deck+1.7,-4.62},{.058,3.4,.047},Gold);
        trim.box({x,deck+1.7+s*1.53,-4.62},{3.22,.058,.047},Gold);
    }
    trim.box({x,deck+1.7,-4.62},{.94,.94,.12},Gold);
    trim.box({x,deck+1.7,-4.54},{.63,.63,.07},Cobalt);
    trim.finish("Bindings at the reveal",false,false);
    b.finish("The two terrace reveals");
    join(w,{0,{x,deck,-5},{0,0,-1}},{c.right,{-12,0,3.5},{0,0,-1}});
    join(w,{c.left,{10,0,0},{-1,0,0}},{0,{a,landing,50.2},{0,0,-1}});
}

void east(WorldState& w,Circuit& c) {
    Builder b(w,c.right), trim(w,c.right);
    b.box({-3.65,-.25,0},{19.7,.5,3.8},Cobalt);
    b.box({-12,-.25,2.7},{3.4,.50,1.6},Cobalt);
    b.box({-3.65,3.86,0},{19.7,.48,4},Ivory);
    b.box({-12,3.6,2.6},{3.4,.40,1.8},Cobalt);
    for(double s:{-1.,1.}) {
        b.box({-12+s*1.61,1.7,2.6},{.22,3.4,1.8},Cobalt);
        b.box({-12+s*1.47,.68,2.6},{.064,.081,1.8},Gold);
    }
    b.box({-13.6,1.82,0},{.24,3.64,4.0},Cobalt);
    b.box({-2.06,1.82,1.84},{16.55,3.64,.18},Cobalt);
    b.box({-10.7,1.82,-1.8},{5.73,3.64,.23},Cobalt);
    b.box({4.36,1.82,-1.8},{3.72,3.64,.23},Cobalt);
    b.box({-9.66,1.8,-1.14},{.62,3.6,1.45},Ivory);
    b.box({-7.66,1.8,1.26},{.62,3.6,1.10},Cobalt);
    for(int i=0;i<8;++i) {
        double x=-12.8+i*2.59;
        b.box({x,3.55,0},{.145,.14,3.61},Gold);
        trim.box({x,.011,0},{.034,.022,3.37},Ochre);
    }
    // An overlook beneath the transverse hoist. Continuing on the same
    // floor means walking back from the overlook and around the pier.
    b.box({-3.12,-.25,-3.55},{3.58,.50,3.3},Cobalt);
    rail(b,{-4.82,0,-5.08},{-1.42,0,-5.08});
    for(double x:{-4.82,-1.42}) rail(b,{x,0,-5.08},{x,0,-1.78});
    rail(b,{-7.92,0,-1.78},{-4.82,0,-1.78});
    rail(b,{-1.42,0,-1.78},{2.52,0,-1.78});
    for(double x:{-7.67,2.40}) {
        b.box({x,1.82,-1.79},{.56,3.64,.79},Ivory);
        b.box({x,1.82,-1.37},{.061,3.65,.07},Gold);
    }
    for(double y:{.68,3.35}) b.box({-2.15,y,1.70},{16.46,.063,.081},Gold);
    ribbon(trim,{-13.43,0,0},{6.18,0,0},1.48);
    ribbon(trim,{-3.12,0,-1.08},{-3.12,0,-4.95},1.46);
    // A waist-high shadow course continues through the covered joint.
    b.box({4.5,1.82,1.59},{3.4,3.64,.22},Cobalt);
    b.box({4.5,1.82,-1.59},{3.4,3.64,.22},Cobalt);
    b.box({4.5,3.52,0},{3.4,.24,3.25},Cobalt);
    trim.box({-12,1.7,3.62},{3.40,3.40,.22},Cobalt);
    for(int i=-1;i<=1;i++) trim.box({-12+i*.42,1.7,3.74},{.083,2.85,.032},Gold);
    trim.finish("Brass in the east",false,false);
    b.finish("Side light and the blind balcony");
    join(w,{c.right,{6.2,0,0},{-1,0,0}},{c.upper,{-6,0,0},{1,0,0}});
}

// The lower course of the lantern is hollow. Its arch is the same opening
// seen on its side from the east balcony.
void crownWalk(WorldState& w,Circuit& c) {
    Builder b(w,c.upper), trim(w,c.upper);
    b.box({-1.92,-.31,0},{8.16,.62,4.30},Cobalt);
    b.box({0,-.31,-12.08},{4.32,.62,19.86},Cobalt);
    b.box({-1.92,1.89,2.006},{8.16,3.78,.28},Ivory);
    b.box({-1.92,3.58,0},{8.16,.36,4.34},Cobalt);
    for(double s:{-1.,1.}) {
        b.box({-4.69,1.7,1.61*s},{2.62,3.4,.22},Cobalt);
        b.box({-4.69,.68,1.47*s},{2.62,.082,.064},Gold);
        b.box({s*1.77,1.7,-2.04},{.66,3.4,.35},Cobalt);
        b.box({s*1.44,1.66,-1.84},{.069,3.32,.08},Gold);
    }
    // From the inside bend, a slit just above eye level catches the two
    // gilt bands. The full view appears beyond the end of the parapet.
    b.box({-3.38,1.7,-1.95},{.42,3.4,.51},Cobalt);
    b.box({-2.43,.935,-2.04},{1.92,1.87,.35},Cobalt);
    b.box({-2.43,2.84,-2.04},{1.92,1.12,.35},Cobalt);
    for(double h:{1.87,2.28}) b.box({-2.43,h,-2.04},{1.92,.05,.39},Gold);
    b.box({-1.59,1.7,-2.04},{.27,3.4,.39},Cobalt);
    b.box({2.03,1.7,0},{.26,3.4,4.16},Cobalt);
    // The transom is high enough to pass under, the threshold is flush.
    b.finish("Crown vestibule");
    ribbon(trim,{-6,0,0},{-1.32,0,0},1.46);
    ribbon(trim,{0,0,1.65},{0,0,-22},2.02);
    for(double s:{-1.,1.}) {
        rail(b,{s*2.04,0,-2.13},{s*2.04,0,-18.69});
        b.box({s*2.30,1.69,-20.43},{1.60,3.38,3.14},Ivory);
        b.box({s*1.56,1.7,-18.70},{.11,3.40,.26},Gold);
        b.box({s*1.90,1.7,-18.80},{.37,3.4,.54},Cobalt);
        for(int i=0;i<3;i++)
            b.box({s*(2.13+.52*i),2.68,-18.81},{.105,1.53,.29},Gold);
        b.box({s*3.14,3.32,-8.62},{.32,6.82,.40},Cobalt);
        b.box({s*2.97,3.32,-8.42},{.06,6.82,.06},Gold);
    }
    // The hoists stay on the two banks. A transverse beam here would
    // hide the upright threshold when seen from the east balcony.
    for(double s:{-1.,1.})
        b.box({s*3.16,6.79,-8.62},{.58,.14,.57},Gold);
    b.box({0,3.67,-20.36},{6.75,.54,3.28},Cobalt);
    b.box({0,3.97,-20.36},{6.91,.08,3.5},Gold);
    b.box({0,-8.1,-21.20},{4.42,15.2,4.26},Cobalt);
    for(int i=-3;i<=3;++i) b.box({double(i)*.55,-2,-19.035},{.075,2.2,.11},Gold);
    trim.finish("Gilt pavement",false,false);
    b.finish("Roofless walk to the double rings");
    // The suspension points follow the city's old vertical, so the hem
    // lifts away from the floor of the inverted bridge.
    for(double s:{-1.,1.}) {
        b.flag({s*2.91,0,-8.05},.76,-6.25,s<0?-2:-4);
    }
    b.birds({-5,2.65,-16},13,11);
    b.finish("Upriver silk and rising flock",false,false,true);
    join(w,{c.upper,{0,0,-22},{0,0,1}},c.hall.entrance);
}

void west(WorldState& w,Circuit& c) {
    Builder b(w,c.left), trim(w,c.left);
    b.box({0,-.25,0},{20,.5,3.6},Cobalt);
    b.box({0,3.57,0},{20,.34,3.6},Cobalt);
    ribbon(trim,{-10,0,0},{10,0,0},1.46);
    for(double s:{-1.,1.}) {
        b.box({s*8,1.7,1.615},{4,3.4,.23},Cobalt);
        b.box({s*8,1.7,-1.615},{4,3.4,.23},Cobalt);
        for(double z:{-1.47,1.47}) b.box({s*8,.68,z},{4,.09,.06},Gold);
        rail(b,{-6,0,s*1.66},{6,0,s*1.66});
    }
    for(int i=-2;i<=2;++i) {
        const double x=i*2.89;
        for(double s:{-1.,1.}) {
            b.box({x,1.7,s*1.65},{.37,3.4,.36},i%2?Ivory:Cobalt);
            for(double y:{.76,2.91}) b.box({x,y,s*1.65},{.52,.073,.43},Gold);
        }
        // A second rank outside the balustrade frames the passing city.
        b.box({x,1.71,4.10},{.48,3.48,.83},Cobalt);
        b.box({x,.76,4.10},{.61,.22,1.04},Gold);
        for(double s:{-1.,1.}) b.box({x+s*.189,1.69,3.685},{.042,3.4,.038},Gold);
        b.box({x,.052,2.79},{.31,.34,2.65},Cobalt);
        b.box({x,3.29,0},{.29,.22,3.3},Ivory);
        b.box({x,3.16,0},{.32,.052,3.3},Gold);
    }
    b.box({0,3.57,3.02},{12.06,.34,2.70},Cobalt);
    b.box({0,3.38,3.66},{12.02,.06,.11},Gold);
    b.box({0,-.14,4.08},{12.06,.45,1.15},Cobalt);
    // Offset the piers so each bend has a dark interior with no sky cut.
    for(double s:{-1.,1.}) b.box({s*6.8,1.7,s*.97},{1.30,3.4,1.1},Cobalt);
    trim.finish("Gilt pavement",false,false);
    b.finish("Western hanging gallery");
    join(w,{c.span,{-2.50,1.80,7.56},{1,0,0}},{c.left,{-10,0,0},{1,0,0}});
}
} // namespace

void mountWalks(WorldState& w,Circuit& c) {
    landings(w,c);
    east(w,c);
    crownWalk(w,c);
    underBridge(w,c);
    west(w,c);
}
} // namespace axiom::game::eclipse
