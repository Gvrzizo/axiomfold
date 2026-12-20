#pragma once

#include "engine/io/Screenshot.h"
#include "engine/render/GlesRenderer.h"
#include "engine/spatial/GeodesicRay.h"
#include "game/levels/Meridian.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace axiom::test {

// The route driver can see where it stands, but its only actuator after load()
// is the same normalized InputState as the SDL loop. No test teleports, flags,
// hand-written geometry or substitutions for simulation in a captured walk.
struct MeridianWalk {
    platform::Platform app;
    render::GlesRenderer renderer;
    WorldState world;
    game::Meridian scene;
    game::PlayerController player;
    const std::string folder;
    std::ofstream trace;
    bool holding = false, level = false;
    int frame = 0;
    static constexpr double dt = 1. / 60;
    static constexpr int width = 1024, height = 768;

    explicit MeridianWalk(const std::string &out = {}) : folder(out) {
        scene.load(world, player);
        if (folder.empty()) return;
        app.ensureDirectory(folder);
        platform::PlatformConfig cfg;
        cfg.width = width;
        cfg.height = height;
        cfg.vsync = false;
        check(app.init(cfg), "SDL context");
        check(renderer.init(app.glMajorVersion(), app.resolveAssetPath("assets/shaders/lit_manifold.vert"),
                            app.resolveAssetPath("assets/shaders/lit_manifold.frag")), "GLES renderer");
        std::printf("GPU %s %s  D%dS%d\n", renderer.stats().gpuRenderer.c_str(), renderer.stats().glVersion.c_str(),
                    app.depthBits(), app.stencilBits());
        trace.open(folder + "/inputs.csv");
        check(trace.good(), "open input trace");
        trace << columns << '\n' << std::setprecision(10);
    }

