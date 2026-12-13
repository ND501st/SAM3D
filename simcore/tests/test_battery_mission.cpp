// The battery's mission (roadmap 14.1, 14.3, 14.5): the regiment's task as a document, the battery commander's
// planner by the textbook's sequence, and a cover task run headless from the regiment's order to «к бою готов».
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "simcore/campaign/battery_plan.hpp"
#include "simcore/campaign/battery_task.hpp"
#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/doctrine.hpp"
#include "simcore/campaign/doctrine.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "simcore/helper.hpp"
#include "simcore/scenario_runner.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

std::string Clock19(double s) {  // the session's second 0 at 19:00
    const long long m = (static_cast<long long>(std::llround(19.0 * 3600.0 + s)) / 60) % (24 * 60);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld", m / 60, m % 60);
    return buf;
}

std::string Same(const std::string& id) { return id; }

// A task in memory: the file's with changes.
campaign::BatteryTask BridgesTask() {
    campaign::BatteryTask t;
    std::string error;
    campaign::LoadBatteryTask(kData, "campaign/tasks/bty21_cover_bridges.json", t, &error);
    return t;
}

campaign::PlanInputs Inputs(double march_s) {
    campaign::PlanInputs in;
    in.given_s = 0.0;
    in.received_s = 0.0;
    in.march_s = march_s;
    in.where = [](const std::string& id, Vec3& out) {
        if (id == "bty21_bridges") out = Vec3{9600.0, -7000.0, 0.0};
        else if (id == "bty21_bridges_reserve") out = Vec3{8700.0, -8000.0, 0.0};
        else if (id == "kesmark_bridges") out = Vec3{12000.0, -6000.0, 0.0};
        else if (id == "vrbice_crossroads") out = Vec3{4000.0, -7000.0, 0.0};
        else return false;
        return true;
    };
    return in;
}

}  // namespace

SC_TEST("battery mission (14.1): the regiment's task loads; its paper has the order's parts in the textbook's order; its radio form") {
    campaign::BatteryTask t;
    std::string error;
    SC_EXPECT(campaign::LoadBatteryTask(kData, "campaign/tasks/bty21_cover_bridges.json", t, &error));
    if (!error.empty()) std::printf("    %s\n", error.c_str());
    SC_EXPECT(t.kind == campaign::TaskKind::CoverObject && t.covered == "kesmark_bridges" && t.main == "bty21_bridges");
    SC_EXPECT(t.reasons.size() == 3 && t.sectors.size() == 4 && t.reserve.size() == 1 && t.emission == "limited");
    double attack = 0.0;
    SC_EXPECT(t.MainAttackDeg(attack));
    SC_EXPECT_NEAR(attack, 255.0, 1e-9);  // the middle of 225-285
    const std::string paper = campaign::TaskDocument(t, 60.0, Clock19, Same);
    std::printf("%s\n", paper.c_str());
    // The parts in the order of pp. 240-245.
    std::size_t last = 0;
    for (const char* part : {"1. Task:", "Why:", "2. The situation:", "3. Position area:", "4. Sectors:", "5. Readiness", "6. Time:",
                             "7. Coordination:", "8. Reports:", "9. Support:"}) {
        const std::size_t at = paper.find(part);
        SC_EXPECT(at != std::string::npos && at >= last);
        if (at != std::string::npos) last = at;
    }
    SC_EXPECT(paper.find("Combat order to battery 21, 19:01") != std::string::npos);
    SC_EXPECT(paper.find("ready by 20:31; until relieved") != std::string::npos);
    SC_EXPECT(paper.find("attack 225-285") != std::string::npos && paper.find("21 225-270 (duty)") != std::string::npos);
    const std::string radio = campaign::TaskVoiceSummary(t, 60.0, Clock19, Same);
    std::printf("    %s\n", radio.c_str());
    SC_EXPECT(radio.find(t.short_ru) != std::string::npos && radio.find(t.area_ru) != std::string::npos && radio.find("20:31") != std::string::npos);
}

SC_TEST("battery mission (14.1): a task's faults are named") {
    std::string text;
    SC_EXPECT(simcore::detail::ReadTextFile(kData + "/campaign/tasks/bty21_cover_bridges.json", text));
    const auto fails = [&](const std::string& from, const std::string& to, const std::string& why) {
        std::string t = text;
        const std::size_t at = t.find(from);
        SC_EXPECT(at != std::string::npos);
        if (at == std::string::npos) return;
        t.replace(at, from.size(), to);
        campaign::BatteryTask task;
        std::string error;
        SC_EXPECT(!campaign::LoadBatteryTaskJson(t, task, &error));
        std::printf("    %s\n", error.c_str());
        SC_EXPECT(error.find(why) != std::string::npos);
    };
    fails("\"kind\": \"cover_object\"", "\"kind\": \"hold_the_line\"", "kind");
    fails("\"ready_in_s\": 5400", "\"ready_in_s\": 0", "ready_in_s");
    fails("\"emission\": \"limited\"", "\"emission\": \"quiet\"", "emission");
    fails("\"vehicle\": \"22\", \"from_deg\": 225", "\"vehicle\": \"21\", \"from_deg\": 225", "a second sector");
    fails("\"kind\": \"attack\"", "\"kind\": \"bombers\"", "situation[0].kind");
    fails("\"main\": \"bty21_bridges\",", "", "area.main");
}

