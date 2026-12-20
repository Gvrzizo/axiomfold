#pragma once
#include "engine/io/Screenshot.h"
#include "engine/render/DrawMesh.h"
#include "engine/render/GlesRenderer.h"
#include "game/levels/Eclipse.h"
#include "game/levels/EclipseSound.h"
#include "game/levels/EclipseCity.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <string>

namespace {
using namespace axiom;

// This route can inspect its pose to plan a walk. After spawning it only
// supplies horizontal movement and mouse deltas, even for the return climb.
class Walk {
protected:
    static constexpr int width=1024, height=768;
    static constexpr double dt=1./60, speed=5.4*.78;
    platform::Platform app;
    render::GlesRenderer renderer;
    game::Eclipse scene;
    game::PlayerController player;
    WorldState world;
    std::string folder;
    game::EclipseSound ambience;
    std::ofstream inputs, frames, pcm;
    std::vector<uint8_t> rgba;
    int tick=0;
    bool film=false;
    int sampleEvery=1;

    Vec3d feet() const { return player.capsule().pose.frame.col(3).xyz(); }
    double bearing() const {
        auto d=player.eyeForwardInCell();
        return std::atan2(d.x,-d.z);
    }
    double pitch() const { return std::asin(player.eyeForwardInCell().y); }

    void check(bool passed, const char* message) const {
        if (passed) return;
        const auto f=feet();
        std::fprintf(stderr,"FAIL %s at %d, feet=(%.4f %.4f %.4f), grounded=%d\n",
                     message,tick,f.x,f.y,f.z,player.capsule().grounded);
        std::exit(1);
    }

    void draw(const std::string& name={},float time=-1) {
        using Clock=std::chrono::steady_clock;
        const auto cam=scene.camera(world,player,width,height);
        const auto start=Clock::now();
        auto plate=scene.illustration();
        if(time>=0) plate.seconds=time;
        check(renderer.renderIllustration(world,cam,plate),"print frame");
        check(renderer.captureFramebufferRgba8(width,height,rgba),"read RGBA8");
        const auto ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
        const auto& stats=renderer.stats();
        frames << tick << ',' << name << ',' << stats.drawCalls << ',' << stats.trianglesSubmitted << ',' << ms << '\n';
        if (name.empty()) {
            check(std::fwrite(rgba.data(),1,rgba.size(),stdout)==rgba.size(),"film stream");
        } else {
            check(io::Screenshot::savePngRgba8(folder+"/"+name+".png",width,height,rgba.data()),"write PNG");
        }
        renderer.invalidateDepthStencilAttachments();
        app.swapBuffers();
    }

    void sample(const std::string& name, bool plates=false) {
        auto f=feet();
        std::fprintf(stderr,"%4d  %-20s  (%.3f %.3f %.3f)  yaw-right %.3f pitch %.3f\n",
                     tick,name.c_str(),f.x,f.y,f.z,bearing(),pitch());
        if (!folder.empty()) draw(name);
        if (!plates) return;
        // Freeze pose AND time. Also check the reverse key and a full cycle.
        const auto t=scene.illustration().seconds;
        scene.turnPage(-1);
        check(scene.illustration().plate==render::Plate::Silhouette,"previous plate");
        scene.turnPage(1);
        for (const char* suffix : {"-day","-night","-cut"}) {
            scene.turnPage(1);
            if (!folder.empty()) draw(name+suffix);
        }
        scene.turnPage(1);
        check(scene.illustration().plate==render::Plate::Composite &&
              scene.illustration().seconds==t && (feet()-f).length()<1e-9,"four plates");
    }

