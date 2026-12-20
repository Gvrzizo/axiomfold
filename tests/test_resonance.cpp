#include "engine/platform/Resonance.h"
#include "game/levels/Meridian.h"
#include "game/mechanics/HandlingSound.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using platform::InputState;
using platform::Resonance;

void check(bool ok, const char *why) {
    if (ok) return;
    std::fprintf(stderr, "Resonance: %s\n", why);
    std::exit(EXIT_FAILURE);
}

template <typename Source> int peak(Source &source) {
    std::int16_t samples[Resonance::rate / 60];
    source.render(samples, Resonance::rate / 60);
    int result = 0;
    for (int sample : samples) result = std::max(result, std::abs(sample));
    check(result <= 15729, "mix exceeds reserved headroom");
    return result;
}

void envelope() {
    Resonance r;
    check(peak(r) == 0, "initial silence");
    for (int i = 0; i < 12; ++i) r.strike({170, .25f, .12f, .24f, .001f, .08f});
    check(peak(r) > 10000, "overlapping impulses");
    for (int i = 0; i < 31; ++i) peak(r);
    check(peak(r) == 0, "finite tails");
    r.strike({100, .1f, .1f, .1f, .01f, .08f});
    r.reset();
    check(peak(r) == 0, "reset clears the mix");
}

void handling() {
    WorldState w;
    game::Meridian scene;
    game::PlayerController player;
    game::HandlingSound sound;
    scene.load(w, player);
    const auto &beam = w.entities[scene.harbour().beam];
    const auto pos = beam.pose.frame.col(3).xyz();
    player.reset(w, beam.pose.cell, {pos.x, 0, pos.z + 2.5});
    auto tick = [&](InputState in = {}) {
        constexpr double dt = 1. / 60;
        scene.step(w, player, in, dt);
        sound.step(w, player, scene, dt);
        return peak(sound);
    };
    InputState look;
    look.mousePitchDelta = std::atan2(pos.y + .04 - player.eyePositionInCell().y, 2.5);
    check(tick(look) == 0 && scene.focus() == beam.id, "hover stays silent");
    InputState hold;
    hold.grabHeld = hold.grabPressed = true;
    check(tick(hold) > 1000 && scene.carry().heldEntity() == beam.id, "grip impulse");
    hold.grabPressed = false;
    for (int i = 0; i < 18; ++i) tick(hold);
    check(tick(hold) == 0, "no loop while holding");
    hold.mousePitchDelta = -.05f;
    check(tick(hold) > 500 && beam.feedback == InteractionFeedback::Blocked, "first bench contact");
    hold.mousePitchDelta = -.001f;
    for (int i = 0; i < 25; ++i) tick(hold);
    check(tick(hold) == 0, "pressure against a surface stays quiet");
    hold.mousePitchDelta = .48f;
    tick(hold);
    hold.mousePitchDelta = 0;
    for (int i = 0; i < 32; ++i) tick(hold);
    check(beam.pose.frame(1, 3) > pos.y + .65 && tick(hold) == 0, "lift into free space");
    check(tick() > 300, "release in air");
    int impacts = 0;
    for (int i = 0; i < 65; ++i) {
        const auto before = beam.pose.frame(1, 3);
        if (tick() > 1500 && i > 10) {
            check(beam.pose.frame(1, 3) == before, "floor sound while falling");
            ++impacts;
        }
    }
    check(impacts > 0 && impacts < 8 && tick() == 0, "brief landing after release");

    // Replay just the listener state to isolate scale from the portal flag.
    auto &body = player.mutableCapsule();
    body.crossedPortalThisStep = true;
    sound.step(w, player, scene, 1. / 60);
    check(peak(sound) == 0, "ordinary doorway");
    body.pose.uniformScale *= .5;
    sound.step(w, player, scene, 1. / 60);
    check(peak(sound) > 250, "body scale change");
    sound.reset();
    sound.step(w, player, scene, 1. / 60);
    check(peak(sound) == 0, "no phantom crossing on restore");
}
} // namespace

int main() {
    envelope();
    handling();
}
