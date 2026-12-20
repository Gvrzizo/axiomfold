#include "game/levels/RingCourt.h"
#include "game/levels/Solstice.h"
#include "engine/spatial/GeodesicRay.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {
using namespace solstice;
namespace {
using Feedback = InteractionFeedback;
constexpr double fadeTime = .30;

spatial::GeodesicRayHit pick(const WorldState &w, const PlayerController &player, EntityId id, EntityId pull,
                             const std::vector<uint32_t> &edges) {
    const auto &body = player.capsule();
    const auto eye = player.eyePositionInCell();
    const auto look = player.eyeForwardInCell();
    const auto &shutter = w.entities[id];
    const auto origin = shutter.pose.frame.col(3).xyz() - eye;
    const auto delta = origin + Vec3d{0, hubHeight, 0};
    const double reach = std::clamp(8.5 * body.pose.uniformScale, 3., 8.5);
    const double aperture = std::tan(math::degToRad(3.8));
    if (delta.length() > reach + 1.25 || delta.dot(look) < -1.25 ||
        delta.cross(look).length() > 1.25 + aperture * reach)
        return {};

    spatial::RayQueryOptions opts;
    opts.maxDistance = reach;
    // The only fold is beyond the rail's reach. A ray entering it cannot grab
    // an object behind the portal plane, even though both ends share one cell.
    opts.maxPortalHops = 0;
    opts.onlyCollidableOrGrabbable = false;
    auto cast = [&](Vec3d dir) {
        auto h = spatial::GeodesicRay::cast(w, body.pose.cell, eye, dir, opts);
        return h.entityId == id || h.entityId == pull ? h : spatial::GeodesicRayHit{};
    };
    auto direct = cast(look);
    if (direct.hit) return direct;

    // A ray between bars misses the mesh. Find the nearest projected crease
    // in a small cone, then depth-test it against the entire scene. Project to
    // the plane look·p = 1, where distance to look is tan(angular error).
    const auto &verts = w.meshes[shutter.meshId].data.vertices;
    double best = aperture * aperture;
    Vec3d toward;
    for (size_t i = 0; i + 1 < edges.size(); i += 2) {
        Vec3d a = origin + verts[edges[i]].position.toDouble();
        Vec3d b = origin + verts[edges[i + 1]].position.toDouble();
        if (a.dot(look) <= 0 || b.dot(look) <= 0) continue;
        a = a / a.dot(look);
        b = b / b.dot(look);
        const Vec3d edge = b - a;
        const double t = std::clamp((look - a).dot(edge) / std::max(1e-15, edge.lengthSq()), 0., 1.);
        const Vec3d candidate = a + edge * t;
        const double error = (candidate - look).lengthSq();
        if (error < best) {
            best = error;
            toward = candidate;
        }
    }
    return toward.lengthSq() > 0 ? cast(toward) : spatial::GeodesicRayHit{};
}

// Sweep the screen against the vertical capsule in the plane of its track.
// Inflate by the part of the capsule radius left after accounting for Y and Z.
double limitSlide(double desired, double slide, const spatial::CapsuleState &body) {
    const Vec3d feet = body.pose.frame.col(3).xyz();
    const double r = body.baseRadius * body.pose.uniformScale;
    const double height = body.baseHeight * body.pose.uniformScale;
    const double dz = std::max(0., std::abs(feet.z - railZ) - leafDepth * .5);
    const double dy = std::max({0., feet.y + r - leafHeight, .055 - (feet.y + height - r)});
    const double dx2 = r * r - dz * dz - dy * dy;
    double x = std::clamp(desired, -travel, travel);
    if (dx2 > 1e-8) {
        const double margin = .5 * leafWidth + std::sqrt(dx2);
        if (feet.x < slide)
            x = std::max(x, std::min(slide, feet.x + margin));
        else
            x = std::min(x, std::max(slide, feet.x - margin));
    }
    return x;
}
} // namespace

void RingCourt::load(WorldState &world, PlayerController &player) {
    *this = RingCourt{};
    shutter_ = build(world, &pull_);
    edges_ = world.meshes[world.entities[shutter_].meshId].data.structuralEdges();
    player.setPlayerAvatarEntity(INVALID_ID);
    player.reset(world, 0, entrance);
    refuge_ = player.capsule();
}

void RingCourt::step(WorldState &world, PlayerController &player, const platform::InputState &input,
                     double dt) {
    slideScreen(world, player, input, dt);
    const auto &shutter = world.entities[shutter_];
    auto &lever = world.entities[pull_];
    // The grip cracks open at hover, turns across the rail while held and
    // springs back even if the player lets go without moving the screen.
    const double target = holding_ ? 1. : shutter.feedback == Feedback::Hover ? .12 : 0.;
    turn_ += (target - turn_) * (1. - std::exp(-19. * dt));
    lever.pose.frame =
        shutter.pose.frame * math::translation({0, hubHeight, 0}) * math::rotationZ(-turn_ * math::kPi * .5);
    lever.feedback = shutter.feedback;
    lever.feedbackStrength = shutter.feedbackStrength;
}

