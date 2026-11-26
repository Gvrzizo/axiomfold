#include "engine/spatial/PortalSweep.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace axiom::spatial {

namespace {

struct Tri3D {
    Vec3d a;
    Vec3d b;
    Vec3d c;
};

// Exact closest point on triangle (a, b, c) to query point p (Ericson, Real-Time Collision Detection 5.1.5).
Vec3d closestPointOnTriangle(const Vec3d& p, const Vec3d& a, const Vec3d& b, const Vec3d& c) {
    const Vec3d ab = b - a;
    const Vec3d ac = c - a;
    const Vec3d ap = p - a;
    const double d1 = ab.dot(ap);
    const double d2 = ac.dot(ap);
    if (d1 <= 0.0 && d2 <= 0.0) return a;

    const Vec3d bp = p - b;
    const double d3 = ab.dot(bp);
    const double d4 = ac.dot(bp);
    if (d3 >= 0.0 && d4 <= d3) return b;

    const double vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) {
        const double v = d1 / (d1 - d3);
        return a + ab * v;
    }

    const Vec3d cp = p - c;
    const double d5 = ab.dot(cp);
    const double d6 = ac.dot(cp);
    if (d6 >= 0.0 && d5 <= d6) return c;

    const double vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) {
        const double w = d2 / (d2 - d6);
        return a + ac * w;
    }

    const double va = d3 * d6 - d5 * d4;
    if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) {
        const double w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + (c - b) * w;
    }

    const double denom = 1.0 / (va + vb + vc);
    const double v = vb * denom;
    const double w = vc * denom;
    return a + ab * v + ac * w;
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
        if (cross < -1e-3) {
            return false;
        }
    }
    return true;
}

void collectCandidateTriangles(
    const WorldState& world,
    CellId cellId,
    const Mat4d& cellToWorking,
    const Vec3d& queryMin,
    const Vec3d& queryMax,
    EntityId ignoreEntity,
    std::vector<Tri3D>& outTris
) {
    if (cellId >= world.cells.size()) {
        return;
    }

    for (EntityId eid : world.cells[cellId].entities) {
        if (eid == ignoreEntity || eid >= world.entities.size()) {
            continue;
        }
        const Entity& ent = world.entities[eid];
        if (!ent.visible || !ent.collidable || ent.meshId >= world.meshes.size()) {
            continue;
        }

        const Mat4d M = cellToWorking * ent.localModelMatrix();
        const MeshResource& meshRes = world.meshes[ent.meshId];
        if (!meshRes.localBounds.valid()) {
            continue;
        }

        // Broadphase transformed 8-corner AABB check against capsule query box.
        const Vec3f bmin = meshRes.localBounds.min;
        const Vec3f bmax = meshRes.localBounds.max;
        Vec3d wMin{1e30, 1e30, 1e30};
        Vec3d wMax{-1e30, -1e30, -1e30};
        for (int mask = 0; mask < 8; ++mask) {
            const Vec4d c{
                (mask & 1) ? bmax.x : bmin.x,
                (mask & 2) ? bmax.y : bmin.y,
                (mask & 4) ? bmax.z : bmin.z,
                1.0,
            };
            const Vec3d wc = (M * c).xyz();
            wMin.x = std::min(wMin.x, wc.x);
            wMin.y = std::min(wMin.y, wc.y);
            wMin.z = std::min(wMin.z, wc.z);
            wMax.x = std::max(wMax.x, wc.x);
            wMax.y = std::max(wMax.y, wc.y);
            wMax.z = std::max(wMax.z, wc.z);
        }

        if (wMax.x < queryMin.x || wMin.x > queryMax.x ||
            wMax.y < queryMin.y || wMin.y > queryMax.y ||
            wMax.z < queryMin.z || wMin.z > queryMax.z) {
            continue;
        }

        const auto& verts = meshRes.data.vertices;
        const auto& indices = meshRes.data.indices;
        for (size_t i = 0; i + 2 < indices.size(); i += 3) {
            const Vec3f& p0 = verts[indices[i + 0]].position;
            const Vec3f& p1 = verts[indices[i + 1]].position;
            const Vec3f& p2 = verts[indices[i + 2]].position;

            const Vec3d a = (M * Vec4d{p0.x, p0.y, p0.z, 1.0}).xyz();
            const Vec3d b = (M * Vec4d{p1.x, p1.y, p1.z, 1.0}).xyz();
            const Vec3d c = (M * Vec4d{p2.x, p2.y, p2.z, 1.0}).xyz();

            const double tMinX = std::min({a.x, b.x, c.x});
            const double tMaxX = std::max({a.x, b.x, c.x});
            const double tMinY = std::min({a.y, b.y, c.y});
            const double tMaxY = std::max({a.y, b.y, c.y});
            const double tMinZ = std::min({a.z, b.z, c.z});
            const double tMaxZ = std::max({a.z, b.z, c.z});

            if (tMaxX < queryMin.x || tMinX > queryMax.x ||
                tMaxY < queryMin.y || tMinY > queryMax.y ||
                tMaxZ < queryMin.z || tMinZ > queryMax.z) {
                continue;
            }
            outTris.push_back({a, b, c});
        }
    }
}

} // namespace

