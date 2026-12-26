#pragma once
#include "simcore/air_war/state.hpp"

namespace simcore {
namespace airwar {

// Counts move only when a package is accepted or settled. An alert proposal,
// a rejected plan and the counterfactual planner each work on their own copy.
struct ArmInventory {
    struct Balance {
        int delivered=0,free=0,issued=0,fired=0,lost=0,returned=0;
        bool Balanced() const {
            return free>=0 && issued>=0 && delivered==free+issued+fired+lost;
        }
    };
    std::map<std::string,Balance> stock;
    std::vector<std::string> cycle;
    std::size_t cursor=0;
    double fraction=0.;
    bool Enabled() const {return !cycle.empty();}
    int Free() const {
        int n=0;
        for (const auto& item:stock) n+=item.second.free;
        return n;
    }
    static bool Permits(const AircraftType& plane,const AirWarData& d,const std::string& id) {
        if (!d.warning_library || plane.arms<=0) return false;
        const int year=d.theatre.year;
        const auto found=d.warning_library->arms.find(id);
        if (found==d.warning_library->arms.end() || year<found->second.available_from) return false;
        if (plane.arm_em_by_year.empty()) return id==plane.arm_em ||
            std::find(plane.arm_seeker_fits.begin(),plane.arm_seeker_fits.end(),id)!=plane.arm_seeker_fits.end();
        if (plane.ArmEm(year)==id) return true;
        return plane.arm_transition_year && year>=plane.arm_transition_year &&
            year<plane.arm_em_by_year.back().second && id==plane.arm_em_by_year.back().first;
    }
    void Deliver(double qty) {
        if (!Enabled()) return;
        fraction+=qty;
        while (fraction>=1.) {
            auto& row=stock[cycle[cursor++%cycle.size()]];
            ++row.free;++row.delivered;fraction-=1.;
        }
    }
    void Init(const AirWarData& d) {
        *this=ArmInventory{};
        if (!d.individual_arms) return;
        for (const auto& id:d.faction.logistics.arm_supply_cycle)
            for (const auto& plane:d.faction.aircraft) if (Permits(plane,d,id)) {
                cycle.push_back(id);break;
            }
        Deliver(d.faction.logistics.arm_stock);
    }
    // Prioritise the briefed channel. A second round can cover another
    // reported channel or hedge against uncertain identification. No
    // campaign site, truth position, or live emitter enters this pass.
    bool Reserve(Package& p,const AirWarData& d) {
        if (!Enabled() || !p.ArmsCarried()) return true;
        auto next=stock;
        for (auto& fl:p.flights) {
            if (!fl.arms) continue;
            const auto* type=d.faction.Aircraft(fl.aircraft);
            if (!type || !d.warning_library) return false;
            const auto& lib=*d.warning_library;
            const auto& receiver=type->RwrEm(d.theatre.year);
            const auto& preferred=fl.ArmFit(*type,d.theatre.year);
            fl.arm_load.assign(static_cast<std::size_t>(fl.count)+1,{});
            // Fill the first station of every member before distributing spares.
            int assigned=0;
            for (int i=0;i<type->arms;++i) for (int slot=1;slot<=fl.count;++slot) {
                if (assigned>=fl.arms) break;
                auto& rack=fl.arm_load[slot];
                const auto& report=i && !fl.arm_secondary.empty()?fl.arm_secondary:fl.arm_report;
                std::string pick;
                int best=-1;
                for (const auto& entry:next) {
                    const auto& id=entry.first;
                    if (entry.second.free<=0) continue;
                    const bool dated=!type->arm_em_by_year.empty();
                    // The period mixed load is Standard plus Shrike. Never
                    // infer a mixed HARM load or a new primary family from it.
                    const bool alternate=i && rack.front()=="agm78b_class_standard_arm" &&
                        std::find(type->arm_alternates.begin(),type->arm_alternates.end(),id)!=type->arm_alternates.end() &&
                        lib.arms.at(id).available_from<=d.theatre.year;
                    if (!alternate && (!Permits(*type,d,id) || (dated && i && rack.front()!=id))) continue;
                    int score=static_cast<int>(em::StringKey(fl.callsign+"/"+std::to_string(slot)+"/"+id)%7);
                    if (!report.empty() && lib.Compatible(receiver,id,report)) score+=80;
                    if (id==preferred) score+=!i || dated?18:3;
                    if (i && id!=rack.front()) score+=10;
                    if (alternate && (!fl.arm_secondary.empty() || em::StringKey(fl.callsign+"/"+std::to_string(slot))%2)) score+=17;
                    if (score>best) {best=score;pick=id;}
                }
                if (pick.empty()) {
                    if (!i) return false;
                    continue;
                }
                rack.push_back(pick);++assigned;
                --next[pick].free;++next[pick].issued;
            }
            fl.arms=assigned;
        }
        stock=std::move(next);
        return true;
    }
    void Recover(Package& p) {
        for (auto& fl:p.flights) {
            if (fl.arms_returned || fl.arm_load.empty()) continue;
            for (int slot=1;slot<=fl.count;++slot) {
                const bool down=fl.members.empty()?slot<=fl.lost:fl.members[slot-1]==2;
                for (int i=0;i<fl.AssignedArms(slot);++i) {
                    auto& row=stock[fl.arm_load[slot][i]];
                    --row.issued;
                    if (!fl.Aboard(slot,i)) ++row.fired;
                    else if (down) ++row.lost;
                    else {++row.free;++row.returned;}
                }
            }
            fl.arms_returned=true;
        }
    }
};

} // namespace airwar
} // namespace simcore
