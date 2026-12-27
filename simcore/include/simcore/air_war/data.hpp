// simcore/air_war/data.hpp — the enemy air command's data: the theatre, the factions and their doctrine, the officers'
// traits and quirks, and the game-balance numbers (data/air_war/, data/gameplay/air_war.json; docs/air_war/).
//
// Loaders are strict like the console's: unknown keys fail, every block names its source and confidence, numbers are
// range-checked. Doctrine comes from the research (docs/research/ENEMY_AIR_RESEARCH_2026-10.md) where a source exists
// and is a game value where none does; the files say which.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "simcore/aaa.hpp"
#include "simcore/air_radio_def.hpp"
#include "simcore/air_war/air_combat_types.hpp"
#include "simcore/air_war/campaign_rwr.hpp"
#include "simcore/em/random.hpp"
#include "simcore/air_war/air_front_def.hpp"
#include "simcore/air_war/c2_def.hpp"
#include "simcore/air_war/counter_c2.hpp"
#include "simcore/air_war/hot_phase_def.hpp"
#include "simcore/air_war/freight_def.hpp"
#include "simcore/command/air_lines.hpp"
#include "simcore/command/oob.hpp"
#include "simcore/air_war/opportunity_def.hpp"
#include "simcore/air_war/types.hpp"
#include "simcore/command/own_air.hpp"
#include "simcore/console_data.hpp"
#include "simcore/country_map.hpp"
#include "simcore/em/data.hpp"
#include "simcore/geo.hpp"
#include "simcore/json.hpp"
#include "simcore/light.hpp"
#include "simcore/reactions.hpp"
#include "simcore/vec3.hpp"

namespace simcore {
namespace airwar {

// ------------------------------------------------------------------------------------------------ the theatre

// The air defence systems a theatre object may have: the id the data uses, and how the enemy's intelligence labels it
// (NATO names, since every adversary's analysts used them or their own equivalent). The S-75M2 and S-125M1 are the
// national air defence's variants (docs/campaign/10_BRIEFING_FORCES_AND_NATION.md decision 1); "s75" and "s125" stay
// for the theatre's existing sites.
struct AirDefenceSystem {
    const char* id;
    const char* label;  // the enemy's name for it
    const char* own;    // ours, as the command post's board writes it
};

inline const std::vector<AirDefenceSystem>& AirDefenceSystems() {
    static const std::vector<AirDefenceSystem> systems = {
        {"osa", "SA-8 battery", "Оса"},
        {"kub", "SA-6 battery", "Куб"},
        {"s75", "SA-2 site", "С-75"},
        {"s75m2", "SA-2 site", "С-75М2"},
        {"s125", "SA-3 battery", "С-125"},
        {"s125m1", "SA-3 battery", "С-125М1"},
        {"strela10", "SA-13 platoon", "Стрела-10"},
        {"strela1", "SA-9 platoon", "Стрела-1"},
        {"zsu234", "ZSU-23-4 platoon", "ЗСУ-23-4"},
        {"s60", "57 mm AAA battery", "С-60"},
        {"ks30", "130 mm AAA battery", "КС-30"},
        {"zu23", "AAA", "ЗУ-23"},
        {"aaa", "AAA", "ЗА"},
        {"manpads", "MANPADS", "ПЗРК"},
    };
    return systems;
}

inline const AirDefenceSystem* FindAirDefenceSystem(const std::string& id) {
    for (const AirDefenceSystem& s : AirDefenceSystems()) {
        if (id == s.id) return &s;
    }
    return nullptr;
}

// An object's air defence, as the abstract resolver and the enemy's threat picture see it (game values).
struct DefenceDef {
    bool present = false;
    std::string system;        // an id of AirDefenceSystems(): display and notes
    double radius_m = 0.0;     // where it can engage
    double lethality = 0.0;    // chance per aircraft to be shot down on a pass through the heart of the zone (times attrition.pass_scale)
    bool low_cover = true;     // effective against low fliers
    bool medium_cover = true;  // effective against fliers at medium altitude
    bool radar = true;         // radiates: ELINT can locate it, ARMs can home on it (guns on optical sights: false)
    int missiles = -1;         // ready rounds before a reload (-1: guns, no limit)
    int radars = 1;            // fire-control radars that can each fight alone (an Osa battery's four combat vehicles: 4);
                               // an anti-radiation missile's hit takes out one of them
    int channels = 0;          // aircraft it engages at once as a flight passes (its fire channels: an S-75's or S-125's
                               // guidance radar one, an Osa battery four, the platoon's launchers four); scaled by how much
                               // of it works. 0: every aircraft in reach (the theatre the balance pass tuned)
    double max_target_mps = 0.0;  // the fastest target it can engage (the Osa-AK's 500 m/s); 0: any
};

struct TheatreObject {
    std::string id;
    std::string name;
    ObjectKind kind = ObjectKind::Depot;
    Vec3 pos;                    // theatre ENU [m]
    double value = 0.5;          // its worth to an attacker, 0..1, before the faction's weights
    double hardness = 0.5;       // 0 soft .. 1 very hard
    double repair_h = 24.0;      // hours from wrecked to working (0: not repaired in the campaign)
    double relocate_h = 0.0;     // a mobile unit moves this often (0: stays); the player's battery: the player decides
    double relocate_m = 0.0;     // how far (a unit without prepared positions)
    std::vector<Vec3> prepared;  // its prepared positions, `pos` first: it moves between these (empty: anywhere relocate_m away)
    bool mobile = false;
    bool emitter = false;        // radiates when it works (its share of the hour: `emission`)
    double emission = 0.5;       // share of each hour a radar radiates when not fighting
    bool player = false;         // the player's battery
    bool decoy = false;          // a dummy that looks like `looks_like`
    ObjectKind looks_like = ObjectKind::SamSite;
    double prior_known = 1.0;    // chance the enemy knew of it before the war (pre-war survey)
    DefenceDef defence;
    std::string c2_source;       // the battery's C2 source this object is (command/c2_sources.json id, or "pu12")
    std::string regiment_radar;  // "p19" / "p40": it feeds the PU-12's picture (scenario c2.regiment)
    double radius_m = 0.0;       // a city's built-up area (collateral damage)
    // As a target (docs/air_war/10_WEAPONS.md): its aim points and what they are, when not its kind's (weapons.json).
    int aim_points = 0;
    bool has_target_class = false;
    TargetClass target_class = TargetClass::Light;
    // A supply line's column (docs/air_war/14_LOGISTICS.md): made from TheatreDef::supply_lines, not written.
    int supply_line = -1;   // index into TheatreDef::supply_lines, or -1
    double move_mps = 0.0;  // how fast it moves: the enemy's picture of where it is spreads with it
    std::string notes;
};

// A supply line of the player's side (docs/air_war/14_LOGISTICS.md): its columns load at a depot, drive or run by road or
// rail to the troops, unload and come back, over and over. What they bring keeps the troops supplied (a march column
// brings strength: tanks and men moving up). Each column is a theatre object the enemy can find on the move and strike.
struct SupplyLineDef {
    Freight freight{};
    std::string id;
    std::string name;
    std::string from;               // where the columns load: a depot, rail junction, port or materials depot
    std::string to;                 // the troops they feed
    std::vector<std::string> via;   // objects on the way, in order (a bridge the road must cross)
    std::string net = "road";       // "road" or "rail": the country map's network it follows
    ObjectKind column = ObjectKind::Convoy;  // Convoy and Column by road, Train by rail
    int columns = 2;
    int vehicles = 30;              // trucks, wagons, or tanks and carriers in each column
    std::string carries;            // what: ammunition and fuel; tanks and their crews
    double speed_mps = 7.0;         // its average on the move, halts included
    double load_h = 4.0;            // loading at the start (unloading takes half)
    double delivery = 0.3;          // what one column brings: of the troops' stocks (1 full); a march column, of their strength
    bool night_only = false;        // moves only in the dark (march practice under an enemy's air superiority)
    double value = 0.5;
    double hardness = 0.3;
    double replace_h = 24.0;        // a destroyed column is replaced (vehicles and crews from the reserve) after this
    double prior_known = 0.5;       // chance the enemy knows of the traffic on it before the war
    DefenceDef defence;             // its own air defence on the move (an armoured column's ZSU-23-4s)
    std::string notes;
};

struct EntryPoint {
    std::string id;
    Vec3 pos;  // on the enemy's side of the line
};

// One enemy's border with the player's country, and where its raids come from.
struct FrontDef {
    std::string faction;
    std::string name;
    std::vector<Vec3> line;           // the front line or border
    std::vector<EntryPoint> entries;  // where raids cross (and leave)
    Vec3 bases;                       // the enemy's airfields, roughly (routes start there)
    double friendly_fighters = 0.3;   // the player's side's fighter threat over this front, 0..1 (escort need)
    bool has_battery_position = false;  // in a war on this front the player's battery deploys here (its dummies with it)
    Vec3 battery_position;
    bool has_missile_launch = false;    // where this enemy's ships or ground launchers fire their cruise missiles from
    Vec3 missile_launch;
    double force_scale = 1.0;  // the enemy's squadrons this many times their faction's strength on this front (a war on a
                               // whole nation is fought by a larger force than a district's)
    std::vector<SectorDef> sectors;  // runs of the line (track F, air_front_def.hpp); none: one sector the line's length
};

// What our objects support (roadmap 13.2, docs/campaign/05_THE_SYSTEMS.md section 2): a dependant and its alternatives of
// supply, each an object with the share it carries alone; its supply is the best of them at its working share.
struct SupplyAlternative {
    std::string object;
    double share = 1.0;
};
struct DependantDef {
    std::string id;
    std::string name;     // in words: "the northern group's supply over the river"
    double value = 0.5;   // what its supply is worth
    std::vector<SupplyAlternative> by;
};
// A dependant's supply with each object's working share `working` (by id), without the object `without` when named.
template <class Working>
double SupplyShare(const DependantDef& d, const Working& working, const std::string& without = std::string()) {
    double share = 0.0;
    for (const SupplyAlternative& a : d.by) {
        if (a.object == without) continue;
        share = std::max(share, a.share * std::max(0.0, std::min(1.0, working(a.object))));
    }
    return share;
}
// What losing the object `object` would cut (13.3): over the dependants it serves, each one's value times the supply it
// would lose without it, as `working` has the objects; `most` (when given) the dependant it would cut most.
template <class Working>
double SupplyCut(const std::vector<DependantDef>& deps, const std::string& object, const Working& working, const DependantDef** most = nullptr) {
    double cut = 0.0, top = 0.0;
    for (const DependantDef& d : deps) {
        if (std::none_of(d.by.begin(), d.by.end(), [&object](const SupplyAlternative& a) { return a.object == object; })) continue;
        const double c = d.value * std::max(0.0, SupplyShare(d, working) - SupplyShare(d, working, object));
        cut += c;
        if (most != nullptr && c > top) {
            top = c;
            *most = &d;
        }
    }
    return cut;
}

struct TheatreDef {
    std::vector<StoreDef> stores;
    std::string id;
    std::string name;
    std::string description;
    std::string country_name;   // the player's country
    std::string country_short;
    GeoPoint origin;
    double ground_height_m = 0.0;
    double start_hour = 6.0;    // local time at campaign hour 0
    int year = 1985;            // the war's year: only what is in service by then flies (AircraftType::in_service_year)
    // "date": the war's first day (roadmap R7, docs/LIGHT.md). With one, the parts of the day are the sun's at the
    // theatre's origin (DayPartBySun); without (0), the fixed buckets (DayPartAt) the first balance pass was tuned on.
    // day_of_year is the one in force: the file's (date_day_of_year) unless the campaign's light.mode is below the
    // theatre's "dated_from_light_mode" (roadmap S8: the tuned theatre dated, a save made before it replays undated).
    int day_of_year = 0;
    double utc_offset_h = 1.0;
    int date_day_of_year = 0;
    int dated_from_light_mode = 0;
    // The light's thresholds the theatre's parts of the day are read by (roadmap S8): data/gameplay/light.json's under
    // light.mode 1, the code's defaults (equal today) under 0.
    LightValues light;
    std::vector<FrontDef> fronts;
    std::vector<TheatreObject> objects;  // a supply line's columns among them, after the written objects
    std::vector<SupplyLineDef> supply_lines;
    std::vector<DependantDef> dependants;  // what our objects support (13.2)
    std::string country_map;  // the country's map its supply lines follow (data/maps/, simcore/country_map.hpp); "" none
    // The map its points are places of (roadmap F1): its objects, prepared positions and fronts' lines, entry points,
    // bases, battery positions and missile launch points name a place ("at") and stand at its point. "" none: they carry east_km and north_km
    // (tests' inline theatres). Not country_map: that also routes the supply lines on the map's roads.
    std::string place_map;

    const TheatreObject* Find(const std::string& id_) const {
        for (const TheatreObject& o : objects) {
            if (o.id == id_) return &o;
        }
        return nullptr;
    }
    int IndexOf(const std::string& id_) const {
        for (std::size_t i = 0; i < objects.size(); ++i) {
            if (objects[i].id == id_) return static_cast<int>(i);
        }
        return -1;
    }
    const FrontDef* FrontFor(const std::string& faction) const {
        for (const FrontDef& f : fronts) {
            if (f.faction == faction) return &f;
        }
        return nullptr;
    }
    const TheatreObject* PlayerBattery() const {
        for (const TheatreObject& o : objects) {
            if (o.player) return &o;
        }
        return nullptr;
    }
};

// ------------------------------------------------------------------------------------------------ the sun's parts of the day (R7)

// The theatre's sky: its origin, its first day, campaign hour 0 at start_hour.
inline SkyClock TheatreSky(const TheatreDef& t) {
    SkyClock c;
    c.lat_deg = RadToDeg(t.origin.lat_rad);
    c.lon_deg = RadToDeg(t.origin.lon_rad);
    c.day_of_year = t.day_of_year > 0 ? t.day_of_year : 288;
    c.utc_offset_h = t.utc_offset_h;
    c.start_local_h = t.start_hour;
    c.year = t.year;
    return c;
}

// The part of the day by the sun at an absolute local hour (start_hour + campaign hour): light.hpp's phases, by the
// theatre's light values (light.json's, roadmap S8) unless others are given.
inline DayPart DayPartBySun(const TheatreDef& t, double abs_local_h, const LightValues& v) {
    switch (LightAt(TheatreSky(t), (abs_local_h - t.start_hour) * 3600.0, v).phase) {
        case LightPhase::Day: return DayPart::Day;
        case LightPhase::Dawn: return DayPart::Dawn;
        case LightPhase::Dusk: return DayPart::Dusk;
        case LightPhase::Night: return DayPart::Night;
    }
    return DayPart::Day;
}
inline DayPart DayPartBySun(const TheatreDef& t, double abs_local_h) { return DayPartBySun(t, abs_local_h, t.light); }

// The local hour a planner aims at for a part on the campaign's day `day` (0 the first): the middle of the part by the
// sun, sunrise for the dawn and sunset for the dusk (the sun on the horizon, between low_sun and twilight), noon for the
// day, midnight for the night. Without a crossing (the polar day or night), the buckets' hour.
inline double DayPartHourBySun(const TheatreDef& t, int day, DayPart part) {
    SkyClock c = TheatreSky(t);
    c.day_of_year = c.DayOfYearAt(24.0 * 3600.0 * day);
    double h = DayPartHour(part);
    switch (part) {
        case DayPart::Dawn:
            if (!SunCrossing(c.lat_deg, c.lon_deg, c.day_of_year, c.utc_offset_h, 0.0, true, h)) h = DayPartHour(part);
            return h;
        case DayPart::Dusk:
            if (!SunCrossing(c.lat_deg, c.lon_deg, c.day_of_year, c.utc_offset_h, 0.0, false, h)) h = DayPartHour(part);
            return h;
        case DayPart::Day: return SolarNoonLocal(c);
        case DayPart::Night: {
            h = SolarNoonLocal(c) + 12.0;
            return h - 24.0 * std::floor(h / 24.0);
        }
    }
    return h;
}

// The theatre's part of the day at an absolute local hour: by the sun when it has a date, else the buckets.
inline DayPart TheatrePartAt(const TheatreDef& t, double abs_local_h) {
    return t.day_of_year > 0 ? DayPartBySun(t, abs_local_h) : DayPartAt(abs_local_h);
}
// The hour a planner aims at for a part, on the local day holding `abs_local_h`.
inline double TheatrePartHour(const TheatreDef& t, double abs_local_h, DayPart part) {
    return t.day_of_year > 0 ? DayPartHourBySun(t, static_cast<int>(std::floor(abs_local_h / 24.0)), part) : DayPartHour(part);
}

// ------------------------------------------------------------------------------------------------ weapons

// A weapon an aircraft carries (data/air_war/weapons.json; docs/air_war/10_WEAPONS.md). What it is (mass, guidance,
// submunitions, the year it came) is encyclopedic and cited; what it does to a target is a game value, calibrated
// against what campaigns achieved (sorties to drop a bridge, guided against unguided hits: docs/air_war/09_BALANCE.md),
// never a weapon-effects table.
struct WeaponDef {
    std::string id;
    std::string name;
    std::string kind;              // bomb, retarded_bomb, cluster, runway, guided_bomb, missile, rockets, atgm, gun
    double mass_kg = 0.0;
    std::string guidance = "none"; // none, laser, tv, ir, wire
    double standoff_m = 0.0;       // launched this far from the target (a stand-off weapon)
    double footprint_m = 10.0;     // game value: how near an aim point it must fall to put it out of action
    double effect[kTargetClasses] = {};  // game values 0..1: the chance it does, inside its footprint
    double reliability = 0.95;     // it arms and goes off
    double laydown_reliability = -1.0;   // dropped unretarded from low level the fuze has no time (Falklands): -1 as above
    std::vector<Delivery> deliveries;    // how it can be put on a target
    GunPassDef pass;                     // a gun's or rockets' pass as flown (roadmap B6, attack_pass.hpp); not present: none
    int in_service_year = 0;
    std::string source;
    std::string confidence;
    std::string notes;

    bool InService(int year) const { return in_service_year <= 0 || in_service_year <= year; }
    bool Can(Delivery d) const { return std::find(deliveries.begin(), deliveries.end(), d) != deliveries.end(); }
    bool Guided() const { return guidance != "none"; }
};

// How a kind of object stands as a target: what its aim points are and how many (a bridge's spans, an airfield's
// runways, shelters and fuel, a depot's sheds and stacks). An object may override both.
struct TargetProfileDef {
    TargetClass target_class = TargetClass::Light;
    int aim_points = 4;
};

// data/air_war/weapons.json: every weapon of every faction, and every kind of object as a target.
struct WeaponsDef {
    std::vector<WeaponDef> weapons;
    TargetProfileDef targets[static_cast<int>(ObjectKind::Count)];

    const WeaponDef* Find(const std::string& id) const {
        for (const WeaponDef& w : weapons) {
            if (w.id == id) return &w;
        }
        return nullptr;
    }
};

// ------------------------------------------------------------------------------------------------ factions

struct AircraftType {
    std::string id;
    std::string name;
    std::vector<FlightRole> roles;
    std::string target_class = "fighter";  // the class in data/gameplay/osa_ak.json's hit chances
    bool helicopter = false;
    bool drone = false;
    double rcs_m2 = 3.0;
    double cruise_mps = 220.0;
    double attack_mps = 250.0;
    double low_agl_m = 60.0;       // its low-level height
    // Low over enemy ground as the period flew it (the data's "low_level", docs/air_battle/01_ROUTES.md §2, with its own
    // source): the height by day and at night on terrain-following radar, and the speed; 0 not given (low_agl_m, no
    // night height, attack_mps). Read by the route planner (route.mode 1) only.
    double low_level_agl_m = 0.0;
    double low_agl_night_m = 0.0;
    double low_mps = 0.0;
    std::string low_level_source;
    std::string low_level_confidence;
    double medium_alt_m = 4000.0;  // its medium-altitude height above the ground
    double max_turn_deg_s = 8.0;   // its instantaneous turn rate, at its corner speed
    // How it flies (roadmap R3, aircraft.hpp; the data's "flight", with its own source and confidence): bank-to-turn
    // within its g limit and roll rate, the speed traded in climbs and lost in turns harder than the sustained one.
    // 0: not given (a helicopter has no accel_mps2: it flies its told speed). docs/air_battle/02_FLIGHTS_AND_PILOTS.md §3.2.
    double max_load_g = 0.0;
    double sustained_turn_deg_s = 0.0;
    double roll_rate_deg_s = 0.0;
    double max_mps = 0.0;          // its top speed at the heights it flies
    double accel_mps2 = 0.0;       // level acceleration at full throttle, from slow
    double climb_mps = 0.0;
    std::string flight_source;
    std::string flight_confidence;
    bool night = false;
    bool all_weather = false;
    std::string rwr_em;            // EM library RWR, when it has one (the one it carries in every year, unless rwr_by_year says more)
    // The receiver it carries by the war's year, when that changed: (EM library RWR, the year from which it is the one
    // fitted), in order (docs/air_battle/03_PERCEPTION.md 3.3). RwrEm(year).
    std::vector<std::pair<std::string, int>> rwr_by_year;
    int seats = 1;                 // crew: a second seat adds his glimpses to the lookout (03_PERCEPTION.md 2.2)
    std::string self_jammer_em;    // EM library self-protection jammer
    std::string standoff_jammer_em;
    int arms = 0;                  // anti-radiation missiles per sortie
    double arm_range_m = 0.0;
    bool arm_memory = false;       // the seeker remembers the radar's position after it stops radiating
    // The EM library's anti-radiation missile it carries (em/arm.hpp; roadmap E6, A11). With the EM layer and a warning
    // receiver the raid's scenario fires it as an EM missile; otherwise the mission bridge's gameplay model does. Default:
    // the HARM class with a memory, else the Shrike class.
    std::string arm_em;
    std::vector<std::string> arm_alternates; // dated carrier's optional second family
    std::vector<std::string> arm_seeker_fits;  // optional pre-flight choices for arm_em
    // The ARM it carries by the war's year, when that changed: (EM library ARM, the year from which it is the one it
    // fires), in order. The final entry can have a limited issue period before general issue.
    std::vector<std::pair<std::string, int>> arm_em_by_year;
    int arm_transition_year = 0;
    double strike_power = 0.0;     // effect of one aircraft's load on a target (game value, 0..1 of a "standard" target);
                                   // the weapons model's fallback for a type without loads
    // The weapons it can carry: (weapon id, how many on one aircraft) (docs/air_war/10_WEAPONS.md); the planner picks
    // one for each strike (weaponeering).
    std::vector<std::pair<std::string, int>> loads;
    std::string designator;        // "laser": it designates its own laser-guided weapons (Pave Tack, Kaira, Klen)
    double computing = 0.5;        // its bombing computer and sight, 0 (iron sight) .. 1 (CCIP and a laser rangefinder)
    double radius_m = 0.0;         // combat radius with a load, high-low-high (0: unlimited in the theatre)
    double recce_quality = 0.0;    // camera or sensor, 0..1
    double evasion = 0.3;          // how well its crews survive a pass (with the pilot's skill), 0..1
    // Targets of opportunity (roadmap B6, docs/air_battle/06_OPPORTUNITY.md §4; the data's "opportunity", with its own
    // source): how easily its crews act on what they find, 0..1 (it scales the find-to-act steps, not the find), and the
    // share of its fuel it turns home at.
    double opportunity_ease = 0.3;
    double bingo_share = 0.3;
    std::string opportunity_source;
    std::string opportunity_confidence;
    int in_service_year = 0;       // flies only in a war of this year or later (TheatreDef::year); 0: always
    // A cruise missile (role "missile"): flown like an aircraft from where it is launched to its target, never a crew
    // lost; its stock is spent and resupplied.
    bool missile = false;
    std::string launch = "air";    // "air": its carrier releases it at the border entry; "sea": from the front's missile_launch
    double range_m = 0.0;
    double hit_chance = 0.0;       // a missile's chance to hit what it is aimed at (0: strike.hit_chance)
    int stock = 0;                 // at the start of the war
    double resupply_per_day = 0.0;
    std::string source;
    std::string confidence;
    std::string notes;

