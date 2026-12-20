#include "engine/spatial/PortalSweep.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace axiom::spatial {

namespace {

constexpr double walkableY = 0.55;
constexpr double stepHeight = 0.42;

struct Tri3D {
    Vec3d a, b, c;
    Vec3d normal;
};

// Intersect a vertical line with the triangle expanded by the capsule radius.
// The result is the interval of sphere-centre heights that touch this triangle.
// A capsule overlaps iff its vertical axis segment overlaps that interval.
struct Hit {
    double y;
    Vec3d normal;
};
struct Span {
    Hit low{1e30, {}};
    Hit high{-1e30, {}};
};

Vec3d horizontal(Vec3d v) { return {v.x, 0, v.z}; }

Span sphereSpan(const Tri3D& tri, Vec3d at, double radius) {
    Span span;
    auto include = [&](double y, Vec3d normal) {
        if (y < span.low.y) span.low = {y, normal};
        if (y > span.high.y) span.high = {y, normal};
    };

    // Interior: intersect the two parallel offset planes, keeping only hits
    // whose contact point projects inside the triangle.
    const Vec3d n = tri.normal;
    if (std::abs(n.y) > 1e-10) {
        for (double sign : {-1., 1.}) {
            const Vec3d shift = n * (sign * radius);
            Vec3d p = at - shift;
            p.y += n.dot(tri.a - p) / n.y;
            if ((tri.b - tri.a).cross(p - tri.a).dot(n) >= 0 &&
                (tri.c - tri.b).cross(p - tri.b).dot(n) >= 0 &&
                (tri.a - tri.c).cross(p - tri.c).dot(n) >= 0) {
                include(p.y + shift.y, n * sign);
            }
        }
    }

    // Boundary: vertex spheres and the cylinders along each finite edge.
    // At the closest projected point on an edge, the remaining radius in
    // the vertical section is h. Its vertical extent grows by 1 / cos(slope).
    auto edge = [&](Vec3d a, Vec3d b) {
        const Vec3d offset = horizontal(at - a);
        const double r2 = radius * radius;
        if (offset.lengthSq() < r2) {
            const double h = std::sqrt(r2 - offset.lengthSq());
            include(a.y + h, {offset.x / radius, h / radius, offset.z / radius});
            include(a.y - h, {offset.x / radius, -h / radius, offset.z / radius});
        }
        const Vec3d d = b - a;
        const double dxz2 = horizontal(d).lengthSq();
        if (dxz2 < 1e-20) return; // A vertical edge is bounded by its two endpoints.
        const double t = offset.dot(d) / dxz2;
        const Vec3d flat = offset - horizontal(d) * t;
        const double h2 = r2 - flat.lengthSq();
        if (h2 <= 0) return;
        const double dy = std::sqrt(h2 * d.lengthSq() / dxz2);
        for (double side : {-dy, dy}) {
            const double u = t + side * d.y / d.lengthSq();
            if (u < 0 || u > 1) continue;
            const double y = a.y + t * d.y + side;
            const Vec3d center{at.x, y, at.z};
            include(y, (center - (a + d * u)) / radius);
        }
    };
    edge(tri.a, tri.b);
    edge(tri.b, tri.c);
    edge(tri.c, tri.a);
    return span;
}

struct Clearance {
    double floor = -1e30;
    Vec3d floorNormal{};
    double ceiling = 1e30;
    double support = -1e30;
    double tread = -1e30;
    Vec3d treadNormal{};
};

struct Contacts {
    const std::vector<Tri3D>& tris;
    double radius, height, epsilon;

