// The opening march with the division and the wars' districts (track O, O6): data/maps/kesmark_*.json extending the test
// map, the district's tracks joined to the country's roads, the regiment's command post moving with the division, and
// the Pact's, NATO's and the neutral's campaigns started from the menu's data.
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "simcore/nav/session.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

bool HasDetail(const MapDef& d, const std::string& id) {
    for (const MapDetailDef& a : d.detail) {
        if (a.id == id) return true;
    }
    return false;
}

}  // namespace

SC_TEST("opening march (O6): a district's map extends the test map: the base's areas, roads and towns, and its own area and tracks") {
    std::string e;
    const std::shared_ptr<const MapData> base = LoadMap(kData, "maps/kesmark_range.json", &e);
    SC_EXPECT(base != nullptr);
    if (!base) return;
    const struct {
        const char* file;
        const char* area;
        const char* track;
    } wars[] = {{"maps/kesmark_rava_dam.json", "rava_dam", "t_dam_west"},
                {"maps/kesmark_dombas.json", "dombas", "t_dombas_hub"},
                {"maps/kesmark_south.json", "south", "t_south_border"}};
    for (const auto& w : wars) {
        const std::shared_ptr<const MapData> m = LoadMap(kData, w.file, &e);
        SC_EXPECT(m != nullptr);
        if (!m) {
            std::printf("    %s: %s\n", w.file, e.c_str());
            continue;
        }
        const MapDef& d = m->Def();
        SC_EXPECT(HasDetail(d, w.area));
        for (const MapDetailDef& a : base->Def().detail) SC_EXPECT(HasDetail(d, a.id));
        SC_EXPECT(d.roads.size() > base->Def().roads.size());
        bool track = false;
        for (const MapLineDef& l : d.roads) track = track || l.id == w.track;
        SC_EXPECT(track);
        SC_EXPECT(d.settlements.size() == base->Def().settlements.size());
        SC_EXPECT(d.far_ground_file == base->Def().far_ground_file);
    }
}

SC_TEST("opening march (O6): a district's track that ends on a country road between its bends joins it; the country's own graph is not split") {
    std::string e;
    const std::shared_ptr<const MapData> m = LoadMap(kData, "maps/kesmark_rava_dam.json", &e);
    SC_EXPECT(m != nullptr);
    if (!m) return;
    nav::SessionNav s;
    SC_EXPECT(s.Init(kData, "maps/pannonia.json", &m->Def(), "command/chain_pannonia.json", &e));
    // t_dam_west leaves the Hradec-Dravec road half a kilometre west of the Dravec bridge, between the road's bends.
    const nav::Anchor* from = s.GetAnchors().Find("kesmark");
    const nav::Anchor* to = s.GetAnchors().Find("bty21_dam");
    SC_EXPECT(from != nullptr && to != nullptr);
    if (from == nullptr || to == nullptr) return;
    BatteryTactics t;
    std::string why;
    const double h = s.MarchHours(from->at, to->at, t, &why);
    SC_EXPECT(h > 2.0 && h < 12.0);
    if (h < 0.0) std::printf("    %s\n", why.c_str());
    // The country's graph alone has none of the district's nodes.
    CountryDef country;
    std::string text;
    SC_EXPECT(simcore::detail::ReadTextFile(kData + "/maps/pannonia.json", text) && LoadCountryDefJson(text, country, &e));
    const nav::RoadGraph alone = nav::RoadGraph::ForCountry(country);
    std::size_t country_edges = 0;
    for (const nav::NavEdge& x : s.Graph().Edges()) {
        bool district = false;
        for (const MapLineDef& l : m->Def().roads) district = district || (x.line_id == l.id && x.line_id.rfind("t_", 0) == 0);
        if (!district) ++country_edges;
    }
    SC_EXPECT(country_edges > alone.Edges().size());  // the joins split two country edges in the session's graph
    SC_EXPECT(country_edges <= alone.Edges().size() + 8);
}

