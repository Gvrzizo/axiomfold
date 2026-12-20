#include "engine/geometry/Primitives.h"
#include "engine/spatial/GeodesicRay.h"
#include "game/mechanics/Carry.h"
#include "game/mechanics/CarryGeometry.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using platform::InputState;
using Feedback = InteractionFeedback;

struct Lab {
    static constexpr CellId low = 0, store = 1, high = 2;
    WorldState w;
    game::PlayerController player;
    game::Carry carry;
    EntityId beam;
    double dt;

    Lab(int hz = 60) : dt(1. / hz) {
        w.addCell("lower walk");
        w.addCell("store");
        w.addCell("upper walk");
        player.reset(w, low, {0, 0, 3.5});
        beam = box(low, {0, .225, .9}, {2.6, .09, .76});
    }
    EntityId box(CellId c, Vec3d centre, Vec3d size) {
        Entity e;
        e.pose.cell = c;
        e.pose.frame = math::translation(centre);
        e.meshId = w.addMesh("block", geometry::Primitives::makeBox(size.x, size.y, size.z));
        return w.addEntity(e);
    }
    void windows() {
        box(low, {0, -.25, 7.5}, {12, .5, 15});
        box(low, {0, .09, .75}, {4, .18, 1.5});
        box(low, {0, 2.5, .15}, {5, 2, .3});
        box(store, {0, -.25, 0}, {10, .5, 10});
        box(store, {-2.35, .09, 4.85}, {4, .18, .3});
        box(high, {0, 3.75, 7.5}, {12, .5, 15});
        w.addPortalPair(low, store, math::translation({0, .84, 0}),
                        math::translation({-2.35, .84, 5}) * math::rotationY(math::kPi), {1.85f, .66f});
        w.addPortalPair(store, high, math::translation({-5, .615, 2.65}) * math::rotationY(math::kPi / 2),
                        math::translation({0, 5.23, 0}), {1.05f, .615f}, {}, 2.);
        carry.reset(w, {beam});
    }
    const Entity &item() const { return w.entities[beam]; }
    const Entity &other() const { return w.entities[carry.fragment(beam)]; }
    Vec3d pos() const { return item().pose.frame.col(3).xyz(); }
    void check(bool ok, const char *why) const {
        if (ok) return;
        const auto p = pos();
        std::fprintf(stderr, "%s (%g Hz, beam %.6f %.6f %.6f x%.3f cell %u, held %u, feedback %d)\n", why,
                     1 / dt, p.x, p.y, p.z, item().pose.uniformScale, item().pose.cell, carry.heldEntity(),
                     static_cast<int>(item().feedback));
        std::exit(1);
    }

    void tick(InputState input = {}, int count = 1) {
        for (int i = 0; i < count; ++i) {
            player.step(w, input, dt);
            carry.step(w, player, input, dt);
            input.mouseYawDelta = input.mousePitchDelta = input.zoomDelta = 0;
            input.grabPressed = false;
        }
    }
    void aimAt(Vec3d target, bool hold = false, double changeDistance = 0) {
        const Vec3d dir = (target - player.eyePositionInCell()).normalized();
        const auto fwd = player.eyeForwardInCell();
        InputState input;
        input.mouseYawDelta = std::atan2(-dir.x, -dir.z) - std::atan2(-fwd.x, -fwd.z);
        input.mousePitchDelta = std::asin(dir.y) - std::asin(fwd.y);
        input.grabHeld = hold;
        input.zoomDelta = changeDistance / .32;
        tick(input);
    }
    void grab(Vec3d target) {
        aimAt(target);
        check(carry.hoveredEntity() == beam && item().feedback == Feedback::Hover, "hover");
        InputState input;
        input.grabPressed = input.grabHeld = true;
        tick(input);
        check(carry.heldEntity() == beam && item().feedback == Feedback::Held, "pick");
    }
    void push() {
        const Vec3d a{0, .27, .9}, b{0, .48, -2.35};
        grab(a);
        aimAt(b, true, (b - player.eyePositionInCell()).length() - (a - player.eyePositionInCell()).length());
        InputState hold;
        hold.grabHeld = true;
        bool split = false;
        for (int i = 0; i < int(.65 / dt); ++i) {
            tick(hold);
            split |= other().visible;
            check(item().pose.uniformScale == 1 && carry.heldEntity() == beam, "first window");
        }
        check(split && !other().visible && item().pose.cell == store &&
                  (pos() - Vec3d{-2.35, .435, 2.65}).length() < .001,
              "horizontal delivery");
        tick();
        check(item().feedback == Feedback::Release && carry.heldEntity() == INVALID_ID, "release");
        tick({}, int(.6 / dt));
        check(std::abs(pos().y - .045) < .0001, "fall onto real store floor");
    }
};

