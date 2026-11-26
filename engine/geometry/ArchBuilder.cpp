#include "engine/geometry/ArchBuilder.h"

#include <algorithm>
#include <cmath>

namespace axiom::geometry {

namespace {

// Generates a CCW 2D contour in wall XY space for an opening.
std::vector<math::Vec2f> makeOpeningContourCCW(const WallOpening& op) {
    std::vector<math::Vec2f> pts;
    const float xL = op.centerX - 0.5f * op.width;
    const float xR = op.centerX + 0.5f * op.width;
    const float y0 = op.bottomY;
    const float yTop = op.bottomY + op.height;

    if (op.shape == OpeningShape::Rect) {
        pts.push_back({xL, y0});
        pts.push_back({xR, y0});
        pts.push_back({xR, yTop});
        pts.push_back({xL, yTop});
        return pts;
    }

    const int segs = std::max(op.archSegments, 4);
    const float archR = std::min(0.5f * op.width, op.height);
    const float ySpring = yTop - archR;

    pts.push_back({xL, y0});
    pts.push_back({xR, y0});
    if (ySpring > y0 + 1e-4f) {
        pts.push_back({xR, ySpring});
    }
    for (int k = 1; k < segs; ++k) {
        const float angle = static_cast<float>(math::kPi) * static_cast<float>(k) / static_cast<float>(segs);
        pts.push_back({
            op.centerX + archR * std::cos(angle),
            ySpring + archR * std::sin(angle),
        });
    }
    if (ySpring > y0 + 1e-4f) {
        pts.push_back({xL, ySpring});
    }
    return pts;
}

bool samePoint2D(const math::Vec2f& a, const math::Vec2f& b, float epsSq = 1e-9f) {
    const math::Vec2f d = a - b;
    return d.dot(d) <= epsSq;
}

bool pointInTriangle2D(
    const math::Vec2f& p,
    const math::Vec2f& a,
    const math::Vec2f& b,
    const math::Vec2f& c
) {
    const float c0 = (b - a).cross(p - a);
    const float c1 = (c - b).cross(p - b);
    const float c2 = (a - c).cross(p - c);
    return (c0 >= -1e-6f) && (c1 >= -1e-6f) && (c2 >= -1e-6f);
}

// Splices a CW interior hole polygon into a CCW outer polygon via Eberly horizontal ray visibility.
void spliceInteriorHoleIntoPolygon(std::vector<math::Vec2f>& outerCCW, const std::vector<math::Vec2f>& holeCW) {
    if (holeCW.size() < 3 || outerCCW.size() < 3) {
        return;
    }

    // 1. Find rightmost vertex M of holeCW.
    size_t mIdx = 0;
    for (size_t i = 1; i < holeCW.size(); ++i) {
        if (holeCW[i].x > holeCW[mIdx].x ||
            (std::abs(holeCW[i].x - holeCW[mIdx].x) <= 1e-6f && holeCW[i].y < holeCW[mIdx].y)) {
            mIdx = i;
        }
    }
    const math::Vec2f M = holeCW[mIdx];

    // 2. Intersect horizontal ray M + t*(1, 0), t >= 0 with all edges of outerCCW.
    float bestX = 1e30f;
    size_t hitEdgeStart = 0;
    const size_t n = outerCCW.size();

    for (size_t i = 0; i < n; ++i) {
        const math::Vec2f a = outerCCW[i];
        const math::Vec2f b = outerCCW[(i + 1) % n];
        if ((a.y > M.y && b.y > M.y) || (a.y < M.y && b.y < M.y)) {
            continue;
        }
        if (std::abs(b.y - a.y) <= 1e-7f) {
            continue;
        }
        // Only consider downward edges of CCW outer/hole boundary facing M from the right (a.y < b.y on outer right wall)
        const float t = (M.y - a.y) / (b.y - a.y);
        if (t < -1e-6f || t > 1.0f + 1e-6f) {
            continue;
        }
        const float xInt = a.x + t * (b.x - a.x);
        if (xInt >= M.x - 1e-5f && xInt < bestX) {
            bestX = xInt;
            hitEdgeStart = i;
        }
    }

    const math::Vec2f I{bestX, M.y};
    const size_t e0 = hitEdgeStart;
    const size_t e1 = (hitEdgeStart + 1) % n;
    size_t bridgeOuterIdx = (outerCCW[e0].x >= outerCCW[e1].x) ? e0 : e1;
    if (samePoint2D(outerCCW[e0], I)) {
        bridgeOuterIdx = e0;
    } else if (samePoint2D(outerCCW[e1], I)) {
        bridgeOuterIdx = e1;
    }

    const math::Vec2f Pvis = outerCCW[bridgeOuterIdx];
    // 3. Check if any reflex vertex of outerCCW lies inside triangle (M, I, Pvis); pick smallest angle.
    if (!samePoint2D(Pvis, I)) {
        const math::Vec2f triA = M;
        math::Vec2f triB = I;
        math::Vec2f triC = Pvis;
        if ((triB - triA).cross(triC - triA) < 0.0f) {
            std::swap(triB, triC);
        }

        float bestCosSq = -1.0f;
        float bestDistSq = 1e30f;
        for (size_t i = 0; i < n; ++i) {
            const math::Vec2f prev = outerCCW[(i + n - 1) % n];
            const math::Vec2f curr = outerCCW[i];
            const math::Vec2f next = outerCCW[(i + 1) % n];
            const bool isReflex = ((curr - prev).cross(next - curr) < 1e-6f);
            if (!isReflex) {
                continue;
            }
            if (samePoint2D(curr, M) || samePoint2D(curr, Pvis)) {
                continue;
            }
            if (pointInTriangle2D(curr, triA, triB, triC)) {
                const math::Vec2f d = curr - M;
                const float dSq = d.dot(d);
                if (dSq > 1e-10f && d.x >= 0.0f) {
                    const float cosSq = (d.x * d.x) / dSq;
                    if (cosSq > bestCosSq + 1e-6f ||
                        (std::abs(cosSq - bestCosSq) <= 1e-6f && dSq < bestDistSq)) {
                        bestCosSq = cosSq;
                        bestDistSq = dSq;
                        bridgeOuterIdx = i;
                    }
                }
            }
        }
    }

    // 4. Build merged polygon: outer[0..bridgeOuterIdx] -> holeCW[mIdx..mIdx+holeSize] -> outer[bridgeOuterIdx..n-1]
    std::vector<math::Vec2f> merged;
    merged.reserve(outerCCW.size() + holeCW.size() + 2);
    for (size_t i = 0; i <= bridgeOuterIdx; ++i) {
        merged.push_back(outerCCW[i]);
    }
    for (size_t k = 0; k <= holeCW.size(); ++k) {
        merged.push_back(holeCW[(mIdx + k) % holeCW.size()]);
    }
    for (size_t i = bridgeOuterIdx; i < n; ++i) {
        merged.push_back(outerCCW[i]);
    }
    outerCCW.swap(merged);
}

struct Tri2D {
    math::Vec2f a;
    math::Vec2f b;
    math::Vec2f c;
};

std::vector<Tri2D> earClipPolygon(const std::vector<math::Vec2f>& poly) {
    std::vector<Tri2D> tris;
    if (poly.size() < 3) {
        return tris;
    }

    std::vector<size_t> active;
    active.reserve(poly.size());
    for (size_t i = 0; i < poly.size(); ++i) {
        if (active.empty() || !samePoint2D(poly[active.back()], poly[i])) {
            active.push_back(i);
        }
    }
    if (active.size() > 1 && samePoint2D(poly[active.front()], poly[active.back()])) {
        active.pop_back();
    }

    int guard = static_cast<int>(active.size() * active.size()) + 16;
    while (active.size() >= 3 && guard-- > 0) {
        const size_t m = active.size();
        if (m == 3) {
            const math::Vec2f a = poly[active[0]];
            const math::Vec2f b = poly[active[1]];
            const math::Vec2f c = poly[active[2]];
            if ((b - a).cross(c - a) > 1e-7f) {
                tris.push_back({a, b, c});
            }
            break;
        }

        int bestEar = -1;
        float bestQuality = -1.0f;

        for (size_t i = 0; i < m; ++i) {
            const math::Vec2f a = poly[active[(i + m - 1) % m]];
            const math::Vec2f b = poly[active[i]];
            const math::Vec2f c = poly[active[(i + 1) % m]];

            const float area2 = (b - a).cross(c - a);
            if (area2 <= 1e-7f) {
                continue;
            }

            bool containsOther = false;
            for (size_t k = 0; k < m; ++k) {
                if (k == (i + m - 1) % m || k == i || k == (i + 1) % m) {
                    continue;
                }
                const math::Vec2f p = poly[active[k]];
                if (samePoint2D(p, a) || samePoint2D(p, b) || samePoint2D(p, c)) {
                    continue;
                }
                if (pointInTriangle2D(p, a, b, c)) {
                    containsOther = true;
                    break;
                }
            }
            if (containsOther) {
                continue;
            }

            const float perimSq = (b - a).dot(b - a) + (c - b).dot(c - b) + (a - c).dot(a - c);
            const float quality = area2 / std::max(perimSq, 1e-6f);
            if (quality > bestQuality) {
                bestQuality = quality;
                bestEar = static_cast<int>(i);
            }
        }

        if (bestEar >= 0) {
            const size_t idx = static_cast<size_t>(bestEar);
            const math::Vec2f a = poly[active[(idx + m - 1) % m]];
            const math::Vec2f b = poly[active[idx]];
            const math::Vec2f c = poly[active[(idx + 1) % m]];
            tris.push_back({a, b, c});
            active.erase(active.begin() + bestEar);
        } else {
            // Remove collinear / zero-area bridge spike vertex if present.
            bool removedCollinear = false;
            for (size_t i = 0; i < m; ++i) {
                const math::Vec2f a = poly[active[(i + m - 1) % m]];
                const math::Vec2f b = poly[active[i]];
                const math::Vec2f c = poly[active[(i + 1) % m]];
                if (std::abs((b - a).cross(c - a)) <= 1e-6f) {
                    active.erase(active.begin() + static_cast<std::ptrdiff_t>(i));
                    removedCollinear = true;
                    break;
                }
            }
            if (!removedCollinear) {
                break;
            }
        }
    }

    return tris;
}

float computeWallVertexAO(float x, float y, float halfW, float wallH) {
    const float distFloor = y;
    const float distCeil = wallH - y;
    const float distSide = halfW - std::abs(x);
    const float minEdge = std::min({distFloor, distCeil, distSide});
    const float t = std::clamp(minEdge / 0.65f, 0.0f, 1.0f);
    return 0.78f + 0.22f * t;
}

void pushQuad(
    MeshData& mesh,
    const math::Vec3f& p0,
    const math::Vec3f& p1,
    const math::Vec3f& p2,
    const math::Vec3f& p3,
    const math::Vec2f& uv0,
    const math::Vec2f& uv1,
    const math::Vec2f& uv2,
    const math::Vec2f& uv3,
    float ao0,
    float ao1,
    float ao2,
    float ao3
) {
    math::Vec3f n = (p1 - p0).cross(p2 - p0).normalized();
    if (n.lengthSq() < 0.5f) {
        n = (p2 - p0).cross(p3 - p0).normalized();
    }
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({p0, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv0, ao0});
    mesh.vertices.push_back({p1, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv1, ao1});
    mesh.vertices.push_back({p2, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv2, ao2});
    mesh.vertices.push_back({p3, n, {1.0f, 0.0f, 0.0f, 1.0f}, uv3, ao3});
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 3);
}

} // namespace

