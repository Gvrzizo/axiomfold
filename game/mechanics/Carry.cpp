#include "game/mechanics/Carry.h"
#include "game/mechanics/CarryGeometry.h"
#include "engine/spatial/GeodesicRay.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {
namespace {
using Feedback = InteractionFeedback;
constexpr double fadeTime = .32;

Vec3d point(const Mat4d &m, Vec3d p) {
    return (m * Vec4d{p.x, p.y, p.z, 1}).xyz();
}
Vec3d vector(const Mat4d &m, Vec3d v) {
    return (m * Vec4d{v.x, v.y, v.z, 0}).xyz();
}
double armLength(const PlayerController &player) {
    return std::clamp(7.2 * player.capsule().pose.uniformScale, 4.8, 12.);
}

// A crossing by the hand and one by the eye cancel only at the SAME
// opening. Comparing cell IDs would conflate the two views of the store.
void extend(const WorldState &world, std::vector<PortalId> &path, PortalId edge) {
    if (!path.empty() && path.back() == world.portals[edge].twinId)
        path.pop_back();
    else
        path.push_back(edge);
}

Mat4d along(const WorldState &world, const std::vector<PortalId> &path) {
    Mat4d transfer = Mat4d::identity();
    for (PortalId id : path) transfer = world.portals[id].srcToDstMatrix * transfer;
    return transfer;
}

Vec3d grasp(const ManifoldPose &pose, Vec3d grip) {
    return point(pose.frame, grip * pose.uniformScale);
}

bool visible(const WorldState &world, const PlayerController &player, EntityId id, EntityId other,
             const cargo::Placement &at, const std::vector<PortalId> &path, Vec3d grip, double reachLimit) {
    const Vec3d atGrip = grasp(at.pose, grip);
    const Vec3d to = point(math::invert4x4(along(world, path)), atGrip) - player.eyePositionInCell();
    if (to.length() > reachLimit * 1.15 || to.normalized().dot(player.eyeForwardInCell()) < .58)
        return false;

    spatial::RayQueryOptions options;
    options.maxPortalHops = 2;
    options.maxDistance = to.length();
    options.ignoreEntity = id;
    options.ignoreEntity2 = other;
    options.onlyCollidableOrGrabbable = false;
    const auto ray =
        spatial::GeodesicRay::cast(world, player.capsule().pose.cell, player.eyePositionInCell(), to, options);
    if (ray.hitCell == INVALID_ID || (ray.hit && ray.totalDistance + .0001 < to.length())) return false;
    if (at.split == INVALID_ID) return ray.portalPath == path;
    const Vec4d plane = cargo::boundary(world.portals[at.split]);
    const double depth = plane.xyz().dot(atGrip) + plane.w;
    const double eps = .00025 * at.pose.uniformScale;
    // The ray may end on either face of THIS seam within its numerical
    // tolerance. A different opening onto the same cell is not equivalent.
    if (depth >= -eps && ray.portalPath == path) return true;
    auto viaFragment = path;
    extend(world, viaFragment, at.split);
    return depth <= eps && ray.portalPath == viaFragment;
}

// Fall back to the closest projection of a thin object in a small cone.
// Every candidate is re-cast through the actual windows and occluders.
spatial::GeodesicRayHit aim(const WorldState &world, const PlayerController &player) {
    const Vec3d eye = player.eyePositionInCell(), look = player.eyeForwardInCell();
    const CellId start = player.capsule().pose.cell;
    spatial::RayQueryOptions options;
    options.maxPortalHops = 2;
    options.maxDistance = armLength(player);
    options.onlyCollidableOrGrabbable = false;
    auto shoot = [&](Vec3d direction) {
        return spatial::GeodesicRay::cast(world, start, eye, direction, options);
    };
    auto direct = shoot(look);
    if (direct.hit && world.entities[direct.entityId].grabbable) return direct;
    struct Sample {
        double error;
        Vec3d direction;
    };
    std::vector<Sample> samples;
    auto inspect = [&](CellId cell, const Mat4d &fromCell) {
        for (EntityId id : world.cells[cell].entities) {
            const Entity &e = world.entities[id];
            if (!e.grabbable || !e.visible || e.meshId >= world.meshes.size()) continue;
            const auto &bounds = world.meshes[e.meshId].localBounds;
            if (!bounds.valid()) continue;
            const Mat4d m = fromCell * e.localModelMatrix();
            const Vec3d centre = point(m, bounds.center().toDouble()) - eye;
            const auto half = bounds.halfExtents();
            const Vec3d axes[] = {m.col(0).xyz() * half.x, m.col(1).xyz() * half.y, m.col(2).xyz() * half.z};
            Sample best{std::tan(math::degToRad(3.8)), {}};
            // Project the edges just inside the box, including its central
            // axes. An assisted hit retains the exact off-axis material point.
            for (int i = 0; i < 3; ++i) {
                const Vec3d u = axes[(i + 1) % 3], v = axes[(i + 2) % 3];
                for (Vec3d offset : {Vec3d{}, u + v, u - v, -u + v, -u - v}) {
                    const Vec3d mid = centre + offset * .94;
                    Vec3d a = mid - axes[i] * .98, b = mid + axes[i] * .98;
                    if (a.dot(look) <= 0 || b.dot(look) <= 0) continue;
                    a = a / a.dot(look);
                    b = b / b.dot(look);
                    const Vec3d edge = b - a;
                    const Vec3d dir =
                        a + edge * std::clamp((look - a).dot(edge) / std::max(1e-12, edge.lengthSq()), 0., 1.);
                    const double error = (dir - look).length();
                    if (error < best.error) best = {error, dir};
                }
            }
            if (best.direction.lengthSq() > 0) samples.push_back(best);
        }
    };
    inspect(start, Mat4d::identity());
    for (PortalId id : world.cells[start].outgoingPortals) {
        const auto &first = world.portals[id];
        if (!first.active) continue;
        inspect(first.dstCell, first.dstToSrcMatrix);
        for (PortalId next : world.cells[first.dstCell].outgoingPortals) {
            const auto &second = world.portals[next];
            if (second.active && next != first.twinId)
                inspect(second.dstCell, first.dstToSrcMatrix * second.dstToSrcMatrix);
        }
    }
    std::sort(samples.begin(), samples.end(),
              [](const Sample &a, const Sample &b) { return a.error < b.error; });
    for (const auto &sample : samples) {
        auto ray = shoot(sample.direction);
        if (ray.hit && world.entities[ray.entityId].grabbable) return ray;
    }
    return {};
}
} // namespace