void throughTwoWindows(int hz) {
    Lab lab(hz);
    lab.windows();
    lab.push();
    const Vec3d parked = lab.pos();
    // Independent view from the other landing. The stored beam is unchanged,
    // including on the first press and any number of stationary hold ticks.
    lab.player.reset(lab.w, Lab::high, {0, 4, 1.45});
    lab.grab({0, 4.09, -2.7});
    InputState hold;
    hold.grabHeld = true;
    lab.tick(hold, hz / 4);
    lab.check((lab.pos() - parked).length() < .0001 && lab.item().pose.uniformScale == 1,
              "remote pickup cannot change scale or pose");
    hold.moveY = -1;
    bool tip = false, tail = false;
    for (int i = 0; i < int(1.6 * hz); ++i) {
        lab.tick(hold);
        lab.check(lab.carry.heldEntity() == lab.beam, "pulling");
        const bool through = lab.item().pose.cell == Lab::high;
        lab.check(lab.item().pose.uniformScale == (through ? 2 : 1), "only the centre commits scale");
        if (lab.other().visible) {
            tip |= !through;
            tail |= through;
            lab.check(lab.other().pose.uniformScale == (through ? 1 : 2), "complementary fragment scale");
            lab.check(lab.other().feedback == lab.item().feedback, "one object feedback");
            const auto ray = spatial::GeodesicRay::cast(lab.w, Lab::high, lab.player.eyePositionInCell(),
                                                        lab.player.eyeForwardInCell());
            lab.check(ray.hitCell == Lab::high && ray.entityId == (through ? lab.beam : lab.other().id),
                      "grip stays on the nearer half");
        }
    }
    lab.check(tip && tail && !lab.other().visible && lab.pos().z > 2.6, "both halves extracted");
    hold.moveY = 1;
    lab.tick(hold, int(1.6 * hz));
    lab.check(lab.item().pose.cell == Lab::store && lab.item().pose.uniformScale == 1 &&
                  (lab.pos() - parked).length() < .001,
              "return through the inverse door");
    lab.tick();
    lab.player.reset(lab.w, Lab::high, {1.52, 4, 1.45});
    InputState walk;
    walk.moveY = 1;
    lab.tick(walk, hz / 2);
    lab.check(lab.player.capsule().pose.cell == Lab::store && lab.player.capsule().pose.uniformScale == .5 &&
                  lab.item().pose.uniformScale == 1 && (lab.pos() - parked).length() < .001,
              "walking through independently");
}

void windowContacts() {
    Lab l;
    l.windows();
    const game::cargo::Environment env{l.w, l.player.capsule(), l.beam, l.other().id, {1.3, .045, .38}};
    auto push = [&](double x, double height) {
        auto pose = l.item().pose;
        pose.frame = math::translation({x, height, .9});
        return env.move({pose}, {0, 0, -1.75});
    };
    auto jam = push(.56, .74);
    l.check(jam.blocked && jam.crossings.empty() && std::abs(jam.placement.pose.frame(2, 3) - .38) < .0001,
            "the jamb blocks the leading edge, not the centre");
    auto pass = push(.54, .74);
    l.check(!pass.blocked && pass.crossings.size() == 1, "the actual opening admits a narrower slice");
    l.check(push(0, 1.46).blocked, "collision with lintel");
    l.box(Lab::store, {-2.35, .6, 4.7}, {3, .4, .02});
    auto blocked = push(0, .58);
    l.check(blocked.blocked && blocked.placement.pose.cell == Lab::low &&
                std::abs(blocked.placement.pose.frame(2, 3) - .09) < .0001,
            "a thin obstacle on the far side stops the leading fragment");
    // A beam may straddle one opening. The model has no third physical
    // portion, even when its tip can reach a second doorway before its centre.
    l.w.addPortalPair(Lab::store, Lab::high, math::translation({-2.35, .85, 4.2}), math::translation({4, 5, 0}),
                      {1.85f, .7f});
    auto endOn = l.item().pose;
    endOn.frame = math::translation({0, 1.06, 1.65}) * math::rotationY(math::kPi / 2);
    const auto longPush = env.move({endOn}, {0, 0, -2});
    l.check(longPush.blocked && std::abs(longPush.placement.pose.frame(2, 3) - .5) < .0001,
            "do not let an invisible third section project into another room");
}

