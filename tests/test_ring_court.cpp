#include "engine/geometry/Primitives.h"
#include "engine/spatial/GeodesicRay.h"
#include "game/levels/RingCourt.h"
#include "game/levels/Solstice.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using namespace game::solstice;

// No teleports, view matrix edits or level flags. These routes establish that
// controller inputs suffice, not that a new visitor can work out where to go.
struct Walk {
    WorldState world;
    game::PlayerController player;
    game::RingCourt court;
    Walk() { court.load(world, player); }
    const spatial::CapsuleState &body() const { return player.capsule(); }
    Vec3d feet() const { return body().pose.frame.col(3).xyz(); }
    double scale() const { return body().pose.uniformScale; }
    void require(bool ok, const char *what) const {
        if (ok) return;
        const auto p = feet();
        std::fprintf(stderr, "%s at (%.4f, %.4f, %.4f), scale %.3f\n", what, p.x, p.y, p.z, scale());
        std::exit(1);
    }
    void tick(platform::InputState in = {}, double dt = 1. / 60) {
        player.step(world, in, dt);
        court.step(world, player, in, dt);
    }
    void face(Vec3d target, bool holding = false) {
        const auto d = (target - player.eyePositionInCell()).normalized();
        const auto f = player.eyeForwardInCell();
        platform::InputState in;
        in.mouseYawDelta = std::atan2(-d.x, -d.z) - std::atan2(-f.x, -f.z);
        in.mousePitchDelta = std::asin(d.y) - std::asin(f.y);
        in.grabHeld = holding;
        tick(in);
    }
    void walk(double x, double z, int ticks = 900, bool jump = false) {
        for (int i = 0; i < ticks; i++) {
            const auto delta = Vec3d{x, feet().y, z} - feet();
            if (delta.length() < .09 * scale()) break;
            const auto dir = delta.normalized();
            const auto &frame = body().pose.frame;
            platform::InputState in;
            in.moveX = dir.dot(frame.col(0).xyz());
            in.moveY = -dir.dot(frame.col(2).xyz());
            in.jumpPressed = jump && body().grounded;
            tick(in);
            if (body().crossedPortalThisStep) break;
        }
    }
    void cross(int side) {
        const double x = avenue * side;
        const double before = scale();
        walk(x, 3);
        walk(x, foldZ + 1.5);
        face({x, player.eyePositionInCell().y, foldZ});
        const auto view =
            render::PortalPass::collectVisiblePortals(world, player.buildRenderParams(world, 1024, 768));
        const auto ray =
            spatial::GeodesicRay::cast(world, 0, player.eyePositionInCell(), player.eyeForwardInCell());
        require(!view.empty() && ray.portalHops == 1 && ray.cumulativeScale == (side > 0 ? .5 : 2.),
                "The visible doorway and the traced eye ray follow the same scaled connection");
        walk(x, foldZ - 1);
        require(body().crossedPortalThisStep && std::abs(feet().x + x) < .12 && body().grounded &&
                    std::abs(feet().y) < 1e-5 && scale() == before * ray.cumulativeScale,
                "One crossing reverses the promenade and preserves ground contact");
    }
};

