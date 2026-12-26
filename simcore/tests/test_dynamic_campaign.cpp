// The dynamic campaign testbed (docs/DYNAMIC_CAMPAIGN_TEST.md): its scenario round the capital, the random waves of
// simcore/air_war/test_waves.hpp flown by the runner (scenario "waves"), and what they give the presentation feed.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "simcore/air_war/air_combat.hpp"
#include "simcore/air_war/test_waves.hpp"
#include "simcore/ground_check.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"
#include "simcore/scenery/basic_models.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

std::shared_ptr<const WavesDef> LoadWaves() {
    auto w = std::make_shared<WavesDef>();
    std::string e;
    if (!LoadWavesFile(kData, "gameplay/test_waves.json", *w, &e)) std::printf("    %s\n", e.c_str());
    return w;
}

}  // namespace

SC_TEST("dynamic campaign: the scenario loads round the capital with every kind of our air defence and radar, S-60s aplenty") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/dynamic_campaign_test.json", kData, def, console, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(def.waves != nullptr && def.waves_file == "gameplay/test_waves.json");
    SC_EXPECT(def.npc_commander && def.has_battery && def.has_em && def.time_limit_s >= 4.0 * 3600.0 && !def.end_when_targets_gone &&
              !def.end_on_unit_hit);  // an ARM on the vehicle does not end the testbed
    std::set<std::string> systems;
    int s60 = 0;
    for (const ScenarioNeighbour& nb : def.neighbours) {
        systems.insert(nb.system);
        s60 += nb.system == "s60" ? 1 : 0;
        SC_EXPECT(nb.position.HorizontalLength() < 9000.0);  // in or by the city
    }
    for (const char* s : {"osa", "kub", "s75m2", "s125m1", "strela10", "strela1", "zsu234", "s60", "ks30", "zu23", "aaa", "manpads"}) {
        SC_EXPECT(systems.count(s) == 1);
    }
    SC_EXPECT(s60 >= 8);
    // Every one of them but the Osa batteries (the battery fire model's) shoots with its system's figures in the theatre.
    for (const ScenarioNeighbour& nb : def.neighbours) SC_EXPECT(def.waves->Defence(nb.system) != nullptr);
    // The search radars with a sourced range feed the regiment's picture: the P-15, P-18, P-19 and P-40.
    std::set<std::string> fed;
    for (const C2SourceDef& src : def.c2_sources) {
        if (src.id != "pu12") continue;
        for (const RegimentRadar& rr : src.feed) fed.insert(rr.type);
    }
    for (const char* t : {"p15", "p18", "p19", "p40"}) SC_EXPECT(fed.count(t) == 1);
    scenery::ModelLibrary lib;
    SC_EXPECT(scenery::LoadModelLibrary(kData + "/scenery/basic_models.json", lib, &e));
    std::set<std::string> models;
    for (const ScenarioScenery& s : def.scenery) {
        SC_EXPECT(lib.Find(s.model) != nullptr);
        models.insert(s.model);
    }
    for (const char* m : {"p14", "p15", "p18", "p19", "p40", "prv11"}) SC_EXPECT(models.count(m) == 1);
    // Our own types are drawn with models of the library (the loads by the effects, from the munitions library).
    for (const WaveFriendlyType& f : def.waves->friendly) SC_EXPECT(lib.Find(f.model) != nullptr);
}

