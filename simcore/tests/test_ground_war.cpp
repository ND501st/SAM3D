// Track F, F3.3: the ground war's clock and its line (simcore/ground_war/ground_war.hpp; docs/fronts/03_GROUND_WAR.md
// sections 2, 3.3 and 12). A hand case on a straight 100 km line: the first hour's advance and losses from F3.2's
// sector model with the same inputs, the line's penetration drawn over its stations and the distances that follow it; a
// river that holds the attack at its bank until crossed; the order the axes are resolved in changing nothing; the
// campaign at ground.mode 0 and on the district theatre unchanged; the save's key; the nation's war moving its line.
#include <array>
#include <chrono>
#include <map>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "simcore/air_war.hpp"
#include "simcore/air_war/save.hpp"
#include "simcore/command.hpp"
#include "simcore/ground_war.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;
using namespace simcore::groundwar;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

const GroundTables& Tables() {
    static GroundTables t;
    static bool loaded = false;
    if (!loaded) {
        std::string e;
        if (!LoadGroundTables(kData, t, &e)) std::printf("    %s\n", e.c_str());
        loaded = true;
    }
    return t;
}

Vec3 Km(double e, double n) { return Vec3{e * 1000.0, n * 1000.0, 0.0}; }

command::OobUnit Division(const std::string& id, int tanks, int men) {
    command::OobUnit u;
    u.id = id;
    u.name = id;
    u.kind = "division";
    u.equipment.push_back({"t55", tanks});
    u.personnel.conscripts = men;
    u.personnel.basis = "test";
    return u;
}

GroundPlace At(const std::string& id, double e_km, double n_km) {
    GroundPlace p;
    p.at = id;
    p.pos = Km(e_km, n_km);
    return p;
}

EffectivenessDef Lines() {
    EffectivenessDef e;
    e.kind = EffectivenessKind::Lines;
    e.degraded_below = 0.75;
    e.ineffective_below = 0.5;
    e.hq_hit_ineffective_below = 0.6;
    return e;
}

// A straight 100 km line along the east axis from (0, 0); the enemy's bases 50 km south, so our country is north.
// Sectors: west (0-50 km), east (50-100 km).
FrontDef StraightFront() {
    FrontDef f;
    f.faction = "test";
    f.name = "test front";
    f.line = {Km(0, 0), Km(100, 0)};
    f.bases = Km(50, -50);
    SectorDef w;
    w.id = "west";
    w.name = "west";
    w.from_m = 0.0;
    w.to_m = 50000.0;
    SectorDef e;
    e.id = "east";
    e.name = "east";
    e.from_m = 50000.0;
    e.to_m = 100000.0;
    f.sectors = {w, e};
    return f;
}

// One axis: red_div (`red_tanks` T-55s) attacks north through the east sector at 75 km towards a goal 60 km in; our
// blue_div (`blue_tanks`) holds the sector in its first echelon, no security zone. With `two_axes`, a second axis
// (green_div) attacks the west sector at 25 km and blue_div holds both sectors. No draw (sigma 0) unless `draws`.
std::shared_ptr<GroundWarData> HandData(int red_tanks, int blue_tanks, bool two_axes, bool draws) {
    auto d = std::make_shared<GroundWarData>();
    d->faction = "test";
    d->tables = Tables();
    if (!draws) d->tables.draw_sigma = 0.0;
    d->enemy.faction = "test";
    d->enemy.name = "the red army";
    d->enemy.oob.units.push_back(Division("red_div", red_tanks, 10000));
    d->enemy.doctrine.effectiveness = Lines();
    d->enemy.doctrine.caps.breakthrough_km_per_day = 30.0;
    d->enemy.doctrine.caps.depth_km_per_day = 50.0;
    d->enemy.doctrine.caps.broken_km_per_day = 70.0;
    GroundPlanDef& p = d->enemy.plan;
    p.kind = PlanKind::Offensive;
    p.start_after_h = 2.0;
    ObjectiveDef goal;
    goal.id = "goal_obj";
    goal.name = "the goal";
    goal.place = At("goal", 75, 60);
    p.objectives.push_back(goal);
    AxisDef ax;
    ax.id = "east_axis";
    ax.name = "the east axis";
    ax.main = true;
    ax.route = {At("start", 75, -20), At("crossing", 75, 0), At("goal", 75, 60)};
    ax.first_echelon = {"red_div"};
    ax.objective = "goal_obj";
    ax.sector = "east";
    p.axes.push_back(ax);
    if (two_axes) {
        d->enemy.oob.units.push_back(Division("green_div", red_tanks, 10000));
        ObjectiveDef g2;
        g2.id = "west_obj";
        g2.name = "the west goal";
        g2.place = At("west_goal", 25, 60);
        p.objectives.push_back(g2);
        AxisDef w;
        w.id = "west_axis";
        w.name = "the west axis";
        w.route = {At("w_start", 25, -20), At("w_crossing", 25, 0), At("west_goal", 25, 60)};
        w.first_echelon = {"green_div"};
        w.objective = "west_obj";
        w.sector = "west";
        p.axes.push_back(w);
    }
    d->ours.name = "our army";
    d->ours.oob.units.push_back(Division("blue_div", blue_tanks, 10000));
    d->ours.doctrine.effectiveness = Lines();
    DeploymentDef dep;
    dep.adversary = "test";
    dep.security_zone_km = 0.0;
    DeployedUnitDef u;
    u.unit = "blue_div";
    u.role = DeployRole::FirstEchelon;
    u.sectors = two_axes ? std::vector<std::string>{"west", "east"} : std::vector<std::string>{"east"};
    dep.units.push_back(u);
    d->ours.deployments.push_back(dep);
    return d;
}

std::size_t FormationIndex(const GroundWar& g, const std::string& id) {
    for (std::size_t i = 0; i < g.Formations().size(); ++i) {
        if (g.Formations()[i].unit.id == id) return i;
    }
    return 0;
}

bool Logged(const GroundWar& g, GroundNote what) {
    for (const GroundLogEntry& e : g.Log()) {
        if (e.what == what) return true;
    }
    return false;
}

std::uint64_t JournalHash(const AirCampaign& c) {
    std::uint64_t h = 1469598103934665603ull;
    for (const JournalEntry& j : c.Journal()) {
        for (char ch : j.text) {
            h ^= static_cast<unsigned char>(ch);
            h *= 1099511628211ull;
        }
        h ^= 0x0a;
        h *= 1099511628211ull;
    }
    return h;
}

void RunTo(AirCampaign& c, double h) {
    while (c.Now() < h) {
        if (c.Advance(h)) c.SkipPlayerMission();
    }
}

}  // namespace

