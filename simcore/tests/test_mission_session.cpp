// The battery's mission as one session with the enemy's air war beside it (roadmap 15.2, first form):
// simcore/campaign/mission_session.hpp.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "simcore/air_war.hpp"
#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

}  // namespace

SC_TEST("mission session (15.2): a battery mission without a war is the scenario alone") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    SC_EXPECT(s.Campaign() == nullptr && s.Packages() == nullptr && s.Runner().HasTask());
    // A war needs the scenario's clock to put its day on.
    md.scenario = kData + "/scenarios/osa_practice.json";
    md.faction = "nato";
    SC_EXPECT(!s.Start(md, kData, &e) && e.find("clock_start") != std::string::npos);
}

SC_TEST("mission session (21.6): the regiment's other Osa batteries near ours fight in the session with the launchers the war leaves them") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    md.faction = "warsaw_pact";
    md.seed = 1;
    md.day = 3;
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    const airwar::AirCampaign* c = s.Campaign();
    SC_EXPECT(c != nullptr);
    if (c == nullptr) return;
    const ScenarioRunner& r = s.Runner();
    const campaign::MissionSession::OurNeighbour* n22 = nullptr;
    for (const campaign::MissionSession::OurNeighbour& n : s.OurNeighbours()) n22 = n.object == "osa_22" ? &n : n22;
    if (n22 == nullptr) {  // where the war has the regiment's Osa batteries, ours among them
        const airwar::TheatreDef& th = c->Data().theatre;
        for (std::size_t i = 0; i < th.objects.size(); ++i) {
            if (!th.objects[i].defence.present || th.objects[i].defence.system != "osa") continue;
            const airwar::ObjectState& st = c->Truth()[i];
            std::printf("    %s: at %.0f, %.0f in the theatre, march %d, function %.2f%s\n", th.objects[i].id.c_str(), st.pos.x, st.pos.y, st.march,
                        st.function, static_cast<int>(i) == c->PlayerIndex() ? " (ours)" : "");
        }
        for (const ScenarioNeighbour& x : r.Neighbours()) std::printf("    the runner's neighbour %s, fights %d\n", x.id.c_str(), x.fights ? 1 : 0);
        std::printf("    %d neighbours joined\n", static_cast<int>(s.OurNeighbours().size()));
    }
    SC_EXPECT(n22 != nullptr);
    if (n22 == nullptr) return;
    const airwar::ObjectState& st = c->Truth()[n22->index];
    const int fit = st.march != 0 ? 0 : std::max(0, std::min(4, static_cast<int>(std::lround(4.0 * st.function))));
    const ScenarioNeighbour* nb = nullptr;
    for (const ScenarioNeighbour& x : r.Neighbours()) nb = x.id == "osa_22" ? &x : nb;
    std::printf("    %s on day 3: function %.2f, %d launchers fit, %d missiles in the war's stocks\n", n22->name.c_str(), st.function, fit, st.missiles);
    SC_EXPECT(nb != nullptr && nb->fights && nb->launchers == fit && n22->launchers == fit);
    SC_EXPECT(r.NeighbourFights("osa_22"));  // the mission bridge leaves its chances to the runner's battery fire model
    // 21.3: our doctrine against the Pact, with the battery commander's march orders: the column searches only when warned.
    SC_EXPECT(s.OurDoctrine() != nullptr && s.OurDoctrine()->march_search == Battery::MarchSearch::Warned);
    SC_EXPECT(r.GetBattery() != nullptr && r.GetBattery()->GetMarchSearch() == Battery::MarchSearch::Warned);
    SC_EXPECT(r.NightMarches());
    for (const campaign::MissionSession::OurNeighbour& n : s.OurNeighbours()) SC_EXPECT(n.object != c->Data().theatre.objects[static_cast<std::size_t>(c->PlayerIndex())].id);
    // 13.1: what our analysts read of the Pact's aim by day 3 is told the battery on the regiment's net.
    SC_EXPECT(c->ToldAim() != nullptr && s.AimTold() == c->ToldAim()->estimate);
    bool said = false;
    ScenarioRunner& run = s.Runner();
    while (!run.Finished() && run.Time() < 180.0) s.Step(0.5);
    for (const ScenarioRunner::RadioMessage& m : run.RadioLog()) said = said || m.text.find("by our analysts the enemy is") != std::string::npos;
    SC_EXPECT(said);
}

