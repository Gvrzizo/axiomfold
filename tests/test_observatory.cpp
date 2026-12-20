#include "engine/spatial/GeodesicRay.h"
#include "game/levels/Meridian.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;

// Start on the glass court's upper landing. Use the real exterior, including
// the workshop, the roof lights and the parapets on the walk below.
void traverse(WorldState &w, int hz, bool descend) {
    game::PlayerController p;
    p.reset(w, 0, {-35.22, 5.68, 20});
    p.mutableCapsule().pose.uniformScale = .5;
    const double dt = 1. / hz;
    auto feet = [&] { return p.capsule().pose.frame.col(3).xyz(); };
    auto check = [&](bool ok, const char *why) {
        if (ok) return;
        const Vec3d q = feet();
        std::fprintf(stderr, "%s at %.3f %.3f %.3f, %d Hz\n", why, q.x, q.y, q.z, hz);
        std::exit(EXIT_FAILURE);
    };
    auto walk = [&](double x, double z) {
        for (int i = 0; i < 5 * hz; ++i) {
            const auto q = feet();
            const Vec3d target{x - q.x, 0, z - q.z};
            if (target.length() < .001) return;
            const auto move = target / std::max(2.7 * dt, target.length());
            platform::InputState in;
            in.moveX = move.x;
            in.moveY = -move.z;
            p.step(w, in, dt);
            check(feet().y <= q.y + .211, "Excess rise");
        }
        check(false, "Walk blocked");
    };
    walk(-25.2, 20);
    check(std::abs(feet().y - 5.68) < .001, "Dial obstructs span");
    walk(-22.55, 17.25);
    walk(-18.95, 19.55);
    walk(-17.4, 19.55);
    check(p.capsule().grounded && std::abs(feet().y - 9.28) < .001, "Missed lookout");
    walk(-15.5, 18.2);
    for (double x : {-5., 5.}) {
        for (double z : {-5., 5.}) {
            const Vec3d pane{x, 6.40, z};
            const auto eye = p.eyePositionInCell();
            const auto h = spatial::GeodesicRay::cast(w, 0, eye, (pane - eye).normalized());
            check(h.hit && (h.hitPointInHitCell - pane).length() < .01, "Roof light occluded");
        }
    }
    if (descend) {
        walk(-17.4, 19.55);
        walk(-18.95, 19.55);
        walk(-22.55, 17.25);
        walk(-25.2, 20);
        walk(-35.22, 20);
        check(std::abs(feet().y - 5.68) < .001, "Could not return to gallery");
    } else {
        // Keep walking straight through the opening, without a jump or any
        // recovery system. Stop at first contact with the original road.
        platform::InputState in;
        in.moveX = 1;
        for (int i = 0; i < 3 * hz && feet().y > .001; ++i) p.step(w, in, dt);
        check(p.capsule().grounded && std::abs(feet().y) < .001 && feet().x > -12 && feet().x < -9,
              "Did not land on the road");
    }
}
} // namespace

int main() {
    WorldState world;
    game::PlayerController p;
    game::Meridian level;
    level.load(world, p);
    traverse(world, 30, false);
    traverse(world, 60, true);
    traverse(world, 120, false);
}
