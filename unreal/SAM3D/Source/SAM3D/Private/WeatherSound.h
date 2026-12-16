// Original procedural sound for the local sky. This presentation-only DSP
// also builds in the offline listening test. Each source has its own clock.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace PannoniaSound {
constexpr int Rate = 24000;
constexpr float Tau = 6.28318530718f;
enum Layer { Airflow, Gust, Leaves, Showers, Spatter, Shelter, Drips, Bank, Birds, Insects, Spray, Layers };
inline float Unit(float x) { return std::clamp(x, 0.f, 1.f); }

struct Site {
    float wind = 0, rain = 0, wet = 0, soil = 0, wood = 0, water = 0;
    float roof = 0, height = 0, temperature = 0, sun = 0, motion = 0;
    float pavement = 0;
    float shelter = 0; // fraction of nearby walls, independent of overhead cover
};
struct Level { float gain = 0, activity = 0, openness = 1; };
using Mix = std::array<Level, Layers>;

inline Mix Balance(const Site& s) {
    const float ground = 1.f - Unit((s.height - 3.f) / 43.f);
    const float air = Unit(s.wind / 15.f);
    const float inWind = Unit((s.wind + s.motion * .30f) / 16.f);
    const float rain = std::sqrt(Unit(s.rain / 20.f));
    const float open = 1.f - .68f * s.roof - .24f * s.shelter;
    const float edge = Unit(s.wood * 1.6f);
    const float stream = Unit(1.65f * s.water);
    const float left = std::max(s.wet, s.soil * .85f);
    const float quiet = ground * Unit(1.f - 1.55f * rain) * (1.f - .96f * air);
    const float morning = Unit((s.sun + .105f) * 9.f) * (1.f - .76f * Unit((s.sun - .10f) * 2.f));
    const float night = (1.f - Unit((s.sun + .10f) * 5.f)) * Unit((s.temperature - 8.f) / 10.f);
    Mix m{};
    m[Airflow] = {(.045f + .53f * inWind) * open, inWind, open};
    m[Gust] = {.48f * inWind * open, inWind, open};
    m[Leaves] = {edge * ground * (.045f + .48f * air + .24f * rain) * open, air, open};
    m[Showers] = {.54f * rain * open, rain, open};
    m[Spatter] = {.39f * rain * ground * open, rain, open};
    m[Shelter] = {.51f * rain * s.roof, rain, 1.f - .42f * s.shelter};
    m[Drips] = {(.12f + .23f * left) * Unit(left * 4.f) * ground *
        std::max(edge * open, s.roof * .78f) * (1.f - .65f * rain), Unit(.58f * left + .42f * rain), open};
    m[Bank] = {.43f * ground * stream * open, Unit(.33f + .36f * air + .31f * rain), open};
    m[Birds] = {.26f * morning * quiet * (.17f + .83f * edge) * open, morning, open};
    m[Insects] = {.18f * night * quiet * (.35f + .65f * std::max(edge, stream)) * open, night, open};
    const float low = 1.f - Unit((s.height - 2.f) / 3.f);
    m[Spray] = {.34f * s.wet * s.pavement * low * Unit((s.motion - 4.f) / 15.f) * open,
                Unit(s.motion / 22.f), open};
    return m;
}

// Decaying sinusoidal modes. The impulses excite different bands for
// droplets on vegetation, splashes in water and rain on a roof.
struct Mode {
    float a = 0, b = 0, r = 0, y = 0, z = 0;
    void Tune(float hz, float decay) {
        const float t = Tau * hz / Rate;
        a = 2.f * decay * std::cos(t);
        b = decay * decay;
        r = std::sin(t);
    }
    float Step(float excitation) {
        const float v = a * y - b * z + r * excitation;
        z = y;
        y = v;
        return v;
    }
};

using Samples = std::vector<std::int16_t>;
using Clip = std::shared_ptr<const Samples>;