SC_TEST("mission session (15.2): the bridges mission with the Pact's air war on its clock: a package comes in on the march, the arrival is the campaign's") {
    campaign::MissionSessionDef md;
    md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    md.faction = "warsaw_pact";
    // Seed 1: with the routes as flown (B2) seed 1's package came by a way the regiment's late squares still found every
    // time, so the «цели не наблюдаю» below was never said, and seed 2's raid said it; with S7's routes, weather and
    // learning seed 2's raid is found every time and seed 1's says it again.
    md.seed = 1;
    md.day = 1;
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(md, kData, &e));
    if (s.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    const airwar::AirCampaign& c = *s.Campaign();
    // 19:00 on the war's first day, the theatre's day starting at its start hour.
    SC_EXPECT_NEAR(s.CampaignHourAtStart(), 19.0 - c.Data().theatre.start_hour, 1e-9);
    SC_EXPECT(c.Now() <= s.CampaignHourAtStart() + 1e-9 && !c.HasPlayerMission());
    // The campaign's battery stands where the session's launchers do.
    const Vec3 at_start = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
    Vec3 launchers;
    int n = 0;
    for (const Battery::Vehicle& v : s.Runner().GetBattery()->Vehicles()) {
        if (v.def.kind != BatteryVehicleKind::Launcher) continue;
        launchers += v.position;
        ++n;
    }
    launchers = launchers / static_cast<double>(n);
    SC_EXPECT(std::hypot(at_start.x - launchers.x, at_start.y - launchers.y) < 50.0);  // the same origin as the theatre's
    ScenarioRunner& r = s.Runner();
    // The regiment's air picture comes in squares and late: a launcher may find nothing where it was told to look
    // («цели не наблюдаю»). The commander then gives that mark to nobody again until a fresher one is on his board.
    // A launcher that read a mark back has it, whatever aircraft it found there: he gives it to no second launcher.
    std::map<std::string, int> last_number;  // launcher -> the mark it was last given
    std::map<int, double> nothing_there_s;   // mark -> when a launcher said nothing was there
    struct Given {
        std::string launcher;
        double at_s = 0.0;
    };
    std::map<int, Given> given;  // a single mark -> the launcher it was last given to
    int answered = 0, stale = 0, doubled = 0;
    std::size_t seen = 0;
    while (!r.Finished()) {
        s.Step(0.1);
        const std::vector<DebriefEntry>& log = r.Log().Entries();
        for (; seen < log.size(); ++seen) {
            const DebriefEntry& entry = log[seen];
            if (entry.who == "Battery commander" && entry.detail.find(" by voice") != std::string::npos) {
                const int number = std::atoi(entry.detail.c_str() + entry.detail.find(' ') + 1);
                const auto told = nothing_there_s.find(number);
                if (told != nothing_there_s.end()) {
                    double mark_s = -1.0;
                    for (const BoardMark& m : r.PostBoard()) mark_s = m.number == number ? std::max(mark_s, m.time_s) : mark_s;
                    if (mark_s <= told->second) {
                        ++stale;
                        std::printf("    %.1f s: mark %d to %s again, no newer than the %.1f s «цели не наблюдаю»\n", entry.time_s, number,
                                    entry.what.c_str(), told->second);
                    }
                }
                if (entry.detail.rfind("target ", 0) == 0) {
                    const auto before = given.find(number);
                    if (before != given.end() && before->second.launcher != entry.what && entry.time_s - before->second.at_s < 60.0) {
                        ++doubled;
                        std::printf("    %.1f s: mark %d to %s, %.1f s after %s had it\n", entry.time_s, number, entry.what.c_str(),
                                    entry.time_s - before->second.at_s, before->second.launcher.c_str());
                    }
                    given[number] = {entry.what, entry.time_s};
                }
                last_number[entry.what] = number;
            } else if (entry.who.empty() && entry.detail == "no target where it was designated" && last_number.count(entry.what) != 0) {
                nothing_there_s[last_number[entry.what]] = entry.time_s;
                given.erase(last_number[entry.what]);
                ++answered;
            }
        }
    }
    std::printf("    «цели не наблюдаю» %d times, %d designations\n", answered, r.DesignationsMade());
    SC_EXPECT(answered > 0);
    SC_EXPECT(stale == 0);
    SC_EXPECT(doubled == 0);
    const airwar::LivePackages& live = *s.Packages();
    for (const std::string& note : live.Notes()) std::printf("    %s\n", note.c_str());
    SC_EXPECT(!live.PlayedPackages().empty());
    for (const airwar::LivePackages::Played& p : live.PlayedPackages()) {
        std::printf("    package %d '%s': %zu aircraft, in at %s, back at %s, %d shot down\n", p.package_id, p.name.c_str(), p.aircraft,
                    r.TaskClock(p.in_s).c_str(), p.out_s >= 0.0 ? r.TaskClock(p.out_s).c_str() : "-", p.lost);
    }
    // The package came while the battery was getting ready (before the march's end), and the battery still made its
    // ready-by; its aircraft were in the session.
    if (!live.PlayedPackages().empty()) {
        const airwar::LivePackages::Played& p = live.PlayedPackages().front();
        SC_EXPECT(p.in_s > 0.0 && p.in_s < r.TaskPlan().arrive_s && p.out_s > p.in_s);
        const std::string d = r.Debrief();
        SC_EXPECT(d.find("package " + std::to_string(p.package_id)) != std::string::npos && d.find("appeared:") != std::string::npos);
    }
    SC_EXPECT(r.TaskReadyS() >= 0.0 && r.TaskReadyS() <= r.TaskPlan().ready_by_s);
    // The launcher's kill on it went back to the campaign as a loss of the package (the bridge reads the battery fire
    // model's "destroys").
    if (!live.PlayedPackages().empty() && r.Debrief().find(" destroys ") != std::string::npos) {
        SC_EXPECT(live.PlayedPackages().front().lost >= 1);
    }
    // The battery's new position became the campaign's once it arrived, and the war went on with the session's clock.
    SC_EXPECT(s.BatteryMoved());
    const Vec3 at_end = c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos;
    SC_EXPECT(std::hypot(at_end.x - at_start.x, at_end.y - at_start.y) > 2000.0);
    SC_EXPECT(c.Now() > s.CampaignHourAtStart() + 1.0);
    // The two outcomes (14.6): the bridges covered from the battery's readiness on, every package back from the
    // session in the ledger in its turn, the enemy's phase checked; the debrief shows both, the combat report neither.
    const campaign::OutcomeLedger& o = s.Outcomes();
    const campaign::CoveredAsset* bridges = o.Find("kesmark_bridges");
    SC_EXPECT(bridges != nullptr);
    if (bridges != nullptr) {
        SC_EXPECT(bridges->object == "kesmark_road_bridge");
        SC_EXPECT(bridges->covered_h > 0.0 && bridges->working_h <= bridges->covered_h + 1e-9);
        SC_EXPECT_NEAR(bridges->covered_h, (r.Time() - r.TaskReadyS()) / 3600.0, 0.5 / 3600.0);  // from its «к бою готова» up
    }
    std::size_t back = 0;
    while (back < live.PlayedPackages().size() && live.PlayedPackages()[back].out_s >= 0.0) ++back;
    SC_EXPECT(o.Packages().size() == back);
    // 18.4: after each package back from a raid on the bridge the regiment has a word on it for the battery.
    int on_bridge = 0;
    for (std::size_t i = 0; i < back; ++i) {
        for (const airwar::Package& p : c.Packages()) on_bridge += p.id == live.PlayedPackages()[i].package_id && p.target_object == "kesmark_road_bridge" ? 1 : 0;
    }
    std::printf("    %d packages back from the bridge, %d words on it from the regiment\n", on_bridge, s.CoveredTold());
    SC_EXPECT(s.CoveredTold() >= on_bridge);
    for (std::size_t i = 0; i < o.Packages().size() && i < back; ++i) {
        const campaign::PackageLedger& l = o.Packages()[i];
        SC_EXPECT(l.id == live.PlayedPackages()[i].package_id);
        SC_EXPECT(l.released + l.Prevented() == l.release_flights);
    }
    // Our side's journal says of each package back what the battery's records reported (18.1): the post's combat report
    // from the package's coming in, sent up on the R-111 once the raid was over, its kills as the commander's log had them
    // when sent, never the truth.
    for (std::size_t i = 0; i < back; ++i) {
        const airwar::LivePackages::Played& p = live.PlayedPackages()[i];
        SC_EXPECT(p.outcome.report_due);
        SC_EXPECT(p.outcome.reported || p.out_s > r.Time() - 600.0);  // the last one back may still be on its way up
        if (!p.outcome.reported) continue;
        // Sent within minutes of the raid's end, or, back while the battery was on the march (its radios silent), of its
        // report ready at the position.
        std::printf("    package %d back at %.0f s, the battery ready at %.0f s, its combat report sent at %.0f s\n", p.package_id, p.out_s,
                    r.TaskReadyS(), p.report_s);
        SC_EXPECT(p.report_s >= p.out_s && p.report_s < std::max(p.out_s, r.TaskReadyS()) + 600.0);
        const ScenarioRunner::CombatReportSent* sent = r.CombatReportOf(p.package_id);
        SC_EXPECT(sent != nullptr && sent->sent_s == p.report_s);
        int claimed = 0;
        for (const campaign::LogEntry& le : r.CommanderLog()) {
            if (le.time_s < p.in_s || le.time_s > p.report_s) continue;
            claimed += le.kind == "destroyed" ? 1 : le.kind == "not destroyed" ? -1 : 0;
        }
        SC_EXPECT(p.outcome.reported_destroyed == std::max(0, claimed));
        const std::string said = "the battery reports " + std::to_string(p.outcome.reported_destroyed) + " destroyed of " +
                                 std::to_string(p.outcome.reported_targets) + " targets plotted";
        bool in_journal = false;
        for (const airwar::JournalEntry& j : c.Journal()) {
            in_journal = in_journal || (j.visible && j.kind == "player_mission" && j.text.find(said) != std::string::npos);
        }
        std::printf("    package %d: %d down in truth; %s, %d missiles fired\n", p.package_id, p.lost, said.c_str(), p.outcome.reported_missiles);
        SC_EXPECT(in_journal);
    }
    SC_EXPECT(!o.Checks().empty());
    const std::string debrief = s.Debrief();
    const std::size_t outcomes_at = debrief.find("The battery's two outcomes");
    SC_EXPECT(outcomes_at != std::string::npos);
    if (outcomes_at != std::string::npos) std::printf("%s", debrief.c_str() + outcomes_at);
    SC_EXPECT(debrief.find("Assets kept:") != std::string::npos && debrief.find("Freedom of action denied:") != std::string::npos);
    SC_EXPECT(r.Debrief().find("Assets kept:") == std::string::npos);
}

SC_TEST("mission bridge: a kill by the battery's launchers is the package's loss, unless the launcher takes it back") {
    airwar::AirWarData d;
    std::string e;
    SC_EXPECT(airwar::LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_nato.json", d, &e));
    airwar::AirCampaign c;
    SC_EXPECT(c.Init(d, 1));
    // The first raid with a crewed aircraft in it (a decoy drone shot down is no loss: B11's day-1 shares may send the
    // drones first).
    airwar::RaidScenario rs;
    std::string first;
    while (c.Now() < 6.0 * 24.0 && first.empty()) {
        if (!c.Advance(6.0 * 24.0)) break;
        rs = airwar::RaidScenarioBuilder().Build(c, *c.PlayerMission());
        if (rs.ok) {
            for (const airwar::RaidAircraft& a : rs.manifest.aircraft) {
                if (!a.drone && first.empty()) first = a.target_id;
            }
        }
        if (first.empty()) c.SkipPlayerMission();
    }
    SC_EXPECT(rs.ok && !first.empty());
    if (!rs.ok || first.empty()) return;
    const auto lost = [&](bool take_back) {
        ScenarioDef def;
        ConsoleData console;
        std::string err;
        if (!LoadScenario(rs.json_text, kData, def, console, &err)) return -1;
        ScenarioRunner r(std::move(def), std::move(console));
        airwar::MissionBridge bridge(rs.manifest, c.Data(), 3u);
        for (int i = 0; i < 20; ++i) {
            r.Step(0.1);
            bridge.Step(r);
        }
        // As the runner logs a battery launcher's kill (BatteryFire's Hit) and its taking it back (a Miss after it).
        r.Log().Record({r.Time(), DebriefEntry::Kind::Scenario, "", "22", "destroys " + first});
        if (take_back) r.Log().Record({r.Time(), DebriefEntry::Kind::Scenario, "", "22", "takes back the kill of " + first});
        return bridge.Finish(r).Lost();
    };
    SC_EXPECT(lost(false) == 1);
    SC_EXPECT(lost(true) == 0);
}

SC_TEST("our posts (17.3): a radar of the regiment off the air drops out of the post's feed, and its picture comes back with it") {
    // By hand: one radar at the origin, 100 km, its antenna 10 m up; a target 20 km off at 1000 m is within its range and
    // above its horizon (4.12 (sqrt 10 + sqrt 1000) km = 143 km).
    PostRegiment reg;
    RegimentRadar a;
    a.id = "a";
    a.max_range_m = 100000.0;
    a.antenna_height_m = 10.0;
    reg.radars = {a};
    BoardContact c;
    c.target_id = "t";
    c.position = Vec3{20000.0, 0.0, 1000.0};
    c.altitude_m = c.height_agl_m = 1000.0;
    SC_EXPECT(CommandPost::RegimentSees(reg, {c}, 50.0).size() == 1);
    C2Outage o;
    o.from_s = 100.0;
    o.to_s = 200.0;
    reg.radars[0].outages = {o};
    SC_EXPECT(CommandPost::RegimentSees(reg, {c}, 50.0).size() == 1);
    SC_EXPECT(CommandPost::RegimentSees(reg, {c}, 150.0).empty());  // its only radar off the air: the regiment sees nothing
    SC_EXPECT(CommandPost::RegimentSees(reg, {c}, 250.0).size() == 1);
    // In a session: a radar joins the feed once, of a type in the post's library; one goes off the air and on again; the
    // regiment's word reaches the post on its net.
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.AddRegimentRadar("p40_test", "p40", Vec3{2000.0, 14000.0, 2.0}, &e));
    SC_EXPECT(!r.AddRegimentRadar("p40_test", "p40", Vec3{}, &e));
    SC_EXPECT(!r.AddRegimentRadar("x", "no_such_radar", Vec3{}, &e));
    SC_EXPECT(r.Def().post_regiment.radars.size() == 2);
    SC_EXPECT(r.SetRegimentRadarDown("p19_regiment", true, "struck"));
    SC_EXPECT(!r.SetRegimentRadarDown("p19_regiment", true, "struck"));
    SC_EXPECT(!r.SetRegimentRadarDown("no_such_radar", true, "struck"));
    SC_EXPECT(CommandPost::RadarDownAt(r.Def().post_regiment.radars[0], r.Time()));
    SC_EXPECT(r.RegimentSays("Regiment to the battery: a test word.", 5.0));
    while (r.Time() < 120.0) r.Step(0.1);
    SC_EXPECT(r.SetRegimentRadarDown("p19_regiment", false, "repaired"));
    SC_EXPECT(!CommandPost::RadarDownAt(r.Def().post_regiment.radars[0], r.Time()));
    bool heard = false;
    for (const DebriefEntry& entry : r.Log().Entries()) {
        heard = heard || (entry.what == "regiment net" && entry.detail.rfind("heard", 0) == 0 && entry.detail.find("a test word.") != std::string::npos);
    }
    SC_EXPECT(heard);
}