void PortalSweep::stepCapsule(
    const WorldState& world,
    CapsuleState& state,
    double dt,
    EntityId ignoreEntity
) {
    state.crossedPortalThisStep = false;
    if (dt <= 0.0 || state.pose.cell >= world.cells.size()) {
        return;
    }

    double radius = state.baseRadius * state.pose.uniformScale;
    double height = state.baseHeight * state.pose.uniformScale;
    const double totalDisp = (state.velocity * dt).length();
    const int numSubsteps = std::clamp(static_cast<int>(std::ceil(totalDisp / std::max(0.25 * radius, 0.02))), 1, 8);
    const double subDt = dt / static_cast<double>(numSubsteps);

    bool groundedAny = false;

    for (int step = 0; step < numSubsteps; ++step) {
        if (state.pose.cell >= world.cells.size()) {
            break;
        }
        radius = state.baseRadius * state.pose.uniformScale;
        height = state.baseHeight * state.pose.uniformScale;
        const double waistH = 0.5 * height;

        const Vec3d prevFeet = state.pose.frame.col(3).xyz();
        Vec3d feet = prevFeet + state.velocity * subDt;

        const double pad = radius * 2.2;
        const Vec3d qMin{
            std::min(prevFeet.x, feet.x) - pad,
            std::min(prevFeet.y, feet.y) - radius,
            std::min(prevFeet.z, feet.z) - pad,
        };
        const Vec3d qMax{
            std::max(prevFeet.x, feet.x) + pad,
            std::max(prevFeet.y, feet.y) + height + radius,
            std::max(prevFeet.z, feet.z) + pad,
        };

        std::vector<Tri3D> candidateTris;
        candidateTris.reserve(128);
        collectCandidateTriangles(world, state.pose.cell, Mat4d::identity(), qMin, qMax, ignoreEntity, candidateTris);

        // Include cross-portal geometry from adjacent active portals near the player.
        for (PortalId pid : world.cells[state.pose.cell].outgoingPortals) {
            if (pid >= world.portals.size()) continue;
            const PortalEdge& edge = world.portals[pid];
            if (!edge.active) continue;

            const Mat4d invSrc = math::invert4x4(edge.srcFrame);
            const Vec3d localWaist = (invSrc * Vec4d{feet.x, feet.y + waistH, feet.z, 1.0}).xyz();
            if (std::abs(localWaist.z) < radius * 3.5 &&
                std::abs(localWaist.x) < edge.halfExtents.x + radius * 1.5 &&
                std::abs(localWaist.y) < edge.halfExtents.y + height) {
                collectCandidateTriangles(
                    world, edge.dstCell, edge.dstToSrcMatrix, qMin, qMax, ignoreEntity, candidateTris
                );
            }
        }

        // Overlapping vertical sphere stack representing the player capsule.
        const double sphereOffsets[4] = {
            radius,
            radius + (height - 2.0 * radius) * 0.33,
            radius + (height - 2.0 * radius) * 0.67,
            height - radius,
        };
        const double maxStepUp = 0.42 * state.pose.uniformScale;

        for (int iter = 0; iter < 3; ++iter) {
            for (const Tri3D& tri : candidateTris) {
                for (int sIdx = 0; sIdx < 4; ++sIdx) {
                    const Vec3d center{feet.x, feet.y + sphereOffsets[sIdx], feet.z};
                    const Vec3d cp = closestPointOnTriangle(center, tri.a, tri.b, tri.c);
                    const Vec3d diff = center - cp;
                    const double distSq = diff.lengthSq();
                    if (distSq >= radius * radius || distSq <= 1e-18) {
                        continue;
                    }

                    const double dist = std::sqrt(distSq);
                    const Vec3d normal = diff * (1.0 / dist);
                    const double pen = radius - dist;

                    // Step-up assist: if low shin contact hits a ledge <= maxStepUp and upper torso is clear, lift gently.
                    if (sIdx == 0 && normal.y > -0.15 && normal.y < 0.55 && (cp.y - feet.y) > 0.02 && (cp.y - feet.y) <= maxStepUp) {
                        // Verify headroom at lifted position
                        const double lift = (cp.y - feet.y) + 0.01;
                        bool blockedAbove = false;
                        const Vec3d headTest{feet.x, feet.y + lift + sphereOffsets[3], feet.z};
                        for (const Tri3D& other : candidateTris) {
                            const Vec3d hcp = closestPointOnTriangle(headTest, other.a, other.b, other.c);
                            if ((headTest - hcp).lengthSq() < (radius * 0.92) * (radius * 0.92)) {
                                blockedAbove = true;
                                break;
                            }
                        }
                        if (!blockedAbove) {
                            feet.y += lift;
                            groundedAny = true;
                            if (state.velocity.y < 0.0) {
                                state.velocity.y = 0.0;
                            }
                            continue;
                        }
                    }

                    feet += normal * pen;

                    if (normal.y >= 0.55) {
                        groundedAny = true;
                        if (state.velocity.y < 0.0) {
                            state.velocity.y = 0.0;
                        }
                    } else if (normal.y <= -0.55) {
                        if (state.velocity.y > 0.0) {
                            state.velocity.y = 0.0;
                        }
                    } else {
                        // Horizontal wall slide
                        Vec3d horizN{normal.x, 0.0, normal.z};
                        if (horizN.lengthSq() > 1e-8) {
                            horizN = horizN.normalized();
                            const double vn = state.velocity.dot(horizN);
                            if (vn < 0.0) {
                                state.velocity -= horizN * vn;
                            }
                        }
                    }
                }
            }
        }

        // Commit updated feet position onto pose.frame while preserving orientation columns.
        const double K = world.cells[state.pose.cell].curvatureK;
        Mat4d rotOnly = state.pose.frame;
        rotOnly.setCol(3, {0.0, 0.0, 0.0, 1.0});
        state.pose.frame = math::orthonormalizeFrame(K, math::makePoseFrame(K, feet, rotOnly));

        // Check seamless portal plane crossing (prevLocal.z > 0 -> currLocal.z <= 0).
        const double eyeOffset = state.baseEyeHeight * state.pose.uniformScale;
        const Vec3d prevEye = prevFeet + Vec3d{0.0, eyeOffset, 0.0};
        const Vec3d currEye = feet + Vec3d{0.0, eyeOffset, 0.0};

        for (PortalId pid : world.cells[state.pose.cell].outgoingPortals) {
            if (pid >= world.portals.size()) continue;
            const PortalEdge& edge = world.portals[pid];
            if (!edge.active) continue;

            // Player must physically fit inside the portal opening to walk through!
            if (edge.halfExtents.x < radius * 0.85 || edge.halfExtents.y < height * 0.35) {
                continue;
            }

            const Mat4d invSrc = math::invert4x4(edge.srcFrame);
            const Vec3d lp0 = (invSrc * Vec4d{prevEye.x, prevEye.y, prevEye.z, 1.0}).xyz();
            const Vec3d lp1 = (invSrc * Vec4d{currEye.x, currEye.y, currEye.z, 1.0}).xyz();

            if (lp0.z > 0.0 && lp1.z <= 0.0) {
                const double denom = lp0.z - lp1.z;
                const double alpha = (denom > 1e-9) ? (lp0.z / denom) : 0.5;
                const double crossX = lp0.x + alpha * (lp1.x - lp0.x);
                const double crossY = lp0.y + alpha * (lp1.y - lp0.y);

                if (pointInConvexPolygon2D(crossX, crossY, edge.localClipPolygon)) {
                    const double dstK = (edge.dstCell < world.cells.size()) ? world.cells[edge.dstCell].curvatureK : 0.0;
                    // Extract unscaled rotation + position transform across portal
                    const double invS = (std::abs(edge.scaleRatio) > 1e-9) ? (1.0 / edge.scaleRatio) : 1.0;
                    Mat4d rawDst = edge.srcToDstMatrix * state.pose.frame;
                    // Remove uniform scale from tangent columns before M_K orthonormalization
                    for (int c = 0; c < 3; ++c) {
                        const Vec4d col = rawDst.col(c) * invS;
                        rawDst.setCol(c, col);
                    }
                    state.pose.cell = edge.dstCell;
                    state.pose.uniformScale *= edge.scaleRatio;
                    state.pose.parity *= edge.chiralityFlip;
                    state.pose.frame = math::orthonormalizeFrame(dstK, rawDst);

                    const Vec4d vDst = edge.srcToDstMatrix * Vec4d{state.velocity.x, state.velocity.y, state.velocity.z, 0.0};
                    state.velocity = vDst.xyz();
                    state.crossedPortalThisStep = true;
                    state.lastCrossedPortal = pid;
                    break;
                }
            }
        }
    }

    state.grounded = groundedAny;
}

} // namespace axiom::spatial
