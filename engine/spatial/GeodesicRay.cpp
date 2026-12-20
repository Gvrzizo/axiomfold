#include "engine/spatial/GeodesicRay.h"

#include <algorithm>
#include <cmath>

namespace axiom::spatial {

namespace {

bool intersectRayAabb(
    const Vec3d& orig,
    const Vec3d& dir,
    const math::AABB& box,
    double maxT,
    double& outTMin
) {
    if (!box.valid()) {
        return false;
    }
    double tmin = 0.0;
    double tmax = maxT;

    const double bmin[3] = {box.min.x, box.min.y, box.min.z};
    const double bmax[3] = {box.max.x, box.max.y, box.max.z};
    const double ro[3] = {orig.x, orig.y, orig.z};
    const double rd[3] = {dir.x, dir.y, dir.z};

    for (int a = 0; a < 3; ++a) {
        if (std::abs(rd[a]) < 1e-12) {
            if (ro[a] < bmin[a] || ro[a] > bmax[a]) {
                return false;
            }
        } else {
            const double invD = 1.0 / rd[a];
            double t0 = (bmin[a] - ro[a]) * invD;
            double t1 = (bmax[a] - ro[a]) * invD;
            if (t0 > t1) {
                std::swap(t0, t1);
            }
            tmin = std::max(tmin, t0);
            tmax = std::min(tmax, t1);
            if (tmax < tmin) {
                return false;
            }
        }
    }
    outTMin = tmin;
    return true;
}

bool intersectRayTriangle(
    const Vec3d& orig,
    const Vec3d& dir,
    const Vec3d& v0,
    const Vec3d& v1,
    const Vec3d& v2,
    double& outT,
    Vec3d& outGeoNormal
) {
    const Vec3d e1 = v1 - v0;
    const Vec3d e2 = v2 - v0;
    const Vec3d pvec = dir.cross(e2);
    const double det = e1.dot(pvec);
    if (std::abs(det) <= 1e-12) {
        return false;
    }
    const double invDet = 1.0 / det;
    const Vec3d tvec = orig - v0;
    const double u = tvec.dot(pvec) * invDet;
    if (u < -1e-6 || u > 1.0 + 1e-6) {
        return false;
    }
    const Vec3d qvec = tvec.cross(e1);
    const double v = dir.dot(qvec) * invDet;
    if (v < -1e-6 || u + v > 1.0 + 1e-6) {
        return false;
    }
    const double t = e2.dot(qvec) * invDet;
    if (t <= 1e-5) {
        return false;
    }
    outT = t;
    outGeoNormal = e1.cross(e2).normalized();
    if (outGeoNormal.dot(dir) > 0.0) {
        outGeoNormal = -outGeoNormal;
    }
    return true;
}

bool pointInConvexPolygon2D(double x, double y, const std::vector<Vec3f>& poly) {
    if (poly.size() < 3) {
        return false;
    }
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec3f& a = poly[i];
        const Vec3f& b = poly[(i + 1) % poly.size()];
        const double cross = static_cast<double>(b.x - a.x) * (y - static_cast<double>(a.y)) -
                             static_cast<double>(b.y - a.y) * (x - static_cast<double>(a.x));
        if (cross < -1e-4) {
            return false;
        }
    }
    return true;
}

} // namespace

