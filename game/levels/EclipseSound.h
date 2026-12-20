#pragma once

#include "engine/platform/Resonance.h"
#include "engine/world/WorldState.h"

namespace axiom::game {
class Eclipse;
class PlayerController;

// A listener only. No sound event affects walking or the angle of the leaf.
class EclipseSound final : private platform::Resonance::Layer {
public:
    bool init() { return sound_.init(); }
    void shutdown() { sound_.shutdown(); }
    void reset();
    void step(const Eclipse&,const PlayerController&,double dt);
    void pump() { sound_.pump(this); }
    void render(std::int16_t *pcm,std::size_t count) { sound_.render(pcm,count,this); }

private:
    void mix(std::int16_t *pcm,std::size_t count) override;
    platform::Resonance sound_;
    struct State {
        CellId cell=INVALID_ID;
        Vec3d feet{};
        double drop=0, angle=0, travel=0, flap=0, tick=0, chirp=0, clock=0;
        unsigned seed=213;
        float stream=0, brook=0, splash=0;
        float gust=0, low=0, high=0, wind=0, air=0, metal=0, ring=0, drag=0, axle=0;
    } s;
};
} // namespace axiom::game
