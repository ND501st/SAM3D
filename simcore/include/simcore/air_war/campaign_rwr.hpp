// Strategic receiver indications. Uses the tactical receiver and display data.
// Detection opportunities, alert reaction and unknown ground powers are game estimates.
#pragma once
#include "simcore/air_war/perception.hpp"
#include "simcore/em/data.hpp"
#include "simcore/em/detection.hpp"

namespace simcore::airwar {
struct WarningLibrary {
    std::map<std::string,em::EmitterDef> transmitters;
    std::map<std::string,em::ArmDef> arms;
    std::map<std::string,em::EsmDef> receivers;
    std::map<std::string,RwrSetDisplay> displays;

    bool Load(const std::string& dir,std::string* error) {
        PerceptionData picture;
        if (!LoadPerceptionData(dir,picture,error)) return false;
        for (const auto& panel:picture.rwr_sets) displays.emplace(panel.em_esm,panel);
        for (const char* file:{"nato_1985","pact_1985","fighter_radars_1985","osa_ak"}) {
            em::EmLibrary lib;
            auto loaded=em::LoadEmLibraryFile(dir+"/em/"+file+".json",lib);
            if (!loaded.ok) {if (error) *error=loaded.error;return false;}
            for (const auto& weapon:lib.arms) arms.emplace(weapon.id,weapon);
            for (const auto& sensor:lib.esm) receivers.emplace(sensor.id,sensor);
            for (const auto& radar:lib.radars) transmitters.emplace(radar.id,radar.emitter);
        }
        return true;
    }
};

// The two existing tactical waveforms are stand-ins for combined
// search/track vehicles. Do not assign either to long-wave surveillance sets.
inline std::string GroundSignal(const std::string& model,bool tracking) {
    // Microwave height-finder proxy only. P-14/P-18 surveillance
    // transmitters remain outside the fitted game seeker bands.
    if (model=="prv11") return "osa_ak_soc";
    if (model=="s75_radar" || model=="s125_radar") return tracking?"osa_ak_ssc":"";
    if (model=="osa_9a33" || model=="kub_radar" || model=="zsu_23_4" ||
        model=="son9_radar" || model=="son30_radar") return tracking?"osa_ak_ssc":"osa_ak_soc";
    return {};
}

struct WarningIndication {
    std::string emitter; // Only the objective recorder and display correlation use this key.
    std::string label,range;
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
