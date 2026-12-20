#include "game/levels/Parallax.h"

#include "game/levels/Masonry.h"

#include <cmath>
#include <utility>
#include <vector>

namespace axiom::game::meridian {
namespace {
using namespace stone;

// Looking towards +Z from the low arch's court. The middle screen is at d=0.
// The upper walk turns east at d=10 and joins the foot of the sundial.
Vec3d at(double x, double y, double d) {
    return {-39 + x, 4 + y, 10 + d};
}

constexpr double upper = 1.68;
constexpr double lane = 3.78;
constexpr double fork = 1.36;
constexpr double nose = 7.20;
constexpr double lip = 1.16;
constexpr double breakAt = 3.35;
constexpr double deck = 8.70;
constexpr double glassDepth = -3;
constexpr auto quartz = "smoked quartz";

EntityId surveyGlass(WorldState &w) {
    Material pigment;
    pigment.name = quartz;
    pigment.baseColor = {.055f, .135f, .165f};
    pigment.gridStrength = 0;
    pigment.specularStrength = .03f;
    pigment.surveyGlass = true;
    w.addMaterial(pigment);

    // Keep the bounds centred on the grip's local origin. The two faces sit
    // just inside the brass bezel. From the floor the aperture spans .49..1.09 m.
    Masonry frame;
    frame.box(quartz, {0, .19, 0}, {1.48, .60, .12});
    frame.box(blue, {0, -.355, 0}, {1.34, .36, .26});
    frame.box(chalk, {0, -.545, 0}, {1.67, .11, .32});
    frame.box(gold, {0, -.49, 0}, {1.54, .032, .30});
    frame.box(bronze, {0, .53, 0}, {1.63, .082, .21});
    frame.box(chalk, {0, .572, 0}, {1.71, .025, .23});
    frame.box(bronze, {0, -.16, 0}, {1.78, .10, .32});
    // Etch both edges of the measuring rule, clear of the projected image.
    for (int i = -12; i <= 12; ++i) {
        const double h = i % 3 ? .021 : .042;
        frame.box(i % 3 ? chalk : gold, {.057*i, .518+h/2, 0}, {.012,h,.236});
    }
    for (int side : {-1, 1}) {
        frame.box(chalk, {.788 * side, .216, 0}, {.096, .674, .23});
        frame.box(gold, {.752 * side, .19, 0}, {.032, .575, .31});
        frame.drum(bronze, {.849 * side,.204,0}, .053, .708, 12);
        frame.drum(gold, {.849 * side,.577,0}, .063, .046, 12);
        // The inner bevel projects past the lintel. Avoid coplanar gold
        // and stone undersides when the instrument fills the whole view.
        frame.box(gold, {0, .19 + side * .304, 0}, {1.54, .034, .312});
        frame.box(chalk, {.683 * side, -.35, 0}, {.14, .29, .272});
        frame.box(bronze, {.585 * side, -.35, 0}, {.052, .30, .29});
        for (int cap : {-1, 1}) {
            const Vec3d p{.816 * side, .19, cap * .135};
            frame.mesh.append(Primitives::makeCylinder(.064f, .042f, 16, gold),
                              translation(p) * math::rotationX(pi / 2));
            frame.mesh.append(Primitives::makeCylinder(.044f, .023f, 16, bronze),
                              translation(p + Vec3d{0,0,cap*.02}) * math::rotationX(pi / 2));
        }
        // A cast sun on each side of the plinth.
        const Vec3d center{0, -.463, .135 * side};
        frame.band(gold, center, .205, .028, .020, 0, pi, true);
        frame.band(bronze, center, .158, .041, .014, 0, pi, true);
        for (int i = -3; i <= 3; ++i) {
            const double a = i * .37;
            frame.mesh.append(Primitives::makeBox(.021, .071, .023, gold),
                              translation(center) * math::rotationZ(a) * translation({0, .254, 0}));
        }
    }
    auto id = frame.finish(w, "Survey glass");
    auto &item = w.entities[id];
    // Show a little of the pane from the low passage. Keep the centre
    // of the glass on the optical axis for a straight-on comparison.
    item.pose.frame = translation(at(0, .60, glassDepth)) * rotationY(-.28);
    item.grabbable = true;
    item.castsSunShadow = false;
    return id;
}

void courtyard(WorldState &w) {
    Masonry stonework, paving;
    stonework.box(grey, at(0, -.23, (fork - 8) / 2), {11, .46, fork + 8});
    stonework.rail(at(0, 0, -7.86), 10.97, 0, .93);
    stonework.rail(at(-5.36, 0, (fork - 8) / 2), 8 + fork, pi / 2, .93);
    // On the east, leave the width of the approach free for the low arch.
    stonework.rail(at(5.36, 0, -7.54), .90, pi / 2, .93);
    stonework.rail(at(5.36, 0, (fork - 1.90) / 2), fork + 1.90, pi / 2, .93);
    // Both archways open onto the crosswalk between routes, never straight
    // over an unguarded edge. Leave all three inclined decks unobstructed.
    for (int side : {-1, 1}) {
        stonework.box(chalk, at(side * lane / 2, .29, fork - .085), {lane - 1.25, .58, .17});
        paving.box(blue, at(side * lane / 2, .46, fork - .085), {lane - 1.27, .070, .20});
    }
    stonework.finish(w, "Glass court");

    for (int i = -5; i <= 5; ++i)
        for (int j = 0; j < 8; ++j) paving.flag(std::abs(i) == 5 ? grey : chalk, -39 + i, 2.5 + j, 1, 1, 4);
    for (int i = -5; i <= 5; ++i) paving.flag(sand, -39 + i, 10 + fork / 2, 1, fork, 4);
    for (int side : {-1, 1}) {
        paving.box(blue, at(0, .013, glassDepth + side * .67), {10, .009, .12});
        paving.box(gold, at(0, .014, glassDepth + side * .56), {10, .009, .035});
    }
    paving.band(blue, at(0, .015, glassDepth), 1.28, .090, .012);
    paving.band(gold, at(0, .016, glassDepth), 1.15, .035, .012);
    paving.finish(w, "Survey inlay", false);
}

void arcade(WorldState &w) {
    Masonry screen, dress;
    geometry::WallSpec panel;
    panel.width = 10.96;
    panel.height = 2.72;
    panel.thickness = .38;
    panel.wallMaterial = sand;
    panel.trimMaterial = chalk;
    for (int side : {-1, 1}) {
        WallOpening op;
        op.shape = geometry::OpeningShape::RoundArch;
        op.width = 1.54;
        op.height = 2.22;
        op.centerX = side * lane / 2;
        op.trimWidth = .16;
        op.trimDepth = .08;
        panel.openings.push_back(op);
    }
    screen.add(ArchBuilder::buildWall(panel).mesh, at(0, 0, 0));
    screen.box(grey, at(0, 2.68, 0), {10.98, .24, .65});
    screen.box(blue, at(0, 2.48, 0), {10.98, .14, .57});
    screen.box(chalk, at(0, 2.86, 0), {10.98, .14, .84});
    screen.finish(w, "Veil arcade");

    // A cut fan of sunlight above the roof. The edge is open to the sky.
    const auto pivot = at(0, 2.92, 0);
    dress.band(chalk, pivot, 1.42, .16, .31, 0, pi, true);
    dress.band(blue, pivot, 1.30, .09, .18, 0, pi, true);
    dress.band(bronze, pivot, .75, .145, .22, 0, pi, true);
    dress.band(gold, pivot, .62, .075, .22, 0, pi, true);
    for (int i = -4; i <= 4; ++i)
        dress.mesh.append(Primitives::makeBox(.052, .51, .14, gold),
                          translation(pivot) * math::rotationZ(.31 * i) * translation({0, 1.03, 0}));
    for (int side : {-1, 1}) {
        for (double x : {.84, 2.94, 5.18}) {
            dress.box(grey, at(side * x, 1.22, 0), {.28, 2.44, .55});
            dress.box(chalk, at(side * x, 2.30, 0), {.46, .23, .69});
            dress.box(chalk, at(side * x, .18, 0), {.43, .36, .59});
        }
        dress.box(blue, at(side * 4.06, .25, 0), {2.67, .42, .44});
        dress.box(chalk, at(side * 4.06, .51, 0), {2.67, .12, .52});
        for (int j = -2; j <= 2; ++j) {
            const double rise = 1.34 - .26 * std::abs(j);
            dress.box(grey, at(side * 4.06 + j * .32, .57 + rise / 2, 0), {.14, rise, .46});
        }
    }
    dress.finish(w, "Sun fan", false);
}

void dividingArch(WorldState &w, int side) {
    // Offset from the causeway axes so neither entering the arcade nor
    // looking diagonally past a jamb immediately reveals all three spans.
    const auto x = side * lane / 2;
    Masonry walls;
    walls.arch(grey, at(x, -10.2, 4.76), pi / 2, 4.56, 13.40, 3.21, 12.85, .72, .12);
    walls.box(blue, at(x, 3.23, 4.76), {.84, .16, 4.70});
    walls.box(chalk, at(x, 3.40, 4.76), {.99, .20, 4.88});
    for (double d : {2.82, 6.70}) {
        walls.box(sand, at(x, 1.13, d), {.76, 3.12, .73});
        walls.box(chalk, at(x, 2.78, d), {.91, .18, .86});
    }
    walls.finish(w, "Ocean piers");
    Masonry flutes;
    for (int end : {-1, 1}) {
        const double face = 4.76 + end * 2.31;
        for (int i = -1; i <= 1; ++i) {
            const double reach = i ? 1.45 : 2.01;
            flutes.box(chalk, at(x + i * .185, 2.69 - reach / 2, face), {.10, reach, .075});
        }
    }
    flutes.finish(w, "Pier flutes", false);
}

// A shear makes the two ends plumb, so the deck meets the landings at their
// exact edges. The moving capsule uses the same slope as the visible stone.
void span(WorldState &w, double x, double from, double to, double low, double high, double endScale = 1) {
    const auto length = to - from;
    auto shear = Mat4d::identity();
    shear(1, 2) = (high - low) / length;
    const auto basis = translation(at(x, (low + high) / 2, (from + to) / 2)) * shear;
    auto slab = [&](Masonry &m, const char *finish, double width, double thickness, double dx, double dy) {
        auto mesh = Primitives::makeBox(width, thickness, length, finish);
        for (auto &v : mesh.vertices) {
            const double t = v.position.z / length + .5;
            v.position.x = (v.position.x + dx) * (1 + t * (endScale - 1));
        }
        mesh.recomputeNormals();
        m.mesh.append(mesh, basis * translation({0, dy, 0}));
    };
    Masonry stonework, trim;
    slab(stonework, chalk, 1.20, .22, 0, -.11);
    stonework.finish(w, "Suspended causeway");
    for (double edge : {-.53, .53}) slab(trim, blue, .07, .009, edge, .004);
    slab(trim, gold, .028, .009, 0, .004);
    // Repeated joints give the exposed noses the same scale reference from
    // either bank. The bands follow the actual stone, including the taper.
    for (int side : {-1, 1}) {
        const double edge = side * length / 2;
        const double width = 1.2 * (side > 0 ? endScale : 1.);
        trim.mesh.append(Primitives::makeBox(width, .012, .066, blue),
                         basis * translation({0, .006, edge - side * .033}));
        trim.mesh.append(Primitives::makeBox(width, .058, .012, blue), basis * translation({0, -.175, edge}));
        trim.mesh.append(Primitives::makeBox(width * .64, .018, .013, gold),
                         basis * translation({0, -.10, edge}));
    }
    trim.finish(w, "Enamel seams", false);
}

void crossing(WorldState &w) {
    // The middle lips line up when seen from a half-height eye at d=-4.
    // Lateral motion separates them. The three rising ends keep the missing
    // span distinct from the horizontal outline of the gallery behind it.
    constexpr double ratio = (breakAt + 4) / (nose + 4);
    constexpr double nearHeight = .78 + (lip - .78) * ratio;
    span(w, 0, fork, breakAt, 0, nearHeight, ratio);
    span(w, -lane, fork, nose - 1.02, 0, lip - .98);
    span(w, lane, fork, nose, 0, lip);
    for (double x : {-lane, 0., lane}) span(w, x, nose, deck, lip, upper);
    Masonry terrace;
    terrace.box(grey, at(0, upper - .22, 10), {11, .44, 2.6});
    terrace.rail(at(0, upper, 11.17), 10.98, 0, .95);
    terrace.rail(at(-5.36, upper, 10), 2.60, pi / 2, .95);
    terrace.finish(w, "Upper gallery");
    Masonry tiles;
    for (int i = -5; i <= 5; ++i) tiles.flag(chalk, -39 + i, 20, 1, 2.6, 4 + upper);
    for (double d : {9.03, 10.97}) tiles.box(blue, at(0, upper + .012, d), {11, .009, .065});
    tiles.finish(w, "Paving above the tide", false);
}

void foundations(WorldState &w) {
    // The pier ends meet the soffits or descend below the water. There is
    // no exposed tread at either end, so only build the four vertical faces.
    Masonry piers;
    for (double x : {-lane, 0., lane}) {
        for (double d : {-6., -2., .15, 10.}) {
            const double top = d == 10. ? upper - .44 : -.46;
            auto pier = Primitives::makeBox(1.52, top + 10.2, 1.62, sand);
            std::vector<uint32_t> sides;
            for (auto index : pier.indices)
                if (std::abs(pier.vertices[index].normal.y) < .5) sides.push_back(index);
            pier.indices = std::move(sides);
            pier.subMeshes.front().indexCount = static_cast<uint32_t>(pier.indices.size());
            piers.add(pier, at(x, (top - 10.2) / 2, d));
        }
    }
    piers.finish(w, "Court foundations");
}

} // namespace

EntityId buildParallax(WorldState &w) {
    courtyard(w);
    arcade(w);
    for (int side : {-1, 1}) dividingArch(w, side);
    crossing(w);
    foundations(w);
    return surveyGlass(w);
}

} // namespace axiom::game::meridian