    bool InService(int year) const { return in_service_year <= 0 || in_service_year <= year; }
    // Keep generated test waves and campaign missions on the same game curve.
    double ArmReachAt(const em::ArmDef& spec,double agl) const {
        const double low=std::min(arm_range_m,spec.max_range_m);
        return low+(spec.max_range_m-low)*std::clamp((agl-300.)/5700.,0.,1.);
    }
    // The normal fit when no flight is specified. Limited allocations stay
    // with one sortie, including its played segment and any subsequent replay.
    const std::string& ArmEm(int year, const std::string& flight = {}) const {
        if (arm_em_by_year.empty()) {
            // Including the base fit in the pool requests a mixed fallback inventory.
            // Otherwise the base is the standard load for an unknown threat.
            if (!flight.empty() && std::find(arm_seeker_fits.begin(),arm_seeker_fits.end(),arm_em)!=arm_seeker_fits.end())
                return arm_seeker_fits[em::StringKey(flight) % arm_seeker_fits.size()];
            return arm_em;
        }
        static const std::string unavailable;
        if (year < arm_em_by_year.front().second) return unavailable;
        if (arm_transition_year && year >= arm_transition_year && year < arm_em_by_year.back().second && !flight.empty()) {
            // Stable per-flight draw. The first two years get 1/4 and 1/2 of flights.
            const auto draw=em::StringKey(flight);
            if ((draw>>62) < static_cast<unsigned>(std::min(3,year-arm_transition_year+1)))
                return arm_em_by_year.back().first;
        }
        for (auto e=arm_em_by_year.rbegin();e!=arm_em_by_year.rend();++e)
            if (e->second<=year) return e->first;
        return unavailable;
    }
    // The warning receiver it carries in a war of `year`: the latest of rwr_by_year in service by then, else rwr_em (and
    // before the first of them, rwr_em).
    const std::string& RwrEm(int year) const {
        const std::string* pick = &rwr_em;
        for (const auto& e : rwr_by_year) {
            if (e.second <= year) pick = &e.first;
        }
        return *pick;
    }
    bool Has(FlightRole r) const {
        for (FlightRole x : roles) {
            if (x == r) return true;
        }
        return false;
    }
};

struct SquadronDef {
    std::string id;
    std::string name;
    std::string aircraft;  // AircraftType id
    int count = 12;
    std::string leader;    // officer id ("" : one is generated)
    // The force build-up (docs/air_war/12_FORCES.md): the share of it in theatre on day 1 and the day it is all there
    // (the faction's logistics.buildup_* unless the squadron says otherwise; -1: the faction's).
    double initial = -1.0;
    int full_by_day = -1;
};

// How a faction builds a package of one mission kind (the tactical groups of mai_tactics_vvs §3.3.3; the package
// roles of afmag_1989_slam).
struct PackageTemplate {
    bool allowed = false;
    int main_flights = 1;          // flights of the main role
    int flight_size = 2;           // aircraft in each
    double sead_per_threat = 0.0;  // SEAD aircraft per radar threat believed on the route
    int sead_max = 0;
    double escort_ratio = 0.0;     // escort aircraft per main aircraft, scaled by the front's fighter threat
    int jammers = 0;               // stand-off jammers
    bool escort_jamming = false;   // the jammers fly with the package instead of standing off
    int decoys = 0;                // decoy drones or demonstration aircraft
    bool chaff = false;            // a chaff corridor ahead of the strike
    int recce_lead = 0;            // additional reconnaissance ahead of the strike
    std::vector<Profile> profiles;
    std::vector<DayPart> day_parts;
    std::vector<std::string> aircraft;  // preferred types for the main flights (the doctrine's choice), in order
    // >= 0: the medium profile is offered only once the believed working air defences are below this share (NATO's
    // strike, close support and armed reconnaissance: low level until the defences are broken, 10_FACTIONS.md §9.1;
    // hot_phase.mode 1). < 0: no gate.
    double medium_below_iads = -1.0;
    std::string notes;
};

struct PhaseDef {
    std::string id;
    std::string name;
    double apportion[kMissionKinds] = {};  // share of the cycle's sorties per mission kind (normalised on load)
    int until_day = 0;                     // > 0: the phase ends after this campaign day
    double until_iads = -1.0;              // >= 0: ends when the believed working air defences fall below this share
    double tempo = 1.0;                    // the sortie rate in this phase, times the doctrine's (> 1: a surge)
    // It flies where it likes in this phase (roadmap 21.1; docs/campaign/08 §1: after the air operation or the rollback):
    // a battery moving by day may be seen by its aircraft.
    bool air_superiority = false;
    // The shares a campaign saved before roadmap B11 was planned with (hot_phase.mode 0; 10_FACTIONS.md §9.2), normalised.
    bool has_apportion_mode0 = false;
    double apportion_mode0[kMissionKinds] = {};
    std::string notes;
    const double* Apportion(int hot_mode) const { return hot_mode < 1 && has_apportion_mode0 ? apportion_mode0 : apportion; }
};

// A faction's rules for its routes (docs/air_battle/01_ROUTES.md §6.7, §9; the doctrine's "routing"). Without a block:
// one variant, home by the way in, no gate and no group ahead.
struct RouteRules {
    bool present = false;
    std::string crossing = "entry";     // "gate" (NATO), "checkpoint_gate" (the Pact), "entry" (the neutral), "none" (rebels)
    bool cas_free = false;              // close support does not use the gates (fm_100_42_1976)
    double gate_window_s = 0.0;         // the crossing time ± this
    double gate_separation_s = 0.0;     // two packages through one gate at least this far apart (0: no gate book)
    double letdown_m = 20000.0;         // down to low level this far before the gate
    int max_turn_points = 4;
    std::vector<int> variants{0};       // 0 covered, 1 other flank, 2 direct
    double w_exp = 8.0;                 // a believed lethal second in sight against a second of flight
    double w_cont = 1.0;                // a second of continuous exposure past route.continuous_s
    double w_low = 0.1;                 // a second flown 100 m above the corridor's lowest ground
    double lines_bonus = 0.0;           // legs between features on roads, railways and rivers cost this share less
    std::string ret = "same_entry";     // "other_gate", "planned_departure", "same_entry"
    double blast_lead_s = 0.0;          // the suppression group ahead of the strike (hines_1981)
    double blast_exposure_s = -1.0;     // the corridor's believed exposure above which it goes ahead (< 0: never)
    bool zone_escapes = false;          // the planned counter-SAM programme per zone (the Pact, sve_prm)
    bool helo_umbrella = false;         // helicopter targets beyond the own air defence's umbrella score lower (the Pact)
    bool corridor_suppression = false;  // the corps suppresses the defences along the gate at its time (jsead_1982)
    std::string deviation = "leader";   // who may leave the route (§9): leader, ground_control, eye, any
    double deviation_lateral_m = 0.0;
    double deviation_tot_slip_s = 0.0;
    // Navigation error (roadmap S7, route.mode 2): between fixes a crew drifts this share of the distance flown since its
    // last (an INS's or a Doppler's drift, dead reckoning's); a turn point or IP on a feature is a fix.
    double nav_drift_share = 0.0;
    std::string source;
    std::string confidence;
    std::string notes;
};

struct DoctrineDef {
    RouteRules routing;
    double planning_cycle_h = 24.0;
    double lead_time_h = 6.0;           // from the plan to the first time on target
    double on_call_fraction = 0.0;      // sorties held back for on-call strikes (mai_tactics_vvs: "по вызову")
    double centralisation = 0.5;        // 0 decentralised .. 1 every time set from above (rigid timing)
    double simultaneous_bias = 0.5;     // 0 successive small raids .. 1 massed simultaneous blows
    double sortie_rate_per_day = 2.0;   // sorties per serviceable aircraft per day
    double serviceability = 0.7;
    double max_packages_per_cycle = 12.0;
    // How much the planners weigh the target's own guns against the effect when choosing the attack (weaponeering):
    // 0 the effect alone (low-level laydown), 1 avoid them at almost any cost (loft, stand-off, medium altitude).
    double delivery_risk = 0.5;
    // The least a package must be expected to achieve, and to be worth, to be flown (utility.min_effect and
    // utility.min_value unless the doctrine sets its own): a light air arm flies for its presence, a war of pinpricks.
    bool has_min_effect = false;
    double min_effect = 0.0;
    bool has_min_value = false;
    double min_value = 0.0;
    std::vector<PhaseDef> phases;
    PackageTemplate packages[kMissionKinds];
};

struct IntelDef {
    bool satellite = false;
    std::vector<double> satellite_pass_hours;  // local hours of the passes
    double satellite_latency_h = 3.0;
    double satellite_detect = 0.5;             // chance to find a mobile unit in the open on a clear pass
    double recce_latency_h = 4.0;              // film processing
    bool elint = false;
    double elint_reach_m = 150000.0;           // stand-off collectors' reach beyond the line
    double elint_delay_h = 0.5;
    double elint_best_m = 150.0;               // fix accuracy with long emissions
    double elint_k_m = 3000.0;                 // accuracy = best + k / sqrt(seconds radiated)
    bool comint = false;
    double comint_sigma_m = 3000.0;
    double comint_delay_h = 2.0;
    double humint_per_day = 1.0;
    double humint_delay_h = 24.0;
    double humint_sigma_m = 4000.0;
    double humint_false = 0.2;                 // share of agents' reports that are wrong or planted
    double humint_reach_m = 60000.0;           // how far behind the line the agents see (rebels: everywhere)
    double humint_air_defence_per_day = 0.0;   // sympathisers' word of our mobile air defence a day (roadmap S7, learning.mode 1)
    double prior_mobile_sigma_m = 8000.0;      // pre-war knowledge of mobile units
    double bda_overclaim = 0.5;                // mean inflation of pilots' claims
    double pirep_delay_h = 1.0;
    double analyst_skill = 0.5;
};

struct LogisticsDef {
    double replacements_per_day = 0.0;  // aircraft
    double arm_stock = 0.0;
    std::vector<std::string> arm_supply_cycle; // repeated entries weight the delivered mix
    double arm_resupply_per_day = 0.0;
    double damaged_return_h = 48.0;     // a damaged aircraft back in service after
    // The force build-up (docs/air_war/12_FORCES.md): the share of every squadron in theatre on day 1, and the day
    // the whole force is (linear between; 0: all there from the start).
    double buildup_initial = 1.0;
    int buildup_full_by_day = 0;
};

struct PoliticalEventDef {
    std::string id;
    std::string name;
    std::string text;
    int day_at_least = 0;
    double losses_today_at_least = -1.0;
    double pressure_at_least = -1.0;
    double chance = 1.0;                 // per day once the conditions hold
    bool once = true;
    // effects
    std::vector<ObjectKind> unban;
    std::vector<ObjectKind> ban;
    double pause_h = 0.0;                // no new packages for this long
    double sortie_factor = 1.0;          // multiplies the tempo from now on
    double min_altitude_profile = -1.0;  // >= 1: medium altitude or higher only (loss avoidance)
    std::string reinforce_squadron;
    int reinforce_count = 0;
    double arm_resupply = 0.0;
    double city_radius_m = -1.0;         // >= 0: new no-strike radius around cities
    double max_depth_m = -1.0;           // >= 0: new depth limit (0: none)
};

struct PoliticsDef {
    double support = 0.7;
    double pressure = 0.3;
    double loss_tolerance_per_day = 3.0;
    double pow_sensitivity = 0.5;
    double collateral_sensitivity = 0.5;
    double no_strike_city_radius_m = 0.0;
    double max_depth_m = 0.0;  // > 0: no raids on targets deeper than this behind the front (a limited war)
    std::vector<ObjectKind> banned;
    double interference_per_cycle = 0.05;  // higher authority sets the time on target (hgram_080)
    double target_weight[static_cast<int>(ObjectKind::Count)] = {};  // the faction's worth of each kind (default 1)
    std::vector<PoliticalEventDef> events;
};

// The eight character traits and six skills, all 0..1 (docs/air_war/02_AIR_STAFF.md).
struct Traits {
    double boldness = 0.5;        // accepts risk for results
    double methodical = 0.5;      // thorough: SEAD and recce first, good coordination
    double creativity = 0.5;      // tries new things, deceives, varies routes
    double rigidity = 0.5;        // holds to doctrine and to the plan, learns slowly
    double ambition = 0.5;        // wants visible results for his superiors
    double skepticism = 0.5;      // doubts pilots' claims and agents
    double vindictiveness = 0.5;  // remembers who shot his men down
    double composure = 0.5;       // keeps his head under losses
};

struct Skills {
    double planning = 0.5;
    double intelligence = 0.5;
    double sead = 0.5;
    double airmanship = 0.5;
    double leadership = 0.5;
    double politics = 0.5;
};

// CpController, GciController and Fac (roadmap B5): the duty officers of the command posts in the air (c2_def.hpp).
enum class StaffRole { Commander, Planner, Intelligence, Sead, Political, SquadronLeader, CpController, GciController, Fac };

inline const char* StaffRoleName(StaffRole r) {
    switch (r) {
        case StaffRole::Commander: return "commander";
        case StaffRole::Planner: return "planner";
        case StaffRole::Intelligence: return "intelligence";
        case StaffRole::Sead: return "sead";
        case StaffRole::Political: return "political";
        case StaffRole::SquadronLeader: return "squadron_leader";
        case StaffRole::CpController: return "cp_controller";
        case StaffRole::GciController: return "gci_controller";
        case StaffRole::Fac: return "fac";
    }
    return "?";
}

inline bool ParseStaffRole(const std::string& s, StaffRole& out) {
    for (StaffRole r : {StaffRole::Commander, StaffRole::Planner, StaffRole::Intelligence, StaffRole::Sead, StaffRole::Political,
                        StaffRole::SquadronLeader, StaffRole::CpController, StaffRole::GciController, StaffRole::Fac}) {
        if (s == StaffRoleName(r)) {
            out = r;
            return true;
        }
    }
    return false;
}

struct OfficerDef {
    std::string id;
    std::string name;
    std::string rank;
    StaffRole role = StaffRole::Planner;
    std::string squadron;  // a squadron leader's squadron
    int age = 40;
    std::string background;  // "fighter pilot", "bomber navigator", "staff college" ...
    std::string bio;         // a line or two: who he is (what our intelligence may learn)
    Traits traits;
    Skills skills;
    std::vector<std::string> quirks;
    bool flies = false;      // leads missions himself (squadron leaders always do)
    bool authored = false;   // written by hand (vs generated)
};

struct OfficerPoolDef {
    std::map<std::string, std::string> ranks;  // role name -> rank title
    std::vector<std::string> first_names;
    std::vector<std::string> last_names;
    std::vector<std::string> backgrounds;
    Traits trait_mean;
    double trait_sd = 0.18;
    Skills skill_mean;
    double skill_sd = 0.15;
    int quirks_min = 1;
    int quirks_max = 3;
};

// A jammer of our VHF voice nets (roadmap 16.2; docs/research/VOICE_JAMMING_2026-10.md): a ground station or a
// helicopter's orbit behind the enemy's front line, in service from its year, on the air with the packages of its kinds
// from their take-off. How hard it jams a receiver is FM 34-40-7's rule (air_war/comms_jamming.hpp).
struct CommsJammerDef {
    std::string id;
    std::string name;
    bool airborne = false;
    int in_service_year = 0;       // 0: always
    double power_w = 0.0;          // its transmitter (0: no source gives it; then weak within its range, never strong)
    double band_lo_mhz = 30.0;
    double band_hi_mhz = 76.0;
    bool barrage = false;          // spread over its band; else spot, one net's frequency at a time
    double follow_s = -1.0;        // spot: finds a net again this long after it moves (< 0: never)
    double behind_km = 0.0;        // where it stands behind the front line
    double range_km = 30.0;        // the farthest from it that its side says it jams
    std::vector<MissionKind> with; // the packages it comes on with (empty: every package)
};

// A flight's formation in one phase (the faction's "flights" block; docs/air_battle/02_FLIGHTS_AND_PILOTS.md §1.3): each
// place as [right, back, up] of the leader in metres, the leader's own first; with its source.
struct FormationDef {
    std::vector<Vec3> slots;
    std::string source;
    std::string confidence;
};
// The type classes and the phases a formation is given for (flights.hpp PhaseOfTag).
inline const std::vector<std::string>& FormationClasses() {
    static const std::vector<std::string> k = {"fighter", "strike", "helicopter"};
    return k;
}
inline const std::vector<std::string>& FormationPhases() {
    static const std::vector<std::string> k = {"transit", "ingress", "attack", "egress", "defensive", "orbit"};
    return k;
}
// The class a flight flies its formation by: helicopters; fighters (escorts, SEAD and hunters, the support orbits); the
// rest strike.
inline std::string FormationClassOf(bool helicopter, FlightRole role) {
    if (helicopter) return "helicopter";
    switch (role) {
        case FlightRole::Escort:
        case FlightRole::Sweep:
        case FlightRole::Cap:
        case FlightRole::Sead:
        case FlightRole::Hunter:
        case FlightRole::Jammer:
        case FlightRole::Awacs:
        case FlightRole::Tanker:
        case FlightRole::Elint: return "fighter";
        default: return "strike";
    }
}

// A faction's air radio (docs/air_battle/09 section 3.1): the sets its aircraft and controllers use (ids in the EM library), the
// band its nets sit in, its language, how often it changes call signs, how careful its staff is, the share of its units with
// HAVE QUICK and secure voice (0 until a USAFE fielding date is found), the groups a GCI post can guide at once, and its
// radio discipline: the silence its strike flights keep on the attack (0..1), and for its fighters under ground control.
struct FactionRadio {
    bool present = false;
    std::string air_radio;
    std::string ground_radio;
    double band_mhz = 300.0;
    std::string modulation = "AM";
    std::string language = "en";
    double callsign_rotation_h = 24.0;
    double opsec = 0.5;
    double have_quick_share = 0.0;
    double secure_voice_share = 0.0;
    double gci_channels_per_post = 3.0;
    double discipline = 0.5;
    double discipline_gci_fighters = 0.0;
    std::string source;
    std::string confidence;
    // Roadmap S6 (docs/air_battle/09 section 8): radio demonstration, the share of a deception package's flights that talk as a
    // strike would, naming their target, so our analysts read a raid where there is none (nazarenko_1984: radio
    // disinformation, imitation and demonstration in the Pact's doctrine; NATO's air nets in the Vintex-75 feint).
    double demonstration = 0.0;
    // Teaball's relay (section 6): our GCI's vectors overheard by its listeners and relayed as warnings of our fighters to its
    // own (boyne_2008_teaball, checo_1978_linebacker: 1972). Off unless the faction's file turns it on: a Teaball for
    // Europe by 1985 was not found, so it is the owner's design choice, not a documented practice.
    struct Teaball {
        bool on = false;
        double delay_s = 60.0;   // from our call to the warning on its net (checo_1978_linebacker p. 52: a plot a minute)
        double fail = 0.15;      // the relay's outages (boyne_2008_teaball: "unexpected outages"; the share a game value)
        double error_m = 3000.0; // the warned position's error (a game value)
        std::string source;
        std::string confidence;
    } teaball;
};

// Its own ground air defence as its returning aircraft meet it (S1, docs/air_battle/08_OUR_FIGHTERS.md section 10): a damaged
// aircraft comes home off its minimum risk route, or with its Mode 4 failed, by a chance each; with both, its own belt may
// shoot it down (fm44_1_2_1984, fm_100_42_1976: weapons free against anything not positively friendly). Game values.
// The faction's own words for the two failures go into its records' note: NATO's (the defaults) are its minimum risk route
// and Mode 4; the Pact's are its return corridor and its Kremniy or Parol answer (mitronin_1976 p. 7, soviet_iff).
struct OwnAdDef {
    bool present = false;
    double off_mrr_damaged = 0.3;      // off its way home: NATO's minimum risk route, the Pact's return corridor
    double mode4_failed_damaged = 0.2; // its IFF answer failed: NATO's Mode 4, the Pact's Kremniy or Parol
    double belt_kill = 0.3;
    std::string belt = "own belt";
    std::string route = "off its minimum risk route";
    std::string iff = "Mode 4 failed";
};

// What a faction fights for (roadmap 13.1, docs/campaign/01_WAR_AIMS_AND_TARGETS.md section 2): the truth in words for the
// debrief's reveal, the words our analysts would use of it, the phases it drives and the kinds of target it goes for.
struct WarAim {
    std::string text;
    std::string estimate;
    std::vector<std::string> phases;
    std::vector<ObjectKind> kinds;
    bool Targets(ObjectKind k) const { return std::find(kinds.begin(), kinds.end(), k) != kinds.end(); }
};

struct FactionDef {
    OwnAdDef own_ad;
    std::string id;
    std::string name;
    std::string short_name;
    Tier tier = Tier::Peer;
    std::string description;
    std::string front;  // the theatre front it attacks across (faction id in theatre.fronts)
    DoctrineDef doctrine;
    std::vector<WarAim> aims;  // what it fights for (13.1; none: not said)
    IntelDef intel;
    LogisticsDef logistics;
    PoliticsDef politics;
    std::vector<AircraftType> aircraft;
    std::vector<SquadronDef> squadrons;
    OfficerPoolDef pool;
    std::vector<OfficerDef> officers;  // the authored staff
    std::vector<std::string> em_libraries;  // EM libraries its jammers and RWRs come from (for scenarios)
    std::vector<std::string> callsigns;     // flight call signs its planners use
    std::vector<CommsJammerDef> comms_jamming;  // its jammers of our voice nets (none: it has none, or none known)
    // Its flights' formations (the "flights" block): type class -> phase -> the slots (roadmap B1).
    std::map<std::string, std::map<std::string, FormationDef>> formations;
    FactionRadio radio;  // its air radio and discipline (the "radio" block, roadmap B9)
    FactionC2 c2;        // its command posts in the air, their authority, timings and alert pools (the "c2" block, roadmap B5)
    OpportunityRulesDef opportunity;  // what its flights may do with what they find (the "opportunity_rules" block, roadmap B6)
    // How its flights choose in the air, its gates and latencies (the "hot_phase" block, roadmap B11, 10_FACTIONS.md §7).
    // The loader also writes from it what the earlier blocks read: opportunity.tendency, c2.free_hunt, c2.alert,
    // radio.discipline and radio.discipline_gci_fighters.
    HotPhaseDef hot;
    // How its air staff moves its air front by sector (the "air_front" block, track F, F2.3; air_front_def.hpp).
    AirFrontDef air_front;

    // A class's formations by phase, as a flight carries them (flights.hpp FlightState::formations); empty: none given.
    std::map<std::string, std::vector<Vec3>> FormationsFor(const std::string& cls) const {
        std::map<std::string, std::vector<Vec3>> out;
        const auto it = formations.find(cls);
        if (it == formations.end()) return out;
        for (const auto& ph : it->second) out[ph.first] = ph.second.slots;
        return out;
    }
    const AircraftType* Aircraft(const std::string& id_) const {
        for (const AircraftType& a : aircraft) {
            if (a.id == id_) return &a;
        }
        return nullptr;
    }
    const SquadronDef* Squadron(const std::string& id_) const {
        for (const SquadronDef& s : squadrons) {
            if (s.id == id_) return &s;
        }
        return nullptr;
    }
};

// ------------------------------------------------------------------------------------------------ traits and quirks

// What a quirk does to its officer's choices. The planner reads these by name (kQuirkEffects lists them all).
struct QuirkDef {
    std::string id;
    std::string name;
    std::string description;
    std::string signature;   // what the player can see in his raids
    std::string intel_hint;  // how our analysts phrase it once they have seen enough
    bool weakness = false;
    std::map<std::string, double> effects;
    double tier_weight[4] = {1.0, 1.0, 1.0, 1.0};
    // The weights a campaign saved before roadmap B11 drew with (hot_phase.mode 0; 10_FACTIONS.md §9.1), where they differ.
    double tier_weight_mode0[4] = {-1.0, -1.0, -1.0, -1.0};
    // The weights a campaign saved before roadmap S5 drew with (hot_phase.mode 0 and 1; 10_FACTIONS.md §8.5's weights for
    // the chatterbox and the silent runner came in S5), where they differ. Mode 0 reads tier_weight_mode0 first.
    double tier_weight_mode1[4] = {-1.0, -1.0, -1.0, -1.0};
    // A habit of the hot phase only (10_FACTIONS.md §8.5): drawn apart from the officer's other quirks, from a stream keyed
    // on him (officers.hpp), so adding one moves no other draw.
    bool hot_draw = false;
    std::vector<StaffRole> roles;  // who can have it (empty: anyone)

    double TierWeight(Tier t, int hot_mode) const {
        const int i = static_cast<int>(t);
        if (hot_mode < 1 && tier_weight_mode0[i] >= 0.0) return tier_weight_mode0[i];
        if (hot_mode < 2 && tier_weight_mode1[i] >= 0.0) return tier_weight_mode1[i];
        return tier_weight[i];
    }

    double Effect(const std::string& key) const {
        const auto it = effects.find(key);
        return it == effects.end() ? 0.0 : it->second;
    }
};

// Every effect a quirk may name, and what reads it.
inline const std::vector<std::string>& KnownQuirkEffects() {
    static const std::vector<std::string> k = {
        "pref_night", "pref_dawn", "pref_day", "pref_dusk",  // time-of-day bonus (planner)
        "axis_repeat",      // bonus for the entry point he used last (predictable)
        "axis_vary",        // penalty for the entry point he used last
        "feint",            // adds a demonstration flight to his strike packages
        "decoys",           // more decoys
        "low_level",        // bonus for low profiles
        "medium_altitude",  // bonus for medium profiles
        "massing",          // simultaneous blows (more aircraft per package, fewer packages)
        "drip_feed",        // successive small raids
        "weather_tolerance",// flies when the weather is poor
        "arm_reserve",      // keeps ARMs back
        "restrike",         // re-strikes his earlier targets
        "flies",            // leads in person
        "doctrine_weight",  // sticks to the doctrine's apportionment
        "report_inflation", // inflates results to his superiors
        "grudge",           // more vindictive
        "comsec_leak",      // his raids are announced on the radio (our intelligence warns earlier)
        "punctuality",      // + exact times, - late and ragged
        "double_tap",       // a second strike on the same target soon after the first
        "elint_trust",      // believes ELINT fixes (chases ghosts)
        "imagery_wait",     // wants fresh imagery before a strike on a mobile target
        "abort_threshold",  // + presses on, - turns back at the first loss
        "helicopter_use",   // uses helicopters more (+) or less (-)
        "sead_ratio",       // more SEAD per package
        "recce_first",      // recce before strikes
        "risk",             // accepts higher expected losses
        "radio_chatter",    // + talks more on the air (a chatterbox), - keeps radio discipline (a silent runner) (roadmap B9)
        "opportunity",      // + his flights act on targets of opportunity more (the opportunist; hot_phase.hpp, roadmap B11)
        "control_bound",    // + his fighters wait for their controller and turn for home without him (roadmap B11)
    };
    return k;
}

// ------------------------------------------------------------------------------------------------ game balance

// The game-balance table (data/gameplay/air_war.json): grouped numbers, flattened to "group.key". Every key the code
// reads is listed here with its default; the file must not name others.
struct TuningTable {
    std::map<std::string, double> values;

    double Get(const std::string& key) const {
        const auto it = values.find(key);
        return it == values.end() ? Defaults().at(key) : it->second;
    }

