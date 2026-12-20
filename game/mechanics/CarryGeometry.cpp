#include "game/mechanics/CarryGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace axiom::game::cargo {
namespace {
Vec3d point(const Mat4d &m, Vec3d p) {
    return (m * Vec4d{p.x, p.y, p.z, 1}).xyz();
}
Vec3d vector(const Mat4d &m, Vec3d v) {
    return (m * Vec4d{v.x, v.y, v.z, 0}).xyz();
}
Vec3d abs3(Vec3d p) {
    return {std::abs(p.x), std::abs(p.y), std::abs(p.z)};
}

struct Box {
    Vec3d centre, x, z, h;

    Box(const ManifoldPose &p, Vec3d half)
        : centre(p.frame.col(3).xyz()), x(p.frame.col(0).xyz()), z(p.frame.col(2).xyz()),
          h(half * p.uniformScale) {}

    Vec3d local(Vec3d p) const {
        const Vec3d r = p - centre;
        return {r.dot(x), r.y, r.dot(z)};
    }
};

// Intersect a horizontal rectangle with the plane of an upright window.
// Only the actual slice has to fit. Using the entire silhouette instead can
// stop a long beam whose tip would pass obliquely through a narrow opening.
enum class Slice { None, Inside, Blocked };
Slice section(const Box &b, const PortalEdge &edge, double epsilon, const PortalEdge *limit = nullptr) {
    const Vec3d normal = edge.srcFrame.col(2).xyz();
    const Vec3d right = edge.srcFrame.col(0).xyz();
    const Vec3d delta = b.centre - edge.srcFrame.col(3).xyz();
    const double radius = std::abs(normal.dot(b.x)) * b.h.x + std::abs(normal.dot(b.z)) * b.h.z;
    if (std::abs(delta.dot(normal)) >= radius - epsilon) return Slice::None;
    const Vec3d x = b.x * b.h.x, z = b.z * b.h.z;
    const Vec3d corners[] = {delta - x - z, delta + x - z, delta + x + z, delta - x + z};
    double lo = 1e30, hi = -1e30;
    for (int i = 0; i < 4; ++i) {
        const Vec3d a = corners[i], d = corners[(i + 1) % 4] - a;
        const double step = d.dot(normal);
        if (std::abs(step) < 1e-14) continue;
        const double t = -a.dot(normal) / step;
        if (t < -1e-10 || t > 1 + 1e-10) continue;
        const double u = (a + d * t).dot(right);
        lo = std::min(lo, u);
        hi = std::max(hi, u);
    }

    const auto &poly = edge.localClipPolygon;
    const double bottom = delta.y - b.h.y, top = delta.y + b.h.y;
    if (lo >= edge.halfExtents.x || hi <= -edge.halfExtents.x || bottom >= edge.halfExtents.y ||
        top <= -edge.halfExtents.y)
        return Slice::None;
    if (limit) {
        // Only the tip in this cell can reach a second opening. Disregard
        // any continuation of the full box behind the incoming window.
        const Vec3d n = limit->srcFrame.col(2).xyz();
        const Vec3d r = edge.srcFrame.col(3).xyz() - limit->srcFrame.col(3).xyz();
        if (r.dot(n) + std::max(lo * right.dot(n), hi * right.dot(n)) <= epsilon) return Slice::None;
    }
    for (size_t i = 0; i < poly.size(); ++i) {
        const Vec3f a = poly[i], d = poly[(i + 1) % poly.size()] - a;
        // Minimum signed area over the four corners of the section.
        const double margin = d.x * ((d.x >= 0 ? bottom : top) - a.y) - d.y * ((d.y >= 0 ? hi : lo) - a.x);
        if (margin < -epsilon * d.length()) return Slice::Blocked;
    }
    return Slice::Inside;
}

// Clip a triangle against the six box planes and optionally a portal. A
// convex polygon gains at most one vertex per plane. Keeping the contact
// polygons also lets the release solver test real support on BOTH sides.
struct Polygon {
    std::array<Vec3d, 12> p;
    int count = 3;

