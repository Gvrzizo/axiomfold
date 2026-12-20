#include "game/levels/EclipseCity.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace axiom::game::eclipse {
namespace {

using namespace render;
using V = Vec3d;
constexpr double pi = math::kPi;
// Rear flags flutter toward the far side of the return arcade. Their
// greatest possible reverse excursion is .63+.24+.10-.70 = .27 m.
constexpr double hoistZ = -47.15;
constexpr V up{0,1,0}, down{0,-1,0}, front{0,0,-1}, back{0,0,1};
constexpr V left{-1,0,0}, right{1,0,0};

// Draft in the reference elevation (+z into the city). Convert both positions
// and normals once here. All later operations use the engine's right-handed cell.
Vec3f cellVector(V p) { return Vec3f::fromDouble({p.x,p.y,-p.z}); }

class City {
public:
    explicit City(WorldState& world) : world_(world) {
        for (auto name : {"ivory","cobalt","vermilion","gold","ink","ochre","silk","bird"}) {
            Material m;
            m.name = name;
            m.gridStrength = 0;
            m.shininess = 36;
            world_.addMaterial(m);
        }
    }

    void skyline();
    void surroundings();
    void frame();
    void sideViews();
    void gallery();
    void stair();
    void fabric();

private:
    WorldState& world_;
    geometry::MeshData mesh_;
    uint32_t seed_ = 493;
    double random() {
        seed_ = 1664525u*seed_+1013904223u;
        return seed_/4294967296.;
    }

    // Consecutive faces keep their spatial ordering for PortalSweep. DrawMesh
    // folds their finishes into the vertex palette for a single indexed draw.
    void finish(const char* name, bool solid=false, bool shadow=true, bool moving=false) {
        Entity e;
        e.name = name;
        e.collidable = solid;
        e.castsSunShadow = shadow;
        e.backdrop = !shadow && !moving;
        e.materialId = world_.findMaterialByName(mesh_.subMeshes.front().materialName);
        e.meshId = world_.addMesh(name,std::move(mesh_));
        world_.addEntity(e);
        mesh_ = {};
    }

    void face(V a, V b, V c, V d, Pigment m, V n, bool triangle=false,
              float phase=0, Vec2f uv0={}, Vec2f uv1={1,1}) {
        const auto& name = world_.materials[m].name;
        auto& ranges = mesh_.subMeshes;
        if (ranges.empty() || ranges.back().materialName != name)
            ranges.push_back({name,name,static_cast<uint32_t>(mesh_.indices.size()),0});
        auto put = [&](V p, Vec2f uv) {
            geometry::Vertex v;
            v.position = cellVector(p);
            v.normal = cellVector(n.normalized());
            v.uv = uv;
            if (m==Silk || m==Bird) v.cavityAO = phase;
            mesh_.vertices.push_back(v);
        };
        const auto i = static_cast<uint32_t>(mesh_.vertices.size());
        put(a,uv0);
        put(b,{uv1.x,uv0.y});
        put(c,uv1);
        if (!triangle) put(d,{uv0.x,uv1.y});
        // Reflection reverses winding. Keep normals consistent on both
        // conventional boxes and inverted vaults.
        bool flip = (b-a).cross(c-a).dot(n)>0;
        auto tri = [&](uint32_t j, uint32_t k) {
            mesh_.indices.insert(mesh_.indices.end(),{i,i+(flip?k:j),i+(flip?j:k)});
            ranges.back().indexCount += 3;
        };
        tri(1,2);
        if (!triangle) tri(2,3);
    }

    void box(double x,double y,double z,double w,double h,double depth,Pigment m=Ivory) {
        double l=x-w*.5, r=x+w*.5, b=y-h*.5, t=y+h*.5, j=z-depth*.5, k=z+depth*.5;
        V a{l,b,j}, c{r,b,j}, e{r,t,j}, f{l,t,j}, g{l,b,k}, i{r,b,k}, o{r,t,k}, u{l,t,k};
        face(a,c,e,f,m,front);
        face(g,i,o,u,m,back);
        face(a,f,u,g,m,left);
        face(c,e,o,i,m,right);
        face(f,e,o,u,m,up);
        face(a,c,i,g,m,down);
    }