    static const std::map<std::string, double>& Defaults() {
        static const std::map<std::string, double> d = [] {
        std::map<std::string, double> m = {
            // utility (planner)
            {"utility.value_weight", 10.0},
            {"utility.loss_cost", 4.0},          // per aircraft expected lost, before the faction's tolerance
            {"utility.noise_at_zero_skill", 3.0},
            {"utility.quirk_scale", 2.0},
            {"utility.grudge_weight", 0.4},
            {"utility.stale_penalty", 4.0},
            {"utility.exploration", 1.0},
            {"utility.min_value", 0.5},
            {"utility.min_effect", 0.05},
            {"utility.missile_cost", 0.4},      // per cruise missile spent, at a full stock (scarcer, dearer)
            // the enemy's jamming of our voice nets (air_war/comms_jamming.hpp)
            // the enemy's reach (roadmap 21.1, docs/campaign/08 section 1): a battery moving by day under its air
            // superiority seen by the aircraft crossing the area (sam3d game values)
            {"roles.mode", 0.0},                // 13.3: the worth of what a loss would cut (0: off until balanced, 13.8)
            {"roles.worth_weight", 1.0},        // added to a candidate's worth per unit of supply its loss would cut
            {"reach.mode", 1.0},                // 0: before roadmap 21.1 (a save made before it has no key)
            {"analysts.mode", 1.0},             // 13.1, 18.3: the analysts' lines on war aims and double taps (0: a save before them)
            // rebuilding what was wrecked (roadmap 13.5, air_war/rebuild.hpp; sam3d game values)
            {"rebuild.mode", 0.0},              // 1: the division's engineer teams rebuild the structures (0: off until balanced, 13.8)
            {"rebuild.teams", 2.0},             // how many the division has
            {"rebuild.road_mps", 5.6},          // an engineer column by road
            {"rebuild.detour", 1.3},            // the road's length against the straight line
            {"rebuild.materials_min", 0.3},     // a materials depot under this much function has nothing to give
            {"rebuild.no_materials_factor", 3.0},  // with none left, the work takes this many times as long
            {"rebuild.team_lost_h", 24.0},      // a team hit at a site is gone this long
            {"reach.march_seen_per_h", 0.3},    // the chance of a pilot's report of it each hour on the road
            {"reach.march_seen_sigma_m", 2000.0},  // the report's error
            {"reach.march_seen_delay_h", 1.0},  // from the sighting to the enemy's intelligence (the debrief)
            {"comms_jam.capture_k", 2.0},       // J/S at which an FM receiver is captured: strong
            {"comms_jam.weak_js", 0.5},         // J/S from which words are lost: weak
            {"comms_jam.terrain_n", 3.0},       // the distance law's exponent for the ground between
            {"comms_jam.own_power_w", 20.0},    // our sets' transmitters on the battery's nets
            {"comms_jam.ease_before_tot_s", 180.0},  // off this long before the time on target when ARMs fly
            // attrition (abstract resolution)
            {"attrition.low_vs_long_range_sam", 0.35},
            {"attrition.medium_vs_guns", 0.0},
            {"attrition.high_vs_short_range", 0.0},
            {"attrition.sead_suppression", 0.45},
            {"attrition.jamming", 0.25},
            {"attrition.night", 0.7},
            {"attrition.poor_weather", 0.8},
            {"attrition.emcon_lethality", 0.6},
            {"attrition.arm_kill", 0.35},
            {"attrition.arm_kill_no_memory_off", 0.05},
            {"attrition.arm_kill_memory_off", 0.08},
            {"attrition.pass_scale", 1.0},
            {"attrition.decoy_exposure", 0.0},
            {"attrition.escort_fighter_kill", 0.03},
            {"attrition.max_per_pass", 0.6},
            // effect of strikes
            {"strike.hit_chance", 0.6},
            {"strike.night_accuracy", 0.6},
            {"strike.poor_weather_accuracy", 0.5},
            {"strike.toss_accuracy", 0.6},
            {"strike.stale_miss_m", 1500.0},
            {"strike.decoy_area_m", 1500.0},
            {"strike.collateral_m", 3000.0},
            // weapons and attack profiles (docs/air_war/10_WEAPONS.md)
            {"delivery.cep_laydown_m", 30.0},
            {"delivery.cep_loft_m", 170.0},
            {"delivery.cep_popup_m", 50.0},
            {"delivery.cep_dive_m", 45.0},
            {"delivery.cep_level_m", 130.0},
            {"delivery.cep_standoff_m", 25.0},
            {"delivery.cep_hover_fire_m", 25.0},
            {"delivery.cep_laser_m", 6.0},
            {"delivery.cep_tv_m", 3.0},
            {"delivery.cep_wire_m", 2.0},
            {"delivery.night_visual_factor", 2.5},
            {"delivery.poor_weather_factor", 1.5},
            {"delivery.under_fire_factor", 1.2},
            {"delivery.cloudy_laser", 0.7},
            {"delivery.exposure_laydown", 1.0},
            {"delivery.exposure_loft", 0.3},
            {"delivery.exposure_popup", 0.65},
            {"delivery.exposure_dive", 0.35},
            {"delivery.exposure_level", 0.0},
            {"delivery.exposure_standoff", 0.0},
            {"delivery.exposure_hover_fire", 0.6},
            {"delivery.release_laydown_m", 0.0},
            {"delivery.release_loft_m", 5000.0},
            {"delivery.release_popup_m", 1500.0},
            {"delivery.release_dive_m", 2500.0},
            {"delivery.release_level_m", 0.0},
            {"delivery.release_standoff_m", 5000.0},
            {"delivery.release_hover_fire_m", 4000.0},
            // roadmap B6: the gun's and the rockets' passes (docs/air_battle/06_OPPORTUNITY.md 5.2)
            {"delivery.cep_strafe_m", 45.0},
            {"delivery.cep_gentle_dive_m", 50.0},
            {"delivery.exposure_strafe", 0.8},
            {"delivery.exposure_gentle_dive", 0.7},
            {"delivery.release_strafe_m", 1115.0},
            {"delivery.release_gentle_dive_m", 1500.0},
            {"delivery.gentle_dive_pull_m", 4000.0},
            {"delivery.gentle_dive_apex_m", 600.0},
            {"delivery.gentle_dive_release_m", 300.0},
            // support orbits (docs/air_war/11_SUPPORT.md)
            {"delivery.runway_strip_m", 25.0},
            {"delivery.popup_pull_m", 6000.0},     // a pop-up's pull-up, short of the target
            {"delivery.popup_apex_m", 1200.0},     // its apex, above the ground
            {"delivery.popup_release_m", 700.0},   // and its release, in the dive
            {"delivery.loft_pull_m", 8000.0},      // a toss's pull-up (4-5 nm out, saaf_toss)
            {"delivery.loft_release_m", 600.0},    // its release, climbing
            {"delivery.dive_roll_in_m", 5000.0},   // a dive's roll-in from height, short of the target
            {"delivery.dive_release_m", 1500.0},   // its release
            {"delivery.hover_agl_m", 30.0},        // a helicopter firing from the hover, unmasked over its cover
            // logistics (docs/air_war/14_LOGISTICS.md)
            {"logistics.consumption_per_day", 0.33},      // of a supplied formation's stocks a day in the field
            {"logistics.unsupplied_decay_per_day", 0.15},  // of its strength a day once the stocks are out
            {"logistics.unsupplied_floor", 0.25},          // what an unsupplied formation still fights with
            {"logistics.repair_needs_supply", 0.2},        // below this stock it mends nothing
            {"logistics.parking_mode", 1.0},             // separate runway losses from apron damage
            {"logistics.bridge_open", 0.7},                // a bridge carries traffic again from this function
            {"logistics.snap_m", 30000.0},                 // how far a depot or the troops may lie off the network
            {"logistics.search_m", 15000.0},               // an armed reconnaissance's stretch of road, each way of its point
            {"logistics.find_day", 0.7},                   // the chance to find a column on the move on the stretch
            {"logistics.find_twilight", 0.5},
            {"logistics.find_night", 0.15},
            {"logistics.find_night_capable", 0.4},         // with a night attack system
            {"logistics.find_poor_weather", 0.5},          // times this under low cloud
            {"intel.column_sigma_share", 0.5},              // a column's believed position spreads at this share of its speed
            {"delivery.footprint_soft", 3.0},
            {"delivery.footprint_light", 1.8},
            {"support.sorties_per_aircraft_day", 1.0},
            {"support.awacs_sorties_per_orbit_day", 3.0},
            {"support.elint_sorties_per_orbit_day", 2.0},
            {"support.receivers_per_tanker_sortie", 4.0},
            {"support.awacs_fighter_cut", 0.5},
            {"support.elint_reach_without", 0.6},
            {"support.elint_sigma_without", 1.3},
            {"support.low_radius_share", 0.7},
            {"support.refuelled_radius", 1.6},
            {"utility.sortie_cost", 0.0},
            // intelligence
            {"intel.mobile_sigma_growth_mps", 0.15},
            {"intel.mobile_confidence_half_life_h", 18.0},
            {"intel.fixed_function_recovery", 0.5},
            {"intel.decoy_spot_skill", 0.6},
            {"intel.comint_per_call", 0.3},  // a fix from one radio call of the battery's (fed by the pipeline: roadmap P3)
            {"intel.ghost_fix_chance", 0.35},
            {"intel.claim_destroy_when_off", 0.5},
            {"intel.launch_sighting_m", 20000.0},
            {"intel.recce_corridor_m", 12000.0},
            // A recce's photographs reach its staff only once it is home (roadmap 16.1): 1 (0: at its release point, a save
            // made before 16.1).
            {"intel.recce_home", 1.0},
            // At night a recce photographs with this share of its chance by day: a daylight camera with its photoflash
            // cartridges only, or a type with a night or all-weather fit (roadmap 16.1, logistics.hpp RecceNightFactor).
            {"intel.recce_night", 0.15},
            {"intel.recce_night_capable", 0.7},
            {"intel.suspect_after_loss", 0.5},
            // learning (roadmap S7, docs/air_war/09_BALANCE.md section 22): 1 the losses nobody saw explained as a suspected
            // defence where the flight was last heard of, and the sympathisers' reports of our mobile air defence; 0 before
            // it (a save made before S7)
            {"learning.mode", 1.0},
            {"learning.unexplained_sigma_m", 8000.0},   // a lost flight's last known place: where it last reported
            {"learning.unexplained_exists", 0.4},       // how much a loss nobody saw makes the staff believe a defence is there
            {"learning.unexplained_radius_m", 10000.0}, // the believed reach of a defence nobody saw (a short-range SAM's)
            {"learning.unexplained_lethality", 0.15},
            {"learning.watch_m", 15000.0},              // sympathisers see what stands this near a town or village
            {"learning.countryside_share", 0.3},        // and out in the country, this share as often
            {"repair.restored_function", 0.5},
            {"attrition.target_guns_troops", 0.04},
            {"attrition.target_guns_site", 0.015},
            {"adapt.reopen_margin", 0.2},
            // adaptation
            {"adapt.learning_rate", 0.5},
            {"adapt.stress_per_loss", 0.08},
            {"adapt.stress_recovery_per_day", 0.15},
            {"adapt.reputation_per_success", 0.05},
            {"adapt.reputation_per_loss", 0.04},
            {"adapt.relieve_below", 0.2},
            {"adapt.promote_above", 0.9},
            {"adapt.exposure_lesson_m", 40000.0},
            // politics
            {"politics.pressure_per_quiet_day", 0.08},
            {"politics.pressure_relief_per_success", 0.04},
            {"politics.support_per_excess_loss", 0.03},
            {"politics.pow_pressure", 0.05},
            {"politics.collateral_restriction_m", 2000.0},
            // weather (a day's weather, drawn at the start)
            {"weather.clear_share", 0.5},
            {"weather.poor_share", 0.15},
            // roadmap S7 (03_PERCEPTION.md 2.7): 1 the clear share by the month of a dated theatre (crawford_1977_rand: not
            // clear about 85 % of winter days, 50 % of summer's); 0 the same shares every month (a save made before S7)
            {"weather.mode", 1.0},
            // pacing (which raids the player plays)
            {"pacing.min_gap_h", 3.0},
            {"pacing.max_per_day", 3.0},
            {"pacing.sector_m", 10000.0},
            // the player's outcomes (roadmap 14.6, 13.6): each cycle planned again without the player's battery in the
            // picture, on copies, to measure what its believed threat cost (1); 0 off
            {"outcomes.replan", 1.0},
            // raid scenarios
            {"scenario.clip_m", 70000.0},
            {"scenario.prep_s", 150.0},
            {"scenario.margin_s", 240.0},
            {"scenario.max_targets", 24.0},
            {"scenario.release_capture_m", 2000.0},
            {"scenario.weapon_fall_s", 15.0},
            {"scenario.arm_speed_mps", 600.0},
            {"scenario.arm_pk", 0.45},
            {"scenario.arm_memory_s", 20.0},
            {"scenario.bomb_lethal_m", 150.0},
            {"scenario.bomb_pk_vehicle", 0.5},
            {"scenario.rocket_pk_vehicle", 0.3},
            // our own intelligence (what the player learns about the enemy)
            {"own_intel.reveal_per_observation", 0.12},
            {"own_intel.pow_chance", 0.4},
            {"own_intel.warning_s", 300.0},
            {"own_intel.leak_warning_s", 900.0},
            // routes as flown (route_planner.hpp, docs/air_battle/01_ROUTES.md): game values
            // 0 the old shapes (MainRoute; a save made before B2), 1 the route planner, 2 roadmap S7's (the gate's fallback,
            // the believed fighters in a leg's cost, the coarser lattice without a map, navigation error in a played raid,
            // the routes as flown back from a session)
            {"route.mode", 2.0},
            {"route.fallback_grid2_m", 25000.0},    // the lattice of a theatre without a map (route.mode 2)
            {"route.run_in_headings_nomap", 4.0},   // run-in headings there (route.mode 2)
            {"route.fighter_reach_m", 40000.0},     // our interceptors' believed reach about a believed air base
            {"route.fighter_weight", 0.15},         // a second in it, as a share of a believed lethal second in a site's sight
            {"route.fighter_low_share", 0.3},       // for a low flight or a helicopter (the period's radars looked down poorly)
            {"route.nav_fix_m", 3000.0},            // a crew sees its fix within this and turns over it: the error's cap
            // the hot phase (hot_phase.hpp, docs/air_battle/10_FACTIONS.md): 1 roadmap B11's planning (NATO's medium altitude
            // only below the defences' line, the phases' new shares, the quirk weights), 0 before it (a save made before B11);
            // 2 roadmap S5's (the faction values read by played flights, the nerve on press_on and husbanding, section 8.5's
            // weights, the pilots' sorties and currency)
            {"hot_phase.mode", 2.0},
            // a pilot's currency (10_FACTIONS.md §8.3): his hours in the last year over the reference (NATO's guide, 15 h a
            // month: hansard_1981_nato_hours), a combat sortie's hours (a game value)
            {"hot_phase.currency_reference_h", 180.0},
            {"hot_phase.sortie_h", 1.5},
            // the balance pass (roadmap B14, docs/air_war/09_BALANCE.md section 17): 1 its changes (an airborne flight's
            // divert waits for the faction's retask delay, the strikers' abort a share of the attacked flights, no surprise
            // under an E-3A that sees our fighters, its factor a0_awacs_meet), 0 before it (a save made before B14)
            {"balance.mode", 1.0},
            // our fighters (roadmap S1, docs/air_battle/08_OUR_FIGHTERS.md): 1 our pairs in the played raids, the enemy's
            // learning of our corridors and its use of them, its own belt on its damaged aircraft; 0 before (a save made before S1)
            {"own_air.mode", 1.0},
            // the light (roadmap S8, docs/LIGHT.md): 1 the tuned theatre dated (its parts of the day by the sun) and the
            // theatre's light values light.json's; 0 before it (a save made before S8: the buckets, the code's light)
            {"light.mode", 1.0},
            {"route.start_before_gate_m", 80000.0}, // the route starts this far behind its gate (at most at the bases)
            {"route.bend_deg", 30.0},               // a river vertex turning more is a bend, a turn point
            {"route.fallback_grid_m", 15000.0},     // the lattice of a theatre without a map
            {"route.view_step_m", 1000.0},          // the viewsheds' range step (the country grid's)
            {"route.mask_antenna_m", 6.0},          // a site's antenna above its ground
            {"route.final_cone_m", 20000.0},        // nearer the goal than this a leg may turn 45 deg off it, not 90
            {"route.corridor_share", 0.35},         // the graph: features this share of the way's length off it
            {"route.corridor_min_m", 30000.0},      // and at least this far
            {"route.max_features", 120.0},
            {"route.neighbours", 8.0},
            {"route.min_leg_turns", 1.5},           // a leg at least this many turn radii
            {"route.turn_bank_deg", 60.0},          // the turn radius's bank
            {"route.max_leg_m", 60000.0},
            {"route.max_turn_deg", 120.0},
            {"route.straight_deg", 20.0},
            {"route.simplify_m", 500.0},
            {"route.ip_snap_m", 8000.0},            // the IP on a feature this near the run-in's point
            {"route.run_in_headings", 8.0},         // run-in headings tried round the target
            {"route.reuse_penalty_s", 300.0},       // a feature of the other route (the other flank, the way home)
            {"route.direct_exposure_share", 0.25},  // the direct variant's exposure weight
            {"route.direct_slack", 1.25},           // with no threats a route is at most this much longer than the line
            {"route.prune_ratio", 2.0},             // an option whose route costs more than this times the covered one's
            {"route.continuous_s", 20.0},           // continuous exposure beyond this costs more (crawford_1977_rand)
            {"route.checkpoint_before_gate_m", 25000.0},
            {"route.corridor_halfwidth_m", 15000.0},
            {"route.corridor_suppression", 0.3},
            {"route.land_front_m", 40000.0},        // troops this near a front: land forces face each other there
            {"route.egress_clear_s", 10.0},         // out of the target area in 10 s (fm_100_2_1_1984)
            {"route.egress_turn_deg", 60.0},
            {"route.egress_m", 12000.0},
            {"route.loiter_radius_m", 9000.0},
            {"route.helo_holding_m", 15000.0},
            {"route.helo_holding_floor_m", 15000.0},  // never nearer the line, whatever the air front (F2.4)
            {"route.helo_umbrella_m", 15000.0},
            {"route.helo_beyond_umbrella", 0.5},    // the worth of a Pact helicopter target beyond the umbrella
            {"route.helo_night_agl_m", 50.0},
            {"route.helo_hide_agl_m", 5.0},
            {"route.helo_popup_agl_m", 25.0},
            {"route.hide_penalty_s", 600.0},        // a battle position seen, or not seeing its target
            // A damaged aircraft back in service (roadmap S4, campaign.hpp): 1 by its level; 0 as before S4.
            {"damage.mode", 0.0},
            {"damage.heavy_share", 0.3},
            // the air fight in detail (roadmap S3, air_fight.hpp): 1 the doctrines' attacks told apart, the drag and the
            // strikers' flares and chaff in the abstract fight; 0 before it (a save made before S3)
            {"air_fight.mode", 0.0},
            {"damage.heavy_repair_factor", 3.0},
        };
        for (const auto& kv : AirRadioTuningDefaults()) m.insert(kv);  // the enemy's radio (roadmap B9, air_radio_def.hpp)
        for (const auto& kv : C2TuningDefaults()) m.insert(kv);        // its command in the air (roadmap B5, c2_def.hpp)
        for (const auto& kv : OpportunityTuningDefaults()) m.insert(kv);  // targets of opportunity (roadmap B6, opportunity_def.hpp)
        for (const auto& kv : AirFrontTuningDefaults()) m.insert(kv);    // the fronts' sectors and air front (track F, air_front_def.hpp)
        return m;
        }();
        return d;
    }
};

// ------------------------------------------------------------------------------------------------ loaders

namespace detail {

class AirWarLoader : public simcore::detail::ConsoleLoader {
public:
    bool Num(const json::Value& obj, const std::string& path, const char* key, double& out, double lo, double hi) {
        if (!OptionalNumber(obj, path, key, out)) return false;
        if (obj.Find(key) != nullptr && (out < lo || out > hi)) {
            return Fail(Join(path, key), "must be in " + Fmt(lo) + " .. " + Fmt(hi));
        }
        return true;
    }
    bool Int(const json::Value& obj, const std::string& path, const char* key, int& out, int lo, int hi) {
        if (!OptionalInt(obj, path, key, out)) return false;
        if (obj.Find(key) != nullptr && (out < lo || out > hi)) {
            return Fail(Join(path, key), "must be in " + std::to_string(lo) + " .. " + std::to_string(hi));
        }
        return true;
    }
    bool Km(const json::Value& obj, const std::string& path, Vec3& out) {
        if (!Keys(obj, path, {"east_km", "north_km", "notes"})) return false;
        return KmOf(obj, path, out);
    }
    bool KmOf(const json::Value& obj, const std::string& path, Vec3& out) {
        double e = 0.0, n = 0.0;
        if (obj.Find("east_km") == nullptr || obj.Find("north_km") == nullptr) return Fail(path, "needs east_km and north_km");
        if (!OptionalNumber(obj, path, "east_km", e) || !OptionalNumber(obj, path, "north_km", n)) return false;
        out = Vec3{e * 1000.0, n * 1000.0, 0.0};
        return true;
    }

    // The places of the theatre's place map (roadmap F1), read by LoadTheatreFile; they must outlive the load.
    void UsePlaces(const MapPlaces* places) { places_ = places; }

    // A placed point: on a theatre with a place map "at" a place of it (its point, to the bit), otherwise its own
    // east_km and north_km. `own_keys`: the block is the point alone ({"at", "notes"}); false for an object, whose other
    // keys LoadObject checks.
    bool Where(const json::Value& obj, const std::string& path, Vec3& out, bool own_keys = true) {
        if (anchored_) {
            if (obj.Find("east_km") != nullptr || obj.Find("north_km") != nullptr) {
                return Fail(path, "a theatre on a place map takes its points from the map: \"at\" a place of " + place_map_ +
                                      ", not east_km and north_km");
            }
            if (own_keys && !Keys(obj, path, {"at", "notes"})) return false;
            std::string id;
            if (!RequireString(obj, path, "at", id)) return false;
            const MapPoint* p = places_->Find(id);
            if (p == nullptr) return Fail(Join(path, "at"), "no place '" + id + "' on the map " + place_map_ + " (add it to its sites)");
            out = Vec3{p->east_m, p->north_m, 0.0};
            return true;
        }
        if (obj.Find("at") != nullptr) return Fail(Join(path, "at"), "a place needs the theatre's \"place_map\" (data/maps/)");
        return own_keys ? Km(obj, path, out) : KmOf(obj, path, out);
    }
    bool KindList(const json::Value& obj, const std::string& path, const char* key, std::vector<ObjectKind>& out) {
        const json::Value* arr = OptionalArray(obj, path, key);
        if (arr == nullptr) return message_.empty();
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            ObjectKind k;
            if (!arr->items[i].Is(json::Type::String) || !ParseObjectKind(arr->items[i].string, k)) {
                return Fail(Index(Join(path, key), i), "not an object kind");
            }
            out.push_back(k);
        }
        return true;
    }
    bool StringList(const json::Value& obj, const std::string& path, const char* key, std::vector<std::string>& out) {
        const json::Value* arr = OptionalArray(obj, path, key);
        if (arr == nullptr) return message_.empty();
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            if (!arr->items[i].Is(json::Type::String)) return Fail(Index(Join(path, key), i), "expected a string");
            out.push_back(arr->items[i].string);
        }
        return true;
    }

    // ---- theatre
    // `base`: the theatre this one extends ("extends", LoadTheatreFile), or null. An extending theatre starts from its
    // base: its fronts replace the base's front of the same faction, "remove" drops base objects, and its objects are
    // added, one with a base object's id replacing it where it stands.
    bool LoadLines(const json::Value& root,const TheatreDef& th,command::AirLinesDef& out) {
        std::string source,confidence,notes;
        if (!Keys(root,"",{"source","confidence","notes","primary","reserve","exchanges","trunks",
                           "plot_work_s","backlog_s","relay_s","voice_s","endurance_h","recharge_h","splice_h","crew_kph","entry_s","check_s"}) ||
            !RequireString(root,"","source",source) || !RequireString(root,"","confidence",confidence) ||
            !RequireString(root,"","notes",notes) || !RequireString(root,"","primary",out.primary) ||
            !RequireString(root,"","reserve",out.reserve) || !Num(root,"","plot_work_s",out.plot_work_s,1.,120.) ||
            !Num(root,"","backlog_s",out.backlog_s,1.,600.) || !Num(root,"","relay_s",out.relay_s,1.,180.) ||
            !Num(root,"","voice_s",out.voice_s,1.,300.) ||
            !Num(root,"","endurance_h",out.endurance_h,.1,120.) || !Num(root,"","recharge_h",out.recharge_h,.1,120.) ||
            !Num(root,"","splice_h",out.splice_h,.01,48.) || !Num(root,"","crew_kph",out.crew_kph,1.,100.) ||
            !Num(root,"","entry_s",out.entry_s,.1,60.) || !Num(root,"","check_s",out.check_s,.1,60.)) return false;
        if (out.primary==out.reserve || th.IndexOf(out.primary)<0 || th.IndexOf(out.reserve)<0)
            return Fail("primary","need distinct mapped national posts");
        const auto* xs=root.Find("exchanges");
        const auto* ts=root.Find("trunks");
        if (!xs || !xs->Is(json::Type::Array) || xs->items.size()<2 || xs->items.size()>12 ||
            !ts || !ts->Is(json::Type::Array) || ts->items.empty() || ts->items.size()>30)
            return Fail("exchanges","expected 2-12 exchanges and 1-30 trunks");
        for (const auto& v:xs->items) {
            command::AirLinesDef::Exchange x;
            if (!Keys(v,"exchanges",{"node","power"}) || !RequireString(v,"exchanges","node",x.node) ||
                !RequireString(v,"exchanges","power",x.power)) return false;
            const int at=th.IndexOf(x.node);
            if (at<0 || th.IndexOf(x.power)<0 || out.Index(x.node)>=0) return Fail(x.node,"unknown or repeated exchange or missing power");
            x.at=th.objects[static_cast<std::size_t>(at)].pos;
            out.exchanges.push_back(x);
        }
        for (const auto& v:ts->items) {
            command::AirLinesDef::Trunk t;
            if (!Keys(v,"trunks",{"from","to","via","relay"}) || !RequireString(v,"trunks","from",t.from) ||
                !RequireString(v,"trunks","to",t.to) || !RequireString(v,"trunks","via",t.via) ||
                !OptionalBool(v,"trunks","relay",t.relay)) return false;
            if (out.Index(t.from)<0 || out.Index(t.to)<0 || t.from==t.to || th.IndexOf(t.via)<0)
                return Fail(t.via,"invalid trunk endpoints or missing carrier");
            t.crossing=th.objects[static_cast<std::size_t>(th.IndexOf(t.via))].pos;
            out.trunks.push_back(t);
        }
        return true;
    }

    bool LoadTheatre(const json::Value& root, TheatreDef& out, const TheatreDef* base = nullptr) {
        if (!Keys(root, "", {"theatre_id", "name", "description", "source", "confidence", "notes", "extends", "remove", "country",
                             "origin", "ground_height_m", "start_hour", "year", "date", "dated_from_light_mode", "utc_offset_h", "fronts",
                             "objects", "supply_lines", "country_map", "place_map", "dependants", "sustainment"})) {
            return false;
        }
        if (root.Find("extends") != nullptr && base == nullptr) {
            return Fail("extends", "only a theatre file can extend another (LoadTheatreFile)");
        }
        if (root.Find("remove") != nullptr && base == nullptr) return Fail("remove", "only a theatre that extends another removes objects");
        if (base != nullptr) out = *base;
        if (!RequireString(root, "", "theatre_id", out.id) || !RequireString(root, "", "name", out.name) ||
            !OptionalString(root, "", "description", out.description) || !Provenance(root, "")) {
            return false;
        }
        // Its points from the place map (its own, or its base's): every one a place of it (roadmap F1).
        if (!OptionalString(root, "", "place_map", out.place_map)) return false;
        anchored_ = !out.place_map.empty();
        place_map_ = out.place_map;
        if (anchored_ && places_ == nullptr) {
            return Fail("place_map", "its places are read from the map: load the theatre with LoadTheatreFile, or give LoadTheatreJson the map's places");
        }
        if (base != nullptr) return ExtendTheatre(root, out);
        if (root.Find("sustainment")) return Fail("sustainment", "requires a base theatre");
        if (const json::Value* c = root.Find("country")) {
            if (!Keys(*c, "country", {"name", "short", "notes"}) || !RequireString(*c, "country", "name", out.country_name) ||
                !OptionalString(*c, "country", "short", out.country_short)) {
                return false;
            }
        }
        const json::Value* o = root.Find("origin");
        double lat = 0.0, lon = 0.0, alt = 0.0;
        if (o == nullptr || !Keys(*o, "origin", {"lat_deg", "lon_deg", "alt_m"}) ||
            !OptionalNumber(*o, "origin", "lat_deg", lat) || !OptionalNumber(*o, "origin", "lon_deg", lon) ||
            !OptionalNumber(*o, "origin", "alt_m", alt)) {
            return message_.empty() ? Fail("origin", "required: lat_deg, lon_deg, alt_m") : false;
        }
        out.origin = GeoPoint::FromDegrees(lat, lon, alt);
        if (!Num(root, "", "ground_height_m", out.ground_height_m, -500.0, 5000.0) ||
            !Num(root, "", "start_hour", out.start_hour, 0.0, 24.0) || !Int(root, "", "year", out.year, 1950, 2050) || !LoadDate(root, out)) {
            return false;
        }
        const json::Value* fronts = OptionalArray(root, "", "fronts");
        if (fronts == nullptr || fronts->items.empty()) return message_.empty() ? Fail("fronts", "required, a non-empty list") : false;
        for (std::size_t i = 0; i < fronts->items.size(); ++i) {
            if (!LoadFront(fronts->items[i], Index("fronts", i), out)) return false;
        }
        const json::Value* objs = OptionalArray(root, "", "objects");
        if (objs == nullptr || objs->items.empty()) return message_.empty() ? Fail("objects", "required, a non-empty list") : false;
        int players = 0;
        for (std::size_t i = 0; i < objs->items.size(); ++i) {
            TheatreObject ob;
            if (!LoadObject(objs->items[i], Index("objects", i), ob)) return false;
            if (out.Find(ob.id) != nullptr) return Fail(Index("objects", i), "duplicate id '" + ob.id + "'");
            if (ob.player) ++players;
            out.objects.push_back(std::move(ob));
        }
        if (players != 1) return Fail("objects", "exactly one object must be the player's battery (\"player\": true)");
        return OptionalString(root, "", "country_map", out.country_map) && LoadSupplyLines(root, out) && MakeColumns(out) &&
               LoadDependants(root, out);
    }

    // "date": "1985-10-15" (its year the war's "year"), "utc_offset_h": the theatre's clock ahead of UTC (R7);
    // "dated_from_light_mode": the least light.mode its date is read under (roadmap S8; 0, the default, always).
    bool LoadDate(const json::Value& root, TheatreDef& out) {
        std::string date;
        if (!OptionalString(root, "", "date", date)) return false;
        if (!date.empty()) {
            int y = 0;
            if (!ParseIsoDate(date, y, out.date_day_of_year)) return Fail("date", "a date that exists, \"YYYY-MM-DD\"");
            if (y != out.year) return Fail("date", "its year must be the war's \"year\"");
            out.dated_from_light_mode = 0;  // a date of its own: its own rule, not its base's
        }
        if (!Int(root, "", "dated_from_light_mode", out.dated_from_light_mode, 0, 1)) return false;
        if (root.Find("dated_from_light_mode") != nullptr && date.empty()) return Fail("dated_from_light_mode", "only with a \"date\"");
        out.day_of_year = out.date_day_of_year;
        return Num(root, "", "utc_offset_h", out.utc_offset_h, -12.0, 14.0);
    }

