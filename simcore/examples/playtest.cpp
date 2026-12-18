// playtest: one seat of a campaign played headless the way the game plays it (docs/PLAYTEST_PLAN.md). The campaign starts
// or continues as USimWorldSubsystem::StartCampaign does it (a new war, or a save as the game wrote it), the session is
// stepped at the game's 0.05 s with the director and the seams, and the player in the seat does what the owner does at the
// keyboard: N (the helper's move, the first it can make, as DoHelpMove) about once a second, and when N has had nothing to
// do for a while, Esc then W (the campaign's wait), until something reaches the seat (the director wakes him) or the
// campaign saves at a seam. Meanwhile it watches what the game draws round him, the battery as the post holds it, and
// checks the moves:
//
//   M1  each launcher leaves with the battery once the march order reached it, and the column moves off within the hour
//   M2  each launcher keeps up with the column while it marches (no long stalls, never left far behind)
//   M3  each launcher deploys at its place once the battery is in its combat formation
//   M4  no launcher stands far from where it should go, not moving, while the battery moves or forms up
//   M5  the player's Osa is where the post's battery has it (what the game draws is the post's battery)
//   T1  each task the regiment gives is planned, ordered, and reported ready
//   F1  the player's Osa that asked for fuel is refuelled within an hour of the battery's next stop (on the move the
//       run waits for the halt), and never runs dry; the hours its power was cut are listed
//   Z1  each TZM run the battery commander orders comes back: at the technical battery within kTzmOutS, and back from it
//       within its way out again and an hour and a half (the crane's loading, the fuel's); each way's time is listed
//   W1  no wait runs through the Osa's power cut unwoken (the longest wait is reported)
//
//   playtest <data dir> new:<adversary>|<campaign.json> <seat> [hours=12] [--npc] [--resave] [--relief h] [--every s] [--log from_h to_h] [--quiet] [--review game.samlog]
//
// <seat>: the post's (battery_commander, squad_leader, operator, radio_operator, driver) or "osa:<station>" (commander,
// deputy_commander, senior_operator, operator, driver). --npc: nobody takes the seat (the NPC crew's run, a baseline).
// --resave: at the first seam, write the save as the game would, start a new session from it (Continue) and play on
// there: the day after a save. --relief h: from that session hour, once the battery has reported ready, the regiment holds it
// worn three days on: the reserve relieves it and it marches to rest (O7). --every: a state line every so many game seconds
// (default 600; 0 none). --log from_h to_h: every line of the post's and the Osa's logs between those session hours
// (what a vehicle that stood was doing).
// Exit code 0 when every check passed, 1 when one failed, 2 when the campaign did not start.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/director.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "simcore/review.hpp"
#include "simcore/helper.hpp"

using namespace simcore;

namespace {

constexpr double kStepS = 0.05;      // USimWorldSubsystem::ScenarioStepSeconds
constexpr double kPressS = 1.0;      // N about once a second of game time
constexpr double kIdleS = 20.0;      // N with nothing to do this long: Esc, W
constexpr double kLeaveS = 900.0;    // M1: a launcher off within this of the column moving off (or of hearing the order)
constexpr double kBehindM = 5000.0;  // M2: a launcher this far from every other vehicle of the battery while it marches...
constexpr double kBehindS = 1800.0;  // ...for this long is left behind
constexpr double kDeployS = 1800.0;  // M3: deployed within this of the battery's combat formation
constexpr double kPlaceM = 200.0;    // M3: within this of its place (slot, or the spot its commander chose)
constexpr double kStuckM = 300.0;    // M4: this far from its goal, standing...
constexpr double kStuckS = 1200.0;   // ...for this long while the battery moves or forms up
constexpr double kDrawnM = 5.0;      // M5: the player's Osa and the post's vehicle apart by no more than this

std::string Hms(double s) {
    if (s < 0.0) return "never";
    char b[32];
    const long t = static_cast<long>(s);
    std::snprintf(b, sizeof(b), "%ld:%02ld:%02ld", t / 3600, (t / 60) % 60, t % 60);
    return b;
}

const char* ModeName(Battery::Mode m) {
    switch (m) {
        case Battery::Mode::Waiting: return "waiting";
        case Battery::Mode::Forming: return "forming";
        case Battery::Mode::Marching: return "marching";
        case Battery::Mode::ShortHalt: return "short halt";
        case Battery::Mode::Formation: return "formation";
        case Battery::Mode::Halted: return "halted";
        case Battery::Mode::Ambush: return "ambush";
        case Battery::Mode::RiverApproach: return "river approach";
        case Battery::Mode::RiverCrossing: return "river crossing";
    }
    return "?";
}

bool Moving(Battery::Mode m) { return m == Battery::Mode::Marching || m == Battery::Mode::RiverApproach || m == Battery::Mode::RiverCrossing; }

double Flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// The player at the keyboard: N about once a second, Esc then W when N has had nothing to do for a while.
struct Player {
    std::string seat;
    bool waiting = false;
    double next_press_s = 0.0;
    double idle_since_s = -1.0;
    double wait_from_s = 0.0;
    int presses = 0, moves = 0, waits = 0;
    double longest_wait_s = 0.0;
    std::map<std::string, int> moves_by_text;

