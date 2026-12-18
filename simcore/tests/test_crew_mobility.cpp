// The crew out of their seats (docs/crew/13_OUT_OF_THE_VEHICLE.md, simcore/crew_mobility.hpp): the vehicles' hatches and
// hulls, the pace over the ground, the voice's carry, a crewman's way out through a hatch and back, and the runner
// sending a crewman out for a job done outside, keeping the hatches shut in combat work and the voices in earshot.
#include <cmath>
#include "simcore/battery_link.hpp"
#include <string>
#include <vector>

#include <set>
#include "simcore/campaign/campaign_save.hpp"
#include "simcore/cabin.hpp"
#include "simcore/console_data.hpp"
#include "simcore/crew_mobility.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

struct Loaded {
    ConsoleData console;
    VehicleDef vehicle;
    WalkingDef walking;
    bool ok = false;
};

Loaded LoadVehicleOf(const std::string& system) {
    Loaded l;
    std::string e;
    l.ok = LoadConsoleFile(kData + "/procedures/" + system + ".json", l.console, &e) &&
           LoadVehicleFile(kData + "/vehicles/" + system + ".json", l.console, l.vehicle, &e) &&
           LoadWalkingFile(kData + "/crew/walking.json", l.walking, &e);
    if (!l.ok) std::printf("    load: %s\n", e.c_str());
    return l;
}

// Walks a mover until he arrives (or max_s), returning the seconds it took; checks on the way that his feet on the ground
// never pass under the hull and that he is never in a keep-out up top.
double WalkUntilArrived(CrewMover& m, const VehicleDef& v, const GaitDef& g, const VehiclePose& pose, const Terrain* ground,
                        std::map<std::string, bool>& hatches, double max_s, bool* clear = nullptr) {
    double t = 0.0;
    if (clear != nullptr) *clear = true;
    while (m.Moving() && t < max_s) {
        m.Update(0.05, pose, ground, nullptr, g, hatches);
        t += 0.05;
        const MoverView view = m.View(pose);
        if (clear != nullptr && view.place == BodyPlace::Ground && !view.leg_active) {
            if (v.footprint.Contains(view.feet_m.x, view.feet_m.y)) *clear = false;
        }
        if (clear != nullptr && view.place == BodyPlace::Hull && !v.KeptOutBy(view.feet_m.x, view.feet_m.y).empty()) *clear = false;
    }
    return t;
}

bool HasLeg(const CrewMover& m, LegKind k) {
    for (const MoveLeg& l : m.Legs()) {
        if (l.kind == k) return true;
    }
    return false;
}

std::unique_ptr<ScenarioRunner> RunnerFor(const std::string& scenario) {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    if (!LoadScenarioFile(kData + "/scenarios/" + scenario, kData, def, console, &error)) {
        std::printf("    %s\n", error.c_str());
        return nullptr;
    }
    return std::unique_ptr<ScenarioRunner>(new ScenarioRunner(std::move(def), std::move(console)));
}

}  // namespace

SC_TEST("crew mobility: the vehicles' hatches, hulls and places load; every seat has a way out") {
    for (const char* system : {"osa_ak", "pu12m"}) {
        const Loaded l = LoadVehicleOf(system);
        SC_EXPECT(l.ok);
        for (const ConsoleStation& st : l.console.stations) {
            SC_EXPECT(l.vehicle.Seat(st.id) != nullptr);
            Vec3 at;
            SC_EXPECT(l.vehicle.LineupPoint(st.id, at));
        }
        for (const VehicleExit& e : l.vehicle.exits) {
            // The opening is in the hull's roof (or a window below it); he climbs from the floor under it.
            SC_EXPECT(e.opening_m.z <= l.vehicle.hull_top_m + 1e-9 && e.under_m.z < e.opening_m.z);
        }
    }
    // The drill regulation's pace (110-120 steps a minute of 70-80 cm; running 165-180 of 85-90 cm).
    const Loaded l = LoadVehicleOf("pu12m");
    SC_EXPECT_NEAR(l.walking.gait.walk_mps, 115.0 * 0.75 / 60.0, 0.01);
    SC_EXPECT_NEAR(l.walking.gait.run_mps, 172.5 * 0.875 / 60.0, 0.03);
    // A job's control is its seat's: the AB-1 is the driver's, the PAB-2 the squad leader's.
    SC_EXPECT(l.vehicle.JobPlace("pwr.ab1_set") == "ab1" && l.vehicle.JobPlace("nav.pab2") == "pab2");
    SC_EXPECT(l.vehicle.JobPlace("mast.raise").empty());
}

SC_TEST("crew mobility: the loader rejects a hatch that opens off the hull and a job on an unknown control") {
    const Loaded l = LoadVehicleOf("pu12m");
    std::string text;
    SC_EXPECT(detail::ReadTextFile(kData + "/vehicles/pu12m.json", text));
    VehicleDef v;
    std::string e;
    std::string bad = text;
    bad.replace(bad.find("\"out_m\": [0.0, 1.8, 2.055]"), 26, "\"out_m\": [0.6, 1.4, 2.055]");  // on the mast's foot
    SC_EXPECT(!LoadVehicle(bad, l.console, v, &e) && e.find("out_m") != std::string::npos);
    bad = text;
    bad.replace(bad.find("\"control\": \"nav.pab2\""), 21, "\"control\": \"nav.pab9\"");
    SC_EXPECT(!LoadVehicle(bad, l.console, v, &e) && e.find("unknown control") != std::string::npos);
}

SC_TEST("crew mobility: the body frame on the map turns with the vehicle's heading (hand calculation)") {
    VehiclePose p;
    p.origin = Vec3{100.0, 200.0, 50.0};
    p.heading_rad = DegToRad(90.0);  // facing east: forward is east, right is south
    const Vec3 ahead = p.ToEnu(Vec3{0.0, 10.0, 0.0});
    SC_EXPECT_NEAR(ahead.x, 110.0, 1e-9);
    SC_EXPECT_NEAR(ahead.y, 200.0, 1e-9);
    const Vec3 right = p.ToEnu(Vec3{3.0, 0.0, 2.0});
    SC_EXPECT_NEAR(right.x, 100.0, 1e-9);
    SC_EXPECT_NEAR(right.y, 197.0, 1e-9);
    SC_EXPECT_NEAR(right.z, 52.0, 1e-9);
    const Vec3 back = p.ToBody(right);
    SC_EXPECT_NEAR(back.x, 3.0, 1e-9);
    SC_EXPECT_NEAR(back.y, 0.0, 1e-9);
    SC_EXPECT_NEAR(p.ToMapHeading(DegToRad(-90.0)), 0.0, 1e-12);  // looking left of an east-facing hull: north
}

SC_TEST("crew mobility: the pace over the ground follows Tobler's function and the woods (hand calculation)") {
    GaitDef g;
    SC_EXPECT_NEAR(ToblerFactor(0.0), 1.0, 1e-12);
    SC_EXPECT_NEAR(ToblerFactor(0.1), std::exp(-0.35), 1e-12);    // up a 10 % slope: 70 % of the flat pace
    SC_EXPECT_NEAR(ToblerFactor(-0.05), std::exp(0.175), 1e-12);  // fastest a little downhill
    FlatTerrain flat(100.0);
    SC_EXPECT_NEAR(GroundSpeed(g, &flat, nullptr, 0.0, 0.0, 1.0, 0.0, false), g.walk_mps, 1e-12);
    SC_EXPECT_NEAR(GroundSpeed(g, &flat, nullptr, 0.0, 0.0, 1.0, 0.0, true), g.run_mps, 1e-12);
    // A bank rising 1 m in 10 m: up it at exp(-0.35) of the pace; a wall (2 m in 1 m) stops him.
    GridTerrain bank(0.0, 0.0, 10.0, 2, 1, {0.0, 1.0});
    SC_EXPECT_NEAR(GroundSpeed(g, &bank, nullptr, 2.0, 0.0, 1.0, 0.0, false), g.walk_mps * std::exp(-0.35), 1e-9);
    GridTerrain wall(0.0, 0.0, 1.0, 2, 1, {0.0, 2.0});
    SC_EXPECT_NEAR(GroundSpeed(g, &wall, nullptr, 0.0, 0.0, 1.0, 0.0, false), 0.0, 1e-12);
}

SC_TEST("crew mobility: a voice carries by its effort, the distance and the noise (hand calculation)") {
    SC_EXPECT_NEAR(SpeechLevelAt(78.0, 10.0), 58.0, 1e-9);
    SC_EXPECT_NEAR(SpeechLevelAt(78.0, 0.5), 78.0, 1e-9);  // closer than a metre counts as a metre
    // A shout (78) over the countryside's 45 dB, needing 3 dB: about 32 m.
    SC_EXPECT_NEAR(EarshotRange(78.0, 45.0, 3.0), std::pow(10.0, 1.5), 1e-9);
    // Two equal noises add 3 dB.
    SC_EXPECT_NEAR(AddNoise(60.0, 60.0, 1.0), 60.0 + 10.0 * std::log10(2.0), 1e-9);
    // Beside the Osa's turbine (110 dB at 1 m) at 10 m the noise is 90 dB: a shout carries about half a metre.
    SC_EXPECT(EarshotRange(78.0, AddNoise(45.0, 110.0, 10.0), 3.0) < 1.0);
}

