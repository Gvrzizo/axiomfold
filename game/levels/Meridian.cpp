#include "game/levels/Meridian.h"

#include "engine/spatial/GeodesicRay.h"
#include "game/levels/Masonry.h"
#include "game/levels/Observatory.h"
#include "game/levels/Parallax.h"

#include <algorithm>
#include <optional>

namespace axiom::game {

void Meridian::load(WorldState &world, PlayerController &player) {
    world.clear();
    world.addCell("Meridian");
    Cell &outside = world.cells[0];
    outside.daylight = true;
    outside.sunShadowSize = 1536;
    outside.fogColor = {.83f, .89f, .91f};
    outside.fogDensity = .009f;
    outside.ambientColor = {.65f, .73f, .83f};
    stone::palette(world);
    rooms_ = meridian::buildFiveRooms(world);
    harbour_ = meridian::buildHarbour(world, rooms_);
    glass_ = meridian::buildParallax(world);
    meridian::buildObservatory(world);

    cargo_ = {harbour_.beam, harbour_.seal, glass_};
    carry_.reset(world, cargo_);
    player.setPlayerAvatarEntity(INVALID_ID);
    player.reset(world, 0, {-8.4, 3.30, 40.5}, .265);
    history_.clear();
    trail_.assign(1, player.capsule());
    timeToSample_ = 0;
}

EntityId Meridian::focus() const {
    return carry_.heldEntity() == INVALID_ID ? carry_.hoveredEntity() : carry_.heldEntity();
}

namespace {
// Only record a stable stance on actual masonry. A rounded cap briefly in
// contact with the side of a ledge is not enough. Never trust moving cargo
// as a refuge: the same piece may already have gone over the edge.
bool stable(const WorldState &w, const spatial::CapsuleState &c) {
    const double scale = c.pose.uniformScale;
    const auto feet = c.pose.frame.col(3).xyz();
    spatial::RayQueryOptions opt;
    opt.maxPortalHops = 0;
    opt.maxDistance = .45 * scale;
    for (const Vec3d d : {Vec3d{1,0,0}, Vec3d{-1,0,0}, Vec3d{0,0,1}, Vec3d{0,0,-1}}) {
        const auto p = feet + (d * c.baseRadius + Vec3d{0, .24, 0}) * scale;
        const auto h = spatial::GeodesicRay::cast(w, c.pose.cell, p, {0,-1,0}, opt);
        if (!h.hit || h.hitNormalInHitCell.y < .80 || w.entities[h.entityId].grabbable) return false;
    }
    return true;
}

bool occupied(const WorldState &w, const spatial::CapsuleState &c) {
    const auto pos = c.pose.frame.col(3).xyz();
    const double h = c.baseHeight * c.pose.uniformScale;
    const double r = c.baseRadius * c.pose.uniformScale;
    for (auto id : w.cells[c.pose.cell].entities) {
        const auto &e = w.entities[id];
        if (!e.visible || !e.grabbable) continue;
        const auto &b = w.meshes[e.meshId].localBounds;
        const auto p = math::invert4x4(e.localModelMatrix()) * Vec4d{pos.x, pos.y, pos.z, 1};
        const double s = e.pose.uniformScale;
        if ((p.y - b.max.y) * s >= 0 || (b.min.y - p.y) * s >= h) continue;
        if ((p.x - b.max.x) * s < r && (b.min.x - p.x) * s < r &&
            (p.z - b.max.z) * s < r && (b.min.z - p.z) * s < r) return true;
    }
    return false;
}
} // namespace

void Meridian::recovery(WorldState &w, PlayerController &player, double dt) {
    auto &c = player.mutableCapsule();
    const auto p = c.pose.frame.col(3).xyz();
    timeToSample_ -= dt;
    if (p.y < -1.35) {
        carry_.release(w);
        while (trail_.size() > 1 && occupied(w, trail_.back())) trail_.pop_back();
        c = trail_.back();
        c.velocity = {};
        c.crossedPortalThisStep = false;
        timeToSample_ = .2;
    } else if (c.grounded && timeToSample_ <= 0 && !c.crossedPortalThisStep) {
        timeToSample_ = .125;
        if (trail_.back().pose.cell == c.pose.cell &&
            (trail_.back().pose.frame.col(3).xyz() - p).length() < .35 * c.pose.uniformScale) return;
        if (!stable(w, c)) return;
        if (trail_.size() == 24) trail_.pop_front();
        trail_.push_back(c);
    }
}

void Meridian::step(WorldState &world, PlayerController &player, platform::InputState input, double dt) {
    if (input.undoPressed && !history_.empty() && player.cameraMode() == CameraMode::FirstPerson) {
        auto &old = history_.back();
        player = old.player;
        trail_ = std::move(old.trail);
        carry_ = std::move(old.carry);
        carry_.restore(world, old.poses);
        history_.pop_back();
        timeToSample_ = 0;
        return;
    }
    std::optional<BeforeGrab> snapshot;
    if (input.grabPressed && carry_.heldEntity() == INVALID_ID) {
        snapshot = BeforeGrab{player, trail_, carry_, {}};
        for (auto id : cargo_) snapshot->poses.push_back(world.entities[id].pose);
        carry_.press(world, player, input);
    }
    player.step(world, input, dt, INVALID_ID, focus());
    if (player.cameraMode() == CameraMode::FirstPerson) recovery(world, player, dt);
    input.rotateYawInput = std::clamp(input.rotateYawInput + input.rotateRollInput, -1.f, 1.f);
    carry_.step(world, player, input, dt);
    if (snapshot && carry_.heldEntity() != INVALID_ID) {
        if (history_.size() == 16) history_.pop_front();
        history_.push_back(std::move(*snapshot));
    }
}

} // namespace axiom::game
