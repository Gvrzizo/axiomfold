#include "game/levels/Harbour.h"

#include "game/levels/Masonry.h"

namespace axiom::game::meridian {
namespace {
using namespace stone;

constexpr double high = 4;
constexpr double centre = 5.5;

// Extents use wall planes or the edge of an actual walk, not trim dimensions.
// Keep the load-bearing slab separate from its bevelled paving.
void deck(WorldState &w, const char *name, double x0, double x1, double z0, double z1,
          double y = 0, double pitch = 1.8) {
    const double dx = x1 - x0, dz = z1 - z0;
    const Vec3d mid{(x1 + x0) / 2, y, (z1 + z0) / 2};
    Masonry m;
    m.box(sand, mid - Vec3d{0, .23, 0}, {dx, .46, dz});
    m.box(blue, mid - Vec3d{0, .545, 0}, {dx - .036, .17, dz - .036});
    m.finish(w, name);
    const int nx = int(std::ceil(dx / pitch)), nz = int(std::ceil(dz / pitch));
    for (int j = 0; j < nz; ++j)
        for (int i = 0; i < nx; ++i)
            m.flag((i + j) % 5 ? sand : chalk, x0 + (i + .5) * dx / nx,
                   z0 + (j + .5) * dz / nz, dx / nx, dz / nz, y);
    m.finish(w, "Limestone pavers", false);
}

// The stone coping sits on an open arcade. The balustrade is interrupted by
// low bays where one can look over the edge or move cargo out over the water.
void strand(WorldState &w, Vec3d mid, double yaw, double length, int bays) {
    Masonry m, detail;
    auto at = [&](double x, double y, double z = 0.) {
        return mid + Vec3d{x * cos(yaw) + z * sin(yaw), y, -x * sin(yaw) + z * cos(yaw)};
    };
    const double width = length / bays;
    for (int i = 0; i < bays; ++i) {
        const double x = (i + .5) * width - length / 2;
        detail.arch(grey, at(x, -6.3, -.55), yaw, width, 5.68, width - 1.08, 5.04, .81, .13);
        if (i % 3) {
            m.rail(at(x, 0), width - .16, yaw, .89);
        } else {
            m.box(chalk, at(x, .125), {width - .16, .25, .46}, yaw);
            m.box(blue, at(x, .27), {width - .35, .045, .36}, yaw);
            for (int s : {-1, 1}) {
                Vec3d p = at(x + s * (width / 2 - .24), .39);
                m.box(chalk, p, {.40, .78, .52}, yaw);
                m.box(blue, p + Vec3d{0, .4, 0}, {.42, .06, .54}, yaw);
            }
        }
    }
    m.finish(w, "Sea parapet");
    detail.finish(w, "Breakwater", false);
}

void causeway(WorldState &w) {
    // From up here one can see the crossing through the sundial, the low
    // transfer window and the first inhabited bay at once. Walking along the
    // initial bearing ends at the fork, clear of the observation pier.
    constexpr double length = 15, rise = 3.30, drift = 3.60;
    Masonry floor, finish, rails;
    floor.box(sand, {0, -.30, length / 2}, {8, .60, length});
    auto slope = Mat4d::identity();
    slope(0, 2) = drift / length;
    slope(1, 2) = rise / length;
    slope = translation({-12, 0, 24}) * slope;
    for (int j = 0; j < 10; ++j)
        for (int i = -2; i < 2; ++i)
            finish.flag(i == -2 || i == 1 ? sand : chalk, i*2.+1, j*1.5+.75, 2, 1.5);
    for (int s : {-1, 1}) {
        rails.rail({s*3.78, 0, length/2}, length, pi/2, .86);
        finish.box(blue, {2.71*s, .01, length/2}, {.17, .008, length});
        finish.box(gold, {2.57*s, .01, length/2}, {.037, .008, length});
    }
    Masonry work;
    work.mesh.append(floor.mesh, slope);
    work.finish(w, "Descent");
    work.mesh.append(finish.mesh, slope);
    work.finish(w, "Sloping flags", false);
    work.mesh.append(rails.mesh, slope);
    work.finish(w, "Ramp parapet");
    deck(w, "South head", -12.4, -4.4, 39, 44.2, rise, 2.);
    work.rail({-8.4, rise, 44}, 7.8, 0, 1.1);
    for (int s : {-1, 1}) work.rail({-8.4+s*3.78, rise, 41.5}, 5., pi/2, .86);
    work.finish(w, "Landing parapet");
    for (int i = 0; i <= 3; ++i) {
        const double h = 5.44 + rise*i/3;
        work.arch(grey, {-12 + drift*i/3, -6, 24.22 + i*4.83}, 0, 7.36, h, 4.89, h-.52, 1.);
    }
    work.box(grey, {-8.4, -1.7, 41.55}, {7.56, 8.78, 4.95});
    work.finish(w, "Arrival arcade", false);
}

void ground(WorldState &w) {
    deck(w, "South walk", -15.5, 15.5, 10, 15.5);
    deck(w, "North walk", -15.5, 15.5, -15.5, -10);
    deck(w, "West walk", -15.5, -10, -10, 10);
    deck(w, "East walk", 10, 15.5, -10, 10);
    deck(w, "Landing", -16, -8, 15.5, 24);
    causeway(w);
    deck(w, "Freight court", -25, -15.5, 9.5, 15.5);
    // The main road widens by half a metre where it meets the west quay.
    strand(w, {0, 0, -15.34}, pi, 31, 6);
    strand(w, {15.34, 0, 0}, pi/2, 30.3, 6);
    strand(w, {3.8, 0, 15.34}, 0, 22.9, 4);
    strand(w, {-15.34, 0, -9.05}, -pi/2, 11.9, 2);
    strand(w, {-8.22, 0, 19.75}, pi/2, 8.44, 2);
    strand(w, {-24.8, 0, 12.62}, -pi/2, 5.55, 1);
    strand(w, {-20.35, 0, 15.28}, 0, 8.65, 2);

    Masonry inlay;
    for (int s : {-1, 1}) {
        inlay.box(blue, {-12 + s*2.71, .009, 19.75}, {.17, .008, 8.5});
        inlay.box(gold, {-12 + s*2.57, .010, 19.75}, {.037, .008, 8.5});
    }
    // Let both courses branch into the promenade, as they do on the
    // inner walk. A circular boss here looked like a socket for the seal.
    for (int s : {-1, 1}) {
        const double x = -12 + s*3.96;
        const double start = s < 0 ? 0 : pi/2;
        const double end = s < 0 ? -22.38 : -2.60;
        for (int j : {0,1}) {
            const double radius = j ? 1.39 : 1.25;
            const double width = j ? .037 : .17;
            const auto finish = j ? gold : blue;
            inlay.band(finish, {x, .012, 15.5}, radius, width, .008, start, start+pi/2);
            inlay.box(finish, {(end+x)/2, .012, 15.5-radius}, {std::abs(end-x), .008, width});
        }
        for (int i = 0; i < 3; ++i)
            inlay.box(i == 0 ? gold : blue, {end+s*(.10+i*.14), .012, 14.17}, {.064, .008, .33});
    }
    // A strip of the interior paving turns out from beneath the arch.
    for (int side : {-1,1}) {
        const double radius = 2 + side*.95;
        for (int i = 0; i < 2; i++) {
            const auto finish = i ? blue : grey;
            const double width = i ? .042 : .20;
            const double y = i ? .016 : .012;
            inlay.band(finish, {-10.96,y,9}, radius, width, .005, pi/2, pi);
            inlay.box(finish, {-10.48,y,9-radius}, {.96,.005,width});
            inlay.box(finish, {-10.96-radius,y,10.9}, {width,.005,3.8});
        }
    }
    inlay.finish(w, "Forked inlay", false);
}

void seaCliffs(WorldState &w) {
    Masonry m;
    m.box(sea, {0, -6.25, 0}, {154, .5, 154});
    m.finish(w, "Salt water", false, true);
    const Vec3d stacks[] = {{-45, 13, -18}, {-42, 9, -22}, {-29, 10, -43}, {-26, 15, -46},
                             {-13, 7, -39}, {35, 14, -26}, {32, 10, -29}, {48, 12, 4},
                             {37, 8, 31}, {17, 9, 47}, {-14, 10, 55}, {-50, 9, 38},
                             {-56, 14, 34}, {-60, 8, 9}, {-59, 11, 15}};
    for (auto p : stacks) {
        m.add(Primitives::makeFrustum(7, 5.05, 2.7, p.y, shore), {p.x, p.y * .5 - 6, p.z}, p.x);
        m.add(Primitives::makeCylinder(2.74, .23, 7, chalk), {p.x, p.y - 6, p.z}, p.x);
    }
    for (int i = 0; i < 5; i++)
        m.arch(shore, {4.5 + i*5.4, -6, -44 - i*1.2}, .219, 5.55, 9.5 + .7*i,
               4, 8.6 + .7*i, .98, .14);
    m.finish(w, "The outer strait", false, true);
}

// The wall is half of the reveal, from the seam towards the visitor. The
// matching half in E is seen through the portal in exactly the same units.
PortalId aperture(WorldState &w, const Rooms &rooms, const geometry::PortalAnchor &inside,
                  Vec3d foot, double yaw, double span, double height, double sill,
                  double scaleToE, bool round) {
    const double unit = 1 / scaleToE, depth = .30 * unit;
    const double width = inside.halfExtents.x * 2 * unit;
    const double clear = inside.halfExtents.y * 2 * unit;
    auto at = [&](double x, double y, double z) {
        return foot + Vec3d{x*cos(yaw) + z*sin(yaw), y, z*cos(yaw) - x*sin(yaw)};
    };
    geometry::WallSpec wall;
    wall.width = span;
    wall.height = height;
    wall.thickness = depth;
    wall.wallMaterial = sand;
    wall.trimMaterial = bronze;
    WallOpening hole;
    hole.bottomY = sill;
    hole.width = width;
    hole.height = clear;
    hole.trimWidth = (round ? .18 : .16) * unit;
    hole.trimDepth = (round ? .065 : .045) * unit;
    if (round) {
        hole.shape = geometry::OpeningShape::RoundArch;
        hole.archSegments = 20;
    }
    wall.openings.push_back(hole);
    const auto result = ArchBuilder::buildWall(wall);
    Masonry masonry;
    masonry.add(result.mesh, at(0, 0, depth / 2), yaw);
    if (round) {
        masonry.box(chalk, at(0, clear + .16, .36), {.36, .41, .17}, yaw);
        for (int s : {-1, 1}) {
            masonry.box(chalk, at(s * 1.59, 2.18, .38), {.32, .16, .22}, yaw);
            masonry.box(grey, at(s * 1.59, .19, .39), {.32, .38, .19}, yaw);
        }
    } else {
        masonry.box(gold, at(0, clear + sill + .08 * unit, .355 * unit),
                    {width + .24 * unit, .045 * unit, .022 * unit}, yaw);
        // Scaled rivet spacing and the same bronze end stops are visible
        // from the outside as well as from the sorting room.
        for (int s : {-1, 1})
            for (int i = 1; i <= 4; ++i)
                masonry.box(gold, at(s * (width/2 + .079*unit), sill + clear*i/5, .351*unit),
                            {.06*unit, .06*unit, .016*unit}, yaw);
    }
    masonry.finish(w, round ? "Quay passage" : "Bronze jambs");
    const auto &a = result.portalAnchors.front();
    return w.addPortalPair(0, rooms.e, translation(foot) * rotationY(yaw) * a.localFrame, inside.localFrame,
                           a.halfExtents, a.localClipPolygon, scaleToE).first;
}

void workshop(WorldState &w, Harbour &harbour, const Rooms &rooms) {
    harbour.feed = aperture(w, rooms, rooms.feed, {-20, 0, 9.5}, 0, 9, 3.37, .18, 1, false);
    harbour.terrace = aperture(w, rooms, rooms.terrace, {-17, high, .25}, -pi/2, 4.60, 4.42, 0, 1, true);
    harbour.press = aperture(w, rooms, rooms.press, {-17, high, centre}, -pi/2, 5.90, 4.42, 0, .5, false);
    deck(w, "Upper quay", -27, -17, -2.5, 9.5, high, 1.5);

    Masonry base;
    base.box(grey, {-25.75, -1.32, 9.65}, {2.50, 9.38, .30});
    base.box(grey, {-20, -3.3, 9.19}, {9, 5.45, .56});
    base.box(grey, {-15.84, -1.25, 3.5}, {.68, 9.67, 12.0});
    base.box(sand, {-26.55, -1.27, 3.5}, {.9, 9.74, 12.0});
    base.box(grey, {-21.25, -1.3, -2.15}, {10.2, 9.7, .7});
    base.box(blue, {-16.22, 3.69, 3.5}, {1.56, .62, 12});
    base.box(grey, {-15.76, 6.21, 3.5}, {.52, 4.42, 12});
    for (double z : {-2.3, 8.98}) {
        base.box(sand, {-16.75, 6.21, z}, {2.45, 4.42, z < 0 ? .51 : 1.06});
        base.box(chalk, {-17.96, 6.21, z}, {.23, 4.42, .45});
    }
    base.box(blue, {-16.79, 8.5, 3.5}, {2.85, .16, 12.3});
    base.box(chalk, {-16.79, 8.74, 3.5}, {3.06, .32, 12.54});
    base.box(bronze, {-16.79, 8.94, 3.5}, {2.64, .10, 12.26});
    base.finish(w, "Quay buttress");

    Masonry relief;
    for (double x : {-24.37, -22.38, -17.62, -15.64}) {
        relief.box(chalk, {x, 1.66, 9.86}, {.38, 3.32, .42});
        relief.box(grey, {x, .24, 9.89}, {.60, .48, .59});
        relief.box(chalk, {x, 3.0, 9.88}, {.62, .25, .67});
        relief.box(blue, {x, 2.82, 9.88}, {.45, .11, .51});
    }
    relief.box(chalk, {-20, 3.29, 9.9}, {9.5, .32, .79});
    relief.box(blue, {-20, 3.53, 9.9}, {9.5, .16, .82});
    relief.box(sand, {-20, 3.80, 9.69}, {9.5, .38, .46});
    // A split sun repeated on the far wall helps locate the sorting room
    // without spelling out a route or attaching a marker to an item.
    for (double z : {-.7, 2.55, 5.80, 9.05}) {
        relief.box(sand, {-15.33, 4.08, z}, {.49, 8.16, .49});
        relief.box(chalk, {-15.33, 7.81, z}, {.68, .61, .82});
        relief.box(chalk, {-15.33, .35, z}, {.72, .70, .84});
        relief.box(blue, {-15.33, 3.66, z}, {.64, .19, .62});
    }
    relief.box(chalk, {-15.33, 3.36, 3.5}, {.60, .25, 12});
    relief.box(sand, {-17.65, 6.2, 2.55}, {.25, 4.4, .43});
    relief.staff({-17.95, high, 2.55});
    // The stair tower is also seen almost end-on from the lookout.
    relief.box(blue, {-16.75, 6.10, 9.53}, {1.70, 3.24, .09});
    relief.box(chalk, {-16.75, 4.41, 9.53}, {1.96, .17, .29});
    for (int j = -2; j <= 2; ++j)
        relief.box(j == 0 ? gold : bronze, {-16.75 + j*.295, 6.10, 9.64},
                   {.095, 2.85 - std::abs(j)*.68, .19});
    relief.box(chalk, {-17.73, 8.23, 3.48}, {.38, .36, 12.18});
    relief.finish(w, "Quay pilasters");

    Masonry detail;
    for (int i = 0; i < 3; i++) {
        const double z = .925 + 3.25*i;
        detail.box(blue, {-15.49, 5.96, z}, {.07, 3.18, 1.84});
        for (int j = -2; j <= 2; ++j)
            detail.box(bronze, {-15.35, 5.93, z+j*.37}, {.24, 3.20, .08});
        detail.box(chalk, {-15.39, 4.24, z}, {.28, .20, 2.03});
    }
    for (int end : {-1, 1}) {
        const double x = -20 + end * 3.36;
        detail.box(blue, {x, 1.62, 9.82}, {1.26, 2.12, .06});
        for (int i = -1; i <= 1; i++)
            detail.box(gold, {x + i*.24, 1.66, 9.86}, {.045, 1.66-.57*std::abs(i), .04});
    }
    const Vec3d sundial{-20, 2.36, 9.86};
    detail.band(bronze, sundial, .48, .113, .081, .32, 5.75, true);
    detail.band(gold, sundial, .34, .043, .092, 0, 2*pi, true);
    detail.mesh.append(Primitives::makeBox(.104, 1.01, .10, gold),
                       translation(sundial) * math::rotationZ(-.67));
    detail.finish(w, "Sun castings", false);

    Masonry rail;
    rail.rail({-22.35, high, -2.28}, 8.88, 0, 1);
    rail.rail({-22.35, high, 9.31}, 8.88, 0, 1);
    rail.rail({-26.82, high, .54}, 5.37, pi/2, 1);
    rail.rail({-26.82, high, 8.45}, 1.46, pi/2, 1);
    rail.finish(w, "Quay balustrade");

    Masonry bench;
    bench.box(blue, {-20, .16, 11.70}, {2.02, .32, .52});
    bench.box(grey, {-20, .065, 11.70}, {2.28, .13, .71});
    bench.box(sand, {-20, .393, 11.70}, {2.17, .146, .63});
    for (int i : {-1, 1})
        bench.box(gold, {-20 + .81*i, .30, 11.70}, {.084, .30, .66});
    // A low loading shelf extends to the sill. Pushing down onto the
    // bench can now slide the beam into the store instead of wedging it
    // under the window. The surface has no guide rails or centring force.
    bench.box(grey, {-20, .105, 10.51}, {3.62, .21, 1.4});
    for (int i = -2; i <= 2; ++i)
        bench.box(bronze, {-20 + .72*i, .208, 10.51}, {.055, .013, 1.4});
    bench.finish(w, "Beam trestle");
}

void narrows(WorldState &w) {
    // A roof well before the drop denies the full-height running jump. Its
    // soffit is still higher than a full body standing on a doubled beam.
    constexpr double soffit = high + 1.94;
    constexpr double a = -33.5, b = -23.9, mid = (a + b) / 2;
    // A beam pushed as far as the stone reveal has ~20 cm left on
    // the near bank. The bearing comes from the geometry, not a snap.
    constexpr double gate = -32.65;
    deck(w, "Far landing", a, -31, 3.5, 7.5, high, 1.25);
    Masonry roof;
    roof.box(chalk, {mid, soffit + .19, centre}, {b-a, .38, 4.42});
    roof.box(blue, {mid, soffit + .45, centre}, {b-a+.15, .16, 4.64});
    roof.box(sand, {mid, soffit + .62, centre}, {b-a+.38, .18, 4.84});
    roof.arch(sand, {gate, high, centre}, pi/2, 4.15, 1.94, 1.36, 1.20, 1.2, .11, bronze);
    roof.finish(w, "Needle gate");

    for (int side : {-1, 1}) {
        Masonry wall;
        const double z = centre + side*1.94;
        // Narrow openings actually admit sun and a view into the gulf, but
        // give no horizontal foothold around the arch.
        for (int j = 0; j <= 6; ++j) {
            const double x = a + .2 + j*(b-a-.4)/6;
            wall.box(chalk, {x, high+.99, z}, {.35, 1.28, .28});
            wall.box(grey, {x, high+.41, z}, {.49, .14, .32});
            wall.box(grey, {x, soffit-.36, z}, {.50, .16, .34});
        }
        wall.box(sand, {mid, high+.19, z}, {b-a, .38, .26});
        wall.box(blue, {mid, high+1.77, z}, {b-a, .34, .30});
        wall.box(gold, {mid, high+1.72, z}, {b-a, .035, .31});
        for (int j = 0; j < 6; ++j) {
            const double x = a + .2 + (j+.5)*(b-a-.4)/6;
            for (int k = -2; k <= 2; k++)
                wall.box(bronze, {x+.206*k, high+.99, z}, {.043, 1.22, .044});
        }
        wall.box(blue, {-29, high-.14, z}, {4, .28, .30});
        wall.finish(w, "Light slots");
    }
    Masonry details;
    details.box(grey, {-32.42, -1.27, centre}, {1.76, 9.34, 3.89});
    for (int side : {-1, 1}) {
        const double z = centre + side * 1.84;
        details.arch(grey, {-29, -6.1, z}, 0, 4.40, 9.83, 3.88, 9.43, .30);
    }
    for (double x : {-31.10, -26.90}) {
        details.box(blue, {x, high+.01, centre}, {.20, .01, 3.6});
        details.box(gold, {x, high+.018, centre}, {.06, .012, 3.6});
    }
    for (double z : {3.88, 7.12})
        details.box(blue, {mid, soffit-.013, z}, {b-a, .024, .17});
    // Countable masonry joints and copper concentric arcs give the player
    // something to judge overhead clearance against, even at arm's length.
    for (int j = 0; j < 6; ++j) {
        const double x = a + .2 + (j+.5)*(b-a-.4)/6;
        details.box(grey, {x, soffit - .003, centre}, {.036, .012, 3.1});
    }
    Masonry arch;
    for (int i = 0; i < 2; ++i)
        arch.band(i ? gold : chalk, {0, .52, 0}, 1.013 + .10*i, i ? .035 : .16,
                  .025, 0, pi, true);
    for (int i = -5; i <= 5; ++i)
        arch.mesh.append(Primitives::makeBox(.044, .22, .022, bronze),
                         translation({0,.52,.017}) * math::rotationZ(.275*i) * translation({0,1.01,0}));
    for (int s : {-1, 1}) {
        arch.box(chalk, {s*1.013,.26,0}, {.16,.52,.025});
        arch.box(gold, {s*1.113,.26,0}, {.035,.52,.025});
    }
    details.add(arch.mesh, {gate+.61, high, centre}, pi/2);
    details.finish(w, "Rift tracery", false);
    w.addLight({0, {-28.8f, 5.48f, 5.5f}, {.76f, .85f, .97f}, .65f, 5.3f});
    w.addLight({0, {-32.18f, 4.89f, 5.5f}, {1.f, .85f, .57f}, .36f, 2.8f});
}

EntityId beam(WorldState &w) {
    // A true 2.60 x .09 x .76 bounding box. The single ivory rosette and
    // twin gold bands make its ends distinguishable even through two windows.
    Masonry m;
    m.box(bronze, {}, {2.58, .081, .75});
    m.box(blue, {0, .036, 0}, {2.37, .012, .56});
    m.box(chalk, {0, .037, 0}, {1.47, .012, .42});
    for (double z : {-.323, .323})
        m.box(gold, {0, .038, z}, {2.02, .011, .037});
    for (int i = -3; i <= 3; ++i) {
        m.box(sand, {i*.191, .044, 0}, {.011, .002, .41});
        m.box(gold, {i*.191, .032, -.255}, {.043, .025, i ? .042 : .086});
    }
    for (double x : {-1.18, 1.03, 1.18})
        m.box(gold, {x, 0, 0}, {.078, .09, .76});
    m.drum(chalk, {-.95, .039, 0}, .15, .009, 24);
    m.drum(bronze, {-.95, .043, 0}, .09, .004, 20);
    for (int side : {-1, 1}) {
        m.box(side > 0 ? gold : chalk, {1.292*side, 0, 0}, {.012, .089, .749});
        m.box(bronze, {1.297*side, 0, .2}, {.006, .065, .071});
    }
    auto id = m.finish(w, "Tide rule");
    auto &item = w.entities[id];
    item.pose.frame = translation({-20, .511, 11.7});
    item.castsSunShadow = false;
    item.grabbable = true;
    return id;
}

EntityId seal(WorldState &w) {
    Masonry m;
    m.box(grey, {-5, .23, 12.15}, {.68, .46, .63});
    m.box(sand, {-5, .52, 12.15}, {.79, .12, .74});
    m.box(blue, {-5, .071, 12.15}, {.78, .142, .74});
    m.finish(w, "Instrument bench");
    m.box(bronze, {}, {.44, .38, .44});
    for (int s : {-1, 1}) {
        m.box(gold, {0, .183*s, 0}, {.46, .057, .46});
        // Flush runners bear a load clear of the inset medallion when
        // the seal is slid out from under it.
        for (int side : {-1,1}) {
            m.box(gold, {.218*side,.220*s,0}, {.024,.020,.46});
            m.box(gold, {0,.220*s,.218*side}, {.412,.020,.024});
        }
    }
    m.drum(chalk, {0, .215, 0}, .151, .022, 16);
    m.drum(blue, {0, .224, 0}, .103, .012, 16);
    m.box(blue, {0, -.219, 0}, {.40, .022, .40});
    // Four silhouettes, as on the outside of the observatory. Carry
    // this seal once around the rooms and a different face comes back.
    Masonry mark;
    mark.band(chalk, {0,0,0}, .123, .033, .016, 0, pi, true);
    for (int s : {-1,1}) mark.box(chalk, {s*.123,-.064,0}, {.033,.128,.016});
    m.add(mark.mesh, {0,0,.222});
    for (int i = -1; i <= 1; ++i) {
        const double h = .216+.064*i;
        m.box(chalk, {-.222,h/2-.13,i*.099}, {.016,h,.042});
        m.box(chalk, {.222,i*.092,0}, {.016,.039,.201-.071*i});
    }
    for (int s : {-1,1}) {
        const auto strut = Primitives::makeBox(.037,.274,.016,chalk);
        m.mesh.append(strut, translation({s*.067,.004,-.222}) * math::rotationZ(s*.51));
    }
    m.box(chalk, {0,-.113,-.222}, {.293,.033,.015});
    auto id = m.finish(w, "Ivory seal");
    auto &item = w.entities[id];
    item.pose.frame = translation({-5, .81, 12.15});
    item.castsSunShadow = false;
    item.grabbable = true;
    return id;
}
} // namespace

Harbour buildHarbour(WorldState &w, const Rooms &rooms) {
    Harbour h{};
    seaCliffs(w);
    ground(w);
    workshop(w, h, rooms);
    narrows(w);
    h.beam = beam(w);
    h.seal = seal(w);
    return h;
}

} // namespace axiom::game::meridian
