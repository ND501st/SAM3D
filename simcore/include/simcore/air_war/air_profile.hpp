#pragma once
#include <algorithm>
#include <cmath>

namespace simcore::airwar {
// Campaign estimates relative to each model's published game flight block.
// The simulation has no wind. Altitude here is geometric height in metres.
struct AirProfile {
    double ceiling,accel,flow,climb;
    static AirProfile At(double top,double thrust,double climbRate,double altitude,double fuel,
                         double stores,bool rotor=false) {
        const double rho=std::exp(-std::clamp(altitude,0.,18000.)/8800.);
        const double load=.16*std::clamp(fuel,0.,1.)+.24*std::clamp(stores,0.,1.);
        const bool jet=!rotor && top>330.;
        const double lapse=std::pow(rho,jet?.32:.52);
        const double altitudeGain=jet?std::min(1.,.77+.34*(1.-rho)):.8+.2*rho;
        return {top*altitudeGain/(1.+load),std::max(.6,thrust*lapse/(1.+2.*load)),
            (.70+.30*rho+.04/std::max(.12,rho))*(1.+.68*load),
            std::max(2.,climbRate*lapse/(1.+1.7*load))};
    }
    double Pace(double current,double desired,double seconds) const {
        const double target=std::min(ceiling,desired);
        return current<=0.?target:std::clamp(target,current-seconds*std::max(4.,accel*1.6),current+seconds*accel);
    }
};
} // namespace simcore::airwar
