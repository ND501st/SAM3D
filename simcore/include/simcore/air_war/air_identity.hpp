#pragma once
#include <string>
#include <algorithm>
#include <cmath>

namespace simcore::airwar {
// Fictional campaign rules. Seconds on the observation clock. Affiliation
// enters the simulated recognition channel only, never the release policy.
enum class AirLabel { Unknown, Bogey, Suspect, Bandit, Hostile, Friendly };
inline const char* AirLabelText(AirLabel label) {
    switch(label) {
    case AirLabel::Bogey:return "Bogey";
    case AirLabel::Suspect:return "Suspect";
    case AirLabel::Bandit:return "Bandit";
    case AirLabel::Hostile:return "Hostile";
    case AirLabel::Friendly:return "Friendly";
    default:return "Unknown";
    }
}
// Gameplay estimates, in seconds. A silhouette can be visible before
// affiliation can be judged. Keep a single difficulty draw across glimpses.
inline double AirLight(double hour,double dawn,double dusk) {
    // One-hour transition centred on the scenario light boundaries.
    const double day=std::clamp(std::min(hour-dawn,dusk-hour)+.5,0.,1.);
    return .17+.83*day;
}
struct VisualRecognition {
    double last=-1.,difficulty=0.,evidence=0.;
    bool Look(double now,double range,double reach,double skill,double broadside,
              bool focused,bool forward,bool distracted,double draw) {
        if (reach<=0. || range>reach || now<=last) return false;
        if (last<0. || now-last>18.01) {difficulty=draw;evidence=0.;}
        const double dt=last<0.?0.:now-last;
        evidence*=std::exp(-dt/14.);
        last=now;
        const double fraction=range/reach;
        const double quality=(.70+.45*skill)*(.84+.32*broadside)*
            (focused?1.16:1.)*(forward?1.:.78)*(distracted?.78:1.);
        const double detail=std::clamp((.85-fraction)/.52,0.,1.)*quality;
        evidence=std::min(1.,evidence+.32*detail);
        return fraction<.83 && detail*(.88+evidence)>.40+.73*difficulty;
    }
};

// Consecutive observations of one local contact. Approach and an aligned
// lock are suspicion, never a positive ID on their own.
struct AirBehaviour {
    double last=-1.,first=-1.,closing=-1.,lock=-1.;
    int fixes=0;
    bool threat=false;
    void Observe(double now,bool approach,bool warning) {
        if (last>=now) return;
        if (last<0. || now-last>10.01) { *this={};first=now; }
        last=now;++fixes;
        if (!approach) closing=-1.;
        else if (closing<0.) closing=now;
        if (!warning) lock=-1.;
        else if (lock<0.) lock=now;
        threat=closing>=0. && now-closing>=5.99 && lock>=0. && now-lock>=3.99;
    }
    bool Established() const {return fixes>=3 && last-first>=3.99;}
};

// Limit active pursuit of an unresponsive contact. Keep scanning, and
// allow a new declaration, close threat or warning to override the hold.
struct IdentificationWatch {
    double start=-1.,last=-1.,until=-1.;
    bool Monitor(double now,bool following,bool resolved,bool danger) {
        if (resolved || danger) { *this={};return false; }
        if (until>now) return true;
        if (following) {
            if (start<0. || now-last>18.01) start=now;
            last=now;
            if (now-start>=89.99) { until=now+60.;start=-1.;return true; }
        }
        return false;
    }
};
struct AirIdentity {
    AirLabel label=AirLabel::Unknown;
    double first=-1.,last=-1.,lastRadar=-1.,visualUntil=-1.,lastNotice=-1.;
    // Only observations of this individual track bridge an identification.
    // Re-reading a controller report or a predicted position cannot renew it.
    AirLabel retained=AirLabel::Unknown;
    double confirmedAt=-1.,visualAt=-1.,lastEvidence=-1.;
    AirLabel coast=AirLabel::Unknown;
    double coastAt=-1.;
    // An interrupted association is a hint until the new fixes agree.
    void BreakTrack() {
        retained=coast=AirLabel::Unknown;
        visualUntil=visualAt=confirmedAt=coastAt=lastRadar=-1.;
        returns=0;
    }
    int returns=0;
    bool reply=false,misread=false,visualFriend=false;
    const char* basis="Unresolved";
    // One recognition draw per encounter, not per frame.
    void Observe(double now,bool radar,bool visual,bool friendly,bool confused,double skill,
                 double replyRoll,double errorRoll) {
        if (first<0. || now-last>30.) {
            *this={};first=now;
            reply=friendly && replyRoll> (confused?.12:.025);
            misread=errorRoll<(confused?.045:.004)*(1.3-skill);
        }
        if (last>=0. && now-last>10.0001) {
            const auto prior=retained;
            const auto stamp=confirmedAt;
            BreakTrack();
            if (now-last<=18.01 && now-stamp<=180.) {coast=prior;coastAt=stamp;}
        }
        last=now;
        if (radar && lastRadar!=now) {
            returns=now-lastRadar>12.?1:returns+1;lastRadar=now;
        }
        if (visual) {
            confirmedAt=visualAt=now;
            coast=AirLabel::Unknown;
            visualFriend=friendly!=misread;
            visualUntil=now+20.;
        }
    }
    AirLabel Decide(const std::string& side,double now,bool peer,bool certified,
                    bool control,bool attacked,bool mixed,bool declared=false,bool checking=false,
                    bool established=false,bool threatening=false,double observed=-1.,const char* channel=nullptr,
                    const char* territory=nullptr,const char* hold=nullptr) {
        const auto set=[&](AirLabel value,const char* why){basis=why;return label=value;};
        if (first<0. || now-last>18.) return set(AirLabel::Unknown,"Contact stale");
        if (mixed || now-confirmedAt>180.) retained=AirLabel::Unknown;
        if (mixed || now-coastAt>180.) coast=AirLabel::Unknown;
        if (!mixed && established && now==last && coast!=AirLabel::Unknown) {
            retained=coast;confirmedAt=coastAt;coast=AirLabel::Unknown;
        }
        if (reply) return set(AirLabel::Friendly,"Friendly recognition");
        if (hold) return set(AirLabel::Bogey,hold);
        if (now==visualAt && now<=visualUntil && !mixed)
            retained=visualFriend?AirLabel::Friendly:AirLabel::Hostile;
        if (now<=visualUntil && visualFriend) return set(AirLabel::Friendly,"Friendly visual assessment");
        if (retained==AirLabel::Friendly) return set(AirLabel::Friendly,"Continuous track · prior friendly");
        if (attacked && !mixed) {
            if (now==last && observed>=0. && observed>lastEvidence) {
                confirmedAt=lastEvidence=observed;retained=AirLabel::Hostile;coast=AirLabel::Unknown;
            }
            return set(AirLabel::Hostile,"Self-defence · observed launch");
        }
        if (now<=visualUntil) return set(AirLabel::Hostile,"Visual identification");
        if (retained!=AirLabel::Unknown && now>confirmedAt && now-last<=4.01)
            return set(retained,"Continuous track · prior identification");
        if (territory && !mixed && now==last && coast!=AirLabel::Friendly)
            return set(AirLabel::Hostile,territory);
        const bool stable=returns>=3 && now-lastRadar<=4.01;
        const bool correlated=stable || (established && (certified || control || threatening));
        const bool western=side=="nato";
        const bool controlled=side=="ours" || side=="warsaw_pact";
        if (controlled && (declared || checking) && last==now) {
            if (mixed) return set(AirLabel::Bandit,"Conflicting traffic · require visual ID");
            if (declared) return set(AirLabel::Hostile,"GCI declaration · local track correlated");
            if (!control || !correlated) return set(AirLabel::Bandit,"GCI declaration · reacquiring local track");
        }
        if (correlated && (control || certified || (western && peer))) {
            if (mixed) return set(AirLabel::Bandit,"Conflicting traffic · require visual ID");
            if (western || (controlled && (control || (certified && threatening)))) {
                const double stamp=observed>=0.?observed:now;
                if (now==last && stamp>lastEvidence && (control || certified)) {
                    retained=AirLabel::Hostile;confirmedAt=lastEvidence=stamp;
                    coast=AirLabel::Unknown;
                }
                return set(AirLabel::Hostile,control?(channel?channel:"Controller correlation"):
                    threatening && certified?"Identified flight report and threatening approach":
                    certified?"Identified flight report":"Independent flight correlation");
            }
            return set(AirLabel::Bandit,controlled?"Awaiting controller or visual ID":"Visual ID required");
        }
        if (threatening) return set(AirLabel::Suspect,"Closing under lock · seek corroboration");
        if (coast!=AirLabel::Unknown) return set(AirLabel::Bogey,"Rechecking previous identification");
        if (certified) return set(AirLabel::Bandit,"Reported identity · verify local track");
        if (control) return set(AirLabel::Suspect,"Controller report · need stable local track");
        if (stable || peer) return set(AirLabel::Suspect,controlled?
            "No hostile declaration or visual ID":western?"Need independent identification":"Visual ID required");
        return set(AirLabel::Bogey,"Unidentified return");
    }
};
} // namespace simcore::airwar
