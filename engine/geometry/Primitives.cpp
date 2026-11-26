#include "engine/geometry/Primitives.h"

#include <algorithm>
#include <cmath>

namespace axiom::geometry {

namespace {

void finalizeSingleSubMesh(MeshData& mesh, const std::string& name, const std::string& materialName) {
    mesh.recomputeTangents();
    SubMesh sm{};
    sm.name = name;
    sm.materialName = materialName;
    sm.indexOffset = 0;
    sm.indexCount = static_cast<uint32_t>(mesh.indices.size());
    mesh.subMeshes = {sm};
}

// Emits a flat quad (p0, p1, p2, p3) in CCW order as viewed from `expectedOutwardNormal`.
void emitFlatQuad(
    MeshData& mesh,
    const math::Vec3f& p0,
    const math::Vec3f& p1,
    const math::Vec3f& p2,
    const math::Vec3f& p3,
    const math::Vec2f& uv0,
    const math::Vec2f& uv1,
    const math::Vec2f& uv2,
    const math::Vec2f& uv3,
    float ao = 0.94f
) {
    math::Vec3f n = (p1 - p0).cross(p2 - p0).normalized();
    if (n.lengthSq() < 0.5f) {
        n = (p2 - p0).cross(p3 - p0).normalized();
    }
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({p0, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv0, ao});
    mesh.vertices.push_back({p1, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv1, ao});
    mesh.vertices.push_back({p2, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv2, ao});
    mesh.vertices.push_back({p3, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv3, ao});

    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 3);
}

void emitFlatTri(
    MeshData& mesh,
    const math::Vec3f& p0,
    const math::Vec3f& p1,
    const math::Vec3f& p2,
    const math::Vec2f& uv0,
    const math::Vec2f& uv1,
    const math::Vec2f& uv2,
    float ao0 = 1.0f,
    float ao1 = 0.94f,
    float ao2 = 0.94f
) {
    const math::Vec3f n = (p1 - p0).cross(p2 - p0).normalized();
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({p0, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv0, ao0});
    mesh.vertices.push_back({p1, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv1, ao1});
    mesh.vertices.push_back({p2, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv2, ao2});

    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
}

} // namespace

MeshData Primitives::makeBox(float width, float height, float depth, const std::string& materialName) {
    MeshData mesh;
    const float hx = 0.5f * width;
    const float hy = 0.5f * height;
    const float hz = 0.5f * depth;

    // +Z front
    emitFlatQuad(mesh, {-hx, -hy, hz}, {hx, -hy, hz}, {hx, hy, hz}, {-hx, hy, hz},
                 {0.0f, 0.0f}, {width, 0.0f}, {width, height}, {0.0f, height});
    // -Z back
    emitFlatQuad(mesh, {hx, -hy, -hz}, {-hx, -hy, -hz}, {-hx, hy, -hz}, {hx, hy, -hz},
                 {0.0f, 0.0f}, {width, 0.0f}, {width, height}, {0.0f, height});
    // +X right
    emitFlatQuad(mesh, {hx, -hy, hz}, {hx, -hy, -hz}, {hx, hy, -hz}, {hx, hy, hz},
                 {0.0f, 0.0f}, {depth, 0.0f}, {depth, height}, {0.0f, height});
    // -X left
    emitFlatQuad(mesh, {-hx, -hy, -hz}, {-hx, -hy, hz}, {-hx, hy, hz}, {-hx, hy, -hz},
                 {0.0f, 0.0f}, {depth, 0.0f}, {depth, height}, {0.0f, height});
    // +Y top
    emitFlatQuad(mesh, {-hx, hy, hz}, {hx, hy, hz}, {hx, hy, -hz}, {-hx, hy, -hz},
                 {0.0f, 0.0f}, {width, 0.0f}, {width, depth}, {0.0f, depth}, 1.0f);
    // -Y bottom
    emitFlatQuad(mesh, {-hx, -hy, -hz}, {hx, -hy, -hz}, {hx, -hy, hz}, {-hx, -hy, hz},
                 {0.0f, 0.0f}, {width, 0.0f}, {width, depth}, {0.0f, depth}, 0.85f);

    finalizeSingleSubMesh(mesh, "box", materialName);
    return mesh;
}

