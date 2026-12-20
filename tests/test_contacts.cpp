#include "engine/geometry/ArchBuilder.h"
#include "engine/geometry/Primitives.h"
#include "engine/spatial/PortalSweep.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace {
using namespace axiom;
using geometry::Primitives;
using spatial::PortalSweep;

struct Walk {
    WorldState world;
    spatial::CapsuleState body;
    double peak = 0;
    int crossings = 0;

    explicit Walk(double scale = 1, Vec3d start = {0, 0, 1.5}) {
        world.addCell("test");
        body.pose.frame = math::translation(start);
        body.pose.uniformScale = scale;
        body.grounded = start.y == 0;
        peak = start.y;
    }
    Vec3d feet() const { return body.pose.frame.col(3).xyz(); }
    void require(bool ok, const char* label) const {
        if (ok) return;
        const auto p = feet();
        std::fprintf(stderr, "%s (scale %.3f, feet %.6f %.6f %.6f, peak %.6f, grounded %d)\n",
                     label, body.pose.uniformScale, p.x, p.y, p.z, peak, body.grounded);
        std::exit(EXIT_FAILURE);
    }
    void put(geometry::MeshData mesh, Vec3d center) {
        Entity e;
        e.meshId = world.addMesh("geometry", std::move(mesh));
        e.pose.frame = math::translation(center);
        world.addEntity(e);
    }
    void box(Vec3d center, Vec3d size) {
        put(Primitives::makeBox(size.x, size.y, size.z), center);
    }
    void floor() { box({0, -.25, 0}, {60, .5, 60}); }
    void ledge(double height) { box({0, height / 2, -5}, {10, height, 10}); }

    // The same speed, gravity and jump impulse as the first-person controller.
    void walk(int ticks, double x, double z, bool jump = false, double dt = 1. / 60) {
        for (int i = 0; i < ticks; ++i) {
            const double scale = body.pose.uniformScale;
            body.velocity.x = x * 5.4 * scale;
            body.velocity.z = z * 5.4 * scale;
            if (jump && body.grounded) {
                body.velocity.y = 6.2 * scale;
                body.grounded = false;
            } else {
                body.velocity.y -= 15.5 * scale * dt;
            }
            PortalSweep::stepCapsule(world, body, dt);
            peak = std::max(peak, feet().y);
            if (body.crossedPortalThisStep) {
                ++crossings;
                break;
            }
        }
    }
};

void wallsAndCorners() {
    for (double dt : {1. / 30, 1. / 60, 1. / 120}) {
        Walk w;
        w.floor();
        w.ledge(1.5); // The old high window sill.
        w.walk(100, 0, -1, false, dt);
        w.require(w.peak < 1e-5 && std::abs(w.feet().z - .32) < 1e-4 && w.body.grounded,
                  "A high sill stops forward motion without lifting the feet");
    }

    Walk w;
    w.floor();
    // Many coplanar seams and repeated contacts must behave like one wall.
    for (int i = 0; i < 24; ++i)
        w.box({0, .125 + i * .25, -.2}, {20, .25, .4});
    w.box({4.2, 3, 0}, {.4, 6, 20});
    w.walk(50, .6, -.8);
    w.require(std::abs(w.feet().x - 2.7) < .002 && std::abs(w.feet().z - .32) < .001,
              "Sliding along a wall preserves tangential travel across seams");
    w.walk(180, .6, -.8);
    w.require(std::abs(w.feet().x - 3.68) < .001 && w.peak < 1e-5 && w.body.grounded,
              "Two walls cannot form a staircase in a corner");
    w.walk(20, -.6, .8);
    w.require(w.feet().x < 3 && w.feet().z > 1.5, "Back out of a corner");

    Walk thin;
    thin.floor();
    thin.box({0, .49, -.01}, {5, .02, .02});
    thin.walk(120, 0, -1);
    thin.require(std::abs(thin.feet().z - .32) < .001 && thin.peak < 1e-5,
                 "The cylinder catches a thin rail between the former sphere samples");
}

