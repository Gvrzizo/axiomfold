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
using F = InteractionFeedback;
using Input = platform::InputState;
constexpr double dt = 1. / 60;
constexpr double front = railZ + leafDepth * .5;

// Deliberately start at specific poses. Continuous walks from the entrance
// belong to test_ring_court. These checks isolate the screen at arm's reach.
struct Scene {
    WorldState world;
    game::PlayerController player;
    game::RingCourt court;
    EntityId screen = INVALID_ID, pull = INVALID_ID;

    Scene(double x, double z, double scale = 1.) {
        court.load(world, player);
        for (const auto &e : world.entities) {
            if (e.grabbable) screen = e.id;
            if (e.name == "Turn grip") pull = e.id;
        }
        if (screen == INVALID_ID || pull == INVALID_ID) std::abort();
        player.reset(world, 0, {x, 0, z});
        player.mutableCapsule().pose.uniformScale = scale;
    }
    double x() const { return world.entities[screen].pose.frame(0, 3); }
    F state() const { return world.entities[screen].feedback; }
    Vec3d feet() const { return player.capsule().pose.frame.col(3).xyz(); }
    void check(bool ok, const char *why) const {
        if (ok) return;
        std::fprintf(stderr, "%s (feet %.5f %.5f %.5f scale %.3f screen %.5f feedback %d)\n", why, feet().x,
                     feet().y, feet().z, player.capsule().pose.uniformScale, x(), int(state()));
        std::exit(EXIT_FAILURE);
    }
    void tick(Input in = {}, int n = 1) {
        while (n--) {
            player.step(world, in, dt);
            court.step(world, player, in, dt);
        }
    }
    void look(Vec3d point, bool held = false) {
        const Vec3d a = player.eyeForwardInCell(), b = (point - player.eyePositionInCell()).normalized();
        Input in;
        in.grabHeld = held;
        in.mouseYawDelta = std::atan2(-b.x, -b.z) - std::atan2(-a.x, -a.z);
        in.mousePitchDelta = std::asin(b.y) - std::asin(a.y);
        tick(in);
    }
    void press() {
        Input in;
        in.grabPressed = in.grabHeld = true;
        tick(in);
    }
};

void picking() {
    Scene s(.217, 3.5);
    s.look({.217, .74, railZ}); // Halfway between two bars, outside the dial.
    const auto ray =
        spatial::GeodesicRay::cast(s.world, 0, s.player.eyePositionInCell(), s.player.eyeForwardInCell());
    s.check(ray.entityId != s.screen && s.state() == F::Hover, "Visible edge assists a ray between bars");
    const double start = s.x();
    s.press();
    Input hold;
    hold.grabHeld = true;
    s.tick(hold, 10);
    s.check(std::abs(s.x() - start) < 1e-5 && s.state() == F::Held, "Assisted grip does not recenter");
    s.check(std::abs(s.world.entities[s.pull].pose.frame(0, 1)) > .98, "Quarter-turn while held");
    hold.stickLookX = -.55f;
    s.tick(hold, 6);
    s.check(s.x() > start + .25 && s.state() == F::Held, "Stick moves the grille right");
    const double stopped = s.x();
    Input up;
    up.grabReleased = true;
    s.tick(up);
    s.check(s.state() == F::Release, "Release is distinct from hover");
    s.tick({}, 10);
    s.check(s.state() == F::Release && s.world.entities[s.screen].feedbackStrength < .6 &&
                s.world.entities[s.pull].pose.frame(1, 1) > .98,
            "Grip returns and release fades");
    s.tick({}, 12);
    s.check(s.state() == F::Hover && s.x() == stopped, "No drift or snap after release");

    Scene edge(.46, 4);
    edge.look({.64, .74, front});
    edge.check(edge.state() == F::Hover, "Aiming three degrees beyond the edge");
    edge.look({.80, .74, front});
    edge.press();
    edge.check(edge.state() == F::None, "No attraction outside the assist cone");
}

