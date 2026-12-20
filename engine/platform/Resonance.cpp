#include "engine/platform/Resonance.h"

#include <SDL.h>
#include <algorithm>
#include <cmath>

namespace axiom::platform {

bool Resonance::init() {
    if (device_) return true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return false;
    SDL_AudioSpec spec{};
    spec.freq = rate;
    spec.channels = 1;
    spec.format = AUDIO_S16SYS;
    spec.samples = 256;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    if (!device_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    reset();
    SDL_PauseAudioDevice(device_, 0);
    return true;
}

void Resonance::shutdown() {
    if (!device_) return;
    SDL_CloseAudioDevice(device_);
    device_ = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void Resonance::reset() {
    if (device_) SDL_ClearQueuedAudio(device_);
    for (auto &v : voices_) v = {};
    seed_ = 1;
}

// Multiply by exp((-1/tau + i*omega) / rate). Only strike() needs trig.
float Resonance::Mode::next() {
    const float old = x;
    x = c * old - s * y;
    y = s * old + c * y;
    return y;
}

void Resonance::strike(Pulse p) {
    for (auto &v : voices_) {
        if (v.remaining) continue; // Never cut through the middle of another attack.
        v = {};
        const float hz = std::clamp(p.hz, 55.f, 900.f);
        const float tau = std::clamp(p.decay, .008f, .085f);
        auto mode = [&](float gain, float ratio, float duration) {
            const float omega = 6.2831853f * ratio * hz / rate;
            const float damping = std::exp(-1.f / (tau * duration * rate));
            return Mode{gain, 0, damping * std::cos(omega), damping * std::sin(omega)};
        };
        // The short, low knock and two inharmonic overtones die out separately.
        v.modes[0] = mode(p.body, 1, .47f);
        v.modes[1] = mode(p.ring, 2.63f, 1);
        v.modes[2] = mode(.64f * p.ring, 5.87f, .42f);
        v.noise = p.noise;
        v.cutoff = std::min(.86f, hz * .002f);
        v.fade = std::exp(-2.f / (tau * rate));
        v.attack = 1.f / (rate * std::max(.0004f, p.attack));
        v.remaining = static_cast<int>(6 * tau * rate);
        return;
    }
}

void Resonance::render(std::int16_t *out, std::size_t count, Layer *layer) {
    for (std::size_t i = 0; i < count; ++i) {
        float sum = 0;
        for (auto &v : voices_) {
            if (!v.remaining) continue;
            // Difference of two low-pass filters gives a band of friction noise.
            seed_ = seed_ * 1664525u + 1013904223u;
            const float white = (seed_ >> 8) * (1.f / 8388608) - 1.f;
            v.high += v.cutoff * (white - v.high);
            v.low += v.cutoff * .21f * (white - v.low);
            float wave = (v.high - v.low) * v.noise;
            v.noise *= v.fade;
            for (auto &m : v.modes) wave += m.next();
            sum += wave * std::min(v.gain, v.remaining / 120.f);
            v.gain = std::min(1.f, v.gain + v.attack);
            --v.remaining;
        }
        out[i] = static_cast<std::int16_t>(32767 * std::clamp(sum, -.48f, .48f));
    }
    if (layer) layer->mix(out,count);
}

void Resonance::pump(Layer *layer) {
    if (!device_) return;
    int tail = layer ? 1024 : 0;
    for (const auto &v : voices_) tail = std::max(tail, v.remaining);
    if (!tail) return;
    // Limit look-ahead to 43 ms even when several fixed steps share a frame.
    std::int16_t pcm[1024];
    const int queued = static_cast<int>(SDL_GetQueuedAudioSize(device_) / sizeof(*pcm));
    const int n = std::min(tail, 1024 - queued);
    if (n <= 0) return;
    render(pcm, n, layer);
    if (SDL_QueueAudio(device_, pcm, n * sizeof(*pcm)) != 0) shutdown();
}

} // namespace axiom::platform
