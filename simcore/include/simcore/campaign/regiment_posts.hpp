// simcore/campaign/regiment_posts.hpp — the regiment's command posts as its commander sites and moves them (track O; the
// owner, 29 Nov 2026: posts laid out by the period's Soviet doctrine and shifting with the battle situation, moved by
// their decision makers; docs/research/COMMAND_POSTS_2026-11.md, rules in data/command/post_siting.json).
//
// The 15th SAM Regiment keeps a command post (КП) and a rear post (ТПУ), no alternate КП in 1985; the 7th Division a КП
// with its air defence control point and, in defence, an alternate КП (ЗКП) (pl_rssp_1980 §§ 60, 62). Each is one
// RegimentPosts: its commander sites each post on his map against his battle formation (command/post_siting.hpp's
// ChooseSite: behind his batteries or regiments, within their radios' reach, clear of their firing positions by an
// attack's threat, apart from its pair, the SAM regiment's КП near the division's) with a reserve area for each (§ 71),
// and moves them, never on the truth but on what reached him:
// - his batteries have moved (a new task's area), or one has taken a position by a post: the posts follow, so that his
//   batteries stay within reach and a strike on one is not on a post;
// - the superior's post the КП stands near is moving: it moves at the same time (§ 83);
// - a post has stood its time at one place (it would be found);
// - an air attack has been reported close to a post (it is found, or soon will be): it goes to its reserve area.
// A post moves by bounds (перекатом): it closes down, drives to its new place and opens there, and while the КП is on
// the move its alternate holds control. At the old place a guide stays for a while to send on whoever comes looking.
// What moves is the decision; the session carries it out (campaign/mission_session.hpp): the regiment's net worked from
// the post in control, the briefings held there, the pipeline's place moved, the batteries told on the net.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "simcore/command/post_siting.hpp"
#include "simcore/vec3.hpp"