void interruptedPull() {
    Lab l;
    l.windows();
    l.push();
    l.player.reset(l.w, Lab::high, {0, 4, 1.45});
    l.grab({0, 4.09, -2.7});
    InputState hold;
    hold.grabHeld = true;
    hold.moveY = -1;
    l.tick(hold, 48);
    l.tick({}, 25);
    l.check(l.other().visible && l.item().pose.cell == Lab::store && l.item().pose.uniformScale == 1,
            "release straddling a level sill");
    const auto saved = l.carry;
    const auto player = l.player;
    const auto before = l.item().pose;
    const auto cut = l.other().pose;
    const double tip = cut.frame(2, 3) + 2.6;
    l.grab({0, 4.09, tip});
    l.tick(hold, 45);
    l.check(l.item().pose.cell == Lab::high && !l.other().visible && l.item().pose.uniformScale == 2,
            "re-grab the non-authoritative half");
    l.carry = saved;
    l.player = player;
    l.carry.restore(l.w, {before});
    l.check(l.other().visible && l.item().pose.cell == Lab::store && l.item().pose.uniformScale == 1 &&
                l.other().pose.frame.m == cut.frame.m && l.carry.heldEntity() == INVALID_ID,
            "undo republishes both halves and cell membership");
    l.grab({0, 4.09, tip});
    const auto blocked = l.box(Lab::high, {0, 5, 3.5}, {6, 2, .1});
    hold.moveY = 0;
    l.tick(hold);
    l.check(l.item().feedback == Feedback::Blocked, "hidden hand stops immediately");
    l.tick(hold, 16);
    l.check(l.item().feedback == Feedback::Lost && l.carry.heldEntity() == INVALID_ID, "lost grip");
    l.w.entities[blocked].visible = false;
    l.tick(hold, 25);
    l.check(l.carry.heldEntity() == INVALID_ID, "holding the button does not re-grab through a wall");
}

void bridging(int hz) {
    Lab l(hz);
    l.box(Lab::low, {0, -.25, 7}, {8, .5, 10});
    l.box(Lab::low, {0, -.25, -5}, {8, .5, 6});
    auto &e = l.w.entities[l.beam];
    e.pose.frame = math::translation({0, .09, 5}) * math::rotationY(math::kPi / 2);
    e.pose.uniformScale = 2;
    l.player.reset(l.w, Lab::low, {0, 0, 8.8});
    l.carry.reset(l.w, {l.beam});
    const game::cargo::Environment env{l.w, l.player.capsule(), l.beam, l.other().id, {1.3, .045, .38}};
    auto centre = l.item().pose;
    centre.frame(2, 3) = 0;
    l.check(env.balanced({centre}), "two solid bearings");
    centre.frame(2, 3) = .62;
    l.check(!env.balanced({centre}), "only one bearing remains");
    centre.frame(2, 3) = 0;
    centre.frame(1, 3) = .045;
    centre.uniformScale = 1;
    l.check(!env.balanced({centre}), "a short beam cannot bridge the same gap");
    // Lift the actual near end, translate by hand, release above the ravine.
    l.grab({0, .09, 7.6});
    const Vec3d from{0, .09, 7.6}, to{0, .48, 2.6};
    const auto eye = l.player.eyePositionInCell();
    l.aimAt(to, true, (to - eye).length() - (from - eye).length());
    InputState hold;
    hold.grabHeld = true;
    l.tick(hold, hz);
    l.tick({}, hz);
    l.check(std::abs(l.pos().z) < .001 && std::abs(l.pos().y - .09) < .0001,
            "landing preserves the actual player placement");
    l.player.reset(l.w, Lab::low, {0, 0, 3.5});
    l.player.mutableCapsule().pose.uniformScale = .5;
    InputState walk;
    walk.moveY = 1;
    l.tick(walk, int(2.65 * hz));
    const auto &body = l.player.capsule();
    l.check(body.grounded && body.pose.frame(2, 3) < -2.75 && std::abs(body.pose.frame(1, 3)) < .0001,
            "walk on the actual dropped mesh");
}