void occlusion() {
    Scene s(-.44, 3);
    Entity wall;
    wall.meshId = s.world.addMesh("occluder", geometry::Primitives::makeBox(3., 2., .08));
    wall.pose.frame = math::translation({0, 1, 1.5});
    wall.collidable = false;
    const auto id = s.world.addEntity(wall);
    s.look({s.x(), hubHeight, front});
    s.press();
    s.check(s.state() == F::None, "Even non-walkable visual trim occludes the grip");
    s.world.entities[id].visible = false;
    s.tick();
    s.press();
    const double start = s.x();
    s.world.entities[id].visible = true;
    s.look({.1, hubHeight, front}, true);
    s.check(s.state() == F::Blocked && s.x() == start, "Occluder freezes the screen");
    Input hold;
    hold.grabHeld = true;
    s.world.entities[id].visible = false;
    s.tick(hold);
    s.check(s.state() == F::Held && s.x() > start + .4, "Recover from brief occlusion");
    s.world.entities[id].visible = true;
    s.tick(hold, 16);
    s.check(s.state() == F::Lost, "Sustained occlusion breaks contact");
    const double stopped = s.x();
    s.world.entities[id].visible = false;
    s.tick(hold, 20);
    s.look({-.3, hubHeight, front}, true);
    s.check(s.x() == stopped, "Keeping the button down cannot silently reacquire");
    s.tick();
    s.press();
    s.check(s.state() == F::Held, "New press interrupts the old loss");
    s.player.mutableCapsule().crossedPortalThisStep = true;
    s.court.step(s.world, s.player, hold, dt);
    s.check(s.state() == F::Lost, "A fold invalidates even a same-cell contact");
}

void closeUp() {
    for (double scale : {1., .5, .25}) {
        Scene s(-.44, 1.5, scale);
        Input forward;
        forward.moveY = 1;
        s.tick(forward, static_cast<int>(18 / scale));
        s.check(std::abs(s.feet().z - front - .32 * scale) < .0001, "Walk flush against the grille");
        s.look({s.x(), hubHeight, front});
        s.press();
        Input strafe;
        strafe.grabHeld = true;
        strafe.moveX = .5f;
        s.tick(strafe, 6);
        s.check(s.state() == F::Held && s.feet().x > -.4 && std::abs(s.feet().x - s.x()) < 1e-4,
                "Side-step with the grip, retaining the same contact point");
        s.look({1.44, hubHeight, front}, true);
        s.check(s.state() == F::Held && std::abs(s.x() - 1.44) < .02, "Slide right in contact");
        s.look({-1.8, hubHeight, front}, true);
        s.check(s.state() == F::Held && std::abs(s.x() + 1.8) < .02, "Slide left in contact");
    }
    Scene s(.62, .68, .5);
    s.look({.46, .74, front});
    s.press();
    s.look({.54, .74, front}, true);
    const double gap = std::hypot(s.feet().x - s.x() - .5 * leafWidth, s.feet().z - front);
    s.check(s.state() == F::Blocked && std::abs(gap - .16) < 1e-5, "Swept side stops against body");

    Scene side(.7, railZ, .5);
    side.look({.46, .74, railZ});
    side.press();
    Input back;
    back.grabHeld = true;
    back.moveY = -1;
    side.tick(back, 5);
    side.check(side.state() == F::Held && side.x() > -.25, "Step back with a grip parallel to the rail");
}

void stops() {
    for (int sign : {-1, 1}) {
        Scene s(0, 4.5);
        s.look({s.x(), hubHeight, front});
        s.press();
        s.look({3. * sign, hubHeight, front}, true);
        s.check(s.x() == sign * travel && s.state() == F::Blocked, "Both physical stops");
        Input reverse;
        reverse.grabHeld = true;
        s.tick(reverse, 10);
        s.check(s.state() == F::Blocked, "Stop remains visible until the player reverses");
        reverse.stickLookX = .3f * sign;
        s.tick(reverse);
        s.check(std::abs(s.x()) < travel - .02 && s.state() == F::Held, "Immediate reversal off stop");
        s.player.toggleCameraMode(s.world);
        s.tick(reverse);
        s.check(s.state() == F::None, "Orbit cancels hold");
        s.player.toggleCameraMode(s.world);
        const double stopped = s.x();
        s.tick(reverse, 4);
        s.check(s.x() == stopped, "Returning from Orbit does not resume a drag");
    }
}

void returnFromBehind() {
    Scene s(0, -1, .5);
    s.look({0, .57, railZ});
    s.press();
    s.look({.44, .57, railZ}, true);
    s.tick();
    s.check(std::abs(s.x()) < .10, "Half-height visitor closes the screen from inside");
    s.look({-.61, .54, railZ});
    s.press();
    s.look({.60, .54, railZ}, true);
    s.check(s.state() == F::Held && s.x() > 1.08, "Reopen through the same arch from behind");
    s.tick();
    s.look({0, .78, 4});
    Input forward;
    forward.moveY = 1;
    s.tick(forward, 65);
    s.check(s.feet().z > 1.5, "Walk back out after closing and reopening");
}
} // namespace

int main() {
    picking();
    occlusion();
    closeUp();
    stops();
    returnFromBehind();
}
