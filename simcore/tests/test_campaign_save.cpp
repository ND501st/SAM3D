// The game's campaign saved at its seams and resumed (track O, O1): simcore/campaign/battery_state.hpp,
// simcore/campaign/campaign_save.hpp and MissionSession's resume path.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

const Battery::Vehicle* FindVehicle(const ScenarioRunner& r, const std::string& id) {
    const Battery* b = r.GetBattery();
    return b != nullptr ? b->Find(id) : nullptr;
}

}  // namespace

SC_TEST("campaign save (O1): a task written in its file's format reads back to the same order") {
    campaign::BatteryTask t;
    std::string e;
    SC_EXPECT(campaign::LoadBatteryTask(kData, "campaign/tasks/bty21_cover_bridges.json", t, &e));
    t.own_air.zones.push_back(command::OwnAirZone{});
    t.own_air.zones.back().id = "test_zone";
    t.own_air.zones.back().path = {Vec3{1000.0, 2000.0, 0.0}, Vec3{-500.0, 7000.0, 0.0}};
    t.own_air.present = true;
    std::ostringstream s;
    airwar::jsonb::Write(s, campaign::TaskJsonValue(t), 1, 0, 17);
    campaign::BatteryTask back;
    SC_EXPECT(campaign::LoadBatteryTaskJson(s.str(), back, &e));
    const auto clock = [](double t_s) { return std::to_string(static_cast<int>(t_s)); };
    const auto place = [](const std::string& id) { return id; };
    // The paper the battery commander holds is the same paper.
    SC_EXPECT(campaign::TaskDocument(t, 60.0, clock, place) == campaign::TaskDocument(back, 60.0, clock, place));
    SC_EXPECT(back.id == t.id && back.main == t.main && back.sectors.size() == t.sectors.size() && back.ready_in_s == t.ready_in_s);
    SC_EXPECT(back.own_air.zones.size() == t.own_air.zones.size() && back.own_air.zones.back().path.size() == 2);
    SC_EXPECT(back.own_air.Words() == t.own_air.Words());
}

SC_TEST("campaign save (O1): a held task is ready from the start; its sectors are set and nobody gives it again") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    if (!def.has_task) return;
    campaign::BatteryState st;
    st.present = true;
    st.local_h = 21.5;
    st.day_of_year = def.clock.day_of_year + 1;
    st.own = def.unit_position + Vec3{500.0, 0.0, 0.0};
    st.has_task = true;
    st.task = def.task;
    st.task_ready = true;
    for (const BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.own) continue;
        campaign::SavedVehicle sv;
        sv.id = v.id;
        sv.position = v.start + Vec3{100.0, 200.0, 0.0};
        if (v.kind == BatteryVehicleKind::Launcher) sv.missiles = 3;
        st.vehicles.push_back(sv);
    }
    campaign::ApplyBatteryState(def, st);
    SC_EXPECT(def.task_held && def.has_task);
    SC_EXPECT_NEAR(def.clock.start_local_h, 21.5, 1e-9);
    SC_EXPECT_NEAR(def.clock_start_s, 21.5 * 3600.0, 1e-6);
    ScenarioRunner r(std::move(def), std::move(console));
    for (int i = 0; i < 300; ++i) r.Step(0.1);  // 30 s: past the first steps, short of the scenario's own task time
    SC_EXPECT(r.TaskReceivedS() >= 0.0 && r.TaskReceivedS() < 1.0);
    SC_EXPECT(r.TaskReadyS() >= 0.0 && r.TaskReadyS() < 1.0);
    SC_EXPECT(r.TaskSectorsSet() == static_cast<int>(r.Task().sectors.size()));
    // Nobody said the task on the regiment's net: its order book has no task in it.
    int tasks = 0;
    if (const command::BatteryOrderNet* reg = r.GetRegimentOrders()) {
        for (const command::BatteryOrderRecord& o : reg->Book().Orders()) tasks += o.kind == "task" ? 1 : 0;
    }
    SC_EXPECT(tasks == 0);
    // Each launcher where it was saved, with the missiles it had.
    for (const campaign::SavedVehicle& sv : st.vehicles) {
        const Battery::Vehicle* v = FindVehicle(r, sv.id);
        SC_EXPECT(v != nullptr);
        if (v == nullptr) continue;
        SC_EXPECT(std::hypot(v->position.x - sv.position.x, v->position.y - sv.position.y) < 1.0);
        if (sv.missiles < 0) continue;
        for (const BatteryFire::Shooter& sh : r.GetBatteryFire()->Shooters()) {
            if (sh.callsign == sv.id) SC_EXPECT(sh.missiles == 3);
        }
    }
}