SC_TEST("battery mission (14.3): the commander's sequence timed to the ready-by: in full, shortened alike, and late") {
    campaign::PlanSequence seq;
    std::string error;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq, &error));
    if (!error.empty()) std::printf("    %s\n", error.c_str());
    SC_EXPECT(seq.reserve_s > 0.0);  // the data keeps one
    seq.occupy_s = 600.0;  // test figures, not the data's
    seq.reserve_s = 0.0;
    BatteryTactics tactics;
    campaign::BatteryTask t = BridgesTask();
    // Time enough: every step its full time (reconnaissance only for a new position), the march at the combat order's end.
    // Serial: 300 + 180 + 60 + 600 + 600 + 300 = 2040 s; a 20 min march, 600 s to occupy: ready at 3840 s, by 5400.
    campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    std::printf("%s\n", campaign::PlanText(p, Clock19).c_str());
    SC_EXPECT(p.planned && p.Step("reconnaissance") == nullptr);
    SC_EXPECT_NEAR(p.scale, 1.0, 1e-12);
    SC_EXPECT_NEAR(p.order_s, 2040.0, 1e-9);
    SC_EXPECT_NEAR(p.march_at_s, 2040.0, 1e-9);
    SC_EXPECT_NEAR(p.arrive_s, 3240.0, 1e-9);
    SC_EXPECT_NEAR(p.ready_s, 3840.0, 1e-9);
    SC_EXPECT(p.InTime() && p.to_place == "bty21_bridges");
    const campaign::PlannedStep* pre = p.Step("preliminary");
    SC_EXPECT(pre != nullptr && pre->order == "order_battery_preliminary");
    if (pre != nullptr) SC_EXPECT_NEAR(pre->end_s, 300.0 + 180.0 + 60.0, 1e-9);  // before the situation and the decision
    const campaign::PlannedStep* support = p.Step("support");
    SC_EXPECT(support != nullptr);
    if (support != nullptr) SC_EXPECT_NEAR(support->start_s, p.order_s, 1e-9);  // alongside the march
    // Short of time (ready in 50 min): the steps between their short (690 s in all) and full times by one proportion, so
    // that the battery is ready just in time: (3000 - 1200 - 600 - 690) / (2040 - 690).
    t.ready_in_s = 3000.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT_NEAR(p.scale, 510.0 / 1350.0, 1e-12);
    SC_EXPECT_NEAR(p.ready_s, 3000.0, 1e-9);
    SC_EXPECT(p.InTime());
    // With a reserve of 5 min he shares out 300 s less and aims to be ready 5 min early.
    seq.reserve_s = 300.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT_NEAR(p.scale, 210.0 / 1350.0, 1e-12);
    SC_EXPECT_NEAR(p.ready_s, 2700.0, 1e-9);
    // Time enough for every step in full: the reserve takes nothing from them.
    t.ready_in_s = 5400.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT_NEAR(p.scale, 1.0, 1e-12);
    SC_EXPECT_NEAR(p.ready_s, 3840.0, 1e-9);
    seq.reserve_s = 0.0;
    // Too short even for the short times: late by what's left over.
    t.ready_in_s = 2000.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT_NEAR(p.scale, 0.0, 1e-12);
    SC_EXPECT_NEAR(p.order_s, 690.0, 1e-9);
    SC_EXPECT_NEAR(p.late_s, 690.0 + 1200.0 + 600.0 - 2000.0, 1e-9);
    SC_EXPECT(!p.InTime() && campaign::PlanText(p, Clock19).find("min late") != std::string::npos);
    // A position new to the battery: he reconnoitres it before he gives the order.
    t.ready_in_s = 5400.0;
    t.reconnoitre = true;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    // 4440 s in full is more than the 3600 s left, so every step is shortened alike to fit: the order at 3600 s.
    SC_EXPECT(p.Step("reconnaissance") != nullptr);
    SC_EXPECT_NEAR(p.scale, (3600.0 - 1590.0) / (4440.0 - 1590.0), 1e-12);
    SC_EXPECT_NEAR(p.order_s, 3600.0, 1e-9);
    SC_EXPECT(p.InTime());
    // Already in the area: no march, the formation at the order.
    t.reconnoitre = false;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(-1.0));
    SC_EXPECT(p.planned && p.march_at_s < 0.0 && p.has_formation);
    SC_EXPECT_NEAR(p.ready_s, 2040.0 + 600.0, 1e-9);
}

SC_TEST("battery mission (14.5): covering a march: the march to the column's destination in the covered column; without one, refused") {
    campaign::PlanSequence seq;
    std::string error;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq, &error));
    BatteryTactics tactics;
    campaign::BatteryTask t = BridgesTask();
    t.kind = campaign::TaskKind::CoverMarch;
    campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1800.0));
    std::printf("%s\n", campaign::PlanText(p, Clock19).c_str());
    SC_EXPECT(p.planned && p.why.empty() && p.march_at_s >= 0.0 && p.to_place == t.main);
    SC_EXPECT_NEAR(p.arrive_s - p.march_at_s, 1800.0, 1e-9);
    SC_EXPECT(p.has_formation && p.formation.kind == BatteryOrder::Kind::CombatFormation);
    t.main.clear();
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1800.0));
    SC_EXPECT(!p.planned && p.why.find("destination") != std::string::npos);
}

// The owner's campaign, 4 Dec 2026: the battery resting at the regiment's rear, its launchers round the place and its post
// 1.2 km from it, was marched out and back to where it stood when the resumed session gave it its task again.
SC_TEST("battery mission (14.3): a task at the place the launchers stand round, the post over a kilometre from it: no march") {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!def.has_task || !def.nav) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.Step(0.05);
    const Battery* b = r.GetBattery();
    SC_EXPECT(r.TaskReceivedS() < 0.0 && b != nullptr && b->Own() != nullptr && r.MutableNav() != nullptr);
    if (b == nullptr || b->Own() == nullptr || r.MutableNav() == nullptr) return;
    // Before the regiment's order reaches him, its main position moved to beyond the launchers' middle from his post, so
    // that the post stands 1.2 km from it and the launchers' middle in its area.
    const Vec3 c = r.LaunchersCentre();
    const Vec3 post = b->Own()->position;
    const double d = std::hypot(c.x - post.x, c.y - post.y);
    SC_EXPECT(d > 300.0);
    if (!(d > 300.0)) return;
    const double s = 1200.0 - d > 0.0 ? 1200.0 - d : 0.0;
    const Vec3 at{c.x + (c.x - post.x) / d * s, c.y + (c.y - post.y) / d * s, 0.0};
    r.MutableNav()->MutableAnchors().Put(r.Task().main, "place", {at.x, at.y}, "where the launchers stand");
    SC_EXPECT(std::hypot(at.x - post.x, at.y - post.y) > 1000.0 && std::hypot(at.x - c.x, at.y - c.y) < 1000.0);
    while (!r.Finished() && r.TaskReceivedS() < 0.0 && r.Time() < 1800.0) r.Step(0.05);
    std::printf("    the post %.0f m from the launchers' middle, %.0f m from the main position; the task received %.0f s, «К маршу!» %s\n",
                d, std::hypot(at.x - post.x, at.y - post.y), r.TaskReceivedS(),
                r.TaskPlan().march_at_s < 0.0 ? "none" : r.TaskClock(r.TaskPlan().march_at_s).c_str());
    SC_EXPECT(r.TaskReceivedS() > 0.0);
    SC_EXPECT(r.TaskPlan().planned && r.TaskPlan().march_at_s < 0.0);
}