SC_TEST("our posts (17.3): the regiment's radars the war struck before the mission join the post's feed off the air, and the regiment says so") {
    // The Pact's war, seed 1: by 19:00 on its first day the P-40 'Kesmark' and the P-19 'Ludas' are wrecked; seed 2 leaves
    // the P-40 standing.
    for (unsigned seed : {1u, 2u}) {
        campaign::MissionSessionDef md;
        md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
        md.faction = "warsaw_pact";
        md.seed = seed;
        md.day = 1;
        md.tasking = "campaign/tasking.json";  // the regiment's tasking on what reached it, as the ctest's mission_demo_war
        campaign::MissionSession s;
        std::string e;
        SC_EXPECT(s.Start(md, kData, &e));
        if (s.Campaign() == nullptr) return;
        const airwar::AirCampaign& c = *s.Campaign();
        const auto function = [&c](const std::string& id) {
            for (std::size_t i = 0; i < c.Data().theatre.objects.size(); ++i) {
                if (c.Data().theatre.objects[i].id == id) return c.Truth()[i].function;
            }
            return -1.0;
        };
        const ScenarioRunner& r = s.Runner();
        int joined = 0;
        for (const campaign::MissionSession::OurPost& p : s.OurPosts()) {
            if (!p.radar) continue;
            ++joined;
            SC_EXPECT(p.stands == (function(p.object) > 0.3));
            const RegimentRadar* radar = nullptr;
            for (const RegimentRadar& x : r.Def().post_regiment.radars) radar = x.id == p.object ? &x : radar;
            SC_EXPECT(radar != nullptr);
            if (radar != nullptr) SC_EXPECT(CommandPost::RadarDownAt(*radar, 0.0) == !p.stands);
            std::printf("    seed %u: %s %s (working %.2f)\n", seed, p.name.c_str(), p.stands ? "on the air" : "off the air", function(p.object));
        }
        SC_EXPECT(joined == 2);  // the P-40 and the P-19 of the theatre's regiment, both within 250 km
        SC_EXPECT(!CommandPost::RadarDownAt(r.Def().post_regiment.radars.front(), 0.0));  // the scenario's own P-19
        if (seed == 1) SC_EXPECT(function("kesmark_p40") <= 0.3 && function("ludas_p19") <= 0.3);
        if (seed == 2) SC_EXPECT(function("kesmark_p40") > 0.3);
        while (s.Runner().Time() < 900.0) s.Step(0.1);
        bool told = false;
        for (const DebriefEntry& entry : s.Runner().Log().Entries()) {
            told = told || (entry.what == "regiment net" && entry.detail.rfind("heard", 0) == 0 && entry.detail.find("out of action") != std::string::npos);
        }
        SC_EXPECT(told);
        // O7: both struck before the mission were in the situation the regiment's task was given on (seed 1): its post
        // still talks, so no «связи с полком нет» after the rule's five minutes. The battery keeps the bridges.
        for (const campaign::MissionSession::GivenTask& g : s.TasksGiven()) {
            std::printf("    seed %u: %s given (rule %s)\n", seed, g.task.c_str(), g.rule.c_str());
            SC_EXPECT(g.rule != "contact_lost_roving");
        }
    }
}

SC_TEST("neighbours' kills (17.1): the regiment tells the battery a target a neighbour destroyed; the post wipes the mark and gives it to nobody") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_battery.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    std::string target, unplotted;
    int number = 0;
    while (r.Time() < 900.0 && target.empty()) {
        r.Step(0.1);
        for (const ScenarioTarget& t : r.Def().targets) {  // the first in the sky with no mark yet: a neighbour's word of it
            if (!unplotted.empty() || !r.TargetAppeared(t.id) || r.Post() == nullptr) continue;
            bool marked = false;
            for (const BoardMark& m : r.Post()->Board().Marks()) marked = marked || m.target_id == t.id;
            if (!marked && r.RegimentTellsDestroyed(t.id, "battery 23", 5.0)) unplotted = t.id;
        }
        for (const BoardMark& m : r.PostBoard()) {
            if (m.number > 0 && !m.group_centre) {
                target = m.target_id;
                number = m.number;
            }
        }
    }
    SC_EXPECT(!target.empty());
    if (target.empty()) return;
    SC_EXPECT(!r.RegimentTellsDestroyed("no_such_target", "battery 22", 5.0));
    SC_EXPECT(r.RegimentTellsDestroyed(target, "battery 22", 5.0));
    const double told_s = r.Time();
    bool heard = false, wiped = false;
    while (r.Time() < told_s + 120.0 && !(heard && wiped)) {
        r.Step(0.1);
        for (const DebriefEntry& entry : r.Log().Entries()) {
            heard = heard || (entry.what == "regiment net" && entry.detail.rfind("heard", 0) == 0 && entry.detail.find("destroyed by battery 22") != std::string::npos);
        }
        bool on_board = false;
        for (const BoardMark& m : r.PostBoard()) on_board = on_board || m.target_id == target;
        wiped = heard && !on_board;
    }
    std::printf("    mark %04d (%s): told at %.0f s, %s, %s\n", number, target.c_str(), told_s, heard ? "heard" : "not heard",
                wiped ? "wiped" : "still on the board");
    SC_EXPECT(heard);
    SC_EXPECT(wiped);
    // A target in the sky the post had not plotted when the word came: told by the square, heard all the same.
    SC_EXPECT(!unplotted.empty());
    bool by_square = false;
    for (const DebriefEntry& entry : r.Log().Entries()) {
        by_square = by_square || (entry.what == "regiment net" && entry.detail.rfind("heard", 0) == 0 &&
                                  entry.detail.find("a target destroyed by battery 23, ") != std::string::npos);
    }
    SC_EXPECT(by_square);
    // 21.3: our doctrine changed by the regiment's picture, heard on the R-111: the battery's marches search only when warned.
    SC_EXPECT(r.GetBattery() != nullptr && r.GetBattery()->GetMarchSearch() == Battery::MarchSearch::Turns);
    SC_EXPECT(r.RegimentTellsMarchSearch(5.0));
    const double doctrine_s = r.Time();
    while (r.Time() < doctrine_s + 120.0 && r.GetBattery()->GetMarchSearch() == Battery::MarchSearch::Turns) r.Step(0.1);
    SC_EXPECT(r.GetBattery()->GetMarchSearch() == Battery::MarchSearch::Warned);
    // 21.2: the regiment's threat estimate, heard: the battery commander's marches wait for the quietest part of the day.
    SC_EXPECT(r.MarchQuiet() < 0);
    SC_EXPECT(r.RegimentTellsQuiet(LightPhase::Night, "0 by night, 3 at dawn, 4 by day, 2 at dusk", 5.0));
    const double quiet_s = r.Time();
    while (r.Time() < quiet_s + 120.0 && r.MarchQuiet() < 0) r.Step(0.1);
    SC_EXPECT(r.MarchQuiet() == static_cast<int>(LightPhase::Night));
}

namespace {

// The bridges mission with nothing in the air and the TZM empty: only the TZM's run (roadmap 17.4) to watch.
bool QuietSupplyMission(double hours, ScenarioDef& def, ConsoleData& console) {
    std::string e;
    if (!LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e)) {
        std::printf("    %s\n", e.c_str());
        return false;
    }
    def.has_task = false;
    def.targets.clear();
    def.triggers.clear();
    def.end_when_targets_gone = false;
    def.time_limit_s = hours * 3600.0;
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind == BatteryVehicleKind::Reload) v.stock = 0.0;
    }
    return true;
}

// The battery without its ATZ (as before it had one): the TZM is the launchers' only fuel.
void DropAtz(ScenarioDef& def) {
    def.fuel_depots.clear();
    def.battery_vehicles.erase(std::remove_if(def.battery_vehicles.begin(), def.battery_vehicles.end(),
                                              [](const BatteryVehicleDef& v) { return v.kind == BatteryVehicleKind::Fuel; }),
                               def.battery_vehicles.end());
    def.battery_crews.erase(std::remove_if(def.battery_crews.begin(), def.battery_crews.end(),
                                           [](const command::OrderVehicle& c) { return c.vehicle == "ATZ"; }),
                            def.battery_crews.end());
}

}  // namespace

