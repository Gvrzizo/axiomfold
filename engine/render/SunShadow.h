#pragma once

#include "engine/world/WorldState.h"

namespace axiom::render {

inline Vec3d sunDirection(const Cell& cell) {
    const auto dir = cell.sunDirection.toDouble().normalized();
    return dir.lengthSq() > 0.5 ? dir : Vec3d{0, 1, 0};
}

// A cached projection is shared by all virtual cameras looking into this cell.
// Keep the draw list and the coordinate fit together so distant decoration,
// player motion and feedback changes cannot move the texel grid.
struct SunCaster {
    MeshId mesh;
    uint32_t generation;
    Mat4d model;

    bool operator==(const SunCaster& other) const {
        return mesh == other.mesh && generation == other.generation && model.m == other.model.m;
    }
};

inline void collectSunCasters(const WorldState& world, const Cell& cell, std::vector<SunCaster>& out) {
    out.clear();
    for (auto id : cell.entities) {
        if (id >= world.entities.size()) continue;
        const auto& e = world.entities[id];
        if (!e.visible || e.backdrop || !e.castsSunShadow || e.meshId >= world.meshes.size()) continue;
        const auto& mesh = world.meshes[e.meshId];
        if (!mesh.data.empty()) out.push_back({e.meshId, mesh.generation, e.localModelMatrix()});
    }
}

inline Mat4d fitSunProjection(const WorldState& world, Vec3d sun, const std::vector<SunCaster>& casters) {
    // Project parallel to the sunlight onto the dominant coordinate plane. Keeping
    // horizontal eaves on a texel row avoids a staircase along long straight shadows.
    // Example for an overhead sun: u = x - y * sx/sy, v = z - y * sz/sy.
    const double x = std::abs(sun.x), y = std::abs(sun.y), z = std::abs(sun.z);
    const Vec3d axis = y >= std::max(x, z) ? Vec3d{0, 1, 0} :
                       x >= z ? Vec3d{1, 0, 0} : Vec3d{0, 0, 1};
    const Vec3d u{axis.y, axis.z, axis.x};
    const Vec3d v{axis.z, axis.x, axis.y};
    const auto shear = [&](Vec3d a) { return a - axis * (a.dot(sun) / axis.dot(sun)); };
    const auto depth = axis * (axis.dot(sun) > 0 ? -1.0 : 1.0);
    const auto light = math::fromBasisAndOrigin(shear(u), shear(v), depth, {}).transposed();
    math::AABB bounds;
    for (const auto& caster : casters) {
        const Mat4d toLight = light * caster.model;
        const auto& box = world.meshes[caster.mesh].localBounds;
        for (int i = 0; i < 8; ++i) {
            const Vec4d corner{i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y,
                               i & 4 ? box.max.z : box.min.z, 1.0};
            bounds.expand(Vec3f::fromDouble((toLight * corner).xyz()));
        }
    }
    if (!bounds.valid()) return Mat4d::identity();
    // A small border keeps filtered samples away from the clamped map edge.
    const auto r = bounds.halfExtents().toDouble() * 1.02 + Vec3d{0.02, 0.02, 0.02};
    return math::scaleMatrix(1 / r.x, 1 / r.y, 1 / r.z) * math::translation(-bounds.center().toDouble()) * light;
}

} // namespace axiom::render
