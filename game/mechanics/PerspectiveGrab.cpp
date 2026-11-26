#include "game/mechanics/PerspectiveGrab.h"

#include "engine/spatial/GeodesicRay.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {

namespace {

constexpr uint32_t kGameplayTagObeliskMonolith = 200u;

Mat4d extractPureRotation4(const Mat4d& m) {
    Vec3d c0 = m.col(0).xyz();
    Vec3d c1 = m.col(1).xyz();
    Vec3d c2 = m.col(2).xyz();
    const double det = c0.dot(c1.cross(c2));
    const double sign = (det < 0.0) ? -1.0 : 1.0;
    c0 = c0.normalized();
    c1 = (c1 - c0 * c1.dot(c0)).normalized();
    c2 = c0.cross(c1) * sign;

    Mat4d out = Mat4d::identity();
    out.setCol(0, {c0.x, c0.y, c0.z, 0.0});
    out.setCol(1, {c1.x, c1.y, c1.z, 0.0});
    out.setCol(2, {c2.x, c2.y, c2.z, 0.0});
    return out;
}

bool pointInConvexPoly2D(double x, double y, const std::vector<Vec3f>& poly) {
    if (poly.size() < 3) return false;
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec3f& a = poly[i];
        const Vec3f& b = poly[(i + 1) % poly.size()];
        const double cross = static_cast<double>(b.x - a.x) * (y - static_cast<double>(a.y)) -
                             static_cast<double>(b.y - a.y) * (x - static_cast<double>(a.x));
        if (cross < -1e-4) return false;
    }
    return true;
}

struct PortalWalkEndpoint {
    CellId cell = 0;
    Vec3d posInCell{};
    Mat4d cellFromStart = Mat4d::identity();
    double cumulativeScale = 1.0;
    int cumulativeParity = +1;
};

// Walks along ray `(startCell, origin, dir)` up to apparent distance `targetDist`,
// hopping across any active portals encountered before `targetDist`.
PortalWalkEndpoint walkRayAcrossPortals(
    const WorldState& world,
    CellId startCell,
    const Vec3d& origin,
    const Vec3d& dir,
    double targetDist,
    int maxHops = 4
) {
    PortalWalkEndpoint ep{};
    ep.cell = startCell;
    ep.posInCell = origin + dir * targetDist;

    CellId currCell = startCell;
    Vec3d currOrig = origin;
    Vec3d currDir = dir.normalized();
    double remainingStart = targetDist;

    for (int hop = 0; hop < maxHops && remainingStart > 1e-5; ++hop) {
        if (currCell >= world.cells.size()) break;
        const double maxLocal = remainingStart * ep.cumulativeScale;

        PortalId hitPid = INVALID_ID;
        double bestT = maxLocal;
        for (PortalId pid : world.cells[currCell].outgoingPortals) {
            if (pid >= world.portals.size()) continue;
            const PortalEdge& edge = world.portals[pid];
            if (!edge.active) continue;

            const Mat4d invSrc = math::invert4x4(edge.srcFrame);
            const Vec3d lo = (invSrc * Vec4d{currOrig.x, currOrig.y, currOrig.z, 1.0}).xyz();
            const Vec3d ld = (invSrc * Vec4d{currDir.x, currDir.y, currDir.z, 0.0}).xyz();
            if (lo.z >= -1e-4 && ld.z < -1e-7) {
                const double t = -lo.z / ld.z;
                if (t >= 0.0 && t < bestT) {
                    const double hx = lo.x + t * ld.x;
                    const double hy = lo.y + t * ld.y;
                    if (std::abs(hx) <= edge.halfExtents.x + 1e-4 &&
                        std::abs(hy) <= edge.halfExtents.y + 1e-4 &&
                        pointInConvexPoly2D(hx, hy, edge.localClipPolygon)) {
                        bestT = t;
                        hitPid = pid;
                    }
                }
            }
        }

        if (hitPid == INVALID_ID) {
            ep.cell = currCell;
            ep.posInCell = currOrig + currDir * maxLocal;
            return ep;
        }

        const PortalEdge& edge = world.portals[hitPid];
        const Vec3d portalHit = currOrig + currDir * bestT;
        remainingStart -= bestT / ep.cumulativeScale;

        currOrig = (edge.srcToDstMatrix * Vec4d{portalHit.x, portalHit.y, portalHit.z, 1.0}).xyz();
        currDir = (edge.srcToDstMatrix * Vec4d{currDir.x, currDir.y, currDir.z, 0.0}).xyz().normalized();
        currOrig += currDir * 1e-4;
        currCell = edge.dstCell;
        ep.cumulativeScale *= edge.scaleRatio;
        ep.cumulativeParity *= edge.chiralityFlip;
        ep.cellFromStart = edge.srcToDstMatrix * ep.cellFromStart;
        ep.cell = currCell;
        ep.posInCell = currOrig + currDir * (remainingStart * ep.cumulativeScale);
    }

    return ep;
}

} // namespace

