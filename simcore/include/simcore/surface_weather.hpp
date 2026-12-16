// Near-ground weather for scenery and ordinary travel. See docs/scenery/WEATHER_ROADMAP.md.
// Sample at an absolute session second. No random draws, frame deltas or mutable history.
#pragma once

#include <algorithm>
#include <cmath>
#include "simcore/light.hpp"
#include "simcore/weather.hpp"

namespace simcore {

struct SurfaceWeather {
    double temperature_c = 15.0;
    double dewpoint_c = 5.0;
    double humidity_pct = 0.0;
    double visibility_km = 40.0;
    double rain_mmh = 0.0;
    double dew_mmh = 0.0;
    double soil_mm = 0.0;
    double pavement_mm = 0.0;
    double fog = 0.0;
    double storm = 0.0;
    double cover = 0.0;
    double wind_factor = 1.0;
    double evaporation_mmh = 0.0;

    double SoilWet() const { return soil_mm / 3.0; }
    double PavementWet() const { return pavement_mm / .55; }
    double RoadPace() const {
        return std::clamp(1.0 - .09 * PavementWet() - .14 * std::min(1., rain_mmh / 14.) - .24 * fog, .48, 1.);
    }
    double TrackPace() const { return RoadPace() * (1. - .24 * SoilWet()); }
    double WalkingPace() const { return 1. - .12 * SoilWet() - .06 * std::min(1., rain_mmh / 12.); }
};

// Fixed map coordinates, independent of camera rotation and world origin shifts.
// The default sample remains the regional forecast for callers without a location.
struct WeatherSite {
    double east_m = 0., north_m = 0.;
    double relief_m = 0.;   // local mean of surrounding ground minus the site
    double water = 0.;     // proximity, 0..1
    double shelter = 0.;   // wind shelter, 0..1
};

namespace surface_detail {

inline double Unit(double x) { return std::clamp(x, 0., 1.); }
inline double Ramp(double x) { x = Unit(x); return x * x * (3. - 2. * x); }

// FAO 56, equation 11, kPa. The model treats supercooled water as liquid.
inline double SaturationKpa(double t) {
    const double c = std::clamp(t, -80., 60.);
    return .6108 * std::exp(17.27 * c / (237.3 + c));
}

// Game estimates. A curved front travels downwind. Smaller bands move through
// it faster. Integer harmonics keep the band pattern continuous at midnight.
struct Front {
    double delay_h = 0., cross_km = 0., pocket = 0., shelter = 0.;
    bool local = false;
    Front(const WeatherPreset& p, const WeatherSite* site) {
        if (!site) return;
        local = true;
        const double a = p.surface_wind.from_deg * .017453292519943295;
        const double e = -std::sin(a), n = -std::cos(a);
        const double along = e * site->east_m + n * site->north_m;
        cross_km = .001 * (n * site->east_m - e * site->north_m);
        const double bend = 2600. * std::sin(cross_km * .21) + 950. * std::sin(cross_km * .52);
        delay_h = (along + bend) / (3600. * std::clamp(6. + p.surface_wind.speed_mps, 6., 20.));
        shelter = Unit(site->shelter);
        pocket = Unit(.83 * Ramp(site->relief_m / 48.) + .48 * site->water + .16 * shelter);
    }
    double Band(double hours) const {
        if (!local) return 1.;
        const double x = hours * .2617993877991494;
        const double body = .48 + .24 * std::cos(45. * x + cross_km * .47)
                                + .18 * std::cos(81. * x - cross_km * .32)
                                + .10 * std::cos(17. * x + cross_km * .84);
        return Ramp((body - .22) / .56);
    }
};

inline SurfaceWeather AirAt(const WeatherPreset& p, const SkyClock& clock, double time_s,
                            double base_cover, const Front& front) {
    SurfaceWeather w;
    const auto& c = p.cycle;
    const double hour = clock.LocalHourAt(time_s);
    const double age = hour - c.storm_hour - front.delay_h;
    if (c.storm_hours > 0.) {
        const double distance_h = std::abs(std::remainder(age, 24.));
        w.storm = Ramp(1. - 2. * distance_h / c.storm_hours);
    }
    const double band = w.storm > 0. || p.rain_mmh > 0. ? front.Band(age) : 1.;
    w.rain_mmh = p.rain_mmh * (.55 + .45 * band) + c.peak_mmh * w.storm * w.storm * band;
    w.storm *= .76 + .24 * band;
    // A two-hour thermal lag and gradual loss of stored warmth after sunset.
    const double sun = std::sin(clock.SunAtSession(time_s).elevation_rad);
    const double delayed = std::sin(clock.SunAtSession(time_s - 7200.).elevation_rad);
    const double warm = Unit(.18 + .82 * Ramp(delayed / .68) + .18 * std::min(0., delayed));
    const double convection = 1. - .24 * (1. - warm);
    w.cover = Unit(base_cover * (c.range_c > 0. && p.rain_mmh == 0. && base_cover < .85 ? convection : 1.));
    w.cover += (.99 - w.cover) * w.storm;
    const double phase = hour * 3600.;
    const double gust = .5 + .31 * std::sin(phase * .19) + .19 * std::sin(phase * .53);
    w.wind_factor = 1. + w.storm * (.68 + 1.05 * gust);
    w.wind_factor *= 1. - .38 * front.shelter;
    const double wind = p.surface_wind.speed_mps * w.wind_factor;
    w.temperature_c = p.surface_temperature_c - c.range_c * (1. - warm) - 4. * w.storm;
    const double pool = front.pocket * (1. - Ramp((sun + .04) / .38)) * Unit(1. - wind / 10.);
    w.temperature_c -= 2.8 * pool;
    w.dewpoint_c = std::min(w.temperature_c, .9 * pool + p.surface_dewpoint_c + 2.7 * w.storm);
    const double vapour = SaturationKpa(w.dewpoint_c);
    const double sat = SaturationKpa(w.temperature_c);
    w.humidity_pct = 100. * Unit(vapour / sat);
    const double sunlit = Unit(sun) * (1. - .74 * w.cover);
    const double cooling = (1. - Ramp((sun + .03) / .24)) * (1. - .79 * w.cover) / (1. + .17 * wind);
    const double spread = w.temperature_c - w.dewpoint_c;
    w.dew_mmh = .092 * Unit(cooling - spread / 2.4) * (1. - Unit(w.rain_mmh));
    w.evaporation_mmh = (.047 + .044 * wind + .44 * sunlit) * (sat - vapour) + .11 * sunlit;
    w.fog = Ramp((2.3 - spread) / 2.3) * Unit(1. - wind / 9.) * (1. - Ramp(sun / .38));
    w.fog += (1. - w.fog) * pool * Ramp((4. - spread) / 4.);
    // Add extinction, rather than subtracting a fixed distance from every preset.
    // When a band thins out, remove at most its fraction of the preset
    // extinction. A custom wet preset may already specify very clear air.
    const double background = 1. / std::max(.05, p.visibility_km);
    const double change = std::max(-.45 * background, .032 * (w.rain_mmh - p.rain_mmh));
    w.visibility_km = 1. / (background + 1.14 * w.fog * w.fog + change);
    return w;
}

}  // namespace surface_detail

inline SurfaceWeather SurfaceAt(const WeatherPreset& p, const SkyClock& clock, double time_s,
                                const WeatherSite* site = nullptr) {
    const bool constant = p.cycle.range_c == 0. && p.cycle.storm_hours == 0. && p.rain_mmh == 0.;
    if (constant) site = nullptr;
    const surface_detail::Front front(p, site);
    double cover = 0.;
    for (const auto& layer : p.layers) cover = std::max(cover, layer.cover_oktas / 8.);
    auto w = surface_detail::AirAt(p, clock, time_s, cover, front);
    if (constant) {
        w.visibility_km = p.visibility_km;
        w.fog = w.dew_mmh = 0.;
        return w;
    }
    // A rolling day of five-minute midpoint samples. Two bounded storage depths
    // with drainage and evaporation. Reconstructing history keeps fast-forward,
    // cold starts in mid-storm and timeline seeks identical.
    constexpr double step_h = 1. / 12.;
    const double road_retention = std::exp(-step_h / 1.4);
    const double soil_retention = std::exp(-step_h / 9.);
    for (int i = 288; i > 0; --i) {
        const auto a = surface_detail::AirAt(p, clock, time_s - (i - .5) * 300., cover, front);
        const double water = a.rain_mmh + a.dew_mmh;
        w.pavement_mm = std::clamp(w.pavement_mm * road_retention + step_h * (water - a.evaporation_mmh), 0., .55);
        w.soil_mm = std::clamp(w.soil_mm * soil_retention + step_h * (water - .45 * a.evaporation_mmh), 0., 3.);
    }
    return w;
}

}  // namespace simcore