SC_TEST("battery mission (14.5): what the order ends in, by the mission's kind") {
    campaign::PlanSequence seq;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq));
    BatteryTactics tactics;
    tactics.behind_covered_m = 2000.0;
    campaign::BatteryTask t = BridgesTask();
    // An object: the pairs across the main attack direction, centred on the main position (FormationSlots puts them
    // behind_covered_m behind `covered` along the axis).
    campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.has_formation && p.formation.kind == BatteryOrder::Kind::CombatFormation);
    SC_EXPECT_NEAR(p.formation.axis_deg, 255.0, 1e-9);
    const double a = DegToRad(255.0);
    SC_EXPECT_NEAR(p.formation.covered.x - std::sin(a) * 2000.0, 9600.0, 1e-6);
    SC_EXPECT_NEAR(p.formation.covered.y - std::cos(a) * 2000.0, -7000.0, 1e-6);
    // Troops: behind the covered companies, on their axis.
    t.kind = campaign::TaskKind::CoverTroops;
    t.axis_deg = 300.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.formation.kind == BatteryOrder::Kind::CombatFormation && p.formation.axis_deg == 300.0);
    SC_EXPECT_NEAR(p.formation.covered.x, 12000.0, 1e-9);
    // A crossing: the river approach at the crossing, across the river.
    t.kind = campaign::TaskKind::CoverCrossing;
    t.axis_deg = 90.0;
    t.width_m = 90.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.formation.kind == BatteryOrder::Kind::RiverCrossing && p.formation.width_m == 90.0 && p.formation.axis_deg == 90.0);
    // An ambush: the main position and the reserve as its prepared points, roving between them if the order says.
    t.kind = campaign::TaskKind::Ambush;
    t.roving = true;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.formation.kind == BatteryOrder::Kind::Ambush && p.formation.route.size() == 2 && p.formation.roving);
    // A relocation with no attack direction given: «К бою!» along the march's last leg, as for any march.
    t.kind = campaign::TaskKind::Relocate;
    t.situation.clear();
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.planned && !p.has_formation && p.march_at_s >= 0.0);
    // Covering a march (14.5): the formation at its end behind the covered unit's place; with neither that place nor an
    // attack direction the march to its destination alone, searching in its turns; with no destination it is refused and
    // says why. A place off the map stops the plan.
    t.kind = campaign::TaskKind::CoverMarch;
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.planned && p.has_formation && p.formation.kind == BatteryOrder::Kind::CombatFormation);  // behind the covered place
    t.covered.clear();
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.planned && !p.has_formation && p.march_at_s >= 0.0);
    t.main.clear();
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(!p.planned && p.why.find("destination") != std::string::npos);
    t = BridgesTask();
    t.main = "atlantis";
    p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(!p.planned && p.why.find("atlantis") != std::string::npos);
}

SC_TEST("battery mission (14.5): the post behind the pairs, or at the centre of the battle order where behind it would lose the regiment's nets") {
    campaign::PlanSequence seq;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq));
    BatteryTactics tactics;
    tactics.behind_covered_m = 2000.0;
    tactics.command_post_behind_m = 1000.0;
    const campaign::BatteryTask t = BridgesTask();
    // The regiment's post in the Lazne woods: 19.8 km from the main position, 20.7 km from 1 km behind it (the attack
    // from 255 deg, so behind is towards 75 deg, away from the regiment). The air-picture net reaches 20 km.
    campaign::PlanInputs in = Inputs(1200.0);
    in.has_regiment_cp = true;
    in.regiment_cp = Vec3{-10000.0, -4000.0, 0.0};
    in.regiment_reach_m = 20000.0;
    campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT(p.has_formation && p.formation.post_behind_m == 0.0 && p.post_note.find("centre of the battle order") != std::string::npos);
    SC_EXPECT(campaign::PlanText(p, Clock19).find("In the battle order: the post at the centre") != std::string::npos);
    // Within reach 1 km behind (a longer reach), or no reach from the centre either, or the regiment's post unknown: the
    // tactics' distance.
    in.regiment_reach_m = 30000.0;
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT(p.formation.post_behind_m < 0.0 && p.post_note.empty());
    in.regiment_reach_m = 20000.0;
    in.regiment_cp = Vec3{-20000.0, -4000.0, 0.0};
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT(p.formation.post_behind_m < 0.0);
    in.has_regiment_cp = false;
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT(p.formation.post_behind_m < 0.0);
}

