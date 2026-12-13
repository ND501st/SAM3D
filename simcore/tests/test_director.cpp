// The director (roadmap 15.4, first form): simcore/campaign/director.hpp.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/campaign/director.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

}  // namespace

SC_TEST("director (15.4): the quiet stretches between wakes, by hand") {
    // Wakes at 100, 400 and 1000 s of a 4600 s session: stretches of 100, 300, 600 and 3600 s.
    const campaign::QuietStretches q = campaign::MeasureQuiet({400.0, 100.0, 1000.0}, 4600.0, 600.0);
    SC_EXPECT_NEAR(q.longest_s, 3600.0, 1e-9);
    SC_EXPECT_NEAR(q.share, (600.0 + 3600.0) / 4600.0, 1e-12);
    const campaign::QuietStretches none = campaign::MeasureQuiet({}, 3000.0, 600.0);
    SC_EXPECT_NEAR(none.longest_s, 3000.0, 1e-9);
    SC_EXPECT_NEAR(none.share, 1.0, 1e-12);
    SC_EXPECT_NEAR(campaign::MeasureQuiet({10.0}, 0.0, 1.0).share, 0.0, 1e-12);
}

SC_TEST("director (15.4): at the post the battery commander is woken by what reaches his seat: the words he hears, the marks on the board") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_battery.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    campaign::Director d(r.Cmdr());
    while (r.Time() < 600.0 && !r.Finished()) {
        r.Step(0.1);
        d.Step(r);
    }
    for (std::size_t i = 0; i < d.Wakes().size() && i < 6; ++i) {
        std::printf("    %.1f s %s: %s\n", d.Wakes()[i].t_s, d.Wakes()[i].why.c_str(), d.Wakes()[i].detail.c_str());
    }
    std::printf("    %s", d.Text(r.Time()).c_str());
    SC_EXPECT(d.Count("board") > 0);
    SC_EXPECT(d.Count("heard") > 0);
    // Every word that woke him reached his seat and is no crew callout and not his own: after the oldest message the
    // runner still keeps, exactly those.
    const double kept_from_s = r.RadioLog().front().time_s;
    const std::string own = r.SpeakerOf(r.Cmdr());
    int heard = 0, woke = 0, own_words = 0;
    for (const ScenarioRunner::RadioMessage& m : r.RadioLog()) {
        if (m.time_s <= kept_from_s || m.callout || !m.HeardAt(r.Cmdr())) continue;
        if (m.from == own) {
            ++own_words;
        } else {
            ++heard;
        }
    }
    for (const campaign::Wake& w : d.Wakes()) woke += w.why == "heard" && w.t_s > kept_from_s ? 1 : 0;
    std::printf("    %d words heard at his seat woke him, %d of his own did not (%s)\n", heard, own_words, own.c_str());
    SC_EXPECT(woke == heard);
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "heard") SC_EXPECT(w.detail.find(": " + own + ": ") == std::string::npos);
    }
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "board") SC_EXPECT(w.detail.find("mark ") == 0);
    }
}

SC_TEST("director (15.4): in the Osa the operator is woken by the target when the senior operator tells him of it") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_crew_practice.json", kData, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    campaign::Director d("operator");
    double told_s = -1.0;
    while (!r.Finished() && r.Time() < 460.0 && told_s < 0.0) {
        r.Step(0.1);
        d.Step(r);
        const CrewPicture* p = r.PictureOf("operator");
        if (p != nullptr && p->Find("t1") != nullptr) told_s = r.Time();
    }
    const campaign::Wake* contact = nullptr;
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "contact" && contact == nullptr) contact = &w;
    }
    std::printf("    told at %.1f s; woken: %s\n", told_s, contact != nullptr ? contact->detail.c_str() : "never");
    SC_EXPECT(told_s > 0.0);
    SC_EXPECT(contact != nullptr && contact->t_s == told_s && contact->detail.find("told by Senior operator") != std::string::npos);
    SC_EXPECT(d.Count("contact") == 1);
}

