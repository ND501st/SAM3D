// The enemy air command (simcore/air_war/, data/air_war/, docs/air_war/).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "simcore/air_war.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {

const std::string kData = SIMCORE_DATA_DIR;
const char* kFactions[] = {"rebels", "neutral", "warsaw_pact", "nato"};

AirWarData Load(const std::string& faction) {
    AirWarData d;
    std::string e;
    const bool ok = LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_" + faction + ".json", d, &e);
    if (!ok) std::printf("    %s\n", e.c_str());
    return d;
}

// Every package planned in the first `days` of a campaign.
std::vector<Package> PlanDays(const AirWarData& d, unsigned seed, double days, AirCampaign* out = nullptr) {
    AirCampaign c;
    c.Init(d, seed);
    while (c.Now() < days * 24.0) {
        if (c.Advance(days * 24.0)) c.SkipPlayerMission();
    }
    if (out != nullptr) *out = c;
    return c.Packages();
}

int CountAt(const std::vector<Package>& ps, DayPart part) {
    int n = 0;
    for (const Package& p : ps) n += p.part == part ? 1 : 0;
    return n;
}

}  // namespace

SC_TEST("air war: every faction loads with the theatre, the traits and the tuning; the staff is complete") {
    for (const char* f : kFactions) {
        AirWarData d;
        std::string e;
        SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia.json", std::string("air_war/faction_") + f + ".json", d, &e));
        if (!e.empty()) std::printf("    %s: %s\n", f, e.c_str());
        SC_EXPECT(d.faction.officers.size() >= 3);
        SC_EXPECT(!d.quirks.empty());
        SC_EXPECT(d.theatre.PlayerBattery() != nullptr);
        AirStaff staff;
        Rng rng(5);
        staff.Build(d, rng, 0.0);
        SC_EXPECT(staff.Holder(StaffRole::Commander) >= 0 && staff.Holder(StaffRole::Planner) >= 0 &&
                  staff.Holder(StaffRole::Intelligence) >= 0);
        // The Pact has a political officer; only factions with SEAD have an EW/SEAD officer.
        SC_EXPECT((staff.Holder(StaffRole::Political) >= 0) == (std::string(f) == "warsaw_pact"));
        SC_EXPECT((staff.Holder(StaffRole::Sead) >= 0) == AirStaff::HasSead(d.faction));
        for (const SquadronDef& s : d.faction.squadrons) {
            const AircraftType* a = d.faction.Aircraft(s.aircraft);
            SC_EXPECT(a != nullptr);
            if (a != nullptr && !a->drone) SC_EXPECT(staff.LeaderOf(s.id) >= 0);
        }
    }
}

SC_TEST("air war: the loaders refuse unknown keys, bad values and unknown quirks") {
    FactionDef f;
    std::string e;
    SC_EXPECT(!LoadFactionJson("{\"faction_id\": \"x\", \"nmae\": \"typo\"}", f, &e) && e.find("unknown key") != std::string::npos);
    TheatreDef t;
    SC_EXPECT(!LoadTheatreJson("{\"theatre_id\": \"t\", \"name\": \"n\", \"source\": \"sam3d\", \"confidence\": \"guess\"}", t, &e) &&
              e.find("confidence") != std::string::npos);
    TuningTable tt;
    SC_EXPECT(!LoadAirWarJson("{\"source\": \"sam3d\", \"confidence\": \"estimate\", \"utility\": {\"valu_weight\": 1}}", tt, &e,
                              [](airwar::detail::AirWarLoader& l, const json::Value& r, TuningTable& o) { return l.LoadTuning(r, o); }) &&
              e.find("unknown tuning value") != std::string::npos);
    std::vector<QuirkDef> q;
    SC_EXPECT(!LoadAirWarJson("{\"source\": \"sam3d\", \"confidence\": \"estimate\", \"quirks\": [{\"id\": \"a\", \"name\": \"a\", "
                              "\"description\": \"d\", \"signature\": \"s\", \"intel_hint\": \"h\", \"effects\": {\"pref_noon\": 1}}]}",
                              q, &e, [](airwar::detail::AirWarLoader& l, const json::Value& r, std::vector<QuirkDef>& o) { return l.LoadQuirks(r, o); }) &&
              e.find("unknown effect") != std::string::npos);
    // Every number the code reads is in the balance file (so the file documents them all).
    TuningTable full;
    SC_EXPECT(LoadTuningFile(kData + "/gameplay/air_war.json", full, &e));
    for (const auto& kv : TuningTable::Defaults()) {
        if (full.values.count(kv.first) == 0) std::printf("    missing from data/gameplay/air_war.json: %s\n", kv.first.c_str());
        SC_EXPECT(full.values.count(kv.first) == 1);
    }
}

SC_TEST("air war: an ARM carrier fires the missile in service by the war's year (the F-4G: Standard ARM, then HARM)") {
    const AirWarData d = Load("nato");
    SC_EXPECT(d.theatre.year == 1985);
    const AircraftType* f4g = d.faction.Aircraft("f4g");
    SC_EXPECT(f4g != nullptr);
    if (f4g == nullptr) return;
    SC_EXPECT(f4g->ArmEm(1968).empty());  // before first issue
    SC_EXPECT(f4g->ArmEm(1985) == "agm78b_class_standard_arm");
    SC_EXPECT(f4g->ArmEm(1986) == "agm78b_class_standard_arm");
    SC_EXPECT(f4g->ArmEm(1987) == "agm88a_class_harm");
    SC_EXPECT(f4g->ArmEm(1991) == "agm88a_class_harm");
    const AircraftType* f4e = d.faction.Aircraft("f4e");
    SC_EXPECT(f4e != nullptr && f4e->arm_em_by_year.empty() && f4e->ArmEm(1985) == "agm45_class_shrike");
    // Every missile named is in the EM library.
    em::EmLibrary lib;
    SC_EXPECT(em::LoadEmLibraryFile(kData + "/em/nato_1985.json", lib).ok);
    for (const auto& e : f4g->arm_em_by_year) SC_EXPECT(lib.Arm(e.first) >= 0);
    // The loader refuses years out of order and a list on a type without ARMs (the NATO file with one thing changed).
    std::ifstream in(kData + "/air_war/faction_nato.json", std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto changed = [&](const std::string& from, const std::string& to) {
        std::string t = text;
        const std::size_t at = t.find(from);
        SC_EXPECT(at != std::string::npos);
        if (at != std::string::npos) t.replace(at, from.size(), to);
        return t;
    };
    FactionDef f;
    std::string e;
    SC_EXPECT(LoadFactionJson(text, f, &e));
    SC_EXPECT(!LoadFactionJson(changed("[[\"agm78b_class_standard_arm\", 1969], [\"agm88a_class_harm\", 1987]]",
                                       "[[\"agm78b_class_standard_arm\", 1987], [\"agm88a_class_harm\", 1969]]"), f, &e) &&
              e.find("rising order") != std::string::npos);
    SC_EXPECT(!LoadFactionJson(changed("\"arms\": 2, \"arm_range_km\": 18, \"arm_memory\": true,", "\"arm_memory\": true,"), f, &e) &&
              e.find("ARM carrier") != std::string::npos);
}

SC_TEST("air war: a campaign replays exactly for a seed, and differs for another") {
    const AirWarData d = Load("warsaw_pact");
    AirCampaign a, b, c;
    PlanDays(d, 11, 2.0, &a);
    PlanDays(d, 11, 2.0, &b);
    PlanDays(d, 12, 2.0, &c);
    SC_EXPECT(a.Journal().size() == b.Journal().size());
    bool same = a.Journal().size() == b.Journal().size();
    for (std::size_t i = 0; same && i < a.Journal().size(); ++i) same = a.Journal()[i].text == b.Journal()[i].text;
    SC_EXPECT(same);
    bool differs = a.Journal().size() != c.Journal().size();
    for (std::size_t i = 0; !differs && i < a.Journal().size(); ++i) differs = a.Journal()[i].text != c.Journal()[i].text;
    SC_EXPECT(differs);
}

SC_TEST("air war: the planner's habits show in the raids (dawn raider vs dusk raider)") {
    AirWarData d = Load("nato");
    // Make the planner's habit strong and the only one.
    auto set_planner = [&](const char* quirk) {
        for (OfficerDef& o : d.faction.officers) {
            if (o.role == StaffRole::Planner) o.quirks = {quirk};
        }
    };
    set_planner("dawn_raider");
    for (QuirkDef& q : d.quirks) {
        if (q.id == "dawn_raider") q.effects["pref_dawn"] = 4.0;
        if (q.id == "dusk_raider") q.effects["pref_dusk"] = 4.0;
    }
    const std::vector<Package> dawn = PlanDays(d, 3, 3.0);
    set_planner("dusk_raider");
    const std::vector<Package> dusk = PlanDays(d, 3, 3.0);
    std::printf("    dawn raider: %d of %zu at dawn; dusk raider: %d of %zu at dusk\n", CountAt(dawn, DayPart::Dawn), dawn.size(),
                CountAt(dusk, DayPart::Dusk), dusk.size());
    SC_EXPECT(CountAt(dawn, DayPart::Dawn) > CountAt(dawn, DayPart::Dusk));
    SC_EXPECT(CountAt(dusk, DayPart::Dusk) > CountAt(dusk, DayPart::Dawn));
}

SC_TEST("air war (16.4): each faction's packages as its file has them: the neutral without jammers or SEAD, the Pact's recce ahead, NATO's decoys first") {
    const auto at_target = [](const Flight& f) {
        for (const RoutePoint& r : f.route) {
            if (r.tag == "target") return r.t_h;
        }
        return -1.0;
    };
    const auto first_main = [&](const Package& p) {  // the main flights' earliest time over the target
        double t = 1e18;
        for (const Flight& f : p.flights) {
            const double ft = at_target(f);
            if ((f.role == FlightRole::Strike || f.role == FlightRole::Dead) && ft >= 0.0) t = std::min(t, ft);
        }
        return t;
    };
    int neutral = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        for (const Package& p : PlanDays(Load("neutral"), seed, 3.0)) {
            ++neutral;
            SC_EXPECT(!p.Has(FlightRole::Sead) && !p.Has(FlightRole::Jammer) && !p.Has(FlightRole::Decoy));
        }
    }
    int strikes = 0, led = 0, led_ahead = 0;
    const AirWarData pact = Load("warsaw_pact");
    for (unsigned seed = 1; seed <= 8; ++seed) {
        for (const Package& p : PlanDays(pact, seed, 2.0)) {
            if (p.kind != MissionKind::Strike) continue;
            ++strikes;
            for (const Flight& f : p.flights) {
                if (f.role != FlightRole::Recce || at_target(f) < 0.0) continue;
                ++led;
                led_ahead += at_target(f) < first_main(p) ? 1 : 0;
                break;
            }
        }
    }
    int dead = 0, decoyed = 0, decoys_first = 0;
    const AirWarData nato = Load("nato");
    for (unsigned seed = 1; seed <= 8; ++seed) {
        for (const Package& p : PlanDays(nato, seed, 2.0)) {
            if (p.kind != MissionKind::Dead) continue;
            ++dead;
            for (const Flight& f : p.flights) {
                if (f.role != FlightRole::Decoy || at_target(f) < 0.0) continue;
                ++decoyed;
                decoys_first += at_target(f) < first_main(p) ? 1 : 0;
                break;
            }
        }
    }
    std::printf("    neutral %d packages; the Pact's strikes %d, %d with a recce lead (%d ahead of the strikers); NATO's DEAD %d, %d with decoys (%d first)\n",
                neutral, strikes, led, led_ahead, dead, decoyed, decoys_first);
    SC_EXPECT(neutral > 0 && strikes > 0 && led > 0 && led_ahead == led && dead > 0 && decoyed > 0 && decoys_first == decoyed);
}