void controlsAndRecovery() {
    Lab l;
    l.box(Lab::low, {0, -.25, 4}, {10, .5, 8});
    l.w.entities[l.beam].pose.frame(1, 3) = .045;
    const auto pebble = l.box(Lab::low, {2, .01, 3}, {.04, .02, .04});
    l.carry.reset(l.w, {l.beam, pebble});
    const auto origin = l.pos();
    auto place = [&](double targetZ) {
        const Vec3d from{0, .09, .9}, to{0, .32, targetZ};
        l.grab(from);
        const Vec3d eye = l.player.eyePositionInCell();
        l.aimAt(to, true, (to - eye).length() - (from - eye).length());
        InputState hold;
        hold.grabHeld = true;
        l.tick(hold, 36);
        l.tick({}, 80);
    };
    place(-.22);
    l.check((l.pos() - origin).length() < .0001, "unbalanced shelf recovers");
    place(-1.2);
    l.check((l.pos() - origin).length() < .0001, "lost over water recovers");
    l.grab({0, .09, .9});
    InputState hold;
    hold.grabHeld = true;
    hold.mousePitchDelta = .29f;
    l.tick(hold, 10);
    const auto lifted = l.pos();
    hold.mousePitchDelta = 0;
    hold.secondaryHeld = true;
    hold.zoomAxis = 1;
    hold.rotateYawInput = 1;
    l.tick(hold, 12);
    l.check(l.item().pose.uniformScale == 1 && l.pos().z < lifted.z - .4 &&
                std::abs(l.pos().y - lifted.y) < .0001 && std::abs(l.item().pose.frame(2, 0)) > .2,
            "horizontal lock, extension and yaw preserve size");
    const auto suspended = l.pos();
    l.player.toggleCameraMode(l.w,l.beam);
    l.tick(hold,60);
    l.check(l.carry.heldEntity() == INVALID_ID && (l.pos() - suspended).length() < 1e-8,
            "orbit releases the grip but freezes the suspended load");
    l.player.toggleCameraMode(l.w);
    l.tick({}, 60);
    l.check(l.pos().y < suspended.y - .1, "load falls after leaving orbit");
    l.player.reset(l.w, Lab::low, {2, 0, 5});
    l.aimAt({2, .01, 3});
    InputState grab;
    grab.grabHeld = grab.grabPressed = true;
    l.tick(grab);
    l.check(l.carry.heldEntity() == pebble, "tiny cargo remains an independent target");
    grab.grabPressed = false;
    grab.mousePitchDelta = .4;
    l.tick(grab, 24);
    l.check(l.w.entities[pebble].pose.frame(1, 3) > .35, "lift tiny cargo");
    l.tick({}, 60);
    l.check(std::abs(l.w.entities[pebble].pose.frame(1, 3) - .01) < .0001, "tiny object lands");
}

void carryWhileCrossing(int hz) {
    Lab l(hz);
    l.windows();
    // The near face of this small slab is 1.1 m in front of the observer.
    // First the slab, then the hand, then the observer crosses the scale gate.
    l.w.relocateEntityCell(l.beam, Lab::high);
    auto &e = l.w.entities[l.beam];
    e.pose.frame = math::translation({0, 4.045, .9});
    l.player.reset(l.w, Lab::high, {0, 4, 2.38});
    l.grab({0, 4.09, .9});
    InputState hold;
    hold.grabHeld = true;
    hold.moveY = 1;
    bool independent = false;
    for (int i = 0; i < hz * .7; ++i) {
        l.tick(hold);
        const auto &body = l.player.capsule();
        independent |= body.pose.cell == Lab::high && e.pose.cell == Lab::store &&
                       body.pose.uniformScale == 1 && e.pose.uniformScale == .5;
        l.check(l.carry.heldEntity() == l.beam, "carry while crossing the same door");
        if (body.pose.cell == Lab::store)
            l.check(std::abs((l.pos() - body.pose.frame.col(3).xyz()).x - .74) < .0002,
                    "no jump when eye catches up with object");
    }
    l.check(independent && l.player.capsule().pose.cell == Lab::store && e.pose.uniformScale == .5,
            "two independent centre crossings");
    hold.moveY = -1;
    l.tick(hold, int(.7 * hz));
    l.check(l.item().pose.cell == Lab::high && l.item().pose.uniformScale == 1 &&
                l.carry.heldEntity() == l.beam,
            "the player can lead the return trip");
}