    void drum(double x,double y,double z,double r,double top,double h,Pigment m,
              int sides=16,bool caps=true) {
        auto point = [&](double a,bool end) {
            double radius = end ? top : r;
            return V{x+std::cos(a)*radius, y+(end?h:0), z+std::sin(a)*radius};
        };
        for (int i=0; i<sides; ++i) {
            double a=i*2*pi/sides, b=(i+1)*2*pi/sides, mid=(a+b)*.5;
            face(point(a,false),point(b,false),point(b,true),point(a,true),m,
                 {std::cos(mid),(r-top)/h,std::sin(mid)});
            if (!caps) continue;
            if (top>.04) face(point(a,true),point(b,true),{x,y+h,z},{},m,h>0?up:down,true);
            face(point(a,false),point(b,false),{x,y,z},{},m,h<0?up:down,true);
        }
    }

    void arch(double x,double y,double z,double r,double depth,int s,Pigment m,bool trim) {
        int n = trim ? 22 : 10;
        auto point = [&](double angle,double k,bool atTop=false,double bevel=0.) {
            return V{x+std::cos(angle)*(r+bevel), y+s*(atTop?r+.05:std::sin(angle)*(r+bevel)), z+k};
        };
        for (int i=0; i<n; ++i) {
            double a=i*pi/n, b=(i+1)*pi/n;
            for (double k : {0.,depth})
                face(point(a,k),point(b,k),point(b,k,true),point(a,k,true),m,k?back:front);
            face(point(a,0),point(b,0),point(b,depth),point(a,depth),m,
                 {-std::cos(.5*(a+b)),-s*std::sin(.5*(a+b)),0});
            if (trim) face(point(a,-.03),point(b,-.03),point(b,-.03,false,r*.037),
                           point(a,-.03,false,r*.037),Gold,front);
        }
    }

    void bridge(double l,double r,double y,double z,int n,double depth,int s=1,
                double rel=.125,bool trim=true,Pigment m=Ivory) {
        double pitch=(r-l)/n, pier=pitch*rel, radius=(pitch-pier)*.5;
        double top=y+s*(radius+.22), center=z+depth*.5;
        box((r+l)*.5,top,center,r-l,.48,depth,m);
        if (trim) {
            box((r+l)*.5,top+s*.22,center,r-l,.065,depth+.21,Gold);
            box((r+l)*.5,top+s*.4,center,r-l,.22,depth+.08,m);
        }
        for (int i=0; i<=n; ++i) {
            double x=l+i*pitch;
            box(x,y+s*(radius-90)*.5,center,pier,90+radius+.07,depth,m);
            if (trim) {
                box(x,y-s*.08,center,pier+.16,.32,depth+.15,m);
                box(x,y-s*.26,center,pier+.23,.08,depth+.24,Gold);
            }
            if (i<n) arch(x+.5*pitch,y,z,radius,depth,s,m,trim);
        }
    }

    void block(double x,double top,double z,double w,double depth,int s=1,bool trim=true) {
        box(x,top-s*48,z,w,96,depth);
        if (!trim) return;
        box(x,top-s*.32,z,w+.18,.48,depth+.22);
        box(x,top-s*.6,z,w+.32,.12,depth+.34,Gold);
        for (int i=-2; i<=2; ++i) {
            box(x+i*w*.14,top-s*w*.34,z-depth*.5-.02,w*.043,w*.31,.072,Ink);
            box(x+i*w*.14,top-s*w*.51,z-depth*.5-.04,w*.0602,.085,.14,Gold);
        }
        for (int u : {-1,1}) {
            for (int i=-1; i<=1; ++i)
                box(x+u*(w*.5+.018),top-s*w*.34,z+i*depth*.18,.048,w*.30,depth*.054,Ink);
            if (w>4) box(x+u*w*.46,top-s*48,z-depth*.5-.032,.044,95.6,.075,Gold);
        }
    }