    // N, as USimWorldSubsystem::DoHelpMove: the first move it can make, passing over waits, the driver's halt and blocked ones.
    bool PressN(ScenarioRunner& r, std::string* did) {
        ++presses;
        for (const HelpStep& s : HelpMoves(r, seat)) {
            if (s.kind == HelpStep::Kind::Wait || s.kind == HelpStep::Kind::Halt || !s.blocked.empty()) continue;
            std::string why;
            if (HelpDo(r, s, &why)) {
                ++moves;
                ++moves_by_text[s.text];
                if (did != nullptr) *did = s.text;
                return true;
            }
        }
        return false;
    }
};

struct LauncherWatch {
    std::string id;
    double behind_since_s = -1.0;
    double behind_worst_s = 0.0;
    double stuck_since_s = -1.0;
    double stuck_worst_s = 0.0;
    std::string stuck_where;
    double drawn_apart_m = 0.0;
    int stalls = 0;
    double was_mps = 0.0;
};

// A battery order as the post's book had it, and each launcher's answer to it.
struct OrderSeen {
    int index = -1;
    std::string kind;
    std::string words;
    double at_s = 0.0;
    double column_off_s = -1.0;           // march: the battery's first marching step after it
    double formed_s = -1.0;               // combat formation: the battery in its formation after it
    std::map<std::string, double> heard;  // launcher -> when it heard
    std::map<std::string, double> moved;  // launcher -> its first move after hearing
    std::map<std::string, double> deployed;
    std::map<std::string, double> off_place;  // at formation + kDeployS: how far from its place
};

struct Check {
    std::string id;
    bool ok = true;
    std::vector<std::string> why;
    void Fail(const std::string& w) {
        ok = false;
        if (why.size() < 12) why.push_back(w);
    }
};

class Playtest {
public:
    std::shared_ptr<simcore::review::Recorder> review;
    bool Start(const std::string& data, const std::string& how, const std::string& seat, bool npc, std::string* error) {
        data_ = data;
        seat_spec_ = seat;
        npc_ = npc;
        campaign::MissionSessionDef def;
        if (how.rfind("new:", 0) == 0) {
            campaign::CampaignsData cd;
            if (!campaign::LoadCampaignsData(data, "campaign/campaigns.json", cd, error) ||
                !campaign::NewCampaign(cd, how.substr(4), data, seat, def, header_, error))
                return false;
        } else {
            std::string text;
            if (!simcore::detail::ReadTextFile(how, text)) {
                if (error != nullptr) *error = "cannot read " + how;
                return false;
            }
            if (!campaign::LoadCampaignSaveJson(text, saved_, error)) return false;
            saved_.seat = seat;
            header_ = saved_;
            def = campaign::ResumeCampaign(saved_, data);
        }
        return Begin(def, error);
    }

    // Continue from the save of the seam just taken, as the game's menu would: a new session from the save's text.
    bool Resave(const campaign::MissionSession::Seam& seam, std::string* error) {
        const std::string text = campaign::CampaignSaveJson(campaign::SaveOfSeam(header_, *session_, seam));
        std::printf("%s  RESAVE  the save written at the seam (%s, %zu bytes); continuing from it\n", Hms(Now()).c_str(), seam.kind.c_str(), text.size());
        if (!campaign::LoadCampaignSaveJson(text, saved_, error)) return false;
        saved_.seat = seat_spec_;
        header_ = saved_;
        offset_s_ += Now();
        return Begin(campaign::ResumeCampaign(saved_, data_), error);
    }

    bool Begin(const campaign::MissionSessionDef& def, std::string* error) {
        session_ = std::make_unique<campaign::MissionSession>();
        if (!session_->Start(def, data_, error)) return false;
        if (review) {
            if (auto* war = session_->MutableCampaign()) war->Observe(review);
            review->SessionStep(*session_, true);
        }
        const bool osa_seat = seat_spec_.rfind("osa:", 0) == 0;
        if (osa_seat && session_->Osa() == nullptr) {
            if (error != nullptr) *error = "an Osa seat, but the campaign has no Osa beside the post";
            return false;
        }
        runner_ = osa_seat ? session_->Osa() : &session_->Runner();
        std::string station = seat_spec_;
        if (station.rfind("osa:", 0) == 0) station = station.substr(4);
        if (station.rfind("post:", 0) == 0) station = station.substr(5);
        player_ = Player{};
        player_.seat = station;
        if (!npc_) {
            if (!runner_->TakeSeat(station, "Player")) {
                if (error != nullptr) *error = "no seat '" + station + "' to take";
                return false;
            }
            runner_->SetHelper(true);
        }
        director_ = std::make_unique<campaign::Director>(station);
        director_->FollowPlayer("Player");
        seen_orders_ = 0;
        log_seen_post_ = log_seen_osa_ = 0;
        orders_.clear();
        launchers_.clear();
        mode_ = Battery::Mode::Waiting;
        task_seen_ = session_->TasksGiven().size();
        return true;
    }