SC_TEST("ground war (F3.3): the first hour by hand: F3.2's advance and losses, the penetration drawn on the line") {
    const GroundTables& t = Tables();
    std::shared_ptr<GroundWarData> d = HandData(900, 100, false, false);
    LineOfContact line;
    line.Build(StraightFront(), 5000.0);
    TheatreDef theatre;  // start 06:00: the first hours are day
    GroundWar g;
    std::string e;
    SC_EXPECT(g.Build(d, line, theatre, nullptr, 7, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(g.Axes().size() == 1 && g.Formations().size() == 2);
    const Axis& x = g.Axes()[0];
    SC_EXPECT(x.sector == 1);
    SC_EXPECT_NEAR(x.along_m, 75000.0, 1e-6);
    SC_EXPECT_NEAR(x.objective_m, 60000.0, 1e-6);
    GroundEnv env;
    env.theatre = &theatre;
    // Before the plan's start nothing moves.
    g.Step(2.0, env, line);
    SC_EXPECT(!line.Moved() && x.status == AxisStatus::Waiting);
    // The hand case: both have waited 2 h at the reserve's rate; the attack is FM 101-10-1's on a prepared defence.
    const std::size_t red = FormationIndex(g, "red_div"), blue = FormationIndex(g, "blue_div");
    const double est_red = g.Formations()[red].unit.establishment, est_blue = g.Formations()[blue].unit.establishment;
    SC_EXPECT_NEAR(est_red, t.personnel_per_man * 10000.0 + t.WeightOf("t55") * 900.0, 1e-6);
    const double waited = LossOverHours(DailyLoss(t, LossAction::Reserve, 1), 2.0);
    const double s_red = est_red * (1.0 - waited), s_blue = est_blue * (1.0 - waited);
    SectorSide att;
    att.power = UnitPower(t, s_red, 1.0, 1.0);
    att.posture = Posture::Attack;
    SectorSide def;
    def.power = UnitPower(t, s_blue, 1.0, 1.0);
    def.posture = Posture::PreparedDefence;
    SectorConditions c;
    const SectorResult r = ResolveSector(t, att, def, c, d->enemy.doctrine.caps, 1.0, 1.0);
    std::printf("    hour 1: ratio %.2f (%s), %.0f m in, losses %.4f / %.4f\n", r.ratio, OppositionName(r.opposition), r.advance_km * 1000.0,
                r.attacker_loss, r.defender_loss);
    g.Step(3.0, env, line);
    SC_EXPECT(x.status == AxisStatus::Attacking);
    SC_EXPECT_NEAR(x.last_ratio, r.ratio, 1e-9);
    SC_EXPECT_NEAR(x.depth_m, r.advance_km * 1000.0, 1e-6);
    SC_EXPECT(x.depth_m > 1.0);
    SC_EXPECT_NEAR(g.Formations()[red].unit.strength, s_red * (1.0 - r.attacker_loss), 1e-6);
    // Ours lose tanks by FM 101-10-1 table 7-7's first day over 24 hours, the rest by the sector's rate.
    const TankCommitment cm = r.ratio >= 4.0 ? TankCommitment::DefendHeavy : TankCommitment::DefendModerate;
    const double tanks0 = 100.0 * (1.0 - waited);
    SC_EXPECT_NEAR(g.Formations()[blue].Tanks(), tanks0 * (1.0 - TankLossShare(t, cm, 1) / 24.0), 1e-9);
    SC_EXPECT(g.Formations()[blue].commitment == static_cast<int>(cm));
    // The line: the depth over the breakthrough's half width (75 km, its station 15), tapering linearly to 0.
    const double half = 500.0 * t.breakthrough_width_km.Mid(), taper = 1000.0 * t.taper_km.Mid();
    const auto expect_at = [&](double along_m) {
        const double off = std::fabs(along_m - 75000.0);
        if (off <= half) return x.depth_m;
        if (off >= half + taper) return 0.0;
        return x.depth_m * (1.0 - (off - half) / taper);
    };
    SC_EXPECT(line.Moved());
    for (std::size_t i = 0; i < line.StationCount(); ++i) SC_EXPECT_NEAR(line.StationOffset(i), expect_at(line.StationAlong(i)), 1e-9);
    SC_EXPECT_NEAR(line.StationOffset(15), x.depth_m, 1e-9);
    SC_EXPECT_NEAR(line.StationOffset(11), 0.0, 1e-12);
    SC_EXPECT_NEAR(line.StationOffset(4), 0.0, 1e-12);  // the west sector is untouched
    // The distances follow it: a point 30 km behind the border at 75 km is that less the depth from the line.
    SC_EXPECT_NEAR(line.DistanceTo(Km(75, 30)), 30000.0 - x.depth_m, 1e-6);
    SC_EXPECT_NEAR(line.DistanceTo(Km(20, 30)), 30000.0, 1e-6);
    SC_EXPECT_NEAR(GroundWar::SectorDepth(line, 1), x.depth_m, 1e-9);
    // Days on: it goes on, never back, never faster than the faction's cap; a day's end writes the line.
    double last = x.depth_m;
    bool monotone = true;
    for (int h = 4; h <= 3 + 24 * 5; ++h) {
        g.Step(static_cast<double>(h), env, line);
        monotone = monotone && x.depth_m >= last - 1e-9;
        last = x.depth_m;
    }
    SC_EXPECT(monotone);
    SC_EXPECT(x.depth_m <= 5.1 * 30000.0);
    SC_EXPECT(Logged(g, GroundNote::DayLine) && Logged(g, GroundNote::AxisStarts));
    for (std::size_t i = 0; i < line.StationCount(); ++i) SC_EXPECT(line.StationOffset(i) >= 0.0);
    std::printf("    after 5 days: %.1f km in, red %.0f%%, blue %.0f%% (%.1f tanks lost, %.1f reparable)\n", x.depth_m / 1000.0,
                100.0 * g.Formations()[red].unit.Fraction(), 100.0 * g.Formations()[blue].unit.Fraction(), g.Formations()[blue].tanks_lost,
                g.Formations()[blue].tanks_reparable);
    // To its end: the objective, its attackers spent, or stalled; the queue stays small (no growth hour by hour).
    g.ClearLog();
    for (int h = 4 + 24 * 5; h <= 24 * 60; h += 24) g.Step(static_cast<double>(h), env, line);
    SC_EXPECT(x.status == AxisStatus::Halted && x.halted != HaltReason::None);
    SC_EXPECT(x.depth_m <= x.objective_m + 1e-6);
    SC_EXPECT(g.QueueSize() <= 4);
    std::printf("    halted %.1f km in: %s\n", x.depth_m / 1000.0, HaltReasonName(x.halted));
}

SC_TEST("ground war (F3.3): a river holds the attack at its bank until crossed, longer with its bridge down") {
    const GroundTables& t = Tables();
    CountryDef cd;
    cd.ground.west_m = -10000.0;
    cd.ground.east_m = 110000.0;
    cd.ground.south_m = -30000.0;
    cd.ground.north_m = 70000.0;
    cd.grid_spacing_m = 1000.0;
    MapLineDef river;
    river.id = "test_river";
    river.line_class = "river";
    river.width_m = 50.0;
    river.points = {MapPoint{50000.0, 10000.0}, MapPoint{100000.0, 10000.0}};
    cd.ground.rivers.push_back(river);
    std::shared_ptr<const CountryMap> map = CountryMap::Build(cd);
    TheatreDef theatre;
    TheatreObject bridge;
    bridge.id = "test_bridge";
    bridge.kind = ObjectKind::Bridge;
    bridge.pos = Km(75, 10);
    theatre.objects.push_back(bridge);
    double held_h[2] = {0.0, 0.0};
    for (int down = 0; down < 2; ++down) {
        std::shared_ptr<GroundWarData> d = HandData(600, 100, false, false);
        LineOfContact line;
        line.Build(StraightFront(), 5000.0);
        GroundWar g;
        std::string e;
        SC_EXPECT(g.Build(d, line, theatre, map.get(), 7, &e));
        const Axis& x = g.Axes()[0];
        SC_EXPECT(x.rivers.size() == 1);
        if (x.rivers.empty()) return;
        SC_EXPECT_NEAR(x.rivers[0].depth_m, 10000.0, 1e-6);
        SC_EXPECT(x.rivers[0].bridge_object == 0 && x.rivers[0].river == "test_river");
        std::vector<ObjectState> truth(1);
        truth[0].id = "test_bridge";
        truth[0].function = down == 1 ? 0.0 : 1.0;
        GroundEnv env;
        env.theatre = &theatre;
        env.truth = &truth;
        double reached = -1.0;
        int h = 1;
        for (; h <= 24 * 30 && reached < 0.0; ++h) {
            g.Step(static_cast<double>(h), env, line);
            for (const GroundLogEntry& l : g.Log()) {
                if (l.what == GroundNote::RiverReached) {
                    reached = l.h;
                    SC_EXPECT(l.intact == (down == 0));
                }
            }
            g.ClearLog();
        }
        SC_EXPECT(reached > 0.0);
        SC_EXPECT_NEAR(x.depth_m, 10000.0, 1e-6);
        const double crossing = CrossingHours(t, down == 0, false);
        // Held at the bank for the crossing's hours, then on across.
        g.Step(reached + crossing - 1.0, env, line);
        SC_EXPECT_NEAR(x.depth_m, 10000.0, 1e-6);
        SC_EXPECT(!Logged(g, GroundNote::RiverCrossed));
        g.Step(reached + crossing + 1.0, env, line);
        SC_EXPECT(Logged(g, GroundNote::RiverCrossed));
        g.Step(reached + crossing + 24.0, env, line);
        SC_EXPECT(x.depth_m > 10000.0 || x.status == AxisStatus::Halted);
        held_h[down] = crossing;
        std::printf("    bridge %s: at the bank at %.0f h, across after %.0f h, %.1f km in a day later (%s, ratio %.2f)\n", down == 1 ? "down" : "standing",
                    reached, crossing, x.depth_m / 1000.0, x.status == AxisStatus::Halted ? HaltReasonName(x.halted) : "attacking", x.last_ratio);
    }
    SC_EXPECT(held_h[1] > held_h[0]);
}

SC_TEST("ground war (F3.3): order-free: two axes sharing a defender, resolved either way round, give the same war") {
    LineOfContact a_line, b_line;
    a_line.Build(StraightFront(), 5000.0);
    b_line.Build(StraightFront(), 5000.0);
    TheatreDef theatre;
    std::vector<airwar::Weather> weather(30, airwar::Weather::Clear);
    weather[2] = airwar::Weather::Poor;
    GroundEnv env;
    env.theatre = &theatre;
    env.weather = &weather;
    std::shared_ptr<GroundWarData> d = HandData(250, 160, true, true);
    GroundWar a, b;
    SC_EXPECT(a.Build(d, a_line, theatre, nullptr, 11) && b.Build(d, b_line, theatre, nullptr, 11));
    b.SetReverseOrder(true);
    a.Step(24.0 * 8, env, a_line);
    b.Step(24.0 * 8, env, b_line);
    bool same = a.Axes().size() == 2 && b.Axes().size() == 2;
    for (std::size_t k = 0; same && k < 2; ++k) same = a.Axes()[k].depth_m == b.Axes()[k].depth_m && a.Axes()[k].status == b.Axes()[k].status;
    for (std::size_t i = 0; same && i < a.Formations().size(); ++i) {
        same = a.Formations()[i].unit.strength == b.Formations()[i].unit.strength && a.Formations()[i].tanks_lost == b.Formations()[i].tanks_lost;
    }
    for (std::size_t i = 0; same && i < a_line.StationCount(); ++i) same = a_line.StationOffset(i) == b_line.StationOffset(i);
    SC_EXPECT(same);
    // blue_div holds both sectors: each axis met half of it.
    SC_EXPECT(a.Axes()[0].depth_m > 0.0 && a.Axes()[1].depth_m > 0.0);
    // The draws are keyed by sector and day: the east axis alone, built with the same seed, draws the same days.
    std::printf("    8 days: east %.1f km, west %.1f km in; draws %.3f, %.3f\n", a.Axes()[0].depth_m / 1000.0, a.Axes()[1].depth_m / 1000.0,
                a.Axes()[0].draw, a.Axes()[1].draw);
    // Another seed, another war.
    LineOfContact c_line;
    c_line.Build(StraightFront(), 5000.0);
    GroundWar c;
    SC_EXPECT(c.Build(d, c_line, theatre, nullptr, 12));
    c.Step(24.0 * 8, env, c_line);
    // (Both axes may reach their goal either way since F3.4's commanders withdraw a broken defender: the strengths differ.)
    SC_EXPECT(c.Axes()[0].depth_m != a.Axes()[0].depth_m || c.Formations()[0].unit.strength != a.Formations()[0].unit.strength);
}

SC_TEST("ground war (F3.3): ground.mode 0, and the district theatre at mode 1, leave the campaign as it was") {
    std::string e;
    AirWarData off, on;
    SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json", off, &e));
    on = off;
    on.tuning.values["ground.mode"] = 1.0;
    AirCampaign a, b;
    SC_EXPECT(a.Init(off, 21) && b.Init(on, 21));
    SC_EXPECT(a.Ground() == nullptr && b.Ground() == nullptr);  // no country map: nothing built
    RunTo(a, 72.0);
    RunTo(b, 72.0);
    SC_EXPECT(a.Journal().size() == b.Journal().size() && JournalHash(a) == JournalHash(b) && a.Packages().size() == b.Packages().size());
    SC_EXPECT(!b.FrontLine().Moved());
}

SC_TEST("ground war (F3.3): the nation's Pact war moves the line in its axes' sectors, and a save keeps ground_mode") {
    std::string e;
    AirWarData d;
    SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia_nation.json", "air_war/faction_warsaw_pact.json", d, &e));
    AirCampaign zero;
    SC_EXPECT(zero.Init(d, 21, &e));
    SC_EXPECT(zero.Ground() == nullptr);
    d.tuning.values["ground.mode"] = 1.0;
    AirCampaign c;
    SC_EXPECT(c.Init(d, 21, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(c.Ground() != nullptr);
    if (c.Ground() == nullptr) return;
    RunTo(c, 48.0);
    SC_EXPECT(c.FrontLine().Moved());
    int ground_lines = 0;
    for (const JournalEntry& j : c.Journal()) ground_lines += j.kind == "ground" ? 1 : 0;
    SC_EXPECT(ground_lines > 0);
    const GroundWar& g = *c.Ground();
    for (const Axis& x : g.Axes()) {
        std::printf("    %s (%s): %.1f km in, %s\n", x.name.c_str(), c.FrontLine().Sector(static_cast<std::size_t>(x.sector)).id.c_str(),
                    x.depth_m / 1000.0, x.status == AxisStatus::Halted ? HaltReasonName(x.halted) : "attacking");
        SC_EXPECT(x.depth_m >= 0.0 && x.depth_m < 2.0 * 70000.0);  // no runaway: two days at the broken enemy's cap at most
    }
    // Only the stations within an axis's breakthrough and taper move.
    const LineOfContact& fl = c.FrontLine();
    bool still = true;
    for (std::size_t i = 0; i < fl.StationCount(); ++i) {
        bool reached = false;
        for (const Axis& x : g.Axes()) reached = reached || std::fabs(fl.StationAlong(i) - x.along_m) <= x.half_width_m + x.taper_m;
        if (!reached) still = still && fl.StationOffset(i) == 0.0;
    }
    SC_EXPECT(still);
    // The save keeps the mode; a save without it replays at 0.
    std::string saved = SaveCampaignJson(c, "air_war/theatre_pannonia_nation.json", "air_war/faction_warsaw_pact.json");
    SC_EXPECT(saved.find("\"ground_mode\"") != std::string::npos);
    AirCampaign back;
    SC_EXPECT(LoadCampaignJson(saved, kData, back, &e));
    SC_EXPECT_NEAR(back.Data().tuning.Get("ground.mode"), 1.0, 1e-12);
    SC_EXPECT(back.Ground() != nullptr && back.Journal().size() == c.Journal().size() && JournalHash(back) == JournalHash(c));
    // A pre-F3.3 action history must come from a war without a ground front.
    // A moving front changes which raids reach the player, so reusing its
    // skip actions can ask the replay to skip a raid that never arrived.
    RunTo(zero, 48.0);
    saved = SaveCampaignJson(zero, "air_war/theatre_pannonia_nation.json", "air_war/faction_warsaw_pact.json");
    const std::size_t at = saved.find("\"ground_mode\"");
    const std::size_t end = saved.find(',', at);
    if (at != std::string::npos && end != std::string::npos) saved.erase(at, end - at + 1);
    AirCampaign old;
    SC_EXPECT(LoadCampaignJson(saved, kData, old, &e));
    SC_EXPECT_NEAR(old.Data().tuning.Get("ground.mode"), 0.0, 1e-12);
    SC_EXPECT(old.Ground() == nullptr && !old.FrontLine().Moved());
    SC_EXPECT(old.Now() == zero.Now() && JournalHash(old) == JournalHash(zero));
}

SC_TEST("ground war (F3.3): cheap: the nation's Pact ground war alone, a month of hours, well under its budget a day") {
    std::string e;
    AirWarData d;
    SC_EXPECT(LoadAirWarData(kData, "air_war/theatre_pannonia_nation.json", "air_war/faction_warsaw_pact.json", d, &e));
    auto gd = std::make_shared<GroundWarData>();
    SC_EXPECT(LoadGroundWarData(kData, "warsaw_pact", *gd, &e));
    const FrontDef* front = d.theatre.FrontFor(d.faction.front);
    SC_EXPECT(front != nullptr && d.country != nullptr);
    if (front == nullptr || d.country == nullptr) return;
    LineOfContact line;
    line.Build(*front, d.tuning.Get("air_front.station_m"));
    GroundWar g;
    SC_EXPECT(g.Build(gd, line, d.theatre, d.country.get(), 21, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    std::vector<airwar::Weather> weather(30, airwar::Weather::Clear);
    std::vector<ObjectState> truth(d.theatre.objects.size());
    GroundEnv env;
    env.theatre = &d.theatre;
    env.weather = &weather;
    env.truth = &truth;
    g.SetProfiling(true);
    const auto t0 = std::chrono::steady_clock::now();
    for (int h = 1; h <= 24 * 30; ++h) {
        g.Step(static_cast<double>(h), env, line);
        g.ClearLog();
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("    30 days in %.2f ms (%.3f ms a day); combat %.2f, decisions %.2f, movement %.2f, line %.2f ms\n", ms, ms / 30.0,
                g.Profile().Ms(GroundProfile::Combat), g.Profile().Ms(GroundProfile::Decisions), g.Profile().Ms(GroundProfile::Movement),
                g.Profile().Ms(GroundProfile::Line));
    SC_EXPECT(ms / 30.0 < 20.0);
    SC_EXPECT(g.Profile().hours == 24u * 30u);
}

SC_TEST("ground manoeuvre: a pressed flank yields independently, then regroups inside the centre") {
    Axis x;
    x.status=AxisStatus::Attacking;
    x.shaped=true;
    x.half_width_m=2000.;
    x.depth_m=2100.;
    x.wing_m[0]=x.wing_m[1]=2000.;
    x.pressure[0]=-1.;
    x.pressure[1]=1.;
    SC_EXPECT(GroundWar::StepWings(x,2000.));
    SC_EXPECT(x.wing_m[0]<2000. && x.wing_m[1]==2100.);
    const double prior=x.wing_m[0];
    SC_EXPECT(GroundWar::FlankSupport(x)<1.);
    x.pressure[0]=x.pressure[1]=0.;
    SC_EXPECT(GroundWar::StepWings(x,2100.) && x.wing_m[0]>prior);
    x.status=AxisStatus::Counterattacked;
    x.depth_m=200.;
    SC_EXPECT(GroundWar::StepWings(x,2100.));
    SC_EXPECT(x.wing_m[0]>=0. && x.wing_m[1]<=200.);
    x.depth_m=0.;
    GroundWar::StepWings(x,200.);
    SC_EXPECT(x.wing_m[0]==0. && x.wing_m[1]==0. && GroundWar::FlankSupport(x)==1.);
}

SC_TEST("ground manoeuvre: hulls, aircraft and formation tracks agree during a leg and a disabling hit") {
    LineOfContact line;
    line.Build(StraightFront(),5000.);
    TheatreDef theatre;
    GroundEnv env;
    env.theatre=&theatre;
    GroundWar war;
    auto d=HandData(900,100,false,false);
    SC_EXPECT(war.Build(d,line,theatre,nullptr,11));
    war.StartVehicles(line,true,true);
    const auto fi=FormationIndex(war,"red_div");
    war.Step(3.,env,line);
    const auto tr=war.FormationTrack(fi);
    SC_EXPECT(war.Manoeuvre() && tr.count>0 && tr.Velocity().y>0.);
    const auto& fleet=war.MotorPool()[fi];
    const Hull* target=nullptr;
    Vec3 centre{};
    for (const auto& v:fleet) if (v.Operational()) {
        centre+=war.VehiclePosition(v,3.5);
        if (v.moving) target=&v;
    }
    SC_EXPECT(target && tr.count>0);
    if (!target || !tr.count) return;
    SC_EXPECT_NEAR((centre*(1./tr.count)-tr.At(.5)).Length(),0.,1e-6);
    const auto midpoint=war.VehiclePosition(*target,3.5);
    SC_EXPECT(war.NearestHull(fi,midpoint,.01,3.5)==target);
    SC_EXPECT(war.NearestHull(fi,midpoint,.01,3.)!=target);
    SC_EXPECT(war.StrikeHull(target->id,3.5,"pilot","test",.5));
    SC_EXPECT(!war.StrikeHull(target->id,3.6,"pilot","test",1.));
    SC_EXPECT(war.FormationTrack(fi).count==tr.count-1);
    SC_EXPECT_NEAR((war.VehiclePosition(*target,3.99)-midpoint).Length(),0.,1e-6);
    war.ServiceVehicles(8.,[](const Hull&,int){return true;});
    war.ServiceVehicles(21.,[](const Hull&,int){return true;});
    SC_EXPECT(war.FormationTrack(fi).count==tr.count && target->Operational());
}

SC_TEST("ground manoeuvre: a broken force leaves contact and its survivors move back over time") {
    LineOfContact line;
    line.Build(StraightFront(),5000.);
    TheatreDef theatre;
    GroundEnv env;
    env.theatre=&theatre;
    GroundWar war;
    auto d=HandData(900,100,false,false);
    SC_EXPECT(war.Build(d,line,theatre,nullptr,11));
    war.StartVehicles(line,true,true);
    const auto fi=FormationIndex(war,"red_div");
    war.Step(3.,env,line);
    for (int k=0;k<100;++k) war.CloseSupport(war.Axes()[0].sector,static_cast<int>(fi));
    war.Step(4.,env,line);
    const auto& f=war.Formations()[fi];
    const auto tr=war.FormationTrack(fi);
    SC_EXPECT(f.spent && f.unit.posture==Posture::Withdrawal && tr.count>0);
    SC_EXPECT(tr.end.y<tr.At(.5).y && tr.At(.5).y<tr.start.y);
    SC_EXPECT((tr.end-tr.start).Length()<=24000.001);
    war.Step(5.,env,line);
    SC_EXPECT_NEAR((war.FormationTrack(fi).start-tr.end).Length(),0.,.001);
}

SC_TEST("ground manoeuvre: two shared sectors give identical orders in reverse resolution order") {
    LineOfContact left,right;
    left.Build(StraightFront(),5000.);
    right.Build(StraightFront(),5000.);
    TheatreDef theatre;
    GroundEnv env;
    env.theatre=&theatre;
    auto d=HandData(250,160,true,true);
    GroundWar a,b;
    SC_EXPECT(a.Build(d,left,theatre,nullptr,11) && b.Build(d,right,theatre,nullptr,11));
    a.StartVehicles(left,true,true);
    b.StartVehicles(right,true,true);
    b.SetReverseOrder(true);
    for (int h=1;h<=24;++h) {
        a.Step(h,env,left);
        b.Step(h,env,right);
        for (std::size_t i=0;i<a.Formations().size();++i) {
            SC_EXPECT_NEAR((a.FormationTrack(i).At(.5)-b.FormationTrack(i).At(.5)).Length(),0.,1e-8);
            SC_EXPECT(a.Formations()[i].unit.strength==b.Formations()[i].unit.strength);
        }
        for (std::size_t i=0;i<left.StationCount();++i) SC_EXPECT(left.StationOffset(i)==right.StationOffset(i));
    }
}

SC_TEST("ground manoeuvre: an air campaign restored mid-leg retains orders and old saves stay hourly") {
    AirWarData d;
    std::string error;
    const char* map="air_war/theatre_pannonia_nation.json";
    const char* faction="air_war/faction_warsaw_pact.json";
    SC_EXPECT(LoadAirWarData(kData,map,faction,d,&error));
    d.tuning.values["ground.mode"]=1.;
    auto a=std::make_unique<AirCampaign>();
    SC_EXPECT(a->Init(d,6,&error));
    RunTo(*a,9.5);
    const auto saved=SaveCampaignJson(*a,map,faction);
    auto b=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(saved,kData,*b,&error));
    if (!a->Ground() || !b->Ground()) {SC_EXPECT(false);return;}
    SC_EXPECT(a->Ground()->Manoeuvre() && b->Ground()->Manoeuvre());
    SC_EXPECT(a->Ground()->FactionFrontages() && b->Ground()->FactionFrontages());
    SC_EXPECT(a->Ground()->TerrainMovement() && b->Ground()->TerrainMovement());
    SC_EXPECT(a->Ground()->CombinedArms() && b->Ground()->CombinedArms());
    const auto same=[&] {
        const auto& g=*a->Ground();
        const auto& restored=*b->Ground();
        int moving=0;
        for (std::size_t i=0;i<g.Formations().size();++i) {
            const auto track=g.FormationTrack(i);
            const auto other=restored.FormationTrack(i);
            SC_EXPECT_NEAR((track.At(.5)-other.At(.5)).Length(),0.,1e-6);
            if (track.Velocity().HorizontalLength()>.001) ++moving;
        }
        SC_EXPECT(moving>0 && JournalHash(*a)==JournalHash(*b));
    };
    same();
    RunTo(*a,10.5);
    RunTo(*b,10.5);
    same();
    d.ground_manoeuvre=false;
    auto legacy=std::make_unique<AirCampaign>();
    SC_EXPECT(legacy->Init(d,6,&error));
    RunTo(*legacy,9.5);
    auto old=SaveCampaignJson(*legacy,map,faction);
    const auto at=old.find("\"ground_manoeuvre\"");
    const auto end=old.find(',',at);
    SC_EXPECT(at!=std::string::npos && end!=std::string::npos);
    if (end!=std::string::npos) old.erase(at,end-at+1);
    auto after=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(old,kData,*after,&error));
    SC_EXPECT(after->Ground() && !after->Ground()->Manoeuvre());
    SC_EXPECT(legacy->Now()==after->Now() && JournalHash(*legacy)==JournalHash(*after));
}

SC_TEST("ground manoeuvre: adjacent divisions split the sector and all surviving serials finish the same hour") {
    LineOfContact line;
    line.Build(StraightFront(),5000.);
    TheatreDef theatre;
    GroundEnv env;
    env.theatre=&theatre;
    auto d=HandData(900,100,false,false);
    d->enemy.oob.units.push_back(Division("sister_div",900,10000));
    d->enemy.plan.axes[0].first_echelon.push_back("sister_div");
    GroundWar war;
    SC_EXPECT(war.Build(d,line,theatre,nullptr,11));
    war.StartVehicles(line,true,true);
    const auto a=FormationIndex(war,"red_div");
    const auto b=FormationIndex(war,"sister_div");
    if (a>=war.MotorPool().size() || b>=war.MotorPool().size()) {SC_EXPECT(false);return;}
    const auto& x=war.Axes()[0];
    SC_EXPECT(war.FormationTrack(a).start.x<x.along_m-.25*x.half_width_m);
    SC_EXPECT(war.FormationTrack(b).start.x>x.along_m+.25*x.half_width_m);
    war.Step(3.,env,line);
    const auto before=war.MotorPool()[a];
    war.Step(4.,env,line);
    const auto& after=war.MotorPool()[a];
    SC_EXPECT(after.size()>=before.size());
    if (after.size()<before.size()) return;
    int survivors=0;
    Vec3 centre{};
    for (std::size_t j=0;j<before.size();++j) {
        const auto& v=before[j];
        const auto& next=after[j];
        SC_EXPECT(v.id==next.id);
        if (!v.Operational() || !v.moving) continue;
        SC_EXPECT_NEAR((v.leg_end-next.pos).Length(),0.,1e-6);
        if (next.Operational()) ++survivors;
    }
    for (const auto& next:after) if (next.Operational()) centre+=next.pos;
    const auto track=war.FormationTrack(a);
    SC_EXPECT(survivors>500 && track.count>=survivors);
    if (track.count>0) SC_EXPECT_NEAR((track.start-centre*(1./track.count)).Length(),0.,1e-6);
}

SC_TEST("ground manoeuvre: faction frontages persist across commitment, raids and withdrawal") {
    for (const std::string side:{"warsaw_pact","nato","neutral","rebels"}) {
        std::string error;
        AirWarData data;
        auto gd=std::make_shared<GroundWarData>();
        SC_EXPECT(LoadAirWarData(kData,"air_war/theatre_pannonia_nation.json","air_war/faction_"+side+".json",data,&error));
        SC_EXPECT(LoadGroundWarData(kData,side,*gd,&error));
        const auto* front=data.theatre.FrontFor(data.faction.front);
        if (!front) {SC_EXPECT(false);return;}
        LineOfContact line;
        line.Build(*front,data.tuning.Get("air_front.station_m"));
        auto war=std::make_unique<GroundWar>();
        SC_EXPECT(war->Build(gd,line,data.theatre,data.country.get(),6,&error));
        war->StartVehicles(line,true,true);
        const auto index=[&](const std::string& id){
            const auto i=FormationIndex(*war,id);
            SC_EXPECT(war->Formations()[i].unit.id==id);
            return i;
        };
        struct Extent {
            double lo=1e9,hi=-1e9,depth=0.;
            double Width() const {return hi-lo;}
        };
        const auto extent=[&](const std::string& id){
            Extent e;
            int active=0;
            for (const auto& v:war->MotorPool()[index(id)]) if (v.Operational()) {
                const auto p=line.Place(v.pos);
                e.lo=std::min(e.lo,p.along_m);
                e.hi=std::max(e.hi,p.along_m);
                e.depth-=line.DistanceTo(v.pos);
                ++active;
            }
            SC_EXPECT(active>0);
            e.depth/=std::max(1,active);
            return e;
        };
        for (std::size_t i=0;i<war->Formations().size();++i) {
            const auto order=war->Assignment(i,line);
            if (war->Formations()[i].unit.side==Side::Enemy) {
                SC_EXPECT(order.name && order.width_m>0.);
            } else SC_EXPECT(!order.name);
            for (const auto& v:war->MotorPool()[i])
                if (v.enemy && v.Operational()) SC_EXPECT(line.DistanceTo(v.pos)<0.);
        }
        std::vector<ObjectState> truth(data.theatre.objects.size());
        std::vector<airwar::Weather> weather(30,airwar::Weather::Clear);
        GroundEnv env;
        env.theatre=&data.theatre;env.weather=&weather;env.truth=&truth;
        if (side=="warsaw_pact") {
            SC_EXPECT_NEAR(war->Axes()[0].half_width_m,4000.,.01);
            SC_EXPECT_NEAR(war->Assignment(index("pact_mrd_35"),line).width_m,20000.,.01);
            SC_EXPECT(extent("pact_td_9").Width()>10000.);
            SC_EXPECT(extent("pact_td_9").depth>extent("pact_mrd_35").depth+10000.);
        } else if (side=="neutral") {
            SC_EXPECT(extent("noric_lwr_1").hi<extent("noric_lwr_2").lo);
        } else if (side=="rebels") {
            SC_EXPECT(extent("rlf_bde_3").hi<extent("rlf_bde_2").lo);
            SC_EXPECT(extent("rlf_bde_4").Width()>5000.);
        } else {
            SC_EXPECT_NEAR(war->Assignment(index("nato_acr_2"),line).width_m,30000.,.01);
        }
        bool committed=false,raided=false;
        for (int h=0;h<=168;++h) {
            war->Step(h,env,line);
            war->ServiceVehicles(h,[](const Hull&,int){return true;});
            for (const auto& fleet:war->MotorPool()) for (const auto& v:fleet)
                if (v.enemy && v.Operational() && v.moving) SC_EXPECT((v.leg_end-v.pos).Length()<=24000.01);
            if (side=="warsaw_pact") {
                const auto l=extent("pact_mrd_35"),r=extent("pact_mrd_39");
                SC_EXPECT(l.Width()>16000. && r.Width()>16000. && l.hi<r.lo);
                if (war->Formations()[index("pact_td_9")].axis>=0) committed=true;
            } else if (side=="nato") {
                const auto cover=extent("nato_acr_2"),a=extent("nato_ad_1"),b=extent("nato_pzd_5");
                SC_EXPECT(cover.Width()>26000. && a.Width()>12000. && b.Width()>12000.);
                SC_EXPECT(a.hi<b.lo && cover.depth<std::min(a.depth,b.depth));
            } else if (side=="neutral") {
                const auto main=extent("noric_division");
                SC_EXPECT(main.Width()>12000.);
                if (h==168) {
                    SC_EXPECT(extent("noric_lwr_1").hi<main.lo);
                    SC_EXPECT(extent("noric_lwr_2").lo>main.hi);
                }
            } else {
                for (const auto& x:war->Axes()) if (x.raid && x.status==AxisStatus::Attacking && !x.first.empty()) {
                    raided=true;
                    const auto& fleet=war->MotorPool()[static_cast<std::size_t>(x.first[0])];
                    int home=0,party=0;
                    for (const auto& v:fleet) if (v.Operational()) {
                        const auto at=line.Place(v.moving?v.leg_end:v.pos);
                        if (std::abs(at.along_m-x.along_m)>x.half_width_m+1.) ++home;
                        else ++party;
                    }
                    SC_EXPECT(party>0 && home>party);
                }
            }
            war->ClearLog();
        }
        if (side=="warsaw_pact") SC_EXPECT(committed);
        if (side=="rebels") SC_EXPECT(raided);
    }
}

// Restore the deployment model that produced the original positions.
static void ReplayDeployment(bool frontages) {
    AirWarData d;
    std::string error;
    const char* map="air_war/theatre_pannonia_nation.json";
    const char* faction="air_war/faction_warsaw_pact.json";
    SC_EXPECT(LoadAirWarData(kData,map,faction,d,&error));
    d.tuning.values["ground.mode"]=1.;
    d.ground_frontages=frontages;
    d.ground_paths=false;
    auto previous=std::make_unique<AirCampaign>();
    SC_EXPECT(previous->Init(d,6,&error));
    RunTo(*previous,1.5);
    auto snapshot=SaveCampaignJson(*previous,map,faction);
    const auto key=snapshot.find(frontages?"\"ground_paths\"":"\"ground_frontages\"");
    const auto next=snapshot.find(',',key);
    SC_EXPECT(next!=std::string::npos);
    if (next!=std::string::npos) snapshot.erase(key,next-key+1);
    auto restored=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*restored,&error));
    SC_EXPECT(restored->Ground() && restored->Ground()->Manoeuvre() &&
              restored->Ground()->FactionFrontages()==frontages && !restored->Ground()->TerrainMovement());
    SC_EXPECT(JournalHash(*previous)==JournalHash(*restored));
    if (previous->Ground() && restored->Ground()) {
        const auto& expected=previous->Ground()->MotorPool();
        const auto& actual=restored->Ground()->MotorPool();
        SC_EXPECT(expected.size()==actual.size());
        for (std::size_t i=0;i<std::min(expected.size(),actual.size());++i) {
            SC_EXPECT(expected[i].size()==actual[i].size());
            for (std::size_t j=0;j<std::min(expected[i].size(),actual[i].size());++j) {
                SC_EXPECT(expected[i][j].id==actual[i][j].id);
                const auto from=previous->Ground()->VehiclePosition(expected[i][j],1.5);
                const auto to=restored->Ground()->VehiclePosition(actual[i][j],1.5);
                SC_EXPECT_NEAR((from-to).Length(),0.,1.e-6);
            }
        }
    }
}

SC_TEST("ground manoeuvre: pre-frontage saves retain every vehicle position") {
    ReplayDeployment(false);
}

SC_TEST("ground terrain: a pre-routing save retains the original straight legs") {
    ReplayDeployment(true);
}

SC_TEST("ground terrain: bends, real bridge decks, damaged crossings and separated banks") {
    CountryDef country;
    auto& ground=country.ground;
    ground.west_m=ground.south_m=-8000.;
    ground.east_m=ground.north_m=8000.;
    const auto line=[](const char* id,std::vector<MapPoint> pts) {
        MapLineDef r;
        r.id=id;r.points=std::move(pts);r.width_m=80.;r.line_class="main";
        return r;
    };
    ground.rivers.push_back(line("water",{{0.,-10000.},{0.,10000.}}));
    ground.roads.push_back(line("north",{{-6000.,0.},{-3000.,1200.},{3000.,1200.},{6000.,0.}}));
    ground.roads.push_back(line("south",{{-6000.,0.},{-3000.,-3500.},{3000.,-3500.},{6000.,0.}}));
    MapPolygonDef forest;
    forest.points={{-7100.,100.},{-6800.,100.},{-6800.,700.},{-7100.,700.}};
    ground.forests.push_back(forest);
    CountrySettlementDef town;
    town.centre={7000.,300.};town.radius_m=300.;
    country.settlements.push_back(town);
    MapLakeDef lake;
    lake.points={{1300.,5200.},{3300.,5200.},{3300.,6700.},{1300.,6700.}};
    ground.lakes.push_back(lake);
    const auto roads=nav::RoadGraph::ForCountry(country);
    const MarchTerrain map(country,roads);
    nav::Mobility column;
    column.cross_country_mps=2.;column.road_mps={6.,6.,6.};column.night_factor=.7;
    const Vec3 start{-6000.,0.,0.},end{6000.,0.,0.};
    SC_EXPECT(map.At({-7000.,300.,0.})==Shelter::Woods);
    SC_EXPECT(map.At({7000.,300.,0.})==Shelter::Town);
    SC_EXPECT(!map.Dry({1000.,6000.,0.},{4000.,6000.,0.}));
    SC_EXPECT(!map.Dry(start,end));
    SC_EXPECT(!map.Dry(start,{-30.,0.,0.}));
    SC_EXPECT(map.Dry(start,{-45.,0.,0.}));
    nav::Overlay known;
    const auto march=[&](bool night) {
        MarchTerrain::Routes cache;
        return map.Plan(start,end,roads,column,known,night,cache);
    };
    const auto route=march(false);
    SC_EXPECT(!route.blocked && route.steps.size()>3 && route.hours<march(true).hours);
    const auto bridge=[&](const MarchTerrain::Path& path) {
        std::string name;
        Vec3 prior=start;
        for (const auto& step:path.steps) {
            if (step.crossing>=0) {
                SC_EXPECT(step.road && name.empty());
                const auto& deck=roads.Crossings()[static_cast<std::size_t>(step.crossing)];
                name=deck.id;
                SC_EXPECT_NEAR(step.point.y,deck.at.north_m,.01);
            }
            if (!step.road) SC_EXPECT(map.Dry(prior,step.point));
            prior=step.point;
        }
        return name;
    };
    SC_EXPECT(bridge(route)=="north@water");
    known.Cut("strike","north@water",0.);
    SC_EXPECT(bridge(march(false))=="south@water");
    known.Cut("strike2","south@water",0.);
    const auto wait=march(false);
    SC_EXPECT(wait.blocked && bridge(wait).empty() && !wait.steps.empty());
    if (!wait.steps.empty()) SC_EXPECT(wait.steps.back().point.x < -40.);
    known.Clear();
    SC_EXPECT(bridge(march(false))=="north@water");
    MarchTerrain::Routes cache;
    const Vec3 bank{-120.,0.,0.};
    const auto across=map.Plan(bank,{120.,0.,0.},roads,column,known,false,cache);
    const auto same=map.Plan(bank,{-120.,200.,0.},roads,column,known,false,cache);
    SC_EXPECT(!across.blocked && across.steps.size()>2);
    SC_EXPECT(!same.blocked && same.steps.size()==1);
}

SC_TEST("ground terrain: national march keeps road bends, cover, fuel and moving centres in sync") {
    std::string error;
    AirWarData d;
    auto gd=std::make_shared<GroundWarData>();
    SC_EXPECT(LoadAirWarData(kData,"air_war/theatre_pannonia_nation.json","air_war/faction_neutral.json",d,&error));
    SC_EXPECT(LoadGroundWarData(kData,"neutral",*gd,&error));
    LineOfContact line;
    line.Build(*d.theatre.FrontFor(d.faction.front),d.tuning.Get("air_front.station_m"));
    auto war=std::make_unique<GroundWar>();
    SC_EXPECT(war->Build(gd,line,d.theatre,d.country.get(),6,&error));
    war->StartVehicles(line,true,true,true,true);
    SC_EXPECT(war->TerrainMovement());
    std::vector<ObjectState> truth(d.theatre.objects.size());
    std::vector<airwar::Weather> weather(5,airwar::Weather::Clear);
    GroundEnv env;
    env.theatre=&d.theatre;env.truth=&truth;env.weather=&weather;
    const auto network=nav::RoadGraph::ForCountry(d.country->Def());
    const MarchTerrain terrain(d.country->Def(),network);
    int intersections=0;
    // Inspect each stretch, including the approach from the assembly area.
    // Both endpoints can be on land with a river in between.
    const auto onMap=[&](Vec3 from,Vec3 to) {
        if (terrain.Dry(from,to)) return;
        for (const auto& river:d.country->Def().ground.rivers) {
            for (std::size_t j=1;j<river.points.size();++j) {
                double t=0.,u=0.;
                if (!mapgeo::Intersect({from.x,from.y},{to.x,to.y},river.points[j-1],river.points[j],t,u)) continue;
                const auto point=from+(to-from)*t;
                double gap=0.;
                SC_EXPECT(network.NearestCrossing({point.x,point.y},&gap)!=nullptr);
                SC_EXPECT(gap<=52.);  // graph junction merge tolerance and map rounding
                ++intersections;
            }
        }
    };
    bool road=false,crossing=false,counter=false,attack=false,hidden=false,charged=false;
    std::size_t sampleForm=0,sampleHull=0;
    double expected=0.;
    for (int h=0;h<=96;++h) {
        war->Step(h,env,line);
        if (road && !charged) {
            SC_EXPECT_NEAR(war->MotorPool()[sampleForm][sampleHull].fuel,expected,1e-6);
            charged=true;
        }
        war->ServiceVehicles(h,[](const Hull&,int){return true;});
        for (std::size_t fi=0;fi<war->Formations().size();++fi) {
            const auto& f=war->Formations()[fi];
            if (f.approach && f.unit.side==Side::Enemy && f.unit.posture==Posture::Attack) attack=true;
            if (f.approach && f.task==Task::Counter && f.unit.state==UnitState::InLine) counter=true;
            const auto track=war->FormationTrack(fi);
            Vec3 sum{};
            for (const auto& v:war->MotorPool()[fi]) {
                if (!v.Operational()) continue;
                SC_EXPECT(v.shelter!=Shelter::Water);
                if (!hidden && (v.shelter==Shelter::Woods || v.shelter==Shelter::Town)) {
                    const std::string cover=d.country->LandCoverAt(v.pos.x,v.pos.y);
                    SC_EXPECT(cover=="forest" || cover=="town");
                    hidden=true;
                }
                sum+=war->VehiclePosition(v,h+.37);
                if (!v.moving) continue;
                SC_EXPECT(v.travel_m<=24000.01 && v.travel_m<=v.fuel*3500.+.01);
                double length=0.,t=0.;
                auto prior=v.pos;
                for (const auto& bend:v.bends) {
                    SC_EXPECT(bend.fraction>t && bend.fraction<1.);
                    SC_EXPECT_NEAR((war->VehiclePosition(v,h+bend.fraction)-bend.at).Length(),0.,.001);
                    SC_EXPECT(track.InRange(bend.at,1.));
                    onMap(prior,bend.at);
                    length+=(bend.at-prior).Length();prior=bend.at;t=bend.fraction;
                }
                onMap(prior,v.leg_end);
                length+=(v.leg_end-prior).Length();
                SC_EXPECT_NEAR(length,v.travel_m,.01);
                if (v.bridge && !v.bends.empty()) crossing=true;
                if (!road && h<96 && v.road_m>1. && length>(v.pos-v.leg_end).Length()+50.) {
                    road=true;sampleForm=fi;sampleHull=static_cast<std::size_t>(v.slot);
                    expected=v.fuel-length/3500.;
                }
            }
            if (track.count) SC_EXPECT_NEAR((track.At(.37)-sum*(1./track.count)).Length(),0.,.01);
        }
    }
    SC_EXPECT(road && charged && crossing && intersections>0 && hidden);
    SC_EXPECT(attack && counter);
}

SC_TEST("combined arms: only loaded, serviceable mounts with visual contact can answer a pass") {
    using Fire=VehicleFire;
    Hull gun;gun.holding=0;gun.type="bmp2";
    SC_EXPECT(Fire::Fit(gun.type)==Fire::Mount::Cannon);
    SC_EXPECT(Fire::Fit("btr60")==Fire::Mount::Heavy);
    SC_EXPECT(Fire::Fit("bmp1")==Fire::Mount::MachineGun);
    SC_EXPECT(Fire::Fit("ural_truck")==Fire::Mount::None);
    SC_EXPECT(Fire::Fit("d30")==Fire::Mount::None);
    const double q=Fire::Quality(gun,1200.,1.,1.);
    SC_EXPECT(q>0. && Fire::Quality(gun,1200.,.15,1.)==0.);
    SC_EXPECT(Fire::Quality(gun,3500.,1.,1.)==0.);
    gun.moving=true;
    SC_EXPECT(Fire::Quality(gun,1200.,1.,1.)<q);
    gun.holding=-1;
    SC_EXPECT(Fire::Quality(gun,500.,1.,1.)==0.);
    gun.holding=0;gun.state=HullState::Disabled;
    SC_EXPECT(Fire::Quality(gun,500.,1.,1.)==0.);
    gun.state=HullState::Ready;gun.ammo=2.;
    SC_EXPECT(Fire::Quality(gun,500.,1.,1.)==0.);
    gun.ammo=100.;gun.aa_ready_h=2.;
    SC_EXPECT(Fire::Quality(gun,500.,1.,1.)==0.);
    SC_EXPECT(Fire::Resolve(0.,false,0.)==Fire::Effect::None);
    SC_EXPECT(Fire::Resolve(q,false,0.)==Fire::Effect::Down);
    SC_EXPECT(Fire::Resolve(q,true,.15)==Fire::Effect::Repel);
    SC_EXPECT(Fire::Resolve(q,false,.99)==Fire::Effect::Harass);
}

SC_TEST("combined arms: moving screens fire once per pass and issue delayed orders") {
    std::string error;
    AirWarData d;
    auto gd=std::make_shared<GroundWarData>();
    SC_EXPECT(LoadAirWarData(kData,"air_war/theatre_pannonia_nation.json","air_war/faction_warsaw_pact.json",d,&error));
    SC_EXPECT(LoadGroundWarData(kData,"warsaw_pact",*gd,&error));
    LineOfContact line;
    line.Build(*d.theatre.FrontFor(d.faction.front),d.tuning.Get("air_front.station_m"));
    auto war=std::make_unique<GroundWar>();
    SC_EXPECT(war->Build(gd,line,d.theatre,d.country.get(),6,&error));
    war->StartVehicles(line,true,true,true,true,true);
    SC_EXPECT(war->CombinedArms());
    std::vector<ObjectState> truth(d.theatre.objects.size());
    std::vector<airwar::Weather> weather(3,airwar::Weather::Clear);
    GroundEnv env;
    env.theatre=&d.theatre;env.truth=&truth;env.weather=&weather;
    bool probe=false,follow=false,mark=false;
    for (int h=1;h<=24;++h) {
        war->Step(h,env,line);
        for (const auto& report:war->Picture(Side::Ours).units) if (report.located) {
            SC_EXPECT(report.source==PictureSource::Contact && report.observed_h<h);
            SC_EXPECT_NEAR(std::remainder(report.contact.x,1500.),0.,1e-6);
            mark=true;
        }
        for (const auto& form:war->Formations()) {
            if (form.flank==Formation::Flank::Hold) continue;
            SC_EXPECT(!form.spent && form.approach!=0 && form.axis>=0);
            if (form.flank==Formation::Flank::Probe) probe=true;
            else follow=true;
        }
    }
    SC_EXPECT(probe && follow && mark);
    for (auto side:{Side::Enemy,Side::Ours}) {
        const auto ammo=[&](Side by) {
            double sum=0.;
            for (const auto& fleet:war->MotorPool()) for (const auto& v:fleet)
                if (war->Formations()[v.formation].unit.side==by) sum+=v.ammo;
            return sum;
        };
        const auto before=ammo(side);
        const auto other=side==Side::Ours?Side::Enemy:Side::Ours;
        const auto untouched=ammo(other);
        bool fired=false;
        for (const auto& fleet:war->MotorPool()) for (const auto& v:fleet) {
            if (fired || war->Formations()[v.formation].unit.side!=side || !v.Operational() ||
                VehicleFire::Fit(v.type)==VehicleFire::Mount::None || v.ammo<3.) continue;
            const auto at=war->VehiclePosition(v,24.5)+Vec3{0.,0.,250.};
            SC_EXPECT(war->DefendPass(side,at,24.5,0.,true,42).shooter.empty());
            const auto shot=war->DefendPass(side,at,24.5,1.,true,42);
            if (shot.shooter.empty()) continue;
            fired=true;
            SC_EXPECT((shot.from-at).Length()<2700.);
            SC_EXPECT_NEAR(ammo(side),before-3.,1e-6);
            SC_EXPECT_NEAR(ammo(other),untouched,1e-6);
        }
        SC_EXPECT(fired);
    }
}

SC_TEST("support runs: mapped saves without a flight version retain the earlier combined arms policy") {
    AirWarData d;std::string error;
    const char* map="air_war/theatre_pannonia_nation.json";
    const char* faction="air_war/faction_warsaw_pact.json";
    SC_EXPECT(LoadAirWarData(kData,map,faction,d,&error));
    SC_EXPECT(d.support_runs);
    d.tuning.values["ground.mode"]=1.;d.support_runs=false;
    auto original=std::make_unique<AirCampaign>();
    SC_EXPECT(original->Init(d,6,&error));
    auto snapshot=SaveCampaignJson(*original,map,faction);
    const auto key=snapshot.find("\"support_runs\"");
    const auto next=snapshot.find(',',key);
    SC_EXPECT(next!=std::string::npos);
    if (next!=std::string::npos) snapshot.erase(key,next-key+1);
    auto restored=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*restored,&error));
    SC_EXPECT(restored->Ground() && restored->Ground()->CombinedArms() && !restored->Data().support_runs);
    SC_EXPECT(JournalHash(*original)==JournalHash(*restored));
}

SC_TEST("combined arms: legacy mapped saves keep their original dispatch policy") {
    AirWarData d;std::string error;
    const char* map="air_war/theatre_pannonia_nation.json";
    const char* faction="air_war/faction_warsaw_pact.json";
    SC_EXPECT(LoadAirWarData(kData,map,faction,d,&error));
    d.tuning.values["ground.mode"]=1.;d.combined_arms=false;
    auto original=std::make_unique<AirCampaign>();
    SC_EXPECT(original->Init(d,6,&error));
    auto snapshot=SaveCampaignJson(*original,map,faction);
    const auto key=snapshot.find("\"combined_arms\"");
    const auto next=snapshot.find(',',key);
    SC_EXPECT(next!=std::string::npos);
    if (next!=std::string::npos) snapshot.erase(key,next-key+1);
    auto restored=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*restored,&error));
    SC_EXPECT(restored->Ground() && restored->Ground()->TerrainMovement() && !restored->Ground()->CombinedArms());
    SC_EXPECT(JournalHash(*original)==JournalHash(*restored));
}

