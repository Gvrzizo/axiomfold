#include "game/levels/PrintBuilder.h"
#include "engine/geometry/Primitives.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace axiom::game::eclipse {
using namespace render;
using geometry::Primitives;
using V=Vec3d;

CellId room(WorldState& w,const char* name) {
    const auto id=w.addCell(name);
    auto& c=w.cells[id];
    c.daylight=true;
    c.sunShadowSize=512;
    c.sunDirection={.716f,.651f,.256f};
    return id;
}

void join(WorldState& w,Opening a,Opening b) {
    const auto frame=[](Opening o) {
        const V up{0,1,0};
        return math::fromBasisAndOrigin(up.cross(o.inward),up,o.inward,o.foot+up*(o.height*.5));
    };
    w.addPortalPair(a.cell,b.cell,frame(a),frame(b),{float(a.width*.5),float(a.height*.5)});
}

void Builder::box(V p,V s,Pigment m,double yaw) {
    mesh.append(Primitives::makeBox(s.x,s.y,s.z,world.materials[m].name),
                math::translation(p)*math::rotationY(yaw));
}

void Builder::face(V a,V b,V c,V d,Pigment m) {
    auto n=(b-a).cross(c-a);
    if(n.lengthSq()<1e-16) n=(c-a).cross(d-a);
    if(n.lengthSq()<1e-16) return;
    const auto i=uint32_t(mesh.vertices.size());
    auto& parts=mesh.subMeshes;
    const auto& name=world.materials[m].name;
    if(parts.empty() || parts.back().materialName!=name)
        parts.push_back({name,name,uint32_t(mesh.indices.size()),0});
    for(const auto v:{a,b,c,d}) mesh.vertices.push_back({Vec3f::fromDouble(v),Vec3f::fromDouble(n.normalized())});
    mesh.indices.insert(mesh.indices.end(),{i,i+1,i+2,i,i+2,i+3});
    parts.back().indexCount+=6;
}

void Builder::tower(V p,double r,int s,Pigment cap) {
    auto drum=[&](double bottom,double height,double lo,double hi,Pigment m,V offset={}) {
        const auto cone=Primitives::makeFrustum(12,r*(s>0?lo:hi),r*(s>0?hi:lo),height*r,world.materials[m].name);
        mesh.append(cone,math::translation(p+V{0,s*r*(bottom+height*.5),0}+offset));
    };
    box(p-V{0,s*(2.7*r+20),0},{2.9*r,40,2.9*r});
    drum(-3,.49,1.66,1.66,Ivory);
    drum(-2.57,.115,1.78,1.78,Gold);
    drum(-2.46,1.24,1.50,1.12,Ivory);
    drum(-1.27,.16,1.22,1.22,Cobalt);
    for(int i=0;i<12;++i) {
        const double a=i*math::kPi/6;
        box(p+V{std::cos(a)*r*.91,-.55*s*r,std::sin(a)*r*.91},{r*.19,r*1.21,r*.19},Ivory,-a);
    }
    drum(0,.135,1.19,1.19,Ivory);
    drum(.10,.085,1.30,1.30,Gold);
    drum(.18,3.88,1.25,.018,cap);
    if(cap==Cobalt) for(double h:{1.54,1.74}) drum(h,.071,1.356-h*.312,1.356-h*.312,Gold);
    drum(3.93,1.8,.051,.021,Gold);
    drum(4.18,.23,.125,.11,Gold);
}

void Builder::arcade(V first,double span,int count,double depth,double legs,int s,Pigment m,double yaw) {
    const double width=.115*span, r=(span-width)*.5;
    auto p=[&](double x,double y,double z=0.) {
        return first+V{x*std::cos(yaw)+z*std::sin(yaw),s*y,z*std::cos(yaw)-x*std::sin(yaw)};
    };
    box(p(span*count*.5,r+.16),{span*count,.39,depth},m,yaw);
    box(p(span*count*.5,r+.36),{span*count,.065,depth+.14},Gold,yaw);
    for(int i=0;i<=count;++i) {
        box(p(i*span,(r-legs)*.5),{width,r+legs,depth},m,yaw);
        box(p(i*span,-.09),{width+.12,.19,depth+.16},m,yaw);
        box(p(i*span,-.22),{width+.19,.065,depth+.24},Gold,yaw);
        if(i==count) break;
        auto arc=[&](int j,int side,double dr=0.,bool top=false) {
            const auto a=j*math::kPi/20;
            return p((i+.5)*span+std::cos(a)*(r+dr),top?r:std::sin(a)*(r+dr),
                     side*(.5*depth+(dr!=0?.014:0)));
        };
        for(int j=0;j<20;++j) {
            int k=j+1;
            for(int side:{1,-1}) {
                auto a=arc(j,side),b=arc(k,side),c=arc(k,side,0,true),d=arc(j,side,0,true);
                if(side*s>0) face(a,b,c,d,m);
                else face(d,c,b,a,m);
                face(arc(j,side,.0001),arc(k,side,.0001),arc(k,side,.038*r),arc(j,side,.038*r),Gold);
            }
            face(arc(j,s),arc(k,s),arc(k,-s),arc(j,-s),m);
        }
    }
}