void pressureAndRotation() {
    Lab floor;
    floor.box(Lab::low, {0, -.25, 0}, {10, .5, 10});
    floor.w.entities[floor.beam].pose.frame(1, 3) = .045;
    floor.carry.reset(floor.w, {floor.beam});
    floor.grab({0, .09, .9});
    InputState slide;
    slide.grabHeld = true;
    slide.zoomAxis = 1;
    floor.tick(slide);
    floor.check(floor.item().feedback == Feedback::Blocked, "brief first contact on the floor");
    floor.tick(slide, 20);
    floor.check(floor.pos().z < -.12 && floor.item().feedback == Feedback::Held,
                "sliding along the floor is useful motion, not a sustained obstruction");

    Lab l;
    l.windows();
    l.grab({0, .27, .9});
    const auto preserved = l.pos();
    InputState lock;
    lock.grabHeld = lock.secondaryHeld = true;
    lock.mousePitchDelta = -.45;
    l.tick(lock, 12);
    l.check((l.pos() - preserved).length() < .0001, "looking down in level mode keeps the hand still");
    lock.mousePitchDelta = 0;
    lock.secondaryHeld = false;
    l.tick(lock);
    l.check((l.pos() - preserved).length() < .0001, "releasing the level lock does not pull the beam");
    l.box(Lab::low, {0, .5, .3}, {4, 1, .02});
    lock.secondaryHeld = true;
    lock.zoomAxis = 1;
    l.tick(lock, 30);
    l.check(l.item().feedback == Feedback::Blocked && std::abs(l.pos().z - .69) < .0001,
            "the beam cannot be pushed through a thin wall");
    lock.zoomAxis = -1;
    l.tick(lock);
    l.check(l.pos().z > .71, "immediate withdrawal with no dead travel");

    const game::cargo::Environment env{l.w, l.player.capsule(), l.beam, l.other().id, {1.3, .045, .38}};
    const auto turn = env.move({l.item().pose}, {}, math::kPi);
    l.check(turn.blocked && std::abs(turn.placement.pose.frame(2, 0)) < .2,
            "sweep the outer corner of the box through a half turn");
    const auto into = env.move({l.item().pose}, {0, .6, 3});
    l.check(into.blocked && into.placement.pose.frame(2, 3) < 2.801,
            "pulling the beam through the player is blocked");
}

void ownSupport() {
    Lab l;
    l.box(Lab::low, {0, -.25, 0}, {10, .5, 10});
    // The brass bands stand 4 mm above the stone tread. The capsule rests
    // on actual stone while the moving envelope includes both bands.
    auto stone = geometry::Primitives::makeBox(2.6, .082, .75);
    for (double x : {-1.15, 1.15})
        stone.append(geometry::Primitives::makeBox(.08, .09, .76), math::translation({x, 0, 0}));
    l.w.updateMesh(l.item().meshId, stone);
    l.w.entities[l.beam].pose.frame(1, 3) = .045;
    l.player.reset(l.w, Lab::low, {0, .086, .9});
    l.carry.reset(l.w, {l.beam});
    const auto start = l.pos();
    l.grab({.75, .086, .9});
    InputState hold;
    hold.grabHeld = true;
    hold.zoomAxis = 1;
    hold.mousePitchDelta = .18;
    l.tick(hold, 60);
    l.check(l.item().feedback == Feedback::Blocked && (l.pos() - start).length() < 1e-8,
            "a hand cannot lift its own support or ferry it across an open gap");
    l.tick();
    l.check((l.pos() - start).length() < 1e-8, "a lower tread inside the cargo envelope is stable");

    // A falling block must still descend if the observer landed on top.
    Lab fall;
    fall.box(Lab::low, {0, -.25, 0}, {10, .5, 10});
    fall.w.updateMesh(fall.item().meshId, stone);
    fall.w.entities[fall.beam].pose.frame(1, 3) = .545;
    fall.player.reset(fall.w, Lab::low, {0, .586, .9});
    fall.carry.reset(fall.w, {fall.beam});
    fall.tick({}, 60);
    fall.check(std::abs(fall.pos().y - .045) < .0001, "standing on a falling slab cannot arrest it");
}
} // namespace

int main() {
    for (int hz : {30, 60, 120}) {
        throughTwoWindows(hz);
        bridging(hz);
        carryWhileCrossing(hz);
    }
    windowContacts();
    interruptedPull();
    controlsAndRecovery();
    pressureAndRotation();
    ownSupport();
}