namespace simcore {
namespace campaign {

enum class PostStage { Open, Closing, Moving, Opening };

inline const char* PostStageName(PostStage s) {
    switch (s) {
        case PostStage::Open: return "open";
        case PostStage::Closing: return "closing down";
        case PostStage::Moving: return "on the move";
        case PostStage::Opening: return "opening up";
    }
    return "?";
}

enum class PostMoveWhy { None, Formation, Stayed, Threat, Superior };

inline const char* PostMoveWhyName(PostMoveWhy w) {
    switch (w) {
        case PostMoveWhy::None: return "none";
        case PostMoveWhy::Formation: return "formation";
        case PostMoveWhy::Stayed: return "stayed";
        case PostMoveWhy::Threat: return "threat";
        case PostMoveWhy::Superior: return "superior";
    }
    return "?";
}

// One post as its commander has it.
struct RegimentPost {
    std::string post;    // its rule's id ("regiment_kp", ...)
    std::string anchor;  // the session's place it stands at (or is going to)
    std::string name;    // the place's name as the staff writes it
    Vec3 at;             // where it stands (or stood, while it moves)
    double since_s = 0.0;  // open there since
    PostStage stage = PostStage::Open;
    double stage_until_s = 0.0;  // the end of closing down, the move, or opening up
    Vec3 to;                     // where it is going
    std::string to_anchor, to_name;
    PostMoveWhy why = PostMoveWhy::None;
    std::string reason;          // the commander's reason, as the staff would give it
    Vec3 sited_for;              // the formation's centre it was sited against
    Vec3 guide_at;               // the guide left at the old place, until guide_until_s
    double guide_until_s = -1.0;
    int moves = 0;
    bool reach_ok = true;        // its site kept every battery within reach (else a battery out of it moves it no more)
    bool out = false;            // struck out of action (21.4): holds no control until repaired
    // Its reserve area (pl_rssp_1980 § 71), chosen with the main one; reconnoitred, taken when a strike threatens.
    bool has_reserve = false;
    Vec3 reserve_at;
    std::string reserve_name;
    // The superior's post it was sited near (near_post): where that stood or was going then, and whether it is near it.
    bool has_near_for = false;
    Vec3 near_for;
    bool near_used = false;
};

// The regiment's battle formation as its commander has it: his batteries' positions and the direction of the enemy.
struct PostFormation {
    std::vector<Vec3> batteries;
    // The firing positions among them, which the posts keep clear of (moves.threat_m): a battery resting by a post (at the
    // regiment's rear) is not one.
    std::vector<Vec3> positions;
    Vec3 away{0.0, -1.0, 0.0};
    double (*front_m)(const void* ctx, const Vec3& p) = nullptr;
    const void* front_ctx = nullptr;
    Vec3 Centre() const {
        Vec3 c{0.0, 0.0, 0.0};
        if (batteries.empty()) return c;
        for (const Vec3& b : batteries) c = c + b;
        return c * (1.0 / static_cast<double>(batteries.size()));
    }
};

// What happened to the posts in one step, for the session to carry out.
struct PostEvent {
    enum class Kind { Ordered, Closed, Arrived, Opened };
    Kind kind = Kind::Ordered;
    std::string post;
    std::string text;
};

class RegimentPosts {
public:
    // The rules, the ground the staff reads, how long a drive takes on the roads (from, to: seconds; < 0 no way) and how
    // a new place is named and made a place of the session's roads (returns its id).
    void Init(const command::PostSitingData& data, const command::SitingGround& ground, std::function<double(const Vec3&, const Vec3&)> drive_s,
              std::function<std::string(const std::string& post, const Vec3& at, std::string& name)> make_place) {
        data_ = data;
        ground_ = ground;
        drive_s_ = std::move(drive_s);
        make_place_ = std::move(make_place);
    }
    // A move ends when the session says the post's column has arrived (the КП's on the roads), not at the reckoned time.
    void SetArrived(std::function<bool(const RegimentPost&)> arrived) { arrived_ = std::move(arrived); }
    // Where a superior's post (a rule's near_post) stands, or is going once it has been ordered to move: the move's start
    // and its new place are told to the subordinates (pl_rssp_1980 § 84). False: not known.
    void SetSuperior(std::function<bool(const std::string& post, Vec3& at)> superior) { superior_ = std::move(superior); }
    bool Ready() const { return !posts_.empty(); }
    const command::PostSitingData& Data() const { return data_; }

    // Every post sited at once, standing there from before the session (`now_s`): the КП first, then the others against it.
    void SiteAll(const PostFormation& f, double now_s) {
        posts_.clear();
        for (const command::PostSitingRule& rule : Ordered()) {
            RegimentPost p;
            p.post = rule.post;
            const command::Site s = SiteFor(rule, f, nullptr);
            p.at = s.at;
            p.anchor = make_place_ ? make_place_(rule.post, s.at, p.name) : rule.post;
            p.since_s = now_s;
            p.sited_for = f.Centre();
            p.reach_ok = s.found;
            p.reason = "sited " + s.why;
            NearFor(rule, f, p, p.at);
            posts_.push_back(p);
            ChooseReserve(rule, f, posts_.back(), posts_.back().at);
        }
    }
    // Standing where a save had them (the session resumed).
    // With the formation, each one's reserve area chosen again and the superior's post it stands near noted. One the save
    // has by a battery's position (sited before the posts kept clear of them) is sited again at once.
    void Restore(const std::vector<RegimentPost>& posts, const PostFormation* f = nullptr) {
        posts_ = posts;
        if (f == nullptr) return;
        for (RegimentPost& p : posts_) {
            const command::PostSitingRule* rule = data_.Find(p.post);
            if (rule == nullptr) continue;
            if (p.stage == PostStage::Open && ByBattery(*f, p.at)) {
                const command::Site s = SiteFor(*rule, *f, nullptr);
                if (s.found) {
                    p.at = s.at;
                    if (make_place_) p.anchor = make_place_(p.post, s.at, p.name);
                    p.sited_for = f->Centre();
                    p.reach_ok = true;
                    p.reason = "sited again clear of the batteries' positions, " + s.why;
                }
            }
            NearFor(*rule, *f, p, p.at);
            ChooseReserve(*rule, *f, p, p.at);
        }
    }
    const std::vector<RegimentPost>& Posts() const { return posts_; }
    const RegimentPost* Find(const std::string& post) const {
        for (const RegimentPost& p : posts_) {
            if (p.post == post) return &p;
        }
        return nullptr;
    }
    // The post in control: the КП while it is open, else its alternate (the ТПУ holds control while the КП moves), else
    // the КП (controlling on the move).
    const RegimentPost* Control() const {
        const RegimentPost* kp = Find(data_.kp);
        if (kp != nullptr && kp->stage == PostStage::Open && !kp->out) return kp;
        const RegimentPost* alt = data_.alternate.empty() ? nullptr : Find(data_.alternate);
        if (alt != nullptr && alt->stage == PostStage::Open && !alt->out) return alt;
        return kp;
    }
    // A post struck out of action (roadmap 21.4: its object in the air war at or below its function to stand), or back:
    // while out it holds no control. False: no such post, or no change.
    bool SetOut(const std::string& post, bool out) {
        for (RegimentPost& p : posts_) {
            if (p.post != post) continue;
            if (p.out == out) return false;
            p.out = out;
            return true;
        }
        return false;
    }