SC_TEST("crew mobility: the PU-12M's driver gets up, out through his hatch, down the side and round to the AB-1 behind") {
    const Loaded l = LoadVehicleOf("pu12m");
    CrewMover m(&l.vehicle, "driver");
    VehiclePose pose;
    pose.origin = Vec3{1000.0, 2000.0, 110.0};
    pose.heading_rad = DegToRad(30.0);
    FlatTerrain ground(110.0);
    std::map<std::string, bool> hatches;
    std::string why;
    SC_EXPECT(m.GoTo(MoveGoal::AtPlace("ab1"), &l.console, pose, &why));
    // Up, along the floor, the lid, out, across the roof, down, and over the ground.
    const LegKind order[] = {LegKind::StandUp, LegKind::CabinWalk, LegKind::OpenHatch, LegKind::ClimbOut, LegKind::HullWalk,
                             LegKind::ClimbDown, LegKind::GroundWalk};
    std::size_t k = 0;
    for (const MoveLeg& leg : m.Legs()) {
        if (k < 7 && leg.kind == order[k]) ++k;
    }
    SC_EXPECT(k == 7);
    SC_EXPECT(m.Inside());
    bool clear = false;
    const double took = WalkUntilArrived(m, l.vehicle, l.walking.gait, pose, &ground, hatches, 300.0, &clear);
    SC_EXPECT(clear);                         // round the hull, never under it
    SC_EXPECT(!m.Moving() && m.Place() == BodyPlace::Ground && m.At() == "ab1");
    SC_EXPECT(!m.Inside());
    SC_EXPECT(hatches["hatch_driver"]);       // he left it open behind him
    const MoverView v = m.View(pose);
    const Vec3 want = pose.ToEnu(l.vehicle.Place("ab1")->at_m);
    SC_EXPECT_NEAR(v.feet_enu.x, want.x, 0.01);
    SC_EXPECT_NEAR(v.feet_enu.y, want.y, 0.01);
    SC_EXPECT_NEAR(v.feet_enu.z, 110.0, 1e-9);
    // He faces the set (1 m further back).
    SC_EXPECT_NEAR(std::cos(v.yaw_m - kPi), 1.0, 1e-6);
    // The timed legs (1.5 + 2 + 4 + 3 s) and the walks: about 25 s.
    std::printf("    out to the AB-1 in %.1f s\n", took);
    SC_EXPECT(took > 15.0 && took < 40.0);
    // And back: in by his hatch, shutting it as the last man in, and down into his seat.
    SC_EXPECT(m.GoTo([] {
        MoveGoal g = MoveGoal::Seat();
        g.shut_after = true;
        return g;
    }(), &l.console, pose, &why));
    SC_EXPECT(HasLeg(m, LegKind::ClimbUp) && HasLeg(m, LegKind::ClimbIn) && HasLeg(m, LegKind::ShutHatch) && HasLeg(m, LegKind::SitDown));
    WalkUntilArrived(m, l.vehicle, l.walking.gait, pose, &ground, hatches, 300.0, &clear);
    SC_EXPECT(clear && m.Place() == BodyPlace::Seated && m.At().empty() && !hatches["hatch_driver"]);
}

SC_TEST("crew mobility: the PU-12M's bench crew squeeze forward to the front hatch; on the roof they go round the mast") {
    const Loaded l = LoadVehicleOf("pu12m");
    CrewMover m(&l.vehicle, "radio_operator");
    VehiclePose pose;
    FlatTerrain ground(0.0);
    std::map<std::string, bool> hatches;
    SC_EXPECT(m.GoTo(MoveGoal::OnHull(Vec3{1.0, 0.807, 0.0}), &l.console, pose));
    bool through = false;
    for (const MoveLeg& leg : m.Legs()) through = through || leg.exit == "hatch_squad_leader";
    SC_EXPECT(through);
    bool clear = false;
    WalkUntilArrived(m, l.vehicle, l.walking.gait, pose, &ground, hatches, 120.0, &clear);
    SC_EXPECT(clear && m.Place() == BodyPlace::Hull);  // never on the mast's foot on the way
}

SC_TEST("crew mobility: the Osa's hatches stay shut in combat work; the opening windscreen is for emergencies") {
    Loaded l = LoadVehicleOf("osa_ak");
    CrewMover m(&l.vehicle, "commander");
    VehiclePose pose;
    std::string why;
    SC_EXPECT(m.GoTo(MoveGoal::AtPlace("aiming_circle"), &l.console, pose, &why));  // equipment off: out he goes
    CrewMover held(&l.vehicle, "commander");
    l.console.panel.Set("fo.mode", 0);  // БР
    // The equipment powered: the subsystem's state as the console reports it.
    l.console.panel.Set("pwr.equipment", 1);
    for (int i = 0; i < 6000 && !l.console.equipment.IsReady("power"); ++i) {
        // Whatever powers the Osa's equipment in this console: the turbine or an external supply.
        l.console.equipment.SetInput("external_power", true);
        l.console.equipment.SetInput("vehicle_stopped", true);
        l.console.equipment.Update(0.1, l.console.panel);
    }
    if (l.console.equipment.IsReady("power")) {
        SC_EXPECT(!held.GoTo(MoveGoal::AtPlace("aiming_circle"), &l.console, pose, &why));
        SC_EXPECT(why.find("p207") != std::string::npos);
        MoveGoal out = MoveGoal::AtPlace("aiming_circle");
        out.emergency = true;
        SC_EXPECT(held.GoTo(out, &l.console, pose, &why));
        bool window = false;
        for (const MoveLeg& leg : held.Legs()) window = window || leg.exit == "windscreen";
        SC_EXPECT(window);
        // A man already outside still comes in to his post by his hatch, and it is shut after him.
        CrewMover back(&l.vehicle, "commander");
        back.Hold(BodyPlace::Ground, Vec3{0.0, 20.0, 0.0}, 0.0);
        MoveGoal seat = MoveGoal::Seat();
        seat.shut_after = true;
        SC_EXPECT(back.GoTo(seat, &l.console, pose, &why));
        bool by_hatch = false, shut = false;
        for (const MoveLeg& leg : back.Legs()) {
            by_hatch = by_hatch || (leg.kind == LegKind::ClimbIn && leg.exit != "windscreen");
            shut = shut || leg.kind == LegKind::ShutHatch;
        }
        SC_EXPECT(by_hatch && shut);
    } else {
        std::printf("    (the equipment didn't power up headless: the БР check is left to the runner test)\n");
    }
}

