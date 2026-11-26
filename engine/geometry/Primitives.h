#pragma once

#include "engine/geometry/MeshData.h"

#include <string>

namespace axiom::geometry {

// Six canonical procedural primitive classes required by AXIOM // FOLD M1:
//   1. Box (hexahedron / cuboid)
//   2. Sphere (UV sphere)
//   3. Cylinder
//   4. Cone
//   5. Prism (regular N-sided polygonal prism, N >= 3)
//   6. Frustum (regular N-sided polygonal frustum / truncated pyramid, N >= 3)
// All primitives are centered at local origin (0, 0, 0) with outward CCW triangle winding
// and metric-proportional UVs.
struct Primitives {
    static MeshData makeBox(
        float width = 1.0f,
        float height = 1.0f,
        float depth = 1.0f,
        const std::string& materialName = "default"
    );

    static MeshData makeSphere(
        float radius = 0.5f,
        int slices = 24,
        int stacks = 16,
        const std::string& materialName = "default"
    );

    static MeshData makeCylinder(
        float radius = 0.5f,
        float height = 1.0f,
        int radialSegments = 24,
        const std::string& materialName = "default"
    );

    static MeshData makeCone(
        float radius = 0.5f,
        float height = 1.0f,
        int radialSegments = 24,
        const std::string& materialName = "default"
    );

    static MeshData makePrism(
        int sides = 6,
        float radius = 0.5f,
        float height = 1.0f,
        const std::string& materialName = "default"
    );

    static MeshData makeFrustum(
        int sides = 4,
        float bottomRadius = 0.6f,
        float topRadius = 0.35f,
        float height = 1.0f,
        const std::string& materialName = "default"
    );
};

} // namespace axiom::geometry