    // The commander decides, each minute: a post whose reason to move has come starts closing down for its new place.
    // `attacks`: the points of the air attacks reported to him since he last decided. `quiet`: no decisive moment of the
    // battle now (no raid in the sky): posts are not moved in one (pl_rssp_1980 § 83) except where a strike threatens
    // them, when the post's chief moves it himself.
    std::vector<PostEvent> Decide(const PostFormation& f, double now_s, const std::vector<Vec3>& attacks, bool quiet = true) {
        std::vector<PostEvent> out;
        for (const Vec3& a : attacks) known_.push_back(a);
        const command::PostMoveRules& mv = data_.moves;
        const Vec3 centre = f.Centre();
        for (RegimentPost& p : posts_) {
            if (p.stage != PostStage::Open) continue;
            const command::PostSitingRule* rule = data_.Find(p.post);
            if (rule == nullptr) continue;
            PostMoveWhy why = PostMoveWhy::None;
            std::string reason;
            bool reach = true;
            for (const Vec3& b : f.batteries) reach = reach && Flat(b, p.at) <= rule->reach_m;
            if (mv.threat_m > 0.0) {
                for (const Vec3& a : attacks) {
                    if (Flat(a, p.at) <= mv.threat_m) {
                        why = PostMoveWhy::Threat;
                        char b[96];
                        std::snprintf(b, sizeof(b), "an air attack reported %.1f km from it", Flat(a, p.at) / 1000.0);
                        reason = b;
                        break;
                    }
                }
            }
            if (why == PostMoveWhy::None && !f.batteries.empty() && mv.formation_moved_m > 0.0 && (Flat(centre, p.sited_for) > mv.formation_moved_m || (!reach && p.reach_ok))) {
                why = PostMoveWhy::Formation;
                reason = reach ? "the batteries have moved on" : "a battery is out of its radios' reach";
            }
            if (why == PostMoveWhy::None && ByBattery(f, p.at)) {
                why = PostMoveWhy::Formation;
                reason = "a battery has taken a position by it";
            }
            Vec3 sup;
            if (why == PostMoveWhy::None && !rule->near_post.empty() && superior_ && superior_(rule->near_post, sup) && NearPossible(*rule, f, sup) &&
                (!p.has_near_for || Flat(sup, p.near_for) > kSuperiorMovedM)) {
                why = PostMoveWhy::Superior;
                reason = "the " + Abbr(rule->near_post) + " it stands near " + (p.has_near_for ? "is moving" : "is within reach") + ": it moves with it";
            }
            if (why == PostMoveWhy::None && mv.stay_h > 0.0 && now_s - p.since_s >= mv.stay_h * 3600.0) {
                why = PostMoveWhy::Stayed;
                char b[96];
                std::snprintf(b, sizeof(b), "it has stood %.0f h at one place", (now_s - p.since_s) / 3600.0);
                reason = b;
            }
            if (why == PostMoveWhy::None) continue;
            // Under a strike's threat the post's chief moves it himself, at once (pl_rssp_1980 § 83). Else not in a decisive
            // moment, and by bounds: not while its pair is away from its place, the КП only once its alternate is open to
            // take control.
            const bool threat = why == PostMoveWhy::Threat;
            if (!threat && !quiet) continue;
            if (!threat && mv.bounds && Busy(rule)) continue;
            if (!threat && mv.bounds && p.post == data_.kp && !data_.alternate.empty()) {
                const RegimentPost* alt = Find(data_.alternate);
                if (alt != nullptr && alt->stage != PostStage::Open) continue;
            }
            // Under a strike's threat to its reserve area, reconnoitred already, unless the attack was near that too.
            command::Site s;
            bool reserve = false;
            if (threat && p.has_reserve) {
                bool clear = true;
                for (const Vec3& a : attacks) clear = clear && Flat(a, p.reserve_at) > mv.threat_m;
                if (clear) {
                    s.found = true;
                    s.at = p.reserve_at;
                    s.why = "its reserve area, reconnoitred with the main one";
                    reserve = true;
                }
            }
            if (!reserve) s = SiteFor(*rule, f, &p);
            p.to = s.at;
            p.to_anchor = make_place_ ? make_place_(p.post, s.at, p.to_name) : p.post;
            p.why = why;
            p.reason = reason + "; the new place " + s.why;
            p.sited_for = centre;
            p.reach_ok = s.found;
            if (!reserve) NearFor(*rule, f, p, p.to);
            ChooseReserve(*rule, f, p, p.to);
            p.stage = PostStage::Closing;
            p.stage_until_s = now_s + mv.close_down_s;
            ++p.moves;
            out.push_back({PostEvent::Kind::Ordered, p.post, Abbr(p.post) + " to move (" + reason + "): to " + p.to_name + (reserve ? ", its reserve area" : "")});
        }
        return out;
    }

