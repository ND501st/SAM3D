#pragma once
#include "simcore/aircraft.hpp"
#include "simcore/air_war/air_profile.hpp"
#include "simcore/air_war/data.hpp"

namespace simcore::airwar {
// Campaign dogfights use the same bank, energy and roll integration as a live aircraft.
// Own-fleet entries lack the visiting roster's flight block. These are game estimates.
struct CombatMotion {
    simcore::Aircraft plane;
    bool active=false;
    void Configure(const std::string& id,const AircraftType* type) {
        const auto fit=[&](double turn,double sustained,double g,double roll,double top,double accel,double climb,bool rotor=false) {
            plane.type=rotor?"Air+Rotorcraft":"Air+FixedWing";
            plane.max_turn_rate_rad_s=DegToRad(turn);
            plane.sustained_turn_rate_rad_s=DegToRad(sustained);
            plane.max_load_g=g;plane.roll_rate_rad_s=DegToRad(roll);
            plane.max_speed_mps=top;plane.accel_mps2=accel;plane.max_climb_mps=climb;
        };
        if (type) fit(type->max_turn_deg_s,type->sustained_turn_deg_s,type->max_load_g,type->roll_rate_deg_s,
                      type->max_mps,type->accel_mps2,type->climb_mps,type->helicopter);
        else if (id=="mig21mf") fit(20,11,8,150,560,7,145);
        else if (id=="mig21bis") fit(21,12,8.5,160,580,8,175);
        else if (id=="mig23ml") fit(19,13,8.5,135,630,9,190);
        else if (id=="su22m3") fit(14,8,7,95,470,5,105);
        else if (id=="l39") fit(16,10,7,105,245,3,22);
        else if (id=="an26") fit(6,4,2.5,28,150,1.8,8);
        else if (id=="an2") fit(9,6,3,40,72,1.2,4);
        else if (id=="mi2") fit(16,10,2,55,58,2,5,true);
        else if (id=="mi8") fit(12,8,2,40,70,2,7,true);
        else if (id=="mi24d") fit(15,9,2.5,55,90,3,11,true);
        else fit(10,6,4,65,320,4,45);
    }
    Vec3 Fly(Vec3 at,Vec3 nose,Vec3 goal,double seconds,double speed,bool defensive,const AirProfile* profile=nullptr,double initial=0.) {
        auto& p=plane;
        p.position=at;
        if (!active) {
            const double entry=initial>0.?initial:speed;
            p.velocity=nose.Normalized()*entry;
            p.airspeed_mps=std::min(entry,p.max_speed_mps>0.?p.max_speed_mps:entry);
            p.attitude_set=false;
            active=true;
        }
        const double top=p.max_speed_mps>0.?p.max_speed_mps:speed;
        const auto delta=goal-at;
        const bool turn=Dot(nose.Normalized(),delta.Normalized())<.65;
        p.speed_mps=std::min(top,speed*(defensive?1.32:turn?.88:1.25));
        const double oldAccel=p.accel_mps2,oldClimb=p.max_climb_mps;
        if (profile) {
            p.speed_mps=std::min(profile->ceiling,speed*(defensive?1.6:turn?.91:1.47));
            p.accel_mps2=profile->accel;p.max_climb_mps=profile->climb;
        }
        p.demand.active=true;p.demand.point=goal;
        const int n=std::max(1,static_cast<int>(std::ceil(seconds*5.)));
        for (int i=0;i<n;++i) StepAircraft(p,seconds/n);
        p.accel_mps2=oldAccel;p.max_climb_mps=oldClimb;
        p.position.z=std::max(50.,p.position.z);
        return p.position;
    }
};

// Posture uses the game's forward reach, independent of seeker category.
// A long tail-chase maximum alone does not give an all-aspect engagement.
inline bool ExtendedReach(const AamDef& weapon) {
    return weapon.max_head_m>=15000. || (weapon.max_head_m<=0. && weapon.max_rear_m>=20000.);
}

enum class ApproachChoice { Direct, Offset, Support };
inline ApproachChoice ChooseApproach(bool spentReach,bool warning,bool wing,double closing,double skill,double draw) {
    // A poor aspect estimate is not evidence of surprise. Never query the other pilot.
    if (spentReach && draw<(.38+.22*skill+(warning?.2:0.))) return ApproachChoice::Support;
    if (!warning && closing<.45 && draw<(wing?.56:.22)+.28*skill) return ApproachChoice::Offset;
    return ApproachChoice::Direct;
}
inline Vec3 ApproachVector(ApproachChoice choice,Vec3 line,int side) {
    if (choice==ApproachChoice::Direct) return line;
    const auto lateral=Vec3{-line.y,line.x,0.}*static_cast<double>(side);
    if (choice==ApproachChoice::Support) return lateral-line*.35;
    return line+lateral*.65;
}
} // namespace simcore::airwar