void Carry::reset(WorldState &world, const std::vector<EntityId> &cargo) {
    *this = Carry{};
    for (EntityId id : cargo) {
        if (id >= world.entities.size() || find(id)) continue;
        auto &e = world.entities[id];
        if (e.meshId >= world.meshes.size()) continue;
        const auto h = world.meshes[e.meshId].localBounds.halfExtents();
        const Vec3d half{h.x * e.localScale.x, h.y * e.localScale.y, h.z * e.localScale.z};
        if (std::min({half.x, half.y, half.z}) <= 0) continue;
        e.grabbable = e.collidable = true;
        e.castsSunShadow = false;
        Entity other = e;
        other.name += "_through";
        other.visible = false;
        const MeshId here = world.addMesh(e.name + "_near", {});
        const MeshId there = world.addMesh(e.name + "_far", {});
        items_.push_back({id, INVALID_ID, e.meshId, here, there, half, e.pose});
        items_.back().other = world.addEntity(other);
    }
}

void Carry::restore(WorldState &world, const std::vector<ManifoldPose> &poses) {
    if (poses.size() != items_.size()) return;
    held_ = hovered_ = INVALID_ID;
    path_.clear();
    for (size_t i = 0; i < items_.size(); ++i) {
        auto &item = items_[i];
        item.fade = 0;
        publish(world, item, poses[i], item.split);
        if (item.recalling) world.entities[item.id].visible = world.entities[item.other].visible = false;
        world.entities[item.id].feedback = world.entities[item.other].feedback = Feedback::None;
    }
}

Carry::Item *Carry::find(EntityId id) {
    for (auto &item : items_)
        if (id == item.id || id == item.other) return &item;
    return nullptr;
}

EntityId Carry::fragment(EntityId id) const {
    for (const auto &item : items_)
        if (id == item.id) return item.other;
    return INVALID_ID;
}

