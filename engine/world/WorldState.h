#pragma once

#include "engine/geometry/MeshData.h"
#include "engine/io/ObjCodec.h"
#include "engine/math/LinearAlgebra.h"

#include <cstdint>
#include <string>
#include <vector>

namespace axiom {

using Vec2f = math::Vec2f;
using Vec3f = math::Vec3f;
using Vec4f = math::Vec4f;
using Vec3d = math::Vec3d;
using Vec4d = math::Vec4d;
using Mat4d = math::Mat4d;

using CellId = uint32_t;
using EntityId = uint32_t;
using PortalId = uint32_t;
using MeshId = uint32_t;
using MaterialId = uint32_t;

constexpr uint32_t INVALID_ID = 0xFFFFFFFFu;

// Spatial cell: Euclidean room (K=0), hyperbolic hall (K<0), or hyperspherical shrine (K>0).
struct Cell {
    CellId id = 0;
    std::string name = "cell";
    double curvatureK = 0.0; // Continuous curvature parameter K in [-1.5, +1.5], K=0 is Euclidean
    Vec3f ambientColor{0.18f, 0.20f, 0.24f};
    Vec3f fogColor{0.06f, 0.07f, 0.09f};
    float fogDensity = 0.025f;
    std::vector<PortalId> outgoingPortals;
    std::vector<EntityId> entities;
    // Opt-in daylight for Euclidean cells. The direction points toward the sun in cell space.
    bool daylight = false;
    Vec3f sunDirection{-0.53f, 0.76f, 0.38f};
    uint32_t sunShadowSize = 0; // 0 disables the static depth map, keeping directional light.
};

// Authoritative pose of an entity or camera in the piecewise constant-curvature manifold.
struct ManifoldPose {
    CellId cell = 0;
    Mat4d frame = Mat4d::identity(); // Satisfies frame^T * M_K * frame = M_K; col(3) is p in M_K
    double uniformScale = 1.0;       // Physical scale s > 0 modified by Sim(3) portals or forced perspective
    int parity = +1;                 // +1 right-handed, -1 mirror-flipped across Moebius portal
};

// Directed portal adjacency edge connecting srcCell to dstCell.
// Convention: both `srcFrame` (in srcCell) and `dstFrame` (in dstCell) have local +X right,
// +Y up, and +Z pointing into their respective room interiors (front viewer side z_local > 0).
struct PortalEdge {
    PortalId id = INVALID_ID;
    PortalId twinId = INVALID_ID;
    CellId srcCell = 0;
    CellId dstCell = 0;
    Mat4d srcFrame = Mat4d::identity();
    Mat4d dstFrame = Mat4d::identity();
    Mat4d dstToSrcMatrix = Mat4d::identity(); // Virtual camera: V_next = V_curr * dstToSrcMatrix
    Mat4d srcToDstMatrix = Mat4d::identity(); // Entity/ray crossing: p_dst = srcToDstMatrix * p_src
    Vec2f halfExtents{1.0f, 1.5f};
    std::vector<Vec3f> localClipPolygon; // Convex CCW polygon in portal local XY plane (z = 0)
    double scaleRatio = 1.0;
    int chiralityFlip = +1; // +1 orientation-preserving, -1 Moebius mirror portal
    bool active = true;
    bool sightlineLocked = false;

    void recomputeMatrices();
};

// Procedural metric-grid & architectural surface material.
struct Material {
    MaterialId id = 0;
    std::string name = "default";
    Vec3f baseColor{0.86f, 0.87f, 0.90f};
    Vec3f gridColor{0.26f, 0.29f, 0.35f};
    Vec3f emissiveColor{0.0f, 0.0f, 0.0f};
    float gridSpacing = 1.0f;    // Major grid spacing in meters
    float gridLineWidth = 0.024f;
    float gridStrength = 0.60f;  // 0 = smooth surface, >0 = analytical anti-aliased metric grid
    float specularStrength = 0.22f;
    float shininess = 32.0f;
    bool unlit = false;
    float horizonRadius = 0.0f; // Optional ocean fade radius from the local XZ origin, in cell units.
    bool surveyGlass = false;   // Only the visible pane projects the outlines of tread surfaces behind it.
};

struct PointLight {
    CellId cell = 0;
    Vec3f position{0.0f, 4.2f, 0.0f};
    Vec3f color{1.0f, 0.98f, 0.94f};
    float intensity = 1.35f;
    float range = 22.0f;
};

struct MeshResource {
    MeshId id = 0;
    std::string name = "mesh";
    geometry::MeshData data;
    math::AABB localBounds{};
    uint32_t generation = 1; // Incremented whenever CPU mesh data is dynamically rebuilt