void Builder::flag(V top,double width,double height,double phase,double yaw,bool notch) {
    // Keep the weave continuous across the cut in the lower fly.
    auto point=[&](double u,double v) {
        const double x=(u-.5)*width;
        double cut=notch?std::max(0.,u-.56)*width*1.18:0.;
        return top+V{x*std::cos(yaw),-v*(height-cut),-x*std::sin(yaw)};
    };
    for(int i=0;i<36;++i) for(int j=0;j<12;++j) {
        const float u=j/12.f,v=i/36.f,w=(j+1)/12.f,h=(i+1)/36.f;
        auto k=mesh.vertices.size();
        face(point(u,v),point(w,v),point(w,h),point(u,h),Silk);
        for(auto uv:{Vec2f{u,v},Vec2f{w,v},Vec2f{w,h},Vec2f{u,h}}) {
            auto& t=mesh.vertices[k++];
            t.uv=uv;
            t.cavityAO=phase;
        }
    }
}

void Builder::birds(V p,int count,double span) {
    for(int i=0;i<count;++i) {
        auto a=p+V{span*((i+.5)/count-.5),.92*std::sin(i*19.73),1.8*std::cos(i*17.52)};
        for(int s:{-1,1}) {
            auto k=mesh.vertices.size();
            face(a,a+V{s*.23,.14,.14},a+V{s*.47,.17,0},a+V{0,-.055,-.095},Bird);
            for(float u:{0.f,.53f,1.f,0.f}) {
                auto& t=mesh.vertices[k++];
                t.uv={u,0};
                t.cavityAO=float(i);
            }
        }
    }
}

EntityId Builder::finish(const char* name,bool solid,bool shadow,bool moving) {
    if(mesh.empty()) return INVALID_ID;
    Entity e;
    e.name=name;
    e.pose.cell=cell;
    e.collidable=solid;
    e.castsSunShadow=shadow;
    e.backdrop=!shadow && !moving;
    e.materialId=world.findMaterialByName(mesh.subMeshes.front().materialName);
    e.meshId=world.addMesh(name,std::move(mesh));
    mesh={};
    return world.addEntity(e);
}
// The bedding plane joins both landings at their exact height. Render
// treads above it, including their undersides as seen from the lower link.
void flight(Builder& b,V a,V end,int steps,double h) {
    const V up{0,1,0};
    V tangent=end-a;
    tangent.y=0;
    const double length=tangent.length();
    const V right=V{-tangent.z,0,tangent.x}.normalized();
    const double run=length/steps, rise=(end.y-a.y)/steps;
    const auto at=[&](double x,double f,double height) { return a+right*x+(end-a)*f+up*height; };
    auto strip=[&](double x,double width,double lo,double hi,Pigment m) {
        const auto p=at(x-width*.5,0,lo), q=at(x+width*.5,0,lo);
        const auto r=at(x+width*.5,1,lo), s=at(x-width*.5,1,lo);
        V v=up*(hi-lo);
        b.face(p+v,q+v,r+v,s+v,m);
        b.face(p,s,r,q,m);
        b.face(p,q,q+v,p+v,m);
        b.face(q,r,r+v,q+v,m);
        b.face(r,s,s+v,r+v,m);
        b.face(s,p,p+v,s+v,m);
    };
    strip(0,3,-.48,0,Cobalt);
    for(int side:{-1,1}) {
        strip(1.43*side,.134,-.02,h-.055,Cobalt);
        strip(1.43*side,.156,h-.055,h,Gold);
    }
    b.finish("Flight and raised coping");
    for(int i=0;i<steps;++i) {
        const auto p=at(0,(i+.5)/steps,std::abs(rise)*.5);
        const auto nose=p-tangent*(.49/steps)*(rise>0 ? 1. : -1.);
        const bool across=std::abs(tangent.x)>0;
        b.box(p-up*.165,across?V{run+.002,.33,2.79}:V{2.79,.33,run+.002});
        b.box(nose-up*.053,across?V{.042,.032,2.79}:V{2.79,.032,.042},Gold);
        for(int side:{-1,1})
            b.box(p+right*(1.20*side),across?V{run,.008,.049}:V{.049,.008,run},Cobalt);
    }
    b.finish("Stone nosings",false);
}

} // namespace axiom::game::eclipse
