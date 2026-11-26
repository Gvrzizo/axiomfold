#include "engine/render/PortalPass.h"

#include <algorithm>
#include <cmath>

namespace axiom::render {

namespace {

// Clips a 4D homogeneous polygon against w >= wEps (near homogeneous half-space).
std::vector<Vec4d> clipPolygonW(const std::vector<Vec4d>& poly, double wEps = 1e-3) {
    std::vector<Vec4d> out;
    if (poly.size() < 3) {
        return out;
    }
    out.reserve(poly.size() + 2);
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec4d& a = poly[i];
        const Vec4d& b = poly[(i + 1) % poly.size()];
        const bool aIn = (a.w >= wEps);
        const bool bIn = (b.w >= wEps);

        if (aIn && bIn) {
            out.push_back(b);
        } else if (aIn && !bIn) {
            const double t = (a.w - wEps) / (a.w - b.w);
            out.push_back(a + (b - a) * t);
        } else if (!aIn && bIn) {
            const double t = (a.w - wEps) / (a.w - b.w);
            out.push_back(a + (b - a) * t);
            out.push_back(b);
        }
    }
    return out;
}

void buildRecursive(
    const WorldState& world,
    const CameraRenderParams& rootCam,
    CellId currCell,
    const Mat4d& currView,
    const Mat4d& currProj,
    const Vec3d& camPosInCurr,
    int currParity,
    const math::IntRect& parentScissor,
    int depth,
    PortalId incomingTwinId,
    std::vector<VisiblePortalNode>& outNodes
) {
    if (depth > rootCam.maxPortalDepth || currCell >= world.cells.size()) {
        return;
    }

    const double aspect = (rootCam.viewportHeight > 0)
                              ? (static_cast<double>(rootCam.viewportWidth) / static_cast<double>(rootCam.viewportHeight))
                              : (4.0 / 3.0);

    for (PortalId pid : world.cells[currCell].outgoingPortals) {
        if (pid == incomingTwinId || pid >= world.portals.size()) {
            continue;
        }
        const PortalEdge& edge = world.portals[pid];
        if (!edge.active || edge.dstCell >= world.cells.size()) {
            continue;
        }

        // 1. Viewer must stand on the front (+Z) side of `edge.srcFrame`.
        const Mat4d invSrc = math::invert4x4(edge.srcFrame);
        const Vec3d localCam = (invSrc * Vec4d{camPosInCurr.x, camPosInCurr.y, camPosInCurr.z, 1.0}).xyz();
        if (localCam.z <= -0.04) {
            continue;
        }

        // 2. Compute 2D screen-space bounding box intersected with `parentScissor`.
        math::IntRect scissor = parentScissor;
        const bool inPortalPocket =
            (localCam.z < rootCam.nearDist * 3.0) &&
            (std::abs(localCam.x) <= edge.halfExtents.x + 0.35) &&
            (std::abs(localCam.y) <= edge.halfExtents.y + 0.35);

        if (!inPortalPocket) {
            const Mat4d mvp = currProj * currView * edge.srcFrame;
            std::vector<Vec4d> clipVerts;
            clipVerts.reserve(edge.localClipPolygon.size());
            for (const Vec3f& lp : edge.localClipPolygon) {
                clipVerts.push_back(mvp * Vec4d{lp.x, lp.y, lp.z, 1.0});
            }
            const std::vector<Vec4d> clipped = clipPolygonW(clipVerts, 1e-3);
            if (clipped.size() < 3) {
                continue;
            }

            double minNdcX = +2.0, maxNdcX = -2.0;
            double minNdcY = +2.0, maxNdcY = -2.0;
            for (const Vec4d& cv : clipped) {
                const double invW = 1.0 / cv.w;
                const double nx = cv.x * invW;
                const double ny = cv.y * invW;
                minNdcX = std::min(minNdcX, nx);
                maxNdcX = std::max(maxNdcX, nx);
                minNdcY = std::min(minNdcY, ny);
                maxNdcY = std::max(maxNdcY, ny);
            }

            if (maxNdcX < -1.0 || minNdcX > +1.0 || maxNdcY < -1.0 || minNdcY > +1.0) {
                continue;
            }

            minNdcX = std::clamp(minNdcX, -1.0, 1.0);
            maxNdcX = std::clamp(maxNdcX, -1.0, 1.0);
            minNdcY = std::clamp(minNdcY, -1.0, 1.0);
            maxNdcY = std::clamp(maxNdcY, -1.0, 1.0);

            const int px0 = static_cast<int>(std::floor((minNdcX * 0.5 + 0.5) * rootCam.viewportWidth)) - 1;
            const int px1 = static_cast<int>(std::ceil((maxNdcX * 0.5 + 0.5) * rootCam.viewportWidth)) + 1;
            const int py0 = static_cast<int>(std::floor((minNdcY * 0.5 + 0.5) * rootCam.viewportHeight)) - 1;
            const int py1 = static_cast<int>(std::ceil((maxNdcY * 0.5 + 0.5) * rootCam.viewportHeight)) + 1;

            scissor = parentScissor.intersect({px0, py0, px1 - px0, py1 - py0});
        }

        // PowerVR Red Line 4: prune tiny sub-16px^2 portal slivers immediately!
        if (scissor.area() < 16) {
            continue;
        }

        // 3. Construct virtual camera view & Lengyel oblique near-plane projection for `edge.dstCell`.
        const Mat4d dstView = currView * edge.dstToSrcMatrix;
        const Mat4d invDstView = math::invert4x4(dstView);
        const Vec4d virtCam4 = invDstView.col(3);
        const double invVirtW = (std::abs(virtCam4.w) > 1e-12) ? (1.0 / virtCam4.w) : 1.0;
        const Vec3d virtCamPos = virtCam4.xyz() * invVirtW;

        const double dstK = world.cells[edge.dstCell].curvatureK;
        Mat4d dstProj = math::curvedPerspective(dstK, rootCam.fovYRadians, aspect, rootCam.nearDist, rootCam.farDist);

        // Apply Lengyel oblique near-plane whenever virtual camera is strictly behind dstFrame (localZ < -0.025).
        const Mat4d invDstFrame = math::invert4x4(edge.dstFrame);
        const double virtLocalZ = (invDstFrame * Vec4d{virtCamPos.x, virtCamPos.y, virtCamPos.z, 1.0}).z;
        if (virtLocalZ < -0.025) {
            const Mat4d dstLocalFromView = invDstFrame * invDstView;
            Vec4d clipPlaneView = math::matRow(dstLocalFromView, 2);
            // Small epsilon bias so architectural jamb/trim sitting on z=0 is never z-clipped.
            clipPlaneView.w += 0.002;
            dstProj = math::applyObliqueNearPlane(dstProj, clipPlaneView);
        } else {
            const double pocketNear = std::clamp(std::abs(virtLocalZ) * 0.45, 0.015, rootCam.nearDist);
            dstProj = math::curvedPerspective(dstK, rootCam.fovYRadians, aspect, pocketNear, rootCam.farDist);
        }

        VisiblePortalNode node{};
        node.portalId = pid;
        node.srcCell = currCell;
        node.dstCell = edge.dstCell;
        node.depth = depth;
        node.parity = currParity * edge.chiralityFlip;
        node.usePortalPocket = inPortalPocket;
        node.scissorRect = scissor;
        node.parentView = currView;
        node.parentProj = currProj;
        node.portalModelInParent = edge.srcFrame;
        node.dstView = dstView;
        node.dstObliqueProj = dstProj;
        node.virtualCamPosInDst = virtCamPos;

        if (depth < rootCam.maxPortalDepth) {
            buildRecursive(
                world,
                rootCam,
                edge.dstCell,
                dstView,
                dstProj,
                virtCamPos,
                node.parity,
                scissor,
                depth + 1,
                edge.twinId,
                node.children
            );
        }

        outNodes.push_back(std::move(node));
    }
}

} // namespace

std::vector<VisiblePortalNode> PortalPass::collectVisiblePortals(
    const WorldState& world,
    const CameraRenderParams& camera
) {
    std::vector<VisiblePortalNode> roots;
    if (camera.viewportWidth <= 0 || camera.viewportHeight <= 0) {
        return roots;
    }
    const math::IntRect fullRect{0, 0, camera.viewportWidth, camera.viewportHeight};
    buildRecursive(
        world,
        camera,
        camera.cell,
        camera.viewMatrix,
        camera.projMatrix,
        camera.cameraPosInCell,
        camera.parity,
        fullRect,
        1,
        INVALID_ID,
        roots
    );
    return roots;
}

} // namespace axiom::render
