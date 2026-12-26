// Shared campaign and played-battery signatures. Values are synthetic game
// channels within broad families. See docs/campaign/36_RADAR_SIGNALS.md.
#pragma once
#include <map>
#include <string>
#include "simcore/air_war/warning_radar.hpp"
#include "simcore/em/emitter.hpp"

namespace simcore::airwar {
struct GroundProfiles {
    std::map<std::string,em::EmitterDef> sets;
    GroundProfiles() {
        // These values distinguish the game sets in the existing EM model.
        // No individual installation's tuning or measured waveform is implied.
        const auto add=[&](const std::string& model,double channel,double strength,double track=0.) {
            em::EmitterDef tx;
            tx.name=model;
            tx.id=model+"_search";
            tx.kind=em::EmitterKind::SearchRadar;
            tx.waveform.freq_hz=channel*1.e9;
            tx.waveform.prf_hz=500.;
            tx.waveform.pulse_width_s=1.e-6;
            tx.waveform.bandwidth_hz=1.e6;
            tx.peak_power_w=strength*1.e3;
            tx.antenna.gain_db=25.;
            tx.scan_period_s=WarningRadar::Type(model).period;
            tx.scan=em::ScanKind::Circular;
            tx.antenna.beamwidth_az_rad=.16;
            tx.antenna.beamwidth_el_rad=.7;
            tx.source="SAM3D game profiles, docs/campaign/36_RADAR_SIGNALS.md";
            tx.confidence="estimate";
            sets.emplace(tx.id,tx);
            if (track>0.) {
                tx.id=model+"_track";
                tx.kind=em::EmitterKind::TrackingRadar;
                tx.scan=em::ScanKind::Tracking;
                tx.waveform.freq_hz=track*1.e9;
                // A live neighbour provides duty and track state but no beam
                // pointing solution. Use the aggregate one-way signal.
                tx.antenna.beamwidth_az_rad=tx.antenna.beamwidth_el_rad=0.;
                sets.emplace(tx.id,tx);
            }
        };
        add("p14",.13,500.);
        add("p18",.17,250.);
        add("p15",.8,200.);
        add("p19",.8,300.);
        add("p40",2.5,200.);
        add("prv11",2.5,200.);
        add("s75_radar",3.5,100.,3.5);
        add("s125_radar",9.,80.,9.);
        add("kub_radar",5.,80.,9.5);
        add("zsu_23_4",15.,20.,15.);
        add("son9_radar",3.2,40.,3.2);
        add("son30_radar",3.8,60.,3.8);
    }
};
inline const GroundProfiles& GroundSets() {
    static const GroundProfiles profiles;
    return profiles;
}
inline const em::EmitterDef* GroundProfile(const std::string& model,bool tracking) {
    const auto& sets=GroundSets().sets;
    if (tracking) {
        const auto it=sets.find(model+"_track");
        if (it!=sets.end()) return &it->second;
    }
    const auto it=sets.find(model+"_search");
    return it==sets.end()?nullptr:&it->second;
}
inline std::string GroundSignal(const std::string& model,bool tracking) {
    if (model=="osa_9a33") return tracking?"osa_ak_ssc":"osa_ak_soc";
    const auto* profile=GroundProfile(model,tracking);
    return profile?profile->id:std::string{};
}
} // namespace simcore::airwar
