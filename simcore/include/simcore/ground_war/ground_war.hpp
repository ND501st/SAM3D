// simcore/ground_war/ground_war.hpp — the ground war's clock, its line and its commanders (track F, F3.3 and F3.4;
// docs/fronts/03_GROUND_WAR.md sections 2, 3.3, 4, 5, 8 and 12, docs/fronts/README.md "Efficiency").
//
// GroundWar holds both sides' formations at U0 (the enemy's divisions, brigades and regiments its plan names, ours by the
// deployment against this adversary), each with its equipment by type summed over its tree, the enemy plan's axes (and,
// for the rebels, one raid axis per line group), and a commander for every formation and every headquarters above them
// (commanders.hpp). AirCampaign steps it with the campaign's hour (StepTo, after the hour's air results and before the
// next plan reads the line); it moves the line of contact's stations (airwar::LineOfContact::SetStationOffset) from its
// axes' penetrations, so the air war's distances to the front, the air front's bands and their readers follow the line.
//
// What is stepped and what is not:
//   * an event queue keyed by (hour, sequence) (a binary heap on a vector sized at Build) holds what happens at a set
//     hour: an offensive's start, a river crossed, the day's end, and the commanders' decisions and the orders that
//     follow them (an echelon or a counterattack arriving, a covering force ordered back a line, a unit re-formed, a raid
//     ending at dawn); a quiet hour costs a look at its top;
//   * each hour, only the axes attacking or counterattacked are resolved, one F3.2 ResolveSector each: both sides'
//     power from their formations' strength and cohesion, the defender's posture (the security zone's covering share in
//     delay, then the main defensive zone prepared; an attacker hit in the flank by our counterattack in a meeting
//     engagement, or NATO's covering force screening in delay), the ground, the night, the weather and a river line;
//     losses, cohesion and the advance applied;
//   * everything else is closed form: a formation out of the fight takes its rest rate (FM 101-10-1's "inactive" in
//     contact, "reserve" out of it) and regains cohesion over the hours since it was last touched, when it is next touched;
//   * an axis's ground and rivers are sampled along its route once, at Build (CountryMap lookups never run per hour);
//   * no allocation in the hourly step once built: the vectors are sized at Build, the log's and queue's capacity reserved.
// Two phases an hour (every axis's power read, then every loss applied by formation in a fixed order), so the order the
// axes are resolved in changes nothing; every draw is a fork keyed by (sector, day), the formation or (commander,
// decision).
//
// Who decides (F3.4, docs/fronts/03_GROUND_WAR.md section 5): commanders, each at his decision time (FM 100-2-1's
// reaction and planning times) or woken by an event (a breakthrough, a request from below, his unit crossing an
// effectiveness line or a breakpoint, an axis halted). The enemy's top (the Pact's army, NATO's corps, the neutral's
// division) commits its second echelon and reserve to the axis that moves (the Pact) or to their own (NATO, the neutral),
// stops an axis that has stalled with no echelon coming, resumes one our counterattack has stopped when the ratio is back
// at its attack ratio, and permits its ineffective units' withdrawal. Our security zone holds each line until the
// division orders the covering force back; the main defensive zone holds; our army commander answers a request to
// withdraw (behind the next, a relief marched in, or refused) and counterattacks a penetration into the main zone with
// his second echelon and reserve when his force over the penetration's reaches his counterattack ratio, back to the
// border at most. A unit retreats as a unit (ordered, or NATO's decided at its breakpoint) or disperses (under its line
// with no order while in contact, cohesion gone, or the rebels); re-forms smaller behind. The rebels raid by night where
// we are thin. Every decision goes into the log (the campaign's journal, kind "ground", hidden).
//
// The commanders' picture (F3.5, picture.hpp, docs/fronts/03_GROUND_WAR.md section 9): every read a commander makes of
// the war's strengths, depths and paces goes through the Seen* accessors below, which read his side's picture: its own
// units from their reports (late by the reporting delay), the other side's with an age and an error, updated only when a
// report arrives (events in the queue). A formation's own commander knows his own unit's state (OwnFraction). The enemy's
// picture also says where its own ground front is collapsing (EnemyCrisis: the air front's crisis, air_front.hpp).
//
// Levels and the march (F3.6, docs/fronts/03_GROUND_WAR.md sections 3.3 and 7): in the player's battery's sector and
// the sectors either side (GroundEnv::player_sector) a formation goes up to U1 at once, its regiments (or brigades,
// battalions where the order of battle has them) actors with their own stations, posture, cohesion and commander (a
// regiment's reaction time, 1-3 h); it goes down to U0 6 h after it is out of need, keeping its strength, posture and
// place. Its strength and power stay the sum of its regiments' (each holds a share of the formation's), so U1 is the same
// war at a finer grain: the formation's losses are shared out by where each regiment stands (the one the axis meets
// takes more, the covering regiment takes the security zone's), each regiment's cohesion follows its own losses, a
// regiment under its lines reports and asks, and its formation's commander relieves it with a fresher regiment of his
// second echelon, which marches on the roads within the sector. Marches (an echelon committed, a relief, a
// counterattack, a regiment's relief) ask the route service between anchors (the formation's place, the axis's route's
// place near the fight; a regiment's nearest town or landmark) once per order, cached by the two anchors and the
// overlay's version (bridges down in the air war cut the crossings they stand on); the time is the route's at the
// column's speed by day or night with its halts. Where an anchor, the road net or a way is missing: F3.4's straight line
// x the road factor at the day's speed.
//
// The air war follows the units (F3.7, docs/fronts/03_GROUND_WAR.md section 6): every theatre troops object whose owner in
// our order of battle is one of our formations or under it is tied to that formation (to its regiment where it has one
// over the object's owner). The campaign reads a tied object's working share from its unit's strength over the unit's
// establishment at the war's start (TroopsFunction), its place from its unit's (TroopsPlace: its home, moved with an order's
// march, never nearer the line of contact than its unit keeps), and hands back the enemy's strikes on it (AirStrike: the
// damage times the object's share of its unit and troops.strike_loss_share off the unit's strength, cohesion.air_attack_loss
// off its cohesion), the strength a march column brings it (Reinforce) and its stocks as the unit's supply (SetSupply). The
// enemy's air picture of our formations is its picture's entries for their tied objects. NATO's corps draws its fire
// support coordination line by sector (Fscl) at the war's start, each day's end and when an axis starts, halts or resumes.
#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "simcore/air_war/data.hpp"
#include "simcore/air_war/front_line.hpp"
#include "simcore/air_war/intel.hpp"
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/types.hpp"
#include "simcore/country_map.hpp"
#include "simcore/ground_war/combat.hpp"
#include "simcore/ground_war/commanders.hpp"
#include "simcore/ground_war/ground_data.hpp"
#include "simcore/ground_war/picture.hpp"
#include "simcore/ground_war/units.hpp"
#include "simcore/ground_war/hull.hpp"
#include "simcore/ground_war/vehicle_fire.hpp"
#include "simcore/ground_war/field_state.hpp"
#include "simcore/ground_war/march_terrain.hpp"
#include "simcore/nav/anchors.hpp"
#include "simcore/nav/routes.hpp"

namespace simcore {
namespace groundwar {

// ------------------------------------------------------------------------------------------------------------ the data

// What a campaign's ground war is built from: the tables, the enemy's forces and plan, our defence (loaded once a
// campaign, shared by its copies).
struct GroundWarData {
    std::string faction;
    GroundTables tables;
    GroundForceDef enemy;
    GroundDefenceDef ours;
};

// The ground files exist for a faction (a faction without data/air_war/ground_<faction>.json keeps its front static).
inline bool HasGroundData(const std::string& data_dir, const std::string& faction) {
    return std::ifstream(data_dir + "/air_war/ground_" + faction + ".json").good();
}

inline bool LoadGroundWarData(const std::string& data_dir, const std::string& faction, GroundWarData& out, std::string* error = nullptr) {
    out.faction = faction;
    if (!LoadGroundTables(data_dir, out.tables, error) || !LoadGroundForce(data_dir, faction, out.enemy, error) ||
        !LoadGroundDefence(data_dir, out.ours, error)) {
        return false;
    }
    if (out.ours.For(faction) == nullptr) {
        if (error != nullptr) *error = "campaign/ground_defence.json: no deployment against '" + faction + "'";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------- the state

// One equipment type a formation holds (only the types the weights count), its count kept as a real number.
struct Holding {
    std::size_t weight = 0;  // index into GroundTables::weights
    double count = 0.0;
    bool tank = false;
    double repair = 0.0;  // tanks of this type lost and in repair, returned over the days (F3.4)
};

// What a formation is doing for its commander's orders.
enum class Task : std::uint8_t { None, Echelon, Counter, Relief };

// A formation at U0: the actor, with its equipment summed over its tree (F3.2's GroundUnit for its strength and state).
struct Formation {
    GroundUnit unit;
    std::string name;
    std::string kind;        // the order of battle's: division, brigade, regiment...
    bool spent = false;      // out of the fight: withdrawn to re-form, or dispersed (unit.state says which)
    int cmdr = -1;           // its commander (GroundWar::Commanders())
    // The enemy's: its axis now (-1 none), the plan's axis for it, and whether it is an echelon not yet committed.
    int axis = -1;
    int plan_axis = -1;
    bool second = false;
    int raid_axis = -1;      // a rebel line group's raid axis
    // Ours: its role and run of sectors (-1 off the line) and along the line; thin when wider than its doctrine's frontage.
    DeployRole role = DeployRole::Reserve;
    int first_sector = -1;
    int last_sector = -1;
    bool thin = false;
    bool free = false;       // ours: free for the army commander to send (a reserve, or re-formed)
    bool front = false;      // ours (F8.1): the national command's reserve, free only for the front's commander to send
    // Breakpoints (NATO and the small forces): cumulative losses at which an attack stops and a defence breaks.
    double attack_stop = 1.0;
    double defence_break = 1.0;
    bool attack_stopped = false;
    // Its commander's dealings over its strength (commanders.hpp DecideUnit).
    bool reported = false;   // under the degraded line, reported
    bool asked = false;      // has asked to withdraw
    double asked_h = -1.0;
    bool refused = false;    // the senior refused (journaled once)
    bool held_noted = false; // an echelon held back (journaled once)
    std::uint8_t crossed = 0;  // the lines it has crossed (bits: degraded, ask, attack stop, defence break)
    double last_fought_h = -1.0;
    Task task = Task::None;
    int task_axis = -1;
    int relief_for = -1;     // a relief: the formation it relieves
    Vec3 pos;                // order anchor used to time a march, distinct from the moving body
    double arrival_h = 0.;
    int approach = 0;  // ordered shoulder, -1 lower stations, +1 higher
    enum class Flank { Hold, Probe, Press, Secure };
    Flank flank=Flank::Hold;
    double flank_due_h=0., flank_observed_h=-1.;
    nav::Overlay observed;  // cuts encountered by this formation on the march
    double base_establishment = 0.0;  // its war establishment before any re-forming
    int withdrawals = 0;
    int dispersals = 0;
    std::vector<Holding> holdings;
    double personnel = 0.0;
    // The closed form: the rest rate's action and the hour it was last applied to.
    LossAction rest = LossAction::Reserve;
    double settled_h = 0.0;
    // Tank losses by FM 101-10-1 table 7-7 (ours, while delaying or defending): the commitment, from when, on what.
    int commitment = -1;          // a TankCommitment, -1 none
    double commit_h = 0.0;
    double tanks_at_commit = 0.0;
    int zone = -1;                // 0 the security zone, 1 the main defensive zone, -1 not engaged
    double tanks_lost = 0.0;
    double tanks_reparable = 0.0;  // of those lost, the table's reparable share
    double tanks_returned = 0.0;   // of those, back from repair
    double contact_from_h = -1.0;  // ours: when it was first engaged (its days in contact)
    // Levels (F3.6): its level, since when it has been out of need at U1, its regiments (contiguous in Regiments()).
    UnitLevel level = UnitLevel::U0;
    double out_of_need_h = -1.0;
    int first_regiment = -1;
    int regiment_count = 0;
    int ups = 0;
    // The map's anchor it stands at (its deployment's or garrison's place, then the axis's it marched to): routes are asked
    // between anchors (F3.6). "" none.
    std::string anchor;
    Vec3 anchor_pos;
    bool arrived = false;    // ours: marched to an axis on an order (a counterattack, a relief); its place is `pos` (F3.7)
    // Ours: the enemy's air attacks on it since its staff's last return, counted for the next (F3.8): how many and the share
    // of its establishment they cost (the truth; the return carries the staff's count).
    int air_hits = 0;
    double air_lost = 0.0;
    // F8.2: its command post or artillery hit, as its staff learned it: judged against the doctrine's 3/4 line until then
    // (-1 never); the hits its staff learned of, by CommandHitKind (a tally the bench reads too).
    double hit_until_h = -1.0;
    int hits[3] = {0, 0, 0};
    // F6.1's tally (fronts_bench --history; the truth, nothing in the simulation reads it): what it lost, T-55 equivalents,
    // by cause (fighting while attacking or defending, the enemy's air, stragglers when dispersed, the rest rate out of the
    // fight), and its hours in the fight.
    double lost_attack = 0.0;
    double lost_defence = 0.0;
    double lost_air = 0.0;
    double lost_straggle = 0.0;
    double lost_rest = 0.0;
    double fought_h = 0.0;

    double Tanks() const {
        double n = 0.0;
        for (const Holding& h : holdings) n += h.tank ? h.count : 0.0;
        return n;
    }
    bool InSector(int s) const { return first_sector >= 0 && s >= first_sector && s <= last_sector; }
};

struct RiverOnAxis {
    double depth_m = 0.0;  // where the axis's route crosses it, beyond the base line
    std::string river;
    int bridge_object = -1;  // the air war's bridge there (theatre object index), or -1
    bool road_bridge = false;  // the map has a road crossing there (intact unless an air war object says otherwise)
};

// Counterattacked: our counterattack is in progress on it (we attack, the enemy defends).
enum class AxisStatus : std::uint8_t { Waiting, Attacking, Halted, Counterattacked };
// Ordered: the senior stopped it (stalled with no echelon coming); Breakpoint: its attackers stopped on their own;
// Counterattacked: held where our counterattack left it, until the senior resumes it.
enum class HaltReason : std::uint8_t { None, Objective, Spent, Stalled, Breakpoint, Counterattacked };

inline const char* HaltReasonName(HaltReason r) {
    switch (r) {
        case HaltReason::None: return "none";
        case HaltReason::Objective: return "objective";
        case HaltReason::Spent: return "spent";
        case HaltReason::Stalled: return "stalled";
        case HaltReason::Breakpoint: return "breakpoint";
        case HaltReason::Counterattacked: return "counterattacked";
    }
    return "?";
}

// A place of an axis's route (its plan's), an anchor the route service is asked to (F3.6), and its depth.
struct AxisAnchor {
    std::string id;
    Vec3 pos;
    double depth_m = 0.0;
};

struct Axis {
    std::string id;
    std::string name;
    int sector = -1;
    bool raid = false;         // a rebel raid axis: attacks for a night, then back to the line
    double along_m = 0.0;      // the penetration's middle along the base line (its border crossing's projection)
    double objective_m = 0.0;  // how deep its objective is (or the plan's political depth)
    double follow_on_m = 0.;   // next planned objective, available only after a breakthrough
    double vacant_h = -1.;     // last holder gone, independent of the unit's subsequent refit
    double pursuit_m = 0.;     // this hour's open-ground allowance, also for trailing wings
    double depth_m = 0.0;      // how far it has pushed the line in
    double half_width_m = 4000.0;
    double taper_m = 12500.0;
    // Depth held on each wing, in order of increasing station. The existing tip
    // remains the limit set by orders, crossings and the objective.
    double wing_m[2] = {};
    double pressure[2] = {};
    bool shaped = false;
    AxisStatus status = AxisStatus::Waiting;
    HaltReason halted = HaltReason::None;
    double start_h = 0.0;
    double last_advance_h = 0.0;
    double pace_km_day = 0.0;  // its advance averaged over about a day (tables' pace_window_h)
    int incoming = 0;          // echelons marching to it
    std::vector<int> first;    // formation indices: its attackers (the plan's first echelon and those committed since)
    std::vector<int> second;   // the plan's second echelon for it, not yet committed
    std::vector<int> defenders;  // ours on the line in its sector (first echelon, flank screens, reliefs)
    std::vector<int> depth_defenders;  // ours of the sector's second echelon, engaged at the main defensive zone
    std::vector<int> counter;  // ours counterattacking on it
    int counter_incoming = 0;  // our counterattack's formations marching to it
    double counter_start_h = 0.0;
    double counter_advance_h = 0.0;  // when the counterattack last gained ground
    double counter_end_h = -1.0;     // when the last one ended (another only once the enemy has advanced since)
    // The security zone: its lines' depths, the one the covering force holds, and whether the division's order is due.
    std::vector<double> lines_m;
    std::size_t next_line = 0;
    bool line_pending = false;
    bool through_zone = false;  // the enemy has reached the main defensive zone (it does not come back)
    int zone_cdr = -1;          // our commander who runs its security zone
    double raid_share = 1.0;    // a raid: the share of each defender's frontage it meets
    std::vector<Terrain> ground;  // the defender's ground by depth, every clock.terrain_step_km
    std::vector<RiverOnAxis> rivers;
    std::size_t next_river = 0;
    double crossing_until_h = -1.0;  // crossing its next river until then (-1: not crossing)
    int draw_day = -1000000;
    double draw = 1.0;
    double last_ratio = 0.0;
    Opposition last_opposition = Opposition::Stalled;
    std::vector<AxisAnchor> anchors;  // its route's places, by depth (F3.6)
    // F6.1's tally (the truth, for fronts_bench --history): the fighting's losses on it, T-55 equivalents, of the side
    // attacking it (the enemy, or ours in a counterattack) and of the side defending; the hour the main defensive zone was
    // reached (-1 not yet).
    double lost_attack = 0.0;
    double lost_defence = 0.0;
    double zone_h = -1.0;
};

// The commanders' decisions as the log records them (F3.4).
enum class GroundOrder : std::uint8_t {
    EchelonCommitted,      // formation to axis (other: the plan's axis for it, when switched)
    EchelonHeld,           // formation held back: no axis moves
    AxisStopped,           // the senior stops a stalled axis
    AttackResumed,         // the senior resumes an axis
    AttackStopped,         // a formation past its attack breakpoint stops and holds
    Reported,              // a formation under its degraded line
    WithdrawAsked,         // a formation asks to withdraw
    WithdrawOrdered,       // its senior orders it back
    WithdrawDecided,       // it withdraws on its own (NATO at its breakpoint, or the top's own)
    WithdrawRefused,       // the senior refuses: hold
    Dispersed,             // breaks and disperses (value: why, 0 no order, 1 cohesion, 2 a rebel's breakpoint)
    Reformed,              // re-formed behind, smaller (value: its strength fraction of its old establishment)
    ReliefOrdered,         // formation sent to relieve other
    Relieved,              // formation relieved by other, withdraws
    CounterattackOrdered,  // our army commander's counterattack on axis (value: his ratio)
    CounterattackStarts,
    CounterattackEnds,     // value: the axis's depth left
    CoveringBack,          // the division orders the covering force back to the next line (value: its depth)
    RaidStarts,
    RaidEnds,              // value: how deep it got
    // Levels (F3.6): formation up to U1 or down to U0 (value: the player's sector); its regiments' own dealings (regiment,
    // other_regiment: GroundWar::Regiments()).
    LevelUp,
    LevelDown,
    RegimentReported,      // a regiment under its degraded line (or past its attack breakpoint) (value: its fraction)
    RegimentAsked,         // a regiment under its ask line (or past its defence breakpoint) asks to be relieved
    RegimentReliefOrdered, // the formation's commander sends other_regiment to relieve regiment (value: the march's hours)
    RegimentRelieved,      // regiment relieved by other_regiment: they change places
    GapFilled,             // arrival in a vacated sector, no predecessor to retire
    FollowOn,              // next objective on an open axis
};
constexpr std::size_t kGroundOrderCount = 28;

inline const char* GroundOrderName(GroundOrder o) {
    switch (o) {
        case GroundOrder::EchelonCommitted: return "echelon_committed";
        case GroundOrder::EchelonHeld: return "echelon_held";
        case GroundOrder::AxisStopped: return "axis_stopped";
        case GroundOrder::AttackResumed: return "attack_resumed";
        case GroundOrder::AttackStopped: return "attack_stopped";
        case GroundOrder::Reported: return "reported";
        case GroundOrder::WithdrawAsked: return "withdraw_asked";
        case GroundOrder::WithdrawOrdered: return "withdraw_ordered";
        case GroundOrder::WithdrawDecided: return "withdraw_decided";
        case GroundOrder::WithdrawRefused: return "withdraw_refused";
        case GroundOrder::Dispersed: return "dispersed";
        case GroundOrder::Reformed: return "reformed";
        case GroundOrder::ReliefOrdered: return "relief_ordered";
        case GroundOrder::Relieved: return "relieved";
        case GroundOrder::CounterattackOrdered: return "counterattack_ordered";
        case GroundOrder::CounterattackStarts: return "counterattack_starts";
        case GroundOrder::CounterattackEnds: return "counterattack_ends";
        case GroundOrder::CoveringBack: return "covering_back";
        case GroundOrder::RaidStarts: return "raid_starts";
        case GroundOrder::RaidEnds: return "raid_ends";
        case GroundOrder::LevelUp: return "level_up";
        case GroundOrder::LevelDown: return "level_down";
        case GroundOrder::RegimentReported: return "regiment_reported";
        case GroundOrder::RegimentAsked: return "regiment_asked";
        case GroundOrder::RegimentReliefOrdered: return "regiment_relief_ordered";
        case GroundOrder::RegimentRelieved: return "regiment_relieved";
        case GroundOrder::GapFilled: return "gap_filled";
        case GroundOrder::FollowOn: return "follow_on";
    }
    return "?";
}

// What the ground war says happened, for the campaign's journal (never read by the simulation). AirAttack (F3.7): the
// enemy's strike on a tied troops object came off its unit (formation, regiment; other: the theatre object; value: the
// strength lost as a share of the formation's establishment at the war's start). CommandHit (F8.2): the formation's staff
// learns its command post or artillery hit (other: a CommandHitKind; value: the hours until command is restored, the
// doctrine's 3/4 line its own until then).
enum class GroundNote : std::uint8_t { AxisStarts, RiverReached, RiverCrossed, AxisHalted, DayLine, Order, AirAttack, CommandHit };

// F8.2: what of a formation was hit, as its staff learned it.
enum class CommandHitKind : std::uint8_t { CommandPost, ArtilleryStruck, ArtilleryFought };
inline const char* CommandHitKindName(CommandHitKind k) {
    switch (k) {
        case CommandHitKind::CommandPost: return "command_post";
        case CommandHitKind::ArtilleryStruck: return "artillery_struck";
        case CommandHitKind::ArtilleryFought: return "artillery_fought";
    }
    return "?";
}
struct GroundLogEntry {
    double h = 0.0;
    GroundNote what = GroundNote::AxisStarts;
    int axis = -1;
    int formation = -1;
    int sector = -1;
    double value = 0.0;
    HaltReason reason = HaltReason::None;
    bool intact = false;  // RiverReached: the bridge was standing
    GroundOrder order = GroundOrder::EchelonCommitted;  // Order: which
    int cmdr = -1;        // Order: the commander who decided
    int other = -1;       // Order: another formation (a relief's) or axis (an echelon's planned one)
    int regiment = -1;        // Order: a regiment's (F3.6, GroundWar::Regiments())
    int other_regiment = -1;  // Order: the regiment relieving it, or relieved
};

// Where the hour goes, by part (docs/fronts/README.md's budget lines), when profiling: steady_clock, summed.
struct GroundProfile {
    enum Part : int { Combat, Decisions, Movement, Line, Picture, Reports, Levels, kParts };
    std::uint64_t ns[kParts] = {};
    std::uint64_t hours = 0;
    std::uint64_t decisions = 0;  // commanders' decisions made
    std::uint64_t regiment_decisions = 0;  // U1's regiments' commanders' (F3.6)
    std::uint64_t level_changes = 0;       // up or down
    std::uint64_t air_strikes = 0;         // the enemy's strikes on tied troops objects taken off their units (F3.7)
    std::uint64_t route_ns = 0;            // asking the route service (inside the decisions' part), when profiling
    std::uint64_t route_fallbacks = 0;     // marches on F3.4's straight line x road factor (no anchor, no road net, no way)
    std::uint64_t marches = 0;             // marches timed
    double march_h = 0.0;                  // their hours, summed
    double march_straight_h = 0.0;         // and F3.4's straight line x road factor's for the same marches
    std::vector<double> day_ms;  // the whole step's ms by campaign day (0 the war's first)
    static const char* Name(int p) {
        static const char* const kNames[kParts] = {"combat", "decisions", "movement", "line", "picture", "reports", "levels"};
        return p >= 0 && p < kParts ? kNames[p] : "?";
    }
    double Ms(int p) const { return static_cast<double>(ns[p]) * 1e-6; }
};

// What the campaign lends the hour: the day part, the weather, the bridges.
struct GroundEnv {
    const airwar::TheatreDef* theatre = nullptr;
    const std::vector<airwar::Weather>* weather = nullptr;     // by campaign day from 1 (the campaign's weather_)
    const std::vector<airwar::ObjectState>* truth = nullptr;  // parallel to theatre->objects
    const airwar::IntelPicture* intel = nullptr;  // the enemy's picture of our side (its troops entries: its air's sightings); null none
    int player_sector = -1;  // the line's sector the player's battery is in (F3.6: U1 there and either side); -1 none, all at U0
    // Optional diagnostic tap after the staff accepts a report. The final frame may contain several deliveries.
    std::function<void(double, bool, std::size_t)> review{};
};

// A theatre troops object tied to one of our formations (F3.7, docs/fronts/03_GROUND_WAR.md section 6): its owner in our
// order of battle (OwnerOfObject) is the formation or under it; `regiment` is the formation's regiment over the owner, if it
// has one (a regiment's area), else the object stands for the formation itself.
struct TroopsTie {
    int object = -1;            // the theatre object (TheatreDef::objects)
    int formation = -1;         // GroundWar::Formations()
    int regiment = -1;          // GroundWar::Regiments(), -1: the formation's own
    double share = 1.0;         // the object's share of that unit: 1 / the objects tied to the same unit
    double unit_base = 0.0;     // that unit's strength at the war's start (its share of the formation's establishment)
    Vec3 home;                  // the object's theatre place (F1's anchor)
    double home_depth_m = 0.0;  // how far behind the base line its home is
    Vec3 centre;                // the mean home of its formation's tied objects (a march moves them about it)
    bool artillery = false;     // F8.2: its unit is artillery (a support regiment, or a formation with no tanks)
};

// F8.2: a theatre command post or headquarters our order of battle lists as one of our formations' own (the formation's
// own unit, not one under it), and its working share when the formation's staff last saw it.
struct CommandTie {
    int object = -1;
    int formation = -1;
    double seen = -1.0;  // -1: not yet
};

// Our side's reports and orders as its staffs compiled them (F3.8, docs/fronts/03_GROUND_WAR.md section 10), for
// command/ground_feed.hpp to put into the information pipeline. Each is what the reporting unit believed when it
// compiled it (the picture's own errors: Observe), never the truth. Logged only where our reports are made (twice a day,
// and at once on an event), kept for the whole war and read by index; nothing in the simulation reads them.
enum class SitCause : std::uint8_t { Scheduled, Reported, Asked, AttackStopped, Withdrawn, Dispersed, Reformed, AxisNews };

// An axis as a unit reported it: the depth and pace (no error, a unit knows where it stands and where the enemy faces it),
// whether our counterattack is on it, and the enemy it believes it faces (the contact report's error).
struct SitAxis {
    int axis = -1;
    int sector = -1;
    double depth_m = 0.0;
    double pace_km_day = 0.0;
    bool counterattacked = false;
    int enemy_n = 0;               // the enemy's formations in contact on it, not out of the fight
    double enemy_fraction = 0.0;   // their mean believed strength fraction
};

// A unit's report: its own return (own: believed strength fraction and supply, posture, out of the fight, the air attacks it
// counted since its last return and the share of its strength it believes they cost) and the axes it reports
// (SitAxes()[axes_first, axes_first + axes_count)). An axis's news at once alone has own false.
struct SitReport {
    double h = 0.0;  // compiled (the hour its staff finished it, before the pipeline carries it)
    int formation = -1;
    SitCause cause = SitCause::Scheduled;
    bool own = true;
    double fraction = 0.0;
    double supply = 1.0;
    int sector = -1;
    Posture posture = Posture::HastyDefence;
    bool out = false;
    int strikes = 0;
    double struck = 0.0;
    std::uint32_t axes_first = 0;
    std::uint16_t axes_count = 0;
};

// An order our commander gave one of our units (a withdrawal permitted, a relief sent, a counterattack ordered): `issuer`
// the commander (GroundWar::Commanders()), `formation` the unit it is to, `other` the unit relieved (a relief's), `value` the
// order's own (a counterattack's ratio as he believed it).
struct SitOrder {
    double h = 0.0;
    GroundOrder order = GroundOrder::WithdrawOrdered;
    int issuer = -1;
    int formation = -1;
    int axis = -1;
    int other = -1;
    double value = 0.0;
};

// The enemy's strike on one of our tied troops objects as the unit it hit saw it: its staff's count of the share of its
// strength lost (`lost`, the unit's own factor on the truth). The object is the theatre's, `at` where the unit stood then.
struct SitAir {
    double h = 0.0;
    int formation = -1;
    int regiment = -1;
    int object = -1;
    double lost = 0.0;
    Vec3 at;
};

// The army's intelligence summary of the enemy's formations our units do not touch (IntelDue): each as the army's
// intelligence believes it (its error), reaching the army's staff `h` (the compile hour and the summary's collation).
struct SitIntelLine {
    int formation = -1;
    int sector = -1;
    double fraction = 0.0;
    bool out = false;
};
struct SitIntel {
    double h = 0.0;
    double compiled_h = 0.0;
    std::uint32_t lines_first = 0;
    std::uint16_t lines_count = 0;
};

// ------------------------------------------------------------------------------------------------------- the ground war

class GroundWar {
public:
    // Builds both sides at U0 on the campaign's line (its sectors by id), their commanders, samples each axis's ground and
    // rivers on the map (`country`, may be null: open ground, no rivers) and queues the plan's start. False with a message
    // when the data name a sector the line lacks.
    bool Build(std::shared_ptr<const GroundWarData> data, const airwar::LineOfContact& line, const airwar::TheatreDef& theatre,
               const CountryMap* country, unsigned seed, std::string* error = nullptr, bool gap_response = false) {
        *this = GroundWar();
        gap_response_ = gap_response;
        data_ = std::move(data);
        if (!data_) return Fail(error, "no ground data");
        const GroundWarData& d = *data_;
        const GroundTables& t = d.tables;
        root_ = airwar::Rng(static_cast<std::uint64_t>(seed) * 0xA24BAED4963EE407ull + 0x67A0E5ull);
        start_hour_ = theatre.start_hour;
        const DeploymentDef* dep = d.ours.For(d.faction);
        if (dep == nullptr) return Fail(error, "no deployment of ours against " + d.faction);
        security_zone_m_ = dep->security_zone_km * 1000.0;
        // The enemy's formations: the units its plan names.
        const GroundPlanDef& plan = d.enemy.plan;
        for (std::size_t a = 0; a < plan.axes.size(); ++a) {
            for (const std::string& id : plan.axes[a].first_echelon) AddEnemy(id);
            for (const std::string& id : plan.axes[a].second_echelon) AddEnemy(id);
        }
        for (const std::string& id : plan.reserve) AddEnemy(id);
        if (plan.has_raids) {
            for (const std::string& id : plan.raids.lines) AddEnemy(id);
        }
        // Ours: the deployment against this adversary.
        for (const DeployedUnitDef& u : dep->units) {
            const int fi = AddFormation(d.ours.oob, u.unit, Side::Ours);
            if (fi < 0) return Fail(error, "our deployment names '" + u.unit + "', not in " + d.ours.oob_file);
            Formation& f = forms_[static_cast<std::size_t>(fi)];
            f.role = u.role;
            f.free = u.role == DeployRole::Reserve;
            f.pos = u.place.pos;
            if (!u.place.at.empty()) {
                f.anchor = u.place.at;
                f.anchor_pos = u.place.pos;
            }
            if (!u.sectors.empty()) {
                f.first_sector = line.SectorIndex(u.sectors.front());
                f.last_sector = line.SectorIndex(u.sectors.back());
                if (f.first_sector < 0 || f.last_sector < 0) return Fail(error, "our " + u.unit + "'s sectors are not the line's");
                const double from_m = line.Sector(static_cast<std::size_t>(f.first_sector)).from_m;
                const double to_m = line.Sector(static_cast<std::size_t>(f.last_sector)).to_m;
                const double width_km = (to_m - from_m) / 1000.0;
                const FrontageDef* fr = d.ours.doctrine.Frontage(f.kind, "defence");
                f.thin = fr != nullptr && fr->width_km.hi > 0.0 && width_km > fr->width_km.hi;
                if (u.place.at.empty()) f.pos = line.PointAt(0.5 * (from_m + to_m));
            }
        }
        // Each formation's tree, its equipment and people summed, stopping at another actor's tree.
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Equip(i);
            forms_[i].base_establishment = forms_[i].unit.establishment;
            if (forms_[i].unit.side == Side::Enemy) {
                const GroundPlace* g = GarrisonOf(forms_[i].unit.id);
                if (g != nullptr) forms_[i].pos = g->pos;
                if (g != nullptr && !g->at.empty()) {
                    forms_[i].anchor = g->at;
                    forms_[i].anchor_pos = g->pos;
                }
            }
        }
        // The commanders: one per formation and per headquarters between them and the side's top.
        BuildCommanders(Side::Enemy);
        BuildCommanders(Side::Ours);
        // The national command's reserve and the front's commander who releases it (F8.1): only with its block and F7.1's
        // counterattack at the tip, added after everything else so that nothing drawn before moves.
        if (d.ours.front_reserve.present && t.counter_at_tip && !AddFrontReserve(error)) return false;
        // Breakpoints drawn per formation (NATO, the small forces), moved by its commander's composure; the Pact and ours
        // go by their lines.
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            const EffectivenessDef& e = Doctrine(f.unit.side).effectiveness;
            if (e.kind != EffectivenessKind::Breakpoints) continue;
            airwar::Rng r = root_.Fork(0xB4EA0000ull + i);
            const double pull = f.cmdr >= 0 ? BreakpointPullOf(cmdrs_[static_cast<std::size_t>(f.cmdr)].traits) : 0.0;
            f.attack_stop = DrawBreakpoint(e, true, r.Uniform(), pull, t.trait_shift);
            f.defence_break = DrawBreakpoint(e, false, r.Uniform(), pull, t.trait_shift);
        }
        // The axes.
        axes_.resize(plan.axes.size());
        for (std::size_t a = 0; a < plan.axes.size(); ++a) {
            const AxisDef& def = plan.axes[a];
            Axis& x = axes_[a];
            x.id = def.id;
            x.name = def.name;
            x.sector = line.SectorIndex(def.sector);
            if (x.sector < 0) return Fail(error, "the axis " + def.id + "'s sector '" + def.sector + "' is not the line's");
            x.half_width_m = 500.0 * t.breakthrough_width_km.Mid();
            x.taper_m = 1000.0 * t.taper_km.Mid();
            // Its border crossing: the route's place nearest the base line; the penetration is drawn there.
            std::size_t cross = 0;
            double best = 1e18;
            for (std::size_t k = 0; k < def.route.size(); ++k) {
                const double dd = line.Place(def.route[k].pos).distance_m;
                if (dd < best) {
                    best = dd;
                    cross = k;
                }
            }
            x.along_m = def.route.empty() ? line.Sector(static_cast<std::size_t>(x.sector)).from_m : line.Place(def.route[cross].pos).along_m;
            const ObjectiveDef* obj = plan.Objective(def.objective);
            double objective_m = 0.0;
            if (obj != nullptr) {
                const airwar::FrontPlace pl = line.Place(obj->place.pos);
                objective_m = pl.side * pl.distance_m;
            }
            if (plan.max_depth_km > 0.0) objective_m = objective_m > 0.0 ? std::min(objective_m, plan.max_depth_km * 1000.0) : plan.max_depth_km * 1000.0;
            x.objective_m = std::max(objective_m, 1000.0);
            for (std::size_t i = 0; i < forms_.size(); ++i) {
                Formation& f = forms_[i];
                if (f.unit.side == Side::Enemy) {
                    if (std::find(def.first_echelon.begin(), def.first_echelon.end(), f.unit.id) != def.first_echelon.end()) {
                        f.axis = f.plan_axis = static_cast<int>(a);
                        x.first.push_back(static_cast<int>(i));
                    } else if (std::find(def.second_echelon.begin(), def.second_echelon.end(), f.unit.id) != def.second_echelon.end()) {
                        f.plan_axis = static_cast<int>(a);
                        f.second = true;
                        x.second.push_back(static_cast<int>(i));
                    }
                } else if (f.InSector(x.sector)) {
                    if (f.role == DeployRole::FirstEchelon || f.role == DeployRole::FlankScreen) x.defenders.push_back(static_cast<int>(i));
                    if (f.role == DeployRole::SecondEchelon) x.depth_defenders.push_back(static_cast<int>(i));
                }
            }
            // The main drive can continue to the next deeper objective in the
            // plan. A supporting attack, raid or political limit stays binding.
            const ObjectiveDef* next=nullptr;
            if (gap_response_ && def.main && obj && plan.kind==PlanKind::Offensive && plan.max_depth_km<=0.) {
                for (const auto& o:plan.objectives) {
                    if (o.by_day<=obj->by_day || (next && next->by_day<=o.by_day)) continue;
                    const auto pl=line.Place(o.place.pos);
                    if (pl.side*pl.distance_m<=x.objective_m+1.) continue;
                    next=&o;
                    x.follow_on_m=pl.side*pl.distance_m;
                }
            }
            SampleAxis(x, def, line, theatre, country, next);
            // Its route's places as anchors for the marches to it (F3.6), by depth.
            for (const GroundPlace& rp : def.route) {
                if (rp.at.empty()) continue;
                const airwar::FrontPlace pl = line.Place(rp.pos);
                AxisAnchor an;
                an.id = rp.at;
                an.pos = rp.pos;
                an.depth_m = pl.side * pl.distance_m;
                x.anchors.push_back(an);
            }
            if (next) {
                AxisAnchor an;
                an.id=next->place.at;an.pos=next->place.pos;an.depth_m=x.follow_on_m;
                x.anchors.push_back(an);
            }
            // The security zone's lines (our doctrine's spacing), from the forward edge to the main defensive zone.
            const GroundDoctrineDef& od = d.ours.doctrine;
            const double spacing_m = 1000.0 * od.security_line_spacing_km.Mid();
            if (od.has_security_zone && security_zone_m_ > 0.0 && spacing_m > 0.0) {
                for (double m = 0.0; m < security_zone_m_ - 1.0; m += spacing_m) x.lines_m.push_back(m);
            }
            x.zone_cdr = ZoneCommander(x);
        }
        // The plan's reserve: echelons for the top to send.
        for (const std::string& id : plan.reserve) {
            const int fi = FindFormation(id, Side::Enemy);
            if (fi >= 0) forms_[static_cast<std::size_t>(fi)].second = true;
        }
        // The enemy's line formations off the axes (the raids' lines) hold the sector their garrison projects into; each
        // raids on its own axis there (03 section 8).
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            if (f.unit.side != Side::Enemy || f.axis >= 0 || !plan.has_raids) continue;
            if (std::find(plan.raids.lines.begin(), plan.raids.lines.end(), f.unit.id) == plan.raids.lines.end()) continue;
            const GroundPlace* g = GarrisonOf(f.unit.id);
            if (g == nullptr || g->at.empty()) continue;
            f.first_sector = f.last_sector = line.SectorOf(g->pos);
            if (f.first_sector < 0) continue;
            AddRaidAxis(i, *g, line, theatre, country);
        }
        // U1's regiments and their commanders (F3.6); the roads, their anchors and the bridges on them.
        BuildRegiments(line);
        BuildRoads(theatre, country);
        // Our army's reserve held back by its deployment (F7.1).
        if (dep->reserve_depth_km > 0.0) HoldReserve(dep->reserve_depth_km * 1000.0, line);
        // The theatre's troops objects tied to our formations (F3.7).
        TieTroops(theatre, line);
        // Capacities: no list grows past these in the hour.
        const std::size_t nf = forms_.size();
        for (Axis& x : axes_) {
            x.first.reserve(nf);
            x.second.reserve(nf);
            x.defenders.reserve(nf);
            x.depth_defenders.reserve(nf);
            x.counter.reserve(nf);
        }
        const std::size_t na = axes_.empty() ? 1 : axes_.size();
        shares_.assign(nf, 0.0);
        loss_.assign(nf * na, 0.0);
        part_.assign(nf * na, 0.0);
        results_.assign(axes_.size(), SectorResult());
        engaged_.assign(nf * na, 0);
        fought_.assign(nf, 0);
        moved_.assign(axes_.size(), 0);
        choices_.assign(axes_.size(), AxisChoice());
        reach_.assign(nf, 0.0);
        log_.reserve(512);
        queue_.reserve(64 + 8 * (nf + cmdrs_.size() + axes_.size()) + 6 * nf + 4 * axes_.size() + 4 * regs_.size());
        rweight_.assign(regs_.size(), 0.0);
        rshare_.assign(regs_.size(), 0.0);
        // The plan's start; the days' ends.
        const double start = std::max(0.0, plan.start_after_h);
        Push(start, EventKind::Start);
        Push(NextMidnight(0.0), EventKind::DayEnd);
        // Each side's picture (F3.5): its own units as reported, the other's as known in peacetime; then the reports.
        BuildPictures(line);
        // NATO's fire support coordination line, in defence everywhere until its offensive starts (F3.7).
        DrawFscl(line);
        built_ = true;
        return true;
    }

