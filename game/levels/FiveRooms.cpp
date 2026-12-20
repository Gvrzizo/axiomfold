#include "game/levels/FiveRooms.h"
#include "game/levels/Masonry.h"

#include <array>

namespace axiom::game::meridian {
namespace {
using namespace stone;
using geometry::PortalAnchor;

constexpr double ceiling = 5.60;
constexpr double halfWall = .30;
constexpr auto glass = "milky roof glass";
constexpr auto arch = geometry::OpeningShape::RoundArch;
enum Face { North, East, South, West };
constexpr Vec3d centres[] = {{-5, 0, 5}, {-5, 0, -5}, {5, 0, -5}, {5, 0, 5}};
constexpr Face windows[] = {South, West, North, East};

WallOpening doorway(float offset = 0) {
    WallOpening op;
    op.name = "passage";
    op.shape = arch;
    op.width = 2.80f;
    op.height = 3.60f;
    op.centerX = offset;
    op.archSegments = 20;
    op.trimWidth = .18f;
    op.trimDepth = .065f;
    return op;
}

WallOpening slot(float x, float sill, float width, float height) {
    WallOpening op;
    op.name = "window";
    op.centerX = x;
    op.width = width;
    op.height = height;
    op.bottomY = sill;
    op.trimWidth = .16f;
    op.trimDepth = .045f;
    return op;
}

// In both cells the stone extends 30 cm from the seam into the room. Build each
// reveal from the very same opening that supplies its portal clip polygon.
struct Wall {
    Vec3d seam;
    double yaw;

    Vec3d at(double x, double y, double z = halfWall) const {
        return seam + Vec3d{x * cos(yaw) + z * sin(yaw), y, z * cos(yaw) - x * sin(yaw)};
    }

