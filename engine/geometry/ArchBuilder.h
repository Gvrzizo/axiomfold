#pragma once

#include "engine/geometry/MeshData.h"

#include <string>
#include <vector>

namespace axiom::geometry {

enum class OpeningShape : uint8_t {
    Rect = 0,
    RoundArch = 1,
};

struct WallOpening {
    std::string name = "portal_opening";
    OpeningShape shape = OpeningShape::Rect;
    float centerX = 0.0f;
    float bottomY = 0.0f;
    float width = 2.0f;
    float height = 3.0f;
    int archSegments = 12;
    float trimWidth = 0.10f;
    float trimDepth = 0.04f;
    bool emitPortalAnchor = true;
};

struct WallSpec {
    float width = 10.0f;     // spans [-width/2, +width/2] along local X
    float height = 6.0f;     // spans [0, height] along local Y
    float thickness = 0.30f; // spans [-thickness/2, +thickness/2] along local Z
    std::string wallMaterial = "wall";
    std::string trimMaterial = "trim";
    std::vector<WallOpening> openings;
};

struct PortalAnchor {
    std::string name;
    math::Mat4d localFrame = math::Mat4d::identity(); // +Z points toward front (+Z) side of wall
    math::Vec2f halfExtents{1.0f, 1.5f};
    std::vector<math::Vec3f> localClipPolygon; // CCW convex opening contour in localFrame XY plane
};

struct ArchWallResult {
    MeshData mesh;
    std::vector<PortalAnchor> portalAnchors;
};

class ArchBuilder {
public:
    // Builds a watertight 2.5D architectural wall with arbitrary non-overlapping rectangular
    // or round-arch doorways and windows, stitching front/back skins, jamb reveals, trims,
    // Cavity AO, and outputting exact PortalAnchor frames.
    static ArchWallResult buildWall(const WallSpec& spec);

    // Builds a standalone 3D archway / frame model centered around local origin (for grabbable
    // miniature archways such as Level 0-1's "Door in the Palm" and decorative portal frames).
    static MeshData buildStandaloneArch(
        float outerWidth,
        float outerHeight,
        float depth,
        float openingWidth,
        float openingHeight,
        OpeningShape shape = OpeningShape::RoundArch,
        int archSegments = 12,
        const std::string& materialName = "brass"
    );
};

} // namespace axiom::geometry