SC_TEST("battery mission (14.1-14.5): the regiment's order by radio to «к бою готов» west of the bridges by its ready-by") {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!error.empty()) std::printf("    %s\n", error.c_str());
    SC_EXPECT(def.has_task && def.clock_start_s == 19.0 * 3600.0);
    if (!def.has_task || !def.nav) return;
    const nav::Anchor* main = def.nav->GetAnchors().Find("bty21_bridges");
    SC_EXPECT(main != nullptr);
    if (main == nullptr) return;
    const auto at = main->at;
    ScenarioRunner r(std::move(def), std::move(console));
    while (!r.Finished() && r.Time() < 6600.0 && r.TaskReadyS() < 0.0) r.Step(0.05);
    for (int i = 0; i < 20 * 30; ++i) r.Step(0.05);
    const campaign::BatteryPlan& p = r.TaskPlan();
    std::printf("    received %s, the plan: order %s, «К маршу!» %s, at the position %s, ready %s by %s; reported ready %s\n",
                r.TaskClock(r.TaskReceivedS()).c_str(), r.TaskClock(p.order_s).c_str(), r.TaskClock(p.march_at_s).c_str(),
                r.TaskClock(p.arrive_s).c_str(), r.TaskClock(p.ready_s).c_str(), r.TaskClock(p.ready_by_s).c_str(),
                r.TaskClock(r.TaskReadyS()).c_str());
    // By radio on the regiment's net: the battery commander has it once he has read it back.
    SC_EXPECT(r.TaskReceivedS() > 60.0 && r.TaskReceivedS() < 120.0);
    SC_EXPECT(p.planned && p.march_at_s > r.TaskReceivedS() && p.InTime());
    const command::BatteryOrderNet* reg = r.GetRegimentOrders();
    SC_EXPECT(reg != nullptr && !reg->Book().Orders().empty() && reg->Book().Orders().front().kind == "task");
    // His papers: the order as taken down, and his plan.
    int papers = 0;
    for (const HeldPaper& h : r.MapCase("battery_commander")) {
        if (h.title.find("Combat order") != std::string::npos || h.title.find("Plan for the task") != std::string::npos) {
            ++papers;
            std::printf("    [%s]\n%s\n", h.title.c_str(), h.text.c_str());
        }
    }
    SC_EXPECT(papers == 2);
    // On the battery net: the preliminary order, then the combat order; each vehicle commander read both back and nobody
    // moved on them.
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    SC_EXPECT(net != nullptr);
    if (net == nullptr) return;
    const command::BatteryOrderRecord* pre = nullptr;
    const command::BatteryOrderRecord* combat = nullptr;
    for (const command::BatteryOrderRecord& o : net->Book().Orders()) {
        if (o.kind == "preliminary" && pre == nullptr) pre = &o;
        if (o.kind == "combat_order" && combat == nullptr) combat = &o;
    }
    SC_EXPECT(pre != nullptr && combat != nullptr);
    if (pre == nullptr || combat == nullptr) return;
    SC_EXPECT(pre->words.find("Предварительное распоряжение") == 0 && combat->words.find("Боевой приказ") == 0);
    // Said when his plan has them: the combat order as long after the preliminary as the plan's steps between them.
    const campaign::PlannedStep* pre_step = p.Step("preliminary");
    SC_EXPECT(pre_step != nullptr);
    if (pre_step != nullptr) SC_EXPECT(std::fabs((combat->given_h - pre->given_h) * 3600.0 - (p.order_s - pre_step->end_s)) < 1.0);
    for (const command::BatteryOrderRecord* o : {pre, combat}) {
        SC_EXPECT(o->to.size() >= 4);
        for (const command::OrderLeg& l : o->to) SC_EXPECT(l.Has(command::OrderStep::RepeatedBack));
    }
    // The combat order set the regime and every launcher's sector, then the march to the main position.
    SC_EXPECT(r.TaskSectorsSet() == 4);
    const Battery* b = r.GetBattery();
    SC_EXPECT(b != nullptr && b->Regime().kind == EmissionKind::Limited);
    const nav::MarchPlan* march = r.MarchPlanned();
    SC_EXPECT(march != nullptr && march->found);
    // The battery stands deployed round the main position, its pairs across the attack direction (255 deg): the
    // launchers' offsets from the position lie along 345/165 deg.
    if (b == nullptr) return;
    int launchers = 0;
    for (const Battery::Vehicle& v : b->Vehicles()) {
        if (v.def.kind != BatteryVehicleKind::Launcher) continue;
        ++launchers;
        const double dx = v.position.x - at.east_m, dy = v.position.y - at.north_m;
        const double along = dx * std::sin(DegToRad(255.0)) + dy * std::cos(DegToRad(255.0));
        std::printf("    %s at %.0f m from the position, %.0f m toward the attack, deployed %d\n", v.def.id.c_str(), std::hypot(dx, dy), along,
                    v.deployed ? 1 : 0);
        SC_EXPECT(v.deployed && std::hypot(dx, dy) < 2500.0 && std::fabs(along) < 400.0);
    }
    SC_EXPECT(launchers == 4);
    // The post stands where it keeps the regiment's nets: 1 km behind the pairs is 20.7 km from the regiment's post in the
    // Lazne woods, past the air-picture net's 20 km (the radar company's reports there went unheard, so neither the journal
    // nor the board had them for the regiment's check), so at the centre of the battle order, 19.8 km from it.
    const CommandPost* post = r.Post();
    SC_EXPECT(post != nullptr);
    if (post != nullptr) {
        const Vec3& rc = r.Def().post_regiment.position;
        const double from_main = std::hypot(post->Position().x - at.east_m, post->Position().y - at.north_m);
        const bool heard = post->AirNetInReach(r.Def().post_regiment, r.Time());
        std::printf("    the post %.0f m from the position, %.2f km from the regiment's post; the air-picture net heard there: %d\n", from_main,
                    std::hypot(post->Position().x - rc.x, post->Position().y - rc.y) / 1000.0, heard ? 1 : 0);
        SC_EXPECT(heard && from_main < 300.0);
    }
    // «к бою готов» up to the regiment by the order's ready-by: the task is done in its book.
    SC_EXPECT(r.TaskReadyS() > p.arrive_s && r.TaskReadyS() <= p.ready_by_s);
    SC_EXPECT(reg != nullptr && reg->Book().Orders().front().For("bty21_commander") != nullptr &&
              reg->Book().Orders().front().For("bty21_commander")->Has(command::OrderStep::Done));
    const std::string debrief = r.Debrief();
    SC_EXPECT(debrief.find("The task (bty21_cover_bridges)") != std::string::npos && debrief.find("in time, to spare") != std::string::npos);
    // Each read back the order it heard, not the move in force.
    SC_EXPECT(debrief.find("я 21: предварительное распоряжение, понял") != std::string::npos &&
              debrief.find("я 21: боевой приказ, понял") != std::string::npos);
    // At the new position the commander had the R-111 back on the regiment's net (its antenna to the mast, tuned) to report.
    SC_EXPECT(r.Console().panel.Get("radio.fug3.antenna") == 1 && r.Console().panel.Get("radio.fug3.mode") == 3);
}

