// Campaign optical reconnaissance. Distances are game estimates, see docs/research/AIRCRAFT_RECCE.md.
#pragma once
#include <algorithm>
#include <cmath>
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/aircraft_jamming.hpp"
#include "simcore/air_war/logistics.hpp"

namespace simcore {
namespace airwar {

// Passive collection during an actual overflight. The faction's existing collection
// budget is a scenario proxy, not a measured Romb receiver specification.
inline bool RecceIntercept(const Flight& fl, double h, const Vec3& emitter, double reach_m) {
    if (fl.aircraft != "mig25rb" || fl.role != FlightRole::Recce || fl.lost >= fl.count ||
        fl.route.size() < 2 || h < fl.route.front().t_h || h > fl.route.back().t_h) return false;
    double agl = 0;
    const Vec3 pos = FlightPositionAt(fl, h, &agl);
    return agl > 0 && std::hypot(Dist2d(pos, emitter), agl) <= std::min(reach_m, 3570.0 * std::sqrt(agl));
}

struct PhotoFit {
    double local_m;             // conventional pass, ground distance
    double oblique_m = 0;       // useful slant range
    double station_m = 0;       // planned offset from the believed objective
    double height_m = 0;
};

inline PhotoFit CameraFor(const AirWarData& d, const AircraftType& a) {
    const double corridor = d.tuning.Get("intel.recce_corridor_m");
    if (d.legacy_recce) return {corridor};
    if (a.id == "rf4c" && d.theatre.year >= 1985) return {corridor, 40000, 30000, 9500};
    if (a.id == "mig25rb" && d.theatre.year >= 1971) return {corridor, 26000, 16000, 15000};
    if (a.id == "su17m3") return {std::min(corridor, 9000.0)};
    if (a.id == "saab105") return {std::min(corridor, 6000.0)};
    if (a.id == "galeb") return {std::min(corridor, 5000.0)};
    if (a.id == "utva75" || a.helicopter) return {std::min(corridor, 3000.0)};
    return {corridor};
}

// The special fit belongs to a photo mission, never to every aircraft sharing a type.
inline bool RecceInfrared(const AirWarData& d, const AircraftType& a) {
    if (d.legacy_recce) return false;
    return (a.id == "rf4c" && a.all_weather && d.theatre.year >= 1975) ||
           (a.id == "su17m3" && d.theatre.year >= 1985);
}
// Searching for moving ground targets is distinct from navigating at night or
// receiving emissions. Never give an all-weather fighter a thermal camera by default.
inline double GroundSearchChance(const AirWarData& d, const AircraftType& a, FlightRole role,
                                 DayPart part, Weather weather) {
    if (d.legacy_recce) return ColumnFindChance(part, weather, a.night, d.tuning);
    const bool thermal = (a.id == "f111f" && d.theatre.year >= 1982) ||
                         (role == FlightRole::Recce && RecceInfrared(d, a));
    const bool mapping = a.id == "su24" || a.id == "tornado_ids" || a.id == "f111f";
    const double eye = ColumnFindChance(part, weather, false, d.tuning);
    const double aided = ColumnFindChance(part, weather, true, d.tuning);
    const double cloud = weather == Weather::Cloudy ? 0.8 : 1.0;
    if (thermal) return aided * cloud;
    if (mapping) return std::max(eye * cloud, 0.65 * aided);
    return eye * cloud;
}

inline bool RadarPhoto(const AirWarData& d, const AircraftType& a, DayPart part, Weather w) {
    return RecceInfrared(d, a) && a.id == "rf4c" && d.theatre.year >= 1985 &&
           (part == DayPart::Night || w != Weather::Clear);
}
inline PhotoFit MissionCamera(const AirWarData& d, const AircraftType& a, bool radar) {
    if (radar && !d.legacy_recce && a.id == "rf4c") return {12000, 35000, 24000, 6500};
    return CameraFor(d, a);
}
inline double ImageLight(const AirWarData& d, const AircraftType& a, bool oblique, bool radar,
                         DayPart part, Weather w) {
    const auto& tune = d.tuning;
    if (d.legacy_recce) return RecceNightFactor(part == DayPart::Night, a, tune) * (w == Weather::Poor ? 0.4 : 1.0);
    if (radar) return w == Weather::Poor ? 0.68 : 0.78;
    const bool ir = !oblique && RecceInfrared(d, a);
    const double light = part == DayPart::Day ? 1.0 :
                         part == DayPart::Night ? (oblique ? 0.0 : tune.Get(ir ? "intel.recce_night_capable" : "intel.recce_night")) :
                         ir ? 0.85 : 0.62;
    if (w == Weather::Poor) return light * (oblique ? 0.0 : ir ? 0.38 : 0.22);
    if (w == Weather::Cloudy) return light * (oblique ? 0.25 : 0.72);
    return light;
}

inline bool PlanOblique(const PhotoFit& camera, Profile profile, DayPart part, Weather weather,
                        const Vec3& entry, const Vec3& aim) {
    return camera.oblique_m > 0 && profile != Profile::Low && part != DayPart::Night &&
           weather == Weather::Clear && Dist2d(entry, aim) > camera.station_m + 12000.0;
}

// Score a single actually flown segment. A negative result means no exposure.
// Long lenses cover a small patch on the assigned side, never an entire route-width strip.
inline double PhotoScore(const PhotoFit& fit, bool oblique, const Vec3& aim, const Vec3& object,
                         const Vec3& from, const Vec3& to, bool night, Weather weather) {
    double u = 0;
    const double gap = SegmentDistance2d(object, from, to, &u);
    if (!oblique) {
        if (fit.local_m <= 0 || gap > fit.local_m) return -1;
        return 1.0 - 0.5 * gap / fit.local_m;
    }
    if (night || weather == Weather::Poor || fit.oblique_m <= 0 || Dist2d(aim, object) > 5000) return -1;
    const Vec3 leg = to - from;
    const Vec3 p = from + leg * u;
    const Vec3 ray = object - p;
    const double length = leg.HorizontalLength();
    const double h = p.z - object.z;
    if (length < 0.01 || h < fit.height_m * 0.65 || gap < 0.5 * h ||
        std::abs(leg.x * ray.x + leg.y * ray.y) > 0.35 * length * gap) return -1;
    const double fraction = std::hypot(gap, h) / fit.oblique_m;
    if (fraction >= 1.0) return -1;
    return std::min(1.0, (1.0 - fraction) / 0.20);
}

// Abstract recce is resolved at the shutter point. Do not credit the future return leg.
inline double RoutePhotoScore(const PhotoFit& fit, const Flight& fl, const Vec3& object,
                              bool night, Weather weather, bool legacy) {
    double best = -1;
    const int last = legacy || fl.release_index < 0 ? static_cast<int>(fl.route.size()) - 1 : fl.release_index;
    for (int i = fl.oblique_photo ? last : 1; i >= 1 && i <= last && i < static_cast<int>(fl.route.size()); ++i) {
        const auto& a = fl.route[static_cast<std::size_t>(i-1)];
        const auto& b = fl.route[static_cast<std::size_t>(i)];
        best = std::max(best, PhotoScore(fit, fl.oblique_photo, fl.aim_pos, object,
                              {a.pos.x,a.pos.y,a.agl_m}, {b.pos.x,b.pos.y,b.agl_m}, night && !fl.radar_photo, fl.radar_photo ? Weather::Clear : weather));
    }
    return best;
}

}  // namespace airwar
}  // namespace simcore