SC_TEST("combined arms: a strength update cannot renew a six-hour contact grid") {
    GroundPicture p;p.Size(Side::Ours,1,0,0,1);
    UnitBelief unit;
    unit.source=PictureSource::Contact;unit.sector=0;unit.located=true;
    unit.observed_h=2.;unit.contact={3000.,4500.,0.};
    SC_EXPECT(p.Merge(0,unit));
    unit.observed_h=5.;unit.located=false;unit.contact={};
    SC_EXPECT(p.Merge(0,unit));
    SC_EXPECT(p.units[0].located && p.units[0].contact_h==2. && p.units[0].contact.x==3000.);
    unit.observed_h=8.5;
    SC_EXPECT(p.Merge(0,unit));
    SC_EXPECT(!p.units[0].located);
    unit.observed_h=9.;unit.located=true;
    SC_EXPECT(p.Merge(0,unit));
    unit.observed_h=10.;unit.located=false;unit.out=true;
    SC_EXPECT(p.Merge(0,unit) && !p.units[0].located);
}

namespace {
struct FieldExercise {
    AirWarData data;
    std::shared_ptr<GroundWarData> tables=std::make_shared<GroundWarData>();
    std::unique_ptr<GroundWar> game=std::make_unique<GroundWar>();
    LineOfContact line;
    std::vector<ObjectState> truth;
    std::vector<airwar::Weather> weather=std::vector<airwar::Weather>(30,airwar::Weather::Clear);
    GroundEnv env;
    bool Init(bool local=false,bool gaps=false,bool national=true,const std::string& enemy="warsaw_pact") {
        std::string error;
        if (!LoadAirWarData(kData,"air_war/theatre_pannonia_supply.json","air_war/faction_"+enemy+".json",data,&error) ||
            !LoadGroundWarData(kData,enemy,*tables,&error)) return false;
        if (!national) tables->ours.front_reserve.present=false;
        line.Build(*data.theatre.FrontFor(data.faction.front),data.tuning.Get("air_front.station_m"));
        if (!game->Build(tables,line,data.theatre,data.country.get(),6,&error,gaps)) return false;
        game->StartVehicles(line,true,true,true,true,true,&data.theatre,local);
        truth.resize(data.theatre.objects.size());
        env.theatre=&data.theatre;env.truth=&truth;env.weather=&weather;
        return game->FieldCycle();
    }
    void Step(int hour) {
        game->Step(hour,env,line);
        game->ServiceVehicles(hour,[](const Hull&,int){return true;});
    }
    std::size_t Unit(const std::string& id) const {
        std::size_t i=0;
        for (const auto& f:game->Formations()) {if (f.unit.id==id) return i;++i;}
        return i;
    }
};
}

