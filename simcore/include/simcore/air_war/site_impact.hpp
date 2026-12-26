// Shared by the campaign resolver and played raids. A site fix belongs to
// intelligence. The actual formation is consulted for effects only.
#pragma once
#include "simcore/air_war/attack_pass.hpp"
#include "simcore/air_war/planner.hpp"
#include "simcore/air_war/state.hpp"

namespace simcore {
namespace airwar {

struct SiteAim {
    Vec3 point{};
    std::string part{};
};

inline SiteAim AssignSiteAim(const AirWarData& d,const std::vector<ObjectState>& sites,
                             const Flight& flight,const std::string& objective,int member) {
    const auto& key=flight.aim_key.empty()?objective:flight.aim_key;
    const int j=d.theatre.IndexOf(key);
    if (j>=0 && static_cast<std::size_t>(j)<sites.size()) {
        const auto& roster=sites[static_cast<std::size_t>(j)].equipment;
        const auto slot=roster.StrikeSlot(member);
        if (slot!=FireUnit::none) return {roster.Place(flight.aim_pos,slot),roster.parts[slot].id};
    }
    return {flight.aim_pos,{}};
}

// Same circular distribution used by WeaponKill for section-based sites.
inline Vec3 SiteFall(const Vec3& aim,double cep,Rng& rng) {
    const double sd=std::max(.1,cep)/std::sqrt(2.*std::log(2.));
    return aim+Vec3{rng.Normal()*sd,rng.Normal()*sd,0.};
}

// The same game footprint is used for a campaign impact and a played one.
// A pass covers an elongated patch aligned with its path. One pod is one
// salvo. The displayed round count is never another damage multiplier.
struct SurfacePattern {
    const WeaponDef& weapon;
    const TuningTable& tune;
    Vec3 direction{};
    bool pass=false, under_fire=false, night_eye=false;

    double Radius(TargetClass cls) const { return WeaponFootprint(weapon,cls,tune); }
    double Separation(const Vec3& origin,const Vec3& point) const {
        const auto delta=point-origin;
        double d2=delta.x*delta.x+delta.y*delta.y;
        const double length=direction.HorizontalLength();
        if (length>.01 && (weapon.kind=="gun" || weapon.kind=="rockets")) {
            const double lateral=(direction.x*delta.y-direction.y*delta.x)/length;
            d2+=lateral*lateral*(weapon.kind=="gun"?8.:1.25);
        }
        return std::sqrt(d2);
    }
    double ChanceAt(TargetClass cls,double distance,bool moving=false) const {
        const auto radius=Radius(cls);
        if (radius<=0. || distance>radius) return 0.;
        const double base=pass && weapon.pass.present ?
            GunPassEffect(weapon.pass,cls,moving,under_fire,night_eye,tune).kill :
            weapon.effect[static_cast<int>(cls)];
        // Preserve zero and certain effects. The adjustment has zero average
        // over a uniformly sampled footprint. The gradient is a game choice.
        const double ratio=distance/radius;
        return base+.5*std::min(base,1.-base)*(1.-2.*ratio*ratio);
    }
    static TargetClass ClassOf(const FireEquipment& item) {
        if (item.role=="support" || item.role=="reload" || item.role=="tow" || item.role=="liaison" ||
            item.role=="workshop" || item.role=="spares" || item.role=="fuel") return TargetClass::Soft;
        if (item.model=="zsu_23_4" || item.model=="strela1_9p31") return TargetClass::Armour;
        return TargetClass::Light;
    }
};

// Convert the existing scenario's hit probability into dispersion for one
// terminal point. Accuracy, fuze reliability and target damage are separate.
inline double CruiseDispersion(const WeaponDef& store,double accuracy) {
    return store.footprint_m*std::sqrt(std::log(.5)/std::log(1.-std::clamp(accuracy,.001,.999999)));
}

// Reliability belongs to the store. Each exposed item gets its own effect
// roll, including trucks. Loss of a critical set must not stop the burst.
template<class Chance>
inline std::vector<std::string> SiteBurst(FireUnit& roster,const Vec3& centre,const Vec3& impact,
                                           double radius,double effect,Chance&& chance,const SurfacePattern* pattern=nullptr) {
    std::vector<std::string> losses;
    if (!roster.Detailed()) return losses;
    for (std::size_t k=0;k<roster.parts.size();++k) {
        auto& item=roster.parts[k];
        if (item.disabled) continue;
        const auto cls=SurfacePattern::ClassOf(item);
        const auto point=roster.Place(centre,k);
        const auto reach=pattern?pattern->Radius(cls):radius;
        const auto distance=pattern?pattern->Separation(impact,point):Dist2d(point,impact);
        if (distance>reach) continue;
        const double probability=effect*(pattern?pattern->ChanceAt(cls,distance):1.);
        if (!chance(Clamp01(probability))) continue;
        item.DisableFor(SiteRepair::Blast(distance,reach));
        losses.push_back(item.id);
    }
    return losses;
}

} // namespace airwar
} // namespace simcore
