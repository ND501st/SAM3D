// Defensive bursts from ground formations, separate from air defence sites.
// Mount groups, envelopes, ammunition shares and chances are game estimates.
#pragma once
#include "simcore/ground_war/hull.hpp"
#include "simcore/command/sector_board.hpp"

namespace simcore::groundwar {
struct VehicleFire {
    enum class Mount { None, MachineGun, Heavy, Cannon };
    enum class Effect { None, Harass, Repel, Down };
    Mount mount=Mount::None;
    Effect effect=Effect::None;
    std::string shooter,type;
    Vec3 from{};
    const char* Weapon() const {
        return mount==Mount::Cannon?"autocannon":mount==Mount::Heavy?"heavy machine gun":"mounted machine gun";
    }
    const char* Result() const {
        return effect==Effect::Down?"Aircraft lost":effect==Effect::Repel?"Pass broken off":"Harassing fire";
    }
    static Mount Fit(const std::string& type) {
        if (type=="bmp2" || type=="m2" || type=="m3" || type=="marder") return Mount::Cannon;
        if (type=="t72" || type=="t64" || type=="t55" || type=="btr60" || type=="btr70" ||
            type=="m1" || type=="m60a3" || type=="m113" || type=="technical") return Mount::Heavy;
        if (type=="bmp1" || type=="leopard1" || type=="leopard2" || type=="sk105" ||
            type=="saurer_4k4f") return Mount::MachineGun;
        return Mount::None;
    }
    static double Quality(const Hull& v,double range_m,double visibility,double h) {
        if (v.holding<0 || !v.Operational() || v.ammo<3. || h<v.aa_ready_h ||
            command::VisualLook(range_m,true,visibility)!=command::VisualLevel::Identified) return 0.;
        const auto fit=Fit(v.type);
        if (fit==Mount::None) return 0.;
        const double reach=fit==Mount::Cannon?2700.:fit==Mount::Heavy?1800.:1050.;
        if (range_m>reach) return 0.;
        return (1.-.7*range_m/reach)*(v.state==HullState::Ready?1.:.6)*(v.moving?.7:1.)*
               (fit==Mount::Cannon?1.:fit==Mount::Heavy?.65:.4)*visibility;
    }
    static Effect Resolve(double quality,bool rotary,double draw) {
        if (quality<=0.) return Effect::None;
        if (draw<quality*(rotary?.085:.045)) return Effect::Down;
        if (draw<quality*(rotary?.46:.34)) return Effect::Repel;
        return Effect::Harass;
    }
};
} // namespace simcore::groundwar