    // --relief: from this session hour, once the battery has reported ready, the regiment's picture is three days on and
    // the battery worn (as test_redeploy.cpp gives it): the relief, the march to rest and the task after it.
    void SetRelief(double h) { relief_h_ = h; }
    void SetLogWindow(double from_h, double to_h) {
        log_from_s_ = from_h * 3600.0;
        log_to_s_ = to_h * 3600.0;
    }
    void ForceRelief() {
        if (session_->Regiment() == nullptr || session_->Runner().LastReportS() < 0.0 || session_->InLineH() < 0.0) return;
        relief_given_ = true;
        campaign::RegimentPicture p = session_->RegimentHolds();
        p.now_h = session_->InLineH() + 80.0;
        const bool given = session_->RegimentDecides(p, true);
        std::printf("%s  RELIEF  the regiment's picture three days on: %s (%s)\n", Hms(Now()).c_str(), given ? "decided" : "nothing decided",
                    session_->ReliefStage());
    }

    double Now() const { return session_ ? session_->Runner().Time() : 0.0; }
    double Total() const { return offset_s_ + Now(); }

    void Run(double hours, double every_s, bool quiet, bool resave) {
        const double until_s = Now() + hours * 3600.0;
        double next_line_s = Now();
        bool resaved = false;
        while (Now() < until_s && !session_->Runner().Finished()) {
            session_->Step(kStepS);
        if (review) review->SessionStep(*session_);
            const std::vector<campaign::Wake> wakes = director_->Step(*runner_);
            if (!wakes.empty() && player_.waiting) Woken(wakes.back().why + ": " + wakes.back().detail);
            campaign::MissionSession::Seam seam;
            if (session_->TakeSeam(seam)) {
                ++seams_;
                if (player_.waiting) Woken("the campaign saved at a seam (" + seam.kind + ")");
                std::printf("%s  SEAM    %s: the game saves here\n", Hms(Now()).c_str(), seam.kind.c_str());
                if (resave && !resaved) {
                    resaved = true;
                    std::string e;
                    if (!Resave(seam, &e)) {
                        std::printf("%s  RESAVE  FAILED: %s\n", Hms(Now()).c_str(), e.c_str());
                        resave_failed_ = true;
                        return;
                    }
                    continue;
                }
            }
            if (relief_h_ >= 0.0 && Now() >= relief_h_ * 3600.0 && !relief_given_) ForceRelief();
            if (!npc_) Play(quiet);
            Watch(quiet);
            if (every_s > 0.0 && Now() >= next_line_s) {
                next_line_s = Now() + every_s;
                StateLine();
            }
        }
        if (player_.waiting) player_.longest_wait_s = std::max(player_.longest_wait_s, Now() - player_.wait_from_s);
    }