SC_TEST("opening march (O6): the regiment's command post moved: its place and its radars nearby go with it") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/pu12m_mission_pact.json", kData, def, console, &e));
    if (!def.has_task) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    SC_EXPECT(def.task.regiment_cp == "rgt_cp_dam");
    const Vec3 was = def.post_regiment.position;
    ScenarioRunner r(std::move(def), std::move(console));
    const nav::Anchor* cp = r.Nav() != nullptr ? r.Nav()->GetAnchors().Find("rgt_cp_dam") : nullptr;
    SC_EXPECT(cp != nullptr);
    if (cp == nullptr) return;
    std::vector<Vec3> near_before;
    for (const RegimentRadar& rr : r.Def().post_regiment.radars) {
        if (std::hypot(rr.position.x - was.x, rr.position.y - was.y) < 3000.0) near_before.push_back(rr.position);
    }
    r.MoveRegiment(cp->at.east_m, cp->at.north_m);
    const Vec3 now = r.Def().post_regiment.position;
    SC_EXPECT(std::hypot(now.x - cp->at.east_m, now.y - cp->at.north_m) < 1.0);
    std::size_t k = 0;
    for (const RegimentRadar& rr : r.Def().post_regiment.radars) {
        if (k >= near_before.size()) break;
        if (std::hypot(rr.position.x - cp->at.east_m, rr.position.y - cp->at.north_m) < 3000.0) ++k;
    }
    SC_EXPECT(k == near_before.size());
}

SC_TEST("opening march (O6): the regiment's command post kept in the save: a task's and the battery's regiment_cp read back") {
    campaign::BatteryTask t;
    std::string e;
    SC_EXPECT(campaign::LoadBatteryTask(kData, "campaign/tasks/bty21_cover_dombas.json", t, &e));
    SC_EXPECT(t.regiment_cp == "rgt_cp_dombas");
    campaign::CampaignsData cd;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave s;
    SC_EXPECT(campaign::NewCampaign(cd, "nato", kData, "battery_commander", md, s, &e));
    s.version = 1;
    s.air_war = "{\"kind\": \"test\"}";  // the war's own save is not what this reads back
    s.battery.present = true;
    s.battery.regiment_cp = "rgt_cp_dombas";
    s.battery.has_task = true;
    s.battery.task = t;
    campaign::CampaignSave back;
    const bool read = campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(s), back, &e);
    SC_EXPECT(read);
    if (!read) std::printf("    %s\n", e.c_str());
    SC_EXPECT(back.battery.regiment_cp == "rgt_cp_dombas" && back.battery.task.regiment_cp == "rgt_cp_dombas");
}