SC_TEST("air war: each adversary flies its own kind of war") {
    // Rebels: no SEAD, no DEAD, no jammers; small packages; only light aircraft and helicopters.
    {
        const std::vector<Package> ps = PlanDays(Load("rebels"), 2, 4.0);
        SC_EXPECT(!ps.empty());
        for (const Package& p : ps) {
            SC_EXPECT(p.kind != MissionKind::Dead && p.kind != MissionKind::Hunter);
            SC_EXPECT(!p.Has(FlightRole::Sead) && !p.Has(FlightRole::Jammer));
            SC_EXPECT(p.Aircraft() <= 4);
        }
    }
    // Neutral: nothing deeper than its depth limit, nothing banned.
    {
        const AirWarData d = Load("neutral");
        const std::vector<Package> ps = PlanDays(d, 2, 5.0);
        const FrontDef* front = d.theatre.FrontFor("neutral");
        for (const Package& p : ps) {
            SC_EXPECT(DistanceToLine(front->line, p.target_pos) <= d.faction.politics.max_depth_m + 1.0);
            const TheatreObject* o = d.theatre.Find(p.target_object);
            if (o != nullptr) SC_EXPECT(o->kind != ObjectKind::City && o->kind != ObjectKind::PowerPlant && o->kind != ObjectKind::Headquarters);
        }
    }
    // NATO: most DEAD packages carry SEAD (one against a radar with no SAM known on its way goes without), and so does a
    // strike whose route meets a radar threat it knows of (one on a depot behind the lines, or loosing stand-off weapons
    // short of the target's own SAM, goes without); packages carry jamming; power plants and towns are off limits at the
    // start. Judged over sixteen campaigns: a strike that meets a known radar is rare (some 3 in 100 strikes over 24
    // seeds), so four campaigns could hold none.
    {
        const AirWarData nato = Load("nato");
        std::vector<Package> ps;
        for (unsigned seed = 1; seed <= 16; ++seed) {
            const std::vector<Package> one = PlanDays(nato, seed, 2.0);
            ps.insert(ps.end(), one.begin(), one.end());
        }
        int dead = 0, dead_sead = 0, strike = 0, strike_sead = 0, strike_no_arms = 0, with_jam = 0;
        for (const Package& p : ps) {
            if (p.kind != MissionKind::Dead && p.kind != MissionKind::Strike) continue;
            const bool dk = p.kind == MissionKind::Dead;
            (dk ? dead : strike) += 1;
            (dk ? dead_sead : strike_sead) += p.Has(FlightRole::Sead) ? 1 : 0;
            with_jam += p.Has(FlightRole::Jammer) ? 1 : 0;
            SC_EXPECT(p.target_label.find("power station") == std::string::npos);
            for (const std::string& w : p.rationale) strike_no_arms += !dk && w == "no ARMs to spare for SEAD" ? 1 : 0;
        }
        std::printf("    NATO DEAD packages %d (with SEAD %d), strikes %d (with SEAD %d, %d with none for want of ARMs), with jamming %d\n", dead,
                    dead_sead, strike, strike_sead, strike_no_arms, with_jam);
        SC_EXPECT(dead > 0 && dead_sead * 2 > dead && with_jam > 0);
        // A strike past a known radar takes SEAD, unless the DEAD packages have the ARMs (if none does, a few strikes'
        // reasons are printed to show why).
        if (strike_sead == 0 && strike_no_arms == 0) {
            int shown = 0;
            for (const Package& p : ps) {
                if (p.kind != MissionKind::Strike || shown++ >= 3) continue;
                std::printf("    strike on %s:", p.target_label.c_str());
                for (const std::string& w : p.rationale) std::printf(" [%s]", w.c_str());
                std::printf("\n");
            }
        }
        SC_EXPECT(strike_sead > 0 || strike_no_arms > 0);
    }
    // The Pact: the opening air operation goes for airfields, command posts and radars, its strike groups in massed
    // blows (the hunters, scouts and decoys around them fly in pairs). Judged over eight campaigns: one campaign's first
    // day is a few dozen packages, and a platform's maths library sends it down its own path (on Windows the seeds give
    // 30-54% on those targets and 62-95% of the blows in massed groups; over eight, 41% and 77%).
    {
        const AirWarData pact = Load("warsaw_pact");
        int first = 0, aimed = 0, blows = 0, big = 0;
        for (unsigned seed = 1; seed <= 8; ++seed) {
            const int f0 = first, a0 = aimed, b0 = blows, g0 = big;
            for (const Package& p : PlanDays(pact, seed, 1.0)) {
                ++first;
                const std::string& l = p.target_label;
                aimed += (l.find("air base") != std::string::npos || l.find("command post") != std::string::npos ||
                          l.find("Radar") != std::string::npos || l.find("radar") != std::string::npos ||
                          l.find("battalion") != std::string::npos || l.find("headquarters") != std::string::npos)
                             ? 1
                             : 0;
                if (p.kind != MissionKind::Strike && p.kind != MissionKind::Dead) continue;
                ++blows;
                big += p.Aircraft() >= 6 ? 1 : 0;
            }
            std::printf("    Pact day 1, seed %u: %d packages, %d on air bases, command posts and radars; %d blows, %d massed\n", seed,
                        first - f0, aimed - a0, blows - b0, big - g0);
        }
        std::printf("    Pact day 1, eight campaigns: %d packages, %d on air bases, command posts and radars; %d strike and DEAD packages, %d of six aircraft or more\n",
                    first, aimed, blows, big);
        SC_EXPECT(first > 0 && aimed * 10 >= first * 3 && blows > 0 && big * 3 >= blows * 2);
    }
}

SC_TEST("air war: intelligence ages: a mobile fix spreads and fades, a fixed one stays") {
    const AirWarData d = Load("nato");
    IntelPicture pic;
    IntelReport mob;
    mob.arrive_h = 0.0;
    mob.object_id = "osa_21";
    mob.kind = ObjectKind::SamSite;
    mob.sigma_m = 300.0;
    mob.exists = 0.9;
    IntelReport fix = mob;
    fix.object_id = "kesmark_road_bridge";
    fix.kind = ObjectKind::Bridge;
    pic.Queue(mob);
    pic.Queue(fix);
    pic.Deliver(0.0, 0.5);
    for (int h = 0; h < 24; ++h) pic.Decay(1.0, d.tuning);
    const IntelEntry* m = pic.Find("osa_21");
    const IntelEntry* f = pic.Find("kesmark_road_bridge");
    SC_EXPECT(m != nullptr && f != nullptr);
    SC_EXPECT(m->sigma_m > 10000.0 && m->exists < 0.5);
    SC_EXPECT_NEAR(f->sigma_m, 300.0, 1.0);
    SC_EXPECT_NEAR(f->exists, 0.9, 1e-9);
    // A pilot's claim that a target is destroyed is believed less by sceptical analysts.
    IntelPicture a, b;
    for (IntelPicture* p : {&a, &b}) {
        p->Queue(fix);
        p->Deliver(0.0, 0.5);
    }
    IntelReport claim = fix;
    claim.arrive_h = 1.0;
    claim.observed_h = 1.0;
    claim.function = 0.0;
    claim.claim_destroyed = true;
    a.Queue(claim);
    b.Queue(claim);
    a.Deliver(1.0, 0.1);
    b.Deliver(1.0, 0.9);
    SC_EXPECT(a.Find("kesmark_road_bridge")->function < b.Find("kesmark_road_bridge")->function);
}

SC_TEST("air war: a battery that radiates is found; one that keeps silent and moves is not") {
    AirWarData d = Load("nato");
    for (TheatreObject& o : d.theatre.objects) {
        if (o.player) o.prior_known = 0.0;
    }
    double loud = 0.0, quiet = 0.0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        AirCampaign c;
        c.Init(d, seed);
        c.Posture().emission = 0.8;
        c.Posture().radio_discipline = 0.1;
        while (c.Now() < 36.0) {
            if (c.Advance(36.0)) c.SkipPlayerMission();
        }
        loud += c.EnemyKnowledgeOfBattery();
        AirCampaign s;
        s.Init(d, seed);
        s.Posture().emission = 0.0;
        s.Posture().radio_discipline = 1.0;
        s.Posture().relocate_every_h = 10.0;
        while (s.Now() < 36.0) {
            if (s.Advance(36.0)) s.SkipPlayerMission();
        }
        quiet += s.EnemyKnowledgeOfBattery();
    }
    std::printf("    enemy's knowledge of the battery after 36 h: radiating %.2f, silent and moving %.2f (sum of 4 seeds)\n", loud, quiet);
    SC_EXPECT(loud > quiet + 0.5);
}

SC_TEST("air war: an ARM without memory misses a radar that switched off; stale aim points and dummies take the bombs") {
    AirWarData d = Load("nato");
    AirCampaign base;
    base.Init(d, 1);
    // A hand-made package: a SEAD pair through the player's battery, a DEAD flight aimed at a stale point.
    const int bi = base.PlayerIndex();
    const Vec3 b = base.Truth()[static_cast<std::size_t>(bi)].pos;
    auto run = [&](double discipline, const Vec3& aim, int seed, PackageOutcome& out) {
        std::vector<ObjectState> truth = base.Truth();
        BatteryPosture posture;
        posture.emcon_discipline = discipline;
        AirStaff staff;
        Rng rs(9);
        staff.Build(d, rs, 0.0);
        Package p;
        p.id = 1;
        p.kind = MissionKind::Dead;
        p.target_object = d.theatre.objects[static_cast<std::size_t>(bi)].id;
        p.target_pos = aim;
        p.part = DayPart::Day;
        Flight sead;
        sead.callsign = "Magnum 1";
        sead.role = FlightRole::Sead;
        sead.aircraft = "f4e";  // Shrike: no memory (afmag_1989_slam)
        sead.count = 2;
        sead.arms = 4;
        sead.profile = Profile::Medium;
        sead.route = {{b + Vec3{-30000.0, 0.0, 0.0}, 4000.0, 0.0, "entry"}, {b, 4000.0, 0.1, "target"}, {b + Vec3{30000.0, 0.0, 0.0}, 4000.0, 0.2, "exit"}};
        sead.release_index = 1;
        Flight dead = sead;
        dead.callsign = "Hammer 1";
        dead.role = FlightRole::Dead;
        dead.aircraft = "f4e";
        dead.count = 4;
        dead.arms = 0;
        dead.route[1].pos = aim;
        dead.aim_pos = aim;
        p.flights = {sead, dead};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        out = r.Resolve(p, rc);
    };
    int killed_loose = 0, killed_tight = 0, empty = 0, decoy = 0;
    for (int seed = 1; seed <= 40; ++seed) {
        PackageOutcome o;
        run(0.0, b, seed, o);
        killed_loose += o.radars_killed.empty() ? 0 : 1;
        run(1.0, b + Vec3{0.0, 0.0, 0.0}, seed, o);
        killed_tight += o.radars_killed.empty() ? 0 : 1;
        run(0.5, b + Vec3{0.0, 6000.0, 0.0}, seed, o);  // where the battery was this morning, 6 km away
        empty += o.hit_nothing ? 1 : 0;
        const Vec3 dummy = base.Truth()[static_cast<std::size_t>(base.Dummies().front())].pos;
        run(0.5, dummy, seed, o);
        decoy += o.decoys_hit.empty() ? 0 : 1;
    }
    std::printf("    radar killed by ARMs: careless crew %d/40, disciplined %d/40; DEAD on a stale point hit nothing %d/40; on a dummy %d/40\n",
                killed_loose, killed_tight, empty, decoy);
    SC_EXPECT(killed_loose > killed_tight + 5);
    SC_EXPECT(empty >= 30);
    SC_EXPECT(decoy >= 20);
}

SC_TEST("air war: an ARM takes one of an Osa battery's four radars but blinds a one-radar site; guns at the target hit low attackers") {
    AirWarData d = Load("nato");
    AirCampaign base;
    base.Init(d, 1);
    // A SEAD pair with memory-ARMs flies over a site whose crew never switches off (the other sites' crews: 0.5).
    auto arm_run = [&](const std::string& site, int seed, double& function_after) {
        std::vector<ObjectState> truth = base.Truth();
        const int si = d.theatre.IndexOf(site);
        const Vec3 at = truth[static_cast<std::size_t>(si)].pos;
        BatteryPosture posture;
        posture.emcon_discipline = 0.0;
        AirStaff staff;
        Rng rs(9);
        staff.Build(d, rs, 0.0);
        Package p;
        p.id = 1;
        p.kind = MissionKind::Hunter;
        p.part = DayPart::Day;
        Flight sead;
        sead.callsign = "Weasel 1";
        sead.role = FlightRole::Sead;
        sead.aircraft = "f4g";
        sead.count = 2;
        sead.arms = 8;
        sead.profile = Profile::Medium;
        sead.route = {{at + Vec3{-30000.0, 0.0, 0.0}, 4000.0, 0.0, "entry"}, {at, 4000.0, 0.1, "target"},
                      {at + Vec3{30000.0, 0.0, 0.0}, 4000.0, 0.2, "exit"}};
        p.flights = {sead};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        const PackageOutcome o = r.Resolve(p, rc);
        // Only this site's radars (the route passes others).
        const bool hit = std::find(o.radars_killed.begin(), o.radars_killed.end(), site) != o.radars_killed.end();
        function_after = hit ? truth[static_cast<std::size_t>(si)].function : -1.0;
    };
    int osa_hit = 0, osa_out = 0, s125_hit = 0, s125_out = 0;
    for (int seed = 1; seed <= 60; ++seed) {
        double f = 0.0;
        arm_run(d.theatre.objects[static_cast<std::size_t>(base.PlayerIndex())].id, seed, f);
        if (f >= 0.0) {
            ++osa_hit;
            osa_out += f <= 0.0 ? 1 : 0;
        }
        arm_run("kecel_s125", seed, f);
        if (f >= 0.0) {
            ++s125_hit;
            s125_out += f <= 0.0 ? 1 : 0;
        }
    }
    std::printf("    ARM hits: the Osa battery %d (out of the fight %d), the S-125 %d (out %d)\n", osa_hit, osa_out, s125_hit, s125_out);
    SC_EXPECT(osa_hit > 10 && osa_out * 4 < osa_hit);
    SC_EXPECT(s125_hit > 5 && s125_out == s125_hit);

    // Light guns at a target without an air defence of its own: troops more than a depot, as much as the attack exposes
    // the attacker (a low pass over it fully, a loft a little, medium altitude and stand-off not at all).
    const TuningTable& t = d.tuning;
    const double troops = TargetGunsChance(ObjectKind::Troops, 1.0, 0.0, 1.0, t);
    const double depot = TargetGunsChance(ObjectKind::Depot, 1.0, 0.0, 1.0, t);
    SC_EXPECT_NEAR(troops, t.Get("attrition.target_guns_troops"), 1e-12);
    SC_EXPECT(troops > depot && depot > 0.0);
    SC_EXPECT(TargetGunsChance(ObjectKind::Troops, DeliveryExposure(Delivery::Level, t), 0.0, 1.0, t) == 0.0);
    SC_EXPECT(TargetGunsChance(ObjectKind::Troops, DeliveryExposure(Delivery::Standoff, t), 0.0, 1.0, t) == 0.0);
    SC_EXPECT(TargetGunsChance(ObjectKind::Troops, DeliveryExposure(Delivery::Laydown, t), 0.0, 1.0, t) == troops);
    SC_EXPECT(TargetGunsChance(ObjectKind::Troops, DeliveryExposure(Delivery::Loft, t), 0.0, 1.0, t) < 0.5 * troops);
    Flight heli;
    heli.profile = Profile::Medium;
    SC_EXPECT(FlightExposure(heli, true, t) == 1.0);  // a flight with no attack profile: a helicopter is always low
    SC_EXPECT(TargetGunsChance(ObjectKind::City, 1.0, 0.0, 1.0, t) == 0.0);
    SC_EXPECT_NEAR(TargetGunsChance(ObjectKind::Troops, 1.0, 1.0, 0.7, t), troops * 0.5 * 0.7, 1e-12);
    // In the resolver: four strikers at low on the southern group lose aircraft over many raids; at medium, none.
    auto strike_run = [&](Profile prof, int seed) {
        std::vector<ObjectState> truth = base.Truth();
        const int ti = d.theatre.IndexOf("group_south");
        const Vec3 at = truth[static_cast<std::size_t>(ti)].pos;
        BatteryPosture posture;
        AirStaff staff;
        Rng rs(9);
        staff.Build(d, rs, 0.0);
        Package p;
        p.id = 2;
        p.kind = MissionKind::Strike;
        p.part = DayPart::Day;
        p.target_object = "group_south";
        Flight f;
        f.callsign = "Hog 1";
        f.role = FlightRole::Strike;
        f.aircraft = "a10a";
        f.count = 4;
        f.profile = prof;
        // Far from every SAM: the guns at the target are the only threat.
        f.route = {{at + Vec3{0.0, -20000.0, 0.0}, 100.0, 0.0, "entry"}, {at, 100.0, 0.1, "target"}, {at + Vec3{0.0, -20000.0, 0.0}, 100.0, 0.2, "exit"}};
        f.release_index = 1;
        f.aim_pos = at;
        p.flights = {f};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        int by_guns = 0;
        for (const LossRecord& l : r.Resolve(p, rc).losses) by_guns += l.by == "group_south" ? 1 : 0;
        return by_guns;
    };
    int low = 0, medium = 0;
    for (int seed = 1; seed <= 200; ++seed) {
        low += strike_run(Profile::Low, seed);
        medium += strike_run(Profile::Medium, seed);
    }
    std::printf("    guns at the troops: %d aircraft lost in 200 low attacks of four, %d at medium\n", low, medium);
    SC_EXPECT(low > 4 && medium == 0);
}

