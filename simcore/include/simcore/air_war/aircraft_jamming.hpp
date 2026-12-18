// Radar interference in the campaign. See docs/research/AIRCRAFT_JAMMING.md.
// The abstract sites have no individual receivers. Use the game's generic search and track
// calibrations and the same aircraft emitters as the live EM simulation.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "simcore/air_war/state.hpp"
#include "simcore/em/detection.hpp"

namespace simcore {
namespace airwar {

// In theatre routes z is unused. Keep the interpolated AGL separate from map coordinates.
inline Vec3 FlightPositionAt(const Flight& fl, double h, double* agl_m = nullptr) {
    if (fl.route.empty()) return {};
    for (std::size_t i = 1; i < fl.route.size(); ++i) {
        const RoutePoint& a = fl.route[i - 1];
        const RoutePoint& b = fl.route[i];
        if (h > b.t_h) continue;
        const double u = h <= a.t_h || b.t_h <= a.t_h ? 0.0 : (h - a.t_h) / (b.t_h - a.t_h);
        if (agl_m) *agl_m = a.agl_m + (b.agl_m - a.agl_m) * u;
        return a.pos + (b.pos - a.pos) * u;
    }
    if (agl_m) *agl_m = fl.route.back().agl_m;
    return fl.route.back().pos;
}

struct RadarInterference {
    double jn = 0.0;             // summed linear noise in this receiver
    double strongest_jn = 0.0;
    int flight = -1;             // strongest contributor for the observer
    double range_m = 0.0;
    double loss = 0.0;           // absolute drop in detection probability, 0..1
};

// One abstract look. Vectors are relative to the site, with z the aircraft's AGL.
// A support transmitter is assumed aimed at the site. The receiving antenna looks at the target.
class CampaignLook {
public:
    CampaignLook(const AirWarData& d, const Vec3& target, bool tracking)
        : lib_(d.air_ew), target_(target) {
        const int index = lib_.Radar(tracking ? "generic_track_ku" : "generic_search_c");
        if (index >= 0) {
            radar_ = &lib_.radars[static_cast<std::size_t>(index)];
            target_.z -= radar_->antenna_height_m;
        }
    }

    void Add(const std::string& fit, Vec3 relative, int count, int flight) {
        if (!radar_ || fit.empty() || count <= 0 || relative.z <= 0.0) return;
        const int index = lib_.Jammer(fit);
        if (index < 0) return;
        const em::JammerDef& jd = lib_.jammers[static_cast<std::size_t>(index)];
        if (jd.technique != em::JamTechnique::Barrage && jd.technique != em::JamTechnique::Spot) return;
        const em::RadarDef& rx = *radar_;
        if (relative.HorizontalLength() > RadioHorizonM(relative.z, rx.antenna_height_m)) return;
        relative.z -= rx.antenna_height_m;
        const double range = relative.Length();
        const double weight = jd.NoiseWeight(range);
        if (weight <= 0.0) return;
        const double freq = rx.emitter.waveform.freq_hz, bw = rx.RxBandwidthHz();
        const auto& wave = jd.emitter.waveform;
        const double overlap = em::JammerBandOverlap(wave.freq_hz, wave.bandwidth_hz, freq, bw);
        if (overlap <= 0.0) return;
        const double gain = em::AntennaGainDb(rx.emitter.antenna, em::WrapPi(AzimuthOf(relative) - AzimuthOf(target_)),
                                              ElevationOf(relative) - ElevationOf(target_));
        const double power = em::OneWayReceivedPowerW(em::EirpW(jd.emitter, 0.0, 0.0), gain, freq, range, 0.0);
        const double jn = em::JammingToNoise(power * overlap * weight * count, rx.noise_figure_db, bw);
        result_.jn += jn;
        if (jn > result_.strongest_jn) {
            result_.strongest_jn = jn;
            result_.range_m = range;
            result_.flight = flight;
        }
    }