    // The moves carried on: closing down, driving and opening up, each at its time.
    std::vector<PostEvent> Step(double now_s) {
        std::vector<PostEvent> out;
        const command::PostMoveRules& mv = data_.moves;
        for (RegimentPost& p : posts_) {
            if (p.stage == PostStage::Open || now_s < p.stage_until_s) continue;
            if (p.stage == PostStage::Closing) {
                const double d = drive_s_ ? drive_s_(p.at, p.to) : -1.0;
                p.stage = PostStage::Moving;
                p.stage_until_s = now_s + std::max(0.0, d);
                p.guide_at = p.at;
                p.guide_until_s = now_s + mv.guide_s;
                out.push_back({PostEvent::Kind::Closed, p.post, Abbr(p.post) + " closed down at " + p.name + ", on the move to " + p.to_name});
            } else if (p.stage == PostStage::Moving) {
                if (arrived_ && !arrived_(p)) continue;
                p.stage = PostStage::Opening;
                p.stage_until_s = now_s + mv.open_up_s;
                p.at = p.to;
                p.anchor = p.to_anchor;
                p.name = p.to_name;
                out.push_back({PostEvent::Kind::Arrived, p.post, Abbr(p.post) + " arrived at " + p.name});
            } else if (p.stage == PostStage::Opening) {
                p.stage = PostStage::Open;
                p.since_s = now_s;
                out.push_back({PostEvent::Kind::Opened, p.post, Abbr(p.post) + " open at " + p.name});
            }
        }
        return out;
    }

    // The guide at a post's old place, if one stands there now (he sends on whoever comes looking for the post).
    const RegimentPost* GuideAt(const Vec3& where, double now_s, double within_m) const {
        for (const RegimentPost& p : posts_) {
            if (p.guide_until_s >= now_s && Flat(p.guide_at, where) <= within_m) return &p;
        }
        return nullptr;
    }