SC_TEST("crew mobility: in the PU-12M deploying, the driver walks out to set the AB-1 and the squad leader to the PAB-2") {
    auto r = RunnerFor("pu12m_deploy.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->HasVehicle());
    double driver_out_s = -1.0, driver_back_s = -1.0, sl_out_s = -1.0, sl_at_pab2_s = -1.0;
    double ab1_set_s = -1.0, pab2_set_s = -1.0;
    bool heard_outside = false;
    while (!r->Finished() && r->Time() < 1500.0) {
        r->Step(0.1);
        if (driver_out_s < 0.0 && r->Outside("driver")) driver_out_s = r->Time();
        if (ab1_set_s < 0.0 && r->Console().panel.Get("pwr.ab1_set") == 1) {
            ab1_set_s = r->Time();
            // He set it where the set stands.
            const MoverView v = r->Mover("driver")->View(r->Pose());
            const Vec3 want = r->Pose().ToEnu(r->Vehicle()->Place("ab1")->at_m);
            SC_EXPECT((Vec3{v.feet_enu.x, v.feet_enu.y, 0.0} - Vec3{want.x, want.y, 0.0}).Length() < 0.05);
            SC_EXPECT(r->Outside("driver"));
        }
        if (driver_out_s > 0.0 && driver_back_s < 0.0 && r->Mover("driver")->Place() == BodyPlace::Seated) driver_back_s = r->Time();
        if (sl_out_s < 0.0 && r->Outside("squad_leader")) sl_out_s = r->Time();
        if (sl_at_pab2_s < 0.0 && r->Mover("squad_leader")->At() == "pab2" && !r->Mover("squad_leader")->Moving()) {
            sl_at_pab2_s = r->Time();
        }
        if (pab2_set_s < 0.0 && r->Console().panel.Get("nav.pab2") == 1) pab2_set_s = r->Time();
        // A callout on the intercom while the driver is out: he doesn't hear it.
        if (r->Outside("driver") && r->Callouts() != nullptr) {
            for (const SpokenCallout& c : r->Callouts()->Log()) {
                if (c.channel == "intercom" && c.start_s > driver_out_s + 1.0 && r->CalloutHeardAt(c, "driver") && c.from != "driver") heard_outside = true;
            }
        }
    }
    std::printf("    driver out %.0f s, AB-1 set %.0f s, back in his seat %.0f s; squad leader out %.0f s, at the PAB-2 %.0f s, set %.0f s\n",
                driver_out_s, ab1_set_s, driver_back_s, sl_out_s, sl_at_pab2_s, pab2_set_s);
    SC_EXPECT(driver_out_s > 0.0 && ab1_set_s > driver_out_s && driver_back_s > ab1_set_s);
    SC_EXPECT(sl_out_s > 0.0 && sl_at_pab2_s > sl_out_s && pab2_set_s >= sl_at_pab2_s);
    // 35 m out at a walk: at least 20 s from the hatch to the aiming circle.
    SC_EXPECT(sl_at_pab2_s - sl_out_s > 20.0);
    SC_EXPECT(!heard_outside);
    // Everyone back inside at the end, the hatches shut, the post deployed.
    for (const MoverView& v : r->CrewBodies()) SC_EXPECT(v.place == BodyPlace::Seated);
    for (const auto& h : r->Hatches()) SC_EXPECT(!h.second);
    SC_EXPECT(r->Console().panel.Get("pwr.input") == 1 && r->Console().equipment.IsReady("oriented"));
}

SC_TEST("crew mobility: К машинам lines the crew up beside the vehicle, По местам puts them back in their seats") {
    auto r = RunnerFor("school_deputy_commander.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    r->Step(0.1);
    SC_EXPECT(r->OrderDismount());
    for (int i = 0; i < 1200; ++i) r->Step(0.1);
    const VehiclePose pose = r->Pose();
    int lined_up = 0;
    for (const MoverView& v : r->CrewBodies()) {
        Vec3 at;
        if (!r->Vehicle()->LineupPoint(v.station, at)) continue;
        const Vec3 want = pose.ToEnu(at);
        // Some may be out at a job still; the others stand in their places.
        if (v.place == BodyPlace::Ground && v.at == "lineup") {
            SC_EXPECT((Vec3{v.feet_enu.x - want.x, v.feet_enu.y - want.y, 0.0}).Length() < 0.05);
            ++lined_up;
        }
    }
    std::printf("    %d in the line-up after 2 min\n", lined_up);
    SC_EXPECT(lined_up == 5);
    // Lined up side by side they hear each other.
    SC_EXPECT(r->InEarshot("commander", "driver"));
    SC_EXPECT(r->OrderMount());
    for (int i = 0; i < 1500; ++i) r->Step(0.1);
    // In their seats, but for the crew chief gone out with the aiming circle (a halt without Qc), his hatch left open.
    for (const MoverView& v : r->CrewBodies()) SC_EXPECT(v.place == BodyPlace::Seated || (v.station == "commander" && r->SurveyUnderWay()));
    if (!r->SurveyUnderWay()) {
        for (const auto& h : r->Hatches()) SC_EXPECT(!h.second);
    }
}

SC_TEST("crew mobility: К машине and По местам are orders of the menu, greyed while they hold, each said once") {
    for (const char* scenario : {"school_deputy_commander.json", "school_pu12m_operator.json"}) {
        auto r = RunnerFor(scenario);
        SC_EXPECT(r != nullptr);
        if (!r) continue;
        r->Step(0.1);
        // Everyone in his seat: По местам holds already; К машине can be given.
        SC_EXPECT(!r->CheckOrder("order_mount").can);
        SC_EXPECT(r->CheckOrder("order_mount").reason_en == "done already");
        SC_EXPECT(r->CheckOrder("order_dismount").can);
        SC_EXPECT(r->GiveCrewOrder("order_dismount"));
        SC_EXPECT(!r->CheckOrder("order_dismount").can);  // they are on their way to the line-up
        for (int i = 0; i < 1200; ++i) r->Step(0.1);
        int on_ground = 0;
        for (const MoverView& v : r->CrewBodies()) on_ground += v.place == BodyPlace::Ground && v.at == "lineup" ? 1 : 0;
        std::printf("    %s: %d in the line-up\n", scenario, on_ground);
        SC_EXPECT(on_ground >= 4);
        SC_EXPECT(r->CheckOrder("order_mount").can);
        SC_EXPECT(r->GiveCrewOrder("order_mount"));
        for (int i = 0; i < 1500; ++i) r->Step(0.1);
        // The Osa's crew chief may be out with the aiming circle (a halt without Qc): По местам can then be given again.
        for (const MoverView& v : r->CrewBodies()) SC_EXPECT(v.place == BodyPlace::Seated || (v.station == "commander" && r->SurveyUnderWay()));
        SC_EXPECT(!r->CheckOrder("order_mount").can || r->SurveyUnderWay());
        int said_dismount = 0, said_mount = 0;
        if (r->Callouts() != nullptr) {
            for (const SpokenCallout& c : r->Callouts()->Log()) {
                said_dismount += c.id == "order_dismount" ? 1 : 0;
                said_mount += c.id == "order_mount" ? 1 : 0;
            }
        }
        SC_EXPECT(said_dismount == 1 && said_mount == 1);
    }
}

SC_TEST("crew mobility: the Osa's crew chief carries the aiming circle out ahead to find Qc, and comes back") {
    auto r = RunnerFor("school_deputy_commander.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    r->Console().equipment.SetInput("vehicle_stopped", true);
    SC_EXPECT(r->HasVehicle());
    SC_EXPECT(r->GiveDrill("commander", "measure_qc"));
    double out_s = -1.0, set_s = -1.0, ready_s = -1.0, back_s = -1.0;
    double farthest = 0.0;
    while (r->Time() < 600.0 && back_s < 0.0) {
        r->Step(0.1);
        const MoverView v = r->Mover("commander")->View(r->Pose());
        farthest = std::fmax(farthest, v.feet_m.y);
        if (out_s < 0.0 && r->Outside("commander")) out_s = r->Time();
        if (set_s < 0.0 && r->Console().panel.Get("nav.aiming_circle") == 1) set_s = r->Time();
        if (ready_s < 0.0 && r->Console().equipment.IsReady("qc_measured")) ready_s = r->Time();
        if (ready_s > 0.0 && back_s < 0.0 && v.place == BodyPlace::Seated) back_s = r->Time();
    }
    std::printf("    out %.0f s, set up %.0f s, Qc %.0f s, back %.0f s, %.1f m ahead at the farthest\n", out_s, set_s, ready_s, back_s, farthest);
    SC_EXPECT(out_s > 0.0 && set_s > out_s && ready_s > set_s && back_s > ready_s);
    SC_EXPECT(farthest > 30.0 && farthest < 40.0);
}

SC_TEST("crew mobility: the drill master walks the crew chief out to the aiming circle: its ideal Qc counts the way (8.14)") {
    auto r = RunnerFor("school_deputy_commander.json");
    SC_EXPECT(r != nullptr && r->Drill() != nullptr);
    if (!r || r->Drill() == nullptr) return;
    r->Console().equipment.SetInput("vehicle_stopped", true);
    const DrillGoal goal(std::vector<Condition>{Condition::Ready("qc_measured")});
    const auto set_at = [](const IdealTimeline& tl) {
        for (const DrillAction& a : tl.actions) {
            if (a.control == "nav.aiming_circle" && a.position == 1) return a.time_s;
        }
        return -1.0;
    };
    const IdealTimeline walked = r->Drill()->Ideal(goal, r->Console());
    // The same planner without the ways works the aiming circle from his seat.
    DrillMaster seated(r->Console(), &r->Def().crew_data, r->Drill()->ReactionS());
    const IdealTimeline in_place = seated.Ideal(goal, r->Console());
    const double way_s = r->Drill()->WalkFor("nav.aiming_circle");
    std::printf("    the ideal: set up at %.1f s (in place %.1f s), Qc at %.1f s (in place %.1f s); the way out and back %.1f s\n", set_at(walked),
                set_at(in_place), walked.time_s, in_place.time_s, way_s);
    SC_EXPECT(walked.reached && in_place.reached);
    SC_EXPECT(way_s > 30.0 && seated.WalkFor("nav.aiming_circle") == 0.0);
    SC_EXPECT(set_at(walked) > set_at(in_place) + 0.3 * way_s);
    SC_EXPECT(walked.time_s > in_place.time_s + 0.3 * way_s);
    // The NPC crew chief, a trained man, sets it up about when the ideal does.
    SC_EXPECT(r->GiveDrill("commander", "measure_qc"));
    double set_s = -1.0;
    while (r->Time() < 300.0 && set_s < 0.0) {
        r->Step(0.1);
        if (r->Console().panel.Get("nav.aiming_circle") == 1) set_s = r->Time();
    }
    std::printf("    the NPC crew chief sets it up at %.1f s\n", set_s);
    SC_EXPECT(set_s > 0.0 && std::fabs(set_s - set_at(walked)) < 0.35 * set_s);
    // Out there, the ideal's next is the measurement, with no way to walk.
    const IdealTimeline there = r->Drill()->Ideal(goal, r->Console());
    SC_EXPECT(there.reached && there.time_s < walked.time_s);
}

SC_TEST("crew mobility: once the engine reports the player's body, a job outside needs him out there") {
    auto r = RunnerFor("pu12m_deploy.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("squad_leader", "Player"));
    SC_EXPECT(r->PlayerJobRefusal("squad_leader", "nav.pab2").empty());  // headless: no body reported
    r->SetPlayerBody("squad_leader", BodyPlace::Seated, Vec3{}, 0.0);
    SC_EXPECT(r->PlayerJobRefusal("squad_leader", "nav.pab2").find("outside") != std::string::npos);
    SC_EXPECT(r->PlayerJobRefusal("squad_leader", "gak.power").empty());
    // Walked out to it along the same ways, he can.
    std::string why;
    SC_EXPECT(r->PlayerGoTo("squad_leader", MoveGoal::AtPlace("pab2"), &why));
    for (int i = 0; i < 1200 && r->Mover("squad_leader")->Moving(); ++i) r->Step(0.1);
    SC_EXPECT(r->PlayerJobRefusal("squad_leader", "nav.pab2").empty());
    SC_EXPECT(r->PlayerJobRefusal("squad_leader", "gak.power").find("outside") != std::string::npos);
}

SC_TEST("crew mobility: a crewman away from his seat is drawn on his feet where his body is, stepping as he walks") {
    BodyData body;
    std::string e;
    SC_EXPECT(LoadBodyDataFile(kData + "/crew/body.json", body, &e));
    MoverView v;
    v.station = "driver";
    v.place = BodyPlace::Ground;
    v.inside = false;
    v.feet_m = Vec3{-1.85, 2.2, 0.0};
    v.yaw_m = DegToRad(180.0);  // walking aft
    v.moving = true;
    v.leg_active = true;
    v.leg = LegKind::GroundWalk;
    for (double phase : {0.0, 0.25, 0.5}) {
        const BodyPose p = WalkingPose(v, body.dims, phase);
        // Feet on the ground (a swinging foot lifted at most 10 cm), the head a stature up, facing aft.
        for (int i = 0; i < 2; ++i) SC_EXPECT(p.ankle[i].z >= 0.0 && p.ankle[i].z < body.dims.AnkleHeight() + 0.1);
        SC_EXPECT(p.head.z > 1.4 && p.head.z < body.dims.stature_m);
        SC_EXPECT(p.pelvis_forward.y < -0.99);
        // Parts keep their lengths.
        SC_EXPECT_NEAR((p.knee[0] - p.hip_joint[0]).Length(), body.dims.Thigh(), 1e-6);
        SC_EXPECT_NEAR((p.elbow[1] - p.shoulder[1]).Length(), body.dims.UpperArm(), 1e-6);
    }
    // A quarter turn on, the legs are apart: one foot ahead of the other.
    const BodyPose q = WalkingPose(v, body.dims, 0.25);
    SC_EXPECT(std::fabs(q.ankle[0].y - q.ankle[1].y) > 0.3);
    // Climbing, the hands are up over the shoulders.
    v.leg = LegKind::ClimbUp;
    const BodyPose c = WalkingPose(v, body.dims, 0.0);
    SC_EXPECT(c.wrist[0].z > c.shoulder[0].z && c.wrist[1].z > c.shoulder[1].z);
}

SC_TEST("crew mobility: a player inside can't set out the AB-1 from his seat; out at the set he can (the seat's move)") {
    auto r = RunnerFor("pu12m_deploy.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("driver", "Player"));
    r->SetPlayerBody("driver", BodyPlace::Seated, Vec3{}, 0.0);
    std::string why;
    SC_EXPECT(r->SeatSet("driver", "pwr.ab1_set", 1, &why) == StepResult::Blocked && why.find("outside") != std::string::npos);
    SC_EXPECT(r->Console().panel.Get("pwr.ab1_set") == 0);
    // Walking there himself (the engine reporting his feet at the set's place) he can.
    r->SetPlayerBody("driver", BodyPlace::Ground, r->Vehicle()->Place("ab1")->at_m, 0.0);
    SC_EXPECT(r->SeatSet("driver", "pwr.ab1_set", 1, &why) != StepResult::Blocked);
    SC_EXPECT(r->Console().panel.Get("pwr.ab1_set") == 1);
    // And from out there his own console inside is out of reach.
    SC_EXPECT(r->SeatSet("driver", "pwr.input", 1, &why) == StepResult::Blocked);
}

SC_TEST("crew mobility (G2.4): a long walk across the map goes by the foot way's points; a short one, or one with no way given, straight") {
    const Loaded l = LoadVehicleOf("pu12m");
    VehiclePose pose;
    pose.origin = Vec3{0.0, 0.0, 110.0};
    FlatTerrain ground(110.0);
    std::map<std::string, bool> hatches;
    const Vec3 far_point{0.0, 600.0, 110.0};
    // The foot way (nav::SessionNav::FootWay in a session): round a pond between the vehicle and the goal, by a point 300 m east.
    int asked = 0;
    auto way = [&asked](const Vec3& a, const Vec3& b) {
        ++asked;
        return std::vector<Vec3>{a, Vec3{300.0, 300.0, 0.0}, b};
    };
    CrewMover straight(&l.vehicle, "driver");
    CrewMover round_pond(&l.vehicle, "driver");
    round_pond.SetFootRoute(way);
    std::string why;
    SC_EXPECT(straight.GoTo(MoveGoal::OnGround(far_point), &l.console, pose, &why));
    SC_EXPECT(round_pond.GoTo(MoveGoal::OnGround(far_point), &l.console, pose, &why));
    SC_EXPECT(asked == 1);
    bool via = false;
    for (const MoveLeg& leg : round_pond.Legs()) via = via || (leg.kind == LegKind::GroundWalk && leg.to_map && std::fabs(leg.to.x - 300.0) < 1e-9);
    SC_EXPECT(via);
    const double t_straight = WalkUntilArrived(straight, l.vehicle, l.walking.gait, pose, &ground, hatches, 1800.0);
    hatches.clear();
    const double t_round = WalkUntilArrived(round_pond, l.vehicle, l.walking.gait, pose, &ground, hatches, 1800.0);
    std::printf("    600 m across the map: straight %.0f s, round the pond %.0f s\n", t_straight, t_round);
    SC_EXPECT(t_round > t_straight + 100.0);  // two legs of 424 m against 600 m at a walk
    const MoverView v = round_pond.View(pose);
    SC_EXPECT(!round_pond.Moving() && v.place == BodyPlace::Ground);
    SC_EXPECT_NEAR(v.feet_enu.x, far_point.x, 0.01);
    SC_EXPECT_NEAR(v.feet_enu.y, far_point.y, 0.01);
    // A walk to a point beside the vehicle does not ask for the way.
    CrewMover beside(&l.vehicle, "driver");
    beside.SetFootRoute(way);
    SC_EXPECT(beside.GoTo(MoveGoal::OnGround(Vec3{8.0, 20.0, 110.0}), &l.console, pose, &why));
    SC_EXPECT(asked == 1);
}

SC_TEST("crew mobility: in the PU-12M's deployment with wire, four men each pay a P-274M out to a line's far end; a line works only once laid (8.14)") {
    auto r = RunnerFor("pu12m_deploy_wire.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    const RadioDataDef& rd = r->Def().radio_data;
    const VehicleWire& wire = r->Vehicle()->wire;
    SC_EXPECT(wire.present && std::fabs(wire.lay_mps - 1.2) < 1e-9);
    // At the start no line of the crew's is laid and each can be; the regiment's is laid from the regiment.
    for (int n = 1; n <= 4; ++n) SC_EXPECT(rd.Line(n) != nullptr && !r->LineLaid(*rd.Line(n)) && r->LineCantBeLaid(n).empty());
    SC_EXPECT(rd.Line(5) != nullptr && r->LineLaid(*rd.Line(5)) && !r->LineCantBeLaid(5).empty());
    SC_EXPECT(r->CheckOrder("order_lay_lines").can);
    const char* layer[5] = {"", "driver", "squad_leader", "radio_operator", "operator"};
    double out_s[5] = {-1, -1, -1, -1, -1}, laid_s[5] = {-1, -1, -1, -1, -1}, back_s[5] = {-1, -1, -1, -1, -1};
    double fastest[5] = {0, 0, 0, 0, 0};
    double deployed_s = -1.0;
    Vec3 was[5];
    const CrewTask* ready = r->Def().crew_data.FindTask("ready_halted");
    SC_EXPECT(ready != nullptr);
    while (!r->Finished() && r->Time() < 1800.0) {
        r->Step(0.1);
        if (deployed_s < 0.0 && ready != nullptr && r->Console().equipment.AllHold(ready->conditions, r->Console().panel)) deployed_s = r->Time();
        for (int n = 1; n <= 4; ++n) {
            const CrewMover* m = r->Mover(layer[n]);
            const MoverView v = m->View(r->Pose());
            // Out on the ground towards the far end he goes no faster than the cable is paid out.
            if (m->At() == "line:" + std::to_string(n) && v.place == BodyPlace::Ground && m->Moving() && laid_s[n] < 0.0 && was[n].x != 0.0) {
                fastest[n] = std::max(fastest[n], std::hypot(v.feet_enu.x - was[n].x, v.feet_enu.y - was[n].y) / 0.1);
            }
            was[n] = v.place == BodyPlace::Ground ? v.feet_enu : Vec3();
            if (deployed_s > 0.0 && out_s[n] < 0.0 && r->Outside(layer[n])) out_s[n] = r->Time();
            if (laid_s[n] < 0.0 && r->LineLaid(*rd.Line(n))) {
                laid_s[n] = r->Time();
                Vec3 end_at;
                SC_EXPECT(r->LineFarEnd(n, end_at));
                SC_EXPECT(std::hypot(v.feet_enu.x - end_at.x, v.feet_enu.y - end_at.y) < 3.0);  // he connected it at the far end
            }
            if (laid_s[n] > 0.0 && back_s[n] < 0.0 && m->Place() == BodyPlace::Seated) back_s[n] = r->Time();
        }
    }
    std::printf("    deployed %.0f s\n", deployed_s);
    SC_EXPECT(deployed_s > 0.0);
    for (int n = 1; n <= 4; ++n) {
        Vec3 end_at;
        SC_EXPECT(r->LineFarEnd(n, end_at));
        const Vec3 post = r->Pose().origin;
        const double dist = std::hypot(end_at.x - post.x, end_at.y - post.y);
        const auto w = r->Wires().find(n);
        SC_EXPECT(w != r->Wires().end() && w->second.reached && w->second.station == layer[n]);
        const double cable = w != r->Wires().end() ? w->second.length_m : 0.0;
        std::printf("    line %d (%s, %.0f m off): out %.0f s, laid %.0f s, back in his seat %.0f s; %.0f m of cable, %zu points, at most %.2f m/s\n", n,
                    layer[n], dist, out_s[n], laid_s[n], back_s[n], cable, w != r->Wires().end() ? w->second.points.size() : std::size_t(0), fastest[n]);
        // Laid after the post was deployed, by its man, out at the laying pace: the cable about the way he walked.
        SC_EXPECT(out_s[n] >= deployed_s && laid_s[n] > out_s[n] && back_s[n] > laid_s[n]);
        SC_EXPECT(laid_s[n] - out_s[n] >= (dist - 10.0) / wire.lay_mps);
        SC_EXPECT(cable > dist - 10.0 && cable < 1.1 * dist && cable <= wire.cable_m);
        SC_EXPECT(fastest[n] <= wire.lay_mps + 0.01 && fastest[n] > 0.5 * wire.lay_mps);
        // He rang the post on it, and the post answered.
        bool rang = false;
        for (const ScenarioRunner::RadioMessage& msg : r->RadioLog()) {
            rang = rang || (msg.net == "line " + std::to_string(n) && msg.text.find("Проверка связи") != std::string::npos);
        }
        SC_EXPECT(rang);
        // ru_pu12_text: deployed with four lines laid to 500 m within 25 min by day.
        SC_EXPECT(laid_s[n] <= 1500.0);
    }
    SC_EXPECT(!r->CheckOrder("order_lay_lines").can);  // nothing left to lay
    for (const MoverView& v : r->CrewBodies()) SC_EXPECT(v.place == BodyPlace::Seated);
}

SC_TEST("crew mobility: a line's far end beside a launcher, short of it on the post's side; one beyond the cable can't be laid") {
    std::string t;
    SC_EXPECT(detail::ReadTextFile(kData + "/scenarios/school_pu12m_battery_commander.json", t));
    const std::string from = "\"line\": 1, \"to\": \"21\",";
    const std::size_t at = t.find(from);
    SC_EXPECT(at != std::string::npos);
    if (at == std::string::npos) return;
    t.replace(at, from.size(), from + " \"laid\": false,");
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenario(t, kData, def, console, &error));
    if (!error.empty()) std::printf("    %s\n", error.c_str());
    ScenarioRunner r(std::move(def), std::move(console));
    r.Step(0.1);
    Vec3 end_at;
    SC_EXPECT(r.LineFarEnd(1, end_at));
    const Vec3 post = r.Pose().origin;
    const Vec3 launcher{-2500.0, 1500.0, 0.0};
    SC_EXPECT(std::fabs(std::hypot(end_at.x - launcher.x, end_at.y - launcher.y) - r.Vehicle()->wire.far_set_m) < 0.01);
    SC_EXPECT(std::hypot(end_at.x - post.x, end_at.y - post.y) < std::hypot(launcher.x - post.x, launcher.y - post.y));
    // 3.5 km off: no line of 500 m reaches it, and a line laid in the scenario stays laid.
    SC_EXPECT(r.LineCantBeLaid(1) == "its far end is beyond the cable");
    SC_EXPECT(!r.LineLaid(*r.Def().radio_data.Line(1)));
    SC_EXPECT(r.LineLaid(*r.Def().radio_data.Line(2)) && r.LineCantBeLaid(2) == "laid");
    SC_EXPECT(r.LaidLineTo("21") == nullptr && r.LaidLineTo("22") != nullptr);
    SC_EXPECT(!r.CheckOrder("order_lay_lines").can);
}

SC_TEST("crew mobility: at a road's edge the crew gets down and up on the side away from the traffic (art. 147, 154)") {
    // The PU-12M school's post on the Kesmark range, set down beside the middle of a road's longest straight: on its right
    // shoulder (the road on the post's left), on its left shoulder, and away from any road. The driver, whose hatch is on
    // the left, goes out to the AB-1 set behind the post.
    std::unique_ptr<ScenarioRunner> probe = RunnerFor("school_pu12m_driver.json");
    SC_EXPECT(probe != nullptr && probe->MapGround() != nullptr);
    if (!probe || probe->MapGround() == nullptr) return;
    const MapTerrain& map = *probe->MapGround();
    const MapLineDef* road = nullptr;
    std::size_t seg = 0;
    double longest = 0.0;
    for (const MapLineDef& line : map.Map().Def().roads) {
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            const double len = std::hypot(line.points[i].east_m - line.points[i - 1].east_m, line.points[i].north_m - line.points[i - 1].north_m);
            if (len > longest) {
                longest = len;
                road = &line;
                seg = i;
            }
        }
    }
    SC_EXPECT(road != nullptr && longest > 50.0);
    if (road == nullptr) return;
    const Vec3 a = map.Link().MapToFrame(road->points[seg - 1].east_m, road->points[seg - 1].north_m, 0.0);
    const Vec3 b = map.Link().MapToFrame(road->points[seg].east_m, road->points[seg].north_m, 0.0);
    const double len = std::hypot(b.x - a.x, b.y - a.y);
    const Vec3 along{(b.x - a.x) / len, (b.y - a.y) / len, 0.0};
    const Vec3 right{along.y, -along.x, 0.0};  // facing along it, the right hand
    const Vec3 mid{0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.0};
    const double heading_deg = RadToDeg(std::atan2(along.x, along.y));
    // The post standing `off` m to the right of the road's centre line, facing along it: the side it keeps off, and the
    // way the driver takes down on his way out to the set.
    struct Out {
        int side = 9;
        double way_x = 0.0;
        std::string way;
    };
    auto out_from = [&](double off) {
        Out o;
        std::unique_ptr<ScenarioRunner> r = RunnerFor("school_pu12m_driver.json");
        if (!r) return o;
        r->SetUnitPosition(Vec3{mid.x + off * right.x, mid.y + off * right.y, 0.0});
        r->SetUnitHeading(heading_deg);
        r->TakeSeat("driver", "Player");
        r->SetPlayerBody("driver", BodyPlace::Seated, Vec3{}, 0.0);
        r->Step(0.1);
        o.side = r->TrafficSide();
        if (!r->PlayerGoTo("driver", r->PlaceGoal("ab1"))) return o;
        for (const MoveLeg& l : r->Mover("driver")->Legs()) {
            if (l.kind != LegKind::ClimbDown) continue;
            o.way = l.way;
            if (const VehicleWayDown* w = r->Vehicle()->Way(l.way)) o.way_x = w->bottom_m.x;
        }
        return o;
    };
    const double shoulder = 0.5 * road->width_m + 2.0;
    const Out on_right = out_from(shoulder), on_left = out_from(-shoulder);
    std::printf("    a %.0f m road: on its right shoulder the traffic on the post's %s, the driver down by %s; on its left shoulder, on its %s, down by %s\n",
                road->width_m, on_right.side < 0 ? "left" : "right", on_right.way.c_str(), on_left.side < 0 ? "left" : "right", on_left.way.c_str());
    SC_EXPECT(on_right.side == -1 && on_right.way_x > 0.0);  // round to the right side, away from the road
    SC_EXPECT(on_left.side == 1 && on_left.way_x < 0.0);
    // Away from any road: no side kept off.
    double away_m = 0.0;
    for (double d = 120.0; d < 3000.0 && away_m == 0.0; d += 40.0) {
        Vec3 c;
        double w = 0.0;
        if (!map.NearestRoad(mid.x + d * right.x, mid.y + d * right.y, 100.0, c, w)) away_m = d;
    }
    SC_EXPECT(away_m > 0.0);
    const Out off_road = out_from(away_m);
    std::printf("    %.0f m off the road: down by %s\n", away_m, off_road.way.c_str());
    SC_EXPECT(off_road.side == 0 && !off_road.way.empty());
}



SC_TEST("field detail: walk together, brief, unload, break off and return through the hatch") {
    using A = FieldAct;
    auto r = RunnerFor("field_detail.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    const std::string role = "deputy_commander";
    SC_EXPECT(r->TakeSeat(role, "Player"));
    r->Step(.1);
    auto order = [&](A a) {
        const std::string err = r->FieldOrder(role, a);
        if (!err.empty()) std::printf("    field %d: %s (%s)\n", int(a), err.c_str(), r->Party().Status().c_str());
        SC_EXPECT(err.empty());
    };
    auto step = [&](int seconds) { for (int i = 0; i < seconds * 10; ++i) r->Step(.1); };
    order(A::Right);
    const FieldParty& f = r->Party();
    if (!f.Active()) return;
    const std::string mate = f.partner;
    SC_EXPECT(!r->FieldOrder(role, A::PostFirst).empty());
    SC_EXPECT(!r->StopOnFoot(role));
    step(90);
    SC_EXPECT(f.together && r->Outside(mate) && r->Outside(role));
    if (!f.together) return;
    order(A::PostFirst);
    step(32);
    SC_EXPECT(f.site.priority == 1);
    SC_EXPECT(!r->FieldOrder(role, A::Dig).empty());
    order(A::Post);
    step(10);
    const double seconds = f.site.post_s;
    SC_EXPECT(seconds > 0. && seconds < 60.);
    r->SetPlayerBody(role, BodyPlace::Ground, Vec3{9., 0., 0.}, 0.);
    step(8);
    SC_EXPECT(f.site.post_s == seconds);
    r->SetPlayerBody(role, BodyPlace::Ground, r->Pose().ToBody(f.At(false)), 0.);
    step(190);
    SC_EXPECT(f.site.post_s == 60.);
    order(A::Post);
    step(455);
    order(A::Post);
    step(275);
    SC_EXPECT(f.site.Post());
    order(A::Call);
    step(40);
    SC_EXPECT(!r->FieldOrder(role, A::Unload).empty());
    step(90);
    SC_EXPECT(f.Parked());
    order(A::Unload);
    step(390);
    SC_EXPECT(f.site.Timber() && !f.truck);
    order(A::Dig);
    step(60);
    SC_EXPECT(f.site.dig_s > 0.);
    SC_EXPECT(r->OrderMount());
    const double dug = f.site.dig_s;
    SC_EXPECT(!f.Active());
    SC_EXPECT(r->PlayerGoTo(role, MoveGoal::Seat()));
    step(100);
    SC_EXPECT(f.site.dig_s == dug);
    SC_EXPECT(r->Mover(role)->Place() == BodyPlace::Seated && r->Mover(mate)->Place() == BodyPlace::Seated);
}

SC_TEST("field detail: walking stop holds map position and vehicle motion prevents boarding") {
    auto r = RunnerFor("field_detail.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    const std::string role = "operator";
    SC_EXPECT(r->TakeSeat(role, "Player"));
    r->SetPlayerBody(role, BodyPlace::Ground, Vec3{8.,0.,0.}, 0.);
    r->Console().equipment.SetInput("vehicle_stopped", false);
    SC_EXPECT(!r->PlayerGoTo(role, MoveGoal::Seat()));
    r->Console().equipment.SetInput("vehicle_stopped", true);
    SC_EXPECT(r->PlayerGoTo(role, MoveGoal::OnGround(r->Pose().ToEnu(Vec3{45.,0.,0.}))));
    r->Step(.1);
    SC_EXPECT(r->StopOnFoot(role));
    const Vec3 pos = r->Mover(role)->View(r->Pose()).feet_enu;
    r->Step(.1);
    SC_EXPECT((r->Mover(role)->View(r->Pose()).feet_enu - pos).Length() < .001);
    r->SetUnitPosition(r->UnitPosition() + Vec3{2., 0., 0.});
    SC_EXPECT((r->Mover(role)->View(r->Pose()).feet_enu - pos).Length() < .001);
}

SC_TEST("field detail: games alternate, finish, and respect shared respite cooldown") {
    using A = FieldAct;
    FieldParty f;
    f.leader = "driver";
    f.Begin(A::Sticks);
    for (int i = 0; i < 20 && f.Playing(); ++i) {
        f.Begin(A::One);
        if (f.Playing()) {
            SC_EXPECT(f.game.reply_s > 0.);
            f.Tick(4., 1., false);
            SC_EXPECT(f.game.reply_s > 0.);
            f.Tick(4., 1., true);
        }
    }
    SC_EXPECT(!f.Playing() && f.recovery > 0.);
    f.Begin(A::Dominoes);
    for (int i = 0; i < 500 && f.Playing(); ++i) {
        if (f.game.reply_s <= 0.) f.Begin(f.Choices().front().act);
        f.Tick(4., 1., true);
    }
    SC_EXPECT(!f.Playing() && (f.game.hands[0].empty() || f.game.hands[1].empty() || f.game.passed));
    SC_EXPECT(f.recovery == .01);
}

SC_TEST("field detail: campaign save retains work at its map position and reads old saves") {
    campaign::CampaignSave s, back;
    s.kind = "task";
    s.adversary = "rebels";
    s.mission = "scenarios/pu12m_mission_cover.json";
    s.air_war = "{}";
    s.battery.present = true;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s), back));
    SC_EXPECT(!back.battery.osa_field.marked);
    FieldSite& a = s.battery.osa_field;
    a.marked = true;
    a.frame.origin = Vec3{234., -56., 102.};
    a.priority = 2;
    a.dig_s = 133.;
    a.broken=5; a.cleared_s=60.; a.reissue=true;
    a.respite_s = 413.; a.joint = true; a.issued = true; a.plant_s = 132.;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s), back));
    const FieldSite& b = back.battery.osa_field;
    SC_EXPECT(b.broken==5 && b.cleared_s==60. && b.reissue);
    SC_EXPECT(b.joint && b.issued && b.plant_s == 132.);
    SC_EXPECT(b.marked && b.dig_s == 133. && b.frame.origin.y == -56. && b.priority == 2 && b.respite_s == 413.);
}