SC_TEST("dynamic campaign: the waves bring every adversary's aircraft type round, and ours, each flight on a route") {
    const std::shared_ptr<const WavesDef> def = LoadWaves();
    SC_EXPECT(def->factions.size() == 4);
    FlatTerrain ground(100.0);
    const LocalFrame frame(GeoPoint::FromDegrees(47.42, 20.18, 100.0));
    WaveScene scene;
    scene.frame = &frame;
    scene.terrain = &ground;
    scene.defences = {Vec3{1000.0, 500.0, 0.0}, Vec3{-3000.0, 2000.0, 0.0}};
    scene.objects = {Vec3{-2000.0, -2000.0, 0.0}};
    em::EmLibrary signals;
    SC_EXPECT(em::LoadEmLibraryFile(kData+"/em/nato_1985.json",signals).ok);
    SC_EXPECT(em::LoadEmLibraryFile(kData+"/em/pact_1985.json",signals).ok);
    scene.em=&signals;
    std::map<std::string,std::string> armed;
    TestWaves waves(def, 7);
    SC_EXPECT(!waves.Due(0.0, 0) && waves.Due(def->first_wave_s, 0));
    SC_EXPECT(!waves.Due(def->first_wave_s + 1.0, def->max_airborne));  // the sky is full
    std::size_t types = 0;
    for (const FactionDef& f : def->factions) types += f.aircraft.size();
    double t = def->first_wave_s;
    int aircraft = 0, friends = 0, weapons = 0;
    std::set<std::string> ids;
    for (int i = 0; i < 60; ++i) {
        const Wave w = waves.Next(t, scene);
        SC_EXPECT(w.number == i + 1 && !w.flights.empty());
        for (const ScenarioTarget& a : w.aircraft) {
            ++aircraft;
            friends += a.friendly ? 1 : 0;
            weapons += a.weapon ? 1 : 0;  // cruise missiles
            if (a.arms.count>0) {
                const int index=signals.Arm(a.arms.weapon);
                SC_EXPECT(index>=0);
                if (index<0) continue;
                const auto& spec=signals.arms[static_cast<std::size_t>(index)];
                SC_EXPECT(a.arms.min_range_m==spec.min_range_m && a.arms.launch_range_m<=spec.max_range_m);
                SC_EXPECT(armed.emplace(a.flight,a.arms.weapon).first->second==a.arms.weapon);
            }
            SC_EXPECT(!a.waypoints.empty() && ids.insert(a.id).second);
            SC_EXPECT(a.behaviour.kind == TargetBehaviourDef::Kind::None || a.behaviour.waypoint_agl_m.size() == a.waypoints.size());
            SC_EXPECT(a.appear_at_s >= t);
        }
        t = waves.NextWaveS();
    }
    SC_EXPECT(waves.EnemyTypesFlown().size() == types);
    SC_EXPECT(waves.FriendlyTypesFlown().size() == def->friendly.size());
    SC_EXPECT(friends > 0 && friends < aircraft && weapons > 0 && !armed.empty());
}

SC_TEST("dynamic campaign S1: the waves' flights are live in the air fight; ours fly on the day's codes, our fighters with a fit") {
    const std::shared_ptr<const WavesDef> def = LoadWaves();
    AirCombatDef ac;
    std::string e;
    SC_EXPECT(LoadAirCombatFile(kData + "/air_war/air_combat.json", ac, &e));
    FlatTerrain ground(100.0);
    const LocalFrame frame(GeoPoint::FromDegrees(47.42, 20.18, 100.0));
    WaveScene scene;
    scene.frame = &frame;
    scene.terrain = &ground;
    scene.defences = {Vec3{1000.0, 500.0, 0.0}};
    int ours_fighting = 0, enemy_fighting = 0, escorts = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        TestWaves waves(def, seed);
        double t = def->first_wave_s;
        for (int i = 0; i < 25; ++i) {
            const Wave w = waves.Next(t, scene);
            std::map<std::string, const ScenarioTarget*> by_id;
            for (const ScenarioTarget& a : w.aircraft) by_id[a.id] = &a;
            std::set<std::string> in_fight;
            for (const WaveFighter& f : w.fight) {
                const auto it = by_id.find(f.target);
                SC_EXPECT(it != by_id.end() && in_fight.insert(f.target).second);
                if (it == by_id.end()) continue;
                const ScenarioTarget& a = *it->second;
                SC_EXPECT(!a.weapon && !a.decoy);           // no missile, drone decoy or salvo fights
                SC_EXPECT(a.friendly == (f.faction == "ours"));
                if (a.friendly) {
                    ++ours_fighting;
                    SC_EXPECT(f.role == "cap" || f.role == "intercept");
                    SC_EXPECT(ac.Fit(f.type) != nullptr);   // our fighters are armed (test_waves.json's "fit")
                } else {
                    ++enemy_fighting;
                    escorts += f.role == "escort" ? 1 : 0;
                    SC_EXPECT(f.role == "escort" || f.role == "strike");
                }
            }
            for (const ScenarioTarget& a : w.aircraft) {
                if (a.friendly) SC_EXPECT(a.iff_table);    // our pilots on the day's table, as the own_air codes have them
            }
            t = waves.NextWaveS();
        }
    }
    std::printf("    in the fight: %d of ours, %d of the enemy's (%d escorts)\n", ours_fighting, enemy_fighting, escorts);
    SC_EXPECT(ours_fighting > 0 && enemy_fighting > 0);
}