    // Coalescing by material for rendering can put an entire room into
    // one mesh. Keep small consecutive ranges for spatial queries. No
    // reordering: contacts and equal-distance hits retain their old order.
    struct Range {
        math::AABB bounds;
        uint32_t first, end; // Index offsets, end exclusive.
    };
    std::vector<Range> ranges;
    void recomputeBounds();
};

enum class InteractionFeedback { None, Hover, Held, Blocked, Release, Lost };

struct Entity {
    EntityId id = 0;
    std::string name = "entity";
    ManifoldPose pose{};
    MeshId meshId = INVALID_ID;
    MaterialId materialId = INVALID_ID; // Fallback/override material when submesh material isn't mapped
    Vec3f localScale{1.0f, 1.0f, 1.0f};
    bool visible = true;
    bool collidable = true;
    bool grabbable = false;
    bool castHighlight = false;   // Hovered or held by player
    bool isCeilingShell = false;  // Auto-cutaway roof in Architect Orbit camera
    bool isOuterWallShell = false;// Auto-cutaway back-facing perimeter wall in Architect Orbit camera
    uint32_t gameplayTag = 0;
    bool castsSunShadow = true; // Exclude moving objects and distant scenery from the static map.
    bool backdrop = false;      // Distant scenery, excluded from orbit framing and sun shadow bounds.
    InteractionFeedback feedback = InteractionFeedback::None;
    float feedbackStrength = 1.0f; // 0..1, including fades controlled by gameplay time.

    Mat4d localModelMatrix() const;
};

class WorldState {
public:
    std::vector<Cell> cells;
    std::vector<MeshResource> meshes;
    std::vector<Material> materials;
    std::vector<Entity> entities;
    std::vector<PortalEdge> portals;
    std::vector<PointLight> lights;

    void clear();

    CellId addCell(const std::string& name, double curvatureK = 0.0);
    MeshId addMesh(const std::string& name, geometry::MeshData meshData);
    void updateMesh(MeshId id, geometry::MeshData newMeshData);

    MaterialId addMaterial(const Material& mat);
    MaterialId findMaterialByName(const std::string& name) const;

    EntityId addEntity(const Entity& entityProto);
    void relocateEntityCell(EntityId entityId, CellId newCell);

    PointLight& addLight(const PointLight& light);

    // Creates a single directed portal edge and registers it in `srcCell.outgoingPortals`.
    PortalId addPortalEdge(
        CellId srcCell,
        CellId dstCell,
        const Mat4d& srcFrame,
        const Mat4d& dstFrame,
        const Vec2f& halfExtents,
        const std::vector<Vec3f>& clipPoly = {},
        double scaleRatio = 1.0,
        int chiralityFlip = +1,
        bool active = true
    );

    // Creates a symmetric bidirectional portal pair (edgeA <-> edgeB) and returns {edgeA, edgeB}.
    std::pair<PortalId, PortalId> addPortalPair(
        CellId cellA,
        CellId cellB,
        const Mat4d& frameInA,
        const Mat4d& frameInB,
        const Vec2f& halfExtentsA,
        const std::vector<Vec3f>& clipPolyA = {},
        double scaleRatioAToB = 1.0,
        int chiralityFlip = +1,
        bool active = true
    );

    // Collects all visible geometry in `cellId` into a unified multi-submesh MeshData + ObjMaterial list
    // for instant Wavefront .obj + .mtl export from the Architect Overlay.
    void bakeCellForObjExport(
        CellId cellId,
        geometry::MeshData& outMesh,
        std::vector<io::ObjMaterial>& outMaterials
    ) const;

private:
    // Monotonically increasing across `clear()` so GPU mesh caches never alias stale MeshIds across level loads!
    uint32_t nextMeshGeneration_ = 1;
};

} // namespace axiom