SC_TEST("director (15.4): the enemy's package enters the session unseen; the battery commander wakes when its first mark is on his board, not before") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    md.faction = "warsaw_pact";
    md.seed = 1;
    md.day = 1;
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    if (s.Campaign() == nullptr) return;
    campaign::Director d(s.Runner().Cmdr());
    while (!s.Runner().Finished()) {
        s.Step(0.1);
        d.Step(s.Runner());
    }
    const ScenarioRunner& r = s.Runner();
    std::printf("    %s", d.Text(r.Time()).c_str());
    SC_EXPECT(!s.Packages()->PlayedPackages().empty());
    if (s.Packages()->PlayedPackages().empty()) return;
    const double in_s = s.Packages()->PlayedPackages().front().in_s;
    double first_board_s = -1.0, first_contact_s = -1.0;
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "board" && first_board_s < 0.0) first_board_s = w.t_s;
        if (w.why == "contact" && first_contact_s < 0.0) first_contact_s = w.t_s;
    }
    std::printf("    the package in at %.0f s; the first mark woke him at %.0f s, the first contact at %.0f s\n", in_s, first_board_s,
                first_contact_s);
    SC_EXPECT(first_board_s > in_s);  // its aircraft were in the session before anyone at the post saw them
    // Between the order's words and the package the session was quiet enough to compress for a while.
    SC_EXPECT(d.Quiet(r.Time(), campaign::Director::kCompressS).longest_s >= campaign::Director::kCompressS);
    // The runner kept only its last messages: the director still heard the newest of them.
    std::printf("    %zu messages logged, %zu kept\n", r.RadioTotal(), r.RadioLog().size());
    SC_EXPECT(r.RadioTotal() > r.RadioLog().size());
    int kept_heard = 0, woke_since = 0;
    for (const ScenarioRunner::RadioMessage& m : r.RadioLog()) {  // his own words wake nobody
        kept_heard += !m.callout && m.HeardAt(r.Cmdr()) && m.from != r.SpeakerOf(r.Cmdr()) ? 1 : 0;
    }
    for (const campaign::Wake& w : d.Wakes()) woke_since += w.why == "heard" && w.t_s >= r.RadioLog().front().time_s ? 1 : 0;
    SC_EXPECT(kept_heard > 0);
    SC_EXPECT(woke_since >= kept_heard);
}

SC_TEST("director (O1): it follows the player to the seat he takes; what that seat already knew wakes nobody") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_crew_practice.json", kData, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    campaign::Director d("commander");
    d.FollowPlayer("Player");
    // The NPC crew works the target up; the operator is told of it.
    double told_s = -1.0;
    while (!r.Finished() && r.Time() < 460.0 && told_s < 0.0) {
        r.Step(0.1);
        d.Step(r);
        const CrewPicture* p = r.PictureOf("operator");
        if (p != nullptr && p->Find("t1") != nullptr) told_s = r.Time();
    }
    SC_EXPECT(told_s > 0.0 && d.Seat() == "commander" && d.SeatChanges() == 0);
    // He sits down at the operator's: followed there, and the target the operator already has wakes nobody.
    int operator_contacts = 0;
    for (const campaign::Wake& w : d.Wakes()) operator_contacts += w.why == "contact" ? 1 : 0;
    SC_EXPECT(r.TakeSeat("operator", "Player"));
    r.Step(0.1);
    const std::vector<campaign::Wake> now = d.Step(r);
    SC_EXPECT(d.Seat() == "operator" && d.SeatChanges() == 1);
    for (const campaign::Wake& w : now) SC_EXPECT(w.why != "contact");
    SC_EXPECT(d.Count("contact") == operator_contacts);
    // He leaves the seat: still woken there.
    r.LeaveSeat("operator");
    r.Step(0.1);
    d.Step(r);
    SC_EXPECT(d.Seat() == "operator" && d.SeatChanges() == 1);
    // At the commander's again: followed back.
    SC_EXPECT(r.TakeSeat("commander", "Player"));
    r.Step(0.1);
    d.Step(r);
    SC_EXPECT(d.Seat() == "commander" && d.SeatChanges() == 2);
    // Not followed: the seat it was made for, whoever sits where.
    campaign::Director fixed("operator");
    fixed.Step(r);
    SC_EXPECT(fixed.Seat() == "operator" && fixed.SeatChanges() == 0);
}