SC_TEST("air war: a wrecked object is out until its replacement comes; no raid is offered while the battery is repaired; the Pact surges") {
    const AirWarData d = Load("warsaw_pact");
    const double restored = d.tuning.Get("repair.restored_function");
    int checked = 0, held = 0, back = 0, offered_wrecked = 0;
    double sorties_d1 = 0.0, sorties_d4 = 0.0;
    for (unsigned seed = 1; seed <= 4; ++seed) {
        AirCampaign c;
        c.Init(d, seed);
        c.Posture().emission = 0.5;  // careless: the battery gets wrecked
        std::vector<double> wrecked_at(c.Truth().size(), -1.0);
        while (c.Now() < 6 * 24.0) {
            if (c.Advance(std::floor(c.Now()) + 1.0)) {
                offered_wrecked += c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].function <= 0.3 ? 1 : 0;
                c.SkipPlayerMission();
            }
            for (std::size_t i = 0; i < c.Truth().size(); ++i) {
                const ObjectState& st = c.Truth()[i];
                const TheatreObject& o = c.Data().theatre.objects[i];
                if (o.decoy || o.repair_h <= 0.0) continue;
                if (wrecked_at[i] < 0.0 && st.function <= 0.0 && st.wrecked_h >= 0.0) wrecked_at[i] = st.wrecked_h;
                if (wrecked_at[i] < 0.0) continue;
                const double due = wrecked_at[i] + o.repair_h;
                if (c.Now() < due - 1.0) {
                    ++checked;
                    held += st.function <= 0.0 ? 1 : 0;
                } else if (c.Now() >= due + 1.0 && c.Now() < due + 2.0) {
                    back += st.function >= restored - 1e-9 ? 1 : 0;
                    wrecked_at[i] = -1.0;  // it may be wrecked again later
                }
            }
        }
        for (const Package& p : c.Packages()) {
            if (!p.resolved) continue;
            if (p.tot_h < 24.0) sorties_d1 += p.Aircraft();
            if (p.tot_h >= 72.0 && p.tot_h < 96.0) sorties_d4 += p.Aircraft();
        }
    }
    std::printf("    wrecked objects: %d of %d hours out before the replacement came; %d came back; raids offered to a wrecked battery: %d\n",
                held, checked, back, offered_wrecked);
    std::printf("    the Pact's sorties: day 1 %.0f, day 4 %.0f (four campaigns)\n", sorties_d1, sorties_d4);
    SC_EXPECT(checked > 50 && held == checked);
    SC_EXPECT(back > 3);
    SC_EXPECT(offered_wrecked == 0);
    SC_EXPECT(sorties_d1 > 1.5 * sorties_d4);
}

SC_TEST("air war: the believed air defences are the share of known sites working; the rollback resumes when they come back") {
    IntelPicture pic;
    auto site = [](const std::string& id, double exists, double function) {
        IntelEntry e;
        e.key = id;
        e.object_id = id;
        e.kind = ObjectKind::SamSite;
        e.exists = exists;
        e.function = function;
        e.threat_radius_m = 10000.0;
        e.threat_lethality = 0.2;
        e.threat_radar = true;
        return e;
    };
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), 1.0, 1e-12);  // none known: nothing broken
    pic.entries.push_back(site("a", 1.0, 1.0));
    pic.entries.push_back(site("b", 1.0, 0.0));
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), 0.5, 1e-12);
    pic.entries.push_back(site("c", 1.0, 1.0));  // found later, working: one more of the known three
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), 2.0 / 3.0, 1e-12);
    pic.entries.back().suspected_decoy = 1.0;  // probably a dummy: it weighs a third as much
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), (1.0 + 0.3) / (2.0 + 0.3), 1e-12);
    IntelEntry guns = site("g", 1.0, 1.0);
    guns.threat_radar = false;  // guns are not part of the rollback
    pic.entries.push_back(guns);
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), (1.0 + 0.3) / (2.0 + 0.3), 1e-12);
    IntelEntry shilka = site("z", 1.0, 0.0);
    shilka.kind = ObjectKind::Aaa;  // radar-laid guns neither (the nation's Shilkas, S-60s and KS-30s)
    pic.entries.push_back(shilka);
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), (1.0 + 0.3) / (2.0 + 0.3), 1e-12);

    // NATO's rollback ends when the defences are believed broken and resumes when they are believed back (sites the
    // suppression destroyed take days to return: twelve days of war).
    const AirWarData d = Load("nato");
    int ended = 0, resumed = 0;
    for (unsigned seed = 1; seed <= 10; ++seed) {
        AirCampaign c;
        c.Init(d, seed);
        c.Posture().emission = 0.5;
        while (c.Now() < 12 * 24.0) {
            if (c.Advance(12 * 24.0)) c.SkipPlayerMission();
        }
        for (const JournalEntry& j : c.Journal()) {
            ended += j.text.find("the air defences are believed broken") != std::string::npos ? 1 : 0;
            resumed += j.text.find("The air defences are working again") != std::string::npos ? 1 : 0;
        }
    }
    std::printf("    NATO in ten campaigns of twelve days: the rollback ended %d times and resumed %d times\n", ended, resumed);
    SC_EXPECT(ended > 0 && resumed > 0 && resumed <= ended);
}

SC_TEST("air war: officers learn at their own pace, and the staff replaces whoever falls") {
    const AirWarData d = Load("warsaw_pact");
    Officer rigid, flexible;
    rigid.def.traits.rigidity = 0.9;
    flexible.def.traits.rigidity = 0.1;
    SC_EXPECT(rigid.LearningRate(0.5) < flexible.LearningRate(0.5) * 0.5);
    AirStaff staff;
    Rng rng(3);
    staff.Build(d, rng, 0.0);
    const int cdr = staff.Holder(StaffRole::Commander);
    staff.officers[static_cast<std::size_t>(cdr)].def.traits.boldness = 0.95;
    const int succ = staff.Replace(cdr, "relieved", "the losses", d, rng, 10.0);
    SC_EXPECT(succ >= 0 && staff.Holder(StaffRole::Commander) == succ);
    SC_EXPECT(!staff.officers[static_cast<std::size_t>(cdr)].active && staff.officers[static_cast<std::size_t>(cdr)].fate == "relieved");
    SC_EXPECT(staff.officers[static_cast<std::size_t>(succ)].def.traits.boldness < 0.8);  // chosen against the failing
    SC_EXPECT(staff.officers[static_cast<std::size_t>(succ)].def.name != staff.officers[static_cast<std::size_t>(cdr)].def.name);
}

SC_TEST("air war: a raid through the battery's sector becomes a scenario the loader accepts and the runner plays") {
    const AirWarData d = Load("nato");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 1));
    c.Posture().emission = 0.1;
    c.Posture().relocate_every_h = 20.0;
    int played = 0;
    while (c.Now() < 6.0 * 24.0 && played < 2) {
        if (!c.Advance(6.0 * 24.0)) continue;
        const Package* p = c.PlayerMission();
        RaidScenarioBuilder builder;
        const RaidScenario rs = builder.Build(c, *p);
        if (!rs.ok) {
            c.SkipPlayerMission();
            continue;
        }
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        const bool loaded = LoadScenario(rs.json_text, kData, def, console, &e);
        if (!loaded) std::printf("    %s\n", e.c_str());
        SC_EXPECT(loaded);
        if (!loaded) break;
        SC_EXPECT(def.targets.size() == rs.manifest.aircraft.size());
        SC_EXPECT(def.npc_commander && def.has_battery);
        ScenarioRunner runner(std::move(def), std::move(console));
        MissionBridge bridge(rs.manifest, c.Data(), 5u);
        while (!runner.Finished() && !bridge.UnitDestroyed() && runner.Time() < rs.manifest.end_s + 60.0) {
            runner.Step(0.1);
            bridge.Step(runner);
        }
        SC_EXPECT(runner.Finished() || bridge.UnitDestroyed());
        const PackageOutcome o = bridge.Finish(runner);
        SC_EXPECT(o.package_id == p->id && o.played);
        SC_EXPECT(bridge.EmittedSeconds() > 0.0);  // the NPC crew searched: the enemy's ELINT has something to hear
        const std::size_t journal_before = c.Journal().size();
        c.CompletePlayerMission(o, rs.manifest.start_h + runner.Time() / 3600.0);
        SC_EXPECT(!c.HasPlayerMission() && c.Journal().size() > journal_before);
        ++played;
    }
    std::printf("    played %d generated raids end to end\n", played);
    SC_EXPECT(played >= 1);
}

namespace {
// The pipeline as the raid builder sees it, with one warning said on the battery net half a minute in.
struct OneWarning : DeliverySource {
    std::vector<DeliveryDef> Between(int package, double, double) const override {
        DeliveryDef w;
        w.id = "warn_" + std::to_string(package);
        w.after_s = 30.0;
        w.to = "commander";
        w.means = DeliveryMeans::Radio;
        w.net = "battery net";
        w.from = "Captain Novak";
        w.words = "Air raid warning";
        w.air_warning = true;
        return {w};
    }
    double AirWarnedAt(int, double) const override { return -1e18; }
};
}  // namespace

SC_TEST("air war: the pipeline's warning in a raid gives the raid's bearing, which the crew's picture takes (P4)") {
    const AirWarData d = Load("nato");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 1));
    const OneWarning source;
    ScenarioFormat fmt;
    fmt.deliveries = &source;
    int checked = 0;
    while (c.Now() < 6.0 * 24.0 && checked < 1) {
        if (!c.Advance(6.0 * 24.0)) continue;
        RaidScenarioBuilder builder;
        const RaidScenario rs = builder.Build(c, *c.PlayerMission(), fmt);
        if (!rs.ok) {
            c.SkipPlayerMission();
            continue;
        }
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        SC_EXPECT(LoadScenario(rs.json_text, kData, def, console, &e));
        SC_EXPECT(def.deliveries.size() == 1 && !def.targets.empty());
        if (def.deliveries.size() != 1 || def.targets.empty()) break;
        const DeliveryDef& w = def.deliveries[0];
        // The way the raid's first aircraft comes from, as seen from the battery.
        const Vec3 from = def.targets[0].start - def.unit_position;
        double expect = RadToDeg(std::atan2(from.x, from.y));
        if (expect < 0.0) expect += 360.0;
        double diff = std::fabs(w.azimuth_deg - expect);
        diff = std::min(diff, 360.0 - diff);
        std::printf("    warning gives %.0f deg, the first aircraft comes from %.0f deg\n", w.azimuth_deg, expect);
        SC_EXPECT(w.air_warning && w.has_azimuth && diff < 15.0);
        const std::string told = "warning:" + w.id;
        ScenarioRunner runner(std::move(def), std::move(console));
        while (runner.Time() < 31.0) runner.Step(0.1);
        const CrewPicture* pic = runner.PictureOf("commander");
        const KnownTarget* k = pic != nullptr ? pic->Find(told) : nullptr;
        SC_EXPECT(k != nullptr && k->has_azimuth && !k->has_range);
        ++checked;
    }
    SC_EXPECT(checked == 1);
}

SC_TEST("air war: SEAD aircraft with a warning receiver carry EM anti-radiation missiles, which the bridge reads back (A11)") {
    for (const char* adversary : {"nato", "warsaw_pact"}) {
        const AirWarData d = Load(adversary);
        AirCampaign c;
        // Pact seed 2 still has armed packages but none enter this
        // sector. Seed 1 brings two carriers through it in the second day.
        SC_EXPECT(c.Init(d, std::string(adversary)=="warsaw_pact"?1u:2u));
        c.Posture().emission = 0.9;  // a radiating battery draws the suppression
        int raids = 0, with_arms = 0, em_fired = 0, abstract_fired = 0, unit_hit = 0;
        while (c.Now() < 10.0 * 24.0 && with_arms < 2) {
            if (!c.Advance(10.0 * 24.0)) continue;
            const Package* p = c.PlayerMission();
            RaidScenarioBuilder builder;
            const RaidScenario rs = builder.Build(c, *p);
            bool carriers = false;
            for (const RaidAircraft& a : rs.manifest.aircraft) carriers = carriers || a.em_arms;
            if (!rs.ok || !carriers) {
                c.SkipPlayerMission();
                continue;
            }
            ++raids;
            ScenarioDef def;
            ConsoleData console;
            std::string e;
            const bool loaded = LoadScenario(rs.json_text, kData, def, console, &e);
            if (!loaded) std::printf("    %s\n", e.c_str());
            SC_EXPECT(loaded);
            if (!loaded) break;
            bool written = false;
            for (const ScenarioTarget& t : def.targets) {
                written = written || t.arms.count > 0;
                if (t.arms.count > 0) {
                    SC_EXPECT(def.em.library.Arm(t.arms.weapon) >= 0);
                    bool same=false;
                    for (const auto& carrier:rs.manifest.aircraft) if (carrier.target_id==t.id) {
                        const auto& flight=p->flights.at(static_cast<std::size_t>(carrier.flight));
                        const int slot=carrier.index+1;
                        same=t.arms.weapon==carrier.arm_weapon &&
                            carrier.arm_weapon==flight.Round(slot,0,flight.arm_fit);
                        if (!flight.arm_load.empty()) {
                            SC_EXPECT(t.arms.stores.size()==flight.arm_load[slot].size());
                            for (std::size_t j=0;j<t.arms.stores.size();++j)
                                SC_EXPECT(t.arms.stores[j].weapon==flight.arm_load[slot][j]);
                        }
                    }
                    SC_EXPECT(same);
                }
            }
            SC_EXPECT(written);
            SC_EXPECT(def.em.library.Arm(std::string(adversary) == "nato" ? "agm78b_class_standard_arm" : "kh58_class") >= 0);
            ++with_arms;
            ScenarioRunner runner(std::move(def), std::move(console));
            MissionBridge bridge(rs.manifest, c.Data(), 5u);
            while (!runner.Finished() && !bridge.UnitDestroyed() && runner.Time() < rs.manifest.end_s + 60.0) {
                runner.Step(0.1);
                bridge.Step(runner);
            }
            const PackageOutcome o = bridge.Finish(runner);
            SC_EXPECT(o.arm_use.size()==static_cast<std::size_t>(o.arms_fired));
            em_fired += runner.ArmsFired();
            abstract_fired += o.arms_fired - runner.ArmsFired();
            for (const auto& a : runner.ArmResults()) unit_hit += a.hit && a.hit_what == "unit" ? 1 : 0;
            if (runner.EndReason() == "the vehicle was hit by an anti-radiation missile") SC_EXPECT(bridge.UnitDestroyed() && !o.radars_killed.empty());
            c.CompletePlayerMission(o, rs.manifest.start_h + runner.Time() / 3600.0);
        }
        std::printf("    %s: %d raids with EM ARM carriers (%d played), %d EM ARMs fired (%d on the vehicle), %d by the bridge's model\n",
                    adversary, with_arms, raids, em_fired, unit_hit, abstract_fired);
        SC_EXPECT(with_arms >= 1);
        // Every carrier with a warning receiver fires through the EM layer: the bridge's model only for the others.
        for (const AircraftType& t : d.faction.aircraft) {
            if (t.arms > 0 && !t.rwr_em.empty()) SC_EXPECT(!t.arm_em.empty());
        }
    }
}

