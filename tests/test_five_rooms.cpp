#include "engine/spatial/GeodesicRay.h"
#include "game/levels/FiveRooms.h"
#include "game/levels/Masonry.h"
#include "game/player/PlayerController.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using game::meridian::Rooms;

void require(bool pass, const char *what) {
    if (!pass) {
        std::fprintf(stderr, "Five rooms: %s\n", what);
        std::exit(1);
    }
}

// No turns of the camera. Strafe around the square so the change in orientation
// measures only parallel transport, independent of the turns a visitor makes.
void circuit(WorldState &w, const Rooms &r) {
    game::PlayerController p;
    p.reset(w, 0, {-12, 0, 7});
    const auto &body = p.capsule();
    auto go = [&](double x, double z, CellId cell) {
        const bool crossing = cell != body.pose.cell;
        for (int i = 0; i < 130; ++i) {
            const auto &frame = body.pose.frame;
            auto d = Vec3d{x, 0, z} - frame.col(3).xyz();
            if (d.length() < .09) break;
            d = d.normalized();
            platform::InputState in;
            in.moveX = d.dot(frame.col(0).xyz());
            in.moveY = -d.dot(frame.col(2).xyz());
            p.step(w, in, 1. / 60);
            require(body.grounded && std::abs(body.pose.frame(1, 3)) < 1e-5, "no step at a seam");
            require(body.pose.uniformScale == 1 && body.pose.parity == 1, "upright unit-scale circuit");
            if (body.crossedPortalThisStep) break;
        }
        require(body.pose.cell == cell && body.crossedPortalThisStep == crossing, "expected room");
        if (!crossing) require((Vec3d{x, 0, z} - body.pose.frame.col(3).xyz()).length() < .09, "clear path");
    };
    go(-9, 7, r.a);
    go(0, 0, r.a);
    const Vec3d before = p.eyeForwardInCell();
    go(0, -6, r.b);
    go(0, 0, r.b);
    go(6, 0, r.c);
    go(0, 0, r.c);
    go(0, 6, r.d);
    go(0, 0, r.d);
    go(-6, 0, r.e);
    go(0, 0, r.e);
    require((before - p.eyeForwardInCell()).length() < 1e-6, "four crossings end in a different room");
    go(0, -6, r.a);
    go(0, 0, r.a);
    require((Vec3d{-1, 0, 0} - p.eyeForwardInCell()).length() < 1e-6, "one quarter turn after five");

    go(6, 0, r.e);
    go(0, 0, r.e);
    go(6, 0, r.d);
    go(0, 0, r.d);
    go(0, -6, r.c);
    go(0, 0, r.c);
    go(-6, 0, r.b);
    go(0, 0, r.b);
    go(0, 6, r.a);
    go(0, 0, r.a);
    go(-4, 2, r.a);
    go(-6, 2, 0);
    require((before - p.eyeForwardInCell()).length() < 1e-6, "reverse traversal undoes the turn");
    require(std::abs(body.pose.frame(2, 3) - 7) < .04, "same exterior landing");
}

// Across the diagonal there really is a four-opening view. At a depth limit
// of two the last doorway would show the sky instead of C and its north window.
void diagonal(const WorldState &w, const Rooms &r) {
    game::PlayerController p;
    p.reset(w, 0, {-12, 0, 8.75}, -std::atan(.85));
    const auto ray = spatial::GeodesicRay::cast(w, 0, p.eyePositionInCell(), p.eyeForwardInCell());
    require(!ray.hit && ray.hitCell == 0 && ray.portalHops == 4, "diagonal through A, B, C");
    const auto tree = render::PortalPass::collectVisiblePortals(w, p.buildRenderParams(w, 1024, 768, 4));
    const auto *level = &tree;
    const CellId expected[] = {r.a, r.b, r.c, 0};
    for (int i = 0; i < 4; ++i) {
        auto node = std::find_if(level->begin(), level->end(), [&](const auto &n) {
            return n.portalId == ray.portalPath[i] && n.dstCell == expected[i];
        });
        require(node != level->end(), "rendering and ray follow the same diagonal");
        level = &node->children;
    }
}