    RadarInterference Result(double rcs_m2) const {
        RadarInterference out = result_;
        if (!radar_ || out.jn <= 0.0 || rcs_m2 <= 0.0) return out;
        const auto& ref = radar_->calibration;
        if (!ref.valid || ref.rcs_m2 <= 0.0) return out;
        const double ratio = ref.range_m / std::max(1.0, target_.Length());
        const double clear = em::SwerlingIRequiredSnr(ref.pd, radar_->pfa) * (rcs_m2 / ref.rcs_m2) *
                             ratio * ratio * ratio * ratio;
        out.loss = em::SwerlingIPd(clear, radar_->pfa) - em::SwerlingIPd(clear / (1.0 + out.jn), radar_->pfa);
        return out;
    }

private:
    const em::EmLibrary& lib_;
    const em::RadarDef* radar_ = nullptr;
    Vec3 target_;
    RadarInterference result_;
};

inline Vec3 AboveSite(const Vec3& pos, double agl_m, const Vec3& site) {
    return {pos.x - site.x, pos.y - site.y, agl_m};
}

inline void AddStandOff(CampaignLook& look, const AirWarData& d, const Package& p, const Vec3& site, double h,
                        const std::vector<int>* survivors = nullptr) {
    for (std::size_t i = 0; i < p.flights.size(); ++i) {
        const Flight& fl = p.flights[i];
        if (fl.role != FlightRole::Jammer || fl.aborted || fl.route.size() < 2 ||
            h < fl.route.front().t_h || h >= fl.route.back().t_h) continue;
        int count = fl.count - fl.lost;
        if (survivors) count = i < survivors->size() ? std::min(count, (*survivors)[i]) : 0;
        if (count <= 0) continue;
        const AircraftType* type = d.faction.Aircraft(fl.aircraft);
        if (!type || type->standoff_jammer_em.empty()) continue;
        double agl = 0.0;
        const Vec3 pos = FlightPositionAt(fl, h, &agl);
        look.Add(type->standoff_jammer_em, AboveSite(pos, agl, site), count, static_cast<int>(i));
    }
}

// Search support and the target's own tracking-band pod are different looks.
// Use the larger degradation once, without multiplying the campaign's per-pass allowance.
inline RadarInterference PassInterference(const AirWarData& d, const Package& p, std::size_t index,
                                          const AircraftType& type, const Vec3& site, double h) {
    if (index >= p.flights.size()) return {};
    const Flight& fl = p.flights[index];
    if (d.legacy_package_jamming) {
        RadarInterference old;
        old.loss = p.Has(FlightRole::Jammer) ? 1.0 : 0.0;
        return old;
    }
    if (fl.aborted || fl.lost >= fl.count || fl.route.size() < 2 || h < fl.route.front().t_h || h > fl.route.back().t_h) return {};
    double agl = 0.0;
    const Vec3 pos = FlightPositionAt(fl, h, &agl);
    const Vec3 target = AboveSite(pos, agl, site);
    CampaignLook search(d, target, false);
    AddStandOff(search, d, p, site, h);
    RadarInterference effect = search.Result(type.rcs_m2);
    if (!type.self_jammer_em.empty()) {
        CampaignLook track(d, target, true);
        track.Add(type.self_jammer_em, target, 1, static_cast<int>(index));
        const auto self = track.Result(type.rcs_m2);
        if (self.loss > effect.loss) effect = self;
    }
    return effect;
}

// The planner only knows the reported site. Use its closest approach on the planned route.
inline double PlannedPassTime(const Flight& fl, const Vec3& site) {
    double best = 1e30, hour = 0.0;
    for (std::size_t i = 1; i < fl.route.size(); ++i) {
        const auto& a = fl.route[i - 1];
        const auto& b = fl.route[i];
        double u = 0.0;
        const double distance = SegmentDistance2d(site, a.pos, b.pos, &u);
        if (distance < best) {
            best = distance;
            hour = a.t_h + u * (b.t_h - a.t_h);
        }
    }
    return hour;
}

}  // namespace airwar
}  // namespace simcore
