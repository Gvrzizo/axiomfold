#include "game/levels/Solstice.h"
#include "game/levels/Heliograph.h"
#include "game/levels/Masonry.h"

namespace axiom::game::solstice {
namespace {
using namespace stone;

void loggias(WorldState &w) {
    geometry::PortalAnchor large, small;
    for (int side : {-1, 1}) {
        const bool east = side > 0;
        const double x = side * avenue;
        const double h = east ? 7.4 : 4.15;
        const double scale = east ? 1 : .5;
        Masonry walk;
        walk.box(grey, {x, -.32, foldZ / 2}, {7, .64, -foldZ});
        if (!east) {
            // A real stone saddle, below a half-sized step but high to a tiny visitor.
            walk.box(chalk, {x, .095, -5.8}, {6.98, .19, 1.4});
            walk.box(blue, {x, .182, -5.8}, {.09, .028, 1.40});
        }
        walk.rail({x + side * 3.34, 0, -6}, 12, pi / 2);
        walk.rail({x - side * 3.34, 0, -6}, 12, pi / 2);
        walk.finish(w, east ? "Sun gallery" : "Sea walk");
        Masonry paving;
        for (int i = 0; i < 8; i++) {
            for (int j = -1; j <= 1; j++)
                paving.flag(east ? sand : chalk, x + 2 * j, -.75 - 1.5 * i, 2, 1.5);
            for (int sign : {-1, 1})
                paving.flag(blue, x + 3.23 * sign, -.75 - 1.5 * i, .45, 1.5);
        }
        for (int s : {-1, 1}) {
            paving.box(blue, {x + s * 1.92, .012, -6}, {.115, .008, 12});
            paving.box(gold, {x + s * 1.78, .011, -6}, {.028, .008, 12});
        }
        paving.box(blue, {x, .014, -6}, {.09, .008, 12});
        paving.finish(w, "Processional paving", false);
        // Twin gauges at the same real height either side of the seam. The
        // lower bronze bead appears at eye height after the smaller crossing.
        Masonry gauge;
        for (double z : {-1.35, -10.2}) {
            double a = x + side * 2.47;
            gauge.box(blue, {a, .22, z}, {.44, .44, .44});
            gauge.drum(chalk, {a, .92, z}, .134, 1.04, 12);
            for (double y : {.78, 1.425})
                gauge.drum(gold, {a, y, z}, .17, .078, 16);
            gauge.add(Primitives::makeSphere(.167f, 16, 10, gold), {a, 1.585, z});
        }
        gauge.finish(w, "Gauges");
        Masonry portal;
        auto anchor = portal.arch(east ? sand : grey, {x, 0, foldZ}, 0, 7, h, 5.2 * scale, 6.2 * scale,
                                  .55 * scale, .22 * scale);
        // The backs face the open water. Deep recessed panels close them beyond
        // the clipping plane, so the far shore never looks into a one-sided void.
        Masonry backing;
        backing.box(blue, {x, h * .5, foldZ - .47}, {6.85, h, .21});
        for (int sign : {-1, 1})
            backing.box(sand, {x + sign * 3.20, h * .49, foldZ - .52}, {.60, h * .98, .55});
        backing.box(chalk, {x, h - .12, foldZ - .49}, {7.14, .25, .68});
        backing.finish(w, "Blind side of meridian", false);
        if (east)
            large = anchor;
        else
            small = anchor;
        portal.box(chalk, {x, h - .12, foldZ}, {7.35, .29, .92});
        portal.box(blue, {x, h - .37, foldZ}, {7.1, .14, .72});
        // Paired reveals and matching suspended keystones survive the change of scale.
        for (int sign : {-1, 1}) {
            const double a = x + sign * 2.94 * scale;
            portal.box(blue, {a, 1.82 * scale, foldZ + .32 * scale}, {.20 * scale, 3.64 * scale, .18 * scale});
            portal.box(gold, {a, 3.55 * scale, foldZ + .32 * scale}, {.30 * scale, .17 * scale, .25 * scale});
        }
        portal.box(gold, {x, 6.57 * scale, foldZ + .28 * scale}, {.42 * scale, .71 * scale, .24 * scale});
        portal.finish(w, east ? "Great meridian" : "Lesser meridian");

        if (east) {
            for (int bay = 0; bay < 3; bay++) {
                Masonry sideWall;
                for (int sign : {-1, 1}) {
                    const double pier = x + sign * 3.25;
                    sideWall.arch(sand, {pier, 0, -2. - 4 * bay}, pi / 2, 4, h, 3.28, 5.58, .54);
                    sideWall.box(grey, {pier, .31, -4. * bay}, {.86, .62, 1.02});
                    sideWall.box(chalk, {pier, .69, -4. * bay}, {.92, .14, 1.1});
                    sideWall.box(chalk, {pier, 3.91, -4. * bay}, {.9, .18, 1.02});
                    sideWall.box(blue, {pier, 4.05, -4. * bay}, {.8, .10, .89});
                }
                sideWall.finish(w, "East arcade");
            }
            Masonry roof;
            for (int sign : {-1, 1}) {
                roof.box(chalk, {x + sign * 3.25, 6.03, -6}, {.81, .28, 12});
                roof.box(blue, {x + sign * 3.25, 6.23, -6}, {.73, .13, 12});
            }
            // Slits between the roof beams put bands of sun on the stone floor.
            for (int i = 0; i <= 8; i++)
                roof.box(chalk, {x, 7.12, -.35 - 1.42 * i}, {7.22, .48, .93});
            w.entities[roof.finish(w, "East canopy")].isCeilingShell = true;
        } else {
            Masonry sails;
            for (int i = 0; i < 3; i++) {
                const double z = -2.2 - 3.75 * i;
                sails.box(sand, {x - 3.17, 1.85, z}, {.62, 3.7, .69});
                sails.box(chalk, {x - 3.17, 3.72, z}, {.83, .23, .88});
                sails.box(blue, {x - 3.17, 3.50, z}, {.73, .12, .78});
            }
            sails.box(chalk, {x - 3.17, 3.99, -6}, {.67, .33, 12.4});
            sails.finish(w, "West colonnade");
        }
    }
    w.addPortalPair(0, 0, large.localFrame, small.localFrame, large.halfExtents, large.localClipPolygon, .5);
}

void hall(WorldState &w) {
    Masonry terrace;
    terrace.box(grey, {0, -.32, 6.5}, {28, .64, 13});
    for (int s : {-1, 1}) {
        terrace.rail({s * 13.86, 0, 6.5}, 13, pi / 2);
        terrace.rail({s * 5.18, 0, 0}, 3.66, 0, 1.08);
    }
    terrace.finish(w, "South terrace");
    Masonry pavement;
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 12; j++)
            pavement.flag(j == 5 || j == 6 ? chalk : sand, (j - 5.5) * 28 / 12, (i + .5) * 13 / 8, 28. / 12,
                          13. / 8);
    for (int s : {-1, 1}) {
        pavement.box(blue, {2.29 * s, .012, 6.5}, {.15, .01, 13});
        pavement.box(gold, {2.13 * s, .012, 6.5}, {.036, .01, 13});
        // A continuous bronze fillet turns the corner *with* the walk. It has
        // no state or preferred direction and crosses both halves of the fold.
        const double start = s > 0 ? -pi / 2 : pi;
        pavement.band(blue, {8. * s, .014, 0}, 2.5, .09, .008, start, start + pi / 2);
        pavement.box(blue, {s * 5.16, .014, 2.5}, {5.68, .008, .09});
    }
    pavement.band(blue, {0, .018, 4.3}, 1.72, .18, .006);
    pavement.band(gold, {0, .018, 4.3}, 1.48, .038, .006);
    pavement.band(grey, {0, .018, 4.3}, 1.23, .035, .006);
    for (int i = 0; i < 24; i++) {
        double a = pi * i / 12;
        pavement.box(i % 6 ? grey : gold, {1.31 * cos(a), .024, 4.3 - 1.31 * sin(a)},
                     {i % 6 ? .15 : .49, .008, .035}, a);
    }
    pavement.finish(w, "Transit circle", false);
    Masonry low;
    low.arch(sand, {0, 0, 0}, 0, 6.8, 1.46, 1.78, 1.23, .48, .10, chalk);
    low.box(chalk, {0, 1.51, 0}, {6.94, .1, .62});
    low.box(blue, {0, 1.435, .282}, {6.84, .05, .072});
    for (int s : {-1, 1}) {
        low.box(grey, {s * 3.27, .77, 0}, {.32, 1.54, .71});
        low.box(chalk, {s * 3.27, 1.56, 0}, {.46, .14, .8});
        low.box(gold, {s * 3.115, .76, .46}, {.11, 1.43, .15});
    }
    low.box(blue, {0, 1.49, railZ}, {6.28, .103, .14});
    low.box(gold, {0, 1.53, railZ + .06}, {6.28, .033, .055});
    low.box(blue, {0, .025, railZ}, {6.28, .05, .17});
    low.finish(w, "Water gate");
    for (int s : {-1, 1}) {
        Masonry bench;
        for (double dx : {-.92, .92})
            bench.box(grey, {s * 5.1 + dx, .20, 1.08}, {.29, .4, .64});
        bench.box(blue, {s * 5.1, .395, 1.08}, {2.62, .115, .69});
        bench.box(chalk, {s * 5.1, .49, 1.08}, {2.85, .11, .77});
        bench.finish(w, "Stone seat");
    }
    Masonry nave;
    nave.arch(sand, {0, 0, 4.15}, 0, 11.9, 6.72, 9.35, 5.93, .85, .23);
    for (int s : {-1, 1}) {
        const double x = s * 5.29;
        for (double z : {4.15, 8.45, 12.69}) {
            if (z > 5) nave.box(sand, {x, 3.21, z}, {1.24, 6.42, .85});
            nave.box(grey, {x, .38, z}, {1.51, .76, 1.14});
            nave.box(chalk, {x, .79, z}, {1.58, .13, 1.24});
            nave.box(blue, {x, 1.28, z}, {1.39, .135, .96});
            nave.box(chalk, {x, 1.42, z}, {1.43, .14, 1.06});
        }
        nave.box(chalk, {x, 6.35, 8.5}, {1.5, .32, 9.45});
    }
    nave.finish(w, "Entrance vault");
    Masonry south;
    for (int i = -2; i <= 2; i++) {
        const double h = i == 0 ? 6.75 : 4.87;
        south.arch(i == 0 ? sand : grey, {i * 5.6, 0, 12.86}, pi, 5.6, h, 3.94, h - .68, .55, .17);
        south.box(chalk, {i * 5.6, h, 12.86}, {5.6, .22, .88});
    }
    south.rail({0, 0, 12.57}, 27.8, 0, 1.27);
    south.finish(w, "Southern windows");
    Masonry ceiling;
    ceiling.box(sand, {0, 6.69, 8.56}, {12.33, .44, 9.41});
    for (int i = 0; i < 5; i++)
        ceiling.box(chalk, {0, 6.31, 4.34 + 2.06 * i}, {11, .38, .42});
    w.entities[ceiling.finish(w, "Porch roof")].isCeilingShell = true;
}

void bridge(WorldState &w) {
    Masonry path;
    path.box(sand, {0, -.24, -9.5}, {2.6, .48, 19});
    for (int s : {-1, 1}) {
        path.box(grey, {s * 1.23, .175, -9.5}, {.14, .35, 19});
        path.box(chalk, {s * 1.23, .365, -9.5}, {.19, .07, 19});
        // Widen the coping near the gate so a full-height jumper returning
        // from the bridge has room to stand without balancing on a rail.
        path.box(grey, {s * .9775, .165, -2.5}, {.315, .33, 2.8});
        path.box(chalk, {s * .9775, .365, -2.5}, {.315, .07, 2.8});
    }
    path.finish(w, "Transit bridge");
    Masonry deck;
    for (int k = 0; k < 19; k++)
        deck.flag(chalk, 0, -k - .5, 2.34, 1);
    for (int s : {-1, 1}) {
        deck.box(blue, {s * .94, .011, -9.5}, {.088, .009, 19});
        deck.box(gold, {s * .84, .011, -9.5}, {.021, .009, 19});
    }
    deck.finish(w, "Bridge inlay", false);
    Masonry ring;
    ring.add(makeHeliograph(chalk, blue, gold), {0, 0, -10});
    ring.finish(w, "Heliograph");
    // The last flight bends back towards the courtyard. At half height the sill
    // should sit below the horizon and the dial should frame the southern portico.
    Masonry stair, nosings;
    stair.box(sand, {0, -.32, -20.5}, {3.2, .64, 3});
    stair.rail({1.5, 0, -20.5}, 2.9, pi / 2, .81);
    stair.rail({0, 0, -21.9}, 3, 0, .81);
    constexpr int stepCount = 18;
    constexpr double run = 4.2 / stepCount;
    constexpr double rise = .17;
    constexpr double height = stepCount * rise;
    for (int i = 0; i < stepCount; i++) {
        const double top = rise * (i + 1);
        const double x = -1.6 - run * (i + .5);
        stair.box(chalk, {x, top / 2 - .32, -20.5}, {run, top + .64, 2.99});
        // Above eye level the treads disappear. A stone band below the lip
        // keeps the individual risers legible from the lower landing.
        nosings.box(grey, {x + run / 2, top - .037, -20.5}, {.012, .028, 2.60});
        for (int s : {-1, 1}) {
            stair.box(grey, {x, top + .175, -20.5 + 1.39 * s}, {run, .352, .185});
            stair.box(blue, {x, top + .36, -20.5 + 1.39 * s}, {run, .03, .19});
        }
    }
    stair.finish(w, "Return stair");
    nosings.finish(w, "Stair reveals", false);
    Masonry terrace;
    terrace.box(sand, {-7.65, (height - .64) * .5, -19.8}, {3.7, height + .64, 5.8});
    terrace.rail({-7.65, height, -22.56}, 3.46, 0, .77);
    terrace.rail({-9.36, height, -19.8}, 5.55, pi / 2, .77);
    terrace.box(chalk, {-5.92, height + .115, -18.08}, {.24, .23, 1.90});
    terrace.box(chalk, {-7.65, height + .115, -17.02}, {3.7, .23, .24});
    Masonry tiles;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++)
            tiles.flag(chalk, -7.65 + (i - 1) * 1.2, -19.8 + (j - 1.5) * 1.42, 1.2, 1.42, height);
    tiles.finish(w, "Observatory tiles", false);
    // A pair of slim pilasters marks the landing. Keep the inward corner open
    // so that the western shoulder of the dial does not disappear behind a post.
    for (double z : {-22.23, -17.37}) {
        terrace.drum(chalk, {-9.07, (height + 5.4) / 2, z}, .23, 5.4 - height, 20);
        terrace.drum(blue, {-9.07, height + .24, z}, .32, .48, 20);
        terrace.drum(gold, {-9.07, 5.1, z}, .28, .08, 20);
        terrace.drum(chalk, {-9.07, 5.29, z}, .36, .24, 20);
    }
    terrace.arch(sand, {-9.07, 5.4, -19.80}, pi / 2, 5.4, 2.91, 4.27, 2.47, .55, .145);
    terrace.box(chalk, {-9.07, 8.35, -19.8}, {.75, .18, 5.6});
    terrace.finish(w, "High balcony");
    Masonry foundations;
    for (double x : {-10.5, 10.5}) {
        for (int i = 0; i < 3; i++)
            foundations.arch(grey, {x - std::copysign(3., x), -6, -2. - 4 * i}, pi / 2, 4, 5.46, 2.94, 4.96,
                             .68);
        foundations.box(grey, {x, -3.1, -11.65}, {6.82, 5.06, .66});
    }
    for (int i = -3; i <= 3; i++) {
        foundations.arch(grey, {i * 4., -6, .35}, 0, 4, 5.37, 2.94, 4.87, .6);
        foundations.arch(grey, {i * 4., -6, 12.65}, 0, 4, 5.37, 2.94, 4.87, .6);
    }
    for (double x : {-13.64, 13.64})
        foundations.box(grey, {x, -3.25, .42}, {.61, 5.34, 24.7});
    foundations.drum(grey, {0, -3.3, -20.55}, 1.45, 5.65);
    foundations.drum(grey, {-7.65, -3.3, -19.80}, 1.55, 5.65);
    foundations.finish(w, "Lower aqueduct", false);
}