    bool Built() const { return built_; }

    // Steps whole hours up to t1 (an hour's events at its start, then its combat), moving `line`'s stations.
    void Step(double t1, const GroundEnv& env, airwar::LineOfContact& line) {
        if (!built_) return;
        env_ = &env;
        player_sector_ = env.player_sector;
        while (now_h_ + 1.0 <= t1 + 1e-9) {
            Hour(now_h_, env, line);
            if (manoeuvre_) CompleteLegs();
            now_h_ += 1.0;
            if (paths_) RefreshOverlay();
            if (field_cycle_) FieldHour(line,env);
            if (!hulls_.empty()) for (std::size_t fi=0;fi<forms_.size();++fi) {
                const bool fresh=fi>=hulls_.size();
                if (fresh) { hulls_.emplace_back(); Muster(fi); }
                Reconcile(fi);DeployFleet(fi,line,fresh);
            }
            if (local_relief_) for (std::size_t fi=0;fi<forms_.size();++fi) {
                CountAssembly(fi);TallyRegiments(fi);
            }
            if (manoeuvre_) UpdateTracks();
        }
        env_ = nullptr;
    }

#include "simcore/ground_war/manoeuvre.inl"
#include "simcore/ground_war/formation_layout.inl"
#include "simcore/ground_war/terrain_movement.inl"
#include "simcore/ground_war/vehicle_park.inl"
#include "simcore/ground_war/field_cycle.inl"
#include "simcore/ground_war/local_relief.inl"

    // ---- reading it

    double Now() const { return now_h_; }
    // One close support pass disrupts the first opposing formation still
    // contesting the reported sector. Game value. No credit for an empty sector.
    bool CloseSupport(int sector, int identified=-1) {
        if (sector < 0) return false;
        for (std::size_t i=0; i<forms_.size(); ++i) {
            auto& f = forms_[i];
            if (identified>=0 && i!=static_cast<std::size_t>(identified)) continue;
            if (f.unit.side != Side::Enemy || f.spent || f.second || SectorOfFormation(i) != sector) continue;
            return DisruptFormation(i);
        }
        return false;
    }
    // Axis membership locates the screen. A parent may still be in
    // reserve while its first-echelon regiments hold the line.
    static bool ForwardDefender(const Formation& f) {
        return f.unit.side==Side::Ours && !f.spent &&
               (f.unit.state==UnitState::InLine || f.unit.state==UnitState::Reserve);
    }
    // A mistaken attack affects only the selected forward defender.
    bool FriendlySupportHit(int sector,int identified) {
        if (sector<0 || identified<0 || static_cast<std::size_t>(identified)>=forms_.size()) return false;
        const auto& f=forms_[static_cast<std::size_t>(identified)];
        if (!ForwardDefender(f)) return false;
        for (const auto& x:axes_) if (x.sector==sector &&
            std::find(x.defenders.begin(),x.defenders.end(),identified)!=x.defenders.end())
            return DisruptFormation(static_cast<std::size_t>(identified));
        return false;
    }
private:
    bool DisruptFormation(std::size_t i) {
            auto& f=forms_[i];
            constexpr double disruption = .01;
            f.unit.cohesion = std::max(0.,f.unit.cohesion-disruption);
            for (int n=0; n<f.regiment_count; ++n) {
                auto& r = regs_[static_cast<std::size_t>(f.first_regiment+n)];
                r.cohesion = std::max(0.,r.cohesion-disruption);
            }
            return true;
    }
public:
    const std::vector<Formation>& Formations() const { return forms_; }
    const std::vector<Axis>& Axes() const { return axes_; }
    const std::vector<GroundCommander>& Commanders() const { return cmdrs_; }
    const GroundWarData& Data() const { return *data_; }
    // The side's top commander (-1 none).
    int TopOf(Side s) const { return s == Side::Ours ? top_[0] : top_[1]; }
    // A formation's strength now, its rest rate since it was last touched applied in closed form (nothing changes).
    double StrengthAt(std::size_t i, double h) const {
        const Formation& f = forms_[i];
        const double rest = f.spent ? 0.0 : LossOverHours(DailyLoss(data_->tables, f.rest, 1), h - f.settled_h);
        return f.unit.strength * (1.0 - rest);
    }
    // The line's depth in a sector: its deepest station.
    static double SectorDepth(const airwar::LineOfContact& line, std::size_t sector) {
        double best = 0.0;
        for (std::size_t i = 0; i < line.StationCount(); ++i) {
            const double a = line.StationAlong(i);
            if (a >= line.SectorFrom(sector) && a < line.SectorTo(sector)) best = std::max(best, line.StationOffset(i));
        }
        return best;
    }
    // What happened since the last ClearLog (the campaign journals it and clears it).
    const std::vector<GroundLogEntry>& Log() const { return log_; }
    // F6.1: how many orders of a kind were given in the war so far (the log is cleared every hour; this is not).
    std::uint32_t OrderCount(GroundOrder o) const { return order_counts_[static_cast<std::size_t>(o)]; }
    // F7.1: the ratios (as their commander believed them) our counterattacks were ordered on, summed (the tally's).
    double CounterOrderedRatioSum() const { return counter_ratio_sum_; }
    // F8.1: the front's commander and the national command's reserve's formation (-1 none); the counterstrikes he ordered
    // (each also a counterattack order of the counts above), their ratios summed, and the best ratio he weighed at a
    // penetration whose momentum was spent (his picture, with the force in his reach).
    int FrontCommander() const { return front_cdr_; }
    int FrontReserve() const { return front_form_; }
    int FrontOrders() const { return front_orders_; }
    double FrontOrderedRatioSum() const { return front_ratio_sum_; }
    double FrontBestRatio() const { return front_best_ratio_; }
    void ClearLog() { log_.clear(); }

    // Profiling (fronts_bench): the parts' times by steady_clock, off by default.
    void SetProfiling(bool on) { profiling_ = on; }
    bool Profiling() const { return profiling_; }
    const GroundProfile& Profile() const { return profile_; }
    // The campaign's journaling of the hour's log (the reports part), timed by the campaign, added to that hour's day.
    void AddReportsNs(std::uint64_t ns, double h) {
        if (!profiling_) return;
        profile_.ns[GroundProfile::Reports] += ns;
        const std::size_t day = DayIndex(h);
        if (profile_.day_ms.size() <= day) profile_.day_ms.resize(day + 1, 0.0);
        profile_.day_ms[day] += static_cast<double>(ns) * 1e-6;
    }
    // A test's: resolve the axes in the reverse order (the war must not change).
    void SetReverseOrder(bool on) { reverse_ = on; }
    std::size_t QueueSize() const { return queue_.size(); }
    std::size_t QueueCapacity() const { return queue_.capacity(); }

    // ---- the commanders' picture (F3.5, picture.hpp)
    //
    // Every read a commander makes of the war's strengths, depths and paces goes through these four: his side's picture,
    // as its reports left it (a test's tables.picture.truth: the truth now, F3.4's hand cases). Who is on which axis and
    // whether an axis attacks are known to both sides (their orders and the contact say so); how strong, how deep and
    // how fast are believed.

    // A formation's power (strength x supply and cohesion) as `by`'s side believes it. Its own side knows at once which of
    // its units are out of the fight (it ordered them out, or was told).
    double SeenPower(Side by, std::size_t i) const {
        const Formation& f = forms_[i];
        if (data_->tables.picture.truth) return f.spent ? 0.0 : UnitPower(data_->tables, f.unit.strength, f.unit.supply, f.unit.cohesion);
        const UnitBelief& b = pictures_[PictureIndex(by)].units[i];
        if (f.unit.side == by) return f.spent ? 0.0 : b.power;
        return b.out ? 0.0 : b.power;
    }
    // A formation's strength fraction as `by`'s side believes it.
    double SeenFraction(Side by, std::size_t i) const {
        if (data_->tables.picture.truth) return forms_[i].unit.Fraction();
        return pictures_[PictureIndex(by)].units[i].fraction;
    }
    // An axis's depth and pace as `by`'s side believes them.
    double SeenDepth(Side by, std::size_t a) const {
        if (data_->tables.picture.truth) return axes_[a].depth_m;
        return pictures_[PictureIndex(by)].axes[a].depth_m;
    }
    double SeenPace(Side by, std::size_t a) const {
        if (data_->tables.picture.truth) return axes_[a].pace_km_day;
        return pictures_[PictureIndex(by)].axes[a].pace_km_day;
    }
    // A formation's strength fraction as its own commander knows it (his staff's count: his reaction time is its delay).
    double OwnFraction(std::size_t i) const { return forms_[i].unit.Fraction(); }
    // F7.1: the enemy at an axis's tip and flanks by the truth (fronts_bench, tests; the commander reads TipSeen, his picture),
    // its share of the axis's first echelons, a formation's share at the tip, and whether our picture has the penetration's
    // momentum spent.
    double TipPowerTruth(std::size_t a) const {
        const GroundTables& t = data_->tables;
        double p = 0.0;
        for (int fi : axes_[a].first) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (!f.spent) p += UnitPower(t, f.unit.strength, f.unit.supply, f.unit.cohesion) * TipShareOf(static_cast<std::size_t>(fi));
        }
        return p * TipFraction(a, true);
    }
    double TipSeen(std::size_t a) const { return TipPower(Side::Ours, a); }
    double TipFractionOf(std::size_t a) const { return TipFraction(a, true); }
    double TipShare(std::size_t i) const { return TipShareOf(i); }
    bool MomentumSpentSeen(std::size_t a) const { return MomentumSpent(a); }

    // U1 (F3.6): every formation's regiments (a formation's are Formations()[i].first_regiment on, regiment_count of them),
    // their commanders, a regiment's strength now and its fraction of its establishment, and the sector U1 is centred on.
    const std::vector<Regiment>& Regiments() const { return regs_; }
    const std::vector<GroundCommander>& RegimentCommanders() const { return rcmdrs_; }
    double RegimentStrength(std::size_t r) const { return regs_[r].part * forms_[static_cast<std::size_t>(regs_[r].formation)].unit.strength; }
    double RegimentFraction(std::size_t r) const {
        const Regiment& g = regs_[r];
        return g.est_part > 0.0 ? g.part / g.est_part * forms_[static_cast<std::size_t>(g.formation)].unit.Fraction() : 0.0;
    }
    int PlayerSector() const { return player_sector_; }
    // The route service's use (F3.6): the cache's asks, searches and hits, and the road net (null without a country map).
    const nav::RouteCache::Stats& RouteStats() const { return routes_.GetStats(); }
    const nav::RoadGraph* Roads() const { return roads_.get(); }
    // The crossings whose bridges the air war has down now, refreshed (asked by another mover's route on the same roads:
    // our SAM units' moves on orders, F4.2; the ground war's own marches would refresh it the same at their next ask).
    const nav::Overlay& RoadOverlayNow() {
        RefreshOverlay();
        return overlay_;
    }
    const nav::Overlay& RoadOverlay() const { return overlay_; }
    // A test's: a march's hours between two anchors on the roads now (-1: no way; F3.4's rule is not applied).
    double TestRoadHours(const std::string& from_id, const Vec3& from, const std::string& to_id, const Vec3& to, double h, const GroundEnv& env) {
        env_ = &env;
        const double r = RoadHours(from_id, from, to_id, to, h);
        env_ = nullptr;
        return r;
    }

    // A side's picture (F3.5): what its staffs believe, by formation and axis, the line by station.
    const GroundPicture& Picture(Side by) const { return pictures_[PictureIndex(by)]; }

    // ---- our side's reports and orders as compiled (F3.8; the logs only grow, read them by index)
    const std::vector<SitReport>& SitReports() const { return sit_reports_; }
    const std::vector<SitAxis>& SitAxes() const { return sit_axes_; }
    const std::vector<SitOrder>& SitOrders() const { return sit_orders_; }
    const std::vector<SitAir>& SitAirs() const { return sit_air_; }
    const std::vector<SitIntel>& SitIntels() const { return sit_intel_; }
    const std::vector<SitIntelLine>& SitIntelLines() const { return sit_intel_lines_; }
    // The sectors where the enemy's own ground front is collapsing in its picture (a formation of its own believed under
    // picture.crisis_below, or our counterattack on an axis there): the air front's crisis input (air_front.hpp), by the
    // line's sector index.
    const std::vector<char>& EnemyCrisis() const { return pictures_[1].crisis; }
    // F7.2: the enemy's own axes advancing, by the line's sector index, as its picture has them (the air front's close
    // support need, air_front.hpp): an axis attacking (its own orders say so; a raid's night out is not an offensive) whose
    // pace its own units last reported is at least commanders.moving_km_per_day (hero_1972_oralfore's slowest sustained
    // advance, the line its seniors send an echelon to success by). `out` sized to `sectors` and counted here.
    void EnemyAdvancing(std::size_t sectors, std::vector<int>& out) const {
        out.assign(sectors, 0);
        if (!data_) return;
        const double moving = data_->tables.moving_km_per_day;
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            const Axis& x = axes_[a];
            if (x.raid || x.status != AxisStatus::Attacking || x.sector < 0 || static_cast<std::size_t>(x.sector) >= sectors) continue;
            if (SeenPace(Side::Enemy, a) < moving) continue;
            ++out[static_cast<std::size_t>(x.sector)];
        }
    }
    // A test's: takes a share off a formation's strength now (the truth moves; a picture moves only when a report comes).
    void TestLoss(std::size_t i, double share) {
        Settle(i, now_h_);
        ApplyLoss(forms_[i], share, -1.0);
    }

    // ---- the air war's troops objects (F3.7, docs/fronts/03_GROUND_WAR.md section 6)

    // The theatre's troops objects tied to our formations, and the tie of a theatre object (-1 none).
    const std::vector<TroopsTie>& Ties() const { return ties_; }
    int TieOf(std::size_t object) const { return object < tie_of_.size() ? tie_of_[object] : -1; }
    // F8.2 (ground_war.json's "command_hit"; none without it): our formations' own command posts, and whether a formation's
    // staff knows its command post or artillery hit now, and the line it is judged against (its commander's ask line, or
    // the doctrine's 3/4 line while hit).
    const std::vector<CommandTie>& CommandTies() const { return cp_ties_; }
    bool HitKnown(std::size_t i) const { return forms_[i].hit_until_h > now_h_ + 1e-9; }
    double AskLine(std::size_t i) const {
        const Formation& f = forms_[i];
        const EffectivenessDef& e = Doctrine(f.unit.side).effectiveness;
        const double ask = f.cmdr >= 0 ? AskWithdrawLineOf(data_->tables, e, cmdrs_[static_cast<std::size_t>(f.cmdr)].traits) : e.ineffective_below;
        return HitKnown(i) ? std::max(ask, e.hq_hit_ineffective_below) : ask;
    }
    // Moved on every order that moves a formation's place (a march to an axis, a withdrawal, a dispersal, re-forming): the
    // campaign asks the tied objects' places again when it or the line's version changes.
    std::uint64_t PlacesVersion() const { return places_version_; }
    // Moved on every loss or gain a formation's holdings take (the hour's combat, a strike, a column, the rest rate
    // settled): the campaign sets the tied objects' shares again when it changes (and once a day for the rest rate).
    std::uint64_t StrengthVersion() const { return strength_version_; }

    // A tied object's working share at hour h: its unit's strength (its rest rate applied in closed form) over the unit's
    // strength at the war's start, in [0, 1].
    double TroopsFunction(std::size_t k, double h) const {
        const TroopsTie& t = ties_[k];
        if (!(t.unit_base > 0.0)) return 0.0;
        const std::size_t fi = static_cast<std::size_t>(t.formation);
        double s = StrengthAt(fi, h);
        if (t.regiment >= 0) s *= regs_[static_cast<std::size_t>(t.regiment)].part;
        return std::min(1.0, std::max(0.0, s / t.unit_base));
    }

    // Where a tied object stands: its home, or (its formation marched to an axis on an order) the place it arrived at with
    // the formation's objects about it as at home; never nearer the line of contact than its unit keeps: in the line or in
    // reserve its home's depth up to a regiment's depth in defence (12 km), marched to an axis a battalion's (3 km), out of
    // the line (withdrawn, dispersed, re-forming) troops.reform_depth_km. Pushed straight back along the line's normal.
    Vec3 TroopsPlace(std::size_t k, const airwar::LineOfContact& line) const {
        const TroopsTie& t = ties_[k];
        const Formation& f = forms_[static_cast<std::size_t>(t.formation)];
        if (local_relief_ && t.regiment>=0 && static_cast<std::size_t>(t.regiment)<reg_tracks_.size()) {
            return RegimentTrack(static_cast<std::size_t>(t.regiment)).start;
        }
        if (field_cycle_ && (f.spent || f.free || (local_relief_ && AtAssembly(static_cast<std::size_t>(t.formation))) || f.unit.state==UnitState::March) &&
            static_cast<std::size_t>(t.formation)<form_tracks_.size()) {
            return FormationTrack(static_cast<std::size_t>(t.formation)).start;
        }
        if (!line.Moved() && !f.arrived && !f.spent) return t.home;
        Vec3 p = f.arrived ? f.pos + (t.home - t.centre) : t.home;
        double need = std::min(std::max(t.home_depth_m, 0.0), kSecondEchelonDepthM);
        if (f.arrived) need = kFirstEchelonDepthM;
        if (f.spent) need = 1000.0 * data_->tables.troops.reform_depth_km;
        if (line.Empty()) return p;
        const airwar::FrontPlace pl = line.Place(p);
        const double depth = pl.side * pl.distance_m - line.Offset(pl.along_m);
        if (depth < need) p = p + line.InwardNormal(pl.along_m) * (need - depth);
        return p;
    }

    // The enemy's strike on tied object k at hour h took `damage` of its working share: its unit loses the damage times the
    // object's share times the unit's strength at the war's start (never more than it has), off every holding in
    // proportion (a regiment's: off that regiment alone, the others keeping theirs), and cohesion.air_attack_loss of its
    // cohesion (the formation's by that regiment's part at U0); a line crossed wakes its commander, cohesion gone in contact
    // breaks it. Returns the strength lost (T-55 equivalents).
    // `at`: where the object stands (the campaign's), for our unit's report of it; the tie's home without.
    double AirStrike(std::size_t k, double damage, double h, const Vec3* at = nullptr) {
        const TroopsTie& t = ties_[k];
        const std::size_t fi = static_cast<std::size_t>(t.formation);
        Formation& f = forms_[fi];
        if (!(damage > 0.0) || !(f.unit.strength > 0.0)) return 0.0;
        Settle(fi, h);
        const double before = f.unit.strength;
        const double have = t.regiment >= 0 ? regs_[static_cast<std::size_t>(t.regiment)].part * before : before;
        const double lost = std::min(have, damage * t.share * t.unit_base * data_->tables.troops.strike_loss_share);
        if (!(lost > 0.0)) return 0.0;
        ApplyLoss(f, lost / before, -1.0);
        f.lost_air += before - f.unit.strength;
        SitStruck(fi, t, lost, h, at != nullptr ? *at : t.home);
        const GroundTables& tb = data_->tables;
        double hit = 1.0;  // the formation's share the attack fell on
        if (t.regiment >= 0) {
            const double after = f.unit.strength;
            for (int j = 0; j < f.regiment_count; ++j) {
                const std::size_t r = static_cast<std::size_t>(f.first_regiment + j);
                Regiment& g = regs_[r];
                const bool struck = static_cast<int>(r) == t.regiment;
                const double had = g.part * before;
                if (struck) {
                    hit = g.part;
                    g.cohesion = std::max(0.0, g.cohesion - tb.cohesion_air_attack_loss);
                }
                g.part = after > 0.0 ? std::max(0.0, had - (struck ? lost : 0.0)) / after : g.est_part;
            }
            if (f.level == UnitLevel::U1) {
                double coh = 0.0;
                for (int j = 0; j < f.regiment_count; ++j) {
                    const Regiment& g = regs_[static_cast<std::size_t>(f.first_regiment + j)];
                    coh += g.part * g.cohesion;
                }
                f.unit.cohesion = std::min(1.0, std::max(0.0, coh));
            }
        }
        if (f.level == UnitLevel::U0 || t.regiment < 0) f.unit.cohesion = std::max(0.0, f.unit.cohesion - tb.cohesion_air_attack_loss * hit);
        ++profile_.air_strikes;
        Note(h, GroundNote::AirAttack, -1, static_cast<int>(fi), -1, f.base_establishment > 0.0 ? lost / f.base_establishment : 0.0);
        log_.back().regiment = t.regiment;
        log_.back().other = t.object;
        // F8.2: its artillery hit; the formation's staff has it by the artillery's report.
        if (t.artillery && tb.command_hit.on) PushHit(fi, h + tb.picture.own_delay_h, CommandHitKind::ArtilleryStruck);
        if (!f.spent) {
            if (f.unit.cohesion < tb.cohesion_break_below && f.contact_from_h >= 0.0) {
                Disperse(fi, h, f.cmdr, 1.0);
            } else {
                const std::uint8_t now = Crossings(fi);
                if ((now & ~f.crossed) != 0) WakeAfterReaction(f.cmdr, h, 0xA1A0000ull + fi);
                f.crossed = static_cast<std::uint8_t>(f.crossed | now);
                if (f.level == UnitLevel::U1) RegimentsAfterHour(fi, h);
            }
        }
        return lost;
    }

    // A march column of the air war's supply lines brought tied object k `gain` of its working share (tanks and men moving
    // up): its unit gains that times the object's share times the unit's strength at the war's start, up to the formation's
    // establishment at the war's start. Returns the strength brought.
    double Reinforce(std::size_t k, double gain, double h) {
        const TroopsTie& t = ties_[k];
        const std::size_t fi = static_cast<std::size_t>(t.formation);
        Formation& f = forms_[fi];
        if (!(gain > 0.0) || !(f.unit.strength > 0.0)) return 0.0;
        if (field_cycle_ && (cycle_[fi].cut || (f.spent && !cycle_[fi].gathered))) return 0.;
        Settle(fi, h);
        const double before = f.unit.strength;
        const double add = std::min(gain * t.share * t.unit_base, std::max(0.0, f.base_establishment - before));
        if (!(add > 0.0)) return 0.0;
        const double scale = 1.0 + add / before;
        ++strength_version_;
        if (field_cycle_) {
            const auto& r=cycle_[fi];
            const auto jobs=WorkshopJobs(fi);
            for (std::size_t j=0;j<f.holdings.size();++j) {
                auto& hd=f.holdings[j];
                const double room=std::max(0.,r.equipment[j]-hd.count-hd.repair-jobs[j]);
                hd.count+=std::min(room,hd.count*(scale-1.));
            }
            f.personnel=std::min(r.initial_people,f.personnel*scale);
        } else {
            for (Holding& g : f.holdings) g.count *= scale;
            f.personnel *= scale;
        }
        f.unit.strength = Strength(f);
        f.unit.establishment = std::max(f.unit.establishment, f.unit.strength);
        if (t.regiment >= 0) {
            const double after = f.unit.strength;
            for (int j = 0; j < f.regiment_count; ++j) {
                const std::size_t r = static_cast<std::size_t>(f.first_regiment + j);
                Regiment& g = regs_[r];
                g.part = (g.part * before + (static_cast<int>(r) == t.regiment ? after - before : 0.0)) / after;
            }
        }
        return field_cycle_?std::max(0.,f.unit.strength-before):add;
    }

    // A formation's supply (0-1) from its tied objects' stocks (the campaign's: F3.7); the combat reads it in its power.
    void SetSupply(std::size_t i, double supply) { forms_[i].unit.supply = std::min(1.0, std::max(0.0, supply))*FleetReadiness(i); }

    // NATO's fire support coordination line by the line's sector (F3.7): its depth beyond the base line as the corps last
    // drew it (the readers take off the line of contact's offset there); empty when the enemy draws none. FsclVersion moves
    // with every drawing.
    const std::vector<double>& Fscl() const { return fscl_m_; }
    std::uint64_t FsclVersion() const { return fscl_version_; }

