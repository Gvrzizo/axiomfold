#pragma once

#include "engine/math/LinearAlgebra.h"

#include <cstdint>
#include <string>
#include <vector>

namespace axiom::geometry {

struct Vertex {
    math::Vec3f position{};
    math::Vec3f normal{0.0f, 1.0f, 0.0f};
    math::Vec4f tangent{1.0f, 0.0f, 0.0f, 1.0f};
    math::Vec2f uv{};
    float cavityAO = 1.0f;
};

struct SubMesh {
    std::string name = "default";
    std::string materialName = "default";
    uint32_t indexOffset = 0;
    uint32_t indexCount = 0;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<SubMesh> subMeshes;

    bool empty() const { return vertices.empty() || indices.empty(); }
    size_t triangleCount() const { return indices.size() / 3; }

    // Boundary and hard-fold edges, welded across per-face UV/normal seams.
    // Optional drafting filters operate on actual triangle normals and
    // inscribed radii. The returned faces can be used for a matching wash.
    std::vector<uint32_t> structuralEdges(float minNormalY = -1.01f, float minRadius = 0,
                                          std::vector<uint32_t>* faces = nullptr) const;
    math::AABB computeBounds() const;

    // Recomputes smooth/area-weighted normals (when needed) and orthonormal tangents.
    void recomputeNormals(bool recomputeTangentsToo = true);
    void recomputeTangents();

    // Appends `other` transformed by `transform` (automatically flips triangle winding if det < 0).
    void append(
        const MeshData& other,
        const math::Mat4d& transform = math::Mat4d::identity(),
        const std::string& subMeshNameOverride = "",
        const std::string& materialNameOverride = ""
    );
};

// Keep dot(plane, [position,1]) >= 0 in mesh space. No cap at the cut:
// the complementary surface continues in the adjacent cell.
MeshData clipMesh(const MeshData& mesh, const math::Vec4d& plane);

} // namespace axiom::geometry