    std::vector<PortalAnchor> build(Masonry &m, const std::vector<WallOpening> &holes, bool workshop) const {
        geometry::WallSpec spec;
        spec.width = 10;
        spec.height = ceiling;
        spec.thickness = halfWall;
        spec.wallMaterial = sand;
        spec.trimMaterial = workshop ? bronze : chalk;
        spec.openings = holes;
        auto wall = ArchBuilder::buildWall(spec);
        m.add(wall.mesh, at(0, 0, halfWall / 2), yaw);
        for (auto &p : wall.portalAnchors)
            p.localFrame = translation(seam) * rotationY(yaw) * p.localFrame;
        for (const auto &op : holes) {
            if (op.shape == arch) {
                m.box(chalk, at(op.centerX, op.height + .13, .36), {.36, .36, .14}, yaw);
                for (int side : {-1, 1}) {
                    const double x = op.centerX + side * (op.width / 2 + .19);
                    m.box(grey, at(x, .19, .39), {.30, .38, .18}, yaw);
                    m.box(chalk, at(x, 2.18, .39), {.30, .14, .18}, yaw);
                }
            } else if (workshop) {
                m.box(gold, at(op.centerX, op.bottomY + op.height + .08, .355),
                      {op.width + .24, .045, .022}, yaw);
            } else {
                m.box(chalk, at(0, .51, .41), {4.12, .18, .24}, yaw);
                m.box(blue, at(0, .385, .375), {4.04, .07, .16}, yaw);
            }
        }
        return wall.portalAnchors;
    }
};

Wall interior(Face f) {
    constexpr Vec3d seams[] = {{0, 0, -5}, {5, 0, 0}, {0, 0, 5}, {-5, 0, 0}};
    return {seams[f], -f * pi / 2};
}

void connect(WorldState &w, CellId a, const PortalAnchor &p, CellId b, const PortalAnchor &q) {
    w.addPortalPair(a, b, p.localFrame, q.localFrame, p.halfExtents, p.localClipPolygon);
}

// The four elevations share one cornice. A second, different course of stone
// over each sill gives the windows different silhouettes even seen obliquely.
void elevation(Masonry &m, const Wall &s, int room, bool window) {
    auto block = [&](const char *mat, double x, double y, double z, Vec3d size) {
        m.box(mat, s.at(x, y, z), size, s.yaw);
    };
    for (int side : {-1, 1}) {
        const double x = side * 4.60;
        block(grey, x, 2.66, .39, {.68, 5.32, .20});
        block(chalk, x, .39, .48, {.78, .78, .28});
        block(blue, x, .86, .50, {.78, .16, .24});
        block(chalk, x, 4.86, .50, {.78, .22, .29});
    }
    block(chalk, 0, 5.28, .46, {10, .32, .36});
    block(blue, 0, 5.52, .43, {10, .16, .34});
    if (!window) return;
    if (room == 0) {
        Masonry hood;
        hood.band(chalk, {}, 1.95, .20, .22, 0, pi, true);
        hood.band(blue, {}, 1.79, .11, .13, 0, pi, true);
        m.add(hood.mesh, s.at(0, 2.27, .40), s.yaw);
    } else if (room == 1) {
        for (int side : {-1, 1})
            for (int i = 0; i < 3; ++i) {
                double h = 3.72 - i * .38;
                block(chalk, side * (2.18 + i * .32), h / 2, .44, {.22, h, .28});
            }
    } else if (room == 2) {
        for (int side : {-1, 1}) {
            auto beam = Primitives::makeBox(2.55, .20, .32, chalk);
            m.mesh.append(beam, translation(s.at(side * 1.09, 3.02, .43)) *
                                rotationY(s.yaw) * math::rotationZ(-side * .51));
        }
    } else {
        for (int i = 0; i < 4; ++i)
            block(i ? chalk : blue, 0, 2.40 + i * .36, .48, {4.45 - .74 * i, .15, .38});
    }
}

// On entering from the previous room the window is well off to the left.
// Give the wall ahead a profile in the same family as its instrument, so
// a lap can also be read without stopping to face each individual window.
void relief(Masonry &inside, const Wall &wall, int room) {
    Masonry m;
    m.box(grey, {0,.21,.097}, {7.54,.42,.22});
    m.box(blue, {0,.41,.106}, {7.36,.08,.24});
    m.box(chalk, {0,.49,.154}, {7.63,.12,.33});
    m.box(gold, {0,.545,.31}, {7.43,.03,.038});
    if (room == 1) {
        // A pair of stone reeds and their narrow bronze throat.
        for (int i = -6; i <= 6; ++i) {
            const double x = .514*i, h = 2.00 + .72*std::cos(.42*i + .83);
            m.box(bronze, {x,.55 + h/2,.047}, {.29,h,.11});
            for (int side : {-1,1}) {
                const double y = h + side*.06;
                m.box(chalk, {x + side*.128,.55 + y/2,.103}, {.16,y,.192}, side*.22);
            }
            m.box(gold, {x,.51 + h,.123}, {.126,.08,.06});
        }
    } else if (room == 2) {
        // Fold the entire stone panel. Opposite facets catch different
        // amounts of light even away from the small patch of direct sun.
        for (int i = -4; i <= 4; ++i) {
            const double x = .79*i, h = 1.34 - .046*i*i;
            MeshData cut;
            const Vec3d crown{-.095, .27*i/4, .32};
            const Vec3d rim[] = {{.393,0,0}, {0,h,0}, {-.393,0,0}, {0,-h,0}};
            for (int k = 0; k < 4; ++k) {
                const auto a = rim[k], b = rim[(k+1)%4];
                const auto n = Vec3f::fromDouble((b-a).cross(crown-a).normalized());
                const auto t = Vec3f::fromDouble((b-a).normalized());
                for (auto v : {a,b,crown}) {
                    cut.indices.push_back(cut.vertices.size());
                    cut.vertices.push_back({Vec3f::fromDouble(v), n, {t.x,t.y,t.z,1}, {}, v.z ? 1.f : .68f});
                }
            }
            m.mesh.append(cut, translation({x,1.93,-.01}), "facet", i%2 ? grey : chalk);
        }
    } else {
        // Staggered returns echo the rotating blades of the spiral.
        for (int i = 0; i < 10; ++i) {
            const double y = .724 + i*.287, x = std::sin(.59*i)*.86;
            const double width = 5.43 - std::abs(i-4)*.31;
            m.box(blue, {x,y,.04}, {width-.08,.21,.11});
            m.box(chalk, {x,y+.052,.115}, {width,.14,.275}, std::cos(i*.59)*.035);
            m.box(gold, {x-width/2-.04,y+.052,.093}, {.079,.139,.196});
        }
    }
    inside.add(m.mesh, wall.at(0,0,.30), wall.yaw);
}

// Project one shallow barrel vault into the passage. Both the shadow on
// the pavement and the pair of posts are visible when walking parallel
// to the facade. There is still a full-width lane outside the portico.
void portico(Masonry &m) {
    Masonry hood;
    const Vec3d spring{0,2.24,1.38};
    hood.band(chalk, spring, 1.76, .17, 2.19, 0, pi, true);
    hood.band(blue, spring, 1.88, .10, 2.27, 0, pi, true);
    hood.band(bronze, spring, 1.965, .07, 2.32, 0, pi, true);
    for (double z : {.39, 1.22, 2.18, 2.49}) {
        hood.band(z > 2.4 ? gold : grey, {0,2.24,z}, 1.67, .10, .098, 0, pi, true);
        for (int side : {-1, 1})
            hood.box(blue, {side*1.805, 2.15, z}, {.39,.18,.15});
    }
    for (int side : {-1, 1}) {
        const double x = side * 1.805;
        hood.box(chalk, {x,2.18,1.39}, {.36,.19,2.29});
        hood.box(blue, {x,2.33,1.39}, {.40,.11,2.32});
        hood.box(gold, {x,2.39,1.39}, {.42,.044,2.36});
        const Vec3d p{x,0,1.39};
        hood.drum(grey, p + Vec3d{0,1.05,0}, .148, 2.10, 16);
        hood.drum(chalk, p + Vec3d{0,.19,0}, .217, .38, 16);
        hood.drum(chalk, p + Vec3d{0,2.01,0}, .211, .18, 16);
        for (double y : {.78,1.56}) {
            hood.drum(blue, p+Vec3d{0,y,0}, .175, .12, 16);
            hood.drum(gold, p+Vec3d{0,y,0}, .18, .048, 16);
        }
    }
    m.add(hood.mesh, {-10,0,7}, -pi/2);
}

// A continuous stone course bends through all five rooms. The quarter circle
// is tangent to both straight legs and is flush with the wearing surface.
void pavement(WorldState &w, CellId cell, int room) {
    Masonry tiles(cell), turn;
    for (int x = -4; x <= 4; x += 2)
        for (int z = -4; z <= 4; z += 2)
            tiles.flag(chalk, x, z, 2, 2);
    for (int side : {-1, 1}) {
        double offset = side * .95;
        double radius = 2 + offset;
        turn.band(grey, {2, .011, -2}, radius, .20, .005, pi, 1.5 * pi);
        turn.box(grey, {3.5, .011, offset}, {3, .005, .20});
        turn.box(grey, {-offset, .011, -3.5}, {.20, .005, 3});
        turn.band(blue, {2, .014, -2}, radius, .042, .005, pi, 1.5 * pi);
        turn.box(blue, {3.5, .014, offset}, {3, .005, .042});
        turn.box(blue, {-offset, .014, -3.5}, {.042, .005, 3});
    }
    tiles.add(turn.mesh, {}, -room * pi / 2);
    if (room == 4) {
        // Inlaid brass slats join the two work openings without collision ridges.
        tiles.box(grey, {-2.63, .011, 2.76}, {4.74, .005, 3.88});
        for (int i = 0; i < 10; ++i)
            tiles.box(bronze, {-2.35, .015, 4.51 - i * .386}, {3.7, .006, .058});
        for (int i = 0; i < 5; ++i)
            tiles.box(gold, {-4.9 + .21 * i, .019, 2.65}, {.048, .006, 2.10});
    }
    tiles.finish(w, "Turning stone", false);
}

void lantern(WorldState &w, CellId cell) {
    Masonry roof(cell);
    for (int side : {-1, 1}) {
        roof.box(sand, {side * 3.5, ceiling + .16, 0}, {3, .32, 10});
        roof.box(sand, {0, ceiling + .16, side * 3.5}, {4, .32, 3});
        for (double yaw : {0., pi / 2}) {
            auto s = Wall{{}, yaw};
            roof.box(chalk, s.at(0, ceiling - .12, side * 2.13), {4.52, .24, .26}, yaw);
            roof.box(blue, s.at(0, ceiling + .04, side * .76), {4, .08, .08}, yaw);
        }
    }
    w.entities[roof.finish(w, "Light well")].isCeilingShell = true;
    roof.box(glass, {0, ceiling + .30, 0}, {4, .04, 4});
    auto &pane = w.entities[roof.finish(w, "Milk glass")];
    pane.castsSunShadow = false;
    pane.isCeilingShell = true;
}

// Each piece stands off the path, close enough to study through its own window.
// These are physical objects in the room, also visible from the other doorways.
void instrument(WorldState &w, CellId cell, int room) {
    Masonry model;
    model.drum(grey, {0, .22, 0}, .74, .44, 16);
    model.drum(blue, {0, .47, 0}, .78, .075, 16);
    model.drum(chalk, {0, .56, 0}, .83, .12, 16);
    if (room == 0) {
        model.drum(bronze, {0, .94, 0}, .11, .64);
        model.add(Primitives::makeSphere(.43, 20, 12, gold), {0, 1.43, 0});
        model.band(blue, {0, 1.43, 0}, .81, .12, .16, 0, 2 * pi, true);
        Masonry orbit;
        orbit.band(bronze, {}, .71, .08, .09, 0, 2 * pi);
        model.mesh.append(orbit.mesh, translation({0, 1.43, 0}) * math::rotationZ(.37));
    } else if (room == 1) {
        for (int i = 0; i < 5; ++i) {
            const double height = .68 + i * .22;
            const double x = (i - 2) * .31;
            model.drum(bronze, {x, .62 + height / 2, 0}, .125, height, 12);
            model.add(Primitives::makeFrustum(12, .125, .153, .16, gold), {x, .70 + height, 0});
            model.drum(blue, {x, .79 + height, 0}, .12, .02, 12);
        }
    } else if (room == 2) {
        model.drum(gold, {0, .70, 0}, .16, .16, 6);
        model.add(Primitives::makeFrustum(6, .14, .72, .68, bronze), {0, 1.12, 0});
        model.drum(blue, {0, 1.51, 0}, .76, .10, 6);
        model.add(Primitives::makeFrustum(6, .72, .03, .80, gold), {0, 1.96, 0});
    } else {
        model.drum(bronze, {0, 1.37, 0}, .16, 1.50);
        for (int i = 0; i < 10; ++i)
            model.box(i % 3 ? chalk : blue, {0, .71 + i * .14, 0}, {1.56, .112, .38}, i * pi / 8);
        model.add(Primitives::makeSphere(.19, 12, 8, gold), {0, 2.12, 0});
    }
    // Reduce diffuse sky fill on the shaded side, away from the light well.
    // The sun and its cast shadows are still evaluated in the room's own frame.
    const Vec3d light = Vec3d{.71, .58, .40}.normalized();
    for (auto &v : model.mesh.vertices)
        v.cavityAO *= .79 + .21 * v.normal.toDouble().dot(light);
    Masonry sculpture(cell);
    const Wall s = interior(windows[room]);
    sculpture.add(model.mesh, s.at(-1.63, 0, 2.65), s.yaw + .45);
    constexpr const char *names[] = {"Orrery", "Wind pipes", "Bipyramid", "Helix"};
    sculpture.finish(w, names[room]);
}

// Standing behind the work floor the plumb line can be sighted through
// *both* openings onto the high quay. Its foot is clear of the bend into D.
void plumbLine(WorldState &w, CellId cell) {
    Masonry gauge, work(cell);
    gauge.staff({-.56, 0, 0});
    gauge.box(grey, {0, .09, 0}, {1.64, .18, .64});
    gauge.box(blue, {.22, .215, 0}, {1.18, .07, .51});
    gauge.box(bronze, {-.03, 1.69, 0}, {1.30, .086, .132});
    gauge.drum(gold, {.32, 1.34, 0}, .022, .80, 8);
    gauge.drum(blue, {.32, .975, 0}, .105, .086, 12);
    gauge.add(Primitives::makeFrustum(12, .185, .10, .20, gold), {.32, .84, 0});
    gauge.add(Primitives::makeFrustum(12, .012, .185, .30, gold), {.32, .59, 0});
    gauge.drum(chalk, {.32, .28, 0}, .215, .06, 16);
    gauge.drum(bronze, {.32, .325, 0}, .108, .03, 16);
    for (int i = 0; i <= 8; ++i) {
        const double a = i * pi / 16.;
        gauge.mesh.append(Primitives::makeBox(i % 4 ? .048 : .09, .022, .080, gold),
                          translation({.32, 1.56, 0}) * math::rotationZ(a) * translation({-.78,0,0}));
    }
    gauge.band(bronze, {.32, 1.56, 0}, .78, .095, .064, pi, 1.5*pi, true);
    work.add(gauge.mesh, {3.15, 0, 2.65}, -pi/2);
    work.finish(w, "Plumb line");
}

void crown(WorldState &w) {
    Masonry roof;
    roof.box(chalk, {0, 5.76, 0}, {21.36, .32, 21.36});
    for (int i = 0; i < 4; ++i) {
        auto p = centres[i];
        roof.box(grey, p + Vec3d{0, 6, 0}, {9.62, .16, 9.62});
        roof.box(blue, p + Vec3d{0, 6.22, 0}, {4.42, .28, 4.42});
        roof.box(glass, p + Vec3d{0, 6.38, 0}, {4, .04, 4});
        for (double yaw : {0., pi / 2})
            for (int side : {-1, 1})
                roof.box(bronze, Wall{p, yaw}.at(0, 6.42, side * .76), {4.20, .075, .08}, yaw);
    }
    w.entities[roof.finish(w, "Four roof lights")].isCeilingShell = true;
}

} // namespace

Rooms buildFiveRooms(WorldState &w) {
    Material pane;
    pane.name = glass;
    pane.baseColor = {.84f, .92f, .96f};
    pane.gridStrength = 0;
    pane.unlit = true;
    w.addMaterial(pane);

    std::array<CellId, 5> cells;
    std::array<PortalAnchor, 5> entering, leaving;
    Rooms rooms{};
    constexpr const char *names[] = {"Armillary", "Aeolian", "Crystal", "Spiral", "Workshop"};
    for (int room = 0; room < 5; ++room) {
        auto id = cells[room] = w.addCell(names[room]);
        auto &cell = w.cells[id];
        cell.daylight = true;
        cell.sunShadowSize = 512;
        cell.ambientColor = {.58f, .68f, .77f};
        cell.fogColor = {.83f, .89f, .91f};
        cell.fogDensity = .009f;
        w.addLight({id, {0, 4.65f, 0}, {.87f, .93f, 1.f}, .54f, 11.f});
        if (room < 4) {
            const auto reveal = interior(windows[room]).at(0, 1.67, .90);
            w.addLight({id, Vec3f::fromDouble(reveal), {1.f,.79f,.54f}, .61f, 5.4f});
        } else {
            w.addLight({id, {-3, 1.71f, 3.8f}, {1.f, .82f, .54f}, .53f, 6.f});
        }
        Masonry slab(id), inside(id), outside;
        slab.box(grey, {0, -.25, 0}, {10, .50, 10});
        slab.finish(w, "Square floor");
        for (Face f : {North, East, South, West}) {
            Wall s = interior(f);
            // A enters at its east wall and leaves at its north wall.
            // Rotate both openings clockwise once for each following room.
            if (f == (room + 1) % 4) {
                entering[room] = s.build(inside, {doorway()}, false).front();
            } else if (f == room % 4) {
                leaving[room] = s.build(inside, {doorway()}, false).front();
            } else if (room == 4) {
                if (f == West) {
                    auto apertures = s.build(inside, {slot(-2.65f, 0, 2.10f, 1.23f), doorway(1.45f)}, true);
                    rooms.press = apertures[0];
                    rooms.terrace = apertures[1];
                } else {
                    rooms.feed = s.build(inside, {slot(2.35f, .18f, 3.70f, 1.32f)}, true).front();
                }
            } else {
                Wall facade{s.seam + centres[room], s.yaw + pi};
                const bool window = f == windows[room];
                std::vector<WallOpening> openings;
                if (window) openings.push_back(slot(0, .60f, 3.60f, 1.50f));
                else if (room == 0) openings.push_back(doorway(-2));
                const auto inner = s.build(inside, openings, false);
                for (auto &op : openings) op.centerX *= -1;
                const auto outer = facade.build(outside, openings, false);
                if (!inner.empty()) connect(w, 0, outer.front(), id, inner.front());
                elevation(outside, facade, room, window);
                if (openings.empty()) relief(inside, s, room);
            }
            inside.box(chalk, s.at(0, 4.31, .39), {9.40, .24, .18}, s.yaw);
            inside.box(blue, s.at(0, 4.12, .35), {9.40, .14, .10}, s.yaw);
        }
        for (auto corner : centres) {
            // The loading sill comes to within 50 cm of the SW pier.
            const bool tight = room == 4 && corner.x < 0 && corner.z > 0;
            Vec3d p = corner * (tight ? .912 : .90);
            const double width = tight ? .31 : .44;
            inside.box(grey, p + Vec3d{0, 2.06, 0}, {width, 4.12, width});
            inside.box(chalk, p + Vec3d{0, 3.89, 0}, {.61, .35, .61});
            inside.box(chalk, p + Vec3d{0, .24, 0}, {width + .13, .48, width + .13});
        }
        w.entities[inside.finish(w, "Inner reveals")].isOuterWallShell = true;
        if (room < 4) {
            if (room == 0) portico(outside);
            outside.box(chalk, centres[room] * 2 + Vec3d{0, 2.8, 0}, {.70, 5.6, .70});
            w.entities[outside.finish(w, "Outer bays")].isOuterWallShell = true;
            instrument(w, id, room);
        } else plumbLine(w, id);
        pavement(w, id, room);
        lantern(w, id);
    }
    for (int i = 0; i < 5; ++i) {
        const int j = (i + 1) % 5;
        connect(w, cells[i], leaving[i], cells[j], entering[j]);
    }
    crown(w);
    rooms.a = cells[0];
    rooms.b = cells[1];
    rooms.c = cells[2];
    rooms.d = cells[3];
    rooms.e = cells[4];
    return rooms;
}
} // namespace axiom::game::meridian
