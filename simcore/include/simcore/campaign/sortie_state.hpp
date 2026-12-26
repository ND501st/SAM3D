// Airframe identity survives a change of mission. Coordinates are session ENU metres.
// Fictional flight-line timings and movement are game values, not aircraft performance data.
#pragma once
#include <string>
#include "simcore/vec3.hpp"

namespace simcore::campaign {
enum class SortiePhase {
    Ready, TaxiOut, Takeoff, Climb, Hold, Form, Patrol, Intercept, Support,
    Return, Stack, Final, Emergency, Rollout, TaxiIn, Repair, Refuel, Rearm, Lift, Ferry, Descend, Unload, Lost
};
// Preserve the serialized phase numbers. Task and connection are independent of runway phase.
enum class AirOrder { Reserve, Patrol, Scramble, Support, Inspect, Tanker, Disperse };
enum class LinkStage { None, Transit, Orbit, Join, Contact, Breakaway };
// A support assignment accepted from rear services. The time allowance covers
// the fuel already charged on dispatch. Only additional flying incurs a second debit.
enum class RemoteLeg { None, Depart, Outbound, Recover };
struct SupportRoute {
    RemoteLeg leg = RemoteLeg::None;
    double prepaid_s = 0., review_s = 0.;
    Vec3 waypoint;
    bool bypass = false;
};
// All times are durations, so a resumed runner may start at a different epoch.
enum class CrewIntent { Proceed, Check, Evade, Wait, Commit, Observe, Withdraw, Vector, Defend };
struct RemoteCrew {
    CrewIntent intent = CrewIntent::Proceed;
    Vec3 hazard, aim;
    double memory_s = 0., wait_s = 0., confirm_s = 0., report_s = 0., work_s = 0.;
    bool called = false, released = false;
};
struct Sortie {
    RemoteCrew crew;
    SupportRoute route;
    double bank_rad = 0.;
    AirOrder order = AirOrder::Reserve;
    LinkStage link = LinkStage::None;
    int mate = -1, received_kg = 0, leg = 0;
    double link_s = 0., orbit_clear_s = 0., assigned_h = -1.;
    bool kit = false;
    Vec3 orbit;
    std::string reason;
    std::string base, field; // permanent tail prefix and current dispatch/recovery field
    int bay = 0;
    int fleet = -1; // immutable campaign roster index, independent of destination
    bool wing = false;
    bool rejected = false;
    int slot = 0, launches = 0;
    SortiePhase phase = SortiePhase::Ready;
    double elapsed = 0., fuel = 1., stores = 1., heading = 0.;
    Vec3 position, velocity, task, entry;
    std::string support_store;
    bool emergency = false;
    std::string Tail() const { return base + "-" + std::to_string(slot + 1); }
    std::string Flight() const { return Tail() + "/" + std::to_string(launches) + (leg ? "." + std::to_string(leg) : ""); }
};
}  // namespace simcore::campaign