    void advance(platform::InputState input) {
        const auto before=feet();
        const auto id=player.capsule().pose.cell;
        check(std::hypot(input.moveX,input.moveY)<=1.00001,"normalised input");
        scene.step(world,player,input,dt);
        if(pcm.is_open()) {
            std::int16_t samples[platform::Resonance::rate/60];
            ambience.step(scene,player,dt);
            ambience.render(samples,std::size(samples));
            pcm.write(reinterpret_cast<const char*>(samples),sizeof(samples));
        }
        ++tick;
        const auto f=feet();
        check(std::isfinite(f.x+f.y+f.z) && f.y>=game::eclipse::deck-.002 &&
              f.y<=game::eclipse::landing+.002,"stay on the walk");
        if(id==player.capsule().pose.cell) {
            const auto maxStep=scene.onBridges() ? .065 : (id==scene.circuit().span ? .23 : (id==0 ? .043 : .08));
            check(std::abs(f.y-before.y)<maxStep,"no sudden lift or drop");
        }
        check(player.capsule().grounded,"continuous ground contact");
        if (inputs.is_open()) {
            inputs << tick << ',' << input.moveX << ',' << input.moveY << ',' << input.mouseYawDelta
                   << ',' << input.mousePitchDelta << ',' << f.x << ',' << f.y << ',' << f.z << ','
                   << bearing() << ',' << pitch() << ',' << player.capsule().grounded
                   << ',' << player.capsule().pose.cell << ',' << input.grabHeld << ',' << input.secondaryHeld << ',' << scene.angle() << '\n';
            if (film && tick%sampleEvery==0) draw();
        }
    }

    void pause(int ticks) {
        while (ticks-->0) advance({});
    }

    // Actual engine Z throughout. Positive bearing looks right, in radians.
    void to(double x,double z,double yaw,double elevation,double seconds) {
        const auto start=feet();
        const double initial=bearing(), vertical=pitch();
        const double angle=std::remainder(yaw-initial,2*math::kPi);
        const int count=std::max(1,int(std::round(seconds/dt)));
        for (int i=1; i<=count; ++i) {
            const double t=double(i)/count, ease=t*t*(3-2*t);
            const double a=initial+angle*ease;
            const auto f=feet();
            const double dx=start.x+(x-start.x)*t-f.x, dz=start.z+(z-start.z)*t-f.z;
            const double stride=std::max(speed*dt,std::hypot(dx,dz));
            platform::InputState in;
            in.mouseYawDelta=static_cast<float>(std::remainder(bearing()-a,2*math::kPi));
            in.mousePitchDelta=static_cast<float>(vertical+(elevation-vertical)*ease-pitch());
            in.moveX=static_cast<float>((dx*std::cos(a)+dz*std::sin(a))/stride);
            in.moveY=static_cast<float>((dx*std::sin(a)-dz*std::cos(a))/stride);
            advance(in);
        }
        check(std::hypot(feet().x-x,feet().z-z)<.015,"reach station");
    }

    void turn(double yaw,double elevation,double seconds) {
        to(feet().x,feet().z,yaw,elevation,seconds);
    }

public:
    Walk(const std::string& out, bool movie, bool bridges=false) : folder(out), film(movie) {
        scene.load(world,player,bridges);
        if(bridges) check(world.cells.size()==13 && world.portals.size()==38,"two bridges and five bays");
        else check(world.cells.size()==11 && world.portals.size()==30,"circuit and shortcut");
        std::vector<render::DrawVertex> vertices;
        size_t triangles=0;
        for (const auto& mesh : world.meshes) {
            const auto& data=mesh.data;
            triangles+=data.triangleCount();
            check(data.subMeshes.size()==1 || render::prepareDrawVertices(world,data,vertices),"indexed pigments");
            for (const auto& v : data.vertices)
                check(std::abs(v.normal.length()-1)<1.e-4,"unit normal");
        }
        std::fprintf(stderr,"%zu meshes, %zu triangles\n",world.meshes.size(),triangles);
        if (folder.empty()) return;
        platform::PlatformConfig cfg;
        cfg.vsync=false;
        cfg.hiddenWindow=true;
        check(app.ensureDirectory(folder) && app.init(cfg),"SDL context");
        check(app.drawableWidth()==width && app.drawableHeight()==height,"native resolution");
        check(renderer.init(app.glMajorVersion(),"",""),"renderer");
        std::fprintf(stderr,"GPU %s | %s | D%dS%d | %dx%d\n",
                     renderer.stats().gpuRenderer.c_str(),renderer.stats().glVersion.c_str(),
                     app.depthBits(),app.stencilBits(),width,height);
        pcm.open(folder+"/sound.s16",std::ios::binary);
        inputs.open(folder+"/inputs.csv");
        frames.open(folder+"/frames.csv");
        check(inputs.good() && frames.good(),"trace files");
        inputs << "step,right,forward,mouseYaw,mousePitch,x,y,z,bearing,pitch,grounded,cell,push,pull,angle\n" << std::setprecision(10);
        frames << "step,sample,draws,triangles,draw_and_read_ms\n";
    }

};
} // namespace