SC_TEST("air war: once our radars have come under ARM attack the regiment orders the ARM drill, and the raids carry it (E6)") {
    const AirWarData d = Load("nato");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 3));
    SC_EXPECT(!c.ArmsExpected());  // nothing seen yet: no drill ordered
    c.Posture().emission = 0.9;    // a radiating battery draws the suppression
    int before = 0, before_drill = 0, after = 0, after_drill = 0;
    while (c.Now() < 20.0 * 24.0 && after < 2) {
        if (!c.Advance(20.0 * 24.0)) continue;
        const bool expected = c.ArmsExpected();
        const Package* p = c.PlayerMission();
        RaidScenarioBuilder builder;
        const RaidScenario rs = builder.Build(c, *p);
        c.SkipPlayerMission();
        if (!rs.ok) continue;
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        if (!LoadScenario(rs.json_text, kData, def, console, &e)) {
            std::printf("    %s\n", e.c_str());
            SC_EXPECT(false);
            break;
        }
        (expected ? after : before) += 1;
        (expected ? after_drill : before_drill) += def.doctrine.emission.kind == EmissionKind::Arm ? 1 : 0;
    }
    bool ordered = false;
    for (const JournalEntry& j : c.Journal()) ordered = ordered || (j.who == "regiment" && j.visible && j.text.find("ARM drill") != std::string::npos);
    std::printf("    raids before the first ARM attack: %d (with the drill %d); after: %d (with the drill %d)\n", before, before_drill, after,
                after_drill);
    SC_EXPECT(c.ArmsExpected() && ordered);
    SC_EXPECT(before_drill == 0);
    SC_EXPECT(after >= 1 && after_drill == after);
}

SC_TEST("air war: on the map a raid sets the battery and its dummies on open ground, and the runs at them follow") {
    std::string e;
    const std::shared_ptr<const MapData> map = LoadMapCached(kData, "maps/kesmark_range.json", &e);
    if (!map) std::printf("    %s\n", e.c_str());
    SC_EXPECT(map != nullptr);
    if (!map) return;
    // The battery's campaign position inside a wood (the nearest to its own; the theatre and the map share their frame).
    AirWarData d = Load("warsaw_pact");
    int pi = -1;
    for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
        if (d.theatre.objects[i].player) pi = static_cast<int>(i);
    }
    SC_EXPECT(pi >= 0);
    if (pi < 0) return;
    Vec3& bpos = d.theatre.objects[static_cast<std::size_t>(pi)].pos;
    GeoPoint torigin = d.theatre.origin;
    torigin.alt_m = d.theatre.ground_height_m;
    const MapTerrain theatre_ground(map, torigin);
    bool wood = false;
    for (double r = 0.0; r < 6000.0 && !wood; r += 50.0) {
        for (int k = 0; k < 16 && !wood; ++k) {
            const Vec3 at = bpos + Vec3{r * std::sin(k * kPi / 8.0), r * std::cos(k * kPi / 8.0), 0.0};
            if (theatre_ground.ObstacleHeightAt(at.x, at.y) > 12.0) {
                bpos = at;
                wood = true;
            }
        }
    }
    SC_EXPECT(wood);
    AirCampaign c;
    SC_EXPECT(c.Init(d, 2u));
    c.Posture().emission = 1.0;  // a battery that radiates all day is found, and raids come for it
    c.Posture().relocate_every_h = 0.0;
    std::set<std::string> dummy_ids;
    for (int di : c.Dummies()) dummy_ids.insert(c.Data().theatre.objects[static_cast<std::size_t>(di)].id);
    const std::string battery_id = c.Data().theatre.objects[static_cast<std::size_t>(c.PlayerIndex())].id;
    ScenarioFormat in_place;  // on the map's ground, but exactly where the campaign has the battery
    in_place.map_file = "maps/kesmark_range.json";
    ScenarioFormat open_ground = in_place;
    open_ground.map = map;
    int raids = 0, at_battery = 0, elsewhere = 0;
    for (int day = 0; day < 20 && (raids == 0 || at_battery == 0); ++day) {
        if (!c.Advance(c.Now() + 24.0) || !c.HasPlayerMission()) continue;
        const Package& p = *c.PlayerMission();
        RaidScenarioBuilder builder;
        const RaidScenario where = builder.Build(c, p, in_place);
        const RaidScenario open = builder.Build(c, p, open_ground);
        if (!where.ok || !open.ok) {
            c.SkipPlayerMission();
            continue;
        }
        ++raids;
        // In place, the player's vehicle stands in the wood; on open ground no vehicle or dummy does, within 2.5 km of it.
        const MapTerrain where_ground(map, where.manifest.origin);
        const MapTerrain open_ground_at(map, open.manifest.origin);
        if (raids == 1) SC_EXPECT(where_ground.ObstacleHeightAt(0.0, 0.0) > 12.0);
        SC_EXPECT(where.manifest.own_moved.HorizontalLength() == 0.0);
        const double moved = open.manifest.own_moved.HorizontalLength();
        SC_EXPECT(moved > 0.0 && moved <= 2500.0);
        SC_EXPECT(open_ground_at.ObstacleHeightAt(0.0, 0.0) <= 3.0);
        for (const auto& v : open.manifest.battery) SC_EXPECT(open_ground_at.ObstacleHeightAt(v.second.x, v.second.y) <= 3.0);
        for (const auto& dm : open.manifest.dummies) SC_EXPECT(open_ground_at.ObstacleHeightAt(dm.second.x, dm.second.y) <= 3.0);
        // A run at the battery keeps its aim relative to the battery, one at a dummy follows the dummy to its own open
        // ground; one at anything else keeps its place on the map.
        const auto dummy_at = [](const RaidManifest& m, const std::string& id, Vec3& at) {
            for (const auto& dm : m.dummies) {
                if (dm.first == id) at = dm.second;
            }
        };
        for (const RaidAircraft& a : open.manifest.aircraft) {
            const RaidAircraft* w = nullptr;
            for (const RaidAircraft& x : where.manifest.aircraft) {
                if (x.target_id == a.target_id) w = &x;
            }
            if (w == nullptr) continue;
            const std::string& key = p.flights[static_cast<std::size_t>(a.flight)].aim_key;
            if (key == battery_id) {
                ++at_battery;
                SC_EXPECT((a.aim_enu - w->aim_enu).HorizontalLength() < 5.0);
            } else if (dummy_ids.count(key) != 0) {
                Vec3 open_at, where_at;
                dummy_at(open.manifest, key, open_at);
                dummy_at(where.manifest, key, where_at);
                ++at_battery;
                SC_EXPECT((a.aim_enu - w->aim_enu - (open_at - where_at)).HorizontalLength() < 5.0);
            } else {
                ++elsewhere;
                SC_EXPECT((a.aim_enu + open.manifest.own_moved - w->aim_enu).HorizontalLength() < 5.0);
            }
        }
        ScenarioDef def;
        ConsoleData console;
        const bool loaded = LoadScenario(open.json_text, kData, def, console, &e);
        if (!loaded) std::printf("    %s\n", e.c_str());
        SC_EXPECT(loaded);
        if (raids == 1) std::printf("    the battery set %.0f m off the wood\n", moved);
        c.SkipPlayerMission();
    }
    std::printf("    %d raids: %d aircraft aimed at the battery or its dummies, %d at other things\n", raids, at_battery, elsewhere);
    SC_EXPECT(raids >= 1 && at_battery >= 1);
}