SC_TEST("campaign save (O1): a save from before the battery had its ATZ: the ATZ joins it beside the TZM as saved, full") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def, console, &e));
    campaign::BatteryState st;
    st.present = true;
    st.local_h = 21.5;
    st.day_of_year = def.clock.day_of_year + 1;
    st.own = def.unit_position + Vec3{3000.0, 1000.0, 0.0};
    Vec3 tzm_at;
    for (const BatteryVehicleDef& v : def.battery_vehicles) {
        if (v.own || v.kind == BatteryVehicleKind::Fuel) continue;  // the old save has no ATZ
        campaign::SavedVehicle sv;
        sv.id = v.id;
        sv.position = v.start + Vec3{3000.0, 1000.0, 0.0};
        if (v.kind == BatteryVehicleKind::Reload) {
            sv.stock = 7.0;
            tzm_at = sv.position;
        }
        st.vehicles.push_back(sv);
    }
    campaign::ApplyBatteryState(def, st);
    ScenarioRunner r(std::move(def), std::move(console));
    const Battery::Vehicle* atz = FindVehicle(r, "ATZ");
    const Battery::Vehicle* tzm = FindVehicle(r, "TZM");
    SC_EXPECT(atz != nullptr && tzm != nullptr);
    if (atz == nullptr || tzm == nullptr) return;
    const double off = std::hypot(atz->position.x - tzm_at.x, atz->position.y - tzm_at.y);
    std::printf("    the ATZ %.0f m from the TZM as saved, %.0f l aboard\n", off, atz->stock);
    SC_EXPECT_NEAR(off, campaign::kUnsavedBesideM, 1.0);
    SC_EXPECT_NEAR(atz->stock, r.GetBattery()->Tactics().fuel_truck_capacity_l, 1e-9);
    SC_EXPECT_NEAR(tzm->stock, 7.0, 1e-9);
    // A save that has it keeps what it had.
    campaign::BatteryState again = st;
    campaign::SavedVehicle a;
    a.id = "ATZ";
    a.position = tzm_at + Vec3{0.0, 200.0, 0.0};
    a.stock = 1234.0;
    again.vehicles.push_back(a);
    ScenarioDef def2;
    ConsoleData console2;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_cover.json", kData, def2, console2, &e));
    campaign::ApplyBatteryState(def2, again);
    ScenarioRunner r2(std::move(def2), std::move(console2));
    atz = FindVehicle(r2, "ATZ");
    SC_EXPECT(atz != nullptr && std::hypot(atz->position.x - a.position.x, atz->position.y - a.position.y) < 1.0);
    if (atz != nullptr) SC_EXPECT_NEAR(atz->stock, 1234.0, 1e-9);
}