    int Report() {
        std::vector<Check> checks;
        Check m1{"M1 each launcher leaves with the battery"}, m2{"M2 each launcher keeps up with the column"},
            m3{"M3 each launcher deploys at its place"}, m4{"M4 no launcher stuck short of its goal"},
            m5{"M5 the player's Osa where the post's battery has it"}, t1{"T1 each task planned, ordered and reported ready"},
            f1{"F1 the player's Osa refuelled at the battery's next stop"}, w1{"W1 no wait runs through the power cut"},
            z1{"Z1 each TZM run comes back"};
        std::printf("\n== Orders on the battery net\n");
        for (const OrderSeen& o : orders_) {
            std::printf("  %s %-17s %s", Hms(o.at_s).c_str(), o.kind.c_str(), o.words.c_str());
            if (o.kind == "march") std::printf("   (the column off %s)", Hms(o.column_off_s).c_str());
            if (o.kind == "combat_formation") std::printf("   (formed %s)", Hms(o.formed_s).c_str());
            std::printf("\n");
            for (const auto& h : o.heard) {
                const auto mv = o.moved.find(h.first);
                const auto dp = o.deployed.find(h.first);
                const auto off = o.off_place.find(h.first);
                std::printf("      %-4s heard %s  moved %s  deployed %s%s\n", h.first.c_str(), Hms(h.second).c_str(),
                            mv == o.moved.end() ? "-" : Hms(mv->second).c_str(), dp == o.deployed.end() ? "-" : Hms(dp->second).c_str(),
                            off == o.off_place.end() ? "" : ("  " + std::to_string(static_cast<int>(off->second)) + " m from its place").c_str());
            }
            // M1: a march heard by a launcher that was to go: it moved within kLeaveS of the column (or of hearing it).
            if (o.kind == "march" && o.column_off_s < 0.0 && Now() > o.at_s + kColumnOffS) {
                m1.Fail("the column never moved off after the march at " + Hms(o.at_s) + " (" + Hms(Now() - o.at_s) + " on)");
            }
            if (o.kind == "march" && o.column_off_s >= 0.0) {
                for (const auto& h : o.heard) {
                    if (Excused(h.first)) continue;
                    const double from = std::max(o.column_off_s, h.second);
                    const auto mv = o.moved.find(h.first);
                    if (Now() < from + kLeaveS) continue;  // not had its time yet
                    if (mv == o.moved.end() || mv->second > from + kLeaveS)
                        m1.Fail(h.first + " did not leave within " + std::to_string(static_cast<int>(kLeaveS / 60)) + " min of " + o.kind + " at " +
                                Hms(o.at_s) + " (moved " + (mv == o.moved.end() ? std::string("never") : Hms(mv->second)) + ")");
                }
            }
            // M3: in the formation each launcher deployed, at its place.
            if (o.kind == "combat_formation" && o.formed_s >= 0.0 && Now() >= o.formed_s + kDeployS) {
                for (const auto& h : o.heard) {
                    if (Excused(h.first)) continue;
                    const auto dp = o.deployed.find(h.first);
                    if (dp == o.deployed.end() || dp->second > o.formed_s + kDeployS)
                        m3.Fail(h.first + " not deployed within " + std::to_string(static_cast<int>(kDeployS / 60)) + " min of the formation at " + Hms(o.formed_s));
                    const auto off = o.off_place.find(h.first);
                    if (off != o.off_place.end() && off->second > kPlaceM)
                        m3.Fail(h.first + " deployed " + std::to_string(static_cast<int>(off->second)) + " m from its place");
                }
            }
        }
        std::printf("\n== Launchers\n");
        for (const auto& l : launchers_) {
            const LauncherWatch& w = l.second;
            std::printf("  %-4s stalls in the moving column %d; behind the column %s at most; stuck %s at most%s; drawn apart %.0f m\n", w.id.c_str(),
                        w.stalls, Hms(w.behind_worst_s).c_str(), Hms(w.stuck_worst_s).c_str(), w.stuck_where.empty() ? "" : (" (" + w.stuck_where + ")").c_str(),
                        w.drawn_apart_m);
            if (w.behind_worst_s > kBehindS) m2.Fail(w.id + " more than " + std::to_string(static_cast<int>(kBehindM / 1000)) + " km from the rest for " + Hms(w.behind_worst_s));
            if (w.stalls > 30) m2.Fail(w.id + " stopped in the moving column " + std::to_string(w.stalls) + " times");
            if (w.stuck_worst_s > kStuckS) m4.Fail(w.id + " stood " + Hms(w.stuck_worst_s) + " short of its goal: " + w.stuck_where);
            if (w.drawn_apart_m > kDrawnM) m5.Fail(w.id + ": the Osa's own hull and the post's vehicle " + std::to_string(static_cast<int>(w.drawn_apart_m)) + " m apart");
        }
        std::printf("\n== Tasks\n");
        for (const TaskSeen& t : tasks_) {
            std::printf("  %s %s (%s): planned %s, march %s, ready %s, by %s\n", Hms(t.given_s).c_str(), t.id.c_str(), t.rule.c_str(), t.planned ? "yes" : "no",
                        Hms(t.march_s).c_str(), Hms(t.ready_s).c_str(), Hms(t.ready_by_s).c_str());
            if (!t.planned) t1.Fail(t.id + " given at " + Hms(t.given_s) + " never planned");
            else if (t.ready_by_s > 0.0 && Now() > t.ready_by_s + 3600.0 && t.ready_s < 0.0) t1.Fail(t.id + ": not reported ready an hour past its ready-by " + Hms(t.ready_by_s));
        }
        std::printf("\n== Fuel (the player's Osa)\n");
        for (const std::string& f : fuel_lines_) std::printf("  %s\n", f.c_str());
        for (const std::string& c : cuts_) std::printf("  the power cut %s\n", c.c_str());
        if (cut_from_s_ >= 0.0) std::printf("  the power cut %s to the end (%s)\n", Hms(cut_from_s_).c_str(), Hms(Now() - cut_from_s_).c_str());
        for (const std::string& u : unserved_) f1.Fail(u);
        if (dry_s_ >= 0.0) f1.Fail("its tank ran dry at " + Hms(dry_s_));
        std::printf("\n== The player (%s)\n  N pressed %d times, %d moves; waited %d times, the longest %s; woken %d times; seams %d\n", npc_ ? "none: the NPC crew" : player_.seat.c_str(),
                    player_.presses, player_.moves, player_.waits, Hms(player_.longest_wait_s).c_str(), director_->Count(), seams_);
        std::vector<std::pair<int, std::string>> top;
        for (const auto& m : player_.moves_by_text) top.push_back({m.second, m.first});
        std::sort(top.rbegin(), top.rend());
        for (std::size_t i = 0; i < top.size() && i < 8; ++i) std::printf("    %4d x %s\n", top[i].first, top[i].second.c_str());
        // A long quiet wait is what the wait is for (a squad leader's night at the post); a wait fails only when it ran
        // through something the player had to know (the Osa's power cut).
        for (const std::string& w : missed_) w1.Fail(w);
        if (resave_failed_) t1.Fail("the save written at the seam did not continue");
        std::printf("\n== The TZM's runs\n");
        for (const std::string& z : tzm_lines_) std::printf("  %s\n", z.c_str());
        if (!atz_lines_.empty()) std::printf("\n== The ATZ's runs\n");
        for (const std::string& z : atz_lines_) std::printf("  %s\n", z.c_str());
        if (tzm_out_s_ >= 0.0 && tzm_siding_s_ < 0.0 && Now() - tzm_out_s_ > kTzmOutS) {
            z1.Fail("the TZM out since " + Hms(tzm_out_s_) + ", not at the technical battery " + Hms(Now() - tzm_out_s_) + " on");
        }
        if (tzm_out_s_ >= 0.0 && tzm_siding_s_ >= 0.0 && Now() - tzm_siding_s_ > (tzm_siding_s_ - tzm_out_s_) + kTzmLoadS) {
            z1.Fail("the TZM at the technical battery at " + Hms(tzm_siding_s_) + " (" + Hms(tzm_siding_s_ - tzm_out_s_) + " out), not back " +
                    Hms(Now() - tzm_siding_s_) + " on");
        }
        checks = {m1, m2, m3, m4, m5, t1, f1, z1, w1};
        std::printf("\n== Checks (%s at %s, %s played)\n", seat_spec_.c_str(), Hms(Total()).c_str(), Hms(Now()).c_str());
        int failed = 0;
        for (const Check& c : checks) {
            std::printf("  [%s] %s\n", c.ok ? "PASS" : "FAIL", c.id.c_str());
            for (const std::string& w : c.why) std::printf("         %s\n", w.c_str());
            failed += c.ok ? 0 : 1;
        }
        return failed == 0 ? 0 : 1;
    }

private:
    struct TaskSeen {
        std::string id, rule;
        double given_s = 0.0, march_s = -1.0, ready_s = -1.0, ready_by_s = -1.0;
        bool planned = false;
    };