ArchWallResult ArchBuilder::buildWall(const WallSpec& spec) {
    ArchWallResult result;
    const float halfW = 0.5f * spec.width;
    const float wallH = spec.height;
    const float hz = 0.5f * spec.thickness;

    struct OpeningEntry {
        WallOpening op;
        std::vector<math::Vec2f> ccw;
        bool touchesFloor = false;
        float xMax = 0.0f;
    };

    std::vector<OpeningEntry> floorDoors;
    std::vector<OpeningEntry> interiorWindows;

    for (const WallOpening& rawOp : spec.openings) {
        OpeningEntry entry{};
        entry.op = rawOp;
        entry.ccw = makeOpeningContourCCW(rawOp);
        entry.touchesFloor = (rawOp.bottomY <= 1e-4f);
        entry.xMax = rawOp.centerX + 0.5f * rawOp.width;

        if (entry.touchesFloor) {
            floorDoors.push_back(entry);
        } else {
            interiorWindows.push_back(entry);
        }

        if (rawOp.emitPortalAnchor) {
            PortalAnchor anchor{};
            anchor.name = rawOp.name;
            const float midY = rawOp.bottomY + 0.5f * rawOp.height;
            anchor.localFrame = math::translation({rawOp.centerX, midY, 0.0});
            anchor.halfExtents = {0.5f * rawOp.width, 0.5f * rawOp.height};
            anchor.localClipPolygon.reserve(entry.ccw.size());
            for (const math::Vec2f& pt : entry.ccw) {
                anchor.localClipPolygon.push_back({pt.x - rawOp.centerX, pt.y - midY, 0.0f});
            }
            result.portalAnchors.push_back(anchor);
        }
    }

    std::sort(floorDoors.begin(), floorDoors.end(), [](const OpeningEntry& a, const OpeningEntry& b) {
        return a.op.centerX < b.op.centerX;
    });
    std::sort(interiorWindows.begin(), interiorWindows.end(), [](const OpeningEntry& a, const OpeningEntry& b) {
        return a.xMax > b.xMax;
    });

    // 1. Construct CCW outer polygon, splicing floor-level doorways along y = 0.
    std::vector<math::Vec2f> outerCCW;
    outerCCW.push_back({-halfW, 0.0f});
    for (const OpeningEntry& door : floorDoors) {
        // door.ccw starts with (xL, 0) -> (xR, 0) -> [up right jamb, over arch, down left jamb].
        // Along the wall bottom left-to-right, we trace (xL, 0) -> up left jamb -> over arch -> (xR, 0)!
        outerCCW.push_back(door.ccw[0]);
        for (size_t k = door.ccw.size() - 1; k >= 1; --k) {
            outerCCW.push_back(door.ccw[k]);
        }
    }
    outerCCW.push_back({+halfW, 0.0f});
    outerCCW.push_back({+halfW, wallH});
    outerCCW.push_back({-halfW, wallH});

    // 2. Splice elevated interior windows via Eberly horizontal ray bridging.
    for (const OpeningEntry& win : interiorWindows) {
        std::vector<math::Vec2f> holeCW(win.ccw.rbegin(), win.ccw.rend());
        spliceInteriorHoleIntoPolygon(outerCCW, holeCW);
    }

    // 3. Ear-clip merged 2D wall face and emit +Z front skin & -Z back skin.
    const std::vector<Tri2D> wallTris = earClipPolygon(outerCCW);
    MeshData& mesh = result.mesh;
    const uint32_t wallIndexStart = 0;

    for (const Tri2D& t : wallTris) {
        const float aoA = computeWallVertexAO(t.a.x, t.a.y, halfW, wallH);
        const float aoB = computeWallVertexAO(t.b.x, t.b.y, halfW, wallH);
        const float aoC = computeWallVertexAO(t.c.x, t.c.y, halfW, wallH);

        // Front face (+Z)
        {
            const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
            const math::Vec3f n{0.0f, 0.0f, 1.0f};
            mesh.vertices.push_back({{t.a.x, t.a.y, +hz}, n, {1.0f, 0.0f, 0.0f, 1.0f}, {t.a.x + halfW, t.a.y}, aoA});
            mesh.vertices.push_back({{t.b.x, t.b.y, +hz}, n, {1.0f, 0.0f, 0.0f, 1.0f}, {t.b.x + halfW, t.b.y}, aoB});
            mesh.vertices.push_back({{t.c.x, t.c.y, +hz}, n, {1.0f, 0.0f, 0.0f, 1.0f}, {t.c.x + halfW, t.c.y}, aoC});
            mesh.indices.push_back(base + 0);
            mesh.indices.push_back(base + 1);
            mesh.indices.push_back(base + 2);
        }
        // Back face (-Z, reversed winding so outward normal is -Z)
        {
            const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
            const math::Vec3f n{0.0f, 0.0f, -1.0f};
            mesh.vertices.push_back({{t.a.x, t.a.y, -hz}, n, {-1.0f, 0.0f, 0.0f, 1.0f}, {halfW - t.a.x, t.a.y}, aoA});
            mesh.vertices.push_back({{t.c.x, t.c.y, -hz}, n, {-1.0f, 0.0f, 0.0f, 1.0f}, {halfW - t.c.x, t.c.y}, aoC});
            mesh.vertices.push_back({{t.b.x, t.b.y, -hz}, n, {-1.0f, 0.0f, 0.0f, 1.0f}, {halfW - t.b.x, t.b.y}, aoB});
            mesh.indices.push_back(base + 0);
            mesh.indices.push_back(base + 1);
            mesh.indices.push_back(base + 2);
        }
    }

    // 4. Outer perimeter thickness strips (left, right, top, and segmented bottom around floor doors).
    // Right (+X)
    pushQuad(mesh, {+halfW, 0.0f, +hz}, {+halfW, 0.0f, -hz}, {+halfW, wallH, -hz}, {+halfW, wallH, +hz},
             {0.0f, 0.0f}, {spec.thickness, 0.0f}, {spec.thickness, wallH}, {0.0f, wallH},
             0.82f, 0.82f, 0.95f, 0.95f);
    // Left (-X)
    pushQuad(mesh, {-halfW, 0.0f, -hz}, {-halfW, 0.0f, +hz}, {-halfW, wallH, +hz}, {-halfW, wallH, -hz},
             {0.0f, 0.0f}, {spec.thickness, 0.0f}, {spec.thickness, wallH}, {0.0f, wallH},
             0.82f, 0.82f, 0.95f, 0.95f);
    // Top (+Y)
    pushQuad(mesh, {-halfW, wallH, +hz}, {+halfW, wallH, +hz}, {+halfW, wallH, -hz}, {-halfW, wallH, -hz},
             {0.0f, 0.0f}, {spec.width, 0.0f}, {spec.width, spec.thickness}, {0.0f, spec.thickness},
             0.96f, 0.96f, 0.96f, 0.96f);
    // Bottom (-Y) segments between floor doors
    float curBottomX = -halfW;
    for (const OpeningEntry& door : floorDoors) {
        const float doorLeft = door.op.centerX - 0.5f * door.op.width;
        const float doorRight = door.op.centerX + 0.5f * door.op.width;
        if (doorLeft > curBottomX + 1e-4f) {
            const float segW = doorLeft - curBottomX;
            pushQuad(mesh,
                     {curBottomX, 0.0f, -hz}, {doorLeft, 0.0f, -hz}, {doorLeft, 0.0f, +hz}, {curBottomX, 0.0f, +hz},
                     {0.0f, 0.0f}, {segW, 0.0f}, {segW, spec.thickness}, {0.0f, spec.thickness},
                     0.78f, 0.78f, 0.78f, 0.78f);
        }
        curBottomX = std::max(curBottomX, doorRight);
    }
    if (+halfW > curBottomX + 1e-4f) {
        const float segW = +halfW - curBottomX;
        pushQuad(mesh,
                 {curBottomX, 0.0f, -hz}, {+halfW, 0.0f, -hz}, {+halfW, 0.0f, +hz}, {curBottomX, 0.0f, +hz},
                 {0.0f, 0.0f}, {segW, 0.0f}, {segW, spec.thickness}, {0.0f, spec.thickness},
                 0.78f, 0.78f, 0.78f, 0.78f);
    }

    // 5. Stitch inner opening jambs / sills / arch soffits with recessed Cavity AO.
    auto stitchOpeningJambs = [&](const OpeningEntry& entry) {
        const auto& c = entry.ccw;
        float arcAcc = 0.0f;
        for (size_t i = 0; i < c.size(); ++i) {
            // Skip floor gap edge (c[0] -> c[1]) if opening touches the floor.
            if (entry.touchesFloor && i == 0) {
                continue;
            }
            const math::Vec2f a = c[i];
            const math::Vec2f b = c[(i + 1) % c.size()];
            const float segLen = (b - a).length();
            if (segLen <= 1e-6f) {
                continue;
            }
            // Winding (a,+hz) -> (b,+hz) -> (b,-hz) -> (a,-hz) produces inward normal (-e.y, +e.x, 0)!
            pushQuad(
                mesh,
                {a.x, a.y, +hz},
                {b.x, b.y, +hz},
                {b.x, b.y, -hz},
                {a.x, a.y, -hz},
                {arcAcc, 0.0f},
                {arcAcc + segLen, 0.0f},
                {arcAcc + segLen, spec.thickness},
                {arcAcc, spec.thickness},
                0.80f,
                0.80f,
                0.72f,
                0.72f
            );
            arcAcc += segLen;
        }
    };

    for (const OpeningEntry& door : floorDoors) {
        stitchOpeningJambs(door);
    }
    for (const OpeningEntry& win : interiorWindows) {
        stitchOpeningJambs(win);
    }

    const uint32_t wallIndexCount = static_cast<uint32_t>(mesh.indices.size()) - wallIndexStart;
    if (wallIndexCount > 0) {
        SubMesh smWall{};
        smWall.name = "wall_body";
        smWall.materialName = spec.wallMaterial;
        smWall.indexOffset = wallIndexStart;
        smWall.indexCount = wallIndexCount;
        mesh.subMeshes.push_back(smWall);
    }

    // 6. Optional architectural casing trim around openings (+Z and -Z faces).
    const uint32_t trimIndexStart = static_cast<uint32_t>(mesh.indices.size());
    auto emitOpeningTrim = [&](const OpeningEntry& entry) {
        const float tw = entry.op.trimWidth;
        const float td = entry.op.trimDepth;
        if (tw <= 1e-4f || td <= 1e-4f) {
            return;
        }
        const auto& c = entry.ccw;
        const size_t m = c.size();
        // Compute outward-from-opening offset miter normals at each contour vertex.
        std::vector<math::Vec2f> outerRing(m);
        for (size_t i = 0; i < m; ++i) {
            const math::Vec2f prev = c[(i + m - 1) % m];
            const math::Vec2f curr = c[i];
            const math::Vec2f next = c[(i + 1) % m];
            const math::Vec2f ePrev = (curr - prev);
            const math::Vec2f eNext = (next - curr);
            const float lPrev = ePrev.length();
            const float lNext = eNext.length();
            // Outward from hole (into wall face) for CCW contour is (+e.y, -e.x) / |e|.
            const math::Vec2f nPrev = (lPrev > 1e-6f) ? math::Vec2f{ePrev.y / lPrev, -ePrev.x / lPrev} : math::Vec2f{0.0f, 1.0f};
            const math::Vec2f nNext = (lNext > 1e-6f) ? math::Vec2f{eNext.y / lNext, -eNext.x / lNext} : math::Vec2f{0.0f, 1.0f};
            math::Vec2f miter = nPrev + nNext;
            const float mLen = miter.length();
            if (mLen > 1e-5f) {
                miter = miter * (1.0f / mLen);
                const float denom = std::max(miter.dot(nNext), 0.5f);
                outerRing[i] = curr + miter * (tw / denom);
            } else {
                outerRing[i] = curr + nNext * tw;
            }
            if (entry.touchesFloor && (i == 0 || i == 1)) {
                outerRing[i].y = curr.y;
            }
        }

        for (size_t i = 0; i < m; ++i) {
            if (entry.touchesFloor && i == 0) {
                continue;
            }
            const size_t j = (i + 1) % m;
            const math::Vec2f i0 = c[i];
            const math::Vec2f i1 = c[j];
            const math::Vec2f o0 = outerRing[i];
            const math::Vec2f o1 = outerRing[j];
            const float segLen = (i1 - i0).length();

            // Front (+Z + td) face & outer return bevel
            pushQuad(mesh,
                     {i0.x, i0.y, hz + td}, {o0.x, o0.y, hz + td}, {o1.x, o1.y, hz + td}, {i1.x, i1.y, hz + td},
                     {0.0f, 0.0f}, {tw, 0.0f}, {tw, segLen}, {0.0f, segLen},
                     0.98f, 0.94f, 0.94f, 0.98f);
            pushQuad(mesh,
                     {o0.x, o0.y, hz + td}, {o0.x, o0.y, hz}, {o1.x, o1.y, hz}, {o1.x, o1.y, hz + td},
                     {0.0f, 0.0f}, {td, 0.0f}, {td, segLen}, {0.0f, segLen},
                     0.90f, 0.80f, 0.80f, 0.90f);
            pushQuad(mesh,
                     {i0.x, i0.y, hz}, {i0.x, i0.y, hz + td}, {i1.x, i1.y, hz + td}, {i1.x, i1.y, hz},
                     {0.0f, 0.0f}, {td, 0.0f}, {td, segLen}, {0.0f, segLen},
                     0.82f, 0.94f, 0.94f, 0.82f);

            // Back (-Z - td) face & outer return bevel
            pushQuad(mesh,
                     {i0.x, i0.y, -hz - td}, {i1.x, i1.y, -hz - td}, {o1.x, o1.y, -hz - td}, {o0.x, o0.y, -hz - td},
                     {0.0f, 0.0f}, {0.0f, segLen}, {tw, segLen}, {tw, 0.0f},
                     0.98f, 0.98f, 0.94f, 0.94f);
            pushQuad(mesh,
                     {o0.x, o0.y, -hz}, {o0.x, o0.y, -hz - td}, {o1.x, o1.y, -hz - td}, {o1.x, o1.y, -hz},
                     {0.0f, 0.0f}, {td, 0.0f}, {td, segLen}, {0.0f, segLen},
                     0.80f, 0.90f, 0.90f, 0.80f);
            pushQuad(mesh,
                     {i0.x, i0.y, -hz - td}, {i0.x, i0.y, -hz}, {i1.x, i1.y, -hz}, {i1.x, i1.y, -hz - td},
                     {0.0f, 0.0f}, {td, 0.0f}, {td, segLen}, {0.0f, segLen},
                     0.94f, 0.82f, 0.82f, 0.94f);
        }
    };

    for (const OpeningEntry& door : floorDoors) {
        emitOpeningTrim(door);
    }
    for (const OpeningEntry& win : interiorWindows) {
        emitOpeningTrim(win);
    }

    const uint32_t trimIndexCount = static_cast<uint32_t>(mesh.indices.size()) - trimIndexStart;
    if (trimIndexCount > 0) {
        SubMesh smTrim{};
        smTrim.name = "opening_trim";
        smTrim.materialName = spec.trimMaterial;
        smTrim.indexOffset = trimIndexStart;
        smTrim.indexCount = trimIndexCount;
        mesh.subMeshes.push_back(smTrim);
    }

    mesh.recomputeTangents();
    return result;
}