SC_TEST("battery mission (14.3): in the battery commander's seat the plan's orders are the player's, owed when due and given from the menu") {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!def.has_task) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.TakeSeat("battery_commander", "Player");
    r.SetHelper(true);
    const auto owes = [&](const std::string& id) {
        for (const SeatDuty& d : r.OwedDuties("battery_commander")) {
            if (d.kind == SeatDuty::Kind::Order && d.id == id) return true;
        }
        return false;
    };
    const auto said = [&](const char* words) {
        for (const ScenarioRunner::RadioMessage& m : r.RadioLog()) {
            if (m.net == "battery net" && m.text.find(words) != std::string::npos) return true;
        }
        return false;
    };
    // Before the task there is nothing to give.
    SC_EXPECT(!r.GiveCrewOrder("order_battery_preliminary") && r.LastRefusal() == "no task from the regiment to give it for");
    while (r.Time() < 300.0) r.Step(0.05);
    SC_EXPECT(r.TaskReceivedS() > 0.0);
    const campaign::BatteryPlan p = r.TaskPlan();
    while (r.Time() < p.Step("preliminary")->end_s + 5.0) r.Step(0.05);
    // Due: owed, not said for him.
    SC_EXPECT(owes("order_battery_preliminary") && !said("Предварительное распоряжение"));
    SC_EXPECT(r.GiveCrewOrder("order_battery_preliminary"));
    r.Step(0.05);
    SC_EXPECT(said("Предварительное распоряжение") && !owes("order_battery_preliminary"));
    SC_EXPECT(!r.GiveCrewOrder("order_battery_preliminary") && r.LastRefusal() == "given already");
    // The combat order: owed at its time; given, the march follows it as his to give.
    while (r.Time() < p.order_s + 5.0) r.Step(0.05);
    SC_EXPECT(owes("order_battery_combat_order") && !said("Боевой приказ"));
    SC_EXPECT(r.GiveCrewOrder("order_battery_combat_order"));
    for (int i = 0; i < 20 * 3; ++i) r.Step(0.05);
    SC_EXPECT(said("Боевой приказ") && owes("order_battery_march"));
}

SC_TEST("battery mission S1: the task's plan of cooperation with our fighters is in the order and on the commander's working map") {
    campaign::BatteryTask t = BridgesTask();
    SC_EXPECT(t.own_air.present && t.own_air.zones.size() == 2);
    const std::string paper = campaign::TaskDocument(t, 60.0, Clock19, Same);
    SC_EXPECT(paper.find("our fighters' corridor 2 at 2000-6000 m") != std::string::npos);
    SC_EXPECT(paper.find("our fighters' duty zone 1") != std::string::npos);
    campaign::PlanSequence seq;
    std::string error;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq, &error));
    BatteryTactics tactics;
    const campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, Inputs(1200.0));
    SC_EXPECT(p.map.Find("main", "bty21_bridges") != nullptr && p.map.Find("covered", "kesmark_bridges") != nullptr);
    const campaign::MapMark* corridor = p.map.Find("corridor", "2");
    const campaign::MapMark* duty = p.map.Find("duty_zone", "1");
    SC_EXPECT(corridor != nullptr && duty != nullptr);
    if (corridor == nullptr || duty == nullptr) return;
    // The main position at (9.6, -7.0) km: the corridor along north 4 km, 5 km wide each side, is 6 km off; the duty
    // zone's edge 15 km round (30, 25) km is |(20.4, 32.0)| - 15 km off.
    SC_EXPECT_NEAR(corridor->from_main_m, 6000.0, 1.0);
    SC_EXPECT_NEAR(duty->from_main_m, std::hypot(20400.0, 32000.0) - 15000.0, 1.0);
    SC_EXPECT(corridor->from_h == 6.0 && corridor->to_h == 20.0 && corridor->floor_m == 2000.0 && corridor->ceiling_m == 6000.0);
    const std::string text = campaign::PlanText(p, Clock19);
    SC_EXPECT(text.find("On the working map:") != std::string::npos && text.find("our fighters' corridor 2 at 2000-6000 m, 0600-2000, 6.0 km from the main position") != std::string::npos);
}

SC_TEST("battery mission (21.5): cut off from the regiment, the commander keeps his task past its time, and after an ARM attack takes the order's reserve position on his own") {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!def.has_task || !def.nav) return;
    SC_EXPECT(!def.doctrine.relocate_after_arm);  // no standing order: the move is his own decision
    const nav::Anchor* reserve = def.nav->GetAnchors().Find("bty21_bridges_reserve");
    SC_EXPECT(reserve != nullptr);
    if (reserve == nullptr) return;
    const Vec3 res{reserve->at.east_m, reserve->at.north_m, 0.0};
    def.task.lasts_s = 6000.0;  // a short task: its time runs out while the battery is cut off
    def.time_limit_s = 12000.0;
    def.end_when_targets_gone = false;
    ScenarioRunner r(std::move(def), std::move(console));
    while (!r.Finished() && r.Time() < 6600.0 && r.TaskReadyS() < 0.0) r.Step(0.05);
    SC_EXPECT(r.TaskReadyS() > 0.0);
    // Before he is cut off, an ARM attack moves nobody: the change of position is the regiment's to order.
    r.HearArmAttackReport("21", "045");
    for (int i = 0; i < 10 * 200; ++i) r.Step(0.1);
    SC_EXPECT(r.IntentRelocations() == 0);
    SC_EXPECT(r.SetRegimentOffAir(true, "test: the regiment's posts struck"));
    while (!r.Finished() && r.RegimentLostS() < 0.0 && r.Time() < 9000.0) r.Step(0.1);
    SC_EXPECT(r.RegimentLostS() > 0.0);
    while (!r.Finished() && !r.KeptTaskPastTime() && r.Time() < 9000.0) r.Step(0.1);
    SC_EXPECT(r.KeptTaskPastTime());
    const double attack_s = r.Time();
    r.HearArmAttackReport("21", "045");
    while (!r.Finished() && r.IntentRelocations() == 0 && r.Time() < attack_s + 400.0) r.Step(0.1);
    for (int i = 0; i < 10 * 30; ++i) r.Step(0.1);
    std::printf("    ready %.0f s, cut off %.0f s, the task kept past its time, the ARM report at %.0f s: %d change(s) of position\n", r.TaskReadyS(),
                r.RegimentLostS(), attack_s, r.IntentRelocations());
    SC_EXPECT(r.IntentRelocations() == 1);
    const Battery* b = r.GetBattery();
    SC_EXPECT(b != nullptr && b->Own() != nullptr);
    if (b == nullptr || b->Own() == nullptr) return;
    SC_EXPECT(std::hypot(b->Own()->goal.x - res.x, b->Own()->goal.y - res.y) < 50.0);  // the post to the reserve position
}