SC_TEST("air war: a saved campaign loads to the very same campaign (seed and actions replayed)") {
    const AirWarData d = Load("warsaw_pact");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 21));
    int played = 0, skipped = 0;
    for (int day = 0; day < 4; ++day) {
        c.Posture().emission = day % 2 == 0 ? 0.1 : 0.6;
        c.Posture().dummy_traffic = day % 2 == 1;
        while (c.Advance(c.Now() + 24.0 * (day + 1) - c.Now() + 0.37)) {
            if ((played + skipped) % 2 == 0) {
                // A played raid's outcome, as a bridge would give it: one aircraft down near the battery, a dummy hit.
                PackageOutcome o;
                o.package_id = c.PlayerMission()->id;
                o.played = true;
                LossRecord l;
                l.flight = 0;
                l.by = d.theatre.objects[static_cast<std::size_t>(c.PlayerIndex())].id;
                l.where = Vec3{1234.5678, -987.654321, 0.0};
                l.captured = true;
                o.losses.push_back(l);
                o.decoys_hit.push_back(d.theatre.objects[static_cast<std::size_t>(c.Dummies().front())].id);
                o.emissions.push_back({l.by, 123.456789});
                o.released_flights.push_back(0);
                RetaskRecord rt;  // roadmap B1: a diversion by a ground post, with who ordered it
                rt.flight = 0;
                rt.kind = "divert";
                rt.by = "atoc_test";
                rt.t_s = 61.25;
                o.retasks.push_back(rt);
                c.CompletePlayerMission(o, c.Now() + 0.123456789);
                ++played;
            } else {
                c.SkipPlayerMission();
                ++skipped;
            }
        }
        if (day == 1) {
            const Vec3 b = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
            c.RelocateBattery(b + Vec3{3000.0, 1000.0, 0.0});
        }
    }
    std::printf("    %d raids played, %d let pass, %zu actions\n", played, skipped, c.Actions().size());
    SC_EXPECT(played + skipped > 0);
    const std::string text = SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json");
    AirCampaign loaded;
    std::string e;
    SC_EXPECT(LoadCampaignJson(text, kData, loaded, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT_NEAR(loaded.Now(), c.Now(), 0.0);
    SC_EXPECT(loaded.Journal().size() == c.Journal().size());
    bool same = loaded.Journal().size() == c.Journal().size();
    for (std::size_t i = 0; same && i < c.Journal().size(); ++i) same = loaded.Journal()[i].text == c.Journal()[i].text;
    SC_EXPECT(same);
    SC_EXPECT(loaded.Packages().size() == c.Packages().size() && loaded.AircraftLost() == c.AircraftLost());
    int retasks = 0, retasks_loaded = 0;
    for (const auto& a : c.Actions()) retasks += static_cast<int>(a.outcome.retasks.size());
    for (const auto& a : loaded.Actions()) {
        for (const RetaskRecord& rt : a.outcome.retasks) retasks_loaded += rt.by == "atoc_test" && rt.kind == "divert" && rt.t_s == 61.25 ? 1 : 0;
    }
    SC_EXPECT(retasks == played && retasks_loaded == played);
    const Vec3 a = loaded.Truth()[static_cast<std::size_t>(loaded.PlayerIndex())].pos;
    const Vec3 b = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
    SC_EXPECT_NEAR(Dist2d(a, b), 0.0, 0.0);
    // And it carries on identically.
    loaded.Advance(loaded.Now() + 12.0);
    c.Advance(c.Now() + 12.0);
    SC_EXPECT(loaded.Journal().size() == c.Journal().size());
    // A save that doesn't fit the data is refused.
    std::string bad = text;
    const std::size_t at = bad.find("\"kind\": \"skip\"");
    if (at != std::string::npos) {
        bad.replace(at, 14, "\"kind\": \"jump\"");
        SC_EXPECT(!LoadCampaignJson(bad, kData, loaded, &e) && e.find("unknown action") != std::string::npos);
    }
}

SC_TEST("air war on the nation's theatre: the rollback hunts SAM sites, never guns; the battery deploys to the war; the neutral spares its own oil") {
    // The nation on the map, N4's first read (docs/air_war/09_BALANCE.md §8).
    const auto load = [](const std::string& faction) {
        AirWarData d;
        std::string e;
        if (!LoadAirWarData(kData, "air_war/theatre_pannonia_nation.json", "air_war/faction_" + faction + ".json", d, &e)) {
            std::printf("    %s\n", e.c_str());
        }
        return d;
    };
    for (const char* f : {"warsaw_pact", "nato"}) {
        const AirWarData d = load(f);
        AirCampaign c;
        const std::vector<Package> ps = PlanDays(d, 3, 2.0, &c);
        // The nation's Shilkas, S-60s and KS-30s lay their guns by radar: still guns, flown round or over, never hunted.
        int hunted = 0, guns = 0;
        for (const Package& p : ps) {
            if (p.kind != MissionKind::Dead && p.kind != MissionKind::Hunter && p.kind != MissionKind::Deception) continue;
            const IntelEntry* e = c.Intel().Find(p.target_key);
            if (e == nullptr) continue;
            ++hunted;
            guns += e->kind == ObjectKind::Aaa ? 1 : 0;
        }
        std::printf("    %s: %d DEAD, hunter and deception packages in two days, %d at guns\n", f, hunted, guns);
        SC_EXPECT(hunted > 5 && guns == 0);
        // In a war on this front battery 21 stands where the enemy raids, not at Kesmark.
        const FrontDef* front = d.theatre.FrontFor(f);
        SC_EXPECT(front != nullptr && front->has_battery_position);
        if (front != nullptr) SC_EXPECT(Dist2d(c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos, front->battery_position) < 1.0);
    }
    // The neutral neighbour's smaller oil line is its own: it closes the valve, it doesn't bomb the station.
    const AirWarData nd = load("neutral");
    const std::vector<ObjectKind>& banned = nd.faction.politics.banned;
    SC_EXPECT(std::find(banned.begin(), banned.end(), ObjectKind::PipelineStation) != banned.end());
    for (const Package& p : PlanDays(nd, 4, 4.0)) {
        const TheatreObject* o = nd.theatre.Find(p.target_object);
        if (o != nullptr) SC_EXPECT(o->kind != ObjectKind::PipelineStation);
    }
}

SC_TEST("air war: a supply line's columns start at its depot, however the objects' vector grows under them") {
    // MakeColumns once read each column's depot through a pointer into `objects` that the previous column's push_back
    // could move (air_war_balance crashed on the nation).
    const auto at_depots = [](const TheatreDef& t) {
        int columns = 0, wrong = 0;
        for (const TheatreObject& o : t.objects) {
            if (o.supply_line < 0) continue;
            ++columns;
            const TheatreObject* depot = t.Find(t.supply_lines[static_cast<std::size_t>(o.supply_line)].from);
            if (depot == nullptr || Dist2d(o.pos, depot->pos) > 1e-9 || std::fabs(o.pos.z - depot->pos.z) > 1e-9) ++wrong;
        }
        return std::make_pair(columns, wrong);
    };
    // The nation's lines as loaded.
    TheatreDef nation;
    std::string e;
    SC_EXPECT(LoadTheatreFile(kData + "/air_war/theatre_pannonia_nation.json", nation, &e));
    const auto loaded = at_depots(nation);
    SC_EXPECT(nation.supply_lines.size() > 1 && loaded.first > 2 && loaded.second == 0);

    // Generic placeholder theatre: three lines of three columns, and an objects vector with no spare room that is large
    // enough (8 MB) that the heap hands its old block back to the system when it moves (a read through the old block
    // then faults rather than finding the old bytes).
    TheatreDef t;
    const std::size_t fill = (std::size_t{8} << 20) / sizeof(TheatreObject);
    t.objects.reserve(fill + 4);
    for (int d = 0; d < 3; ++d) {
        TheatreObject depot;
        depot.id = "depot_" + std::to_string(d);
        depot.kind = ObjectKind::Depot;
        depot.pos = Vec3{1000.0 * (d + 1), -2000.0 * (d + 1), 10.0 * (d + 1)};
        t.objects.push_back(depot);
    }
    TheatreObject troops;
    troops.id = "troops";
    troops.kind = ObjectKind::Troops;
    troops.pos = Vec3{0.0, 50000.0, 0.0};
    t.objects.push_back(troops);
    t.objects.resize(fill + 4);  // the filler: default objects with empty ids
    SC_EXPECT(t.objects.capacity() == t.objects.size());
    for (int d = 0; d < 3; ++d) {
        SupplyLineDef l;
        l.id = "line_" + std::to_string(d);
        l.name = "Line " + std::to_string(d);
        l.from = "depot_" + std::to_string(d);
        l.to = "troops";
        l.columns = 3;
        t.supply_lines.push_back(l);
    }
    simcore::airwar::detail::AirWarLoader loader;
    SC_EXPECT(loader.MakeColumns(t));
    const auto made = at_depots(t);
    SC_EXPECT(made.first == 9 && made.second == 0);
}

SC_TEST("air war: a defence engages as many of a passing flight as it has fire channels") {
    AirWarData d = Load("nato");
    AirCampaign base;
    base.Init(d, 1);
    const int si = d.theatre.IndexOf("kecel_s125");
    SC_EXPECT(si >= 0);
    if (si < 0) return;
    TheatreObject& site = d.theatre.objects[static_cast<std::size_t>(si)];
    site.defence.lethality = 1.0;  // every engaged aircraft at the chance's cap
    const Vec3 at = base.Truth()[static_cast<std::size_t>(si)].pos;
    // Four strikers at medium straight over it, north to south, past no other defence's reach.
    auto run = [&](int channels, int seed) {
        site.defence.channels = channels;
        std::vector<ObjectState> truth = base.Truth();
        BatteryPosture posture;
        AirStaff staff;
        Rng rs(9);
        staff.Build(d, rs, 0.0);
        Package p;
        p.id = 1;
        p.kind = MissionKind::Strike;
        p.part = DayPart::Day;
        Flight fl;
        fl.callsign = "Hammer 1";
        fl.role = FlightRole::Strike;
        fl.aircraft = "f4e";
        fl.count = 4;
        fl.profile = Profile::Medium;
        fl.route = {{at + Vec3{0.0, -30000.0, 0.0}, 4000.0, 0.0, "entry"}, {at + Vec3{0.0, 10000.0, 0.0}, 4000.0, 0.1, "exit"}};
        p.flights = {fl};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        return r.Resolve(p, rc).Lost();
    };
    int most_one = 0, most_all = 0, total_one = 0, total_all = 0;
    for (int seed = 1; seed <= 40; ++seed) {
        const int one = run(1, seed), all = run(0, seed);
        most_one = std::max(most_one, one);
        most_all = std::max(most_all, all);
        total_one += one;
        total_all += all;
    }
    std::printf("    four strikers over an S-125, 40 passes: one channel %d lost (at most %d a pass), every aircraft engaged %d (at most %d)\n",
                total_one, most_one, total_all, most_all);
    SC_EXPECT(most_one == 1 && most_all > 1 && total_all > 2 * total_one);
    // The planner's estimate follows the same rule, and a damaged Osa battery engages fewer.
    SC_EXPECT(EngagedAircraft(0, 1.0, 4) == 4 && EngagedAircraft(1, 1.0, 4) == 1 && EngagedAircraft(4, 1.0, 2) == 2);
    SC_EXPECT(EngagedAircraft(4, 0.5, 4) == 2 && EngagedAircraft(1, 0.2, 4) == 1);
}

SC_TEST("air war: after a played raid the rest is resolved, the way in included, all but what the scenario flew") {
    ResolveContext c;
    c.played_centre = Vec3{0.0, 0.0, 0.0};
    c.played_radius_m = 70000.0;
    c.played_from_h = 10.0;
    c.played_to_h = 10.5;
    const auto pieces = [&](const Vec3& a, double ta, const Vec3& b, double tb) {
        return ResolvedPieces(RoutePoint{a, 1000.0, ta, ""}, RoutePoint{b, 1000.0, tb, ""}, c);
    };
    // Through the circle while it was played: the way in and the way out, not the middle.
    std::vector<LegPiece> through = pieces(Vec3{-200000.0, 0.0, 0.0}, 9.8, Vec3{200000.0, 0.0, 0.0}, 10.6);
    SC_EXPECT(through.size() == 2);
    if (through.size() == 2) {
        SC_EXPECT_NEAR(through[0].a, 0.0, 1e-12);
        SC_EXPECT_NEAR(through[0].b, 130.0 / 400.0, 1e-9);
        SC_EXPECT_NEAR(through[1].a, 270.0 / 400.0, 1e-9);
        SC_EXPECT_NEAR(through[1].b, 1.0, 1e-12);
    }
    // Through it after the scenario ended (the way home): all of it.
    SC_EXPECT(pieces(Vec3{-200000.0, 0.0, 0.0}, 11.0, Vec3{200000.0, 0.0, 0.0}, 11.8).size() == 1);
    // Wholly inside while played: nothing; wholly outside: all of it; without a played raid: all of it.
    SC_EXPECT(pieces(Vec3{-10000.0, 0.0, 0.0}, 10.1, Vec3{10000.0, 0.0, 0.0}, 10.2).empty());
    SC_EXPECT(pieces(Vec3{-200000.0, 100000.0, 0.0}, 10.1, Vec3{200000.0, 100000.0, 0.0}, 10.2).size() == 1);
    ResolveContext none;
    SC_EXPECT(ResolvedPieces(RoutePoint{Vec3{}, 1000.0, 10.1, ""}, RoutePoint{Vec3{1000.0, 0.0, 0.0}, 1000.0, 10.2, ""}, none).size() == 1);
}

SC_TEST("air war on the nation's theatre: in a played raid the neighbours fire and the nearest warning posts report") {
    AirWarData d;
    std::string e;
    SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia_nation.json", "air_war/faction_nato.json", d, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    int played = 0, neighbours = 0, fired = 0, kills = 0, credited = 0, fighting = 0, fighting_launches = 0;
    for (unsigned seed = 1; seed <= 4 && played < 3; ++seed) {
        AirCampaign c;
        SC_EXPECT(c.Init(d, seed));
        while (c.Now() < 4.0 * 24.0 && played < 3) {
            if (!c.Advance(4.0 * 24.0)) continue;
            const Package* p = c.PlayerMission();
            RaidScenarioBuilder builder;
            const RaidScenario rs = builder.Build(c, *p);
            if (!rs.ok) {
                c.SkipPlayerMission();
                continue;
            }
            // The warning nets: one post of each kind, the nearest that works.
            json::Value root;
            SC_EXPECT(json::Parse(rs.json_text, root, &e));
            std::vector<std::string> kinds;
            if (const json::Value* c2 = root.Find("c2")) {
                if (const json::Value* src = c2->Find("sources")) {
                    for (const json::Value& s : src->items) {
                        const std::string kind = s.Find("type")->string;
                        SC_EXPECT(std::find(kinds.begin(), kinds.end(), kind) == kinds.end());
                        kinds.push_back(kind);
                        if (kind != "ewr_voice") continue;
                        // No working radar company nearer than the one reporting.
                        const Vec3 b = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
                        const int ri = d.theatre.IndexOf(s.Find("id")->string);
                        const double dr = Dist2d(c.Truth()[static_cast<std::size_t>(ri)].pos, b);
                        for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
                            if (d.theatre.objects[i].c2_source != "ewr_voice" || c.Truth()[i].function <= 0.3) continue;
                            SC_EXPECT(Dist2d(c.Truth()[i].pos, b) >= dr - 1.0);
                        }
                    }
                }
            }
            SC_EXPECT(std::find(kinds.begin(), kinds.end(), "ewr_voice") != kinds.end());
            neighbours += static_cast<int>(rs.manifest.neighbours.size());
            ScenarioDef def;
            ConsoleData console;
            SC_EXPECT(LoadScenario(rs.json_text, kData, def, console, &e));
            // The scenario carries them to be drawn and plotted: each where the manifest has it, with its system and reach.
            SC_EXPECT(def.neighbours.size() == rs.manifest.neighbours.size());
            for (std::size_t j = 0; j < def.neighbours.size() && j < rs.manifest.neighbours.size(); ++j) {
                const RaidNeighbour& mn = rs.manifest.neighbours[j];
                SC_EXPECT(def.neighbours[j].id == mn.id && def.neighbours[j].system == mn.defence.system);
                SC_EXPECT_NEAR(def.neighbours[j].radius_m, mn.defence.radius_m, 1.0);
                SC_EXPECT(Dist2d(def.neighbours[j].position, mn.enu) < 1.0);
                // The regiment's other Osa batteries fight in the battery fire model, with the launchers that work.
                SC_EXPECT(def.neighbours[j].fights == (mn.defence.system == "osa" && std::lround(4.0 * mn.function) >= 1 && mn.missiles != 0));
                fighting += def.neighbours[j].fights ? 1 : 0;
            }
            ScenarioRunner runner(std::move(def), std::move(console));
            MissionBridge bridge(rs.manifest, c.Data(), seed);
            while (!runner.Finished() && !bridge.UnitDestroyed() && runner.Time() < rs.manifest.end_s + 60.0) {
                runner.Step(0.1);
                bridge.Step(runner);
            }
            const PackageOutcome o = bridge.Finish(runner);
            kills += bridge.NeighbourKills();
            for (const LossRecord& l : o.losses) credited += l.by != rs.manifest.own_object ? 1 : 0;
            // A cruise missile a neighbour shot down is its kill too, though no crew is lost.
            for (const std::string& by : o.missiles_downed) credited += by != rs.manifest.own_object ? 1 : 0;
            for (const RaidNeighbour& nb : rs.manifest.neighbours) {
                fired += std::find(o.fired.begin(), o.fired.end(), nb.id) != o.fired.end() ? 1 : 0;
                if (!runner.NeighbourFights(nb.id)) continue;
                // A fighting battery's missiles are the runner's count.
                int spent = 0;
                for (const auto& mb : o.missiles_by) spent += mb.first == nb.id ? mb.second : 0;
                SC_EXPECT(spent == runner.NeighbourLaunches(nb.id));
                fighting_launches += spent;
            }
            c.CompletePlayerMission(o, rs.manifest.start_h + runner.Time() / 3600.0);
            ++played;
        }
    }
    std::printf("    %d raids played: %d neighbouring defences in reach (%d Osa batteries fighting, %d missiles), %d of them fired, %d aircraft they shot down\n",
                played, neighbours, fighting, fighting_launches, fired, kills);
    SC_EXPECT(played >= 2 && neighbours >= played && fired > 0);
    SC_EXPECT(credited == kills);  // the neighbours' kills are theirs, not the battery's
}