    // Bounds on feet height at this XZ. Only a genuinely walkable face can
    // supply a tread. In particular a vertical wall's triangle seams cannot.
    Clearance at(Vec3d pos, double stepLimit, bool initial = false) const {
        Clearance result;
        for (const auto& tri : tris) {
            const Span s = sphereSpan(tri, pos, radius);
            const double bottom = s.low.y - height + radius;
            const double top = s.high.y - radius;
            if (bottom >= pos.y - epsilon) {
                result.ceiling = std::min(result.ceiling, bottom);
                continue;
            }
            // A body already intersecting a newly activated collider must not
            // be teleported onto its roof. Only a checked step can raise it.
            if (initial && top > pos.y + epsilon) continue;
            if (top > result.floor) {
                result.floor = top;
                result.floorNormal = s.high.normal;
            }
            const double surface = s.high.y - radius * s.high.normal.y;
            // At the common rim of a landing and a ramp, both triangles
            // support the cap at exactly the same height. Keep the inclined
            // normal for descent, independently of traversal/rounding order.
            const bool tied = std::abs(top-result.support)<1.e-7;
            const bool higher = tied ? std::abs(tri.normal.y)<result.treadNormal.y : top>result.support;
            if (std::abs(tri.normal.y) >= walkableY && higher &&
                (top <= pos.y + epsilon || surface <= stepLimit + epsilon)) {
                result.support = top;
                result.tread = surface;
                result.treadNormal = tri.normal.y >= 0 ? tri.normal : -tri.normal;
            }
        }
        return result;
    }

    // Only called for blocked motion. Find the first contact along this
    // substep and preserve travel tangent to it, including around jambs.
    Vec3d slide(Vec3d pos, Vec3d move, Vec3d& velocity, double supportedFeet) const {
        double fraction = 1;
        Vec3d normal;
        const double foot = pos.y + radius + epsilon;
        const double head = pos.y + height - radius - epsilon;
        auto overlaps = [&](const Span& s) { return s.high.y > foot && s.low.y < head; };
        for (const auto& tri : tris) {
            Span hit = sphereSpan(tri, pos + move * fraction, radius);
            if (!overlaps(hit)) continue;
            // A horizontal probe meets an ascending tread (including its
            // vertical lip) before the rail that actually blocks the step.
            // Ignore intervals already below the feet on a verified support.
            if (hit.high.y - radius <= supportedFeet + epsilon) continue;
            double lo = 0, hi = fraction;
            for (int i = 0; i < 18; ++i) {
                const double mid = 0.5 * (lo + hi);
                const Span s = sphereSpan(tri, pos + move * mid, radius);
                if (overlaps(s)) {
                    hit = s;
                    hi = mid;
                } else {
                    lo = mid;
                }
            }
            fraction = lo;
            const Hit& near = hit.high.y - foot < head - hit.low.y ? hit.high : hit.low;
            normal = horizontal(near.normal).normalized();
        }
        const double into = move.dot(normal);
        if (into >= 0) return {};
        velocity -= normal * std::min(0., velocity.dot(normal));
        return move - normal * (into * (1 - fraction) - epsilon);
    }