void PerspectiveGrab::reset(WorldState& world) {
    for (Entity& e : world.entities) {
        e.castHighlight = false;
    }
    hoveredEntity_ = INVALID_ID;
    heldEntity_ = INVALID_ID;
    justReleasedEntity_ = INVALID_ID;
    liveScaleRatio_ = 1.0;
    liveHoldDistance_ = 1.0;
    holdElapsed_ = 0.0;
    armedClickRelease_ = false;
}

bool PerspectiveGrab::tryGrabHovered(WorldState& world, const PlayerController& player) {
    const CellId camCell = player.capsule().pose.cell;
    const Vec3d eyePos = player.eyePositionInCell();
    const Vec3d eyeFwd = player.eyeForwardInCell();
    const Mat4d eyeRot = player.eyeRotationInCell();
    const Mat4d invEyeRot = eyeRot.transposed();

    spatial::RayQueryOptions opts{};
    opts.maxDistance = 48.0;
    opts.maxPortalHops = 3;
    opts.ignoreEntity = player.playerAvatarEntity();
    const spatial::GeodesicRayHit hit = spatial::GeodesicRay::cast(world, camCell, eyePos, eyeFwd, opts);
    if (!hit.hit || hit.entityId >= world.entities.size()) {
        return false;
    }

    Entity& ent = world.entities[hit.entityId];
    if (!ent.grabbable) {
        return false;
    }

    // Map target entity's current pose from `hit.hitCell` back into `camCell` across any traversed portals!
    const Mat4d entFrameInCamCell = hit.startFromHitCell * ent.pose.frame;
    const Vec3d centerInCamCell = entFrameInCamCell.col(3).xyz();
    const Vec3d delta = centerInCamCell - eyePos;
    const double centerDist = std::max(delta.length(), 0.25);

    heldEntity_ = hit.entityId;
    hoveredEntity_ = hit.entityId;
    ent.castHighlight = true;

    grabInitialDist_ = centerDist;
    grabInitialScaleInStart_ = ent.pose.uniformScale / hit.cumulativeScale;
    grabInitialParityInStart_ = ent.pose.parity * hit.cumulativeParity;
    grabRayInEye_ = (invEyeRot * Vec4d{delta.x / centerDist, delta.y / centerDist, delta.z / centerDist, 0.0}).xyz().normalized();
    grabRotInEye_ = invEyeRot * extractPureRotation4(entFrameInCamCell);
    manualRotOffset_ = Mat4d::identity();

    holdElapsed_ = 0.0;
    armedClickRelease_ = false;
    liveScaleRatio_ = 1.0;
    liveHoldDistance_ = centerDist;
    return true;
}

void PerspectiveGrab::releaseHeld(WorldState& world) {
    if (heldEntity_ < world.entities.size()) {
        world.entities[heldEntity_].castHighlight = false;
    }
    justReleasedEntity_ = heldEntity_;
    heldEntity_ = INVALID_ID;
    holdElapsed_ = 0.0;
    armedClickRelease_ = false;
}

