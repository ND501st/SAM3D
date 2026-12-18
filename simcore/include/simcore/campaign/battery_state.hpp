// simcore/campaign/battery_state.hpp — the battery between its tasks (roadmap 15.1, first form; track O's O1,
// docs/campaign/12_ORDERS_MAPS_AND_THE_CAMPAIGN.md section 10).
//
// A campaign is one long battery mission with the enemy's air war on its clock (mission_session.hpp), saved at its seams
// and resumed there (campaign_save.hpp). What of the battery carries over a save: where each vehicle stood and whether
// the battery was set up, each launcher's missiles and the TZM's load, the vehicles struck out of action and the launchers
// merged in from a neighbour (roadmap 21.6), the technical battery's stocks, the task it held
// and whether it had reported ready on it, and the hour. A resumed session is the campaign's mission with this applied
// (ApplyBatteryState): a task it was ready on is held (ScenarioDef::task_held: nobody gives it again), a task not yet
// carried out is given again a minute into the session and the battery commander plans it from where the battery stands.
// The seams are the regiment's evening briefing and a task's start (MissionSession::TakeSeam).
// Not carried (left): a vehicle on a run of its own or broken down (it is back in the battery), a launcher's own regime
// inside the order's ceiling, the crews' records (their needs, 19.2, and O5's marks for them from his log, are carried).
#pragma once

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "simcore/battery.hpp"
#include "simcore/campaign/sortie_state.hpp"
#include "simcore/field_party.hpp"
#include "simcore/campaign/battery_task.hpp"
#include "simcore/campaign/grading.hpp"
#include "simcore/geo.hpp"
#include "simcore/campaign/crew_needs.hpp"
#include "simcore/scenario.hpp"

