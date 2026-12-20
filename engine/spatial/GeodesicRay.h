#pragma once

#include "engine/world/WorldState.h"

namespace axiom::spatial {

struct RayQueryOptions {
    double maxDistance = 60.0;
    int maxPortalHops = 4;
    EntityId ignoreEntity = INVALID_ID;
    bool onlyCollidableOrGrabbable = true;
    EntityId ignoreEntity2 = INVALID_ID; // Second side of a straddling object, if present.
};

struct GeodesicRayHit {
    bool hit = false;
    EntityId entityId = INVALID_ID;
    // First surface, or endpoint at maxDistance on an unobstructed ray.
    // INVALID_ID if a traversal limit or invalid query prevented reaching either.
    CellId hitCell = INVALID_ID;
    double totalDistance = 0.0; // Apparent metric arc-length from ray origin
    int portalHops = 0;
    double cumulativeScale = 1.0; // Product of scaleRatio across traversed portals
    int cumulativeParity = +1;    // Product of chiralityFlip across traversed portals

    Vec3d hitPointInHitCell{};
    Vec3d hitNormalInHitCell{0.0, 1.0, 0.0};

    // Maps coordinates/frames in `hitCell` back into `startCell` across the traversed portal chain.
    Mat4d startFromHitCell = Mat4d::identity();
    // Maps coordinates/frames in `startCell` into `hitCell` across the traversed portal chain.
    Mat4d hitCellFromStart = Mat4d::identity();
    // An ordered path distinguishes two views even when their endpoint cells coincide.
    std::vector<PortalId> portalPath;
};

class GeodesicRay {
public:
    // Casts a ray starting in `startCell` at local position `origin` along unit tangent `direction`,
    // seamlessly traversing active PortalEdges and intersecting entity meshes.
    static GeodesicRayHit cast(
        const WorldState& world,
        CellId startCell,
        const Vec3d& origin,
        const Vec3d& direction,
        const RayQueryOptions& options = {}
    );
};

} // namespace axiom::spatial