SC_TEST("open front: a column detours round a penetration, holds when cut and rejoins without jumping") {
    LineOfContact line;
    line.Build(StraightFront(),1000.);
    const Vec3 a=Km(40,2),b=Km(60,2);
    CountryDef country;
    country.ground.west_m=30000.;country.ground.east_m=70000.;
    country.ground.south_m=0.;country.ground.north_m=10000.;
    MapLineDef road;
    road.id="direct";road.line_class="main";
    road.points={{40000.,2000.},{60000.,2000.}};
    country.ground.roads.push_back(road);
    road.id="bypass";road.points={{40000.,2000.},{40000.,6000.},{60000.,6000.},{60000.,2000.}};
    country.ground.roads.push_back(road);
    AirWarData d;
    d.country=CountryMap::Build(std::move(country));
    d.tuning.values["logistics.snap_m"]=3000.;
    auto& objects=d.theatre.objects;objects.resize(3);
    objects[0].id="home";objects[0].pos=a;objects[1].id="there";objects[1].pos=b;
    objects[2].id="truck";objects[2].supply_line=0;
    SupplyLineDef route;
    route.from="home";route.to="there";route.net="road";route.speed_mps=10.;route.load_h=.1;route.columns=1;
    d.theatre.supply_lines.push_back(route);
    std::vector<ObjectState> truth(3);
    for (std::size_t k=0;k<3;++k) {truth[k].id=objects[k].id;truth[k].pos=objects[k].pos;}
    SupplyNetwork net;
    net.Init(d,truth);net.GuardFront(true);
    auto& truck=truth[2];
    truck.leg=1;truck.along_m=1000.;truck.pos=net.Path(0).At(truck.along_m);
    const auto start=truck.pos;
    line.SetStationOffset(50,5000.);
    SC_EXPECT(line.DistanceTo(a)>0. && line.DistanceTo(b)>0. && !line.FriendlyLeg(a,b));
    net.Step(d,truth,.01,true,nullptr,&line);
    SC_EXPECT(!net.Path(0).cut && net.Path(0).Length()>27000. && line.FriendlyPath(net.Path(0).pts));
    SC_EXPECT_NEAR((truck.pos-start).HorizontalLength(),360.,.01);
    const auto held=truck.pos;
    line.SetStationOffset(50,8000.);
    net.Step(d,truth,.1,true,nullptr,&line);
    SC_EXPECT(net.Path(0).cut && truck.leg==1 && net.Ledger().delivered==0.);
    SC_EXPECT_NEAR((truck.pos-held).HorizontalLength(),0.,.001);
    line.SetStationOffset(50,0.);
    net.Step(d,truth,.01,true,nullptr,&line);
    SC_EXPECT(!net.Path(0).cut && (truck.pos-held).HorizontalLength()<=360.01);
    net.MoveEnd(d,1,Km(60,5),truth);
    SC_EXPECT((truck.pos-held).HorizontalLength()<=360.01);
}