SC_TEST("field detail: shovel work alone buys rest but never a timber roof") {
    using A = FieldAct;
    FieldParty f;
    f.site.marked = true;
    f.leader = "driver";
    f.lane = false;
    auto offered = [&](A act) {
        for (const auto& option : f.Choices()) if (option.act == act) return true;
        return false;
    };
    SC_EXPECT(!offered(A::Dig));
    f.Begin(A::PitFirst);
    f.Tick(31., 1., true);
    SC_EXPECT(offered(A::Dig) && !offered(A::Post));
    for (int i = 0; i < 3; ++i) {
        f.Begin(A::Dig);
        f.Tick(1801., 1., true);
    }
    SC_EXPECT(f.site.Pit() && offered(A::Rest) && offered(A::Post) && !offered(A::Roof));
    f.Begin(A::Rest);
    f.Tick(300., 1., true);
    SC_EXPECT(f.recovery == .015);
    f.site.post_s = f.site.post_time;
    SC_EXPECT(!offered(A::Call));
    f.lane = true;
    SC_EXPECT(offered(A::Call));
    f.Begin(A::Call);
    f.Tick(31., 1., true);
    auto clear=[](const Vec3&) {return true;};
    SC_EXPECT(f.journey.Plan({4.,-6.,0.},{22.,-6.,0.},{100.,0.,0.},false,true,clear));
    for (int i=0;i<1000;++i) f.journey.Advance(.1,clear);
    SC_EXPECT(f.Parked() && offered(A::Unload));
    f.Begin(A::Unload);
    f.Tick(100., 1., true);
    f.Tick(100., 1., false);
    SC_EXPECT(!f.site.Timber());
    f.Tick(20., 1., true);
    SC_EXPECT(offered(A::Roof));
    f.Begin(A::Roof);
    f.Tick(600., 1., true);
    SC_EXPECT(f.site.Roof() && !f.truck && !offered(A::Roof));
}