SC_TEST("battery mission (21.6): a new task for a battery out of contact is held at the regiment, and given on contact back in place of confirming the old") {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!def.has_task || !def.nav) return;
    def.time_limit_s = 20000.0;
    def.end_when_targets_gone = false;
    ScenarioRunner r(std::move(def), std::move(console));
    while (!r.Finished() && r.Time() < 6600.0 && r.TaskReadyS() < 0.0) r.Step(0.05);
    SC_EXPECT(r.TaskReadyS() > 0.0);
    SC_EXPECT(r.SetRegimentOffAir(true, "test: the regiment's posts struck"));
    while (!r.Finished() && r.RegimentLostS() < 0.0 && r.Time() < 9000.0) r.Step(0.1);
    SC_EXPECT(r.RegimentLostS() > 0.0);
    // The regiment's new task: the same cover from the order's reserve position.
    campaign::BatteryTask t = r.Task();
    const std::string old_id = t.id;
    SC_EXPECT(!t.reserve.empty());
    if (t.reserve.empty()) return;
    std::swap(t.main, t.reserve.front());
    t.id = old_id + "_from_reserve";
    std::string why;
    SC_EXPECT(r.GiveTask(t, "radio", &why));
    SC_EXPECT(r.TaskHeldAtRegiment() && r.Task().id == old_id);  // not on the air: the battery does not hear it
    const double back_s = r.Time() + 120.0;
    while (!r.Finished() && r.Time() < back_s) r.Step(0.1);
    SC_EXPECT(r.SetRegimentOffAir(false, "test: the regiment's post back"));
    while (!r.Finished() && r.Task().id == old_id && r.Time() < back_s + 1800.0) r.Step(0.1);
    while (!r.Finished() && r.TaskReceivedS() < back_s && r.Time() < back_s + 3600.0) r.Step(0.1);
    double changed_s = -1.0;
    bool stands = false;
    for (const auto& m : r.RadioLog()) {
        if (m.time_s < back_s) continue;
        if (changed_s < 0.0 && m.text.find("Your task is changed") != std::string::npos) changed_s = m.time_s;
        stands = stands || m.text.find("Your task stands") != std::string::npos;
    }
    const bool changed = changed_s >= 0.0 && changed_s <= r.TaskReceivedS();  // said before the new task
    std::printf("    cut off %.0f s, the task held, contact back %.0f s, the new task %s received %.0f s\n", r.RegimentLostS() < 0.0 ? 0.0 : r.RegimentLostS(),
                back_s, r.Task().id.c_str(), r.TaskReceivedS());
    SC_EXPECT(r.Task().id == t.id && !r.TaskHeldAtRegiment() && r.TasksReplaced() == 1);
    SC_EXPECT(changed && !stands);
    SC_EXPECT(r.TaskReceivedS() > back_s);
}

SC_TEST("battery mission (21.6): the battery commander killed in the session: his post vacant in the chain, the deputy acting, the regiment's reserve officer named to replace him") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    md.tasking = "campaign/tasking.json";
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(s.SetUpChain(kData, &e));
    const command::InfoNet* net = s.Net();
    SC_EXPECT(net != nullptr);
    if (net == nullptr) return;
    ScenarioRunner& r = s.Runner();
    for (int i = 0; i < 5 * 300; ++i) s.Step(0.2);
    SC_EXPECT(r.CommanderFalls("wounded"));
    for (int i = 0; i < 5 * 120; ++i) s.Step(0.2);
    const command::ChainData& d = net->Data();
    const int bty = d.PositionIndex("bty21_commander");
    const double h = net->Now();
    bool named = false;
    for (const std::string& n : s.Notes()) named = named || n.find("to replace him, " + d.officer_reserve[0].rank + " " + d.officer_reserve[0].name) != std::string::npos;
    std::printf("    the chain at the fall: vacant %d, acting %s\n", net->VacantAt(bty, r.CommanderFellS() / 3600.0 + 1e9) ? 1 : 0,
                net->ActingFor(bty, 1e9) >= 0 ? d.positions[static_cast<std::size_t>(net->ActingFor(bty, 1e9))].id.c_str() : "-");
    (void)h;
    SC_EXPECT(net->ActingFor(bty, 1e9) == d.PositionIndex("veh21_1_commander"));
    SC_EXPECT(named && r.DeputyInCommand() == "21");
}

SC_TEST("battery mission (21.3): columns by night: the march held for the dark when the ready-by leaves the time, by day when not") {
    campaign::PlanSequence seq;
    std::string error;
    SC_EXPECT(campaign::LoadPlanSequence(kData, "campaign/battery_plan.json", seq, &error));
    seq.occupy_s = 600.0;  // test figures, not the data's
    seq.reserve_s = 0.0;
    BatteryTactics tactics;
    campaign::BatteryTask t = BridgesTask();
    // As the 14.3 test: the combat order at 2040 s, a 20 min march, ready by 5400 s. Dark from 2400 s: held to it.
    campaign::PlanInputs in = Inputs(1200.0);
    in.night_marches = true;
    in.dark = [](double s) { return s >= 2400.0; };
    campaign::BatteryPlan p = campaign::PlanBatteryTask(t, seq, tactics, in);
    std::printf("%s\n", campaign::PlanText(p, Clock19).c_str());
    SC_EXPECT(p.planned && p.InTime());
    SC_EXPECT_NEAR(p.order_s, 2040.0, 1e-9);
    SC_EXPECT_NEAR(p.march_at_s, 2400.0, 1e-9);
    SC_EXPECT_NEAR(p.arrive_s, 3600.0, 1e-9);
    SC_EXPECT_NEAR(p.ready_s, 4200.0, 1e-9);
    SC_EXPECT(p.march_note.find("held for the dark") != std::string::npos);
    SC_EXPECT(campaign::PlanText(p, Clock19).find("(held for the dark: columns by night)") != std::string::npos);
    // Dark only from 4000 s: marching then (4020 s) the battery would be ready at 5820 s, past the order's 5400: by day.
    in.dark = [](double s) { return s >= 4000.0; };
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 2040.0, 1e-9);
    SC_EXPECT(p.InTime() && p.march_note.find("by day") != std::string::npos);
    // Dark already at the order, or the doctrine silent: as ordered, no note.
    in.dark = [](double) { return true; };
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 2040.0, 1e-9);
    SC_EXPECT(p.march_note.empty());
    in.night_marches = false;
    in.dark = [](double s) { return s >= 2400.0; };
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 2040.0, 1e-9);
    SC_EXPECT(p.march_note.empty());
    // 21.2: with no columns by night, the quietest part of the day by the regiment's estimate holds the march the same way.
    in.quiet = [](double s) { return s >= 3000.0; };
    in.quiet_why = "the day: the quietest by the regiment's estimate";
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 3000.0, 1e-9);
    SC_EXPECT(p.march_note == "held for the day: the quietest by the regiment's estimate");
    in.quiet = [](double s) { return s >= 5000.0; };  // too late for the ready-by: now
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 2040.0, 1e-9);
    SC_EXPECT(p.march_note.find("now: the ready-by leaves no time") == 0);
    in.night_marches = true;  // the doctrine's dark comes first
    p = campaign::PlanBatteryTask(t, seq, tactics, in);
    SC_EXPECT_NEAR(p.march_at_s, 2400.0, 1e-9);
}