    std::string Abbr(const std::string& post) const {
        const command::PostSitingRule* r = data_.Find(post);
        if (r != nullptr && !r->abbr_ru.empty()) return r->abbr_ru;
        for (const auto& n : superior_names_) {
            if (n.first == post) return n.second;
        }
        return post;
    }
    // How the staff writes a superior's post (the division's КП: «КП дивизии»).
    void NameSuperior(const std::string& post, const std::string& abbr) { superior_names_.push_back({post, abbr}); }

private:
    static constexpr double kSuperiorMovedM = 1000.0;  // the superior's post this far from where it was: it has moved
    static double Flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

    // A place within an attack's threat of a battery's firing position (moves.threat_m): an attack on the battery would
    // move the post too, so the commander keeps his posts clear of them.
    bool ByBattery(const PostFormation& f, const Vec3& at) const {
        if (!(data_.moves.threat_m > 0.0)) return false;
        for (const Vec3& b : f.positions) {
            if (Flat(b, at) < data_.moves.threat_m) return true;
        }
        return false;
    }

    // A site near the superior's post keeps every battery within the post's reach (else the КП stands by its batteries).
    bool NearPossible(const command::PostSitingRule& rule, const PostFormation& f, const Vec3& sup) const {
        if (!std::isfinite(rule.near_max_m)) return true;
        for (const Vec3& b : f.batteries) {
            if (Flat(b, sup) > rule.reach_m - rule.near_max_m) return false;
        }
        return true;
    }
    // Where the superior's post was when this one was sited, and whether it was sited near it.
    void NearFor(const command::PostSitingRule& rule, const PostFormation& f, RegimentPost& p, const Vec3& at) const {
        p.has_near_for = false;
        p.near_used = false;
        Vec3 sup;
        if (rule.near_post.empty() || !superior_ || !superior_(rule.near_post, sup)) return;
        p.has_near_for = true;
        p.near_for = sup;
        p.near_used = NearPossible(rule, f, sup) && Flat(at, sup) <= rule.near_max_m + 1.0;
    }
    // The reserve area for a post going to (or standing at) `main` (pl_rssp_1980 § 71).
    void ChooseReserve(const command::PostSitingRule& rule, const PostFormation& f, RegimentPost& p, const Vec3& main) const {
        p.has_reserve = false;
        const command::PostMoveRules& mv = data_.moves;
        if (!(mv.reserve_max_m > 0.0)) return;
        command::SiteAsk ask = AskFor(rule, f, nullptr);
        ask.has_ring = true;
        ask.ring = main;
        ask.ring_min_m = mv.reserve_min_m;
        ask.ring_max_m = mv.reserve_max_m;
        ask.avoid.push_back(main);
        const command::Site s = command::ChooseSite(rule, ask, ground_);
        if (!s.found) return;
        p.has_reserve = true;
        p.reserve_at = s.at;
        std::string name;
        if (make_place_) make_place_("", s.at, name);
        p.reserve_name = name;
    }