    Vec3d move(Vec3d start, CapsuleState& state, double dt, double maxStep) const {
        Vec3d pos = start;
        Clearance space = at(pos, pos.y, true);
        const bool canStep = state.grounded && state.velocity.y <= 0 &&
                             std::abs(space.support - pos.y) <= epsilon;
        const auto previousTread = space.treadNormal;
        Vec3d travel = horizontal(state.velocity) * dt;
        // At a bend the body can touch both railing segments and their
        // common edge. Leave room for a final clearance check after sliding.
        const int trials = previousTread.y < 1. - 1e-8 && canStep ? 6 : 3;
        for (int i = 0; i < trials && travel.lengthSq() > epsilon * epsilon; ++i) {
            const Vec3d target = start + travel;
            const Clearance next = at(target, start.y + maxStep);
            const bool clear = next.floor <= start.y + epsilon;
            // One trial from the original feet, never a lift per contact.
            // Require clearance through the rise at both ends, including
            // the full tread height while rolling over the rounded rim.
            const bool step = canStep && next.floor <= start.y + maxStep + epsilon &&
                              next.floor <= next.support + epsilon &&
                              next.tread <= std::min(space.ceiling, next.ceiling) + epsilon;
            if (clear || step) {
                pos = target;
                space = next;
                break;
            }
            // Only use support for the slide direction. Recheck headroom
            // and rise at the adjusted destination before accepting motion.
            const double supported = canStep && next.tread <= space.ceiling + epsilon ?
                                     next.support : start.y;
            travel = slide(start, travel, state.velocity, supported);
        }

        double desired = start.y + state.velocity.y * dt;
        // A grounded walker descends a ramp along its tangent. Without this
        // gravity repeatedly launches very short ballistic arcs. Use the
        // actual tread normals, never the rounded contact at a cliff edge.
        if (canStep && desired > space.floor && space.floorNormal.y >= walkableY &&
            space.support >= space.floor - epsilon) {
            const auto delta = horizontal(pos - start);
            auto drop = [&](Vec3d n) { return n.y >= walkableY ? delta.dot(n) / n.y : 0.; };
            const double descent = std::max(drop(previousTread), drop(space.treadNormal));
            if (descent > 0 && start.y - space.floor <= descent + epsilon) desired = space.floor;
        }
        // At a glancing landing the lower cap can touch the outer rim of a
        // ledge well below its top. Slide down its tangent instead of granting
        // a new jump (or a step-up) while suspended on the side.
        if (!canStep && desired < space.floor && space.floorNormal.y < walkableY) {
            const Vec3d outward = horizontal(space.floorNormal);
            const double push = (space.floor - desired) * space.floorNormal.y / outward.lengthSq();
            const Vec3d slip = pos + outward * (push + epsilon);
            const Clearance lower = at(slip, start.y);
            if (lower.floor < space.floor) {
                pos = slip;
                space = lower;
            }
        }
        state.grounded = false;
        if (state.velocity.y <= 0 && desired <= space.floor + epsilon) {
            pos.y = space.floor;
            state.grounded = space.support >= space.floor - epsilon && (canStep || space.floorNormal.y >= walkableY);
            state.velocity.y = 0;
        } else if (state.velocity.y > 0 && desired >= space.ceiling) {
            pos.y = space.ceiling;
            state.velocity.y = 0;
        } else {
            pos.y = desired;
        }
        return pos;
    }
};

bool insideOpening(const Vec3d& p, const std::vector<Vec3f>& poly, double inset) {
    if (poly.size() < 3) {
        return false;
    }
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec3f& a = poly[i];
        const Vec3f& b = poly[(i + 1) % poly.size()];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double cross = dx * (p.y - a.y) - dy * (p.x - a.x);
        if (cross < inset * std::sqrt(dx * dx + dy * dy)) {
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
    std::vector<Tri3D>& outTris,
    const PortalEdge* through = nullptr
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
        if (!meshRes.localBounds.overlaps(M, queryMin, queryMax)) continue;

        const auto& verts = meshRes.data.vertices;
        const auto& indices = meshRes.data.indices;
        for (const auto& range : meshRes.ranges) {
            if (!range.bounds.overlaps(M, queryMin, queryMax)) continue;
            for (size_t i = range.first; i < range.end; i += 3) {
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
                const Vec3d normal = (b - a).cross(c - a).normalized();
                if (normal.lengthSq() < .5) continue;
                if (!through) {
                    outTris.push_back({a, b, c, normal});
                    continue;
                }
                // The adjacent chart can contain a real wall *behind* its
                // opening (e.g. the back of a freestanding outdoor facade).
                // Only the far half-space is visible and physically adjacent.
                // Clip straddling triangles too, including an unbroken floor.
                const auto n = through->srcFrame.col(2).xyz();
                const auto origin = through->srcFrame.col(3).xyz();
                const Vec3d src[3] = {a,b,c};
                Vec3d cut[4];
                int count = 0;
                for (int k = 0; k < 3; ++k) {
                    const Vec3d p = src[k], q = src[(k+1)%3];
                    const double dp = (origin - p).dot(n), dq = (origin - q).dot(n);
                    if (dp >= -1e-7) cut[count++] = p;
                    if ((dp > 1e-7 && dq < -1e-7) || (dq > 1e-7 && dp < -1e-7))
                        cut[count++] = p + (q - p) * (dp / (dp-dq));
                }
                for (int k = 2; k < count; ++k)
                    outTris.push_back({cut[0], cut[k-1], cut[k], normal});
            }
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

    const double stride = 0.25 * state.baseRadius * state.pose.uniformScale;
    if (stride <= 0 || state.baseHeight < 2 * state.baseRadius) return;
    const double totalDisp = (state.velocity * dt).length();
    const int numSubsteps = static_cast<int>(std::clamp(std::ceil(totalDisp / stride), 1., 32.));
    const double subDt = dt / static_cast<double>(numSubsteps);
    std::vector<Tri3D> candidateTris;
    candidateTris.reserve(128);
    // Express this tick's remaining assistance in unscaled body units, even
    // if a portal changes the world-space scale between two substeps.
    double remainingStep = stepHeight;

    for (int step = 0; step < numSubsteps; ++step) {
        if (state.pose.cell >= world.cells.size()) {
            break;
        }
        const double radius = state.baseRadius * state.pose.uniformScale;
        const double height = state.baseHeight * state.pose.uniformScale;
        const double waistH = 0.5 * height;

        const Vec3d prevFeet = state.pose.frame.col(3).xyz();
        Vec3d feet = prevFeet + state.velocity * subDt;

        const double maxStep = remainingStep * state.pose.uniformScale;
        const double pad = radius * 2.2;
        const Vec3d qMin{
            std::min(prevFeet.x, feet.x) - pad,
            std::min(prevFeet.y, feet.y) - radius,
            std::min(prevFeet.z, feet.z) - pad,
        };
        const Vec3d qMax{
            std::max(prevFeet.x, feet.x) + pad,
            std::max(prevFeet.y, feet.y) + height + maxStep,
            std::max(prevFeet.z, feet.z) + pad,
        };

        candidateTris.clear();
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
                    world, edge.dstCell, edge.dstToSrcMatrix, qMin, qMax, ignoreEntity, candidateTris, &edge
                );
            }
        }

        const Contacts contacts{candidateTris, radius, height, 1e-6 * state.pose.uniformScale};
        feet = contacts.move(prevFeet, state, subDt, maxStep);
        const double rise = std::max(0., feet.y - prevFeet.y) / state.pose.uniformScale;
        remainingStep = std::max(0., remainingStep - rise);

        // Commit updated feet position onto pose.frame while preserving orientation columns.
        const double K = world.cells[state.pose.cell].curvatureK;
        Mat4d rotOnly = state.pose.frame;
        rotOnly.setCol(3, {0.0, 0.0, 0.0, 1.0});
        state.pose.frame = math::orthonormalizeFrame(K, math::makePoseFrame(K, feet, rotOnly));

        // Check the eye path against the directed portal plane.
        const double eyeOffset = state.baseEyeHeight * state.pose.uniformScale;
        const Vec3d prevEye = prevFeet + Vec3d{0.0, eyeOffset, 0.0};
        const Vec3d currEye = feet + Vec3d{0.0, eyeOffset, 0.0};

        for (PortalId pid : world.cells[state.pose.cell].outgoingPortals) {
            if (pid >= world.portals.size()) continue;
            const PortalEdge& edge = world.portals[pid];
            if (!edge.active) continue;

            const Mat4d invSrc = math::invert4x4(edge.srcFrame);
            const Vec3d lp0 = (invSrc * Vec4d{prevEye.x, prevEye.y, prevEye.z, 1.0}).xyz();
            const Vec3d lp1 = (invSrc * Vec4d{currEye.x, currEye.y, currEye.z, 1.0}).xyz();

            const double eps = contacts.epsilon;
            if (lp0.z >= -eps && lp1.z < -eps) {
                const double alpha = std::max(0., lp0.z / (lp0.z - lp1.z));
                const Vec3d eye = lp0 + (lp1 - lp0) * alpha;
                if (!insideOpening(eye, edge.localClipPolygon, -eps)) continue;

                // An upright capsule fits a convex opening exactly when both
                // projected cap centres lie at least one radius inside every edge.
                const Vec3d up = (invSrc * Vec4d{0, 1, 0, 0}).xyz();
                const Vec3d foot = eye + up * (radius - eyeOffset);
                const Vec3d head = eye + up * (height - radius - eyeOffset);
                if (!insideOpening(foot, edge.localClipPolygon, radius - eps) ||
                    !insideOpening(head, edge.localClipPolygon, radius - eps)) {
                    // Even an opening without a solid surround must not leave
                    // a rejected body behind the plane in its original cell.
                    const Vec3d normal = edge.srcFrame.col(2).xyz();
                    feet += normal * (eps - lp1.z);
                    state.velocity -= normal * std::min(0., normal.dot(state.velocity));
                    state.pose.frame = math::orthonormalizeFrame(K, math::makePoseFrame(K, feet, rotOnly));
                    break;
                }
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

} // namespace axiom::spatial