SC_TEST("campaign save (O1): the rebels' campaign saved in the evening comes back to the same war, battery and hour") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "rebels", kData, "battery_commander", md, header, &e));
    SC_EXPECT(!campaign::NewCampaign(cd, "martians", kData, "battery_commander", md, header, &e) && e.find("martians") != std::string::npos);
    SC_EXPECT(campaign::NewCampaign(cd, "rebels", kData, "battery_commander", md, header, &e));
    campaign::MissionSession a;
    SC_EXPECT(a.Start(md, kData, &e));
    if (a.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    // The war's first evening: the session starts at the regiment's 19:00 briefing, and the first seam is taken there.
    campaign::MissionSession::Seam seam;
    for (int i = 0; i < 1200 && a.SeamsTaken() == 0; ++i) a.Step(0.1);
    SC_EXPECT(a.SeamsTaken() == 1 && a.TakeSeam(seam) && seam.kind == "briefing");
    SC_EXPECT(!a.TakeSeam(seam));  // once
    // On to 21:30: the battery at its new position by the bridges and ready there; saved then (as a seam is).
    while (a.Runner().Time() < 2.5 * 3600.0) a.Step(0.1);
    SC_EXPECT(a.Runner().TaskReadyS() >= 0.0);
    SC_EXPECT(a.Campaign()->Posture().field_program);
    SC_EXPECT(a.Campaign()->Positions().plots.size()>1);
    SC_EXPECT(a.Runner().OrderedWorks()>1);
    SC_EXPECT(a.Osa() && a.Osa()->Party().off_watch && !a.Runner().Party().off_watch);
    if (a.Osa() && !a.Osa()->SectorCards().empty()) {
        SC_EXPECT(a.Campaign()->Posture().field_order==a.Osa()->SectorCards().front().work_limit);
        SC_EXPECT(a.Osa()->Party().roster.find("22 on watch")!=std::string::npos);
    }
    SC_EXPECT(!a.Runner().LocalPositions().stands.empty());
    SC_EXPECT(!a.Runner().Positions().received.empty());
    SC_EXPECT(a.Osa() && !a.Osa()->SectorCards().empty() && !a.Osa()->SectorCards().front().field_instruction.empty());
    seam.air_war = airwar::SaveCampaignJson(*a.Campaign(), a.TheatreFile(), a.FactionFile());
    seam.battery = a.BatteryNow();
    const campaign::CampaignSave saved = campaign::SaveOfSeam(header, a, seam);
    SC_EXPECT(saved.label.find("Day 1, 21:") == 0);
    campaign::CampaignSave loaded;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(saved), loaded, &e));
    SC_EXPECT(loaded.battery.task_ready && loaded.battery.has_task && loaded.battery.task.id == a.Runner().Task().id);
    // Resumed: the war replayed to the hour it was saved at, its actions the same; the session's clock that hour.
    campaign::MissionSession b;
    SC_EXPECT(b.Start(campaign::ResumeCampaign(loaded, kData), kData, &e));
    if (b.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    SC_EXPECT_NEAR(b.Campaign()->Now(), a.Campaign()->Now(), 1e-9);
    SC_EXPECT(b.Campaign()->Actions().size() == a.Campaign()->Actions().size());
    SC_EXPECT(b.Campaign()->Packages().size() == a.Campaign()->Packages().size());
    const auto& before=a.Campaign()->Positions();
    const auto& after=b.Campaign()->Positions();
    SC_EXPECT(before.plots.size()==after.plots.size());
    const auto& routes=a.Campaign()->Engineering();
    const auto& resumed=b.Campaign()->Engineering();
    SC_EXPECT(!routes.yards.empty() && resumed.yards.size()==routes.yards.size());
    int shipped=0;
    for (std::size_t i=0;i<std::min(routes.yards.size(),resumed.yards.size());++i) {
        SC_EXPECT(routes.yards[i].stores==resumed.yards[i].stores);
        SC_EXPECT(routes.yards[i].vehicles==resumed.yards[i].vehicles);
        shipped+=routes.yards[i].issued;
    }
    SC_EXPECT(shipped>0);
    for (std::size_t i=0;i<std::min(routes.trips.size(),resumed.trips.size());++i) {
        SC_EXPECT(routes.trips[i].aboard==resumed.trips[i].aboard);
        SC_EXPECT_NEAR(routes.trips[i].along,resumed.trips[i].along,1.e-5);
    }
    SC_EXPECT(a.Runner().Positions().received==b.Runner().Positions().received);
    SC_EXPECT(a.Runner().Positions().stands.size()==b.Runner().Positions().stands.size());
    for (std::size_t i=0;i<std::min(before.plots.size(),after.plots.size());++i) {
        SC_EXPECT(before.plots[i].holder==after.plots[i].holder);
        SC_EXPECT_NEAR(before.plots[i].hours,after.plots[i].hours,1e-6);
    }
    SC_EXPECT_NEAR(b.CampaignHourAtStart(), a.Campaign()->Now(), 1e-9);
    SC_EXPECT_NEAR(b.Runner().Def().clock.start_local_h, loaded.battery.local_h, 1e-9);
    // The battery where it stood, holding its task, ready; the campaign has it there.
    for (int i = 0; i < 20; ++i) b.Step(0.1);
    SC_EXPECT(b.Runner().TaskReadyS() >= 0.0 && b.Runner().TaskReadyS() < 1.0);
    for (const campaign::SavedVehicle& sv : loaded.battery.vehicles) {
        const Battery::Vehicle* v = FindVehicle(b.Runner(), sv.id);
        SC_EXPECT(v != nullptr && std::hypot(v->position.x - sv.position.x, v->position.y - sv.position.y) < 1.0);
    }
    SC_EXPECT(b.BatteryNow().at == a.BatteryNow().at);
    // And the war goes on from there, its next hour advanced in the session.
    while (b.Runner().Time() < 3600.0) b.Step(0.1);
    SC_EXPECT(b.Campaign()->Now() > a.Campaign()->Now() + 0.9);
}

