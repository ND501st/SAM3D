// Pannonian remote crews. The mission gives authority, the pilot's picture
// and delivered orders give evidence. No target identities or world lookup here.
// Times, distances and skill spread are fictional game tuning for the 1985 roster.
#pragma once
#include "simcore/air_war/perception.hpp"
#include "simcore/campaign/sortie_state.hpp"

namespace simcore::campaign {
enum class CrewRole { Transport, Utility, Lift, Liaison, Scout, Trainer, Strike, Gunship, Interceptor, Ferry };

struct CrewBrief {
    CrewRole role = CrewRole::Ferry;
    double patience_s = 0., check_s = 0., warning_m = 0., skill = 0.;
    bool strike = false;
};

inline CrewBrief BriefCrew(const std::string& type, const std::string& unit, bool transfer,
                           bool interceptor, bool rebels, int number, unsigned seed) {
    // Draw once per identity, independent of frame count or save boundaries.
    const unsigned key=static_cast<unsigned>(number)*2654435761u ^ static_cast<unsigned>(seed);
    const double skill=.45+.45*double((key^(key>>16))%101)/100.;
    using R=CrewRole;
    if (transfer) return {R::Ferry,0.,0.,26000.,skill};
    if (interceptor) return {R::Interceptor,0.,0.,0.,skill};
    if (type=="an26") return {R::Transport,120.,0.,34000.,skill};
    if (type=="an2") return {R::Utility,40.,0.,38000.,skill};
    if (type=="mi8") return {R::Lift,70.,0.,27000.,skill};
    if (type=="mi2") return {R::Liaison,30.,12.,32000.,skill};
    if (unit=="recce_squadron") return {R::Scout,65.,9.,27000.,skill};
    if (type=="mi24d") return {R::Gunship,105.,5.,16000.,skill,true};
    if (type=="su22m3") return {R::Strike,70.,4.,21000.,skill,true};
    if (type=="l39") return {R::Trainer,35.,7.,31000.,skill,rebels && number<12};
    return {R::Ferry,0.,0.,32000.,skill};
}

struct RemotePicture {
    bool warning=false, immediate=false, clearance=false, visible=false, emergency=false;
    Vec3 hazard, aim;
};

// A sighting is evidence of danger, never permission to shoot. In particular,
// neither an unknown aircraft nor a friendly launch identifies an enemy.
inline bool CrewWarning(const std::vector<airwar::Sighting>& sightings, double now, Vec3 at, Vec3& hazard) {
    double newest=-1.;
    for (const auto& p : sightings) {
        if (p.time_s>now || now-p.time_s>4. || p.time_s<=newest) continue;
        const bool alarm=p.by==airwar::SightBy::Rwr &&
            (p.rwr==airwar::RwrState::Lock || p.rwr==airwar::RwrState::Launch);
        const bool visual=p.by==airwar::SightBy::Eye && p.confidence>=.55 &&
            (p.kind==airwar::SightKind::Tracer || p.kind==airwar::SightKind::Burst ||
             p.kind==airwar::SightKind::Trail) && (p.believed_enu-at).Length()<2400.;
        if (!alarm && !visual) continue;
        hazard=alarm ? at+Vec3{std::sin(p.bearing_rad),std::cos(p.bearing_rad),0.}*5000. : p.believed_enu;
        newest=p.time_s;
    }
    return newest>=0.;
}

inline CrewIntent CrewDecision(RemoteCrew& c, const CrewBrief& b, const RemotePicture& p,
                               bool outbound, bool nearby, double dt) {
    using I=CrewIntent;
    c.memory_s=std::max(0.,c.memory_s-dt);
    c.report_s=std::max(0.,c.report_s-dt);
    if (p.emergency || (outbound && c.released && b.role!=CrewRole::Interceptor)) return c.intent=I::Withdraw;
    if (p.immediate) {
        c.memory_s=6.+(1.-b.skill)*9.;
        c.hazard=p.hazard;
        c.confirm_s=0.;
    }
    if (c.memory_s>0.) {
        c.wait_s+=dt;
        if (outbound && c.wait_s>b.patience_s+15.) return c.intent=I::Withdraw;
        return c.intent=I::Evade;
    }
    if (!outbound || b.role==CrewRole::Interceptor) return c.intent=I::Proceed;
    if (b.role==CrewRole::Trainer && !b.strike) return c.intent=I::Withdraw;
    if (p.warning) {
        c.hazard=p.hazard;
        c.confirm_s=0.;
        c.wait_s+=dt;
        return c.intent=c.wait_s>=b.patience_s ? I::Withdraw : I::Wait;
    }
    if (b.strike) {
        if (!p.clearance) {
            c.confirm_s=0.;
            if (!nearby) return c.intent=I::Proceed;
            c.wait_s+=dt;
            return c.intent=c.wait_s>=b.patience_s ? I::Withdraw : I::Check;
        }
        if ((p.aim-c.aim).HorizontalLength()>500.) c.confirm_s=0.;
        c.aim=p.aim;
        c.confirm_s+=dt;
        if (c.confirm_s<b.check_s+(1.-b.skill)*4.) return c.intent=I::Check;
        if (nearby && !p.visible) {
            c.wait_s+=dt;
            return c.intent=c.wait_s>=b.patience_s ? I::Withdraw : I::Check;
        }
        return c.intent=I::Commit;
    }
    if (nearby && (b.role==CrewRole::Scout || b.role==CrewRole::Liaison)) {
        if (!p.visible) {
            c.wait_s+=dt;
            return c.intent=c.wait_s>=b.patience_s ? I::Withdraw : I::Check;
        }
        c.work_s+=dt;
        return c.intent=c.work_s>=b.check_s ? I::Withdraw : I::Observe;
    }
    return c.intent=I::Proceed;
}
} // namespace simcore::campaign