    bool ExtendTheatre(const json::Value& root, TheatreDef& out) {
        if (root.Find("country") != nullptr || root.Find("origin") != nullptr) {
            return Fail(root.Find("country") != nullptr ? "country" : "origin", "an extending theatre keeps its base's");
        }
        if (!Num(root, "", "ground_height_m", out.ground_height_m, -500.0, 5000.0) ||
            !Num(root, "", "start_hour", out.start_hour, 0.0, 24.0) || !Int(root, "", "year", out.year, 1950, 2050) || !LoadDate(root, out)) {
            return false;
        }
        if (const json::Value* fronts = OptionalArray(root, "", "fronts")) {
            for (std::size_t i = 0; i < fronts->items.size(); ++i) {
                TheatreDef one;
                if (!LoadFront(fronts->items[i], Index("fronts", i), one)) return false;
                bool replaced = false;
                for (FrontDef& f : out.fronts) {
                    if (f.faction != one.fronts[0].faction) continue;
                    f = one.fronts[0];
                    replaced = true;
                }
                if (!replaced) out.fronts.push_back(one.fronts[0]);
            }
        } else if (!message_.empty()) {
            return false;
        }
        std::vector<std::string> removed;
        if (!StringList(root, "", "remove", removed)) return false;
        for (std::size_t i = 0; i < removed.size(); ++i) {
            const int at = out.IndexOf(removed[i]);
            if (at < 0) return Fail(Index("remove", i), "the base has no object '" + removed[i] + "'");
            out.objects.erase(out.objects.begin() + at);
        }
        std::vector<std::string> own;
        if (const json::Value* objs = OptionalArray(root, "", "objects")) {
            for (std::size_t i = 0; i < objs->items.size(); ++i) {
                TheatreObject ob;
                if (!LoadObject(objs->items[i], Index("objects", i), ob)) return false;
                if (std::find(own.begin(), own.end(), ob.id) != own.end()) return Fail(Index("objects", i), "duplicate id '" + ob.id + "'");
                own.push_back(ob.id);
                const int at = out.IndexOf(ob.id);
                if (at >= 0) {
                    out.objects[static_cast<std::size_t>(at)] = std::move(ob);
                } else {
                    out.objects.push_back(std::move(ob));
                }
            }
        } else if (!message_.empty()) {
            return false;
        }
        int players = 0;
        for (const TheatreObject& o : out.objects) players += o.player ? 1 : 0;
        if (players != 1) return Fail("objects", "exactly one object must be the player's battery (\"player\": true)");
        return OptionalString(root, "", "country_map", out.country_map) && LoadSupplyLines(root, out) &&
               LoadSustainment(root, out) && MakeColumns(out) && LoadDependants(root, out);
    }

    bool ReadFreight(const json::Value& v, const std::string& p, Freight& out) {
        if (!v.Is(json::Type::Object) || v.keys.empty()) return Fail(p, "expected goods and counts");
        for (const std::string& k : v.keys) {
            const int g = GoodsIndex(k);
            if (g < 0 || out[g] != 0) return Fail(Join(p, k), "unknown or repeated goods");
            if (!Int(v, p, k.c_str(), out[g], 1, 10000000)) return false;
        }
        return true;
    }

    // A separate theatre extension keeps the old campaign and its column order intact on replay.
    bool LoadSustainment(const json::Value& root, TheatreDef& out) {
        const auto* block = root.Find("sustainment");
        if (!block) return true;
        if (!Keys(*block, "sustainment", {"stores", "routes", "source", "confidence", "notes"}) ||
            !Provenance(*block, "sustainment")) return false;
        const auto* stores = OptionalArray(*block, "sustainment", "stores");
        const auto* routes = OptionalArray(*block, "sustainment", "routes");
        if (!stores || !routes || stores->items.empty()) return Fail("sustainment", "requires stores and routes");
        std::map<std::string, Freight> capacity;
        for (std::size_t i = 0; i < stores->items.size(); ++i) {
            const auto& v = stores->items[i];
            const std::string p = Index("sustainment.stores", i);
            StoreDef s;
            if (!Keys(v, p, {"object", "capacity", "initial_pct", "daily", "stands", "shelters", "regiment", "command", "establish_h", "muster_h", "battery_stock"}) ||
                !RequireString(v, p, "object", s.object) || !OptionalString(v, p, "regiment", s.regiment) ||
                !OptionalString(v, p, "command", s.command) || !Int(v, p, "initial_pct", s.initial_pct, 0, 100) ||
                !Int(v, p, "stands", s.stands, 0, 200) || !Int(v, p, "shelters", s.shelters, 0, s.stands) ||
                !Int(v, p, "establish_h", s.establish_h, 0, 120) || !Int(v, p, "muster_h", s.muster_h, 0, 120)) return false;
            const auto* ob = out.Find(s.object);
            if (!ob || ob->supply_line >= 0 || capacity.count(s.object) || (!s.command.empty() && !out.Find(s.command)) ||
                (s.stands && ob->kind != ObjectKind::Airfield) || (!s.regiment.empty() && !s.stands) ||
                (s.establish_h && s.initial_pct)) return Fail(p, "invalid store, command, airfield or initial dump");
            if (!v.Find("capacity")) return Fail(p, "missing capacity");
            if (!ReadFreight(*v.Find("capacity"), Join(p, "capacity"), s.capacity)) return false;
            if (const auto* stock=v.Find("battery_stock")) {
                const auto path=Join(p,"battery_stock");
                if (ob->kind!=ObjectKind::Depot || s.establish_h || !s.capacity[DieselL] ||
                    !stock->Is(json::Type::Object) || stock->keys.empty())
                    return Fail(path,"expected a fixed, fuelled depot with an opening reserve");
                for (const auto& key:stock->keys) {
                    if (!BatteryItem(key) || s.battery_stock.count(key))
                        return Fail(Join(path,key),"unknown or repeated battery reserve item");
                    if (!Int(*stock,path,key.c_str(),s.battery_stock[key],1,1000)) return false;
                }
                if (s.battery_stock.count("lots") && !s.capacity[Parts]) return Fail(path,"repair lots require parts storage");
            }
            if (const auto* rate = v.Find("daily")) {
                if (!ReadFreight(*rate, Join(p, "daily"), s.daily)) return false;
                for (int g = 0; g < GoodsCount; ++g) if (s.daily[g] && !s.capacity[g]) return Fail(p, "no output storage");
            }
            if (ob->kind == ObjectKind::Troops && !s.muster_h &&
                (!s.capacity[DieselL] || !s.capacity[Rounds] || !s.capacity[Rations])) return Fail(p, "missing daily essentials");
            capacity.emplace(s.object, s.capacity);
            out.stores.push_back(s);
        }
        for (std::size_t i = 0; i < routes->items.size(); ++i) {
            const auto& v = routes->items[i];
            const std::string p = Index("sustainment.routes", i);
            SupplyLineDef l;
            if (!Keys(v, p, {"id", "from", "to", "net", "load"}) || !RequireString(v, p, "id", l.id)) return false;
            auto it = std::find_if(out.supply_lines.begin(), out.supply_lines.end(), [&](const SupplyLineDef& x) { return x.id == l.id; });
            if (it != out.supply_lines.end()) {
                if (it->freight != Freight{} || v.Find("from") || v.Find("to") || v.Find("net")) return Fail(p, "repeated route");
                l = *it;
            } else {
                if (!RequireString(v, p, "from", l.from) || !RequireString(v, p, "to", l.to) || !OptionalString(v, p, "net", l.net)) return false;
                if (l.net != "road" && l.net != "rail" && l.net != "river" && l.net != "march") return Fail(p, "unknown mode");
                l.name = l.from + " to " + l.to;
                l.column = l.net == "rail" ? ObjectKind::Train : l.net == "march" ? ObjectKind::Column : ObjectKind::Convoy;
                l.carries = l.net == "river" ? "river freight" : "quartermaster stores";
                l.speed_mps = (l.net == "river" ? 12.0 : l.net == "rail" ? 40.0 : 28.0) / 3.6;
                l.load_h = l.net == "road" ? 1.0 : 2.0;
                l.columns = 1;
                l.vehicles = l.net == "river" ? 1 : l.net == "rail" ? 24 : 8;
                l.prior_known = 0.15;
                l.value = 0.42;
                l.delivery = 0.04;
            }
            if (!capacity.count(l.from) || !capacity.count(l.to) || l.from == l.to || !v.Find("load")) return Fail(p, "invalid freight endpoints or load");
            if (!ReadFreight(*v.Find("load"), Join(p, "load"), l.freight)) return false;
            for (int g = 0; g < GoodsCount; ++g) {
                if (l.freight[g] && (!capacity.at(l.from)[g] || !capacity.at(l.to)[g])) return Fail(p, GoodsNames[g]);
            }
            if (it == out.supply_lines.end()) out.supply_lines.push_back(l);
            else *it = l;
        }
        for (const auto& l : out.supply_lines) if (l.freight == Freight{}) return Fail(l.id, "missing manifest");
        return true;
    }

    // The supply lines (an extending theatre's replace the base's of the same id, or are added).
    // "dependants" (roadmap 13.2): optional; an extending theatre's are added, one with a base's id replacing it. Each
    // alternative an object of the theatre (the written ones and the columns).
    bool LoadDependants(const json::Value& root, TheatreDef& out) {
        if (const json::Value* list = OptionalArray(root, "", "dependants")) {
            for (std::size_t i = 0; i < list->items.size(); ++i) {
                const json::Value& v = list->items[i];
                const std::string p = Index("dependants", i);
                DependantDef d;
                std::string notes;
                if (!Keys(v, p, {"id", "name", "value", "supplied_by", "notes"}) || !RequireString(v, p, "id", d.id) ||
                    !RequireString(v, p, "name", d.name) || !Num(v, p, "value", d.value, 0.0, 1.0) || !OptionalString(v, p, "notes", notes)) {
                    return false;
                }
                const json::Value* by = v.Find("supplied_by");
                if (by == nullptr || !by->Is(json::Type::Array) || by->items.empty()) return Fail(Join(p, "supplied_by"), "a list, at least one");
                for (std::size_t k = 0; k < by->items.size(); ++k) {
                    const std::string ap = Index(Join(p, "supplied_by"), k);
                    SupplyAlternative a;
                    if (!Keys(by->items[k], ap, {"object", "share"}) || !RequireString(by->items[k], ap, "object", a.object) ||
                        !Num(by->items[k], ap, "share", a.share, 0.01, 1.0)) {
                        return false;
                    }
                    d.by.push_back(a);
                }
                bool replaced = false;
                for (DependantDef& b : out.dependants) {
                    if (b.id != d.id) continue;
                    b = d;
                    replaced = true;
                }
                if (!replaced) out.dependants.push_back(std::move(d));
            }
        } else if (!message_.empty()) {
            return false;
        }
        for (const DependantDef& d : out.dependants) {
            for (const SupplyAlternative& a : d.by) {
                if (out.IndexOf(a.object) < 0) return Fail("dependants", "'" + d.id + "' is supplied by no object '" + a.object + "'");
            }
        }
        return true;
    }

    bool LoadSupplyLines(const json::Value& root, TheatreDef& out) {
        const json::Value* lines = OptionalArray(root, "", "supply_lines");
        if (lines == nullptr) return message_.empty();
        std::vector<std::string> own;
        for (std::size_t i = 0; i < lines->items.size(); ++i) {
            const json::Value& v = lines->items[i];
            const std::string p = Index("supply_lines", i);
            SupplyLineDef l;
            std::string column = "convoy";
            double speed_kmh = 25.0;
            if (!Keys(v, p, {"id", "name", "from", "to", "via", "net", "column", "columns", "vehicles", "carries", "speed_kmh", "load_h",
                             "delivery", "night_only", "value", "hardness", "replace_h", "prior_known", "defence", "source",
                             "confidence", "notes"}) ||
                !RequireString(v, p, "id", l.id) || !RequireString(v, p, "name", l.name) || !RequireString(v, p, "from", l.from) ||
                !RequireString(v, p, "to", l.to) || !StringList(v, p, "via", l.via) || !OptionalString(v, p, "net", l.net) ||
                !OptionalString(v, p, "column", column) || !Int(v, p, "columns", l.columns, 1, 8) ||
                !Int(v, p, "vehicles", l.vehicles, 1, 1000) || !OptionalString(v, p, "carries", l.carries) ||
                !Num(v, p, "speed_kmh", speed_kmh, 5.0, 80.0) || !Num(v, p, "load_h", l.load_h, 0.0, 72.0) ||
                !Num(v, p, "delivery", l.delivery, 0.0, 1.0) || !OptionalBool(v, p, "night_only", l.night_only) ||
                !Num(v, p, "value", l.value, 0.0, 1.0) || !Num(v, p, "hardness", l.hardness, 0.0, 1.0) ||
                !Num(v, p, "replace_h", l.replace_h, 1.0, 1000.0) || !Num(v, p, "prior_known", l.prior_known, 0.0, 1.0) ||
                !Provenance(v, p) || !OptionalString(v, p, "notes", l.notes)) {
                return false;
            }
            l.speed_mps = speed_kmh / 3.6;
            if (column == "convoy") {
                l.column = ObjectKind::Convoy;
            } else if (column == "train") {
                l.column = ObjectKind::Train;
            } else if (column == "column") {
                l.column = ObjectKind::Column;
            } else {
                return Fail(Join(p, "column"), "convoy, train or column");
            }
            if (l.net != "road" && l.net != "rail") return Fail(Join(p, "net"), "road or rail");
            if ((l.column == ObjectKind::Train) != (l.net == "rail")) return Fail(Join(p, "net"), "a train runs by rail, a convoy or a column by road");
            if (const json::Value* d = v.Find("defence")) {
                if (!LoadDefence(*d, Join(p, "defence"), l.defence)) return false;
            }
            if (std::find(own.begin(), own.end(), l.id) != own.end()) return Fail(p, "duplicate id '" + l.id + "'");
            own.push_back(l.id);
            bool replaced = false;
            for (SupplyLineDef& b : out.supply_lines) {
                if (b.id != l.id) continue;
                b = l;
                replaced = true;
            }
            if (!replaced) out.supply_lines.push_back(std::move(l));
        }
        return true;
    }

    // Each supply line's columns as theatre objects, at their depot: made again from the lines (an extending theatre's
    // replace its base's).
    bool MakeColumns(TheatreDef& out) {
        out.objects.erase(std::remove_if(out.objects.begin(), out.objects.end(), [](const TheatreObject& o) { return o.supply_line >= 0; }),
                          out.objects.end());
        for (std::size_t li = 0; li < out.supply_lines.size(); ++li) {
            const SupplyLineDef& l = out.supply_lines[li];
            const std::string p = Index("supply_lines", li);
            const TheatreObject* from = out.Find(l.from);
            const TheatreObject* to = out.Find(l.to);
            if (from == nullptr) return Fail(Join(p, "from"), "no object '" + l.from + "'");
            if (to == nullptr) return Fail(Join(p, "to"), "no object '" + l.to + "'");
            if (out.stores.empty() && to->kind != ObjectKind::Troops) return Fail(Join(p, "to"), "'" + l.to + "' is not troops");
            for (std::size_t vi = 0; vi < l.via.size(); ++vi) {
                if (out.Find(l.via[vi]) == nullptr) return Fail(Index(Join(p, "via"), vi), "no object '" + l.via[vi] + "'");
            }
            const Vec3 depot = from->pos;  // `from` points into out.objects, which the columns' push_back may move
            for (int k = 0; k < l.columns; ++k) {
                TheatreObject o;
                o.id = l.id + "_" + std::to_string(k + 1);
                o.name = l.name + ", column " + std::to_string(k + 1);
                o.kind = l.column;
                o.pos = depot;
                o.value = l.value;
                o.hardness = l.hardness;
                o.repair_h = l.replace_h;
                o.mobile = true;
                o.prior_known = l.prior_known;
                o.defence = l.defence;
                o.supply_line = static_cast<int>(li);
                o.move_mps = l.speed_mps;
                o.notes = l.carries;
                if (out.Find(o.id) != nullptr) return Fail(p, "a column's id '" + o.id + "' is already an object's");
                out.objects.push_back(std::move(o));
            }
        }
        return true;
    }

    bool LoadDefence(const json::Value& d, const std::string& dp, DefenceDef& def) {
        double radius_km = 0.0;
        if (!Keys(d, dp, {"system", "radius_km", "lethality", "low_cover", "medium_cover", "radar", "missiles", "radars", "channels",
                          "max_target_mps", "notes"}) ||
            !RequireString(d, dp, "system", def.system) || !Num(d, dp, "radius_km", radius_km, 0.1, 100.0) ||
            !Num(d, dp, "lethality", def.lethality, 0.0, 1.0) || !OptionalBool(d, dp, "low_cover", def.low_cover) ||
            !OptionalBool(d, dp, "medium_cover", def.medium_cover) || !OptionalBool(d, dp, "radar", def.radar) ||
            !Int(d, dp, "missiles", def.missiles, -1, 1000) || !Int(d, dp, "radars", def.radars, 1, 16) ||
            !Int(d, dp, "channels", def.channels, 0, 64) || !Num(d, dp, "max_target_mps", def.max_target_mps, 0.0, 5000.0)) {
            return false;
        }
        if (FindAirDefenceSystem(def.system) == nullptr) {
            return Fail(Join(dp, "system"), "unknown air defence system '" + def.system + "' (AirDefenceSystems())");
        }
        def.present = true;
        def.radius_m = radius_km * 1000.0;
        return true;
    }

    bool LoadFront(const json::Value& f, const std::string& p, TheatreDef& out) {
        FrontDef fr;
        if (!Keys(f, p, {"faction", "name", "line", "entries", "bases", "friendly_fighters", "battery_position", "missile_launch",
                         "force_scale", "sectors", "notes"}) ||
            !RequireString(f, p, "faction", fr.faction) || !RequireString(f, p, "name", fr.name) ||
            !Num(f, p, "friendly_fighters", fr.friendly_fighters, 0.0, 1.0) || !Num(f, p, "force_scale", fr.force_scale, 0.25, 4.0)) {
            return false;
        }
        const json::Value* line = OptionalArray(f, p, "line");
        if (line == nullptr || line->items.size() < 2) return message_.empty() ? Fail(Join(p, "line"), "at least two points") : false;
        for (std::size_t i = 0; i < line->items.size(); ++i) {
            Vec3 v;
            if (!Where(line->items[i], Index(Join(p, "line"), i), v)) return false;
            fr.line.push_back(v);
        }
        const json::Value* entries = OptionalArray(f, p, "entries");
        if (entries == nullptr || entries->items.empty()) return message_.empty() ? Fail(Join(p, "entries"), "at least one") : false;
        for (std::size_t i = 0; i < entries->items.size(); ++i) {
            const json::Value& e = entries->items[i];
            const std::string ep = Index(Join(p, "entries"), i);
            EntryPoint en;
            if (!Keys(e, ep, {"id", "east_km", "north_km", "at", "notes"}) || !RequireString(e, ep, "id", en.id)) return false;
            if (anchored_ || e.Find("at") != nullptr) {
                if (!Where(e, ep, en.pos, false)) return false;
            } else {
                double ekm = 0.0, nkm = 0.0;  // a theatre of coordinates: a missing one is 0, as it always was
                if (!OptionalNumber(e, ep, "east_km", ekm) || !OptionalNumber(e, ep, "north_km", nkm)) return false;
                en.pos = Vec3{ekm * 1000.0, nkm * 1000.0, 0.0};
            }
            fr.entries.push_back(en);
        }
        const json::Value* b = f.Find("bases");
        if (b == nullptr) return Fail(Join(p, "bases"), "required");
        if (!Where(*b, Join(p, "bases"), fr.bases)) return false;
        if (const json::Value* bp = f.Find("battery_position")) {
            if (!Where(*bp, Join(p, "battery_position"), fr.battery_position)) return false;
            fr.has_battery_position = true;
        }
        if (const json::Value* ml = f.Find("missile_launch")) {
            if (!Where(*ml, Join(p, "missile_launch"), fr.missile_launch)) return false;
            fr.has_missile_launch = true;
        }
        if (!LoadSectors(f, p, fr)) return false;
        out.fronts.push_back(std::move(fr));
        return true;
    }

    // A front's "sectors" (track F, docs/fronts/02_AIR_FRONT.md §2): [{"id", "name", "from_km", "to_km"}], in order along
    // the line from its first point, each starting where the one before ends, the first at 0. The last may end short of
    // the line or past it: the line of contact gives the rest of the line to the last sector (front_line.hpp).
    bool LoadSectors(const json::Value& f, const std::string& p, FrontDef& fr) {
        const json::Value* arr = OptionalArray(f, p, "sectors");
        if (arr == nullptr) return message_.empty();
        if (arr->items.empty()) return Fail(Join(p, "sectors"), "at least one, or leave the key out");
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& v = arr->items[i];
            const std::string sp = Index(Join(p, "sectors"), i);
            SectorDef s;
            double from_km = -1.0, to_km = -1.0;
            if (!Keys(v, sp, {"id", "name", "from_km", "to_km", "notes"}) || !RequireString(v, sp, "id", s.id) ||
                !RequireString(v, sp, "name", s.name) || !Num(v, sp, "from_km", from_km, 0.0, 5000.0) || !Num(v, sp, "to_km", to_km, 0.0, 5000.0)) {
                return false;
            }
            if (v.Find("from_km") == nullptr || v.Find("to_km") == nullptr) return Fail(sp, "needs from_km and to_km");
            const double before_km = fr.sectors.empty() ? 0.0 : fr.sectors.back().to_m / 1000.0;
            if (std::fabs(from_km - before_km) > 1e-9) return Fail(Join(sp, "from_km"), "must be where the sector before ends (" + Fmt(before_km) + ")");
            if (to_km <= from_km) return Fail(Join(sp, "to_km"), "must be beyond from_km");
            for (const SectorDef& o : fr.sectors) {
                if (o.id == s.id) return Fail(Join(sp, "id"), "duplicate sector '" + s.id + "'");
            }
            s.from_m = from_km * 1000.0;
            s.to_m = to_km * 1000.0;
            fr.sectors.push_back(std::move(s));
        }
        return true;
    }

    bool LoadObject(const json::Value& v, const std::string& p, TheatreObject& ob) {
        std::string kind, looks;
        if (!Keys(v, p, {"id", "name", "kind", "east_km", "north_km", "at", "value", "hardness", "repair_h", "relocate_h",
                         "relocate_km", "positions", "mobile", "emitter", "emission", "player", "decoy", "looks_like",
                         "prior_known", "defence", "c2_source", "regiment_radar", "radius_km", "aim_points", "target_class",
                         "notes"}) ||
            !RequireString(v, p, "id", ob.id) || !RequireString(v, p, "name", ob.name) ||
            !RequireString(v, p, "kind", kind)) {
            return false;
        }
        if (!ParseObjectKind(kind, ob.kind)) return Fail(Join(p, "kind"), "unknown object kind '" + kind + "'");
        double rkm = 0.0, relkm = 0.0;
        if (!Where(v, p, ob.pos, false) || !Num(v, p, "value", ob.value, 0.0, 1.0) || !Num(v, p, "hardness", ob.hardness, 0.0, 1.0) ||
            !Num(v, p, "repair_h", ob.repair_h, 0.0, 10000.0) || !Num(v, p, "relocate_h", ob.relocate_h, 0.0, 10000.0) ||
            !Num(v, p, "relocate_km", relkm, 0.0, 100.0) || !OptionalBool(v, p, "mobile", ob.mobile) ||
            !OptionalBool(v, p, "emitter", ob.emitter) || !Num(v, p, "emission", ob.emission, 0.0, 1.0) ||
            !OptionalBool(v, p, "player", ob.player) || !OptionalBool(v, p, "decoy", ob.decoy) ||
            !OptionalString(v, p, "looks_like", looks) || !Num(v, p, "prior_known", ob.prior_known, 0.0, 1.0) ||
            !OptionalString(v, p, "c2_source", ob.c2_source) || !OptionalString(v, p, "regiment_radar", ob.regiment_radar) ||
            !Num(v, p, "radius_km", rkm, 0.0, 50.0) || !OptionalString(v, p, "notes", ob.notes)) {
            return false;
        }
        ob.radius_m = rkm * 1000.0;
        ob.relocate_m = relkm * 1000.0;
        std::string tclass;
        if (!Int(v, p, "aim_points", ob.aim_points, 0, 200) || !OptionalString(v, p, "target_class", tclass)) return false;
        if (!tclass.empty()) {
            if (!ParseTargetClass(tclass, ob.target_class)) return Fail(Join(p, "target_class"), "unknown target class '" + tclass + "'");
            ob.has_target_class = true;
        }
        // Its prepared positions besides the one it starts at: a mobile unit that moves on its own.
        if (const json::Value* pos = OptionalArray(v, p, "positions")) {
            const std::string pp = Join(p, "positions");
            if (ob.player) return Fail(pp, "the player chooses the battery's positions");
            if (!ob.mobile || ob.relocate_h <= 0.0) return Fail(pp, "prepared positions are for a mobile unit that moves (relocate_h)");
            if (pos->items.empty()) return Fail(pp, "at least one");
            ob.prepared.push_back(ob.pos);
            for (std::size_t i = 0; i < pos->items.size(); ++i) {
                Vec3 at;
                if (!Where(pos->items[i], Index(pp, i), at)) return false;
                for (const Vec3& q : ob.prepared) {
                    if (Dist2d(q, at) < 300.0) return Fail(Index(pp, i), "within 300 m of another of its positions");
                }
                ob.prepared.push_back(at);
            }
        } else if (!message_.empty()) {
            return false;
        }
        if (!looks.empty() && !ParseObjectKind(looks, ob.looks_like)) return Fail(Join(p, "looks_like"), "unknown object kind");
        if (ob.decoy && looks.empty()) return Fail(Join(p, "looks_like"), "a decoy says what it looks like");
        if (ob.player && ob.kind != ObjectKind::SamSite) return Fail(Join(p, "player"), "the player's battery is a sam_site");
        if (!ob.regiment_radar.empty() && ob.regiment_radar != "p19" && ob.regiment_radar != "p40") {
            return Fail(Join(p, "regiment_radar"), "p19 or p40 (data/command/regiment_radars.json)");
        }
        if (const json::Value* d = v.Find("defence")) {
            if (!LoadDefence(*d, Join(p, "defence"), ob.defence)) return false;
        }
        if (ob.player && !ob.defence.present) return Fail(p, "the player's battery needs its defence block");
        return true;
    }

    // ---- faction
    bool LoadFaction(const json::Value& root, FactionDef& out) {
        std::string tier;
        if (!Keys(root, "", {"faction_id", "name", "short_name", "tier", "description", "front", "source", "confidence",
                             "notes", "em_libraries", "callsigns", "doctrine", "intelligence", "logistics", "politics",
                             "aircraft", "squadrons", "officer_pool", "officers", "comms_jamming", "flights", "radio", "c2",
                             "opportunity_rules", "hot_phase", "own_ad", "air_front", "aims"}) ||
            !RequireString(root, "", "faction_id", out.id) || !RequireString(root, "", "name", out.name) ||
            !OptionalString(root, "", "short_name", out.short_name) || !RequireString(root, "", "tier", tier) ||
            !OptionalString(root, "", "description", out.description) || !RequireString(root, "", "front", out.front) ||
            !Provenance(root, "") || !StringList(root, "", "em_libraries", out.em_libraries) ||
            !StringList(root, "", "callsigns", out.callsigns)) {
            return false;
        }
        if (out.callsigns.empty()) out.callsigns.push_back("Flight");
        if (!ParseTier(tier, out.tier)) return Fail("tier", "inferior, near_peer, peer or superior");
        if (const json::Value* oa = root.Find("own_ad")) {  // S1: its own belt as its damaged aircraft come home
            OwnAdDef& a = out.own_ad;
            if (!Keys(*oa, "own_ad", {"off_mrr_damaged", "mode4_failed_damaged", "belt_kill", "belt", "route", "iff", "source", "confidence", "notes"}) ||
                !OptionalNumber(*oa, "own_ad", "off_mrr_damaged", a.off_mrr_damaged) ||
                !OptionalNumber(*oa, "own_ad", "mode4_failed_damaged", a.mode4_failed_damaged) ||
                !OptionalNumber(*oa, "own_ad", "belt_kill", a.belt_kill) || !OptionalString(*oa, "own_ad", "belt", a.belt) ||
                !OptionalString(*oa, "own_ad", "route", a.route) || !OptionalString(*oa, "own_ad", "iff", a.iff) || !Provenance(*oa, "own_ad")) {
                return false;
            }
            for (double v : {a.off_mrr_damaged, a.mode4_failed_damaged, a.belt_kill}) {
                if (v < 0.0 || v > 1.0) return Fail("own_ad", "chances between 0 and 1");
            }
            a.present = true;
        }
        if (out.short_name.empty()) out.short_name = out.name;
        if (!LoadAircraft(root, out) || !LoadSquadrons(root, out) || !LoadDoctrine(root, out) || !LoadIntel(root, out) ||
            !LoadLogistics(root, out) || !LoadPolitics(root, out) || !LoadPool(root, out) || !LoadOfficers(root, out) ||
            !LoadCommsJamming(root, out) || !LoadFormations(root, out) || !LoadRadioBlock(root, out) || !LoadC2Block(root, out) ||
            !LoadAirFrontBlock(root, out) || !LoadAims(root, out)) {
            return false;
        }
        if (const json::Value* op = root.Find("opportunity_rules")) {
            std::string why;
            if (!LoadOpportunityRules(*op, out.opportunity, &why)) return Fail("opportunity_rules", why);
        }
        return LoadHotPhaseBlock(root, out);
    }