SC_TEST("campaign save (O1): a task given in the day is a seam at its start; loaded, it is given again with its ready-by kept") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "rebels", kData, "battery_commander", md, header, &e));
    campaign::MissionSession a;
    SC_EXPECT(a.Start(md, kData, &e));
    if (a.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    campaign::MissionSession::Seam seam;
    while (a.Runner().Time() < 2.5 * 3600.0) {
        a.Step(0.1);
        a.TakeSeam(seam);  // the briefing's, as the game takes it
    }
    SC_EXPECT(a.Runner().TaskReadyS() >= 0.0);
    const int before = a.SeamsTaken();
    // The regiment moves the battery to its reserve position (a task given in the day, here by the test).
    campaign::BatteryTask t = a.Runner().Task();
    SC_EXPECT(!t.reserve.empty());
    if (t.reserve.empty()) return;
    std::swap(t.main, t.reserve[0]);
    t.id = "bty21_to_reserve_test";
    t.ready_in_s = 5400.0;
    t.lasts_s = -1.0;
    const double given = a.Runner().Time();
    SC_EXPECT(a.Runner().GiveTask(t, "radio", &e));
    bool taken = false;
    while (!taken && a.Runner().Time() < given + 3600.0) {
        a.Step(0.1);
        taken = a.TakeSeam(seam);
    }
    SC_EXPECT(taken && seam.kind == "task" && a.SeamsTaken() == before + 1);
    if (!taken) return;
    SC_EXPECT(seam.battery.has_task && seam.battery.task.id == t.id && !seam.battery.task_ready);
    // Its time to ready is what was left of it, less the minute before it is given again.
    const double gone = seam.at_s - given;
    SC_EXPECT_NEAR(seam.battery.task.ready_in_s, 5400.0 - gone - campaign::kTaskGivenAgainS, 1e-6);
    const campaign::CampaignSave saved = campaign::SaveOfSeam(header, a, seam);
    SC_EXPECT(saved.kind == "task" && saved.label.find(", a new task") != std::string::npos);
    campaign::CampaignSave loaded;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(saved), loaded, &e));
    SC_EXPECT(loaded.kind == "task" && loaded.battery.task.id == t.id);
    // Loaded: no briefing held, the task given again a minute in, and ready by the hour the regiment set.
    campaign::MissionSession b;
    SC_EXPECT(b.Start(campaign::ResumeCampaign(loaded, kData), kData, &e));
    if (b.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    while (b.Runner().TaskReceivedS() < 0.0 && b.Runner().Time() < 1800.0) b.Step(0.1);
    SC_EXPECT(b.Runner().TaskReceivedS() >= campaign::kTaskGivenAgainS && b.Runner().Task().id == t.id);
    const double ready_by_a_h = a.CampaignHourAtStart() + (given + 5400.0) / 3600.0;
    const double ready_by_b_h = b.CampaignHourAtStart() + b.Runner().TaskPlan().ready_by_s / 3600.0;
    SC_EXPECT_NEAR(ready_by_b_h, ready_by_a_h, 1.0 / 60.0);
    // The loaded session's own start is no seam; the briefing's comes in the evening.
    SC_EXPECT(b.SeamsTaken() == 0);
}

SC_TEST("campaign save (O7): the rest place's post that relays by its line is carried by the save") {
    campaign::CampaignSave s;
    s.kind = "task";
    s.adversary = "rebels";
    s.mission = "scenarios/pu12m_mission_cover.json";
    s.air_war = "{}";
    s.battery.present = true;
    s.battery.relay_place = "lazne_rest";
    s.battery.relay_via = "the regiment's deputy commander for the rear";
    campaign::CampaignSave back;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s), back, &e));
    SC_EXPECT(back.battery.relay_place == s.battery.relay_place && back.battery.relay_via == s.battery.relay_via);
    campaign::BatteryState none;
    none.present = true;
    s.battery = none;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s), back, &e));
    SC_EXPECT(back.battery.relay_place.empty() && back.battery.relay_via.empty());
}