void throughDial() {
    Walk w;
    const auto shutter = std::find_if(w.world.entities.begin(), w.world.entities.end(),
                                      [](const Entity &e) { return e.grabbable; });
    w.require(shutter != w.world.entities.end(), "Find the sliding screen");
    const double start = shutter->pose.frame(0, 3);
    w.walk(0, 4.5);
    w.face({start, hubHeight, railZ});
    w.require(shutter->feedback == InteractionFeedback::Hover, "Aim at the pull");
    platform::InputState press;
    press.grabHeld = press.grabPressed = true;
    w.tick(press);
    w.require(shutter->feedback == InteractionFeedback::Held, "Grip the screen");
    w.face({2.75, hubHeight, railZ}, true);
    w.require(shutter->feedback == InteractionFeedback::Blocked, "Feel the end stop");
    w.tick();
    w.require(shutter->feedback == InteractionFeedback::Release, "Let go");
    w.walk(0, -1, 95);
    w.require(w.feet().z > 0 && w.feet().z < 1 && w.feet().y < .06, "Full-size visitor stopped at open arch");
    w.walk(0, 3);
    w.cross(1);
    w.walk(-avenue, 3);
    w.walk(0, 3);
    w.require(w.scale() == .5 && shutter->pose.frame(0, 3) == travel,
              "The moved screen persists around the loop");
    w.walk(0, -2);
    w.require(w.feet().z < -1.9, "Half-size visitor can enter without jumping");
    // Deliberately jump off the open stretch. Mix full steps and short input
    // updates like the desktop loop, and stop moving as soon as we return.
    w.walk(0, -5);
    bool fell = false;
    for (int i = 0; i < 120; ++i) {
        platform::InputState side;
        side.moveX = w.body().pose.frame.col(0).x;
        side.moveY = -w.body().pose.frame.col(2).x;
        side.jumpPressed = i == 0;
        w.tick(side, i % 3 == 0 ? .007 : 1. / 60);
        fell |= w.feet().y < -.5;
        if (fell && w.body().grounded) break;
    }
    w.require(fell && w.body().grounded && std::abs(w.feet().z + 5) < .06 && std::abs(w.feet().x) < 1.3 &&
                  w.scale() == .5 && shutter->pose.frame(0, 3) == travel,
              "Falling returns to the bridge without undoing scale or screen motion");
    w.walk(0, -5);
    w.walk(0, -20.5);
    w.require(w.feet().z < -20.4, "Walk under the gnomon and out the back");
    w.walk(-7.65, -20.5);
    w.require(w.feet().x < -7.55 && std::abs(w.feet().y - 3.06) < 1e-4, "Climb the eighteen risers");
    w.walk(0, -20.5);
    w.walk(0, 3);
    w.require(std::abs(w.feet().z - 3) < .06 && w.scale() == .5,
              "Walk all the way back through the same opening");
    w.cross(-1);
    w.walk(avenue, 3);
    w.walk(0, 3);
    w.require(w.scale() == 1 && std::abs(w.feet().x) < .1, "The reverse route restores eye height");
    w.court.load(w.world, w.player);
    w.require((w.feet() - entrance).length() < 1e-6 && w.scale() == 1, "Reset at the portico");
}

void reverseFirst() {
    Walk w;
    w.walk(0, 3);
    w.cross(-1);
    w.walk(avenue, 3);
    w.walk(0, 3);
    w.require(w.scale() == 2 && std::abs(w.feet().x) < .19,
              "A first-time visitor may take the west route first");
    w.cross(1);
    w.walk(-avenue, 3);
    w.require(w.scale() == 1 && w.feet().z > 2.85, "A double-size visitor can retrace the east arcade");
}

void tinyRetreat() {
    Walk w;
    w.walk(0, 3);
    w.cross(1);
    w.walk(-avenue, 3);
    w.cross(1);
    w.walk(-avenue, 3, 900, true);
    w.require(w.feet().z > 2.9 && w.scale() == .25, "Quarter size can jump the west threshold");
    w.cross(1);
    w.walk(-avenue, -5, 730, true);
    w.require(w.feet().z < -6.49 && w.feet().z > -6.6 && w.scale() == .125,
              "Tiny visitor cannot jump the saddle");
    w.walk(-avenue, foldZ - 1);
    w.require(w.scale() == .25 && w.feet().x > 10, "A smaller visitor can always retreat through the fold");
}

void largeShortcut() {
    Walk w;
    w.walk(0, 3);
    w.cross(-1);
    w.walk(avenue, 2.56);
    w.walk(0, 2.56);
    w.walk(0, -.2, 22, true);
    w.walk(0, -5);
    w.walk(0, -20.5, 200);
    w.walk(-7.6, -20.5, 200);
    w.require(w.scale() == 2 && w.feet().x < -7.4 && std::abs(w.feet().y - 3.06) < 1e-4,
              "A double-height visitor can jump the closed gate and reach the overlook");
}

} // namespace

int main() {
    throughDial();
    reverseFirst();
    largeShortcut();
    tinyRetreat();
    return axiom::geometry::Primitives::makeBox().structuralEdges().size() == 24 ? 0 : 1;
}