SC_TEST("dynamic campaign: a strike aircraft at its release range lets its load go, timed to land on its aim") {
    const std::shared_ptr<const WavesDef> def = LoadWaves();
    FlatTerrain ground(100.0);
    const LocalFrame frame(GeoPoint::FromDegrees(47.42, 20.18, 100.0));
    WaveScene scene;
    scene.frame = &frame;
    scene.terrain = &ground;
    scene.defences = {Vec3{1000.0, 500.0, 0.0}};
    TestWaves waves(def, 3);
    std::vector<ScenarioTarget> all;
    double t = def->first_wave_s;
    for (int i = 0; i < 40; ++i) {
        Wave w = waves.Next(t, scene);
        for (ScenarioTarget& a : w.aircraft) all.push_back(a);
        t = waves.NextWaveS();
    }
    // Far from any aim nothing is let go.
    const auto far = [](const std::string&, Vec3& p, Vec3& v) {
        p = Vec3{500000.0, 0.0, 300.0};
        v = Vec3{200.0, 0.0, 0.0};
        return true;
    };
    SC_EXPECT(waves.Releases(t, scene, far).empty());
    SC_EXPECT(!waves.WeaponsLoaded().empty());
    // Each carrier put over each of its waypoints in turn: a strike's aim is the one after its IP, a recce's the first.
    std::vector<WaveRelease> loads;
    for (int pass = 0; pass < 4; ++pass) {
        const auto over = [&](const std::string& id, Vec3& p, Vec3& v) {
            for (const ScenarioTarget& a : all) {
                if (a.id != id) continue;
                const std::size_t k = std::min(a.waypoints.size() - 1, static_cast<std::size_t>(pass));
                p = Vec3{a.waypoints[k].x, a.waypoints[k].y, 300.0};
                v = Vec3{150.0, 0.0, 0.0};
                return true;
            }
            return false;
        };
        for (WaveRelease& r : waves.Releases(t + 1.0, scene, over)) loads.push_back(r);
    }
    SC_EXPECT(!loads.empty() && waves.Drops() == static_cast<int>(loads.size()));
    std::set<std::string> deliveries;
    for (const WaveRelease& r : loads) {
        const WeaponDef* wd = def->weapons.Find(r.weapon);
        SC_EXPECT(wd != nullptr && r.count >= 1 && !r.carrier.empty());
        // On the ground, after a flight of 1-60 s (weapon_flight.hpp), by a delivery its weapon allows.
        SC_EXPECT(std::fabs(frame.AltitudeOf(r.impact) - 100.0) < 1.0);
        SC_EXPECT(r.impact_t_s >= r.t_s + 1.0 - 1e-9 && r.impact_t_s <= r.t_s + 60.0 + 1e-9);
        if (wd != nullptr && !wd->deliveries.empty()) {
            bool allowed = false;
            for (Delivery d : wd->deliveries) allowed = allowed || r.delivery == DeliveryName(d);
            SC_EXPECT(allowed);
        }
        deliveries.insert(r.delivery);
    }
    SC_EXPECT(deliveries.size() >= 2);
}