    void clip(Vec3d n, double offset) {
        if (!count) return;
        int next = 0;
        std::array<Vec3d, 12> q;
        Vec3d a = p[count - 1];
        double da = a.dot(n) + offset;
        for (int i = 0; i < count; ++i) {
            const Vec3d b = p[i];
            const double db = b.dot(n) + offset;
            if ((da < 0) != (db < 0)) q[next++] = a + (b - a) * (da / (da - db));
            if (db >= 0) q[next++] = b;
            a = b;
            da = db;
        }
        std::copy_n(q.begin(), next, p.begin());
        count = next;
    }
};

bool touchesBody(const Box &box, const spatial::CapsuleState &body, double eps) {
    const Vec3d feet = box.local(body.pose.frame.col(3).xyz());
    const double r = body.baseRadius * body.pose.uniformScale;
    const double height = body.baseHeight * body.pose.uniformScale;
    const Vec3d gap{std::max(0., std::abs(feet.x) - box.h.x),
                    std::max({0., feet.y + r - box.h.y, -box.h.y - (feet.y + height - r)}),
                    std::max(0., std::abs(feet.z) - box.h.z)};
    return gap.lengthSq() < (r - eps) * (r - eps);
}

// Query one visible side in its own cell. In support mode collect just
// horizontal contacts under the footprint. Otherwise stop on penetration.
bool contacts(const Environment &env, const ManifoldPose &pose, PortalId split,
              std::vector<double> *angles = nullptr, bool fixedOnly = false) {
    const Box b(pose, env.half);
    const double eps = 2e-6 * pose.uniformScale;
    if (!angles && pose.cell == env.body.pose.cell && touchesBody(b, env.body, eps)) return true;
    const Vec3d ext = abs3(b.x) * b.h.x + abs3(b.z) * b.h.z + Vec3d{0, b.h.y, 0};
    const double bottom = -b.h.y;
    const double low = angles ? bottom - 16 * eps : bottom + eps;
    const double high = angles ? bottom + 16 * eps : b.h.y - eps;
    Vec3d cut;
    double offset = 0;
    if (split != INVALID_ID) {
        const auto &edge = env.world.portals[split];
        const Vec3d n = edge.srcFrame.col(2).xyz();
        cut = {n.dot(b.x), 0, n.dot(b.z)};
        offset = n.dot(b.centre - edge.srcFrame.col(3).xyz());
    }
    const Vec3d lo = b.centre + Vec3d{-ext.x, low, -ext.z};
    const Vec3d hi = b.centre + Vec3d{ext.x, high, ext.z};
    for (EntityId id : env.world.cells[pose.cell].entities) {
        if (id == env.id || id == env.other) continue;
        const Entity &e = env.world.entities[id];
        if (!e.visible || !e.collidable || e.meshId >= env.world.meshes.size()) continue;
        if (fixedOnly && e.grabbable) continue;
        const auto &mesh = env.world.meshes[e.meshId];
        if (!mesh.localBounds.valid()) continue;
        const Mat4d m = e.localModelMatrix();
        if (!mesh.localBounds.overlaps(m,lo,hi)) continue;

        const auto &indices = mesh.data.indices;
        for (const auto& range : mesh.ranges) {
            if (!range.bounds.overlaps(m,lo,hi)) continue;
            for (size_t j = range.first; j < range.end; j += 3) {
                Polygon poly;
                for (int k = 0; k < 3; ++k) {
                    const Vec3d v = mesh.data.vertices[indices[j + k]].position.toDouble();
                    poly.p[k] = b.local(point(m, v));
                }
                const Vec3d a = poly.p[0], u = poly.p[1], v = poly.p[2];
                if (std::max({a.y, u.y, v.y}) < low || std::min({a.y, u.y, v.y}) > high ||
                    std::min({a.x, u.x, v.x}) >= b.h.x - eps || std::max({a.x, u.x, v.x}) <= -b.h.x + eps ||
                    std::min({a.z, u.z, v.z}) >= b.h.z - eps || std::max({a.z, u.z, v.z}) <= -b.h.z + eps)
                    continue;
                if (angles && std::abs((u - a).cross(v - a).normalized().y) < .999) continue;
                poly.clip({0, 1, 0}, -low);
                poly.clip({0, -1, 0}, high);
                poly.clip({1, 0, 0}, b.h.x - eps);
                poly.clip({-1, 0, 0}, b.h.x - eps);
                poly.clip({0, 0, 1}, b.h.z - eps);
                poly.clip({0, 0, -1}, b.h.z - eps);
                if (split != INVALID_ID) poly.clip(cut, offset);
                if (poly.count && !angles) return true;
                for (int k = 0; k < poly.count; ++k) {
                    const auto p = poly.p[k];
                    if (std::hypot(p.x, p.z) > eps) angles->push_back(std::atan2(p.z, p.x));
                }
            }
        }
    }
    return false;
}

// A short move may transfer the centre once. Never switch windows by
// changing the camera path, even if the two edges lead to the same cell.
bool trial(const Environment &env, Placement &to, Vec3d delta, double yaw, PortalId &crossed) {
    auto &p = to.pose;
    const Vec3d from = p.frame.col(3).xyz(), end = from + delta;
    if (yaw != 0) p.frame = math::rotationY(yaw) * p.frame;
    p.frame.setCol(3, {end.x, end.y, end.z, 1});
    const double eps = 2e-6 * p.uniformScale;
    const Box b(p, env.half);
    PortalId split = INVALID_ID;
    for (PortalId id : env.world.cells[p.cell].outgoingPortals) {
        const PortalEdge &edge = env.world.portals[id];
        if (!edge.active || edge.twinId >= env.world.portals.size()) continue;
        const Vec3d n = edge.srcFrame.col(2).xyz(), origin = edge.srcFrame.col(3).xyz();
        if ((from - origin).dot(n) < -eps) continue;
        const auto slice = section(b, edge, eps);
        if (slice == Slice::None) continue;
        if (slice == Slice::Blocked || split != INVALID_ID) return false;
        split = id;
        if ((end - origin).dot(n) < -eps) crossed = id;
    }
    to.split = split;
    if (!env.clear(to)) return false;
    if (crossed != INVALID_ID) {
        const auto &edge = env.world.portals[crossed];
        p = through(p, edge);
        to.split = edge.twinId;
    }
    return true;
}
} // namespace

