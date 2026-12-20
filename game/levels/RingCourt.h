#pragma once

#include "game/player/PlayerController.h"

#include <vector>

namespace axiom::game {

// A single physical court. The two ends of the promenade are joined at unequal scales.
class RingCourt {
public:
    void load(WorldState &world, PlayerController &player);
    void step(WorldState &world, PlayerController &player, const platform::InputState &input,
              double dt = 1.0 / 60.0);

private:
    void slideScreen(WorldState &world, PlayerController &player, const platform::InputState &input, double dt);

    EntityId shutter_ = INVALID_ID, pull_ = INVALID_ID;
    std::vector<uint32_t> edges_;
    bool holding_ = false, edgeOn_ = false;
    Vec3d gripRay_{}, contact_{};
    double pitch_ = 0, turn_ = 0, blockedTime_ = 0, fade_ = 0;
    spatial::CapsuleState refuge_{};
};

} // namespace axiom::game
