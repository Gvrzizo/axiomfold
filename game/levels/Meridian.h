#pragma once

#include "game/levels/Harbour.h"
#include "game/mechanics/Carry.h"

#include <deque>

namespace axiom::game {

// The entire promenade, its five inner rooms and the observatory are live at
// once. There is no per-room solution state. Only actual manipulations undo.
class Meridian {
public:
    void load(WorldState &world, PlayerController &player);
    void step(WorldState &world, PlayerController &player, platform::InputState input, double dt);
    const Carry &carry() const { return carry_; }
    const meridian::Rooms &rooms() const { return rooms_; }
    const meridian::Harbour &harbour() const { return harbour_; }
    EntityId glass() const { return glass_; }
    EntityId focus() const;
    void release(WorldState &world) { carry_.release(world); }
    static constexpr int viewDepth = 4;

private:
    using Trail = std::deque<spatial::CapsuleState>;
    struct BeforeGrab {
        PlayerController player;
        Trail trail;
        Carry carry;
        std::vector<ManifoldPose> poses;
    };

    meridian::Rooms rooms_{};
    meridian::Harbour harbour_{};
    EntityId glass_ = INVALID_ID;
    std::vector<EntityId> cargo_;
    Carry carry_;
    std::deque<BeforeGrab> history_;
    Trail trail_;
    double timeToSample_ = 0;
    void recovery(WorldState &world, PlayerController &player, double dt);
};

} // namespace axiom::game