SC_TEST("field detail: double-six hands are disjoint and either end can be used") {
    for (unsigned i = 1; i < 101; ++i) {
        FieldParty f;
        f.game.seed = i;
        f.leader = "driver";
        f.Begin(FieldAct::Dominoes);
        std::set<int> dealt;
        for (const auto& hand : f.game.hands)
            for (int t : hand) SC_EXPECT(dealt.insert(t).second);
        SC_EXPECT(dealt.size() == 14);
        for (int j = 0; j < 35 && f.Playing(); ++j) {
            if (f.game.reply_s <= 0.) f.Begin(f.Choices().front().act);
            f.Tick(4., 1., true);
        }
        SC_EXPECT(!f.Playing());
    }
    TableGame g;
    g.hands[0] = {10, 0};
    g.ends[0] = 1;
    g.ends[1] = 3;
    SC_EXPECT(g.Options(0).size() == 2);
    g.Turn(false, 1);
    SC_EXPECT(g.ends[0] == 1 && g.ends[1] == 1);
}

SC_TEST("field detail: PU-12M crew can form a pair with a watch aboard and return") {
    auto r = RunnerFor("school_pu12m_driver.json");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("driver", "Player"));
    r->Step(.1);
    for (auto a : {FieldAct::Right, FieldAct::Ahead, FieldAct::Left})
        if (r->FieldOrder("driver", a).empty()) break;
    SC_EXPECT(r->Party().Active());
    if (!r->Party().Active()) return;
    const std::string mate = r->Party().partner;
    for (int i = 0; i < 1200; ++i) r->Step(.1);
    SC_EXPECT(r->Party().together && r->Outside(mate) && r->Outside("driver"));
    SC_EXPECT(!r->Outside("battery_commander"));
    SC_EXPECT(r->FieldOrder("driver", FieldAct::Return).empty());
    for (int i = 0; i < 1200; ++i) r->Step(.1);
    SC_EXPECT(!r->Outside("driver") && !r->Outside(mate));
}