SC_TEST("opening march (O6): the Pact's, NATO's and the neutral's campaigns start from the menu: the first task a march out of Kesmark to the war's district, in time") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    for (const char* war : {"warsaw_pact", "nato", "neutral"}) {
        campaign::MissionSessionDef md;
        campaign::CampaignSave header;
        SC_EXPECT(campaign::NewCampaign(cd, war, kData, "battery_commander", md, header, &e));
        campaign::MissionSession s;
        SC_EXPECT(s.Start(md, kData, &e));
        if (s.Campaign() == nullptr) {
            std::printf("    %s: %s\n", war, e.c_str());
            continue;
        }
        const ScenarioRunner& r = s.Runner();
        const nav::SessionNav* nav = r.Nav();
        SC_EXPECT(nav != nullptr && r.HasTask());
        if (nav == nullptr || !r.HasTask()) continue;
        // The battery in the Kesmark barracks' park, its task's main position in the district far off.
        const nav::Anchor* park = nav->GetAnchors().Find("kesmark_barracks");
        const nav::Anchor* main = nav->GetAnchors().Find(r.Task().main);
        SC_EXPECT(park != nullptr && main != nullptr);
        if (park == nullptr || main == nullptr) continue;
        const Vec3 at = r.UnitPosition();
        SC_EXPECT(std::hypot(at.x - park->at.east_m, at.y - park->at.north_m) < 1000.0);
        SC_EXPECT(std::hypot(at.x - main->at.east_m, at.y - main->at.north_m) > 40000.0);
        // The task's paper at the briefing: his plan a march to the main position, ready by the order's time.
        for (int i = 0; i < 6000 && r.TaskPlan().ready_by_s <= 0.0; ++i) s.Step(0.1);
        const campaign::BatteryPlan& p = r.TaskPlan();
        SC_EXPECT(p.planned && p.march_at_s >= 0.0 && p.to_place == r.Task().main);
        SC_EXPECT(p.InTime());
        std::printf("    %s: «К маршу!» %s, there %s, ready %s, by %s\n", war, r.TaskClock(p.march_at_s).c_str(), r.TaskClock(p.arrive_s).c_str(),
                    r.TaskClock(p.ready_s).c_str(), r.TaskClock(p.ready_by_s).c_str());
        // The regiment's commander moves his command post after the battery's new area (his posts, by bounds), once the
        // battery commander has left the briefing: the task's own regiment_cp is for a session without the posts.
        const campaign::RegimentPosts* posts = s.RegimentPostsNow();
        SC_EXPECT(posts != nullptr && posts->Find("regiment_kp") != nullptr);
        if (posts == nullptr || posts->Find("regiment_kp") == nullptr) continue;
        const Vec3 was = posts->Find("regiment_kp")->at;
        // The division's posts, sited by its commander against its forward regiments in the ground war: the КП at the
        // chain's division post with the air defence control point, the ЗКП apart from it (pl_rssp_1980 §§ 60-63).
        const campaign::RegimentPosts* div = s.DivisionPostsNow();
        SC_EXPECT(div != nullptr && div->Find("division_kp") != nullptr && div->Find("division_zkp") != nullptr);
        if (div != nullptr && div->Find("division_kp") != nullptr && div->Find("division_zkp") != nullptr) {
            const campaign::RegimentPost* dkp = div->Find("division_kp");
            const nav::Anchor* hq = nav->GetAnchors().Find("div_hq");
            const nav::Anchor* ad = nav->GetAnchors().Find("div_ad_cp");
            SC_EXPECT(hq != nullptr && ad != nullptr);
            if (hq != nullptr && ad != nullptr) {
                SC_EXPECT(std::hypot(hq->at.east_m - dkp->at.x, hq->at.north_m - dkp->at.y) < 1.0);
                SC_EXPECT(std::hypot(ad->at.east_m - dkp->at.x, ad->at.north_m - dkp->at.y) < 1.0);
            }
            // The air war's division air defence control point went with it, and the regiment's КП with its post (21.4): the
            // enemy aims at what it saw of them.
            if (const airwar::AirCampaign* ac = s.Campaign()) {
                bool moved = false, rgt = false;
                for (const airwar::JournalEntry& j : ac->Journal()) {
                    moved = moved || (j.who == "div_ad_cp" && j.text.find("is open at its new place") != std::string::npos);
                    rgt = rgt || (j.who == "rgt_cp" && j.text.find("is open at its new place") != std::string::npos);
                }
                SC_EXPECT(moved && rgt);
                SC_EXPECT(ac->Data().theatre.IndexOf("rgt_cp") >= 0);
            }
            const double apart = std::hypot(div->Find("division_zkp")->at.x - dkp->at.x, div->Find("division_zkp")->at.y - dkp->at.y);
            SC_EXPECT(apart >= 5000.0 - 1.0 && apart <= 15000.0 + 1.0);
            std::printf("    %s: the division's КП at %s, its ЗКП %.1f km from it\n", war, dkp->name.c_str(), apart / 1000.0);
        }
        // His map has the regiment's КП where he knows it stands.
        {
            const command::HeldMap held = s.HeldMapFor(r.BatteryCommanderPost());
            const command::HeldMark* cpm = held.Find("command_post");
            SC_EXPECT(cpm != nullptr && cpm->id == "rgt_cp" && cpm->points.size() == 1);
            if (cpm != nullptr && cpm->points.size() == 1) SC_EXPECT(std::hypot(cpm->points[0].x - was.x, cpm->points[0].y - was.y) < 1.0);
            // The task handed over in person at the briefing: its marks on the regiment's tracing (D2), with the
            // regiment's КП and ТПУ and its neighbouring batteries as the staff drew them.
            SC_EXPECT(held.tracing.present && !held.tracing.as_of.empty());
            const command::HeldMark* tm = held.Find("main");
            SC_EXPECT(tm != nullptr && tm->on_tracing && tm->source == "the regiment's tracing");
            const command::HeldMark* tkp = held.Find("command_post", "tracing:regiment_kp");
            SC_EXPECT(tkp != nullptr && tkp->on_tracing && tkp->label == "КП полка" && held.Find("command_post", "tracing:regiment_rear") != nullptr);
            int neighbours = 0;
            for (const command::HeldMark& k : held.marks) neighbours += k.kind == "sam_unit" && k.on_tracing ? 1 : 0;
            std::printf("    %s: the tracing as of %s, %d neighbouring batteries on it\n", war, held.tracing.as_of.c_str(), neighbours);
        }
        // He moves it once the battery has set off (the КП follows its batteries): within two hours of the plan.
        for (int i = 0; i < 72000 && posts->Find("regiment_kp")->moves == 0; ++i) s.Step(0.1);
        const campaign::RegimentPost* kp = posts->Find("regiment_kp");
        SC_EXPECT(kp->moves == 1 && kp->why == campaign::PostMoveWhy::Formation);
        SC_EXPECT(s.BriefingTrip() != campaign::MissionSession::Trip::AtCp && s.BriefingTrip() != campaign::MissionSession::Trip::Driving);
        SC_EXPECT(std::hypot(kp->to.x - main->at.east_m, kp->to.y - main->at.north_m) < std::hypot(was.x - main->at.east_m, was.y - main->at.north_m));
        std::printf("    %s: the regiment's КП to move %.0f km, to %s\n", war, std::hypot(kp->to.x - was.x, kp->to.y - was.y) / 1000.0, kp->to_name.c_str());
        // Told on the net that the ТПУ has control while the КП moves, his map shows the ТПУ (by what and when).
        for (int i = 0; i < 1200; ++i) s.Step(0.1);
        const command::HeldMap held = s.HeldMapFor(r.BatteryCommanderPost());
        const command::HeldMark* cpm = held.Find("command_post");
        SC_EXPECT(cpm != nullptr);
        if (cpm != nullptr) std::printf("    %s: on his map: %s (%s, %s, %s)\n", war, cpm->label.c_str(), cpm->source.c_str(), cpm->means.c_str(), cpm->as_of.c_str());
    }
}