SC_TEST("supply in the session (17.4): the NPC commander orders the empty TZM to the siding on the battery net; it runs on the session's roads and comes back with twelve") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(3.0, def, console));
    SC_EXPECT(def.has_supply && def.supply_siding == "tech_battery");
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.TzmReckoned() == 0 && r.Siding().Tested() == 24);
    const nav::Route way = r.PlanTzmRun();
    SC_EXPECT(way.found && way.Uses("b_ralje@rava"));
    bool in_view = false;
    while (!r.Finished() && (r.GetTzmRun() == nullptr || r.TzmReckoned() < 12)) {
        r.Step(0.5);
        if (r.GetTzmRun() != nullptr && r.Time() < 60.0) {
            for (const ScenarioRunner::WorldMover& v : r.MoversInView()) in_view = in_view || v.mover == "TZM";
        }
    }
    const campaign::TzmRun* run = r.GetTzmRun();
    SC_EXPECT(run != nullptr);
    if (run == nullptr) return;
    // The order on the battery net: the TZM's chief heard it, read it back, carried it out and reported.
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    int order = -1;
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) {
        if (net->Book().Orders()[i].kind == "tzm_run") order = static_cast<int>(i);
    }
    SC_EXPECT(order >= 0);
    if (order >= 0) SC_EXPECT(net->RepeatedBack(order, "TZM") && net->Reported(order, "TZM"));
    // On the roads: seen leaving, out and back at the roads' times with the crane's half hour between.
    const double load_s = r.Def().logistics.tzm_missiles * r.Def().logistics.load_tzm_s_per_missile;
    std::printf("    left %.0f s, at the siding %.0f s, back %.0f s (the plan %.0f s each way, the crane %.0f s)\n", run->LeftS(), run->AtSidingS(),
                run->BackS(), way.time_s, load_s);
    SC_EXPECT(in_view);
    SC_EXPECT(std::fabs(run->AtSidingS() - run->LeftS() - way.time_s) < 2.0);
    SC_EXPECT(std::fabs(run->BackS() - run->AtSidingS() - load_s - way.time_s) < 4.0);
    const Battery::Vehicle* tzm = r.GetBattery()->Find("TZM");
    SC_EXPECT(tzm != nullptr && !tzm->away && std::fabs(tzm->stock - 12.0) < 1e-9);
    SC_EXPECT(r.TzmReckoned() == 12 && r.Siding().Tested() + r.Siding().Untested() == 36);  // its station tests on meanwhile
    const nav::Mover* m = r.Nav()->GetMovers().Find("TZM");
    SC_EXPECT(m != nullptr && m->level == nav::MoverLevel::M0);  // hidden: the battery's vehicle again
    bool said = false;
    for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) said = said || (x.net == "battery net" && x.text.find("ракет 12") != std::string::npos);
    SC_EXPECT(said);
    // A second order now: refused, the TZM full by what its chief reported.
    SC_EXPECT(!r.OrderTzmRun("Battery commander"));
}

SC_TEST("supply in the session (17.4): the battery moves while the TZM is out: told the new place on the net, its chief comes back there, after the battery") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(10.0, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    // Out on its run, at the siding loading.
    while (!r.Finished() && (r.GetTzmRun() == nullptr || r.GetTzmRun()->AtSidingS() < 0.0)) r.Step(0.5);
    const campaign::TzmRun* run = r.GetTzmRun();
    SC_EXPECT(run != nullptr && run->AtSidingS() >= 0.0);
    if (run == nullptr) return;
    const Battery* b = r.GetBattery();
    const Vec3 left_from = b->Find("TZM")->position;
    SC_EXPECT(b->Find("TZM")->away);
    // The battery commander marches the battery to a place 3-20 km off, the first his roads reach.
    const Vec3 at = b->Own() != nullptr ? b->Own()->position : left_from;
    std::string place;
    for (const nav::Anchor& a : r.Nav()->GetAnchors().All()) {
        const double d = std::hypot(a.at.east_m - at.x, a.at.north_m - at.y);
        if (a.kind != "place" || d < 3000.0 || d > 20000.0) continue;
        BatteryOrder o;
        o.kind = BatteryOrder::Kind::March;
        o.to_place = a.id;
        o.at_s = r.Time();
        SC_EXPECT(r.OrderBattery(o));
        if (b->Route().size() >= 2) {
            place = a.id;
            break;
        }
    }
    SC_EXPECT(!place.empty());
    if (place.empty()) return;
    const Vec3 to = b->Route().back();
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    int word = -1;
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) {
        if (net->Book().Orders()[i].kind == "supply_new_place") word = static_cast<int>(i);
    }
    SC_EXPECT(word >= 0);
    if (word < 0) return;
    SC_EXPECT(net->Sent(word, "TZM"));
    // Back: with the battery at its new place, after it.
    double back_s = -1.0;
    Battery::Mode mode_back = Battery::Mode::Marching;
    while (!r.Finished() && back_s < 0.0) {
        r.Step(0.5);
        const Battery::Vehicle* z = b->Find("TZM");
        if (z != nullptr && !z->away) {
            back_s = r.Time();
            mode_back = b->CurrentMode();
        }
    }
    const Battery::Vehicle* tzm = b->Find("TZM");
    SC_EXPECT(back_s > 0.0 && tzm != nullptr);
    if (tzm == nullptr) return;
    std::printf("    the TZM left from (%.0f, %.0f), the battery marched to %s (%.0f, %.0f); back at %.0f s at (%.0f, %.0f)\n", left_from.x, left_from.y,
                place.c_str(), to.x, to.y, back_s, tzm->position.x, tzm->position.y);
    SC_EXPECT(std::hypot(tzm->position.x - to.x, tzm->position.y - to.y) < 1.0);
    SC_EXPECT(std::hypot(tzm->position.x - left_from.x, tzm->position.y - left_from.y) > 2500.0);
    SC_EXPECT(mode_back != Battery::Mode::Forming && mode_back != Battery::Mode::Marching && mode_back != Battery::Mode::Halted);
    SC_EXPECT(std::fabs(tzm->stock - 12.0) < 1e-9);
    bool told = false;
    for (const campaign::StockEvent& e : run->Events()) told = told || e.text.find("told the battery's new place") != std::string::npos;
    SC_EXPECT(told);
    // The word heard, read back, carried out and reported; the run's own report too.
    for (int i = 0; i < 600 && !(net->Reported(word, "TZM") && r.TzmReckoned() == 12); ++i) r.Step(0.5);
    SC_EXPECT(net->Heard(word, "TZM") && net->RepeatedBack(word, "TZM") && net->Reported(word, "TZM"));
    SC_EXPECT(r.TzmReckoned() == 12);
}

SC_TEST("supply in the session (17.4): the battery's march ends short of the place the TZM was told: told again, it comes to the battery where it stands") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(10.0, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    while (!r.Finished() && (r.GetTzmRun() == nullptr || r.GetTzmRun()->AtSidingS() < 0.0)) r.Step(0.5);
    const Battery* b = r.GetBattery();
    SC_EXPECT(r.GetTzmRun() != nullptr && b != nullptr && b->Find("TZM") != nullptr && b->Find("TZM")->away);
    if (r.GetTzmRun() == nullptr || b == nullptr) return;
    const Battery::Vehicle* post = b->Find(r.Def().battery_giver);
    if (post == nullptr) post = b->Own();
    SC_EXPECT(post != nullptr);
    if (post == nullptr) return;
    // A march to a place 9-25 km off, the first the commander's roads reach.
    const Vec3 start = post->position;
    std::string place;
    for (const nav::Anchor& a : r.Nav()->GetAnchors().All()) {
        const double d = std::hypot(a.at.east_m - start.x, a.at.north_m - start.y);
        if (a.kind != "place" || d < 9000.0 || d > 25000.0) continue;
        BatteryOrder o;
        o.kind = BatteryOrder::Kind::March;
        o.to_place = a.id;
        o.at_s = r.Time();
        SC_EXPECT(r.OrderBattery(o));
        if (b->Route().size() >= 2) {
            place = a.id;
            break;
        }
    }
    SC_EXPECT(!place.empty());
    if (place.empty()) return;
    const Vec3 to = b->Route().back();
    // Some 4 km on, the commander deploys the battery where it is: the march is over short of its place.
    while (!r.Finished() && std::hypot(post->position.x - start.x, post->position.y - start.y) < 4000.0) r.Step(0.5);
    BatteryOrder stop;
    stop.kind = BatteryOrder::Kind::CombatFormation;
    stop.covered = post->position;
    stop.at_s = r.Time();
    SC_EXPECT(r.OrderBattery(stop));
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    std::vector<int> words;
    double back_s = -1.0;
    Vec3 post_at;
    while (!r.Finished() && back_s < 0.0) {
        r.Step(0.5);
        words.clear();
        for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) {
            if (net->Book().Orders()[i].kind == "supply_new_place") words.push_back(static_cast<int>(i));
        }
        const Battery::Vehicle* z = b->Find("TZM");
        if (z != nullptr && !z->away) {
            back_s = r.Time();
            post_at = post->position;
        }
    }
    const Battery::Vehicle* tzm = b->Find("TZM");
    SC_EXPECT(back_s > 0.0 && tzm != nullptr && words.size() == 2);
    if (tzm == nullptr || words.size() != 2) return;
    std::printf("    the march to %s (%.0f, %.0f) stopped at (%.0f, %.0f); the TZM back at %.0f s at (%.0f, %.0f)\n", place.c_str(), to.x, to.y,
                post_at.x, post_at.y, back_s, tzm->position.x, tzm->position.y);
    SC_EXPECT(std::hypot(tzm->position.x - post_at.x, tzm->position.y - post_at.y) < 3000.0);
    SC_EXPECT(std::hypot(tzm->position.x - to.x, tzm->position.y - to.y) > 3000.0);
    SC_EXPECT(net->Sent(words[0], "TZM") && net->Sent(words[1], "TZM"));
    SC_EXPECT(net->Book().Orders()[static_cast<std::size_t>(words[1])].words.find("не дойдя") != std::string::npos);
    for (int i = 0; i < 600 && !(net->Reported(words[0], "TZM") && net->Reported(words[1], "TZM")); ++i) r.Step(0.5);
    SC_EXPECT(net->Reported(words[0], "TZM") && net->Reported(words[1], "TZM"));
}