void windows(WorldState &w, const Rooms &r) {
    const std::array<CellId, 4> rooms{r.a, r.b, r.c, r.d};
    const Vec3d centres[] = {{-5, 0, 5}, {-5, 0, -5}, {5, 0, -5}, {5, 0, 5}};
    const Vec3d out[] = {{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}};
    require(w.cells[0].outgoingPortals.size() == 5, "four windows and one door");
    for (int i = 0; i < 4; ++i) {
        const Vec3d eye{0, 1.56, 0};
        const Vec3d origin = centres[i] + out[i] * 8 + eye;
        const auto facade = spatial::GeodesicRay::cast(w, 0, origin + Vec3d{0, 1, 0}, -out[i]);
        const auto rear = spatial::GeodesicRay::cast(w, rooms[i], eye + Vec3d{0, 1, 0}, out[i]);
        require(facade.hit && rear.hit && std::abs(facade.totalDistance - 2.70) < .001 &&
                std::abs(rear.totalDistance - 4.70) < .001, "sixty centimetres of masonry");

        const Vec3d right{out[i].z, 0, -out[i].x};
        const Vec3d target = out[i] * 2.35 + right * 1.63 + Vec3d{0, 1.45, 0};
        const auto near = spatial::GeodesicRay::cast(w, rooms[i], eye, target - eye);
        const auto far = spatial::GeodesicRay::cast(w, 0, origin, centres[i] + target - origin);
        require(near.hit && near.hitCell == rooms[i] && near.entityId == far.entityId &&
                near.portalHops == 0 && far.portalHops == 1, "same sculpture from both sides");

        // Test the same stone from both sides, then move it into the courtyard.
        Entity marker;
        marker.meshId = w.addMesh("Sample", geometry::Primitives::makeBox(.30, .30, .30));
        marker.pose.cell = rooms[i];
        marker.pose.frame = math::translation(eye + out[i] * 4);
        auto id = w.addEntity(marker);
        auto fromOutside = spatial::GeodesicRay::cast(w, 0, origin, -out[i]);
        auto fromInside = spatial::GeodesicRay::cast(w, rooms[i], eye, out[i]);
        require(fromOutside.entityId == id && fromInside.entityId == id &&
                fromOutside.portalHops == 1 && fromInside.portalHops == 0 &&
                std::abs(fromOutside.totalDistance - 3.85) < .001, "exterior view into actual room");
        w.relocateEntityCell(id, 0);
        w.entities[id].pose.frame = math::translation(centres[i] + eye + out[i] * 6);
        fromInside = spatial::GeodesicRay::cast(w, rooms[i], eye, out[i]);
        require(fromInside.entityId == id && fromInside.portalHops == 1 &&
                std::abs(fromInside.totalDistance - 5.85) < .001, "reverse view to the walk");
    }
}

void sill(WorldState &w) {
    game::PlayerController p;
    p.reset(w, 0, {-5, 0, 12});
    for (int i = 0; i < 110; ++i) {
        platform::InputState in;
        in.moveY = 1;
        in.jumpPressed = i == 25;
        p.step(w, in, 1. / 60);
        require(p.capsule().pose.cell == 0 && p.capsule().pose.frame(2, 3) > 10.3,
                "full-size visitor cannot jump through a 1.50 m window");
    }
    require(p.capsule().grounded, "land back on the walk");
}

void workshop(const Rooms &r) {
    auto check = [&](const geometry::PortalAnchor &p, Vec3d foot, Vec3d inward, double width, double height) {
        auto base = p.localFrame.col(3).xyz() - Vec3d{0, p.halfExtents.y, 0};
        require((base - foot).length() < 1e-5 && (p.localFrame.col(2).xyz() - inward).length() < 1e-5 &&
                std::abs(2 * p.halfExtents.x - width) < 1e-5 &&
                std::abs(2 * p.halfExtents.y - height) < 1e-5, "workshop opening");
    };
    check(r.feed, {-2.35, .18, 5}, {0, 0, -1}, 3.70, 1.32);
    check(r.press, {-5, 0, 2.65}, {1, 0, 0}, 2.10, 1.23);
    check(r.terrace, {-5, 0, -1.45}, {1, 0, 0}, 2.80, 3.60);
}
} // namespace

int main() {
    WorldState w;
    w.addCell("Court");
    game::stone::palette(w);
    auto rooms = game::meridian::buildFiveRooms(w);
    game::stone::Masonry pavement;
    pavement.box(game::stone::grey, {-12, -.25, 7}, {4, .50, 5});
    pavement.box(game::stone::grey, {-5, -.25, 12}, {5, .50, 4});
    pavement.finish(w, "West and south walks");
    circuit(w, rooms);
    diagonal(w, rooms);
    sill(w);
    windows(w, rooms);
    workshop(rooms);
}