    // The "aims" list (roadmap 13.1): optional; each with its words, its phases (of the doctrine) and target kinds.
    bool LoadAims(const json::Value& root, FactionDef& out) {
        const json::Value* list = root.Find("aims");
        if (list == nullptr) return true;
        if (!list->Is(json::Type::Array)) return Fail("aims", "expected a list");
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const json::Value& v = list->items[i];
            const std::string p = "aims[" + std::to_string(i) + "]";
            WarAim a;
            std::vector<std::string> kinds;
            if (!Keys(v, p, {"text", "estimate", "phases", "kinds", "notes"}) || !RequireString(v, p, "text", a.text) ||
                !RequireString(v, p, "estimate", a.estimate) || !StringList(v, p, "phases", a.phases) || !StringList(v, p, "kinds", kinds)) {
                return false;
            }
            for (const std::string& ph : a.phases) {
                const std::vector<PhaseDef>& ps = out.doctrine.phases;
                if (std::none_of(ps.begin(), ps.end(), [&ph](const PhaseDef& x) { return x.id == ph; })) {
                    return Fail(Join(p, "phases"), "no phase '" + ph + "' in the doctrine");
                }
            }
            for (const std::string& k : kinds) {
                ObjectKind kind;
                if (!ParseObjectKind(k, kind)) return Fail(Join(p, "kinds"), "unknown object kind '" + k + "'");
                a.kinds.push_back(kind);
            }
            if (a.phases.empty() || a.kinds.empty()) return Fail(p, "at least one phase and one kind");
            out.aims.push_back(std::move(a));
        }
        return true;
    }

    // The "air_front" block (track F, F2.3; docs/fronts/02_AIR_FRONT.md §3 and §6): optional (without it the faction's air
    // front never moves). Strict: an unknown key, a value out of its range, a surge's keys on another kind, a border kind
    // without its event or an event its politics does not have fails.
    bool LoadAirFrontBlock(const json::Value& root, FactionDef& out) {
        const json::Value* b = root.Find("air_front");
        if (b == nullptr) return true;
        const std::string p = "air_front";
        if (!b->Is(json::Type::Object)) return Fail(p, "expected an object");
        AirFrontDef& a = out.air_front;
        std::string kind, crisis = "none";
        double depth_km = a.max_depth_m / 1000.0;
        if (!Keys(*b, p, {"kind", "cover_at_most", "mobile_destroyed_at_least", "loss_line", "loss_days", "delay_h", "max_depth_km",
                          "min_reward", "crisis", "crisis_h", "surge_h", "surge_rest_h", "after_event", "close_support", "source", "confidence",
                          "notes"}) ||
            !Provenance(*b, p) || !RequireString(*b, p, "source", a.source) || !RequireString(*b, p, "confidence", a.confidence) ||
            !RequireString(*b, p, "kind", kind) || !OptionalString(*b, p, "crisis", crisis) ||
            !Num(*b, p, "cover_at_most", a.cover_at_most, 0.0, 1.0) ||
            !Num(*b, p, "mobile_destroyed_at_least", a.mobile_destroyed_at_least, 0.0, 1.0) ||
            !Num(*b, p, "loss_line", a.loss_line, 0.0, 1.0) || !Int(*b, p, "loss_days", a.loss_days, 1, 3) ||
            !Num(*b, p, "max_depth_km", depth_km, 0.0, 200.0) || !Num(*b, p, "min_reward", a.min_reward, 0.0, 1000.0) ||
            !Num(*b, p, "surge_rest_h", a.surge_rest_h, 0.0, 720.0) || !OptionalString(*b, p, "after_event", a.after_event) ||
            !HourPair(*b, p, "delay_h", a.delay_lo_h, a.delay_hi_h) || !HourPair(*b, p, "crisis_h", a.crisis_lo_h, a.crisis_hi_h) ||
            !HourPair(*b, p, "surge_h", a.surge_lo_h, a.surge_hi_h)) {
            return false;
        }
        a.max_depth_m = depth_km * 1000.0;
        if (kind == "advance") {
            a.kind = AirFrontKind::Advance;
        } else if (kind == "surge") {
            a.kind = AirFrontKind::Surge;
        } else if (kind == "border") {
            a.kind = AirFrontKind::Border;
        } else {
            return Fail(Join(p, "kind"), "advance, surge or border");
        }
        if (crisis == "none") {
            a.crisis = AirFrontCrisis::None;
        } else if (crisis == "advance") {
            a.crisis = AirFrontCrisis::Advance;
        } else if (crisis == "helicopters") {
            a.crisis = AirFrontCrisis::Helicopters;
        } else {
            return Fail(Join(p, "crisis"), "none, advance or helicopters");
        }
        if (a.kind != AirFrontKind::Surge && (b->Find("surge_h") != nullptr || b->Find("surge_rest_h") != nullptr)) {
            return Fail(Join(p, "surge_h"), "only a surge's");
        }
        if (a.kind == AirFrontKind::Border) {
            if (a.after_event.empty()) return Fail(Join(p, "after_event"), "a border's air front moves only after a political event: name it");
            bool found = false;
            for (const PoliticalEventDef& e : out.politics.events) found = found || e.id == a.after_event;
            if (!found) return Fail(Join(p, "after_event"), "no political event '" + a.after_event + "' in its politics");
        } else if (!a.after_event.empty()) {
            return Fail(Join(p, "after_event"), "only a border's");
        }
        // F7.2: the close support its own offensive needs (optional; read at air_front.mode 2 only): {"worth", "source",
        // "confidence", "notes"}, the worth a step is given for each axis of its own advancing in the sector.
        if (const json::Value* cs = b->Find("close_support")) {
            const std::string q = Join(p, "close_support");
            if (!cs->Is(json::Type::Object)) return Fail(q, "expected an object");
            if (cs->Find("worth") == nullptr) return Fail(Join(q, "worth"), "required");
            if (!Keys(*cs, q, {"worth", "source", "confidence", "notes"}) || !Provenance(*cs, q) ||
                !RequireString(*cs, q, "source", a.support_source) || !RequireString(*cs, q, "confidence", a.support_confidence) ||
                !Num(*cs, q, "worth", a.support_worth, 0.0, 1000.0)) {
                return false;
            }
        }
        a.present = true;
        return true;
    }
    // A pair of hours [lo, hi], 0 <= lo <= hi <= 720 (absent: left as it is).
    bool HourPair(const json::Value& obj, const std::string& path, const char* key, double& lo, double& hi) {
        const json::Value* v = obj.Find(key);
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array) || v->items.size() != 2 || !v->items[0].Is(json::Type::Number) || !v->items[1].Is(json::Type::Number) ||
            v->items[0].number < 0.0 || v->items[0].number > v->items[1].number || v->items[1].number > 720.0) {
            return Fail(Join(path, key), "[lo, hi] hours, 0 <= lo <= hi <= 720");
        }
        lo = v->items[0].number;
        hi = v->items[1].number;
        return true;
    }

    // The "hot_phase" block (roadmap B11, 10_FACTIONS.md §7.5): required. It holds the values the earlier blocks parked
    // (the opportunity tendency, the free hunt, the alert pools, the radio discipline), written back where their readers
    // look; and its gates summarise the c2 block's authority table, so the two must agree (§7.3).
    bool LoadHotPhaseBlock(const json::Value& root, FactionDef& out) {
        const json::Value* h = root.Find("hot_phase");
        if (h == nullptr) return Fail("hot_phase", "required (10_FACTIONS.md section 7.5)");
        std::string why;
        if (!LoadHotPhase(*h, "hot_phase", out.hot, &why)) {
            const std::size_t colon = why.find(": ");
            return colon == std::string::npos ? Fail("hot_phase", why) : Fail(why.substr(0, colon), why.substr(colon + 2));
        }
        const HotPhaseDef& hp = out.hot;
        out.opportunity.tendency = hp.Value(HotParam::Opportunity).value;
        out.radio.discipline = hp.Value(HotParam::RadioDiscipline).value;
        out.radio.discipline_gci_fighters = hp.Value(HotParam::RadioDiscipline).For(FlightRole::Escort, true);
        out.c2.alert = hp.alert;
        out.c2.free_hunt = C2FreeHuntDef();
        if (hp.authority.set && hp.authority.free_hunt_from_phase >= 0) {
            out.c2.free_hunt.from_phase = hp.authority.free_hunt_from_phase;
            out.c2.free_hunt.depth_km = hp.authority.free_hunt_depth_km;
            out.c2.free_hunt.source = hp.authority.source;
            out.c2.free_hunt.confidence = hp.authority.confidence;
        }
        return HotPhaseAgrees(out);
    }
    // §7.3: the gates and the c2 block's authority table say the same. The posts that may retask an airborne flight
    // (divert it or designate its target) are hot_phase.authority.retask_by, the missions they may do it to its
    // retask_kinds; a faction whose posts may only recall is recall_only; a hunter's leave in the free hunt's zone, or an
    // armed reconnaissance's, needs a free hunt, and the doctrine has the phase it opens in.
    bool HotPhaseAgrees(const FactionDef& f) {
        const HotAuthorityDef& a = f.hot.authority;
        const std::string p = "hot_phase.authority";
        std::vector<std::string> by, kinds;
        bool recall = false;
        for (const C2AuthorityDef& l : f.c2.authority) {
            if (l.act == "recall") recall = true;
            if (l.act != "divert_airborne" && l.act != "designate") continue;
            if (std::find(by.begin(), by.end(), l.post) == by.end()) by.push_back(l.post);
            for (const std::string& m : l.missions) {
                if (std::find(kinds.begin(), kinds.end(), m) == kinds.end()) kinds.push_back(m);
            }
        }
        auto same = [](std::vector<std::string> x, std::vector<std::string> y) {
            std::sort(x.begin(), x.end());
            std::sort(y.begin(), y.end());
            return x == y;
        };
        if (!same(by, a.retask_by)) return Fail(Join(p, "retask_by"), "must name the post kinds the c2 block lets divert or designate");
        if (!same(kinds, a.retask_kinds)) return Fail(Join(p, "retask_kinds"), "must name the missions the c2 block's diverts and designations cover");
        if (a.recall_only != (recall && by.empty())) return Fail(Join(p, "recall_only"), "true exactly when the c2 block's posts may recall and nothing more");
        const bool needs_hunt = f.c2.hunter_leave == "free_hunt_zone" || f.opportunity.armed_recce == "free_hunt_zone";
        if (needs_hunt && a.free_hunt_from_phase < 0) return Fail(Join(p, "free_hunt_from_phase"), "the c2 block or the opportunity rules use a free hunt zone");
        if (a.free_hunt_from_phase >= static_cast<int>(f.doctrine.phases.size())) return Fail(Join(p, "free_hunt_from_phase"), "past the doctrine's last phase");
        if (!by.empty() && !f.hot.retask_air.delay_s.Set()) return Fail("hot_phase.retask_air", "the c2 block retasks in the air: give its delay_s");
        if (!f.hot.alert.empty() && !f.c2.present) return Fail("hot_phase.alert", "alert pools need the c2 block's posts");
        return true;
    }

    // The "radio" block (roadmap B9, docs/air_battle/09 section 3.1): the faction's air radio and how it keeps discipline.
    bool LoadRadioBlock(const json::Value& root, FactionDef& out) {
        const json::Value* r = root.Find("radio");
        if (r == nullptr) return true;
        const std::string p = "radio";
        if (!r->Is(json::Type::Object)) return Fail(p, "expected an object");
        FactionRadio& b = out.radio;
        if (!Keys(*r, p, {"air_radio", "ground_radio", "band_mhz", "modulation", "language", "callsign_rotation_h", "opsec", "have_quick_share",
                          "secure_voice_share", "gci_channels_per_post", "demonstration", "teaball", "source", "confidence", "notes"}) ||
            !Provenance(*r, p) || !RequireString(*r, p, "source", b.source) || !RequireString(*r, p, "confidence", b.confidence) ||
            !RequireString(*r, p, "air_radio", b.air_radio) || !OptionalString(*r, p, "ground_radio", b.ground_radio) ||
            !OptionalString(*r, p, "modulation", b.modulation) || !RequireString(*r, p, "language", b.language) ||
            !Num(*r, p, "band_mhz", b.band_mhz, 3.0, 1000.0) || !Num(*r, p, "callsign_rotation_h", b.callsign_rotation_h, 0.0, 720.0) ||
            !Num(*r, p, "opsec", b.opsec, 0.0, 1.0) || !Num(*r, p, "have_quick_share", b.have_quick_share, 0.0, 1.0) ||
            !Num(*r, p, "secure_voice_share", b.secure_voice_share, 0.0, 1.0) || !Num(*r, p, "gci_channels_per_post", b.gci_channels_per_post, 0.0, 20.0) ||
            !Num(*r, p, "demonstration", b.demonstration, 0.0, 1.0)) {
            return false;
        }
        // Teaball's relay (roadmap S6): its own source; off unless "on".
        if (const json::Value* t = r->Find("teaball")) {
            const std::string tp = Join(p, "teaball");
            FactionRadio::Teaball& tb = b.teaball;
            if (!t->Is(json::Type::Object)) return Fail(tp, "expected an object");
            if (!Keys(*t, tp, {"on", "delay_s", "fail", "error_m", "source", "confidence", "notes"}) || !Provenance(*t, tp) ||
                !RequireString(*t, tp, "source", tb.source) || !RequireString(*t, tp, "confidence", tb.confidence) || !OptionalBool(*t, tp, "on", tb.on) ||
                !Num(*t, tp, "delay_s", tb.delay_s, 0.0, 3600.0) || !Num(*t, tp, "fail", tb.fail, 0.0, 1.0) || !Num(*t, tp, "error_m", tb.error_m, 0.0, 50000.0)) {
                return false;
            }
        }
        b.present = true;
        return true;
    }
    // The "c2" block (roadmap B5, docs/air_battle/05_C2_AND_RETASKING.md §4.9, air_war/c2_def.hpp): strict keys, every
    // post, authority line, hop and alert pool with its source and confidence.
    bool Band(const json::Value& obj, const std::string& path, const char* key, C2Band& out, double lo, double hi) {
        const json::Value* v = obj.Find(key);
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array) || v->items.size() != 2 || !v->items[0].Is(json::Type::Number) || !v->items[1].Is(json::Type::Number)) {
            return Fail(Join(path, key), "expected [lo, hi]");
        }
        out.lo = v->items[0].number;
        out.hi = v->items[1].number;
        if (out.lo < lo || out.hi > hi || out.lo > out.hi) return Fail(Join(path, key), "lo <= hi, within " + Fmt(lo) + " .. " + Fmt(hi));
        return true;
    }
    static bool OneOf(const std::string& s, const std::vector<std::string>& list) {
        return std::find(list.begin(), list.end(), s) != list.end();
    }
    static bool C2Mission(const std::string& m) {
        MissionKind k;
        // "fighters", or (a vector line, roadmap S3) a fighter's role in the air fight.
        return m == "any" || m == "bai" || m == "fighters" || m == "escort" || m == "sweep" || m == "cap" || m == "intercept" || ParseMissionKind(m, k);
    }
    bool LoadC2Block(const json::Value& root, FactionDef& out) {
        const json::Value* c = root.Find("c2");
        if (c == nullptr) return true;
        const std::string p = "c2";
        if (!c->Is(json::Type::Object)) return Fail(p, "expected an object");
        FactionC2& b = out.c2;
        if (!Keys(*c, p, {"posts", "authority", "timing", "report_missions", "hunter_leave", "silence_consent_s",
                          "max_report_age_h", "nomination_h", "debrief_s", "post_loss", "clearance", "source", "confidence", "notes"}) ||
            !Provenance(*c, p) || !RequireString(*c, p, "source", b.source) || !RequireString(*c, p, "confidence", b.confidence) ||
            !OptionalString(*c, p, "notes", b.notes) || !StringList(*c, p, "report_missions", b.report_missions) ||
            !OptionalString(*c, p, "hunter_leave", b.hunter_leave) || !Num(*c, p, "silence_consent_s", b.silence_consent_s, 0.0, 3600.0) ||
            !Num(*c, p, "max_report_age_h", b.max_report_age_h, 0.0, 240.0) || !Num(*c, p, "nomination_h", b.nomination_h, 0.0, 240.0) ||
            !Band(*c, p, "debrief_s", b.debrief_s, 0.0, 86400.0)) {
            return false;
        }
        if (!OneOf(b.hunter_leave, {"any", "free_hunt_zone", "none"})) return Fail(Join(p, "hunter_leave"), "any, free_hunt_zone or none");
        for (std::size_t i = 0; i < b.report_missions.size(); ++i) {
            if (!C2Mission(b.report_missions[i])) return Fail(Index(Join(p, "report_missions"), i), "not a mission");
        }
        if (const json::Value* posts = OptionalArray(*c, p, "posts")) {
            for (std::size_t i = 0; i < posts->items.size(); ++i) {
                const json::Value& v = posts->items[i];
                const std::string pp = Index(Join(p, "posts"), i);
                C2PostDef d;
                if (!Keys(v, pp, {"id", "name", "kind", "at", "back_km", "reach_km", "sight_km", "net", "from_year", "source", "confidence", "notes"}) ||
                    !Provenance(v, pp) || !RequireString(v, pp, "source", d.source) || !RequireString(v, pp, "confidence", d.confidence) ||
                    !RequireString(v, pp, "id", d.id) || !OptionalString(v, pp, "name", d.name) || !RequireString(v, pp, "kind", d.kind) ||
                    !OptionalString(v, pp, "at", d.at) || !Num(v, pp, "back_km", d.back_km, 0.0, 1000.0) ||
                    !Num(v, pp, "reach_km", d.reach_km, 0.0, 2000.0) || !Num(v, pp, "sight_km", d.sight_km, 0.0, 100.0) ||
                    !OptionalString(v, pp, "net", d.net) || !Int(v, pp, "from_year", d.from_year, 0, 2100) || !OptionalString(v, pp, "notes", d.notes)) {
                    return false;
                }
                if (!OneOf(d.kind, C2PostKinds())) return Fail(Join(pp, "kind"), "not a post kind");
                if (!OneOf(d.at, {"bases", "entries", "line", "line_points"})) return Fail(Join(pp, "at"), "bases, entries, line or line_points");
                if (b.Post(d.id) != nullptr) return Fail(Join(pp, "id"), "duplicate post '" + d.id + "'");
                b.posts.push_back(d);
            }
        }
        if (const json::Value* auth = OptionalArray(*c, p, "authority")) {
            for (std::size_t i = 0; i < auth->items.size(); ++i) {
                const json::Value& v = auth->items[i];
                const std::string ap = Index(Join(p, "authority"), i);
                C2AuthorityDef a;
                if (!Keys(v, ap, {"post", "act", "missions", "where", "needs", "chance", "from_year", "source", "confidence", "notes"}) ||
                    !Provenance(v, ap) || !RequireString(v, ap, "source", a.source) || !RequireString(v, ap, "confidence", a.confidence) ||
                    !RequireString(v, ap, "post", a.post) || !RequireString(v, ap, "act", a.act) || !StringList(v, ap, "missions", a.missions) ||
                    !OptionalString(v, ap, "where", a.where) || !OptionalString(v, ap, "needs", a.needs) ||
                    !Num(v, ap, "chance", a.chance, 0.0, 1.0) || !Int(v, ap, "from_year", a.from_year, 0, 2100) ||
                    !OptionalString(v, ap, "notes", a.notes)) {
                    return false;
                }
                if (!OneOf(a.post, C2PostKinds())) return Fail(Join(ap, "post"), "not a post kind");
                if (!OneOf(a.act, C2Acts())) return Fail(Join(ap, "act"), "not an act");
                if (!OneOf(a.where, C2Wheres())) return Fail(Join(ap, "where"), "not a where");
                if (!a.needs.empty() && a.needs != "army") return Fail(Join(ap, "needs"), "\"army\" or nothing");
                if (a.missions.empty()) return Fail(Join(ap, "missions"), "required, a list of missions or [\"any\"]");
                for (std::size_t m = 0; m < a.missions.size(); ++m) {
                    if (!C2Mission(a.missions[m])) return Fail(Index(Join(ap, "missions"), m), "not a mission");
                }
                b.authority.push_back(a);
            }
        }
        if (const json::Value* t = c->Find("timing")) {
            const std::string tp = Join(p, "timing");
            if (!t->Is(json::Type::Object)) return Fail(tp, "expected an object of hops");
            for (std::size_t k = 0; k < t->keys.size() && k < t->items.size(); ++k) {
                const std::string hp = Join(tp, t->keys[k]);
                if (!OneOf(t->keys[k], C2Hops())) return Fail(hp, "not a hop (report, request, army, order, scramble)");
                const json::Value& v = t->items[k];
                C2HopDef h;
                if (!Keys(v, hp, {"relay_s", "decide_s", "encode_s", "source", "confidence", "notes"}) || !Provenance(v, hp) ||
                    !RequireString(v, hp, "source", h.source) || !RequireString(v, hp, "confidence", h.confidence) ||
                    !Band(v, hp, "relay_s", h.relay_s, 0.0, 86400.0) || !Band(v, hp, "decide_s", h.decide_s, 0.0, 86400.0) ||
                    !Band(v, hp, "encode_s", h.encode_s, 0.0, 86400.0) || !OptionalString(v, hp, "notes", h.notes)) {
                    return false;
                }
                b.timing[t->keys[k]] = h;
            }
        }
        if (const json::Value* pl = c->Find("post_loss")) {  // a post destroyed (roadmap S2)
            const std::string lp = Join(p, "post_loss");
            C2PostLossDef& l = b.post_loss;
            if (!Keys(*pl, lp, {"takeover", "takeover_s", "reconstitute_h", "source", "confidence", "notes"}) || !Provenance(*pl, lp) ||
                !RequireString(*pl, lp, "source", l.source) || !RequireString(*pl, lp, "confidence", l.confidence) ||
                !OptionalString(*pl, lp, "takeover", l.takeover) || !Band(*pl, lp, "takeover_s", l.takeover_s, 0.0, 86400.0) ||
                !OptionalString(*pl, lp, "notes", l.notes)) {
                return false;
            }
            if (!OneOf(l.takeover, {"alternate", "none"})) return Fail(Join(lp, "takeover"), "alternate or none");
            if (const json::Value* rh = pl->Find("reconstitute_h")) {
                const std::string rp = Join(lp, "reconstitute_h");
                if (!rh->Is(json::Type::Object)) return Fail(rp, "expected an object of post kinds");
                for (std::size_t k = 0; k < rh->keys.size() && k < rh->items.size(); ++k) {
                    if (!OneOf(rh->keys[k], C2PostKinds())) return Fail(Join(rp, rh->keys[k]), "not a post kind");
                    C2Band band;
                    if (!Band(*rh, rp, rh->keys[k].c_str(), band, 0.0, 2000.0)) return false;
                    l.reconstitute_h[rh->keys[k]] = band;
                }
            }
            l.set = true;
        }
        if (const json::Value* cl = c->Find("clearance")) {  // a strike's clearance on a jammed net (roadmap S2)
            const std::string cp = Join(p, "clearance");
            C2ClearanceDef& k = b.clearance;
            if (!Keys(*cl, cp, {"missions", "on_jammed", "hold_s", "source", "confidence", "notes"}) || !Provenance(*cl, cp) ||
                !RequireString(*cl, cp, "source", k.source) || !RequireString(*cl, cp, "confidence", k.confidence) ||
                !StringList(*cl, cp, "missions", k.missions) || !OptionalString(*cl, cp, "on_jammed", k.on_jammed) ||
                !Band(*cl, cp, "hold_s", k.hold_s, 0.0, 7200.0) || !OptionalString(*cl, cp, "notes", k.notes)) {
                return false;
            }
            if (!OneOf(k.on_jammed, {"attack", "abort", "hold_then_abort"})) return Fail(Join(cp, "on_jammed"), "attack, abort or hold_then_abort");
            if (k.missions.empty()) return Fail(Join(cp, "missions"), "required, a list of missions");
            for (std::size_t m = 0; m < k.missions.size(); ++m) {
                if (!C2Mission(k.missions[m])) return Fail(Index(Join(cp, "missions"), m), "not a mission");
            }
            if (k.on_jammed == "hold_then_abort" && !k.hold_s.Set()) return Fail(Join(cp, "hold_s"), "required for hold_then_abort");
            k.set = true;
        }
        if (!message_.empty()) return false;  // a list that is not a list
        b.present = true;
        return true;
    }
    // The "flights" block (roadmap B1): per type class and phase, the slots [right_m, back_m, up_m] from the leader (his
    // own [0, 0, 0] first), each phase with its source and confidence. Strict keys; 1985 formations only.
    bool LoadFormations(const json::Value& root, FactionDef& out) {
        const json::Value* fl = root.Find("flights");
        if (fl == nullptr) return true;
        if (!fl->Is(json::Type::Object)) return Fail("flights", "expected an object of type classes");
        std::vector<std::string> keys = FormationClasses();
        for (const char* k : {"source", "confidence", "notes"}) keys.push_back(k);
        if (!KeysOf(*fl, "flights", keys)) return false;
        for (std::size_t c = 0; c < fl->keys.size() && c < fl->items.size(); ++c) {
            const std::string& cls = fl->keys[c];
            if (cls == "source" || cls == "confidence" || cls == "notes") continue;
            const json::Value& cv = fl->items[c];
            const std::string cp = Join("flights", cls);
            if (!cv.Is(json::Type::Object)) return Fail(cp, "expected an object of phases");
            std::vector<std::string> pk = FormationPhases();
            pk.push_back("notes");
            if (!KeysOf(cv, cp, pk)) return false;
            for (std::size_t ph = 0; ph < cv.keys.size() && ph < cv.items.size(); ++ph) {
                if (cv.keys[ph] == "notes") continue;
                const json::Value& v = cv.items[ph];
                const std::string p = Join(cp, cv.keys[ph]);
                FormationDef fd;
                if (!Keys(v, p, {"slots", "source", "confidence", "notes"}) || !Provenance(v, p) ||
                    !RequireString(v, p, "source", fd.source) || !RequireString(v, p, "confidence", fd.confidence)) {
                    return false;
                }
                const json::Value* slots = OptionalArray(v, p, "slots");
                if (slots == nullptr || slots->items.empty()) return message_.empty() ? Fail(Join(p, "slots"), "required, the leader's [0, 0, 0] first") : false;
                for (std::size_t j = 0; j < slots->items.size(); ++j) {
                    const json::Value& s = slots->items[j];
                    if (!s.Is(json::Type::Array) || s.items.size() != 3 || !s.items[0].Is(json::Type::Number) ||
                        !s.items[1].Is(json::Type::Number) || !s.items[2].Is(json::Type::Number)) {
                        return Fail(Index(Join(p, "slots"), j), "expected [right_m, back_m, up_m]");
                    }
                    const Vec3 o{s.items[0].number, s.items[1].number, s.items[2].number};
                    if (std::fabs(o.x) > 20000.0 || std::fabs(o.y) > 20000.0 || std::fabs(o.z) > 3000.0) {
                        return Fail(Index(Join(p, "slots"), j), "within 20 km sideways and back, 3 km up or down");
                    }
                    if (j == 0 && (o.x != 0.0 || o.y != 0.0 || o.z != 0.0)) return Fail(Index(Join(p, "slots"), j), "the leader's own place, [0, 0, 0]");
                    fd.slots.push_back(o);
                }
                out.formations[cls][cv.keys[ph]] = std::move(fd);
            }
        }
        return true;
    }
    bool KeysOf(const json::Value& obj, const std::string& path, const std::vector<std::string>& allowed) {
        for (const std::string& k : obj.keys) {
            if (std::find(allowed.begin(), allowed.end(), k) == allowed.end()) return Fail(Join(path, k), "unknown key");
        }
        return true;
    }

    bool LoadCommsJamming(const json::Value& root, FactionDef& out) {
        const json::Value* arr = OptionalArray(root, "", "comms_jamming");
        if (arr == nullptr) return message_.empty();
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& j = arr->items[i];
            const std::string p = Index("comms_jamming", i);
            CommsJammerDef c;
            std::vector<std::string> with;
            std::string mode;
            if (!Keys(j, p, {"id", "name", "airborne", "in_service_year", "power_w", "band_mhz", "mode", "follow_s", "behind_km",
                             "range_km", "with", "source", "confidence", "notes"}) ||
                !RequireString(j, p, "id", c.id) || !RequireString(j, p, "name", c.name) || !OptionalBool(j, p, "airborne", c.airborne) ||
                !Int(j, p, "in_service_year", c.in_service_year, 0, 2050) || !Num(j, p, "power_w", c.power_w, 0.0, 100000.0) ||
                !RequireString(j, p, "mode", mode) || !Num(j, p, "follow_s", c.follow_s, -1.0, 86400.0) ||
                !Num(j, p, "behind_km", c.behind_km, 0.0, 200.0) || !Num(j, p, "range_km", c.range_km, 0.1, 500.0) ||
                !StringList(j, p, "with", with) || !Provenance(j, p)) {
                return false;
            }
            const json::Value* band = OptionalArray(j, p, "band_mhz");
            if (band == nullptr || band->items.size() != 2 || !band->items[0].Is(json::Type::Number) || !band->items[1].Is(json::Type::Number) ||
                band->items[0].number >= band->items[1].number) {
                return message_.empty() ? Fail(Join(p, "band_mhz"), "required, [low, high] in MHz") : false;
            }
            c.band_lo_mhz = band->items[0].number;
            c.band_hi_mhz = band->items[1].number;
            if (mode != "spot" && mode != "barrage") return Fail(Join(p, "mode"), "spot or barrage");
            c.barrage = mode == "barrage";
            for (std::size_t k = 0; k < with.size(); ++k) {
                MissionKind m;
                if (!ParseMissionKind(with[k], m)) return Fail(Index(Join(p, "with"), k), "not a mission kind");
                c.with.push_back(m);
            }
            out.comms_jamming.push_back(std::move(c));
        }
        return true;
    }

    bool LoadAircraft(const json::Value& root, FactionDef& out) {
        const json::Value* arr = OptionalArray(root, "", "aircraft");
        if (arr == nullptr || arr->items.empty()) return message_.empty() ? Fail("aircraft", "required, a non-empty list") : false;
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& a = arr->items[i];
            const std::string p = Index("aircraft", i);
            AircraftType t;
            std::vector<std::string> roles;
            if (!Keys(a, p, {"id", "name", "roles", "class", "helicopter", "drone", "rcs_m2", "cruise_mps", "attack_mps",
                             "low_agl_m", "medium_alt_m", "max_turn_deg_s", "night", "all_weather", "rwr_em", "rwr_by_year", "seats",
                             "self_jammer_em", "standoff_jammer_em", "arms", "arm_range_km", "arm_memory", "arm_em", "arm_seeker_fits", "arm_alternates", "arm_em_by_year", "arm_transition_year", "strike_power",
                             "recce_quality", "evasion", "in_service_year", "missile", "launch", "range_km",
                             "hit_chance", "stock", "resupply_per_day", "loads", "designator", "computing", "radius_km", "flight",
                             "low_level", "opportunity", "source", "confidence", "notes"}) ||
                !RequireString(a, p, "id", t.id) || !RequireString(a, p, "name", t.name) ||
                !StringList(a, p, "roles", roles) || !OptionalString(a, p, "class", t.target_class) ||
                !OptionalBool(a, p, "helicopter", t.helicopter) || !OptionalBool(a, p, "drone", t.drone) ||
                !Num(a, p, "rcs_m2", t.rcs_m2, 0.001, 1000.0) || !Num(a, p, "cruise_mps", t.cruise_mps, 10.0, 1000.0) ||
                !Num(a, p, "attack_mps", t.attack_mps, 10.0, 1000.0) || !Num(a, p, "low_agl_m", t.low_agl_m, 2.0, 1000.0) ||
                !Num(a, p, "medium_alt_m", t.medium_alt_m, 100.0, 20000.0) ||
                !Num(a, p, "max_turn_deg_s", t.max_turn_deg_s, 0.5, 40.0) || !OptionalBool(a, p, "night", t.night) ||
                !OptionalBool(a, p, "all_weather", t.all_weather) || !OptionalString(a, p, "rwr_em", t.rwr_em) ||
                !OptionalString(a, p, "self_jammer_em", t.self_jammer_em) ||
                !OptionalString(a, p, "standoff_jammer_em", t.standoff_jammer_em) || !Int(a, p, "arms", t.arms, 0, 8) ||
                !OptionalBool(a, p, "arm_memory", t.arm_memory) || !OptionalString(a, p, "arm_em", t.arm_em) ||
                !StringList(a, p, "arm_seeker_fits", t.arm_seeker_fits) ||
                !StringList(a, p, "arm_alternates", t.arm_alternates) ||
                !Num(a, p, "strike_power", t.strike_power, 0.0, 2.0) ||
                !Num(a, p, "recce_quality", t.recce_quality, 0.0, 1.0) ||
                !Num(a, p, "evasion", t.evasion, 0.0, 1.0) || !Int(a, p, "in_service_year", t.in_service_year, 0, 2050) ||
                !OptionalBool(a, p, "missile", t.missile) || !OptionalString(a, p, "launch", t.launch) ||
                !Num(a, p, "hit_chance", t.hit_chance, 0.0, 1.0) || !Int(a, p, "stock", t.stock, 0, 100000) ||
                !Num(a, p, "resupply_per_day", t.resupply_per_day, 0.0, 1000.0) || !Provenance(a, p) ||
                !OptionalString(a, p, "source", t.source) || !OptionalString(a, p, "confidence", t.confidence) ||
                !OptionalString(a, p, "notes", t.notes)) {
                return false;
            }
            double arm_km = 0.0, range_km = 0.0, radius_km = 0.0;
            if (!Num(a, p, "arm_range_km", arm_km, 0.0, 300.0) || !Num(a, p, "range_km", range_km, 0.0, 5000.0) ||
                !Num(a, p, "radius_km", radius_km, 0.0, 5000.0) || !Num(a, p, "computing", t.computing, 0.0, 1.0) ||
                !OptionalString(a, p, "designator", t.designator) || !Loads(a, p, t.loads) || !ArmsByYear(a, p, t.arm_em_by_year) ||
                !Int(a, p, "arm_transition_year", t.arm_transition_year, 1950, 2050) || !ReceiversByYear(a, p, t.rwr_by_year) || !Int(a, p, "seats", t.seats, 1, 2) ||
                !Flight(a, p, t) || !LowLevel(a, p, t) || !OpportunityOf(a, p, t)) {
                return false;
            }
            t.arm_range_m = arm_km * 1000.0;
            t.range_m = range_km * 1000.0;
            t.radius_m = radius_km * 1000.0;
            if (!t.designator.empty() && t.designator != "laser") return Fail(Join(p, "designator"), "\"laser\" or none");
            if (t.missile && (t.range_m <= 0.0 || roles.size() != 1 || roles[0] != "missile")) {
                return Fail(p, "a missile flies the role \"missile\" alone and needs its range_km");
            }
            if (!t.missile && std::find(roles.begin(), roles.end(), "missile") != roles.end()) return Fail(Join(p, "roles"), "only a missile flies \"missile\"");
            if (t.launch != "air" && t.launch != "sea") return Fail(Join(p, "launch"), "air (from its carrier at the border) or sea (the front's missile_launch)");
            if (t.arms > 0 && t.arm_em.empty()) t.arm_em = t.arm_memory ? "agm88a_class_harm" : "agm45_class_shrike";
            if (roles.empty()) return Fail(Join(p, "roles"), "at least one role");
            for (const std::string& r : roles) {
                FlightRole fr;
                if (!ParseFlightRole(r, fr)) return Fail(Join(p, "roles"), "unknown role '" + r + "'");
                t.roles.push_back(fr);
            }
            if (t.target_class != "default" && t.target_class != "drone" && t.target_class != "helicopter" &&
                t.target_class != "fighter" && t.target_class != "bomber" && t.target_class != "cruise_missile") {
                return Fail(Join(p, "class"), "a class of the gameplay tuning: default, drone, helicopter, fighter, bomber, cruise_missile");
            }
            if (t.arms > 0 && t.arm_range_m <= 0.0) return Fail(Join(p, "arm_range_km"), "an ARM carrier needs its range");
            if (t.arm_transition_year && (t.arm_em_by_year.size()<2 ||
                t.arm_transition_year<=t.arm_em_by_year[t.arm_em_by_year.size()-2].second ||
                t.arm_transition_year>=t.arm_em_by_year.back().second))
                return Fail(Join(p,"arm_transition_year"),"must be between the final two general issue years");
            if (a.Find("arm_alternates") && (t.arms<2 || t.arm_alternates.empty() || t.arm_em_by_year.empty()))
                return Fail(Join(p,"arm_alternates"),"requires a dated, multi-store ARM carrier");
            if (a.Find("arm_seeker_fits")) {
                if (t.arms <= 0 || !t.arm_em_by_year.empty() || t.arm_seeker_fits.empty())
                    return Fail(Join(p,"arm_seeker_fits"),"expected choices for one fixed ARM family");
                std::set<std::string> distinct;
                for (const auto& fit : t.arm_seeker_fits)
                    if (fit.empty() || !distinct.insert(fit).second)
                        return Fail(Join(p,"arm_seeker_fits"),"empty or duplicate seeker id");
            }
            if (!t.arm_em_by_year.empty() && t.arms <= 0) return Fail(Join(p, "arm_em_by_year"), "only an ARM carrier (arms > 0)");
            if (out.Aircraft(t.id) != nullptr) return Fail(p, "duplicate aircraft id '" + t.id + "'");
            out.aircraft.push_back(std::move(t));
        }
        return true;
    }

    // "low_level": the type's height and speed low over enemy ground (docs/air_battle/01_ROUTES.md §2), with their own
    // source and confidence.
    bool LowLevel(const json::Value& a, const std::string& p, AircraftType& t) {
        const json::Value* f = a.Find("low_level");
        if (f == nullptr) return true;
        const std::string fp = Join(p, "low_level");
        if (!f->Is(json::Type::Object)) return Fail(fp, "an object");
        if (!Keys(*f, fp, {"agl_m", "night_agl_m", "mps", "source", "confidence", "notes"}) || !Num(*f, fp, "agl_m", t.low_level_agl_m, 2.0, 1000.0) ||
            !Num(*f, fp, "night_agl_m", t.low_agl_night_m, 2.0, 1000.0) || !Num(*f, fp, "mps", t.low_mps, 10.0, 1000.0) ||
            !Provenance(*f, fp) || !OptionalString(*f, fp, "source", t.low_level_source) ||
            !OptionalString(*f, fp, "confidence", t.low_level_confidence)) {
            return false;
        }
        return true;
    }

    // "opportunity": how easily its crews act on a target of opportunity and the fuel share they turn home at (roadmap B6,
    // docs/air_battle/06_OPPORTUNITY.md §4), with their own source and confidence.
    bool OpportunityOf(const json::Value& a, const std::string& p, AircraftType& t) {
        const json::Value* f = a.Find("opportunity");
        if (f == nullptr) return true;
        const std::string fp = Join(p, "opportunity");
        if (!f->Is(json::Type::Object)) return Fail(fp, "an object");
        if (!Keys(*f, fp, {"ease", "bingo_share", "source", "confidence", "notes"}) || !Num(*f, fp, "ease", t.opportunity_ease, 0.0, 1.0) ||
            !Num(*f, fp, "bingo_share", t.bingo_share, 0.0, 0.9) || !Provenance(*f, fp) ||
            !OptionalString(*f, fp, "source", t.opportunity_source) || !OptionalString(*f, fp, "confidence", t.opportunity_confidence)) {
            return false;
        }
        return true;
    }

    // "routing": the faction's rules for its routes (docs/air_battle/01_ROUTES.md §6.7, §9).
    bool Routing(const json::Value& d, const std::string& p, RouteRules& r) {
        const json::Value* v = d.Find("routing");
        if (v == nullptr) return true;
        const std::string rp = Join(p, "routing");
        if (!v->Is(json::Type::Object)) return Fail(rp, "an object");
        r.present = true;
        std::vector<std::string> variants;
        if (!Keys(*v, rp, {"crossing", "cas_free", "gate_window_s", "gate_separation_s", "letdown_m", "max_turn_points", "variants",
                           "w_exp", "w_cont", "w_low", "lines_bonus", "return", "blast_lead_s", "blast_exposure_s", "zone_escapes",
                           "helo_umbrella", "corridor_suppression", "deviation", "deviation_lateral_m", "deviation_tot_slip_s",
                           "navigation", "source", "confidence", "notes"}) ||
            !Provenance(*v, rp) || !RequireString(*v, rp, "crossing", r.crossing) || !OptionalBool(*v, rp, "cas_free", r.cas_free) ||
            !Num(*v, rp, "gate_window_s", r.gate_window_s, 0.0, 3600.0) || !Num(*v, rp, "gate_separation_s", r.gate_separation_s, 0.0, 3600.0) ||
            !Num(*v, rp, "letdown_m", r.letdown_m, 0.0, 300000.0) || !Int(*v, rp, "max_turn_points", r.max_turn_points, 0, 12) ||
            !Num(*v, rp, "w_exp", r.w_exp, 0.0, 1000.0) || !Num(*v, rp, "w_cont", r.w_cont, 0.0, 1000.0) ||
            !Num(*v, rp, "w_low", r.w_low, 0.0, 100.0) || !Num(*v, rp, "lines_bonus", r.lines_bonus, 0.0, 0.9) ||
            !RequireString(*v, rp, "return", r.ret) || !Num(*v, rp, "blast_lead_s", r.blast_lead_s, 0.0, 1800.0) ||
            !Num(*v, rp, "blast_exposure_s", r.blast_exposure_s, -1.0, 100000.0) || !OptionalBool(*v, rp, "zone_escapes", r.zone_escapes) ||
            !OptionalBool(*v, rp, "helo_umbrella", r.helo_umbrella) ||
            !OptionalBool(*v, rp, "corridor_suppression", r.corridor_suppression) || !OptionalString(*v, rp, "deviation", r.deviation) ||
            !Num(*v, rp, "deviation_lateral_m", r.deviation_lateral_m, 0.0, 100000.0) ||
            !Num(*v, rp, "deviation_tot_slip_s", r.deviation_tot_slip_s, 0.0, 3600.0) || !StringList(*v, rp, "variants", variants) ||
            !OptionalString(*v, rp, "source", r.source) || !OptionalString(*v, rp, "confidence", r.confidence) ||
            !OptionalString(*v, rp, "notes", r.notes)) {
            return false;
        }
        // "navigation" (roadmap S7): the drift between fixes as a share of the distance flown since the last.
        if (const json::Value* nv = v->Find("navigation")) {
            const std::string np = Join(rp, "navigation");
            if (!nv->Is(json::Type::Object)) return Fail(np, "an object");
            if (!Keys(*nv, np, {"drift_share", "source", "confidence", "notes"}) || !Provenance(*nv, np) ||
                !Num(*nv, np, "drift_share", r.nav_drift_share, 0.0, 0.2)) {
                return false;
            }
        }
        if (r.crossing != "gate" && r.crossing != "checkpoint_gate" && r.crossing != "entry" && r.crossing != "none") {
            return Fail(Join(rp, "crossing"), "gate, checkpoint_gate, entry or none");
        }
        if (r.ret != "other_gate" && r.ret != "planned_departure" && r.ret != "same_entry") {
            return Fail(Join(rp, "return"), "other_gate, planned_departure or same_entry");
        }
        if (r.deviation != "leader" && r.deviation != "ground_control" && r.deviation != "eye" && r.deviation != "any") {
            return Fail(Join(rp, "deviation"), "leader, ground_control, eye or any");
        }
        if (!variants.empty()) {
            r.variants.clear();
            for (const std::string& s : variants) {
                const int k = s == "covered" ? 0 : (s == "other_flank" ? 1 : (s == "direct" ? 2 : -1));
                if (k < 0) return Fail(Join(rp, "variants"), "covered, other_flank or direct");
                if (std::find(r.variants.begin(), r.variants.end(), k) == r.variants.end()) r.variants.push_back(k);
            }
            std::sort(r.variants.begin(), r.variants.end());
            if (r.variants.front() != 0) return Fail(Join(rp, "variants"), "covered first: the other flank is planned against it");
        }
        return true;
    }

    // "flight": the type's flight limits (roadmap R3, aircraft.hpp), with their own source and confidence.
    bool Flight(const json::Value& a, const std::string& p, AircraftType& t) {
        const json::Value* f = a.Find("flight");
        if (f == nullptr) return true;
        const std::string fp = Join(p, "flight");
        if (!f->Is(json::Type::Object)) return Fail(fp, "an object");
        if (!Keys(*f, fp, {"max_load_g", "sustained_turn_deg_s", "roll_rate_deg_s", "max_mps", "accel_mps2", "climb_mps", "source",
                           "confidence", "notes"}) ||
            !Num(*f, fp, "max_load_g", t.max_load_g, 1.1, 15.0) ||
            !Num(*f, fp, "sustained_turn_deg_s", t.sustained_turn_deg_s, 0.1, 40.0) ||
            !Num(*f, fp, "roll_rate_deg_s", t.roll_rate_deg_s, 1.0, 720.0) || !Num(*f, fp, "max_mps", t.max_mps, 10.0, 1500.0) ||
            !Num(*f, fp, "accel_mps2", t.accel_mps2, 0.1, 50.0) || !Num(*f, fp, "climb_mps", t.climb_mps, 0.5, 400.0) ||
            !Provenance(*f, fp) || !OptionalString(*f, fp, "source", t.flight_source) ||
            !OptionalString(*f, fp, "confidence", t.flight_confidence)) {
            return false;
        }
        if (t.sustained_turn_deg_s > t.max_turn_deg_s) {
            return Fail(Join(fp, "sustained_turn_deg_s"), "above max_turn_deg_s, the instantaneous rate");
        }
        if (t.max_mps > 0.0 && t.max_mps < t.cruise_mps) return Fail(Join(fp, "max_mps"), "below cruise_mps");
        if (t.helicopter && t.accel_mps2 > 0.0) {
            return Fail(Join(fp, "accel_mps2"), "a helicopter flies its told speed (no energy model for it yet)");
        }
        return true;
    }

    // "loads": [[weapon id, count], ...] (the weapons are checked against weapons.json when the data are put together).
    bool Loads(const json::Value& a, const std::string& p, std::vector<std::pair<std::string, int>>& out) {
        const json::Value* v = a.Find("loads");
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array)) return Fail(Join(p, "loads"), "expected [[weapon, count], ...]");
        for (std::size_t i = 0; i < v->items.size(); ++i) {
            const json::Value& e = v->items[i];
            if (!e.Is(json::Type::Array) || e.items.size() != 2 || !e.items[0].Is(json::Type::String) || !e.items[1].Is(json::Type::Number) ||
                e.items[1].number < 1.0 || e.items[1].number > 60.0) {
                return Fail(Index(Join(p, "loads"), i), "[weapon id, count 1..60]");
            }
            out.push_back({e.items[0].string, static_cast<int>(e.items[1].number + 0.5)});
        }
        return true;
    }

    // "rwr_by_year": [[EM receiver id, from year], ...], years rising. The placeholder generic_rwr is refused: a dated war's
    // types name their faction's receiver (03_PERCEPTION.md 3.3).
    bool ReceiversByYear(const json::Value& a, const std::string& p, std::vector<std::pair<std::string, int>>& out) {
        const json::Value* v = a.Find("rwr_by_year");
        if (v != nullptr) {
            if (!v->Is(json::Type::Array)) return Fail(Join(p, "rwr_by_year"), "expected [[EM receiver id, from year], ...]");
            for (std::size_t i = 0; i < v->items.size(); ++i) {
                const json::Value& e = v->items[i];
                if (!e.Is(json::Type::Array) || e.items.size() != 2 || !e.items[0].Is(json::Type::String) || e.items[0].string.empty() ||
                    !e.items[1].Is(json::Type::Number) || e.items[1].number < 1950.0 || e.items[1].number > 2050.0) {
                    return Fail(Index(Join(p, "rwr_by_year"), i), "[EM receiver id, from year 1950..2050]");
                }
                const int year = static_cast<int>(e.items[1].number + 0.5);
                if (!out.empty() && year <= out.back().second) return Fail(Index(Join(p, "rwr_by_year"), i), "years in rising order");
                if (e.items[0].string == "generic_rwr") return Fail(Index(Join(p, "rwr_by_year"), i), "generic_rwr is a placeholder: name the faction's receiver");
                out.push_back({e.items[0].string, year});
            }
        }
        const json::Value* r = a.Find("rwr_em");
        if (r != nullptr && r->Is(json::Type::String) && r->string == "generic_rwr") {
            return Fail(Join(p, "rwr_em"), "generic_rwr is a placeholder: name the faction's receiver (data/em/pact_1985.json, nato_1985.json)");
        }
        return true;
    }

    bool ArmsByYear(const json::Value& a, const std::string& p, std::vector<std::pair<std::string, int>>& out) {
        const json::Value* v = a.Find("arm_em_by_year");
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array)) return Fail(Join(p, "arm_em_by_year"), "expected [[EM ARM id, from year], ...]");
        for (std::size_t i = 0; i < v->items.size(); ++i) {
            const json::Value& e = v->items[i];
            if (!e.Is(json::Type::Array) || e.items.size() != 2 || !e.items[0].Is(json::Type::String) || e.items[0].string.empty() ||
                !e.items[1].Is(json::Type::Number) || e.items[1].number < 1950.0 || e.items[1].number > 2050.0) {
                return Fail(Index(Join(p, "arm_em_by_year"), i), "[EM ARM id, from year 1950..2050]");
            }
            const int year = static_cast<int>(e.items[1].number + 0.5);
            if (!out.empty() && year <= out.back().second) return Fail(Index(Join(p, "arm_em_by_year"), i), "years in rising order");
            out.push_back({e.items[0].string, year});
        }
        return true;
    }

    bool LoadSquadrons(const json::Value& root, FactionDef& out) {
        const json::Value* arr = OptionalArray(root, "", "squadrons");
        if (arr == nullptr || arr->items.empty()) return message_.empty() ? Fail("squadrons", "required, a non-empty list") : false;
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& s = arr->items[i];
            const std::string p = Index("squadrons", i);
            SquadronDef sq;
            if (!Keys(s, p, {"id", "name", "aircraft", "count", "leader", "initial", "full_by_day", "notes"}) || !RequireString(s, p, "id", sq.id) ||
                !RequireString(s, p, "name", sq.name) || !RequireString(s, p, "aircraft", sq.aircraft) ||
                !Int(s, p, "count", sq.count, 1, 200) || !OptionalString(s, p, "leader", sq.leader) ||
                !Num(s, p, "initial", sq.initial, -1.0, 1.0) || !Int(s, p, "full_by_day", sq.full_by_day, -1, 365)) {
                return false;
            }
            if (out.Aircraft(sq.aircraft) == nullptr) return Fail(Join(p, "aircraft"), "no aircraft '" + sq.aircraft + "'");
            if (out.Squadron(sq.id) != nullptr) return Fail(p, "duplicate squadron id '" + sq.id + "'");
            out.squadrons.push_back(std::move(sq));
        }
        return true;
    }

    bool LoadProfiles(const json::Value& obj, const std::string& p, std::vector<Profile>& out) {
        std::vector<std::string> names;
        if (!StringList(obj, p, "profiles", names)) return false;
        for (const std::string& n : names) {
            if (n == "low") out.push_back(Profile::Low);
            else if (n == "medium") out.push_back(Profile::Medium);
            else if (n == "high") out.push_back(Profile::High);
            else return Fail(Join(p, "profiles"), "low, medium or high");
        }
        return true;
    }
    bool LoadDayParts(const json::Value& obj, const std::string& p, std::vector<DayPart>& out) {
        std::vector<std::string> names;
        if (!StringList(obj, p, "day_parts", names)) return false;
        for (const std::string& n : names) {
            DayPart d;
            if (!ParseDayPart(n, d)) return Fail(Join(p, "day_parts"), "night, dawn, day or dusk");
            out.push_back(d);
        }
        return true;
    }

    bool LoadDoctrine(const json::Value& root, FactionDef& out) {
        const json::Value* d = root.Find("doctrine");
        if (d == nullptr) return Fail("doctrine", "required");
        DoctrineDef& doc = out.doctrine;
        const std::string p = "doctrine";
        if (!Keys(*d, p, {"planning_cycle_h", "lead_time_h", "on_call_fraction", "centralisation", "simultaneous_bias",
                          "sortie_rate_per_day", "serviceability", "max_packages_per_cycle", "delivery_risk", "min_effect", "min_value",
                          "phases", "packages", "routing", "source", "confidence", "notes"}) ||
            !Provenance(*d, p) || !Routing(*d, p, doc.routing) || !Num(*d, p, "planning_cycle_h", doc.planning_cycle_h, 1.0, 96.0) ||
            !Num(*d, p, "lead_time_h", doc.lead_time_h, 0.0, 72.0) ||
            !Num(*d, p, "on_call_fraction", doc.on_call_fraction, 0.0, 0.9) ||
            !Num(*d, p, "centralisation", doc.centralisation, 0.0, 1.0) ||
            !Num(*d, p, "simultaneous_bias", doc.simultaneous_bias, 0.0, 1.0) ||
            !Num(*d, p, "sortie_rate_per_day", doc.sortie_rate_per_day, 0.1, 8.0) ||
            !Num(*d, p, "serviceability", doc.serviceability, 0.1, 1.0) ||
            !Num(*d, p, "max_packages_per_cycle", doc.max_packages_per_cycle, 1.0, 100.0) ||
            !Num(*d, p, "delivery_risk", doc.delivery_risk, 0.0, 1.0)) {
            return false;
        }
        if (d->Find("min_effect") != nullptr) {
            doc.has_min_effect = true;
            if (!Num(*d, p, "min_effect", doc.min_effect, 0.0, 1.0)) return false;
        }
        if (d->Find("min_value") != nullptr) {
            doc.has_min_value = true;
            if (!Num(*d, p, "min_value", doc.min_value, -10.0, 10.0)) return false;
        }
        const json::Value* phases = OptionalArray(*d, p, "phases");
        if (phases == nullptr || phases->items.empty()) return message_.empty() ? Fail(Join(p, "phases"), "at least one") : false;
        for (std::size_t i = 0; i < phases->items.size(); ++i) {
            const json::Value& ph = phases->items[i];
            const std::string pp = Index(Join(p, "phases"), i);
            PhaseDef phase;
            if (!Keys(ph, pp, {"id", "name", "apportion", "apportion_mode0", "until_day", "until_iads", "tempo", "air_superiority", "notes"}) ||
                !RequireString(ph, pp, "id", phase.id) || !RequireString(ph, pp, "name", phase.name) ||
                !Int(ph, pp, "until_day", phase.until_day, 0, 1000) || !Num(ph, pp, "until_iads", phase.until_iads, -1.0, 1.0) ||
                !Num(ph, pp, "tempo", phase.tempo, 0.1, 3.0) || !OptionalBool(ph, pp, "air_superiority", phase.air_superiority) ||
                !OptionalString(ph, pp, "notes", phase.notes)) {
                return false;
            }
            const json::Value* ap = ph.Find("apportion");
            if (ap == nullptr || !ap->Is(json::Type::Object)) return Fail(Join(pp, "apportion"), "required: {mission kind: share}");
            double total = 0.0;
            for (std::size_t k = 0; k < ap->keys.size(); ++k) {
                MissionKind mk;
                if (!ParseMissionKind(ap->keys[k], mk)) return Fail(Join(Join(pp, "apportion"), ap->keys[k]), "unknown mission kind");
                if (!ap->items[k].Is(json::Type::Number) || ap->items[k].number < 0.0) {
                    return Fail(Join(Join(pp, "apportion"), ap->keys[k]), "a share >= 0");
                }
                phase.apportion[static_cast<int>(mk)] = ap->items[k].number;
                total += ap->items[k].number;
            }
            if (total <= 0.0) return Fail(Join(pp, "apportion"), "the shares add up to nothing");
            for (double& x : phase.apportion) x /= total;
            if (const json::Value* a0 = ph.Find("apportion_mode0")) {
                const std::string ap0 = Join(pp, "apportion_mode0");
                if (!a0->Is(json::Type::Object)) return Fail(ap0, "{mission kind: share}");
                double t0 = 0.0;
                for (std::size_t k = 0; k < a0->keys.size() && k < a0->items.size(); ++k) {
                    MissionKind mk;
                    if (!ParseMissionKind(a0->keys[k], mk)) return Fail(Join(ap0, a0->keys[k]), "unknown mission kind");
                    if (!a0->items[k].Is(json::Type::Number) || a0->items[k].number < 0.0) return Fail(Join(ap0, a0->keys[k]), "a share >= 0");
                    phase.apportion_mode0[static_cast<int>(mk)] = a0->items[k].number;
                    t0 += a0->items[k].number;
                }
                if (t0 <= 0.0) return Fail(ap0, "the shares add up to nothing");
                for (double& x : phase.apportion_mode0) x /= t0;
                phase.has_apportion_mode0 = true;
            }
            doc.phases.push_back(std::move(phase));
        }
        const json::Value* pk = d->Find("packages");
        if (pk == nullptr || !pk->Is(json::Type::Object)) return Fail(Join(p, "packages"), "required: {mission kind: template}");
        for (std::size_t k = 0; k < pk->keys.size(); ++k) {
            MissionKind mk;
            const std::string tp = Join(Join(p, "packages"), pk->keys[k]);
            if (!ParseMissionKind(pk->keys[k], mk)) return Fail(tp, "unknown mission kind");
            PackageTemplate& t = doc.packages[static_cast<int>(mk)];
            const json::Value& v = pk->items[k];
            if (!Keys(v, tp, {"main_flights", "flight_size", "sead_per_threat", "sead_max", "escort_ratio", "jammers",
                              "escort_jamming", "decoys", "chaff", "recce_lead", "profiles", "day_parts", "aircraft", "medium_below_iads", "notes"}) ||
                !Int(v, tp, "main_flights", t.main_flights, 1, 12) || !Int(v, tp, "flight_size", t.flight_size, 1, 8) ||
                !Num(v, tp, "sead_per_threat", t.sead_per_threat, 0.0, 8.0) || !Int(v, tp, "sead_max", t.sead_max, 0, 16) ||
                !Num(v, tp, "escort_ratio", t.escort_ratio, 0.0, 4.0) || !Int(v, tp, "jammers", t.jammers, 0, 8) ||
                !OptionalBool(v, tp, "escort_jamming", t.escort_jamming) || !Int(v, tp, "decoys", t.decoys, 0, 16) ||
                !OptionalBool(v, tp, "chaff", t.chaff) || !Int(v, tp, "recce_lead", t.recce_lead, 0, 4) ||
                !LoadProfiles(v, tp, t.profiles) || !LoadDayParts(v, tp, t.day_parts) || !StringList(v, tp, "aircraft", t.aircraft) ||
                !Num(v, tp, "medium_below_iads", t.medium_below_iads, -1.0, 1.0) ||
                !OptionalString(v, tp, "notes", t.notes)) {
                return false;
            }
            if (t.profiles.empty()) return Fail(Join(tp, "profiles"), "at least one");
            for (const std::string& ac : t.aircraft) {
                if (out.Aircraft(ac) == nullptr) return Fail(Join(tp, "aircraft"), "no aircraft '" + ac + "'");
            }
            if (t.day_parts.empty()) return Fail(Join(tp, "day_parts"), "at least one");
            t.allowed = true;
        }
        for (const PhaseDef& ph : doc.phases) {
            for (int k = 0; k < kMissionKinds; ++k) {
                if ((ph.apportion[k] > 0.0 || ph.apportion_mode0[k] > 0.0) && !doc.packages[k].allowed) {
                    return Fail(Join(p, "phases"), "phase '" + ph.id + "' apportions " +
                                                       MissionKindName(static_cast<MissionKind>(k)) + " but has no package for it");
                }
            }
        }
        return true;
    }

    bool LoadIntel(const json::Value& root, FactionDef& out) {
        const json::Value* d = root.Find("intelligence");
        if (d == nullptr) return Fail("intelligence", "required");
        IntelDef& in = out.intel;
        const std::string p = "intelligence";
        double elint_reach_km = in.elint_reach_m / 1000.0, humint_reach_km = in.humint_reach_m / 1000.0;
        if (!Keys(*d, p, {"satellite", "satellite_pass_hours", "satellite_latency_h", "satellite_detect", "recce_latency_h",
                          "elint", "elint_reach_km", "elint_delay_h", "elint_best_m", "elint_k_m", "comint",
                          "comint_sigma_m", "comint_delay_h", "humint_per_day", "humint_delay_h", "humint_sigma_m",
                          "humint_false", "humint_reach_km", "humint_air_defence_per_day", "prior_mobile_sigma_m", "bda_overclaim", "pirep_delay_h",
                          "analyst_skill", "source", "confidence", "notes"}) ||
            !Provenance(*d, p) || !OptionalBool(*d, p, "satellite", in.satellite) ||
            !Num(*d, p, "satellite_latency_h", in.satellite_latency_h, 0.0, 200.0) ||
            !Num(*d, p, "satellite_detect", in.satellite_detect, 0.0, 1.0) ||
            !Num(*d, p, "recce_latency_h", in.recce_latency_h, 0.0, 48.0) || !OptionalBool(*d, p, "elint", in.elint) ||
            !Num(*d, p, "elint_reach_km", elint_reach_km, 0.0, 600.0) ||
            !Num(*d, p, "elint_delay_h", in.elint_delay_h, 0.0, 48.0) ||
            !Num(*d, p, "elint_best_m", in.elint_best_m, 1.0, 50000.0) ||
            !Num(*d, p, "elint_k_m", in.elint_k_m, 0.0, 200000.0) || !OptionalBool(*d, p, "comint", in.comint) ||
            !Num(*d, p, "comint_sigma_m", in.comint_sigma_m, 10.0, 100000.0) ||
            !Num(*d, p, "comint_delay_h", in.comint_delay_h, 0.0, 72.0) ||
            !Num(*d, p, "humint_per_day", in.humint_per_day, 0.0, 50.0) ||
            !Num(*d, p, "humint_delay_h", in.humint_delay_h, 0.0, 200.0) ||
            !Num(*d, p, "humint_sigma_m", in.humint_sigma_m, 10.0, 100000.0) ||
            !Num(*d, p, "humint_false", in.humint_false, 0.0, 1.0) ||
            !Num(*d, p, "humint_reach_km", humint_reach_km, 0.0, 1000.0) ||
            !Num(*d, p, "humint_air_defence_per_day", in.humint_air_defence_per_day, 0.0, 50.0) ||
            !Num(*d, p, "prior_mobile_sigma_m", in.prior_mobile_sigma_m, 10.0, 100000.0) ||
            !Num(*d, p, "bda_overclaim", in.bda_overclaim, 0.0, 5.0) || !Num(*d, p, "pirep_delay_h", in.pirep_delay_h, 0.0, 48.0) ||
            !Num(*d, p, "analyst_skill", in.analyst_skill, 0.0, 1.0)) {
            return false;
        }
        in.elint_reach_m = elint_reach_km * 1000.0;
        in.humint_reach_m = humint_reach_km * 1000.0;
        if (const json::Value* arr = OptionalArray(*d, p, "satellite_pass_hours")) {
            for (std::size_t i = 0; i < arr->items.size(); ++i) {
                if (!arr->items[i].Is(json::Type::Number) || arr->items[i].number < 0.0 || arr->items[i].number >= 24.0) {
                    return Fail(Index(Join(p, "satellite_pass_hours"), i), "a local hour 0 .. 24");
                }
                in.satellite_pass_hours.push_back(arr->items[i].number);
            }
        } else if (!message_.empty()) {
            return false;
        }
        if (in.satellite && in.satellite_pass_hours.empty()) return Fail(Join(p, "satellite_pass_hours"), "a satellite needs its passes");
        return true;
    }

    bool LoadLogistics(const json::Value& root, FactionDef& out) {
        const json::Value* d = root.Find("logistics");
        if (d == nullptr) return Fail("logistics", "required");
        const std::string p = "logistics";
        LogisticsDef& l = out.logistics;
        return StringList(*d,p,"arm_supply_cycle",l.arm_supply_cycle) &&
               Keys(*d, p, {"replacements_per_day", "arm_stock", "arm_supply_cycle", "arm_resupply_per_day", "damaged_return_h", "buildup_initial",
                            "buildup_full_by_day", "source", "confidence", "notes"}) &&
               Provenance(*d, p) && Num(*d, p, "replacements_per_day", l.replacements_per_day, 0.0, 100.0) &&
               Num(*d, p, "arm_stock", l.arm_stock, 0.0, 10000.0) &&
               Num(*d, p, "arm_resupply_per_day", l.arm_resupply_per_day, 0.0, 1000.0) &&
               Num(*d, p, "damaged_return_h", l.damaged_return_h, 0.0, 1000.0) &&
               Num(*d, p, "buildup_initial", l.buildup_initial, 0.05, 1.0) && Int(*d, p, "buildup_full_by_day", l.buildup_full_by_day, 0, 365);
    }

    bool LoadPolitics(const json::Value& root, FactionDef& out) {
        const json::Value* d = root.Find("politics");
        if (d == nullptr) return Fail("politics", "required");
        const std::string p = "politics";
        PoliticsDef& pol = out.politics;
        double city_km = 0.0, depth_km = 0.0;
        if (!Keys(*d, p, {"support", "pressure", "loss_tolerance_per_day", "pow_sensitivity", "collateral_sensitivity",
                          "no_strike_city_radius_km", "max_depth_km", "banned", "interference_per_cycle", "target_weights",
                          "events", "source", "confidence", "notes"}) ||
            !Num(*d, p, "max_depth_km", depth_km, 0.0, 2000.0) ||
            !Provenance(*d, p) || !Num(*d, p, "support", pol.support, 0.0, 1.0) ||
            !Num(*d, p, "pressure", pol.pressure, 0.0, 1.0) ||
            !Num(*d, p, "loss_tolerance_per_day", pol.loss_tolerance_per_day, 0.0, 100.0) ||
            !Num(*d, p, "pow_sensitivity", pol.pow_sensitivity, 0.0, 1.0) ||
            !Num(*d, p, "collateral_sensitivity", pol.collateral_sensitivity, 0.0, 1.0) ||
            !Num(*d, p, "no_strike_city_radius_km", city_km, 0.0, 100.0) || !KindList(*d, p, "banned", pol.banned) ||
            !Num(*d, p, "interference_per_cycle", pol.interference_per_cycle, 0.0, 1.0)) {
            return false;
        }
        pol.no_strike_city_radius_m = city_km * 1000.0;
        pol.max_depth_m = depth_km * 1000.0;
        for (double& w : pol.target_weight) w = 1.0;
        if (const json::Value* tw = d->Find("target_weights")) {
            if (!tw->Is(json::Type::Object)) return Fail(Join(p, "target_weights"), "expected {kind: weight}");
            for (std::size_t k = 0; k < tw->keys.size(); ++k) {
                ObjectKind ok;
                if (!ParseObjectKind(tw->keys[k], ok)) return Fail(Join(Join(p, "target_weights"), tw->keys[k]), "unknown object kind");
                if (!tw->items[k].Is(json::Type::Number) || tw->items[k].number < 0.0) {
                    return Fail(Join(Join(p, "target_weights"), tw->keys[k]), "a weight >= 0");
                }
                pol.target_weight[static_cast<int>(ok)] = tw->items[k].number;
            }
        }
        if (const json::Value* ev = OptionalArray(*d, p, "events")) {
            for (std::size_t i = 0; i < ev->items.size(); ++i) {
                const json::Value& e = ev->items[i];
                const std::string ep = Index(Join(p, "events"), i);
                PoliticalEventDef pe;
                double rad_km = -1.0, ev_depth_km = -1.0;
                if (!Keys(e, ep, {"id", "name", "text", "day_at_least", "losses_today_at_least", "pressure_at_least", "chance",
                                  "once", "unban", "ban", "pause_h", "sortie_factor", "min_altitude", "reinforce_squadron",
                                  "reinforce_count", "arm_resupply", "city_radius_km", "max_depth_km", "notes"}) ||
                    !Num(e, ep, "max_depth_km", ev_depth_km, -1.0, 2000.0) ||
                    !RequireString(e, ep, "id", pe.id) || !RequireString(e, ep, "name", pe.name) ||
                    !RequireString(e, ep, "text", pe.text) || !Int(e, ep, "day_at_least", pe.day_at_least, 0, 1000) ||
                    !Num(e, ep, "losses_today_at_least", pe.losses_today_at_least, -1.0, 1000.0) ||
                    !Num(e, ep, "pressure_at_least", pe.pressure_at_least, -1.0, 1.0) ||
                    !Num(e, ep, "chance", pe.chance, 0.0, 1.0) || !OptionalBool(e, ep, "once", pe.once) ||
                    !KindList(e, ep, "unban", pe.unban) || !KindList(e, ep, "ban", pe.ban) ||
                    !Num(e, ep, "pause_h", pe.pause_h, 0.0, 1000.0) || !Num(e, ep, "sortie_factor", pe.sortie_factor, 0.0, 5.0) ||
                    !Num(e, ep, "min_altitude", pe.min_altitude_profile, -1.0, 2.0) ||
                    !OptionalString(e, ep, "reinforce_squadron", pe.reinforce_squadron) ||
                    !Int(e, ep, "reinforce_count", pe.reinforce_count, 0, 100) ||
                    !Num(e, ep, "arm_resupply", pe.arm_resupply, 0.0, 1000.0) ||
                    !Num(e, ep, "city_radius_km", rad_km, -1.0, 100.0)) {
                    return false;
                }
                pe.city_radius_m = rad_km < 0.0 ? -1.0 : rad_km * 1000.0;
                pe.max_depth_m = ev_depth_km < 0.0 ? -1.0 : ev_depth_km * 1000.0;
                if (!pe.reinforce_squadron.empty() && out.Squadron(pe.reinforce_squadron) == nullptr) {
                    return Fail(Join(ep, "reinforce_squadron"), "no squadron '" + pe.reinforce_squadron + "'");
                }
                pol.events.push_back(std::move(pe));
            }
        } else if (!message_.empty()) {
            return false;
        }
        return true;
    }

    bool LoadTraits(const json::Value& v, const std::string& p, Traits& t) {
        return Keys(v, p, {"boldness", "methodical", "creativity", "rigidity", "ambition", "skepticism", "vindictiveness",
                           "composure"}) &&
               Num(v, p, "boldness", t.boldness, 0.0, 1.0) && Num(v, p, "methodical", t.methodical, 0.0, 1.0) &&
               Num(v, p, "creativity", t.creativity, 0.0, 1.0) && Num(v, p, "rigidity", t.rigidity, 0.0, 1.0) &&
               Num(v, p, "ambition", t.ambition, 0.0, 1.0) && Num(v, p, "skepticism", t.skepticism, 0.0, 1.0) &&
               Num(v, p, "vindictiveness", t.vindictiveness, 0.0, 1.0) && Num(v, p, "composure", t.composure, 0.0, 1.0);
    }
    bool LoadSkills(const json::Value& v, const std::string& p, Skills& s) {
        return Keys(v, p, {"planning", "intelligence", "sead", "airmanship", "leadership", "politics"}) &&
               Num(v, p, "planning", s.planning, 0.0, 1.0) && Num(v, p, "intelligence", s.intelligence, 0.0, 1.0) &&
               Num(v, p, "sead", s.sead, 0.0, 1.0) && Num(v, p, "airmanship", s.airmanship, 0.0, 1.0) &&
               Num(v, p, "leadership", s.leadership, 0.0, 1.0) && Num(v, p, "politics", s.politics, 0.0, 1.0);
    }

    bool LoadPool(const json::Value& root, FactionDef& out) {
        const json::Value* d = root.Find("officer_pool");
        if (d == nullptr) return Fail("officer_pool", "required");
        const std::string p = "officer_pool";
        OfficerPoolDef& pool = out.pool;
        if (!Keys(*d, p, {"ranks", "first_names", "last_names", "backgrounds", "trait_mean", "trait_sd", "skill_mean",
                          "skill_sd", "quirks_min", "quirks_max", "notes"}) ||
            !StringList(*d, p, "first_names", pool.first_names) || !StringList(*d, p, "last_names", pool.last_names) ||
            !StringList(*d, p, "backgrounds", pool.backgrounds) || !Num(*d, p, "trait_sd", pool.trait_sd, 0.0, 0.5) ||
            !Num(*d, p, "skill_sd", pool.skill_sd, 0.0, 0.5) || !Int(*d, p, "quirks_min", pool.quirks_min, 0, 5) ||
            !Int(*d, p, "quirks_max", pool.quirks_max, 0, 6)) {
            return false;
        }
        if (pool.first_names.empty() || pool.last_names.empty()) return Fail(p, "needs first_names and last_names");
        if (pool.backgrounds.empty()) pool.backgrounds.push_back("staff officer");
        if (pool.quirks_max < pool.quirks_min) return Fail(Join(p, "quirks_max"), "below quirks_min");
        const json::Value* r = d->Find("ranks");
        if (r == nullptr || !r->Is(json::Type::Object)) return Fail(Join(p, "ranks"), "required: {role: rank title}");
        for (std::size_t k = 0; k < r->keys.size(); ++k) {
            StaffRole sr;
            if (!ParseStaffRole(r->keys[k], sr)) return Fail(Join(Join(p, "ranks"), r->keys[k]), "unknown staff role");
            if (!r->items[k].Is(json::Type::String)) return Fail(Join(Join(p, "ranks"), r->keys[k]), "expected a string");
            pool.ranks[r->keys[k]] = r->items[k].string;
        }
        if (const json::Value* tm = d->Find("trait_mean")) {
            if (!LoadTraits(*tm, Join(p, "trait_mean"), pool.trait_mean)) return false;
        }
        if (const json::Value* sm = d->Find("skill_mean")) {
            if (!LoadSkills(*sm, Join(p, "skill_mean"), pool.skill_mean)) return false;
        }
        return true;
    }

    bool LoadOfficers(const json::Value& root, FactionDef& out) {
        const json::Value* arr = OptionalArray(root, "", "officers");
        if (arr == nullptr) return message_.empty();
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& o = arr->items[i];
            const std::string p = Index("officers", i);
            OfficerDef od;
            std::string role;
            if (!Keys(o, p, {"id", "name", "rank", "role", "squadron", "age", "background", "bio", "traits", "skills",
                             "quirks", "flies", "notes"}) ||
                !RequireString(o, p, "id", od.id) || !RequireString(o, p, "name", od.name) ||
                !OptionalString(o, p, "rank", od.rank) || !RequireString(o, p, "role", role) ||
                !OptionalString(o, p, "squadron", od.squadron) || !Int(o, p, "age", od.age, 18, 80) ||
                !OptionalString(o, p, "background", od.background) || !OptionalString(o, p, "bio", od.bio) ||
                !StringList(o, p, "quirks", od.quirks) || !OptionalBool(o, p, "flies", od.flies)) {
                return false;
            }
            if (!ParseStaffRole(role, od.role)) return Fail(Join(p, "role"), "unknown staff role '" + role + "'");
            if (const json::Value* t = o.Find("traits")) {
                if (!LoadTraits(*t, Join(p, "traits"), od.traits)) return false;
            }
            if (const json::Value* s = o.Find("skills")) {
                if (!LoadSkills(*s, Join(p, "skills"), od.skills)) return false;
            }
            if (od.role == StaffRole::SquadronLeader) {
                if (out.Squadron(od.squadron) == nullptr) return Fail(Join(p, "squadron"), "a squadron leader names the squadron");
                od.flies = true;
            }
            if (od.rank.empty()) {
                const auto it = out.pool.ranks.find(StaffRoleName(od.role));
                od.rank = it == out.pool.ranks.end() ? std::string() : it->second;
            }
            od.authored = true;
            out.officers.push_back(std::move(od));
        }
        return true;
    }

    // ---- traits and quirks
    bool LoadQuirks(const json::Value& root, std::vector<QuirkDef>& out) {
        if (!Keys(root, "", {"catalogue_id", "status", "source", "confidence", "notes", "traits", "quirks"}) ||
            !Provenance(root, "")) {
            return false;
        }
        const json::Value* arr = OptionalArray(root, "", "quirks");
        if (arr == nullptr || arr->items.empty()) return message_.empty() ? Fail("quirks", "required, a non-empty list") : false;
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& q = arr->items[i];
            const std::string p = Index("quirks", i);
            QuirkDef qd;
            std::vector<std::string> roles;
            if (!Keys(q, p, {"id", "name", "description", "signature", "intel_hint", "weakness", "effects", "tier_weight",
                             "tier_weight_mode0", "tier_weight_mode1", "hot_draw", "roles", "source", "notes"}) ||
                !RequireString(q, p, "id", qd.id) || !RequireString(q, p, "name", qd.name) ||
                !RequireString(q, p, "description", qd.description) || !RequireString(q, p, "signature", qd.signature) ||
                !RequireString(q, p, "intel_hint", qd.intel_hint) || !OptionalBool(q, p, "weakness", qd.weakness) ||
                !OptionalBool(q, p, "hot_draw", qd.hot_draw) ||
                !StringList(q, p, "roles", roles)) {
                return false;
            }
            for (const std::string& r : roles) {
                StaffRole sr;
                if (!ParseStaffRole(r, sr)) return Fail(Join(p, "roles"), "unknown staff role '" + r + "'");
                qd.roles.push_back(sr);
            }
            const json::Value* e = q.Find("effects");
            if (e == nullptr || !e->Is(json::Type::Object) || e->keys.empty()) return Fail(Join(p, "effects"), "required: {effect: amount}");
            for (std::size_t k = 0; k < e->keys.size(); ++k) {
                bool known = false;
                for (const std::string& kn : KnownQuirkEffects()) known = known || kn == e->keys[k];
                if (!known) return Fail(Join(Join(p, "effects"), e->keys[k]), "unknown effect (KnownQuirkEffects)");
                if (!e->items[k].Is(json::Type::Number)) return Fail(Join(Join(p, "effects"), e->keys[k]), "expected a number");
                qd.effects[e->keys[k]] = e->items[k].number;
            }
            // The weights now, and those of the older modes where they differ (tier_weight_mode0, tier_weight_mode1).
            const auto weights = [&](const char* key, double* into) {
                const json::Value* tw = q.Find(key);
                if (tw == nullptr) return true;
                if (!tw->Is(json::Type::Object)) return Fail(Join(p, key), "expected {tier: weight}");
                for (std::size_t k = 0; k < tw->keys.size(); ++k) {
                    Tier t;
                    if (!ParseTier(tw->keys[k], t)) return Fail(Join(Join(p, key), tw->keys[k]), "unknown tier");
                    if (!tw->items[k].Is(json::Type::Number) || tw->items[k].number < 0.0) {
                        return Fail(Join(Join(p, key), tw->keys[k]), "a weight >= 0");
                    }
                    into[static_cast<int>(t)] = tw->items[k].number;
                }
                return true;
            };
            if (!weights("tier_weight", qd.tier_weight) || !weights("tier_weight_mode0", qd.tier_weight_mode0) ||
                !weights("tier_weight_mode1", qd.tier_weight_mode1)) {
                return false;
            }
            for (const QuirkDef& other : out) {
                if (other.id == qd.id) return Fail(p, "duplicate quirk '" + qd.id + "'");
            }
            out.push_back(std::move(qd));
        }
        return true;
    }

    // ---- tuning
    // data/air_war/weapons.json (docs/air_war/10_WEAPONS.md).
    bool LoadWeapons(const json::Value& root, WeaponsDef& out) {
        if (!Keys(root, "", {"weapons_id", "status", "source", "confidence", "notes", "targets", "weapons"}) || !Provenance(root, "")) return false;
        const json::Value* tg = root.Find("targets");
        if (tg == nullptr || !tg->Is(json::Type::Object)) return Fail("targets", "required: {object kind: {class, aim_points}}");
        bool seen[static_cast<int>(ObjectKind::Count)] = {};
        for (std::size_t k = 0; k < tg->keys.size(); ++k) {
            const std::string p = Join("targets", tg->keys[k]);
            ObjectKind kind;
            if (!ParseObjectKind(tg->keys[k], kind)) return Fail(p, "unknown object kind");
            const json::Value& v = tg->items[k];
            std::string cls;
            TargetProfileDef t;
            if (!Keys(v, p, {"class", "aim_points", "notes"}) || !RequireString(v, p, "class", cls) || !Int(v, p, "aim_points", t.aim_points, 1, 200)) {
                return false;
            }
            if (!ParseTargetClass(cls, t.target_class)) return Fail(Join(p, "class"), "unknown target class '" + cls + "'");
            out.targets[static_cast<int>(kind)] = t;
            seen[static_cast<int>(kind)] = true;
        }
        for (int k = 0; k < static_cast<int>(ObjectKind::Count); ++k) {
            if (!seen[k]) return Fail("targets", std::string("no profile for the object kind '") + ObjectKindName(static_cast<ObjectKind>(k)) + "'");
        }
        const json::Value* arr = OptionalArray(root, "", "weapons");
        if (arr == nullptr || arr->items.empty()) return message_.empty() ? Fail("weapons", "required, a non-empty list") : false;
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const json::Value& v = arr->items[i];
            const std::string p = Index("weapons", i);
            WeaponDef w;
            std::vector<std::string> deliveries;
            double standoff_km = 0.0;
            if (!Keys(v, p, {"id", "name", "kind", "mass_kg", "guidance", "standoff_km", "footprint_m", "effect", "reliability",
                             "laydown_reliability", "deliveries", "pass", "in_service_year", "source", "confidence", "notes"}) ||
                !RequireString(v, p, "id", w.id) || !RequireString(v, p, "name", w.name) || !RequireString(v, p, "kind", w.kind) ||
                !Num(v, p, "mass_kg", w.mass_kg, 0.0, 10000.0) || !OptionalString(v, p, "guidance", w.guidance) ||
                !Num(v, p, "standoff_km", standoff_km, 0.0, 200.0) || !Num(v, p, "footprint_m", w.footprint_m, 0.5, 500.0) ||
                !Num(v, p, "reliability", w.reliability, 0.0, 1.0) || !Num(v, p, "laydown_reliability", w.laydown_reliability, -1.0, 1.0) ||
                !StringList(v, p, "deliveries", deliveries) || !Int(v, p, "in_service_year", w.in_service_year, 0, 2050) ||
                !Provenance(v, p) || !OptionalString(v, p, "source", w.source) || !OptionalString(v, p, "confidence", w.confidence) ||
                !OptionalString(v, p, "notes", w.notes)) {
                return false;
            }
            w.standoff_m = standoff_km * 1000.0;
            static const char* kKinds[] = {"bomb", "retarded_bomb", "cluster", "runway", "guided_bomb", "missile", "rockets", "atgm", "gun", "cruise"};
            if (std::find_if(std::begin(kKinds), std::end(kKinds), [&](const char* k) { return w.kind == k; }) == std::end(kKinds)) {
                return Fail(Join(p, "kind"), "bomb, retarded_bomb, cluster, runway, guided_bomb, missile, rockets, atgm, gun or cruise");
            }
            if (w.guidance != "none" && w.guidance != "laser" && w.guidance != "tv" && w.guidance != "ir" && w.guidance != "wire") {
                return Fail(Join(p, "guidance"), "none, laser, tv, ir or wire");
            }
            const json::Value* eff = v.Find("effect");
            if (eff == nullptr || !eff->Is(json::Type::Object)) return Fail(Join(p, "effect"), "required: {target class: 0..1}");
            for (std::size_t k = 0; k < eff->keys.size(); ++k) {
                TargetClass c;
                if (!ParseTargetClass(eff->keys[k], c)) return Fail(Join(Join(p, "effect"), eff->keys[k]), "unknown target class");
                if (!eff->items[k].Is(json::Type::Number) || eff->items[k].number < 0.0 || eff->items[k].number > 1.0) {
                    return Fail(Join(Join(p, "effect"), eff->keys[k]), "a number 0..1");
                }
                w.effect[static_cast<int>(c)] = eff->items[k].number;
            }
            if (w.kind=="cruise" && !deliveries.empty()) return Fail(Join(p,"deliveries"),"a terminal warhead is not an aircraft load");
            if (w.kind!="cruise" && deliveries.empty()) return Fail(Join(p, "deliveries"), "at least one");
            for (const std::string& ds : deliveries) {
                Delivery dl;
                if (!ParseDelivery(ds, dl)) return Fail(Join(p, "deliveries"), "unknown delivery '" + ds + "'");
                w.deliveries.push_back(dl);
            }
            if (w.Can(Delivery::Standoff) && w.standoff_m <= 0.0) return Fail(Join(p, "standoff_km"), "a stand-off weapon needs its range");
            if (const json::Value* ps = v.Find("pass")) {  // a gun's or rockets' pass as flown (roadmap B6)
                std::string why;
                const auto cls = [](const std::string& n) {
                    TargetClass c;
                    return ParseTargetClass(n, c) ? static_cast<int>(c) : -1;
                };
                if (w.kind != "gun" && w.kind != "rockets") return Fail(Join(p, "pass"), "only a gun or rockets fly a pass");
                if (!LoadGunPass(*ps, Join(p, "pass"), w.pass, cls, &why)) return Fail(Join(p, "pass"), why);
            }
            if (out.Find(w.id) != nullptr) return Fail(p, "duplicate weapon id '" + w.id + "'");
            out.weapons.push_back(std::move(w));
        }
        return true;
    }

    bool LoadTuning(const json::Value& root, TuningTable& out) {
        if (!root.Is(json::Type::Object)) return Fail("", "expected an object");
        for (std::size_t g = 0; g < root.keys.size(); ++g) {
            const std::string& group = root.keys[g];
            if (group == "tuning_id" || group == "status" || group == "source" || group == "confidence" || group == "notes") continue;
            const json::Value& v = root.items[g];
            if (!v.Is(json::Type::Object)) return Fail(group, "expected a group of numbers");
            for (std::size_t k = 0; k < v.keys.size(); ++k) {
                const std::string& key = v.keys[k];
                if (key == "source" || key == "notes" || key == "confidence") continue;
                const std::string flat = group + "." + key;
                if (TuningTable::Defaults().count(flat) == 0) return Fail(flat, "unknown tuning value");
                if (!v.items[k].Is(json::Type::Number)) return Fail(flat, "expected a number");
                out.values[flat] = v.items[k].number;
            }
        }
        return Provenance(root, "");
    }