Vec4d boundary(const PortalEdge &edge) {
    const Vec3d n = edge.srcFrame.col(2).xyz();
    return {n.x, n.y, n.z, -n.dot(edge.srcFrame.col(3).xyz())};
}

ManifoldPose through(const ManifoldPose &pose, const PortalEdge &edge) {
    ManifoldPose p = pose;
    p.frame = edge.srcToDstMatrix * p.frame;
    for (int i = 0; i < 3; ++i) p.frame.setCol(i, p.frame.col(i) * (1 / edge.scaleRatio));
    p.parity *= edge.chiralityFlip;
    p.uniformScale *= edge.scaleRatio;
    p.cell = edge.dstCell;
    return p;
}

bool Environment::clear(Placement at) const {
    if (contacts(*this, at.pose, at.split)) return false;
    if (at.split == INVALID_ID) return true;
    const auto &edge = world.portals[at.split];
    const auto away = through(at.pose, edge);
    // There is one complementary mesh per object. Stop at a second opening
    // before a visible piece could enter a third room without a collider.
    for (PortalId id : world.cells[away.cell].outgoingPortals) {
        if (id == edge.twinId || !world.portals[id].active) continue;
        const auto slice =
            section(Box(away, half), world.portals[id], 2e-6 * away.uniformScale, &world.portals[edge.twinId]);
        if (slice != Slice::None) return false;
    }
    return !contacts(*this, away, edge.twinId);
}

bool Environment::underfoot(Placement at) const {
    auto above = [&](const ManifoldPose &p) {
        if (p.cell != body.pose.cell) return false;
        const Box b(p, half);
        const Vec3d feet = b.local(body.pose.frame.col(3).xyz());
        // The walker rests on the actual moulding, which can be slightly
        // lower than the enclosing box. Include the rounded rim of the cap.
        return feet.y >= 0 && touchesBody(b, body, -1e-5 * p.uniformScale);
    };
    if (above(at.pose)) return true;
    return at.split != INVALID_ID && above(through(at.pose, world.portals[at.split]));
}