void Carry::publish(WorldState &world, Item &item, const ManifoldPose &pose, PortalId split) {
    auto &e = world.entities[item.id], &other = world.entities[item.other];
    if (e.pose.cell != pose.cell) world.relocateEntityCell(e.id, pose.cell);
    e.pose = pose;
    e.visible = true;
    item.split = split;
    other.visible = split != INVALID_ID;
    if (!other.visible) {
        e.meshId = item.original;
        return;
    }

    const PortalEdge &edge = world.portals[split];
    const Vec4d cut = e.localModelMatrix().transposed() * cargo::boundary(edge);
    const auto &source = world.meshes[item.original].data;
    world.updateMesh(item.here, geometry::clipMesh(source, cut));
    world.updateMesh(item.there, geometry::clipMesh(source, cut * -1));
    if (other.pose.cell != edge.dstCell) world.relocateEntityCell(other.id, edge.dstCell);
    other.pose = cargo::through(pose, edge);
    e.meshId = item.here;
    other.meshId = item.there;
}

void Carry::drop(WorldState &world, Feedback feedback) {
    if (auto *item = find(held_)) {
        item->resting = false;
        item->supportGrace = 0;
        item->verticalSpeed = 0;
        item->fade = fadeTime;
        world.entities[held_].feedback = world.entities[item->other].feedback = feedback;
    }
    held_ = hovered_ = INVALID_ID;
    path_.clear();
}

void Carry::release(WorldState &world) {
    drop(world, Feedback::Release);
}

void Carry::settle(WorldState &world, Item &item, const PlayerController &player, double dt) {
    const auto &pose = world.entities[item.id].pose;
    const cargo::Environment env{world, player.capsule(), item.id, item.other, item.half};
    const cargo::Placement at{pose, item.split};
    // Stacking is allowed, but a movable prop cannot guarantee a dry
    // landing for a later retrieval. Remember only independent support.
    const bool fixed = !item.recalling && item.split == INVALID_ID && env.balanced(at, true);
    if (fixed || (!item.recalling && env.balanced(at))) {
        if (fixed) item.refuge = pose;
        item.supportGrace = !fixed && item.split == INVALID_ID ? .32 : 0.;
        item.verticalSpeed = 0;
        item.resting = true;
        return;
    }
    item.resting = false;
    if (!item.recalling && pose.frame(1, 3) >= -2.5) {
        item.verticalSpeed -= 14 * pose.uniformScale * dt;
        // If someone landed on the item, falling moves it away from the
        // sole. Differences between the real tread and the box must not
        // pin the entire object underneath the foot.
        auto body = player.capsule();
        if (env.underfoot(at)) body.pose.cell = INVALID_ID;
        const cargo::Environment descent{world, body, item.id, item.other, item.half};
        const auto fall = descent.move(at, {0, item.verticalSpeed * dt, 0});
        publish(world, item, fall.placement.pose, fall.placement.split);
        if (!fall.blocked || env.balanced(fall.placement)) return;
        // When pulling a prop from under a stack, its trailing edge can
        // still touch the upper item after the centre has lost support.
        // Give the hand a moment to clear before declaring a loss.
        if (item.supportGrace > 0 && held_ != INVALID_ID) {
            item.supportGrace -= dt;
            item.verticalSpeed = 0;
            return;
        }
    }

    // A horizontal beam cannot tip about a lone edge. Treat such a drop
    // as lost at once. Never leave it as a usable floating platform while
    // the visitor is occupying the previous dry spot.
    if (hovered_ == item.id) hovered_ = INVALID_ID;
    world.entities[item.id].feedback = Feedback::Lost;
    item.fade = fadeTime;
    item.supportGrace = 0;
    item.verticalSpeed = 0;
    if (env.clear({item.refuge}) && env.balanced({item.refuge}, true)) {
        publish(world, item, item.refuge, INVALID_ID);
        item.recalling = false;
        item.resting = true;
    } else {
        item.recalling = true;
        world.entities[item.id].visible = world.entities[item.other].visible = false;
    }
}

void Carry::press(WorldState &world, const PlayerController &player, const platform::InputState &input) {
    if (player.cameraMode() == CameraMode::FirstPerson && hovered_ != INVALID_ID &&
        held_ == INVALID_ID && input.grabPressed) pick(world, player, input);
}