void PerspectiveGrab::step(
    WorldState& world,
    const PlayerController& player,
    const platform::InputState& input,
    double dt
) {
    justReleasedEntity_ = INVALID_ID;

    if (player.cameraMode() != CameraMode::FirstPerson) {
        return;
    }

    const CellId camCell = player.capsule().pose.cell;
    if (camCell >= world.cells.size()) {
        return;
    }

    // 1. Not currently holding: update crosshair hover & check grab press.
    if (heldEntity_ == INVALID_ID) {
        if (hoveredEntity_ < world.entities.size()) {
            world.entities[hoveredEntity_].castHighlight = false;
        }
        hoveredEntity_ = INVALID_ID;

        spatial::RayQueryOptions opts{};
        opts.maxDistance = 48.0;
        opts.maxPortalHops = 3;
        opts.ignoreEntity = player.playerAvatarEntity();
        const spatial::GeodesicRayHit hit = spatial::GeodesicRay::cast(
            world, camCell, player.eyePositionInCell(), player.eyeForwardInCell(), opts
        );
        if (hit.hit && hit.entityId < world.entities.size() && world.entities[hit.entityId].grabbable) {
            hoveredEntity_ = hit.entityId;
            world.entities[hoveredEntity_].castHighlight = true;
        }

        if (input.grabPressed && hoveredEntity_ != INVALID_ID) {
            tryGrabHovered(world, player);
        }
        return;
    }

    // 2. Currently holding `heldEntity_`: handle dual-mode click-toggle OR hold-and-release UX.
    if (heldEntity_ >= world.entities.size()) {
        heldEntity_ = INVALID_ID;
        return;
    }

    holdElapsed_ += dt;
    // Smoothly center off-axis pickup ray onto crosshair (0, 0, -1) over ~0.15s so aiming is 100% intuitive
    {
        const double blend = std::clamp(dt * 12.0, 0.0, 1.0);
        grabRayInEye_ = (grabRayInEye_ * (1.0 - blend) + Vec3d{0.0, 0.0, -1.0} * blend).normalized();
    }
    if (!input.grabHeld && !armedClickRelease_) {
        if (holdElapsed_ >= 0.24) {
            // Held for >= 0.24s and released -> drop immediately!
            releaseHeld(world);
            return;
        }
        // Short tap (< 0.24s) -> enter sticky carry mode until next click!
        armedClickRelease_ = true;
    } else if (armedClickRelease_ && input.grabPressed) {
        releaseHeld(world);
        return;
    }

    // Optional manual rotation via Arrow keys / D-Pad / Z,C.
    const double rotSpeed = 2.0 * dt;
    if (std::abs(input.rotateYawInput) > 1e-4f) {
        manualRotOffset_ = math::rotationY(input.rotateYawInput * rotSpeed) * manualRotOffset_;
    }
    if (std::abs(input.rotatePitchInput) > 1e-4f) {
        manualRotOffset_ = math::rotationX(input.rotatePitchInput * rotSpeed) * manualRotOffset_;
    }
    if (std::abs(input.rotateRollInput) > 1e-4f) {
        manualRotOffset_ = math::rotationZ(input.rotateRollInput * rotSpeed) * manualRotOffset_;
    }

    Entity& ent = world.entities[heldEntity_];
    ent.castHighlight = true;

    const Vec3d eyePos = player.eyePositionInCell();
    const Mat4d eyeRot = player.eyeRotationInCell();
    const Vec3d holdDir = (eyeRot * Vec4d{grabRayInEye_.x, grabRayInEye_.y, grabRayInEye_.z, 0.0}).xyz().normalized();
    const double K = world.cells[camCell].curvatureK;

    // Cast background ray ignoring both player avatar and the held entity itself.
    spatial::RayQueryOptions bgOpts{};
    bgOpts.maxDistance = 44.0;
    bgOpts.maxPortalHops = 3;
    bgOpts.ignoreEntity = heldEntity_;
    const spatial::GeodesicRayHit bgHit = spatial::GeodesicRay::cast(world, camCell, eyePos, holdDir, bgOpts);

    // Determine desired rotation in `camCell`.
    Mat4d desiredRotInStart = eyeRot * grabRotInEye_ * manualRotOffset_;

    // For Level 0-2's giant obelisk monolith: once pulled into the main hall (`Cell 0`), smoothly level its
    // long Y-axis horizontally so it rests as a portable stone bar and spans the 8m chasm naturally, while
    // keeping it upright inside `Cell 1` when first grabbed through the small window!
    if (ent.gameplayTag == kGameplayTagObeliskMonolith && camCell == 0 &&
        (ent.pose.cell == 0 || (bgHit.hit && bgHit.hitCell == 0))) {
        Vec3d flatFwd = player.eyeForwardInCell();
        flatFwd.y = 0.0;
        if (flatFwd.lengthSq() > 1e-6) {
            flatFwd = flatFwd.normalized();
        } else {
            flatFwd = {0.0, 0.0, -1.0};
        }
        const Vec3d worldUp{0.0, 1.0, 0.0};
        const Vec3d beamRight = flatFwd.cross(worldUp).normalized();
        if (holdDir.y < -0.42) {
            // Looking down at nearby floor: orient bar crosswise so it shrinks compactly right at player's feet!
            desiredRotInStart = math::fromBasisAndOrigin(-flatFwd, beamRight, worldUp, {0.0, 0.0, 0.0}) * manualRotOffset_;
        } else {
            // Looking forward across the 8m chasm: orient monolith lengthwise along gaze to span the abyss!
            desiredRotInStart = math::fromBasisAndOrigin(beamRight, flatFwd, worldUp, {0.0, 0.0, 0.0}) * manualRotOffset_;
        }
    }

    // Unit-scale OBB half-extents of the held entity.
    Vec3d unitHalf{0.25, 0.25, 0.25};
    Vec3d localCenterOffset{0.0, 0.0, 0.0};
    if (ent.meshId < world.meshes.size() && world.meshes[ent.meshId].localBounds.valid()) {
        const math::AABB& lb = world.meshes[ent.meshId].localBounds;
        const Vec3f he = lb.halfExtents();
        const Vec3f lc = lb.center();
        unitHalf = {
            static_cast<double>(he.x * ent.localScale.x),
            static_cast<double>(he.y * ent.localScale.y),
            static_cast<double>(he.z * ent.localScale.z),
        };
        localCenterOffset = {
            static_cast<double>(lc.x * ent.localScale.x),
            static_cast<double>(lc.y * ent.localScale.y),
            static_cast<double>(lc.z * ent.localScale.z),
        };
    }

    const Vec3d r0 = desiredRotInStart.col(0).xyz();
    const Vec3d r1 = desiredRotInStart.col(1).xyz();
    const Vec3d r2 = desiredRotInStart.col(2).xyz();

    auto obbSupportExtent = [&](const Vec3d& unitNormal) {
        return std::abs(r0.dot(unitNormal)) * unitHalf.x +
               std::abs(r1.dot(unitNormal)) * unitHalf.y +
               std::abs(r2.dot(unitNormal)) * unitHalf.z + 0.015;
    };

    double targetDist = 14.0;
    if (bgHit.hit) {
        const Vec3d surfNormalInStart = (bgHit.startFromHitCell *
                                         Vec4d{bgHit.hitNormalInHitCell.x, bgHit.hitNormalInHitCell.y, bgHit.hitNormalInHitCell.z, 0.0})
                                            .xyz()
                                            .normalized();
        const double support1 = obbSupportExtent(surfNormalInStart);
        const double cosTheta = std::max((-holdDir).dot(surfNormalInStart), 0.16);
        const double dHit = bgHit.totalDistance;

        // Closed-form Euclidean estimate + 4 generalized Cayley-Klein refinement iterations:
        // f(d) = d + (s_0 * retinalScaleRatio(K, d_grab, d) * support1) / cosTheta - dHit = 0.
        const double alpha = (grabInitialScaleInStart_ * support1) / (std::max(grabInitialDist_, 0.15) * cosTheta);
        double dEst = dHit / (1.0 + alpha);
        for (int it = 0; it < 4; ++it) {
            const double sAtD = grabInitialScaleInStart_ * math::retinalScaleRatio(K, grabInitialDist_, dEst);
            const double residual = (dEst + (sAtD * support1) / cosTheta) - dHit;
            dEst = std::clamp(dEst - residual / (1.0 + alpha), 0.35, dHit);
        }
        targetDist = dEst;
    }

    // Clamp scale & minimum player clearance so the scaled object never engulfs the player capsule.
    double minScale = 0.075;
    double maxScale = 22.0;
    // Prevent pushing a giant held object through a portal opening that is too narrow to fit its cross-section!
    for (PortalId pid : world.cells[camCell].outgoingPortals) {
        if (pid >= world.portals.size()) continue;
        const PortalEdge& edge = world.portals[pid];
        if (!edge.active) continue;
        const Mat4d invSrc = math::invert4x4(edge.srcFrame);
        const Vec3d lo = (invSrc * Vec4d{eyePos.x, eyePos.y, eyePos.z, 1.0}).xyz();
        const Vec3d ld = (invSrc * Vec4d{holdDir.x, holdDir.y, holdDir.z, 0.0}).xyz();
        if (lo.z > 0.0 && ld.z < -1e-6) {
            const double tPortal = -lo.z / ld.z;
            if (tPortal > 0.0 && tPortal < targetDist) {
                const double hx = lo.x + tPortal * ld.x;
                const double hy = lo.y + tPortal * ld.y;
                if (std::abs(hx) <= edge.halfExtents.x && std::abs(hy) <= edge.halfExtents.y) {
                    const double scaleAtPortal = grabInitialScaleInStart_ * math::retinalScaleRatio(K, grabInitialDist_, tPortal);
                    const Vec3d portalRight = edge.srcFrame.col(0).xyz();
                    const Vec3d portalUp = edge.srcFrame.col(1).xyz();
                    const Vec3d portalNorm = edge.srcFrame.col(2).xyz();
                    const double halfW = obbSupportExtent(portalRight) * scaleAtPortal;
                    const double halfH = obbSupportExtent(portalUp) * scaleAtPortal;
                    // Only block forward push from player's current cell if the object originally started in camCell
                    // or is being pushed outward and exceeds the portal aperture!
                    if (ent.pose.cell == camCell &&
                        (halfW > edge.halfExtents.x * 1.05 || halfH > edge.halfExtents.y * 1.05)) {
                        const double cosP = std::max((-holdDir).dot(portalNorm), 0.2);
                        const double alphaP = (grabInitialScaleInStart_ * obbSupportExtent(portalNorm)) /
                                              (std::max(grabInitialDist_, 0.15) * cosP);
                        targetDist = std::min(targetDist, (tPortal / (1.0 + alphaP)) - 0.05);
                    }
                }
            }
        }
    }
    double newScaleInStart = std::clamp(
        grabInitialScaleInStart_ * math::retinalScaleRatio(K, grabInitialDist_, targetDist),
        minScale,
        maxScale
    );
    if (std::abs(K) <= 1e-5) {
        targetDist = grabInitialDist_ * (newScaleInStart / std::max(grabInitialScaleInStart_, 1e-6));
    }

    const double minClearance = player.capsule().baseRadius * player.capsule().pose.uniformScale +
                                obbSupportExtent(-holdDir) * newScaleInStart + 0.22;
    if (targetDist < minClearance) {
        targetDist = minClearance;
        newScaleInStart = std::clamp(
            grabInitialScaleInStart_ * math::retinalScaleRatio(K, grabInitialDist_, targetDist),
            minScale,
            maxScale
        );
    }

    // Also prevent dipping below y = 0 floor in `camCell` when holding near the ground on solid platform.
    const PortalWalkEndpoint ep = walkRayAcrossPortals(world, camCell, eyePos, holdDir, targetDist, 3);
    const double finalScale = newScaleInStart * ep.cumulativeScale;
    const Mat4d finalRot = extractPureRotation4(ep.cellFromStart * desiredRotInStart);
    Vec3d finalCenter = ep.posInCell;

    // Account for any non-zero mesh local bounds center offset.
    const Vec3d rotatedOffset = (finalRot * Vec4d{localCenterOffset.x, localCenterOffset.y, localCenterOffset.z, 0.0}).xyz() * finalScale;
    Vec3d finalOrigin = finalCenter - rotatedOffset;

    // Floor contact clamp in Euclidean room cells so objects sit cleanly on top of floors rather than sinking.
    if (ep.cell < world.cells.size() && std::abs(world.cells[ep.cell].curvatureK) <= 1e-5) {
        const Vec3d f0 = finalRot.col(0).xyz();
        const Vec3d f1 = finalRot.col(1).xyz();
        const Vec3d f2 = finalRot.col(2).xyz();
        const double vertHalf = (std::abs(f0.y) * unitHalf.x + std::abs(f1.y) * unitHalf.y + std::abs(f2.y) * unitHalf.z) * finalScale;
        // Only clamp against y=0 if over solid platform (in Level 0-2 chasm is z in [-4,+4] on Cell 0)
        const bool overChasm = (ep.cell == 0 && world.cells.size() >= 3 && finalCenter.z > -3.9 && finalCenter.z < +3.9);
        if (!overChasm && (finalCenter.y - vertHalf) < 0.01 && finalCenter.y > -1.0) {
            finalOrigin.y += (0.01 - (finalCenter.y - vertHalf));
        }
    }

    if (ent.pose.cell != ep.cell) {
        world.relocateEntityCell(heldEntity_, ep.cell);
    }
    const double dstK = (ep.cell < world.cells.size()) ? world.cells[ep.cell].curvatureK : 0.0;
    ent.pose.uniformScale = finalScale;
    ent.pose.parity = grabInitialParityInStart_ * ep.cumulativeParity;
    ent.pose.frame = math::orthonormalizeFrame(dstK, math::makePoseFrame(dstK, finalOrigin, finalRot));

    liveScaleRatio_ = finalScale / std::max(grabInitialScaleInStart_, 1e-6);
    liveHoldDistance_ = targetDist;
}

} // namespace axiom::game
