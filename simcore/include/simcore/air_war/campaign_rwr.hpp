// Strategic receiver indications. Uses the tactical receiver and display data.
// Detection opportunities, alert reaction and unknown ground powers are game estimates.
#pragma once
#include "simcore/air_war/perception.hpp"
#include "simcore/air_war/ground_signals.hpp"
#include "simcore/em/data.hpp"
#include "simcore/em/esm_system.hpp"
#include "simcore/em/detection.hpp"

namespace simcore::airwar {
struct WarningLibrary {
    std::map<std::string,em::EmitterDef> transmitters;
    std::map<std::string,em::ArmDef> arms;
    std::map<std::string,em::EsmDef> receivers;
    std::map<std::string,RwrSetDisplay> displays;
    std::map<std::string,em::ThreatLibrary> catalogues;

    // Hearing, library association and seeker coverage are independent.
    bool Covers(const std::string& weapon,const std::string& signal) const {
        const auto tx=transmitters.find(signal);
        const auto spec=arms.find(weapon);
        if (tx==transmitters.end() || spec==arms.end()) return false;
        const auto f=tx->second.waveform.freq_hz;
        return f>0. && f>=spec->second.freq_min_hz && f<=spec->second.freq_max_hz;
    }
    bool CanReceive(const std::string& receiver,const std::string& signal) const {
        const auto tx=transmitters.find(signal);
        const auto rx=receivers.find(receiver);
        if (tx==transmitters.end() || rx==receivers.end()) return false;
        const auto f=tx->second.waveform.freq_hz;
        return f>0. && f>=rx->second.freq_min_hz && f<=rx->second.freq_max_hz;
    }
    em::LibraryMatch Match(const em::EsmDef& receiver,const em::EmitterDef& tx) const {
        const auto book=catalogues.find(receiver.threat_library);
        if (book==catalogues.end()) return {};
        const auto& wave=tx.waveform;
        return em::MatchLibrary(book->second,wave.freq_hz,wave.prf_hz,wave.pulse_width_s);
    }
    // In the campaign EM scene, both visiting forces use Blue for their aircraft.
    // Match the played receiver's unknown-signal fallback and reject conflicting IDs.
    bool Compatible(const std::string& receiver,const std::string& weapon,const std::string& signal) const {
        if (!receivers.count(receiver) || !Covers(weapon,signal)) return false;
        const auto& cue=arms.at(weapon).cue_receiver;
        const auto& sensor=cue.empty()?receiver:cue;
        if (!CanReceive(sensor,signal)) return false;
        const auto m=Match(receivers.at(sensor),transmitters.at(signal));
        return !m.entry || (!m.conflict && m.entry->owner==em::Side::Red && em::IsRadarKind(m.entry->kind));
    }
    std::string Recognition(const em::EsmDef& receiver,const em::EmitterDef& tx) const {
        const auto m=Match(receiver,tx);
        if (!m.entry || m.conflict) return {};
        if (m.confidence<.6) return "Ambiguous radar";
        // The low-band entries describe entire families in the game.
        if (m.entry->id=="spoon_rest_p12") return "VHF surveillance family";
        if (m.entry->id=="flat_face_p15") return "UHF surveillance family";
        return m.entry->name;
    }