private:
    enum class EventKind : std::uint8_t {
        Start, Crossed, DayEnd, Decide, LineBack, Arrive, Reformed, RaidNight, RaidEnd,
        ReportsDue, IntelDue, UnitReport, AxisReport, LineReport,  // the pictures' (F3.5)
        RegimentDecide, RegimentArrive,                            // U1's regiments' (F3.6)
        CommandHit                                                 // F8.2: a hit learned (flag 1), or worn off (flag 0)
    };
    static bool IsPictureEvent(EventKind k) {
        return k == EventKind::ReportsDue || k == EventKind::IntelDue || k == EventKind::UnitReport || k == EventKind::AxisReport ||
               k == EventKind::LineReport;
    }
    struct Event {
        double h = 0.0;
        std::uint32_t seq = 0;
        EventKind kind = EventKind::Start;
        int axis = -1;
        int who = -1;            // a commander (Decide, LineBack, RaidNight) or a formation (Arrive, Reformed)
        std::uint32_t gen = 0;   // Decide: the commander's decision it is (older ones are stale)
        Task task = Task::None;  // Arrive: what for
        // A report (F3.5): who = the formation (UnitReport) or the picture's side (AxisReport, LineReport, ReportsDue);
        // axis = the picture's side (UnitReport) or the axis (AxisReport); what it says, compiled at obs_h.
        double obs_h = 0.0;
        Vec3 contact{};
        bool located=false;
        double wing_m[2]={}, station_m=0.;
        double v0 = 0.0;   // UnitReport: the believed fraction; AxisReport: the depth
        double v1 = 0.0;   // UnitReport: the believed power; AxisReport: the pace
        double factor = 1.0;
        int sector = -1;
        std::uint8_t src = 0;      // a PictureSource
        std::uint8_t posture = 0;  // UnitReport: a Posture
        std::uint8_t flag = 0;     // UnitReport: out of the fight; AxisReport: counterattacked
    };
    struct Later {
        bool operator()(const Event& a, const Event& b) const { return a.h != b.h ? a.h > b.h : a.seq > b.seq; }
    };
    using Clock = std::chrono::steady_clock;
    enum : std::uint8_t { kCrossDegraded = 1, kCrossAsk = 2, kCrossAttackStop = 4, kCrossDefenceBreak = 8 };

    std::shared_ptr<const GroundWarData> data_;
    std::vector<Formation> forms_;
    std::vector<CommandTie> cp_ties_;  // F8.2
    std::vector<Axis> axes_;
    std::vector<GroundCommander> cmdrs_;
    int top_[2] = {-1, -1};  // ours, the enemy's
    std::vector<Event> queue_;  // a min-heap by (hour, sequence)
    std::uint32_t seq_ = 0;
    std::vector<double> shares_;       // by formation: 1 / the axes it defends this hour
    std::vector<double> loss_;         // by formation x axis: this hour's loss share from that axis
    std::vector<double> part_;         // by formation x axis: the share of its strength engaged there (defenders)
    std::vector<std::uint8_t> engaged_;  // by formation x axis: engaged on it this hour (1 security zone, 2 main zone, 3 attacking)
    std::vector<std::uint8_t> fought_;   // by formation: fought this hour
    std::vector<SectorResult> results_;
    std::vector<std::uint8_t> moved_;
    std::vector<AxisChoice> choices_;
    std::vector<double> reach_;        // by formation (F7.1): a counterattack candidate's hours from the order to the flank
    std::vector<std::pair<std::size_t, double>> counter_go_;  // a counterattack order's force and each one's hour there (scratch)
    std::vector<GroundLogEntry> log_;
    GroundPicture pictures_[2];  // ours, the enemy's (F3.5)
    std::vector<SitReport> sit_reports_;  // our side's reports and orders as compiled (F3.8)
    std::vector<SitAxis> sit_axes_;
    std::vector<SitOrder> sit_orders_;
    std::vector<SitAir> sit_air_;
    std::vector<SitIntel> sit_intel_;
    std::vector<SitIntelLine> sit_intel_lines_;
    bool crisis_dirty_ = false;
    airwar::Rng root_;
    double now_h_ = 0.0;
    double start_hour_ = 0.0;
    double security_zone_m_ = 0.0;
    double offensive_h_ = -1.0;  // when the plan's offensive started
    // U1 and the march (F3.6).
    std::vector<Regiment> regs_;
    std::vector<GroundCommander> rcmdrs_;  // one per regiment, its index the regiment's
    std::vector<double> rweight_;          // by regiment: scratch for an axis's shares (sized at Build)
    std::vector<double> rshare_;           // by regiment: scratch for the hour's shares
    std::shared_ptr<const nav::RoadGraph> roads_;  // the country's roads (null without a country map)
    nav::Anchors anchors_;                 // the country's towns and landmarks and the theatre's objects: a regiment's nearest
    nav::Mobility column_;                 // a column on the march: every road at the day's speed, the ground across country
    nav::Overlay overlay_;                 // the crossings whose bridges the air war has down
    nav::Overlay open_;                    // none down: the road as it was, where the cut leave no way round (version 0)
    nav::RouteCache routes_;
    struct JoinedBridge {
        std::size_t object = 0;  // the theatre's bridge
        std::string crossing;    // the road crossing it stands on
        bool down = false;
    };
    std::vector<JoinedBridge> bridges_;
    int player_sector_ = -1;
    // The air war's troops objects (F3.7).
    std::vector<TroopsTie> ties_;
    std::vector<int> tie_of_;              // by theatre object: its tie, -1 none
    std::uint64_t places_version_ = 0;
    std::uint64_t strength_version_ = 0;
    std::vector<double> fscl_m_;           // NATO's FSCL by sector, beyond the base line (empty: none drawn)
    std::uint64_t fscl_version_ = 0;
    bool fscl_dirty_ = false;
    const GroundEnv* env_ = nullptr;       // the hour's, while Step runs
    bool built_ = false;
    bool profiling_ = false;
    bool reverse_ = false;
    GroundProfile profile_;
    std::uint32_t order_counts_[kGroundOrderCount] = {};  // F6.1: the orders given, by kind (the tally's)
    double counter_ratio_sum_ = 0.0;                      // F7.1: our counterattacks' ordered ratios, summed (the tally's)
    // F8.1: the front's commander and the national command's reserve (-1 none: no block); the front's counterstrikes
    // ordered, their ratios summed and the best ratio he weighed (the tally's).
    int front_cdr_ = -1;
    int front_form_ = -1;
    int front_orders_ = 0;
    double front_ratio_sum_ = 0.0;
    double front_best_ratio_ = 0.0;

    static bool Fail(std::string* error, const std::string& m) {
        if (error != nullptr) *error = "ground war: " + m;
        return false;
    }

    const GroundDoctrineDef& Doctrine(Side s) const { return s == Side::Ours ? data_->ours.doctrine : data_->enemy.doctrine; }
    const command::OrderOfBattle& OobOf(Side s) const { return s == Side::Ours ? data_->ours.oob : data_->enemy.oob; }

    const GroundPlace* GarrisonOf(const std::string& id) const {
        const command::OrderOfBattle& oob = data_->enemy.oob;
        for (std::size_t k = 0; k < oob.units.size(); ++k) {
            if (oob.units[k].id == id && k < data_->enemy.garrisons.size()) return &data_->enemy.garrisons[k];
        }
        return nullptr;
    }

    int FindFormation(const std::string& id, Side side) const {
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (forms_[i].unit.id == id && forms_[i].unit.side == side) return static_cast<int>(i);
        }
        return -1;
    }

    void AddEnemy(const std::string& id) { AddFormation(data_->enemy.oob, id, Side::Enemy); }

    int AddFormation(const command::OrderOfBattle& oob, const std::string& id, Side side) {
        const int have = FindFormation(id, side);
        if (have >= 0) return have;
        const command::OobUnit* u = oob.Find(id);
        if (u == nullptr) return -1;
        Formation f;
        f.unit.id = id;
        f.unit.side = side;
        f.unit.state = UnitState::Reserve;
        f.name = u->name.empty() ? id : u->name;
        f.kind = u->kind;
        forms_.push_back(std::move(f));
        return static_cast<int>(forms_.size()) - 1;
    }

    // Whether `id` is another formation of the same side (its tree is its own).
    bool IsActor(const std::string& id, Side side, std::size_t except) const {
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (i != except && forms_[i].unit.side == side && forms_[i].unit.id == id) return true;
        }
        return false;
    }

    // Under `root` without passing through another actor's tree.
    bool InTree(const command::OrderOfBattle& oob, const command::OobUnit& u, const std::string& root, Side side, std::size_t self) const {
        for (const command::OobUnit* p = &u; p != nullptr; p = p->parent.empty() ? nullptr : oob.Find(p->parent)) {
            if (p->id == root) return true;
            if (IsActor(p->id, side, self)) return false;
        }
        return false;
    }

    void Equip(std::size_t i) {
        Formation& f = forms_[i];
        const GroundTables& t = data_->tables;
        const command::OrderOfBattle& oob = OobOf(f.unit.side);
        for (const command::OobUnit& u : oob.units) {
            if (!InTree(oob, u, f.unit.id, f.unit.side, i)) continue;
            f.personnel += static_cast<double>(u.personnel.Total());
            for (const std::pair<std::string, int>& e : u.equipment) {
                bool known = false;
                const double w = t.WeightOf(e.first, &known);
                if (!known || w <= 0.0) continue;
                const std::size_t wi = static_cast<std::size_t>(
                    std::lower_bound(t.weights.begin(), t.weights.end(), e.first,
                                     [](const std::pair<std::string, double>& a, const std::string& b) { return a.first < b; }) -
                    t.weights.begin());
                bool merged = false;
                for (Holding& h : f.holdings) {
                    if (h.weight == wi) {
                        h.count += static_cast<double>(e.second);
                        merged = true;
                    }
                }
                if (!merged) {
                    Holding h;
                    h.weight = wi;
                    h.count = static_cast<double>(e.second);
                    h.tank = t.IsTank(e.first);
                    f.holdings.push_back(h);
                }
            }
        }
        f.unit.strength = f.unit.establishment = Strength(f);
    }

    double Strength(const Formation& f) const {
        const GroundTables& t = data_->tables;
        double s = t.personnel_per_man * f.personnel;
        for (const Holding& h : f.holdings) s += t.weights[h.weight].second * h.count;
        return s;
    }

    // ---- the commanders, built once

    int CommanderOfUnit(const std::string& unit, Side side) const {
        for (std::size_t c = 0; c < cmdrs_.size(); ++c) {
            if (cmdrs_[c].side == side && cmdrs_[c].unit == unit) return static_cast<int>(c);
        }
        return -1;
    }

    // One commander per formation of `side` and per headquarters between them and the side's top (the lowest unit over
    // them all in its order of battle; with none, the first formation of the plan's main axis or of the deployment);
    // each answers to the nearest commander above him, the top to nobody. Written by hand where the data name him,
    // drawn from the pool otherwise.
    void BuildCommanders(Side side) {
        const command::OrderOfBattle& oob = OobOf(side);
        std::vector<std::size_t> mine;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (forms_[i].unit.side == side) mine.push_back(i);
        }
        if (mine.empty()) return;
        // The top: the lowest unit over every formation.
        std::string top;
        for (const command::OobUnit* p = oob.Find(forms_[mine.front()].unit.id); p != nullptr && top.empty();
             p = p->parent.empty() ? nullptr : oob.Find(p->parent)) {
            bool all = true;
            for (std::size_t i : mine) all = all && oob.Under(forms_[i].unit.id, p->id);
            if (all) top = p->id;
        }
        if (top.empty()) {
            const AxisDef* main = side == Side::Enemy ? data_->enemy.plan.MainAxis() : nullptr;
            top = main != nullptr && !main->first_echelon.empty() ? main->first_echelon.front() : forms_[mine.front()].unit.id;
        }
        const auto add = [&](const std::string& unit, int formation) { AddCommander(side, unit, formation); };
        for (std::size_t i : mine) {
            add(forms_[i].unit.id, static_cast<int>(i));
            forms_[i].cmdr = CommanderOfUnit(forms_[i].unit.id, side);
        }
        for (std::size_t i : mine) {
            if (!oob.Under(forms_[i].unit.id, top)) continue;
            const command::OobUnit* u = oob.Find(forms_[i].unit.id);
            for (const command::OobUnit* p = u == nullptr || u->parent.empty() ? nullptr : oob.Find(u->parent); p != nullptr;
                 p = p->parent.empty() ? nullptr : oob.Find(p->parent)) {
                add(p->id, -1);
                if (p->id == top) break;
            }
        }
        if (CommanderOfUnit(top, side) < 0) add(top, FindFormation(top, side));
        const int top_c = CommanderOfUnit(top, side);
        top_[side == Side::Ours ? 0 : 1] = top_c;
        for (std::size_t c = 0; c < cmdrs_.size(); ++c) {
            GroundCommander& g = cmdrs_[c];
            if (g.side != side) continue;
            g.top = static_cast<int>(c) == top_c;
            g.senior = -1;
            if (g.top) continue;
            const command::OobUnit* u = oob.Find(g.unit);
            for (const command::OobUnit* p = u == nullptr || u->parent.empty() ? nullptr : oob.Find(u->parent); p != nullptr && g.senior < 0;
                 p = p->parent.empty() ? nullptr : oob.Find(p->parent)) {
                g.senior = CommanderOfUnit(p->id, side);
            }
            if (g.senior < 0) g.senior = top_c;
        }
    }

    // A commander for `unit` of `side` (none if it has one): written by hand where the data name him, drawn from the pool
    // otherwise, his draw keyed by his index. The new one's index, or the one he had.
    int AddCommander(Side side, const std::string& unit, int formation) {
        const int have = CommanderOfUnit(unit, side);
        if (have >= 0) return have;
        const command::OrderOfBattle& oob = OobOf(side);
        const GroundCommandersDef& defs = side == Side::Ours ? data_->ours.commanders : data_->enemy.commanders;
        const command::OobUnit* u = oob.Find(unit);
        const std::string kind = u != nullptr ? u->kind : std::string("division");
        const std::size_t idx = cmdrs_.size();
        airwar::Rng r = root_.Fork(0xC0DE0000ull + (side == Side::Ours ? 0x10000ull : 0ull) + idx);
        GroundCommander c = DrawCommander(defs.pool, kind, r);
        for (const GroundCommanderDef& a : defs.authored) {
            if (a.unit != unit) continue;
            c.id = a.id;
            c.name = a.name;
            c.age = a.age;
            c.background = a.background;
            c.bio = a.bio;
            c.traits = a.traits;
            c.authored = true;
        }
        if (c.id.empty()) c.id = unit + "_cdr";
        c.unit = unit;
        c.side = side;
        c.formation = formation;
        cmdrs_.push_back(std::move(c));
        return static_cast<int>(idx);
    }

    // The national command's reserve (F8.1, 03 "As built: F8.1"): its formation, free for the front's commander alone, at
    // its home place and anchored there, out of every sector; its commander, and the front's commander over it (the
    // order of battle's `command`), who answers to nobody and is not the army's top. Appended after our commanders, so the
    // draws of every other commander are unchanged.
    bool AddFrontReserve(std::string* error) {
        const FrontReserveDef& fr = data_->ours.front_reserve;
        if (FindFormation(fr.unit, Side::Ours) >= 0) return Fail(error, "the front reserve '" + fr.unit + "' is in our deployment");
        const int fi = AddFormation(data_->ours.oob, fr.unit, Side::Ours);
        if (fi < 0) return Fail(error, "the front reserve '" + fr.unit + "' is not in " + data_->ours.oob_file);
        const std::size_t i = static_cast<std::size_t>(fi);
        Formation& f = forms_[i];
        f.role = DeployRole::Reserve;
        f.free = true;
        f.front = true;
        f.pos = fr.place.pos;
        f.anchor = fr.place.at;
        f.anchor_pos = fr.place.pos;
        Equip(i);
        forms_[i].base_establishment = forms_[i].unit.establishment;
        const int fc = AddCommander(Side::Ours, fr.command, -1);
        if (fc == top_[0] || cmdrs_[static_cast<std::size_t>(fc)].formation >= 0) {
            return Fail(error, "the front reserve's command '" + fr.command + "' is not over our army's top");
        }
        const int dc = AddCommander(Side::Ours, fr.unit, fi);
        forms_[i].cmdr = dc;
        GroundCommander& front = cmdrs_[static_cast<std::size_t>(fc)];
        front.front = true;
        front.top = false;
        front.senior = -1;
        front.formation = -1;
        cmdrs_[static_cast<std::size_t>(dc)].senior = fc;
        front_cdr_ = fc;
        front_form_ = fi;
        return true;
    }

    // Who runs an axis's security zone: the commander of the division (or brigade) holding its sector, the senior of a
    // regiment that holds it.
    int ZoneCommander(const Axis& x) const {
        for (int fi : x.defenders) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (f.cmdr < 0) continue;
            const GroundCommander& c = cmdrs_[static_cast<std::size_t>(f.cmdr)];
            if (f.kind == "regiment" && c.senior >= 0 && !cmdrs_[static_cast<std::size_t>(c.senior)].top) return c.senior;
            return f.cmdr;
        }
        return top_[0];
    }

    // A rebel line group's raid axis: straight in from its garrison's place on the line, as wide as the group's attack
    // frontage, as deep as the plan's raids (03 section 8).
    void AddRaidAxis(std::size_t fi, const GroundPlace& g, const airwar::LineOfContact& line, const airwar::TheatreDef& theatre,
                     const CountryMap* country) {
        const GroundTables& t = data_->tables;
        const GroundPlanDef& plan = data_->enemy.plan;
        Formation& f = forms_[fi];
        Axis x;
        x.id = "raid_" + f.unit.id;
        x.name = "the raid from " + f.name;
        x.raid = true;
        x.sector = f.first_sector;
        const std::size_t s = static_cast<std::size_t>(x.sector);
        x.along_m = std::min(std::max(line.Place(g.pos).along_m, line.Sector(s).from_m), line.Sector(s).to_m);
        x.objective_m = std::max(1000.0 * plan.raids.max_depth_km, 1000.0);
        const FrontageDef* fr = data_->enemy.doctrine.Frontage(f.kind, "attack");
        const double width_m = 1000.0 * (fr != nullptr && fr->width_km.hi > 0.0 ? fr->width_km.Mid() : t.breakthrough_width_km.Mid());
        x.half_width_m = 0.5 * width_m;
        x.taper_m = width_m;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            const Formation& o = forms_[i];
            if (o.unit.side != Side::Ours || !o.InSector(x.sector)) continue;
            if (o.role != DeployRole::FirstEchelon && o.role != DeployRole::FlankScreen) continue;
            x.defenders.push_back(static_cast<int>(i));
        }
        // The share of a defender's frontage the raid meets: its own width over the defender's run of sectors.
        double held_m = line.Sector(s).to_m - line.Sector(s).from_m;
        for (int di : x.defenders) {
            const Formation& o = forms_[static_cast<std::size_t>(di)];
            held_m = std::max(held_m, line.Sector(static_cast<std::size_t>(o.last_sector)).to_m - line.Sector(static_cast<std::size_t>(o.first_sector)).from_m);
        }
        x.raid_share = held_m > 0.0 ? std::min(1.0, width_m / held_m) : 1.0;
        AxisDef def;
        def.id = x.id;
        SampleAxis(x, def, line, theatre, country);
        x.zone_cdr = ZoneCommander(x);
        f.raid_axis = static_cast<int>(axes_.size());
        axes_.push_back(std::move(x));
    }

    // ---- U1's regiments (F3.6), built once

    // Each formation's regiments: its order of battle's children of a regiment's, brigade's or battalion's kind that are
    // not formations themselves and hold weighted equipment, each with its tree's strength as its share of theirs (the
    // formation's own troops, its headquarters and divisional units, go with them in proportion). A formation with fewer
    // than two that hold tanks stays an actor at U0 whatever its sector (our regiments against the rebels are their own).
    // The first echelon: as many as its frontage takes at the regiment's (ours by its defence's, the enemy's by the
    // breakthrough's at the regiment's attack frontage), at least one, one kept back; in the order of battle's order. A
    // commander for each, drawn from his side's pool keyed by the regiment.
    void BuildRegiments(const airwar::LineOfContact& line) {
        const GroundTables& t = data_->tables;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            const command::OrderOfBattle& oob = OobOf(f.unit.side);
            const std::size_t first = regs_.size();
            double total = 0.0;
            int manoeuvre = 0;
            for (const command::OobUnit& u : oob.units) {
                if (u.parent != f.unit.id || IsActor(u.id, f.unit.side, i)) continue;
                if (u.kind != "regiment" && u.kind != "brigade" && u.kind != "battalion") continue;
                double str = 0.0;
                bool tanks = false;
                for (const command::OobUnit& v : oob.units) {
                    if (!oob.Under(v.id, u.id)) continue;
                    str += StrengthOfUnit(t, v);
                    for (const std::pair<std::string, int>& e : v.equipment) tanks = tanks || (e.second > 0 && t.IsTank(e.first));
                }
                if (!(str > 0.0)) continue;
                Regiment r;
                r.id = u.id;
                r.name = u.name.empty() ? u.id : u.name;
                r.kind = u.kind;
                r.formation = static_cast<int>(i);
                r.support = !tanks;
                r.est_part = str;
                regs_.push_back(std::move(r));
                total += str;
                manoeuvre += tanks ? 1 : 0;
            }
            if (manoeuvre < 2 || !(total > 0.0)) {
                regs_.resize(first);
                continue;
            }
            f.first_regiment = static_cast<int>(first);
            f.regiment_count = static_cast<int>(regs_.size() - first);
            const int up = FirstEchelonCount(f, regs_[first].kind, manoeuvre, line);
            int placed = 0;
            for (std::size_t k = first; k < regs_.size(); ++k) {
                Regiment& r = regs_[k];
                r.est_part /= total;
                r.part = r.est_part;
                if (!r.support) r.first = placed++ < up;
                r.state = r.first || r.support ? UnitState::InLine : UnitState::Reserve;
                const GroundCommandersDef& defs = f.unit.side == Side::Ours ? data_->ours.commanders : data_->enemy.commanders;
                airwar::Rng rng = root_.Fork(0x5E6C000000ull + k);
                GroundCommander c = DrawCommander(defs.pool, r.kind, rng);
                c.id = r.id + "_cdr";
                c.unit = r.id;
                c.side = f.unit.side;
                c.formation = -1;
                c.senior = f.cmdr;
                r.cmdr = static_cast<int>(rcmdrs_.size());
                rcmdrs_.push_back(std::move(c));
            }
        }
    }

    int FirstEchelonCount(const Formation& f, const std::string& kind, int manoeuvre, const airwar::LineOfContact& line) const {
        const GroundDoctrineDef& d = Doctrine(f.unit.side);
        double width_km = data_->tables.breakthrough_width_km.Mid();
        const FrontageDef* fr = d.Frontage(kind, "attack");
        double per_km = fr != nullptr ? fr->width_km.Mid() : 0.0;
        if (f.unit.side == Side::Ours && f.first_sector >= 0) {
            width_km = (line.Sector(static_cast<std::size_t>(f.last_sector)).to_m - line.Sector(static_cast<std::size_t>(f.first_sector)).from_m) / 1000.0;
            fr = d.Frontage(kind, "defence");
            per_km = fr != nullptr ? fr->width_km.hi : 0.0;
        }
        int k = per_km > 0.0 ? static_cast<int>(std::ceil(width_km / per_km - 1e-9)) : (manoeuvre + 1) / 2;
        return std::max(1, std::min(k, manoeuvre - 1));
    }

    // The country's roads as the route service's graph, the anchors a regiment may stand at, a column's mobility, and the
    // theatre's bridges joined to the road crossings they stand on (within 100 m, as the mission's session joins them).
    void BuildRoads(const airwar::TheatreDef& theatre, const CountryMap* country) {
        const GroundTables& t = data_->tables;
        column_.id = "ground_war_column";
        column_.name = "a column on the march (the ground war's)";
        const double road_mps = t.road_day_kmh.Mid() / 3.6;
        column_.road_mps = {road_mps, road_mps, road_mps};
        column_.cross_country_mps = t.cross_country_kmh.Mid() / 3.6;
        column_.night_factor = t.road_day_kmh.Mid() > 0.0 ? std::min(1.0, t.road_night_kmh.Mid() / t.road_day_kmh.Mid()) : 1.0;
        if (country == nullptr) return;
        roads_ = std::make_shared<const nav::RoadGraph>(nav::RoadGraph::ForCountry(country->Def()));
        terrain_=std::make_shared<const MarchTerrain>(country->Def(),*roads_);
        anchors_.AddCountry(country->Def());
        anchors_.AddTheatre(theatre);
        for (std::size_t o = 0; o < theatre.objects.size(); ++o) {
            if (theatre.objects[o].kind != airwar::ObjectKind::Bridge) continue;
            double d = 0.0;
            const nav::NavCrossing* c = roads_->NearestCrossing({theatre.objects[o].pos.x, theatre.objects[o].pos.y}, &d);
            if (c == nullptr || d > kBridgeOnCrossingM) continue;
            JoinedBridge b;
            b.object = o;
            b.crossing = c->id;
            bridges_.push_back(b);
        }
    }

    static constexpr double kBridgeOnCrossingM = 100.0;  // sam3d: a theatre bridge on the road crossing this near (mission_session.hpp's)
    static constexpr double kBridgeStanding = 0.5;       // a bridge carries traffic at this function or more (Advance's crossing)
    static constexpr double kFresherBy = 0.05;           // sam3d: a relief at least this much stronger (of its establishment) than the relieved
    static constexpr double kNoRoadNearM = 6000.0;       // sam3d: an anchor farther than this from the map's roads has none (2 x a route's link)
    static constexpr double kFirstEchelonDepthM = 3000.0;   // a first-echelon battalion's depth, up to 3 km (vr_poltikovic_1984 p. 96)
    static constexpr double kSecondEchelonDepthM = 12000.0; // a regiment's depth in defence, up to 12 km (vr_poltikovic_1984 p. 96)

    // Our army's reserve (the deployment's reserve role) held back out of the line (F7.1, 03 section 5.2): at its deployment
    // place's station along the line, `depth_m` behind it; it marches from the anchor nearest there (none without a map).
    void HoldReserve(double depth_m, const airwar::LineOfContact& line) {
        for (Formation& f : forms_) {
            if (f.unit.side != Side::Ours || f.role != DeployRole::Reserve || f.front) continue;
            const double along = line.Place(f.pos).along_m;
            f.pos = line.PointAt(along) + line.InwardNormal(along) * depth_m;
            const nav::Anchor* an = NearestAnchor(f.pos);
            if (an == nullptr) continue;
            f.anchor = an->id;
            f.anchor_pos = Vec3(an->at.east_m, an->at.north_m, 0.0);
        }
    }

    // The anchor nearest a point (a regiment's place), "" with none (no country map).
    const nav::Anchor* NearestAnchor(const Vec3& p) const {
        const nav::Anchor* best = nullptr;
        double best_d = 1e300;
        for (const nav::Anchor& a : anchors_.All()) {
            if (a.kind == "position") continue;
            const double d = std::hypot(a.at.east_m - p.x, a.at.north_m - p.y);
            if (d < best_d) {
                best_d = d;
                best = &a;
            }
        }
        return best;
    }

    // A formation's regiments' stations along the line, their places and anchors: ours on its sectors' run, the enemy's on
    // its axis's breakthrough frontage; the first echelon's split equally, the second echelon and support behind the
    // whole run. A formation with no run (a reserve, an echelon not yet committed) keeps what its regiments had.
    void AssignStations(std::size_t fi, const airwar::LineOfContact& line) {
        const Formation& f = forms_[fi];
        if (f.regiment_count == 0) return;
        double from = 0.0, to = 0.0, depth = 0.0;
        Deployment deployment;
        double sign = 1.0;  // into our country
        if (f.unit.side == Side::Ours && f.first_sector >= 0) {
            from = line.Sector(static_cast<std::size_t>(f.first_sector)).from_m;
            to = line.Sector(static_cast<std::size_t>(f.last_sector)).to_m;
        } else {
            const int a = f.unit.side == Side::Enemy ? f.axis : f.task_axis;
            if (a < 0) return;
            const Axis& x = axes_[static_cast<std::size_t>(a)];
            from = x.along_m - x.half_width_m;
            to = x.along_m + x.half_width_m;
            depth = x.depth_m;
            if (f.unit.side == Side::Enemy) {
                sign = -1.0;
                deployment=EnemyLayout(fi,&x,line);
                if (deployment.role!=FrontRole::None) {
                    from=deployment.band.lo;
                    to=deployment.band.hi;
                }
            }
        }
        int up = 0;
        for (int k = 0; k < f.regiment_count; ++k) up += regs_[static_cast<std::size_t>(f.first_regiment + k)].first ? 1 : 0;
        const double w = up > 0 ? (to - from) / up : (to - from);
        int slot = 0;
        for (int k = 0; k < f.regiment_count; ++k) {
            Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
            if (r.relief_for >= 0) continue;  // on the march: it takes its new place when it arrives
            if (deployment.role!=FrontRole::None) {
                const Strip strip=RegimentStrip(f,f.first_regiment+k,deployment.band);
                r.from_m=strip.lo;
                r.to_m=strip.hi;
            } else if (r.first) {
                r.from_m = from + w * slot;
                r.to_m = r.from_m + w;
                ++slot;
            } else {
                r.from_m = from;
                r.to_m = to;
            }
            const double mid = 0.5 * (r.from_m + r.to_m);
            const double base = f.unit.side == Side::Ours ? std::max(depth, line.Offset(mid)) :
                deployment.role!=FrontRole::None ? line.Offset(mid)-deployment.setback : depth;
            const double back = r.first ? kFirstEchelonDepthM : kSecondEchelonDepthM;
            r.pos = line.PointAt(mid) + line.InwardNormal(mid) * (base + sign * back);
            const nav::Anchor* an = NearestAnchor(r.pos);
            r.anchor = an != nullptr ? an->id : std::string();
        }
    }

    // A formation arrived on an axis stands at the anchor of its route on its side of the fight (if it has one).
    void MoveAnchor(Formation& f, std::size_t a) {
        const AxisAnchor* an = AxisAnchorFor(a, f.unit.side);
        if (an == nullptr) return;
        f.anchor = an->id;
        f.anchor_pos = an->pos;
    }

    // ---- the air war's troops objects (F3.7)

    // Each theatre troops object whose owner in our order of battle is one of our formations or under it (the nearest such
    // formation over it), to the formation's regiment over the owner where it has one; the shares and the centres after.
    void TieTroops(const airwar::TheatreDef& theatre, const airwar::LineOfContact& line) {
        ties_.clear();
        tie_of_.assign(theatre.objects.size(), -1);
        const command::OrderOfBattle& oob = data_->ours.oob;
        for (std::size_t i = 0; i < theatre.objects.size(); ++i) {
            const airwar::TheatreObject& o = theatre.objects[i];
            if (o.kind != airwar::ObjectKind::Troops || o.decoy) continue;
            const command::OobUnit* owner = oob.OwnerOfObject(o.id);
            if (owner == nullptr) continue;
            int fi = -1;
            for (const command::OobUnit* u = owner; u != nullptr && fi < 0; u = u->parent.empty() ? nullptr : oob.Find(u->parent)) {
                fi = FindFormation(u->id, Side::Ours);
            }
            if (fi < 0) continue;
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            TroopsTie t;
            t.object = static_cast<int>(i);
            t.formation = fi;
            for (int k = 0; k < f.regiment_count && t.regiment < 0; ++k) {
                if (oob.Under(owner->id, regs_[static_cast<std::size_t>(f.first_regiment + k)].id)) t.regiment = f.first_regiment + k;
            }
            t.artillery = t.regiment >= 0 ? regs_[static_cast<std::size_t>(t.regiment)].support : !(f.Tanks() > 0.0);
            t.home = o.pos;
            if (!line.Empty()) {
                const airwar::FrontPlace pl = line.Place(o.pos);
                t.home_depth_m = pl.side * pl.distance_m;
            }
            tie_of_[i] = static_cast<int>(ties_.size());
            ties_.push_back(t);
        }
        for (TroopsTie& t : ties_) {
            int same = 0, mine = 0;
            Vec3 c;
            for (const TroopsTie& u : ties_) {
                if (u.formation != t.formation) continue;
                ++mine;
                c += u.home;
                if (u.regiment == t.regiment) ++same;
            }
            t.share = 1.0 / static_cast<double>(std::max(1, same));
            t.centre = c * (1.0 / static_cast<double>(std::max(1, mine)));
            const Formation& f = forms_[static_cast<std::size_t>(t.formation)];
            t.unit_base = t.regiment >= 0 ? regs_[static_cast<std::size_t>(t.regiment)].est_part * f.base_establishment : f.base_establishment;
        }
        // F8.2: each formation's own command posts (its own unit's, not a unit's under it), with the block only.
        cp_ties_.clear();
        if (!data_->tables.command_hit.on) return;
        for (std::size_t i = 0; i < theatre.objects.size(); ++i) {
            const airwar::TheatreObject& o = theatre.objects[i];
            if ((o.kind != airwar::ObjectKind::CommandPost && o.kind != airwar::ObjectKind::Headquarters) || o.decoy) continue;
            const command::OobUnit* owner = oob.OwnerOfObject(o.id);
            const int fi = owner != nullptr ? FindFormation(owner->id, Side::Ours) : -1;
            if (fi < 0) continue;
            CommandTie c;
            c.object = static_cast<int>(i);
            c.formation = fi;
            cp_ties_.push_back(c);
        }
    }

    // F8.2: the formation's command posts as its staff sees them at the hour's start: a working share fallen since is a
    // strike on it, and the staff there knows it at once.
    void CommandPostsSeen(double h, const GroundEnv& env) {
        if (cp_ties_.empty() || env.truth == nullptr) return;
        for (CommandTie& c : cp_ties_) {
            if (static_cast<std::size_t>(c.object) >= env.truth->size()) continue;
            const double fn = (*env.truth)[static_cast<std::size_t>(c.object)].function;
            if (c.seen >= 0.0 && fn < c.seen - 1e-9) HitLearned(static_cast<std::size_t>(c.formation), h, CommandHitKind::CommandPost);
            c.seen = fn;
        }
    }

    void PushHit(std::size_t i, double at, CommandHitKind what) {
        Event e;
        e.h = at;
        e.seq = seq_++;
        e.kind = EventKind::CommandHit;
        e.who = static_cast<int>(i);
        e.src = static_cast<std::uint8_t>(what);
        e.flag = 1;
        queue_.push_back(e);
        std::push_heap(queue_.begin(), queue_.end(), Later());
    }

    // F8.2: the formation's staff learns its command post or artillery hit at h: judged against the doctrine's 3/4 line
    // (hq_hit_ineffective_below, mt_stashek_losses p. 7) until command is restored: the command post's in its doctrine's
    // restore_control_h (ours; mt_stashek_losses), the artillery's in command_hit.artillery_restore_h (a game value), drawn
    // per hit. A line crossed by it wakes its commander. Only the lines' doctrine has the line; a formation out of the
    // fight has its staff back by the time it re-forms.
    void HitLearned(std::size_t i, double h, CommandHitKind what) {
        Formation& f = forms_[i];
        const GroundDoctrineDef& d = Doctrine(f.unit.side);
        if (f.spent || d.effectiveness.kind != EffectivenessKind::Lines) return;
        const CommandHitTables& ch = data_->tables.command_hit;
        const ValueRange r = what == CommandHitKind::CommandPost && d.restore_control_h.hi > 0.0 ? d.restore_control_h : ch.artillery_restore_h;
        const int n = f.hits[0] + f.hits[1] + f.hits[2];
        const double u = root_.Fork(0xC0A1100000000000ull ^ (static_cast<std::uint64_t>(i + 1) << 24) ^ static_cast<std::uint64_t>(n)).Uniform();
        const double until = h + r.At(u);
        ++f.hits[static_cast<std::size_t>(what)];
        Note(h, GroundNote::CommandHit, AxisOfFormation(i), static_cast<int>(i), -1, until - h);
        log_.back().other = static_cast<int>(what);
        if (until > f.hit_until_h) {
            f.hit_until_h = until;
            Event e;
            e.h = until;
            e.seq = seq_++;
            e.kind = EventKind::CommandHit;
            e.who = static_cast<int>(i);
            e.flag = 0;
            queue_.push_back(e);
            std::push_heap(queue_.begin(), queue_.end(), Later());
        }
        const std::uint8_t now = Crossings(i);
        if ((now & ~f.crossed) != 0) WakeAfterReaction(f.cmdr, h, 0xC0A1200000ull + i);
        f.crossed = static_cast<std::uint8_t>(f.crossed | now);
    }

    // F8.2: command restored. A formation that did not ask is under its ask line again only by its own count, so a later
    // fall under it wakes its commander as before.
    void HitWornOff(std::size_t i) {
        Formation& f = forms_[i];
        if (HitKnown(i) || f.asked || f.spent) return;
        if ((Crossings(i) & kCrossAsk) == 0) f.crossed = static_cast<std::uint8_t>(f.crossed & ~kCrossAsk);
    }

    // NATO's corps draws its FSCL by sector (fm_101_5_1_1980 p. 1-49; fm_6_20_1977 p. D-5; ota_1987_fofa pp. 78-79): in
    // defence the doctrine's band's middle beyond the line of contact (the sector's deepest station); where its attack goes
    // on, on the next terrain line beyond the day's objective (the axis's depth and a day at its breakthrough cap, short of
    // its objective): the first river its route crosses within fscl_terrain_reach_km beyond it, else the band's middle
    // beyond it. Kept as depths beyond the base line.
    void DrawFscl(const airwar::LineOfContact& line) {
        fscl_dirty_ = false;
        const GroundDoctrineDef& d = data_->enemy.doctrine;
        if (!d.has_fscl) return;
        const double band = 1000.0 * d.fscl_defence_km.Mid();
        fscl_m_.assign(line.SectorCount(), 0.0);
        for (std::size_t s = 0; s < line.SectorCount(); ++s) fscl_m_[s] = SectorDepth(line, s) + band;
        for (const Axis& x : axes_) {
            if (x.raid || x.status != AxisStatus::Attacking || x.sector < 0) continue;
            const double day = std::min(x.objective_m, x.depth_m + 1000.0 * d.caps.breakthrough_km_per_day);
            double at = day + band;
            for (const RiverOnAxis& r : x.rivers) {
                if (r.depth_m > day && r.depth_m <= day + 1000.0 * d.fscl_terrain_reach_km) at = std::min(at, r.depth_m);
            }
            double& v = fscl_m_[static_cast<std::size_t>(x.sector)];
            v = std::max(v, at);
        }
        ++fscl_version_;
    }

    // ---- U1's level: up at once when needed, down after the margin (03 section 3.3)

    // In the player's sector or one either side: holding a sector there, attacking or marching on an axis there, or an
    // echelon planned for one.
    bool InPlayerArea(std::size_t i) const {
        if (player_sector_ < 0) return false;
        const Formation& f = forms_[i];
        if (f.spent || f.regiment_count == 0) return false;
        const int n = data_->tables.levels_neighbours;
        const auto near_ps = [this, n](int s) { return s >= 0 && std::abs(s - player_sector_) <= n; };
        if (f.first_sector >= 0) {
            for (int s = f.first_sector; s <= f.last_sector; ++s) {
                if (near_ps(s)) return true;
            }
        }
        for (int a : {f.axis, f.task_axis, f.raid_axis, f.second ? f.plan_axis : -1}) {
            if (a >= 0 && near_ps(axes_[static_cast<std::size_t>(a)].sector)) return true;
        }
        return false;
    }

    void Levels(double h, const airwar::LineOfContact& line) {
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            if (f.regiment_count == 0) continue;
            if (InPlayerArea(i)) {
                f.out_of_need_h = -1.0;
                if (f.level == UnitLevel::U0) GoUp(i, h, line);
            } else if (f.level == UnitLevel::U1) {
                if (f.out_of_need_h < 0.0) f.out_of_need_h = h;
                if (h - f.out_of_need_h >= data_->tables.levels_down_after_h - 1e-9) GoDown(i, h);
            }
        }
    }

    // Up: its regiments take the formation's cohesion (U0 kept one for all), their stations, places and postures; their
    // shares of its strength are as they were (they stood still at U0).
    void GoUp(std::size_t i, double h, const airwar::LineOfContact& line) {
        Settle(i, h);
        Formation& f = forms_[i];
        f.level = UnitLevel::U1;
        ++f.ups;
        ++profile_.level_changes;
        for (int k = 0; k < f.regiment_count; ++k) regs_[static_cast<std::size_t>(f.first_regiment + k)].cohesion = f.unit.cohesion;
        AssignStations(i, line);
        RegimentPostures(i);
        Order(h, GroundOrder::LevelUp, f.cmdr, static_cast<int>(i), AxisOfFormation(i), static_cast<double>(player_sector_));
    }

    // Down: the formation keeps its strength (the regiments' sum), its cohesion (their mean by strength), its posture and
    // place; its regiments keep their shares, stations and places, standing still until it comes up again.
    void GoDown(std::size_t i, double h) {
        Settle(i, h);
        Formation& f = forms_[i];
        f.level = UnitLevel::U0;
        f.out_of_need_h = -1.0;
        ++profile_.level_changes;
        Order(h, GroundOrder::LevelDown, f.cmdr, static_cast<int>(i), AxisOfFormation(i), static_cast<double>(player_sector_));
    }

    // Its regiments' postures and states from the formation's: the first echelon and support as the formation, the second
    // echelon behind in hasty defence (or withdrawing with it), a regiment marching to a relief on the march.
    void RegimentPostures(std::size_t i) {
        const Formation& f = forms_[i];
        for (int k = 0; k < f.regiment_count; ++k) {
            Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
            if (r.relief_for >= 0) {
                r.state = UnitState::March;
                continue;
            }
            const bool behind = !r.first && !r.support;
            r.posture = behind && f.unit.posture != Posture::Withdrawal ? Posture::HastyDefence : f.unit.posture;
            r.state = f.spent ? f.unit.state : (behind ? UnitState::Reserve : UnitState::InLine);
        }
    }

    // ---- U1's share of the formation's losses

    // Whether a regiment's stations meet the axis's breakthrough frontage (one with none, or the enemy's first echelon on
    // its own axis, meets it).
    bool Meets(const Regiment& r, const Formation& f, const Axis& x) const {
        if (!r.first) return false;
        if (f.unit.side == Side::Enemy || r.to_m <= r.from_m) return true;
        return r.from_m < x.along_m + x.half_width_m && r.to_m > x.along_m - x.half_width_m;
    }

    // A regiment's weight in the share of an axis's losses: the one the axis meets hit_weight, the rest of the first
    // echelon 1, support (the artillery) and the second echelon support_weight (out of contact: fire reaches it), one on
    // the march to a relief 1; in the security zone (`zone` 1) only the covering regiment, the one the axis meets.
    double Multiplier(const Regiment& r, const Formation& f, const Axis& x, std::uint8_t zone) const {
        const GroundTables& t = data_->tables;
        if (r.relief_for >= 0) return zone == 1 ? 0.0 : 1.0;
        if (r.support || !r.first) return zone == 1 ? 0.0 : t.levels_support_weight;
        const bool meets = Meets(r, f, x);
        if (zone == 1) return meets ? 1.0 : 0.0;
        return meets ? t.levels_hit_weight : 1.0;
    }

    // The hour's loss of a formation at U1 (from `before` to `after`) shared out among its regiments, axis by axis in
    // proportion to what each axis cost it; each regiment's cohesion falls with its own loss and is regained at the daily
    // rate; the formation's cohesion is their mean by strength. Its strength is untouched: the shares sum to 1.
    void ShareOut(std::size_t i, double before, double after) {
        const GroundTables& t = data_->tables;
        Formation& f = forms_[i];
        const std::size_t na = axes_.size();
        const std::size_t r0 = static_cast<std::size_t>(f.first_regiment);
        const std::size_t n = static_cast<std::size_t>(f.regiment_count);
        double* q = rshare_.data() + r0;
        double* u = rweight_.data() + r0;
        std::fill(q, q + n, 0.0);
        double csum = 0.0;
        for (std::size_t a = 0; a < na; ++a) {
            const std::uint8_t z = engaged_[i * na + a];
            if (z == 0) continue;
            const double c = z == 3 ? results_[a].attacker_loss : results_[a].defender_loss * part_[i * na + a];
            if (!(c > 0.0)) continue;
            const Axis& x = axes_[a];
            double usum = 0.0;
            for (std::size_t k = 0; k < n; ++k) {
                const Regiment& r = regs_[r0 + k];
                u[k] = r.part * Multiplier(r, f, x, z);
                usum += u[k];
            }
            if (!(usum > 0.0)) {
                // No regiment meets it in the security zone: the first echelon's nearest to the axis covers it.
                std::size_t best = n;
                double best_d = 1e300;
                for (std::size_t k = 0; k < n; ++k) {
                    const Regiment& r = regs_[r0 + k];
                    u[k] = 0.0;
                    if (!r.first) continue;
                    const double d = std::fabs(0.5 * (r.from_m + r.to_m) - x.along_m);
                    if (d < best_d) {
                        best_d = d;
                        best = k;
                    }
                }
                for (std::size_t k = 0; k < n; ++k) u[k] = best < n ? (k == best ? regs_[r0 + k].part : 0.0) : regs_[r0 + k].part;
                usum = 0.0;
                for (std::size_t k = 0; k < n; ++k) usum += u[k];
                if (!(usum > 0.0)) continue;
            }
            for (std::size_t k = 0; k < n; ++k) q[k] += c * u[k] / usum;
            csum += c;
        }
        const double lost = std::max(0.0, before - after);
        double total = 0.0;
        for (std::size_t k = 0; k < n; ++k) {
            Regiment& r = regs_[r0 + k];
            const double had = r.part * before;
            const double share = csum > 0.0 ? q[k] / csum : r.part;
            const double left = std::max(0.0, had - share * lost);
            const double lf = had > 0.0 ? 1.0 - left / had : 0.0;
            r.cohesion = std::min(1.0, std::max(0.0, r.cohesion + t.cohesion_recovery_per_day / 24.0 - t.cohesion_loss_per_strength_loss * lf));
            u[k] = left;  // its strength now (scratch)
            total += left;
        }
        double coh = 0.0;
        for (std::size_t k = 0; k < n; ++k) {
            Regiment& r = regs_[r0 + k];
            r.part = total > 0.0 ? u[k] / total : r.est_part;
            coh += r.part * r.cohesion;
        }
        f.unit.cohesion = std::min(1.0, std::max(0.0, coh));
    }

    // The lines and breakpoints a regiment is under now (by its own count: its share of its formation's).
    std::uint8_t RegimentCrossings(std::size_t k) const {
        const Regiment& r = regs_[k];
        const Formation& f = forms_[static_cast<std::size_t>(r.formation)];
        const EffectivenessDef& e = Doctrine(f.unit.side).effectiveness;
        const double frac = RegimentFraction(k);
        std::uint8_t c = 0;
        if (e.kind == EffectivenessKind::Lines) {
            const double ask = AskWithdrawLineOf(data_->tables, e, rcmdrs_[static_cast<std::size_t>(r.cmdr)].traits);
            if (frac < e.degraded_below) c = static_cast<std::uint8_t>(c | kCrossDegraded);
            if (frac < ask) c = static_cast<std::uint8_t>(c | kCrossAsk);
        } else {
            if (1.0 - frac >= f.attack_stop) c = static_cast<std::uint8_t>(c | kCrossAttackStop);
            if (1.0 - frac >= f.defence_break) c = static_cast<std::uint8_t>(c | kCrossDefenceBreak);
        }
        return c;
    }

    // A keyed draw for a regiment's commander (order-free, apart from the formations' commanders' keys).
    double RegimentDraw(std::size_t k, std::uint64_t salt) const {
        const std::uint64_t key = 0x5E61500000000000ull ^ (static_cast<std::uint64_t>(k + 1) << 32) ^
                                  (static_cast<std::uint64_t>(rcmdrs_[static_cast<std::size_t>(regs_[k].cmdr)].decisions) << 8) ^ salt;
        return root_.Fork(key).Uniform();
    }
    double RegimentReaction(std::size_t k, std::uint64_t salt) const {
        const GroundCommander& g = rcmdrs_[static_cast<std::size_t>(regs_[k].cmdr)];
        return DecideHoursOf(data_->tables, g.echelon, false, g.traits, RegimentDraw(k, salt));
    }

    // After a U1 formation's hour of fighting: a regiment that crossed a line decides after its reaction time.
    void RegimentsAfterHour(std::size_t i, double h1) {
        const Formation& f = forms_[i];
        for (int j = 0; j < f.regiment_count; ++j) {
            const std::size_t k = static_cast<std::size_t>(f.first_regiment + j);
            Regiment& r = regs_[k];
            if (r.support) {
                // F8.2: the artillery's losses in the fighting past command_hit.support_hit_below of its own: its artillery
                // hit, the formation's staff has it by the regiment's report (once).
                const CommandHitTables& ch = data_->tables.command_hit;
                if (ch.on && (r.crossed & kCrossDegraded) == 0 && RegimentFraction(k) < ch.support_hit_below) {
                    r.crossed = static_cast<std::uint8_t>(r.crossed | kCrossDegraded);
                    PushHit(i, h1 + data_->tables.picture.own_delay_h, CommandHitKind::ArtilleryFought);
                }
                continue;
            }
            const std::uint8_t now = RegimentCrossings(k);
            if ((now & ~r.crossed) != 0) Push(h1 + RegimentReaction(k, 0x5000ull + now), EventKind::RegimentDecide, -1, static_cast<int>(k));
            r.crossed = static_cast<std::uint8_t>(r.crossed | now);
        }
    }

    // A regiment's commander on his unit (the doctrine's lines or breakpoints, as the formation's): under the ask line (or
    // past the defence breakpoint), in the first echelon with no relief coming, he asks his formation's commander to relieve
    // him; under the degraded line (or past the attack breakpoint) he reports. Each goes into his side's picture as his
    // formation's report (F3.5), and the ask wakes his commander.
    void RegimentDecide(std::size_t k, double h) {
        Regiment& r = regs_[k];
        const std::size_t fi = static_cast<std::size_t>(r.formation);
        const Formation& f = forms_[fi];
        if (f.spent || f.level != UnitLevel::U1 || r.support) return;
        ++rcmdrs_[static_cast<std::size_t>(r.cmdr)].decisions;
        ++profile_.regiment_decisions;
        const bool ask = (r.crossed & (kCrossAsk | kCrossDefenceBreak)) != 0;
        const bool report = (r.crossed & (kCrossDegraded | kCrossAttackStop)) != 0;
        const double frac = RegimentFraction(k);
        const int on = AxisOfFormation(fi);
        if (ask && !r.asked && r.first && r.relieved_by < 0) {
            r.asked = true;
            r.asked_h = h;
            RegimentOrder(h, GroundOrder::RegimentAsked, f.cmdr, fi, on, static_cast<int>(k), -1, frac);
            ReportAtOnce(fi, h, on, SitCause::Asked);
            WakeAfterReaction(f.cmdr, h, 0x5E62000000ull + k);
        } else if (report && !r.reported) {
            r.reported = true;
            RegimentOrder(h, GroundOrder::RegimentReported, f.cmdr, fi, on, static_cast<int>(k), -1, frac);
            ReportAtOnce(fi, h, on, SitCause::Reported);
        }
    }

    // A formation's commander at U1: each regiment of his first echelon that asked is relieved by the freshest of his
    // second echelon (kFresherBy stronger at least, by his own count), which marches to it on the roads within the sector;
    // with none fresher it holds.
    bool scheduled_relief_=false;
    std::map<std::size_t,double> rested_h_;