void stairsAndHeadroom() {
    for (double scale : {.125, .5, 1., 2.}) {
        for (double height : {.075, .19, .32, .42, .43, .60}) {
            Walk w(scale, {0, 0, 1.5 * scale});
            w.floor();
            w.ledge(height);
            w.walk(36, 0, -1);
            if (height <= .42 * scale) {
                w.require(w.feet().z < 0 && std::abs(w.feet().y - height) < 1e-5 &&
                              w.peak <= height + 1e-5 && w.body.grounded,
                          "An accessible tread supports the body without overshooting");
            } else {
                w.require(w.feet().z > 0 && w.peak < 1e-5 && w.body.grounded,
                          "The walk limit applies to the tread, not a shin contact");
            }
        }
    }
    Walk stair(.5);
    stair.floor();
    for (int i = 1; i <= 8; ++i)
        stair.box({0, i * .0375, .15 - .3 * i}, {3, .075 * i, .3});
    stair.walk(80, 0, -1);
    stair.require(stair.feet().z < -2 && std::abs(stair.feet().y - .6) < 1e-5,
                  "A half-size walker climbs successive real stairs");

    Walk burst(1, {0, 0, .4});
    burst.floor();
    for (int i = 1; i <= 3; ++i)
        burst.box({0, i * .15, .2 - .4 * i}, {3, .30 * i, .4});
    burst.walk(1, 0, -1, false, .25);
    burst.require(burst.peak >= .29 && burst.peak <= .42001,
                  "Subdivision of a long tick never multiplies its step allowance");

    Walk low;
    low.floor();
    low.ledge(.32);
    low.box({0, 2.1, 0}, {5, .20, 5}); // 2 cm too little room above the step.
    low.walk(120, 0, -1);
    low.require(low.feet().z > .31 && low.peak < 1e-5, "The whole raised body needs headroom");
    low.walk(60, 0, 0, true);
    low.require(low.peak > .29 && low.peak <= .30001, "A jumping head stops at the ceiling");

    for (double scale : {1., .5}) {
        Walk w(scale);
        w.floor();
        geometry::WallSpec spec;
        geometry::WallOpening arch;
        arch.width = 1.3f;
        arch.height = 1.2f;
        arch.shape = geometry::OpeningShape::RoundArch;
        spec.openings.push_back(arch);
        w.put(geometry::ArchBuilder::buildWall(spec).mesh, {});
        w.walk(80, 0, -1);
        w.require((scale == 1 ? w.feet().z > .3 : w.feet().z < -1) && w.peak < 1e-5,
                  "The low arch blocks only the full-size body");
    }
}

void ramps() {
    // Press along a high side wall on the way up. The floor must stay a
    // support even though a horizontal probe would cut through it first.
    for (double dt : {1. / 30, 1. / 60, 1. / 120}) {
        constexpr double grade = .38;
        Walk w(1, {0, .32 * (std::hypot(1., grade) - 1.), 0});
        auto ramp = Primitives::makeBox(4, .4, 10);
        for (auto& v : ramp.vertices) v.position.y += v.position.z * grade;
        w.put(std::move(ramp), {0, -.2, 0});
        w.box({.55, 1.5, 0}, {.1, 5, 10});
        w.body.grounded = true;
        w.walk(static_cast<int>(.5/dt), .6, .8, false, dt);
        w.require(w.body.grounded && w.feet().z > 2.1 && std::abs(w.feet().x-.18) < .001,
                  "Ascending while pressed into a rail preserves uphill motion");
    }

    for (double scale : {1., .5, .125}) {
        for (double dt : {1. / 30, 1. / 60, 1. / 120}) {
            constexpr double grade = .22;
            const double y = grade * 3 + .32 * scale * (std::hypot(1., grade) - 1.);
            Walk w(scale, {0, y, 3});
            auto ramp = Primitives::makeBox(4, .4, 10);
            for (auto& v : ramp.vertices) v.position.y += v.position.z * grade;
            w.put(std::move(ramp), {0, -.2, 0});
            w.body.grounded = true;
            while (w.feet().z > -2) {
                w.walk(1, 0, -1, false, dt);
                w.require(w.body.grounded && w.body.velocity.y == 0, "Ramp descent keeps foot contact");
            }
            w.walk(1, 0, -1, true, dt);
            w.require(!w.body.grounded && w.body.velocity.y > 0, "Can jump on a descending ramp");
        }
    }
}