SC_TEST("supply in the session (17.4): a bridge down nobody told of: the TZM stops short of it, goes round, and the commander learns it from the chief's report") {
    ScenarioDef def;
    ConsoleData console;
    // The mission starts at 19:00 on 15 October: dark by the sun (R7, docs/LIGHT.md), so the detour round the river is
    // driven at night speeds there and back, some eleven hours; the session is given fourteen.
    SC_EXPECT(QuietSupplyMission(14.0, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.SetCrossingDown("b_ralje@rava", true, "test:1"));
    SC_EXPECT(!r.SetCrossingDown("b_ralje@rava", true, "test:2"));  // down already
    SC_EXPECT(!r.SetCrossingDown("no_such_crossing", true, "test:3"));
    SC_EXPECT(r.PlanTzmRun().Uses("b_ralje@rava"));  // the commander does not know
    double stopped_s = -1.0;
    std::size_t believed_at_stop = 99;
    while (!r.Finished() && (r.GetTzmRun() == nullptr || !r.GetTzmRun()->Finished() || r.TzmReckoned() < 12)) {
        r.Step(0.5);
        const nav::Mover* m = r.Nav()->GetMovers().Find("TZM");
        if (stopped_s < 0.0 && m != nullptr && m->state == nav::MoverState::Blocked) {
            stopped_s = r.Time();
            believed_at_stop = r.RoadsBelieved().entries.size();
        }
    }
    const campaign::TzmRun* run = r.GetTzmRun();
    SC_EXPECT(run != nullptr && stopped_s > 0.0);
    if (run == nullptr) return;
    std::printf("    stopped short of the bridge at %.0f s; at the siding %.0f s; back %.0f s with %d\n", stopped_s, run->AtSidingS(), run->BackS(),
                run->Aboard());
    SC_EXPECT(believed_at_stop == 0);  // what the chief found is his until he reports it
    SC_EXPECT(run->Found().size() == 1 && run->Found()[0].id == "test:1" && run->Home() && run->Aboard() == 12);
    SC_EXPECT(run->AtSidingS() - run->LeftS() > 3.0 * 3600.0);  // round the river: hours, not half of one
    // Heard: his reckoning is the twelve reported, and his roads have the bridge the chief found.
    SC_EXPECT(r.TzmReckoned() == 12);
    SC_EXPECT(r.RoadsBelieved().Down("b_ralje@rava", r.Time() / 3600.0) != nullptr);
    SC_EXPECT(!r.PlanTzmRun().Uses("b_ralje@rava"));
}

SC_TEST("supply in the session (17.4): the TZM's run is longer the day the war has wrecked the road bridge; the regiment says so on its net") {
    // The Pact's war: the first seed whose Kesmark road bridge stands at 19:00 on the first day and lies wrecked on a later
    // one (the war's course is the campaign's: roadmap B5's packages fly in time, so the seed is found, not named).
    const auto session = [](unsigned seed, int day) {
        campaign::MissionSessionDef md;
        md.scenario = kData + "/scenarios/pu12m_mission_cover.json";
        md.faction = "warsaw_pact";
        md.seed = seed;
        md.day = day;
        return md;
    };
    unsigned seed = 0;
    int wrecked_day = 0;
    for (unsigned sd = 1; sd <= 8 && wrecked_day == 0; ++sd) {
        for (int day = 1; day <= 5; ++day) {
            campaign::MissionSession s;
            std::string e;
            if (!s.Start(session(sd, day), kData, &e) || s.Campaign() == nullptr) break;
            const bool down = s.Runner().Nav()->Truth().Down("b_ralje@rava", 0.0) != nullptr;
            if (day == 1 && down) break;
            if (down) {
                seed = sd;
                wrecked_day = day;
                break;
            }
        }
    }
    std::printf("    seed %u: the bridge wrecked by 19:00 on day %d\n", seed, wrecked_day);
    SC_EXPECT(wrecked_day > 1);
    if (wrecked_day <= 1) return;
    double plan_s[2] = {0.0, 0.0};
    for (int day : {1, wrecked_day}) {
        const bool later = day == wrecked_day;
        campaign::MissionSession s;
        std::string e;
        SC_EXPECT(s.Start(session(seed, day), kData, &e));
        if (s.Campaign() == nullptr) return;
        const campaign::MissionSession::OurBridge* kesmark = nullptr;
        for (const campaign::MissionSession::OurBridge& b : s.OurBridges()) kesmark = b.object == "kesmark_road_bridge" ? &b : kesmark;
        SC_EXPECT(kesmark != nullptr && kesmark->crossing == "b_ralje@rava" && kesmark->told);
        if (kesmark == nullptr) return;
        const ScenarioRunner& r = s.Runner();
        const bool down = r.Nav()->Truth().Down("b_ralje@rava", 0.0) != nullptr;
        SC_EXPECT(down == later && kesmark->open == !later);
        SC_EXPECT(r.PlanTzmRun().Uses("b_ralje@rava"));  // before the regiment's word, the commander plans over it
        while (s.Runner().Time() < 300.0 && !s.Runner().Finished()) s.Step(0.1);
        bool told = false;
        for (const DebriefEntry& x : r.Log().Entries()) {
            told = told || (x.what == "regiment net" && x.detail.rfind("heard", 0) == 0 && x.detail.find("Kesmark road bridge is down") != std::string::npos);
        }
        const nav::Route way = r.PlanTzmRun();
        plan_s[later ? 1 : 0] = way.time_s;
        std::printf("    day %d: the bridge %s; the TZM's way %.0f min\n", day, down ? "wrecked, the regiment told" : "standing", way.time_s / 60.0);
        SC_EXPECT(told == later);
        // 14.6: the regiment has its rebuild, from the word it passed on, with the engineers' expected end.
        const campaign::RegimentPicture pic = s.RegimentHolds();
        const campaign::RegimentPicture::Rebuild* rebuild = nullptr;
        for (const campaign::RegimentPicture::Rebuild& x : pic.rebuilds) rebuild = x.object == "kesmark_road_bridge" ? &x : rebuild;
        SC_EXPECT((rebuild != nullptr) == later);
        if (rebuild != nullptr) {
            std::printf("    the regiment has its rebuild: down %.2f h, told %.2f h, expected done %.1f h (now %.2f h)\n", rebuild->down_h, rebuild->reached_h,
                        rebuild->done_h, pic.now_h);
            SC_EXPECT_NEAR(rebuild->reached_h - rebuild->down_h, 180.0 / 3600.0, 1e-9);
            SC_EXPECT(rebuild->place == "kesmark_bridges");  // the chain's place at the bridge, what a task to cover it covers
            SC_EXPECT(rebuild->done_h > pic.now_h && rebuild->done_h <= pic.now_h + 96.0 * 1.2 + 1e-9);  // a wreck: 96 h, then 0.5 to 0.7
        }
        SC_EXPECT((r.RoadsBelieved().Down("b_ralje@rava", r.Time() / 3600.0) != nullptr) == later);
        SC_EXPECT(way.found && way.Uses("b_ralje@rava") == !later);
    }
    SC_EXPECT(plan_s[1] > 5.0 * plan_s[0]);
}

SC_TEST("supply in the session (13.4): the technical battery struck: the TZM back with what it had, its chief says so, and the commander sends it no more") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(4.0, def, console));
    ScenarioDef told_def = def;
    ConsoleData told_console = console;
    {
        ScenarioRunner r(std::move(def), std::move(console));
        SC_EXPECT(r.SetSidingWorking(0.1));
        SC_EXPECT(!r.SidingBelievedDown());  // nobody told him
        double back_s = -1.0;
        int aboard = -1;
        while (!r.Finished() && (back_s < 0.0 || r.Time() < back_s + 1800.0)) {
            r.Step(0.5);
            if (back_s < 0.0 && r.GetTzmRun() != nullptr && r.GetTzmRun()->Finished() && r.SidingBelievedDown()) {
                back_s = r.Time();
                aboard = r.GetTzmRun()->Aboard();
            }
        }
        SC_EXPECT(back_s > 0.0 && r.GetTzmRun() != nullptr && r.GetTzmRun()->SidingDown() && aboard == 0);
        bool said = false;
        for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) said = said || x.text.find("Техническая батарея разбита") != std::string::npos;
        SC_EXPECT(said);
        int runs = 0;
        const command::BatteryOrderNet* net = r.GetBatteryOrders();
        for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) runs += net->Book().Orders()[i].kind == "tzm_run" ? 1 : 0;
        std::printf("    the TZM back from the struck technical battery at %.0f s with %d; %d run ordered\n", back_s, aboard, runs);
        SC_EXPECT(runs == 1);
    }
    // Told by the regiment first: no run at all.
    {
        ScenarioRunner r(std::move(told_def), std::move(told_console));
        SC_EXPECT(r.RegimentTellsSiding(true, 1.0));
        while (!r.Finished() && r.Time() < 1800.0) r.Step(0.5);
        SC_EXPECT(r.SidingBelievedDown());
        int runs = 0;
        const command::BatteryOrderNet* net = r.GetBatteryOrders();
        for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) runs += net->Book().Orders()[i].kind == "tzm_run" ? 1 : 0;
        SC_EXPECT(runs <= 1);  // the commander may have sent it before the regiment's word was heard
    }
}

