#include "engine/geometry/MeshData.h"

#include <cmath>

namespace axiom::geometry {

math::AABB MeshData::computeBounds() const {
    math::AABB box{};
    for (const Vertex& v : vertices) {
        box.expand(v.position);
    }
    return box;
}

void MeshData::recomputeNormals(bool recomputeTangentsToo) {
    for (Vertex& v : vertices) {
        v.normal = {0.0f, 0.0f, 0.0f};
    }
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];
        if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size()) {
            continue;
        }
        const math::Vec3f e1 = vertices[i1].position - vertices[i0].position;
        const math::Vec3f e2 = vertices[i2].position - vertices[i0].position;
        const math::Vec3f fn = e1.cross(e2);
        vertices[i0].normal = vertices[i0].normal + fn;
        vertices[i1].normal = vertices[i1].normal + fn;
        vertices[i2].normal = vertices[i2].normal + fn;
    }
    for (Vertex& v : vertices) {
        const float len = v.normal.length();
        v.normal = (len > 1e-8f) ? (v.normal * (1.0f / len)) : math::Vec3f{0.0f, 1.0f, 0.0f};
    }
    if (recomputeTangentsToo) {
        recomputeTangents();
    }
}

void MeshData::recomputeTangents() {
    std::vector<math::Vec3f> tan1(vertices.size(), {0.0f, 0.0f, 0.0f});
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i + 0];
        const uint32_t i1 = indices[i + 1];
        const uint32_t i2 = indices[i + 2];
        if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size()) {
            continue;
        }
        const math::Vec3f p0 = vertices[i0].position;
        const math::Vec3f p1 = vertices[i1].position;
        const math::Vec3f p2 = vertices[i2].position;
        const math::Vec2f uv0 = vertices[i0].uv;
        const math::Vec2f uv1 = vertices[i1].uv;
        const math::Vec2f uv2 = vertices[i2].uv;

        const math::Vec3f dp1 = p1 - p0;
        const math::Vec3f dp2 = p2 - p0;
        const math::Vec2f duv1 = uv1 - uv0;
        const math::Vec2f duv2 = uv2 - uv0;

        const float denom = duv1.x * duv2.y - duv1.y * duv2.x;
        math::Vec3f sdir{1.0f, 0.0f, 0.0f};
        if (std::abs(denom) > 1e-8f) {
            const float r = 1.0f / denom;
            sdir = (dp1 * duv2.y - dp2 * duv1.y) * r;
        }
        tan1[i0] = tan1[i0] + sdir;
        tan1[i1] = tan1[i1] + sdir;
        tan1[i2] = tan1[i2] + sdir;
    }

    for (size_t i = 0; i < vertices.size(); ++i) {
        const math::Vec3f n = vertices[i].normal;
        math::Vec3f t = tan1[i] - n * n.dot(tan1[i]);
        if (t.lengthSq() <= 1e-8f) {
            const math::Vec3f helper = (std::abs(n.y) < 0.9f) ? math::Vec3f{0.0f, 1.0f, 0.0f}
                                                              : math::Vec3f{1.0f, 0.0f, 0.0f};
            t = helper.cross(n);
        }
        t = t.normalized();
        vertices[i].tangent = {t.x, t.y, t.z, 1.0f};
    }
}

void MeshData::append(
    const MeshData& other,
    const math::Mat4d& transform,
    const std::string& subMeshNameOverride,
    const std::string& materialNameOverride
) {
    if (other.empty()) {
        return;
    }

    const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
    const uint32_t baseIndex = static_cast<uint32_t>(indices.size());

    const math::Mat4d invT = math::invert4x4(transform).transposed();
    const math::Vec3d c0 = transform.col(0).xyz();
    const math::Vec3d c1 = transform.col(1).xyz();
    const math::Vec3d c2 = transform.col(2).xyz();
    const bool flipWinding = (c0.dot(c1.cross(c2)) < 0.0);

    vertices.reserve(vertices.size() + other.vertices.size());
    for (const Vertex& src : other.vertices) {
        Vertex dst = src;
        const math::Vec4d p4 = transform * math::Vec4d{src.position.x, src.position.y, src.position.z, 1.0};
        const double invW = (std::abs(p4.w) > 1e-12) ? (1.0 / p4.w) : 1.0;
        dst.position = {
            static_cast<float>(p4.x * invW),
            static_cast<float>(p4.y * invW),
            static_cast<float>(p4.z * invW),
        };

        const math::Vec4d n4 = invT * math::Vec4d{src.normal.x, src.normal.y, src.normal.z, 0.0};
        dst.normal = math::Vec3f::fromDouble(n4.xyz()).normalized();
        if (dst.normal.lengthSq() < 0.5f) {
            dst.normal = {0.0f, 1.0f, 0.0f};
        }

        const math::Vec4d t4 = transform * math::Vec4d{src.tangent.x, src.tangent.y, src.tangent.z, 0.0};
        math::Vec3f t3 = math::Vec3f::fromDouble(t4.xyz());
        t3 = (t3 - dst.normal * dst.normal.dot(t3)).normalized();
        dst.tangent = {t3.x, t3.y, t3.z, flipWinding ? -src.tangent.w : src.tangent.w};
        vertices.push_back(dst);
    }

    indices.reserve(indices.size() + other.indices.size());
    for (size_t i = 0; i + 2 < other.indices.size(); i += 3) {
        const uint32_t i0 = baseVertex + other.indices[i + 0];
        const uint32_t i1 = baseVertex + other.indices[i + 1];
        const uint32_t i2 = baseVertex + other.indices[i + 2];
        if (flipWinding) {
            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);
        } else {
            indices.push_back(i0);
            indices.push_back(i1);
            indices.push_back(i2);
        }
    }

    if (other.subMeshes.empty()) {
        SubMesh sm{};
        sm.name = subMeshNameOverride.empty() ? "part" : subMeshNameOverride;
        sm.materialName = materialNameOverride.empty() ? "default" : materialNameOverride;
        sm.indexOffset = baseIndex;
        sm.indexCount = static_cast<uint32_t>(other.indices.size());
        subMeshes.push_back(sm);
    } else {
        for (const SubMesh& osm : other.subMeshes) {
            SubMesh sm = osm;
            sm.indexOffset = baseIndex + osm.indexOffset;
            if (!subMeshNameOverride.empty()) {
                sm.name = subMeshNameOverride;
            }
            if (!materialNameOverride.empty()) {
                sm.materialName = materialNameOverride;
            }
            subMeshes.push_back(sm);
        }
    }
}

} // namespace axiom::geometry