SC_TEST("dynamic campaign (S4): a fixed-wing aircraft's guns and rockets go from a pass flown on the override layer") {
    const std::shared_ptr<const WavesDef> def = LoadWaves();
    FlatTerrain ground(100.0);
    const LocalFrame frame(GeoPoint::FromDegrees(47.42, 20.18, 100.0));
    WaveScene scene;
    scene.frame = &frame;
    scene.terrain = &ground;
    scene.defences = {Vec3{1000.0, 500.0, 0.0}};
    TestWaves waves(def, 3);
    std::vector<ScenarioTarget> all;
    double t = def->first_wave_s;
    for (int i = 0; i < 40; ++i) {
        Wave w = waves.Next(t, scene);
        for (ScenarioTarget& a : w.aircraft) all.push_back(a);
        t = waves.NextWaveS();
    }
    // The override layer as the runner's: it takes every pass, and a pass is on until it is ended.
    std::map<std::string, int> taken, ended;
    TestWaves::PassControl pc;
    pc.fly = [&](const std::string& id, const PilotOverride& ov) {
        SC_EXPECT(ov.kind == PilotOverride::Kind::Attack);
        ++taken[id];
        return true;
    };
    pc.flying = [&](const std::string& id) { return ended[id] < taken[id]; };
    pc.end = [&](const std::string& id) { ++ended[id]; };
    // Each carrier flown level at 150 m straight at each of its waypoints in turn from 7 km out, at 200 m/s.
    std::vector<WaveRelease> loads;
    double now = t + 1.0;
    for (int k = 0; k < 4; ++k) {
        for (double s_m = 7000.0; s_m > -1000.0; s_m -= 200.0) {
            const auto at = [&](const std::string& id, Vec3& p, Vec3& v) {
                for (const ScenarioTarget& a : all) {
                    if (a.id != id) continue;
                    const Vec3& wp = a.waypoints[std::min(a.waypoints.size() - 1, static_cast<std::size_t>(k))];
                    p = Vec3{wp.x - s_m, wp.y, 250.0};
                    v = Vec3{200.0, 0.0, 0.0};
                    return true;
                }
                return false;
            };
            for (WaveRelease& r : waves.Releases(now, scene, at, &pc)) loads.push_back(r);
            now += 1.0;
        }
    }
    std::printf("    %d loads, %d of them from passes\n", waves.Drops(), waves.PassDrops());
    SC_EXPECT(waves.PassDrops() > 0 && waves.PassDrops() < waves.Drops());
    // Each pass's release is a gun or rockets let go inside its weapon's open-fire range, and its pass was ended.
    for (const WaveRelease& r : loads) {
        const WeaponDef* wd = def->weapons.Find(r.weapon);
        if (wd == nullptr || !wd->pass.present || taken[r.carrier] == 0) continue;
        SC_EXPECT(ended[r.carrier] >= 1);
        SC_EXPECT(r.delivery == DeliveryName(Delivery::Strafe) || r.delivery == DeliveryName(Delivery::GentleDive));
    }
}

SC_TEST("dynamic campaign: a defence's chance to bring an aircraft down on its pass is the raids' own, on its cover") {
    const std::shared_ptr<const WavesDef> def = LoadWaves();
    const DefenceDef* s125 = def->Defence("s125m1");
    const DefenceDef* s75 = def->Defence("s75m2");
    const DefenceDef* s60 = def->Defence("s60");
    SC_EXPECT(s125 != nullptr && s75 != nullptr && s60 != nullptr);
    if (s125 == nullptr || s75 == nullptr || s60 == nullptr) return;
    const TuningTable& tune = def->tuning;
    SC_EXPECT_NEAR(tune.Get("attrition.pass_scale"), 0.5, 1e-9);  // gameplay/air_war.json, not the defaults
    const Vec3 site{0.0, 0.0, 0.0};
    const double r = 22000.0;
    // At medium height through the middle from the edge: the whole chord, lethality x pass_scale = 0.25 x 0.5.
    SC_EXPECT_NEAR(WavePassKillChance(*s125, r, site, Vec3{-r, 0.0, 5000.0}, Vec3{250.0, 0.0, 0.0}, 5000.0, false, tune), 0.125, 1e-9);
    // Half way past the middle: a quarter of the chord is left.
    SC_EXPECT_NEAR(WavePassKillChance(*s125, r, site, Vec3{0.5 * r, 0.0, 5000.0}, Vec3{250.0, 0.0, 0.0}, 5000.0, false, tune),
                   0.125 * 0.25, 1e-9);
    // Too fast for it (560 m/s), and low under the S-75's cover (it has none low).
    SC_EXPECT(WavePassKillChance(*s125, r, site, Vec3{-r, 0.0, 5000.0}, Vec3{600.0, 0.0, 0.0}, 5000.0, false, tune) == 0.0);
    SC_EXPECT(WavePassKillChance(*s75, 40000.0, site, Vec3{-40000.0, 0.0, 200.0}, Vec3{250.0, 0.0, 0.0}, 200.0, false, tune) == 0.0);
    // An S-60 against a slow low flier: 0.07 x 0.5.
    SC_EXPECT_NEAR(WavePassKillChance(*s60, 6000.0, site, Vec3{-6000.0, 0.0, 300.0}, Vec3{200.0, 0.0, 0.0}, 300.0, false, tune), 0.035, 1e-9);
}

