#include "engine/spatial/GeodesicRay.h"
#include "game/levels/Masonry.h"
#include "game/levels/Parallax.h"
#include "game/mechanics/Carry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using game::PlayerController;
using spatial::GeodesicRay;

void check(bool condition, const char *message) {
    if (condition) return;
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
}

struct Court {
    WorldState w;
    PlayerController p;
    EntityId glass;
    double dt;

    Court(double scale, int hz) : dt(1. / hz) {
        w.addCell("coast");
        game::stone::palette(w);
        glass = game::meridian::buildParallax(w);
        p.reset(w, 0, {-39, 4, 6}, math::kPi);
        p.mutableCapsule().pose.uniformScale = scale;
    }

    Vec3d feet() const { return p.capsule().pose.frame.col(3).xyz(); }

    void walk(double x, double z) {
        const double stride = 5.4 * dt * p.capsule().pose.uniformScale;
        for (int i = 0; i < 20 / stride; ++i) {
            const auto delta = Vec3d{x, feet().y, z} - feet();
            const double distance = delta.length();
            if (distance < .001) return;
            const auto step = delta / std::max(stride, distance);
            platform::InputState input;
            input.moveX = -step.x;
            input.moveY = step.z;
            p.step(w, input, dt);
        }
        auto pos = feet();
        std::fprintf(stderr, "Cannot reach %.2f,%.2f from %.3f,%.3f,%.3f (scale %.3f, %.1f Hz)\n", x, z,
                     pos.x, pos.y, pos.z, p.capsule().pose.uniformScale, 1 / dt);
        std::exit(EXIT_FAILURE);
    }
};

void viewpoints() {
    Court c(.5, 60);
    const auto &pane = c.w.entities[c.glass];
    const auto &mesh = c.w.meshes[pane.meshId];
    check(pane.grabbable && pane.collidable && mesh.localBounds.center().length() < .0001,
          "Glass and its base move as one centred object");
    bool quartz = false;
    for (auto &part : mesh.data.subMeshes) {
        const auto m = c.w.findMaterialByName(part.materialName);
        if (m != INVALID_ID && c.w.materials[m].surveyGlass) quartz = true;
    }
    check(quartz, "The moving pane contains a survey surface");
    const auto eye = c.p.eyePositionInCell();
    auto down = [&](double z, double dx = 0.) {
        return GeodesicRay::cast(c.w, 0, {-39 + dx, 8, z}, {0, -1, 0});
    };
    const auto a = down(13.3499), b = down(17.2001);
    check(a.hit && b.hit && !down(16).hit, "The middle bridge has open water between two solid lips");
    const auto far = b.hitPointInHitCell;
    const auto near = a.hitPointInHitCell;
    check((near - eye).normalized().cross((far - eye).normalized()).length() < .0001,
          "At half height the ends overlap in projection");
    auto halfWidth = [&](double z) {
        double lo = 0, hi = 1;
        for (int i = 0; i < 14; ++i) {
            double middle = (lo + hi) / 2;
            if (down(z, middle).hit)
                lo = middle;
            else
                hi = middle;
        }
        return lo;
    };
    const double nearHalf = halfWidth(near.z), farHalf = halfWidth(far.z);
    check(std::abs(nearHalf / (near.z - eye.z) - farHalf / (far.z - eye.z)) < .0001,
          "The ends subtend the same angle from the court");
    auto hit = GeodesicRay::cast(c.w, 0, eye, near - eye);
    check(hit.entityId == c.glass, "This sightline crosses the pane");
    spatial::RayQueryOptions skip;
    skip.ignoreEntity = c.glass;
    auto screen = GeodesicRay::cast(c.w, 0, eye, near - eye, skip);
    check(screen.hit && screen.totalDistance < 5, "The same sightline is screened by real stone");

    game::Carry carry;
    carry.reset(c.w, {c.glass});
    platform::InputState input;
    input.grabPressed = input.grabHeld = true;
    carry.step(c.w, c.p, input, c.dt);
    check(carry.heldEntity() == c.glass, "The visible front face can be held");
    input.grabPressed = false;
    input.moveX = -1;
    for (int i = 0; i < 89; ++i) {
        c.p.step(c.w, input, c.dt);
        carry.step(c.w, c.p, input, c.dt);
    }
    const auto side = c.p.eyePositionInCell();
    check(side.x > -35.02 && carry.heldEntity() == c.glass && c.w.entities[c.glass].pose.frame(0, 3) > -35.1,
          "Slide the instrument across the court");
    for (const auto &lip : {near, far}) {
        const auto ray = GeodesicRay::cast(c.w, 0, side, lip - side);
        const Vec3d hit = ray.hitPointInHitCell;
        const Vec3d local = (math::invert4x4(c.w.entities[c.glass].localModelMatrix()) *
                             Vec4d{hit.x,hit.y,hit.z,1}).xyz();
        check(ray.entityId == c.glass && std::abs(local.x) < .74 && std::abs(local.y - .19) < .30 &&
                  std::abs(local.z + .06) < .0001,
              "Both sightlines cross quartz inside the bezel");
    }
    const double nearEdge = (side.x - near.x - nearHalf) / (near.z - side.z);
    const double farEdge = (side.x - far.x + farHalf) / (far.z - side.z);
    const double focal = 384 / std::tan(math::degToRad(32.5));
    check(focal * (std::atan(nearEdge) - std::atan(farEdge)) > 40,
          "Sideways movement separates even the closest edges by over 40 pixels");

    carry.release(c.w);
    for (int i = 0; i < 40; ++i) carry.step(c.w, c.p, {}, c.dt);
    const Vec3d placed = c.w.entities[c.glass].pose.frame.col(3).xyz();
    check(std::abs(placed.x - side.x) < .001 && std::abs(placed.y - 4.6) < .001,
          "The moved instrument stays where it was put");
}

void roundTrip(double s, int hz) {
    Court c(s, hz);
    c.walk(-37.11, 6);
    c.walk(-37.11, 10.75);
    c.walk(-35.22, 10.75);
    c.walk(-35.22, 20);
    c.walk(-33.8, 20);
    check(c.p.capsule().grounded && std::abs(c.feet().y - 5.68) < .001, "Upper walk meets sundial bridge");
    c.walk(-35.22, 20);
    c.walk(-35.22, 10.75);
    c.walk(-37.11, 10.75);
    c.walk(-37.11, 6);
    check(c.p.capsule().grounded && std::abs(c.feet().y - 4) < .001, "Return to the observation court");
}

void falseSpans() {
    for (int side : {0, -1}) {
        Court c(.5, 60);
        c.walk(-40.89, 6);
        c.walk(-40.89, 10.75);
        const double x = -39 + side * 3.78;
        c.walk(x, 10.75);
        const double tip = side ? 16.0 : 13.20;
        c.walk(x, tip);
        c.walk(x, 10.75);
        check(c.p.capsule().grounded && std::abs(c.feet().y - 4) < .001,
              "A visitor who spots a gap can back down to the fork");
        c.walk(x, tip);
        const double start = c.feet().y;
        platform::InputState input;
        input.moveY = 1;
        double peak = start;
        for (int i = 0; i < 145; ++i) {
            input.jumpPressed = i == 0;
            c.p.step(c.w, input, c.dt);
            peak = std::max(peak, c.feet().y);
        }
        check(peak > start + .55 && c.feet().y < -1.35,
              "A running jump from a short branch misses the landing and clears the piers");
    }
}
} // namespace

int main() {
    viewpoints();
    for (int hz : {30, 60, 120}) roundTrip(.5, hz);
    roundTrip(.125, 60);
    falseSpans();
}
