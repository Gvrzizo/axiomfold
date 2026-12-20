#include "engine/render/PortalPass.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using namespace axiom::render;
using math::rotationY;
using math::translation;

void check(bool ok, const char* what) {
    if (ok) return;
    std::fprintf(stderr, "Aperture failed: %s\n", what);
    std::exit(EXIT_FAILURE);
}

CameraRenderParams camera(Vec3d eye = {}, double yaw = 0, double size = 1) {
    CameraRenderParams c{};
    c.cameraPosInCell = eye;
    c.viewMatrix = math::invert4x4(translation(eye) * rotationY(yaw) * math::scaleMatrix(size, size, size));
    c.projMatrix = math::curvedPerspective(0, c.fovYRadians, 4./3, c.nearDist, c.farDist);
    c.maxPortalDepth = 4;
    return c;
}

void nested() {
    // The pointed arch excludes both upper corners of its bounding box.
    const std::vector<Vec3f> arch{{-1,-1,0}, {1,-1,0}, {1,0,0}, {0,1,0}, {-1,0,0}};
    for (int parity : {1, -1}) {
        WorldState w;
        w.addCell("outside");
        w.addCell("hall");
        w.addCell("beyond");
        const auto entry = translation({0,0,-4});
        w.addPortalPair(0, 1, entry, entry * rotationY(math::kPi), {1,1}, arch, 1, parity);
        auto child = [&](Vec3d p) {
            return w.addPortalEdge(1, 2, translation(p), Mat4d::identity(), {.1f,.1f});
        };
        child({1.4,1.4,-8}); // projected into the missing corner
        child({0,0,-3});    // before the oblique near plane
        const auto visible = child({.9,1.25,-8}); // sliver inside arch
        const auto tree = PortalPass::collectVisiblePortals(w, camera());
        check(tree.size() == 1 && tree[0].parity == parity, "mirrored parent view");
        const auto& children = tree[0].children;
        check(children.size() == 1 && children[0].portalId == visible, "arch silhouette and incoming plane");
        check(children[0].scissorRect.w < 10, "tight projected sliver scissor");
    }
}

void siblings() {
    WorldState w;
    w.addCell("outside");
    w.addCell("inside");
    auto add = [&](Vec3d p) {
        return w.addPortalEdge(0, 1, translation(p), Mat4d::identity(), {1,1});
    };
    add({0,0,-8});                         // completely contained
    const auto part = add({1.25,0,-8});   // visible on the right
    const auto front = add({0,0,-4});
    add({0,0,-90});                        // beyond the far plane
    const auto tree = PortalPass::collectVisiblePortals(w, camera());
    check(tree.size() == 2 && tree[0].portalId == part && tree[1].portalId == front,
          "occlusion independent of insertion order, partial overlap preserved");
}

void obliqueScale() {
    for (double ratio : {.125, .5, 1., 2., 8.}) {
        WorldState w;
        w.addCell("outside");
        w.addCell("inside");
        const auto src = translation({0,0,-3}) * rotationY(.71);
        const auto dst = translation({1,0,2}) * rotationY(-.24);
        w.addPortalPair(0, 1, src, dst, {1,1}, {}, ratio);
        const auto c = camera();
        const auto tree = PortalPass::collectVisiblePortals(w, c);
        check(tree.size() == 1, "oblique scale view");
        const auto& n = tree[0];
        const auto clip = n.dstObliqueProj * n.dstView * dst;
        const auto front = clip * Vec4d{0,0,.001*ratio,1};
        const auto back = clip * Vec4d{0,0,-.001*ratio,1};
        check(front.z > -front.w && back.z < -back.w, "hide geometry before a scaled seam");
        const auto p = c.projMatrix * c.viewMatrix * src * Vec4d{.23,.48,0,1};
        const auto q = clip * Vec4d{-.23*ratio,.48*ratio,0,1};
        check(std::hypot(p.x/p.w-q.x/q.w, p.y/p.w-q.y/q.w) < 1e-12, "same ray for both halves");
    }
}