bool Environment::balanced(Placement at, bool fixedOnly) const {
    std::vector<double> angles;
    contacts(*this, at.pose, at.split, &angles, fixedOnly);
    if (at.split != INVALID_ID) {
        const auto &edge = world.portals[at.split];
        contacts(*this, through(at.pose, edge), edge.twinId, &angles, fixedOnly);
    }
    // The centre of mass is strictly inside the convex hull of the support
    // polygons iff their directions leave no empty half-plane.
    if (angles.size() < 3) return false;
    std::sort(angles.begin(), angles.end());
    double gap = angles.front() + 2 * math::kPi - angles.back();
    for (size_t i = 1; i < angles.size(); ++i) gap = std::max(gap, angles[i] - angles[i - 1]);
    return gap < math::kPi - 1e-6;
}

Motion Environment::move(Placement start, Vec3d travel, double yaw) const {
    Motion result{start, {}, false};
    const double scale = start.pose.uniformScale;
    const double horizontal =
        std::hypot(travel.x, travel.z) + std::abs(yaw) * std::hypot(half.x, half.z) * scale;
    const double count = std::max(horizontal / std::min({half.x, half.z, .08}), std::abs(travel.y) / half.y);
    // Keep the sweep of every point shorter than a half extent in each
    // substep. Extreme input on a tiny object slows it down, never tunnels.
    const double requested = std::max(1., std::ceil(1.5 * count / scale));
    const int steps = static_cast<int>(std::min(64., requested));
    Vec3d stride = travel / requested;
    double turn = yaw / requested;
    auto attempt = [&](Vec3d d, double angle, bool refine) {
        Placement good = result.placement;
        PortalId crossing = INVALID_ID;
        double lo = 0, hi = 1;
        for (int i = 0; i < (refine ? 16 : 1); ++i) {
            // At a resting contact the nearest point is almost always the
            // starting point. One tiny probe avoids a full bisection.
            const double t = i == 0 ? 1 : i == 1 ? 1. / 16384. : (lo + hi) * .5;
            Placement candidate = result.placement;
            PortalId id = INVALID_ID;
            if (trial(*this, candidate, d * t, angle * t, id)) {
                good = candidate;
                crossing = id;
                lo = t;
                if (t == 1) break;
            } else {
                if (i == 1) break;
                hi = t;
            }
        }
        result.placement = good;
        if (crossing != INVALID_ID) {
            const auto &edge = world.portals[crossing];
            result.crossings.push_back(crossing);
            stride = vector(edge.srcToDstMatrix, stride);
            turn *= edge.chiralityFlip;
        }
        return lo == 1;
    };
    for (int i = 0; i < steps; ++i) {
        if (stride.lengthSq() == 0 && turn == 0) break;
        if (attempt(stride, turn, false)) continue;
        result.blocked = true;
        // Keep the tangential component at a wall or floor. A clamp discards
        // only the blocked component, not the remaining travel along the jamb.
        if (stride.y > 0 && !attempt({0, stride.y, 0}, 0, true)) stride.y = 0;
        if (turn && !attempt({}, turn, true)) turn = 0;
        // Retain the identity of each component when an opening turns the
        // moving coordinate frame through 90 degrees between the two tests.
        Vec3d first{stride.x, 0, 0}, second{0, 0, stride.z};
        auto slide = [&](Vec3d &axis) {
            if (axis.lengthSq() < 1e-24) return;
            const size_t before = result.crossings.size();
            const bool allowed = attempt(axis, 0, true);
            if (result.crossings.size() > before) {
                const auto &transfer = world.portals[result.crossings.back()].srcToDstMatrix;
                first = vector(transfer, first);
                second = vector(transfer, second);
            }
            if (!allowed) stride -= axis;
        };
        slide(first);
        slide(second);
        if (stride.y < 0 && !attempt({0, stride.y, 0}, 0, true)) stride.y = 0;
    }
    return result;
}
} // namespace axiom::game::cargo
