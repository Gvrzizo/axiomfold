#include "engine/geometry/MeshData.h"

#include <array>
#include <cmath>
#include <map>

namespace axiom::geometry {

MeshData clipMesh(const MeshData& mesh, const math::Vec4d& plane) {
    // Sutherland-Hodgman on each triangle. A plane can leave at most four
    // corners. Interpolate from the positive end on both incident triangles
    // so a common cut edge has bit-identical positions after rounding.
    MeshData out;
    out.vertices.reserve(mesh.indices.size());
    out.indices.reserve(mesh.indices.size());
    auto distance = [&](math::Vec3f v) {
        return v.x * plane.x + v.y * plane.y + v.z * plane.z + plane.w;
    };
    auto intersect = [](const Vertex& a, const Vertex& b, double da, double db) {
        const auto t = da / (da - db);
        const auto u = static_cast<float>(t);
        Vertex v;
        v.position = math::Vec3f::fromDouble(a.position.toDouble() * (1 - t) + b.position.toDouble() * t);
        v.normal = (a.normal * (1 - u) + b.normal * u).normalized();
        const auto lerp = [u](float x, float y) { return x * (1 - u) + y * u; };
        v.tangent = {lerp(a.tangent.x, b.tangent.x), lerp(a.tangent.y, b.tangent.y),
                     lerp(a.tangent.z, b.tangent.z), lerp(a.tangent.w, b.tangent.w)};
        v.uv = a.uv * (1 - u) + b.uv * u;
        v.cavityAO = a.cavityAO * (1 - u) + b.cavityAO * u;
        return v;
    };
    auto clipRange = [&](size_t first, size_t end) {
        for (size_t i = first; i + 2 < end; i += 3) {
            if (mesh.indices[i] >= mesh.vertices.size() || mesh.indices[i+1] >= mesh.vertices.size() ||
                mesh.indices[i+2] >= mesh.vertices.size()) continue;
            const auto base = static_cast<uint32_t>(out.vertices.size());
            for (int j = 0; j < 3; ++j) {
                const Vertex& a = mesh.vertices[mesh.indices[i + j]];
                const Vertex& b = mesh.vertices[mesh.indices[i + (j + 1) % 3]];
                const double da = distance(a.position), db = distance(b.position);
                if (da >= 0) out.vertices.push_back(a);
                if (da > 0 && db < 0) out.vertices.push_back(intersect(a, b, da, db));
                if (db > 0 && da < 0) out.vertices.push_back(intersect(b, a, db, da));
            }
            if (out.vertices.size() < base + 3) {
                out.vertices.resize(base);
                continue;
            }
            for (uint32_t k = base + 2; k < out.vertices.size(); ++k)
                out.indices.insert(out.indices.end(), {base, k - 1, k});
        }
    };
    if (mesh.subMeshes.empty()) {
        clipRange(0, mesh.indices.size());
    } else {
        for (const auto& part : mesh.subMeshes) {
            const auto start = static_cast<uint32_t>(out.indices.size());
            clipRange(part.indexOffset, std::min(mesh.indices.size(), size_t(part.indexOffset) + part.indexCount));
            const auto count = static_cast<uint32_t>(out.indices.size()) - start;
            if (count) out.subMeshes.push_back({part.name, part.materialName, start, count});
        }
    }
    return out;
}

std::vector<uint32_t> MeshData::structuralEdges(float minNormalY, float minRadius,
                                                 std::vector<uint32_t>* faces) const {
    if (faces) faces->clear();
    using Point = std::array<float, 3>;
    struct Edge {
        uint32_t a, b;
        math::Vec3f normal;
        unsigned faces = 1;
        bool crease = false;
    };
    std::map<std::pair<Point, Point>, Edge> edges;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        if (indices[i] >= vertices.size() || indices[i + 1] >= vertices.size() ||
            indices[i + 2] >= vertices.size()) continue;
        const auto& p = vertices[indices[i]].position;
        const auto u = vertices[indices[i+1]].position - p, v = vertices[indices[i+2]].position - p;
        const auto area = u.cross(v);
        const auto normal = area.normalized();
        if (normal.lengthSq() < 0.5f || normal.y < minNormalY) continue;
        if (minRadius > 0 && area.length() < minRadius * (u.length()+v.length()+(u-v).length())) continue;
        if (faces) faces->insert(faces->end(), indices.begin()+i, indices.begin()+i+3);
        for (int j = 0; j < 3; ++j) {
            const auto a = indices[i+j], b = indices[i+(j+1)%3];
            const auto& v = vertices[a].position;
            const auto& w = vertices[b].position;
            Point vKey{v.x,v.y,v.z}, wKey{w.x,w.y,w.z};
            if (wKey < vKey) std::swap(vKey,wKey);
            auto [it, first] = edges.try_emplace({vKey,wKey}, Edge{a,b,normal});
            if (!first) {
                ++it->second.faces;
                it->second.crease |= it->second.normal.dot(normal) < 0.90f;
            }
        }
    }
    std::vector<uint32_t> lines;
    for (const auto& entry : edges) {
        const Edge& edge = entry.second;
        if (edge.faces == 1 || edge.crease) {
            lines.push_back(edge.a);
            lines.push_back(edge.b);
        }
    }
    return lines;
}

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

    // A railing or a tiled floor is assembled one small part at a time.
    // Reserving exactly the new size copies the whole mesh on every append.
    const auto grow = [](auto& buffer, size_t count) {
        const auto needed = buffer.size() + count;
        if (needed > buffer.capacity())
            buffer.reserve(std::max(needed, buffer.size() + buffer.size()/2));
    };
    grow(vertices, other.vertices.size());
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

    grow(indices, other.indices.size());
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
