#include "game/levels/Observatory.h"

#include "game/levels/Heliograph.h"
#include "game/levels/Masonry.h"

namespace axiom::game::meridian {
namespace {
using namespace stone;

constexpr double deck = 5.68;
constexpr double axis = 20;
constexpr double start = -33.5;
constexpr double dial = -27;
constexpr double bend = -25.2;
constexpr double foot = -22.55;
constexpr int steps = 20;
constexpr double run = .18;
constexpr double rise = .18;
constexpr double landing = foot + steps * run;
constexpr double top = deck + steps * rise;
constexpr double entryAxis = 17.25;
constexpr double exitAxis = 19.55;
constexpr double rim = 2.5;
constexpr Vec3d centre{-17.25, top, 19.40};

// Keep the joints across the path parallel: one shear in plan moves each
// full tread, side wall and inlay by the same amount at their common edge.
void skewPath(Masonry &work, double from, double to, double z0, double z1) {
    auto skew = Mat4d::identity();
    skew(2, 0) = (z1 - z0) / (to - from);
    skew(2, 3) = z0 - axis - from * skew(2, 0);
    MeshData geometry;
    geometry.append(work.mesh, skew);
    work.mesh = std::move(geometry);
}

void transit(WorldState &w) {
    Masonry instrument;
    // The instrument already has 16 degrees of yaw. The extra turn opens its
    // face towards the south approach without losing the view along the bridge.
    instrument.add(makeHeliograph(chalk, blue, gold), {dial, deck, axis}, math::degToRad(66));
    instrument.finish(w, "Heliograph");

    Masonry bridge, paving;
    auto path = [&](double from, double to, double next, int count) {
        const double mid = (from + to) / 2;
        const double length = to - from;
        Masonry span, tiles;
        span.box(sand, {mid, deck - .24, axis}, {length, .48, 2.60});
        for (int s : {-1, 1}) {
            span.box(grey, {mid, deck + .145, axis + s * 1.20}, {length, .29, .18});
            span.box(chalk, {mid, deck + .32, axis + s * 1.20}, {length, .07, .22});
            tiles.box(blue, {mid, deck + .011, axis + s * .97}, {length, .009, .065});
            tiles.box(gold, {mid, deck + .011, axis + s * .89}, {length, .009, .024});
        }
        for (int i = 0; i < count; ++i)
            tiles.flag(chalk, from + (i + .5) * length / count, axis, length / count, 2.24, deck);
        if (next != axis) {
            skewPath(span, from, to, axis, next);
            skewPath(tiles, from, to, axis, next);
        }
        bridge.add(span.mesh, {});
        paving.add(tiles.mesh, {});
    };
    path(start, bend, axis, 8);
    path(bend, foot, entryAxis, 3);
    // The same two eye heights appear on the forked pier beside the road.
    bridge.staff({bend, deck, axis + 1.2});
    bridge.finish(w, "Transit span");
    w.entities[paving.finish(w, "Transit paving", false)].castsSunShadow = false;
}

void flight(WorldState &w) {
    Masonry stair, trim;
    // Keep each tread horizontal. The stringers follow the rise, then the
    // entire flight turns towards the landing with a second shear in plan.
    for (int i = 0; i < steps; ++i) {
        const double x = foot + i * run;
        const double y = deck + (i + 1) * rise;
        stair.box(chalk, {x + run / 2, y - rise, axis-.17}, {run, 2 * rise, 1.98});
        trim.box(grey, {x, y - .038, axis-.16}, {.012, .030, 1.88});
    }
    auto slope = Mat4d::identity();
    slope(1, 0) = rise / run;
    auto incline = [&](const char *finish, double y, double z, double h, double width, double flat = 0.) {
        const auto end = landing - flat;
        const auto height = top - flat * rise / run;
        const auto p = Vec3d{(foot + end) / 2, (deck + height) / 2 + y, axis + z};
        stair.mesh.append(Primitives::makeBox(end - foot, h, width, finish), translation(p) * slope);
        if (flat > 0)
            stair.box(finish, {end + flat/2, height + y, axis + z}, {flat, h, width});
    };
    incline(sand, -.24, 0, .48, 2.55);
    // Leave 28 cm of the inclined stone bed exposed beside the treads.
    // A very small visitor can follow this brass-edged gutter uphill.
    for (double z : {.85, 1.07})
        trim.mesh.append(Primitives::makeBox(steps*run, .008, .032, bronze),
                         translation({(foot+landing)/2, (deck+top)/2+.003, axis+z}) * slope);
    incline(blue, -.485, 0, .027, 1.75);
    incline(sand, -.501, 0, .047, 1.44);
    for (int side : {-1, 1}) {
        // Level the last handspan over the top tread. A stringer that
        // continues rising here cuts across the bridge on looking back.
        incline(grey, .07, side * 1.20, .66, .18, .20);
        incline(chalk, .435, side * 1.20, .07, .22, .20);
        incline(blue, -.35, side * 1.25, .11, .13);
        incline(chalk, -.49, side * .99, .18, .27);
    }
    skewPath(stair, foot, landing, entryAxis, exitAxis);
    skewPath(trim, foot, landing, entryAxis, exitAxis);
    stair.finish(w, "East stair");
    w.entities[trim.finish(w, "Riser insets", false)].castsSunShadow = false;
}

Vec3d polar(double angle, double r, double y) {
    return centre + Vec3d{r * cos(angle), y, -r * sin(angle)};
}

void lookout(WorldState &w) {
    Masonry balcony, inlay;
    // Cut the platform along its diameter so it can meet the stair squarely.
    // The rectangular rear portion closes the cut face of the half drum.
    const double apron = centre.x - landing;
    balcony.add(geometry::clipMesh(Primitives::makeCylinder(rim, .42, 72, chalk), {1, 0, 0, 0}),
                centre + Vec3d{0, -.21, 0});
    balcony.box(chalk, centre + Vec3d{-apron / 2, -.21, 0}, {apron, .42, rim * 2});
    // Leave a view back through the rail for a half-height visitor. The
    // continuous cap still stands higher than one half-scale step.
    for (int side : {-1, 1}) {
        const double z = centre.z + side * (rim - .105);
        const double end = exitAxis + side * 1.20;
        const double length = std::abs(z - end);
        const double x = landing + .067;
        balcony.box(grey, {x, top + .020, (z+end)/2}, {.12,.04,length});
        balcony.box(bronze, {x, top + .227, (z+end)/2}, {.084,.036,length});
        balcony.box(grey, {landing + apron/2, top + .022,z}, {apron,.044,.12});
        balcony.box(bronze, {landing + apron/2,top + .228,z}, {apron,.04,.084});
        for (int i = 0; i <= 5; ++i) {
            const bool post = i == 0 || i == 5;
            const double w = post ? .112 : .036;
            auto pier = [&](double px, double pz) {
                balcony.box(post ? grey : blue, {px,top+.122,pz}, {w,.183,w});
                if (post) balcony.box(chalk, {px,top+.254,pz}, {.14,.048,.14});
            };
            pier(x, end + side * length * i/5);
            if (i) pier(x + (centre.x - x - .074) * i/5,z);
        }
    }
    // A single shallow course lifts a half-size visitor above the coping
    // without requiring a jump. Open most of the north-east quadrant to
    // the four skylights, but catch a straight walk off the stair.
    constexpr double riseToRim = .12;
    const Vec3d lip = centre + Vec3d{0, riseToRim, 0};
    balcony.band(sand, centre + Vec3d{0, riseToRim/2, 0}, 1.825, 1.35, riseToRim, -pi/2, pi/2);
    for (int s : {-1, 1})
        balcony.box(sand, centre + Vec3d{-.009, riseToRim/2, s*1.825}, {.018, riseToRim, 1.35});
    auto parapet = [&](double from, double to) {
        balcony.band(grey, lip + Vec3d{0, .094, 0}, rim - .105, .20, .188, from, to);
        balcony.band(chalk, lip + Vec3d{0, .217, 0}, rim - .105, .23, .06, from, to);
    };
    constexpr double first = .125, last = 1.43;
    parapet(-pi / 2, first);
    parapet(last, pi / 2);
    for (double a : {first, last}) {
        const Vec3d p = polar(a, rim - .115, riseToRim);
        balcony.drum(grey, p + Vec3d{0, .107, 0}, .141, .214, 16);
        balcony.drum(blue, p + Vec3d{0, .219, 0}, .15, .032, 16);
        balcony.drum(chalk, p + Vec3d{0, .261, 0}, .16, .06, 16);
    }
    balcony.finish(w, "Roof lookout");

    // Echo the divisions on the limb in the paving at the outer edge only.
    inlay.band(blue, lip + Vec3d{0, .005, 0}, 2.13, .12, .01, -pi / 2, pi / 2);
    inlay.band(gold, lip + Vec3d{0, .005, 0}, 2.02, .028, .01, -pi / 2, pi / 2);
    for (int i = -11; i <= 11; ++i) {
        const double a = i * pi / 24;
        const double length = i % 4 ? .11 : .31;
        inlay.box(i % 4 ? grey : blue, polar(a, 2.00 - length / 2, riseToRim + .005), {length, .01, .039}, a);
    }
    // A brass compass set into the upper landing.
    inlay.band(blue, centre + Vec3d{0, .005, 0}, .92, .059, .010);
    inlay.band(gold, centre + Vec3d{0, .005, 0}, .81, .026, .010, pi/2, 2.32*pi);
    for (int i = 0; i < 8; ++i) {
        double a = i*pi/4;
        auto spoke = Primitives::makeBox(.33, .008, .17, i%2 ? grey : bronze);
        for (auto &v : spoke.vertices) if (v.position.x>0) v.position.z *= .05;
        inlay.add(spoke, polar(a,.28,.005),a);
    }
    for (int i = 0; i < 16; i++) {
        double a = pi * i / 8;
        inlay.box(i % 4 ? grey : gold, polar(a, .60, .005), {i % 4 ? .067 : .30, .01, .041}, a);
    }
    w.entities[inlay.finish(w, "Limb divisions", false)].castsSunShadow = false;
}

void piers(WorldState &w) {
    Masonry supports;
    // Seat the west arch between the glass court's last pier and the dial.
    supports.arch(grey, {-31.11, -6.2, axis}, 0, 9.22, 11.43, 7.12, 10.72, .96, .17);
    supports.box(blue, {-31.11, deck - .63, axis}, {8.25, .21, 1.72});
    supports.box(chalk, {-31.11, deck - .55, axis}, {8.25, .16, 2.21});
    // The reused dial's saddle ends 6.1 m below the bridge, now above water.
    supports.add(Primitives::makeFrustum(16, 1.63, 1.28, 5.97, grey), {dial, -3.25, axis});
    supports.drum(blue, {dial, -.40, axis}, 1.39, .32, 24);
    supports.drum(chalk, {dial, -.17, axis}, 1.44, .14, 24);

    // Moving the fork west clears the view to the workshop from the road.
    // The arms bear the dogleg and the lookout on horizontal seats.
    auto at = [](double y) { return Vec3d{centre.x, y, centre.z}; };
    const Vec3d root{-19., 0, centre.z};
    supports.add(Primitives::makeFrustum(16, 1.34, .91, 8.11, grey), root + Vec3d{0, -2.165, 0});
    supports.drum(blue, root + Vec3d{0, 1.88, 0}, 1.03, .32, 24);
    supports.drum(chalk, root + Vec3d{0, 2.10, 0}, 1.10, .16, 24);
    auto strut = [&](Vec3d seat, double r) {
        const Vec3d fork = root + Vec3d{0, 2.15, 0};
        const Vec3d d = seat - fork;
        auto lean = Mat4d::identity();
        lean(0, 1) = d.x / d.y;
        lean(2, 1) = d.z / d.y;
        auto section = Primitives::makeFrustum(16, r, r * .89, d.y, sand);
        supports.mesh.append(section, translation((fork + seat) / 2) * lean);
        supports.drum(chalk, seat, r * 1.14, .24, 24);
    };
    const Vec3d joint{foot - .18, 4.89, entryAxis + .39};
    strut(joint, .63);
    supports.drum(blue, joint + Vec3d{0, .16, 0}, .79, .12, 24);
    supports.drum(chalk, joint + Vec3d{0, .275, 0}, .89, .13, 24);
    strut(at(6.48), .84);
    supports.drum(blue, at(6.71), 1.02, .25, 24);
    supports.add(Primitives::makeFrustum(24, 1.02, 1.55, 1.62, sand), at(7.64));
    supports.drum(blue, at(8.50), 1.55, .18, 32);
    supports.drum(chalk, at(8.71), 1.68, .30, 48);
    for (double y : {.78, 1.56}) {
        supports.drum(blue, root + Vec3d{0, y, 0}, 1.05, .113, 24);
        supports.drum(gold, root + Vec3d{0, y, 0}, 1.06, .04, 24);
    }
    supports.finish(w, "Meridian piers");
}
} // namespace

void buildObservatory(WorldState &w) {
    transit(w);
    flight(w);
    lookout(w);
    piers(w);
}
} // namespace axiom::game::meridian