SC_TEST("air war: cruise missiles fly in the war's year, from their stock, at fixed targets") {
    // 1985: the Pact's Kh-22s from its bombers; NATO's Tomahawk (1986) and CALCM (1988) not yet.
    {
        const AirWarData d = Load("warsaw_pact");
        SC_EXPECT(d.theatre.year == 1985);
        AirCampaign c;
        const std::vector<Package> ps = PlanDays(d, 4, 3.0, &c);
        int salvos = 0, fired = 0;
        for (const Package& p : ps) {
            if (p.kind != MissionKind::Missile) {
                SC_EXPECT(p.Missiles() == 0);
                continue;
            }
            ++salvos;
            SC_EXPECT(p.Aircraft() == 0 && p.flights.size() == 1);
            const Flight& fl = p.flights.front();
            SC_EXPECT(fl.role == FlightRole::Missile && fl.aircraft == "kh22m");
            fired += fl.count;
            SC_EXPECT(fl.route.back().tag == "target" && fl.route.front().tag == "launch");
            const IntelEntry* e = c.Intel().Find(p.target_key);
            if (e != nullptr) SC_EXPECT(!e->mobile && !IsAirDefence(e->kind) && e->kind != ObjectKind::Troops);
            double flown = 0.0;
            for (std::size_t i = 0; i + 1 < fl.route.size(); ++i) flown += Dist2d(fl.route[i].pos, fl.route[i + 1].pos);
            SC_EXPECT(flown <= d.faction.Aircraft("kh22m")->range_m + 1.0);
        }
        const AircraftType* kh = d.faction.Aircraft("kh22m");
        std::printf("    the Pact in three days: %d Kh-22 salvos, %d missiles; %.0f left of %d and %.0f a day\n", salvos, fired,
                    c.MissileStock("kh22m"), kh->stock, kh->resupply_per_day);
        SC_EXPECT(salvos > 0 && c.MissileStock("kh22m") <= kh->stock + 3.0 * kh->resupply_per_day - fired + 1e-9);
    }
    {
        const AirWarData d = Load("nato");
        AirCampaign c;
        for (const Package& p : PlanDays(d, 4, 3.0, &c)) SC_EXPECT(p.kind != MissionKind::Missile);
        SC_EXPECT(c.MissileStock("tlam_c") == 0.0 && c.MissileStock("agm86c") == 0.0);
    }
    // A later war: NATO's Tomahawks come from its ships beyond the border, through its own entries.
    {
        AirWarData d = Load("nato");
        d.theatre.year = 1990;
        AirCampaign c;
        int salvos = 0;
        for (const Package& p : PlanDays(d, 4, 3.0, &c)) {
            if (p.kind != MissionKind::Missile) continue;
            ++salvos;
            const Flight& fl = p.flights.front();
            SC_EXPECT(fl.aircraft == "tlam_c" && fl.profile == Profile::Low);
            SC_EXPECT(Dist2d(fl.route.front().pos, d.theatre.FrontFor("nato")->missile_launch) < 1.0 && fl.route[1].tag == "entry");
        }
        std::printf("    NATO in a war of 1990: %d Tomahawk salvos in three days\n", salvos);
        SC_EXPECT(salvos > 0);
    }
}

SC_TEST("air war: a Kh-22 is too fast for the Osa but not the S-75; a cruise missile shot down is never a crew lost") {
    const AirWarData d = Load("warsaw_pact");
    AirCampaign base;
    base.Init(d, 1);
    const Vec3 bridge = base.Truth()[static_cast<std::size_t>(d.theatre.IndexOf("kesmark_road_bridge"))].pos;
    int by_osa = 0, by_s75 = 0, struck = 0, crews = 0;
    for (int seed = 1; seed <= 40; ++seed) {
        std::vector<ObjectState> truth = base.Truth();
        BatteryPosture posture;
        AirStaff staff;
        Rng rs(9);
        staff.Build(d, rs, 0.0);
        Package p;
        p.id = 1;
        p.kind = MissionKind::Missile;
        p.part = DayPart::Day;
        p.target_object = "kesmark_road_bridge";
        Flight fl;
        fl.callsign = "601 10";
        fl.role = FlightRole::Missile;
        fl.aircraft = "kh22m";
        fl.count = 4;
        fl.profile = Profile::High;
        // From the north past the S-75 near Novo Varosd, down onto the bridge by the battery.
        fl.route = {{Vec3{-36000.0, 90000.0, 0.0}, 10000.0, 0.0, "launch"}, {bridge + Vec3{-7500.0, 15000.0, 0.0}, 10000.0, 0.03, "dive"},
                    {bridge, 10.0, 0.035, "target"}};
        fl.release_index = 2;
        fl.aim_pos = bridge;
        p.flights = {fl};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        const PackageOutcome o = r.Resolve(p, rc);
        for (const std::string& by : o.missiles_downed) {
            by_osa += by == "osa_21" || by == "osa_22" ? 1 : 0;
            by_s75 += by == "varosd_s75" ? 1 : 0;
        }
        struck += o.delivered ? 1 : 0;
        crews += static_cast<int>(o.losses.size());
    }
    std::printf("    40 salvos of four Kh-22s: the S-75 shot down %d, the Osas %d; %d salvos struck; crews lost %d\n", by_s75, by_osa, struck, crews);
    SC_EXPECT(by_osa == 0 && by_s75 > 0 && struck > 30 && crews == 0);
}

SC_TEST("air war: a cruise missile salvo through the battery's sector is a scenario: the missiles strike or are shot down") {
    AirWarData d = Load("nato");
    d.theatre.year = 1990;  // the Tomahawk
    AirCampaign c;
    SC_EXPECT(c.Init(d, 3u));
    const Vec3 bridge = c.Truth()[static_cast<std::size_t>(d.theatre.IndexOf("kesmark_road_bridge"))].pos;
    Package p;
    p.id = 77;
    p.kind = MissionKind::Missile;
    p.part = DayPart::Day;
    p.target_object = "kesmark_road_bridge";
    p.target_label = "Kesmark road bridge";
    p.entry = "W3";
    p.exit = "W3";
    p.tot_h = 2.0;
    Flight fl;
    fl.callsign = "Hammer 10";
    fl.role = FlightRole::Missile;
    fl.aircraft = "tlam_c";
    fl.count = 4;
    fl.profile = Profile::Low;
    fl.route = {{bridge + Vec3{-120000.0, -8000.0, 0.0}, 50.0, 2.0 - 120000.0 / 245.0 / 3600.0, "entry"}, {bridge, 10.0, 2.0, "target"}};
    fl.release_index = 1;
    fl.aim_pos = bridge;
    p.flights = {fl};
    RaidScenarioBuilder builder;
    const RaidScenario rs = builder.Build(c, p);
    SC_EXPECT(rs.ok);
    if (!rs.ok) {
        std::printf("    %s\n", rs.error.c_str());
        return;
    }
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenario(rs.json_text, kData, def, console, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(def.targets.size() == 4);
    for (const ScenarioTarget& t : def.targets) SC_EXPECT(t.target_class == "cruise_missile" && t.model == "tlam_c");
    ScenarioRunner runner(std::move(def), std::move(console));
    MissionBridge bridge_(rs.manifest, c.Data(), 3u);
    while (!runner.Finished() && !bridge_.UnitDestroyed() && runner.Time() < rs.manifest.end_s + 60.0) {
        runner.Step(0.1);
        bridge_.Step(runner);
    }
    const PackageOutcome o = bridge_.Finish(runner);
    int struck = 0;
    for (const std::string& n : o.notes) struck += n.find("strikes its target") != std::string::npos ? 1 : 0;
    std::printf("    four Tomahawks at the Kesmark bridge past the battery: %d struck, %d shot down (%d launches)\n", struck,
                static_cast<int>(o.missiles_downed.size()), runner.Launches());
    SC_EXPECT(o.losses.empty());                                         // missiles are never a crew lost
    SC_EXPECT(struck + static_cast<int>(o.missiles_downed.size()) == 4);  // each struck or was shot down
    SC_EXPECT(struck == 0 || o.delivered);
}

SC_TEST("air war (16.1): a played raid's recce photographs what its track passes near, and they reach its staff only if it gets home") {
    // An RF-4C at 7 km, above the Osa's reach, straight over battery 21 from 60 km west to 60 km east.
    AirWarData d = Load("nato");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 3u));
    const std::string battery = d.theatre.objects[static_cast<std::size_t>(c.PlayerIndex())].id;
    const Vec3 at = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
    Package p;
    p.id = 78;
    p.kind = MissionKind::Recce;
    p.part = DayPart::Day;
    p.target_object = battery;
    p.target_label = "the battery";
    p.entry = "W3";
    p.exit = "W3";
    p.tot_h = 2.0;
    Flight fl;
    fl.callsign = "Snoop 30";
    fl.role = FlightRole::Recce;
    fl.aircraft = "rf4c";
    fl.count = 1;
    fl.profile = Profile::Medium;
    const double leg_h = 60000.0 / 250.0 / 3600.0;
    fl.route = {{at + Vec3{-60000.0, 0.0, 0.0}, 7000.0, 2.0 - leg_h, "entry"}, {at, 7000.0, 2.0, "target"},
                {at + Vec3{60000.0, 0.0, 0.0}, 7000.0, 2.0 + leg_h, "exit"}};
    fl.release_index = 1;
    fl.aim_pos = at;
    p.flights = {fl};
    RaidScenarioBuilder builder;
    c.Posture().nets = false;  // in the open first: its camera's chance alone
    const RaidScenario rs = builder.Build(c, p);
    c.Posture().nets = true;
    const RaidScenario netted = builder.Build(c, p);
    SC_EXPECT(rs.ok && rs.manifest.aircraft.size() == 1 && netted.ok);
    if (!rs.ok || rs.manifest.aircraft.size() != 1 || !netted.ok) return;
    // Played to its end; `down_after_s` past its time over the battery our side destroys it (< 0: never).
    const auto play = [&](const AirWarData& data, unsigned seed, double down_after_s, const RaidScenario& scen) {
        const std::string recce = scen.manifest.aircraft[0].target_id;
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        SC_EXPECT(LoadScenario(scen.json_text, kData, def, console, &e));
        ScenarioRunner runner(std::move(def), std::move(console));
        MissionBridge bridge(scen.manifest, data, seed);
        double over_s = -1.0;
        bool downed = false;
        while (!runner.Finished() && !bridge.UnitDestroyed() && runner.Time() < rs.manifest.end_s + 60.0) {
            runner.Step(0.1);
            bridge.Step(runner);
            if (!runner.TargetAlive(recce)) continue;
            const Vec3 pos = runner.TargetPosition(recce);
            const Vec3 unit = runner.UnitPosition();
            if (over_s < 0.0 && std::hypot(pos.x - unit.x, pos.y - unit.y) < 1000.0) over_s = runner.Time();
            if (down_after_s >= 0.0 && over_s >= 0.0 && !downed && runner.Time() > over_s + down_after_s) downed = runner.DestroyTarget(recce, "a test");
        }
        return bridge.Finish(runner);
    };
    const auto has = [](const PackageOutcome& o, const std::string& id) {
        return std::find(o.recce_seen.begin(), o.recce_seen.end(), id) != o.recce_seen.end();
    };
    // Out of the Osa's reach; a neighbour on its way may still take it (then it brings nothing home either).
    int runs_home = 0, home = 0, lost = 0, lost_noted = 0, lost_by = 0, old_lost = 0;
    for (unsigned seed = 1; seed <= 8; ++seed) {
        const PackageOutcome o = play(c.Data(), seed, -1.0, rs);
        if (o.losses.empty()) {
            ++runs_home;
            home += has(o, battery) ? 1 : 0;
        } else {
            SC_EXPECT(o.recce_seen.empty());
        }
        const PackageOutcome x = play(c.Data(), seed, 60.0, rs);
        SC_EXPECT(!x.losses.empty());
        lost += x.recce_seen.empty() ? 0 : 1;
        for (const std::string& n : x.notes) lost_noted += n.find("its photographs lost") != std::string::npos ? 1 : 0;
        lost_by += static_cast<int>(x.photos_lost_by.size());
    }
    // Before 16.1: the battery, once it reached its release point, shot down or not.
    AirWarData before = c.Data();
    before.tuning.values["intel.recce_home"] = 0.0;
    for (unsigned seed = 1; seed <= 3; ++seed) old_lost += has(play(before, seed, 60.0, rs), battery) ? 1 : 0;
    // Under its camouflage nets, standing at its prepared place: the abstract resolver's 0.6 on the chance, the same draws.
    int netted_home = 0, netted_runs = 0;
    for (unsigned seed = 1; seed <= 8; ++seed) {
        const PackageOutcome o = play(c.Data(), seed, -1.0, netted);
        if (!o.losses.empty()) continue;
        ++netted_runs;
        netted_home += has(o, battery) ? 1 : 0;
    }
    std::printf("    a recce over the battery at 7 km: photographed it %d of %d home (under its nets %d of %d), %d of 8 shot down past it (%d noted); "
                "before 16.1 %d of 3\n",
                home, runs_home, netted_home, netted_runs, lost, lost_noted, old_lost);
    SC_EXPECT(runs_home >= 4 && home * 10 >= runs_home * 6);  // its camera's 0.85 right over it
    SC_EXPECT(netted_runs == runs_home && netted_home <= home);  // 0.51: never photographed where in the open it was not
    SC_EXPECT(lost == 0 && lost_noted >= 4 && lost_by == lost_noted);
    SC_EXPECT(old_lost >= 1);
}

