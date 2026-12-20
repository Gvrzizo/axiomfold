#include "engine/render/PortalPass.h"

#include <algorithm>
#include <cmath>

namespace axiom::render {
namespace {

using Polygon = std::vector<Vec4d>;

// Keep dot(plane, p) >= limit. Until the last divide, clipping remains
// well-defined even when the opening straddles the eye.
void clip(Polygon& poly, Polygon& scratch, Vec4d plane, double limit = 0) {
    // Most side planes accept the whole polygon. Avoid copying it on
    // every segment of a rounded arch.
    if (std::none_of(poly.begin(), poly.end(), [&](auto p) { return plane.dotEuclidean(p) < limit; }))
        return;
    scratch.clear();
    auto a = poly.back();
    auto da = plane.dotEuclidean(a) - limit;
    for (auto b : poly) {
        const double db = plane.dotEuclidean(b) - limit;
        if ((da < 0) != (db < 0)) scratch.push_back(a + (b - a) * (da / (da - db)));
        if (db >= 0) scratch.push_back(b);
        a = b;
        da = db;
    }
    poly.swap(scratch);
}

// Every edge of the projected convex opening bounds a plane through the
// eye. These planes are shared by all children, including mirrored views.
// Use a subpixel guard for raster snapping at a common silhouette.
Polygon aperturePlanes(const Polygon& contour, const CameraRenderParams& camera) {
    Polygon planes;
    planes.reserve(contour.size());
    const auto first = contour.front();
    double winding = 0;
    for (size_t i = 2; i < contour.size(); ++i) {
        const auto a = contour[i - 1] - first, b = contour[i] - first;
        winding += a.x*b.y - b.x*a.y;
    }
    // A degenerate silhouette must not act as a solid occluder. Keep
    // the scissor and let the stencil handle it conservatively.
    if (std::abs(winding) < 1e-15) return planes;
    auto a = contour.back();
    for (auto b : contour) {
        auto n = Vec4d{a.y-b.y, b.x-a.x, 0, a.x*b.y-b.x*a.y};
        if (winding < 0) n = n * -1;
        n.w += std::abs(n.x)/camera.viewportWidth + std::abs(n.y)/camera.viewportHeight;
        planes.push_back(n);
        a = b;
    }
    return planes;
}

// A near-straddling opening has two planar pieces in NDC: ordinary parent
// depth beyond the near plane, and constant depth -1 in front of it. Split
// before clamping so no triangle interpolates a fictitious depth across
// the crease. This replaces the old fixed-depth box behind the opening.
void pocketMask(const Polygon& opening, Polygon& scratch, std::vector<Vec3f>& mask) {
    for (double sign : {1., -1.}) {
        Polygon piece = opening;
        clip(piece, scratch, {0, 0, sign, sign});
        for (size_t i = 2; i < piece.size(); ++i) {
            for (const auto& p : {piece[0], piece[i-1], piece[i]}) {
                mask.push_back(Vec3f::fromDouble({p.x/p.w, p.y/p.w, std::clamp(p.z/p.w, -1., 1.)}));
            }
        }
    }
}

struct Opening {
    PortalId id;
    math::IntRect rect;
    Polygon contour;
    Vec4d destinationPlane;
    std::vector<Vec3f> pocket;
    double closest = 1, farthest = -1;
    bool entirelyBeforeNear = true;
};

// A nearer portal (or an opaque object hiding that portal) wins each
// covered depth test, independently of the order in which siblings draw.
// Only reject strict containment, never just overlapping rectangles.
bool hiddenBy(const Opening& target, const Opening& blocker, const CameraRenderParams& camera) {
    if (target.closest < blocker.farthest + 1e-5) return false;
    if (blocker.rect.intersect(target.rect).area() != target.rect.area()) return false;
    const auto planes = aperturePlanes(blocker.contour, camera);
    if (planes.empty()) return false;
    for (auto n : planes) {
        // Shrink the blocker by a full pixel, allowing for its outward guard.
        const double guard = 3*(std::abs(n.x)/camera.viewportWidth + std::abs(n.y)/camera.viewportHeight);
        if (guard == 0) continue;
        for (auto p : target.contour)
            if (n.dotEuclidean(p) < guard) return false;
    }
    return true;
}

bool projectOpening(const PortalEdge& edge, const CameraRenderParams& camera, int depth,
                    const Mat4d& viewProjection, const Mat4d& inverseView, const Polygon& sidePlanes,
                    const math::IntRect& parentRect, Opening& opening, Polygon& scratch) {
    const auto localFromView = math::invert4x4(edge.srcFrame) * inverseView;
    const auto localZ = math::matRow(localFromView, 2);
    // PortalSweep crosses at -1e-6 in body units. At the exact crossing
    // evaluate the limiting silhouette from the current side of the seam.
    const double epsilon = 1e-6 * localZ.xyz().length();
    if (localZ.w < -epsilon) return false;
    // The glue maps z_dst = -scaleRatio * z_src. Only the plane sign
    // matters after normalization, also through a mirrored connection.
    opening.destinationPlane = localZ * -1;
    auto mvp = viewProjection * edge.srcFrame;
    if (depth == 1 && localZ.w < epsilon)
        mvp.setCol(3, mvp.col(3) + mvp.col(2) * (localZ.w - epsilon));

    Polygon& contour = opening.contour;
    contour.reserve(edge.localClipPolygon.size() + 6);
    for (auto p : edge.localClipPolygon) contour.push_back(mvp * Vec4d{p.x, p.y, p.z, 1});
    clip(contour, scratch, {0, 0, 0, 1}, 1e-10);
    clip(contour, scratch, {0, 0, -1, 1});
    // Below the root the near plane is the incoming doorway. A child
    // between it and the virtual eye cannot be reached by any visible ray.
    if (depth > 1) clip(contour, scratch, {0, 0, 1, 1});
    for (auto plane : sidePlanes) {
        if (contour.size() < 3) return false;
        clip(contour, scratch, plane);
    }
    if (contour.size() < 3) return false;

    if (depth == 1 && std::any_of(contour.begin(), contour.end(), [](auto p) { return p.z < -p.w; }))
        pocketMask(contour, scratch, opening.pocket);

    double left = 1, right = -1, bottom = 1, top = -1;
    for (auto& p : contour) {
        p = p * (1 / p.w);
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        bottom = std::min(bottom, p.y);
        top = std::max(top, p.y);
        opening.entirelyBeforeNear &= depth == 1 && p.z <= -1;
        p.z = std::max(p.z, -1.);
        opening.closest = std::min(opening.closest, p.z);
        opening.farthest = std::max(opening.farthest, p.z);
    }
    const int x = int(std::floor((left + 1)*.5*camera.viewportWidth)) - 1;
    const int y = int(std::floor((bottom + 1)*.5*camera.viewportHeight)) - 1;
    const int xmax = int(std::ceil((right + 1)*.5*camera.viewportWidth)) + 1;
    const int ymax = int(std::ceil((top + 1)*.5*camera.viewportHeight)) + 1;
    opening.rect = parentRect.intersect({x, y, xmax-x, ymax-y});
    return opening.rect.area() > 0;
}

Mat4d destinationProjection(const CameraRenderParams& root, double curvature, Vec4d plane, bool beforeNear) {
    const double aspect = double(root.viewportWidth) / root.viewportHeight;
    const auto proj = math::curvedPerspective(curvature, root.fovYRadians, aspect, root.nearDist, root.farDist);
    // If every visible ray crosses before the normal near plane, that
    // plane already clips everything between the virtual eye and the seam.
    if (beforeNear) return proj;

    // Normalize in eye units, including all accumulated changes of scale.
    // Leave a small allowance for the float vertex transform on the jamb.
    const double length = plane.xyz().length();
    if (!(length > 0 && plane.w < 0)) return proj;
    plane = plane * (1 / length);
    // At an eye lying in the plane the oblique projection is singular:
    // all distances on each ray get identical depth. Within a millimetre
    // in eye units retain ordinary depth, also for a sideways crossing.
    if (plane.w > -.001) return proj;
    plane.w += 1.e-5;
    // Lengyel's opposite far corner must be on the visible side. Protect
    // the division for an almost tangent plane or one beyond the far clip.
    const double support = std::abs(plane.x / proj(0,0)) + std::abs(plane.y / proj(1,1)) -
                           plane.z + plane.w * (1 + proj(2,2)) / proj(2,3);
    return support > 1e-8 ? math::applyObliqueNearPlane(proj, plane) : proj;
}

void buildRecursive(const WorldState& world, const CameraRenderParams& root, CellId cell,
                    const Mat4d& view, const Mat4d& inverseView, const Mat4d& proj, int parity,
                    const math::IntRect& parentRect, const Polygon& planes, int depth, PortalId incoming,
                    std::vector<VisiblePortalNode>& out) {
    if (depth > root.maxPortalDepth || cell >= world.cells.size()) return;
    const auto viewProjection = proj * view;
    const auto& outgoing = world.cells[cell].outgoingPortals;
    std::vector<Opening> openings;
    openings.reserve(outgoing.size());
    Polygon scratch;
    for (auto id : outgoing) {
        if (id == incoming || id >= world.portals.size()) continue;
        const auto& edge = world.portals[id];
        if (!edge.active || edge.dstCell >= world.cells.size()) continue;
        Opening opening{};
        opening.id = id;
        if (projectOpening(edge, root, depth, viewProjection, inverseView, planes, parentRect, opening, scratch))
            openings.push_back(std::move(opening));
    }
    out.reserve(openings.size());
    for (auto& opening : openings) {
        if (std::any_of(openings.begin(), openings.end(), [&](const auto& blocker) {
                return hiddenBy(opening, blocker, root);
            })) continue;
        const auto& edge = world.portals[opening.id];
        auto& node = out.emplace_back();
        node.portalId = opening.id;
        node.srcCell = cell;
        node.dstCell = edge.dstCell;
        node.depth = depth;
        node.parity = parity * edge.chiralityFlip;
        node.usePortalPocket = !opening.pocket.empty();
        node.pocketTriangles = std::move(opening.pocket);
        node.scissorRect = opening.rect;
        node.parentView = view;
        node.parentProj = proj;
        node.portalModelInParent = edge.srcFrame;
        node.dstView = view * edge.dstToSrcMatrix;
        const auto dstInverseView = edge.srcToDstMatrix * inverseView;
        const auto eye = dstInverseView.col(3);
        node.virtualCamPosInDst = eye.xyz() * (std::abs(eye.w) > 1e-12 ? 1/eye.w : 1.);
        node.dstObliqueProj = destinationProjection(root, world.cells[edge.dstCell].curvatureK,
                                                    opening.destinationPlane, opening.entirelyBeforeNear);

        if (depth < root.maxPortalDepth) {
            const auto sides = aperturePlanes(opening.contour, root);
            buildRecursive(world, root, edge.dstCell, node.dstView, dstInverseView, node.dstObliqueProj,
                           node.parity, opening.rect, sides.empty() ? planes : sides,
                           depth+1, edge.twinId, node.children);
        }
    }
}

} // namespace

std::vector<VisiblePortalNode> PortalPass::collectVisiblePortals(
    const WorldState& world, const CameraRenderParams& camera
) {
    std::vector<VisiblePortalNode> roots;
    if (camera.viewportWidth <= 0 || camera.viewportHeight <= 0) return roots;
    const math::IntRect fullRect{0, 0, camera.viewportWidth, camera.viewportHeight};
    const Polygon viewport{{1,0,0,1}, {-1,0,0,1}, {0,1,0,1}, {0,-1,0,1}};
    buildRecursive(world, camera, camera.cell, camera.viewMatrix, math::invert4x4(camera.viewMatrix),
                   camera.projMatrix, camera.parity, fullRect, viewport, 1, INVALID_ID, roots);
    return roots;
}

} // namespace axiom::render