private:
    static std::string Fmt(double x) {
        std::ostringstream s;
        s << x;
        return s.str();
    }

    const MapPlaces* places_ = nullptr;  // the place map's places (UsePlaces), or null
    bool anchored_ = false;              // the theatre being read has a place map: its points are places of it
    std::string place_map_;              // its file, for messages
};

inline bool ReadFile(const std::string& path, std::string& out, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (error != nullptr) *error = "cannot open " + path;
        return false;
    }
    std::ostringstream s;
    s << f.rdbuf();
    out = s.str();
    return true;
}

template <typename Out, typename Fn>
bool LoadJsonWith(const std::string& path, Out& out, std::string* error, Fn&& fn) {
    std::string text;
    if (!ReadFile(path, text, error)) return false;
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, &perr)) {
        if (error != nullptr) *error = path + ": " + perr;
        return false;
    }
    AirWarLoader loader;
    Out tmp;
    if (!fn(loader, root, tmp)) {
        if (error != nullptr) *error = path + ": " + loader.Message();
        return false;
    }
    out = std::move(tmp);
    return true;
}

// `places`: the map's places to read a theatre on a place map with instead of its file's (tests: a place moved), or
// null. `loaded`/`loaded_file`: the places read so far, so a theatre and its base on one map read it once.
inline bool LoadTheatreFileAt(const std::string& path, TheatreDef& out, std::string* error, int depth, const MapPlaces* places,
                              MapPlaces& loaded, std::string& loaded_file) {
    std::string text;
    if (!ReadFile(path, text, error)) return false;
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, &perr)) {
        if (error != nullptr) *error = path + ": " + perr;
        return false;
    }
    TheatreDef base;
    const json::Value* ext = root.Find("extends");
    if (ext != nullptr) {
        if (!ext->Is(json::Type::String) || ext->string.empty()) {
            if (error != nullptr) *error = path + ": extends: the name of a theatre file in the same folder";
            return false;
        }
        if (depth >= 4) {
            if (error != nullptr) *error = path + ": extends: more than four deep (a loop?)";
            return false;
        }
        const std::size_t slash = path.find_last_of("/\\");
        const std::string dir = slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
        if (!LoadTheatreFileAt(dir + ext->string, base, error, depth + 1, places, loaded, loaded_file)) return false;
    }
    AirWarLoader loader;
    // A theatre on a place map (its own "place_map", or its base's): the map's places, from the data folder above the
    // theatre's folder (data/air_war/ -> data/), as country_map is named.
    std::string place_map = ext != nullptr ? base.place_map : std::string();
    if (const json::Value* pm = root.Find("place_map")) {
        if (pm->Is(json::Type::String)) place_map = pm->string;
    }
    if (!place_map.empty()) {
        if (places == nullptr && loaded_file != place_map) {
            const std::size_t slash = path.find_last_of("/\\");
            const std::string data_dir = (slash == std::string::npos ? std::string(".") : path.substr(0, slash)) + "/..";
            std::string e;
            if (!LoadMapPlaces(data_dir, place_map, loaded, &e)) {
                if (error != nullptr) *error = path + ": place_map: " + e;
                return false;
            }
            loaded_file = place_map;
        }
        loader.UsePlaces(places != nullptr ? places : &loaded);
    }
    TheatreDef tmp;
    if (!loader.LoadTheatre(root, tmp, ext != nullptr ? &base : nullptr)) {
        if (error != nullptr) *error = path + ": " + loader.Message();
        return false;
    }
    out = std::move(tmp);
    return true;
}

}  // namespace detail