SC_TEST("air war (16.1): an abstract recce's photographs reach its staff only if it gets home; the draws as before") {
    AirWarData d = Load("nato");
    AirCampaign base;
    base.Init(d, 1);
    const std::string battery = d.theatre.objects[static_cast<std::size_t>(base.PlayerIndex())].id;
    const Vec3 at = base.Truth()[static_cast<std::size_t>(base.PlayerIndex())].pos;
    const Vec3 s125 = base.Truth()[static_cast<std::size_t>(d.theatre.IndexOf("kecel_s125"))].pos;
    const Vec3 s75 = base.Truth()[static_cast<std::size_t>(d.theatre.IndexOf("varosd_s75"))].pos;
    // Over the battery to photograph it, then home over the S-125 and the S-75.
    const auto run = [&](const AirWarData& data, int seed) {
        std::vector<ObjectState> truth = base.Truth();
        BatteryPosture posture;
        AirStaff staff;
        Rng rs(9);
        staff.Build(data, rs, 0.0);
        Package p;
        p.id = 1;
        p.kind = MissionKind::Recce;
        p.part = DayPart::Day;
        p.target_object = battery;
        Flight fl;
        fl.callsign = "Snoop 31";
        fl.role = FlightRole::Recce;
        fl.aircraft = "rf4c";
        fl.count = 1;
        fl.profile = Profile::Medium;
        fl.route = {{at + Vec3{-30000.0, 0.0, 0.0}, 4000.0, 0.0, "entry"}, {at, 4000.0, 0.1, "target"}, {s125, 4000.0, 0.2, "egress"},
                    {s75, 4000.0, 0.3, "egress"}, {s75 + Vec3{0.0, 40000.0, 0.0}, 4000.0, 0.4, "exit"}};
        fl.release_index = 1;
        fl.aim_pos = at;
        p.flights = {fl};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &data;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        Resolver r;
        return r.Resolve(p, rc);
    };
    AirWarData before = d;
    before.tuning.values["intel.recce_home"] = 0.0;
    int lost_with = 0, home_with = 0, same = 0;
    for (int seed = 1; seed <= 80; ++seed) {
        const PackageOutcome o = run(d, seed);
        const PackageOutcome x = run(before, seed);
        same += o.losses.size() == x.losses.size() ? 1 : 0;
        bool noted = false;
        for (const std::string& n : o.notes) noted = noted || n.find("lost with its photographs") != std::string::npos;
        if (o.losses.empty()) {
            SC_EXPECT(o.recce_seen == x.recce_seen);  // home: what it photographed, as before
            home_with += o.recce_seen.empty() ? 0 : 1;
        } else {
            SC_EXPECT(o.recce_seen.empty());
            SC_EXPECT(noted == !x.recce_seen.empty());  // it had photographs, before 16.1 delivered all the same
            lost_with += noted ? 1 : 0;
        }
    }
    std::printf("    an abstract recce over the battery and home past an S-125 and an S-75: %d of 80 home with photographs, %d lost with them\n",
                home_with, lost_with);
    SC_EXPECT(same == 80);
    SC_EXPECT(home_with > 0 && lost_with > 0);
}

SC_TEST("air war (16.1): at night a recce photographs little with a daylight camera, and less than by day with a night fit") {
    AirWarData d = Load("nato");
    const AircraftType* rf4c = d.faction.Aircraft("rf4c");
    SC_EXPECT(rf4c != nullptr && (rf4c->night || rf4c->all_weather));
    if (rf4c == nullptr) return;
    SC_EXPECT_NEAR(RecceNightFactor(false, *rf4c, d.tuning), 1.0, 1e-12);
    SC_EXPECT_NEAR(RecceNightFactor(true, *rf4c, d.tuning), d.tuning.Get("intel.recce_night_capable"), 1e-12);
    AirWarData daylight = d;  // the same aircraft with a daylight camera only
    for (AircraftType& a : daylight.faction.aircraft) {
        if (a.id == "rf4c") a.night = a.all_weather = false;
    }
    SC_EXPECT_NEAR(RecceNightFactor(true, *daylight.faction.Aircraft("rf4c"), d.tuning), d.tuning.Get("intel.recce_night"), 1e-12);
    AirCampaign base;
    base.Init(d, 1);
    const std::string battery = d.theatre.objects[static_cast<std::size_t>(base.PlayerIndex())].id;
    const Vec3 at = base.Truth()[static_cast<std::size_t>(base.PlayerIndex())].pos;
    // Over the battery and straight on out, far from any defence, so that every run comes home.
    const auto photos = [&](const AirWarData& data, DayPart part) {
        int n = 0;
        for (int seed = 1; seed <= 200; ++seed) {
            std::vector<ObjectState> truth = base.Truth();
            BatteryPosture posture;
            AirStaff staff;
            Rng rs(9);
            staff.Build(data, rs, 0.0);
            Package p;
            p.id = 1;
            p.kind = MissionKind::Recce;
            p.part = part;
            p.target_object = battery;
            Flight fl;
            fl.callsign = "Snoop 31";
            fl.role = FlightRole::Recce;
            fl.aircraft = "rf4c";
            fl.count = 1;
            fl.profile = Profile::Medium;
            fl.route = {{at + Vec3{-30000.0, 0.0, 0.0}, 4000.0, 0.0, "entry"}, {at, 4000.0, 0.1, "target"}, {at + Vec3{-30000.0, 0.0, 0.0}, 4000.0, 0.2, "exit"}};
            fl.release_index = 1;
            fl.aim_pos = at;
            p.flights = {fl};
            Rng rng(static_cast<std::uint64_t>(seed));
            ResolveContext rc;
            rc.data = &data;
            rc.truth = &truth;
            rc.posture = &posture;
            rc.staff = &staff;
            rc.rng = &rng;
            Resolver r;
            const PackageOutcome o = r.Resolve(p, rc);
            if (!o.losses.empty()) continue;
            n += std::find(o.recce_seen.begin(), o.recce_seen.end(), battery) != o.recce_seen.end() ? 1 : 0;
        }
        return n;
    };
    const int day = photos(d, DayPart::Day), night_fit = photos(d, DayPart::Night), night_camera = photos(daylight, DayPart::Night);
    std::printf("    the battery photographed in 200 runs: by day %d, at night with the RF-4C's night fit %d, with a daylight camera %d\n", day,
                night_fit, night_camera);
    SC_EXPECT(day > 0 && night_fit < day && night_camera < night_fit);
    SC_EXPECT(night_camera * 3 < day);
}

SC_TEST("air war (21.1): under the enemy's air superiority a battery marching by day is seen; in the air operation, or by night, not") {
    AirWarData d = Load("warsaw_pact");
    d.tuning.values["reach.march_seen_per_h"] = 1.0;  // seen each hour on the road, for the test
    std::string e;
    AirCampaign c;
    SC_EXPECT(c.Init(d, 3u, &e));
    auto run_to = [](AirCampaign& k, double h) {
        while (k.Now() < h - 1e-9) {
            if (k.Advance(h)) k.SkipPlayerMission();
        }
    };
    const std::size_t me = static_cast<std::size_t>(c.PlayerIndex());
    const double ten = 10.0 - d.theatre.start_hour;  // 10:00 on the first day, in campaign hours
    auto march = [&](double from_h, double hours) {
        run_to(c, from_h);
        const Vec3 at = c.Truth()[me].pos;
        c.RelocateBattery(at + Vec3{-6000.0, 4000.0, 0.0}, hours);
        run_to(c, from_h + hours + 0.5);
        return c.MarchSightings();
    };
    // The Pact's air operation (its first two days) flies no air superiority: a march by day is not seen.
    SC_EXPECT(!c.AirSuperiority());
    SC_EXPECT(march(ten, 3.0) == 0);
    // Its support of the front does: three hours on the road by day on the third day, three pilots' reports.
    run_to(c, 48.0 + ten);
    SC_EXPECT(c.AirSuperiority());
    const int by_day = march(48.0 + ten, 3.0);
    std::printf("    the third day's march by day seen %d times\n", by_day);
    SC_EXPECT(by_day == 3);
    bool logged = false;
    for (const JournalEntry& j : c.Journal()) logged = logged || (j.kind == "intel" && !j.visible && j.text.find("SAM launchers seen on the road") == 0);
    SC_EXPECT(logged);
    // By night (from 23:00) none.
    SC_EXPECT(march(48.0 + 13.0 + ten, 3.0) == by_day);
    // A campaign saved before 21.1 replays without it (reach.mode 0, the save's "reach_mode").
    SC_EXPECT(SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json").find("\"reach_mode\"") != std::string::npos);
    AirWarData before = d;
    before.tuning.values["reach.mode"] = 0.0;
    AirCampaign old;
    SC_EXPECT(old.Init(before, 3u, &e));
    run_to(old, 48.0 + ten);
    old.RelocateBattery(old.Truth()[me].pos + Vec3{-6000.0, 4000.0, 0.0}, 3.0);
    run_to(old, 48.0 + ten + 3.5);
    SC_EXPECT(old.MarchSightings() == 0);
}

SC_TEST("air war (18.3): the analysts' double taps: a second raid the warning net saw on the same object within the hour") {
    std::vector<ObservedRaid> seen(3);
    seen[0].h = 10.0;
    seen[0].target_object = 4;
    seen[1].h = 10.2;
    seen[1].target_object = 7;
    seen[2].h = 12.0;
    seen[2].target_object = 4;
    ObservedRaid r;
    r.h = 10.6;
    r.target_object = 4;
    SC_EXPECT_NEAR(DoubleTapGapH(seen, r, 1.0), 0.6, 1e-9);  // 36 min after the raid at 10:00; the one at 12:00 is after it
    r.h = 11.5;
    SC_EXPECT(DoubleTapGapH(seen, r, 1.0) < 0.0);            // 90 min: not within the hour
    r.target_object = -1;
    r.h = 10.3;
    SC_EXPECT(DoubleTapGapH(seen, r, 1.0) < 0.0);            // an empty field is nobody's object
    r.target_object = 7;
    SC_EXPECT_NEAR(DoubleTapGapH(seen, r, 1.0), 0.1, 1e-9);
    SC_EXPECT(DoubleTapGapH(seen, seen[0], 1.0) < 0.0);      // a raid is not its own second
}

SC_TEST("air war (18.1): our side's journal says of a played raid what the battery reported from its records, not what happened") {
    const AirWarData d = Load("warsaw_pact");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 21));
    bool pending = false;
    for (int k = 0; k < 96 && !pending; ++k) pending = c.Advance(c.Now() + 1.0);
    SC_EXPECT(pending);
    if (!pending) return;
    const Package& p = *c.PlayerMission();
    int flight = -1;
    for (std::size_t i = 0; i < p.flights.size() && flight < 0; ++i) {
        const AircraftType* a = d.faction.Aircraft(p.flights[i].aircraft);
        if (a != nullptr && !a->drone) flight = static_cast<int>(i);
    }
    SC_EXPECT(flight >= 0);
    const bool missiles = p.Missiles() > 0;
    // The truth: two of its aircraft down to the battery. The records: one kill reported (the other never logged).
    PackageOutcome o;
    o.package_id = p.id;
    o.played = true;
    for (int k = 0; k < 2; ++k) {
        LossRecord l;
        l.flight = flight;
        l.by = d.theatre.objects[static_cast<std::size_t>(c.PlayerIndex())].id;
        o.losses.push_back(l);
    }
    o.reported = true;
    o.reported_destroyed = 1;
    o.reported_missiles = 3;
    o.reported_targets = 4;
    const std::size_t from = c.Journal().size();
    c.CompletePlayerMission(o, c.Now() + 0.25);
    bool reported = false, warned = false, enemy_knows = false;
    for (std::size_t i = from; i < c.Journal().size(); ++i) {
        const JournalEntry& j = c.Journal()[i];
        if (j.visible) std::printf("    our side: %s\n", j.text.c_str());
        reported = reported || (j.visible && j.kind == "player_mission" &&
                                j.text.find("the battery reports 1 destroyed of 4 targets plotted in its sector, 3 missiles fired.") != std::string::npos);
        warned = warned || (j.visible && j.who == "warning net" && j.text.find(", 1 shot down") != std::string::npos);
        enemy_knows = enemy_knows || (!j.visible && j.kind == "result" && j.text.find("lost 2 of") != std::string::npos);
    }
    SC_EXPECT(reported);
    SC_EXPECT(warned);
    SC_EXPECT(missiles || enemy_knows);  // the enemy counts its own losses as they were
    // The report is part of the saved action: the loaded campaign's journal is the same.
    const std::string text = SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json");
    AirCampaign loaded;
    std::string e;
    SC_EXPECT(LoadCampaignJson(text, kData, loaded, &e));
    bool same = loaded.Journal().size() == c.Journal().size();
    for (std::size_t i = 0; same && i < c.Journal().size(); ++i) same = loaded.Journal()[i].text == c.Journal()[i].text;
    SC_EXPECT(same);
}

