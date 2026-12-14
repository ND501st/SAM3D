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

SC_TEST("posts: a КП struck out of action holds no control: the ТПУ has it until the КП is repaired (21.4)") {
    campaign::RegimentPosts posts;
    posts.Init(TestData(), command::SitingGround{}, [](const Vec3& a, const Vec3& b) { return Flat(a, b) / 10.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post + " place";
                   return post == "regiment_kp" ? std::string("rgt_cp") : std::string("rgt_rear");
               });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    const campaign::RegimentPost* rear = posts.Find("regiment_rear");
    SC_EXPECT(kp != nullptr && rear != nullptr && posts.Control() == kp);
    SC_EXPECT(posts.SetOut("regiment_kp", true) && kp->out);
    SC_EXPECT(!posts.SetOut("regiment_kp", true));  // no change
    SC_EXPECT(posts.Control() == rear);
    SC_EXPECT(posts.SetOut("regiment_kp", false) && posts.Control() == kp);
    SC_EXPECT(!posts.SetOut("no_such_post", true));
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

SC_TEST("posts: the division's rules load (its КП with the air defence control point, its ЗКП in defence); the regiment's КП names it") {
    command::PostSitingData reg, div;
    std::string error;
    SC_EXPECT(command::LoadPostSiting(kData, "command/post_siting.json", reg, &error));
    SC_EXPECT(!reg.superior.empty());
    SC_EXPECT(command::LoadPostSiting(kData, reg.superior, div, &error));
    SC_EXPECT(error.empty());
    SC_EXPECT(div.kp == "division_kp" && div.alternate == "division_zkp" && div.unit == "mrd_7" && div.briefing_at == "division_kp");
    const command::PostSitingRule* dkp = div.Find("division_kp");
    const command::PostSitingRule* zkp = div.Find("division_zkp");
    SC_EXPECT(dkp != nullptr && zkp != nullptr);
    if (dkp == nullptr || zkp == nullptr) return;
    SC_EXPECT(dkp->place == "div_hq" && dkp->also_places.size() == 1 && dkp->also_places[0] == "div_ad_cp");  // pl_rssp_1980 § 62
    SC_EXPECT(zkp->apart_from == "division_kp" && zkp->apart_min_m >= 5000.0);  // not under one strike with the КП (§ 63)
    const command::PostSitingRule* kp = reg.Find("regiment_kp");
    SC_EXPECT(kp != nullptr && kp->near_post == "division_kp" && kp->near_min_m > 0.0 && kp->near_min_m < kp->near_max_m);
    SC_EXPECT(reg.moves.reserve_min_m > 0.0 && reg.moves.reserve_max_m > reg.moves.reserve_min_m);  // § 71
    SC_EXPECT(div.moves.reserve_min_m > 0.0 && div.moves.reserve_max_m > div.moves.reserve_min_m);
}

SC_TEST("posts: the КП near the division's where every battery stays in reach, else by its batteries; it moves when the division's does") {
    command::PostSitingData d = TestData();
    d.posts[0].near_post = "division_kp";
    d.posts[0].near_min_m = 3000.0;
    d.posts[0].near_max_m = 5000.0;
    Vec3 div{0.0, -10000.0, 0.0};
    const auto make = [](const std::string& post, const Vec3&, std::string& name) {
        name = post;
        return post;
    };
    campaign::RegimentPosts posts;
    posts.Init(d, command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; }, make);
    posts.SetSuperior([&div](const std::string& post, Vec3& at) {
        if (post != "division_kp") return false;
        at = div;
        return true;
    });
    posts.NameSuperior("division_kp", "КП дивизии");
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    SC_EXPECT(kp->near_used && Flat(kp->at, div) >= 3000.0 - 1e-6 && Flat(kp->at, div) <= 5000.0 + 1e-6);
    SC_EXPECT(kp->reason.find("from the КП дивизии") != std::string::npos);
    // The battery has not moved and neither has the division: nothing.
    SC_EXPECT(posts.Decide(OneBattery(Vec3{}), 600.0, {}).empty());
    // The division's КП ordered 6 km east: the regiment's moves at the same time (pl_rssp_1980 § 83).
    div = Vec3{6000.0, -10000.0, 0.0};
    const std::vector<campaign::PostEvent> ev = posts.Decide(OneBattery(Vec3{}), 1200.0, {});
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_kp" && kp->why == campaign::PostMoveWhy::Superior);
    SC_EXPECT(Flat(kp->to, div) >= 3000.0 - 1e-6 && Flat(kp->to, div) <= 5000.0 + 1e-6);
    // A division 40 km off: near it the battery would be out of the КП's 20 km reach, so the КП stands by its battery,
    // and the division's moves do not drag it.
    Vec3 far_div{0.0, -40000.0, 0.0};
    campaign::RegimentPosts own;
    own.Init(d, command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; }, make);
    own.SetSuperior([&far_div](const std::string&, Vec3& at) {
        at = far_div;
        return true;
    });
    own.SiteAll(OneBattery(Vec3{}), 0.0);
    SC_EXPECT(!own.Find("regiment_kp")->near_used);
    SC_EXPECT_NEAR(own.Find("regiment_kp")->at.y, -5000.0, 1e-6);
    far_div = Vec3{8000.0, -40000.0, 0.0};
    SC_EXPECT(own.Decide(OneBattery(Vec3{}), 600.0, {}).empty());
}

