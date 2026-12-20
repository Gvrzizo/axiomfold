#pragma once
#include "EclipseWalk.h"

namespace {
constexpr double pi=math::kPi;
struct Stop {
    CellId cell;
    double x,z,yaw=0,pitch=-.06;
    const char* name="";
    int linger=21;
};
using Path=std::vector<Stop>;

class Route : public Walk {
protected:
    using Walk::Walk;
    CellId here() const { return player.capsule().pose.cell; }
    void aim(double a,double b) {
        const double arc=std::max(std::abs(std::remainder(a-bearing(),2*pi)),std::abs(b-pitch()));
        if(arc>.001) turn(a,b,std::max(.16,arc/1.79));
    }
    void walk(double x,double z,double yaw,double p) {
        const double distance=std::hypot(feet().x-x,feet().z-z);
        const double arc=std::max(std::abs(std::remainder(yaw-bearing(),2*pi)),std::abs(p-pitch()));
        to(x,z,yaw,p,std::max(distance/3.27,arc/1.78)+.05);
    }
    void cross(CellId next) {
        auto valid=[&](const PortalEdge& p) {
            return p.srcCell==here() && p.dstCell==next && p.halfExtents.x<=1.51;
        };
        auto distance=[&](const PortalEdge& p) {
            return (p.srcFrame.col(3).xyz()-feet()).lengthSq();
        };
        for(const auto& q:world.portals) {
            if(!valid(q)) continue;
            if(std::any_of(world.portals.begin(),world.portals.end(),[&](const PortalEdge& p) {
                return valid(p) && distance(p)<distance(q);
            })) continue;
            const auto n=q.srcFrame.col(2).xyz(), m=q.dstFrame.col(2).xyz();
            const auto start=q.srcFrame.col(3).xyz()+n*.52;
            const double a=std::atan2(-n.x,n.z);
            walk(start.x,start.z,a,-.08);
            const auto dir=player.eyeForwardInCell();
            platform::InputState in;
            in.moveY=.85f;
            for(int i=0;i<18;i++) advance(in);
            check(here()==next,"cross doorway");
            const auto expected=(q.srcToDstMatrix*Vec4d{dir.x,dir.y,dir.z,0}).xyz();
            check((player.eyeForwardInCell()-expected).length()<1.e-5,"transport gaze");
            check((player.capsule().velocity-m*(speed*.85)).length()<.01,"transport momentum");
            check((player.capsule().pose.frame.col(1).xyz()-Vec3d{0,1,0}).length()<1e-6,"upright");
            return;
        }
        check(false,"missing connection");
    }
    void follow(const Path& path,bool reverse=false) {
        for(size_t i=0;i<path.size();++i) {
            const Stop& s=path[reverse?path.size()-1-i:i];
            if(here()!=s.cell) cross(s.cell);
            const double a=reverse?std::atan2(s.x-feet().x,feet().z-s.z):s.yaw;
            walk(s.x,s.z,a,reverse?-.06:s.pitch);
            if(*s.name) {
                sample(std::string(reverse?"rev-":"")+s.name);
                pause(s.linger);
            }
        }
    }
    void moveDoor(int count) {
        platform::InputState in;
        in.grabHeld=count>0;
        in.secondaryHeld=count<0;
        for(int i=0;i<std::abs(count);++i) advance(in);
    }
    void move(Vec3d d,int ticks) {
        const auto& r=player.capsule().pose.frame;
        platform::InputState in;
        in.moveX=float(d.dot(r.col(0).xyz()));
        in.moveY=float(-d.dot(r.col(2).xyz()));
        while(ticks-->0) advance(in);
    }
    void seams() {
        int trials=0;
        for(const auto& q:world.portals) {
            if(q.halfExtents.x>1.51) continue; // high sills, not passages
            std::fprintf(stderr,"seam %u -> %u at tick %d\n",unsigned(q.srcCell),unsigned(q.dstCell),tick);
            const auto n=q.srcFrame.col(2).xyz(), r=q.srcFrame.col(0).xyz();
            const auto foot=q.srcFrame.col(3).xyz()-Vec3d{0,q.halfExtents.y,0};
            for(double offset:{-.86,0.,.86}) for(double skew:{-.31,0.,.31}) {
                const auto dir=(-n+r*skew)*.85;
                const auto start=foot+r*offset-dir*(9.4*speed*dt);
                player.reset(world,q.srcCell,start,.35);
                const auto gaze=player.eyeForwardInCell();
                move(dir,9);
                check(here()==q.srcCell,"wait in front");
                pause(13);
                move(dir,1);
                check(here()==q.dstCell,"single diagonal crossing");
                pause(13);
                const auto across=(q.srcToDstMatrix*Vec4d{dir.x,0,dir.z,0}).xyz();
                move(across,6);
                move(-across,7);
                check(here()==q.srcCell,"backstep through seam");
                move(-dir,9);
                check((feet()-start).length()<.02 && (player.eyeForwardInCell()-gaze).length()<1e-5,
                      "recover pose and orientation");
                ++trials;
            }
        }
        std::fprintf(stderr,"%d seam tests with stops on both sides\n",trials);
    }
};
} // namespace