SC_TEST("battery mission (21.3): our doctrine by adversary: the column searches in its turns against the rebels, only when warned against NATO") {
    campaign::Doctrine doc;
    std::string e;
    SC_EXPECT(campaign::LoadDoctrine(kData, "campaign/doctrine.json", doc, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(doc.profiles.size() == 4);
    const campaign::DoctrineProfile* rebels = doc.Find("rebels");
    const campaign::DoctrineProfile* nato = doc.Find("nato");
    SC_EXPECT(rebels != nullptr && rebels->march_search == Battery::MarchSearch::Turns && !rebels->reason.empty());
    SC_EXPECT(nato != nullptr && nato->march_search == Battery::MarchSearch::Warned);
    SC_EXPECT(nato != nullptr && nato->night_marches && rebels != nullptr && !rebels->night_marches);
    SC_EXPECT(doc.Find("warsaw_pact") != nullptr && doc.Find("warsaw_pact")->march_search == Battery::MarchSearch::Warned);
    // A search the doctrine does not know is refused, with its path.
    json::Value root;
    SC_EXPECT(json::Parse(R"({"doctrine_id": "x", "source": "sam3d estimate", "confidence": "estimate",
                              "profiles": {"nato": {"march_search": "always", "source": "sam3d estimate", "confidence": "estimate"}}})",
                          root, &e));
    campaign::Doctrine bad;
    campaign::detail::DoctrineLoader loader;
    SC_EXPECT(!loader.Load(root, bad) && loader.Message().find("profiles.nato.march_search") != std::string::npos);
}

SC_TEST("battery mission (21.6): a fighting neighbour struck to two launchers fights with two; repaired, its third is set up again with the missiles the war gives it") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    ScenarioRunner& r = s.Runner();
    ScenarioNeighbour nb;
    nb.id = "bty22";
    nb.name = "the 22nd battery";
    nb.system = "osa";
    nb.position = r.UnitPosition() + Vec3{3000.0, 2000.0, 0.0};
    nb.radius_m = 10000.0;
    nb.fights = true;
    nb.launchers = 4;
    nb.missiles = 20;
    SC_EXPECT(r.AddFightingNeighbour(nb));
    for (int i = 0; i < 50; ++i) s.Step(0.2);
    SC_EXPECT(r.NeighbourFire() != nullptr && r.NeighbourMissiles("bty22") == 20 && r.NeighbourLaunchers().size() == 4);
    if (r.NeighbourFire() == nullptr) return;
    const auto deployed = [&r]() {
        int n = 0;
        for (const BatteryFire::Shooter& sh : r.NeighbourFire()->Shooters()) n += sh.callsign.compare(0, 6, "bty22/") == 0 && sh.deployed ? 1 : 0;
        return n;
    };
    SC_EXPECT(r.SetNeighbourStrength("bty22", 2, -1, "struck"));
    SC_EXPECT(deployed() == 2 && r.NeighbourLaunchers().size() == 2 && r.NeighbourMissiles("bty22") == 10);  // five each kept
    // The regiment has it from the neighbour's own report on its net, a while after: until then its four.
    SC_EXPECT(r.ReportedNeighbourLaunchers("bty22") == 4 && r.LastNeighbourReportS() < 0.0);
    const double struck_s = r.Time();
    while (r.Time() < struck_s + 301.0) s.Step(0.2);
    SC_EXPECT(r.ReportedNeighbourLaunchers("bty22") == 2 && r.LastNeighbourReportS() >= struck_s + 299.0);
    SC_EXPECT(r.SetNeighbourStrength("bty22", 3, 18, "repaired"));
    SC_EXPECT(deployed() == 3 && r.NeighbourLaunchers().size() == 3 && r.NeighbourMissiles("bty22") == 18);
    SC_EXPECT(r.SetNeighbourStrength("bty22", 0, -1, "struck"));
    SC_EXPECT(deployed() == 0 && r.NeighbourLaunchers().empty() && r.NeighbourFights("bty22"));  // its chances stay the runner's
    bool said = false;
    for (const DebriefEntry& d : r.Log().Entries()) said = said || d.detail.find("the 22nd battery: 0 launchers fit, 3 before (struck)") != std::string::npos;
    SC_EXPECT(said);
    SC_EXPECT(!r.SetNeighbourStrength("bty23", 2, -1, "struck"));
}