SC_TEST("director: the vehicle's power cut at the fuel's reserve wakes the seat, once; the crew's words about the fuel do not") {
    // The owner's campaign (11 Dec 2026): the senior operator waited on through «прошу заправщик» and the power cut at 99 l,
    // the scopes dark for two hours of the march, and nothing woke him.
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_arm_drill.json", kData, def, console));
    def.fuel_fraction = 0.335;  // a litre and a half above the reserve: the turbine burns it in about a minute
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.Fuel() != nullptr);
    if (r.Fuel() == nullptr) return;
    campaign::Director d("senior_operator");
    double cut_s = -1.0;
    while (!r.Finished() && r.Time() < 300.0) {
        r.Step(0.1);
        d.Step(r);
        if (cut_s < 0.0 && r.Fuel()->PowerCut()) cut_s = r.Time();
    }
    const campaign::Wake* power = nullptr;
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "power" && power == nullptr) power = &w;
    }
    std::printf("    the power cut at %.1f s; woken: %s\n", cut_s, power != nullptr ? power->detail.c_str() : "never");
    SC_EXPECT(cut_s > 0.0);
    SC_EXPECT(power != nullptr && std::fabs(power->t_s - cut_s) < 0.11);
    SC_EXPECT(d.Count("power") == 1);
}

SC_TEST("director: a player's seat is woken when it comes to owe a duty, once: the battery commander at his plan's preliminary order") {
    // The owner's campaign played headless at the post's seats (11 Dec 2026): a battery commander waiting was not woken at
    // his own plan's times, and the march went an hour and a half late.
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    if (!def.has_task) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.TakeSeat("battery_commander", "Player");
    campaign::Director d("battery_commander");
    d.FollowPlayer("Player");
    double owed_s = -1.0;
    while (r.Time() < 3600.0 && !r.Finished() && owed_s < 0.0) {
        r.Step(0.05);
        d.Step(r);
        for (const SeatDuty& x : r.OwedDuties("battery_commander")) {
            if (x.id == "order_battery_preliminary") owed_s = r.Time();
        }
    }
    for (int i = 0; i < 20 * 30; ++i) {  // half a minute more of it owed: no second wake
        r.Step(0.05);
        d.Step(r);
    }
    int woken = 0;
    double woken_s = -1.0;
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why != "duty" || w.detail.find("preliminary order") == std::string::npos) continue;
        ++woken;
        if (woken_s < 0.0) woken_s = w.t_s;
    }
    std::printf("    the preliminary order owed at %.1f s; woken for it %d time(s), at %.1f s\n", owed_s, woken, woken_s);
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why == "duty") std::printf("      duty at %.1f s: %s\n", w.t_s, w.detail.c_str());
    }
    SC_EXPECT(owed_s > 0.0);
    SC_EXPECT(woken == 1 && std::fabs(woken_s - owed_s) < 0.06);
    // Nobody in the seat: the NPC gives it, and nothing is owed or woken for.
    ScenarioDef def2;
    ConsoleData console2;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def2, console2, &e));
    ScenarioRunner npc(std::move(def2), std::move(console2));
    campaign::Director d2("battery_commander");
    while (npc.Time() < owed_s + 30.0 && !npc.Finished()) {
        npc.Step(0.05);
        d2.Step(npc);
    }
    SC_EXPECT(d2.Count("duty") == 0);
}