SC_TEST("crew needs (19.2): sleep owed, meals and the night, by hand: what they multiply the crews' work by") {
    campaign::NeedsRules r;
    std::string e;
    SC_EXPECT(campaign::LoadNeedsRules(kData, "gameplay/crew_needs.json", r, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    // From reveille at 05:00, rested and unfed, to 21:00: 16 h awake, fed at 07, 13 and 19, owed 16 h x 7/24.
    campaign::CrewNeeds n{0.0, 0.0, 0.0, false, 0.7};
    campaign::LiveThrough(n, r, 5.0, 21.0, false);
    SC_EXPECT_NEAR(n.awake_h, 16.0, 1e-9);
    SC_EXPECT_NEAR(n.since_meal_h, 2.0, 1e-9);
    SC_EXPECT_NEAR(n.debt_h, 16.0 * 7.0 / 24.0, 1e-9);
    SC_EXPECT_NEAR(campaign::NeedsFactor(n, r, 21.0), 1.0, 1e-9);  // an ordinary day's owed sleep slows nobody
    // Then the night's window (22-05) asleep: awake again from 05, the debt paid down by 7 h x 0.85.
    campaign::LiveThrough(n, r, 21.0, 29.0, false);
    SC_EXPECT_NEAR(n.awake_h, 0.0, 1e-9);
    const double owed = 16.0 * 7.0 / 24.0 + 8.0 * 7.0 / 24.0 - 7.0 * 0.85;
    SC_EXPECT_NEAR(n.debt_h, owed, 1e-9);
    // A raid at 02:00 costs an hour of the night (10 h owed, so that neither night pays it all off).
    campaign::CrewNeeds a = campaign::CrewNeeds{0.0, 10.0, 0.0, false, 0.7}, b = a;
    campaign::LiveThrough(a, r, 22.0, 29.0, false);
    campaign::LiveThrough(b, r, 22.0, 29.0, false, {26.0});
    SC_EXPECT_NEAR(b.debt_h - a.debt_h, 0.85, 1e-9);
    // Rest moved to the day (the enemy by night): asleep 09-16 at 0.6 of its worth, awake the night.
    campaign::CrewNeeds day{0.0, 3.0, 0.0, true, 0.7};
    campaign::LiveThrough(day, r, 5.0, 29.0, false);
    SC_EXPECT_NEAR(day.debt_h, 3.0 + 24.0 * 7.0 / 24.0 - 7.0 * 0.6, 1e-9);
    SC_EXPECT_NEAR(day.awake_h, 13.0, 1e-9);        // up since 16:00
    SC_EXPECT_NEAR(day.since_meal_h, 6.0, 1e-9);    // fed at 16 and 23, not at the sleepers' 13
    // On duty all night and day: 30 h awake, no sleep; at 04:00 the body's low: slower, up to the cap.
    // Morale: two vehicles lost and five raids near: 0.7 - 0.3 - 0.05 = 0.35, under the 0.5 it starts to slow at; a kill lifts
    // it; a day heals 0.05 of what is lost.
    campaign::CrewNeeds m;
    campaign::MoraleEvents(m, r, 5, 2, 0);
    SC_EXPECT_NEAR(m.morale, 0.35, 1e-9);
    SC_EXPECT_NEAR(campaign::NeedsFactor(campaign::CrewNeeds{0.0, 0.0, 0.0, false, 0.35}, r, 12.0), 1.0 + 0.15 * 0.6, 1e-9);
    SC_EXPECT(campaign::NeedsWords(m, r).find("shaken") != std::string::npos);
    campaign::MoraleEvents(m, r, 0, 0, 1);
    SC_EXPECT_NEAR(m.morale, 0.4, 1e-9);
    campaign::LiveThrough(m, r, 5.0, 29.0, false);
    SC_EXPECT_NEAR(m.morale, 0.45, 1e-9);
    campaign::CrewNeeds d{0.0, 0.0, 0.0, false, 0.7};
    campaign::LiveThrough(d, r, 5.0, 35.0, true);
    SC_EXPECT_NEAR(d.awake_h, 30.0, 1e-9);
    const double f = 1.0 + (30.0 - 16.0) * 0.04 + (30.0 * 7.0 / 24.0 - 5.5) * 0.03 + std::max(0.0, d.since_meal_h - 6.0) * 0.02;
    SC_EXPECT_NEAR(campaign::NeedsFactor(d, r, 35.0), std::min(2.0, f), 1e-9);
    SC_EXPECT(campaign::NeedsFactor(d, r, 28.0) > campaign::NeedsFactor(d, r, 35.0));  // the low hours
    SC_EXPECT(campaign::NeedsWords(d, r).find("awake 30 h") == 0 && campaign::NeedsWords(campaign::CrewNeeds(), r).empty());
}

SC_TEST("crew needs (19.2): the campaign's session carries them, slows the crews by them and saves them") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    SC_EXPECT(cd.needs == "gameplay/crew_needs.json");
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "rebels", kData, "battery_commander", md, header, &e));
    SC_EXPECT(md.needs == cd.needs && header.needs == cd.needs);
    campaign::MissionSession a;
    SC_EXPECT(a.Start(md, kData, &e));
    if (a.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    SC_EXPECT(a.NeedsOn() && a.Runner().NeedsFactor() >= 1.0);
    const double awake0 = a.Needs().awake_h;
    SC_EXPECT(awake0 > 0.0);  // awake since the morning's reveille
    for (int i = 0; i < 1200; ++i) a.Step(0.5);
    const campaign::BatteryState s = a.BatteryNow();
    SC_EXPECT(s.has_needs && s.needs.awake_h >= awake0);
    // A save from a tired evening: the resumed crews slower, the save read back.
    campaign::CampaignSave saved = header;
    saved.battery = s;
    saved.battery.needs.debt_h = 20.0;
    saved.kind = "briefing";
    saved.adversary = "rebels";
    saved.air_war = airwar::SaveCampaignJson(*a.Campaign(), a.TheatreFile(), a.FactionFile());
    campaign::CampaignSave loaded;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(saved), loaded, &e));
    SC_EXPECT(loaded.needs == cd.needs && loaded.battery.has_needs);
    SC_EXPECT_NEAR(loaded.battery.needs.debt_h, 20.0, 1e-9);
    // Resumed tired: the crews slowed, and a vehicle commander says so on the battery net (heard, not shown).
    campaign::MissionSession b;
    SC_EXPECT(b.Start(campaign::ResumeCampaign(loaded, kData), kData, &e));
    if (b.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    SC_EXPECT(b.Runner().NeedsFactor() > 1.0 && b.TiredReports() == 1);
    b.Step(0.1);  // the launchers' crews too, once the battery's fire is up
    SC_EXPECT(b.Runner().GetBatteryFire() == nullptr || b.Runner().GetBatteryFire()->NeedsFactor() == b.Runner().NeedsFactor());
    bool heard = false;
    for (int i = 0; i < 1200 && !heard; ++i) {
        b.Step(0.1);
        for (const ScenarioRunner::RadioMessage& x : b.Runner().RadioLog()) heard = heard || (x.net == "battery net" && x.text.find("Expect slower work") != std::string::npos);
    }
    SC_EXPECT(heard);
}