SC_TEST("supply in the session (17.4): the siding short: the TZM back with what it had, its chief says so, and the commander sends it no more") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(3.0, def, console));
    def.siding_tested = 3;
    def.siding_untested = 0;
    ScenarioRunner r(std::move(def), std::move(console));
    double back_s = -1.0;
    while (!r.Finished() && (back_s < 0.0 || r.Time() < back_s + 900.0)) {
        r.Step(0.5);
        if (back_s < 0.0 && r.GetTzmRun() != nullptr && r.GetTzmRun()->Finished() && r.TzmReckoned() >= 0 && r.TzmReckoned() == 3) back_s = r.Time();
    }
    const campaign::TzmRun* run = r.GetTzmRun();
    SC_EXPECT(run != nullptr && back_s > 0.0);
    if (run == nullptr) return;
    SC_EXPECT(run->Home() && run->Aboard() == 3 && run->SidingEmpty());
    bool said = false;
    for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) said = said || x.text.find("ракет больше нет") != std::string::npos;
    int orders = 0;
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) orders += net->Book().Orders()[i].kind == "tzm_run" ? 1 : 0;
    std::printf("    back with %d at %.0f s; runs ordered by %.0f s: %d\n", run->Aboard(), back_s, r.Time(), orders);
    SC_EXPECT(said && orders == 1);
}

SC_TEST("supply in the session (17.4): with no ATZ, the TZM short of fuel for the launchers goes to the technical battery for it and comes back full") {
    // The owner's campaign (11 Dec 2026): the TZM's fuel for the launchers went into the player's Osa in the first ten
    // hours, its runs were for missiles only, and only a relief three days on filled it again: the day-2 save had it dry,
    // and the Osa's power stayed cut. A battery with its ATZ refuels from that instead (the next tests).
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(3.0, def, console));
    DropAtz(def);
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind != BatteryVehicleKind::Reload) continue;
        v.stock = 12.0;   // its missiles full: no run for them
        v.fuel_l = 40.0;  // its fuel for the launchers all but gone
    }
    ScenarioRunner r(std::move(def), std::move(console));
    const double full_l = r.GetBattery()->Tactics().tzm_fuel_l;
    SC_EXPECT_NEAR(r.TzmFuelReckoned(), 40.0, 1e-9);  // he knows what it started with
    while (!r.Finished() && (r.GetTzmRun() == nullptr || !r.GetTzmRun()->Finished())) r.Step(0.5);
    const campaign::TzmRun* run = r.GetTzmRun();
    SC_EXPECT(run != nullptr);
    if (run == nullptr) return;
    while (!r.Finished() && r.TzmFuelReckoned() < full_l - 1e-6 && r.Time() < run->BackS() + 120.0) r.Step(0.5);  // the chief's report
    const Battery::Vehicle* tzm = r.GetBattery()->Find("TZM");
    SC_EXPECT(tzm != nullptr);
    if (tzm == nullptr) return;
    std::printf("    sent at %.0f s, back at %.0f s with %.0f missiles and %.0f l (full %.0f l); reckoned %.0f l\n", run->LeftS(), run->BackS(),
                tzm->stock, tzm->fuel_l, full_l, r.TzmFuelReckoned());
    SC_EXPECT_NEAR(tzm->fuel_l, full_l, 1e-6);
    SC_EXPECT_NEAR(tzm->stock, 12.0, 1e-9);
    SC_EXPECT_NEAR(r.TzmFuelReckoned(), full_l, 1e-6);
    // The order said what it was for.
    bool for_fuel = false;
    for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) for_fuel = for_fuel || (x.net == "battery net" && x.text.find("за горючим") != std::string::npos);
    SC_EXPECT(for_fuel);
    // Full of both by what its chief reported: no second run.
    SC_EXPECT(!r.OrderTzmRun("Battery commander"));
}

SC_TEST("supply in the session (17.4): with the ATZ at the battery the launchers' fuel is its: the TZM short of fuel is not sent for it") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(1.0, def, console));
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind != BatteryVehicleKind::Reload) continue;
        v.stock = 12.0;
        v.fuel_l = 40.0;
    }
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.AtzServes() && !r.AtzShort());
    while (!r.Finished() && r.Time() < 3600.0) r.Step(0.5);
    int runs = 0;
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) {
        runs += net->Book().Orders()[i].kind == "tzm_run" || net->Book().Orders()[i].kind == "atz_run" ? 1 : 0;
    }
    const Battery::Vehicle* tzm = r.GetBattery()->Find("TZM");
    SC_EXPECT(runs == 0 && tzm != nullptr && !tzm->away);
}

SC_TEST("supply in the session (17.4): the ATZ under half its load: the commander sends it to the nearest fuel depot on the battery net; it fills there and comes back full") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(3.0, def, console));
    SC_EXPECT(def.fuel_depots.size() == 4);
    const double left_l = 500.0;
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind == BatteryVehicleKind::Reload) v.stock = 12.0;  // the TZM full: no run of its own
        if (v.kind == BatteryVehicleKind::Fuel) v.stock = left_l;  // the ATZ all but empty
    }
    ScenarioRunner r(std::move(def), std::move(console));
    const BatteryTactics& t = r.GetBattery()->Tactics();
    SC_EXPECT_NEAR(r.AtzReckoned(), left_l, 1e-9);  // he knows what it started with
    SC_EXPECT(r.AtzShort());
    std::string depot;
    const nav::Route way = r.PlanAtzRun(&depot);
    SC_EXPECT(way.found && depot == "kesmark_depot");  // the nearest of the four on the roads, from the bridges
    while (!r.Finished() && (r.GetAtzRun() == nullptr || !r.GetAtzRun()->Finished() || r.AtzReckoned() < t.fuel_truck_capacity_l - 1e-6)) {
        r.Step(0.5);
    }
    const campaign::SupplyRun* run = r.GetAtzRun();
    SC_EXPECT(run != nullptr);
    if (run == nullptr) return;
    // The order on the battery net: the driver heard it, read it back, carried it out and reported; no run for the TZM.
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    int order = -1, tzm_runs = 0;
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) {
        if (net->Book().Orders()[i].kind == "atz_run") order = static_cast<int>(i);
        tzm_runs += net->Book().Orders()[i].kind == "tzm_run" ? 1 : 0;
    }
    SC_EXPECT(order >= 0 && tzm_runs == 0);
    if (order >= 0) SC_EXPECT(net->RepeatedBack(order, "ATZ") && net->Reported(order, "ATZ"));
    // On the roads to the depot and back at the roads' times, with its pump's time between.
    const double fill_s = (t.fuel_truck_capacity_l - left_l) / t.fuel_truck_fill_lpm * 60.0;
    std::printf("    left %.0f s, at %s %.0f s, back %.0f s (the plan %.0f s each way, the pump %.0f s)\n", run->LeftS(), run->Destination().c_str(),
                run->AtSidingS(), run->BackS(), way.time_s, fill_s);
    SC_EXPECT(r.AtzDepot() == "kesmark_depot" && run->Kind() == campaign::SupplyRun::Load::Fuel);
    SC_EXPECT(std::fabs(run->AtSidingS() - run->LeftS() - way.time_s) < 2.0);
    SC_EXPECT(std::fabs(run->BackS() - run->AtSidingS() - fill_s - way.time_s) < 4.0);
    const Battery::Vehicle* atz = r.GetBattery()->Find("ATZ");
    SC_EXPECT(atz != nullptr && !atz->away && std::fabs(atz->stock - t.fuel_truck_capacity_l) < 1e-6);
    SC_EXPECT_NEAR(r.AtzReckoned(), t.fuel_truck_capacity_l, 1e-6);
    const nav::Mover* m = r.Nav()->GetMovers().Find("ATZ");
    SC_EXPECT(m != nullptr && m->level == nav::MoverLevel::M0);  // the battery's vehicle again
    bool ordered = false, said = false;
    for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) {
        ordered = ordered || (x.net == "battery net" && x.text.find("за горючим") != std::string::npos);
        said = said || (x.net == "battery net" && x.text.find("горючего 3800 литров") != std::string::npos);
    }
    SC_EXPECT(ordered && said);
    // The run in the post's log, as the debrief and the playtest read it.
    bool logged = false;
    for (const DebriefEntry& x : r.Log().Entries()) logged = logged || (x.what == "ATZ run" && x.detail.find("sets off for") != std::string::npos);
    SC_EXPECT(logged);
    // Full by what its driver reported: a second order refused.
    SC_EXPECT(!r.OrderAtzRun("Battery commander"));
}

