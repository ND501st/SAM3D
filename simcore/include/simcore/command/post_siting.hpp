// simcore/command/post_siting.hpp — where our command posts stand, and when and why they move (track O; the owner, 29 Nov
// 2026: the briefing places, command posts and temporary posts laid out as the period's Soviet doctrine has them, and
// shifting with the battle situation; docs/research/COMMAND_POSTS_2026-11.md).
//
// A post is sited by the staff on its map, never placed by hand: the rule (data/command/post_siting.json) says how deep
// behind the regiment's battle formation it stands, how far from the batteries its radios must reach, how far from the
// post it pairs with, and what the staff looks for on the ground (woods to hide in, a road its cars reach it by, clear of
// villages and road junctions, which the enemy's reconnaissance and aviation watch). ChooseSite looks over the ground on a
// grid round the wanted point and takes the best place that keeps the rule's limits, with the reasons. The decision
// maker who moves the posts (the regiment's commander, campaign/regiment_posts.hpp) asks it each time he moves one.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "simcore/console_data.hpp"
#include "simcore/country_map.hpp"
#include "simcore/json.hpp"
#include "simcore/nav/routes.hpp"
#include "simcore/vec3.hpp"

namespace simcore {
namespace command {

// One post's siting rule (data/command/post_siting.json's "posts").
struct PostSitingRule {
    std::string post;      // "regiment_kp", "regiment_zkp", "regiment_rear"
    std::string name;      // as the staff says it
    std::string name_ru;
    std::string abbr_ru;   // КП, ЗКП, ТПУ
    std::string place;     // the chain's place it is (data/command/places_pannonia.json): moved with the post ("" none)
    // Against the regiment's battle formation (its batteries' positions) and the enemy (the direction away from him):
    double behind_m = 0.0;                                       // the wanted depth behind the batteries' centre
    double front_min_m = 0.0;                                    // the line of contact at least this far ahead (where there is one)
    double reach_m = std::numeric_limits<double>::infinity();    // every battery within this of it (its radios)
    std::string apart_from;                                      // a post it stands apart from ("regiment_kp" for the ЗКП)
    double apart_min_m = 0.0;
    double apart_max_m = std::numeric_limits<double>::infinity();
    // What the staff looks for on the ground:
    double settlement_clear_m = 0.0;  // from a village's edge
    double junction_clear_m = 0.0;    // from a road junction
    double road_within_m = std::numeric_limits<double>::infinity();  // its cars reach it off a road
    bool cover = true;                // in woods where there are any
    double search_m = 6000.0;         // how far round the wanted point the staff looks
    double step_m = 200.0;            // the grid the ground is looked at on
    double shift_min_m = 0.0;         // a move of the post goes at least this far from where it stood
    // A superior's post it stands near and moves with (the SAM regiment's КП with the division's, pl_rssp_1980 § 83; ""
    // none): between near_min_m (not both under one strike) and near_max_m of it, where that keeps the batteries in reach.
    std::string near_post;
    double near_min_m = 0.0;
    double near_max_m = std::numeric_limits<double>::infinity();
    // Other places of the chain that stand with it (the division's air defence control point at its КП, § 62).
    std::vector<std::string> also_places;
};

// When the posts move, and how long a move takes (data/command/post_siting.json's "moves").
struct PostMoveRules {
    double stay_h = 0.0;              // a post that has stood this long at one place moves (0: never on time alone)
    double threat_m = 0.0;            // an air attack reported within this of a post moves it
    double formation_moved_m = 0.0;   // the batteries' centre this far from where the posts were sited for: they move
    double close_down_s = 0.0;        // свёртывание
    double open_up_s = 0.0;           // развёртывание
    double guide_s = 0.0;             // a guide left at the old place this long, to send on whoever comes there
    bool bounds = true;               // перекатом: another post holds control while the КП moves
    // A reserve area chosen with every main one (pl_rssp_1980 § 71), this far from it: the post goes there when a strike
    // threatens it (0: none chosen).
    double reserve_min_m = 0.0;
    double reserve_max_m = 0.0;
};

struct PostSitingData {
    std::vector<PostSitingRule> posts;
    PostMoveRules moves;
    std::string kp = "regiment_kp";   // the command post among `posts` (the others hold control while it moves)
    std::string who = "the regiment's commander";  // whose decision the moves are
    // The superior's posts' rules (relative to the data folder; "" none): the division's, which a post's near_post names.
    std::string superior;
    std::string unit;   // the order of battle's unit whose troops its posts are sited against ("" the regiment's batteries)
    std::string briefing_at = "regiment_kp";  // where the regiment's evening briefing is held: the post its commander is at
    // The post that holds control while the КП moves (перекатом): in 1985 a SAM regiment has a КП and a ТПУ only, so its
    // rear post ("" none: the КП controls on the move).
    std::string alternate;
    // The regiment's other batteries (theatre objects) its commander sites the posts against, those within formation_m of
    // the battery played (further ones are worked through relays, not by the post's own sets).
    std::vector<std::string> batteries;
    double formation_m = std::numeric_limits<double>::infinity();
    const PostSitingRule* Find(const std::string& post) const {
        for (const PostSitingRule& r : posts) {
            if (r.post == post) return &r;
        }
        return nullptr;
    }
};

// ------------------------------------------------------------------------------------------------------------- the ground

// The ground the staff reads off its map: the road net (with the district's ground, cell by cell, where there is one),
// and the country's settlements, woods, marshes and lakes.
struct SitingGround {
    const nav::RoadGraph* graph = nullptr;
    const CountryDef* country = nullptr;
};

// What a post is sited against.
struct SiteAsk {
    Vec3 centre;                 // the regiment's battle formation's centre (its batteries')
    Vec3 away{0.0, -1.0, 0.0};   // unit vector away from the enemy
    std::vector<Vec3> batteries;
    bool has_apart = false;      // the post it stands apart from, where it stands
    Vec3 apart;
    bool has_was = false;        // where it stood before (a move goes shift_min_m from it)
    Vec3 was;
    std::vector<Vec3> avoid;     // places believed known to the enemy (old sites, an attack's point)
    double avoid_m = 2000.0;
    // The batteries' firing positions it keeps clear of, by keep_off_m: an attack on a battery there would be on the post
    // too (and move it, data's moves.threat_m).
    std::vector<Vec3> keep_off;
    double keep_off_m = 0.0;
    // A ring it must stand in, looked for round its centre instead of the wanted depth: near a superior's post, or a
    // reserve area round the main one.
    bool has_ring = false;
    Vec3 ring;
    double ring_min_m = 0.0;
    double ring_max_m = std::numeric_limits<double>::infinity();
    // The line of contact's distance ahead of a point (m), or < 0 where there is none (no front within reach).
    double (*front_m)(const void* ctx, const Vec3& p) = nullptr;
    const void* front_ctx = nullptr;
};

struct Site {
    bool found = false;
    Vec3 at;
    bool woods = false;
    double road_m = 0.0;
    double settlement_m = 0.0;
    double junction_m = 0.0;
    std::string why;  // why this place, or why none kept the rule
};

namespace detail {

inline bool InAnyPolygon(const std::vector<MapPolygonDef>& polys, double e, double n) {
    for (const MapPolygonDef& p : polys) {
        if (mapgeo::InPolygon(p.points, e, n)) return true;
    }
    return false;
}
inline bool InAnyLake(const std::vector<MapLakeDef>& lakes, double e, double n) {
    for (const MapLakeDef& l : lakes) {
        if (mapgeo::InPolygon(l.points, e, n)) return true;
    }
    return false;
}

// The ground at a point: the district's grid where it covers the point, else the country's own shapes.
inline nav::Ground GroundAt(const SitingGround& g, double e, double n) {
    const nav::GroundGrid* grid = g.graph != nullptr ? g.graph->GetGround() : nullptr;
    if (grid != nullptr && grid->Covers({e, n})) return grid->At({e, n});
    if (g.country == nullptr) return nav::Ground::Open;
    if (InAnyLake(g.country->ground.lakes, e, n)) return nav::Ground::Water;
    if (InAnyPolygon(g.country->ground.marshes, e, n)) return nav::Ground::Marsh;
    for (const CountrySettlementDef& s : g.country->settlements) {
        if (std::hypot(e - s.centre.east_m, n - s.centre.north_m) < s.radius_m) return nav::Ground::BuiltUp;
    }
    if (InAnyPolygon(g.country->ground.forests, e, n)) return nav::Ground::Woods;
    return nav::Ground::Open;
}

// The same ground read over one search's box: only the country's shapes that reach into it are tested (a search outside
// the district's grid reads thousands of points, each against every forest of the country otherwise).
class LocalGround {
public:
    LocalGround(const SitingGround& g, double e0, double n0, double e1, double n1) : g_(g) {
        if (g.country == nullptr) return;
        const auto keep = [&](const std::vector<MapPoint>& pts) {
            double a = std::numeric_limits<double>::infinity(), b = a, c = -a, d = -a;
            for (const MapPoint& p : pts) {
                a = std::min(a, p.east_m);
                b = std::min(b, p.north_m);
                c = std::max(c, p.east_m);
                d = std::max(d, p.north_m);
            }
            return !pts.empty() && c >= e0 && a <= e1 && d >= n0 && b <= n1;
        };
        for (const MapLakeDef& l : g.country->ground.lakes) {
            if (keep(l.points)) lakes_.push_back(&l.points);
        }
        for (const MapPolygonDef& p : g.country->ground.marshes) {
            if (keep(p.points)) marshes_.push_back(&p.points);
        }
        for (const MapPolygonDef& p : g.country->ground.forests) {
            if (keep(p.points)) forests_.push_back(&p.points);
        }
        for (const CountrySettlementDef& s : g.country->settlements) {
            if (s.centre.east_m + s.radius_m >= e0 && s.centre.east_m - s.radius_m <= e1 && s.centre.north_m + s.radius_m >= n0 &&
                s.centre.north_m - s.radius_m <= n1) {
                towns_.push_back(&s);
            }
        }
    }
    nav::Ground At(double e, double n) const {
        const nav::GroundGrid* grid = g_.graph != nullptr ? g_.graph->GetGround() : nullptr;
        if (grid != nullptr && grid->Covers({e, n})) return grid->At({e, n});
        if (g_.country == nullptr) return nav::Ground::Open;
        for (const std::vector<MapPoint>* p : lakes_) {
            if (mapgeo::InPolygon(*p, e, n)) return nav::Ground::Water;
        }
        for (const std::vector<MapPoint>* p : marshes_) {
            if (mapgeo::InPolygon(*p, e, n)) return nav::Ground::Marsh;
        }
        for (const CountrySettlementDef* s : towns_) {
            if (std::hypot(e - s->centre.east_m, n - s->centre.north_m) < s->radius_m) return nav::Ground::BuiltUp;
        }
        for (const std::vector<MapPoint>* p : forests_) {
            if (mapgeo::InPolygon(*p, e, n)) return nav::Ground::Woods;
        }
        return nav::Ground::Open;
    }

private:
    const SitingGround& g_;
    std::vector<const std::vector<MapPoint>*> lakes_, marshes_, forests_;
    std::vector<const CountrySettlementDef*> towns_;
};

}  // namespace detail

// The best place for `rule`'s post against `ask` on `ground`: the limits kept (every battery within reach, apart from its
// pair, shifted from where it stood, clear of the batteries' positions, the front far enough ahead, on dry open or wooded
// ground), then the most woods round
// it, a road within reach, villages and junctions kept clear, nearest the wanted point, away from the places the enemy is
// believed to know. Deterministic: the grid is walked in one order and ties keep the first.
inline Site ChooseSite(const PostSitingRule& rule, const SiteAsk& ask, const SitingGround& ground) {
    Site best;
    const double step = std::max(25.0, rule.step_m);
    const Vec3 want = ask.has_ring ? Vec3{ask.ring.x, ask.ring.y, 0.0}
                                   : Vec3{ask.centre.x + ask.away.x * rule.behind_m, ask.centre.y + ask.away.y * rule.behind_m, 0.0};
    const double r = std::max(step, ask.has_ring && std::isfinite(ask.ring_max_m) ? std::max(rule.search_m, ask.ring_max_m) : rule.search_m);
    // The roads and junctions round the search, once.
    std::vector<std::pair<MapPoint, MapPoint>> edges;
    std::vector<MapPoint> junctions;
    if (ground.graph != nullptr) {
        const auto& nodes = ground.graph->Nodes();
        const double pad = r + std::max(rule.road_within_m < 1e8 ? rule.road_within_m : 0.0, rule.junction_clear_m) + 2000.0;
        const auto inside = [&](const MapPoint& p) { return std::fabs(p.east_m - want.x) <= pad && std::fabs(p.north_m - want.y) <= pad; };
        for (const nav::NavEdge& e : ground.graph->Edges()) {
            const MapPoint& a = nodes[static_cast<std::size_t>(e.a)].at;
            const MapPoint& b = nodes[static_cast<std::size_t>(e.b)].at;
            if (inside(a) || inside(b)) edges.push_back({a, b});
        }
        for (const nav::NavNode& nd : nodes) {
            if (nd.edges.size() >= 3 && inside(nd.at)) junctions.push_back(nd.at);
        }
    }
    std::vector<const CountrySettlementDef*> towns;
    if (ground.country != nullptr) {
        for (const CountrySettlementDef& s : ground.country->settlements) {
            if (std::hypot(s.centre.east_m - want.x, s.centre.north_m - want.y) < r + s.radius_m + rule.settlement_clear_m + 1000.0) towns.push_back(&s);
        }
    }
    const detail::LocalGround local(ground, want.x - r - 200.0, want.y - r - 200.0, want.x + r + 200.0, want.y + r + 200.0);
    const int n = static_cast<int>(std::ceil(r / step));
    double best_score = -std::numeric_limits<double>::infinity();
    int kept = 0, refused_reach = 0, refused_apart = 0, refused_ground = 0, refused_front = 0, refused_shift = 0, refused_battery = 0;
    for (int j = -n; j <= n; ++j) {
        for (int i = -n; i <= n; ++i) {
            const double e = want.x + i * step, nn = want.y + j * step;
            const double off = std::hypot(e - want.x, nn - want.y);
            if (off > r) continue;
            const Vec3 p{e, nn, 0.0};
            bool reach = true;
            for (const Vec3& b : ask.batteries) reach = reach && std::hypot(b.x - e, b.y - nn) <= rule.reach_m;
            if (!reach) {
                ++refused_reach;
                continue;
            }
            if (ask.has_apart) {
                const double d = std::hypot(ask.apart.x - e, ask.apart.y - nn);
                if (d < rule.apart_min_m || d > rule.apart_max_m) {
                    ++refused_apart;
                    continue;
                }
            }
            if (ask.has_ring && (off < ask.ring_min_m || off > ask.ring_max_m)) {
                ++refused_apart;
                continue;
            }
            if (ask.has_was && std::hypot(ask.was.x - e, ask.was.y - nn) < rule.shift_min_m) {
                ++refused_shift;
                continue;
            }
            bool by_battery = false;
            for (const Vec3& b : ask.keep_off) by_battery = by_battery || std::hypot(b.x - e, b.y - nn) < ask.keep_off_m;
            if (by_battery) {
                ++refused_battery;
                continue;
            }
            if (ask.front_m != nullptr) {
                const double f = ask.front_m(ask.front_ctx, p);
                if (f >= 0.0 && f < rule.front_min_m) {
                    ++refused_front;
                    continue;
                }
            }
            const nav::Ground here = local.At(e, nn);
            if (here == nav::Ground::Water || here == nav::Ground::Marsh || here == nav::Ground::BuiltUp) {
                ++refused_ground;
                continue;
            }
            ++kept;
            // The woods round it: the place itself and the four points 150 m off (inside the wood, not on its edge).
            int woods = here == nav::Ground::Woods ? 1 : 0;
            if (woods == 1) {
                for (const auto& d : {std::pair<double, double>{150.0, 0.0}, {-150.0, 0.0}, {0.0, 150.0}, {0.0, -150.0}}) {
                    woods += local.At(e + d.first, nn + d.second) == nav::Ground::Woods ? 1 : 0;
                }
            }
            double road = std::numeric_limits<double>::infinity();
            for (const auto& s : edges) {
                road = std::min(road, mapgeo::DistToSegment(e, nn, s.first.east_m, s.first.north_m, s.second.east_m, s.second.north_m, nullptr));
            }
            double junction = std::numeric_limits<double>::infinity();
            for (const MapPoint& q : junctions) junction = std::min(junction, std::hypot(q.east_m - e, q.north_m - nn));
            double town = std::numeric_limits<double>::infinity();
            for (const CountrySettlementDef* s : towns) town = std::min(town, std::hypot(s->centre.east_m - e, s->centre.north_m - nn) - s->radius_m);
            double score = -off / 1000.0;
            if (rule.cover) score += 0.8 * woods;
            // No road on the staff's map round the search: the worst a road can count, but a place all the same.
            const double road_far = r + 10000.0;
            if (road > rule.road_within_m) score -= 2.0 + (std::min(road, road_far) - std::min(rule.road_within_m, road_far)) / 500.0;
            if (town < rule.settlement_clear_m) score -= 2.0 + (rule.settlement_clear_m - town) / 500.0;
            if (junction < rule.junction_clear_m) score -= 1.5 + (rule.junction_clear_m - junction) / 500.0;
            for (const Vec3& a : ask.avoid) {
                const double d = std::hypot(a.x - e, a.y - nn);
                if (d < ask.avoid_m) score -= 3.0 * (1.0 - d / ask.avoid_m);
            }
            if (score > best_score + 1e-9) {
                best_score = score;
                best.found = true;
                best.at = p;
                best.woods = woods >= 3;
                best.road_m = road;
                best.settlement_m = town;
                best.junction_m = junction;
            }
        }
    }
    if (!best.found) {
        best.at = want;
        best.why = "no place kept the rule (" + std::to_string(kept) + " kept but none scored, " + std::to_string(refused_reach) + " out of the batteries' reach, " + std::to_string(refused_apart) +
                   " too near or far from its pair or ring, " + std::to_string(refused_shift) + " too near where it stood, " + std::to_string(refused_battery) +
                   " by a battery's position, " + std::to_string(refused_front) +
                   " too near the front, " + std::to_string(refused_ground) + " on water, marsh or in a village): the wanted point";
        return best;
    }
    // A distance as the staff writes it ("no X on the map near" where none is within the search).
    const auto km = [](double m, const char* what) {
        char t[400];
        if (!std::isfinite(m)) {
            std::snprintf(t, sizeof(t), "no %s on the map near", what);
        } else {
            std::snprintf(t, sizeof(t), "%.1f km %s %s", std::max(0.0, m) / 1000.0, std::strcmp(what, "road") == 0 ? "off the" : "from a", what);
        }
        return std::string(t);
    };
    best.why = std::string(best.woods ? "in the woods" : "in the open") + ", " + km(best.road_m, "road") + ", " + km(best.settlement_m, "village") +
               ", " + km(best.junction_m, "junction") + " (" + std::to_string(kept) + " places looked at)";
    return best;
}

// ------------------------------------------------------------------------------------------------------------- the data

namespace detail {

class PostSitingLoader : public simcore::detail::ConsoleLoader {
public:
    bool Load(const json::Value& root, PostSitingData& out) {
        if (!Keys(root, "", {"post_siting_id", "status", "notes", "source", "confidence", "briefing_at", "alternate", "batteries", "formation_m", "posts", "moves", "kp", "who", "superior", "unit"}) || !Provenance(root, "")) {
            return false;
        }
        if (!OptionalString(root, "", "kp", out.kp) || !OptionalString(root, "", "who", out.who) || !OptionalString(root, "", "superior", out.superior) ||
            !OptionalString(root, "", "unit", out.unit)) {
            return false;
        }
        out.briefing_at = out.kp;
        if (!OptionalString(root, "", "briefing_at", out.briefing_at) || !OptionalString(root, "", "alternate", out.alternate)) return false;
        if (const json::Value* bs = root.Find("batteries")) {
            if (!bs->Is(json::Type::Array)) return Fail("batteries", "an array of theatre object ids");
            for (const json::Value& b : bs->items) {
                if (!b.Is(json::Type::String) || b.string.empty()) return Fail("batteries", "an array of theatre object ids");
                out.batteries.push_back(b.string);
            }
        }
        if (!SourcedNumber(root, "formation_m", "formation_m", out.formation_m)) return false;
        const json::Value* posts = root.Find("posts");
        if (posts == nullptr || !posts->Is(json::Type::Array) || posts->items.empty()) return Fail("posts", "a non-empty array");
        for (std::size_t i = 0; i < posts->items.size(); ++i) {
            const json::Value& v = posts->items[i];
            const std::string p = "posts[" + std::to_string(i) + "]";
            PostSitingRule r;
            if (!Keys(v, p, {"post", "name", "name_ru", "abbr_ru", "place", "behind_m", "front_min_m", "reach_m", "apart_from", "apart_min_m", "apart_max_m",
                             "settlement_clear_m", "junction_clear_m", "road_within_m", "cover", "search_m", "step_m", "shift_min_m", "notes",
                             "near_post", "near_min_m", "near_max_m", "also_places"}) ||
                !RequireString(v, p, "post", r.post) || !RequireString(v, p, "name", r.name) || !OptionalString(v, p, "name_ru", r.name_ru) ||
                !OptionalString(v, p, "abbr_ru", r.abbr_ru) || !OptionalString(v, p, "apart_from", r.apart_from) ||
                !OptionalString(v, p, "place", r.place) || !OptionalString(v, p, "near_post", r.near_post)) {
                return false;
            }
            if (const json::Value* ap = v.Find("also_places")) {
                if (!ap->Is(json::Type::Array)) return Fail(Join(p, "also_places"), "an array of the chain's place ids");
                for (const json::Value& a : ap->items) {
                    if (!a.Is(json::Type::String) || a.string.empty()) return Fail(Join(p, "also_places"), "an array of the chain's place ids");
                    r.also_places.push_back(a.string);
                }
            }
            const std::pair<const char*, double*> each[] = {
                {"behind_m", &r.behind_m},          {"front_min_m", &r.front_min_m},           {"reach_m", &r.reach_m},
                {"apart_min_m", &r.apart_min_m},    {"apart_max_m", &r.apart_max_m},           {"settlement_clear_m", &r.settlement_clear_m},
                {"junction_clear_m", &r.junction_clear_m}, {"road_within_m", &r.road_within_m}, {"search_m", &r.search_m},
                {"step_m", &r.step_m},              {"shift_min_m", &r.shift_min_m},           {"near_min_m", &r.near_min_m},
                {"near_max_m", &r.near_max_m}};
            for (const auto& e : each) {
                if (!SourcedNumber(v, Join(p, e.first), e.first, *e.second)) return false;
            }
            if (!OptionalBool(v, p, "cover", r.cover)) return false;
            if (!(r.step_m > 0.0) || !(r.search_m >= r.step_m)) return Fail(Join(p, "search_m"), "at least step_m, which is > 0");
            if (r.apart_max_m < r.apart_min_m) return Fail(Join(p, "apart_max_m"), "at least apart_min_m");
            if (r.near_max_m < r.near_min_m) return Fail(Join(p, "near_max_m"), "at least near_min_m");
            if (out.Find(r.post) != nullptr) return Fail(Join(p, "post"), "'" + r.post + "' twice");
            out.posts.push_back(r);
        }
        for (const PostSitingRule& r : out.posts) {
            if (!r.apart_from.empty() && out.Find(r.apart_from) == nullptr) return Fail("posts", r.post + "'s apart_from '" + r.apart_from + "' is no post");
        }
        if (out.Find(out.kp) == nullptr) return Fail("kp", "'" + out.kp + "' is no post");
        if (out.Find(out.briefing_at) == nullptr) return Fail("briefing_at", "'" + out.briefing_at + "' is no post");
        if (!out.alternate.empty() && (out.alternate == out.kp || out.Find(out.alternate) == nullptr)) {
            return Fail("alternate", "'" + out.alternate + "' is no post other than the " + out.kp);
        }
        const json::Value* m = root.Find("moves");
        if (m == nullptr) return Fail("moves", "required");
        if (!Keys(*m, "moves", {"stay_h", "threat_m", "formation_moved_m", "close_down_s", "open_up_s", "guide_s", "bounds", "notes", "reserve_min_m", "reserve_max_m"})) return false;
        PostMoveRules& mv = out.moves;
        const std::pair<const char*, double*> moves[] = {{"stay_h", &mv.stay_h},         {"threat_m", &mv.threat_m},   {"formation_moved_m", &mv.formation_moved_m},
                                                         {"close_down_s", &mv.close_down_s}, {"open_up_s", &mv.open_up_s}, {"guide_s", &mv.guide_s},
                                                         {"reserve_min_m", &mv.reserve_min_m}, {"reserve_max_m", &mv.reserve_max_m}};
        for (const auto& e : moves) {
            if (!SourcedNumber(*m, Join("moves", e.first), e.first, *e.second)) return false;
        }
        if (mv.reserve_max_m < mv.reserve_min_m) return Fail("moves.reserve_max_m", "at least reserve_min_m");
        return OptionalBool(*m, "moves", "bounds", mv.bounds);
    }

private:
    // A number given as {"value", "source", "confidence"}; absent: the default kept. "inf" is not JSON: a value of -1 for
    // reach_m or apart_max_m means no limit.
    bool SourcedNumber(const json::Value& parent, const std::string& p, const char* key, double& out) {
        const json::Value* v = parent.Find(key);
        if (v == nullptr) return true;
        if (!Keys(*v, p, {"value", "source", "confidence", "notes"}) || !Provenance(*v, p)) return false;
        const json::Value* n = v->Find("value");
        if (n == nullptr || !n->Is(json::Type::Number)) return Fail(Join(p, "value"), "a number");
        if (n->number < 0.0) {
            out = std::numeric_limits<double>::infinity();
            return true;
        }
        out = n->number;
        return true;
    }
};

}  // namespace detail

inline bool LoadPostSiting(const std::string& data_dir, const std::string& rel, PostSitingData& out, std::string* error = nullptr) {
    std::string text;
    if (!simcore::detail::ReadTextFile(data_dir + "/" + rel, text)) {
        if (error != nullptr) *error = "post siting: cannot read " + rel;
        return false;
    }
    json::Value root;
    std::string e;
    if (!json::Parse(text, root, &e)) {
        if (error != nullptr) *error = "post siting: " + e;
        return false;
    }
    detail::PostSitingLoader loader;
    if (!loader.Load(root, out)) {
        if (error != nullptr) *error = "post siting: " + loader.Message();
        return false;
    }
    return true;
}

}  // namespace command
}  // namespace simcore
