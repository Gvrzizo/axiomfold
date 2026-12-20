#include "game/levels/Heliograph.h"

#include "engine/geometry/Primitives.h"

#include <cmath>
#include <vector>

namespace axiom::game {
namespace {

using geometry::MeshData;
using geometry::Primitives;
using math::degToRad;
using math::Mat4d;
using math::rotationX;
using math::rotationY;
using math::rotationZ;
using math::translation;
using math::Vec3d;
using math::Vec3f;

Vec3d radial(double degrees) {
    const double a = degToRad(degrees);
    return {std::cos(a), std::sin(a), 0};
}

// On turned parts the cap, barrel and UV seam can evaluate the same angle a
// few float ulps apart. Match positions in the small, local primitive before
// transforming it: structuralEdges welds exactly and would draw radial spokes.
void turned(MeshData& target, MeshData part, const Mat4d& frame) {
    for (auto i = part.vertices.begin(); i != part.vertices.end(); ++i) {
        for (auto j = part.vertices.begin(); j != i; ++j) {
            if ((i->position - j->position).lengthSq() < 1e-12f) {
                i->position = j->position;
                break;
            }
        }
    }
    target.append(part, frame);
}

// A clockwise section in (radius, depth). The material belongs to the edge
// going to the next corner. Share normals along the sweep, split them at each bevel.
struct Corner {
    double radius;
    double depth;
    MeshData& surface;
};

void arc(const Mat4d& frame, double from, double to, int steps, const std::vector<Corner>& section,
         MeshData& ends) {
    const auto point = [&](Vec3d p) {
        return Vec3f::fromDouble((frame * math::Vec4d{p.x, p.y, p.z, 1}).xyz());
    };
    const auto direction = [&](Vec3d v) {
        return Vec3f::fromDouble((frame * math::Vec4d{v.x, v.y, v.z, 0}).xyz().normalized());
    };
    const Vec3d axis{0, 0, 1};
    double mid = 0;
    for (const auto& c : section) mid += c.radius / section.size();

    for (size_t i = 0; i < section.size(); ++i) {
        const Corner& a = section[i];
        const Corner& b = section[(i + 1) % section.size()];
        auto& mesh = a.surface;
        const double dr = b.radius - a.radius, dz = b.depth - a.depth;
        uint32_t previous = 0;
        for (int j = 0; j <= steps; ++j) {
            const double angle = from + (to - from) * j / steps;
            const Vec3d r = radial(angle);
            const auto n = direction(axis * dr - r * dz);
            const auto pa = point(r * a.radius + axis * a.depth);
            const auto pb = point(r * b.radius + axis * b.depth);
            const auto k = static_cast<uint32_t>(mesh.vertices.size());
            const float u = static_cast<float>(mid * degToRad(angle - from));
            mesh.vertices.push_back({pa, n, {}, {u, 0}});
            mesh.vertices.push_back({pb, n, {}, {u, static_cast<float>(std::hypot(dr, dz))}});
            if (j > 0)
                mesh.indices.insert(mesh.indices.end(), {previous, previous + 1, k + 1, previous, k + 1, k});
            previous = k; // The end cap can share this material and insert its own vertices.

            if (j != 0 && j != steps) continue;
            const auto cap = direction(axis.cross(r) * (j ? 1.0 : -1.0));
            const auto base = static_cast<uint32_t>(ends.vertices.size());
            ends.vertices.push_back({point(r * mid), cap});
            ends.vertices.push_back({j ? pa : pb, cap});
            ends.vertices.push_back({j ? pb : pa, cap});
            ends.indices.insert(ends.indices.end(), {base, base + 1, base + 2});
        }
    }
}

} // namespace

geometry::MeshData makeHeliograph(const std::string& white, const std::string& blue,
                                  const std::string& gold) {
    MeshData stone, enamel, brass;
    // The slight yaw keeps the thickness legible from the entrance. Tilt the inner
    // instrument separately so it opens up as the player walks along the gallery.
    const Mat4d dial = translation({0, 3.2, 0}) * rotationY(degToRad(16)) * rotationX(degToRad(-5));
    arc(dial, 66, 373, 84,
        {{3.86, 0.37, stone},
         {4.05, 0.56, stone},
         {4.83, 0.56, brass},
         {4.92, 0.56, stone},
         {5.04, 0.56, stone},
         {5.20, 0.40, stone},
         {5.20, 0.10, enamel},
         {5.20, -0.10, stone},
         {5.20, -0.40, stone},
         {5.04, -0.56, stone},
         {4.92, -0.56, brass},
         {4.83, -0.56, stone},
         {4.05, -0.56, stone},
         {3.86, -0.37, stone},
         {3.86, -0.08, brass},
         {3.86, 0.08, stone}},
        stone);

    // Tapered hour and quarter-hour inlays sit on both faces of the limestone.
    for (int i = 11; i < 50; ++i) {
        if (i == 27 || i == 28) continue; // The lower bearing spans these divisions.
        const bool hour = i % 4 == 0;
        const double length = hour ? 0.55 : (i % 2 == 0 ? 0.30 : 0.16);
        const Mat4d mark = dial * rotationZ(degToRad(7.5 * i - 90));
        const auto wedge = Primitives::makeFrustum(4, 0.018f, hour ? 0.094f : 0.045f, length);
        for (double z : {-0.554, 0.554})
            turned(enamel, wedge, mark * translation({0, 4.835 - 0.5 * length, z}));
    }

    // Rotate the bow about its chord. Both bearings stay on the dial's
    // mid-plane while the crown of the bow rises towards the viewer.
    constexpr double pin = 72, heel = 206, radius = 3.14;
    const Vec3d a = radial(pin) * radius, b = radial(heel) * radius;
    const Mat4d bow = dial * translation(a) * math::rotationAxisAngle((b - a).normalized(), degToRad(-48)) *
                      translation(-a);
    arc(bow, pin, heel, 36,
        {{3.015, 0.055, brass},
         {3.055, 0.095, brass},
         {3.225, 0.095, brass},
         {3.265, 0.055, enamel},
         {3.265, -0.055, brass},
         {3.225, -0.095, brass},
         {3.055, -0.095, brass},
         {3.015, -0.055, enamel}},
        enamel);

    // Both bearing pins run through the stone. The gnomon on the upper pin
    // stops well above the bridge's walking envelope.
    for (double bearing : {pin, heel}) {
        const Mat4d local = dial * rotationZ(degToRad(bearing - 90));
        const auto at = [&](double r) { return local * translation({0, r, 0}); };
        const auto axle = [&](double r) { return at(r) * rotationX(math::kPi / 2); };
        turned(enamel, Primitives::makeFrustum(8, 0.24f, 0.43f, 1.02f), at(3.56));
        turned(enamel, Primitives::makeCylinder(0.34f, 0.53f, 24), axle(radius));
        turned(brass, Primitives::makeCylinder(0.225f, 0.62f, 24), axle(radius));
        turned(enamel, Primitives::makeCylinder(0.44f, 1.21f, 28), axle(4.46));
        turned(brass, Primitives::makeCylinder(0.33f, 1.30f, 28), axle(4.46));
        if (bearing == pin) {
            turned(brass, Primitives::makeFrustum(4, 0.018f, 0.28f, 3.03f),
                   at(1.53) * rotationY(math::kPi / 4));
            turned(brass, Primitives::makeFrustum(4, 0.26f, 0.016f, 1.13f),
                   at(5.69) * rotationY(math::kPi / 4));
        }
    }

    // The bridge slab rests on the same saddle as the dial. The tapered pier
    // continues down through the sea haze, below the sightline of the side paths.
    turned(stone, Primitives::makeFrustum(16, 1.28f, 1.06f, 4.6f), translation({0, -3.8, 0}));
    turned(enamel, Primitives::makeFrustum(16, 1.10f, 1.57f, 0.72f), translation({0, -1.51, 0}));
    turned(brass, Primitives::makeCylinder(1.58f, 0.12f, 24), translation({0, -1.10, 0}));
    turned(stone, Primitives::makeFrustum(24, 1.57f, 1.35f, 0.62f), translation({0, -0.75, 0}));

    MeshData result;
    const auto layer = [&](MeshData& mesh, const char* name, const std::string& material) {
        mesh.subMeshes.clear();
        mesh.recomputeTangents();
        result.append(mesh, Mat4d::identity(), name, material);
    };
    layer(stone, "Limestone limb and pier", white);
    layer(enamel, "Hour divisions and bearings", blue);
    layer(brass, "Gnomon and sighting bow", gold);
    return result;
}

} // namespace axiom::game