    void Woken(const std::string& why) {
        const double waited = Now() - player_.wait_from_s;
        player_.longest_wait_s = std::max(player_.longest_wait_s, waited);
        player_.waiting = false;
        player_.idle_since_s = -1.0;
        player_.next_press_s = Now() + 2.0;  // he reads what woke him
        std::printf("%s  WOKEN   after %s: %s\n", Hms(Now()).c_str(), Hms(waited).c_str(), why.substr(0, 150).c_str());
    }

    void Play(bool quiet) {
        if (player_.waiting || Now() + 1e-9 < player_.next_press_s) return;
        player_.next_press_s = Now() + kPressS;
        std::string did;
        if (player_.PressN(*runner_, &did)) {
            player_.idle_since_s = -1.0;
            if (!quiet) std::printf("%s  N       %s\n", Hms(Now()).c_str(), did.c_str());
            return;
        }
        if (player_.idle_since_s < 0.0) player_.idle_since_s = Now();
        if (Now() - player_.idle_since_s >= kIdleS) {
            player_.waiting = true;
            player_.wait_from_s = Now();
            ++player_.waits;
            if (!quiet) std::printf("%s  WAIT    Esc, W\n", Hms(Now()).c_str());
        }
    }

    // A launcher that is not the battery's to move now: away on a run, broken down, struck, detached.
    bool Excused(const std::string& id) const {
        const Battery* b = session_->Runner().GetBattery();
        const Battery::Vehicle* v = b != nullptr ? b->Find(id) : nullptr;
        return v == nullptr || v->away || v->broken || v->destroyed || v->detached;
    }

