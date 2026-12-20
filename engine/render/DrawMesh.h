#pragma once

#include "engine/world/WorldState.h"
#include <array>
#include <vector>

namespace axiom::render {

// The lighting shader doesn't sample tangent maps. Keep the complete CPU
// vertex for OBJ, clipping and normal generation, upload only these 40 bytes.
struct DrawVertex {
    Vec3f position, normal;
    Vec2f uv;
    float cavityAO;
    float finish = -1;
};

constexpr unsigned finishLimit = 16; // matches u_finishes in lit_manifold.vert

// Analytic near-field shadow of an upright box. Use the clipped mesh bounds
// in each chart. Only receivers near the footprint need fragment work.
struct ContactShadow {
    Vec3d foot, axis, half;
    double scale;

    static ContactShadow of(const Entity& e, const math::AABB& box) {
        const auto m = e.localModelMatrix();
        const auto p = box.center();
        auto h = box.halfExtents().toDouble();
        h.x *= m.col(0).xyz().length();
        h.y *= m.col(1).xyz().length();
        h.z *= m.col(2).xyz().length();
        return {(m * Vec4d{p.x, box.min.y, p.z, 1}).xyz(), m.col(0).xyz().normalized(), h,
                e.pose.uniformScale};
    }

    bool reaches(const ContactShadow& receiver) const {
        const Vec3d delta = foot - receiver.foot;
        if (delta.y < -.06 * scale || delta.y > 2 * receiver.half.y + 3. * scale) return false;
        const auto extent = [](const ContactShadow& s, bool x) {
            return std::abs(s.axis.x) * (x ? s.half.x : s.half.z) +
                   std::abs(s.axis.z) * (x ? s.half.z : s.half.x);
        };
        return std::abs(delta.x) <= extent(*this, true) + extent(receiver, true) + .85 * scale &&
               std::abs(delta.z) <= extent(*this, false) + extent(receiver, false) + .85 * scale;
    }
};

// Give simple stone, enamel and brass a per-vertex palette index. Imported
// meshes sharing a vertex between materials, special passes (water, glass)
// and non-contiguous index ranges stay on the ordinary submesh path.
inline bool prepareDrawVertices(const WorldState& w, const geometry::MeshData& src,
                                std::vector<DrawVertex>& out) {
    out.clear();
    out.reserve(src.vertices.size());
    for (const auto& v : src.vertices)
        out.push_back({v.position, v.normal, v.uv, v.cavityAO});
    if (src.subMeshes.size() < 2) return false;
    size_t next = 0;
    for (const auto& part : src.subMeshes) {
        const auto id = w.findMaterialByName(part.materialName);
        if (id >= finishLimit || id >= w.materials.size() || part.materialName.empty() ||
            part.materialName == "default" || part.indexOffset != next || part.indexCount % 3) return false;
        const auto& m = w.materials[id];
        if (m.gridStrength || m.unlit || m.horizonRadius || m.surveyGlass ||
            m.emissiveColor.lengthSq() || m.shininess != 36) return false;
        next += part.indexCount;
        if (next > src.indices.size()) return false;
        for (size_t i = part.indexOffset; i < next; ++i) {
            if (src.indices[i] >= out.size()) return false;
            auto& index = out[src.indices[i]].finish;
            if (index >= 0 && index != static_cast<float>(id)) return false;
            index = static_cast<float>(id);
        }
    }
    return next == src.indices.size();
}

} // namespace axiom::render