GeodesicRayHit GeodesicRay::cast(
    const WorldState& world,
    CellId startCell,
    const Vec3d& origin,
    const Vec3d& direction,
    const RayQueryOptions& options
) {
    GeodesicRayHit result{};
    if (startCell >= world.cells.size() || options.maxDistance < 0.0 || !std::isfinite(options.maxDistance)) {
        return result;
    }

    CellId currCell = startCell;
    Vec3d currOrig = origin;
    Vec3d currDir = direction.normalized();
    if (currDir.lengthSq() < 0.5) {
        return result;
    }

    double accumulatedStartDist = 0.0;
    double cumulativeScale = 1.0;
    int cumulativeParity = +1;
    Mat4d startFromCurr = Mat4d::identity();
    Mat4d currFromStart = Mat4d::identity();

    for (int hop = 0; hop <= options.maxPortalHops; ++hop) {
        if (currCell >= world.cells.size()) {
            break;
        }
        const double remainingStartDist = std::max(0.0, options.maxDistance - accumulatedStartDist);
        const double maxLocalDist = remainingStartDist * cumulativeScale;

        // 1. Find closest active outgoing portal hit in `currCell`.
        PortalId hitPortalId = INVALID_ID;
        double bestPortalT = maxLocalDist;

        for (PortalId pid : world.cells[currCell].outgoingPortals) {
            if (pid >= world.portals.size()) {
                continue;
            }
            const PortalEdge& edge = world.portals[pid];
            if (!edge.active) {
                continue;
            }

            const Mat4d invSrc = math::invert4x4(edge.srcFrame);
            const Vec3d localO = (invSrc * Vec4d{currOrig.x, currOrig.y, currOrig.z, 1.0}).xyz();
            const Vec3d localD = (invSrc * Vec4d{currDir.x, currDir.y, currDir.z, 0.0}).xyz();

            // Ray must approach from the front (+Z) side moving toward -Z.
            if (localO.z >= -1e-4 && localD.z < -1e-7) {
                const double t = -localO.z / localD.z;
                if (t >= 0.0 && t < bestPortalT) {
                    const double hx = localO.x + t * localD.x;
                    const double hy = localO.y + t * localD.y;
                    if (std::abs(hx) <= edge.halfExtents.x + 1e-4 &&
                        std::abs(hy) <= edge.halfExtents.y + 1e-4 &&
                        pointInConvexPolygon2D(hx, hy, edge.localClipPolygon)) {
                        bestPortalT = t;
                        hitPortalId = pid;
                    }
                }
            }
        }

        // 2. Find closest entity mesh hit in `currCell` closer than `bestPortalT`.
        EntityId bestEntityId = INVALID_ID;
        double bestEntityT = bestPortalT;
        Vec3d bestHitPos{};
        Vec3d bestHitNormal{0.0, 1.0, 0.0};

        for (EntityId eid : world.cells[currCell].entities) {
            if (eid == options.ignoreEntity || eid == options.ignoreEntity2 || eid >= world.entities.size()) {
                continue;
            }
            const Entity& ent = world.entities[eid];
            if (!ent.visible || ent.meshId >= world.meshes.size()) {
                continue;
            }
            if (options.onlyCollidableOrGrabbable && !ent.collidable && !ent.grabbable) {
                continue;
            }

            const Mat4d model = ent.localModelMatrix();
            bool invertible = false;
            const Mat4d invModel = math::invert4x4(model, &invertible);
            if (!invertible) {
                continue;
            }

            const Vec3d localOrig = (invModel * Vec4d{currOrig.x, currOrig.y, currOrig.z, 1.0}).xyz();
            const Vec3d localDirUnnorm = (invModel * Vec4d{currDir.x, currDir.y, currDir.z, 0.0}).xyz();
            const double dirLen = localDirUnnorm.length();
            if (dirLen <= 1e-12) {
                continue;
            }
            const Vec3d localDir = localDirUnnorm * (1.0 / dirLen);
            const double maxModelT = bestEntityT * dirLen;

            const MeshResource& meshRes = world.meshes[ent.meshId];
            double boxTMin = 0.0;
            if (!intersectRayAabb(localOrig, localDir, meshRes.localBounds, maxModelT, boxTMin)) {
                continue;
            }

            const auto& verts = meshRes.data.vertices;
            const auto& indices = meshRes.data.indices;
            double closestModelT = maxModelT;
            Vec3d closestLocalNormal{};
            bool hitAnyTri = false;

            for (const auto& range : meshRes.ranges) {
                if (!intersectRayAabb(localOrig, localDir, range.bounds, closestModelT, boxTMin)) continue;
                for (size_t i = range.first; i < range.end; i += 3) {
                    const Vec3d v0 = verts[indices[i + 0]].position.toDouble();
                    const Vec3d v1 = verts[indices[i + 1]].position.toDouble();
                    const Vec3d v2 = verts[indices[i + 2]].position.toDouble();
                    double triT = 0.0;
                    Vec3d triN{};
                    if (intersectRayTriangle(localOrig, localDir, v0, v1, v2, triT, triN) && triT < closestModelT) {
                        closestModelT = triT;
                        closestLocalNormal = triN;
                        hitAnyTri = true;
                    }
                }
            }

            if (hitAnyTri) {
                const double cellT = closestModelT / dirLen;
                if (cellT < bestEntityT) {
                    bestEntityT = cellT;
                    bestEntityId = eid;
                    bestHitPos = currOrig + currDir * cellT;
                    const Mat4d invModelT = invModel.transposed();
                    bestHitNormal = (invModelT * Vec4d{closestLocalNormal.x, closestLocalNormal.y, closestLocalNormal.z, 0.0})
                                        .xyz()
                                        .normalized();
                    if (bestHitNormal.dot(currDir) > 0.0) {
                        bestHitNormal = -bestHitNormal;
                    }
                }
            }
        }

        if (bestEntityId != INVALID_ID) {
            result.hit = true;
            result.entityId = bestEntityId;
            result.hitCell = currCell;
            result.totalDistance = accumulatedStartDist + (bestEntityT / cumulativeScale);
            result.portalHops = hop;
            result.cumulativeScale = cumulativeScale;
            result.cumulativeParity = cumulativeParity;
            result.hitPointInHitCell = bestHitPos;
            result.hitNormalInHitCell = bestHitNormal;
            result.startFromHitCell = startFromCurr;
            result.hitCellFromStart = currFromStart;
            return result;
        }

        if (hitPortalId == INVALID_ID) {
            result.hitCell = currCell;
            result.hitPointInHitCell = currOrig + currDir * maxLocalDist;
            result.totalDistance = options.maxDistance;
            result.portalHops = hop;
            result.cumulativeScale = cumulativeScale;
            result.cumulativeParity = cumulativeParity;
            result.startFromHitCell = startFromCurr;
            result.hitCellFromStart = currFromStart;
            return result;
        }
        if (hop == options.maxPortalHops) {
            break;
        }

        // 3. Traverse `hitPortalId` into `edge.dstCell`.
        const PortalEdge& edge = world.portals[hitPortalId];
        result.portalPath.push_back(hitPortalId);
        const Vec3d portalHitPoint = currOrig + currDir * bestPortalT;
        accumulatedStartDist += bestPortalT / cumulativeScale;

        const Vec4d dstPos4 = edge.srcToDstMatrix * Vec4d{portalHitPoint.x, portalHitPoint.y, portalHitPoint.z, 1.0};
        const Vec4d dstDir4 = edge.srcToDstMatrix * Vec4d{currDir.x, currDir.y, currDir.z, 0.0};

        currCell = edge.dstCell;
        currDir = dstDir4.xyz().normalized();
        cumulativeScale *= edge.scaleRatio;
        // Charge the seam epsilon to the same distance budget as the ray segments.
        const double seamAdvance = std::min(1e-4, (options.maxDistance - accumulatedStartDist) * cumulativeScale);
        currOrig = dstPos4.xyz() + currDir * seamAdvance;
        accumulatedStartDist += seamAdvance / cumulativeScale;
        cumulativeParity *= edge.chiralityFlip;
        startFromCurr = startFromCurr * edge.dstToSrcMatrix;
        currFromStart = edge.srcToDstMatrix * currFromStart;
    }

    return {};
}

} // namespace axiom::spatial