SC_TEST("posts: a reserve area chosen with every main one; a post a strike threatens goes to it, and a new one is chosen") {
    command::PostSitingData d = TestData();
    d.moves.reserve_min_m = 3000.0;
    d.moves.reserve_max_m = 6000.0;
    campaign::RegimentPosts posts;
    posts.Init(d, command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post.empty() ? std::string("a reserve area") : post;
                   return post;
               });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    for (const campaign::RegimentPost& p : posts.Posts()) {
        SC_EXPECT(p.has_reserve);
        SC_EXPECT(Flat(p.reserve_at, p.at) >= 3000.0 - 1e-6 && Flat(p.reserve_at, p.at) <= 6000.0 + 1e-6);
    }
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    // An attack 1 km from the КП, on the side away from its reserve area: it goes to the reserve area at once.
    const Vec3 res = kp->reserve_at;
    const Vec3 dir = (kp->at - res) * (1.0 / Flat(kp->at, res));
    const Vec3 hit = kp->at + dir * 1000.0;
    const std::vector<campaign::PostEvent> ev = posts.Decide(OneBattery(Vec3{}), 600.0, {hit}, false);
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_kp" && kp->why == campaign::PostMoveWhy::Threat);
    SC_EXPECT(Flat(kp->to, res) < 1e-6);
    SC_EXPECT(ev[0].text.find("reserve area") != std::string::npos);
    SC_EXPECT(kp->has_reserve && Flat(kp->reserve_at, kp->to) >= 3000.0 - 1e-6);  // the next reserve round the new place
}

SC_TEST("posts: the КП by the division's, away from the batteries' depth: the ТПУ is looked for round the КП at its distance") {
    command::PostSitingData d = TestData();
    d.posts[0].near_post = "division_kp";
    d.posts[0].near_min_m = 3000.0;
    d.posts[0].near_max_m = 5000.0;
    campaign::RegimentPosts posts;
    posts.Init(d, command::SitingGround{}, [](const Vec3&, const Vec3&) { return 600.0; },
               [](const std::string& post, const Vec3&, std::string& name) {
                   name = post;
                   return post;
               });
    posts.SetSuperior([](const std::string&, Vec3& at) {
        at = Vec3{14000.0, 0.0, 0.0};  // 14 km east of the battery, level with it
        return true;
    });
    posts.SiteAll(OneBattery(Vec3{}), 0.0);
    const campaign::RegimentPost* kp = posts.Find("regiment_kp");
    const campaign::RegimentPost* rear = posts.Find("regiment_rear");
    SC_EXPECT(kp->near_used);
    // The ТПУ's own depth (9 km behind the battery) is over 10 km from the КП: found round the КП instead.
    SC_EXPECT(rear->reach_ok);
    SC_EXPECT(Flat(rear->at, kp->at) >= 3000.0 - 1e-6 && Flat(rear->at, kp->at) <= 6000.0 + 1e-6);
    SC_EXPECT(rear->reason.find("round the КП") != std::string::npos);
}

