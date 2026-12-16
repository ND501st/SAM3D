// Procedural scenery events. Coordinates in map metres, times in local seconds.
#pragma once
#include "simcore/surface_weather.hpp"

namespace simcore {
namespace storm {

inline unsigned Mix(unsigned n) {
    n ^= n >> 16;
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    return n ^ (n >> 16);
}

inline double Draw(unsigned n) { return (Mix(n) >> 8) / 16777216.; }

struct Strike {
    double east_m = 0., north_m = 0., distance_m = 0., delay_s = 0.;
    unsigned seed = 0;
    bool active = false;
};

// One opportunity per 24-second interval per 12 km square. Only the closest
// active cell is presented. Test the rain at the source, even for a dry listener.
inline Strike Nearest(const WeatherPreset& p, int slot, const WeatherSite& ear) {
    Strike result;
    if (p.cycle.peak_mmh <= 0.) return result;
    constexpr double span = 12000.;
    const int x = static_cast<int>(std::floor(ear.east_m / span));
    const int y = static_cast<int>(std::floor(ear.north_m / span));
    double best = 11000.;
    for (int i = x - 1; i <= x + 1; ++i) for (int j = y - 1; j <= y + 1; ++j) {
        const unsigned seed = Mix(unsigned(i) * 73856093u ^ unsigned(j) * 19349663u ^ unsigned(slot) * 83492791u);
        const WeatherSite source{span * (i + Draw(seed)), span * (j + Draw(seed + 1))};
        const double distance = std::hypot(ear.east_m - source.east_m, ear.north_m - source.north_m);
        if (distance >= best) continue;
        const surface_detail::Front front(p, &source);
        const double age = slot / 150. - p.cycle.storm_hour - front.delay_h;
        const double intensity = surface_detail::Ramp(1. - std::abs(std::remainder(age, 24.)) * 2. / p.cycle.storm_hours);
        const double rain = intensity * intensity * front.Band(age) * p.cycle.peak_mmh;
        if (rain < 4. || Draw(seed + 2) > std::min(.85, rain / 16.)) continue;
        best = distance;
        result = {source.east_m, source.north_m, distance, std::hypot(distance, 300.) / 343., seed, true};
    }
    return result;
}

inline double Flash(double t) {
    if (t < 0. || t >= .48) return 0.;
    return std::exp(-13. * t) + (t < .136 ? 0. : .46 * std::exp(-17. * (t - .136)));
}

// Mono, signed 16-bit PCM. A brief crack and filtered rumble with staggered
// returns. Use the same generator for the native preview and Unreal.
constexpr int sample_rate = 24000;
constexpr int sample_count = sample_rate * 5;
inline void Thunder(unsigned seed, double distance_m, std::int16_t* samples) {
    double low = 0., bass = 0., sharp = 0.;
    const double bright = 1. / (1. + distance_m * .0009);
    for (int i = 0; i < sample_count; ++i) {
        const double t = double(i) / sample_rate;
        const double noise = Draw(seed + unsigned(i)) * 2. - 1.;
        sharp += (.13 + bright * .7) * (noise - sharp);
        low += .051 * (noise - low);
        bass += .018 * (low - bass);
        const double roll = .59 + .21 * std::sin(t * 8.) + .18 * std::sin(17. * t + 1.2);
        const double value = 1.55 * sharp * bright * std::exp(-t * 12.)
                           + (5.3 * bass + .8 * low) * roll * std::exp(-t * .78);
        const double fade = std::min({1., t * 140., (5. - t) * 4.});
        samples[i] = static_cast<std::int16_t>(fade * 30000. * std::clamp(value, -.97, .97));
    }
}

} // namespace storm
} // namespace simcore