// A theatre file may extend another in its folder ("extends"; AirWarLoader::LoadTheatre says how). A theatre on a place
// map takes its points from the map its "place_map" names, or from `places` when given (tests: a place moved).
inline bool LoadTheatreFile(const std::string& path, TheatreDef& out, std::string* error = nullptr, const MapPlaces* places = nullptr) {
    MapPlaces loaded;
    std::string loaded_file;
    return detail::LoadTheatreFileAt(path, out, error, 0, places, loaded, loaded_file);
}

inline bool LoadFactionFile(const std::string& path, FactionDef& out, std::string* error = nullptr) {
    return detail::LoadJsonWith(path, out, error, [](detail::AirWarLoader& l, const json::Value& r, FactionDef& o) {
        return l.LoadFaction(r, o);
    });
}

inline bool LoadQuirksFile(const std::string& path, std::vector<QuirkDef>& out, std::string* error = nullptr) {
    return detail::LoadJsonWith(path, out, error, [](detail::AirWarLoader& l, const json::Value& r, std::vector<QuirkDef>& o) {
        return l.LoadQuirks(r, o);
    });
}

inline bool LoadWeaponsFile(const std::string& path, WeaponsDef& out, std::string* error = nullptr) {
    return detail::LoadJsonWith(path, out, error, [](detail::AirWarLoader& l, const json::Value& r, WeaponsDef& o) {
        return l.LoadWeapons(r, o);
    });
}