SC_TEST("dynamic campaign: the session keeps the waves coming, their loads strike, and the long gone leave the world") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/dynamic_campaign_test.json", kData, def, console, &e));
    if (def.waves == nullptr) return;
    ScenarioRunner r(std::move(def), std::move(console));
    const auto t0 = std::chrono::steady_clock::now();
    std::size_t most = 0;
    // The presentation feed, read as the game reads it (fx/events.hpp): the loads' releases and impacts, the cruise
    // missiles' warheads, the guns' passes.
    std::uint64_t cursor = 0;
    int releases = 0, impacts = 0, cruise = 0;
    std::set<std::string> guns, sams;
    int sam_launches = 0, sam_hits = 0, sam_misses = 0, sam_near = 0;
    int flak = 0, damaged = 0, jettisons = 0;  // the heavy guns' shells burst, an aircraft's damage risen (damage.hpp)
    std::set<std::string> defences;  // the neighbours the battery fire model does not fight
    for (const ScenarioNeighbour& nb : r.Def().neighbours) {
        if (!nb.fights) defences.insert(nb.id);
    }
    bool well_formed = true;
    std::map<std::string, double> released_at;
    while (r.Time() < 1800.0 && !r.Finished()) {
        r.Step(0.1);
        most = std::max(most, r.GetWorld().AircraftList().size());
        for (const fx::Event& ev : r.Fx().Since(cursor)) {
            if (ev.kind == fx::EventKind::WeaponRelease) {
                ++releases;
                jettisons += ev.delivery == "jettison" ? 1 : 0;
                released_at[ev.source] = ev.t_s;
                well_formed = well_formed && ev.end_t_s > ev.t_s && !ev.weapon.empty() && ev.world_id >= 0;
            } else if (ev.kind == fx::EventKind::WeaponImpact) {
                ++impacts;
                const auto it = released_at.find(ev.source);
                well_formed = well_formed && it != released_at.end() && ev.t_s > it->second;
            } else if (ev.kind == fx::EventKind::CruiseImpact) {
                ++cruise;
            } else if (ev.kind == fx::EventKind::SamLaunch && defences.count(ev.source) == 1) {
                ++sam_launches;
                sams.insert(ev.weapon);
                well_formed = well_formed && ev.end_t_s > ev.t_s && ev.world_id >= 0;
            } else if (ev.kind == fx::EventKind::SamEnd && defences.count(ev.source) == 1) {
                sam_hits += ev.end == fx::BurstEnd::Hit ? 1 : 0;
                sam_misses += ev.end == fx::BurstEnd::SelfDestruct ? 1 : 0;
                sam_near += ev.end == fx::BurstEnd::NearBurst ? 1 : 0;
            } else if (ev.kind == fx::EventKind::FlakBurst) {
                ++flak;
                well_formed = well_formed && ev.weapon == "ks30";
            } else if (ev.kind == fx::EventKind::AircraftDamaged) {
                ++damaged;
                well_formed = well_formed && ev.number > 0 && !ev.target.empty();
            } else if (ev.kind == fx::EventKind::GunPass) {
                guns.insert(ev.weapon);
                well_formed = well_formed && ev.end_t_s > ev.t_s && ev.number > 0;
            }
        }
        cursor = r.Fx().Last();
    }
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const TestWaves* w = r.Waves();
    if (r.Finished()) std::printf("    ended at %.0f s: %s\n", r.Time(), r.EndReason().c_str());
    SC_EXPECT(w != nullptr && !r.Finished());
    if (w == nullptr) return;
    std::printf("    30 min: %d waves, %d drops, %d impacts, %zu targets, at most %zu aircraft in the world, %.1f s wall\n", w->Waves(),
                w->Drops(), r.WeaponImpacts(), r.Def().targets.size(), most, wall);
    SC_EXPECT(w->Waves() >= 10);
    SC_EXPECT(w->Drops() > 0 && r.WeaponImpacts() > 0);
    std::printf("    the feed: %d releases, %d impacts, %d cruise missiles' warheads, gun passes from %zu kinds of gun\n", releases,
                impacts, cruise, guns.size());
    SC_EXPECT(releases == w->Drops() + jettisons && impacts > 0 && impacts <= releases && well_formed);
    SC_EXPECT(guns.count("s60") == 1 && guns.size() >= 3);
    // Our air defence round the capital fights: missiles from more than one kind of site, aircraft brought down.
    std::string kinds;
    for (const std::string& k : sams) kinds += " " + k;
    std::printf("    our defences: %d missiles launched (%d hit, %d missed) from%s; %d aircraft brought down by them\n", sam_launches,
                sam_hits, sam_misses, kinds.c_str(), r.DefenceKills());
    SC_EXPECT(sam_launches == r.DefenceLaunches() && sam_launches > 0 && sams.size() >= 2);
    SC_EXPECT(sam_hits + sam_misses + sam_near <= sam_launches);
    // Damage by chance (damage.hpp, aaa.hpp): the guns fire rounds, a few strike; the heavy guns' shells burst in the
    // sky, mostly to no effect; aircraft are damaged short of destroyed and some fly on.
    const int raised = r.DefenceDamaged("light") + r.DefenceDamaged("moderate") + r.DefenceDamaged("heavy");
    std::printf("    damage: %d rounds fired, %d struck, %d heavy shells burst; risen to light %d, moderate %d, heavy %d; %d missiles burst near, %d loads jettisoned\n",
                r.DefenceRoundsFired(), r.DefenceRoundHits(), r.DefenceShellBursts(), r.DefenceDamaged("light"), r.DefenceDamaged("moderate"),
                r.DefenceDamaged("heavy"), sam_near, jettisons);
    SC_EXPECT(r.DefenceRoundsFired() > 0 && r.DefenceRoundHits() < r.DefenceRoundsFired() / 10);
    // Light damage leaves an aircraft as it was: only moderate and heavy show in the feed.
    SC_EXPECT(flak == r.DefenceShellBursts() && raised > 0 && damaged > 0);
    SC_EXPECT(damaged <= r.DefenceDamaged("moderate") + r.DefenceDamaged("heavy"));
    SC_EXPECT(r.DefenceKills() > 0);
    // Roadmap S4: the guns and rockets of the fixed-wing waves are fired from passes flown on the override layer; a
    // damaged aircraft still flying has its g limit and thrust cut by its level (damage.json), and some go home escorted.
    int cut = 0, wrong = 0;
    for (const ScenarioTarget& t : r.Def().targets) {
        const AircraftDamage* dm = r.TargetDamage(t.id);
        if (dm == nullptr || (dm->level != DamageLevel::Moderate && dm->level != DamageLevel::Heavy) || !r.TargetAlive(t.id)) continue;
        const Aircraft* a = r.GetWorld().FindAircraft(r.TargetWorldId(t.id));
        if (a == nullptr || t.accel_mps2 <= 0.0) continue;
        ++cut;
        if (a->accel_mps2 >= t.accel_mps2 - 1e-9 || (t.max_load_g > 1.5 && a->max_load_g >= t.max_load_g - 1e-9)) ++wrong;
    }
    std::printf("    S4: %d of %d releases from passes; %d damaged flying on with their limits cut (%d not), %d escorts sent home\n",
                w->PassDrops(), w->Drops(), cut, wrong, r.DamagedEscorts());
    // Most fixed-wing guns and rockets in this half hour are jettisoned under fire before 6 km; the passes' own
    // releases are tested on their own (the next test).
    SC_EXPECT(w->PassDrops() <= w->Drops());
    SC_EXPECT(wrong == 0);
    SC_EXPECT(r.WavesAirborne() <= r.Def().waves->max_airborne + 40);  // a wave may come on top of a nearly full sky
    // The world holds what flies, not everything that has flown.
    SC_EXPECT(r.GetWorld().AircraftList().size() < r.Def().targets.size());
    bool friend_seen = false, enemy_seen = false;
    for (const ScenarioTarget& t : r.Def().targets) {
        friend_seen = friend_seen || t.friendly;
        enemy_seen = enemy_seen || (!t.friendly && !t.weapon);
    }
    SC_EXPECT(friend_seen && enemy_seen);
    // S1: the waves' flights joined the air fight under our GCI (the scenario's "air_fight" and "own_air").
    const AirFightSession* af = r.AirFight();
    SC_EXPECT(af != nullptr && af->FighterCount() > 0);
    if (af != nullptr) std::printf("    the air fight: %zu fighters, %zu kills, %d vectors sent\n", af->FighterCount(), af->Kills().size(), af->VectorsSent());
    const std::string d = r.Debrief();
    SC_EXPECT(d.find("wave 1") != std::string::npos && d.find("impact") != std::string::npos && d.find("destroyed by") != std::string::npos);
}