MeshData ArchBuilder::buildStandaloneArch(
    float outerWidth,
    float outerHeight,
    float depth,
    float openingWidth,
    float openingHeight,
    OpeningShape shape,
    int archSegments,
    const std::string& materialName
) {
    WallSpec spec{};
    spec.width = outerWidth;
    spec.height = outerHeight;
    spec.thickness = depth;
    spec.wallMaterial = materialName;
    spec.trimMaterial = materialName;

    WallOpening op{};
    op.name = "arch_aperture";
    op.shape = shape;
    op.centerX = 0.0f;
    op.bottomY = 0.0f;
    op.width = std::min(openingWidth, outerWidth * 0.82f);
    op.height = std::min(openingHeight, outerHeight * 0.86f);
    op.archSegments = archSegments;
    op.trimWidth = outerWidth * 0.06f;
    op.trimDepth = depth * 0.10f;
    op.emitPortalAnchor = false;
    spec.openings.push_back(op);

    ArchWallResult built = buildWall(spec);
    // Shift Y by -outerHeight/2 so the standalone grabbable arch is centered around (0, 0, 0).
    MeshData centered;
    centered.append(built.mesh, math::translation({0.0, -0.5 * outerHeight, 0.0}), "standalone_arch", materialName);
    return centered;
}

} // namespace axiom::geometry