public:
    void ScheduledRelief(bool enabled) { scheduled_relief_=enabled; }
private:
    void Rotate(int c, double h, const airwar::LineOfContact& line) {
        if (local_relief_) return; // both detail levels use the same physical handover
        const int formation = cmdrs_[static_cast<std::size_t>(c)].formation;
        if (formation < 0) return;
        const std::size_t fi = static_cast<std::size_t>(formation);
        const Formation& f = forms_[fi];
        if (f.spent || f.level != UnitLevel::U1) return;
        bool placed = false;
        for (int j = 0; j < f.regiment_count; ++j) {
            const std::size_t a = static_cast<std::size_t>(f.first_regiment + j);
            const bool routine=scheduled_relief_ && f.unit.side==Side::Ours && f.unit.state==UnitState::InLine &&
                h-rested_h_[a]>=48.+24.*cmdrs_[static_cast<std::size_t>(c)].traits.rigidity;
            if ((!regs_[a].asked && !routine) || !regs_[a].first || regs_[a].relieved_by >= 0) continue;
            int best = -1;
            double best_frac = routine ? std::max(.6,RegimentFraction(a)-.05) : RegimentFraction(a) + kFresherBy;
            for (int m = 0; m < f.regiment_count; ++m) {
                const std::size_t b = static_cast<std::size_t>(f.first_regiment + m);
                const Regiment& rb = regs_[b];
                if (rb.support || rb.first || rb.relief_for >= 0 || rb.relieved_by >= 0) continue;
                if (routine && h-rested_h_[b]<12.) continue;
                const double fr = RegimentFraction(b);
                if (fr > best_frac) {
                    best_frac = fr;
                    best = static_cast<int>(b);
                }
            }
            if (best < 0) continue;
            if (!placed) {
                AssignStations(fi, line);  // where they stand now
                placed = true;
            }
            Regiment& ra = regs_[a];
            Regiment& rb = regs_[static_cast<std::size_t>(best)];
            const double march = RegimentReaction(static_cast<std::size_t>(best), 0x5E63ull) + MarchBetween(rb.anchor, rb.pos, ra.anchor, ra.pos, h);
            rb.relief_for = static_cast<int>(a);
            rb.state = UnitState::March;
            ra.relieved_by = best;
            Push(h + march, EventKind::RegimentArrive, static_cast<int>(a), best);
            RegimentOrder(h, GroundOrder::RegimentReliefOrdered, c, fi, AxisOfFormation(fi), static_cast<int>(a), best, march);
        }
    }

    // A regiment's relief arrives: the two change places, the relieved goes back to the second echelon to recover.
    void RegimentArrive(std::size_t b, std::size_t a, double h) {
        Regiment& rb = regs_[b];
        Regiment& ra = regs_[a];
        rb.relief_for = -1;
        ra.relieved_by = -1;
        const std::size_t fi = static_cast<std::size_t>(rb.formation);
        const Formation& f = forms_[fi];
        if (f.spent) {
            RegimentPostures(fi);
            return;
        }
        std::swap(rb.from_m, ra.from_m);
        std::swap(rb.to_m, ra.to_m);
        std::swap(rb.anchor, ra.anchor);
        std::swap(rb.pos, ra.pos);
        rb.first = true;
        ra.first = false;
        ra.asked = false;
        ra.crossed = static_cast<std::uint8_t>(ra.crossed & ~(kCrossAsk | kCrossDefenceBreak));
        ++ra.rotations;
        if (scheduled_relief_) rested_h_[a]=rested_h_[b]=h;
        RegimentPostures(fi);
        RegimentOrder(h, GroundOrder::RegimentRelieved, f.cmdr, fi, AxisOfFormation(fi), static_cast<int>(a), static_cast<int>(b), 0.0);
    }

    void RegimentOrder(double h, GroundOrder o, int cmdr, std::size_t formation, int axis, int regiment, int other_regiment, double value) {
        Order(h, o, cmdr, static_cast<int>(formation), axis, value);
        log_.back().regiment = regiment;
        log_.back().other_regiment = other_regiment;
    }

    // ---- the march on the roads (03 section 7)

    // F3.4's rule: the straight line x the road factor at the day's road speed.
    double StraightHours(const Vec3& a, const Vec3& b) const {
        const GroundTables& t = data_->tables;
        const double kmh = t.road_day_kmh.Mid();
        if (!(kmh > 0.0)) return 0.0;
        return airwar::Dist2d(a, b) / 1000.0 * t.march_road_factor / kmh;
    }

    // The crossings whose bridges are down in the air war now (a function under kBridgeStanding): the overlay rebuilt, its
    // version moved, only when one has changed (asked on an order, never in the hour).
    void RefreshOverlay() {
        if (env_ == nullptr || env_->truth == nullptr) return;
        const std::vector<airwar::ObjectState>& truth = *env_->truth;
        bool changed = false;
        for (JoinedBridge& b : bridges_) {
            const bool down = b.object < truth.size() && truth[b.object].function < kBridgeStanding;
            changed = changed || down != b.down;
            b.down = down;
        }
        if (!changed) return;
        overlay_.Clear();
        for (const JoinedBridge& b : bridges_) {
            if (b.down) overlay_.Cut("ground_war:" + b.crossing, b.crossing, -1e18);
        }
    }

    // A march's hours on the roads between two anchors, from hour h: the route service asked (cached by the anchors and
    // the overlay's version), its roads at the column's speed by day or by night (as the march starts), its ways off the
    // road at the cross-country speed, and its halts (halt_h every halt_every_h). Where bridges down leave no way round,
    // the road as it was and the crossing of each cut river as an attack's (crossing_cut_h). -1: no road net, no anchor,
    // no way, or an end with no road within kNoRoadNearM (the map's roads end at our border: the enemy's has none drawn).
    double RoadHours(const std::string& from_id, const Vec3& from, const std::string& to_id, const Vec3& to, double h) {
        if (!roads_ || from_id.empty() || to_id.empty()) return -1.0;
        if (from_id == to_id) return 0.0;
        const GroundTables& t = data_->tables;
        Clock::time_point c0;
        if (profiling_) c0 = Clock::now();
        RefreshOverlay();
        const nav::Route* r = &routes_.Get(*roads_, from_id, {from.x, from.y}, to_id, {to.x, to.y}, column_, overlay_);
        double cut_h = 0.0;
        if (!r->found && !overlay_.entries.empty()) {
            r = &routes_.Get(*roads_, from_id, {from.x, from.y}, to_id, {to.x, to.y}, column_, open_);
            for (const std::string& c : r->crossings) cut_h += overlay_.Down(c, 0.0) != nullptr ? CrossingHours(t, false, false) : 0.0;
        }
        if (profiling_) profile_.route_ns += static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - c0).count());
        // An end with no road near (the map has no roads there: beyond our border, the enemy's own country) is no way.
        if (!r->found || r->max_link_m > kNoRoadNearM) return -1.0;
        const bool night = env_ != nullptr && env_->theatre != nullptr && NightAt(*env_, h);
        const double kmh = night ? t.road_night_kmh.Mid() : t.road_day_kmh.Mid();
        if (!(kmh > 0.0)) return -1.0;
        double road_km = 0.0, cross_km = 0.0;
        for (const nav::RouteLeg& l : r->legs) {
            if (l.kind == "road") {
                road_km += l.length_m / 1000.0;
            } else {
                cross_km += l.length_m / 1000.0;
            }
        }
        const double cc = t.cross_country_kmh.Mid();
        const double drive = road_km / kmh + (cc > 0.0 ? cross_km / cc : 0.0);
        const double every = t.halt_every_h.Mid();
        const double halts = every > 0.0 ? std::floor(drive / every) * t.halt_h.Mid() : 0.0;
        return drive + halts + cut_h;
    }

    // A march between two places, each with its anchor: on the roads between the anchors where there is a way, else F3.4's
    // straight line.
    double MarchBetween(const std::string& from_id, const Vec3& from, const std::string& to_id, const Vec3& to, double h) {
        const double road = RoadHours(from_id, from, to_id, to, h);
        const double straight = StraightHours(from, to);
        ++profile_.marches;
        profile_.march_straight_h += straight;
        if (road < 0.0) {
            ++profile_.route_fallbacks;
            profile_.march_h += straight;
            return straight;
        }
        profile_.march_h += road;
        return road;
    }

    // The anchor of an axis's route a march goes to: the place of its route on the marcher's side of the fight nearest it
    // (ours: the shallowest at or beyond the axis's depth; the enemy's: the deepest at or short of it), null with none.
    const AxisAnchor* AxisAnchorFor(std::size_t a, Side side) const {
        const Axis& x = axes_[a];
        const AxisAnchor* best = nullptr;
        for (const AxisAnchor& k : x.anchors) {
            if (side == Side::Ours) {
                if (k.depth_m >= x.depth_m - 1.0 && (best == nullptr || k.depth_m < best->depth_m)) best = &k;
            } else if (k.depth_m <= x.depth_m + 1.0 && (best == nullptr || k.depth_m > best->depth_m)) {
                best = &k;
            }
        }
        if (best != nullptr || x.anchors.empty()) return best;
        for (const AxisAnchor& k : x.anchors) {
            if (best == nullptr || (side == Side::Ours ? k.depth_m > best->depth_m : k.depth_m < best->depth_m)) best = &k;
        }
        return best;
    }

    // ---- the axis's ground, sampled once

    static bool SegmentsCross(double ax, double ay, double bx, double by, double cx, double cy, double dx, double dy, double* t_ab) {
        const double rx = bx - ax, ry = by - ay, sx = dx - cx, sy = dy - cy;
        const double den = rx * sy - ry * sx;
        if (std::fabs(den) < 1e-12) return false;
        const double t = ((cx - ax) * sy - (cy - ay) * sx) / den;
        const double u = ((cx - ax) * ry - (cy - ay) * rx) / den;
        if (t < 0.0 || t >= 1.0 || u < 0.0 || u > 1.0) return false;
        *t_ab = t;
        return true;
    }

    Terrain TerrainAt(const CountryMap* country, const Vec3& p) const {
        if (country == nullptr) return Terrain::Open;
        const std::string cover = country->LandCoverAt(p.x, p.y);
        if (cover == "marsh") return Terrain::Marsh;
        if (cover == "town") return Terrain::Urban;
        if (cover == "forest") return Terrain::Forest;
        const double above = country->GroundHeight(p.x, p.y) - country->Def().ground.base_m;
        if (above >= data_->tables.mountains_above_m) return Terrain::Mountains;
        if (above >= data_->tables.hills_above_m) return Terrain::Hills;
        return Terrain::Open;
    }

    // The route from the border crossing to the objective, sampled every step: the ground at each depth, and where it
    // crosses a river with the bridge there.
    void SampleAxis(Axis& x, const AxisDef& def, const airwar::LineOfContact& line, const airwar::TheatreDef& theatre,
                    const CountryMap* country, const ObjectiveDef* next=nullptr) {
        const double limit=std::max(x.objective_m,x.follow_on_m);
        const GroundTables& t = data_->tables;
        const double step_m = 1000.0 * t.terrain_step_km;
        const std::size_t n = static_cast<std::size_t>(std::ceil(limit / step_m)) + 1;
        x.ground.assign(n, Terrain::Open);
        // The route's points from the one nearest the line on; the objective's place ends it if it is not on it.
        std::vector<Vec3> pts;
        std::size_t cross = 0;
        double best = 1e18;
        for (std::size_t k = 0; k < def.route.size(); ++k) {
            const double dd = line.Place(def.route[k].pos).distance_m;
            if (dd < best) {
                best = dd;
                cross = k;
            }
        }
        const ObjectiveDef* obj = data_->enemy.plan.Objective(def.objective);
        const std::string goal = obj != nullptr ? obj->place.at : def.objective;
        for (std::size_t k = cross; k < def.route.size(); ++k) {
            pts.push_back(def.route[k].pos);
            if (def.route[k].at == goal) break;
        }
        if (pts.size() < 2) {  // no route: straight in along the line's normal
            const Vec3 a = line.PointAt(x.along_m);
            pts.clear();
            pts.push_back(a);
            pts.push_back(a + line.InwardNormal(x.along_m) * x.objective_m);
        }
        const auto extension=pts.size();
        if (next) pts.push_back(next->place.pos);
        const auto depth_of = [&line](const Vec3& p) {
            const airwar::FrontPlace pl = line.Place(p);
            return pl.side * pl.distance_m;
        };
        // The ground: walk the route; each sample's terrain goes to its depth's cell (the first sample to reach it).
        std::vector<std::uint8_t> filled(n, 0);
        for (std::size_t k = 0; k + 1 < pts.size(); ++k) {
            const Vec3 a = pts[k], b = pts[k + 1];
            const double len = airwar::Dist2d(a, b);
            const int m = std::max(1, static_cast<int>(std::ceil(len / step_m)));
            for (int j = 0; j <= m; ++j) {
                const Vec3 p = a + (b - a) * (static_cast<double>(j) / static_cast<double>(m));
                const double dep = depth_of(p);
                if (dep < 0.0) continue;
                const std::size_t c = std::min(n - 1, static_cast<std::size_t>(dep / step_m));
                if (filled[c] == 0) {
                    x.ground[c] = TerrainAt(country, p);
                    filled[c] = 1;
                }
            }
            // Rivers this leg crosses, in order along it.
            if (country == nullptr) continue;
            std::vector<std::pair<double, RiverOnAxis>> found;
            for (const MapLineDef& r : country->Def().ground.rivers) {
                for (std::size_t s = 1; s < r.points.size(); ++s) {
                    double tt = 0.0;
                    if (!SegmentsCross(a.x, a.y, b.x, b.y, r.points[s - 1].east_m, r.points[s - 1].north_m, r.points[s].east_m, r.points[s].north_m, &tt)) {
                        continue;
                    }
                    const Vec3 at = a + (b - a) * tt;
                    RiverOnAxis ro;
                    ro.depth_m = depth_of(at);
                    ro.river = r.id;
                    double near_m = 1000.0 * t.bridge_reach_km;
                    for (std::size_t o = 0; o < theatre.objects.size(); ++o) {
                        if (theatre.objects[o].kind != airwar::ObjectKind::Bridge) continue;
                        const double dd = airwar::Dist2d(theatre.objects[o].pos, at);
                        if (dd <= near_m) {
                            near_m = dd;
                            ro.bridge_object = static_cast<int>(o);
                        }
                    }
                    double road_m = 1e18;
                    country->NearestCrossing(at.x, at.y, CountryNet::Road, &road_m);
                    ro.road_bridge = road_m <= 1000.0 * t.bridge_reach_km;
                    found.push_back({tt, ro});
                }
            }
            std::stable_sort(found.begin(), found.end(),
                             [](const std::pair<double, RiverOnAxis>& p, const std::pair<double, RiverOnAxis>& q) { return p.first < q.first; });
            for (const auto& fr : found) {
                const bool later=k+1>=extension;
                if (fr.second.depth_m > (later?x.objective_m:0.) && fr.second.depth_m < (later?limit:x.objective_m))
                    x.rivers.push_back(fr.second);
            }
        }
        for (std::size_t c = 1; c < n; ++c) {
            if (filled[c] == 0) x.ground[c] = x.ground[c - 1];
        }
        std::stable_sort(x.rivers.begin(), x.rivers.end(), [](const RiverOnAxis& p, const RiverOnAxis& q) { return p.depth_m < q.depth_m; });
    }

    // ---- the queue

    void Push(double h, EventKind k, int axis = -1, int who = -1, std::uint32_t gen = 0, Task task = Task::None) {
        Event e;
        e.h = h;
        e.seq = seq_++;
        e.kind = k;
        if (k==EventKind::Arrive && who>=0) forms_[static_cast<std::size_t>(who)].arrival_h=h;
        e.axis = axis;
        e.who = who;
        e.gen = gen;
        e.task = task;
        queue_.push_back(e);
        std::push_heap(queue_.begin(), queue_.end(), Later());
    }

    // The war's day an hour falls in (0 its first), by the theatre's clock.
    std::size_t DayIndex(double h) const {
        return static_cast<std::size_t>(std::max(0.0, std::floor((start_hour_ + h) / 24.0) - std::floor(start_hour_ / 24.0)));
    }

    double NextMidnight(double h) const {
        const double abs_h = start_hour_ + h;
        return (std::floor(abs_h / 24.0 + 1e-9) + 1.0) * 24.0 - start_hour_;
    }

    void Note(double h, GroundNote what, int axis, int formation, int sector, double value, HaltReason reason = HaltReason::None, bool intact = false) {
        GroundLogEntry e;
        e.h = h;
        e.what = what;
        e.axis = axis;
        e.formation = formation;
        e.sector = sector;
        e.value = value;
        e.reason = reason;
        e.intact = intact;
        log_.push_back(e);
    }

    void Order(double h, GroundOrder o, int cmdr, int formation, int axis, double value = 0.0, int other = -1) {
        GroundLogEntry e;
        e.h = h;
        e.what = GroundNote::Order;
        e.order = o;
        e.cmdr = cmdr;
        e.formation = formation;
        e.axis = axis;
        e.sector = axis >= 0 ? axes_[static_cast<std::size_t>(axis)].sector : -1;
        e.value = value;
        e.other = other;
        log_.push_back(e);
        ++order_counts_[static_cast<std::size_t>(o)];
    }

    // ---- the commanders' clock

    // A keyed draw in [0, 1) for a commander's decision (order-free: the same whatever else is drawn).
    double DecisionDraw(int c, std::uint64_t salt) const {
        const std::uint64_t k = 0xDEC1500000000000ull ^ (static_cast<std::uint64_t>(c + 1) << 32) ^
                                (static_cast<std::uint64_t>(cmdrs_[static_cast<std::size_t>(c)].decisions) << 8) ^ salt;
        return root_.Fork(k).Uniform();
    }

    double ReactionOf(int c, std::uint64_t salt) const {
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        return DecideHoursOf(data_->tables, g.echelon, false, g.traits, DecisionDraw(c, salt));
    }
    double PlanningOf(int c, std::uint64_t salt) const {
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        return DecideHoursOf(data_->tables, g.echelon, true, g.traits, DecisionDraw(c, salt));
    }

    // Wakes a commander to decide at `h`: unless a decision of his is already due by then (it decides on everything).
    void Wake(int c, double h) {
        if (c < 0) return;
        GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        if (g.next_h >= now_h_ - 1e-9 && g.next_h <= h + 1e-9) return;
        g.next_h = h;
        Push(h, EventKind::Decide, -1, c, ++g.gen);
    }
    // Wakes him after his reaction time from `h`.
    void WakeAfterReaction(int c, double h, std::uint64_t salt) {
        if (c >= 0) Wake(c, h + ReactionOf(c, salt));
    }

    // ---- the closed form

    // A formation's rest rate over the hours since it was last touched, its cohesion regained, then its rest from now.
    void Settle(std::size_t i, double h) {
        Formation& f = forms_[i];
        if (!f.spent && h > f.settled_h) {
            const double before = f.unit.strength;
            ApplyLoss(f, LossOverHours(DailyLoss(data_->tables, f.rest, 1), h - f.settled_h), -1.0);
            f.lost_rest += before - f.unit.strength;
            const double regained = data_->tables.cohesion_recovery_per_day * (h - f.settled_h) / 24.0;
            if (f.level == UnitLevel::U1) {
                double coh = 0.0;
                for (int k = 0; k < f.regiment_count; ++k) {
                    Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
                    r.cohesion = std::min(1.0, r.cohesion + regained);
                    coh += r.part * r.cohesion;
                }
                f.unit.cohesion = std::min(1.0, std::max(0.0, coh));
            } else {
                f.unit.cohesion = std::min(1.0, f.unit.cohesion + regained);
            }
        }
        f.settled_h = std::max(f.settled_h, h);
    }
    void SetRest(std::size_t i, LossAction rest, double h) {
        Settle(i, h);
        forms_[i].rest = rest;
    }

    // A share of strength lost: every holding and the people in proportion; `tank_share` >= 0 replaces the tanks' (table
    // 7-7). Tanks lost go to repair by the table's reparable share unless `repairable` is false (stragglers' left behind).
    void ApplyLoss(Formation& f, double share, double tank_share, bool repairable = true) {
        const double s = std::min(1.0, std::max(0.0, share));
        if (s > 0.0 || tank_share > 0.0) ++strength_version_;
        for (Holding& h : f.holdings) {
            const double ts = h.tank && tank_share >= 0.0 ? std::min(1.0, tank_share) : s;
            const double lost = h.count * ts;
            h.count -= lost;
            if (h.tank) {
                f.tanks_lost += lost;
                if (repairable) {
                    f.tanks_reparable += lost * data_->tables.reparable_share;
                    h.repair += lost * data_->tables.reparable_share;
                }
            }
        }
        f.personnel *= 1.0 - s;
        f.unit.strength = Strength(f);
    }

    // ---- the hour

    void Hour(double h0, const GroundEnv& env, airwar::LineOfContact& line) {
        Clock::time_point c0;
        if (profiling_) c0 = Clock::now();
        Clock::time_point lap = c0;
        const auto Lap = [&](GroundProfile::Part p) {
            if (!profiling_) return;
            const Clock::time_point t = Clock::now();
            profile_.ns[p] += static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(t - lap).count());
            lap = t;
        };
        CommandPostsSeen(h0, env);  // F8.2
        // The hour's events: the clock's and the commanders'.
        while (!queue_.empty() && queue_.front().h <= h0 + 1e-9) {
            std::pop_heap(queue_.begin(), queue_.end(), Later());
            const Event e = queue_.back();
            queue_.pop_back();
            const bool report = IsPictureEvent(e.kind);
            if (report) Lap(GroundProfile::Decisions);
            Handle(e, h0, env, line);
            if (report) Lap(GroundProfile::Picture);
        }
        if (crisis_dirty_) {
            Lap(GroundProfile::Decisions);
            UpdateCrisis();
            Lap(GroundProfile::Picture);
        }
        Lap(GroundProfile::Decisions);
        // The levels (F3.6): up at once in the player's area, down after the margin out of it.
        if (!regs_.empty()) {
            Levels(h0, line);
            Lap(GroundProfile::Levels);
        }
        // Phase 1: every axis's sides read from the hour's start.
        const std::size_t na = axes_.size();
        if (gap_response_ && field_cycle_) for (std::size_t a=0;a<na;++a) {
            auto& x=axes_[a];
            x.pursuit_m=0.;
            if (x.raid || x.status!=AxisStatus::Halted || HasDefence(x) || !CanPursue(x)) continue;
            if (x.halted==HaltReason::Objective) {
                if (!FollowOn(a,h0)) continue;
            } else if (x.halted!=HaltReason::Stalled) continue;
            Resume(a,h0);
            Order(h0,GroundOrder::AttackResumed,top_[1],-1,static_cast<int>(a),x.depth_m);
        }
        bool any = false;
        for (const Axis& x : axes_) any = any || x.status == AxisStatus::Attacking || x.status == AxisStatus::Counterattacked;
        if (any) {
            std::fill(shares_.begin(), shares_.end(), 0.0);
            std::fill(engaged_.begin(), engaged_.end(), static_cast<std::uint8_t>(0));
            std::fill(fought_.begin(), fought_.end(), static_cast<std::uint8_t>(0));
            for (std::size_t a = 0; a < na; ++a) {
                const Axis& x = axes_[a];
                if (x.status == AxisStatus::Attacking) {
                    for (int fi : x.defenders) shares_[static_cast<std::size_t>(fi)] += forms_[static_cast<std::size_t>(fi)].spent ? 0.0 : 1.0;
                    if (DepthEngaged(x)) {
                        for (int fi : x.depth_defenders) {
                            const Formation& f = forms_[static_cast<std::size_t>(fi)];
                            shares_[static_cast<std::size_t>(fi)] += f.spent || f.task == Task::Counter ? 0.0 : 1.0;
                        }
                    }
                } else if (x.status == AxisStatus::Counterattacked) {
                    for (int fi : x.first) shares_[static_cast<std::size_t>(fi)] += forms_[static_cast<std::size_t>(fi)].spent ? 0.0 : 1.0;
                }
            }
            // Both shoulders see the same positions before losses on any axis.
            if (manoeuvre_) for (auto& x:axes_) ReadWings(x,line);
            for (std::size_t k = 0; k < na; ++k) {
                const std::size_t a = reverse_ ? na - 1 - k : k;
                if (axes_[a].status == AxisStatus::Attacking) Resolve(a, h0, env);
                if (axes_[a].status == AxisStatus::Counterattacked) ResolveCounter(a, h0, env);
            }
            Lap(GroundProfile::Combat);
            // Phase 2: every formation's losses, by formation in a fixed order, its axes' in theirs.
            for (std::size_t i = 0; i < forms_.size(); ++i) ApplyHour(i, h0);
            Lap(GroundProfile::Combat);
            for (std::size_t a = 0; a < na; ++a) {
                const double prior = axes_[a].depth_m;
                if (axes_[a].status == AxisStatus::Attacking) Advance(a, h0, env);
                if (axes_[a].status == AxisStatus::Counterattacked) PushBack(a, h0);
                if (manoeuvre_ && StepWings(axes_[a],prior)) moved_[a]=1;
            }
            Lap(GroundProfile::Movement);
            AfterHour(h0 + 1.0);
            Lap(GroundProfile::Decisions);
        }
        // During fighting the forward elements update their wings and
        // contact grids between full staff returns, with normal transit time.
        if (combined_ && any && static_cast<int>(h0+1.)%3==0 && !data_->tables.picture.truth)
            ContactUpdate(h0+1.,line);
        // On a halt a supplied screen can close an existing gap. A halt
        // does not give an axis new ground, or bypass a pending crossing.
        if (combined_) for (std::size_t a=0;a<na;++a) {
            auto& x=axes_[a];
            if (x.status!=AxisStatus::Halted || !x.shaped || x.crossing_until_h>=0.) continue;
            for (int j=0;j<2;++j) {
                if (x.wing_m[j]>=x.depth_m || !CanRegroup(x,j,line)) continue;
                const double pace=gap_response_ && field_cycle_ && !HasDefence(x) && CanPursue(x)
                    ?1000.*data_->enemy.doctrine.caps.broken_km_per_day/24.:140.;
                x.wing_m[j]=std::min(x.depth_m,x.wing_m[j]+pace);
                moved_[a]=1;
            }
        }
        // The line where an axis moved.
        for (std::size_t a = 0; a < na; ++a) {
            if (moved_[a] == 0) continue;
            moved_[a] = 0;
            DrawLine(a, line);
        }
        // NATO's FSCL, redrawn on the corps' order: the offensive's start, an axis halted or resumed, the day's end (F3.7).
        if (fscl_dirty_) DrawFscl(line);
        Lap(GroundProfile::Line);
        if (profiling_) {
            ++profile_.hours;
            const double ms = static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - c0).count()) * 1e-6;
            const std::size_t day = DayIndex(h0);
            if (profile_.day_ms.size() <= day) profile_.day_ms.resize(day + 1, 0.0);
            profile_.day_ms[day] += ms;
        }
    }

    // The sector's second echelon fights once the enemy is through the security zone.
    bool DepthEngaged(const Axis& x) const { return x.through_zone || x.depth_m >= security_zone_m_; }
    bool InZone(const Axis& x) const { return !x.through_zone && x.depth_m < security_zone_m_; }

    void Handle(const Event& e, double h0, const GroundEnv& env, const airwar::LineOfContact& line) {
        switch (e.kind) {
            case EventKind::Start: {
                // Contact along the front: where both sides stand in a sector, the rest rate is "inactive" from now.
                for (std::size_t i = 0; i < forms_.size(); ++i) {
                    const Formation& f = forms_[i];
                    if (f.first_sector < 0) continue;
                    for (int s = f.first_sector; s <= f.last_sector; ++s) {
                        if (SideIn(s, f.unit.side == Side::Ours ? Side::Enemy : Side::Ours)) {
                            SetRest(i, LossAction::Inactive, h0);
                            break;
                        }
                    }
                }
                offensive_h_ = h0;
                fscl_dirty_ = true;
                for (std::size_t a = 0; a < axes_.size(); ++a) {
                    Axis& x = axes_[a];
                    if (x.raid) continue;
                    x.status = AxisStatus::Attacking;
                    x.start_h = x.last_advance_h = h0;
                    for (int fi : x.first) StartAttack(static_cast<std::size_t>(fi), h0);
                    Note(h0, GroundNote::AxisStarts, static_cast<int>(a), -1, x.sector, x.objective_m);
                }
                // The tops follow their offensive and their defence from its start; the rebels' raids go by night.
                if (data_->enemy.plan.has_raids) {
                    const double night = NextNightStart(h0, env);
                    if (night >= 0.0 && top_[1] >= 0) Push(night, EventKind::RaidNight, -1, top_[1]);
                }
                bool offensive = false;
                for (const Axis& x : axes_) offensive = offensive || !x.raid;
                if (offensive) {
                    WakeAfterReaction(top_[1], h0, 1);
                    WakeAfterReaction(top_[0], h0, 1);
                }
                break;
            }
            case EventKind::Crossed: {
                Axis& x = axes_[static_cast<std::size_t>(e.axis)];
                if (x.crossing_until_h >= 0.0 && std::fabs(x.crossing_until_h - e.h) < 1e-6 && x.next_river < x.rivers.size()) {
                    Note(h0, GroundNote::RiverCrossed, e.axis, -1, x.sector, x.rivers[x.next_river].depth_m);
                    ++x.next_river;
                    x.crossing_until_h = -1.0;
                    x.last_advance_h = h0;
                }
                break;
            }
            case EventKind::DayEnd: {
                for (std::size_t s = 0; s < line.SectorCount(); ++s) {
                    const double dep = SectorDepth(line, s);
                    if (dep > 0.0) Note(h0, GroundNote::DayLine, -1, -1, static_cast<int>(s), dep);
                }
                ReturnRepaired(h0);
                fscl_dirty_ = true;
                Push(NextMidnight(h0), EventKind::DayEnd);
                break;
            }
            case EventKind::Decide: {
                GroundCommander& g = cmdrs_[static_cast<std::size_t>(e.who)];
                if (e.gen != g.gen) break;  // superseded by an earlier wake
                g.next_h = -1.0;
                Decide(e.who, h0, line);
                break;
            }
            case EventKind::LineBack:
                LineBack(e.who, static_cast<std::size_t>(e.axis), h0);
                break;
            case EventKind::Arrive:
                Arrive(static_cast<std::size_t>(e.who), e.axis, e.task, h0, line);
                break;
            case EventKind::Reformed:
                Reform(static_cast<std::size_t>(e.who), h0);
                break;
            case EventKind::RegimentDecide:
                RegimentDecide(static_cast<std::size_t>(e.who), h0);
                break;
            case EventKind::RegimentArrive:
                RegimentArrive(static_cast<std::size_t>(e.who), static_cast<std::size_t>(e.axis), h0);
                break;
            case EventKind::CommandHit:
                if (e.flag != 0) {
                    HitLearned(static_cast<std::size_t>(e.who), h0, static_cast<CommandHitKind>(e.src));
                } else {
                    HitWornOff(static_cast<std::size_t>(e.who));
                }
                break;
            case EventKind::RaidNight:
                RaidNight(e.who, h0, env);
                break;
            case EventKind::RaidEnd:
                RaidEnd(h0, env);
                break;
            case EventKind::ReportsDue:
                ReportsDue(e.who == 0 ? Side::Ours : Side::Enemy, h0, env, line);
                break;
            case EventKind::IntelDue:
                IntelDue(h0);
                break;
            case EventKind::UnitReport: {
                UnitBelief b;
                b.fraction = e.v0;
                b.power = e.v1;
                b.observed_h = e.obs_h;
                b.factor = e.factor;
                b.contact=e.contact;b.located=e.located;
                b.sector = e.sector;
                b.posture = static_cast<Posture>(e.posture);
                b.source = static_cast<PictureSource>(e.src);
                b.out = e.flag != 0;
                if (pictures_[e.axis].Merge(static_cast<std::size_t>(e.who), b)) {
                    if (e.axis == 1) crisis_dirty_ = true;
                    if (env.review) env.review(h0, e.axis == 0, static_cast<std::size_t>(e.who));
                }
                break;
            }
            case EventKind::AxisReport: {
                AxisBelief b;
                b.depth_m = e.v0;
                b.pace_km_day = e.v1;
                b.observed_h = e.obs_h;
                b.counterattacked = e.flag != 0;
                b.sector=e.sector;b.along_m=e.station_m;
                for (int j=0;j<2;++j) b.wing_m[j]=e.wing_m[j];
                if (pictures_[e.who].MergeAxis(static_cast<std::size_t>(e.axis), b) && e.who == 1) crisis_dirty_ = true;
                break;
            }
            case EventKind::LineReport: {
                GroundPicture& p = pictures_[e.who];
                if (p.pending_line_h >= 0.0 && std::fabs(p.pending_line_h - e.obs_h) < 1e-6) {
                    std::copy(p.pending_line_m.begin(), p.pending_line_m.end(), p.line_m.begin());
                    p.line_observed_h = p.pending_line_h;
                    p.pending_line_h = -1.0;
                }
                break;
            }
        }
    }

    bool SideIn(int s, Side side) const {
        for (const Formation& f : forms_) {
            if (f.unit.side != side || f.spent) continue;
            if (f.InSector(s)) return true;
            if (side == Side::Enemy && f.axis >= 0 && axes_[static_cast<std::size_t>(f.axis)].sector == s && !f.second) return true;
        }
        return false;
    }

    void StartAttack(std::size_t i, double h0) {
        Settle(i, h0);
        Formation& f = forms_[i];
        f.unit.posture = Posture::Attack;
        f.unit.state = UnitState::InLine;
    }

    void Hold(std::size_t i, double h1) {
        Formation& f = forms_[i];
        if (f.spent) return;
        Settle(i, h1);
        f.unit.posture = Posture::HastyDefence;
        f.rest = LossAction::Inactive;
    }

    // An attacker that attacks this hour: in the axis's list, not out, not stopped on its breakpoint.
    bool Attacks(const Formation& f) const { return !f.spent && !f.attack_stopped; }

    double AttackPower(const Axis& x) const {
        const GroundTables& t = data_->tables;
        double p = 0.0;
        for (int fi : x.first) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (Attacks(f)) p += UnitPower(t, f.unit.strength, f.unit.supply, f.unit.cohesion)*LocalPower(static_cast<std::size_t>(fi),false);
        }
        return p;
    }

    // Phase 1: one axis's hour, from the hour's start (nothing written but its own result and its engagements).
    void Resolve(std::size_t a, double h0, const GroundEnv& env) {
        const GroundTables& t = data_->tables;
        Axis& x = axes_[a];
        const std::size_t na = axes_.size();
        const bool in_zone = !x.raid && InZone(x);
        SectorSide att;
        att.power = AttackPower(x) * FlankSupport(x);
        att.posture = Posture::Attack;
        att.contact_day = static_cast<int>(std::floor((h0 - x.start_h) / 24.0));
        SectorSide def;
        def.posture = x.raid ? Posture::HastyDefence : in_zone ? Posture::Delay : Posture::PreparedDefence;
        def.covering = in_zone;
        int days = 0;
        bool thin = false;
        const auto add = [&](int fi, std::uint8_t zone) {
            const std::size_t i = static_cast<std::size_t>(fi);
            const Formation& f = forms_[i];
            if (f.spent || shares_[i] <= 0.0) return;
            const double share = (1.0 / shares_[i]) * (x.raid ? x.raid_share : zone == 1 ? t.security_zone_share : 1.0);
            def.power += UnitPower(t, f.unit.strength, f.unit.supply, f.unit.cohesion) * share * LocalPower(i,true);
            engaged_[i * na + a] = zone;
            part_[i * na + a] = share;
            thin = thin || f.thin;
            if (f.contact_from_h >= 0.0) days = std::max(days, static_cast<int>(std::floor((h0 - f.contact_from_h) / 24.0)));
        };
        for (int fi : x.defenders) add(fi, static_cast<std::uint8_t>(in_zone ? 1 : 2));
        if (!x.raid && DepthEngaged(x)) {
            for (int fi : x.depth_defenders) {
                if (forms_[static_cast<std::size_t>(fi)].task != Task::Counter) add(fi, static_cast<std::uint8_t>(2));
            }
        }
        def.contact_day = days;
        def.thin = thin;
        const std::uint8_t attacking = 3;
        for (int fi : x.first) {
            if (Attacks(forms_[static_cast<std::size_t>(fi)])) engaged_[static_cast<std::size_t>(fi) * na + a] = attacking;
        }
        SectorConditions c = Conditions(x, h0, env);
        double ahead_m = 1e18;
        if (x.next_river < x.rivers.size()) ahead_m = std::max(0.0, x.rivers[x.next_river].depth_m - x.depth_m);
        c.river_line = ahead_m <= 1000.0 * t.river_line_km;
        c.river_ahead_km = ahead_m / 1000.0;
        results_[a] = ResolveSector(t, att, def, c, data_->enemy.doctrine.caps, DayDraw(x, h0), 1.0);
        if (gap_response_ && field_cycle_ && results_[a].opposition==Opposition::Unopposed && CanPursue(x)) {
            // An empty sector does not get a bad combat draw. Retain terrain,
            // the faction's pursuit cap, actual crossings and supply limits.
            const double rate=std::min(data_->enemy.doctrine.caps.broken_km_per_day,
                t.unopposed_km_per_day*t.terrain_advance[static_cast<std::size_t>(c.terrain)]);
            x.pursuit_m=1000.*std::max(rate,results_[a].advance_km_per_day)/24.;
            results_[a].advance_km=x.pursuit_m/1000.;
        }
        if (ahead_m < 1e17) results_[a].advance_km = std::min(results_[a].advance_km, ahead_m / 1000.0);
        x.last_ratio = results_[a].ratio;
        x.last_opposition = results_[a].opposition;
    }

    // Phase 1 under our counterattack: ours attack, the axis's attackers defend (in a meeting engagement while they were
    // attacking, in hasty defence once halted), NATO's covering force alone in delay while it screens.
    void ResolveCounter(std::size_t a, double h0, const GroundEnv& env) {
        const GroundTables& t = data_->tables;
        Axis& x = axes_[a];
        const std::size_t na = axes_.size();
        SectorSide att;
        att.posture = Posture::Attack;
        att.contact_day = static_cast<int>(std::floor((h0 - x.counter_start_h) / 24.0));
        for (int fi : x.counter) {
            const std::size_t i = static_cast<std::size_t>(fi);
            const Formation& f = forms_[i];
            if (f.spent) continue;
            att.power += UnitPower(t, f.unit.strength, f.unit.supply, f.unit.cohesion)*LocalPower(i,false);
            engaged_[i * na + a] = 3;
        }
        SectorSide def;
        const int screen = Screen(x);
        def.posture = screen >= 0 ? Posture::Delay : (x.halted != HaltReason::None ? Posture::HastyDefence : Posture::Attack);
        def.covering = screen >= 0;
        // F7.1: the counterattack meets the enemy at the tip, not the whole axis (NATO's covering force alone while it screens).
        const bool tip = t.counter_at_tip && screen < 0;
        const double tip_fraction = tip ? TipFraction(a, true) : 1.0;
        for (int fi : x.first) {
            const std::size_t i = static_cast<std::size_t>(fi);
            const Formation& f = forms_[i];
            if (f.spent || shares_[i] <= 0.0 || (screen >= 0 && fi != screen)) continue;
            const double share = (tip ? TipShareOf(i) * tip_fraction : 1.0) / shares_[i];
            def.power += UnitPower(t, f.unit.strength, f.unit.supply, f.unit.cohesion) * share * LocalPower(i,true);
            engaged_[i * na + a] = 2;
            part_[i * na + a] = share;
        }
        def.power *= FlankSupport(x);
        def.contact_day = att.contact_day;
        const SectorConditions c = Conditions(x, h0, env);
        results_[a] = ResolveSector(t, att, def, c, data_->ours.doctrine.caps, DayDraw(x, h0), 1.0);
        x.last_ratio = results_[a].ratio;
        x.last_opposition = results_[a].opposition;
    }

    // NATO's covering force on an axis, screening while it holds (the plan's covering_force), or -1.
    int Screen(const Axis& x) const {
        const std::vector<std::string>& cf = data_->enemy.plan.covering_force;
        if (cf.empty()) return -1;
        for (int fi : x.first) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (!f.spent && std::find(cf.begin(), cf.end(), f.unit.id) != cf.end()) return fi;
        }
        return -1;
    }

    SectorConditions Conditions(const Axis& x, double h0, const GroundEnv& env) const {
        const GroundTables& t = data_->tables;
        SectorConditions c;
        const double step_m = 1000.0 * t.terrain_step_km;
        c.terrain = x.ground.empty() ? Terrain::Open : x.ground[std::min(x.ground.size() - 1, static_cast<std::size_t>(std::max(0.0, x.depth_m) / step_m))];
        if (env.theatre != nullptr) c.night = airwar::TheatrePartAt(*env.theatre, start_hour_ + h0 + 0.5) == airwar::DayPart::Night;
        const int day = static_cast<int>(std::floor((start_hour_ + h0) / 24.0));
        if (env.weather != nullptr && !env.weather->empty()) {
            const std::size_t w = static_cast<std::size_t>(std::min(std::max(day, 0), static_cast<int>(env.weather->size()) - 1));
            c.poor_visibility = (*env.weather)[w] == airwar::Weather::Poor;
        }
        return c;
    }

    // The sector's draw for the day: lognormal, mean 1, keyed by (sector, day).
    double DayDraw(Axis& x, double h0) const {
        const int day = static_cast<int>(std::floor((start_hour_ + h0) / 24.0));
        if (x.draw_day != day) {
            airwar::Rng r = root_.Fork((static_cast<std::uint64_t>(x.sector) + 1u) * 0x100000001B3ull + static_cast<std::uint64_t>(day + 100000));
            const double sigma = data_->tables.draw_sigma;
            x.draw = std::exp(sigma * r.Normal() - 0.5 * sigma * sigma);
            x.draw_day = day;
        }
        return x.draw;
    }

    // F6.1's tally of an hour's fighting: `lost` (T-55 equivalents) shared out among the axes the formation fought on by
    // each one's share of `share`, attacking or defending. Nothing reads it but fronts_bench --history.
    void Tally(std::size_t i, double lost, double share) {
        Formation& f = forms_[i];
        f.fought_h += 1.0;
        if (!(lost > 0.0) || !(share > 0.0)) return;
        const std::size_t na = axes_.size();
        for (std::size_t a = 0; a < na; ++a) {
            const std::uint8_t z = engaged_[i * na + a];
            if (z == 0) continue;
            const SectorResult& r = results_[a];
            const double part = (z == 3 ? r.attacker_loss : r.defender_loss * part_[i * na + a]) / share;
            const bool attacking = z == 3;
            const double l = lost * part;
            (attacking ? f.lost_attack : f.lost_defence) += l;
            (attacking ? axes_[a].lost_attack : axes_[a].lost_defence) += l;
        }
    }

    // Phase 2: one formation's losses over the hour, from every axis it fought on, in the axes' order; its cohesion falls
    // with what it lost.
    void ApplyHour(std::size_t i, double h0) {
        const std::size_t na = axes_.size();
        Formation& f = forms_[i];
        if (f.spent) return;
        double share = 0.0;
        double tank_share = -1.0;
        bool fought = false;
        int zone = -1;
        double ratio = 0.0;
        for (std::size_t a = 0; a < na; ++a) {
            const std::uint8_t z = engaged_[i * na + a];
            if (z == 0) continue;
            fought = true;
            const SectorResult& r = results_[a];
            const bool countered = axes_[a].status == AxisStatus::Counterattacked;
            if (z == 3) {
                share += r.attacker_loss;
            } else {
                share += r.defender_loss * part_[i * na + a];
                if (!countered && !axes_[a].raid) {
                    zone = std::max(zone, static_cast<int>(z) - 1);
                    ratio = std::max(ratio, r.ratio);
                }
            }
        }
        if (!fought) return;
        fought_[i] = 1;
        f.last_fought_h = h0;
        Settle(i, h0);
        if (f.unit.side == Side::Ours && zone >= 0) {
            if (f.contact_from_h < 0.0) f.contact_from_h = h0;
            // FM 101-10-1 table 7-7 for its tanks over its commitment's first three days (a SAM3D mapping of the ratio to
            // how heavily it is committed); the proportional share after them.
            const TankCommitment c = zone == 0 ? (ratio >= 4.0 ? TankCommitment::DelayHeavy : ratio >= 2.5 ? TankCommitment::DelayModerate : TankCommitment::DelayLight)
                                               : (ratio >= 4.0 ? TankCommitment::DefendHeavy : TankCommitment::DefendModerate);
            if (f.zone != zone) {
                f.zone = zone;
                f.commitment = static_cast<int>(c);
                f.commit_h = h0;
                f.tanks_at_commit = f.Tanks();
            }
            const int day = static_cast<int>(std::floor((h0 - f.commit_h) / 24.0)) + 1;
            const double daily = TankLossShare(data_->tables, static_cast<TankCommitment>(f.commitment), day);
            const double tanks = f.Tanks();
            if (daily > 0.0 && tanks > 0.0) {
                const double part = zone == 0 ? data_->tables.security_zone_share : 1.0;
                tank_share = std::min(1.0, f.tanks_at_commit * daily / 24.0 * part / tanks);
            }
        }
        const double before = f.unit.strength;
        ApplyLoss(f, share, tank_share);
        const double lost = before > 0.0 ? 1.0 - f.unit.strength / before : 0.0;
        Tally(i, before - f.unit.strength, share);
        // Cohesion falls with the hour's losses and is regained at its daily rate in contact too: a steady grind wears
        // it slowly, heavy losses in hours break it (03 section 5.4).
        const GroundTables& t = data_->tables;
        f.unit.cohesion = std::min(1.0, std::max(0.0, f.unit.cohesion + t.cohesion_recovery_per_day / 24.0 - t.cohesion_loss_per_strength_loss * lost));
        if (f.level == UnitLevel::U1) ShareOut(i, before, f.unit.strength);  // its regiments' shares and cohesion (F3.6)
        f.settled_h = h0 + 1.0;
    }

    // The attacker's advance over the hour, stopped at a river's bank until it has crossed and at a security line until
    // our division orders the covering force back.
    void Advance(std::size_t a, double h0, const GroundEnv& env) {
        const GroundTables& t = data_->tables;
        Axis& x = axes_[a];
        const SectorResult& r = results_[a];
        double adv = 0.0;
        if (x.crossing_until_h < 0.0) {  // crossing: the bank holds it
            adv = std::max(0.0, r.advance_km * 1000.0);
            adv = std::min(adv, x.objective_m - x.depth_m);
            if (x.next_river < x.rivers.size()) adv = std::min(adv, std::max(0.0, x.rivers[x.next_river].depth_m - x.depth_m));
            const bool covering = !x.raid && InZone(x) && x.next_line < x.lines_m.size() && DefendersLeft(x);
            if (covering) adv = std::min(adv, std::max(0.0, x.lines_m[x.next_line] - x.depth_m));
            if (adv > 1.0) {
                x.depth_m += adv;
                x.last_advance_h = h0 + 1.0;
                moved_[a] = 1;
            }
            // The covering force's line reached: the division orders it back after the line's hours.
            if (covering && !x.line_pending && x.depth_m >= x.lines_m[x.next_line] - 1.0 && x.zone_cdr >= 0) {
                x.line_pending = true;
                const GroundCommander& g = cmdrs_[static_cast<std::size_t>(x.zone_cdr)];
                const double hold = SecurityLineHoursOf(t, data_->ours.doctrine, g.traits, DecisionDraw(x.zone_cdr, 0x11E0000ull + a * 64 + x.next_line));
                Push(h0 + 1.0 + hold, EventKind::LineBack, static_cast<int>(a), x.zone_cdr);
            }
            if (x.next_river < x.rivers.size() && x.depth_m >= x.rivers[x.next_river].depth_m - 1.0) {
                const RiverOnAxis& rv = x.rivers[x.next_river];
                bool intact = rv.road_bridge;
                if (rv.bridge_object >= 0 && env.truth != nullptr && static_cast<std::size_t>(rv.bridge_object) < env.truth->size()) {
                    intact = (*env.truth)[static_cast<std::size_t>(rv.bridge_object)].function >= 0.5;
                }
                x.crossing_until_h = h0 + 1.0 + CrossingHours(t, intact, false);
                Push(x.crossing_until_h, EventKind::Crossed, static_cast<int>(a));
                Note(h0 + 1.0, GroundNote::RiverReached, static_cast<int>(a), -1, x.sector, rv.depth_m, HaltReason::None, intact);
            }
        }
        Pace(x, adv);
    }

    // Our counterattack's hour: the axis pushed back, never past the border.
    void PushBack(std::size_t a, double h0) {
        Axis& x = axes_[a];
        const double back = std::min(std::max(0.0, results_[a].advance_km * 1000.0), x.depth_m);
        if (back > 1.0) {
            x.depth_m -= back;
            x.counter_advance_h = h0 + 1.0;
            moved_[a] = 1;
            // Rivers behind the new line are to cross again; a crossing under way is lost.
            while (x.next_river > 0 && x.rivers[x.next_river - 1].depth_m > x.depth_m + 1.0) --x.next_river;
            if (x.crossing_until_h >= 0.0) x.crossing_until_h = -1.0;
        }
        Pace(x, -back);
    }

    // The axis's pace: its advance averaged over about the pace window (an exponential average, km a day).
    void Pace(Axis& x, double adv_m) {
        const double w = std::max(1.0, data_->tables.pace_window_h);
        x.pace_km_day += (adv_m * 24.0 / 1000.0 - x.pace_km_day) / w;
    }

    bool HasDefence(const Axis& x) const {
        if (DefendersLeft(x) || !x.counter.empty()) return true;
        if (DepthEngaged(x)) for (int fi:x.depth_defenders) {
            const auto& f=forms_[static_cast<std::size_t>(fi)];
            if (!f.spent && f.task!=Task::Counter) return true;
        }
        return false;
    }
    bool CanPursue(const Axis& x) const {
        if (x.raid) return false;
        for (int fi:x.first) {
            const auto i=static_cast<std::size_t>(fi);
            const auto& f=forms_[i];
            if (Attacks(f) && f.unit.supply>=.4 && f.unit.cohesion>=.4 && !cycle_[i].cut &&
                LocalPower(i,false)>0.) return true;
        }
        return false;
    }
    bool FollowOn(std::size_t a,double h) {
        auto& x=axes_[a];
        if (x.follow_on_m<=x.objective_m) return false;
        x.objective_m=x.follow_on_m;
        Order(h,GroundOrder::FollowOn,top_[1],-1,static_cast<int>(a),x.objective_m);
        return true;
    }

    bool DefendersLeft(const Axis& x) const {
        for (int fi : x.defenders) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) return true;
        }
        return false;
    }

    // ---- after the hour: what crossed a line, what halts

    void AfterHour(double h1) {
        const GroundTables& t = data_->tables;
        // Formations that fought: cohesion gone breaks them; a line or breakpoint crossed wakes the commander.
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (fought_[i] == 0) continue;
            Formation& f = forms_[i];
            if (f.spent) continue;
            if (f.unit.cohesion < t.cohesion_break_below) {
                Disperse(i, h1, f.cmdr, 1.0);
                continue;
            }
            const std::uint8_t now = Crossings(i);
            if ((now & ~f.crossed) != 0) WakeAfterReaction(f.cmdr, h1, 0x5000ull + i);
            f.crossed = static_cast<std::uint8_t>(f.crossed | now);
            if (f.level == UnitLevel::U1) RegimentsAfterHour(i, h1);
            // Asked, no answer, held as long as he can: in contact again, he decides at once.
            if (f.asked && f.cmdr >= 0 && RelievedBy(i) < 0 && h1 - f.asked_h >= HoldWithoutOrderHoursOf(t, cmdrs_[static_cast<std::size_t>(f.cmdr)].traits) - 1e-9) Wake(f.cmdr, h1);
        }
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            Axis& x = axes_[a];
            if (x.status == AxisStatus::Attacking) {
                if (!x.raid && !x.through_zone && x.depth_m >= security_zone_m_) {
                    x.through_zone = true;  // the penetration reaches the main defensive zone: our army hears of it
                    if (x.zone_h < 0.0) x.zone_h = h1;
                    AxisAtOnce(Side::Ours, a, h1);
                    WakeAfterReaction(top_[0], h1, 0x6000ull + a);
                }
                bool attackers = false, stopped = false;
                for (int fi : x.first) {
                    const Formation& f = forms_[static_cast<std::size_t>(fi)];
                    attackers = attackers || Attacks(f);
                    stopped = stopped || (!f.spent && f.attack_stopped);
                }
                HaltReason why = HaltReason::None;
                if (x.depth_m >= x.objective_m - 1.0) {
                    if (!(x.pursuit_m>0. && attackers && FollowOn(a,h1))) why = HaltReason::Objective;
                } else if (!attackers && x.incoming == 0) {
                    why = stopped ? HaltReason::Breakpoint : HaltReason::Spent;
                }
                if (why != HaltReason::None && !x.raid) Halt(a, h1, why);
                if (why != HaltReason::None && x.raid && !attackers) EndRaid(a, h1);
            } else if (x.status == AxisStatus::Counterattacked) {
                bool ours = false;
                for (int fi : x.counter) ours = ours || !forms_[static_cast<std::size_t>(fi)].spent;
                if (!ours) {
                    EndCounter(a, h1);
                } else if (x.depth_m <= 1.0) {
                    EndCounter(a, h1);  // back at the border: we stop there
                }
            }
        }
    }

    // The lines and breakpoints a formation is under now (by its own commander's count).
    std::uint8_t Crossings(std::size_t i) const {
        const Formation& f = forms_[i];
        const EffectivenessDef& e = Doctrine(f.unit.side).effectiveness;
        const double frac = OwnFraction(i);  // its own commander's count
        std::uint8_t c = 0;
        if (e.kind == EffectivenessKind::Lines) {
            const double ask = AskLine(i);  // the doctrine's 3/4 line while its staff knows its command or artillery hit (F8.2)
            if (frac < e.degraded_below) c = static_cast<std::uint8_t>(c | kCrossDegraded);
            if (frac < ask) c = static_cast<std::uint8_t>(c | kCrossAsk);
        } else {
            if (1.0 - frac >= f.attack_stop) c = static_cast<std::uint8_t>(c | kCrossAttackStop);
            if (1.0 - frac >= f.defence_break) c = static_cast<std::uint8_t>(c | kCrossDefenceBreak);
        }
        return c;
    }

    void Halt(std::size_t a, double h1, HaltReason why) {
        Axis& x = axes_[a];
        x.status = AxisStatus::Halted;
        x.halted = why;
        fscl_dirty_ = true;
        // The sector goes quiet: its attackers hold where they are, in contact.
        for (int fi : x.first) Hold(static_cast<std::size_t>(fi), h1);
        for (int fi : x.defenders) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) SetRest(static_cast<std::size_t>(fi), LossAction::Inactive, h1);
        }
        for (int fi : x.depth_defenders) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (!f.spent && f.contact_from_h >= 0.0) SetRest(static_cast<std::size_t>(fi), LossAction::Inactive, h1);
        }
        Note(h1, GroundNote::AxisHalted, static_cast<int>(a), -1, x.sector, x.depth_m, why);
        AxisAtOnce(Side::Enemy, a, h1);
        WakeAfterReaction(top_[1], h1, 0x7000ull + a);  // the senior hears of it: his echelons may go elsewhere
    }

    // ---- the commanders' decisions

    void Decide(int c, double h, const airwar::LineOfContact& line) {
        GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        ++g.decisions;
        ++profile_.decisions;
        if (g.formation >= 0) UnitDecision(c, h);
        if (g.formation >= 0) Rotate(c, h, line);  // U1: his regiments' reliefs (F3.6)
        if (g.side == Side::Enemy) {
            AnswerRequests(c, h, line);
            if (g.top) EnemyTop(c, h, line);
        } else {
            AnswerRequests(c, h, line);
            if (g.top) OurTop(c, h, line);
            if (g.front) FrontTop(c, h, line);
        }
    }

    // His own formation's state (commanders.hpp DecideUnit).
    void UnitDecision(int c, double h) {
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        const std::size_t i = static_cast<std::size_t>(g.formation);
        Formation& f = forms_[i];
        if (f.spent) return;
        const GroundTables& t = data_->tables;
        const GroundDoctrineDef& d = Doctrine(f.unit.side);
        UnitSituation s;
        s.lines = d.effectiveness.kind == EffectivenessKind::Lines;
        s.fraction = OwnFraction(i);  // he knows his own unit
        s.ask_line = AskWithdrawLineOf(t, d.effectiveness, g.traits);
        if (HitKnown(i)) s.ask_line = std::max(s.ask_line, d.effectiveness.hq_hit_ineffective_below);  // F8.2
        s.degraded_line = d.effectiveness.degraded_below;
        s.attack_stop = f.attack_stop;
        s.defence_break = f.defence_break;
        const int on = f.axis >= 0 ? f.axis : f.raid_axis;
        s.attacking = f.unit.side == Side::Enemy && on >= 0 && !f.second && axes_[static_cast<std::size_t>(on)].status == AxisStatus::Attacking &&
                      std::find(axes_[static_cast<std::size_t>(on)].first.begin(), axes_[static_cast<std::size_t>(on)].first.end(), static_cast<int>(i)) !=
                          axes_[static_cast<std::size_t>(on)].first.end();
        s.attack_stopped = f.attack_stopped;
        s.engaged = f.last_fought_h >= h - 1.0 - 1e-9;
        s.asked = f.asked;
        s.asked_for_h = f.asked && RelievedBy(i) < 0 ? h - f.asked_h : 0.0;  // a relief on its way is his answer: hold until it comes
        s.hold_h = HoldWithoutOrderHoursOf(t, g.traits);
        s.needs_order = d.withdraw_needs_order;
        s.is_top = g.top;
        s.disperse_not_retreat = d.disperse_rather_than_retreat;
        s.reported = f.reported;
        const UnitAct act = DecideUnit(s);
        switch (act) {
            case UnitAct::None:
                break;
            case UnitAct::Report:
                f.reported = true;
                Order(h, GroundOrder::Reported, c, static_cast<int>(i), f.axis, s.fraction);
                ReportAtOnce(i, h, AxisOfFormation(i), SitCause::Reported);
                WakeAfterReaction(g.senior, h, 0x8000ull + i);
                break;
            case UnitAct::Ask:
                f.asked = true;
                f.asked_h = h;
                Order(h, GroundOrder::WithdrawAsked, c, static_cast<int>(i), AxisOfFormation(i), s.fraction);
                ReportAtOnce(i, h, AxisOfFormation(i), SitCause::Asked);
                WakeAfterReaction(g.senior, h, 0x9000ull + i);
                break;
            case UnitAct::Withdraw:
                Order(h, GroundOrder::WithdrawDecided, c, static_cast<int>(i), AxisOfFormation(i), s.fraction);
                Withdraw(i, h);
                break;
            case UnitAct::Disperse:
                Disperse(i, h, c, s.disperse_not_retreat ? 2.0 : 0.0);
                break;
            case UnitAct::StopAttack:
                f.attack_stopped = true;
                Hold(i, h);
                Order(h, GroundOrder::AttackStopped, c, static_cast<int>(i), f.axis, s.fraction);
                ReportAtOnce(i, h, f.axis, SitCause::AttackStopped);
                WakeAfterReaction(g.senior, h, 0xA000ull + i);
                break;
        }
        // Waiting on an answer under the line: he looks again when he can hold no longer (after that, when he next fights).
        if (!f.spent && f.asked && RelievedBy(i) < 0 && f.asked_h + s.hold_h > h + 1e-9) Wake(c, f.asked_h + s.hold_h);
    }

    // The axis a formation fights on (an attacker's, or the first an our formation defends), -1 none.
    int AxisOfFormation(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.unit.side == Side::Enemy) return f.axis >= 0 ? f.axis : f.raid_axis;
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            const Axis& x = axes_[a];
            if (std::find(x.defenders.begin(), x.defenders.end(), static_cast<int>(i)) != x.defenders.end()) return static_cast<int>(a);
            if (std::find(x.depth_defenders.begin(), x.depth_defenders.end(), static_cast<int>(i)) != x.depth_defenders.end()) return static_cast<int>(a);
            if (std::find(x.counter.begin(), x.counter.end(), static_cast<int>(i)) != x.counter.end()) return static_cast<int>(a);
        }
        return -1;
    }

    // A senior's answers to his units' requests to withdraw (03 sections 5.2-5.4): the enemy's senior permits (its doctrine
    // withdraws and re-forms the ineffective); ours permits behind the next, sends a relief, or refuses.
    void AnswerRequests(int c, double h, const airwar::LineOfContact& line) {
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            if (f.spent || !f.asked || f.cmdr < 0 || cmdrs_[static_cast<std::size_t>(f.cmdr)].senior != c || f.relief_for >= 0) continue;
            if (RelievedBy(i) >= 0) continue;  // a relief is on its way
            const bool ours = f.unit.side == Side::Ours;
            const int behind = ours ? NextBehind(i) : -1;
            const int relief = ours && behind < 0 ? FreeFormation() : -1;
            switch (AnswerRequest(behind >= 0, relief >= 0, !ours)) {
                case RequestAnswer::Permit:
                    Order(h, GroundOrder::WithdrawOrdered, c, static_cast<int>(i), AxisOfFormation(i), SeenFraction(f.unit.side, i), behind);
                    if (ours) SitOrderTo(h, GroundOrder::WithdrawOrdered, c, static_cast<int>(i), AxisOfFormation(i), SeenFraction(f.unit.side, i), behind);
                    Withdraw(i, h);
                    break;
                case RequestAnswer::Relieve: {
                    Formation& r = forms_[static_cast<std::size_t>(relief)];
                    const int a = AxisOfFormation(i);
                    r.free = false;
                    r.task = Task::Relief;
                    r.task_axis = a;
                    r.relief_for = static_cast<int>(i);
                    r.unit.state = UnitState::March;
                    const double at = h + PlanningOf(c, 0xB000ull + i) + (a >= 0 ? MarchHours(r, static_cast<std::size_t>(a), line, h) : 0.0);
                    Push(at, EventKind::Arrive, a, relief, 0, Task::Relief);
                    Order(h, GroundOrder::ReliefOrdered, c, relief, a, at - h, static_cast<int>(i));
                    SitOrderTo(h, GroundOrder::ReliefOrdered, c, relief, a, at - h, static_cast<int>(i));
                    break;
                }
                case RequestAnswer::Refuse:
                    if (!f.refused) Order(h, GroundOrder::WithdrawRefused, c, static_cast<int>(i), AxisOfFormation(i), SeenFraction(f.unit.side, i));
                    f.refused = true;
                    break;
            }
        }
    }

    int RelievedBy(std::size_t i) const {
        for (std::size_t k = 0; k < forms_.size(); ++k) {
            if (forms_[k].relief_for == static_cast<int>(i) && (forms_[k].task == Task::Relief || (field_cycle_ && forms_[k].task==Task::Echelon))) return static_cast<int>(k);
        }
        return -1;
    }

    // Another of ours holding the same ground behind or beside `i` (the sector's second echelon engaged in depth, or
    // another defender there), -1 none.
    int NextBehind(std::size_t i) const {
        for (const Axis& x : axes_) {
            if (x.status != AxisStatus::Attacking && x.status != AxisStatus::Halted) continue;
            const bool holds = std::find(x.defenders.begin(), x.defenders.end(), static_cast<int>(i)) != x.defenders.end();
            if (!holds) continue;
            for (int fi : x.defenders) {
                if (fi != static_cast<int>(i) && !forms_[static_cast<std::size_t>(fi)].spent) return fi;
            }
            if (DepthEngaged(x)) {
                for (int fi : x.depth_defenders) {
                    const Formation& o = forms_[static_cast<std::size_t>(fi)];
                    if (fi != static_cast<int>(i) && !o.spent && o.task != Task::Counter) return fi;
                }
            }
        }
        return -1;
    }

    // Our first formation free for the army commander to send (a reserve or re-formed), -1 none.
    int FreeFormation() const {
        for (std::size_t k = 0; k < forms_.size(); ++k) {
            const Formation& f = forms_[k];
            if (f.unit.side == Side::Ours && f.free && !f.front && !f.spent && f.task == Task::None && CanCommit(k)) return static_cast<int>(k);
        }
        return -1;
    }

    // Where an axis's fight is now.
    Vec3 AxisPoint(const Axis& x, const airwar::LineOfContact& line) const {
        return line.PointAt(x.along_m) + line.InwardNormal(x.along_m) * x.depth_m;
    }

    // A march's hours to an axis from hour h (F3.6, 03 section 7): from the formation's place to its anchor, on the roads
    // to the anchor of the axis's route on its side of the fight, and from there to the fight, the two ends at F3.4's
    // straight line x the road factor; the whole march at F3.4's rule where either anchor or a way on the roads is missing.
    // `count` false: an estimate for a decision (F7.1's reach), not a march timed for the profile.
    double MarchHours(const Formation& f, std::size_t a, const airwar::LineOfContact& line, double h, bool count = true) {
        const Vec3 to = AxisPoint(axes_[a], line);
        const AxisAnchor* b = AxisAnchorFor(a, f.unit.side);
        const double straight = StraightHours(f.pos, to);
        if (count) {
            ++profile_.marches;
            profile_.march_straight_h += straight;
        }
        const double road = b != nullptr ? RoadHours(f.anchor, f.anchor_pos, b->id, b->pos, h) : -1.0;
        if (road < 0.0) {
            if (count) {
                ++profile_.route_fallbacks;
                profile_.march_h += straight;
            }
            return straight;
        }
        const double hours = StraightHours(f.pos, f.anchor_pos) + road + StraightHours(b->pos, to);
        if (count) profile_.march_h += hours;
        return hours;
    }

    // Sum of the power of an axis's attackers (and an echelon to come) over its defenders', by `by`'s picture.
    double AxisRatio(Side by, std::size_t a, double extra_attack) const {
        const Axis& x = axes_[a];
        double att = extra_attack, def = 0.0;
        for (int fi : x.first) {
            if (Attacks(forms_[static_cast<std::size_t>(fi)])) att += SeenPower(by, static_cast<std::size_t>(fi));
        }
        for (int fi : x.defenders) def += SeenPower(by, static_cast<std::size_t>(fi));
        if (DepthEngaged(x)) {
            for (int fi : x.depth_defenders) def += SeenPower(by, static_cast<std::size_t>(fi));
        }
        for (int fi : x.counter) def += SeenPower(by, static_cast<std::size_t>(fi));
        return def > 0.0 ? att / def : (att > 0.0 ? 1e9 : 0.0);
    }

    // The enemy's top (the Pact's army, NATO's corps, the neutral's division): echelons, stalls, resumptions.
    void EnemyTop(int c, double h, const airwar::LineOfContact& line) {
        const GroundTables& t = data_->tables;
        const GroundDoctrineDef& d = data_->enemy.doctrine;
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        const double attack_ratio = AttackRatioOf(t, d, g.traits);
        const std::size_t na = axes_.size();
        // The echelons: committed when due (the plan's hour, or their axis's first echelon worn or stopped).
        const bool time_due = offensive_h_ >= 0.0 && h - offensive_h_ >= t.second_echelon_after_h - 1e-9;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            if (f.unit.side != Side::Enemy || !f.second || f.spent || f.task != Task::None || !CanCommit(i)) continue;
            bool due = time_due;
            for (std::size_t a = 0; a < na && !due; ++a) due = !axes_[a].raid && axes_[a].status != AxisStatus::Waiting && AxisWorn(a);
            if (!due) continue;
            const double power = SeenPower(Side::Enemy, i);
            for (std::size_t a = 0; a < na; ++a) {
                const Axis& x = axes_[a];
                AxisChoice& ch = choices_[a];
                ch.attacking = !x.raid && x.status == AxisStatus::Attacking;
                ch.open = !x.raid && (x.status == AxisStatus::Attacking ||
                                      (x.status == AxisStatus::Halted && x.halted != HaltReason::Objective));
                ch.pace_km_day = SeenPace(Side::Enemy, a);
                ch.ratio_with = ch.open ? AxisRatio(Side::Enemy, a, power) : 0.0;
            }
            const int target = EchelonTarget(choices_.data(), na, f.plan_axis, d.second_echelon_to_success, t.moving_km_per_day, attack_ratio);
            if (target < 0) {
                if (!f.held_noted) Order(h, GroundOrder::EchelonHeld, c, static_cast<int>(i), f.plan_axis);
                f.held_noted = true;
                continue;
            }
            // Committed: it marches to the axis (from its plan's axis's list if it was there).
            if (f.plan_axis >= 0) {
                std::vector<int>& sec = axes_[static_cast<std::size_t>(f.plan_axis)].second;
                sec.erase(std::remove(sec.begin(), sec.end(), static_cast<int>(i)), sec.end());
            }
            if (combined_) StandDown(f);
            f.task = Task::Echelon;
            f.task_axis = target;
            f.second = false;
            f.unit.state = UnitState::March;
            ++axes_[static_cast<std::size_t>(target)].incoming;
            const double at = h + PlanningOf(c, 0xC000ull + i) + MarchHours(f, static_cast<std::size_t>(target), line, h);
            Push(at, EventKind::Arrive, target, static_cast<int>(i), 0, Task::Echelon);
            Order(h, GroundOrder::EchelonCommitted, c, static_cast<int>(i), target, at - h, f.plan_axis);
        }
        // Stalled axes with nothing coming: stopped. Halted ones our counterattack left: resumed at the attack ratio.
        const double stall_h = StallHoursOf(t, g.traits);
        for (std::size_t a = 0; a < na; ++a) {
            Axis& x = axes_[a];
            if (x.raid) continue;
            if (x.status == AxisStatus::Attacking && x.incoming == 0 && x.crossing_until_h < 0.0 && h - x.last_advance_h >= stall_h - 1e-9) {
                Order(h, GroundOrder::AxisStopped, c, -1, static_cast<int>(a), x.depth_m);
                Halt(a, h, HaltReason::Stalled);
            } else if (x.status == AxisStatus::Halted && x.halted == HaltReason::Counterattacked && x.incoming == 0 &&
                       AxisRatio(Side::Enemy, a, 0.0) >= attack_ratio) {
                Resume(a, h);
                Order(h, GroundOrder::AttackResumed, c, -1, static_cast<int>(a), x.depth_m);
            }
        }
        if (EnemyActive()) WakeAfterReaction(c, h, 0xD000ull);
    }

    // An axis whose attackers are worn: one under its degraded line, stopped on its breakpoint, or none left.
    bool AxisWorn(std::size_t a) const {
        const Axis& x = axes_[a];
        bool any = false;
        for (int fi : x.first) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (f.spent || f.attack_stopped || (f.crossed & kCrossDegraded) != 0) return true;
            any = true;
        }
        return !any;
    }

    bool EnemyActive() const {
        for (const Axis& x : axes_) {
            if (x.raid) continue;
            if (x.status == AxisStatus::Attacking || x.status == AxisStatus::Counterattacked || x.incoming > 0) return true;
            if (x.status == AxisStatus::Halted && x.halted == HaltReason::Counterattacked) return true;
        }
        for (const Formation& f : forms_) {
            if (f.unit.side == Side::Enemy && f.second && !f.spent && f.task == Task::None && !f.held_noted) return true;
        }
        return false;
    }

    void Resume(std::size_t a, double h) {
        Axis& x = axes_[a];
        x.status = AxisStatus::Attacking;
        x.halted = HaltReason::None;
        x.last_advance_h = h;
        fscl_dirty_ = true;
        for (int fi : x.first) {
            if (Attacks(forms_[static_cast<std::size_t>(fi)])) StartAttack(static_cast<std::size_t>(fi), h);
        }
        for (int fi : x.defenders) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) Settle(static_cast<std::size_t>(fi), h);
        }
        AxisAtOnce(Side::Enemy, a, h);
    }

    // Our army commander: counterattacks into a penetration of the main defensive zone, and stops one that no longer gains.
    void OurTop(int c, double h, const airwar::LineOfContact& line) {
        const GroundTables& t = data_->tables;
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        const std::size_t na = axes_.size();
        // A counterattack that has not gained ground over his reaction time stops: its force holds where it is.
        const double gain_h = DecisionHours(t, g.echelon, false, 0.0);
        for (std::size_t a = 0; a < na; ++a) {
            Axis& x = axes_[a];
            if (x.status == AxisStatus::Counterattacked && h - x.counter_advance_h >= gain_h - 1e-9) EndCounter(a, h);
        }
        TryCounter(c, h, line, false);
        if (OursActive() || (t.counter_at_tip && CounterWatch())) WakeAfterReaction(c, h, 0xF000ull);
        // F8.1: the front's commander hears of it while a penetration is a target and his reserve is free.
        if (front_cdr_ >= 0 && FrontWatch()) WakeAfterReaction(front_cdr_, h, 0xF100ull);
    }

    // The front's commander (F8.1, 03 "As built: F8.1"): a counterstrike with the national command's reserve on F7.1's rule
    // at the tip, with his own planning and reach; he keeps watching while a penetration is a target and the reserve free.
    void FrontTop(int c, double h, const airwar::LineOfContact& line) {
        TryCounter(c, h, line, true);
        if (FrontWatch()) WakeAfterReaction(c, h, 0xF000ull);
    }

    // The front's reserve is free and some penetration is a target for it.
    bool FrontWatch() const {
        if (front_form_ < 0) return false;
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            if (CounterTarget(a) && CounterCandidate(static_cast<std::size_t>(front_form_), axes_[a], true)) return true;
        }
        return false;
    }

    // The front's commander's planning for a counterstrike: drawn in the block's planning_h, a methodical man the long end.
    double FrontPlanningOf(int c, std::uint64_t salt) const {
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        const double u = airwar::Clamp01(DecisionDraw(c, salt) + data_->tables.trait_shift * TraitPull(g.traits.methodical));
        return data_->ours.front_reserve.planning_h.At(u);
    }

    // A counterattack ordered by `c`: our army commander (`front` false: his free force and the sectors' second echelons,
    // never the front's reserve) or the front's commander (`front` true: his reserve with every other candidate in his
    // reach, and only if his reserve is among them). The deepest penetration of the main zone with no counterattack on
    // it, if his force is strong enough. F7.1 (t.counter_at_tip): the deepest whose momentum is spent, of the main zone's
    // or an enemy halted in the security zone holding our ground (restoring the state border is a counterstrike's aim,
    // vr_svatos_1985 p. 28), with the force that can reach its flank in time, weighed against the enemy at its tip; else
    // F3.4's rule, against the whole axis's attackers.
    void TryCounter(int c, double h, const airwar::LineOfContact& line, bool front) {
        const GroundTables& t = data_->tables;
        const GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        const std::size_t na = axes_.size();
        int best = -1;
        for (std::size_t a = 0; a < na; ++a) {
            if (!CounterTarget(a)) continue;
            if (t.counter_at_tip && !MomentumSpent(a)) continue;
            if (best < 0 || SeenDepth(Side::Ours, a) > SeenDepth(Side::Ours, static_cast<std::size_t>(best))) best = static_cast<int>(a);
        }
        if (best < 0) return;
        const std::size_t a = static_cast<std::size_t>(best);
        Axis& x = axes_[a];
        double ours = 0.0, theirs = 0.0;
        const double plan_h = front ? FrontPlanningOf(c, 0xE000ull + a) : PlanningOf(c, 0xE000ull + a);
        const double reach_h = front ? data_->ours.front_reserve.reach_h : t.counter_reach_h;
        bool reserve_in = false;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (!CounterCandidate(i, x, front)) continue;
            if (t.counter_at_tip) {
                reach_[i] = plan_h + MarchHours(forms_[i], a, line, h, false);
                if (reach_[i] > reach_h + 1e-9) continue;
            }
            ours += SeenPower(Side::Ours, i);
            reserve_in = reserve_in || static_cast<int>(i) == front_form_;
        }
        if (front && !reserve_in) return;
        if (t.counter_at_tip) {
            theirs = TipPower(Side::Ours, a);
        } else {
            for (int fi : x.first) theirs += SeenPower(Side::Ours, static_cast<std::size_t>(fi));
        }
        const double ratio = theirs > 0.0 ? ours / theirs : (ours > 0.0 ? 1e9 : 0.0);
        if (front) front_best_ratio_ = std::max(front_best_ratio_, ratio);
        if (!(ours > 0.0) || !WantsCounterattack(ratio, CounterattackRatioOf(t, g.traits))) return;
        // F7.1: the force goes in together at one hour, its slowest formation's (reznichenko_1984 pp. 177-179: a
        // counterattack's line and time of deployment are set for the whole force); F3.4's rule, each as it arrives.
        std::vector<std::pair<std::size_t, double>>& go = counter_go_;
        go.clear();
        double together_h = h;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (!CounterCandidate(i, x, front)) continue;
            if (t.counter_at_tip && reach_[i] > reach_h + 1e-9) continue;
            const double at = h + plan_h + MarchHours(forms_[i], a, line, h);
            go.emplace_back(i, at);
            together_h = std::max(together_h, at);
        }
        for (const std::pair<std::size_t, double>& p : go) {
            const std::size_t i = p.first;
            Formation& f = forms_[i];
            f.free = false;
            f.task = Task::Counter;
            if (paths_) f.approach=PickShoulder(x,Side::Ours,FormationTrack(i).start,line);
            f.task_axis = best;
            f.unit.state = UnitState::March;
            ++x.counter_incoming;
            Push(t.counter_at_tip ? together_h : p.second, EventKind::Arrive, best, static_cast<int>(i), 0, Task::Counter);
            SitOrderTo(h, GroundOrder::CounterattackOrdered, c, static_cast<int>(i), best, ratio, -1);
        }
        Order(h, GroundOrder::CounterattackOrdered, c, -1, best, ratio);
        counter_ratio_sum_ += ratio;
        if (front) {
            ++front_orders_;
            front_ratio_sum_ += ratio;
        }
    }

    // ---- our counterattack at the penetration's tip (F7.1, docs/fronts/03_GROUND_WAR.md "As built: F7.1")

    // A formation's share at the tip: its first echelon's regiments (F3.6) and its artillery's fire at the levels' support
    // weight (fire reaches the flank, the assault does not); a formation without regiments is all first echelon.
    double TipShareOf(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.regiment_count <= 0) return 1.0;
        const double sw = data_->tables.levels_support_weight;
        double s = 0.0;
        for (int k = 0; k < f.regiment_count; ++k) {
            const Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
            s += r.support ? sw * r.part : (r.first ? r.part : 0.0);
        }
        return s;
    }
    // Its first echelon's regiments (a formation without regiments: one).
    int TipUnitsOf(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.regiment_count <= 0) return 1;
        int n = 0;
        for (int k = 0; k < f.regiment_count; ++k) {
            const Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
            n += r.first && !r.support ? 1 : 0;
        }
        return std::max(n, 1);
    }
    // The share of an axis's attackers' first echelons at its tip: the tip is one breakthrough sector wide, so it holds as many
    // regiments as one formation's first echelon (F3.6: the breakthrough's width over a regiment's attack frontage), of all the
    // first-echelon regiments its attackers bring (by our picture those believed in the fight; by the truth those not spent).
    double TipFraction(std::size_t a, bool truth) const {
        int units = 0, most = 0;
        for (int fi : axes_[a].first) {
            const std::size_t i = static_cast<std::size_t>(fi);
            if (forms_[i].spent || (!truth && !(SeenPower(Side::Ours, i) > 0.0))) continue;
            const int u = TipUnitsOf(i);
            units += u;
            most = std::max(most, u);
        }
        return units > 0 ? std::min(1.0, static_cast<double>(most) / units) : 0.0;
    }
    // The enemy at an axis's tip and flanks as `by` believes it: its attackers' power at the tip (TipShareOf) times the tip's
    // fraction of their first echelons.
    double TipPower(Side by, std::size_t a) const {
        double p = 0.0;
        for (int fi : axes_[a].first) {
            const std::size_t i = static_cast<std::size_t>(fi);
            if (forms_[i].spent) continue;
            p += SeenPower(by, i) * TipShareOf(i);
        }
        return p * TipFraction(a, by != Side::Ours);
    }
    // The penetration's momentum is spent (our picture): the axis halted, its advance over the last day under the slowest
    // sustained advance (commanders.moving_km_per_day, hero_1972_oralfore), or its attackers believed under our doctrine's
    // degraded line (mt_novoselov_replacement p. 9).
    bool MomentumSpent(std::size_t a) const {
        const Axis& x = axes_[a];
        if (x.status == AxisStatus::Halted) return true;
        if (SeenPace(Side::Ours, a) < data_->tables.moving_km_per_day) return true;
        double est = 0.0, now = 0.0;
        for (int fi : x.first) {
            const Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (f.spent) continue;
            est += f.base_establishment;
            now += f.base_establishment * SeenFraction(Side::Ours, static_cast<std::size_t>(fi));
        }
        return est > 0.0 && now / est < data_->ours.doctrine.effectiveness.degraded_below;
    }
    // An axis our army commander may counterattack: a penetration of the main defensive zone (F7.1: or the enemy halted
    // in the security zone, holding our ground) attacking or halted, with no counterattack on it or coming, and not again
    // until the enemy has advanced since the last ended.
    bool CounterTarget(std::size_t a) const {
        const Axis& x = axes_[a];
        if (x.raid || x.counter_incoming > 0 || !x.counter.empty()) return false;
        const bool held = data_->tables.counter_at_tip && x.status == AxisStatus::Halted && SeenDepth(Side::Ours, a) > 1000.0;
        if (!x.through_zone && !held) return false;
        if (x.counter_end_h >= 0.0 && x.last_advance_h <= x.counter_end_h + 1e-9) return false;
        return x.status == AxisStatus::Attacking || x.status == AxisStatus::Halted;
    }
    // A penetration with a force free to counterattack it: our army commander keeps watching it (F7.1).
    bool CounterWatch() const {
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            if (!CounterTarget(a)) continue;
            for (std::size_t i = 0; i < forms_.size(); ++i) {
                if (CounterCandidate(i, axes_[a], false)) return true;
            }
        }
        return false;
    }

    // Ours that may counterattack on an axis: free (a reserve, re-formed), or the sector's second echelon. The national
    // command's reserve (F8.1) only for the front's commander (`front`), who may also send the army's.
    bool CounterCandidate(std::size_t i, const Axis& x, bool front) const {
        const Formation& f = forms_[i];
        if (f.unit.side != Side::Ours || f.spent || f.task != Task::None) return false;
        if (f.role == DeployRole::Support) return false;
        if ((f.front && !front) || !CanCommit(i)) return false;
        if (f.free) return true;
        return std::find(x.depth_defenders.begin(), x.depth_defenders.end(), static_cast<int>(i)) != x.depth_defenders.end();
    }

    bool OursActive() const {
        for (const Axis& x : axes_) {
            if (x.raid) continue;
            if (x.status == AxisStatus::Attacking || x.status == AxisStatus::Counterattacked || x.counter_incoming > 0) return true;
        }
        return false;
    }

    // Our counterattack ends: its force goes over to the defence on the axis; the enemy's senior decides whether to resume.
    void EndCounter(std::size_t a, double h) {
        Axis& x = axes_[a];
        for (int fi : x.counter) {
            Formation& f = forms_[static_cast<std::size_t>(fi)];
            if (paths_) f.approach=0;
            f.task = Task::None;
            f.task_axis = -1;
            if (f.spent) continue;
            f.unit.posture = Posture::HastyDefence;
            f.unit.state = UnitState::InLine;
            if (std::find(x.defenders.begin(), x.defenders.end(), fi) == x.defenders.end() &&
                std::find(x.depth_defenders.begin(), x.depth_defenders.end(), fi) == x.depth_defenders.end()) {
                x.defenders.push_back(fi);
            }
        }
        x.counter.clear();
        x.counter_end_h = h;
        bool attackers = false;
        for (int fi : x.first) attackers = attackers || !forms_[static_cast<std::size_t>(fi)].spent;
        x.status = AxisStatus::Halted;
        x.halted = attackers ? HaltReason::Counterattacked : HaltReason::Spent;
        for (int fi : x.first) Hold(static_cast<std::size_t>(fi), h);
        Order(h, GroundOrder::CounterattackEnds, top_[0], -1, static_cast<int>(a), x.depth_m);
        AxisAtOnce(Side::Ours, a, h);
        AxisAtOnce(Side::Enemy, a, h);
        WakeAfterReaction(top_[1], h, 0x7100ull + a);
    }

    // ---- orders carried out

    // A march done: an echelon joins its axis's attack, a counterattack force goes in, a relief takes over.
    void Arrive(std::size_t i, int a, Task task, double h, const airwar::LineOfContact& line) {
        Formation& f = forms_[i];
        if (field_cycle_ && (f.task!=task || f.task_axis!=a)) {
            if (a>=0 && task==Task::Echelon) --axes_[static_cast<std::size_t>(a)].incoming;
            if (a>=0 && task==Task::Counter) --axes_[static_cast<std::size_t>(a)].counter_incoming;
            return;
        }
        if (a < 0) {
            f.task = Task::None;
            return;
        }
        Axis& x = axes_[static_cast<std::size_t>(a)];
        // An ETA is the earliest commitment time. Do not apply the power
        // of a reserve still on the other bank. Check again next hour.
        const auto ready=[&]() {
            if (!ColumnReady(i)) return false;
            if (task==Task::Counter && data_->tables.counter_at_tip) {
                for (std::size_t j=0;j<forms_.size();++j) {
                    const auto& peer=forms_[j];
                    if (peer.task==task && peer.task_axis==a && peer.unit.state==UnitState::March &&
                        !peer.spent && !ColumnReady(j)) return false;
                }
            }
            return true;
        };
        if (paths_ && !f.spent && f.task==task && f.unit.state==UnitState::March && !ready()) {
            Push(h+1.,EventKind::Arrive,a,static_cast<int>(i),0,task);
            return;
        }
        switch (task) {
            case Task::None:
                break;
            case Task::Echelon:
                --x.incoming;
                f.task = Task::None;
                if (f.spent) break;
                f.axis = a;
                f.pos = AxisPoint(x, line);
                MoveAnchor(f, static_cast<std::size_t>(a));
                if (std::find(x.first.begin(), x.first.end(), static_cast<int>(i)) == x.first.end()) x.first.push_back(static_cast<int>(i));
                if (field_cycle_ && f.relief_for>=0) {
                    const int old=f.relief_for;
                    f.relief_for=-1;
                    if (!forms_[static_cast<std::size_t>(old)].spent) {
                        Order(h,GroundOrder::Relieved,f.cmdr,old,a,0.,static_cast<int>(i));
                        ++cycle_[static_cast<std::size_t>(old)].handovers;
                        Withdraw(static_cast<std::size_t>(old),h);
                    }
                }
                if (x.status == AxisStatus::Halted && x.halted != HaltReason::Objective) {
                    Resume(static_cast<std::size_t>(a), h);
                    Order(h, GroundOrder::AttackResumed, top_[1], static_cast<int>(i), a, x.depth_m);
                }
                if (x.status == AxisStatus::Attacking) {
                    StartAttack(i, h);
                } else {
                    Hold(i, h);
                    f.unit.state = UnitState::InLine;
                }
                break;
            case Task::Counter:
                --x.counter_incoming;
                if (f.spent || f.task != Task::Counter) break;
                f.pos = AxisPoint(x, line);
                f.arrived = f.unit.side == Side::Ours;
                ++places_version_;
                MoveAnchor(f, static_cast<std::size_t>(a));
                if (x.status != AxisStatus::Attacking && x.status != AxisStatus::Halted && x.status != AxisStatus::Counterattacked) {
                    f.task = Task::None;
                    f.free = true;
                    break;
                }
                Settle(i, h);
                f.unit.posture = Posture::Attack;
                f.unit.state = UnitState::InLine;
                x.counter.push_back(static_cast<int>(i));
                if (x.status != AxisStatus::Counterattacked) {
                    for (int fi : x.first) Settle(static_cast<std::size_t>(fi), h);
                    x.status = AxisStatus::Counterattacked;
                    x.counter_start_h = x.counter_advance_h = h;
                    Order(h, GroundOrder::CounterattackStarts, top_[0], static_cast<int>(i), a, x.depth_m);
                    AxisAtOnce(Side::Ours, static_cast<std::size_t>(a), h);
                    AxisAtOnce(Side::Enemy, static_cast<std::size_t>(a), h);
                    WakeAfterReaction(top_[1], h, 0x7200ull + static_cast<std::uint64_t>(a));
                }
                break;
            case Task::Relief: {
                f.task = Task::None;
                const int old = f.relief_for;
                f.relief_for = -1;
                if (f.spent) break;
                f.pos = AxisPoint(x, line);
                f.arrived = f.unit.side == Side::Ours;
                ++places_version_;
                MoveAnchor(f, static_cast<std::size_t>(a));
                f.unit.state = UnitState::InLine;
                f.unit.posture = Posture::PreparedDefence;
                Settle(i, h);
                f.rest = LossAction::Inactive;
                if (old >= 0) {
                    const Formation& o = forms_[static_cast<std::size_t>(old)];
                    f.first_sector = o.first_sector;
                    f.last_sector = o.last_sector;
                    for (Axis& y : axes_) {
                        const bool in_def = std::find(y.defenders.begin(), y.defenders.end(), old) != y.defenders.end();
                        const bool in_depth = std::find(y.depth_defenders.begin(), y.depth_defenders.end(), old) != y.depth_defenders.end();
                        if (in_def && std::find(y.defenders.begin(), y.defenders.end(), static_cast<int>(i)) == y.defenders.end()) {
                            y.defenders.push_back(static_cast<int>(i));
                        }
                        if (in_depth && std::find(y.depth_defenders.begin(), y.depth_defenders.end(), static_cast<int>(i)) == y.depth_defenders.end()) {
                            y.depth_defenders.push_back(static_cast<int>(i));
                        }
                    }
                    Order(h, GroundOrder::Relieved, f.cmdr, old, a, 0.0, static_cast<int>(i));
                    if (!o.spent) {
                        if (field_cycle_) ++cycle_[static_cast<std::size_t>(old)].handovers;
                        Withdraw(static_cast<std::size_t>(old), h);
                    }
                }
                if (std::find(x.defenders.begin(), x.defenders.end(), static_cast<int>(i)) == x.defenders.end() &&
                    std::find(x.depth_defenders.begin(), x.depth_defenders.end(), static_cast<int>(i)) == x.depth_defenders.end()) {
                    x.defenders.push_back(static_cast<int>(i));  // the unit it came for has gone: it holds the axis itself
                    if (f.first_sector < 0 || (gap_response_ && old<0)) f.first_sector = f.last_sector = x.sector;
                    if (gap_response_ && old<0) Order(h,GroundOrder::GapFilled,f.cmdr,static_cast<int>(i),a,x.depth_m);
                }
                break;
            }
        }
    }

    // Out of every axis's lists.
    void LeaveLists(int fi,double h) {
        // A relief already travelling keeps its destination but cannot pull
        // the old formation off a new posting after it has re-formed.
        const bool track=gap_response_ && field_cycle_ && forms_[static_cast<std::size_t>(fi)].unit.side==Side::Ours;
        if (track) for (auto& f:forms_) if (f.task==Task::Relief && f.relief_for==fi) f.relief_for=-1;
        for (Axis& x : axes_) {
            const auto before=x.defenders.size()+x.depth_defenders.size()+x.counter.size();
            x.first.erase(std::remove(x.first.begin(), x.first.end(), fi), x.first.end());
            x.second.erase(std::remove(x.second.begin(), x.second.end(), fi), x.second.end());
            x.defenders.erase(std::remove(x.defenders.begin(), x.defenders.end(), fi), x.defenders.end());
            x.depth_defenders.erase(std::remove(x.depth_defenders.begin(), x.depth_defenders.end(), fi), x.depth_defenders.end());
            x.counter.erase(std::remove(x.counter.begin(), x.counter.end(), fi), x.counter.end());
            if (track && !x.raid && before>x.defenders.size()+x.depth_defenders.size()+x.counter.size() &&
                !HasDefence(x)) x.vacant_h=h;
        }
    }

    // Retreat as a unit: ordered (or decided), cohesive, keeping its strength; out of the line to re-form behind.
    void Withdraw(std::size_t i, double h) {
        Formation& f = forms_[i];
        if (f.spent) return;
        const int on = AxisOfFormation(i);
        Settle(i, h);
        f.spent = true;
        f.unit.state = UnitState::Reforming;
        f.unit.posture = Posture::Withdrawal;
        f.rest = LossAction::Reserve;
        f.task = Task::None;
        f.relief_for = -1;
        if (field_cycle_) {cycle_[i].retired_axis=on;cycle_[i].retired_h=h;}
        ++f.withdrawals;
        ++places_version_;
        ReportAtOnce(i, h, on, SitCause::Withdrawn);
        LeaveLists(static_cast<int>(i),h);
        const double days = data_->tables.reform_days.At(root_.Fork(0x2EF0000000ull + i * 64 + static_cast<std::size_t>(f.withdrawals)).Uniform());
        Push(h + 24.0 * days, EventKind::Reformed, -1, static_cast<int>(i));
    }

    // Retreat dispersed: it breaks, leaves the line, a share of what is left lost as stragglers; its remnants reassemble
    // behind in 1-3 days (03 section 5.4). `why`: 0 no order came, 1 its cohesion went, 2 a rebel group's way.
    void Disperse(std::size_t i, double h, int cmdr, double why) {
        Formation& f = forms_[i];
        if (f.spent) return;
        Settle(i, h);
        Order(h, GroundOrder::Dispersed, cmdr, static_cast<int>(i), AxisOfFormation(i), why);
        const int on = AxisOfFormation(i);
        const double before_straggle = f.unit.strength;
        ApplyLoss(f, data_->tables.straggler_loss, -1.0, false);
        f.lost_straggle += before_straggle - f.unit.strength;
        f.spent = true;
        f.unit.state = UnitState::Dispersed;
        f.unit.posture = Posture::Withdrawal;
        f.rest = LossAction::Reserve;
        f.task = Task::None;
        f.relief_for = -1;
        ++f.dispersals;
        ++places_version_;
        ReportAtOnce(i, h, on, SitCause::Dispersed);
        if (gap_response_ && field_cycle_) {cycle_[i].retired_axis=on;cycle_[i].retired_h=h;}
        LeaveLists(static_cast<int>(i),h);
        const double days = data_->tables.reassemble_days.At(root_.Fork(0xD15E000000ull + i * 64 + static_cast<std::size_t>(f.dispersals)).Uniform());
        Push(h + 24.0 * days, EventKind::Reformed, -1, static_cast<int>(i));
    }

    // Re-formed behind as a smaller unit: its establishment what it has now, its cohesion whole; free for its side's top.
    void Reform(std::size_t i, double h) {
        Formation& f = forms_[i];
        if (!f.spent) return;
        if (field_cycle_ && !cycle_[i].released) return; // only an actual refit can return this formation
        if (manoeuvre_ && i<form_tracks_.size() && form_tracks_[i].count) f.pos=form_tracks_[i].start;
        f.spent = false;
        ++places_version_;
        f.settled_h = h;
        f.unit.state = UnitState::Reserve;
        f.unit.posture = Posture::HastyDefence;
        f.unit.establishment = field_cycle_ ? f.base_establishment :
            std::min(f.base_establishment, std::max(f.unit.strength, 1e-9));
        if (!field_cycle_) f.unit.cohesion = 1.0;
        for (int k = 0; k < f.regiment_count; ++k) {
            Regiment& r = regs_[static_cast<std::size_t>(f.first_regiment + k)];
            r.est_part = r.part;
            r.cohesion = 1.0;
            r.crossed = 0;
            r.reported = r.asked = false;
            r.asked_h = -1.0;
        }
        f.crossed = 0;
        f.reported = f.asked = f.refused = f.attack_stopped = f.held_noted = false;
        f.asked_h = -1.0;
        f.zone = -1;
        f.commitment = -1;
        if (combined_) StandDown(f);
        Order(h, GroundOrder::Reformed, f.cmdr, static_cast<int>(i), -1, f.base_establishment > 0.0 ? f.unit.strength / f.base_establishment : 0.0);
        ReportAtOnce(i, h, -1, SitCause::Reformed);
        if (f.unit.side == Side::Enemy) {
            if (f.raid_axis >= 0) {
                if (field_cycle_) f.unit.state=UnitState::InLine;
                return;  // a rebel group back on its line
            }
            f.axis = -1;
            f.second = true;
            WakeAfterReaction(top_[1], h, 0x2EF1000000ull + i);
        } else {
            f.free = true;
            f.first_sector = f.last_sector = -1;
            WakeAfterReaction(top_[0], h, 0x2EF2000000ull + i);
        }
    }

    // The division's order: the covering force back from its line to the next (or into the main zone).
    void LineBack(int c, std::size_t a, double h) {
        Axis& x = axes_[a];
        if (!x.line_pending) return;
        x.line_pending = false;
        ++x.next_line;
        const double to_m = x.next_line < x.lines_m.size() ? x.lines_m[x.next_line] : security_zone_m_;
        if (DefendersLeft(x) && to_m < x.objective_m) Order(h, GroundOrder::CoveringBack, c, -1, static_cast<int>(a), to_m);
    }

    // Tanks back from repair at the day's end (a share of those in repair), to formations not dispersed.
    void ReturnRepaired(double h) {
        const double rate = data_->tables.repair_return_per_day;
        if (!(rate > 0.0)) return;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            Formation& f = forms_[i];
            if (f.unit.state == UnitState::Dispersed || (field_cycle_ && cycle_[i].cut)) continue;
            bool any = false;
            for (const Holding& hd : f.holdings) any = any || hd.repair > 1e-9;
            if (!any) continue;
            Settle(i, h);
            for (std::size_t k=0;k<f.holdings.size();++k) {
                auto& hd=f.holdings[k];
                double available=hd.repair;
                if (field_cycle_ && available>0.) for (const auto& v:hulls_[i]) {
                    if (v.isolated_h && v.holding==static_cast<int>(k) && !v.direct &&
                        v.state==HullState::Workshop) available-=1.;
                }
                const double back=std::max(0.,available)*rate*(field_cycle_?cycle_[i].work:1.);
                hd.count += back;
                hd.repair -= back;
                f.tanks_returned += back;
            }
            f.unit.strength = Strength(f);
            if (field_cycle_) ++strength_version_;
        }
    }

    // ---- the rebels' raids (03 section 8)

    bool NightAt(const GroundEnv& env, double h) const {
        return airwar::TheatrePartAt(*env.theatre, start_hour_ + h + 0.5) == airwar::DayPart::Night;
    }
    // The first hour from `h` a night begins (with night_only false: now); -1 if the theatre has no clock.
    double NextNightStart(double h, const GroundEnv& env) const {
        if (!data_->enemy.plan.raids.night_only) return h;
        if (env.theatre == nullptr) return -1.0;
        for (int k = 0; k < 48; ++k) {
            const double t = h + static_cast<double>(k);
            if (NightAt(env, t) && !NightAt(env, t - 1.0)) return t;
        }
        return -1.0;
    }
    double NightEnd(double h, const GroundEnv& env) const {
        if (!data_->enemy.plan.raids.night_only || env.theatre == nullptr) return h + 12.0;
        for (int k = 1; k < 48; ++k) {
            const double t = h + static_cast<double>(k);
            if (!NightAt(env, t)) return t;
        }
        return h + 12.0;
    }

    // The rebels' commander at nightfall: raids where his group's weight over the share of our line it meets reaches his
    // ratio, the best first, as many as a night's raids.
    void RaidNight(int c, double h, const GroundEnv& env) {
        const GroundTables& t = data_->tables;
        const RaidsDef& raids = data_->enemy.plan.raids;
        GroundCommander& g = cmdrs_[static_cast<std::size_t>(c)];
        ++g.decisions;
        ++profile_.decisions;
        ValueRange band = t.attack_ratio_range;
        band.lo = std::min(band.lo, raids.min_ratio);
        band.hi = std::max(band.hi, raids.min_ratio);
        const double need = ShiftedThreshold(raids.min_ratio, band, -TraitPull(g.traits.boldness), t.trait_shift);
        for (int n = 0; n < raids.per_night; ++n) {
            int best = -1;
            double best_r = need;
            for (std::size_t a = 0; a < axes_.size(); ++a) {
                const Axis& x = axes_[a];
                if (!x.raid || x.status != AxisStatus::Waiting) continue;
                const int fi = RaidGroup(a);
                if (fi < 0) continue;
                double def = 0.0;
                for (int di : x.defenders) def += SeenPower(Side::Enemy, static_cast<std::size_t>(di)) * x.raid_share;
                const double r = def > 0.0 ? SeenPower(Side::Enemy, static_cast<std::size_t>(fi)) / def : 1e9;
                if (r >= best_r) {
                    best_r = r;
                    best = static_cast<int>(a);
                }
            }
            if (best < 0) break;
            Axis& x = axes_[static_cast<std::size_t>(best)];
            const int fi = RaidGroup(static_cast<std::size_t>(best));
            x.status = AxisStatus::Attacking;
            x.halted = HaltReason::None;
            x.start_h = x.last_advance_h = h;
            x.first.push_back(fi);
            StartAttack(static_cast<std::size_t>(fi), h);
            for (int di : x.defenders) {
                if (!forms_[static_cast<std::size_t>(di)].spent) Settle(static_cast<std::size_t>(di), h);
            }
            Order(h, GroundOrder::RaidStarts, c, fi, best, best_r >= 1e8 ? 0.0 : best_r);  // 0: nobody holds there
        }
        Push(NightEnd(h, env), EventKind::RaidEnd);
    }

    // The raid group of a raid axis, if it is fit to raid (-1 otherwise).
    int RaidGroup(std::size_t a) const {
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            const Formation& f = forms_[i];
            if (f.raid_axis == static_cast<int>(a)) return f.spent ? -1 : static_cast<int>(i);
        }
        return -1;
    }

    // Dawn: the raids go back to their lines (raided, not held); the next night's are planned.
    void RaidEnd(double h, const GroundEnv& env) {
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            if (axes_[a].raid && axes_[a].status == AxisStatus::Attacking) EndRaid(a, h);
        }
        const double night = NextNightStart(h, env);
        if (night >= 0.0 && top_[1] >= 0) Push(night, EventKind::RaidNight, -1, top_[1]);
    }

    void EndRaid(std::size_t a, double h) {
        Axis& x = axes_[a];
        Order(h, GroundOrder::RaidEnds, top_[1], x.first.empty() ? -1 : x.first.front(), static_cast<int>(a), x.depth_m);
        for (int fi : x.first) Hold(static_cast<std::size_t>(fi), h);
        for (int di : x.defenders) {
            if (!forms_[static_cast<std::size_t>(di)].spent) SetRest(static_cast<std::size_t>(di), LossAction::Inactive, h);
        }
        x.first.clear();
        x.status = AxisStatus::Waiting;
        x.depth_m = 0.0;
        x.pace_km_day = 0.0;
        moved_[a] = 1;
    }

    // ---- each side's picture (F3.5, picture.hpp)

    static std::size_t PictureIndex(Side s) { return s == Side::Ours ? 0u : 1u; }

    void PushEvent(Event e) {
        e.seq = seq_++;
        queue_.push_back(e);
        std::push_heap(queue_.begin(), queue_.end(), Later());
    }

    // Sized for the war; its first beliefs (its own units as they stand, the other side's as peacetime intelligence
    // estimated them, the line at the border); its scheduled reports queued. With the tables' truth switch (tests) no
    // report is ever queued: the commanders read the truth.
    void BuildPictures(const airwar::LineOfContact& line) {
        const PictureTables& pt = data_->tables.picture;
        for (std::size_t k = 0; k < 2; ++k) {
            const Side by = k == 0 ? Side::Ours : Side::Enemy;
            GroundPicture& p = pictures_[k];
            p.Size(by, forms_.size(), axes_.size(), line.StationCount(), line.SectorCount());
            for (std::size_t i = 0; i < forms_.size(); ++i) {
                p.units[i] = Observe(i, by, forms_[i].unit.side == by ? PictureSource::Own : PictureSource::Prior, 0.0);
            }
            for (std::size_t s = 0; s < line.StationCount(); ++s) p.line_m[s] = line.StationOffset(s);
        }
        if (pt.truth) return;
        const double first = NextReportHour(0.0, ReportPeriodHours());
        Push(first, EventKind::ReportsDue, -1, 0);
        Push(first, EventKind::ReportsDue, -1, 1);
        Push(NextReportHour(0.0, 24.0 / static_cast<double>(std::max(1, pt.army_intel_per_day))), EventKind::IntelDue);
    }

    double ReportPeriodHours() const { return 24.0 / static_cast<double>(std::max(1, data_->tables.division_reports_per_day)); }

    // The first scheduled report's hour at or after `h`: the local report_first_h, then every `period`.
    double NextReportHour(double h, double period) const {
        const double first = data_->tables.picture.report_first_h;
        const double abs_h = start_hour_ + h;
        const double k = std::ceil((abs_h - first) / period - 1e-9);
        return first + k * period - start_hour_;
    }

    // The sector a formation is seen in: its axis's, the sector it holds or its task's (-1 behind the line).
    int SectorOfFormation(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.unit.side == Side::Enemy) {
            if (f.axis >= 0) return axes_[static_cast<std::size_t>(f.axis)].sector;
            if (f.raid_axis >= 0) return axes_[static_cast<std::size_t>(f.raid_axis)].sector;
            return f.first_sector;
        }
        if (f.first_sector >= 0) return f.first_sector;
        if (f.task_axis >= 0) return axes_[static_cast<std::size_t>(f.task_axis)].sector;
        return -1;
    }

    // A report of formation `i` compiled at `h` by `by`'s source: the truth then times the source's factor.
    UnitBelief Observe(std::size_t i, Side by, PictureSource src, double h) const {
        const Formation& f = forms_[i];
        const GroundTables& t = data_->tables;
        UnitBelief b;
        b.sector = SectorOfFormation(i);
        b.factor = BeliefFactor(root_, by, src, b.sector, h, SourceSigma(t.picture, src));
        const double s = h > f.settled_h ? StrengthAt(i, h) : f.unit.strength;
        b.fraction = (f.unit.establishment > 0.0 ? s / f.unit.establishment : 0.0) * b.factor;
        b.power = f.spent ? 0.0 : UnitPower(t, s, f.unit.supply, f.unit.cohesion) * b.factor;
        b.observed_h = h;
        b.posture = f.unit.posture;
        b.source = src;
        b.out = f.spent;
        return b;
    }

    // ---- our reports as compiled (F3.8): logged where the picture's are made; the picture itself is untouched.

    bool SitOn() const { return !data_->tables.picture.truth; }

    // The unit that reports an axis: the first of ours defending on it, else counterattacking, else the sector's second
    // echelon (-1 none: nobody of ours is there to report it).
    int ReporterOf(const Axis& x) const {
        for (int fi : x.defenders) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) return fi;
        }
        for (int fi : x.counter) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) return fi;
        }
        for (int fi : x.depth_defenders) {
            if (!forms_[static_cast<std::size_t>(fi)].spent) return fi;
        }
        return -1;
    }

    SitAxis SitAxisOf(std::size_t a, double h) const {
        const Axis& x = axes_[a];
        SitAxis s;
        s.axis = static_cast<int>(a);
        s.sector = x.sector;
        s.depth_m = x.depth_m;
        s.pace_km_day = x.pace_km_day;
        s.counterattacked = x.status == AxisStatus::Counterattacked;
        double sum = 0.0;
        for (int fi : x.first) {
            if (forms_[static_cast<std::size_t>(fi)].spent) continue;
            sum += Observe(static_cast<std::size_t>(fi), Side::Ours, PictureSource::Contact, h).fraction;
            ++s.enemy_n;
        }
        s.enemy_fraction = s.enemy_n > 0 ? sum / static_cast<double>(s.enemy_n) : 0.0;
        return s;
    }

    // The unit's own return as its staff compiled it at h: what it believes of itself, and the air attacks it counted since
    // its last return (taken off the tally).
    SitReport SitReturnOf(std::size_t i, double h, SitCause why) {
        Formation& f = forms_[i];
        const UnitBelief b = Observe(i, Side::Ours, PictureSource::Own, h);
        SitReport r;
        r.h = h;
        r.formation = static_cast<int>(i);
        r.cause = why;
        r.own = true;
        r.fraction = b.fraction;
        r.supply = std::min(1.0, std::max(0.0, f.unit.supply * b.factor));
        r.sector = b.sector;
        r.posture = b.posture;
        r.out = b.out;
        r.strikes = f.air_hits;
        r.struck = f.air_lost * b.factor;
        f.air_hits = 0;
        f.air_lost = 0.0;
        r.axes_first = static_cast<std::uint32_t>(sit_axes_.size());
        return r;
    }

    // Scheduled: every unit of ours returns, with the axes it reports (those the picture's batch reports too).
    void SitBatch(double h) {
        if (!SitOn()) return;
        const GroundPicture& p = pictures_[0];
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (forms_[i].unit.side != Side::Ours) continue;
            SitReport r = SitReturnOf(i, h, SitCause::Scheduled);
            for (std::size_t a = 0; a < axes_.size(); ++a) {
                const Axis& x = axes_[a];
                const AxisBelief& b = p.axes[a];
                if (x.status == AxisStatus::Waiting && x.depth_m == 0.0 && b.depth_m == 0.0 && b.pace_km_day == 0.0 && !b.counterattacked) continue;
                if (ReporterOf(x) != static_cast<int>(i)) continue;
                sit_axes_.push_back(SitAxisOf(a, h));
                r.axes_count = static_cast<std::uint16_t>(r.axes_count + 1);
            }
            sit_reports_.push_back(r);
        }
    }

    // At once: a unit's return, with the axis it fights on.
    void SitAtOnce(std::size_t i, double h, int axis, SitCause why) {
        if (!SitOn()) return;
        SitReport r = SitReturnOf(i, h, why);
        if (axis >= 0) {
            sit_axes_.push_back(SitAxisOf(static_cast<std::size_t>(axis), h));
            r.axes_count = 1;
        }
        sit_reports_.push_back(r);
    }

    // At once: an axis's news (a breakthrough, a halt, our counterattack's start or end) from the unit on it.
    void SitAxisNews(std::size_t a, double h) {
        if (!SitOn()) return;
        const int who = ReporterOf(axes_[a]);
        if (who < 0) return;
        SitReport r;
        r.h = h;
        r.formation = who;
        r.cause = SitCause::AxisNews;
        r.own = false;
        r.sector = axes_[a].sector;
        r.axes_first = static_cast<std::uint32_t>(sit_axes_.size());
        r.axes_count = 1;
        sit_axes_.push_back(SitAxisOf(a, h));
        sit_reports_.push_back(r);
    }

    // An order of ours, logged where it is given.
    void SitOrderTo(double h, GroundOrder o, int issuer, int formation, int axis, double value, int other) {
        if (!SitOn() || formation < 0) return;
        SitOrder s;
        s.h = h;
        s.order = o;
        s.issuer = issuer;
        s.formation = formation;
        s.axis = axis;
        s.other = other;
        s.value = value;
        sit_orders_.push_back(s);
    }

    // The enemy's strike on one of our tied objects took `lost` off its unit: the unit counts it for its next return and the
    // staff that was hit knows it at once.
    void SitStruck(std::size_t fi, const TroopsTie& t, double lost, double h, const Vec3& at) {
        if (!SitOn()) return;
        Formation& f = forms_[fi];
        const double share = f.base_establishment > 0.0 ? lost / f.base_establishment : 0.0;
        ++f.air_hits;
        f.air_lost += share;
        SitAir s;
        s.h = h;
        s.formation = static_cast<int>(fi);
        s.regiment = t.regiment;
        s.object = t.object;
        s.at = at;
        s.lost = share * BeliefFactor(root_, Side::Ours, PictureSource::Own, SectorOfFormation(fi), h, data_->tables.picture.own_sigma);
        sit_air_.push_back(s);
    }

    void PushUnitReport(Side by, std::size_t i, const UnitBelief& b, double at) {
        Event e;
        e.h = at;
        e.kind = EventKind::UnitReport;
        e.who = static_cast<int>(i);
        e.axis = static_cast<int>(PictureIndex(by));
        e.obs_h = b.observed_h;
        e.v0 = b.fraction;
        e.v1 = b.power;
        e.factor = b.factor;
        e.contact=b.contact;e.located=b.located;
        e.sector = b.sector;
        e.src = static_cast<std::uint8_t>(b.source);
        e.posture = static_cast<std::uint8_t>(b.posture);
        e.flag = b.out ? 1 : 0;
        PushEvent(e);
    }

    void PushAxisReport(Side by, std::size_t a, double obs_h, double at) {
        const Axis& x = axes_[a];
        Event e;
        e.h = at;
        e.kind = EventKind::AxisReport;
        e.who = static_cast<int>(PictureIndex(by));
        e.axis = static_cast<int>(a);
        e.obs_h = obs_h;
        e.v0 = x.depth_m;
        e.v1 = x.pace_km_day;
        if (combined_) {
            e.sector=x.sector;e.station_m=x.along_m;
            for (int j=0;j<2;++j) e.wing_m[j]=x.wing_m[j];
        }
        e.flag = x.status == AxisStatus::Counterattacked ? 1 : 0;
        PushEvent(e);
    }

    // An axis's news reported at once (a breakthrough, a halt, our counterattack): into `by`'s picture after the delay.
    void AxisAtOnce(Side by, std::size_t a, double h) {
        if (data_->tables.picture.truth) return;
        if (by == Side::Ours) SitAxisNews(a, h);
        PushAxisReport(by, a, h, h + data_->tables.picture.own_delay_h);
    }

    // A unit's report on an event (it reports, asks, stops, withdraws, breaks, re-forms): its own state into its side's
    // picture, with the enemy facing it on `axis` (contact for ours, the ground reconnaissance for the enemy's) and that
    // axis's depth.
    void ReportAtOnce(std::size_t i, double h, int axis, SitCause why) {
        const PictureTables& pt = data_->tables.picture;
        if (pt.truth) return;
        const Side by = forms_[i].unit.side;
        if (by == Side::Ours) SitAtOnce(i, h, axis, why);
        PushUnitReport(by, i, Observe(i, by, PictureSource::Own, h), h + pt.own_delay_h);
        if (axis < 0) return;
        const Axis& x = axes_[static_cast<std::size_t>(axis)];
        const PictureSource src = by == Side::Ours ? PictureSource::Contact : PictureSource::GroundRecon;
        const double at = h + SourceDelayHours(pt, src);
        if (by == Side::Ours) {
            for (int fi : x.first) PushUnitReport(by, static_cast<std::size_t>(fi), Observe(static_cast<std::size_t>(fi), by, src, h), at);
        } else {
            for (int fi : x.defenders) PushUnitReport(by, static_cast<std::size_t>(fi), Observe(static_cast<std::size_t>(fi), by, src, h), at);
            if (DepthEngaged(x)) {
                for (int fi : x.depth_defenders) PushUnitReport(by, static_cast<std::size_t>(fi), Observe(static_cast<std::size_t>(fi), by, src, h), at);
            }
            for (int fi : x.counter) PushUnitReport(by, static_cast<std::size_t>(fi), Observe(static_cast<std::size_t>(fi), by, src, h), at);
        }
        PushAxisReport(by, static_cast<std::size_t>(axis), h, h + pt.own_delay_h);
    }

    // The enemy's formations our units touch: on an axis's attack, or holding the line (a rebel group on its line).
    bool EnemyAtLine(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.unit.side != Side::Enemy || f.spent) return false;
        if (f.raid_axis >= 0 || f.first_sector >= 0) return true;
        if (f.axis < 0) return false;
        const Axis& x = axes_[static_cast<std::size_t>(f.axis)];
        return std::find(x.first.begin(), x.first.end(), static_cast<int>(i)) != x.first.end();
    }

    // Ours the enemy's ground reconnaissance sees at the line: holding a sector, or fighting on an axis.
    bool OursAtLine(std::size_t i) const {
        const Formation& f = forms_[i];
        if (f.unit.side != Side::Ours || f.spent) return false;
        if (f.first_sector >= 0 && (f.role == DeployRole::FirstEchelon || f.role == DeployRole::FlankScreen)) return true;
        const int fi = static_cast<int>(i);
        for (const Axis& x : axes_) {
            if (std::find(x.defenders.begin(), x.defenders.end(), fi) != x.defenders.end()) return true;
            if (std::find(x.counter.begin(), x.counter.end(), fi) != x.counter.end()) return true;
            if (DepthEngaged(x) && std::find(x.depth_defenders.begin(), x.depth_defenders.end(), fi) != x.depth_defenders.end()) return true;
        }
        return false;
    }

    // The enemy's air has seen one of ours lately: its picture holds an entry (not a ghost) for one of the theatre's troops
    // objects tied to the formation (F3.7), observed within air_fresh_h.
    bool AirSees(std::size_t i, double h, const GroundEnv& env) const {
        if (env.intel == nullptr || env.theatre == nullptr) return false;
        const PictureTables& pt = data_->tables.picture;
        if (forms_[i].spent) return false;
        for (const TroopsTie& t : ties_) {
            if (t.formation != static_cast<int>(i)) continue;
            const airwar::IntelEntry* e = env.intel->Find(env.theatre->objects[static_cast<std::size_t>(t.object)].id);
            if (e != nullptr && !e->ghost && h - e->observed_h <= pt.air_fresh_h) return true;
        }
        return false;
    }

    void Locate(UnitBelief& b,std::size_t i,double h,const airwar::LineOfContact& line) const {
        if (b.out) return;
        // A local report identifies an occupied grid near contact.
        // Select at observation time. It travels with the same delay
        // as the strength report, even if the vehicles have moved.
        double best=6000.;
        for (const auto& v:hulls_[i]) {
            if (!v.Operational() || v.holding<0) continue;
            const auto p=VehiclePosition(v,h);
            const double distance=std::abs(line.DistanceTo(p));
            if (distance>=best) continue;
            best=distance;b.located=true;
            b.contact={1500.*std::round(p.x/1500.),1500.*std::round(p.y/1500.),0.};
        }
    }
    void ContactUpdate(double h,const airwar::LineOfContact& line) {
        const auto& pt=data_->tables.picture;
        for (std::size_t a=0;a<axes_.size();++a) {
            const auto& x=axes_[a];
            if (x.status!=AxisStatus::Attacking && x.status!=AxisStatus::Counterattacked) continue;
            for (auto by:{Side::Enemy,Side::Ours}) {
                PushAxisReport(by,a,h,h+pt.own_delay_h);
                const auto src=by==Side::Enemy?PictureSource::GroundRecon:PictureSource::Contact;
                for (int index:by==Side::Enemy?x.defenders:x.first) {
                    const auto i=static_cast<std::size_t>(index);
                    if (by==Side::Enemy?!OursAtLine(i):!EnemyAtLine(i)) continue;
                    auto b=Observe(i,by,src,h);
                    Locate(b,i,h,line);
                    if (b.located) PushUnitReport(by,i,b,h+SourceDelayHours(pt,src));
                }
            }
        }
    }

    // A side's scheduled reports, compiled now: its own units' returns, the other side's units it sees (ours: those in
    // contact; the enemy's: those its air has seen, else those at the line), every axis's depth and pace, the line.
    void ReportsDue(Side by, double h, const GroundEnv& env, const airwar::LineOfContact& line) {
        const PictureTables& pt = data_->tables.picture;
        const std::size_t k = PictureIndex(by);
        if (by == Side::Ours) SitBatch(h);
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            PictureSource src = PictureSource::None;
            if (forms_[i].unit.side == by) {
                src = PictureSource::Own;
            } else if (by == Side::Ours) {
                if (EnemyAtLine(i)) src = PictureSource::Contact;
            } else if (AirSees(i, h, env)) {
                src = PictureSource::Air;
            } else if (OursAtLine(i)) {
                src = PictureSource::GroundRecon;
            }
            if (src==PictureSource::None) continue;
            auto b=Observe(i,by,src,h);
            if (combined_ && (src==PictureSource::Contact || src==PictureSource::GroundRecon))
                Locate(b,i,h,line);
            PushUnitReport(by,i,b,h+SourceDelayHours(pt,src));
        }
        GroundPicture& p = pictures_[k];
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            const Axis& x = axes_[a];
            const AxisBelief& b = p.axes[a];
            if (x.status == AxisStatus::Waiting && x.depth_m == 0.0 && b.depth_m == 0.0 && b.pace_km_day == 0.0 && !b.counterattacked) continue;
            PushAxisReport(by, a, h, h + pt.own_delay_h);
        }
        for (std::size_t s = 0; s < p.pending_line_m.size() && s < line.StationCount(); ++s) p.pending_line_m[s] = line.StationOffset(s);
        p.pending_line_h = h;
        Event e;
        e.h = h + pt.own_delay_h;
        e.kind = EventKind::LineReport;
        e.who = static_cast<int>(k);
        e.obs_h = h;
        PushEvent(e);
        Push(h + ReportPeriodHours(), EventKind::ReportsDue, -1, static_cast<int>(k));
    }

    // Our army's intelligence summary of the enemy's formations our units do not touch (its echelons and reserve).
    void IntelDue(double h) {
        const PictureTables& pt = data_->tables.picture;
        SitIntel summary;
        summary.compiled_h = h;
        summary.h = h + pt.army_intel_delay_h;
        summary.lines_first = static_cast<std::uint32_t>(sit_intel_lines_.size());
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            if (forms_[i].unit.side != Side::Enemy || EnemyAtLine(i)) continue;
            const UnitBelief b = Observe(i, Side::Ours, PictureSource::ArmyIntel, h);
            PushUnitReport(Side::Ours, i, b, h + pt.army_intel_delay_h);
            if (SitOn()) {
                SitIntelLine l;
                l.formation = static_cast<int>(i);
                l.sector = b.sector;
                l.fraction = b.fraction;
                l.out = b.out;
                sit_intel_lines_.push_back(l);
                summary.lines_count = static_cast<std::uint16_t>(summary.lines_count + 1);
            }
        }
        if (summary.lines_count > 0) sit_intel_.push_back(summary);
        Push(h + 24.0 / static_cast<double>(std::max(1, pt.army_intel_per_day)), EventKind::IntelDue);
    }

    // Where the enemy's own ground front is collapsing in its picture: a formation of its own on an axis (or its raid
    // line) believed under crisis_below, or our counterattack on an axis there.
    void UpdateCrisis() {
        crisis_dirty_ = false;
        GroundPicture& p = pictures_[1];
        std::fill(p.crisis.begin(), p.crisis.end(), static_cast<char>(0));
        const double below = data_->tables.picture.crisis_below;
        for (std::size_t i = 0; i < forms_.size(); ++i) {
            const Formation& f = forms_[i];
            if (f.unit.side != Side::Enemy) continue;
            const int on = f.axis >= 0 ? f.axis : f.raid_axis;
            if (on < 0) continue;
            const int s = axes_[static_cast<std::size_t>(on)].sector;
            if (s >= 0 && static_cast<std::size_t>(s) < p.crisis.size() && p.units[i].fraction < below) p.crisis[static_cast<std::size_t>(s)] = 1;
        }
        for (std::size_t a = 0; a < axes_.size(); ++a) {
            const int s = axes_[a].sector;
            if (p.axes[a].counterattacked && s >= 0 && static_cast<std::size_t>(s) < p.crisis.size()) p.crisis[static_cast<std::size_t>(s)] = 1;
        }
    }


    // ---- the line

    // The penetration's shape at a distance along the line: its depth over its breakthrough frontage, tapering to 0.
    static double PushedIn(const Axis& x, double along_m) {
        if (x.depth_m <= 0.0) return 0.0;
        const double off = std::fabs(along_m - x.along_m);
        if (x.shaped) {
            const double wing=x.wing_m[along_m<x.along_m?0:1];
            if (off<=x.half_width_m)
                return x.depth_m+(wing-x.depth_m)*off/std::max(1.,x.half_width_m);
            return wing*std::max(0.,1.-(off-x.half_width_m)/std::max(1.,x.taper_m));
        }
        if (off <= x.half_width_m) return x.depth_m;
        if (x.taper_m <= 0.0 || off >= x.half_width_m + x.taper_m) return 0.0;
        return x.depth_m * (1.0 - (off - x.half_width_m) / x.taper_m);
    }

    // The stations an axis reaches: each the deepest of the axes there (never back past the border).
    void DrawLine(std::size_t a, airwar::LineOfContact& line) {
        const Axis& x = axes_[a];
        const double lo = x.along_m - x.half_width_m - x.taper_m, hi = x.along_m + x.half_width_m + x.taper_m;
        for (std::size_t i = 0; i < line.StationCount(); ++i) {
            const double s = line.StationAlong(i);
            if (s < lo || s > hi) continue;
            double off = 0.0;
            for (const Axis& y : axes_) off = std::max(off, PushedIn(y, s));
            line.SetStationOffset(i, off);
        }
    }
};

}  // namespace groundwar
}  // namespace simcore