    ~MeridianWalk() {
        if (!folder.empty()) {
            renderer.shutdown();
            app.shutdown();
        }
    }
    Vec3d feet() const { return player.capsule().pose.frame.col(3).xyz(); }
    double size() const { return player.capsule().pose.uniformScale; }
    CellId cell() const { return player.capsule().pose.cell; }
    const Entity &beam() const { return world.entities[scene.harbour().beam]; }
    Vec3d beamPos() const { return beam().pose.frame.col(3).xyz(); }
    bool split() const { return world.entities[scene.carry().fragment(beam().id)].visible; }
    EntityId held() const { return scene.carry().heldEntity(); }
    void check(bool ok, const char *msg) const {
        if (ok) return;
        const auto p = feet(), b = beamPos();
        std::fprintf(stderr, "FAIL %s at f%d player %u (%.4f %.4f %.4f)x%.3f, beam %u (%.4f %.4f %.4f)x%.3f"
                     " held %u split %d\n", msg, frame, cell(), p.x,p.y,p.z,size(), beam().pose.cell,
                     b.x,b.y,b.z,beam().pose.uniformScale,held(),split());
        std::exit(EXIT_FAILURE);
    }
    static constexpr auto columns =
        "frame,right,forward,yawDelta,pitchDelta,QE,wheel,turn,hold,press,release,level,jump,undo,"
        "cell,x,y,z,size,beamCell,bx,by,bz,beamSize,split,held,contact,beamYaw,lookX,lookY,lookZ,"
        "sealCell,sx,sy,sz,sealSize,sealYaw,sealFeedback,glassCell,gx,gy,gz,glassSize,glassYaw,glassFeedback,"
        "beamVisible,sealVisible,glassVisible";
    void record(std::ostream &out, const platform::InputState &in) const {
        const auto p = feet(), b = beamPos();
        const auto look = player.eyeForwardInCell();
        auto yaw = [](const Entity &e) { return std::atan2(e.pose.frame(0,2), e.pose.frame(2,2)); };
        out << frame << ',' << in.moveX << ',' << in.moveY << ',' << in.mouseYawDelta << ','
              << in.mousePitchDelta << ',' << in.zoomAxis << ',' << in.zoomDelta << ',' << in.rotateYawInput << ','
              << in.grabHeld << ',' << in.grabPressed << ',' << in.grabReleased << ',' << in.secondaryHeld << ','
              << in.jumpPressed << ',' << in.undoPressed << ',' << cell() << ',' << p.x << ',' << p.y << ',' << p.z
              << ',' << size() << ',' << beam().pose.cell << ',' << b.x << ',' << b.y << ',' << b.z << ','
              << beam().pose.uniformScale << ',' << split() << ',' << held() << ',' << int(beam().feedback)
              << ',' << yaw(beam()) << ',' << look.x << ',' << look.y << ',' << look.z;
        for (auto id : {scene.harbour().seal, scene.glass()}) {
            const auto &e = world.entities[id];
            const auto v = e.pose.frame.col(3).xyz();
            out << ',' << e.pose.cell << ',' << v.x << ',' << v.y << ',' << v.z << ',' << e.pose.uniformScale
                << ',' << yaw(e) << ',' << int(e.feedback);
        }
        out << ',' << beam().visible << ',' << world.entities[scene.harbour().seal].visible
            << ',' << world.entities[scene.glass()].visible;
    }
    void step(platform::InputState in) {
        in.grabHeld = holding;
        in.secondaryHeld = level;
        scene.step(world, player, in, dt);
        ++frame;
        if (trace.is_open()) {
            record(trace, in);
            trace << '\n';
        }
    }
    // Open-loop replay never runs the navigation helpers or reads poses as
    // inputs. Compare every recorded column after every tick on the same build.
    void replay(const std::string &path) {
        std::ifstream file(path);
        std::string row;
        check(std::getline(file,row) && row == columns, "trace header");
        while (std::getline(file, row)) {
            platform::InputState in;
            int tick = -1;
            std::string fields = row;
            std::replace(fields.begin(), fields.end(), ',', ' ');
            std::istringstream data(fields);
            data >> tick >> in.moveX >> in.moveY >> in.mouseYawDelta >> in.mousePitchDelta
                 >> in.zoomAxis >> in.zoomDelta >> in.rotateYawInput >> in.grabHeld >> in.grabPressed
                 >> in.grabReleased >> in.secondaryHeld >> in.jumpPressed >> in.undoPressed;
            check(data && tick == frame + 1, "input tick");
            holding = in.grabHeld;
            level = in.secondaryHeld;
            step(in);
            std::ostringstream state;
            state << std::setprecision(10);
            record(state, in);
            check(state.str() == row, "replay divergence");
        }
        check(file.eof() && frame > 0, "complete trace");
        std::printf("Replayed %d inputs from spawn, all state columns match %s\n", frame, path.c_str());
    }
    void input(int n, float right = 0, float forward = 0, float reach = 0, bool jump = false, float turn = 0) {
        platform::InputState in;
        in.moveX = right;
        in.moveY = forward;
        in.zoomAxis = reach;
        in.rotateYawInput = turn;
        check(std::hypot(right, forward) < 1.00001f, "normalized movement");
        for (int i = 0; i < n; ++i) {
            in.jumpPressed = i == 0 && jump;
            step(in);
        }
    }
    void look(Vec3d point) {
        const auto f = player.eyeForwardInCell();
        const auto d = (point - player.eyePositionInCell()).normalized();
        const double yaw = std::remainder(std::atan2(-d.x, -d.z) - std::atan2(-f.x, -f.z), 2 * math::kPi);
        const double pitch = std::asin(d.y) - std::asin(f.y);
        const int ticks = std::max(1, int(std::ceil(std::hypot(yaw, pitch) / .066)));
        platform::InputState in;
        in.mouseYawDelta = yaw / ticks;
        in.mousePitchDelta = pitch / ticks;
        for (int i = 0; i < ticks; ++i) step(in);
    }
    // Stop at the first crossing. Coordinates are always in the *starting*
    // chart, including targets just beyond the opening.
    void go(double x, double z, CellId dest = INVALID_ID) {
        const auto start = cell();
        const double distance = std::hypot(x-feet().x,z-feet().z);
        const int budget = 120 + int(std::ceil(distance/(5.4*size()*dt)));
        for (int i = 0; i < budget; ++i) {
            auto d = Vec3d{x, feet().y, z} - feet();
            if (d.length() < .0003) {
                check(dest == INVALID_ID, "did not reach aperture");
                return;
            }
            d = d / std::max(d.length(), 5.4 * size() * dt);
            const auto &m = player.capsule().pose.frame;
            const auto old = feet();
            input(1, d.dot(m.col(0).xyz()), -d.dot(m.col(2).xyz()));
            if (cell() != start) {
                check(cell() == dest && player.capsule().crossedPortalThisStep, "unexpected aperture");
                return;
            }
            if ((feet() - old).length() < 1.e-7) break;
        }
        std::fprintf(stderr, "Target x %.3f z %.3f\n", x, z);
        check(false, "route blocked");
    }
    void walk(double x, double z, CellId dest = INVALID_ID) {
        look({x, player.eyePositionInCell().y, z});
        go(x, z, dest);
    }
    void take(EntityId expected) {
        platform::InputState in;
        in.grabPressed = holding = true;
        step(in);
        check(held() == expected, "visible handhold");
    }
    void release(int settle = 32) {
        holding = level = false;
        platform::InputState in;
        in.grabReleased = true;
        step(in);
        input(settle);
        check(held() == INVALID_ID, "hand released");
    }
    void undo() {
        platform::InputState in;
        holding = level = false;
        in.undoPressed = true;
        step(in);
    }
    void photo(const char *name, bool drawing = false) {
        const auto p = feet(), b = beamPos();
        std::printf("%-24s f%04d   %u (%6.2f %5.2f %6.2f)x%.3g   beam#%u %u (%6.2f %5.2f %6.2f)x%.3g"
                    "   split %d, hand %d", name,frame,cell(),p.x,p.y,p.z,size(),beam().id,
                    beam().pose.cell,b.x,b.y,b.z,beam().pose.uniformScale,split(),int(held()));
        if (!folder.empty()) {
            trace.flush();
            const auto camera = player.buildRenderParams(world, width, height, scene.viewDepth);
            renderer.setStructureDrawing(drawing);
            if (frame == 0) {
                renderer.renderFrame(world, camera, {});
                std::printf("   cold(DC %u tri %u)", renderer.stats().drawCalls, renderer.stats().trianglesSubmitted);
                renderer.invalidateDepthStencilAttachments();
                app.swapBuffers();
            }
            renderer.renderFrame(world, camera, {});
            const auto &s = renderer.stats();
            std::printf("   DC %u tri %u portals %u survey %u", s.drawCalls, s.trianglesSubmitted, s.visiblePortals,
                        s.surveySegments);
            std::vector<uint8_t> buf;
            check(renderer.captureFramebufferRgba8(width, height, buf), "capture");
            check(io::Screenshot::savePngRgba8(folder + "/" + name + ".png", width, height, buf.data()), "write PNG");
            renderer.invalidateDepthStencilAttachments();
            app.swapBuffers();
        }
        std::puts("");
        std::fflush(stdout);
    }
};
} // namespace axiom::test
