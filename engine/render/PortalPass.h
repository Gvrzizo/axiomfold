#pragma once

#include "engine/world/WorldState.h"

#include <vector>

namespace axiom::render {

struct CameraRenderParams {
    CellId cell = 0;
    Mat4d viewMatrix = Mat4d::identity();
    Mat4d projMatrix = Mat4d::identity();
    Vec3d cameraPosInCell{0.0, 1.6, 0.0};
    double fovYRadians = math::degToRad(65.0);
    double nearDist = 0.08;
    double farDist = 80.0;
    int viewportWidth = 1024;
    int viewportHeight = 768;
    int parity = +1;
    int maxPortalDepth = 2;
    bool architecturalCutaway = false;
};

struct VisiblePortalNode {
    PortalId portalId = INVALID_ID;
    CellId srcCell = 0;
    CellId dstCell = 0;
    int depth = 1; // 1 = direct portal in camera's cell
    int parity = +1;
    bool usePortalPocket = false; // Extrude -Z stencil pocket when camera eye < 3*nearDist from portal
    math::IntRect scissorRect{};
    Mat4d parentView = Mat4d::identity();
    Mat4d parentProj = Mat4d::identity();
    Mat4d portalModelInParent = Mat4d::identity();
    Mat4d dstView = Mat4d::identity();
    Mat4d dstObliqueProj = Mat4d::identity();
    Vec3d virtualCamPosInDst{};
    std::vector<VisiblePortalNode> children;
};

class PortalPass {
public:
    // Evaluates potentially visible active portals via 4D homogeneous clip-space Sutherland-Hodgman
    // clipping, tight 2D screen-space scissor intersection (< 16 px^2 pruning), and Lengyel (2005)
    // zero-discard oblique near-plane projection replacement.
    static std::vector<VisiblePortalNode> collectVisiblePortals(
        const WorldState& world,
        const CameraRenderParams& camera
    );
};

} // namespace axiom::render