void coast(WorldState &w) {
    Masonry water;
    water.box(sea, {0, -6.25, 0}, {152, .5, 152});
    water.finish(w, "Sound", false, true);
    Masonry cliffs;
    // Distant stacks have a low silhouette to keep the sky open around the sighting bow.
    for (const Vec3d &hill : std::vector<Vec3d>{{-27, 7, -34},
                                                {-31, 12, -33},
                                                {-35, 9, -30},
                                                {-41, 15, 7},
                                                {-42, 12, 11},
                                                {21, 8, -43},
                                                {25, 11, -47},
                                                {46, 16, -14},
                                                {48, 7, -9},
                                                {34, 9, 34},
                                                {-23, 9, 41}}) {
        cliffs.add(Primitives::makeFrustum(6, 4.9, 2.95, hill.y, shore), {hill.x, hill.y / 2 - 6, hill.z},
                   hill.z);
        cliffs.add(Primitives::makeCylinder(2.97, .26, 6, chalk), {hill.x, hill.y - 6, hill.z}, hill.z);
    }
    for (int i = 0; i < 4; i++) {
        const double x = 8. + i * 5.4;
        cliffs.arch(shore, {x, -6, -44. - i * 1.2}, .219, 5.55, 10 + .8 * i, 4, 9 + .8 * i, .98, .14);
    }
    cliffs.finish(w, "Outer islands", false, true);
}

