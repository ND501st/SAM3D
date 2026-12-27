// simcore/air_war/save.hpp — saving and loading an air war campaign (docs/air_war/08_IMPLEMENTATION_PLAN.md, A13).
//
// A campaign is deterministic for its data and seed, so a save is small: the data files, the seed and the player's
// actions in order (each Advance with the posture then in force, each move of the battery, each raid let pass, each raid
// played with its outcome; from version 2 (roadmap B5) each raid a session took, each of its pilots' reports and its end).
// Loading starts the campaign again from the seed and replays the actions; the result is the
// same campaign, to the bit. Numbers are written with 17 significant digits so that the replay sees exactly the times
// and outcomes the original saw.
//
//   {"save_version": 2, "theatre_file": "air_war/theatre_pannonia.json", "faction_file": "air_war/faction_nato.json",
//    "seed": 7, "route_mode": 1, "c2_mode": 1, "opportunity_mode": 1, "hot_mode": 1, "balance_mode": 1, "actions": [ {"kind": "advance", "until_h": 24, "posture": {...}}, {"kind": "complete", ...} ]}
//
// Version 2 (roadmap B2 and B5) adds the routes' mode the campaign was planned with (route.mode: 1 the route planner), its
// command in the air's (c2.mode: 1 the posts and the packages flown in time), the raids a session took ("take", the
// campaign going on while they flew) and their pilots' reports to the posts ("report"), and a "complete" naming its
// package; a version 1 save was planned with the old shapes, its packages resolved whole at their first hour with no
// posts, and replays with route.mode 0 and c2.mode 0, to the bit. A save without "hot_mode" was made before roadmap B11
// (10_FACTIONS.md §9: NATO's medium altitude gated by the defences, the rollback's new shares, the quirk weights) and
// replays with hot_phase.mode 0, as it was played; one with "hot_mode": 1 was made before roadmap S5 (§9.3's nerve,
// §8.5's quirk weights, the played flights' "hot" values) and replays with mode 1. A save without "balance_mode" was made before roadmap B14 (an airborne
// flight's divert at the faction's retask delay, the strikers' abort and the E-3A's warning in an air fight;
// 09_BALANCE.md section 17) and replays with balance.mode 0. A save without "own_air_mode" was made before roadmap S1 (our pairs
// in the played raids, the enemy's learning and use of our corridors, its own belt on its damaged aircraft) and replays with
// own_air.mode 0.
// A save without "damage_mode" was made before roadmap S4 (a damaged aircraft repaired by its level, a played
// session's damaged aircraft on their own flights) and replays with damage.mode 0.
// A save without "light_mode" was made before roadmap S8 (the tuned theatre dated, the light's values from
// light.json: docs/LIGHT.md) and replays with light.mode 0, its theatre as it was then dated.
// A save without "air_fight_mode" was made before roadmap S3 (the abstract air fight's attacks told apart, the drag, the
// strikers' flares and chaff) and replays with air_fight.mode 0.
// A save whose "route_mode" is 1 was planned before roadmap S7 (a gate with no feature, our believed air bases in a
// leg's cost, the coarser lattice without a map, a played raid's navigation error, the routes as flown back) and
// replays with route.mode 1. A save without "learning_mode" was made before S7 (losses nobody saw explained, the
// sympathisers' word of our mobile batteries) and replays with learning.mode 0; one without "weather_mode" (S7, the
// weather by month) with weather.mode 0.
// A save without "radio_mode" was made before roadmap S6 (the abstract packages' calls heard by our posts, the intercept
// facts rebuilt on a load, our dummy traffic on our fighters' nets, the Teaball relay) and replays with radio.mode 0.
// An "opportunity_mode" of 2 was saved before a played session's strike flight owed its load to a target beyond the
// session's circle (opportunity_session.hpp, mode 3; 06_OPPORTUNITY.md section 3.4); it replays with mode 2. The played
// raids' outcomes are in the save, so the mode only reaches sessions played after the load.
// A save without "air_front_mode" was made before track F's F2.3 (the enemy's air front moved by sector by its air staff,
// docs/fronts/02_AIR_FRONT.md) and replays with air_front.mode 0, as it was played.
// A save without "ground_mode" was made before track F's F3.3 (the ground war at U0 moving the line of contact,
// docs/fronts/03_GROUND_WAR.md) and replays with ground.mode 0, as it was played. The ground war has no player action:
// a load rebuilds it by the replay.
// A save without "reach_mode" was made before roadmap 21.1 (the battery seen on the march under the enemy's air
// superiority) and replays with reach.mode 0.
// A save without "roles_mode" was made before roadmap 13.3 (the worth of what a loss would cut) and replays with
// roles.mode 0.
// A save without "rebuild_mode" was made before roadmap 13.5 (the division's engineer teams) and replays with
// rebuild.mode 0.
// A save without "analysts_mode" was made before our analysts said the enemy's war aim (13.1) and his double taps
// (18.3) and replays with analysts.mode 0: its journal as it was.
// A save without "ad_strategy_mode" was made before track F's F4.1 (our air defence commanders' sector priorities,
// docs/fronts/04_AIR_DEFENCE_STRATEGY.md) and replays with ad_strategy.mode 0, as it was played: the priorities are our
// side's pipeline's, rebuilt from the campaign's history on a load. From track F's F4.2 a save at ad_strategy.mode 1 holds
// our units' moves on orders ("unit_move": the unit, the order's key, where to, the hour it began, when it was heard, and
// whether the order source gave it inside a step): a load puts each back at its hour, with no order source needed. From
// F4.3 it holds the fighter regiment's duty by sector as its post heard it ("fighter_cover": the post, the order's key, the
// shares by sector, the hour, when heard, in a step or not), put back the same way; a save made before F4.3 has none and
// replays with the front's number in every sector, as it was played.
#pragma once

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/data.hpp"
#include "simcore/air_war/raid_scenario.hpp"
#include "simcore/json.hpp"

