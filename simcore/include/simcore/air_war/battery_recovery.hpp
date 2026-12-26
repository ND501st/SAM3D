// Campaign rules for damaged NPC sites. Historical scope and deliberately
// estimated game rules are described in docs/campaign/40_BATTERY_RECOVERY.md.
#pragma once
#include "simcore/air_war/defence_watch.hpp"

namespace simcore::airwar {

struct BatteryDuty {
    std::string title,detail;
    void Note(const std::string& text) {
        if (!detail.empty()) detail+=" · ";
        detail+=text;
    }
    static bool Reserve(const FireUnit& eq,const FireEquipment& part) {
        if (part.disabled || part.vacant) return false;
        if (part.role=="height") return eq.WrittenOff("search");
        if (part.role=="launcher") return eq.WrittenOff("guidance") || eq.WrittenOff("power");
        if (part.role=="reload") return eq.WrittenOff("guidance") || eq.WrittenOff("launcher") ||
            eq.WrittenOff("telar") || eq.WrittenOff("power");
        if (part.role=="search") return eq.WrittenOff("power");
        if (part.role=="power") return eq.WrittenOff("search") &&
            (!eq.Count("guidance") || eq.WrittenOff("guidance"));
        return false;
    }
    static BatteryDuty Assess(const ObjectState& st) {
        const auto& eq=st.equipment;
        BatteryDuty plan;
        if (!eq.Detailed()) return plan;
        const bool damaged=eq.Working()<static_cast<int>(eq.parts.size());
        const bool waiting=std::any_of(eq.parts.begin(),eq.parts.end(),[](const auto& p) {
            return p.disabled && !p.vacant && p.repair.grade!=RepairGrade::Heavy;
        });
        const bool empty=st.missiles>=0 && eq.CanFire() && eq.Available(st.missiles)==0;
        const bool blind=eq.Count("search") && !eq.CanSearch();
        const bool heightLost=eq.Count("height") && !eq.Count("height",true);
        const bool armed=eq.Count("launcher") || eq.Count("gun") || eq.Count("telar");
        if (st.overrun) {plan.title="Site overrun";return plan;}
        if (!damaged && !empty && eq.generator_fed && st.function>.05) return plan;
        if (st.assessed_function<=.05) plan.title="Site unavailable";
        else if (eq.LocalGuns()) plan.title="Local gun sights";
        else if (!eq.generator_fed) plan.title="Awaiting diesel";
        else if (!eq.Powered()) plan.title=eq.WrittenOff("power")?"Power section lost":"Awaiting generator repair";
        else if (eq.CanSearch() && eq.SearchDetachment()) plan.title="Detached search post";
        else if (eq.CanSearch() && heightLost) plan.title="Two-dimensional watch";
        else if (eq.CanSearch() && armed && !eq.CanFire()) plan.title="Search during repairs";
        else if (eq.RadarCompany() && blind) plan.title="Search section offline";
        else if (eq.RadarCompany()) plan.title="Reduced warning post";
        else if (!eq.CanFire() && eq.Emitter()!=FireUnit::none) plan.title="Observation only";
        else if (!eq.CanFire()) plan.title=waiting?"Awaiting repair":"Recovery only";
        else if (empty) plan.title="Awaiting ammunition";
        else if (!eq.Linked()) plan.title="Local control";
        else if (blind) plan.title="External cue required";
        else if (!eq.Supplied("reload")) plan.title="Loaded weapons only";
        else if (!eq.CanMove()) plan.title="Static duty";
        else plan.title="Reduced battery";
        if (eq.CanSearch() && (heightLost || eq.SearchDetachment()))
            plan.Note("Report horizontal plots only");
        if (eq.CanSearch() && armed && !eq.CanFire()) plan.Note("Weapons unavailable");
        if (!eq.Linked()) plan.Note("Local sensors only, reporting link down");
        if (!eq.Supplied("reload")) plan.Note("Reload team required");
        if (!eq.Supplied("workshop") || !eq.Supplied("spares")) plan.Note("Request field kits");
        if (!eq.CanMove()) plan.Note("Await transport");
        else if (eq.MarchFactor()>1.) plan.Note("Extra transport time");
        if (empty) plan.Note("Request ammunition");
        if (waiting) plan.Note("Retain repairable equipment");
        int reserve=0;
        for (const auto& p:eq.parts) if (Reserve(eq,p)) ++reserve;
        if (reserve) plan.Note(std::to_string(reserve)+" in local reserve");
        if (plan.detail.empty()) plan.Note("Continue with serviceable equipment");
        return plan;
    }
    static void Park(ObjectState& st) {
        auto& eq=st.equipment;
        for (std::size_t k=0;k<eq.parts.size();++k) {
            auto& p=eq.parts[k];
            if (p.disabled) continue;
            if (!Reserve(eq,p)) {p.reserve=false;continue;}
            if (p.reserve) continue;
            p.park=eq.Place(st.pos,k);
            p.reserve=true;
        }
    }
    static bool Spare(const FireUnit& eq,const FireEquipment& p) {
        if (p.disabled || p.vacant) return false;
        if (p.reserve) return true;
        // An intact unit can lend redundant services but keeps its last one.
        if (p.role=="power" || p.role=="reload" || p.role=="support" || p.role=="tow") {
            const int keep=p.role=="tow"?std::max(1,eq.Count("gun",true)):1;
            return eq.Count(p.role,true)>keep;
        }
        return false;
    }
    static bool Needs(const FireUnit& eq,const FireEquipment& p) {
        if (!p.disabled || p.vacant || p.repair.grade!=RepairGrade::Heavy) return false;
        if (p.role=="launcher") return !eq.WrittenOff("guidance") && !eq.WrittenOff("power");
        if (p.role=="height") return eq.CanSearch();
        if (p.role=="search") return !eq.WrittenOff("power");
        if (p.role=="power") return (eq.Count("search") && !eq.WrittenOff("search")) ||
            (eq.Count("guidance") && !eq.WrittenOff("guidance"));
        if (p.role=="reload") return !eq.WrittenOff("power") && !eq.WrittenOff("guidance") && !eq.WrittenOff("launcher") && !eq.WrittenOff("telar");
        return p.role=="tow" || p.role=="support";
    }
    static bool Match(const FireUnit& origin,const FireEquipment& donor,const FireUnit& destination,
                      const FireEquipment& broken) {
        return donor.model==broken.model && donor.role==broken.role && donor.capacity==broken.capacity &&
               Spare(origin,donor) && Needs(destination,broken);
    }
};

// A slot and its vehicle are different things. The slot stays at the donor,
// without an ID, a second missile load or a repair job. A wreck at the
// destination remains in the loss history under its original ID.
struct EquipmentMove {
    std::size_t from=0,to=0,source=0,destination=0;
    std::string request;
    std::string depot_item; // empty for a vehicle released by a serving unit
    FireEquipment cargo;
    UnitMove road;
    DefenceWatch::Delivery release,accept;
    enum Stage { Ordered, Moving, Returning, Parked, Delivered, Captured };
    Stage stage=Ordered;
    int stranded_rounds=0;
    double sampled_h=-1.;
    bool Active() const {return stage==Ordered || stage==Moving || stage==Returning;}
    static void Update(ObjectState& st) {
        if (st.overrun) return;
        st.function=st.assessed_function*st.equipment.Capacity();
        if (st.function>.05) st.wrecked_h=-1.;
    }
    void Depart(ObjectState& st) {
        auto& p=st.equipment.parts[source];
        cargo=p;
        cargo.reserve=false;
        if (st.missiles>=0) st.missiles-=p.loaded;
        p.id.clear();p.capacity=p.loaded=p.fired=0;p.reserve=false;p.vacant=true;
        p.DisableFor(RepairGrade::Heavy);
        stage=Moving;
        Update(st);
    }
    void Install(ObjectState& st,bool home) {
        auto& p=st.equipment.parts[home?source:destination];
        stranded_rounds=p.loaded;
        if (st.missiles>=0) st.missiles+=cargo.loaded-stranded_rounds;
        p=cargo;
        stage=Delivered;
        Update(st);
        BatteryDuty::Park(st);
    }
};
} // namespace simcore::airwar
