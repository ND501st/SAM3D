// Persistent campaign pilot decisions. Only dated observations and orders
// enter this layer. Simulation time here is seconds. Scores are game tuning.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace simcore::airwar {
// Caller-relative bearings. Map x is east and y is north.
inline std::string ClockCall(double east,double north,double dx,double dy,double dz) {
    const auto horizontal=std::hypot(dx,dy);
    if (horizontal<1.) return dz>0.?"overhead":dz<0.?"below":"alongside";
    if (std::hypot(east,north)<1.e-6) return "bearing uncertain";
    const double angle=std::atan2(north*dx-east*dy,east*dx+north*dy);
    const int hour=(static_cast<int>(std::lround(angle*6./3.141592653589793))+12)%12;
    const double level=std::max(150.,.05*horizontal);
    return "my "+std::to_string(hour?hour:12)+" o'clock "+
        (dz>level?"high":dz< -level?"low":"level");
}

inline double DropExternalFuel(double& capacity,double& fuel,int count) {
    if (count<=0) return 0.;
    capacity*=1.-std::min(.30,.10*count);
    const double discarded=std::max(0.,fuel-capacity);
    fuel-=discarded;
    return discarded;
}

enum class PilotState { Mission, Cautious, Committed, CloseFight, Rejoin, Recover, Evasive, Searching, Defensive };
enum class PilotTask { Route, Investigate, Avoid, Screen, Assist, Support, Return, Break, Guard };
inline const char* PilotLabel(PilotState state) {
    switch (state) {
    case PilotState::Searching:return "Reacquiring";
    case PilotState::Cautious:return "Cautious";
    case PilotState::Committed:return "Committed";
    case PilotState::CloseFight:return "Close fight";
    case PilotState::Rejoin:return "Rejoining";
    case PilotState::Recover:return "Recovering";
    case PilotState::Evasive:return "Evasive";
    case PilotState::Defensive:return "Defensive";
    default:return "Mission";
    }
}
inline const char* TaskLabel(PilotTask task) {
    switch (task) {
    case PilotTask::Investigate:return "Investigate";
    case PilotTask::Avoid:return "Separate";
    case PilotTask::Screen:return "Screen";
    case PilotTask::Assist:return "Cover wingman";
    case PilotTask::Support:return "Support shot";
    case PilotTask::Return:return "Return";
    case PilotTask::Guard:return "Watch threat sector";
    case PilotTask::Break:return "Defensive break";
    default:return "Route";
    }
}
struct PilotBid {
    PilotTask task=PilotTask::Route;
    std::string subject;
    double score=0.;
    bool urgent=false;
    bool Same(const PilotBid& b) const {return task==b.task && subject==b.subject;}
};
// Require consecutive observations of the same challenger. The incumbent
// remains eligible during a short dropout, but never after evidence expires.
struct PilotChoice {
    PilotBid current,pending,alternative;
    int confirmations=0;
    void Choose(const std::vector<PilotBid>& bids,double margin) {
        PilotBid best,held;
        for (const auto& b:bids) {
            if (b.Same(current)) held=b;
            if (b.score>best.score || (b.score==best.score && b.Same(current))) best=b;
        }
        if (!held.subject.empty() && !held.Same(best) && (!best.urgent || held.urgent)) {
            if (best.score<held.score+margin) {best=held;confirmations=0;}
            else {
                confirmations=pending.Same(best)?confirmations+1:1;
                pending=best;
                if (confirmations<2) best=held;
            }
        } else confirmations=0;
        if (!current.Same(best)) confirmations=0;
        current=best;
        alternative={};
        for (const auto& b:bids) if (!current.Same(b) && b.score>alternative.score) alternative=b;
    }
};
// The controller only learns a status after a successful uplink. A missed
// release cannot reserve a pilot indefinitely. All times here are seconds.
struct PilotHandoff {
    std::string post;
    double expires=-1.,next=-1.;
    bool requested=false,searching=false;
    bool Busy(double t) const {return t<expires;}
    bool Due(double t,bool busy,bool search=false) {
        if (busy!=requested || search!=searching) {requested=busy;searching=search;next=t;}
        return t>=next && (busy || Busy(t));
    }
    void Sent(double t,const std::string& receiver,bool heard) {
        next=t+10.;
        if (!heard) return;
        post=receiver;
        expires=requested?t+90.:-1.;
        next=t+60.;
    }
};
// A supporting call can buy time to scan, never refresh a local observation.
// Timings are game estimates measured from the last independent fix.
inline bool SearchWindow(double age,bool supporting) {
    return age>=4. && age<(supporting?42.:30.);
}
struct PilotInput {
    double now=0.;
    bool alarm=false,returning=false,close=false,station=false,watch=false;
    std::string constraint;
    bool search=false,defensive=false,guard=false;
    std::vector<PilotBid> bids;
};
struct PilotIntent {
    PilotChoice attention,purpose;
    PilotState state=PilotState::Mission;
    PilotTask owner=PilotTask::Route;
    double since=-1.,variation=0.,handoff=-1.;
    std::string subject,reason;
    bool committed=false,rejoining=false,close=false;
    int weak=0;
    double Margin() const {return .15+variation;}
    bool Controls() const {return state==PilotState::Defensive || state==PilotState::Committed || state==PilotState::CloseFight || state==PilotState::Searching;}
    bool HoldsControl() const {return committed || state==PilotState::Evasive || state==PilotState::Defensive;}
    // Suspends one purpose. Repeated warnings do not stack old orders.
    // Re-evaluate the retained choice on clearance, including mission changes.
    bool Update(const PilotInput& in) {
        const auto previous=state;
        const auto before=owner;
        const auto old=subject;
        const bool first=since<0.;
        std::string why;
        if (in.returning) {
            purpose={};committed=false;rejoining=false;weak=0;close=false;
        }
        if (in.alarm) {
            state=PilotState::Evasive;owner=PilotTask::Break;
            subject=in.returning || !committed?std::string():purpose.current.subject;
            why=in.returning?"Warning during recovery":"Warning interrupts "+std::string(TaskLabel(committed?purpose.current.task:PilotTask::Route));
        } else if (in.returning) {
            state=PilotState::Recover;owner=PilotTask::Return;subject.clear();
            why=in.constraint;
        } else if (in.defensive) {
            state=PilotState::Defensive;owner=in.guard?PilotTask::Guard:PilotTask::Avoid;subject.clear();
            why=in.constraint;
        } else {
            const auto last=purpose.current;
            purpose.Choose(in.bids,Margin());
            // A missing bid is not a positive decision to leave the fight.
            // Keep the last subject only while a dated search is available.
            if (in.search && committed && last.task==PilotTask::Investigate &&
                purpose.current.subject.empty()) {
                purpose.current=last;purpose.current.urgent=false;purpose.current.score=0.;
                owner=PilotTask::Investigate;subject=last.subject;
                state=PilotState::Searching;close=false;weak=0;
                if (previous==state) return false;
                since=in.now;reason="Local contact lost · search last course · retain control";
                return true;
            }
            const auto& chosen=purpose.current;
            const bool valid=!chosen.subject.empty();
            // Switching attention within a continuing investigation is not
            // evidence that the pilot wants to resume routine navigation.
            const bool retain=valid && committed && (chosen.Same(last) ||
                (chosen.task==PilotTask::Investigate && last.task==PilotTask::Investigate));
            weak=retain && chosen.score<.35?weak+1:0;
            const bool was=committed;
            committed=valid && (chosen.urgent || (retain?weak<3:chosen.score>=.65+variation));
            if (committed) {
                rejoining=false;
                close=in.close && chosen.task==PilotTask::Investigate;
                state=close?PilotState::CloseFight:PilotState::Committed;
                owner=chosen.task;subject=chosen.subject;
                why=previous==PilotState::Searching?"Reacquired or task changed":
                    previous==PilotState::Evasive?"Resumed after warning":
                    close?"Close contact":retain?"Continuing assignment":
                    chosen.urgent?"Immediate obligation":was?"Priority changed":"Sufficient evidence";
            } else {
                if (was || previous==PilotState::Evasive || previous==PilotState::Defensive) {rejoining=true;handoff=in.now;}
                if (in.station) rejoining=false;
                close=false;
                owner=PilotTask::Route;
                subject=rejoining?std::string():valid?chosen.subject:attention.current.subject;
                state=rejoining?PilotState::Rejoin:(valid || in.watch)?PilotState::Cautious:PilotState::Mission;
                why=!in.constraint.empty()?in.constraint:previous==PilotState::Searching?"Search expired · request control":was?(valid?"Confidence fell":"Assignment expired"):
                    rejoining?"Resume current route":state==PilotState::Cautious?"Monitoring":"On assignment";
            }
        }
        if (!first && previous==state && owner==before && subject==old) return false;
        since=in.now;reason=why;
        return true;
    }
};
} // namespace simcore::airwar