    // The rules in siting order: the КП, then each post after the one it stands apart from.
    std::vector<command::PostSitingRule> Ordered() const {
        std::vector<command::PostSitingRule> out;
        std::vector<bool> taken(data_.posts.size(), false);
        for (std::size_t pass = 0; pass < data_.posts.size() + 1 && out.size() < data_.posts.size(); ++pass) {
            for (std::size_t i = 0; i < data_.posts.size(); ++i) {
                if (taken[i]) continue;
                const command::PostSitingRule& r = data_.posts[i];
                bool ready = r.apart_from.empty();
                for (const command::PostSitingRule& o : out) ready = ready || o.post == r.apart_from;
                if (r.post == "regiment_kp" || ready) {
                    out.push_back(r);
                    taken[i] = true;
                }
            }
        }
        return out;
    }
    // A post's pair is away from its place (closing, moving or opening): it waits.
    bool Busy(const command::PostSitingRule* rule) const {
        for (const RegimentPost& o : posts_) {
            const command::PostSitingRule* orule = data_.Find(o.post);
            const bool pair = (rule != nullptr && o.post == rule->apart_from) || (orule != nullptr && orule->apart_from == (rule != nullptr ? rule->post : ""));
            if (pair && o.stage != PostStage::Open) return true;
        }
        return false;
    }
    command::Site SiteFor(const command::PostSitingRule& rule, const PostFormation& f, const RegimentPost* moving) const {
        command::SiteAsk ask = AskFor(rule, f, moving);
        // Near the superior's post where that keeps the batteries in reach (the SAM regiment's КП with the division's),
        // else by its batteries alone.
        Vec3 sup;
        if (!rule.near_post.empty() && superior_ && superior_(rule.near_post, sup) && NearPossible(rule, f, sup)) {
            command::SiteAsk by_sup = ask;
            by_sup.has_ring = true;
            by_sup.ring = sup;
            by_sup.ring_min_m = rule.near_min_m;
            by_sup.ring_max_m = rule.near_max_m;
            command::Site s = command::ChooseSite(rule, by_sup, ground_);
            if (s.found) {
                char b[96];
                std::snprintf(b, sizeof(b), "%.1f km from the %s, ", Flat(s.at, sup) / 1000.0, Abbr(rule.near_post).c_str());
                s.why = b + s.why;
                return s;
            }
        }
        command::Site s = command::ChooseSite(rule, ask, ground_);
        // Its pair stands away from where its depth behind the batteries is (the КП by the division's): looked for round
        // the pair at the distance the rule keeps from it.
        if (!s.found && ask.has_apart && std::isfinite(rule.apart_max_m)) {
            command::SiteAsk round_pair = ask;
            round_pair.has_ring = true;
            round_pair.ring = ask.apart;
            round_pair.ring_min_m = rule.apart_min_m;
            round_pair.ring_max_m = rule.apart_max_m;
            const command::Site t = command::ChooseSite(rule, round_pair, ground_);
            if (t.found) {
                s = t;
                s.why = "round the " + Abbr(rule.apart_from) + ", " + s.why;
            }
        }
        return s;
    }
    command::SiteAsk AskFor(const command::PostSitingRule& rule, const PostFormation& f, const RegimentPost* moving) const {
        command::SiteAsk ask;
        ask.centre = f.Centre();
        ask.away = f.away;
        ask.batteries = f.batteries;
        ask.keep_off = f.positions;
        ask.keep_off_m = data_.moves.threat_m;
        ask.front_m = f.front_m;
        ask.front_ctx = f.front_ctx;
        if (!rule.apart_from.empty()) {
            const RegimentPost* other = Find(rule.apart_from);
            if (other != nullptr) {
                ask.has_apart = true;
                ask.apart = other->stage == PostStage::Open || other->stage == PostStage::Opening ? other->at : other->to;
            }
        }
        // A post another stands apart from (the КП for the ЗКП): it keeps its distance from that one too.
        for (const RegimentPost& o : posts_) {
            const command::PostSitingRule* orule = data_.Find(o.post);
            if (orule != nullptr && orule->apart_from == rule.post && moving != nullptr) ask.avoid.push_back(o.at);
        }
        if (moving != nullptr) {
            ask.has_was = true;
            ask.was = moving->at;
            ask.avoid.push_back(moving->at);
        }
        for (const Vec3& a : known_) ask.avoid.push_back(a);
        return ask;
    }

    command::PostSitingData data_;
    command::SitingGround ground_;
    std::function<double(const Vec3&, const Vec3&)> drive_s_;
    std::function<std::string(const std::string&, const Vec3&, std::string&)> make_place_;
    std::function<bool(const RegimentPost&)> arrived_;
    std::function<bool(const std::string&, Vec3&)> superior_;
    std::vector<std::pair<std::string, std::string>> superior_names_;
    std::vector<RegimentPost> posts_;
    std::vector<Vec3> known_;  // the attacks reported near the posts: places to keep away from
};

}  // namespace campaign
}  // namespace simcore
