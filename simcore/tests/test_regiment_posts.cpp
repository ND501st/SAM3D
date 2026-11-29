// Track O: the regiment's command posts, sited and moved by its commander (simcore/command/post_siting.hpp,
// simcore/campaign/regiment_posts.hpp; data/command/post_siting.json; docs/research/COMMAND_POSTS_2026-11.md). A post is
// sited on the ground by rule (behind the batteries, within their radios' reach, apart from its pair, in woods, clear of
// villages), never placed by hand; it moves on what reached its commander (the batteries moved, an attack near it, its
// time at one place), by bounds with the ТПУ holding control, never in a decisive moment unless a strike threatens it.
// Generic placeholder numbers in the rules built here; the data file's own values are checked only for loading.
#include <cmath>
#include <string>
#include <vector>

#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "simcore/campaign/regiment_posts.hpp"
#include "simcore/command/post_siting.hpp"
#include "test_framework.hpp"

using namespace simcore;
namespace command = simcore::command;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

double Flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// A rule with placeholder numbers: 5 km behind, batteries within 20 km, a 1 km grid over 4 km.
command::PostSitingRule TestRule(const std::string& post) {
    command::PostSitingRule r;
    r.post = post;
    r.name = post;
    r.abbr_ru = post == "regiment_kp" ? "КП" : "ТПУ";
    r.behind_m = 5000.0;
    r.reach_m = 20000.0;
    r.search_m = 4000.0;
    r.step_m = 500.0;
    r.settlement_clear_m = 500.0;
    r.shift_min_m = 1500.0;
    return r;
}

command::PostSitingData TestData() {
    command::PostSitingData d;
    d.posts.push_back(TestRule("regiment_kp"));
    command::PostSitingRule rear = TestRule("regiment_rear");
    rear.behind_m = 9000.0;
    rear.apart_from = "regiment_kp";
    rear.apart_min_m = 3000.0;
    rear.apart_max_m = 6000.0;
    d.posts.push_back(rear);
    d.alternate = "regiment_rear";
    d.moves.stay_h = 24.0;
    d.moves.threat_m = 3000.0;
    d.moves.formation_moved_m = 5000.0;
    d.moves.close_down_s = 900.0;
    d.moves.open_up_s = 1200.0;
    d.moves.guide_s = 3600.0;
    return d;
}

MapPolygonDef Square(double e, double n, double half) {
    MapPolygonDef p;
    p.id = "wood";
    p.points = {{e - half, n - half}, {e + half, n - half}, {e + half, n + half}, {e - half, n + half}, {e - half, n - half}};
    return p;
}

campaign::PostFormation OneBattery(const Vec3& at) {
    campaign::PostFormation f;
    f.batteries.push_back(at);
    f.away = Vec3{0.0, -1.0, 0.0};  // the enemy to the north
    return f;
}

}  // namespace

SC_TEST("posts: the rules load with every number sourced; the КП and the ТПУ as 1985's SAM regiment has them") {
    command::PostSitingData d;
    std::string error;
    SC_EXPECT(command::LoadPostSiting(kData, "command/post_siting.json", d, &error));
    SC_EXPECT(error.empty());
    const command::PostSitingRule* kp = d.Find("regiment_kp");
    const command::PostSitingRule* rear = d.Find("regiment_rear");
    SC_EXPECT(kp != nullptr && rear != nullptr);
    SC_EXPECT(d.Find("regiment_zkp") == nullptr);  // no ЗКП until the 1987 organisation
    SC_EXPECT(d.alternate == "regiment_rear");
    SC_EXPECT(kp->place == "rgt_cp" && rear->place == "rgt_rear");
    SC_EXPECT(rear->apart_from == "regiment_kp" && rear->apart_min_m < rear->apart_max_m);
    SC_EXPECT(kp->behind_m > 0.0 && rear->behind_m > kp->behind_m);  // the ТПУ behind the КП
    SC_EXPECT(d.moves.bounds && d.moves.stay_h > 0.0 && d.moves.threat_m > 0.0);
    SC_EXPECT(!d.batteries.empty() && d.formation_m > 0.0);
}