namespace simcore {
namespace airwar {

namespace save_detail {

using namespace jsonb;

inline json::Value Strings(const std::vector<std::string>& v) {
    json::Value a = Arr();
    for (const std::string& x : v) Push(a, Str(x));
    return a;
}
inline json::Value Ints(const std::vector<int>& v) {
    json::Value a = Arr();
    for (int x : v) Push(a, Num(x));
    return a;
}
inline json::Value Pairs(const std::vector<std::pair<std::string, double>>& v) {
    json::Value a = Arr();
    for (const auto& x : v) {
        json::Value p = Arr();
        Push(p, Str(x.first));
        Push(p, Num(x.second));
        Push(a, p);
    }
    return a;
}

inline json::Value PostureJson(const BatteryPosture& p) {
    json::Value o = Obj();
    Put(o, "emission", Num(p.emission));
    Put(o, "emcon_discipline", Num(p.emcon_discipline));
    Put(o, "radio_discipline", Num(p.radio_discipline));
    Put(o, "dummy_traffic", Bool(p.dummy_traffic));
    Put(o, "dummies", Num(p.dummies));
    Put(o, "decoy_mode", Str(p.decoy_mode));
    Put(o, "nets", Bool(p.nets));
    Put(o, "emplacement", Bool(p.emplacement));
    if (p.field_program) {
        Put(o,"field_program",Bool(true));
        Put(o,"field_order",Num(p.field_order));
        Put(o,"field_labour",Bool(p.field_labour));
        if (p.field_supply) {
            Put(o,"field_supply",Bool(true));
            Put(o,"field_used",Num(p.field_used));
        }
    }
    Put(o, "relocate_every_h", Num(p.relocate_every_h));
    Put(o, "fight_silent", Bool(p.fight_silent));
    return o;
}

inline json::Value OutcomeJson(const PackageOutcome& o) {
    json::Value v = Obj();
    Put(v, "package_id", Num(o.package_id));
    json::Value losses = Arr();
    for (const LossRecord& l : o.losses) {
        json::Value x = Obj();
        Put(x, "flight", Num(l.flight));
        Put(x, "by", Str(l.by));
        Put(x, "slot", Num(l.slot));
        if (!l.mount.empty()) Put(x,"mount",Str(l.mount));
        Put(x, "east_m", Num(l.where.x));
        Put(x, "north_m", Num(l.where.y));
        Put(x, "officer", Bool(l.officer));
        Put(x, "captured", Bool(l.captured));
        Put(x, "fighter", Bool(l.fighter));
        if (l.own_fire) Put(x, "own_fire", Bool(true));
        Push(losses, x);
    }
    Put(v, "losses", losses);
    Put(v, "damaged", Num(o.damaged));
    if (!o.damaged_list.empty()) {  // roadmap S4
        json::Value list = Arr();
        for (const PackageOutcome::DamagedRecord& d : o.damaged_list) {
            json::Value x = Obj();
            Put(x, "flight", Num(d.flight));
            Put(x, "heavy", Bool(d.heavy));
            Push(list, x);
        }
        Put(v, "damaged_list", list);
    }
    Put(v, "damage", Pairs(o.damage));
    Put(v, "destroyed", Strings(o.destroyed));
    Put(v, "decoys_hit", Strings(o.decoys_hit));
    Put(v, "hit_nothing", Bool(o.hit_nothing));
    if (!o.equipment_minor.empty()) Put(v,"equipment_minor",Strings(o.equipment_minor));
    if (!o.equipment_heavy.empty()) Put(v,"equipment_heavy",Strings(o.equipment_heavy));
    if (!o.equipment_disabled.empty()) Put(v,"equipment_disabled",Strings(o.equipment_disabled));
    Put(v, "radars_killed", Strings(o.radars_killed));
    Put(v, "radars_suppressed", Strings(o.radars_suppressed));
    Put(v, "emissions", Pairs(o.emissions));
    Put(v, "fired", Strings(o.fired));
    Put(v, "missiles_downed", Strings(o.missiles_downed));
    Put(v, "image_reports", Strings(o.image_reports));
    Put(v, "recce_seen", Strings(o.recce_seen));
    Put(v, "photos_lost_by", Strings(o.photos_lost_by));
    Put(v, "missiles_spent", Num(o.missiles_spent));
    std::vector<std::pair<std::string, double>> by;
    for (const auto& m : o.missiles_by) by.push_back({m.first, static_cast<double>(m.second)});
    Put(v, "missiles_by", Pairs(by));
    Put(v, "arms_fired", Num(o.arms_fired));
    json::Value uses=Arr();
    for (const auto& use:o.arm_use) {
        auto entry=Obj();Put(entry,"flight",Num(use.flight));Put(entry,"slot",Num(use.slot));
        Put(entry,"station",Num(use.station));Put(entry,"weapon",Str(use.weapon));Push(uses,entry);
    }
    Put(v,"arm_use",uses);
    Put(v, "our_fighters_lost", Strings(o.our_fighters_lost));
    Put(v, "air_fights", Num(o.air_fights));
    Put(v, "aborted", Bool(o.aborted));
    Put(v, "delivered", Bool(o.delivered));
    Put(v, "collateral", Num(o.collateral));
    Put(v, "notes", Strings(o.notes));
    Put(v, "released_flights", Ints(o.released_flights));
    Put(v, "aborted_flights", Ints(o.aborted_flights));
    if (!o.flown.empty()) {  // roadmap S7: an outcome without them reads as before
        json::Value flown = Arr();
        for (const PackageOutcome::FlownRecord& f : o.flown) {
            json::Value x = Obj();
            Put(x, "flight", Num(f.flight));
            Put(x, "east_m", Num(f.at.x));
            Put(x, "north_m", Num(f.at.y));
            Put(x, "t_h", Num(f.t_h));
            Push(flown, x);
        }
        Put(v, "flown", flown);
    }
    Put(v, "jettisoned_flights", Ints(o.jettisoned_flights));
    Put(v, "tanks_dropped", Num(o.tanks_dropped));
    Put(v, "stores_dropped", Num(o.stores_dropped));
    json::Value retasks = Arr();
    for (const RetaskRecord& r : o.retasks) {
        json::Value x = Obj();
        Put(x, "flight", Num(r.flight));
        Put(x, "kind", Str(r.kind));
        Put(x, "by", Str(r.by));
        Put(x, "t_s", Num(r.t_s));
        Push(retasks, x);
    }
    Put(v, "retasks", retasks);
    json::Value heard = Arr();
    for (const HeardRecord& h : o.heard) {
        json::Value x = Obj();
        Put(x, "post", Str(h.post));
        Put(x, "t_s", Num(h.t_s));
        Put(x, "kind", Str(h.kind));
        Put(x, "text", Str(h.text));
        Put(x, "understood", Bool(h.understood));
        Put(x, "fact", Str(h.fact));
        // Roadmap S6: what the campaign's pipeline rebuilds the facts from on a load.
        if (!h.chain_post.empty()) Put(x, "chain_post", Str(h.chain_post));
        if (h.h >= 0.0) {
            Put(x, "h", Num(h.h));
            Put(x, "written_h", Num(h.written_h));
            Put(x, "bearing_deg", Num(h.bearing_deg));
            Put(x, "precedence", Num(h.precedence));
            Put(x, "names_battery", Bool(h.names_battery));
        }
        Push(heard, x);
    }
    Put(v, "heard", heard);
    json::Value calls = Arr();
    for (const PackageOutcome::CallRecord& c : o.calls) {
        json::Value x = Obj();
        Put(x, "kind", Str(c.kind));
        Put(x, "from", Str(c.from));
        Put(x, "to", Str(c.to));
        Put(x, "net", Str(c.net));
        Put(x, "t_h", Num(c.t_h));
        Put(x, "lost", Bool(c.lost));
        Put(x, "heard", Bool(c.heard));
        Push(calls, x);
    }
    Put(v, "calls", calls);
    json::Value reports = Arr();
    for (const PackageOutcome::ReportRecord& r : o.reports) {
        json::Value x = Obj();
        Put(x, "flight", Num(r.flight));
        Put(x, "what", Str(r.what));
        Put(x, "east_m", Num(r.east_m));
        Put(x, "north_m", Num(r.north_m));
        Put(x, "sigma_m", Num(r.sigma_m));
        Put(x, "observed_h", Num(r.observed_h));
        Push(reports, x);
    }
    Put(v, "reports", reports);
    if (!o.opportunities.empty()) {
        json::Value opp = Arr();
        for (const PackageOutcome::OpportunityRecord& r : o.opportunities) {
            json::Value x = Obj();
            Put(x, "flight", Num(r.flight));
            Put(x, "t_h", Num(r.t_h));
            Put(x, "believed", Str(r.believed));
            Put(x, "east_m", Num(r.east_m));
            Put(x, "north_m", Num(r.north_m));
            Put(x, "act", Str(r.act));
            Put(x, "stopped", Str(r.stopped));
            Put(x, "why", Str(r.why));
            Put(x, "reported_in_flight", Bool(r.reported_in_flight));
            Put(x, "passes", Num(r.passes));
            Put(x, "claimed", Num(r.claimed));
            Put(x, "object", Str(r.object));
            Put(x, "truth", Str(r.truth));
            Put(x, "kills", Num(r.kills));
            Put(x, "misidentified", Bool(r.misidentified));
            Push(opp, x);
        }
        Put(v, "opportunities", opp);
    }
    Put(v, "truth_applied", Bool(o.truth_applied));
    Put(v, "played", Bool(o.played));
    Put(v, "reported", Bool(o.reported));
    Put(v, "reported_destroyed", Num(o.reported_destroyed));
    Put(v, "reported_missiles", Num(o.reported_missiles));
    Put(v, "reported_targets", Num(o.reported_targets));
    Put(v, "reported_arms", Num(o.reported_arms));
    Put(v, "report_due", Bool(o.report_due));
    return v;
}

// Readers: lenient about missing keys (defaults), strict about types.
class Reader {
public:
    std::string error;

