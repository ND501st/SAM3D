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