// The player's battery stands on open ground with sight along the attack directions (voenizdat_osa_1991 pp. 232-239,
// docs/campaign/11_BATTERY_LIFE_PROPOSAL.md "Main positions"), not among the capital's blocks of flats (roadmap R6): from
// each of battery 21's Osas, a 5 m antenna (data/em/osa_ak.json) sees over the ground, the woods and the buildings
// within 6 km at under half a degree in every direction. Sited in the dense core (1.2 km east, 0.9 km north) a ring of
// flats 285-400 m off masked up to 4.1 degrees (the worst over its four Osas, with the obstacle grid of the time, which
// stood each building 12.5 m wider), and a cruise missile 60 m up was hidden until it was inside the ring.
SC_TEST("dynamic campaign: battery 21's Osas see over the capital's roofs, sited on open ground at its edge") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/dynamic_campaign_test.json", kData, def, console, &e));
    if (!def.has_battery) return;
    std::vector<Vec3> osas{def.unit_position};
    for (const BatteryVehicleDef& v : def.battery_vehicles) {
        if (!v.own && v.kind == BatteryVehicleKind::Launcher) osas.push_back(v.start);
    }
    SC_EXPECT(osas.size() == 4u);
    ScenarioRunner r(std::move(def), std::move(console));
    const Terrain& t = r.GetWorld().GetTerrain();
    const double earth_m = kStandardRefractionK * wgs84::kMeanRadius;
    const double antenna_m = 5.0;  // test value: the SOC's height over the ground, as data/em/osa_ak.json gives it
    double worst_deg = -90.0;
    for (const Vec3& p : osas) {
        const double eye = t.HeightAt(p.x, p.y) + antenna_m;
        for (int az = 0; az < 360; az += 5) {
            const double a = DegToRad(static_cast<double>(az));
            for (double s = kObstacleSkipM; s <= 6000.0; s += 10.0) {
                const double x = p.x + s * std::sin(a), y = p.y + s * std::cos(a);
                const double top = t.HeightAt(x, y) + t.ObstacleHeightAt(x, y) - s * s / (2.0 * earth_m);
                worst_deg = std::max(worst_deg, RadToDeg(std::atan2(top - eye, s)));
            }
        }
    }
    std::printf("    worst mask from battery 21's Osas: %.2f deg\n", worst_deg);
    SC_EXPECT(worst_deg < 0.5);
}