void RingCourt::slideScreen(WorldState &world, PlayerController &player, const platform::InputState &input,
                            double dt) {
    auto &shutter = world.entities[shutter_];
    auto &body = player.mutableCapsule();
    auto &feedback = shutter.feedback;
    auto &slide = shutter.pose.frame(0, 3);
    shutter.feedbackStrength = 1;
    const auto feet = body.pose.frame.col(3).xyz();
    if (player.cameraMode() != CameraMode::FirstPerson || feet.y < -1.35) {
        // Stepping over a parapet should not reset the scale experiment or the gate.
        if (feet.y < -1.35) body = refuge_;
        holding_ = false;
        feedback = Feedback::None;
        fade_ = turn_ = 0;
        return;
    }
    if (body.grounded && feet.y >= -.005 && std::abs(feet.z - railZ) > .85) {
        refuge_ = body;
        refuge_.velocity = {};
        refuge_.crossedPortalThisStep = false;
    }
    auto drop = [&](Feedback reason) {
        feedback = reason;
        fade_ = fadeTime;
        holding_ = false;
    };
    const auto eye = player.eyePositionInCell();
    const auto pitch = std::asin(std::clamp(player.eyeForwardInCell().y, -1., 1.));
    const auto &frame = body.pose.frame;
    if (!holding_) {
        if (!input.grabPressed && fade_ > 0) {
            fade_ = std::max(0., fade_ - dt);
            shutter.feedbackStrength = fade_ / fadeTime;
            return;
        }
        const auto hit = pick(world, player, shutter_, pull_, edges_);
        feedback = hit.hit ? Feedback::Hover : Feedback::None;
        if (!hit.hit || !input.grabPressed) return;
        if (!input.grabHeld || input.grabReleased) {
            drop(Feedback::Release);
            return;
        }
        // Save the assisted horizontal bearing in the player's yaw frame.
        // Its point on the leaf stays put on press, even for an off-axis hit.
        const Vec3d d = hit.hitPointInHitCell - eye;
        gripRay_ = {d.dot(frame.col(0).xyz()), 0, d.dot(frame.col(2).xyz())};
        edgeOn_ = std::abs(d.z) < .05 * std::abs(d.x);
        contact_ = hit.hitPointInHitCell;
        contact_.x -= slide;
        pitch_ = pitch;
        holding_ = true;
        feedback = Feedback::Held;
        blockedTime_ = fade_ = 0;
        return;
    }
    if (!input.grabHeld || input.grabReleased) {
        drop(Feedback::Release);
        return;
    }

    // Looking down at a nearby grip and turning one's head should not send
    // the ray into the floor. Yaw sets X. Check visibility at the grip's own
    // height, including when travel has stopped against an end or the player.
    const Vec3d dir = frame.col(0).xyz() * gripRay_.x + frame.col(2).xyz() * gripRay_.z;
    // Looking along the rail, there is no unique ray-plane intersection.
    // Keep the original distance instead, allowing a step back to pull it.
    const double t = edgeOn_ ? 1. : std::abs(dir.z) > 1e-6 ? (contact_.z - eye.z) / dir.z : -1;
    if (body.crossedPortalThisStep || t <= 0) {
        drop(Feedback::Lost);
        return;
    }
    const double desired = eye.x + dir.x * t - contact_.x;
    const double next = limitSlide(desired, slide, body);
    const Vec3d toGrip = contact_ + Vec3d{next, 0, 0} - eye;
    const double inPlane = std::hypot(toGrip.x, toGrip.z);
    const double gripPitch = std::atan2(toGrip.y, inPlane);
    // Allow either a level sweep of the stick or following the grip as its
    // elevation changes. Break contact when the player turns away.
    const double pitchError =
        pitch - std::clamp(pitch, std::min(pitch_, gripPitch), std::max(pitch_, gripPitch));
    if (toGrip.length() > std::clamp(10. * body.pose.uniformScale, 4., 10.) ||
        std::abs(pitchError) > math::degToRad(38.) ||
        -frame.col(2).xyz().dot(toGrip) < std::cos(math::degToRad(42.)) * inPlane) {
        drop(Feedback::Lost);
        return;
    }
    spatial::RayQueryOptions opts;
    opts.ignoreEntity = shutter_;
    opts.maxDistance = toGrip.length();
    opts.maxPortalHops = 0;
    opts.onlyCollidableOrGrabbable = false;
    const auto path = spatial::GeodesicRay::cast(world, body.pose.cell, eye, toGrip, opts);
    if ((path.hit && path.entityId != pull_) || path.hitCell != shutter.pose.cell) {
        feedback = Feedback::Blocked;
        blockedTime_ += dt;
        if (blockedTime_ > .23) drop(Feedback::Lost);
        return;
    }
    const bool stillAtStop =
        feedback == Feedback::Blocked && blockedTime_ == 0 && std::abs(slide - next) < 1e-6;
    blockedTime_ = 0;
    slide = next;
    feedback = stillAtStop || std::abs(slide - desired) > .015 ? Feedback::Blocked : Feedback::Held;
    if (feedback == Feedback::Blocked) {
        // No dead travel to unwind when the stick reverses at a hard stop.
        gripRay_ = {toGrip.dot(frame.col(0).xyz()), 0, toGrip.dot(frame.col(2).xyz())};
    }
}
} // namespace axiom::game
