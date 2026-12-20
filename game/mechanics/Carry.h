#pragma once

#include "game/player/PlayerController.h"

#include <vector>

namespace axiom::game {

// Upright cargo in Euclidean rooms. Supply meshes centred on their origin
// with the local Y axis upright. A single pose owns the two visible portions
// of an object straddling one opening. The caller keeps the original ID.
class Carry {
public:
    void reset(WorldState &world, const std::vector<EntityId> &cargo);
    void restore(WorldState &world, const std::vector<ManifoldPose> &poses);
    // Resolve a press on the displayed hover before applying this poll's
    // mouse motion. A failed press can still hit in the updated view.
    void press(WorldState &world, const PlayerController &player, const platform::InputState &input);
    void step(WorldState &world, const PlayerController &player, const platform::InputState &input,
              double dt = 1. / 60.);
    void release(WorldState &world);

    EntityId heldEntity() const { return held_; }
    EntityId hoveredEntity() const { return hovered_; }
    EntityId fragment(EntityId id) const;

private:
    struct Item {
        EntityId id, other;
        MeshId original, here, there;
        Vec3d half;
        ManifoldPose refuge;
        PortalId split = INVALID_ID;
        double verticalSpeed = 0, fade = 0, supportGrace = 0;
        bool resting = false, recalling = false;
    };

    Item *find(EntityId id);
    void drop(WorldState &world, InteractionFeedback feedback);
    void publish(WorldState &world, Item &item, const ManifoldPose &pose, PortalId split);
    void settle(WorldState &world, Item &item, const PlayerController &player, double dt);
    void pick(WorldState &world, const PlayerController &player, const platform::InputState &input);
    void drag(WorldState &world, Item &item, const PlayerController &player, const platform::InputState &input,
              double dt);

    std::vector<Item> items_;
    EntityId held_ = INVALID_ID, hovered_ = INVALID_ID;
    std::vector<PortalId> path_; // Eye -> authoritative centre. May differ from the path to the grip.
    Vec3d grip_{}, rayInEye_{};
    double reach_ = 0, inheritedReach_ = 0; // In units of the current body.
    double lostTime_ = 0, contactTime_ = 0, slideTime_ = 0;
    bool level_ = false;
};

} // namespace axiom::game