    void Watch(bool quiet) {
        const ScenarioRunner& post = session_->Runner();
        const Battery* b = post.GetBattery();
        if (b == nullptr) return;
        const double t = Now();
        // The battery's mode.
        if (b->CurrentMode() != mode_) {
            if (!quiet) std::printf("%s  BATTERY %s -> %s\n", Hms(t).c_str(), ModeName(mode_), ModeName(b->CurrentMode()));
            mode_ = b->CurrentMode();
            for (OrderSeen& o : orders_) {
                if (o.kind == "march" && o.column_off_s < 0.0 && Moving(mode_)) o.column_off_s = t;
                if (o.kind == "combat_formation" && o.formed_s < 0.0 && mode_ == Battery::Mode::Formation) o.formed_s = t;
            }
        }
        // New orders in the book.
        const command::BatteryOrderNet* net = post.GetBatteryOrders();
        if (net != nullptr) {
            const std::vector<command::BatteryOrderRecord>& book = net->Book().Orders();
            for (; seen_orders_ < book.size(); ++seen_orders_) {
                OrderSeen o;
                o.index = static_cast<int>(seen_orders_);
                o.kind = book[seen_orders_].kind;
                o.words = book[seen_orders_].words;
                o.at_s = t;
                if (o.kind == "march" && Moving(mode_)) o.column_off_s = t;
                if (o.kind == "combat_formation" && mode_ == Battery::Mode::Formation) o.formed_s = t;
                std::printf("%s  ORDER   %s: %s\n", Hms(t).c_str(), o.kind.c_str(), o.words.c_str());
                orders_.push_back(o);
            }
        }
        // Each launcher. A column held whole (at a regulation point, for its time) is not a launcher stalled or stuck: only one
        // standing while others of the battery drive on is.
        const bool all_moving = Moving(b->CurrentMode());
        int driving = 0;
        for (const Battery::Vehicle& v : b->Vehicles()) driving += !v.away && !v.destroyed && !v.detached && v.speed_mps > 0.1 ? 1 : 0;
        for (const Battery::Vehicle& v : b->Vehicles()) {
            if (v.def.kind != BatteryVehicleKind::Launcher) continue;
            LauncherWatch& w = launchers_[v.def.id];
            w.id = v.def.id;
            const bool excused = v.away || v.broken || v.destroyed || v.detached;
            const bool others_drive = driving - (v.speed_mps > 0.1 ? 1 : 0) > 0;
            for (OrderSeen& o : orders_) {
                if (net != nullptr && o.heard.count(v.def.id) == 0 && net->Heard(o.index, v.def.id)) o.heard[v.def.id] = t;
                if (o.heard.count(v.def.id) != 0 && o.moved.count(v.def.id) == 0 && v.speed_mps > 0.1) o.moved[v.def.id] = t;
                if (o.kind == "combat_formation" && o.heard.count(v.def.id) != 0 && o.deployed.count(v.def.id) == 0 && v.deployed && o.formed_s >= 0.0) {
                    o.deployed[v.def.id] = t;
                    const Vec3 place = v.has_spot ? v.spot : v.has_slot ? v.slot : v.goal;
                    o.off_place[v.def.id] = Flat(v.position, place);
                }
            }
            // M2: stalls and behind.
            if (all_moving && others_drive && w.was_mps > 0.1 && v.speed_mps <= 0.1 && !excused) ++w.stalls;
            w.was_mps = v.speed_mps;
            double nearest = 1e12;
            for (const Battery::Vehicle& o : b->Vehicles()) {
                if (o.def.id == v.def.id || o.away || o.destroyed || o.detached) continue;
                nearest = std::min(nearest, Flat(o.position, v.position));
            }
            if (all_moving && !excused && nearest > kBehindM) {
                if (w.behind_since_s < 0.0) w.behind_since_s = t;
                w.behind_worst_s = std::max(w.behind_worst_s, t - w.behind_since_s);
            } else {
                w.behind_since_s = -1.0;
            }
            // M4: stuck short of its goal while the battery moves or forms up.
            const bool should_move = ((all_moving && others_drive) || b->CurrentMode() == Battery::Mode::Formation) && !excused && !v.deployed && !v.waiting;
            const double off = Flat(v.position, v.goal);
            if (should_move && off > kStuckM && v.speed_mps <= 0.1) {
                if (w.stuck_since_s < 0.0) w.stuck_since_s = t;
                if (t - w.stuck_since_s > w.stuck_worst_s) {
                    w.stuck_worst_s = t - w.stuck_since_s;
                    char d[160];
                    std::snprintf(d, sizeof(d), "%.0f m from its goal at %s, the battery %s, %s", off, Hms(w.stuck_since_s).c_str(), ModeName(b->CurrentMode()),
                                  v.absent ? "the order not heard" : v.catching ? "catching up" : "heard the order");
                    w.stuck_where = d;
                }
            } else {
                w.stuck_since_s = -1.0;
            }
        }
        // M5: the player's Osa, drawn from its own hull, where the post's battery has it.
        if (const ScenarioRunner* osa = session_->Osa()) {
            if (const Battery::Vehicle* v = b->Find(session_->OsaCallsign())) {
                LauncherWatch& w = launchers_[v->def.id];
                w.drawn_apart_m = std::max(w.drawn_apart_m, Flat(osa->UnitPosition(), v->position));
            }
            WatchFuel(*osa);
        }
        // Tasks.
        const std::vector<campaign::MissionSession::GivenTask>& given = session_->TasksGiven();
        for (; task_seen_ < given.size(); ++task_seen_) {
            TaskSeen ts;
            ts.id = given[task_seen_].task;
            ts.rule = given[task_seen_].rule;
            ts.given_s = given[task_seen_].at_s;
            tasks_.push_back(ts);
            std::printf("%s  TASK    %s (%s)\n", Hms(t).c_str(), ts.id.c_str(), ts.rule.c_str());
        }
        if (tasks_.empty() && post.HasTask()) {
            TaskSeen ts;
            ts.id = post.Task().id;
            ts.rule = "the session's first";
            tasks_.push_back(ts);
        }
        if (!tasks_.empty()) {
            TaskSeen& ts = tasks_.back();
            const campaign::BatteryPlan& p = post.TaskPlan();
            if (p.planned && p.ready_by_s >= ts.given_s - 1.0) {
                if (!ts.planned) std::printf("%s  PLAN    %s: march %s, there %s, ready %s, by %s\n", Hms(t).c_str(), ts.id.c_str(), Hms(p.march_at_s).c_str(), Hms(p.arrive_s).c_str(), Hms(p.ready_s).c_str(), Hms(p.ready_by_s).c_str());
                ts.planned = true;
                ts.march_s = p.march_at_s;
                ts.ready_by_s = p.ready_by_s;
            }
            if (post.TaskReadyS() >= ts.given_s && ts.ready_s < 0.0) {
                ts.ready_s = post.TaskReadyS();
                std::printf("%s  READY   %s reported ready\n", Hms(t).c_str(), ts.id.c_str());
            }
        }
        // What reached nobody while the player waited: the log lines a player would want to be woken for.
        ScanLog(post.Log().Entries(), log_seen_post_, "post");
        if (const ScenarioRunner* osa = session_->Osa()) ScanLog(osa->Log().Entries(), log_seen_osa_, "osa");
    }

