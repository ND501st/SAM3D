// Strategic surveillance game profiles. Sources and interpolation limits in docs/campaign/20_RADAR.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace simcore::airwar {
struct WarningRadar {
    double limit,reference,low,high,area,mast,period,error;
    bool height;
    static WarningRadar Type(std::string_view model) {
        if (model=="p14") return {600000.,370000.,70000.,12000.,1.,12.,20.,2200.,false};
        if (model=="p18") return {360000.,180000.,60000.,10000.,3.,6.,10.,1800.,false};
        if (model=="p15") return {160000.,150000.,65000.,6000.,3.,6.,6.,1500.,false};
        if (model=="prv11") return {230000.,230000.,60000.,10000.,3.,8.,6.,1000.,true};
        return {};
    }
    double Reach(double agl,double rcs) const {
        if (!period || agl<=0. || rcs<=0.) return 0.;
        const double base=agl<500.?low*std::sqrt(agl/500.):
            low+(reference-low)*std::clamp((agl-500.)/(high-500.),0.,1.);
        return std::min(limit,base*std::pow(rcs/area,.25));
    }
    double Probability(double distance,double agl,double rcs,double loss) const {
        const double reach=Reach(agl,rcs);
        if (distance>=limit || !reach || (height && (agl>34000. || agl<distance*.0087 || agl>distance*.5))) return 0.;
        const double x=distance/reach;
        return std::clamp(.99/(1.+std::pow(x,8.))-loss,0.,1.);
    }
    bool Crossed(double time,double dt,double bearing,double phase) const {
        if (!period) return false;
        const double turn=time/period+phase-bearing/6.283185307179586;
        return std::floor(turn)>std::floor(turn-dt/period);
    }
};
} // namespace simcore::airwar