SC_TEST("crew experience (19.4): the battery's crews rise a class for every three aircraft it downs, in the campaign's session") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "rebels", kData, "battery_commander", md, header, &e));
    campaign::MissionSession a;
    SC_EXPECT(a.Start(md, kData, &e));
    if (a.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    const std::vector<ScenarioCrew> own = a.Runner().Def().crew;
    SC_EXPECT(!own.empty() && a.Runner().CrewExperience() == 0);
    a.MutableCampaign()->SetCrewTier("class1");  // one step above the class2 the battery starts at
    a.Step(0.1);
    SC_EXPECT(a.Runner().CrewExperience() == 1);
    bool raised = false;
    for (std::size_t i = 0; i < own.size(); ++i) {
        if (own[i].skill == "class2") raised = raised || a.Runner().Def().crew[i].skill == "class1";
        if (own[i].skill == "class3") raised = raised || a.Runner().Def().crew[i].skill == "class2";
    }
    SC_EXPECT(raised);
    a.Runner().SetCrewExperience(9);
    SC_EXPECT(a.Runner().CrewExperience() == 4);
    for (const ScenarioCrew& c : a.Runner().Def().crew) SC_EXPECT(c.skill.empty() || c.skill == "master");
    a.Step(0.1);  // the battery's fire up: the launchers' crews quicker with it
    a.Runner().SetCrewExperience(2);
    SC_EXPECT(a.Runner().GetBatteryFire() == nullptr || a.Runner().GetBatteryFire()->Shooters().empty() ||
              a.Runner().GetBatteryFire()->Shooters().front().time_scale < 1.0);
    a.Runner().SetCrewExperience(0);
    for (std::size_t i = 0; i < own.size(); ++i) SC_EXPECT(a.Runner().Def().crew[i].skill == own[i].skill);
}

SC_TEST("earthworks: a move detaches the position, permits a different team and cannot duplicate one bay") {
    using namespace works;
    Register ground;
    ground.teams.resize(3);
    const Vec3 place{123.,456.,0.};
    ground.Inspect(0,place,true,1.);
    SC_EXPECT(!ground.Work(0,"battery",1.,.1,Design::Bay,true));
    auto p=ground.Work(0,"battery",2.,1.,Design::Bay,true);
    SC_EXPECT(p && !p->Ready() && p->hours==1.);
    ground.Work(0,"battery",3.,1.,Design::Bay,false);
    SC_EXPECT(ground.teams[0].stock==2 && ground.plots[0].hours==1.);
    ground.Inspect(0,place,false,3.);
    ground.Inspect(1,place,true,3.);
    p=ground.Work(1,"armour",5.,2.,Design::Bay,true);
    SC_EXPECT(p && p->Ready() && p->holder=="armour" && ground.teams[1].stock==4);
    SC_EXPECT(ground.teams[1].Rate()>1. && ground.teams[0].Rate()==1.);
    ground.Inspect(1,place,false,5.);
    ground.Mail(5.1);
    SC_EXPECT(ground.Offered(place,100.)<0);
    ground.Mail(5.6);
    SC_EXPECT(ground.Offered(place,100.)==0);
    ground.Inspect(2,place,true,6.);
    ground.Inspect(0,place,true,6.);
    p=ground.Work(2,"equipment",6.3,.3,Design::None,false);
    SC_EXPECT(p && p->Ready() && p->holder=="equipment");
    SC_EXPECT(!ground.Work(0,"battery",6.3,.3,Design::Bay,true));
    SC_EXPECT(ground.plots.size()==1);
    SC_EXPECT(Choose(24.,4,false,true)==Design::None && Choose(.5,4,false,false)==Design::None);
    SC_EXPECT(Choose(24.,0,false,false)==Design::Scrape);
    SC_EXPECT(Spec(Design::Screen).visible<Spec(Design::Bay).visible);
    SC_EXPECT(Spec(Design::Screen).exposed>Spec(Design::Bay).exposed);
}

SC_TEST("earthworks: condition at the site versus delayed and ageing picture") {
    airwar::ObjectState st;
    st.cover=.45; st.screen=.3;
    SC_EXPECT_NEAR(st.LossShare(),.55,1e-6);
    SC_EXPECT_NEAR(st.SeenShare(),.70,1e-6);
    st.pos.x=40.;
    SC_EXPECT(st.LossShare()==1. && st.SeenShare()==1.);
    airwar::IntelPicture intel;
    airwar::IntelReport report;
    report.object_id="site";
    report.source=airwar::IntelSource::AirRecce;
    report.photo_cover=.45;
    report.observed_h=3.; report.arrive_h=5.;
    intel.Queue(report);
    intel.Deliver(4.,1.);
    SC_EXPECT(!intel.Find("site"));
    intel.Deliver(5.,1.);
    SC_EXPECT(intel.Find("site"));
    if (!intel.Find("site")) return;
    SC_EXPECT_NEAR(intel.Find("site")->ReportedCover(5.),.375,1e-6);
    report.photo_cover=.1; report.observed_h=2.; report.arrive_h=6.;
    intel.Queue(report);
    intel.Deliver(6.,1.);
    SC_EXPECT_NEAR(intel.Find("site")->ReportedCover(6.),.3375,1e-6);
    SC_EXPECT(intel.Find("site")->ReportedCover(15.)==0.);
}