SC_TEST("director: a player's seat is woken when an order's drill is handed to it: the post's radio operator at «Свернуть!»") {
    // The same campaign at the radio operator's seat (11 Dec 2026): he waited through the battery commander's «Пункт
    // управления свернуть!» (a crew callout, so no "heard" wake), his mast stayed up and the column stood three hours.
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    if (!def.has_task) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.TakeSeat("radio_operator", "Player");
    campaign::Director d("radio_operator");
    d.FollowPlayer("Player");
    double handed_s = -1.0;
    while (r.Time() < 3600.0 && !r.Finished() && handed_s < 0.0) {
        r.Step(0.05);
        d.Step(r);
        const ProcedureTracker* t = r.SeatTracker("radio_operator");
        if (t != nullptr && t->GetProcedure().id == "stow_mast" && !t->IsComplete()) handed_s = r.Time();
    }
    for (int i = 0; i < 20 * 30; ++i) {  // half a minute more with it open: no second wake
        r.Step(0.05);
        d.Step(r);
    }
    int woken = 0;
    double woken_s = -1.0;
    for (const campaign::Wake& w : d.Wakes()) {
        if (w.why != "drill" || w.detail.find("mast down") == std::string::npos || w.detail.find("next step ready") != std::string::npos) continue;
        ++woken;
        if (woken_s < 0.0) woken_s = w.t_s;
    }
    std::printf("    the mast's stowing handed to him at %.1f s; woken for it %d time(s), at %.1f s\n", handed_s, woken, woken_s);
    SC_EXPECT(handed_s > 0.0);
    SC_EXPECT(woken == 1 && std::fabs(woken_s - handed_s) < 0.06);
}

SC_TEST("director: a player waiting on his drill is woken when its next step comes within reach: the post's driver at the AB-1's start") {
    // The same campaign at the post's driver's seat (11 Dec 2026): at «К бою!» he set the AB-1 down, its start waited on
    // the set placed, he waited, and nothing woke him for three and a half hours; the post never went on its own power.
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    if (!def.has_task) return;
    ScenarioRunner r(std::move(def), std::move(console));
    r.TakeSeat("driver", "Player");
    campaign::Director d("driver");
    d.FollowPlayer("Player");
    const auto drill = [&r]() {
        const ProcedureTracker* t = r.SeatTracker("driver");
        return t != nullptr && !t->IsComplete() ? t->GetProcedure().id : std::string();
    };
    // He stows the AB-1 for the march as he is told (no step of it waits), then waits for «К бою!»'s drill.
    while (r.Time() < 4.0 * 3600.0 && !r.Finished() && drill() != "deploy_power") {
        r.Step(0.05);
        d.Step(r);
        const ProcedureTracker* t = r.SeatTracker("driver");
        if (t != nullptr && !t->IsComplete() && t->GetProcedure().id != "deploy_power") {
            const ProcedureStep& st = t->GetProcedure().steps[t->NextIndex()];
            r.SeatSet("driver", st.control_id, st.value);
        }
    }
    SC_EXPECT(drill() == "deploy_power");
    // Its first step at once (the set down), then he waits.
    while (r.SeatTracker("driver")->NextIndex() == 0 && r.Time() < 5.0 * 3600.0) {
        const ProcedureStep& st = r.SeatTracker("driver")->GetProcedure().steps[0];
        r.SeatSet("driver", st.control_id, st.value);
        r.Step(0.05);
        d.Step(r);
    }
    const std::size_t woken_before = d.Wakes().size();
    double placed_s = -1.0;
    while (r.Time() < 5.0 * 3600.0 && placed_s < 0.0) {
        r.Step(0.05);
        d.Step(r);
        if (r.Console().equipment.IsReady("ab1_placed")) placed_s = r.Time();
    }
    for (int i = 0; i < 20 * 30; ++i) {  // half a minute more: no second wake for it
        r.Step(0.05);
        d.Step(r);
    }
    int woken = 0;
    double woken_s = -1.0;
    for (std::size_t i = woken_before; i < d.Wakes().size(); ++i) {
        const campaign::Wake& w = d.Wakes()[i];
        if (w.why != "drill" || w.detail.find("the next step ready") == std::string::npos) continue;
        ++woken;
        if (woken_s < 0.0) woken_s = w.t_s;
    }
    std::printf("    the AB-1 placed at %.1f s; woken for its start %d time(s), at %.1f s\n", placed_s, woken, woken_s);
    SC_EXPECT(placed_s > 0.0);
    SC_EXPECT(woken == 1 && std::fabs(woken_s - placed_s) < 0.06);
}