SC_TEST("open front: a blocked SAM order leaves the battery and its order key free to withdraw") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(kData,"air_war/theatre_pannonia_supply.json","air_war/faction_warsaw_pact.json",d,&error));
    d.tuning.values["ground.mode"]=1.;
    d.tuning.values["ad_strategy.mode"]=1.;
    auto c=std::make_unique<AirCampaign>();
    SC_EXPECT(c->Init(d,6,&error) && c->Ground() && c->Ground()->FieldCycle());
    const auto& line=c->FrontLine();
    const int id=d.theatre.IndexOf("tiszavar_kub");
    SC_EXPECT(id>=0);
    if (id<0) return;
    const auto& st=c->Truth()[static_cast<std::size_t>(id)];
    const auto station=line.Place(st.pos).along_m;
    const auto toward=line.InwardNormal(station);
    const auto bad=line.PointAt(station)-toward*10000.;
    SC_EXPECT(line.DistanceTo(bad)<0.);
    SC_EXPECT(!c->MoveUnit(st.id,bad,"withdraw"));
    SC_EXPECT(c->UnitMoves().empty() && c->Actions().empty() && !st.march);
    SC_EXPECT(c->MoveUnit(st.id,st.pos+toward*15000.,"withdraw"));
    SC_EXPECT(c->UnitMoves().size()==1 && st.march==1);
    if (c->UnitMoves().empty()) return;
    const auto& trip=c->UnitMoves().front();
    SC_EXPECT(trip.depart_h>trip.start_h && trip.arrive_h>trip.depart_h && trip.ready_h>trip.arrive_h);
    SC_EXPECT(line.FriendlyPath(trip.path));
}