// Roadmap R5, "nothing under the map": ten minutes of the testbed's waves, judged every five seconds against the ground
// the game draws (simcore/ground_check.hpp): no aircraft, weapon, missile or ground item under it, none flown into it.
SC_TEST("dynamic campaign: nothing is under the ground, and no aircraft flies into it") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/dynamic_campaign_test.json", kData, def, console, &e));
    if (def.waves == nullptr) return;
    ScenarioRunner r(std::move(def), std::move(console));
    int checks = 0;
    std::size_t listed = 0;
    double next_s = 0.0;
    while (r.Time() < 600.0 && !r.Finished()) {
        r.Step(0.1);
        if (r.Time() + 1e-9 < next_s) continue;
        next_s += 5.0;
        ++checks;
        for (const BelowGround& b : EntitiesOffGround(r)) {
            if (++listed <= 5) std::printf("    %s\n", b.Line().c_str());
        }
    }
    SC_EXPECT(checks >= 100);
    SC_EXPECT(listed == 0u);
    SC_EXPECT(r.TerrainStrikes() == 0);
}

SC_TEST("dynamic campaign (S7): a low strike's way to its IP goes round our rings and their margin; a ring round its ends is flown through") {
    // Placeholder rings: two 10 km rings across the way from (0, -60 km) to (0, 0), a third round the IP.
    const std::vector<Vec3> centres = {{2000.0, -40000.0, 0.0}, {-3000.0, -20000.0, 0.0}, {0.0, 1000.0, 0.0}};
    const std::vector<double> rings = {10000.0, 10000.0, 10000.0};
    const double margin = 3000.0;
    const Vec3 a{0.0, -60000.0, 0.0}, b{0.0, 0.0, 0.0};
    const std::vector<Vec3> turns = TestWaves::AroundRings(a, b, centres, rings, margin);
    std::vector<Vec3> way = {a};
    for (const Vec3& p : turns) way.push_back(p);
    way.push_back(b);
    // The least distance of the way's legs from each of the first two rings' centres, sampled every 100 m.
    double least[2] = {1e18, 1e18};
    for (std::size_t i = 0; i + 1 < way.size(); ++i) {
        const Vec3 d = way[i + 1] - way[i];
        const int n = 1 + static_cast<int>(std::hypot(d.x, d.y) / 100.0);
        for (int k = 0; k <= n; ++k) {
            const Vec3 p = way[i] + d * (static_cast<double>(k) / n);
            for (int c = 0; c < 2; ++c) least[c] = std::min(least[c], std::hypot(p.x - centres[static_cast<std::size_t>(c)].x, p.y - centres[static_cast<std::size_t>(c)].y));
        }
    }
    std::printf("    %zu turn points; the way's least distance from the two rings' centres %.1f and %.1f km\n", turns.size(), least[0] / 1000.0,
                least[1] / 1000.0);
    SC_EXPECT(!turns.empty() && turns.size() <= 3);
    SC_EXPECT(least[0] >= rings[0] && least[1] >= rings[1]);  // outside each ring (the margin is the planner's own slack)
    // The same every time (no draws), and nothing to go round with no rings.
    const std::vector<Vec3> again = TestWaves::AroundRings(a, b, centres, rings, margin);
    SC_EXPECT(again.size() == turns.size());
    for (std::size_t i = 0; i < again.size() && i < turns.size(); ++i) SC_EXPECT((again[i] - turns[i]).Length() < 1e-9);
    SC_EXPECT(TestWaves::AroundRings(a, b, {}, {}, margin).empty());
    SC_EXPECT(TestWaves::AroundRings(a, b, {centres[2]}, {rings[2]}, margin).empty());  // the IP's own ring
    // The data's rings and margin load.
    const std::shared_ptr<const WavesDef> w = LoadWaves();
    SC_EXPECT(w != nullptr && w->route_own_ring_m > 0.0 && w->route_margin_m > 0.0);
}