// Interpolate depth in the actual triangles sent to the stencil pass.
double maskDepth(const std::vector<Vec3f>& mask, double x, double y) {
    for (size_t i = 2; i < mask.size(); i += 3) {
        const auto a = mask[i-2].toDouble(), b = mask[i-1].toDouble(), c = mask[i].toDouble();
        const auto u = b-a, v = c-a;
        const double det = u.x*v.y - u.y*v.x;
        if (std::abs(det) < 1.e-12) continue;
        const double s = ((x-a.x)*v.y - (y-a.y)*v.x)/det;
        const double t = ((y-a.y)*u.x - (x-a.x)*u.y)/det;
        if (s >= -1.e-7 && t >= -1.e-7 && s + t <= 1.0000001) return a.z + u.z*s + v.z*t;
    }
    return 2; // outside
}

void crossing() {
    WorldState w;
    w.addCell("outside");
    w.addCell("inside");
    w.addPortalPair(0, 1, Mat4d::identity(), rotationY(math::kPi), {1,1}, {}, .5);
    // The upper and right jamb, near plane, and forward eye plane all cut
    // the same opening. Compare its stencil to direct eye rays, including
    // the ordinary depth on the portion farther than nearDist.
    for (double size : {.125, 1., 4.}) {
        const double yaw = -1.1;
        const auto c = camera({1-.20*size, 1-.06*size, .04*size}, yaw, size);
        const auto tree = PortalPass::collectVisiblePortals(w, c);
        check(tree.size() == 1 && tree.front().usePortalPocket, "oblique eye-plane crossing");
        int capped = 0, regular = 0, missed = 0;
        for (int j = 7; j < c.viewportHeight; j += 31) {
            for (int i = 11; i < c.viewportWidth; i += 29) {
                const double x = 2*(i+.5)/c.viewportWidth-1;
                const double y = 2*(j+.5)/c.viewportHeight-1;
                const double z = maskDepth(tree.front().pocketTriangles, x, y);
                const auto d = rotationY(yaw) * Vec4d{x/c.projMatrix(0,0), y/c.projMatrix(1,1), -1, 0};
                const double t = -.04/d.z;
                const auto point = c.cameraPosInCell + d.xyz() * (t*size);
                if (t <= 0 || std::abs(point.x) > 1 || std::abs(point.y) > 1) {
                    check(z == 2, "mask never spills around the reveal or behind the eye");
                    ++missed;
                } else {
                    const auto p = c.projMatrix * Vec4d{0,0,-t,1};
                    check(std::abs(z - std::max(-1., p.z/p.w)) < 1e-5, "continuous depth across near clip");
                    if (t < c.nearDist) ++capped; else ++regular;
                }
            }
        }
        check(missed && regular && capped, "sample all three regions");
        const auto seam = PortalPass::collectVisiblePortals(w, camera({}, 0, size));
        check(seam.size() == 1 && maskDepth(seam[0].pocketTriangles, .3, .2) == -1, "eye on seam");
        // A parallel view from nearly on the seam used to collapse all
        // depth on each ray and reveal the floor through the jamb.
        const auto side = PortalPass::collectVisiblePortals(w, camera({0,0,1e-8*size}, -math::kPi/2, size));
        check(side.size() == 1 && side[0].scissorRect.w < 515, "sideways half viewport");
        const auto& proj = side[0].dstObliqueProj;
        const auto a = proj * Vec4d{.3,0,-1,1}, b = proj * Vec4d{.6,0,-2,1};
        check(b.z/b.w - a.z/a.w > .01, "ordinary depth when the oblique projection degenerates");
        check(PortalPass::collectVisiblePortals(w, camera({0,0,.01}, math::kPi, size)).empty(),
              "look away while in doorway");
        check(PortalPass::collectVisiblePortals(w, camera({0,0,-.01}, 0, size)).empty(),
              "never expose a one-sided doorway from behind");
    }
}
} // namespace

int main() {
    nested();
    siblings();
    obliqueScale();
    crossing();
}
