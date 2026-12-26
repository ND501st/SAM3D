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
        // Tactical envelopes are scenario estimates. Guidance sets need a cue.
        if (model=="osa_9a33") return {45000.,32000.,20000.,4000.,3.,4.,4.,450.,false};
        if (model=="kub_radar") return {75000.,55000.,30000.,6000.,3.,5.,6.,650.,false};
        if (model=="s75_radar") return {90000.,70000.,35000.,8000.,3.,5.,4.,320.,false};
        if (model=="s125_radar") return {65000.,45000.,28000.,5000.,3.,5.,4.,260.,false};
        if (model=="zsu_23_4") return {20000.,14000.,9000.,3000.,3.,3.,4.,210.,false};
        if (model=="son9_radar") return {50000.,36000.,16000.,5000.,3.,5.,6.,300.,false};
        if (model=="son30_radar") return {60000.,45000.,18000.,6000.,3.,5.,6.,300.,false};
        // Off-map fixtures keep the existing synthetic campaign envelopes.
        if (model=="tps43") return {185000.,185000.,60000.,8000.,3.,16.,10.,1000.,false};
        if (model=="hawk_search" || model=="hawk_director") return {32000.,32000.,18000.,4000.,3.,10.,6.,600.,false};
        if (model=="p14") return {600000.,370000.,70000.,12000.,1.,12.,20.,2200.,false};
        if (model=="p18") return {360000.,180000.,60000.,10000.,3.,6.,10.,1800.,false};
        // The two regiment posts use the scenario library's range and mast.
        // Other fields are game estimates, as for the company sets.
        if (model=="p19") return {250000.,160000.,70000.,6000.,3.,8.,6.,1500.,false};
        if (model=="p40") return {150000.,150000.,60000.,8000.,3.,10.,10.,1500.,false};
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
