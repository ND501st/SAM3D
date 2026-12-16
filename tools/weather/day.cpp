// A day for the Kesmark visual study. Build standalone from the repository root.
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>
#include "simcore/surface_weather.hpp"
#include "simcore/weather_data.hpp"

int main(int argc, char** argv) {
    if (argc != 1 && argc != 6) return 2;
    simcore::WeatherSite site;
    if (argc == 6) site = {std::atof(argv[1]), std::atof(argv[2]), std::atof(argv[3]), std::atof(argv[4]), std::atof(argv[5])};
    std::string error;
    std::vector<simcore::WeatherPreset> profiles;
    if (!simcore::LoadWeatherPresets("data", profiles, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    simcore::SkyClock clock;
    clock.lat_deg = 46.817217;
    clock.lon_deg = 19.77862;
    clock.start_local_h = 0.;
    std::puts("preset,minute,sun_deg,temperature_c,dewpoint_c,humidity_pct,visibility_km,cloud_pct,rain_mmh,dew_mmh,road_pct,soil_pct,road_pace,track_pace,walk_pace");
    double elapsed = 0.;
    int count = 0;
    for (const auto& p : profiles) {
        for (int minute = 0; minute < 1440; ++minute) {
            const double t = minute * 60.;
            const auto start = std::chrono::steady_clock::now();
            const auto w = simcore::SurfaceAt(p, clock, t, argc == 6 ? &site : nullptr);
            elapsed += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            ++count;
            std::printf("%s,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f,%.3f,%.4f,%.4f,%.4f\n", p.id.c_str(), minute,
                        clock.SunAtSession(t).elevation_rad * 57.295779513, w.temperature_c, w.dewpoint_c, w.humidity_pct,
                        w.visibility_km, w.cover * 100., w.rain_mmh, w.dew_mmh, w.PavementWet() * 100., w.SoilWet() * 100.,
                        w.RoadPace(), w.TrackPace(), w.WalkingPace());
        }
    }
    std::fprintf(stderr, "%d samples, %.3f ms per reconstruction\n", count, 1.e3 * elapsed / count);
}