namespace simcore {
namespace campaign {

// Track O, O7: the regiment's memory of its redeployments, carried over a save (RegimentTasking::Memory and the session's
// relief): when each rule last acted, a loan under way (the temporary task, until when, the task held before it), a
// relief asked for; and in the session, the battery in line since when and a relief's stage (the reserve coming, or the
// battery resting until an hour). Campaign hours throughout.
struct RegimentMemory {
    bool present = false;
    std::map<std::string, double> last_h;  // by rule
    std::string temp_id;                   // "": no loan
    double temp_until_h = 0.0;
    bool has_before = false;
    BatteryTask before;
    bool relief_pending = false;
    double in_line_h = -1.0;               // < 0: not in line (rested, or not yet reported ready)
    std::string relief_stage;              // "", "coming" or "resting"
    std::string relief_rule, relief_unit, relief_from;
    double relief_rest_h = 0.0;
    BatteryTask relief_task;               // the march to rest
    double rest_until_h = -1.0;            // resting: until then (< 0: not at the rest place yet)
};

struct SavedVehicle {
    std::string id;
    Vec3 position;       // the session's frame
    int missiles = -1;   // a launcher's (< 0: not known, a full load)
    double stock = -1.0; // a TZM's missiles, a fuel truck's litres (< 0: not one)
    double fuel_l = -1.0; // a TZM's fuel for the launchers (< 0: not one, or not saved: a full load)
    bool destroyed = false;   // struck out of action (Battery::Strike, 21.6): it stays so
    std::string merged_from;  // a launcher merged in from this neighbour (21.6; "": the battery's own)
};

struct BatteryState {
    bool present = false;
    double campaign_h = 0.0;   // the air war's hour at the save
    double local_h = 0.0;      // the session's clock then (0-24)
    int day_of_year = 288;     // and its date (the sun's)
    Vec3 own;                  // the player's vehicle
    bool own_destroyed = false; // and struck out of action (the command post, in the post's session)
    bool deployed = true;      // every launcher not struck out of action set up where it stood
    std::vector<std::string> merged;  // the neighbours merged into the battery (21.6): their launchers are ours now
    std::vector<SavedVehicle> vehicles;
    int siding_tested = -1;    // the technical battery's stocks (< 0: the mission's own)
    int siding_untested = -1;
    bool has_task = false;
    BatteryTask task;
    bool task_ready = false;   // reported ready on it
    std::string at;            // the task's position the campaign has the battery at ("": where it started)
    double arrived_h = -1.0;   // the campaign hour it came there (< 0: not yet; 0: there from the war's start)
    std::vector<CrewGrade> crew_grades;  // O5: the battery commander's marks for his crews, as his log had them
    bool has_needs = false;              // 19.2: the crews' sleep and food as they stood (crew_needs.hpp)
    CrewNeeds needs;
    FieldSite post_field, osa_field;
    FieldRecord field_record;
    std::vector<Sortie> sorties;
    WatchRest post_sleep, osa_sleep;
    // O6: the place the regiment's command post stood at (its briefings there; "": the briefings' own place). A move it
    // was on is made again from there (the task held names where it goes).
    std::string regiment_cp;
    RegimentMemory regiment;  // O7
    // O7: the last rest place whose post relays by its line, and that post (ScenarioRunner::RelayPlaceHeld; "" none).
    std::string relay_place, relay_via;
    // The regiment's posts where its commander had them (campaign/regiment_posts.hpp; empty: sited afresh), each open at
    // its place (a move under way at the save: at the place it was going to), and where the battery commander had the post
    // in control (told on the regiment's net; "" not told).
    struct SavedPost {
        std::string post, anchor, name;
        double east_m = 0.0, north_m = 0.0;
        double since_h = 0.0;  // open there since (campaign hours)
        int moves = 0;
    };
    std::vector<SavedPost> posts;
    std::string believed_cp, believed_cp_name;
    double believed_cp_e_m = 0.0, believed_cp_n_m = 0.0;
};

// A task not carried out at the save is given again this far into the resumed session (as the bridges mission's order).
constexpr double kTaskGivenAgainS = 60.0;
// A save at a task's start keeps the ready-by the regiment gave (the task is given again a minute in): its time to ready
// is what was left of it then, never under this (a game value: time to hear the order and set off).
constexpr double kTaskSeamFloorS = 600.0;
// A vehicle an old save does not have stands this far east of its TZM (each next one as far again): game value, a few
// vehicle lengths, as the battery's vehicles stand apart in a park.
constexpr double kUnsavedBesideM = 60.0;

// The campaign's mission with the battery as it was saved.
inline void ApplyBatteryState(ScenarioDef& def, const BatteryState& s) {
    if (!s.present) return;
    def.clock.day_of_year = s.day_of_year;
    SetStartHour(def, s.local_h);
    def.unit_position = s.own;
    def.battery_deployed = s.deployed;
    // A vehicle the save does not have (a save from before it was in the battery: the ATZ, roadmap 17.4) joins the battery
    // where the battery stood, beside its TZM as saved (else beside the player's vehicle), with its full load; it is not
    // left at the scenario's start, kilometres off.
    Vec3 beside = s.own;
    for (const BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind != BatteryVehicleKind::Reload) continue;
        for (const SavedVehicle& sv : s.vehicles) {
            if (sv.id == v.id) beside = sv.position;
        }
    }
    int unsaved = 0;
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.own) {
            v.start = s.own;
            v.destroyed = s.own_destroyed;
            continue;
        }
        bool saved = false;
        for (const SavedVehicle& sv : s.vehicles) {
            if (sv.id != v.id) continue;
            saved = true;
            v.start = sv.position;
            v.destroyed = sv.destroyed;
            if (v.kind == BatteryVehicleKind::Launcher) v.missiles = sv.missiles;
            if ((v.kind == BatteryVehicleKind::Reload || v.kind == BatteryVehicleKind::Fuel) && sv.stock >= 0.0) v.stock = sv.stock;
            if (v.kind == BatteryVehicleKind::Reload && sv.fuel_l >= 0.0) v.fuel_l = sv.fuel_l;
        }
        if (!saved && !s.vehicles.empty()) {
            ++unsaved;
            v.start = Vec3{beside.x + kUnsavedBesideM * static_cast<double>(unsaved), beside.y, beside.z};
        }
    }
    // 21.6: the launchers merged in from a neighbour are the battery's again, as ScenarioRunner::MergeNeighbour made them
    // (the first launcher's kind, numbered as they were, no sector, a commander on the battery net at his own post), and
    // the neighbour has none left to merge.
    const BatteryVehicleDef* tmpl = nullptr;
    for (const BatteryVehicleDef& v : def.battery_vehicles) {
        if (tmpl == nullptr && v.kind == BatteryVehicleKind::Launcher) tmpl = &v;
    }
    std::vector<BatteryVehicleDef> merged;
    for (const SavedVehicle& sv : s.vehicles) {
        if (sv.merged_from.empty() || tmpl == nullptr) continue;
        bool had = false;
        for (const BatteryVehicleDef& v : def.battery_vehicles) had = had || v.id == sv.id;
        if (had) continue;
        BatteryVehicleDef d = *tmpl;
        d.own = false;
        d.id = d.callsign = sv.id;
        d.start = sv.position;
        d.missiles = sv.missiles;
        d.has_sector = false;
        d.destroyed = sv.destroyed;
        d.merged_from = sv.merged_from;
        merged.push_back(d);
    }
    for (const BatteryVehicleDef& d : merged) {
        def.battery_vehicles.push_back(d);
        if (def.battery_crews.empty()) continue;
        command::OrderVehicle c = def.battery_crews.front();
        c.vehicle = d.id;
        c.callsign = d.callsign;
        c.post = d.callsign + "_commander";
        c.commander = d.callsign + " commander";
        c.at = d.start;
        def.battery_crews.push_back(c);
    }
    for (ScenarioNeighbour& nb : def.neighbours) {
        for (const std::string& m : s.merged) {
            if (nb.id == m) nb.launchers = 0;
        }
    }
    if (s.siding_tested >= 0) def.siding_tested = s.siding_tested;
    if (s.siding_untested >= 0) def.siding_untested = s.siding_untested;
    def.has_task = s.has_task;
    def.task_held = s.has_task && s.task_ready;
    if (s.has_task) {
        def.task = s.task;
        def.task_given_s = s.task_ready ? 0.0 : kTaskGivenAgainS;
    }
}

}  // namespace campaign
}  // namespace simcore