SC_TEST("posts: the loader refuses a number without its source, and an alternate that is no post") {
    const std::string text = R"({"post_siting_id": "t", "source": "sam3d", "confidence": "estimate", "alternate": "regiment_zkp",
        "posts": [{"post": "regiment_kp", "name": "kp", "behind_m": {"value": 1000, "source": "sam3d", "confidence": "estimate"}}],
        "moves": {"bounds": true}})";
    json::Value root;
    SC_EXPECT(json::Parse(text, root));
    command::detail::PostSitingLoader l;
    command::PostSitingData d;
    SC_EXPECT(!l.Load(root, d));
    SC_EXPECT(l.Message().find("alternate") != std::string::npos);
    const std::string bare = R"({"post_siting_id": "t", "source": "sam3d", "confidence": "estimate",
        "posts": [{"post": "regiment_kp", "name": "kp", "behind_m": 1000}], "moves": {}})";
    SC_EXPECT(json::Parse(bare, root));
    command::detail::PostSitingLoader l2;
    command::PostSitingData d2;
    SC_EXPECT(!l2.Load(root, d2));
}

SC_TEST("posts: on bare ground the post stands at the wanted point, its depth behind the batteries away from the enemy") {
    const command::PostSitingRule r = TestRule("regiment_kp");
    command::SiteAsk ask;
    ask.centre = Vec3{1000.0, 2000.0, 0.0};
    ask.away = Vec3{0.0, -1.0, 0.0};
    ask.batteries = {ask.centre};
    const command::Site s = command::ChooseSite(r, ask, command::SitingGround{});
    SC_EXPECT(s.found);
    SC_EXPECT_NEAR(s.at.x, 1000.0, 1e-6);
    SC_EXPECT_NEAR(s.at.y, 2000.0 - 5000.0, 1e-6);
    // Deterministic: asked again, the same place.
    const command::Site again = command::ChooseSite(r, ask, command::SitingGround{});
    SC_EXPECT(again.at.x == s.at.x && again.at.y == s.at.y);
    // Wanting a road near, with no road on the map round the search (beyond the district's net): still a place, and
    // the reason says so (it once scored every place minus infinity and fell back to "no place kept the rule").
    command::PostSitingRule roads = r;
    roads.road_within_m = 1000.0;
    const command::Site off = command::ChooseSite(roads, ask, command::SitingGround{});
    SC_EXPECT(off.found);
    SC_EXPECT_NEAR(off.at.y, 2000.0 - 5000.0, 1e-6);
    SC_EXPECT(off.why.find("no road on the map near") != std::string::npos);
}

SC_TEST("posts: the staff takes woods near the wanted point over the open point, and keeps out of a village") {
    const command::PostSitingRule r = TestRule("regiment_kp");
    CountryDef country;
    country.ground.forests.push_back(Square(1500.0, -5000.0, 600.0));  // a wood 1.5 km east of the wanted point
    command::SitingGround g;
    g.country = &country;
    command::SiteAsk ask;
    ask.away = Vec3{0.0, -1.0, 0.0};
    ask.batteries = {Vec3{}};
    const command::Site s = command::ChooseSite(r, ask, g);
    SC_EXPECT(s.found && s.woods);
    SC_EXPECT(Flat(s.at, Vec3{1500.0, -5000.0, 0.0}) <= 600.0);
    SC_EXPECT(s.why.find("in the woods") != std::string::npos);
    // A village over the wanted point: the post is not in it, nor within its clearance.
    CountryDef town;
    CountrySettlementDef v;
    v.id = "v";
    v.name = "Village";
    v.centre = MapPoint{0.0, -5000.0};
    v.radius_m = 800.0;
    town.settlements.push_back(v);
    g.country = &town;
    const command::Site t = command::ChooseSite(r, ask, g);
    SC_EXPECT(t.found);
    SC_EXPECT(Flat(t.at, Vec3{0.0, -5000.0, 0.0}) >= 800.0 + 500.0 - 1e-6);
}