void airborne() {
    Walk fall(1, {0, .4, .34});
    fall.floor();
    fall.ledge(.6);
    fall.walk(1, 0, -1);
    fall.require(fall.feet().y < .4 && !fall.body.grounded && fall.body.velocity.y < 0,
                 "A falling body cannot take an assisted step in mid-air");
    fall.walk(50, 0, -1);
    fall.require(fall.peak == .4 && fall.feet().z > .31 && fall.body.grounded,
                 "Landing next to a tall ledge grants no extra height");

    Walk tiny(.125, {0, 0, .5});
    tiny.floor();
    tiny.ledge(.19);
    tiny.walk(240, 0, -1, true);
    tiny.require(tiny.peak > .15 && tiny.peak < .162 && tiny.feet().z > 0,
                 "Repeated jumps cannot climb the sill at one eighth scale");
    tiny.walk(60, 0, 1);
    tiny.require(tiny.feet().z > .6 && tiny.body.grounded, "Retreat after the blocked jump");
}

void portals() {
    {
        // Looking from the interior towards a free-standing door. The return
        // wall behind it in the exterior chart must not block the approach.
        Walk w;
        w.box({0,-.25,2}, {6,.5,4});
        w.world.addCell("outside");
        for (auto z : {-1., 1.5}) {
            w.box({0,1,z}, {4,2,.1});
            w.world.relocateEntityCell(w.world.entities.back().id, 1);
        }
        w.box({0,-.25,0}, {6,.5,7});
        w.world.relocateEntityCell(w.world.entities.back().id, 1);
        const auto gate = math::translation({0,1.5,0});
        w.world.addPortalPair(0, 1, gate, gate, {1.4f,1.5f});
        w.walk(32, 0, -1);
        w.require(w.crossings == 1 && w.body.grounded, "Back of adjacent facade is behind the clipping plane");
        w.walk(34, 0, 1);
        w.require(w.feet().z > 1.12 && w.feet().z < 1.14, "Wall on the visible side is solid");
    }
    for (double scale : {.125, .5, 1., 2.}) {
        Walk w(scale, {10.5, 0, scale});
        // Flush floor edges meet through two differently sized doors in the same cell.
        for (double x : {-10.5, 10.5}) w.box({x, -.25, 5}, {7, .5, 10});
        const auto ids = w.world.addPortalPair(0, 0, math::translation({10.5, 3, 0}),
                                              math::translation({-10.5, 1.5, 0}), {2.6f, 3}, {}, .5);
        w.walk(12, 0, -1);
        w.require(w.crossings == 1 && w.body.lastCrossedPortal == ids.first &&
                      w.body.pose.uniformScale == scale * .5 && w.feet().x < -10 && w.body.grounded &&
                      w.peak < 1e-5 && w.body.velocity.z > 0,
                  "A self-portal scales velocity and carries support across the floor seam");
        w.walk(2, 0, -1);
        w.walk(10, 0, 1);
        w.require(w.crossings == 2 && w.body.lastCrossedPortal == ids.second &&
                      w.body.pose.uniformScale == scale && w.feet().x > 10 && w.feet().z > .7 * scale &&
                      w.body.grounded && std::abs(w.feet().y) < 1e-5,
                  "The inverse direction restores scale without catching the floor edge");
    }

    // No physical wall mesh: the aperture itself still has to contain both caps.
    for (double x : {.67, .69}) {
        Walk w(1, {x, 0, .6});
        w.floor();
        w.world.addPortalPair(0, 0, math::translation({0, 1.5, 0}),
                             math::translation({10, 1.5, 0}), {1, 1.5f});
        w.walk(7, 0, -1);
        w.require(x < .68 ? w.crossings == 1 : w.crossings == 0 && w.feet().z >= 0,
                  "The radius, not just the eye point, has to clear the jamb");
    }
}
} // namespace

int main() {
    wallsAndCorners();
    stairsAndHeadroom();
    ramps();
    airborne();
    portals();
}