MeshData Primitives::makeSphere(float radius, int slices, int stacks, const std::string& materialName) {
    slices = std::max(slices, 6);
    stacks = std::max(stacks, 4);

    MeshData mesh;
    const float circ = static_cast<float>(2.0 * math::kPi) * radius;

    for (int st = 0; st <= stacks; ++st) {
        const float v = static_cast<float>(st) / static_cast<float>(stacks);
        // phi = 0 at south pole (-Y), pi at north pole (+Y) so (sl+1, st+1) wraps CCW from outside!
        const float phi = static_cast<float>(math::kPi) * v;
        const float y = -radius * std::cos(phi);
        const float ringR = radius * std::sin(phi);

        for (int sl = 0; sl <= slices; ++sl) {
            const float u = static_cast<float>(sl) / static_cast<float>(slices);
            const float theta = static_cast<float>(2.0 * math::kPi) * u;
            // Parameterize (sin(theta), y, cos(theta)) so increasing theta moves +Z -> +X -> -Z -> -X (CCW around +Y!)
            const float x = ringR * std::sin(theta);
            const float z = ringR * std::cos(theta);

            const math::Vec3f pos{x, y, z};
            const math::Vec3f n = (radius > 1e-6f) ? (pos * (1.0f / radius)) : math::Vec3f{0.0f, 1.0f, 0.0f};
            const float ao = 0.88f + 0.12f * (0.5f + 0.5f * n.y);
            mesh.vertices.push_back({pos, n, {1.0f, 0.0f, 0.0f, 1.0f}, {u * circ, v * 0.5f * circ}, ao});
        }
    }

    const int stride = slices + 1;
    for (int st = 0; st < stacks; ++st) {
        for (int sl = 0; sl < slices; ++sl) {
            const uint32_t i0 = static_cast<uint32_t>(st * stride + sl);
            const uint32_t i1 = static_cast<uint32_t>(st * stride + sl + 1);
            const uint32_t i2 = static_cast<uint32_t>((st + 1) * stride + sl + 1);
            const uint32_t i3 = static_cast<uint32_t>((st + 1) * stride + sl);

            if (st > 0) {
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i1);
                mesh.indices.push_back(i2);
            }
            if (st + 1 < stacks) {
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i2);
                mesh.indices.push_back(i3);
            }
        }
    }

    finalizeSingleSubMesh(mesh, "sphere", materialName);
    return mesh;
}

MeshData Primitives::makeCylinder(float radius, float height, int radialSegments, const std::string& materialName) {
    radialSegments = std::max(radialSegments, 3);
    MeshData mesh;
    const float hy = 0.5f * height;
    const float circ = static_cast<float>(2.0 * math::kPi) * radius;

    // Smooth lateral barrel
    const uint32_t sideBase = static_cast<uint32_t>(mesh.vertices.size());
    for (int i = 0; i <= radialSegments; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(radialSegments);
        const float theta = static_cast<float>(2.0 * math::kPi) * u;
        const float nx = std::sin(theta);
        const float nz = std::cos(theta);
        const math::Vec3f n{nx, 0.0f, nz};

        mesh.vertices.push_back({{radius * nx, -hy, radius * nz}, n, {1.0f, 0.0f, 0.0f, 1.0f}, {u * circ, 0.0f}, 0.90f});
        mesh.vertices.push_back({{radius * nx, +hy, radius * nz}, n, {1.0f, 0.0f, 0.0f, 1.0f}, {u * circ, height}, 0.98f});
    }
    for (int i = 0; i < radialSegments; ++i) {
        const uint32_t b0 = sideBase + static_cast<uint32_t>(2 * i);
        const uint32_t t0 = b0 + 1;
        const uint32_t b1 = b0 + 2;
        const uint32_t t1 = b0 + 3;
        mesh.indices.push_back(b0);
        mesh.indices.push_back(b1);
        mesh.indices.push_back(t1);
        mesh.indices.push_back(b0);
        mesh.indices.push_back(t1);
        mesh.indices.push_back(t0);
    }

    // Top (+Y) and bottom (-Y) caps
    for (int i = 0; i < radialSegments; ++i) {
        const float t0 = static_cast<float>(2.0 * math::kPi) * static_cast<float>(i) / static_cast<float>(radialSegments);
        const float t1 = static_cast<float>(2.0 * math::kPi) * static_cast<float>(i + 1) / static_cast<float>(radialSegments);
        const float x0 = radius * std::sin(t0), z0 = radius * std::cos(t0);
        const float x1 = radius * std::sin(t1), z1 = radius * std::cos(t1);

        emitFlatTri(mesh, {0.0f, hy, 0.0f}, {x0, hy, z0}, {x1, hy, z1},
                    {0.0f, 0.0f}, {x0, z0}, {x1, z1}, 1.0f, 0.97f, 0.97f);
        emitFlatTri(mesh, {0.0f, -hy, 0.0f}, {x1, -hy, z1}, {x0, -hy, z0},
                    {0.0f, 0.0f}, {x1, -z1}, {x0, -z0}, 0.85f, 0.85f, 0.85f);
    }

    finalizeSingleSubMesh(mesh, "cylinder", materialName);
    return mesh;
}

