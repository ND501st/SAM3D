// Five-minute rain fields for the offline comparison, plus the same thunder as the game.
#include <cstdio>
#include <fstream>
#include <vector>
#include "simcore/storm.hpp"
#include "simcore/weather_data.hpp"

int main() {
    simcore::WeatherPreset p;
    std::string error;
    if (!simcore::FindWeatherPreset("data", "thunderstorm", p, &error)) return 1;
    simcore::SkyClock clock;
    clock.lat_deg = 46.817217;
    clock.lon_deg = 19.77862;
    clock.start_local_h = 0.;
    // Pixel centres from -20 to +20 km in both axes. North is up.
    for (int t = 780; t <= 1140; t += 5) {
        std::printf("%d", t);
        for (int n = 20; n >= -20; --n) for (int e = -20; e <= 20; ++e) {
            const simcore::WeatherSite site{1000. * e, 1000. * n};
            const simcore::surface_detail::Front f(p, &site);
            const auto w = simcore::surface_detail::AirAt(p, clock, 60. * t, .375, f);
            std::printf(",%.0f", w.rain_mmh * 10.);
        }
        std::puts("");
    }
    const simcore::WeatherSite road{9336.77, -6456.55};
    const simcore::WeatherSite fields{5000., -4500.};
    std::vector<std::int16_t> pcm(simcore::storm::sample_count);
    for (const auto& site : {road, fields}) {
        for (int slot = 1950; slot <= 2850; ++slot) {
            const auto s = simcore::storm::Nearest(p, slot, site);
            if (!s.active) continue;
            const auto listener = simcore::SurfaceAt(p, clock, slot * 24., &site);
            std::fprintf(stderr, "%.0f,%d,%.0f,%.0f,%.0f,%.3f,%.2f,%u\n", site.east_m, slot * 24,
                s.east_m, s.north_m, s.distance_m, s.delay_s, listener.rain_mmh, s.seed);
        }
    }
    simcore::storm::Thunder(613u, 1800., pcm.data());
    std::ofstream out("build/sky/thunder.pcm", std::ios::binary);
    out.write(reinterpret_cast<const char*>(pcm.data()), pcm.size() * sizeof(std::int16_t));
    return out ? 0 : 1;
}