class Voice {
    Clip recording;
    std::size_t cursor = 0;
    Layer layer;
    std::uint32_t key;
    float gain = 0, activity = 0, openness = 1, muffled = 0;
    float bass = 0, mid = 0, top = 0, envelope = 0, bend = 0;
    float roll = 0, swell = 0, motion = 0, phase = 0;
    int until = 0, length = 0, age = 0, phrase = 0;
    Mode ring, body;
    float Rand() {
        key ^= key << 13;
        key ^= key >> 17;
        key ^= key << 5;
        return float(key >> 8) * (1.f / 16777216.f);
    }
    float Song(bool insect) {
        if (--until <= 0) {
            const bool start = phrase <= 0;
            if (start) phrase = 2 + int(Rand() * (insect ? 8.f : 4.f));
            length = int(Rate * (insect ? .043f + Rand() * .022f : .085f + Rand() * .18f));
            until = length + int(Rate * (--phrase ? (insect ? .042f : .095f) + .04f * Rand() :
                (insect ? .22f : 3.5f) + Rand() * (insect ? 1.65f : 8.f)));
            age = 0;
            if (start) bend = (insect ? 3970.f : 1710.f) + Rand() * (insect ? 470.f : 1130.f);
            motion = Rand();
        }
        if (age >= length) return 0;
        const float t = float(age++) / float(length);
        const float pitch = insect ? bend + 35.f * t :
            bend + 510.f * (motion - .35f) + (motion - .62f) * 1650.f * t +
            280.f * std::sin(Tau * (.67f * t + .14f)) + 59.f * std::sin(29.f * t);
        phase += Tau * pitch / Rate;
        if (phase > Tau) phase -= Tau;
        const float v = std::sin(.5f * Tau * t);
        return v * v * (.85f - .36f * motion) * (.77f * std::sin(phase) + .13f * std::sin(2.f * phase));
    }
public:
    explicit Voice(Layer which, std::uint32_t seed = 91917u) : layer(which), key((seed ^ (92821u * (1u + unsigned(which)))) | 1u) {
        until = int(Rate * (.25f + 1.7f * Rand()));
        roll = Rand() * Tau;
        swell = Rand() * Tau;
        ring.Tune(which == Shelter ? 1130.f : 2240.f, .973f);
        body.Tune(which == Shelter ? 284.f : 610.f, .989f);
        if (which == Gust) body.Tune(386.f, .982f);
    }
    void SetLoop(const Clip& clip) {
        recording = clip;
        cursor = 0;
    }
    float Next(const Level& target) {
        gain += .00055f * (target.gain - gain);
        activity += .00041f * (target.activity - activity);
        openness += .00065f * (target.openness - openness);
        const float n = 2.f * Rand() - 1.f;
        bass += .032f * (n - bass);
        mid += .138f * (n - mid);
        top += .54f * (n - top);
        // Slow broken gusts. No short waveform is looped.
        if (++envelope >= 128.f) {
            envelope = 0;
            roll += .0037f + .0031f * activity;
            swell += .0107f + .0064f * activity;
            if (roll >= Tau) roll -= Tau;
            if (swell >= Tau) swell -= Tau;
            if (layer != Birds && layer != Insects)
                motion = .74f + .23f * std::sin(roll) + .14f * std::sin(swell);
        }
        float v = 0;
        switch (layer) {
        case Airflow:
            v = motion * (1.54f * bass + .165f * (mid - bass));
            break;
        case Gust:
            v = motion * motion * (.67f * bass + .32f * (mid - bass) + .031f * body.Step(n) * activity);
            break;
        case Leaves:
            v = motion * (.30f * (top - mid) + .24f * (mid - bass) +
                ring.Step(Rand() < .002f + .012f * activity ? n * .33f : 0.f));
            break;
        case Spray:
            v = (.76f + .23f * motion) * (.58f * (mid - bass) + .24f * (top - mid)
                + .34f * ring.Step(Rand() < .025f * activity ? n * .44f : 0.f));
            break;
        case Showers:
            v = .40f * (top - bass) + .105f * (n - top) + .18f * mid;
            break;
        case Spatter: case Shelter: case Drips: case Bank: {
            const bool drip = layer == Drips;
            const bool roof = layer == Shelter;
            const bool water = layer == Bank;
            const float density = drip ? .5f + 6.f * activity : water ? 23.f :
                (roof ? 22.f : 39.f) + (roof ? 450.f : 710.f) * activity * activity;
            float hit = 0;
            if (Rand() * Rate < density) {
                const float size = Rand();
                hit = (.17f + size * size * .83f) * (n > 0 ? 1.f : -1.f);
                if (roof) {
                    ring.Tune(760.f + Rand() * 910.f, .964f);
                    if (Rand() < .06f) body.Tune(211.f + Rand() * 218.f, .979f);
                }
                if (drip || water) ring.Tune(890.f + 1610.f * (1.f - size), drip ? .996f : .989f);
            }
            const float scatter = ring.Step(hit);
            const float hollow = body.Step(hit);
            if (roof) v = .28f * mid + .21f * (top - mid) + .38f * hollow + .48f * scatter;
            else if (water) v = motion * (.48f * mid + .14f * top + .30f * scatter);
            else if (drip) v = .89f * scatter + .31f * hollow;
            else v = .31f * (top - mid) + .48f * scatter + .20f * hollow;
            break;
        }
        case Birds: case Insects: v = Song(layer == Insects); break;
        default: break;
        }
        // The crossfaded field loop supplies texture. Keep a moving layer of
        // procedural wind or droplets so successive turns of the loop differ.
        if (recording) {
            const float field = float((*recording)[cursor]) / 32768.f;
            if (++cursor == recording->size()) cursor = 0;
            if (layer == Leaves) v = .32f * v + (.44f + .63f * activity) * motion * field;
            else v = .33f * v + (1.08f + .29f * activity) * field;
        }
        muffled += (.075f + .87f * openness * openness) * (v - muffled);
        return gain * muffled;
    }
};
} // namespace PannoniaSound