SC_TEST("open front: the ninth is lost before the reserve musters and nobody defends in transit") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init(true,true,false));
    auto& war=*ex->game;
    const auto ninth=ex->Unit("mrd_9");
    for (const auto& v:war.MotorPool()[ninth]) if (v.holding>=0 && v.Operational())
        SC_EXPECT(war.StrikeHull(v.id,.1,"test","test",.95));
    const auto& x=war.Axes()[0];
    SC_EXPECT(x.follow_on_m>x.objective_m);
    bool empty=false,marching=false,arrived=false;
    for (int h=1;h<=60 && !arrived;++h) {
        ex->Step(h);
        int incoming=0;
        for (const auto& f:war.Formations()) if (f.task==Task::Relief && f.task_axis==0) ++incoming;
        SC_EXPECT(incoming<=1);
        if (!x.defenders.empty()) {
            SC_EXPECT(marching && x.defenders.front()!=static_cast<int>(ninth));
            arrived=true;
        } else {
            empty=empty || (incoming==0 && x.vacant_h>=0.);
            marching=marching || incoming>0;
            if (h>=4) SC_EXPECT(x.pursuit_m>0.);
        }
    }
    SC_EXPECT(empty && marching && arrived && war.OrderCount(GroundOrder::GapFilled)==1);
    ex->Step(static_cast<int>(war.Now())+1);
    SC_EXPECT(x.pursuit_m==0. && x.vacant_h<0.);
}