SC_TEST("air war (18.1): a played raid back with its battery's report still due: our side counts the neighbours' kills, then the report when the post sends it") {
    const AirWarData d = Load("warsaw_pact");
    AirCampaign c;
    SC_EXPECT(c.Init(d, 21));
    bool pending = false;
    for (int k = 0; k < 96 && !pending; ++k) {
        pending = c.Advance(c.Now() + 1.0);
        if (pending && c.PlayerMission()->Missiles() > 0) {  // aircraft wanted: a raid of cruise missiles is counted as they fell
            c.SkipPlayerMission();
            pending = false;
        }
    }
    SC_EXPECT(pending);
    if (!pending) return;
    const Package& p = *c.PlayerMission();
    const int id = p.id;
    int flight = -1;
    for (std::size_t i = 0; i < p.flights.size() && flight < 0; ++i) {
        const AircraftType* a = d.faction.Aircraft(p.flights[i].aircraft);
        if (a != nullptr && !a->drone) flight = static_cast<int>(i);
    }
    SC_EXPECT(flight >= 0);
    PackageOutcome o;
    o.package_id = id;
    o.played = true;
    LossRecord l;
    l.flight = flight;
    l.by = d.theatre.objects[static_cast<std::size_t>(c.PlayerIndex())].id;
    o.losses.push_back(l);  // the truth: one down to the battery
    o.radars_suppressed.push_back(l.by);  // ...and its radar silenced by an ARM (18.5: our side counts it from the report)
    o.report_due = true;
    const bool armed_before = c.ArmsExpected();
    const std::size_t from = c.Journal().size();
    c.CompletePlayerMission(o, c.Now() + 0.25);
    const std::string said = "the battery reports 1 destroyed of 2 targets plotted in its sector, 2 missiles fired.";
    const auto says = [&](const std::vector<JournalEntry>& journal, const std::string& what) {
        for (std::size_t i = from; i < journal.size(); ++i) {
            if (journal[i].visible && journal[i].text.find(what) != std::string::npos) return true;
        }
        return false;
    };
    const auto lost = [&](const AirCampaign& camp) {
        for (const ObservedRaid& r : camp.ObservedRaids()) {
            if (r.package == id) return r.lost;
        }
        return -1;
    };
    SC_EXPECT(!says(c.Journal(), "the battery reports"));  // not in yet
    SC_EXPECT(lost(c) == 0);                                // the warning net's count: nothing reported down
    if (!armed_before) SC_EXPECT(!c.ArmsExpected());        // nor the ARM attack: the report has not come
    SC_EXPECT(c.NoteBatteryReport(id, 1, 2, 2, 1));
    SC_EXPECT(!c.NoteBatteryReport(id, 1, 2, 2));  // once
    SC_EXPECT(!c.NoteBatteryReport(-5, 1, 2, 2));  // no such package
    SC_EXPECT(says(c.Journal(), said));
    SC_EXPECT(lost(c) == 1);
    SC_EXPECT(c.ArmsExpected());  // the ARM launch its launcher reported
    if (!armed_before) SC_EXPECT(says(c.Journal(), "the regiment orders the batteries to the ARM drill"));
    // The report is an action of its own: the loaded campaign has it at the same place.
    const std::string text = SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json");
    AirCampaign loaded;
    std::string e;
    SC_EXPECT(LoadCampaignJson(text, kData, loaded, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(says(loaded.Journal(), said) && lost(loaded) == 1 && loaded.ArmsExpected());
    SC_EXPECT(loaded.Journal().size() == c.Journal().size());
}

// ---------------------------------------------------------------- track F, F2.4: the planner reads the air front

namespace {

// An entry `beyond_m` beyond the front's line into our country, at `along_m` along it.
IntelEntry EntryBeyond(const LineOfContact& l, const std::string& key, ObjectKind kind, double along_m, double beyond_m, double first_h = -1e9) {
    IntelEntry e;
    e.key = key;
    e.label = key;
    e.kind = kind;
    e.pos = l.PointAt(along_m) + l.InwardNormal(along_m) * beyond_m;
    e.value = 0.6;
    e.first_h = first_h;
    return e;
}

std::vector<std::string> Keys(const std::vector<const IntelEntry*>& v) {
    std::vector<std::string> out;
    for (const IntelEntry* e : v) out.push_back(e->key);
    return out;
}

bool HasKey(const std::vector<std::string>& v, const std::string& k) { return std::find(v.begin(), v.end(), k) != v.end(); }

}  // namespace

SC_TEST("air front (F2.4): close support, helicopter raids and harassment reach a sector's air front further; at 0 the fixed depths") {
    AirWarData d = Load("nato");
    d.tuning.values["c2.live_mode"] = 1.0;
    const FrontDef* front = d.theatre.FrontFor(d.faction.front);
    SC_EXPECT(front != nullptr);
    if (front == nullptr) return;
    LineOfContact line;
    line.Build(*front, d.tuning.Get("air_front.station_m"));
    SC_EXPECT(line.SectorCount() >= 2);
    if (line.SectorCount() < 2) return;
    // Targets in the first sector, a little way along it, and the same in the second.
    const double a0 = 0.5 * (line.Sector(0).from_m + line.Sector(0).to_m);
    const double a1 = 0.5 * (line.Sector(1).from_m + line.Sector(1).to_m);
    SC_EXPECT(line.SectorAt(a0) == 0 && line.SectorAt(a1) == 1);
    IntelPicture intel;
    for (int s = 0; s < 2; ++s) {
        const double a = s == 0 ? a0 : a1;
        const std::string n = std::to_string(s);
        intel.entries.push_back(EntryBeyond(line, "troops30_" + n, ObjectKind::Troops, a, 30000.0));
        intel.entries.push_back(EntryBeyond(line, "troops50_" + n, ObjectKind::Troops, a, 50000.0));
        intel.entries.push_back(EntryBeyond(line, "troops65_" + n, ObjectKind::Troops, a, 65000.0));
        intel.entries.push_back(EntryBeyond(line, "bridge35_" + n, ObjectKind::Bridge, a, 35000.0));
        intel.entries.push_back(EntryBeyond(line, "bridge80_" + n, ObjectKind::Bridge, a, 80000.0));
        intel.entries.push_back(EntryBeyond(line, "bridge95_" + n, ObjectKind::Bridge, a, 95000.0));
        // Learned in the war at 30 h, 40 km in: battlefield interdiction only with the air front 20 km forward.
        intel.entries.push_back(EntryBeyond(line, "depot40_" + n, ObjectKind::Depot, a, 40000.0, 30.0));
    }
    AirStaff staff;
    PoliticsState politics;
    PlanContext pc;
    pc.data = &d;
    pc.staff = &staff;
    pc.intel = &intel;
    pc.politics = &politics;
    pc.now_h = 40.0;
    pc.front_line = &line;
    Planner planner;
    const auto admitted = [&](MissionKind mk) { return Keys(planner.CandidatesFor(pc, mk)); };
    // No air front (and the view off: air_front.mode 0, its vectors empty): 40, 25 and 70 km, the BAI area 30 km.
    const std::vector<double> none;
    pc.air_front.line = &line;
    pc.air_front.depth_m = &none;
    pc.air_front.helo_depth_m = &none;
    SC_EXPECT(!pc.air_front.On());
    const std::vector<std::string> cas0 = admitted(MissionKind::Cas), helo0 = admitted(MissionKind::HeloRaid),
                                   har0 = admitted(MissionKind::Harassment), str0 = admitted(MissionKind::Strike);
    for (const char* n : {"0", "1"}) {
        const std::string s(n);
        SC_EXPECT(HasKey(cas0, "troops30_" + s) && !HasKey(cas0, "troops50_" + s));
        SC_EXPECT(!HasKey(helo0, "troops30_" + s) && !HasKey(helo0, "bridge35_" + s));
        SC_EXPECT(HasKey(har0, "troops65_" + s) && !HasKey(har0, "bridge80_" + s));
        SC_EXPECT(HasKey(str0, "depot40_" + s));  // beyond the BAI area: the ATO's own target
    }
    // Mode 1 with every sector at 0: the same lists, in the same order.
    const std::vector<double> zero(line.SectorCount(), 0.0);
    pc.air_front.depth_m = &zero;
    pc.air_front.helo_depth_m = &zero;
    SC_EXPECT(pc.air_front.On());
    SC_EXPECT(admitted(MissionKind::Cas) == cas0 && admitted(MissionKind::HeloRaid) == helo0 && admitted(MissionKind::Harassment) == har0 &&
              admitted(MissionKind::Strike) == str0);
    // The first sector's air front at 20 km, its helicopters' at 20 km: only its targets come into reach.
    std::vector<double> deep(line.SectorCount(), 0.0), helo(line.SectorCount(), 0.0);
    deep[0] = 20000.0;
    helo[0] = 20000.0;
    pc.air_front.depth_m = &deep;
    pc.air_front.helo_depth_m = &helo;
    const std::vector<std::string> cas = admitted(MissionKind::Cas), hr = admitted(MissionKind::HeloRaid), har = admitted(MissionKind::Harassment),
                                   str = admitted(MissionKind::Strike);
    SC_EXPECT(HasKey(cas, "troops50_0") && !HasKey(cas, "troops65_0"));  // 40 + 20 km
    SC_EXPECT(!HasKey(cas, "troops50_1"));
    SC_EXPECT(HasKey(hr, "troops30_0") && HasKey(hr, "bridge35_0") && !HasKey(hr, "troops50_0"));  // 25 + 20 km
    SC_EXPECT(!HasKey(hr, "troops30_1"));
    SC_EXPECT(HasKey(har, "bridge80_0") && !HasKey(har, "bridge95_0") && !HasKey(har, "bridge80_1"));  // 70 + 20 km
    SC_EXPECT(!HasKey(str, "depot40_0") && HasKey(str, "depot40_1"));  // in the BAI area now: it waits for the corps' nomination
    // The helicopters lag: the fixed-wing front alone moves close support, not the helicopters.
    helo[0] = 0.0;
    SC_EXPECT(!HasKey(admitted(MissionKind::HeloRaid), "troops30_0"));
    SC_EXPECT(HasKey(admitted(MissionKind::Cas), "troops50_0"));
    // The politics' depth is from the border, not moved by the air front.
    politics.max_depth_m = 45000.0;
    SC_EXPECT(!HasKey(admitted(MissionKind::Cas), "troops50_0"));
    politics.max_depth_m = 0.0;
    // Nomination by hand: 40 km in, the BAI area 30 km, the air front 0 or 20 km.
    const double bai = d.tuning.Get("c2.bai_depth_m");
    const IntelEntry& depot = intel.entries[6];
    SC_EXPECT(!NominationWaits(d, depot, bai + 10000.0, 40.0));
    SC_EXPECT(!NominationWaits(d, depot, bai + 10000.0, 40.0, 0.0));
    SC_EXPECT(NominationWaits(d, depot, bai + 10000.0, 40.0, 20000.0));
    SC_EXPECT(!NominationWaits(d, depot, bai + 10000.0, 30.0 + d.faction.c2.nomination_h, 20000.0));
    // The Pact's helicopter umbrella goes forward with the air front.
    const Vec3 entry{0.0, 0.0, 0.0};
    const Vec3 target = line.PointAt(a0) + line.InwardNormal(a0) * 25000.0;
    const double um = d.tuning.Get("route.helo_umbrella_m");
    const AirFrontView off;
    SC_EXPECT(BeyondHeloUmbrella(target, entry, off, um) == (Dist2d(target, entry) > um));
    deep[0] = Dist2d(target, entry);  // the air front as far as the target from the entry: under the umbrella
    SC_EXPECT(!BeyondHeloUmbrella(target, entry, pc.air_front, um));
    deep[0] = 0.0;
    SC_EXPECT(BeyondHeloUmbrella(target, entry, pc.air_front, um) == BeyondHeloUmbrella(target, entry, off, um));
}

SC_TEST("air war (13.1): each faction's war aims, and our analysts' estimate of them from the raids our side saw") {
    for (const char* f : {"rebels", "neutral", "warsaw_pact", "nato"}) {
        const AirWarData d = Load(f);
        SC_EXPECT(!d.faction.aims.empty());
    }
    const AirWarData d = Load("nato");
    SC_EXPECT(d.faction.aims.size() == 3);
    // By hand: four raids on our radars and SAM sites and one on a bridge in two days: the rollback's aim.
    std::vector<TheatreObject> objects(3);
    objects[0].kind = ObjectKind::SamSite;
    objects[1].kind = ObjectKind::Bridge;
    objects[2].kind = ObjectKind::Troops;
    std::vector<ObservedRaid> seen;
    auto raid = [&seen](double h, int object) {
        ObservedRaid r;
        r.h = h;
        r.target_object = object;
        seen.push_back(r);
    };
    raid(1.0, 2);  // older than the two days at 60
    raid(20.0, 0);
    raid(30.0, 0);
    raid(40.0, 0);
    SC_EXPECT(AimSeen(seen, objects, d.faction.aims, 60.0, 48.0, 4, 0.5) == -1);  // too few yet
    raid(50.0, 1);
    SC_EXPECT(AimSeen(seen, objects, d.faction.aims, 60.0, 48.0, 4, 0.5) == 0);
    raid(55.0, 1);
    raid(56.0, 1);
    raid(57.0, 1);  // now four of the seven on bridges: interdiction
    SC_EXPECT(AimSeen(seen, objects, d.faction.aims, 60.0, 48.0, 4, 0.5) == 1);
    // In a campaign: the Pact's air operation shows in our analysts' estimate, and the debrief tells the aims.
    const AirWarData p = Load("warsaw_pact");
    AirCampaign c;
    std::string e;
    SC_EXPECT(c.Init(p, 2u, &e));
    while (c.Now() < 48.0 - 1e-9) {
        if (c.Advance(48.0)) c.SkipPlayerMission();
    }
    SC_EXPECT(c.ToldAim() != nullptr && c.ToldAim()->phases.front() == "air_operation");
    bool told = false;
    for (const JournalEntry& j : c.Journal()) told = told || (j.visible && j.text.find("the enemy is carrying out an air operation") != std::string::npos);
    SC_EXPECT(told);
    SC_EXPECT(c.EnemyMind().find("War aim: Take the air in two days") != std::string::npos);
}

SC_TEST("air war (13.2): what our objects support: a dependant's supply the best of its alternatives, and what a loss would cut") {
    const AirWarData d = Load("warsaw_pact");
    SC_EXPECT(!d.theatre.dependants.empty());
    const DependantDef* north = nullptr;
    for (const DependantDef& x : d.theatre.dependants) north = x.id == "north_supply" ? &x : north;
    SC_EXPECT(north != nullptr);
    if (north == nullptr) return;
    // By hand: both bridges whole, the road carries all; the road down, the rail's 0.6; the road half worked, the rail's.
    std::map<std::string, double> f = {{"kesmark_road_bridge", 1.0}, {"kesmark_rail_bridge", 1.0}};
    const auto working = [&f](const std::string& id) { return f.count(id) > 0 ? f.at(id) : 1.0; };
    SC_EXPECT_NEAR(SupplyShare(*north, working), 1.0, 1e-12);
    SC_EXPECT_NEAR(SupplyShare(*north, working, "kesmark_road_bridge"), 0.6, 1e-12);
    const DependantDef* most = nullptr;
    SC_EXPECT_NEAR(SupplyCut(d.theatre.dependants, "kesmark_road_bridge", working, &most), 0.7 * 0.4, 1e-12);
    SC_EXPECT(most == north);
    SC_EXPECT_NEAR(SupplyCut(d.theatre.dependants, "kesmark_rail_bridge", working), 0.0, 1e-12);  // the road carries it all
    f["kesmark_road_bridge"] = 0.0;                                                               // the road down: the rail counts
    SC_EXPECT_NEAR(SupplyCut(d.theatre.dependants, "kesmark_rail_bridge", working), 0.7 * 0.6, 1e-12);
    // The nation's extends the tuned theatre: both lists, its own objects checked.
    AirWarData n;
    std::string e;
    SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia_nation.json", "air_war/faction_nato.json", n, &e));
    SC_EXPECT(n.theatre.dependants.size() == d.theatre.dependants.size() + 4);
}

SC_TEST("air war (13.3): with roles.mode 1 the enemy's packages say what a loss would cut; a save carries the switch") {
    AirWarData d = Load("warsaw_pact");
    d.tuning.values["roles.mode"] = 1.0;
    AirCampaign c;
    const std::vector<Package> ps = PlanDays(d, 4u, 3.0, &c);
    int said = 0;
    for (const Package& p : ps) {
        for (const std::string& w : p.rationale) said += w.find("goes short") != std::string::npos ? 1 : 0;
    }
    std::printf("    %d of %zu packages say what goes short\n", said, ps.size());
    SC_EXPECT(said > 0);
    SC_EXPECT(SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json").find("\"roles_mode\"") != std::string::npos);
}