SC_TEST("posts: every battery within the radios' reach, the ТПУ apart from the КП, a move shifted from the old place") {
    command::PostSitingRule r = TestRule("regiment_kp");
    command::SiteAsk ask;
    ask.away = Vec3{0.0, -1.0, 0.0};
    ask.batteries = {Vec3{0.0, 0.0, 0.0}, Vec3{0.0, 14000.0, 0.0}};  // the second far to the north
    ask.centre = Vec3{0.0, 7000.0, 0.0};                                // wanted: (0, 2000), 12 km from the second
    r.reach_m = 10000.0;
    command::Site s = command::ChooseSite(r, ask, command::SitingGround{});
    SC_EXPECT(s.found);
    for (const Vec3& b : ask.batteries) SC_EXPECT(Flat(s.at, b) <= 10000.0 + 1e-6);
    r.reach_m = 20000.0;
    command::PostSitingRule rear = TestRule("regiment_rear");
    rear.apart_min_m = 3000.0;
    rear.apart_max_m = 4000.0;
    rear.behind_m = 0.0;
    command::SiteAsk a2;
    a2.batteries = {Vec3{}};
    a2.has_apart = true;
    a2.apart = Vec3{};
    s = command::ChooseSite(rear, a2, command::SitingGround{});
    SC_EXPECT(s.found);
    SC_EXPECT(Flat(s.at, Vec3{}) >= 3000.0 - 1e-6 && Flat(s.at, Vec3{}) <= 4000.0 + 1e-6);
    command::SiteAsk a3;
    a3.batteries = {Vec3{}};
    a3.centre = Vec3{0.0, 5000.0, 0.0};
    a3.has_was = true;
    a3.was = Vec3{};  // stood at the wanted point: the move takes it at least shift_min_m away
    s = command::ChooseSite(r, a3, command::SitingGround{});
    SC_EXPECT(s.found && Flat(s.at, Vec3{}) >= r.shift_min_m - 1e-6);
}

SC_TEST("posts: the commander moves the КП by bounds when the batteries move: closed, on the move, opened; the ТПУ in control between") {
    campaign::RegimentPosts posts;
    posts.Init(TestData(), command::SitingGround{}, [](const Vec3& a, const Vec3& b) { return Flat(a, b) / 10.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post + " place";
                   return post == "regiment_kp" ? std::string("rgt_cp") : std::string("rgt_rear");
               });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    SC_EXPECT(posts.Ready() && posts.Posts().size() == 2);
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    const campaign::RegimentPost* rear = posts.Find("regiment_rear");
    SC_EXPECT(kp->anchor == "rgt_cp" && rear->anchor == "rgt_rear");
    SC_EXPECT_NEAR(kp->at.y, -5000.0, 1e-6);
    SC_EXPECT(Flat(rear->at, kp->at) >= 3000.0 - 1e-6);
    SC_EXPECT(posts.Control() == kp);
    // Nothing to move for: nothing ordered.
    SC_EXPECT(posts.Decide(OneBattery(Vec3{}), 600.0, {}).empty());
    // The battery's new area 12 km east: the КП moves (the ТПУ waits while its pair is away).
    const Vec3 was = kp->at;
    std::vector<campaign::PostEvent> ev = posts.Decide(OneBattery(Vec3{12000.0, 0.0, 0.0}), 1200.0, {});
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_kp" && ev[0].kind == campaign::PostEvent::Kind::Ordered);
    SC_EXPECT(kp->stage == campaign::PostStage::Closing && kp->why == campaign::PostMoveWhy::Formation);
    SC_EXPECT(rear->stage == campaign::PostStage::Open);
    SC_EXPECT(posts.Control() == rear);  // the ТПУ holds control while the КП closes, moves and opens
    SC_EXPECT(posts.Step(1200.0 + 899.0).empty());
    ev = posts.Step(1200.0 + 900.0);
    SC_EXPECT(ev.size() == 1 && ev[0].kind == campaign::PostEvent::Kind::Closed && kp->stage == campaign::PostStage::Moving);
    SC_EXPECT(posts.GuideAt(was, 2100.0, 100.0) == kp);  // a guide stays at the old place
    const double drive = Flat(was, kp->to) / 10.0;
    ev = posts.Step(2100.0 + drive);
    SC_EXPECT(ev.size() == 1 && ev[0].kind == campaign::PostEvent::Kind::Arrived && Flat(kp->at, kp->to) < 1e-6);
    SC_EXPECT(posts.Control() == rear);
    ev = posts.Step(2100.0 + drive + 1200.0);
    SC_EXPECT(ev.size() == 1 && ev[0].kind == campaign::PostEvent::Kind::Opened && kp->stage == campaign::PostStage::Open);
    SC_EXPECT(posts.Control() == kp);
    SC_EXPECT(kp->moves == 1 && Flat(kp->at, Vec3{12000.0, -5000.0, 0.0}) < 1e-6);
    SC_EXPECT(posts.GuideAt(was, 2100.0 + 3600.0 + 1.0, 100.0) == nullptr);  // the guide gone after his time
}