    bool Load(const std::string& dir,std::string* error) {
        PerceptionData picture;
        if (!LoadPerceptionData(dir,picture,error)) return false;
        transmitters.insert(GroundSets().sets.begin(),GroundSets().sets.end());
        for (const auto& panel:picture.rwr_sets) displays.emplace(panel.em_esm,panel);
        for (const char* file:{"nato_1985","pact_1985","fighter_radars_1985","osa_ak"}) {
            em::EmLibrary lib;
            auto loaded=em::LoadEmLibraryFile(dir+"/em/"+file+".json",lib);
            if (!loaded.ok) {if (error) *error=loaded.error;return false;}
            for (const auto& book:lib.threat_libraries) catalogues.emplace(book.id,book);
            for (const auto& weapon:lib.arms) arms.emplace(weapon.id,weapon);
            for (const auto& sensor:lib.esm) receivers.emplace(sensor.id,sensor);
            for (const auto& radar:lib.radars) transmitters.emplace(radar.id,radar.emitter);
        }
        return true;
    }
};

struct WarningIndication {
    std::string emitter; // Only the objective recorder and display correlation use this key.
    std::string label,range;
    std::string channel; // Internal signal correlation, never displayed as a pilot ID.
    std::string compatibility;
    double sample_h=-1.;
    bool Fresh(double h) const {
        return sample_h>=0. && h>=sample_h && h<until && (h-sample_h)*3600.<=1.001;
    }
    void GroundReport(const WarningLibrary& lib,const em::EsmDef& receiver,const RwrSetDisplay& panel,
                      const em::EmitterDef& tx,double h,const std::string& weapon) {
        channel=tx.id;sample_h=h;compatibility.clear();
        if (panel.shows_name) {
            label=lib.Recognition(receiver,tx);
            if (label.empty()) label="Unidentified radar";
        } else label="Radar";
        if (panel.shows_name && !weapon.empty())
            compatibility=weapon+(lib.Covers(weapon,channel)?" · in seeker band":" · outside seeker band");
    }
    RwrState state=RwrState::None;
    double bearing=0.,power=-300.,until=-1.;
};

// Seconds, on the pilot clock. An evasive turn can finish while the
// pilot still has the controls. No emitter ID, true distance or hidden
// power measurement enters the defensive decision.
struct WarningPressure {
    double since=-1.,last=-1.,until=-1.,bearing=0.;
    bool urgent=false,launch=false;
    double reassess=-1.,pendingSince=-1.,pendingBearing=0.;
    // Only filter steering. The receiver, urgency, and initial evasive
    // response always use the current indication. Times are in seconds.
    void ObserveSector(double now,const WarningIndication& indication,bool reacted) {
        const double az=indication.bearing;
        if (!Active(now) || reacted || indication.state==RwrState::Launch ||
            std::cos(az-bearing)>.5) {
            bearing=az;
            pendingSince=-1.;
        } else if (pendingSince<0. || now-last>3.01 || std::cos(az-pendingBearing)<.70) {
            pendingBearing=az;pendingSince=now;
        } else if (now-pendingSince>=3.999) {
            bearing=az;pendingSince=-1.;
        }
    }
    bool guarding=false;
    // A bearing alone warrants a scanning turn, not a hard reversal.
    // This is an angular lead on the nose, not a replacement for the
    // airframe turn limit. Breaks and local tracks bypass it.
    Vec3 WatchCourse(Vec3 nose) const {
        if (nose.HorizontalLength()<.01) return {std::sin(bearing),std::cos(bearing),0.};
        const double course=std::atan2(nose.x,nose.y);
        const double lead=std::remainder(bearing-course,6.283185307179586);
        const double aim=course+std::clamp(lead,-.14,.14);
        return {std::sin(aim),std::cos(aim),0.};
    }
    // The pilot can turn back to contest a persistent pursuit after the
    // initial break. A lamp changing quadrant cannot flip that choice each scan.
    bool Guard(double now,double forward,bool fighter,bool spareFuel) {
        if (!Active(now) || !fighter || launch) {
            guarding=false;reassess=-1.;return false;
        }
        if (now>=reassess) {
            guarding=forward>(guarding?-.45:.1) || (spareFuel && now-since>=8.);
            reassess=now+8.;
        }
        return guarding;
    }
    bool Active(double now) const {return now<until;}
    void Update(double now,const WarningIndication* displayed,bool nearby,bool offAxis,bool reacted) {
        if (!displayed || displayed->state<RwrState::Lock) return;
        if (last<0. || now-last>6.001) {
            since=now;
            if (!Active(now)) {guarding=false;reassess=-1.;}
        }
        ObserveSector(now,*displayed,reacted);
        last=now;
        launch=displayed->state==RwrState::Launch;
        urgent=launch || nearby || displayed->range=="strong";
        const double delay=displayed->range=="weak"?8.:4.;
        if (reacted || urgent || offAxis || now-since>=delay-.001 || Active(now))
            until=std::max(until,now+(urgent?14.:10.));
    }
};

inline double WarningBearing(const RwrSetDisplay& panel,double heading,double az,double error) {
    constexpr double quarter=1.5707963267948966;
    const double b=panel.quadrant?heading+quarter*std::round((az-heading)/quarter):az+error;
    return std::remainder(b,4.*quarter);
}

inline double WarningPower(const em::EsmDef& receiver,const em::EmitterDef& emitter,double range) {
    const auto f=emitter.waveform.freq_hz;
    if (f<=0. || f<receiver.freq_min_hz || f>receiver.freq_max_hz) return -300.;
    const double eirp=emitter.peak_power_w*DbToLinear(emitter.antenna.gain_db-emitter.tx_loss_db);
    const double watts=em::OneWayReceivedPowerW(eirp,receiver.antenna_gain_db,f,std::max(1.,range),0.);
    return watts>0.?LinearToDb(watts):-300.;
}

inline WarningIndication ReadWarning(const RwrSetDisplay& panel,const std::string& emitter,
    const std::string& signal,RwrState state,double power,double az,double heading,double noise,double until) {
    WarningIndication w;
    w.emitter=emitter;w.power=power;w.until=until;
    w.state=state==RwrState::Launch && !panel.launch_indication?RwrState::Lock:state;
    w.label=panel.shows_name?signal:"Radar";
    if (panel.range_class) w.range=power>=panel.near_dbw?"strong":power>=panel.mid_dbw?"medium":"weak";
    w.bearing=WarningBearing(panel,heading,az,noise*panel.bearing_sigma_deg*.0174532925199433);
    return w;
}
} // namespace simcore::airwar