SC_TEST("shared halt: the other crew delivers stores authority in person and takes over the same work") {
    using A = FieldAct;
    std::string why;
    auto link = LoadBatteryLinkFile(kData + "/scenarios/field_relief.json", kData, &why);
    if (!link) std::printf("Link: %s\n", why.c_str());
    SC_EXPECT(link != nullptr);
    if (!link) return;
    auto& r = link->Osa();
    auto& p = link->Post();
    const auto& f = r.Party();
    const std::string role = "deputy_commander";
    SC_EXPECT(r.TakeSeat(role,"Player"));
    auto step = [&](int seconds) { for (int i = 0; i < seconds * 10; ++i) link->Step(.1); };
    auto order = [&](A act) {
        const auto error = r.FieldOrder(role,act);
        if (!error.empty()) { std::printf("Act %d: %s (%s)\n", int(act), error.c_str(), f.Status().c_str()); std::fflush(stdout); }
        SC_EXPECT(error.empty());
    };
    step(1);
    order(A::Right);
    step(105);
    SC_EXPECT(f.together && f.machinery && f.lane);
    if (!f.together) return;
    order(A::PostFirst);
    step(33);
    int lines = 0;
    for (const auto& l : r.SceneLines()) if (l.scene == "field_briefing") ++lines;
    SC_EXPECT(lines == 3);
    SC_EXPECT(!r.FieldOrder(role,A::Request).empty());
    order(A::Relief);
    const std::string visitor = f.liaison;
    SC_EXPECT(!visitor.empty() && visitor != "battery_commander");
    step(8);
    SC_EXPECT(!f.site.joint);
    order(A::Pause);
    step(70);
    SC_EXPECT(!p.Outside(visitor) && !f.site.joint);
    order(A::Relief);
    step(190);
    if (!f.site.joint) std::printf("Relief: %s / %s\n", f.Status().c_str(),f.liaison.c_str());
    SC_EXPECT(f.site.joint && p.Party().site.joint && f.liaison.empty());
    if (!f.site.joint) return;
    for (int i=0;i<3;++i) { order(A::Post); step(335); }
    order(A::Dig); step(210);
    SC_EXPECT(f.site.dig_s == 120.);
    order(A::Request); step(120);
    SC_EXPECT(f.machine && !f.OnSite() && !r.FieldOrder(role,A::Call).empty());
    step(220);
    SC_EXPECT(f.OnSite());
    order(A::Machine); step(200);
    const double work = f.site.dig_s;
    SC_EXPECT(work > 120. && work < 1500.);
    order(A::Pause); step(50);
    SC_EXPECT(work == f.site.dig_s);
    order(A::Machine); step(610);
    SC_EXPECT(!f.machine && f.site.dig_s == 1500.);
    order(A::Dig); step(535);
    order(A::Call); step(165);
    SC_EXPECT(f.haul.Coming() && f.haul.road.length_m>12000. && !f.Parked());
    std::printf("Field haul %s %.0f m   %.1f s\n",f.haul.depot.c_str(),f.haul.road.length_m,f.haul.road.time_s);
    std::fflush(stdout);
    SC_EXPECT(!r.FieldOrder(role,A::Unload).empty());
    for (int i=0;i<400 && !f.Parked() && f.truck;++i) step(10);
    SC_EXPECT(f.Parked() && f.haul.leg==FieldHaul::Leg::Local);
    order(A::Unload); step(240);
    SC_EXPECT(f.haul.leg==FieldHaul::Leg::Back);
    order(A::Roof); step(1);
    SC_EXPECT(!f.liaison.empty() && f.site.roof_s==0.);
    step(989);
    SC_EXPECT(f.liaison.empty());
    SC_EXPECT(f.site.Roof() && p.Party().site.Roof());
    order(A::Enter); step(50);
    SC_EXPECT(f.place == 4 && f.together);
    order(A::Rest); step(310);
    SC_EXPECT(r.TakeRecovery() == .04);
    order(A::Leave); step(50);
    order(A::Return); step(150);
    SC_EXPECT(!f.Active() && !r.Outside(role));
    SC_EXPECT(p.TakeSeat("driver","Other"));
    step(1);
    SC_EXPECT(p.FieldOrder("driver", A::Rejoin).empty());
    step(150);
    SC_EXPECT(p.Party().together && p.Party().site.Roof() && p.Party().site.issued);
}

