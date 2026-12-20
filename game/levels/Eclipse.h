#pragma once

#include "game/levels/Crossing.h"
#include "engine/render/Illustration.h"
#include "game/player/PlayerController.h"

namespace axiom::game {

// One state for the walking charts, the exterior print and the moving leaf.
class Eclipse {
public:
    void load(WorldState& world, PlayerController& player, bool crossing=false);
    bool onBridges() const { return bridges_; }
    const eclipse::Crossing& crossing() const { return crossing_; }
    void reset(WorldState& world, PlayerController& player);
    void step(WorldState& world, PlayerController& player, const platform::InputState& input, double dt);
    void turnPage(int delta);
    render::CameraRenderParams camera(const WorldState& world, const PlayerController& player,
                                      int width, int height) const;
    double angle() const { return angle_; }
    const eclipse::Circuit& circuit() const { return circuit_; }
    const render::Illustration& illustration() const { return print_; }

private:
    render::Illustration print_{};
    eclipse::Circuit circuit_{};
    bool bridges_ = false;
    eclipse::Crossing crossing_{};
    double elapsed_ = 0;
    double angle_ = 0;
};

} // namespace axiom::game