    void WatchFuel(const ScenarioRunner& osa) {
        const FuelModel* f = osa.Fuel();
        if (f == nullptr) return;
        if (f->LevelL() <= 0.0 && dry_s_ < 0.0) dry_s_ = Now();
        // A request outstanding: the clock starts when the battery stops moving (on the move the run waits for the halt).
        const bool moving = mode_ == Battery::Mode::Marching || mode_ == Battery::Mode::Forming;
        if (asked_s_ < 0.0 || moving) {
            stood_from_s_ = -1.0;
            return;
        }
        if (stood_from_s_ < 0.0) stood_from_s_ = Now();
        if (!unserved_told_ && Now() - stood_from_s_ > kServeS) {
            unserved_told_ = true;
            unserved_.push_back("asked for fuel at " + Hms(asked_s_) + "; the battery stood from " + Hms(stood_from_s_) + " and it was not refuelled an hour on");
        }
    }

    void ScanLog(const std::vector<DebriefEntry>& log, std::size_t& seen, const char* who) {
        for (; seen < log.size(); ++seen) {
            const DebriefEntry& e = log[seen];
            if (e.time_s >= log_from_s_ && e.time_s < log_to_s_) {  // --log: every line of the window, to see what a vehicle did
                std::printf("%s  LOG %-4s %s | %s | %s | %s\n", Hms(e.time_s).c_str(), who, ToString(e.kind), e.who.c_str(),
                            e.what.c_str(), e.detail.c_str());
            }
            if (std::string(who) == "osa" && e.what == "fuel") {
                fuel_lines_.push_back(Hms(e.time_s) + "  " + e.detail);
                if (e.detail.rfind("asks for fuel", 0) == 0 && asked_s_ < 0.0) asked_s_ = e.time_s;
                if (e.detail.rfind("power cut", 0) == 0 || e.detail.find("(power cut)") != std::string::npos) {
                    if (cut_from_s_ < 0.0) cut_from_s_ = e.time_s;
                    if (player_.waiting && seat_spec_.rfind("osa:", 0) == 0 && !director_woke_at(e.time_s)) {
                        missed_.push_back("the Osa's power cut at " + Hms(e.time_s) + " while the player waited, and nothing woke him");
                    }
                }
                if (e.detail == "tank full") {
                    if (cut_from_s_ >= 0.0) {
                        cuts_.push_back(Hms(cut_from_s_) + " to " + Hms(e.time_s) + " (" + Hms(e.time_s - cut_from_s_) + ")");
                    }
                    cut_from_s_ = asked_s_ = stood_from_s_ = -1.0;
                    unserved_told_ = false;
                }
            }
            if (std::string(who) == "post" && e.what == "TZM run") {
                tzm_lines_.push_back(Hms(e.time_s) + "  " + e.detail);
                if (e.detail.rfind("sets off", 0) == 0) tzm_out_s_ = e.time_s;
                if (e.detail.rfind("at the technical battery", 0) == 0 && tzm_siding_s_ < 0.0) tzm_siding_s_ = e.time_s;
                if (e.detail.rfind("back at the battery", 0) == 0) {
                    if (tzm_out_s_ >= 0.0 && tzm_siding_s_ >= 0.0) {
                        tzm_lines_.push_back("  the run: out " + Hms(tzm_siding_s_ - tzm_out_s_) + ", back " + Hms(e.time_s - tzm_siding_s_));
                    }
                    tzm_out_s_ = tzm_siding_s_ = -1.0;
                }
            }
            if (std::string(who) == "post" && e.what == "ATZ run") atz_lines_.push_back(Hms(e.time_s) + "  " + e.detail);
            if (std::string(who) == "post" && e.what == "battery" &&
                (e.detail.rfind("to refuel ", 0) == 0 || e.detail.rfind("to reload ", 0) == 0 || e.detail.find("refuelled") != std::string::npos))
                fuel_lines_.push_back(Hms(e.time_s) + "  the post: " + e.detail);
        }
    }