SC_TEST("supply in the session (13.4): a fuel depot the war destroyed: the ATZ finds nothing to fill and says so; told by the regiment, the commander sends it elsewhere") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(10.0, def, console));
    const double left_l = 500.0;
    for (BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.kind == BatteryVehicleKind::Reload) v.stock = 12.0;
        if (v.kind == BatteryVehicleKind::Fuel) v.stock = left_l;
    }
    ScenarioDef told_def = def;
    ConsoleData told_console = console;
    // Destroyed, and nobody told the battery: the ATZ goes there and back with what it had.
    {
        ScenarioRunner r(std::move(def), std::move(console));
        SC_EXPECT(!r.SetDepotDown("no_such_depot", true));
        SC_EXPECT(r.SetDepotDown("kesmark_depot", true));
        SC_EXPECT(!r.SetDepotDown("kesmark_depot", true));  // down already
        SC_EXPECT(r.DepotDown("kesmark_depot") && !r.DepotBelievedDown("kesmark_depot"));
        std::string depot;
        SC_EXPECT(r.PlanAtzRun(&depot).found && depot == "kesmark_depot");  // he does not know
        while (!r.Finished() && !r.DepotBelievedDown("kesmark_depot")) r.Step(0.5);
        const campaign::SupplyRun* run = r.GetAtzRun();
        SC_EXPECT(run != nullptr && run->DepotWasDown() && run->Finished());
        if (run == nullptr) return;
        SC_EXPECT(std::fabs(run->LitresAboard() - left_l) < 1e-6 && std::fabs(r.AtzReckoned() - left_l) < 1e-6);
        bool said = false;
        for (const ScenarioRunner::RadioMessage& x : r.RadioLog()) said = said || x.text.find("склад ГСМ разрушен") != std::string::npos;
        SC_EXPECT(said);
        // Still under half: the next run goes to another depot (the first run's record replaced by it).
        const double back_l = run->LitresAboard(), back_s = run->BackS();
        while (!r.Finished() && (r.AtzDepot() == "kesmark_depot" || r.GetAtzRun() == nullptr || r.GetAtzRun()->DepotWasDown())) r.Step(0.5);
        std::printf("    the ATZ back from the destroyed Kesmark depot with %.0f l at %.0f s; sent next to %s\n", back_l, back_s, r.AtzDepot().c_str());
        SC_EXPECT(!r.AtzDepot().empty() && r.AtzDepot() != "kesmark_depot");
    }
    // Told by the regiment on its net: heard at the post, the commander plans the run to another depot.
    {
        ScenarioRunner r(std::move(told_def), std::move(told_console));
        SC_EXPECT(r.RegimentTellsDepot("kesmark_depot", "Kesmark", true, 5.0));
        while (!r.Finished() && r.Time() < 900.0 && !r.DepotBelievedDown("kesmark_depot")) r.Step(0.5);
        SC_EXPECT(r.DepotBelievedDown("kesmark_depot") && !r.DepotDown("kesmark_depot"));
        std::string depot;
        SC_EXPECT(r.PlanAtzRun(&depot).found && !depot.empty() && depot != "kesmark_depot");
        SC_EXPECT(r.RegimentTellsDepot("kesmark_depot", "Kesmark", false, 5.0));
        while (!r.Finished() && r.Time() < 1800.0 && r.DepotBelievedDown("kesmark_depot")) r.Step(0.5);
        SC_EXPECT(!r.DepotBelievedDown("kesmark_depot"));
    }
}

SC_TEST("mission session (13.4): the battery's fuel depots that are the war's objects are followed, the session's truth as the war has them") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "nato", kData, "osa:commander", md, header, &e));
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    if (s.Campaign() == nullptr) return;
    const ScenarioRunner& r = s.Runner();
    int joined = 0;
    for (const campaign::MissionSession::OurDepot& d : s.OurDepots()) {
        ++joined;
        SC_EXPECT(std::find(r.Def().fuel_depots.begin(), r.Def().fuel_depots.end(), d.place) != r.Def().fuel_depots.end());
        SC_EXPECT(r.DepotDown(d.place) == !d.open);
    }
    std::printf("    %d of the session's %d fuel depots are the war's objects; the technical battery '%s', working %.2f\n", joined,
                static_cast<int>(r.Def().fuel_depots.size()), s.SidingObject().c_str(), r.SidingWorking());
    SC_EXPECT(joined >= 3);
    SC_EXPECT(s.SidingObject() == "sam15_tech");
    SC_EXPECT(std::fabs(r.SidingWorking() - campaign::ObjectFunction(*s.Campaign(), "sam15_tech")) < 1e-9);
}

SC_TEST("mission session: Horka issues a physical load once and waits when the theatre store is empty") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "nato", kData, "osa:commander", md, header, &e));
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    if (!s.Campaign()) return;
    auto& r = s.Runner();
    auto& war = *s.MutableCampaign();
    const auto& rear = war.Supply().Rear();
    const int idx = war.Data().theatre.IndexOf(s.SidingObject());
    SC_EXPECT(rear.On() && idx >= 0);
    if (!rear.On() || idx < 0) return;
    const auto& stock = rear.Node(static_cast<std::size_t>(idx)).stock[airwar::Osa];
    const auto before = stock;
    SC_EXPECT(before >= 48);
    SC_EXPECT(r.SidingDestroyed(0.75) == 36);
    while (r.Time() < 120.0 && !r.Finished()) s.Step(0.5);
    SC_EXPECT(stock == before - 48);
    SC_EXPECT(r.SidingTrainsIn() == 1 && r.SidingStock() == 60);
    SC_EXPECT(s.RearTrains().empty() && rear.Balanced());
    if (stock > 0) SC_EXPECT(war.IssueStores(s.SidingObject(), "osa", stock));
    r.SidingDestroyed(1.0);
    while (r.Time() < 240.0 && !r.Finished()) s.Step(0.5);
    SC_EXPECT(r.SidingStock() == 0 && r.SidingTrainsIn() == 1 && r.SidingTrainsDue() == 0);
    SC_EXPECT(rear.Balanced());
}

SC_TEST("mission session (18.4): legacy theatre orders a rear train by rail and informs the battery") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "nato", kData, "osa:commander", md, header, &e));
    // Saves started under these rules have a scheduled train and no campaign manifests.
    md.theatre = "air_war/theatre_pannonia_nation.json";
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    if (s.Campaign() == nullptr) return;
    ScenarioRunner& r = s.Runner();
    SC_EXPECT(s.RearObject() == "central_missile_depot" && s.SidingObject() == "sam15_tech");
    SC_EXPECT(r.SidingStock() == 48 && s.RearTrains().empty());  // 24 tested, 24 untested: above half a train
    // A strike's share of it: 36 of the 48 destroyed, 12 left.
    SC_EXPECT(r.SidingDestroyed(0.75) == 36 && r.SidingStock() == 12);
    while (r.Time() < 120.0 && !r.Finished()) s.Step(0.5);
    SC_EXPECT(s.RearTrains().size() == 1);
    if (s.RearTrains().size() != 1) return;
    const campaign::MissionSession::RearTrain t = s.RearTrains().front();
    const campaign::LogisticsValues& v = r.Def().logistics;
    std::printf("    the rear's train ordered at %.0f s: %.0f km by rail, %d bridges, leaves at %.0f s, in at %.1f h\n", t.ordered_s, t.length_m / 1000.0,
                static_cast<int>(t.crossings.size()), t.depart_s, t.arrive_s / 3600.0);
    SC_EXPECT(t.length_m > 10000.0 && std::fabs(t.depart_s - t.ordered_s - v.request_answer_s) < 1e-6);
    SC_EXPECT(std::fabs(t.arrive_s - t.depart_s - t.length_m / (v.train_kmh / 3.6)) < 1.0);
    SC_EXPECT(r.SidingTrainsDue() == 1);
    const double w0 = r.SidingWorking();
    while (r.Time() < 1800.0 && !r.Finished()) s.Step(1.0);
    SC_EXPECT(s.RearTrains().size() == 1);  // one on its way: no second ordered
    while (r.Time() < t.arrive_s + 600.0 && !r.Finished() && r.Time() < 12.0 * 3600.0) s.Step(1.0);
    SC_EXPECT(r.SidingTrainsIn() == 1 && r.SidingTrainsDue() == 0);
    std::printf("    in: the technical battery holds %d (working %.2f, %.2f when ordered)\n", r.SidingStock(), r.SidingWorking(), w0);
    if (std::fabs(r.SidingWorking() - w0) < 1e-9) SC_EXPECT(r.SidingStock() >= 12 + 48 - 24);  // the TZM may have taken loads meanwhile
    bool told = false;
    for (const DebriefEntry& x : r.Log().Entries()) {
        told = told || (x.what == "regiment net" && x.detail.rfind("heard", 0) == 0 && x.detail.find("a train from the rear is in") != std::string::npos);
    }
    SC_EXPECT(told && s.RearTrains().front().told);
}