void Carry::pick(WorldState &world, const PlayerController &player, const platform::InputState &input) {
    const auto ray = aim(world, player);
    auto *item = find(ray.entityId);
    if (!item || (!input.grabPressed && item->fade > 0)) return;
    auto &feedback = world.entities[item->id].feedback;
    hovered_ = item->id;
    feedback = Feedback::Hover;
    if (!input.grabPressed || !input.grabHeld || input.grabReleased) return;
    held_ = item->id;
    item->fade = lostTime_ = contactTime_ = slideTime_ = 0;
    level_ = false;
    item->verticalSpeed = 0;
    feedback = Feedback::Held;
    path_ = ray.portalPath;
    if (ray.entityId == item->other) extend(world, path_, world.portals[item->split].twinId);
    const auto &pose = world.entities[ray.entityId].pose;
    grip_ = point(math::invert4x4(pose.frame), ray.hitPointInHitCell) / pose.uniformScale;
    const Vec3d to = point(ray.startFromHitCell, ray.hitPointInHitCell) - player.eyePositionInCell();
    reach_ = to.length() / player.capsule().pose.uniformScale;
    inheritedReach_ = 0;
    rayInEye_ = vector(player.eyeRotationInCell().transposed(), to.normalized());
}

void Carry::drag(WorldState &world, Item &item, const PlayerController &player,
                 const platform::InputState &input, double dt) {
    if (!input.grabHeld || input.grabReleased) {
        release(world);
        return;
    }
    const auto &body = player.capsule();
    if (body.crossedPortalThisStep) {
        // The minimum aiming distance for small visitors can exceed the
        // normal arm length in body units. Do not retract or drop a valid
        // grip merely because the eye caught up with the cargo at a seam.
        inheritedReach_ = reach_;
        const auto &edge = world.portals[body.lastCrossedPortal];
        if (!path_.empty() && path_.front() == edge.id)
            path_.erase(path_.begin());
        else if (edge.twinId < world.portals.size())
            path_.insert(path_.begin(), edge.twinId);
        else {
            drop(world, Feedback::Lost);
            return;
        }
    }
    auto &e = world.entities[item.id];
    auto loseSight = [&] {
        e.feedback = Feedback::Blocked;
        lostTime_ += dt;
        if (lostTime_ > .24) drop(world, Feedback::Lost);
    };
    const cargo::Placement at{e.pose, item.split};
    const double s = body.pose.uniformScale;
    const double reachLimit = std::max(armLength(player), inheritedReach_ * s);
    if (!visible(world, player, item.id, item.other, at, path_, grip_, reachLimit)) {
        loseSight();
        return;
    }

    const Mat4d transfer = along(world, path_);
    const Vec3d eye = player.eyePositionInCell();
    const Vec3d current = grasp(e.pose, grip_);
    const Mat4d unfold = math::invert4x4(transfer);
    const Vec3d hand = point(unfold, current) - eye;
    auto retain = [&](Vec3d to) {
        rayInEye_ = vector(player.eyeRotationInCell().transposed(), to.normalized());
        reach_ = to.length() / s;
    };
    const cargo::Environment env{world, body, item.id, item.other, item.half};
    if (body.grounded && env.underfoot(at)) {
        // A hand cannot hold up its owner. Do not let repeated tiny lifts
        // ratchet the walker upwards, or carry the support across open air.
        if (!env.balanced(at)) {
            drop(world, Feedback::Lost);
            return;
        }
        retain(hand);
        e.feedback = Feedback::Blocked;
        return;
    }
    if (level_ && !input.secondaryHeld) retain(hand);
    level_ = input.secondaryHeld;
    const double extendArm = std::clamp(input.rotatePitchInput + input.zoomAxis, -1.f, 1.f);
    reach_ = std::clamp(reach_ + 3.5 * extendArm * dt + .32 * input.zoomDelta, .36, reachLimit / s);
    inheritedReach_ = std::min(inheritedReach_, reach_);
    const Vec3d aimDir = vector(player.eyeRotationInCell(), rayInEye_);
    Vec3d desired = aimDir * (reach_ * s);
    if (level_) {
        // Preserve horizontal reach as the user looks down to check a landing.
        const auto flat = Vec3d{aimDir.x, 0, aimDir.z}.normalized();
        const double distance = std::sqrt(std::max(.04 * s * s, desired.lengthSq() - hand.y * hand.y));
        desired = flat * distance + Vec3d{0, hand.y, 0};
        reach_ = desired.length() / s;
    }
    const Vec3d target = point(transfer, eye + desired);
    const double yaw = -1.5 * input.rotateYawInput * dt * e.pose.parity;
    const Vec3d offset = current - e.pose.frame.col(3).xyz();
    const Vec3d swing = vector(math::rotationY(yaw), offset) - offset;
    Vec3d travel = target - current - swing;
    const double limit = 10. * dt * s * transfer.col(0).xyz().length();
    if (travel.length() > limit) travel = travel.normalized() * limit;

    contactTime_ = std::max(0., contactTime_ - dt);
    slideTime_ = std::max(0., slideTime_ - dt);
    if (travel.lengthSq() < 1e-20 && yaw == 0) {
        // A stationary grip must not rebuild the two meshes every tick.
        lostTime_ = 0;
        e.feedback = contactTime_ > 0 ? Feedback::Blocked : Feedback::Held;
        return;
    }
    const auto motion = env.move(at, travel, yaw);
    auto newPath = path_;
    for (PortalId crossing : motion.crossings) extend(world, newPath, crossing);
    const auto &next = motion.placement;
    if (!visible(world, player, item.id, item.other, next, newPath, grip_, reachLimit)) {
        loseSight();
        return;
    }
    if (motion.blocked) {
        // Do not store pressure against a wall as extra distance the player
        // must unwind. Discard only the obstructed part of this tick's motion.
        const Vec3d actual = point(math::invert4x4(along(world, newPath)), grasp(next.pose, grip_));
        const Vec3d attempted = point(unfold, current + travel + swing);
        retain(desired + actual - attempted);
        // The arm can press down on a floor while the beam still slides
        // forward freely. Flash on contact, then keep amber only if actual
        // progress along the intended horizontal motion is poor. Compare
        // both grips in the eye's chart, even across a scale transition.
        const Vec3d wanted = attempted - eye - hand;
        const Vec3d moved = actual - eye - hand;
        const double flat = wanted.x * wanted.x + wanted.z * wanted.z;
        const double advance = moved.x * wanted.x + moved.z * wanted.z;
        const bool sliding = flat > .01 * wanted.lengthSq() && advance > .65 * flat;
        if (!sliding || slideTime_ == 0) contactTime_ = .13;
        slideTime_ = sliding ? .2 : 0;
    }
    path_ = newPath;
    lostTime_ = 0;
    if (at.split != INVALID_ID && next.split == INVALID_ID && env.balanced(next, true)) item.refuge = next.pose;
    publish(world, item, next.pose, next.split);
    e.feedback = contactTime_ > 0 ? Feedback::Blocked : Feedback::Held;
}

void Carry::step(WorldState &world, const PlayerController &player, const platform::InputState &input,
                 double dt) {
    if (dt <= 0 || items_.empty()) return;
    // Orbit can inspect a suspended load, including both sides of a cut.
    // Let it settle only when world time resumes.
    if (player.cameraMode() != CameraMode::FirstPerson) {
        release(world);
        return;
    }
    hovered_ = INVALID_ID;
    for (auto &item : items_) {
        Entity &e = world.entities[item.id];
        item.fade = std::max(0., item.fade - dt);
        if (!item.fade) e.feedback = Feedback::None;
    }
    if (auto *item = find(held_))
        drag(world, *item, player, input, dt);
    else
        pick(world, player, input);
    const bool moving = held_ != INVALID_ID || std::any_of(items_.begin(), items_.end(),
                                                           [](const Item &item) { return !item.resting; });
    for (auto &item : items_) {
        if (moving && item.id != held_) settle(world, item, player, dt);
        auto &e = world.entities[item.id], &other = world.entities[item.other];
        e.feedbackStrength = item.fade > 0 ? static_cast<float>(item.fade / fadeTime) : 1.f;
        other.feedback = e.feedback;
        other.feedbackStrength = e.feedbackStrength;
    }
}
} // namespace axiom::game