SC_TEST("earthworks: the ground and the regiment return round trip independently") {
    campaign::CampaignSave s;
    s.kind="task"; s.adversary="rebels"; s.mission="scenarios/pu12m_mission_cover.json"; s.air_war="{}";
    s.battery.present=true;
    auto& book=s.battery.field_record;
    FieldSite cut;
    cut.marked=true; cut.joint=true; cut.holder="old";
    cut.frame.origin={23.,24.,0.};
    cut.dig_s=cut.dig_time; cut.roof_s=cut.roof_time; cut.broken=2; cut.reissue=true;
    book.File(cut);
    book.File(cut);
    book.stands.push_back({{12.,15.,0.},30.,.4,.2,3});
    book.received_h=1.;
    book.used=3;
    book.farm.cached=true;
    book.stands.front().dug=.5;
    WatchRest::Person nap;
    nap.seat="driver"; nap.debt_h=8.; nap.place=WatchRest::Place::Chair;
    nap.Advance(900.,7.,.85);
    s.battery.osa_sleep.people.push_back(nap);
    book.received="Last reported intact";
    campaign::CampaignSave back;
    std::string err;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s),back,&err));
    auto& saved=back.battery.field_record;
    SC_EXPECT(saved.vacant.size()==1 && saved.stands.size()==1);
    SC_EXPECT(saved.farm.cached && !saved.farm.carried && !saved.farm.office);
    SC_EXPECT(saved.used==3 && !saved.stands.empty() && saved.stands.front().dug==.5);
    const auto* driver=back.battery.osa_sleep.Get("driver");
    SC_EXPECT(driver && driver->chair_s==900. && !driver->Sleeping() && driver->cooldown_s>0.);
    if (driver) SC_EXPECT_NEAR(driver->credited_s,312.,1.e-5);
    SC_EXPECT(saved.Summary(6.).find("stale")!=std::string::npos);
    SC_EXPECT(saved.Summary(6.).find("intact")!=std::string::npos);
    FieldSite other;
    SC_EXPECT(!saved.Find({300.,0.,0.},other));
    SC_EXPECT(saved.Find({0.,0.,0.},other) && other.Pit() && other.broken==2 && other.holder.empty() && !other.joint);
    SC_EXPECT(saved.vacant.empty());
}

SC_TEST("watch: relief requires a recent ready report from somebody else on this order") {
    using Session=campaign::MissionSession;
    Battery::Vehicle member;
    member.deployed=true;
    member.position={1700.,0.,0.};
    SC_EXPECT(Session::WithBattery(&member));
    member.detached=true;
    SC_EXPECT(!Session::WithBattery(&member));
    member.detached=false;
    member.away=true;
    SC_EXPECT(!Session::WithBattery(&member));
    LauncherStatus row;
    row.callsign="22";
    row.reported_s=90.;
    row.missiles=3;
    row.state=LauncherStatus::State::Ready;
    std::string by;
    SC_EXPECT(Session::ConfirmedShift({row},"21",100.,80.,by) && by=="22");
    SC_EXPECT(!Session::ConfirmedShift({row},"22",100.,80.,by));
    SC_EXPECT(!Session::ConfirmedShift({row},"21",100.,91.,by));
    SC_EXPECT(!Session::ConfirmedShift({row},"21",80.,40.,by));
    SC_EXPECT(!Session::ConfirmedShift({row},"21",2000.,80.,by));
    row.out_of_action=true;
    SC_EXPECT(!Session::ConfirmedShift({row},"21",100.,80.,by));
    row.out_of_action=false;
    row.state=LauncherStatus::State::March;
    SC_EXPECT(!Session::ConfirmedShift({row},"21",100.,80.,by));
}

SC_TEST("watch: uninterrupted shelter sleep, chair dozing and duty are different per seat") {
    WatchRest::Person a;
    a.debt_h=10.;
    a.awake_h=20.;
    auto b=a,c=a;
    a.place=WatchRest::Place::Chair;
    b.place=WatchRest::Place::Shelter;
    for (int i=0;i<25;++i) {
        a.Advance(60.,7.,.85); b.Advance(60.,7.,.85); c.Advance(60.,7.,.85);
    }
    SC_EXPECT_NEAR(a.credited_s,552.,1.e-6);
    SC_EXPECT_NEAR(b.credited_s,1173.,1.e-6);
    SC_EXPECT(b.debt_h<a.debt_h && a.debt_h<c.debt_h);
    SC_EXPECT(c.credited_s==0. && c.awake_h>20.);
    a.Wake(); a.Advance(5.,7.,.85); a.Wake();
    SC_EXPECT(!a.Sleeping() && a.cooldown_s==895. && a.chair_s==1500.);
    a.place=WatchRest::Place::Chair;
    a.Advance(110.,7.,.85);
    SC_EXPECT_NEAR(a.credited_s,552.,1.e-6);
}