SC_TEST("open front: a clean breakthrough continues past the first goal but waits at river banks") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init(true,true,false));
    auto& war=*ex->game;
    // Deny relief for the duration to isolate the axis from the reserve test.
    for (const auto& id:{"mrd_9","tank_brigade"}) {
        const auto fi=ex->Unit(id);
        for (const auto& v:war.MotorPool()[fi]) if (v.holding>=0 && v.Operational())
            SC_EXPECT(war.StrikeHull(v.id,.1,"test","test",.95));
    }
    const auto& x=war.Axes()[0];
    const double goal=x.objective_m,limit=x.follow_on_m;
    int waiting=0;
    for (int h=1;h<=96 && x.depth_m<limit-1.;++h) {
        const double prior=x.depth_m;
        const bool crossing=x.crossing_until_h>h-1.;
        ex->Step(h);
        if (crossing) {++waiting;SC_EXPECT_NEAR(x.depth_m,prior,.01);}
        SC_EXPECT(x.depth_m<=limit+.01 && x.wing_m[0]<=x.depth_m && x.wing_m[1]<=x.depth_m);
    }
    SC_EXPECT(waiting && x.depth_m>goal+10000. && war.OrderCount(GroundOrder::FollowOn)==1);
}

SC_TEST("open front: NATO cannot rotate the fifth out on the strength of a distant neighbour") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init(true,true,true,"nato"));
    const auto& war=*ex->game;
    const auto fifth=ex->Unit("nato_pzd_5");
    const auto seventh=ex->Unit("mrd_7");
    bool verified=false;
    for (int h=1;h<=168;++h) {
        ex->Step(h);
        if (h>=148 && h<=160) SC_EXPECT(!war.Formations()[fifth].spent);
        if (h<144) continue;
        for (std::size_t k=0;k<war.Regiments().size();++k) {
            if (war.Regiments()[k].id!="mrr_72") continue;
            Vec3 total;int combat=0;
            for (const auto& v:war.MotorPool()[seventh]) {
                if (!v.Operational() || v.reg!=static_cast<int>(k) || v.holding<0) continue;
                total+=v.pos;++combat;
            }
            const auto marker=war.RegimentTrack(k);
            SC_EXPECT(marker.count==combat);
            if (combat) {
                verified=true;
                SC_EXPECT_NEAR((marker.start-total*(1./combat)).HorizontalLength(),0.,.001);
            }
        }
    }
    SC_EXPECT(verified);
}

SC_TEST("field cycle: a road cannot leave a pocket or cut through an enemy screen") {
    LineOfContact line;
    const auto front=StraightFront();
    line.Build(front,1000.);
    FieldScreen screen;
    const Vec3 start=Km(40,2),end=Km(60,2);
    SC_EXPECT(GroundWar::FriendlyLeg(line,screen,false,start,end));
    SC_EXPECT(!GroundWar::FriendlyLeg(line,screen,false,Km(40,-2),end));
    SC_EXPECT(!GroundWar::FriendlyLeg(line,screen,true,start,Km(40,-2)));
    for (std::size_t i=0;i<line.StationCount();++i)
        if (std::abs(line.StationAlong(i)-50000.)<2000.) line.SetStationOffset(i,4000.);
    SC_EXPECT(!GroundWar::FriendlyLeg(line,screen,false,start,end));
    for (std::size_t i=0;i<line.StationCount();++i) line.SetStationOffset(i,0.);
    Hull post;post.pos=Km(50,2);post.holding=0;post.enemy=true;
    screen.Build({{post}});
    SC_EXPECT(!GroundWar::FriendlyLeg(line,screen,false,start,end));
    SC_EXPECT(GroundWar::FriendlyLeg(line,screen,false,start,Km(40,5)));
    post.state=HullState::Lost;
    screen.Build({{post}});
    SC_EXPECT(GroundWar::FriendlyLeg(line,screen,false,start,end));
}

SC_TEST("field cycle: ground fire, isolated survivors and physical handovers on both sides") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init());
    auto& war=*ex->game;
    std::map<std::string,Vec3> stranded;
    std::map<std::string,bool> side;
    std::map<std::string,Vec3> wrecks;
    std::array<int,2> credit{},returns{},handovers{};
    int isolated=0,abandoned=0,losses=0;
    bool met=false,replacement=false;
    for (int h=1;h<=168;++h) {
        ex->Step(h);
        for (std::size_t i=0;i<war.Formations().size();++i) {
            const auto& r=war.Field(i);
            const auto& f=war.Formations()[i];
            const int team=f.unit.side==Side::Enemy?1:0;
            SC_EXPECT_NEAR(f.unit.establishment,f.base_establishment,1.e-6);
            SC_EXPECT(r.replacements>=0. && r.restored<=.200001*f.base_establishment);
            if (r.tours && f.unit.state==UnitState::March && r.restored>0.) ++returns[team];
            if (r.handovers) ++handovers[team];
            if (r.retiring && r.gathered && r.rebuild_h>0.) met=true;
            if (h==168) credit[team]+=r.victories;
            for (const auto& v:war.MotorPool()[i]) {
                if (h==1 || v.changed==h) side.emplace(v.id,v.enemy);
                if (v.isolated_h && v.Operational()) {
                    ++isolated;
                    SC_EXPECT(!v.moving && !v.assembled);
                    if (v.isolated_h==1) stranded[v.id]=v.pos;
                    SC_EXPECT((stranded.at(v.id)-v.pos).HorizontalLength()<.001);
                }
                if (v.abandoned && h==168) {
                    ++abandoned;
                    SC_EXPECT(!v.moving && !v.Operational() && !v.direct);
                }
                if (v.id.find("gv/replacement/")==0 && v.changed==h && v.cause=="Reinforcement") {
                    replacement=true;
                    SC_EXPECT((v.pos-r.rally).HorizontalLength()<3500.);
                }
                if (v.state!=HullState::Lost || v.attacker.empty()) continue;
                const auto prior=wrecks.emplace(v.id,v.pos);
                SC_EXPECT((prior.first->second-v.pos).HorizontalLength()<.001 && !v.moving);
                if (h!=168) continue;
                ++losses;
                SC_EXPECT(v.cause.find("Ground fire")==0 && side.count(v.attacker) && side.at(v.attacker)!=v.enemy);
            }
        }
    }
    SC_EXPECT(credit[0]>0 && credit[1]>0 && losses==credit[0]+credit[1]);
    SC_EXPECT(isolated>0 && abandoned>0 && met && replacement);
    SC_EXPECT(handovers[0] && handovers[1] && returns[0] && returns[1]);
}

