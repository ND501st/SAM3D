#pragma once
#include "WeatherSound.h"
#include "simcore/storm.hpp"
#include <cstring>

namespace PannoniaSound {
static_assert(Rate == simcore::storm::sample_rate);
enum Take { Crack, Snap, Peal, Roll, Rumble, Canopy, RainBed, TakeCount };
inline constexpr const char* Files[TakeCount] = {
    "crack.wav", "snap.wav", "peal.wav", "roll.wav", "rumble.wav", "canopy.wav", "rain.wav"
};

// Deliberately accept only the canonical mono PCM files in data/weather/recordings.
// Missing files, Git LFS pointers and interrupted installs leave synthesis available.
inline Clip Decode(const std::uint8_t* bytes, std::size_t size) {
    if (size < 44 + 2 * Rate || size > 44 + 2 * Rate * 24 || size % 2) return {};
    auto word = [bytes](int pos) {
        return unsigned(bytes[pos]) | unsigned(bytes[pos+1]) << 8 |
               unsigned(bytes[pos+2]) << 16 | unsigned(bytes[pos+3]) << 24;
    };
    if (std::memcmp(bytes,"RIFF",4) || word(4) != size-8 || std::memcmp(bytes+8,"WAVEfmt ",8) ||
        word(16) != 16 || word(20) != 0x10001 || word(24) != Rate || word(28) != 2*Rate ||
        word(32) != 0x100002 || std::memcmp(bytes+36,"data",4) || word(40) != size-44) return {};
    auto pcm = std::make_shared<Samples>((size-44)/2);
    for (std::size_t i = 0; i < pcm->size(); ++i)
        (*pcm)[i] = std::int16_t(unsigned(bytes[44+i*2]) | unsigned(bytes[45+i*2]) << 8);
    return pcm;
}

struct Recordings {
    Clip clips[TakeCount];
    int previous = -1;
    Clip Loop(Layer layer) const {
        if (layer == Showers) return clips[RainBed];
        if (layer == Leaves) return clips[Canopy];
        return {};
    }
    // Overlap the distance bands so consecutive strikes either side of a
    // boundary can differ. Only use the long, rounded takes beyond 4 km.
    int Choose(unsigned seed, double metres) {
        int choices[Canopy], count = 0, repeat = -1;
        for (int i = 0; i < Canopy; ++i) {
            if (!clips[i] || (i <= Snap && metres > 2600.) ||
                (i == Peal && metres > 4000.) || (i >= Roll && metres < 1800.)) continue;
            if (i == previous) repeat = i;
            else choices[count++] = i;
        }
        previous = count ? choices[seed % unsigned(count)] : repeat;
        return previous;
    }
};

inline int ThunderLength(const Clip& clip) {
    return clip ? int(clip->size()) : simcore::storm::sample_count;
}

inline void RenderThunder(const Clip& clip, unsigned seed, double metres, std::int16_t* out) {
    if (!clip) {
        simcore::storm::Thunder(seed, metres, out);
        return;
    }
    // Distance softens the transient before the live shelter filter and gain.
    const float distance = float(metres * .0005);
    const float alpha = 1.f / (1.f + .42f * distance * distance);
    float low = 0;
    for (auto sample : *clip) {
        low += alpha * (float(sample) - low);
        *out++ = std::int16_t(low);
    }
}
} // namespace PannoniaSound