inline bool LoadTuningFile(const std::string& path, TuningTable& out, std::string* error = nullptr) {
    return detail::LoadJsonWith(path, out, error, [](detail::AirWarLoader& l, const json::Value& r, TuningTable& o) {
        return l.LoadTuning(r, o);
    });
}

// Text loaders (tests).
template <typename Out, typename Fn>
bool LoadAirWarJson(const std::string& text, Out& out, std::string* error, Fn&& fn) {
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, &perr)) {
        if (error != nullptr) *error = perr;
        return false;
    }
    detail::AirWarLoader loader;
    Out tmp;
    if (!fn(loader, root, tmp)) {
        if (error != nullptr) *error = loader.Message();
        return false;
    }
    out = std::move(tmp);
    return true;
}

inline bool LoadFactionJson(const std::string& text, FactionDef& out, std::string* error = nullptr) {
    return LoadAirWarJson(text, out, error, [](detail::AirWarLoader& l, const json::Value& r, FactionDef& o) {
        return l.LoadFaction(r, o);
    });
}

// `places`: the map's places, for a theatre on a place map (one without names none).
inline bool LoadTheatreJson(const std::string& text, TheatreDef& out, std::string* error = nullptr, const MapPlaces* places = nullptr) {
    return LoadAirWarJson(text, out, error, [places](detail::AirWarLoader& l, const json::Value& r, TheatreDef& o) {
        l.UsePlaces(places);
        return l.LoadTheatre(r, o);
    });
}

// Everything a campaign needs, loaded together and cross-checked (the faction's front exists in the theatre, every
// quirk the authored officers name exists).
struct AirWarData {
    command::AirLinesDef air_lines;
    bool signal_service=true;
    bool integrated_air=true; // off when replaying campaigns before the switchboard model
    std::vector<command::OobUnit> aviation;
    std::map<std::string, command::OobUnit> fire_units;
    TheatreDef theatre;
    FactionDef faction;
    em::EmLibrary air_ew;  // the same jammer definitions used when a raid is played
    std::size_t legacy_runway_actions = 0;
    bool legacy_runways = false;
    std::size_t legacy_jamming_actions = 0;  // prefix recorded before per-receiver interference
    std::size_t legacy_recce_actions = 0;
    std::size_t legacy_rockets_actions = 0;
    std::size_t legacy_reports_actions = 0;
    bool legacy_recce = false;
    bool legacy_rockets = false;
    bool legacy_reports = false;
    bool legacy_package_jamming = false;     // active only while replaying that prefix
    std::vector<QuirkDef> quirks;
    TuningTable tuning;
    WeaponsDef weapons;  // empty: every type strikes by its strike_power (the model before the weapons)
    AirCombatDef air_combat;  // the air-to-air missiles, guns and fits, the chain's numbers (data/air_war/air_combat.json, track B7)
    std::shared_ptr<const WarningLibrary> warning_library;
    // Carrier setting represents low-level reach. The fitted weapon supplies
    // the ceiling. Linear interpolation to 6 km AGL is a campaign estimate.
    double ArmReach(const AircraftType& plane,double agl,double* minimum=nullptr,const std::string& fit={}) const {
        if (minimum) *minimum=std::min(3000.,plane.arm_range_m*.5);
        if (!warning_library || plane.arm_range_m<=0.) return plane.arm_range_m;
        const auto it=warning_library->arms.find(fit.empty()?plane.ArmEm(theatre.year):fit);
        if (it==warning_library->arms.end()) return plane.arm_range_m;
        const auto& spec=it->second;
        if (minimum) *minimum=spec.min_range_m;
        return plane.ArmReachAt(spec,agl);
    }
    SensorsDef sensors;       // the airborne sensors by type and year (data/air_war/sensors.json)
    ReactionTable reactions;  // the pilots' reactions and the countermeasure fits (S3: the strikers' flares and chaff at A0; empty: none)
    CounterC2Def counter_c2;  // our side against the enemy's command in the air (data/command/counter_c2.json, roadmap S2)
    AaaTable aaa;             // how the guns fire by range (data/gameplay/aaa.json): a played raid's guns shown (roadmap S4)
    bool routine_relief = true;
    bool adaptive_tasking = true; // new plans use officer-specific time windows and patrol assignments
    bool recurrent_air = true;
    int pilot_mode = 2; // 0 replays old navigation, 1 evaluates alongside it, 2 controls the aircraft
    bool fighter_coordination = true;  // home vectors and pair support, saved with the revised fighter roster
    bool reactive_flights = true;
    bool dispersed_fleets = true;
    bool individual_arms = true;
    bool ground_paths = true;  // Route vehicles over the country map in new campaigns.
    bool gap_response = true; // persistent relief, open-front movement and rear-area routing
    bool local_relief = true; // physical regimental relief and pocket responses
    bool rear_tasking = true; // dated reserve reports and interdiction in mapped campaigns
    bool field_cycle = true; // vehicle combat, pockets and reserve rotation in new mapped campaigns
    bool support_runs = true; // mapped support flight profiles and repeat tasking, versioned separately
    bool combined_arms = true;  // report-driven flanks, close support and vehicle defensive fire
    bool ground_frontages = true;  // Faction deployment widths independent of breach width.
    bool ground_manoeuvre = true;  // Continuous ground orders and contested flanks. Older saves retain hourly jumps.
    bool ground_vehicles = true; // per-hull campaign state
    bool visual_errors = true; // versioned recognition model
    bool field_perception = true; // visual observations and voice reception
    bool finite_battery_stock = true; // recorded separately for older action logs
    bool defence_recovery = true; // rotation, reserve and loan orders in new detailed campaigns
    bool adaptive_defence = true; // new campaigns with a detailed site roster
    bool outer_air = true; // extended strategic campaign
    bool dynamic_identity = true; // continuous campaign aircraft
    bool tactical_handoff = true; // local search retains control until explicit release
    bool vector_discipline = true; // plots inform HQ, only solutions steer fighters
    bool fishbed_upgrade = true; // 1985 Pannonian fleet and controller handover rules
    bool silent_intercepts = true; // pilot emission discipline on controller cues
    bool corroborate_sightings = true; // weight independent evidence on each board
    bool national_picture = true; // separate sector and national receipt, ground observers
    bool sector_reports = true; // strategic air-ground network, versioned on campaign replay
    bool continuous_duty = false; // true for strategic campaigns without a live MissionSession
    command::OwnAirDef own_air;  // our fighters' rules (data/command/own_air.json, roadmap S1; absent: none of it)
    bool has_own_air = false;
    LightValues light_file;  // data/gameplay/light.json (roadmap S8; absent: the code's defaults)
    std::shared_ptr<const CountryMap> country;  // the theatre's country_map, when it names one: its supply lines' roads
    // The data folder it was loaded from (LoadAirWarData; "" for data built in code): where the ground war (track F,
    // F3.3) finds its files when ground.mode is on.
    std::string data_dir;
    bool OuterAir() const {return outer_air && country && !theatre.stores.empty() && recurrent_air;}
    struct OuterSite {
        std::string id,name;
        Vec3 pos;
        bool field=false,battery=false;
        double radius=0.;
    };
    std::vector<OuterSite> OuterSites() const {
        std::vector<OuterSite> result;
        if (!OuterAir()) return result;
        for (const auto& site:country->Def().sites) {
            const bool base=site.id.find(faction.id+"_station_")==0;
            const bool sam=site.id.find(faction.id+"_battery_")==0 && site.id!=faction.id+"_battery_position";
            if (!base && !sam && site.id.find(faction.id+"_watch_")!=0) continue;
            result.push_back({site.id,site.name,{site.at.east_m,site.at.north_m,0.},base,sam,
                base?0.:sam?(faction.id=="nato"?32000.:23000.):185000.});
        }
        return result;
    }

    const WeaponDef* Weapon(const std::string& id) const { return weapons.Find(id); }
    // An object as a target: its kind's profile, or its own.
    TargetProfileDef TargetOf(const TheatreObject& o) const {
        TargetProfileDef t = weapons.targets[static_cast<int>(o.kind)];
        if (o.aim_points > 0) t.aim_points = o.aim_points;
        if (o.has_target_class) t.target_class = o.target_class;
        return t;
    }

    bool FighterLink(const std::string& fit) const {
        if (!fishbed_upgrade) return fit=="mig23ml";
        const auto* def=air_combat.Fit(fit);
        return def && def->command_link &&
            !sensors.Of(fit,SensorKind::CommandLink,theatre.year,true).empty();
    }

    const QuirkDef* Quirk(const std::string& id) const {
        for (const QuirkDef& q : quirks) {
            if (q.id == id) return &q;
        }
        return nullptr;
    }
};

// The light's save mode (roadmap S8, air_war.json's "light"): under light.mode 1 the theatre's date is read whatever
// its dated_from_light_mode and its parts of the day by light.json's values; under 0 (a save made before S8) a theatre
// dated only from mode 1 (the tuned theatre_pannonia.json) is undated, the buckets as tuned, and the light the code's
// defaults. Called by LoadAirWarData and LoadCampaignJson after the tuning is set; call it again after changing it.
inline void ApplyLightMode(AirWarData& d) {
    const double mode = d.tuning.Get("light.mode");
    TheatreDef& t = d.theatre;
    t.day_of_year = t.date_day_of_year > 0 && mode >= static_cast<double>(t.dated_from_light_mode) ? t.date_day_of_year : 0;
    t.light = mode >= 1.0 ? d.light_file : LightValues();
}

// data_dir: the repo's data folder. faction_file and theatre_file relative to it ("air_war/faction_nato.json").
inline bool LoadAirWarData(const std::string& data_dir, const std::string& theatre_file, const std::string& faction_file,
                           AirWarData& out, std::string* error = nullptr) {
    AirWarData d;
    d.data_dir = data_dir;
    if (!LoadTheatreFile(data_dir + "/" + theatre_file, d.theatre, error)) return false;
    if (d.theatre.IndexOf("javor_cp")>=0 && d.theatre.IndexOf("nad_central_cp")>=0 &&
        !detail::LoadJsonWith(data_dir+"/command/air_lines.json",d.air_lines,error,
            [&](detail::AirWarLoader& l,const json::Value& root,command::AirLinesDef& def) {
                return l.LoadLines(root,d.theatre,def);
            })) return false;
    if (!LoadFactionFile(data_dir + "/" + faction_file, d.faction, error)) return false;
    for (const std::string& file : d.faction.em_libraries) {
        const em::EmLoadResult result = em::LoadEmLibraryFile(data_dir + "/" + file, d.air_ew);
        if (!result.ok) {
            if (error != nullptr) *error = result.error;
            return false;
        }
    }
    for (const AircraftType& type : d.faction.aircraft) {
        for (const std::string* fit : {&type.standoff_jammer_em, &type.self_jammer_em}) {
            if (!fit->empty() && d.air_ew.Jammer(*fit) < 0) {
                if (error != nullptr) *error = type.id + ": unknown aircraft jammer " + *fit;
                return false;
            }
        }
    }
    if (!LoadQuirksFile(data_dir + "/air_war/traits.json", d.quirks, error)) return false;
    if (!LoadTuningFile(data_dir + "/gameplay/air_war.json", d.tuning, error)) return false;
    if (std::ifstream(data_dir + "/gameplay/light.json").good() && !LoadLightValues(data_dir, "gameplay/light.json", d.light_file, error)) {
        return false;  // there but wrong; a data folder without it keeps the code's
    }
    ApplyLightMode(d);
    if (!LoadWeaponsFile(data_dir + "/air_war/weapons.json", d.weapons, error)) return false;
    if (!LoadAirCombatFile(data_dir + "/air_war/air_combat.json", d.air_combat, error)) return false;
    d.fire_units.clear();
    if (!d.theatre.stores.empty() || theatre_file == "air_war/theatre_pannonia_nation.json") {
        command::OrderOfBattle forces;
        if (!command::LoadOrderOfBattle(data_dir, "command/oob_pannonia.json", forces, error)) return false;
        for (const auto& unit : forces.units) {
            if (unit.service == "air_force" && !unit.equipment.empty() && !d.theatre.stores.empty()) d.aviation.push_back(unit);
            for (const auto& id : unit.objects) {
                const int index = d.theatre.IndexOf(id);
                if (index<0) continue;
                const auto& site=d.theatre.objects[static_cast<std::size_t>(index)];
                if (site.decoy || (!site.defence.present && site.kind!=ObjectKind::EwRadar)) continue;
                auto& assigned=d.fire_units.emplace(id,unit).first->second;
                // A single regiment or militia manifest can own several sites.
                // Divide common transport or like detachments in stable OOB order.
                const auto& system=site.defence.system;
                const bool posts=!site.regiment_radar.empty();
                if (!posts && system!="zu23" && system!="manpads") continue;
                int peers=0,slot=0;
                for (const auto& other:unit.objects) {
                    const int ix=d.theatre.IndexOf(other);
                    if (ix<0) continue;
                    const auto& obj=d.theatre.objects[static_cast<std::size_t>(ix)];
                    if (obj.decoy || (posts?obj.regiment_radar.empty():obj.defence.system!=system)) continue;
                    if (id==other) slot=peers;
                    ++peers;
                }
                if (peers>1) for (auto& item:assigned.equipment) {
                    if (posts?(item.first!="ural_truck" && item.first!="uaz469"):
                        item.first!=(system=="zu23"?"zu23":"strela2")) continue;
                    item.second=item.second/peers+(slot<item.second%peers?1:0);
                }
            }
        }
    }
    if (!d.theatre.stores.empty()) {
        for (const auto& regiment : d.air_combat.ours.regiments) {
            int homes = 0;
            for (const auto& s : d.theatre.stores) if (s.regiment == regiment.id) ++homes;
            if (homes != 1) {
                if (error) *error = regiment.id + " needs exactly one home field";
                return false;
            }
        }
        d.tuning.values["rebuild.mode"] = 1.0;
    }
    if (!LoadSensorsFile(data_dir + "/air_war/sensors.json", d.sensors, error)) return false;
    if (!FillLookDown(d.sensors, data_dir, error)) return false;
    auto warnings=std::make_shared<WarningLibrary>();
    if (!warnings->Load(data_dir,error)) return false;
    for (const auto& type : d.faction.aircraft) {
        if (type.arms <= 0) continue;
        const auto known = [&](const std::string& id) {
            if (warnings->arms.count(id)) return true;
            if (error) *error = type.id + ": unknown ARM " + id;
            return false;
        };
        if (!known(type.arm_em)) return false;
        for (const auto& id:type.arm_alternates) if (!known(id)) return false;
        for (const auto& fit : type.arm_em_by_year) if (!known(fit.first)) return false;
        for (const auto& id : type.arm_seeker_fits) {
            if (!known(id)) return false;
            if (id != type.arm_em && warnings->arms.at(id).base_id != type.arm_em) {
                if (error) *error = type.id + ": seeker " + id + " does not belong to " + type.arm_em;
                return false;
            }
        }
    }
    for (const auto& id:d.faction.logistics.arm_supply_cycle) {
        bool mounted=false;
        for (const auto& type:d.faction.aircraft) if (type.arms>0) {
            mounted=mounted || type.arm_em==id ||
                std::find(type.arm_alternates.begin(),type.arm_alternates.end(),id)!=type.arm_alternates.end() ||
                std::find(type.arm_seeker_fits.begin(),type.arm_seeker_fits.end(),id)!=type.arm_seeker_fits.end();
            for (const auto& dated:type.arm_em_by_year) if (dated.first==id) mounted=true;
        }
        if (!mounted || !warnings->arms.count(id)) {
            if (error) *error="Unusable ARM in delivery cycle "+id;
            return false;
        }
    }
    d.warning_library=std::move(warnings);
    // The strikers' flares and chaff in the abstract fight (roadmap S3): the reaction table, where the data has it.
    if (std::ifstream(data_dir + "/gameplay/reactions.json").good() && !LoadReactionTable(data_dir, d.reactions, error)) return false;
    if (!LoadCounterC2File(data_dir + "/command/counter_c2.json", d.counter_c2, error)) return false;
    if (!LoadAaaFile(data_dir, "gameplay/aaa.json", d.aaa, error)) return false;
    {
        const std::string own = data_dir + "/command/own_air.json";
        std::ifstream probe(own);
        if (probe) {
            probe.close();
            if (!command::LoadOwnAirFile(own, d.own_air, error)) return false;
            d.has_own_air = true;
        }
    }
    if (!d.theatre.country_map.empty()) {
        d.country = LoadCountryMap(data_dir, d.theatre.country_map, error);
        if (d.country == nullptr) {
            if (error != nullptr) *error = theatre_file + ": country_map: " + *error;
            return false;
        }
    }
    // The faction's hot phase and the air battle's doctrine name the same skill and the same answer to a lost controller
    // (roadmap B11): air_combat.json is read by sessions without the faction files, so both keep them, and they must agree.
    if (const AirDoctrineDef* doc = d.air_combat.Doctrine(d.faction.id)) {
        const HotPhaseDef& h = d.faction.hot;
        const HotValue& sk = h.Value(HotParam::AirCombat);
        if (std::fabs(sk.value - doc->skill) > 1e-9) {
            if (error != nullptr) *error = faction_file + ": hot_phase.air_combat_skill differs from air_war/air_combat.json's doctrine skill";
            return false;
        }
        if (h.on_control_lost.set && (h.on_control_lost.green != doc->control_lost_green || h.on_control_lost.skilled != doc->control_lost_skilled)) {
            if (error != nullptr) *error = faction_file + ": hot_phase.on_control_lost differs from air_war/air_combat.json's doctrine";
            return false;
        }
    }
    for (const AircraftType& a : d.faction.aircraft) {
        for (const auto& l : a.loads) {
            if (d.Weapon(l.first) == nullptr) {
                if (error != nullptr) *error = faction_file + ": " + a.id + " loads an unknown weapon '" + l.first + "' (air_war/weapons.json)";
                return false;
            }
        }
    }
    const FrontDef* front = d.theatre.FrontFor(d.faction.front);
    if (front == nullptr) {
        if (error != nullptr) *error = faction_file + ": front '" + d.faction.front + "' is not a front of " + theatre_file;
        return false;
    }
    // The front's force: every squadron and the packages its staff plans a cycle, scaled to the war it fights here. The
    // cruise missiles' stocks are not the front's (the long-range aviation's, the fleet's) and stay as they are.
    if (front->force_scale != 1.0) {
        d.faction.doctrine.max_packages_per_cycle *= front->force_scale;
        for (SquadronDef& s : d.faction.squadrons) {
            s.count = std::max(1, static_cast<int>(std::lround(s.count * front->force_scale)));
        }
    }
    for (const AircraftType& a : d.faction.aircraft) {
        if (a.missile && a.launch == "sea" && !front->has_missile_launch) {
            if (error != nullptr) *error = faction_file + ": " + a.id + " is launched from the sea, and the front has no missile_launch in " + theatre_file;
            return false;
        }
    }
    for (const OfficerDef& o : d.faction.officers) {
        for (const std::string& q : o.quirks) {
            if (d.Quirk(q) == nullptr) {
                if (error != nullptr) *error = faction_file + ": officer " + o.id + " has unknown quirk '" + q + "'";
                return false;
            }
        }
    }
    for (const SquadronDef& s : d.faction.squadrons) {
        if (s.leader.empty()) continue;
        bool found = false;
        for (const OfficerDef& o : d.faction.officers) found = found || o.id == s.leader;
        if (!found) {
            if (error != nullptr) *error = faction_file + ": squadron " + s.id + " names unknown leader '" + s.leader + "'";
            return false;
        }
    }
    out = std::move(d);
    return true;
}

}  // namespace airwar
}  // namespace simcore

// The air-to-air loaders need AirWarLoader above; AirWarData needs their types and declarations (air_combat_types.hpp).
#include "simcore/air_war/air_combat_data.hpp"