    double Number(const json::Value& o, const char* key, double fallback = 0.0) {
        const json::Value* v = o.Find(key);
        if (v == nullptr) return fallback;
        if (!v->Is(json::Type::Number)) Bad(key, "a number");
        return v->number;
    }
    int Int(const json::Value& o, const char* key, int fallback = 0) {
        return static_cast<int>(std::llround(Number(o, key, fallback)));
    }
    bool Boolean(const json::Value& o, const char* key, bool fallback = false) {
        const json::Value* v = o.Find(key);
        if (v == nullptr) return fallback;
        if (!v->Is(json::Type::Bool)) Bad(key, "true or false");
        return v->boolean;
    }
    std::string String(const json::Value& o, const char* key, const std::string& fallback = std::string()) {
        const json::Value* v = o.Find(key);
        if (v == nullptr) return fallback;
        if (!v->Is(json::Type::String)) Bad(key, "a string");
        return v->string;
    }
    std::vector<std::string> Strings(const json::Value& o, const char* key) {
        std::vector<std::string> out;
        const json::Value* v = o.Find(key);
        if (v == nullptr) return out;
        if (!v->Is(json::Type::Array)) Bad(key, "a list");
        for (const json::Value& x : v->items) {
            if (!x.Is(json::Type::String)) Bad(key, "a list of strings");
            out.push_back(x.string);
        }
        return out;
    }
    std::vector<int> Ints(const json::Value& o, const char* key) {
        std::vector<int> out;
        const json::Value* v = o.Find(key);
        if (v == nullptr) return out;
        if (!v->Is(json::Type::Array)) Bad(key, "a list");
        for (const json::Value& x : v->items) {
            if (!x.Is(json::Type::Number)) Bad(key, "a list of numbers");
            out.push_back(static_cast<int>(std::llround(x.number)));
        }
        return out;
    }
    std::vector<std::pair<std::string, double>> Pairs(const json::Value& o, const char* key) {
        std::vector<std::pair<std::string, double>> out;
        const json::Value* v = o.Find(key);
        if (v == nullptr) return out;
        if (!v->Is(json::Type::Array)) Bad(key, "a list");
        for (const json::Value& x : v->items) {
            if (!x.Is(json::Type::Array) || x.items.size() != 2 || !x.items[0].Is(json::Type::String) || !x.items[1].Is(json::Type::Number)) {
                Bad(key, "a list of [id, number]");
                continue;
            }
            out.push_back({x.items[0].string, x.items[1].number});
        }
        return out;
    }

    BatteryPosture Posture(const json::Value& p) {
        BatteryPosture b;
        if (!p.Is(json::Type::Object)) {
            Bad("posture", "an object");
            return b;
        }
        b.emission = Number(p, "emission", b.emission);
        b.emcon_discipline = Number(p, "emcon_discipline", b.emcon_discipline);
        b.radio_discipline = Number(p, "radio_discipline", b.radio_discipline);
        b.dummy_traffic = Boolean(p, "dummy_traffic", b.dummy_traffic);
        b.dummies = Int(p, "dummies", b.dummies);
        b.decoy_mode = String(p, "decoy_mode", b.decoy_mode);
        b.nets = Boolean(p, "nets", b.nets);
        b.emplacement = Boolean(p, "emplacement", b.emplacement);
        b.field_program=Boolean(p,"field_program",false);
        b.field_order=std::clamp(Int(p,"field_order",0),0,5);
        b.field_labour=Boolean(p,"field_labour",false);
        b.field_supply=Boolean(p,"field_supply",false);
        b.field_used=std::max(0,Int(p,"field_used",0));
        b.relocate_every_h = Number(p, "relocate_every_h", b.relocate_every_h);
        b.fight_silent = Boolean(p, "fight_silent", b.fight_silent);
        return b;
    }

