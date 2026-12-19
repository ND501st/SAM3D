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
struct Sortie {
    std::string base, field; // permanent tail prefix and current dispatch/recovery field
    int bay = 0;
    int fleet = -1; // immutable campaign roster index, independent of destination
    bool wing = false;
    bool rejected = false;
    int slot = 0, launches = 0;
    SortiePhase phase = SortiePhase::Ready;
    double elapsed = 0., fuel = 1., stores = 1., heading = 0.;
    Vec3 position, velocity, task, entry;
    bool emergency = false;
    std::string Tail() const { return base + "-" + std::to_string(slot + 1); }
    std::string Flight() const { return Tail() + "/" + std::to_string(launches); }
};
}  // namespace simcore::campaign