SC_TEST("supply in the session (17.4): a scenario's fuel depots are places on the roads, and need a fuel truck in the battery") {
    std::string text;
    SC_EXPECT(simcore::detail::ReadTextFile(kData + "/scenarios/pu12m_mission_cover.json", text));
    const auto load = [&text](const std::string& from, const std::string& to, std::string& e) {
        std::string t = text;
        const std::size_t at = t.find(from);
        if (at == std::string::npos) {
            e = "no " + from + " in the scenario";
            return false;
        }
        t.replace(at, from.size(), to);
        ScenarioDef def;
        ConsoleData console;
        return LoadScenario(t, kData, def, console, &e);
    };
    std::string e;
    SC_EXPECT(!load("\"kesmark_depot\"", "\"no_such_depot\"", e) && e.find("no place called 'no_such_depot'") != std::string::npos);
    std::printf("    %s\n", e.c_str());
    e.clear();
    SC_EXPECT(!load("\"kind\": \"fuel\"", "\"kind\": \"maintenance\"", e) && e.find("fuel truck") != std::string::npos);
    std::printf("    %s\n", e.c_str());
}

SC_TEST("supply in the session (17.4): the battery's march while the TZM is away is not its march: no order to it, no «к маршу готов» from the roads") {
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(QuietSupplyMission(3.0, def, console));
    ScenarioRunner r(std::move(def), std::move(console));
    while (!r.Finished() && r.Time() < 600.0) r.Step(0.5);
    const Battery::Vehicle* tzm = r.GetBattery()->Find("TZM");
    SC_EXPECT(tzm != nullptr && tzm->away);
    if (tzm == nullptr || !tzm->away) return;
    BatteryOrder o;
    o.kind = BatteryOrder::Kind::March;
    const Vec3 at = r.GetBattery()->Vehicles().front().position;
    o.route = {at, {at.x + 2000.0, at.y, at.z}};
    SC_EXPECT(r.OrderBattery(o));
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    int march = -1;  // the march's order (the TZM is told the new place after it, an order of its own)
    for (std::size_t i = 0; net != nullptr && i < net->Book().Orders().size(); ++i) march = net->Book().Orders()[i].kind == "march" ? static_cast<int>(i) : march;
    while (!r.Finished() && r.Time() < 900.0) r.Step(0.5);
    SC_EXPECT(march >= 0);
    bool others = false;
    std::string tzm_call = "TZM";
    for (const command::OrderVehicle& c : net->Vehicles()) {
        others = others || (c.vehicle != "TZM" && !c.seats && net->Heard(march, c.vehicle));
        if (c.vehicle == "TZM") tzm_call = c.callsign;
    }
    SC_EXPECT(others && !net->Heard(march, "TZM"));
    bool ready_from_tzm = false;
    for (const DebriefEntry& x : r.Log().Entries()) {
        ready_from_tzm = ready_from_tzm || (x.who == tzm_call && x.detail.find("аршу готов") != std::string::npos);
    }
    SC_EXPECT(!ready_from_tzm);
    tzm = r.GetBattery()->Find("TZM");
    SC_EXPECT(tzm != nullptr && tzm->away && !tzm->absent);
}

SC_TEST("mission session (O3): the Osa beside the post is refuelled by the post's battery, from its ATZ, not the TZM") {
    campaign::MissionSessionDef d;
    d.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    d.briefings = "campaign/briefings.json";
    d.osa_scenario = kData + "/scenarios/osa_mission_cover.json";
    d.osa_callsign = "21";
    d.hours = 4.0;
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(d, kData, &e));
    if (s.Osa() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    ScenarioRunner& post = s.Runner();
    ScenarioRunner& osa = *s.Osa();
    const FuelModel* fuel = osa.Fuel();
    SC_EXPECT(fuel != nullptr);
    if (fuel == nullptr) return;
    // The turbine burns the tank to its reserve; the commander asks; a service vehicle of the post's battery comes.
    bool asked = false, refilled = false, served_by_post = false;
    double missiles_before = -1.0;
    std::string server;
    while (post.Time() < 4.0 * 3600.0 && !post.Finished() && !refilled) {
        s.Step(0.5);
        asked = asked || fuel->Requested();
        for (const Battery::Vehicle& v : post.GetBattery()->Vehicles()) {
            if (v.serving == "21" && v.service == Battery::Service::Refuel) {
                served_by_post = true;
                server = v.def.id;
                if (missiles_before < 0.0 && v.def.kind == BatteryVehicleKind::Reload) missiles_before = v.stock;
            }
        }
        refilled = asked && fuel->LevelL() >= fuel->TankL() - 1e-6;
    }
    std::printf("    asked %d, served by the post's %s, refilled %d at %.0f s\n", asked ? 1 : 0, server.c_str(), refilled ? 1 : 0, post.Time());
    SC_EXPECT(asked && served_by_post && refilled);
    SC_EXPECT(server == "ATZ");  // the fuel truck, while it has a launcher's refuel aboard (the TZM only without one)
    // The Osa's own scenario's TZM never left.
    for (const Battery::Vehicle& v : osa.GetBattery()->Vehicles()) SC_EXPECT(v.serving.empty());
    const Battery::Vehicle* by = post.GetBattery()->Find(server);
    SC_EXPECT(by != nullptr);
    if (by != nullptr && by->def.kind == BatteryVehicleKind::Reload) {
        SC_EXPECT_NEAR(by->stock, missiles_before, 1e-9);  // its missiles untouched
        SC_EXPECT(by->fuel_l < 600.0 - 100.0);             // its own fuel handed over
    }
    if (by != nullptr && by->def.kind == BatteryVehicleKind::Fuel) {
        SC_EXPECT(by->stock < post.GetBattery()->Tactics().fuel_truck_capacity_l - 100.0);  // its load handed over
    }
    if (const Battery::Vehicle* tzm = post.GetBattery()->Find("TZM")) {
        SC_EXPECT_NEAR(tzm->fuel_l, post.GetBattery()->Tactics().tzm_fuel_l, 1e-9);  // the TZM's fuel untouched
    }
    // The crew saw it come alongside.
    bool seen = false;
    for (const DebriefEntry& en : osa.Log().Entries()) seen = seen || (en.who == server && en.detail.find("alongside 21") != std::string::npos);
    SC_EXPECT(seen);
}

SC_TEST("mission session (O3): the launchers answer on the battery net in turn, and the radiotelephonist writes every read-back") {
    campaign::MissionSessionDef d;
    d.scenario = kData + "/scenarios/pu12m_mission_cover.json";
    campaign::MissionSession s;
    std::string e;
    SC_EXPECT(s.Start(d, kData, &e));
    ScenarioRunner& r = s.Runner();
    const command::BatteryOrderNet* net = r.GetBatteryOrders();
    SC_EXPECT(net != nullptr);
    if (net == nullptr) return;
    // Every word on the net as it is spoken (its end): one speaker at a time, the pause between them.
    std::map<std::string, double> last;
    std::vector<double> spoken;
    while (r.Time() < 3600.0 && !r.Finished()) {
        s.Step(0.2);
        for (const char* v : {"21", "22", "23", "24", "TZM", "ATZ"}) {
            const command::BatteryOrderNet::Word* w = net->LastFrom(v);
            if (w == nullptr || w->mean != "radio_voice") continue;
            auto it = last.find(v);
            if (it != last.end() && std::fabs(it->second - w->t) < 1e-9) continue;
            last[v] = w->t;
            spoken.push_back(w->t);
        }
    }
    std::sort(spoken.begin(), spoken.end());
    const double turn = net->Def().say_s + net->Def().turn_gap_s;
    int overlapping = 0;
    for (std::size_t i = 1; i < spoken.size(); ++i) overlapping += spoken[i] - spoken[i - 1] < turn - 1e-6 ? 1 : 0;
    std::printf("    %zu replies on the net, %d on top of another\n", spoken.size(), overlapping);
    SC_EXPECT(spoken.size() >= 5);
    SC_EXPECT(overlapping == 0);
    // Nobody is called again for an answer still waiting its turn on the net.
    int again = 0;
    for (const command::BatteryOrderRecord& o : net->Book().Orders()) {
        for (const command::OrderLeg& l : o.to) again += l.mean == "radio_voice" && l.sent.size() > 1 ? 1 : 0;
    }
    // What reached the commander is on the journal's page: every read-back and report he heard written (in the short
    // form when others wait behind it), every report logged.
    int replies = 0, written = 0, brief = 0;
    for (const DebriefEntry& en : r.Log().Entries()) {
        if (en.what != "battery order") continue;
        for (const char* w : {"repeated back", "reported", "cannot"}) replies += en.detail.rfind(w, 0) == 0 ? 1 : 0;
    }
    for (const RadioJournalEntry& j : r.Journal().Written()) {
        if (j.from == "Battery commander") continue;
        for (const char* v : {"21", "22", "23", "24", "TZM", "ATZ"}) written += j.from == v ? 1 : 0;
        brief += j.brief ? 1 : 0;
    }
    int reported = 0, logged = 0;
    for (const command::BatteryOrderRecord& o : net->Book().Orders()) {
        for (const command::OrderLeg& l : o.to) {
            if (!l.Has(command::OrderStep::Reported)) continue;
            ++reported;
            logged += l.Has(command::OrderStep::Logged) ? 1 : 0;
        }
    }
    std::printf("    called again %d; %d of %d replies written (%d short); %d of %d reports logged; %d lines lost unwritten\n", again,
                written, replies, brief, logged, reported, r.Journal().Forgotten());
    SC_EXPECT(again == 0);
    SC_EXPECT(replies >= 10 && written == replies && brief > 0);
    SC_EXPECT(reported >= 5 && logged == reported);
}