    void tower(double x,double y,double z,double r,int s=1,Pigment cap=Vermilion,bool entrance=false) {
        // The crown has an inhabited lintel and jambs instead of the
        // usual solid drum. Keep the whole 3 x 3.4 m throat unobstructed.
        if(!entrance) {
            block(x,y-s*r*2.65,z,2.9*r,2.9*r,s);
            drum(x,y-s*3*r,z,r*1.66,1.66*r,s*.45*r,Ivory,12);
            drum(x,y-s*2.57*r,z,r*1.78,r*1.78,.115*s*r,Gold);
            drum(x,y-s*2.45*r,z,r*1.5,r*1.12,1.24*s*r,Ivory,12);
            drum(x,y-s*1.27*r,z,r*1.22,r*1.22,.16*s*r,Cobalt,12);
            for (int j=0; j<12; ++j) {
                double a=2*pi*j/12;
                drum(x+std::cos(a)*r*.91,y-s*1.16*r,z+std::sin(a)*r*.91,.098*r,.098*r,1.24*s*r,Ivory,6,false);
            }
        }
        drum(x,y,z,1.19*r,r*1.19,.135*s*r,Ivory,12);
        drum(x,y+s*r*.1,z,1.3*r,r*1.3,.085*s*r,Gold);
        drum(x,y+s*r*.18,z,r*1.25,.028,3.88*r*s,cap,12);
        if(cap==Cobalt) for(double a:{1.50,1.81}) {
            double band=r*(1.356-a*.312);
            drum(x,y+s*r*a,z,band,band,r*.12*s,Gold,12);
        }
        drum(x,y+s*r*3.93,z,.051*r,.021*r,1.8*r*s,Gold,8);
        drum(x,y+s*r*4.18,z,r*.125,r*.11,.23*s*r,Gold,8);
    }

    void diamond(double x,double y,double z,double w,double h,double thickness=.17) {
        V points[] = {{w,0,0},{0,h,0},{-w,0,0},{0,-h,0}};
        V p{x,y,z};
        for (int i=0; i<4; ++i) {
            V a=points[i], b=points[(i+1)%4];
            face(p+a,p+b,p+b*(1-thickness),p+a*(1-thickness),Gold,front,thickness==1);
        }
    }