    void StateLine() {
        const ScenarioRunner& post = session_->Runner();
        const Battery* b = post.GetBattery();
        std::printf("%s  STATE   %s%s", Hms(Now()).c_str(), b != nullptr ? ModeName(b->CurrentMode()) : "no battery", player_.waiting ? ", waiting" : "");
        if (b != nullptr) {
            for (const Battery::Vehicle& v : b->Vehicles()) {
                if (v.def.kind != BatteryVehicleKind::Launcher && v.def.kind != BatteryVehicleKind::Reload && v.def.kind != BatteryVehicleKind::Fuel) continue;
                std::printf("  %s %.0fkm %.0f%s%s%s", v.def.id.c_str(), Flat(v.position, v.goal) / 1000.0, v.speed_mps * 3.6, v.deployed ? " dep" : "",
                            v.absent ? " absent" : "", v.away ? " away" : v.broken ? " broken" : "");
            }
        }
        if (const ScenarioRunner* osa = session_->Osa()) {
            if (const FuelModel* f = osa->Fuel()) std::printf("  fuel %.0f l", f->LevelL());
        }
        std::printf("\n");
    }

    std::string data_, seat_spec_;
    bool npc_ = false;
    campaign::CampaignSave saved_;   // a continue's: the session's def points into its battery
    campaign::CampaignSave header_;
    std::unique_ptr<campaign::MissionSession> session_;
    ScenarioRunner* runner_ = nullptr;
    std::unique_ptr<campaign::Director> director_;
    Player player_;
    double offset_s_ = 0.0;
    int seams_ = 0;
    bool resave_failed_ = false;
    double relief_h_ = -1.0;
    double log_from_s_ = 1e30, log_to_s_ = -1.0;  // --log: the session hours whose log lines are printed
    bool relief_given_ = false;
    std::size_t seen_orders_ = 0, log_seen_post_ = 0, log_seen_osa_ = 0, task_seen_ = 0;
    Battery::Mode mode_ = Battery::Mode::Waiting;
    std::vector<OrderSeen> orders_;
    std::map<std::string, LauncherWatch> launchers_;
    std::vector<TaskSeen> tasks_;
    std::vector<std::string> fuel_lines_, missed_;
    double asked_s_ = -1.0, cut_from_s_ = -1.0, stood_from_s_ = -1.0, dry_s_ = -1.0;
    bool unserved_told_ = false;
    std::vector<std::string> tzm_lines_;
    std::vector<std::string> atz_lines_;  // the fuel truck's runs to the depots (roadmap 17.4)
    double tzm_out_s_ = -1.0, tzm_siding_s_ = -1.0;
    static constexpr double kTzmOutS = 12.0 * 3600.0;  // to the technical battery, the longest way round seen (7 h) and more
    static constexpr double kTzmLoadS = 5400.0;        // back no slower than out, after the crane's half hour and an hour more
    static constexpr double kColumnOffS = 3600.0;  // a march ordered: the column off within the hour  // a run out and back on the district's roads, bridges down included
    std::vector<std::string> cuts_, unserved_;
    static constexpr double kServeS = 3600.0;  // a request answered within an hour of the battery's stop
    // The director woke the player for something at that moment (the power cut's own wake, or anything else then).
    bool director_woke_at(double t_s) const {
        for (const campaign::Wake& w : director_->Wakes()) {
            if (std::fabs(w.t_s - t_s) < 1.0) return true;  // both on the session's clock
        }
        return false;
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: playtest <data dir> new:<adversary>|<campaign.json> <seat> [hours=12] [--npc] [--resave] [--relief h] [--every s] [--log from_h to_h] [--quiet] [--review game.samlog]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // a long run written to a file is read while it runs
    const std::string data = argv[1], how = argv[2], seat = argv[3];
    double hours = 12.0, every_s = 600.0, relief_h = -1.0, log_from_h = -1.0, log_to_h = -1.0;
    std::string recording;
    bool npc = false, resave = false, quiet = false;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--npc") npc = true;
        else if (a == "--resave") resave = true;
        else if (a == "--quiet") quiet = true;
        else if (a == "--review" && i + 1 < argc) recording = argv[++i];
        else if (a == "--every" && i + 1 < argc) every_s = std::atof(argv[++i]);
        else if (a == "--relief" && i + 1 < argc) relief_h = std::atof(argv[++i]);
        else if (a == "--log" && i + 2 < argc) {
            log_from_h = std::atof(argv[++i]);
            log_to_h = std::atof(argv[++i]);
        }
        else hours = std::atof(a.c_str());
    }
    Playtest p;
    if (!recording.empty()) {
        if (std::filesystem::path(recording).extension() != ".samlog") return 2;
        p.review = std::make_shared<simcore::review::Recorder>(recording, "Headless session");
        if (!p.review->Good()) return 2;
    }
    std::string e;
    if (!p.Start(data, how, seat, npc, &e)) {
        std::fprintf(stderr, "the campaign did not start: %s\n", e.c_str());
        return 2;
    }
    p.SetRelief(relief_h);
    if (log_to_h > log_from_h) p.SetLogWindow(log_from_h, log_to_h);
    std::printf("playtest: %s as %s%s for %.1f h\n", how.c_str(), seat.c_str(), npc ? " (the NPC crew)" : "", hours);
    p.Run(hours, every_s, quiet, resave);
    if (p.review) { p.review->Close(); if (!p.review->Good()) return 2; }
    return p.Report();
}
