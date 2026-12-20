#include "game/mechanics/HandlingSound.h"
#include "game/levels/Meridian.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {
namespace {
// Keep very small and very large objects in a useful register.
float pitch(double scale) {
    return static_cast<float>(1 / std::sqrt(std::clamp(scale, .25, 4.)));
}
} // namespace

void HandlingSound::reset() {
    beam_ = seal_ = glass_ = {};
    playerScale_ = feetY_ = descent_ = 0;
    audio_.reset();
}

void HandlingSound::observe(Track &last, const Entity &item, bool held, float hz, double dt) {
    const auto centre = item.pose.frame.col(3).xyz();
    const double scale = item.pose.uniformScale;
    const bool blocked = item.feedback == InteractionFeedback::Blocked;
    const bool lost = item.feedback == InteractionFeedback::Lost;
    // Never subtract coordinates in different charts. Only use the original
    // entity, not the second visible fragment of a straddling object.
    const bool sameChart = last.cell == item.pose.cell && last.scale == scale;
    const Vec3d v = sameChart ? (centre - last.centre) / (dt * scale) : Vec3d{};
    const float f = hz * pitch(scale);
    double quiet = std::max(0., last.quiet - dt);
    if (item.visible && !last.visible) {
        // The last safe landing was obstructed. Let the visitor hear
        // the return even when it happens just behind their back.
        audio_.strike({f, .074f, .051f, .08f, .003f, .074f});
    } else if (held && !last.held) {
        audio_.strike({f, .10f, .054f, .14f, .0007f, .023f});
        quiet = .055; // Gripping an object already touching its support is one gesture.
    } else if (held && scale != last.scale) {
        audio_.strike({f, .046f, .065f, .085f, .012f, .073f});
        quiet = .09;
    } else if (held && blocked && !last.blocked && !quiet) {
        const float force = .42f + .58f * static_cast<float>(std::min(1., last.speed / 4));
        audio_.strike({f, .17f * force, .04f * force, .22f * force, .0005f, .033f});
        quiet = .21;
    } else if (!held && last.held) {
        if (lost || v.y < 0) // A slipping grip, before any strike against the floor.
            audio_.strike({f, .026f, .013f, .155f, .004f, .033f});
        else
            audio_.strike({f, .085f, .021f, .092f, .001f, .021f});
    }

    // The release tint can expire in mid-air. Follow this particular fall
    // until the first stationary tick. Returning to a refuge isn't an impact.
    double fall = 0;
    if (item.visible && !lost && !held && sameChart && (last.held || last.fall > 0) && v.x == 0 && v.z == 0) {
        if (v.y < 0)
            fall = std::max(last.fall, -v.y);
        else if (last.fall > .36 && v.y == 0) {
            const float force = .35f + .65f * static_cast<float>(std::min(1., last.fall / 4));
            audio_.strike({f, .22f * force, .062f * force, .245f * force, .0006f, .052f});
        }
    }
    last = {centre, item.pose.cell, scale, v.length(), fall, quiet, held, blocked, item.visible};
}

void HandlingSound::step(const WorldState &w, const PlayerController &player, const Meridian &scene, double dt) {
    if (dt <= 0 || player.cameraMode() != CameraMode::FirstPerson) return;
    const EntityId held = scene.carry().heldEntity();
    auto track = [&](Track &last, EntityId id, float hz) {
        if (id < w.entities.size()) observe(last, w.entities[id], held == id, hz, dt);
    };
    track(beam_, scene.harbour().beam, 166);
    track(seal_, scene.harbour().seal, 327);
    track(glass_, scene.glass(), 249);

    const auto &body = player.capsule();
    const double scale = body.pose.uniformScale;
    const double y = body.pose.frame(1, 3);
    if (body.crossedPortalThisStep && playerScale_ && playerScale_ != scale) {
        audio_.strike({86 * pitch(scale), .026f, .004f, .245f, .020f, .085f});
    } else if (body.grounded && !body.crossedPortalThisStep && y <= feetY_ + .02 * scale && descent_ > 3) {
        const float force = static_cast<float>(std::min(1., descent_ / 8));
        audio_.strike({121 * pitch(scale), .13f * force, .008f * force, .19f * force, .002f, .031f});
    }
    playerScale_ = scale;
    descent_ = body.grounded ? 0 : -body.velocity.y / scale;
    feetY_ = y;
    audio_.pump();
}

} // namespace axiom::game