MeshData Primitives::makeCone(float radius, float height, int radialSegments, const std::string& materialName) {
    radialSegments = std::max(radialSegments, 3);
    MeshData mesh;
    const float hy = 0.5f * height;
    const float slant = std::sqrt(radius * radius + height * height);
    const float ny = (slant > 1e-6f) ? (radius / slant) : 1.0f;
    const float nr = (slant > 1e-6f) ? (height / slant) : 0.0f;
    const float circ = static_cast<float>(2.0 * math::kPi) * radius;

    for (int i = 0; i < radialSegments; ++i) {
        const float u0 = static_cast<float>(i) / static_cast<float>(radialSegments);
        const float u1 = static_cast<float>(i + 1) / static_cast<float>(radialSegments);
        const float um = 0.5f * (u0 + u1);
        const float t0 = static_cast<float>(2.0 * math::kPi) * u0;
        const float t1 = static_cast<float>(2.0 * math::kPi) * u1;
        const float tm = static_cast<float>(2.0 * math::kPi) * um;

        const math::Vec3f p0{radius * std::sin(t0), -hy, radius * std::cos(t0)};
        const math::Vec3f p1{radius * std::sin(t1), -hy, radius * std::cos(t1)};
        const math::Vec3f apex{0.0f, +hy, 0.0f};

        const math::Vec3f n0 = math::Vec3f{nr * std::sin(t0), ny, nr * std::cos(t0)}.normalized();
        const math::Vec3f n1 = math::Vec3f{nr * std::sin(t1), ny, nr * std::cos(t1)}.normalized();
        const math::Vec3f nm = math::Vec3f{nr * std::sin(tm), ny, nr * std::cos(tm)}.normalized();

        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back({p0, n0, {1.0f, 0.0f, 0.0f, 1.0f}, {u0 * circ, 0.0f}, 0.90f});
        mesh.vertices.push_back({p1, n1, {1.0f, 0.0f, 0.0f, 1.0f}, {u1 * circ, 0.0f}, 0.90f});
        mesh.vertices.push_back({apex, nm, {1.0f, 0.0f, 0.0f, 1.0f}, {um * circ, slant}, 1.0f});
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);

        // Bottom cap (-Y)
        emitFlatTri(mesh, {0.0f, -hy, 0.0f}, p1, p0,
                    {0.0f, 0.0f}, {p1.x, -p1.z}, {p0.x, -p0.z}, 0.85f, 0.85f, 0.85f);
    }

    finalizeSingleSubMesh(mesh, "cone", materialName);
    return mesh;
}

MeshData Primitives::makePrism(int sides, float radius, float height, const std::string& materialName) {
    MeshData mesh = makeFrustum(sides, radius, radius, height, materialName);
    if (!mesh.subMeshes.empty()) {
        mesh.subMeshes[0].name = "prism";
    }
    return mesh;
}

MeshData Primitives::makeFrustum(
    int sides,
    float bottomRadius,
    float topRadius,
    float height,
    const std::string& materialName
) {
    sides = std::max(sides, 3);
    MeshData mesh;
    const float hy = 0.5f * height;
    // Rotate 4-sided frustums by pi/4 so square obelisks/pyramids have axis-aligned flat faces!
    const float phaseOffset = (sides == 4) ? static_cast<float>(0.25 * math::kPi) : 0.0f;

    for (int i = 0; i < sides; ++i) {
        const float t0 = phaseOffset + static_cast<float>(2.0 * math::kPi) * static_cast<float>(i) / static_cast<float>(sides);
        const float t1 = phaseOffset + static_cast<float>(2.0 * math::kPi) * static_cast<float>(i + 1) / static_cast<float>(sides);

        const float sx0 = std::sin(t0), cz0 = std::cos(t0);
        const float sx1 = std::sin(t1), cz1 = std::cos(t1);

        const math::Vec3f b0{bottomRadius * sx0, -hy, bottomRadius * cz0};
        const math::Vec3f b1{bottomRadius * sx1, -hy, bottomRadius * cz1};
        const math::Vec3f a1{topRadius * sx1, +hy, topRadius * cz1};
        const math::Vec3f a0{topRadius * sx0, +hy, topRadius * cz0};

        const float bEdge = (b1 - b0).length();
        const float tEdge = (a1 - a0).length();
        const float sideSlant = ((a0 + a1) * 0.5f - (b0 + b1) * 0.5f).length();
        const float topInset = 0.5f * (bEdge - tEdge);

        emitFlatQuad(
            mesh,
            b0, b1, a1, a0,
            {0.0f, 0.0f}, {bEdge, 0.0f}, {topInset + tEdge, sideSlant}, {topInset, sideSlant},
            0.94f
        );

        if (topRadius > 1e-5f) {
            emitFlatTri(mesh, {0.0f, +hy, 0.0f}, a0, a1,
                        {0.0f, 0.0f}, {a0.x, a0.z}, {a1.x, a1.z}, 1.0f, 0.97f, 0.97f);
        }
        if (bottomRadius > 1e-5f) {
            emitFlatTri(mesh, {0.0f, -hy, 0.0f}, b1, b0,
                        {0.0f, 0.0f}, {b1.x, -b1.z}, {b0.x, -b0.z}, 0.85f, 0.85f, 0.85f);
        }
    }

    finalizeSingleSubMesh(mesh, "frustum", materialName);
    return mesh;
}

} // namespace axiom::geometry