SC_TEST("works lorry: one debit, interrupted route, one receipt and return of rejected load") {
    using Book=airwar::WorksTraffic;
    Book::Yard y{0,5,1};
    Book::Trip leg;
    leg.route.pts={{0.,0.,0.},{24000.,0.,0.}};
    leg.route.Measure();
    leg.aboard=y.Issue(3);
    SC_EXPECT(y.stores==2 && y.Issue(3)==0);
    int held=1;
    leg.Step(.75,true,true,held,y);
    SC_EXPECT(leg.along==12000. && held==1);
    leg.Step(3.,false,true,held,y);
    SC_EXPECT(leg.held && leg.along==12000. && held==1);
    leg.Step(.5,true,true,held,y);
    leg.Step(.21,true,true,held,y);
    SC_EXPECT(leg.home && held==4 && y.vehicles==0);
    leg.Step(2.,true,true,held,y); leg.Step(2.,true,true,held,y);
    SC_EXPECT(!leg.Busy() && held==4 && y.vehicles==1);
    leg.route.pts={{0.,0.,0.},{24000.,0.,0.}};
    leg.route.Measure();
    leg.aboard=y.Issue(4);
    SC_EXPECT(leg.aboard==2);
    leg.Step(.75,true,true,held,y);
    leg.Step(.51,true,false,held,y);
    SC_EXPECT(y.stores==2 && y.vehicles==1 && held==4 && !leg.Busy());
}

SC_TEST("vehicle cut: two continuous ramps, partial progress, side slope and actual reverse drive") {
    FieldRecord::Stand k;
    k.point={0.,23.,0.}; k.design=4; k.dug=.5;
    SC_EXPECT_NEAR(k.Floor(0.,0.),-.725,1.e-6);
    k.dug=1.;
    SC_EXPECT_NEAR(k.Floor(0.,-11.),-.725,1.e-6);
    SC_EXPECT_NEAR(k.Floor(0.,11.),-.725,1.e-6);
    SC_EXPECT_NEAR(k.Floor(3.6,0.),-.725,1.e-6);
    SC_EXPECT(k.Floor(0.,16.)==0. && k.Floor(5.,0.)==0.);
    BatteryVehicleDef v; v.id="21"; v.callsign=v.id;
    Battery b(BatteryTactics{}, {v});
    BatteryOrder formation;
    formation.kind=BatteryOrder::Kind::CombatFormation;
    b.Order(formation,0.);
    SC_EXPECT(b.Mirror("21",{},0.,0.,true));
    SC_EXPECT(b.AssignLane("21",k.point,0.,23.,0.,true));
    const auto* car=b.Find("21");
    if (!car) return;
    double t=0.;
    const auto travel=[&](double pedal,int steps) {
        b.LanePedal("21",pedal,true);
        for(int i=0;i<steps;++i) {
            t+=.1;
            b.Step(t,.1);
        }
    };
    travel(1.,120);
    SC_EXPECT(car->position.y==0.);
    travel(1.,195);
    travel(0.,25);
    SC_EXPECT(k.Fits(car->position));
    travel(-1.,230);
    SC_EXPECT_NEAR(car->position.y,0.,1.e-5);
    SC_EXPECT_NEAR(car->heading_deg,0.,1.e-5);
    b.LanePedal("21",0.,false);
    for(int i=0;i<260;++i) { t+=.1; b.Step(t,.1); }
    SC_EXPECT_NEAR(car->position.y,23.,1.e-5);
    SC_EXPECT(k.Fits(car->position) && car->speed_mps<.01);
}

SC_TEST("farm: open portals, solid walls, rack, ledger and return without a duplicate issue") {
    Farmstead f;
    f.active=true;
    const auto hall=Farmstead::Barn(), cottage=Farmstead::House();
    const auto q=[&](double x,double y){return cottage.ToEnu({x,y,0.});};
    SC_EXPECT(f.Walk(hall.ToEnu({0.,-12.,0.}),hall.ToEnu({0.,12.,0.})));
    SC_EXPECT(!f.Walk(hall.ToEnu({-7.,0.,0.}),hall.origin));
    SC_EXPECT(f.Inside(hall.origin) && !f.Inside(cottage.origin));
    SC_EXPECT(f.Walk(q(0.,-6.),q(0.,2.)));
    SC_EXPECT(!f.Walk(q(2.,-6.),q(2.,0.)));
    SC_EXPECT(!f.Walk(q(0.,1.),q(0.,5.)));
    SC_EXPECT(f.At(q(0.,2.))==Farmstead::Station::Desk && f.At(q(2.,0.))==Farmstead::Station::Store);
    int ready=1,used=0;
    SC_EXPECT(!f.Transfer(ready,used));
    f.office=true;
    for (int i=0;i<3;++i) {
        SC_EXPECT(f.Transfer(ready,used) && ready==0 && used==1 && f.cached);
        SC_EXPECT(f.Transfer(ready,used) && ready==1 && used==1 && f.carried);
    }
}
