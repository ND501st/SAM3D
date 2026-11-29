// simcore/campaign/regiment_posts.hpp — the regiment's command posts as its commander sites and moves them (track O; the
// owner, 29 Nov 2026: posts laid out by the period's Soviet doctrine and shifting with the battle situation, moved by
// their decision makers; docs/research/COMMAND_POSTS_2026-11.md, rules in data/command/post_siting.json).
//
// The 15th SAM Regiment keeps a command post (КП), an alternate command post (ЗКП) and a rear post (ТПУ). Its commander
// sites each one on his map against his battle formation (command/post_siting.hpp's ChooseSite: behind his batteries,
// within their radios' reach, the ЗКП apart from the КП) and moves them, never on the truth but on what reached him:
// - his batteries have moved (a new task's area): the posts follow, so that his batteries stay within reach;
// - a post has stood its time at one place (it would be found);
// - an air attack has been reported close to a post (it is found, or soon will be).
// A post moves by bounds (перекатом): it closes down, drives to its new place and opens there, and while the КП is on
// the move the ЗКП holds control. At the old place a guide stays for a while to send on whoever comes looking for it.
// What moves is the decision; the session carries it out (campaign/mission_session.hpp): the regiment's net worked from
// the post in control, the briefings held there, the pipeline's place moved, the batteries told on the net.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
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

enum class PostMoveWhy { None, Formation, Stayed, Threat };

inline const char* PostMoveWhyName(PostMoveWhy w) {
    switch (w) {
        case PostMoveWhy::None: return "none";
        case PostMoveWhy::Formation: return "formation";
        case PostMoveWhy::Stayed: return "stayed";
        case PostMoveWhy::Threat: return "threat";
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
};

// The regiment's battle formation as its commander has it: his batteries' positions and the direction of the enemy.
struct PostFormation {
    std::vector<Vec3> batteries;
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
            posts_.push_back(p);
        }
    }
    // Standing where a save had them (the session resumed).
    void Restore(const std::vector<RegimentPost>& posts) { posts_ = posts; }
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
        const RegimentPost* kp = Find("regiment_kp");
        if (kp != nullptr && kp->stage == PostStage::Open) return kp;
        const RegimentPost* alt = data_.alternate.empty() ? nullptr : Find(data_.alternate);
        if (alt != nullptr && alt->stage == PostStage::Open) return alt;
        return kp;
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
            if (!threat && mv.bounds && p.post == "regiment_kp" && !data_.alternate.empty()) {
                const RegimentPost* alt = Find(data_.alternate);
                if (alt != nullptr && alt->stage != PostStage::Open) continue;
            }
            const command::Site s = SiteFor(*rule, f, &p);
            p.to = s.at;
            p.to_anchor = make_place_ ? make_place_(p.post, s.at, p.to_name) : p.post;
            p.why = why;
            p.reason = reason + "; the new place " + s.why;
            p.sited_for = centre;
            p.reach_ok = s.found;
            p.stage = PostStage::Closing;
            p.stage_until_s = now_s + mv.close_down_s;
            ++p.moves;
            out.push_back({PostEvent::Kind::Ordered, p.post, Abbr(p.post) + " to move (" + reason + "): to " + p.to_name});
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
        return r != nullptr && !r->abbr_ru.empty() ? r->abbr_ru : post;
    }

private:
    static double Flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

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
        command::SiteAsk ask;
        ask.centre = f.Centre();
        ask.away = f.away;
        ask.batteries = f.batteries;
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
        return command::ChooseSite(rule, ask, ground_);
    }

    command::PostSitingData data_;
    command::SitingGround ground_;
    std::function<double(const Vec3&, const Vec3&)> drive_s_;
    std::function<std::string(const std::string&, const Vec3&, std::string&)> make_place_;
    std::function<bool(const RegimentPost&)> arrived_;
    std::vector<RegimentPost> posts_;
    std::vector<Vec3> known_;  // the attacks reported near the posts: places to keep away from
};

}  // namespace campaign
}  // namespace simcore