    void flag(double x,double y,double z,double w,double h,float phase) {
        auto p = [&](double u,double v) { return V{x+(u-.5)*w,y-h*v,z}; };
        constexpr int slices=48, across=12;
        for (int i=0; i<slices; ++i) for (int j=0; j<across; ++j) {
            float a=float(j)/across,b=float(j+1)/across,c=float(i)/slices,d=float(i+1)/slices;
            face(p(a,c),p(b,c),p(b,d),p(a,d),Silk,front,false,phase,{a,c},{b,d});
        }
    }
};

void City::skyline() {
    for (int i=-11; i<21; ++i) {
        // Consume the study's LCG in order, independent of argument evaluation order.
        double x=i*9+random()*3, y=-8-random()*43, z=100+random()*50, w=5+random()*8;
        block(x,y,z,w,10,1,false);
        if (i%3==0) {
            double top=-19-random()*16;
            // At 100+ metres the lantern and spire read as a single shape.
            const double r=1.2+random();
            block(x,top-2.6*r,110,2.9*r,2.9*r,1,false);
            drum(x,top-2.7*r,110,1.6*r,1.1*r,1.6*r,Ivory,8);
            drum(x,top-1.12*r,110,r,r,1.3*r,Ink,8);
            drum(x,top,110,1.3*r,1.3*r,.19*r,Gold,8);
            drum(x,top+.18*r,110,1.25*r,.025,3.88*r,Vermilion,8);
            drum(x,top+3.93*r,110,.051*r,.021*r,1.8*r,Gold,5);
        }
        if (x>47 || x<-18) {
            double top=17+random()*23;
            block(x,top,86+random()*30,8,9,-1,false);
        }
    }
    bridge(-120,193,-12,84,30,2,1,.16,false);
    bridge(-130,180,-30,64,26,3,1,.11,false);
    finish("Far city",false,false);
    block(-17,15,59,12,10);
    block(-8,-5,62,4,7);
    // Set the arcades one bay behind the walking deck. Preserve the angular
    // pitch at the terrace and leave space for the high reverse landing.
    bridge(-47.2,131.4,-1.19,61.2,10,2.94,1,.084);
    bridge(20,98,21,54,10,2,-1);
    finish("Solar viaduct");
    tower(6,-16.5,39,1.45);
    block(2,-20,34,3.6,7);
    tower(-4,-4.6,32,1.74);
    block(-10,-4,29,5.5,9);
    tower(18.59,10.8,31,1.61,-1,Cobalt,true);
    block(26.9,6.7,26,6,8,-1);
    // One broad west-facing opening allows a clear view of the day sky
    // from under the high bridge. The last bay still cuts the main frame.
    bridge(-15.2,-6,4.3,25,1,2.6,1,.097);
    arch(-30.8,4.3,25,15.15,2.6,1,Ivory,true);
    box(-46.4,-33.1,26.3,.90,105.2,2.6);
    box(-15.2,13.99,26.3,.90,10.95,2.6);
    box(-30.8,19.67,26.3,32.1,.48,2.6);
    bridge(-26,115,-22,22,17,2.7,1,.091);
    bridge(25.2,106.4,8.1,23,9,2.1,-1,.12);
    finish("Bell towers");
    block(-22,33,17,12,8);
    block(-21.3,6,20,4.5,8);
    block(28,-3,17,6,9);
    block(33,12,22,7,8,-1);
    tower(33,-19,19,1.23);
    tower(54,-6,26,3.1);
    block(42,-9,18,5,8);
    bridge(23,121,-12,13,12,2.2);
    block(17.5,-21,13,4,5);
    box(3,-16,15,145,.27,1.4,Vermilion);
    for (int i=-3; i<5; ++i) box(i*15,-45,15,.38,58,1,Vermilion);
    finish("East and west cantons");
}

void City::surroundings() {
    // The suspended cornice and the sloping eastern facade cut the bands of
    // blue shadow across the steps. Give the latter a return at either end.
    box(1.5,11,-39,8,.22,13);
    for (double x : {-2.48,5.48}) {
        box(x,10.90,-39,.08,.14,13.05,Gold);
        box(x,11.27,-39,.18,.36,13.02,Cobalt);
    }
    for (double z : {-32.55,-36.,-39.5,-43.}) {
        box(1.5,10.89,z,7.98,.10,.16,Cobalt);
        box(1.5,10.85,z,7.96,.04,.04,Gold);
    }
    for (double x : {-2.14,-2.04,5.04,5.14}) box(x,10.86,-39,.046,.084,13,Gold);
    block(-23.4,26,-2,6,9);
    block(-26,32,-19,9,9);
    block(21,35,3,6,11,-1);
    block(23,-11,0,4.5,10);
    block(-13.52,26,-27,2.14,6);
    box(-26.45,0,-25,10,90,20);
    // The western arcade looks along this slot between the abutments.
    tower(-18.72,6.32,-20,1.27,-1,Cobalt);
    tower(-17.34,-10.2,-22,1.22);
    bridge(-42,-11,15,-31,3,2,-1);
    face({6,7,-31},{6,35,-3},{6,59,-3},{6,59,-31},Cobalt,left);
    face({6,7,-31},{7,7,-31},{7,35,-3},{6,35,-3},Ivory,{0,-1,1});
    box(6.5,33,-31,1,52,.09,Cobalt);
    block(11.3,23,-21,6,6);
    for (double z : {-23.6,-23.42,-18.5}) box(8.27,0,z,.07,45,.036,Gold);
    for (double z : {-21.35,-21.18}) box(8.27,0,z,.07,45,.054,Gold);
    tower(13.37,12,-6,1.37,-1);
    box(-11.3,13.9,-24,3.12,.12,.12,Gold);
    box(16.36,14.9,15.68,1.73,.16,.15,Gold);
    box(-18.07,12.4,2.42,5.1,.14,.13,Gold);
    finish("Flanking towers and shadow sails");

    // A return elevation behind the landing. Alternate upright and inverted
    // buildings so neither the floor nor a ceiling closes off the horizon.
    bridge(-98,82,-3,-78,17,2.8,1,.125,false);
    bridge(-65,77,23,-82,11,3,-1,.13,false);
    bridge(-55,60,-21,-57,10,2.2,1,.125,false);
    tower(-8,2,-69,1.92);
    tower(8,12,-62,1.3,-1,Cobalt);
    tower(-28,-5,-49,2.1);
    tower(27,-1,-50,1.67,1,Cobalt);
    block(18,6,-44,7,6);
    block(-22,-9,-43,8,8);
    finish("City beyond the terrace",false,false);
    bridge(9,66,1,-38,6,2);
    bridge(-84,-18,-6,-32,7,2.7);
    finish("Flank bridges");
    bridge(-87,78,-23,-12,16,2.9,1,.10,false);
    bridge(-93,91,-34,1,16,3.4,1,.08,false);
    finish("Lower arcades",false,false);
    for (int s : {-1,1}) {
        for (int j=0; j<6; ++j) {
            double x=s*(44.+4*(j%3)), z=-55+j*11.;
            block(x,j%2 ? -6+j : 16+j,z,5,6,j%2 ? 1:-1,false);
            block(x+s*(27+j),-8-j*2,z+7,7,6,1,false);
        }
        finish(s<0?"West skyline":"East skyline",false,false);
    }

    // A proscenium for the return view, with the middle arch left open.
    bridge(-17.1,7.9,7.7,-46.4,3,1.55,1,.105,true,Cobalt);
    for (double x : {-13.55,3.72}) {
        block(x,15.4,-41,3.35,3);
        box(x,7.26,-39.42,3.1,7,.22,Cobalt);
        diamond(x,7.5,-39.28,1.15,1.74,.08);
        diamond(x,7.5,-39.27,.45,.79,1);
    }
    box(-6,11.45,-45.6,21,.16,2.1,Gold);
    for (double x : {-12.38,.35}) {
        box(x,12.6,hoistZ,2.31,.115,.13,Gold);
        for (int side : {-1,1}) {
            box(x+side,12.17,hoistZ,.078,.96,.085,Gold);
            box(x+side,11.82,hoistZ+.45,.11,.11,.90,Cobalt);
        }
    }
    for (double x : {-11.87,2.04}) {
        for (double z : {-40.12,-41.9}) box(x,7.1,z,.06,17,.052,Gold);
        for (int j=-1;j<=1;++j) {
            box(x,7.6,-41+j*.46,.08,3.35,.26,Cobalt);
            box(x,5.85,-41+j*.46,.09,.09,.35,Gold);
        }
    }
    finish("Western arcade");
}

// Looking straight down the passage, the end openings frame different
// bell towers. Build the arcades in elevation and quarter-turn them about Y.
void City::sideViews() {
    for (int s : {-1,1}) {
        bridge(-55,55,-15,32,11,2,1,.09);
        bridge(-96,96,-24,58,16,3,1,.11,false);
        if(s<0) bridge(-72,72,17,61,9,2,-1,.12,false);
        else bridge(-64,64,11,61,8,2,-1,.12,false);
        tower(1.65,-12.2,48,1.25,1,s<0?Cobalt:Vermilion);
        tower(-9,-3.15,41,1.29,-1,s<0?Vermilion:Cobalt);
        for (auto& v : mesh_.vertices) {
            auto a=v.position, n=v.normal;
            v.position={-s*a.z,a.y,s*a.x-10};
            v.normal={-s*n.z,n.y,s*n.x};
        }
        finish(s<0?"Western aqueduct":"Eastern aqueduct");
    }
}

void City::frame() {
    for (double x : {frameX-pierOffset,frameX+pierOffset}) {
        // A deep embrasure in the foot of each pier, not a painted door.
        box(x,(15.+lintel)*.5,frameZ,2*pierHalf,15.-lintel,2.12,Cobalt);
        if(x<0) box(x,deck+.19,frameZ,2*pierHalf,.8,2.12,Cobalt);
        for (int s : {-1,1}) {
            box(x,deck+1.12,frameZ+s*.915,2*pierHalf,2.35,.29,Cobalt);
            box(x,deck+1.27,frameZ+s*.77,2*pierHalf+.018,1.53,.035,Gold);
        }
        if(x<0) box(x,deck+.59,frameZ,2*pierHalf+.02,.061,1.58,Gold);
        for (double dx : {-.54,.54}) box(x+dx,.94,8.92,.042,28.96,.06,Gold);
        for (double y : {crown,.93,-12.14}) {
            diamond(x,y,8.842,.49,.49);
            diamond(x,y,8.84,.21,.21,1);
        }
        for (int j : {-1,1}) for (int k=0; k<3; ++k)
            box(x,.93+j*(.91+k*.24),8.898,.72-.14*k,.071,.045,Gold);
    }
    diamond(1,crown,8.838,1.03,.51);
    for (int j=-1; j<=1; ++j) box(1+j*.16,crown,8.848,.065,.295,.09,Gold);
    for (int s : {-1,1}) {
        box(1+s*6.52,crown,8.878,10.61,.042,.078,Gold);
        diamond(1+s*12.22,crown,8.845,.305,.215,.65);
    }
    box(1,crown,frameZ,29,2*pierHalf,2.12,Cobalt);
    for (double y : {14.41,15.43}) box(1,y,8.89,29,.048,.074,Gold);
    finish("Cobalt frame",true);
}

void City::gallery() {
    constexpr double frontZ=8.9, rearZ=11.1;
    constexpr double ceiling=lintel-.29;
    constexpr double west=-12.32, east=14.32;
    box(1,deck-.175,10,29,.35,2.48,Cobalt);
    // Recessed roof lights admit genuine shafts of sunlight. Both fascias
    // and the brass string courses continue along the full length.
    for (int side : {-1,1}) box(1,lintel-.145,10+side*.98,29,.29,.52,Cobalt);
    double previous=-13.5;
    for (double opening : {-8.3,-3.5,1.3,6.1,10.9,16.1}) {
        double end=opening-.60;
        box((previous+end)*.5,lintel-.145,10,end-previous,.29,1.44,Cobalt);
        if (opening<15)
            for (int s : {-1,1}) box(opening+s*.60,lintel-.156,10,.044,.254,1.44,Gold);
        previous=opening+.60;
    }
    for (double z : {frontZ,rearZ}) {
        for (double h : {lintel-.073,deck-.25}) box(1,h,z+(z<10?-.16:.16),29,.049,.042,Gold);
        // Low continuous sills. The first bay after the bindings is door height.
        double start = z<10 ? -8.84 : west;
        box((east+start)*.5,deck+.267,z,east-start,.54,.20,Cobalt);
        box((east+start)*.5,deck+.55,z,east-start,.065,.24,Gold);
    }
    box(-11.5,deck+1.05,frontZ,1.64,2.1,.22,Cobalt);
    for (int i=0; i<=19; ++i) {
        double x=-8.77+1.20*i;
        box(x,deck+1.30,frontZ,.40,1.54,.23,Cobalt);
        box(x-.172,deck+1.31,8.776,.033,1.48,.035,Gold);
    }
    for (int i=0; i<22; ++i) {
        double x=-11.65+i*1.20;
        box(x,deck+1.31,rearZ,.247,1.55,.20,Ochre);
        box(x-.103,deck+1.31,10.99,.032,1.51,.032,Gold);
    }
    // Straps run over, under and around both fascias. Nothing crosses the passage.
    for (int i=0; i<3; ++i) {
        double x=-11.74+.46*i;
        box(x,lintel+.048,10,.264,.10,2.68,Vermilion);
        box(x,deck-.40,10,.264,.10,2.68,Vermilion);
        for (int s : {-1,1}) {
            box(x,(deck+lintel-.35)*.5,10+s*1.28,.264,lintel-deck+.35,.13,Vermilion);
            for (double h : {lintel-.10,deck-.25}) box(x,h,10+s*1.35,.264,.078,.055,Gold);
        }
        diamond(x,-12.10,8.637,.116,.29,.24);
        diamond(x,-12.10,8.633,.053,.14,1);
        for (int s : {-1,1}) box(x,-12.1+s*.58,8.644,.017,.53,.033,Gold);
    }
    finish("Gallery, door and bindings",true);

    // Carry the three bindings around the reveal so they are recognisable
    // on the walk back. They stop at the masonry and leave the floor clear.
    for (int i=0; i<3; ++i) {
        double x=-11.74+.46*i;
        box(x,deck+1.04,9.02,.247,2.08,.048,Vermilion);
        for (double h : {deck+.25,ceiling-.21}) box(x,h,9.05,.249,.041,.041,Gold);
        box(x,ceiling-.037,10,.248,.085,2.02,Vermilion);
    }
    // Inlay is only a few millimetres above the walkable floor.
    box(1,deck+.006,10,east-west,.018,2.04,Ivory);
    for (int s : {-1,1}) {
        box(1,deck+.017,10+s*.76,east-west,.014,.065,Gold);
        box(1,deck+.017,10+s*.69,east-west,.015,.026,Cobalt);
        box(1,ceiling-.04,10+s*.82,east-west,.09,.13,Gold);
        box(1,ceiling-.015,10+s*.28,east-west,.035,.033,Gold);
    }
    for (int i=0; i<11; ++i) {
        double x=-10.7+2.4*i;
        box(x,ceiling-.034,10,.104,.086,1.65,Gold);
        box(x,deck+.017,10,.034,.012,1.35,Gold);
        for (int s : {-1,1}) box(x-.09*s,ceiling-.047,10,.034,.11,1.65,Cobalt);
    }
    for (int i=0; i<=19; ++i) {
        double x=-8.77+1.20*i;
        box(x,ceiling-.119,9.015,.422,.055,.06,Gold);
        box(x,deck+.63,9.015,.422,.028,.048,Gold);
        for (int side : {-1,1}) box(x+side*.15,deck+1.30,9.02,.019,1.29,.024,Gold);
    }
    finish("Gallery inlay");
}

void City::stair() {
    constexpr int count=57;
    constexpr double start=-37.35, end=6.5;
    auto edge = [](int i,int side) {
        // Seven shorter treads meet the terrace at normal eye height.
        // The next fifty use a 29.3 cm rise, narrowing towards the pier.
        double t=double(i-7)/(count-7);
        double y=i<7 ? landing+(1.5-landing)*i/7 : 1.5+(deck-1.5)*t;
        double z=i<7 ? start+(-32.1-start)*i/7 : -32.1+(end+32.1)*t;
        // The final run swings right without changing either landing.
        const double bend = i<=41 ? 0. : (i<51 ? (i-41)*.076 : (57-i)*(.76/6.));
        double l=-8.90-4.99*t-bend;
        double w=5.-1.53*std::max(0.,(t-.68)/.32);
        return V{side<0?l:l+w,y,z};
    };
    // The backs of the stones sit on one uninterrupted incline. At most
    // one riser separates the visible nose from this walking surface.
    constexpr int breaks[] = {0,7,41,51,count};
    for (int k=0; k<4; ++k) {
        const int i=breaks[k], j=breaks[k+1];
        auto a=edge(i,-1), b=edge(i,1), c=edge(j,1), d=edge(j,-1);
        face(a,b,c,d,Ivory,(d-a).cross(b-a));
    }
    // A continuous handrail avoids catching the body at each change of
    // width. Its underside stays above the capsule's step limit.
    for (int side : {-1,1}) for (int k=0; k<4; ++k) {
        auto a=edge(breaks[k],side), b=edge(breaks[k+1],side);
        V l{-.028,0,0}, r{.028,0,0};
        auto strip = [&](double bottom,double top,Pigment m) {
            V a0=a+up*bottom, b0=b+up*bottom, a1=a+up*top, b1=b+up*top;
            face(a0+l,b0+l,b1+l,a1+l,m,(b-a).cross(up));
            face(a0+r,b0+r,b1+r,a1+r,m,up.cross(b-a));
            face(a1+l,a1+r,b1+r,b1+l,m,(b-a).cross(right));
            face(a0+l,a0+r,a1+r,a1+l,m,front);
            face(b0+l,b0+r,b1+r,b1+l,m,back);
        };
        strip(.58,.63,Cobalt);
        strip(.63,.651,Gold);
        face(a+l+up*.58,a+r+up*.58,b+r+up*.58,b+l+up*.58,Cobalt,down);
    }
    box(-4.72,landing-.36,-41.175,12.84,.72,7.65);
    auto rail = [&](double x,double y,double z,double w,double depth,double h=.55) {
        box(x,y+h*.5-.018,z,w,h-.032,depth,Cobalt);
        box(x,y+h-.016,z,w+.02,.038,depth+.02,Gold);
    };
    rail(-11.04,landing,-41.175,.20,7.65);
    rail(1.60,landing,-41.175,.20,7.65);
    rail(-8.64,landing,-44.9,5.,.20);
    rail(-.72,landing,-44.9,4.84,.20);
    rail(-9.67,landing,start,2.95,.15);
    rail(-.75,landing,start,4.9,.15);
    box(-11.49,deck-.38,7.66,6.32,.76,2.50);
    rail(-14.55,deck,7.62,.20,2.48);
    rail(-8.43,deck,7.62,.20,2.48);
    rail(-14.26,deck,6.48,.79,.14,.76);
    rail(-9.38,deck,6.48,2.16,.14,.76);
    rail(-14.06,deck,8.82,1.2,.16);
    finish("Terraces, stair bed and balustrades",true);

    for (int i=0; i<count; ++i) {
        auto a=edge(i,-1), b=edge(i,1), c=edge(i+1,1), d=edge(i+1,-1);
        double w=b.x-a.x;
        double x=(a.x+b.x+c.x+d.x)*.25, z=(a.z+c.z)*.5;
        box(x,a.y-.24,z,w,.48,c.z-a.z+.006);
        box(x,a.y-.064,a.z,w+.03,.074,.06,Gold);
        for (int s : {-1,1}) {
            if (i%3==0) box(s<0?a.x:b.x,a.y+.26,a.z,.067,.74,.064,Cobalt);
            box(x+s*(w*.5-.31),a.y+.006,z,.037,.02,c.z-a.z-.01,Cobalt);
            box(x+s*(w*.5-.23),a.y+.006,z,.06,.02,c.z-a.z-.01,Gold);
        }
    }
    for (double x : {-10.54,1.10})
        box(x,landing+.007,-41.07,.06,.02,7.52,Gold);
    for (double z : {-44.37,-44.23,-38.05})
        box(-4.72,landing+.007,z,11.65,.02,.059,Gold);
    for (double x : {-14.06,-8.81}) box(x,deck+.008,7.64,.049,.02,2.21,Gold);
    finish("Ivory nosings and fillets");
}

void City::fabric() {
    flag(-3.78,4.06,-36.1,1.91,9.8,3.5f);
    flag(16.33,14.9,15.68,.81,13.25,2.0f);
    flag(-16.23,12.4,2.42,1.21,15.4,.5f);
    flag(-11.93,13.9,-24,1.58,12.75,.8f);
    flag(-8,-3.98,24.3,1.4,10,1.5f);
    flag(-12.38,12.6,hoistZ,1.37,7.6,2.7f);
    flag(.35,12.6,hoistZ,1.21,7.5,.23f);
    for (int i=0; i<16; ++i) {
        double x=-12+random()*11,y=7+random()*3,z=23+random()*6,r=.22+random()*.23;
        for (int j : {-1,1})
            face({x,y,z},{x+r*.48*j,y+r*.32,z+.15},{x+r*j,y+r*.33,z},{x,y-.07,z-.1},
                 Bird,front,false,float(i));
    }
    finish("Wind",false,false,true);
}

} // namespace

void buildCity(WorldState& world) {
    City city(world);
    city.skyline();
    city.surroundings();
    city.sideViews();
    city.frame();
    city.gallery();
    city.stair();
    city.fabric();
}

} // namespace axiom::game::eclipse