SC_TEST("opening march (O6): a long march's halt is not its end: the battery commander reports ready to the regiment only at the main position") {
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "warsaw_pact", kData, "battery_commander", md, header, &e));
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    if (s.Campaign() == nullptr) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    const ScenarioRunner& r = s.Runner();
    bool halted = false;
    std::vector<std::pair<double, bool>> marching;  // (time, the column moving) at each change
    while (!r.Finished() && r.Time() < 9.0 * 3600.0 && r.TaskReadyS() < 0.0) {
        s.Step(0.2);
        if (r.GetBattery() != nullptr && r.GetBattery()->CurrentMode() == Battery::Mode::Halted) halted = true;
        const bool moving = r.GetBattery() != nullptr && r.GetBattery()->CurrentMode() == Battery::Mode::Marching;
        if (marching.empty() || marching.back().second != moving) marching.push_back({r.Time(), moving});
    }
    const auto marching_at = [&marching](double t) {
        bool m = false;
        for (const auto& c : marching) {
            if (c.first > t + 1e-9) break;
            m = c.second;
        }
        return m;
    };
    SC_EXPECT(halted);  // the march to the dam has its halts (the post deployed at the long one)
    SC_EXPECT(r.TaskReadyS() > 0.0);
    // The Osa beside the post asks for fuel on the march: the TZM waits for the halt, it never leaves the column.
    int to_serve_on_march = 0, at_halt = 0;
    for (const DebriefEntry& en : r.Log().Entries()) {
        if (en.what != "battery") continue;
        at_halt += en.detail.find(": at the next halt") != std::string::npos ? 1 : 0;
        to_serve_on_march += (en.detail.rfind("to refuel ", 0) == 0 || en.detail.rfind("to reload ", 0) == 0) && marching_at(en.time_s) ? 1 : 0;
    }
    std::printf("    service runs asked for on the march %d, begun on the march %d\n", at_halt, to_serve_on_march);
    SC_EXPECT(to_serve_on_march == 0);
    const nav::Anchor* main = r.Nav() != nullptr ? r.Nav()->GetAnchors().Find(r.Task().main) : nullptr;
    SC_EXPECT(main != nullptr);
    if (main == nullptr) return;
    const Vec3 at = r.UnitPosition();
    SC_EXPECT(std::hypot(at.x - main->at.east_m, at.y - main->at.north_m) < 2000.0);
    SC_EXPECT(r.TaskReadyS() >= r.TaskPlan().arrive_s - 600.0);
}
SC_TEST("opening march (O6): the Osa's crew hears «К маршу!» on the battery net, reads it back, joins the column with its commander aboard, turns with the road, sees the battery march with it and orients once at the main position") {
    // The owner's campaign (2 Dec 2026): from the Osa's seats the column left without the Osa, the vehicle never turned,
    // and «Ориентировать машину!» was ordered again and again on a Qc of 00-00; then, at the game's 0.05 s step, the Osa
    // went stop-and-go behind the vehicle ahead and its driver said «Стою!» every ten seconds of the march.
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "nato", kData, "osa:commander", md, header, &e));
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    ScenarioRunner* osa = s.Osa();
    SC_EXPECT(osa != nullptr);
    if (osa == nullptr) return;
    const ScenarioRunner& post = s.Runner();
    double first_move_s = -1.0, moved_s = 0.0, deployed_s = -1.0, heading0 = 0.0, turned = 0.0;
    int moved_outside = 0, stopped_while_moving = 0, stalls = 0;
    int seen_checks = 0, seen_where = 0, seen_self = 0;
    double was_mps = 0.0, next_seen_s = 0.0;
    while (osa->Time() < 8.0 * 3600.0) {
        s.Step(0.05);  // the game's step
        const Battery* b = post.GetBattery();
        const Battery::Vehicle* v = b != nullptr ? b->Find(s.OsaCallsign()) : nullptr;
        if (v == nullptr) break;
        // What the game draws round the Osa is the battery that marches (the post's), never its own scenario's copy, which
        // stayed in the park (the owner's campaign, 2 Dec 2026); the Osa itself is the player's hull, not one of them.
        if (osa->Time() >= next_seen_s && b->CurrentMode() == Battery::Mode::Marching) {
            next_seen_s = osa->Time() + 300.0;
            const em::ViewExtras x = osa->ViewExtrasNow(0);
            for (const Battery::Vehicle& bv : b->Vehicles()) {
                if (bv.def.id == s.OsaCallsign() || bv.away) continue;
                ++seen_checks;
                for (const em::ViewVehicle& vv : x.battery) seen_where += vv.id == bv.def.callsign && (vv.position - bv.position).HorizontalLength() < 1.0 ? 1 : 0;
            }
            for (const em::ViewVehicle& vv : x.battery) seen_self += vv.id == s.OsaCallsign() ? 1 : 0;
        }
        bool aboard = true;
        for (const MoverView& mv : osa->CrewBodies()) aboard = aboard && (mv.station != "commander" || mv.inside);
        if (b->CurrentMode() == Battery::Mode::Marching && was_mps > 0.1 && v->speed_mps <= 0.1) ++stalls;  // stopped in a moving column
        was_mps = v->speed_mps;
        if (v->speed_mps > 0.1) {
            if (first_move_s < 0.0) {
                first_move_s = osa->Time();
                heading0 = osa->Engagement().UnitHeadingDeg();
            }
            moved_s += 0.05;
            moved_outside += aboard ? 0 : 1;
            stopped_while_moving += osa->Console().equipment.GetInput("vehicle_stopped") ? 1 : 0;
            const double d = std::fabs(std::remainder(osa->Engagement().UnitHeadingDeg() - heading0, 360.0));
            turned = d > turned ? d : turned;
        }
        if (moved_s > 600.0 && v->deployed && deployed_s < 0.0) deployed_s = osa->Time();
        if (deployed_s > 0.0 && osa->Time() > deployed_s + 1200.0) break;
    }
    // Its commander read «К маршу!» back and reported ready to march before the Osa moved.
    bool read_back = false, ready = false;
    int orient = 0;
    for (const ScenarioRunner* r : {static_cast<const ScenarioRunner*>(osa), &post}) {
        for (const DebriefEntry& en : r->Log().Entries()) {
            if (r == osa && first_move_s > 0.0 && en.time_s >= first_move_s && en.detail.find("Ориентировать машину") != std::string::npos) ++orient;
            if (first_move_s > 0.0 && en.time_s > first_move_s) continue;
            read_back = read_back || (en.detail.find("маршу, понял") != std::string::npos);
            ready = ready || (en.detail.find("к маршу готов") != std::string::npos);
        }
    }
    int halted_said = 0;
    for (const DebriefEntry& en : osa->Log().Entries()) halted_said += en.detail.find("Стою!") != std::string::npos ? 1 : 0;
    std::printf("    stopped in the moving column %d times; «Стою!» said %d times\n", stalls, halted_said);
    SC_EXPECT(stalls <= 20 && halted_said <= 20);
    std::printf("    the Osa moved at %.0f s for %.0f s (moved with its commander outside %d, stopped while moving %d, turned %.0f deg); "
                "deployed at %.0f s; read back %d, ready %d; orient ordered %d; oriented %d, Qc known %d\n",
                first_move_s, moved_s, moved_outside, stopped_while_moving, turned, deployed_s, read_back ? 1 : 0, ready ? 1 : 0, orient,
                osa->Oriented() ? 1 : 0, osa->Engagement().QcKnown() ? 1 : 0);
    SC_EXPECT(first_move_s > 0.0 && moved_s > 600.0);
    std::printf("    the battery seen from the Osa on the march: %d of %d vehicles where the post's battery has them; itself among them %d\n",
                seen_where, seen_checks, seen_self);
    SC_EXPECT(seen_checks > 0 && seen_where == seen_checks && seen_self == 0);
    SC_EXPECT(read_back && ready);
    SC_EXPECT(moved_outside == 0);
    SC_EXPECT(stopped_while_moving <= 1);
    SC_EXPECT(turned > 20.0);
    SC_EXPECT(deployed_s > 0.0);
    // At the main position: one «Ориентировать машину!» on the new Qc, the gyro on the vehicle's true heading, no loop.
    SC_EXPECT(orient >= 1 && orient <= 2);
    SC_EXPECT(osa->Oriented() && osa->OrientedAtHalt() && osa->Engagement().QcKnown());
}

