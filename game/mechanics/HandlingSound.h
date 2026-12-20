#pragma once

#include "engine/platform/Resonance.h"
#include "engine/world/WorldState.h"

namespace axiom::game {
class Meridian;
class PlayerController;

// Observe the completed simulation step. No audio state participates in undo,
// collision or the choice of which side of a window owns the object.
class HandlingSound {
public:
    bool init() { return audio_.init(); }
    void shutdown() { audio_.shutdown(); }
    void reset();
    void step(const WorldState &world, const PlayerController &player, const Meridian &scene, double dt);

    // For offline walks, call instead of opening a device with init().
    void render(std::int16_t *samples, std::size_t count) { audio_.render(samples, count); }

private:
    struct Track {
        Vec3d centre{};
        CellId cell = INVALID_ID;
        double scale = 0, speed = 0, fall = 0, quiet = 0;
        bool held = false, blocked = false, visible = true;
    };
    void observe(Track &last, const Entity &item, bool held, float hz, double dt);
    Track beam_, seal_, glass_;
    double playerScale_ = 0, feetY_ = 0, descent_ = 0;
    platform::Resonance audio_;
};

} // namespace axiom::game
