#pragma once

#include <cstddef>
#include <cstdint>

namespace axiom::platform {

// Mono, damped modes excited by a short contact. Gains are fractions of
// full scale. The envelope times and fundamental are in seconds and Hz.
class Resonance {
public:
    struct Pulse {
        float hz, body, ring, noise, attack, decay;
    };
    static constexpr int rate = 24000;

    Resonance() = default;
    ~Resonance() { shutdown(); }
    Resonance(const Resonance &) = delete;
    Resonance &operator=(const Resonance &) = delete;

    bool init();
    void shutdown();
    void reset();
    void strike(Pulse pulse);
    // Optional continuous mono layer, mixed into the same contact stream.
    struct Layer {
        virtual void mix(std::int16_t *pcm, std::size_t count) = 0;
    protected:
        ~Layer() = default;
    };
    void pump(Layer *layer=nullptr);
    // Offline PCM uses exactly the same mix as pump(), without opening SDL.
    void render(std::int16_t *out, std::size_t count, Layer *layer=nullptr);

private:
    struct Mode {
        float x, y, c, s;
        float next();
    };
    struct Voice {
        Mode modes[3];
        float noise, low, high, cutoff, fade, gain, attack;
        int remaining;
    };
    Voice voices_[4]{};
    std::uint32_t seed_ = 1;
    std::uint32_t device_ = 0;
};

} // namespace axiom::platform
