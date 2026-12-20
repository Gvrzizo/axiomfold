#pragma once

#include "engine/world/WorldState.h"
#include "engine/geometry/ArchBuilder.h"
#include "engine/geometry/Primitives.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>
#include <vector>

namespace axiom::game::stone {
using geometry::ArchBuilder;
using geometry::MeshData;
using geometry::Primitives;
using geometry::WallOpening;
using math::rotationY;
using math::translation;
inline constexpr double pi = math::kPi;
inline constexpr auto chalk = "porcelain";
inline constexpr auto sand = "travertine";
inline constexpr auto grey = "dove stone";
inline constexpr auto blue = "lapis";
inline constexpr auto gold = "sun brass";
inline constexpr auto sea = "tide";
inline constexpr auto bronze = "patina";
inline constexpr auto shore = "mist";

// Keep separate bounds for different parts of the walk. Within one part, coalesce the
// masonry by material so that a balustrade isn't one draw call per spindle.
struct Masonry {
    explicit Masonry(CellId cellId = 0) : cell(cellId) {}
    CellId cell;
    MeshData mesh;
    void add(const MeshData &part, Vec3d p, double yaw = 0) {
        mesh.append(part, translation(p) * rotationY(yaw));
    }
    void box(const char *finish, Vec3d p, Vec3d size, double yaw = 0) {
        auto block = Primitives::makeBox(size.x, size.y, size.z, finish);
        // Soft self-occlusion at the foot of vertical faces; keep horizontal caps clear.
        for (auto &v : block.vertices)
            if (v.position.y < 0 && std::abs(v.normal.y) < 0.1)
                v.cavityAO *= 1.0 - 0.17 * std::min(1.0, size.y);
        add(block, p, yaw);
    }
    void drum(const char *finish, Vec3d p, double radius, double height, int n = 32) {
        add(Primitives::makeCylinder(radius, height, n, finish), p);
    }
    // Eye-height rings repeat at the two ends of the transfer and on the
    // actual path through the dial. Neither band is tied to the player.
    void staff(Vec3d foot) {
        drum(blue, foot + Vec3d{0, .21, 0}, .17, .42, 16);
        drum(chalk, foot + Vec3d{0, .99, 0}, .105, 1.20, 16);
        for (double y : {.78, 1.56})
            drum(gold, foot + Vec3d{0, y, 0}, .145, .079, 16);
        drum(blue, foot + Vec3d{0, 1.65, 0}, .126, .11, 16);
    }
    geometry::PortalAnchor arch(const char *finish, Vec3d foot, double yaw, double width, double height,
                                double clear, double crown, double depth, double trim = .13,
                                const char *border = chalk) {
        geometry::WallSpec spec;
        spec.width = width;
        spec.height = height;
        spec.thickness = depth;
        spec.wallMaterial = finish;
        spec.trimMaterial = border;
        WallOpening aperture;
        aperture.width = clear;
        aperture.height = crown;
        aperture.shape = geometry::OpeningShape::RoundArch;
        aperture.archSegments = 32;
        aperture.trimWidth = trim;
        aperture.trimDepth = trim * .45;
        spec.openings.push_back(aperture);
        auto result = ArchBuilder::buildWall(spec);
        add(result.mesh, foot, yaw);
        auto anchor = result.portalAnchors.front();
        anchor.localFrame = translation(foot) * rotationY(yaw) * anchor.localFrame;
        return anchor;
    }

    // Narrow stone and brass bands, swept about the vertical axis. Reuse the same
    // profile standing on edge for the wheel in the sliding grille.
    void band(const char *finish, Vec3d centre, double r, double width, double depth, double start = 0,
              double end = 2 * pi, bool upright = false) {
        const int count = std::max(8, int(std::ceil(12 * (end - start))));
        MeshData part;
        for (int i = 0; i <= count; i++) {
            double a = start + (end - start) * i / count;
            Vec3d v{cos(a), 0, -sin(a)};
            const Vec3d y{0, depth / 2, 0};
            Vec3d A = v * (r - width / 2), B = v * (r + width / 2);
            const Vec3d edge[] = {A - y, B - y, B + y, A + y};
            const Vec3d normal[] = {{0, -1, 0}, v, {0, 1, 0}, -v};
            for (int k = 0; k < 4; k++) {
                auto j = static_cast<uint32_t>(part.vertices.size());
                for (int m = 0; m < 2; m++)
                    part.vertices.push_back(
                        {Vec3f::fromDouble(edge[(k + m) % 4]), Vec3f::fromDouble(normal[k])});
                if (i) part.indices.insert(part.indices.end(), {j - 8, j + 1, j - 7, j - 8, j, j + 1});
            }
        }
        mesh.append(part, translation(centre) * math::rotationX(upright ? pi / 2 : 0), "reveal", finish);
    }