SC_TEST("shared halt: walk the ramp, cannot step through the cut side or back") {
    FieldSite s;
    s.dig_s = 1800.;
    SC_EXPECT(s.Floor(0.,3.) == 0. && s.Floor(.8,9.) < -1.8);
    SC_EXPECT(s.Walkable({0.,3.,0.},{.9,10.,0.}));
    SC_EXPECT(!s.Walkable({-3.,9.,0.},{3.,9.,0.}));
    SC_EXPECT(!s.Walkable({0.,10.,0.},{0.,13.,0.}));
}

SC_TEST("shared halt: a crew briefing passes the place to the local scene and its paper only after the line is heard") {
    auto r = RunnerFor("field_detail.json");
    SC_EXPECT(r!=nullptr);
    if (!r) return;
    campaign::BriefingsData data;
    SC_EXPECT(campaign::LoadBriefings(kData,"campaign/briefings.json",data));
    r->SetBriefings(data);
    command::SectorCard card;
    card.vehicle="21";
    card.point_name="Orchard";
    card.point=r->Pose().origin;
    card.given_s=r->Time();
    r->TakeSectorCard(card,"exercise office");
    SC_EXPECT(r->BriefCrew("Commander"));
    for (int i=0;i<900;++i) r->Step(.1);
    const std::string seat="driver";
    SC_EXPECT(r->CrewKnows(seat,"position"));
    SC_EXPECT(r->TakeSeat(seat,"Player"));
    r->Step(.1);
    SC_EXPECT(r->FieldOrder(seat,FieldAct::Right).empty());
    SC_EXPECT(r->Party().source=="Orchard");
    for (int i=0;i<1000;++i) r->Step(.1);
    SC_EXPECT(r->FieldOrder(seat,FieldAct::PostFirst).empty());
    for (int i=0;i<400;++i) r->Step(.1);
    bool scene=false, paper=false;
    for (const auto& l:r->SceneLines()) if (l.scene=="field_briefing" && l.text.find("Orchard")!=std::string::npos) scene=true;
    for (const auto& t:r->MapCase(seat)) if (t.title=="Work sheet" && t.text.find("Orchard")!=std::string::npos) paper=true;
    SC_EXPECT(scene && paper);
    for (const auto& t:r->MapCase("operator")) SC_EXPECT(t.title!="Work sheet");
}

SC_TEST("shared halt: a new place on a card cannot enter a work briefing before the intercom line") {
    auto r=RunnerFor("field_detail.json");
    SC_EXPECT(r!=nullptr);
    if (!r) return;
    campaign::BriefingsData data;
    SC_EXPECT(campaign::LoadBriefings(kData,"campaign/briefings.json",data));
    r->SetBriefings(data);
    const std::string seat="deputy_commander";
    SC_EXPECT(r->TakeSeat(seat,"Player"));
    r->Step(.1);
    command::SectorCard card;
    card.vehicle="21";
    card.point_name="Unread";
    card.given_s=r->Time();
    r->TakeSectorCard(card,"exercise office");
    SC_EXPECT(r->FieldOrder(seat,FieldAct::Right).empty());
    SC_EXPECT(r->Party().source.empty());
}

SC_TEST("shared halt: relieve a pair partway through a powered shift without losing the issue or duplicating transport") {
    using A = FieldAct;
    std::string why;
    auto link = LoadBatteryLinkFile(kData + "/scenarios/field_relief.json", kData, &why);
    SC_EXPECT(link != nullptr);
    if (!link) return;
    auto& osa = link->Osa();
    auto& post = link->Post();
    const auto& outgoing = osa.Party();
    const auto& relief = post.Party();
    const std::string deputy = "deputy_commander", driver = "driver";
    auto step = [&](int seconds) { for (int i = 0; i < seconds * 10; ++i) link->Step(.1); };
    SC_EXPECT(osa.TakeSeat(deputy,"First"));
    step(1);
    auto work = [&](A act, int seconds) {
        const auto reason=osa.FieldOrder(deputy,act);
        if (!reason.empty()) std::printf("Work %d: %s\n",int(act),reason.c_str());
        SC_EXPECT(reason.empty());
        step(seconds);
    };
    work(A::Right,105);
    work(A::PostFirst,35);
    work(A::Relief,180);
    SC_EXPECT(outgoing.site.joint && relief.site.joint);
    if (!relief.site.joint) return;
    for (int i=0; i<3; ++i) work(A::Post,280);
    work(A::Dig,200);
    work(A::Request,360);
    work(A::Machine,240);
    SC_EXPECT(outgoing.OnSite() && outgoing.site.plant_s > FieldSite::setup_s);
    SC_EXPECT(post.TakeSeat(driver,"Second"));
    step(1);
    SC_EXPECT(!post.FieldOrder(driver,A::Rejoin).empty());
    const auto progress = outgoing.site;
    work(A::Return,160);
    SC_EXPECT(!outgoing.machine && !outgoing.truck && !outgoing.Active());
    SC_EXPECT(relief.site.issued && relief.site.dig_s == progress.dig_s && relief.site.plant_s == progress.plant_s);
    SC_EXPECT(relief.site.priority == 1 && relief.site.Post());
    SC_EXPECT(post.FieldOrder(driver,A::Rejoin).empty());
    step(150);
    SC_EXPECT(relief.together && !relief.machine && relief.site.dig_s == progress.dig_s);
    SC_EXPECT(!post.FieldOrder(driver,A::Machine).empty());
    SC_EXPECT(post.FieldOrder(driver,A::Request).empty());
    step(340);
    SC_EXPECT(relief.OnSite() && !post.FieldOrder(driver,A::Call).empty());
    SC_EXPECT(post.FieldOrder(driver,A::Machine).empty());
    step(610);
    SC_EXPECT(!relief.machine && relief.site.dig_s == 1500.);
    SC_EXPECT(relief.site.plant_s <= FieldSite::setup_s + FieldSite::powered_s);
    SC_EXPECT(outgoing.site.dig_s == relief.site.dig_s && outgoing.site.plant_s == relief.site.plant_s);
}

SC_TEST("field journey: detour on wet ground, wait on an obstruction, return along the route") {
    FieldJourney j;
    using S=FieldJourney::State;
    auto stream=[](const Vec3& p) {return p.x<42. || p.x>55. || p.y>13.;};
    SC_EXPECT(j.Plan({5.,0.,0.},{23.,0.,0.},{97.,0.,0.},false,true,stream));
    SC_EXPECT(j.route.size()>3 && j.from_road && j.state==S::Loading);
    if (!j.Busy()) return;
    const auto base=j.At();
    for (int i=0;i<1000 && j.state==S::Loading;++i) j.Advance(.1,stream);
    const auto start=j.along_m;
    for (int i=0;i<12;++i) j.Advance(.1,[](const Vec3&){return false;});
    SC_EXPECT(j.held_s>1. && j.along_m==start);
    bool turned=false;
    for (int i=0;i<1300 && !j.Waiting();++i) {
        const auto last=j.At();
        j.Advance(.1,stream);
        SC_EXPECT((last-j.At()).HorizontalLength()<.5);
        if (j.At().y>13.) turned=true;
    }
    SC_EXPECT(turned && j.Waiting() && j.At().x==5.);
    j.Recall();
    for (int i=0;i<900 && j.Busy();++i) j.Advance(.1,stream);
    SC_EXPECT(!j.Busy() && (base-j.At()).HorizontalLength()<.01);
    SC_EXPECT(!j.Plan({5.,0.,0.},{23.,0.,0.},{97.,0.,0.},true,false,[](const Vec3& p){return p.x<15.;}));
    SC_EXPECT(!j.Busy());
}

SC_TEST("field journey: recall halfway through a delivery never jumps to a gate") {
    FieldJourney j;
    auto freeRoad=[](const Vec3&){return true;};
    SC_EXPECT(j.Plan({5.,0.,0.},{20.,0.,0.},{150.,20.,0.},true,false,freeRoad));
    for (int i=0;i<2100;++i) j.Advance(.1,freeRoad);
    SC_EXPECT(j.state==FieldJourney::State::Inbound);
    auto before=j.At();
    j.Recall();
    j.Advance(.1,freeRoad);
    SC_EXPECT(j.state==FieldJourney::State::Returning && (before-j.At()).HorizontalLength()<.1);
}

