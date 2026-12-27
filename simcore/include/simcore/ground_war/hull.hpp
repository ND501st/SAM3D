// A hull keeps its identity across strategic, local and review representations.
// Amounts without physical stock units are percentages. Timing and spacing
// below are gameplay estimates.
#pragma once
#include <string>
#include <vector>
#include "simcore/ground_war/units.hpp"
#include "simcore/air_war/freight_def.hpp"

namespace simcore::groundwar {
enum class HullState { Ready, Damaged, Disabled, Workshop, Lost };
// Interior points of the current ground hour, in time order. The usual
// straight leg needs no allocation. Stops and hits discard the outgoing leg.
struct HullBend {
    Vec3 at{};
    double fraction=0.;
};
enum class Shelter { Exposed, Woods, Town, Marsh, Water };
enum class PocketAction { None, FallingBack, Gathering, Holding, Surrendered };
struct Hull {
    std::string id, owner, regiment, type, cause, attacker;
    std::size_t formation=0;
    int holding=-1, slot=0, reg=-1;
    Vec3 pos{}, facing{1.,0.,0.};
    Vec3 leg_end{};  // destination at the next ground tick, in theatre ENU
    std::vector<HullBend> bends;
    double travel_m=0., road_m=0.;
    Shelter shelter=Shelter::Exposed;
    bool blocked=false, bridge=false, assembled=false;
    HullState state=HullState::Ready;
    double changed=0., fuel=100., ammo=100.;
    double aa_ready_h=0., ground_ready_h=0.;
    bool enemy=false, moving=false, direct=false;
    PocketAction pocket=PocketAction::None;
    Vec3 rally_point{};
    int isolated_h=0; // no friendly route out until the line changes
    bool abandoned=false, joining=false;
    bool Operational() const {return state==HullState::Ready || state==HullState::Damaged;}
    const char* Status() const {
        if (state==HullState::Lost) return "Destroyed";
        if (abandoned) return "Abandoned";
        if (Operational()) {
            if (pocket==PocketAction::FallingBack) return "Breaking contact";
            if (pocket==PocketAction::Gathering) return "Consolidating";
            if (pocket==PocketAction::Holding) return "Pocket defence";
        }
        if (isolated_h && Operational()) return "Cut off";
        switch (state) {
        case HullState::Lost:return "Destroyed";
        case HullState::Workshop:return "Repair";
        case HullState::Disabled:return "Immobilised";
        case HullState::Damaged:return "Damaged";
        default:return moving?"March":"Deployed";
        }
    }
};
} // namespace simcore::groundwar