// The owner's campaign, 4 Dec 2026: the ТПУ was sited 190 m from the battery's position below the dam, so the march to rest
// at the regiment's rear went out and back to where the battery stood.
SC_TEST("posts: kept clear of the batteries' firing positions by an attack's threat: not sited there, moved off one, a save's sited again; a battery resting by the ТПУ is none") {
    // The wanted point on a battery's position: the staff takes a place an attack's threat from it.
    command::PostSitingRule r = TestRule("regiment_rear");
    r.behind_m = 0.0;
    command::SiteAsk ask;
    ask.batteries = {Vec3{}};
    ask.centre = Vec3{};
    command::Site s = command::ChooseSite(r, ask, command::SitingGround{});
    SC_EXPECT(s.found && Flat(s.at, Vec3{}) < 1e-6);
    ask.keep_off = {Vec3{}};
    ask.keep_off_m = 3000.0;
    s = command::ChooseSite(r, ask, command::SitingGround{});
    SC_EXPECT(s.found && Flat(s.at, Vec3{}) >= 3000.0 - 1e-6);
    // Sited on bare ground: the КП 5 km and the ТПУ 9 km behind the battery.
    const auto make = [](const std::string& post, const Vec3&, std::string& name) {
        name = post + " place";
        return post == "regiment_kp" ? std::string("rgt_cp") : std::string("rgt_rear");
    };
    campaign::RegimentPosts posts;
    posts.Init(TestData(), command::SitingGround{}, [](const Vec3& a, const Vec3& b) { return Flat(a, b) / 10.0; }, make);
    campaign::PostFormation f = OneBattery(Vec3{});
    f.positions = f.batteries;
    posts.SiteAll(f, 0.0);
    const campaign::RegimentPost* rear = posts.Find("regiment_rear");
    SC_EXPECT(rear != nullptr);
    if (rear == nullptr) return;
    SC_EXPECT_NEAR(rear->at.y, -9000.0, 1e-6);
    // Another battery resting 1 km from the ТПУ (no firing position): the posts stay.
    const Vec3 by_rear{rear->at.x + 1000.0, rear->at.y, 0.0};
    campaign::PostFormation g = f;
    g.batteries.push_back(by_rear);
    SC_EXPECT(posts.Decide(g, 600.0, {}).empty());
    // The same battery taking a position there: the ТПУ moves an attack's threat away from it.
    g.positions.push_back(by_rear);
    std::vector<campaign::PostEvent> ev = posts.Decide(g, 1200.0, {});
    SC_EXPECT(ev.size() == 1 && ev[0].post == "regiment_rear" && rear->why == campaign::PostMoveWhy::Formation);
    SC_EXPECT(rear->reach_ok && Flat(rear->to, by_rear) >= 3000.0 - 1e-6);
    SC_EXPECT(ev.size() == 1 && ev[0].text.find("a battery has taken a position by it") != std::string::npos);
    // A save's ТПУ standing 200 m from the battery's position (sited before the rule): sited again as the session resumes.
    std::vector<campaign::RegimentPost> saved = posts.Posts();
    for (campaign::RegimentPost& p : saved) {
        p.stage = campaign::PostStage::Open;
        if (p.post == "regiment_rear") p.at = Vec3{200.0, 0.0, 0.0};
    }
    campaign::RegimentPosts resumed;
    resumed.Init(TestData(), command::SitingGround{}, [](const Vec3& a, const Vec3& b) { return Flat(a, b) / 10.0; }, make);
    resumed.Restore(saved, &f);
    const campaign::RegimentPost* again = resumed.Find("regiment_rear");
    SC_EXPECT(again != nullptr && Flat(again->at, Vec3{}) >= 3000.0 - 1e-6 && again->anchor == "rgt_rear");
    SC_EXPECT(again != nullptr && again->reason.find("clear of the batteries' positions") != std::string::npos);
    // Restored with no firing position by it (the battery resting there): it stands where the save had it.
    campaign::PostFormation resting = f;
    resting.positions.clear();
    campaign::RegimentPosts kept;
    kept.Init(TestData(), command::SitingGround{}, [](const Vec3& a, const Vec3& b) { return Flat(a, b) / 10.0; }, make);
    kept.Restore(saved, &resting);
    SC_EXPECT(kept.Find("regiment_rear") != nullptr && Flat(kept.Find("regiment_rear")->at, Vec3{200.0, 0.0, 0.0}) < 1e-6);
}