SC_TEST("field cycle: rear damage delays muster, costs vehicles once and leaves hostile supply intact") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init());
    auto& war=*ex->game;
    const auto tank=ex->Unit("tank_brigade");
    const auto hostile=ex->Unit("pact_td_9");
    SC_EXPECT(tank<war.Formations().size() && hostile<war.Formations().size());
    for (int h=1;h<=10;++h) ex->Step(h);
    const auto& r=war.Field(tank);
    SC_EXPECT(r.ready && r.gathered && r.site>=0 && r.work>.99);
    const auto prior=war.Formations()[tank].unit.strength;
    for (std::size_t j=0;j<ex->truth.size();++j) {
        using K=ObjectKind;
        switch (ex->data.theatre.objects[j].kind) {
            case K::Depot:case K::MaterialsDepot:case K::Refinery:
            case K::Headquarters:case K::CommandPost:
            case K::Factory:ex->truth[j].function=.5;break;
            default:break;
        }
    }
    ex->truth[static_cast<std::size_t>(r.site)].function=.5;
    ex->Step(11);
    SC_EXPECT_NEAR(r.flow,.5,1.e-6);
    SC_EXPECT_NEAR(r.industry,.5,1.e-6);
    SC_EXPECT_NEAR(r.command,.5,1.e-6);
    SC_EXPECT_NEAR(r.work,.0625,1.e-6);
    SC_EXPECT(!r.ready && r.delay>0. && r.damage>.08 && war.Formations()[tank].unit.strength<.93*prior);
    SC_EXPECT(war.Field(hostile).work==1.);
    int hits=0;
    for (const auto& v:war.MotorPool()[tank]) if (v.cause.find("Assembly area hit")==0) {
        ++hits;
        SC_EXPECT(v.state==HullState::Lost && (v.pos-r.rally).HorizontalLength()<=3500.);
    }
    SC_EXPECT(hits>0);
    const auto loss=r.damage;
    ex->Step(12);
    SC_EXPECT_NEAR(r.damage,loss,1.e-9);
    for (auto& obj:ex->truth) obj.function=1.;
    ex->Step(13);
    SC_EXPECT_NEAR(r.work,1.,1.e-6);
    SC_EXPECT(!r.ready);
}

SC_TEST("field cycle: save flag enables the new rules only for opted in mapped wars") {
    AirWarData d;std::string error;
    const char* map="air_war/theatre_pannonia_supply.json";
    const char* faction="air_war/faction_warsaw_pact.json";
    SC_EXPECT(LoadAirWarData(kData,map,faction,d,&error));
    d.tuning.values["ground.mode"]=1.;
    auto original=std::make_unique<AirCampaign>();
    SC_EXPECT(original->Init(d,6,&error) && original->Ground() && original->Ground()->FieldCycle());
    auto snapshot=SaveCampaignJson(*original,map,faction);
    auto fresh=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*fresh,&error) && fresh->Ground()->FieldCycle());
    SC_EXPECT(fresh->Ground()->LocalRelief() && fresh->Data().rear_tasking && fresh->Data().gap_response);
    for (const auto flag:{"\"local_relief\"","\"rear_tasking\"","\"gap_response\""}) {
        const auto loc=snapshot.find(flag);
        const auto end=snapshot.find(',',loc);
        SC_EXPECT(end!=std::string::npos);
        if (end!=std::string::npos) snapshot.erase(loc,end-loc+1);
    }
    auto prior=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*prior,&error));
    SC_EXPECT(prior->Ground()->FieldCycle() && !prior->Ground()->LocalRelief() && !prior->Data().rear_tasking && !prior->Data().gap_response);
    const auto key=snapshot.find("\"field_cycle\"");
    const auto next=snapshot.find(',',key);
    SC_EXPECT(next!=std::string::npos);
    if (next!=std::string::npos) snapshot.erase(key,next-key+1);
    auto restored=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(snapshot,kData,*restored,&error));
    SC_EXPECT(restored->Ground() && restored->Ground()->CombinedArms() && !restored->Ground()->FieldCycle());
}

SC_TEST("local relief: physical handoffs, refit and confined pocket responses") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init(true));
    auto& war=*ex->game;
    SC_EXPECT(war.LocalRelief());
    std::array<int,2> rotations{};
    int issued=0,retreat=0,gathered=0,surrender=0,returned=0;
    std::set<std::string> losses;
    std::set<std::size_t> retiring;
    for (int h=1;h<=168;++h) {
        ex->Step(h);
        for (std::size_t k=0;k<war.Regiments().size();++k) {
            const auto& reg=war.Regiments()[k];
            const auto& s=war.Local(k);
            if (reg.relief_for>=0) {
                const auto& old=war.Regiments()[static_cast<std::size_t>(reg.relief_for)];
                SC_EXPECT(!reg.first && old.first && old.formation==reg.formation &&
                          old.relieved_by==static_cast<int>(k) && !s.returning);
            }
            if (s.returning) {
                SC_EXPECT(!reg.first && reg.rotations>0 && reg.relief_for<0);
                retiring.insert(k);
            }
            if (retiring.count(k) && reg.first && !s.returning) ++returned;
            if (h==168) {
                const auto& f=war.Formations()[static_cast<std::size_t>(reg.formation)];
                rotations[f.unit.side==Side::Enemy?1:0]+=reg.rotations;
                issued+=s.issued;
            }
        }
        for (std::size_t i=0;i<war.Formations().size();++i) {
            const auto& rear=war.Field(i);
            SC_EXPECT(rear.replacements>=-1.e-9 && rear.restored<=.200001*war.Formations()[i].base_establishment);
            int count=0;
            for (const auto& v:war.MotorPool()[i]) {
                if (v.state==HullState::Lost) {
                    SC_EXPECT(!v.moving && std::string(v.Status())=="Destroyed");
                    if (v.pocket==PocketAction::Surrendered) {
                        ++count;
                        SC_EXPECT(!v.abandoned && v.cause=="Surrendered in pocket" && v.attacker.empty());
                        if (losses.insert(v.id).second) {
                            SC_EXPECT(v.changed==h);
                            if (v.isolated_h<36) ++surrender;
                        }
                    }
                    continue;
                }
                SC_EXPECT(!v.abandoned);
                if (!v.moving) continue;
                if (v.pocket==PocketAction::FallingBack) ++retreat;
                if (!v.isolated_h) continue;
                SC_EXPECT(v.pocket==PocketAction::Gathering);
                ++gathered;
                for (int step=0;step<=10;++step) {
                    const auto pos=war.VehiclePosition(v,h+.1*step);
                    SC_EXPECT((v.enemy?-1.:1.)*ex->line.DistanceTo(pos)<0.);
                }
            }
            SC_EXPECT(count==rear.surrendered);
        }
    }
    SC_EXPECT(retreat && gathered && surrender);
    SC_EXPECT(rotations[0] && rotations[1] && issued && returned);
}

SC_TEST("local relief: a last vehicle lost to a strike is destroyed immediately") {
    auto ex=std::make_unique<FieldExercise>();
    SC_EXPECT(ex->Init(true));
    auto& war=*ex->game;
    ex->Step(1);
    for (std::size_t k=0;k<war.Regiments().size();++k) {
        if (!war.LocalStatus(k) || !war.Local(k).present) continue;
        const auto i=static_cast<std::size_t>(war.Regiments()[k].formation);
        for (const auto& v:war.MotorPool()[i]) {
            if (v.reg!=static_cast<int>(k) || v.holding<0 || !v.Operational()) continue;
            SC_EXPECT(war.StrikeHull(v.id,1.25,"test","test",.95));
            SC_EXPECT(!war.StrikeHull(v.id,1.25,"test","test",.95));
        }
        SC_EXPECT(war.Local(k).present==0 && std::string(war.LocalStatus(k))=="Destroyed");
        return;
    }
    SC_EXPECT(false);
}

SC_TEST("local relief: reserve reports need delivery, freshness and political permission") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(kData,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error));
    IntelPicture intel;
    PoliticsState policy;
    PlanContext ctx;
    ctx.data=&d;ctx.intel=&intel;ctx.politics=&policy;ctx.now_h=4.;ctx.rear_tasking=true;
    Planner planner;
    auto admitted=[&](){return !planner.CandidatesFor(ctx,MissionKind::Strike).empty();};
    IntelReport r;
    r.source=IntelSource::Comint;r.object_id="exercise";r.kind=ObjectKind::Troops;
    r.observed_h=2.;r.arrive_h=4.;r.reserve=ReserveActivity::Moving;
    intel.Queue(r);intel.Deliver(3.,.8);
    SC_EXPECT(!admitted());
    intel.Deliver(4.,.8);
    ctx.now_h=8.;
    SC_EXPECT(admitted());
    ctx.now_h=8.01;
    SC_EXPECT(!admitted());
    ctx.now_h=8.;
    policy.banned.push_back(ObjectKind::Troops);
    SC_EXPECT(!admitted());
    policy.banned.clear();
    ctx.rear_tasking=false;
    SC_EXPECT(!admitted());
    ctx.rear_tasking=true;
    r.source=IntelSource::AirRecce;r.observed_h=7.;r.arrive_h=8.;r.reserve=ReserveActivity::None;
    intel.Queue(r);intel.Deliver(8.,.8);
    SC_EXPECT(!admitted());
    r.source=IntelSource::Satellite;r.observed_h=5.;r.arrive_h=9.;r.reserve=ReserveActivity::Mustering;
    intel.Queue(r);intel.Deliver(9.,.8);
    SC_EXPECT(!admitted());
    r.source=IntelSource::Humint;r.observed_h=8.;r.arrive_h=10.;
    intel.Queue(r);intel.Deliver(10.,.8);
    ctx.now_h=18.;
    SC_EXPECT(admitted());
    ctx.now_h=21.;
    SC_EXPECT(!admitted());
}
