#pragma once
#include <string>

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
struct AirIdentity {
    AirLabel label=AirLabel::Unknown;
    double first=-1.,last=-1.,lastRadar=-1.,visualUntil=-1.,lastNotice=-1.;
    // Only observations of this individual track bridge an identification.
    // Re-reading a controller report or a predicted position cannot renew it.
    AirLabel retained=AirLabel::Unknown;
    double confirmedAt=-1.;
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
            retained=AirLabel::Unknown;visualUntil=-1.;returns=0;
        }
        last=now;
        if (radar && lastRadar!=now) {
            returns=now-lastRadar>12.?1:returns+1;lastRadar=now;
        }
        if (visual) {
            confirmedAt=now;
            visualFriend=friendly!=misread;
            visualUntil=now+20.;
        }
    }
    AirLabel Decide(const std::string& side,double now,bool peer,bool certified,
                    bool control,bool attacked,bool mixed) {
        const auto set=[&](AirLabel value,const char* why){basis=why;return label=value;};
        if (first<0. || now-last>18.) return set(AirLabel::Unknown,"Contact stale");
        if (mixed || now-confirmedAt>180.) retained=AirLabel::Unknown;
        if (reply) return set(AirLabel::Friendly,"Friendly recognition");
        if (now==confirmedAt && now<=visualUntil && !mixed)
            retained=visualFriend?AirLabel::Friendly:AirLabel::Hostile;
        if (now<=visualUntil && visualFriend) return set(AirLabel::Friendly,"Friendly visual assessment");
        if (attacked) return set(AirLabel::Hostile,"Self-defence · observed launch");
        if (now<=visualUntil) return set(AirLabel::Hostile,"Visual identification");
        if (retained!=AirLabel::Unknown && now>confirmedAt && now-last<=4.01)
            return set(retained,"Continuous track · prior identification");
        const bool stable=returns>=3 && now-lastRadar<=4.;
        const bool western=side=="nato";
        const bool controlled=side=="ours" || side=="warsaw_pact";
        if (stable && (control || certified || (western && peer))) {
            if (mixed) return set(AirLabel::Bandit,"Conflicting traffic · require visual ID");
            if (western || (controlled && control)) {
                if (control && now==last) {retained=AirLabel::Hostile;confirmedAt=now;}
                return set(AirLabel::Hostile,control?"Controller correlation":certified?
                    "Identified flight report":"Independent flight correlation");
            }
            return set(AirLabel::Bandit,controlled?"Awaiting controller or visual ID":"Visual ID required");
        }
        if (certified) return set(AirLabel::Bandit,"Reported identity · verify local track");
        if (stable || control || peer) return set(AirLabel::Suspect,"Insufficient corroboration");
        return set(AirLabel::Bogey,"Unidentified return");
    }
};
} // namespace simcore::airwar