    PackageOutcome Outcome(const json::Value& v) {
        PackageOutcome o;
        if (!v.Is(json::Type::Object)) {
            Bad("outcome", "an object");
            return o;
        }
        o.package_id = Int(v, "package_id");
        if (const json::Value* ls = v.Find("losses")) {
            for (const json::Value& x : ls->items) {
                LossRecord l;
                l.flight = Int(x, "flight", -1);
                l.by = String(x, "by");
                l.slot = Int(x,"slot",0);
                l.mount=String(x,"mount");
                l.where = Vec3{Number(x, "east_m"), Number(x, "north_m"), 0.0};
                l.officer = Boolean(x, "officer");
                l.captured = Boolean(x, "captured");
                l.fighter = Boolean(x, "fighter");
                l.own_fire = Boolean(x, "own_fire");
                o.losses.push_back(l);
            }
        }
        o.damaged = Int(v, "damaged");
        if (const json::Value* list = v.Find("damaged_list")) {
            for (const json::Value& x : list->items) {
                PackageOutcome::DamagedRecord d;
                d.flight = Int(x, "flight", -1);
                d.heavy = Boolean(x, "heavy");
                o.damaged_list.push_back(d);
            }
        }
        o.damage = Pairs(v, "damage");
        o.destroyed = Strings(v, "destroyed");
        o.decoys_hit = Strings(v, "decoys_hit");
        o.hit_nothing = Boolean(v, "hit_nothing");
        if (v.Find("equipment_minor")) o.equipment_minor=Strings(v,"equipment_minor");
        if (v.Find("equipment_heavy")) o.equipment_heavy=Strings(v,"equipment_heavy");
        if (v.Find("equipment_disabled")) o.equipment_disabled=Strings(v,"equipment_disabled");
        o.radars_killed = Strings(v, "radars_killed");
        o.radars_suppressed = Strings(v, "radars_suppressed");
        o.emissions = Pairs(v, "emissions");
        o.fired = Strings(v, "fired");
        o.missiles_downed = Strings(v, "missiles_downed");
        if (v.Find("image_reports")) o.image_reports = Strings(v, "image_reports");
        o.recce_seen = Strings(v, "recce_seen");
        o.photos_lost_by = Strings(v, "photos_lost_by");
        o.missiles_spent = Int(v, "missiles_spent");
        for (const auto& m : Pairs(v, "missiles_by")) o.missiles_by.push_back({m.first, static_cast<int>(std::lround(m.second))});
        o.arms_fired = Int(v, "arms_fired");
        if (const auto* list=v.Find("arm_use")) for (const auto& item:list->items)
            o.arm_use.push_back({Int(item,"flight",-1),Int(item,"slot",0),Int(item,"station",-1),String(item,"weapon")});
        o.our_fighters_lost = Strings(v, "our_fighters_lost");
        o.air_fights = Int(v, "air_fights");
        o.aborted = Boolean(v, "aborted");
        o.delivered = Boolean(v, "delivered");
        o.collateral = Number(v, "collateral");
        o.notes = Strings(v, "notes");
        o.released_flights = Ints(v, "released_flights");
        o.aborted_flights = Ints(v, "aborted_flights");
        if (const json::Value* fs = v.Find("flown")) {
            for (const json::Value& x : fs->items) {
                PackageOutcome::FlownRecord f;
                f.flight = Int(x, "flight", -1);
                f.at = Vec3{Number(x, "east_m"), Number(x, "north_m"), 0.0};
                f.t_h = Number(x, "t_h");
                o.flown.push_back(f);
            }
        }
        o.jettisoned_flights = Ints(v, "jettisoned_flights");
        o.tanks_dropped = Int(v, "tanks_dropped");
        o.stores_dropped = Int(v, "stores_dropped");
        if (const json::Value* rs = v.Find("retasks")) {
            for (const json::Value& x : rs->items) {
                RetaskRecord r;
                r.flight = Int(x, "flight", -1);
                r.kind = String(x, "kind");
                r.by = String(x, "by");
                r.t_s = Number(x, "t_s");
                o.retasks.push_back(r);
            }
        }
        if (const json::Value* hs = v.Find("heard")) {
            for (const json::Value& x : hs->items) {
                HeardRecord h;
                h.post = String(x, "post");
                h.t_s = Number(x, "t_s");
                h.kind = String(x, "kind");
                h.text = String(x, "text");
                h.understood = Boolean(x, "understood");
                h.fact = String(x, "fact");
                h.chain_post = String(x, "chain_post");
                h.h = Number(x, "h", -1.0);
                h.written_h = Number(x, "written_h", -1.0);
                h.bearing_deg = Number(x, "bearing_deg", 0.0);
                h.precedence = Int(x, "precedence", 1);
                h.names_battery = Boolean(x, "names_battery", false);
                o.heard.push_back(h);
            }
        }
        if (const json::Value* cs = v.Find("calls")) {
            for (const json::Value& x : cs->items) {
                PackageOutcome::CallRecord c;
                c.kind = String(x, "kind");
                c.from = String(x, "from");
                c.to = String(x, "to");
                c.net = String(x, "net");
                c.t_h = Number(x, "t_h");
                c.lost = Boolean(x, "lost");
                c.heard = Boolean(x, "heard");
                o.calls.push_back(c);
            }
        }
        if (const json::Value* rs2 = v.Find("reports")) {
            for (const json::Value& x : rs2->items) {
                PackageOutcome::ReportRecord rr;
                rr.flight = Int(x, "flight", -1);
                rr.what = String(x, "what");
                rr.east_m = Number(x, "east_m");
                rr.north_m = Number(x, "north_m");
                rr.sigma_m = Number(x, "sigma_m");
                rr.observed_h = Number(x, "observed_h");
                o.reports.push_back(rr);
            }
        }
        if (const json::Value* os = v.Find("opportunities")) {
            for (const json::Value& x : os->items) {
                PackageOutcome::OpportunityRecord r;
                r.flight = Int(x, "flight", -1);
                r.t_h = Number(x, "t_h");
                r.believed = String(x, "believed");
                r.east_m = Number(x, "east_m");
                r.north_m = Number(x, "north_m");
                r.act = String(x, "act");
                r.stopped = String(x, "stopped");
                r.why = String(x, "why");
                r.reported_in_flight = Boolean(x, "reported_in_flight");
                r.passes = Int(x, "passes");
                r.claimed = Int(x, "claimed");
                r.object = String(x, "object");
                r.truth = String(x, "truth");
                r.kills = Int(x, "kills");
                r.misidentified = Boolean(x, "misidentified");
                o.opportunities.push_back(r);
            }
        }
        o.truth_applied = Boolean(v, "truth_applied");
        o.played = Boolean(v, "played", true);
        o.reported = Boolean(v, "reported");
        o.reported_destroyed = Int(v, "reported_destroyed");
        o.reported_missiles = Int(v, "reported_missiles");
        o.reported_targets = Int(v, "reported_targets");
        o.reported_arms = Int(v, "reported_arms");
        o.report_due = Boolean(v, "report_due");
        return o;
    }

private:
    void Bad(const char* key, const char* what) {
        if (error.empty()) error = std::string(key) + ": expected " + what;
    }
};

}  // namespace save_detail

// The campaign as save text. theatre_file and faction_file are relative to the data folder, as LoadAirWarData takes them.
inline std::string SaveCampaignJson(const AirCampaign& c, const std::string& theatre_file, const std::string& faction_file) {
    using namespace jsonb;
    json::Value root = Obj();
    Put(root, "save_version", Num(2));
    Put(root, "theatre_file", Str(theatre_file));
    Put(root, "faction_file", Str(faction_file));
    Put(root, "seed", Num(static_cast<double>(c.Seed())));
    Put(root, "route_mode", Num(c.Data().tuning.Get("route.mode")));
    Put(root, "c2_mode", Num(c.Data().tuning.Get("c2.mode")));
    Put(root, "opportunity_mode", Num(c.Data().tuning.Get("opportunity.mode")));
    Put(root, "hot_mode", Num(c.Data().tuning.Get("hot_phase.mode")));
    Put(root, "balance_mode", Num(c.Data().tuning.Get("balance.mode")));
    Put(root, "c2_live_mode", Num(c.Data().tuning.Get("c2.live_mode")));
    Put(root, "own_air_mode", Num(c.Data().tuning.Get("own_air.mode")));
    Put(root, "damage_mode", Num(c.Data().tuning.Get("damage.mode")));
    Put(root, "light_mode", Num(c.Data().tuning.Get("light.mode")));
    Put(root, "radio_mode", Num(c.Data().tuning.Get("radio.mode")));
    Put(root, "legacy_runway_actions", Num(static_cast<double>(c.Data().legacy_runway_actions)));
    Put(root, "legacy_recce_actions", Num(static_cast<double>(c.Data().legacy_recce_actions)));
    Put(root, "legacy_rockets_actions", Num(static_cast<double>(c.Data().legacy_rockets_actions)));
    Put(root, "legacy_reports_actions", Num(static_cast<double>(c.Data().legacy_reports_actions)));
    Put(root, "legacy_jamming_actions", Num(static_cast<double>(c.Data().legacy_jamming_actions)));
    Put(root, "air_fight_mode", Num(c.Data().tuning.Get("air_fight.mode")));
    json::Value shares = Obj();
    for (const auto& fit : c.Data().air_combat.fits) {
        if (!fit.alternate_fit.empty()) Put(shares, fit.id, Num(fit.alternate_share));
    }
    Put(root, "alternate_fit_shares", std::move(shares));
    json::Value sparrows = Obj();
    for (const auto& fit : c.Data().air_combat.fits) {
        if (fit.sparrow_count == 0) continue;
        json::Value stores = Obj();
        Put(stores, "count", Num(fit.sparrow_count));
        Put(stores, "aim7f_share", Num(fit.aim7f_share));
        Put(sparrows, fit.id, std::move(stores));
    }
    Put(root, "sparrow_loads", std::move(sparrows));
    Put(root, "learning_mode", Num(c.Data().tuning.Get("learning.mode")));
    Put(root, "weather_mode", Num(c.Data().tuning.Get("weather.mode")));
    Put(root,"routine_relief",Num(c.Data().routine_relief?1:0));
    Put(root,"adaptive_tasking",Num(c.Data().adaptive_tasking?1:0));
    Put(root,"pilot_mode",Num(c.Data().pilot_mode));
    Put(root,"fighter_coordination",Num(c.Data().fighter_coordination?1:0));
    Put(root,"recurrent_air",Num(c.Data().recurrent_air?1:0));
    Put(root, "reactive_flights", Num(c.Data().reactive_flights ? 1 : 0));
    Put(root, "arm_manifest_version", Num(c.Data().individual_arms ? 1 : 0));
    Put(root, "ground_paths", Num(c.Data().ground_paths ? 1 : 0));
    Put(root, "gap_response", Num(c.Data().gap_response ? 1 : 0));
    Put(root, "local_relief", Num(c.Data().local_relief ? 1 : 0));
    Put(root, "rear_tasking", Num(c.Data().rear_tasking ? 1 : 0));
    Put(root, "field_cycle", Num(c.Data().field_cycle ? 1 : 0));
    Put(root, "support_runs", Num(c.Data().support_runs ? 1 : 0));
    Put(root, "combined_arms", Num(c.Data().combined_arms ? 1 : 0));
    Put(root, "ground_frontages", Num(c.Data().ground_frontages ? 1 : 0));
    Put(root, "ground_manoeuvre", Num(c.Data().ground_manoeuvre ? 1 : 0));
    Put(root, "dispersed_fleets", Num(c.Data().dispersed_fleets ? 1 : 0));
    Put(root, "ground_vehicles", Num(c.Data().ground_vehicles ? 1 : 0));
    Put(root, "visual_errors", Num(c.Data().visual_errors ? 1 : 0));
    Put(root, "field_perception", Num(c.Data().field_perception ? 1 : 0));
    Put(root, "sector_reports", Num(c.Data().sector_reports ? 1 : 0));
    Put(root,"signal_service",Num(c.Data().signal_service?1:0));
    Put(root, "integrated_air", Num(c.Data().integrated_air ? 1 : 0));
    Put(root, "national_picture", Num(c.Data().national_picture ? 1 : 0));
    Put(root, "corroborate_sightings", Num(c.Data().corroborate_sightings ? 1 : 0));
    Put(root, "finite_battery_stock", Num(c.Data().finite_battery_stock ? 1 : 0));
    Put(root, "defence_recovery", Num(c.Data().defence_recovery ? 1 : 0));
    Put(root, "adaptive_defence", Num(c.Data().adaptive_defence ? 1 : 0));
    Put(root, "outer_air", Num(c.Data().outer_air ? 1 : 0));
    Put(root, "dynamic_identity", Num(c.Data().dynamic_identity ? 1 : 0));
    Put(root, "tactical_handoff", Num(c.Data().tactical_handoff ? 1 : 0));
    Put(root, "vector_discipline", Num(c.Data().vector_discipline ? 1 : 0));
    Put(root, "fishbed_upgrade", Num(c.Data().fishbed_upgrade ? 1 : 0));
    Put(root, "silent_intercepts", Num(c.Data().silent_intercepts ? 1 : 0));
    Put(root, "continuous_duty", Num(c.Data().continuous_duty ? 1 : 0));
    Put(root, "air_front_mode", Num(c.Data().tuning.Get("air_front.mode")));
    Put(root, "ground_mode", Num(c.Data().tuning.Get("ground.mode")));
    Put(root, "ad_strategy_mode", Num(c.Data().tuning.Get("ad_strategy.mode")));
    Put(root, "reach_mode", Num(c.Data().tuning.Get("reach.mode")));
    Put(root, "roles_mode", Num(c.Data().tuning.Get("roles.mode")));
    Put(root, "analysts_mode", Num(c.Data().tuning.Get("analysts.mode")));
    Put(root, "parking_mode", Num(c.Data().tuning.Get("logistics.parking_mode")));
    Put(root, "rebuild_mode", Num(c.Data().tuning.Get("rebuild.mode")));
    Put(root, "clock", Str(c.Clock()));
    json::Value actions = Arr();
    for (const CampaignAction& a : c.Actions()) {
        json::Value x = Obj();
        switch (a.kind) {
            case CampaignAction::Kind::Advance:
                Put(x, "kind", Str("advance"));
                Put(x, "until_h", Num(a.until_h));
                break;
            case CampaignAction::Kind::Relocate:
                Put(x, "kind", Str("relocate"));
                Put(x, "east_m", Num(a.to.x));
                Put(x, "north_m", Num(a.to.y));
                if (a.march_h > 0.0) Put(x, "march_h", Num(a.march_h));
                break;
            case CampaignAction::Kind::Skip:
                Put(x, "kind", Str("skip"));
                break;
            case CampaignAction::Kind::Complete:
                Put(x, "kind", Str("complete"));
                if (a.package_id >= 0) Put(x, "package_id", Num(a.package_id));
                Put(x, "end_h", Num(a.end_h));
                Put(x, "outcome", save_detail::OutcomeJson(a.outcome));
                break;
            case CampaignAction::Kind::Transmit: {
                Put(x, "kind", Str("transmit"));
                json::Value calls = Arr();
                for (const Transmission& t : a.calls) {
                    json::Value j = Obj();
                    Put(j, "h", Num(t.h));
                    Put(j, "intercept", Num(t.intercept));
                    Put(j, "key", Str(t.key));
                    if (t.extra) Put(j, "extra", Bool(true));
                    Push(calls, j);
                }
                Put(x, "calls", calls);
                break;
            }
            case CampaignAction::Kind::Take:
                Put(x, "kind", Str("take"));
                Put(x, "package_id", Num(a.package_id));
                break;
            case CampaignAction::Kind::Report:
                Put(x, "kind", Str("report"));
                Put(x, "package_id", Num(a.package_id));
                Put(x, "flight", Num(a.flight));
                Put(x, "what", Str(a.what));
                Put(x, "east_m", Num(a.to.x));
                Put(x, "north_m", Num(a.to.y));
                Put(x, "from_east_m", Num(a.from.x));
                Put(x, "from_north_m", Num(a.from.y));
                Put(x, "from_up_m", Num(a.from.z));
                Put(x, "sigma_m", Num(a.sigma_m));
                Put(x, "observed_h", Num(a.observed_h));
                break;
            case CampaignAction::Kind::PlotSlip:
                Put(x,"kind",Str("plot_slip"));Put(x,"slip",Str(a.what));
                Put(x,"east",Num(a.to.x));Put(x,"north",Num(a.to.y));
                Put(x,"from_east",Num(a.from.x));Put(x,"from_north",Num(a.from.y));
                Put(x,"observed",Num(a.observed_h));break;
            case CampaignAction::Kind::VehicleHit:
                Put(x,"kind",Str("vehicle_hit"));Put(x,"id",Str(a.what));Put(x,"by",Str(a.by));
                Put(x,"east",Num(a.to.x));Put(x,"north",Num(a.to.y));break;
            case CampaignAction::Kind::SupportPass:
                Put(x,"kind",Str("support_pass"));
                Put(x,"weapon",Str(a.what));
                Put(x,"dx",Num(a.from.x));Put(x,"dy",Num(a.from.y));
                Put(x,"east",Num(a.to.x));
                Put(x,"north",Num(a.to.y));
                Put(x,"by",Str(a.by));
                break;
            case CampaignAction::Kind::PostAttack:
                Put(x, "kind", Str("post_attack"));
                Put(x, "post", Str(a.what));
                Put(x, "by", Str(a.by));
                break;
            case CampaignAction::Kind::BatteryReport:
                Put(x, "kind", Str("battery_report"));
                Put(x, "package_id", Num(a.package_id));
                Put(x, "destroyed", Num(a.outcome.reported_destroyed));
                Put(x, "missiles", Num(a.outcome.reported_missiles));
                Put(x, "targets", Num(a.outcome.reported_targets));
                Put(x, "arms", Num(a.outcome.reported_arms));
                break;
            case CampaignAction::Kind::Flight:
                Put(x,"kind",Str("flight_line"));
                Put(x,"airframe",Num(a.flight));
                Put(x,"operation",Num(a.package_id));
                if (a.receiver >= 0) Put(x,"receiver",Num(a.receiver));
                Put(x,"quantity",Num(a.quantity));
                break;
            case CampaignAction::Kind::Issue:
                Put(x, "kind", Str("issue"));
                Put(x, "depot", Str(a.what));
                Put(x, "goods", Str(a.by));
                Put(x, "quantity", Num(a.quantity));
                break;
            case CampaignAction::Kind::OwnPost:
                Put(x, "kind", Str("own_post"));
                Put(x, "post", Str(a.what));
                Put(x, "stage", Str(a.by));
                Put(x, "east_m", Num(a.to.x));
                Put(x, "north_m", Num(a.to.y));
                break;
            case CampaignAction::Kind::UnitMove:
                Put(x, "kind", Str("unit_move"));
                Put(x, "unit", Str(a.what));
                Put(x, "key", Str(a.by));
                Put(x, "east_m", Num(a.to.x));
                Put(x, "north_m", Num(a.to.y));
                Put(x, "h", Num(a.until_h));
                Put(x, "heard_h", Num(a.observed_h));
                Put(x, "in_step", Bool(a.in_step));
                break;
            case CampaignAction::Kind::FighterCover: {
                Put(x, "kind", Str("fighter_cover"));
                Put(x, "post", Str(a.what));
                Put(x, "key", Str(a.by));
                json::Value sh = Arr();
                for (double v : a.shares) Push(sh, Num(v));
                Put(x, "shares", sh);
                Put(x, "h", Num(a.until_h));
                Put(x, "heard_h", Num(a.observed_h));
                Put(x, "in_step", Bool(a.in_step));
                break;
            }
        }
        Put(x, "posture", save_detail::PostureJson(a.posture));
        Push(actions, x);
    }
    Put(root, "actions", actions);
    return Dump(root, 1, 17);
}

// Load a campaign from save text: its data from data_dir, started from its seed, its actions replayed.
inline bool LoadCampaignJson(const std::string& text, const std::string& data_dir, AirCampaign& out, std::string* error = nullptr,
                             std::string* theatre_file = nullptr, std::string* faction_file = nullptr,
                             const std::shared_ptr<ReviewObserver>& review = {}) {
    json::Value root;
    std::string perr;
    if (!json::Parse(text, root, &perr)) {
        if (error != nullptr) *error = "the save doesn't parse: " + perr;
        return false;
    }
    save_detail::Reader r;
    const int version = r.Int(root, "save_version");
    if (version != 1 && version != 2) {  // 1: before roadmap B2 (the old route shapes, route.mode 0) and B5 (no raids taken by a session), replayed the same
        if (error != nullptr) *error = "save_version 1 or 2 expected";
        return false;
    }
    // The routes' mode it was planned with: a version 1 save, the old shapes.
    const double route_mode = version == 1 ? 0.0 : r.Number(root, "route_mode", 1.0);
    // And its command in the air (roadmap B5): a version 1 save, packages resolved whole at their first hour, no posts.
    const double c2_mode = version == 1 ? 0.0 : r.Number(root, "c2_mode", 1.0);
    // And its targets of opportunity (roadmap B6): a save made before them has no key, and replays without them.
    const double opportunity_mode = r.Number(root, "opportunity_mode", 0.0);
    // And its hot phase's planning (roadmap B11): a save made before it has no key, and replays as it was played.
    const double hot_mode = r.Number(root, "hot_mode", 0.0);
    // And the balance pass's changes (roadmap B14): a save made before them has no key, and replays as it was played.
    const double balance_mode = r.Number(root, "balance_mode", 0.0);
    // And the command live in the session (roadmap S2): a save made before it has no key, and replays as it was played.
    const double c2_live_mode = r.Number(root, "c2_live_mode", 0.0);
    // And our fighters (roadmap S1): a save made before them has no key, and replays as it was played.
    const double own_air_mode = r.Number(root, "own_air_mode", 0.0);
    // And the damaged aircraft repaired by their level (roadmap S4): a save made before it has no key, and replays as it was.
    const double damage_mode = r.Number(root, "damage_mode", 0.0);
    // And the light (roadmap S8): a save made before it has no key, and replays on its theatre as it was then dated.
    const double light_mode = r.Number(root, "light_mode", 0.0);
    // And the abstract air fight in detail (roadmap S3): a save made before it has no key, and replays as it was played.
    const double air_fight_mode = r.Number(root, "air_fight_mode", 0.0);
    // And the planner's learning and the weather by month (roadmap S7): a save made before them has no keys.
    const double learning_mode = r.Number(root, "learning_mode", 0.0);
    const double weather_mode = r.Number(root, "weather_mode", 0.0);
    // And the radio and intercept of roadmap S6: a save made before it has no key, and replays as it was played.
    const double radio_mode = r.Number(root, "radio_mode", 0.0);
    // And the enemy's air front by sector (track F, F2.3): a save made before it has no key, and replays as it was played.
    const double air_front_mode = r.Number(root, "air_front_mode", 0.0);
    // And the ground war (track F, F3.3): a save made before it has no key, and replays as it was played.
    const double ground_mode = r.Number(root, "ground_mode", 0.0);
    // And our air defence commanders' sector priorities (track F, F4.1): a save made before them has no key.
    const double ad_strategy_mode = r.Number(root, "ad_strategy_mode", 0.0);
    // And the battery seen on the march (roadmap 21.1): a save made before it has no key.
    const double reach_mode = r.Number(root, "reach_mode", 0.0);
    // And the worth of what a loss would cut (roadmap 13.3): a save made before it has no key.
    const double roles_mode = r.Number(root, "roles_mode", 0.0);
    // And our analysts' lines on the war's aim and the double taps (13.1, 18.3).
    const double analysts_mode = r.Number(root, "analysts_mode", 0.0);
    const double parking_mode = r.Number(root, "parking_mode", 0.0);
    const double rebuild_mode = r.Number(root, "rebuild_mode", 0.0);  // 13.5
    const std::string theatre = r.String(root, "theatre_file");
    const std::string faction = r.String(root, "faction_file");
    const unsigned seed = static_cast<unsigned>(r.Number(root, "seed", 1.0));
    std::vector<CampaignAction> actions;
    if (const json::Value* list = root.Find("actions")) {
        for (const json::Value& x : list->items) {
            CampaignAction a;
            const std::string kind = r.String(x, "kind");
            if (kind == "advance") {
                a.kind = CampaignAction::Kind::Advance;
                a.until_h = r.Number(x, "until_h");
            } else if (kind == "relocate") {
                a.kind = CampaignAction::Kind::Relocate;
                a.to = Vec3{r.Number(x, "east_m"), r.Number(x, "north_m"), 0.0};
                a.march_h = r.Number(x, "march_h");
            } else if (kind == "skip") {
                a.kind = CampaignAction::Kind::Skip;
            } else if (kind == "complete") {
                a.kind = CampaignAction::Kind::Complete;
                a.package_id = r.Int(x, "package_id", -1);
                a.end_h = r.Number(x, "end_h");
                if (const json::Value* o = x.Find("outcome")) a.outcome = r.Outcome(*o);
            } else if (kind == "transmit") {
                a.kind = CampaignAction::Kind::Transmit;
                if (const json::Value* calls = x.Find("calls")) {
                    for (const json::Value& j : calls->items) {
                        Transmission t;
                        t.h = r.Number(j, "h");
                        t.intercept = r.Number(j, "intercept", 1.0);
                        t.key = r.String(j, "key");
                        const json::Value* extra = j.Find("extra");
                        t.extra = extra != nullptr && extra->type == json::Type::Bool && extra->boolean;
                        a.calls.push_back(t);
                    }
                }
            } else if (kind == "take") {
                a.kind = CampaignAction::Kind::Take;
                a.package_id = r.Int(x, "package_id", -1);
            } else if (kind == "plot_slip") {
                a.kind=CampaignAction::Kind::PlotSlip;a.what=r.String(x,"slip");
                a.to={r.Number(x,"east",0.),r.Number(x,"north",0.),0.};
                a.from={r.Number(x,"from_east",0.),r.Number(x,"from_north",0.),0.};
                a.observed_h=r.Number(x,"observed",-1.);
            } else if (kind == "vehicle_hit") {
                a.kind=CampaignAction::Kind::VehicleHit;a.what=r.String(x,"id");a.by=r.String(x,"by");
                a.to={r.Number(x,"east",0.),r.Number(x,"north",0.),0.};
            } else if (kind == "support_pass") {
                a.kind = CampaignAction::Kind::SupportPass;
                a.what=r.String(x,"weapon","fab250");
                a.from={r.Number(x,"dx",0.),r.Number(x,"dy",0.),0.};
                a.to = {r.Number(x,"east",0.),r.Number(x,"north",0.),0.};
                a.by = r.String(x,"by");
            } else if (kind == "post_attack") {
                a.kind = CampaignAction::Kind::PostAttack;
                a.what = r.String(x, "post");
                a.by = r.String(x, "by");
            } else if (kind == "battery_report") {
                a.kind = CampaignAction::Kind::BatteryReport;
                a.package_id = r.Int(x, "package_id", -1);
                a.outcome.reported = true;
                a.outcome.reported_destroyed = r.Int(x, "destroyed", 0);
                a.outcome.reported_missiles = r.Int(x, "missiles", 0);
                a.outcome.reported_targets = r.Int(x, "targets", 0);
                a.outcome.reported_arms = r.Int(x, "arms", 0);
            } else if (kind == "flight_line") {
                a.kind = CampaignAction::Kind::Flight;
                a.flight = r.Int(x,"airframe",-1);
                a.package_id = r.Int(x,"operation",-1);
                a.receiver = r.Int(x,"receiver",-1);
                a.quantity = r.Int(x,"quantity",-1);
            } else if (kind == "issue") {
                a.kind = CampaignAction::Kind::Issue;
                a.what = r.String(x, "depot");
                a.by = r.String(x, "goods");
                a.quantity = r.Int(x, "quantity", 0);
            } else if (kind == "own_post") {
                a.kind = CampaignAction::Kind::OwnPost;
                a.what = r.String(x, "post");
                a.by = r.String(x, "stage");
                a.to = Vec3{r.Number(x, "east_m"), r.Number(x, "north_m"), 0.0};
            } else if (kind == "unit_move") {
                a.kind = CampaignAction::Kind::UnitMove;
                a.what = r.String(x, "unit");
                a.by = r.String(x, "key");
                a.to = Vec3{r.Number(x, "east_m"), r.Number(x, "north_m"), 0.0};
                a.until_h = r.Number(x, "h");
                a.observed_h = r.Number(x, "heard_h");
                a.in_step = r.Boolean(x, "in_step");
            } else if (kind == "fighter_cover") {
                a.kind = CampaignAction::Kind::FighterCover;
                a.what = r.String(x, "post");
                a.by = r.String(x, "key");
                if (const json::Value* sh = x.Find("shares")) {
                    for (const json::Value& v : sh->items) a.shares.push_back(v.number);
                }
                a.until_h = r.Number(x, "h");
                a.observed_h = r.Number(x, "heard_h");
                a.in_step = r.Boolean(x, "in_step");
            } else if (kind == "report") {
                a.kind = CampaignAction::Kind::Report;
                a.package_id = r.Int(x, "package_id", -1);
                a.flight = r.Int(x, "flight", -1);
                a.what = r.String(x, "what");
                a.to = Vec3{r.Number(x, "east_m"), r.Number(x, "north_m"), 0.0};
                a.from = Vec3{r.Number(x, "from_east_m"), r.Number(x, "from_north_m"), r.Number(x, "from_up_m")};
                a.sigma_m = r.Number(x, "sigma_m");
                a.observed_h = r.Number(x, "observed_h");
            } else {
                if (error != nullptr) *error = "unknown action '" + kind + "'";
                return false;
            }
            if (const json::Value* p = x.Find("posture")) a.posture = r.Posture(*p);
            actions.push_back(a);
        }
    }
    if (!r.error.empty()) {
        if (error != nullptr) *error = r.error;
        return false;
    }
    AirWarData data;
    if (!LoadAirWarData(data_dir, theatre, faction, data, error)) return false;
    data.tuning.values["route.mode"] = route_mode;
    data.tuning.values["c2.mode"] = c2_mode;
    data.tuning.values["opportunity.mode"] = opportunity_mode;
    data.tuning.values["hot_phase.mode"] = hot_mode;
    data.tuning.values["balance.mode"] = balance_mode;
    data.tuning.values["c2.live_mode"] = c2_live_mode;
    data.tuning.values["own_air.mode"] = own_air_mode;
    data.tuning.values["damage.mode"] = damage_mode;
    data.tuning.values["light.mode"] = light_mode;
    ApplyLightMode(data);
    // Replaying a legacy seed must reproduce the package selections and RNG draws that made its actions.
    const double old_actions = r.Number(root, "legacy_jamming_actions", static_cast<double>(actions.size()));
    if (old_actions < 0.0 || old_actions > static_cast<double>(actions.size()) || old_actions != std::floor(old_actions)) {
        if (error != nullptr) *error = "invalid legacy_jamming_actions";
        return false;
    }
    const double old_runways = r.Number(root,"legacy_runway_actions",static_cast<double>(actions.size()));
    if (old_runways < 0. || old_runways > static_cast<double>(actions.size()) || old_runways != std::floor(old_runways)) {
        if (error) *error = "invalid legacy_runway_actions";
        return false;
    }
    data.legacy_runway_actions = static_cast<std::size_t>(old_runways);
    data.legacy_jamming_actions = static_cast<std::size_t>(old_actions);
    const double old_recce = r.Number(root, "legacy_recce_actions", static_cast<double>(actions.size()));
    if (old_recce < old_actions || old_recce > static_cast<double>(actions.size()) || old_recce != std::floor(old_recce)) {
        if (error != nullptr) *error = "invalid legacy_recce_actions";
        return false;
    }
    data.legacy_recce_actions = static_cast<std::size_t>(old_recce);
    const double old_rockets = r.Number(root, "legacy_rockets_actions", static_cast<double>(actions.size()));
    if (old_rockets < old_recce || old_rockets > static_cast<double>(actions.size()) || old_rockets != std::floor(old_rockets)) {
        if (error != nullptr) *error = "invalid legacy_rockets_actions";
        return false;
    }
    data.legacy_rockets_actions = static_cast<std::size_t>(old_rockets);
    const double old_reports = r.Number(root, "legacy_reports_actions", static_cast<double>(actions.size()));
    if (old_reports < old_rockets || old_reports > static_cast<double>(actions.size()) || old_reports != std::floor(old_reports)) {
        if (error != nullptr) *error = "invalid legacy_reports_actions";
        return false;
    }
    data.legacy_reports_actions = static_cast<std::size_t>(old_reports);
    data.tuning.values["air_fight.mode"] = air_fight_mode;
    // Replay the original fleet mix even after tuning changes. Earlier saves had only baseline aircraft.
    const auto* shares = root.Find("alternate_fit_shares");
    if (shares && !shares->Is(json::Type::Object)) {
        if (error) *error = "alternate_fit_shares must be an object";
        return false;
    }
    for (auto& fit : data.air_combat.fits) {
        if (fit.alternate_fit.empty()) continue;
        fit.alternate_share = shares ? r.Number(*shares, fit.id.c_str()) : 0.0;
        if (!r.error.empty() || fit.alternate_share < 0.0 || fit.alternate_share > 1.0) {
            if (error) *error = "invalid alternate fit share for " + fit.id;
            return false;
        }
    }
    // A recording made before the Sparrow mix must keep the original era loads.
    const auto* sparrows = root.Find("sparrow_loads");
    if (sparrows && !sparrows->Is(json::Type::Object)) {
        if (error) *error = "sparrow_loads must be an object";
        return false;
    }
    for (auto& fit : data.air_combat.fits) {
        const auto* stores = sparrows ? sparrows->Find(fit.id) : nullptr;
        // A short-lived scenario gave the F-16A two AIM-7Ms. Only a save
        // explicitly recording that load may replay with it.
        const bool legacy_viper = fit.id == "f16a" && stores && !fit.sparrow_count;
        if (!fit.sparrow_count && !legacy_viper) continue;
        const double count = stores ? r.Number(*stores, "count", -1.0) : 0.0;
        const double share = stores ? r.Number(*stores, "aim7f_share", -1.0) : 0.0;
        if (!r.error.empty() || count < 0.0 || count > 4.0 || count != std::floor(count) ||
            (legacy_viper && count != 2.0) || share < 0.0 || share > 1.0 ||
            (share > 0.0 && (count == 0.0 || fit.aim7f_share == 0.0))) {
            if (error) *error = "invalid Sparrow load for " + fit.id;
            return false;
        }
        fit.sparrow_count = static_cast<int>(count);
        fit.aim7f_share = share;
    }
    data.tuning.values["learning.mode"] = learning_mode;
    data.tuning.values["weather.mode"] = weather_mode;
    data.tuning.values["radio.mode"] = radio_mode;
    data.routine_relief=r.Number(root,"routine_relief",0.)>0.;
    data.adaptive_tasking=r.Number(root,"adaptive_tasking",0.)>0.;
    data.recurrent_air=r.Number(root,"recurrent_air",0.)>0.;
    const double pilot_mode=r.Number(root,"pilot_mode",0.);
    if (!r.error.empty() || (pilot_mode!=0. && pilot_mode!=1. && pilot_mode!=2.)) {
        if (error) *error="Invalid pilot decision mode";
        return false;
    }
    data.pilot_mode=static_cast<int>(pilot_mode);
    data.fighter_coordination=r.Number(root,"fighter_coordination",0.)>0.;
    // Legacy campaigns replay from the original pool and eligible escort types.
    if (!data.fighter_coordination && data.faction.id=="nato") {
        const auto* front=data.theatre.FrontFor(data.faction.front);
        const auto scaled=[front](int base) {
            return std::max(1, static_cast<int>(std::lround(base*(front?front->force_scale:1.))));
        };
        for (auto& sq : data.faction.squadrons) {
            if (sq.id=="weasels_e" || sq.id=="rf4_sqn") sq.count=scaled(12);
            if (sq.id=="f16_wing") sq.count=scaled(36);
            if (sq.id=="f15_sqn") sq.count=scaled(18);
        }
        for (auto& type : data.faction.aircraft) if (type.id=="f4e")
            type.roles.erase(std::remove(type.roles.begin(),type.roles.end(),FlightRole::Escort),type.roles.end());
    }
    data.reactive_flights = r.Number(root,"reactive_flights",0.)>0.;
    data.individual_arms = r.Number(root, "arm_manifest_version", 0.) > 0.;
    data.ground_paths = r.Number(root, "ground_paths", 0.) > 0.;
    data.gap_response = r.Number(root, "gap_response", 0.) > 0.;
    data.local_relief = r.Number(root, "local_relief", 0.) > 0.;
    data.rear_tasking = r.Number(root, "rear_tasking", 0.) > 0.;
    data.field_cycle = r.Number(root, "field_cycle", 0.) > 0.;
    data.support_runs = r.Number(root, "support_runs", 0.) > 0.;
    data.combined_arms = r.Number(root, "combined_arms", 0.) > 0.;
    data.ground_frontages = r.Number(root, "ground_frontages", 0.) > 0.;
    data.ground_manoeuvre = r.Number(root, "ground_manoeuvre", 0.) > 0.;
    data.dispersed_fleets = r.Number(root, "dispersed_fleets", 0.) > 0.;
    data.ground_vehicles = r.Number(root, "ground_vehicles", 0.) > 0.;
    data.visual_errors = r.Number(root, "visual_errors", 0.) > 0.;
    data.field_perception = r.Number(root, "field_perception", 0.) > 0.;
    data.sector_reports = r.Number(root, "sector_reports", 0.) > 0.;
    data.signal_service=r.Number(root,"signal_service",0.)>0.;
    data.integrated_air = r.Number(root, "integrated_air", 0.) > 0.;
    data.national_picture = r.Number(root, "national_picture", 0.) > 0.;
    data.corroborate_sightings = r.Number(root, "corroborate_sightings", 0.) > 0.;
    data.finite_battery_stock = r.Number(root, "finite_battery_stock", 0.) > 0.;
    data.defence_recovery = r.Number(root, "defence_recovery", 0.) > 0.;
    data.adaptive_defence = r.Number(root, "adaptive_defence", 0.) > 0.;
    data.outer_air = r.Number(root, "outer_air", 0.) > 0.;
    data.dynamic_identity = r.Number(root, "dynamic_identity", 0.) > 0.;
    data.tactical_handoff = r.Number(root, "tactical_handoff", 0.) > 0.;
    data.vector_discipline = r.Number(root, "vector_discipline", 0.) > 0.;
    data.fishbed_upgrade = r.Number(root, "fishbed_upgrade", 0.) > 0.;
    if (!data.fishbed_upgrade) {
        // Reconstruct the original tail ordering, armament and sensor rules.
        for (auto& unit:data.air_combat.ours.regiments)
            if (unit.id=="fighter_rgt_2") unit.types={{"mig21mf",36}};
        for (auto& fit:data.air_combat.fits) if (fit.id.find("mig21")==0) {
            fit.command_link=false;
            if (fit.id=="mig21bis" && !fit.loads_by_year.empty() && fit.loads_by_year.back().from_year==1985)
                fit.loads_by_year.pop_back();
        }
        for (auto& sensor:data.sensors.sensors) {
            if (sensor.id=="rp22") sensor.cued_m=sensor.clutter_m=sensor.design_m=0.;
            if (sensor.id=="lazur_21") sensor.carriers.clear();
        }
    }
    data.silent_intercepts = r.Number(root, "silent_intercepts", 0.) > 0.;
    data.continuous_duty = r.Number(root, "continuous_duty", 0.) > 0.;
    data.tuning.values["air_front.mode"] = air_front_mode;
    data.tuning.values["ground.mode"] = ground_mode;
    data.tuning.values["ad_strategy.mode"] = ad_strategy_mode;
    data.tuning.values["reach.mode"] = reach_mode;
    data.tuning.values["roles.mode"] = roles_mode;
    data.tuning.values["analysts.mode"] = analysts_mode;
    data.tuning.values["logistics.parking_mode"] = parking_mode;
    data.tuning.values["rebuild.mode"] = rebuild_mode;
    AirCampaign c;

    if (!c.Init(data, seed, error)) return false;
    if (review) c.Observe(review);
    if (!c.Replay(actions, error)) return false;
    out = c;
    if (theatre_file != nullptr) *theatre_file = theatre;
    if (faction_file != nullptr) *faction_file = faction;
    return true;
}

}  // namespace airwar
}  // namespace simcore
