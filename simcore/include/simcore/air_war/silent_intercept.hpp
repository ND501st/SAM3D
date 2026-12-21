// Campaign pilot emission choices. Time in campaign hours. These are game
// estimates, not switch ranges or drill timings from aircraft manuals.
#pragma once
#include "simcore/command/sector_board.hpp"

namespace simcore::airwar {
struct InterceptCue {
    command::SectorReport report;
    bool linked=false,airborne=false;
    std::string Track() const {
        // The flight remains the same when successive sweeps resolve different members.
        return report.subject.substr(0,report.subject.find("/member/"));
    }
    bool Fresh(double h) const {
        const double age=(h-report.observed)*3600.;
        return !report.subject.empty() && !report.controller.empty() && !report.friendly &&
            age>=-1.e-5 && age<=60.0001 && report.sigma>0. && report.sigma<=3500.;
    }
};
struct InterceptChoice {
    double skill=.5,visibility=1.,search_m=0.,discipline=.5;
    bool passive=false,eligible=false,alarm=false,local=false,guiding=false,allow_handoff=true;
};
struct SilentIntercept {
    bool holding=false,listen_only=false;
    double retry=-1.,last_trial=-1.;
    std::string subject,post;
    // The coarse flight scans look back between command ticks. Sample the
    // transmitter at the time of the scan, even across a change of state.
    std::vector<std::pair<double,bool>> history;
    void Record(double h,bool off) {
        while (history.size()>1 && (h-history[1].first)*3600.>32.) history.erase(history.begin());
        if (history.empty() || history.back().second!=off) history.emplace_back(h,off);
    }
    bool OffAt(double h,bool fallback) const {
        for (auto it=history.rbegin();it!=history.rend();++it)
            if (it->first<=h+1.e-10) return it->second;
        return history.empty() && fallback;
    }
    const char* Update(double h,const Vec3& here,const InterceptCue& cue,const InterceptChoice& x,
                       double draw,double voice_draw) {
        const auto& r=cue.report;
        const char* reason=nullptr;
        if (x.guiding) reason="Missile guidance";
        else if (x.alarm) reason="Threat warning";
        else if (x.local) reason="Local contact";
        else if (!x.eligible) reason="Task changed";
        else if (!cue.Fresh(h)) reason="Controller picture stale";
        else if (x.search_m<=0.) reason="No search set";
        else if (holding && (cue.Track()!=subject || (!x.allow_handoff && post!=r.controller)))
            reason="Controller reassigned";
        const double age=std::max(0.,(h-r.observed)*3600.);
        const auto estimate=r.pos+r.estimated_velocity*(age*r.confidence);
        const auto line=estimate-here;
        const double range=line.HorizontalLength();
        const bool crossing=r.confidence>.45 && r.estimated_velocity.HorizontalLength()>30. &&
            std::abs(Dot(line.Normalized(),r.estimated_velocity.Normalized()))<.55;
        const double uncertainty=r.sigma+age*(1.-r.confidence)*145.;
        const double acquire=std::clamp(x.search_m*.68,12000.,50000.)+
            uncertainty+(x.passive?0.:4500.*(1.-x.visibility));
        if (!reason && range<=acquire) reason="Begin local search";
        if (!reason && uncertainty>range*.28) reason="Position uncertain";
        if (reason) {
            if (!holding) return nullptr;
            holding=false;listen_only=false;retry=h+60./3600.;
            return reason;
        }
        if (holding) {
            // A new desk can continue the same assignment without a new tactic roll.
            post=r.controller;
            return nullptr;
        }
        if (h<retry || r.observed<=last_trial || range<acquire+5000.) return nullptr;
        last_trial=r.observed;
        const auto chance=std::clamp(.10+.22*x.skill+.18*r.confidence+.12*x.discipline+
            (cue.linked?.22:cue.airborne?.12:0.)+(crossing?.10:0.)+
            (x.passive?.07:-.16*(1.-x.visibility))-.20*age/60.,.04,.92);
        if (draw>=chance) {retry=h+60./3600.;return nullptr;}
        holding=true;subject=cue.Track();post=r.controller;
        listen_only=cue.linked || voice_draw<x.discipline;
        return cue.linked?"Command link":cue.airborne?"AWACS":"Ground control";
    }
};
} // namespace simcore::airwar