SC_TEST("opening march (O6): the Osa's commander, briefing his crew in the park before the march, says where they go, not that they stand there") {
    // The owner's campaign (2 Dec 2026): «Crew, listen. We stand at Battery 21's position below the Rava dam» was said in the
    // park at Kesmark, and the Osa seemed to think it had moved when it had not.
    campaign::CampaignsData cd;
    std::string e;
    SC_EXPECT(campaign::LoadCampaignsData(kData, "campaign/campaigns.json", cd, &e));
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    SC_EXPECT(campaign::NewCampaign(cd, "warsaw_pact", kData, "osa:deputy_commander", md, header, &e));
    campaign::MissionSession s;
    SC_EXPECT(s.Start(md, kData, &e));
    ScenarioRunner* osa = s.Osa();
    SC_EXPECT(osa != nullptr);
    if (osa == nullptr) return;
    osa->TakeSeat("deputy_commander", "Player");
    std::string said;
    Vec3 where;
    while (osa->Time() < 2.0 * 3600.0 && said.empty()) {
        s.Step(0.05);
        for (const campaign::SceneLine& l : osa->SceneLines()) {
            if (l.scene == "crew_briefing" && (l.item == "position" || l.item == "position_march")) said = l.text, where = osa->UnitPosition();
        }
    }
    std::printf("    at (%.0f, %.0f): %s\n", where.x, where.y, said.c_str());
    SC_EXPECT(said.find("We march to") != std::string::npos);
    SC_EXPECT(said.find("We stand at") == std::string::npos);
}