    // A flush wearing course. The bevels end at the bed; the collision surface is the
    // continuous slab underneath, avoiding hundreds of hairline collision seams.
    void flag(const char *finish, double x, double z, double width, double length, double y = 0) {
        MeshData tile;
        const double a = width / 2, b = length / 2, c = .018;
        const Vec3d corners[] = {{-a, 0, b}, {a, 0, b}, {a, 0, -b}, {-a, 0, -b}};
        for (int i = 0; i < 4; i++) {
            const auto p = corners[i];
            tile.vertices.push_back(
                {Vec3f::fromDouble({p.x - std::copysign(c, p.x), .008, p.z - std::copysign(c, p.z)})});
        }
        for (int i = 0; i < 4; i++) {
            const auto p = corners[i];
            tile.vertices.push_back({Vec3f::fromDouble(p), {0, 1, 0}, {}, {}, .67f});
        }
        tile.indices = {0, 1, 2, 0, 2, 3};
        for (uint32_t i = 0; i < 4; i++) {
            const uint32_t j = (i + 1) % 4;
            tile.indices.insert(tile.indices.end(), {i + 4, j + 4, j, i + 4, j, i});
        }
        mesh.append(tile, translation({x, y, z}), "paving", finish);
    }

    // The plinth prevents small visitors from slipping under the handrail. Spaced
    // uprights preserve cross-court sight lines even at half eye height.
    void rail(Vec3d p, double length, double yaw = 0, double height = 1.12) {
        const int n = std::max(1, int(std::ceil(length / 1.84)));
        auto at = [&](double x, double y) { return p + Vec3d{x * cos(yaw), y, -x * sin(yaw)}; };
        box(grey, at(0, .105), {length, .21, .24}, yaw);
        box(chalk, at(0, height - .05), {length, .1, .21}, yaw);
        box(blue, at(0, height - .13), {length, .06, .14}, yaw);
        for (int i = 0; i <= n; i++) {
            const double x = length * (double(i) / n - .5);
            box(chalk, at(x, height / 2), {.16, height, .23}, yaw);
            box(grey, at(x, .22), {.24, .13, .28}, yaw);
        }
        const int spindles = std::ceil(length / n / .255);
        for (int i = 0; i < n * spindles; i++)
            if (i % spindles)
                box(blue, at(length * (double(i) / (n * spindles) - .5), .5 * height),
                    {.045, height - .22, .05}, yaw);
    }

    EntityId finish(WorldState &w, const char *name, bool solid = true, bool distant = false) {
        std::vector<uint32_t> grouped;
        std::vector<geometry::SubMesh> ranges;
        for (const auto &mat : w.materials) {
            auto start = static_cast<uint32_t>(grouped.size());
            for (const auto &part : mesh.subMeshes) {
                if (part.materialName != mat.name) continue;
                auto first = mesh.indices.begin() + part.indexOffset;
                grouped.insert(grouped.end(), first, first + part.indexCount);
            }
            if (grouped.size() > start)
                ranges.push_back({name, mat.name, start, static_cast<uint32_t>(grouped.size() - start)});
        }
        assert(grouped.size() == mesh.indices.size() && "Unregistered masonry finish");
        mesh.indices = std::move(grouped);
        mesh.subMeshes = std::move(ranges);
        Entity e;
        e.name = name;
        e.pose.cell = cell;
        e.meshId = w.addMesh(name, std::move(mesh));
        e.materialId = 0;
        e.collidable = solid;
        e.backdrop = distant;
        e.castsSunShadow = !distant;
        mesh = {};
        return w.addEntity(e);
    }
};

inline void palette(WorldState &w) {
    auto finish = [&](const char *name, Vec3f tint, float spec = .025f) {
        Material m;
        m.name = name;
        m.baseColor = tint;
        m.gridStrength = 0;
        m.specularStrength = spec;
        m.shininess = 36;
        w.addMaterial(m);
    };
    finish(chalk, {.96f, .94f, .88f});
    finish(sand, {.84f, .79f, .69f});
    finish(grey, {.65f, .71f, .73f});
    finish(blue, {.22f, .33f, .42f});
    finish(bronze, {.16f, .33f, .34f}, .18f);
    finish(gold, {.95f, .61f, .23f}, .38f);
    finish(sea, {.35f, .64f, .69f}, .24f);
    w.materials.back().horizonRadius = 75;
    finish(shore, {.73f, .81f, .84f});
}

} // namespace axiom::game::stone