EntityId buildShutter(WorldState &w, EntityId *pull) {
    Masonry screen;
    // Slender through-bars, two runners and a real pull. Even closed, the grille
    // lets the visitor see the low arch and the lit path through the instrument.
    for (int s : {-1, 1}) {
        // Flush full-depth runners bound both the openwork and the turning grip.
        // A visitor leaning against one can still slide the screen either way.
        screen.box(bronze, {s * .85, hubHeight, 0}, {.10, 1.09, leafDepth});
        screen.box(gold, {s * .786, hubHeight, 0}, {.028, 1.03, .18});
    }
    screen.box(bronze, {0, 1.37, 0}, {leafWidth, .11, leafDepth});
    screen.box(gold, {0, 1.30, 0}, {1.6, .03, .18});
    screen.box(bronze, {0, .14, 0}, {leafWidth, .17, leafDepth});
    screen.box(gold, {0, .24, 0}, {1.6, .03, .18});
    for (int i = -5; i <= 5; i++) {
        const double x = i * .146;
        screen.box(bronze, {x, hubHeight, 0}, {.038, 1.03, .064});
    }
    screen.band(gold, {0, hubHeight, .045}, .47, .041, .047, 0, 2 * pi, true);
    screen.band(bronze, {0, hubHeight, .056}, .373, .072, .038, 0, 2 * pi, true);
    for (int i = 0; i < 12; i++) {
        double a = i * pi / 6;
        screen.mesh.append(Primitives::makeBox(.10, .031, .037, gold),
                           translation({.414 * cos(a), hubHeight + .414 * sin(a), .066}) * math::rotationZ(a));
    }
    screen.mesh.append(Primitives::makeCylinder(.315, .1, 48, bronze),
                       translation({0, hubHeight, 0}) * math::rotationX(pi / 2));
    // One axle drives both grips. Rotate this small rigid mesh, never the grille.
    Masonry lever;
    for (int side : {-1, 1}) {
        screen.band(gold, {0, hubHeight, side * .056}, .294, .034, .024, 0, 2 * pi, true);
        lever.box(gold, {0, 0, side * .086}, {.098, .375, .039});
        for (int sign : {-1, 1})
            lever.mesh.append(Primitives::makeCylinder(.070, .058, 20, gold),
                              translation({0, sign * .183, side * .078}) * math::rotationX(pi / 2));
    }
    lever.mesh.append(Primitives::makeCylinder(.103, .214, 32, gold), math::rotationX(pi / 2));
    lever.mesh.append(Primitives::makeCylinder(.055, .22, 24, blue), math::rotationX(pi / 2));
    const auto spindle = lever.finish(w, "Turn grip", false);
    w.entities[spindle].castsSunShadow = false;
    if (pull) *pull = spindle;
    const auto id = screen.finish(w, "Sun screen");
    auto &e = w.entities[id];
    e.pose.frame = translation({-.44, 0, railZ});
    w.entities[spindle].pose.frame = e.pose.frame * translation({0, hubHeight, 0});
    e.castsSunShadow = false;
    e.grabbable = true;
    return id;
}
} // namespace

EntityId build(WorldState &w, EntityId *pull) {
    w.clear();
    w.addCell("Observatory");
    auto &courtyard = w.cells.front();
    courtyard.daylight = true;
    courtyard.sunShadowSize = 1536;
    courtyard.fogColor = {.83f, .89f, .91f};
    courtyard.fogDensity = .011f;
    courtyard.ambientColor = {.65f, .73f, .83f};
    palette(w);
    hall(w);
    loggias(w);
    bridge(w);
    coast(w);
    return buildShutter(w, pull);
}
} // namespace axiom::game::solstice