SC_TEST("battery mission (21.6): bombs put two launchers out of action; on the battery's report the regiment merges a weak neighbour into it, and its launchers drive over and join") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    md.tasking = "campaign/tasking.json";
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    ScenarioRunner& r = s.Runner();
    if (!r.Def().has_task || !r.Def().nav) return;
    ScenarioNeighbour nb;
    nb.id = "bty22";
    nb.name = "the 22nd battery";
    nb.system = "osa";
    nb.position = r.UnitPosition() + Vec3{3000.0, 2000.0, 0.0};
    nb.radius_m = 10000.0;
    nb.fights = true;
    nb.launchers = 2;
    nb.missiles = 9;
    SC_EXPECT(r.AddFightingNeighbour(nb));
    for (int i = 0; i < 5 * 60; ++i) s.Step(0.2);
    SC_EXPECT(r.StrikeBatteryVehicle("23", "test", "bombs") && r.StrikeBatteryVehicle("24", "test", "bombs"));
    while (!r.Finished() && r.Merged().empty() && r.Time() < 9000.0) s.Step(0.2);
    SC_EXPECT(r.Merged().size() == 1 && r.ReportedLaunchers() == 2);
    const double merged_s = r.Time();
    const Battery* b = r.GetBattery();
    SC_EXPECT(b != nullptr && b->Find("25") != nullptr && b->Find("26") != nullptr);
    if (b == nullptr || b->Find("25") == nullptr) return;
    while (!r.Finished() && (b->Find("25")->away || b->Find("25")->absent) && r.Time() < merged_s + 3.0 * 3600.0) s.Step(0.2);
    bool told = false, arrived = false;
    for (const auto& m : r.RadioLog()) told = told || m.text.find("влить в вашу батарею") != std::string::npos;
    for (const DebriefEntry& d : r.Log().Entries()) arrived = arrived || (d.who == "25" && d.detail == "back with the battery");
    bool withdrawn = true;
    for (const BatteryFire::Shooter& sh : r.NeighbourFire()->Shooters()) {
        if (sh.callsign.compare(0, 6, "bty22/") == 0) withdrawn = withdrawn && !sh.deployed;
    }
    bool noted = false;
    for (const std::string& n : s.Notes()) noted = noted || n.find("merges the 22nd battery") != std::string::npos;
    std::printf("    merged at %.0f s, 25 with the battery at %.0f s: told %d, arrived %d\n", merged_s, r.Time(), told ? 1 : 0, arrived ? 1 : 0);
    SC_EXPECT(told && arrived && withdrawn && noted);
    SC_EXPECT(!b->Find("25")->away && !b->Find("25")->absent);
    // Each merged launcher's commander at a post of his own: the order book keeps each recipient's leg by its post.
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    SC_EXPECT(net != nullptr);
    if (net != nullptr) {
        std::set<std::string> posts;
        for (const command::OrderVehicle& v : net->Vehicles()) {
            SC_EXPECT(!v.post.empty());
            posts.insert(v.post);
        }
        SC_EXPECT(posts.size() == net->Vehicles().size() && posts.count("25_commander") == 1 && posts.count("26_commander") == 1);
        for (const command::BatteryOrderRecord& o : net->Book().Orders()) {
            std::set<std::string> legs;
            for (const command::OrderLeg& l : o.to) legs.insert(l.post);
            SC_EXPECT(legs.size() == o.to.size());
        }
    }

    // Saved and resumed (battery_state.hpp): the struck launchers stay out of action, the merged ones are the battery's,
    // the neighbour has none left to merge, and the battery's set-up is that of the launchers that can set up.
    const campaign::BatteryState st = s.BatteryNow();
    bool all_up = true;
    for (const Battery::Vehicle& v : b->Vehicles()) {
        if (!v.def.own && v.def.kind == BatteryVehicleKind::Launcher && !v.destroyed) all_up = all_up && v.deployed;
    }
    SC_EXPECT(st.deployed == all_up);
    SC_EXPECT(st.merged.size() == 1 && st.merged.front() == "bty22");
    campaign::CampaignSave cs;
    cs.adversary = "rebels";
    cs.mission = "scenarios/pu12m_mission_cover.json";
    cs.battery = st;
    cs.air_war = R"JSON({ "test": true })JSON";  // a save has its war; this one's battery is what is read back here
    campaign::CampaignSave loaded;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(cs), loaded, &e));
    int struck = 0, merged = 0;
    for (const campaign::SavedVehicle& sv : loaded.battery.vehicles) {
        struck += sv.destroyed ? 1 : 0;
        merged += sv.merged_from == "bty22" ? 1 : 0;
    }
    SC_EXPECT(struck == 2 && merged == 2 && loaded.battery.merged == st.merged && loaded.battery.deployed == st.deployed);
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    def.neighbours.push_back(nb);  // the neighbour as the resumed war has it
    campaign::ApplyBatteryState(def, loaded.battery);
    for (const ScenarioNeighbour& n : def.neighbours) {
        if (n.id == "bty22") SC_EXPECT(n.launchers == 0);
    }
    ScenarioRunner r2(std::move(def), std::move(console));
    for (int i = 0; i < 100; ++i) r2.Step(0.1);
    const Battery* b2 = r2.GetBattery();
    SC_EXPECT(b2 != nullptr);
    if (b2 == nullptr) return;
    for (const char* id : {"23", "24"}) {
        const Battery::Vehicle* v = b2->Find(id);
        SC_EXPECT(v != nullptr && v->destroyed && v->broken && !v->deployed);
        bool marked = false;
        for (const LauncherStatus& row : r2.StatusBoards()) marked = marked || (row.callsign == id && row.out_of_action);
        SC_EXPECT(marked);
    }
    for (const char* id : {"25", "26"}) {
        const Battery::Vehicle* v = b2->Find(id);
        SC_EXPECT(v != nullptr && !v->destroyed && v->def.merged_from == "bty22" && v->deployed == loaded.battery.deployed);
        bool at_post = false;
        if (const command::BatteryOrderNet* n2 = r2.GetBatteryOrders()) {
            for (const command::OrderVehicle& c : n2->Vehicles()) at_post = at_post || (c.vehicle == id && c.post == std::string(id) + "_commander");
        }
        SC_EXPECT(at_post);
    }
    SC_EXPECT(!r2.MergeNeighbour("bty22", "again"));
}


SC_TEST("battery mission (14.3): a player battery commander's march leaves: «Свернуть!» given once, the post stows and the column moves off") {
    // The owner's campaign played headless at the battery commander's seat (11 Dec 2026): after «К маршу!» the helper
    // showed «Пункт управления свернуть!» again every second, each one began the stowing afresh, and the column stood
    // forming for ten hours.
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &error));
    if (!def.has_task) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.TakeSeat("battery_commander", "Player");
    r.SetHelper(true);
    HelpFollower f("battery_commander", 1.0);  // he does what the helper shows, a move a second, as with N
    std::map<std::string, int> given;
    double march_s = -1.0, off_s = -1.0;
    while (r.Time() < 3.0 * 3600.0 && !r.Finished() && off_s < 0.0) {
        r.Step(0.05);
        if (const HelpStep* m = f.Update(r)) {
            if (!m->callout.empty()) ++given[m->callout];
            if (m->callout == "order_battery_march" && march_s < 0.0) march_s = r.Time();
        }
        if (march_s > 0.0 && r.GetBattery()->CurrentMode() == Battery::Mode::Marching) off_s = r.Time();
    }
    std::printf("    the march at %.0f s, the column off at %.0f s; «Свернуть!» given %d time(s); %d moves\n", march_s, off_s, given["order_stow"],
                f.Moves());
    if (off_s < 0.0) {
        for (const SeatDuty& d : r.AllOwedDuties()) std::printf("      owed by %s: %s (%s)\n", d.seat.c_str(), d.id.c_str(), d.rule.c_str());
    }
    SC_EXPECT(march_s > 0.0 && given["order_battery_march"] == 1);
    SC_EXPECT(given["order_stow"] == 1);
    SC_EXPECT(off_s > 0.0 && off_s - march_s < 1800.0);
}