SC_TEST("posts: not moved in a decisive moment, except where an attack threatens; moved after their time at one place") {
    campaign::RegimentPosts posts;
    posts.Init(TestData(), command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post;
                   return post;
               });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    const campaign::RegimentPost* rear = posts.Find("regiment_rear");
    // A raid in the sky: the batteries' move does not move the КП now.
    SC_EXPECT(posts.Decide(OneBattery(Vec3{12000.0, 0.0, 0.0}), 600.0, {}, false).empty());
    SC_EXPECT(kp->stage == campaign::PostStage::Open);
    // But an attack reported 1 km from the ТПУ moves it at once, raid or not.
    const Vec3 near_rear{rear->at.x + 1000.0, rear->at.y, 0.0};
    std::vector<campaign::PostEvent> ev = posts.Decide(OneBattery(Vec3{}), 660.0, {near_rear}, false);
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_rear" && rear->why == campaign::PostMoveWhy::Threat);
    SC_EXPECT(Flat(rear->to, near_rear) > 1500.0);  // the new place kept away from where the attack fell
    // A fresh set of posts stands 24 h, then moves on its time alone.
    campaign::RegimentPosts quiet;
    quiet.Init(TestData(), command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post;
                   return post;
               });
    quiet.SiteAll(OneBattery(Vec3{}), 0.0);
    SC_EXPECT(quiet.Decide(OneBattery(Vec3{}), 23.0 * 3600.0, {}).empty());
    ev = quiet.Decide(OneBattery(Vec3{}), 24.0 * 3600.0, {});
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_kp" && quiet.Find("regiment_kp")->why == campaign::PostMoveWhy::Stayed);
    SC_EXPECT(Flat(quiet.Find("regiment_kp")->to, quiet.Find("regiment_kp")->at) >= 1500.0 - 1e-6);
}

SC_TEST("posts: a move waits for its column; the session's save carries the posts and where the commander believes the post is") {
    campaign::RegimentPosts posts;
    bool there = false;
    posts.Init(TestData(), command::SitingGround{}, [](const Vec3&, const Vec3&) { return 60.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post;
                   return post;
               });
    posts.SetArrived([&there](const campaign::RegimentPost&) { return there; });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    posts.Decide(OneBattery(Vec3{12000.0, 0.0, 0.0}), 0.0, {});
    posts.Step(900.0);  // closed down, on the move
    SC_EXPECT(posts.Step(5000.0).empty());  // the reckoned time is past, the column is not there
    there = true;
    SC_EXPECT(posts.Step(5001.0).size() == 1);
    // The save's text round trip.
    campaign::CampaignSave save;
    save.adversary = "rebels";
    save.mission = "m.json";
    save.post_siting = "command/post_siting.json";
    save.air_war = "{\"placeholder\": 1}";
    save.battery.present = true;
    campaign::BatteryState::SavedPost sp;
    sp.post = "regiment_kp";
    sp.anchor = "rgt_cp";
    sp.name = "the woods 2.0 km north of Lazne";
    sp.east_m = 1234.0;
    sp.north_m = -5678.0;
    sp.since_h = 30.5;
    sp.moves = 2;
    save.battery.posts.push_back(sp);
    save.battery.believed_cp = "rgt_rear";
    save.battery.believed_cp_name = "the rear";
    save.battery.believed_cp_e_m = 10.0;
    save.battery.believed_cp_n_m = 20.0;
    const std::string text = campaign::CampaignSaveJson(save);
    campaign::CampaignSave back;
    std::string error;
    SC_EXPECT(campaign::LoadCampaignSaveJson(text, back, &error));
    SC_EXPECT(back.post_siting == save.post_siting);
    SC_EXPECT(back.battery.posts.size() == 1 && back.battery.posts[0].anchor == "rgt_cp" && back.battery.posts[0].moves == 2);
    SC_EXPECT_NEAR(back.battery.posts[0].since_h, 30.5, 1e-9);
    SC_EXPECT(back.battery.believed_cp == "rgt_rear");
    SC_EXPECT_NEAR(back.battery.believed_cp_n_m, 20.0, 1e-9);
}