SC_TEST("field shelter: individual occupants, ramp exposure, near misses and roof damage") {
    auto r=RunnerFor("field_detail.json");
    SC_EXPECT(r!=nullptr);
    if (!r) return;
    FieldSite site;
    site.marked=true;
    site.frame=r->Pose();
    site.frame.origin=site.frame.ToEnu({26.,0.,0.});
    site.dig_s=site.dig_time;
    site.roof_s=site.roof_time;
    r->RestoreField(site);
    const std::string who="deputy_commander";
    SC_EXPECT(r->TakeSeat(who,"Player"));
    r->Step(.1);
    auto stand=[&](double x,double y) {
        r->SetPlayerBody(who,BodyPlace::Ground,r->Pose().ToBody(site.frame.ToEnu({x,y,0.})),0.);
    };
    const auto outside=site.frame.ToEnu({4.,9.,0.});
    stand(0.,9.);
    SC_EXPECT(r->ExposureOf(who)==0. && r->ShelterFor(who)==FieldSite::Cover::Inside);
    r->FieldImpact(outside,8.);
    SC_EXPECT(r->TakeFieldLoss()==0. && r->Party().site.Roof());
    r->FieldImpact(site.Point(4),8.);
    SC_EXPECT(!r->Party().site.Roof() && r->ExposureOf(who)==.25);
    SC_EXPECT(r->TakeFieldLoss()>0.);
    stand(0.,6.);
    SC_EXPECT(r->ExposureOf(who)==1.);
    for(int i=0;i<320;++i) r->Step(.1);
    r->FieldImpact(outside,8.);
    SC_EXPECT(r->TakeFieldLoss()==.02);
    const auto start=site.frame.ToEnu({-3.9,6.,0.});
    auto path=site.AroundCut(start,site.Point(4));
    SC_EXPECT(!path.empty());
    path.push_back(site.Point(4));
    auto last=start;
    for (auto p:path) {
        SC_EXPECT(site.Walkable(site.frame.ToBody(last),site.frame.ToBody(p)));
        last=p;
    }
}

SC_TEST("field rhythm: one strike per cue, miss recovery and timed two-hand carry") {
    FieldRhythm rhythm;
    rhythm.Start(false,1.);
    rhythm.Press();
    SC_EXPECT(rhythm.missed==1 && rhythm.matched==0);
    for (int i=0;i<44;++i) rhythm.Step(.1);
    rhythm.Press();
    rhythm.Press();
    SC_EXPECT(rhythm.matched==1 && rhythm.credit_s>0.);
    rhythm.Start(true,.85);
    for (int i=0;i<21;++i) rhythm.Step(.1);
    rhythm.Press();
    SC_EXPECT(rhythm.held);
    for (int i=0;i<34;++i) rhythm.Step(.1);
    rhythm.Release();
    SC_EXPECT(rhythm.matched==1 && !rhythm.held);
    rhythm.Start(true,1.);
    rhythm.Step(1.8);
    rhythm.Press();
    rhythm.Release();
    SC_EXPECT(rhythm.missed==1);
    FieldParty pair;
    pair.Begin(FieldAct::Post);
    pair.rhythm.Start(false,1.);
    pair.Tick(.1,1.,false);
    SC_EXPECT(!pair.rhythm.Active() && pair.site.post_s==0.);
}

SC_TEST("field structure: loss is local, repeated hits, replacement issue and clearance") {
    FieldParty f;
    f.site.marked=f.site.joint=f.linked=true;
    f.site.dig_s=f.site.dig_time;
    f.site.roof_s=f.site.roof_time;
    f.site.unload_s=f.site.unload_time;
    f.site.Breach(8.);
    f.site.Breach(8.);
    SC_EXPECT(f.site.Bays()==1 && f.site.reissue && !f.site.Timber() && !f.site.Roof());
    SC_EXPECT(f.site.Shelter({0.,8.,0.})==FieldSite::Cover::Below);
    SC_EXPECT(f.site.Shelter({0.,10.,0.})==FieldSite::Cover::Inside);
    f.site.Breach(10.);
    SC_EXPECT(f.site.Bays()==2);
    f.Begin(FieldAct::Clear);
    f.Tick(120.,1.,true);
    SC_EXPECT(f.site.Debris());
    f.Tick(120.,1.,true);
    SC_EXPECT(!f.site.Debris());
    f.Begin(FieldAct::Roof);
    const double before=f.site.roof_s;
    f.Tick(30.,1.,true);
    SC_EXPECT(f.site.roof_s==before);
    f.loan_here=true;
    f.site.unload_s=f.site.unload_time;
    f.site.reissue=false;
    f.Tick(500.,1.,true);
    SC_EXPECT(f.site.Roof() && !f.site.broken);
}

SC_TEST("field freight: road closure holds the load and recall retraces the travelled leg") {
    FieldHaul h;
    nav::Route path;
    path.path={{0.,0.},{3000.,0.}};
    path.time_s=300.;
    nav::RouteStretch road;
    road.time_s=300.;
    path.stretches.push_back(road);
    h.Assign("yard",path);
    h.Step(150.,true);
    h.Step(100.,true);
    h.Step(10.,false);
    SC_EXPECT(h.blocked_s>0. && h.Position().east_m==1000.);
    h.Return();
    h.Step(50.,true);
    SC_EXPECT(h.Position().east_m==500.);
    h.Step(50.,true);
    SC_EXPECT(!h.Busy());
}

SC_TEST("shared halt: neither commander can be impersonated and a recall breaks the rhythm") {
    using A=FieldAct;
    std::string why;
    auto link=LoadBatteryLinkFile(kData+"/scenarios/field_relief.json",kData,&why);
    SC_EXPECT(link!=nullptr);
    if (!link) return;
    auto& r=link->Osa();
    auto& p=link->Post();
    const std::string seat="deputy_commander";
    auto wait=[&](int seconds) { for (int i=0;i<seconds*10;++i) link->Step(.1); };
    SC_EXPECT(r.TakeSeat(seat,"Player") && r.TakeSeat("commander","Chief"));
    wait(1);
    SC_EXPECT(!r.FieldOrder(seat,A::Right).empty() && !r.Party().Active());
    r.LeaveSeat("commander");
    SC_EXPECT(r.FieldOrder(seat,A::Right).empty());
    wait(105);
    SC_EXPECT(r.FieldOrder(seat,A::PostFirst).empty());
    wait(35);
    SC_EXPECT(p.TakeSeat("battery_commander","Post"));
    SC_EXPECT(!r.FieldOrder(seat,A::Relief).empty() && r.Party().liaison.empty());
    p.LeaveSeat("battery_commander");
    SC_EXPECT(r.FieldOrder(seat,A::Post).empty());
    wait(2);
    SC_EXPECT(r.FieldOrder(seat,A::Rhythm).empty());
    SC_EXPECT(!r.FieldOrder("operator",A::Beat).empty());
    const double done=r.Party().site.post_s;
    SC_EXPECT(r.OrderMount());
    wait(3);
    SC_EXPECT(!r.Party().Active() && !r.Party().rhythm.Active() && r.Party().site.post_s==done);
}

SC_TEST("shared halt: restored shelter takes a hit and both crews earn replacement stores and repair") {
    using A=FieldAct;
    std::string why;
    auto link=LoadBatteryLinkFile(kData+"/scenarios/field_relief.json",kData,&why);
    SC_EXPECT(link!=nullptr);
    if (!link) return;
    auto& r=link->Osa();
    auto& p=link->Post();
    const auto& f=r.Party();
    const std::string seat="deputy_commander";
    auto step=[&](int seconds) { for (int i=0;i<seconds*10;++i) link->Step(.1); };
    auto order=[&](A a,int seconds) {
        const auto reason=r.FieldOrder(seat,a);
        if (!reason.empty()) std::printf("Repair %d  %s  %s\n",int(a),reason.c_str(),f.Status().c_str());
        SC_EXPECT(reason.empty());
        step(seconds);
    };
    SC_EXPECT(r.TakeSeat(seat,"Player"));
    step(1);
    order(A::Right,105);
    if (!f.together) return;
    auto site=f.site;
    site.joint=true;
    site.priority=1;
    site.post_s=site.post_time;
    site.dig_s=site.dig_time;
    site.roof_s=site.roof_time;
    site.unload_s=site.unload_time;
    site.plant_s=site.setup_s+site.powered_s;
    r.RestoreField(site);
    p.RestoreField(site);
    r.FieldImpact(site.Point(4),5.);
    SC_EXPECT(f.site.broken==2 && p.Party().site.broken==2 && f.site.reissue);
    SC_EXPECT(!r.FieldOrder(seat,A::Call).empty() && !r.FieldOrder(seat,A::Roof).empty());
    order(A::Relief,180);
    order(A::Call,80);
    SC_EXPECT(f.haul.Coming() && !p.Party().site.reissue);
    order(A::Clear,260);
    SC_EXPECT(!f.site.Debris() && f.haul.Coming());
    for (int i=0;i<350 && f.truck && !f.Parked();++i) step(10);
    SC_EXPECT(f.Parked());
    if (!f.Parked()) return;
    order(A::Unload,260);
    order(A::Roof,2);
    SC_EXPECT(!f.liaison.empty());
    order(A::Pause,100);
    SC_EXPECT(f.liaison.empty() && !f.site.Roof());
    order(A::Roof,420);
    SC_EXPECT(f.site.Roof() && p.Party().site.Roof() && f.liaison.empty());
    SC_EXPECT(f.site.plant_s==site.plant_s && !f.site.reissue);
}

SC_TEST("field orders: driver cannot found a campaign site or issue the battery order") {
    auto r=RunnerFor("school_pu12m_driver.json");
    SC_EXPECT(r && r->TakeSeat("driver","Player"));
    if (!r) return;
    r->Step(.1);
    r->SetFieldWatch(5,false,"On watch",true);
    SC_EXPECT(!r->FieldOrder("driver",FieldAct::Right).empty());
    SC_EXPECT(!r->FieldOrder("driver",FieldAct::Directive).empty());
    SC_EXPECT(!r->Party().Active() && !r->Party().site.marked);
    SC_EXPECT(r->FieldOrder("driver",FieldAct::Watch).empty());
    FieldParty f;
    f.campaign=true;
    f.leader="deputy_commander";
    f.partner="driver";
    f.site.marked=true;
    f.site.priority=1;
    const auto play=[&]() {
        for (const auto& option:f.Choices()) if (option.act==FieldAct::Sticks) return true;
        return false;
    };
    SC_EXPECT(!play());
    f.off_watch=true;
    SC_EXPECT(play());
}
