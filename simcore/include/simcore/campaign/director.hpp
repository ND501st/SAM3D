// simcore/campaign/director.hpp — the director: when a long session wakes the player (roadmap 15.4, first form;
// docs/campaign/05_THE_SYSTEMS.md §8).
//
// Duty passes fast: the game compresses time (docs/PLAYING.md) and the director tells it when to drop back to full
// speed. It wakes the player only on what reaches the player's person at their seat, never on the truth (first person:
// a raid nobody has seen coming wakes nobody until something of it reaches the seat):
//   - heard: a word heard at the seat on a net, a line or the intercom that is not the crew's own callout (an order, the
//     regiment's message, a designation or a report on the battery net);
//   - contact: a target new in the seat's picture (on its instruments, or told), or one it had dropped coming back;
//   - board: a new mark on the post's board, for a seat at the post (the board is in the cabin);
//   - power: the vehicle's own power cut at the fuel's reserve (the lights, the scopes and the sets go dark round the
//     seat). The owner's campaign, 11 Dec 2026: the senior operator waited on through the cut, two hours of a march with
//     his scopes dark, and nothing woke him;
//   - duty: a duty the seat owes that it did not owe a step before, for a seat a player holds: what its NPC would do now
//     (ScenarioRunner::NpcDoes, OwedDuties; an NPC acts only on what reaches its seat, and a battery commander's plan's
//     times are his own). The same campaign played headless at the post's seats: the battery commander waited through his
//     plan's march, the radio operator through «Свернуть!», the driver through «К бою!», and the post stood hours on them;
//   - drill: an order's drill handed to the seat a player holds (ScenarioRunner::Hand: the order spoken to him on the
//     intercom, a crew callout, so not a "heard" wake), each time a new one begins; and its next step come within his
//     reach while he waited (its equipment ready, its wait over): the post's driver slept three and a half hours on the
//     AB-1's start, which waits on the set placed, and the post was never on its own power.
// Each wake has its reason and what reached the seat. The quiet stretches between wakes are measured: the longest, and the
// share of the session spent in stretches long enough to compress.
// The director follows the player from seat to seat (FollowPlayer): the seat he holds now (ScenarioRunner::TakeSeat) is
// the one woken; what that seat already has in its picture when he sits down wakes nobody.
// The seat's own words wake nobody: a player spoke them awake, and headless runs would count its NPC's (the speaker's name
// on the net is the seat's, ScenarioRunner::SpeakerOf).
// Left: the player's own alarm and the scheduled activities (07 §5), a crew report by its kind (a fault, the TZM
// arriving), the session's own coarse quiet step.
#pragma once

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "simcore/crew_knowledge.hpp"
#include "simcore/pu12.hpp"
#include "simcore/scenario_runner.hpp"

namespace simcore {
namespace campaign {

struct Wake {
    double t_s = 0.0;
    std::string why;     // "heard", "contact", "board", "power", "duty", "drill"
    std::string detail;  // what reached the seat, as the seat has it
};

// The stretches between wakes over [0, end_s]: the longest, and the share of the whole in stretches of at least `min_s`.
struct QuietStretches {
    double longest_s = 0.0;
    double share = 0.0;
};
inline QuietStretches MeasureQuiet(std::vector<double> wakes_s, double end_s, double min_s) {
    QuietStretches q;
    if (end_s <= 0.0) return q;
    std::sort(wakes_s.begin(), wakes_s.end());
    double from = 0.0, quiet = 0.0;
    wakes_s.push_back(end_s);
    for (double t : wakes_s) {
        const double to = std::min(std::max(t, from), end_s);
        const double gap = to - from;
        q.longest_s = std::max(q.longest_s, gap);
        if (gap >= min_s) quiet += gap;
        from = to;
    }
    q.share = quiet / end_s;
    return q;
}

class Director {
public:
    explicit Director(std::string seat) : seat_(std::move(seat)) {}
    const std::string& Seat() const { return seat_; }
    // Follow the player by this name (a seat's holder, ScenarioRunner::TakeSeat) to whichever seat he takes; out of every
    // seat he stays woken at the last. "": the seat the director was made for, always.
    void FollowPlayer(std::string player) { player_ = std::move(player); }
    int SeatChanges() const { return seat_changes_; }

    // After every step of the runner: this step's wakes (none: the player may sleep on).
    std::vector<Wake> Step(const ScenarioRunner& r) {
        std::vector<Wake> now;
        Follow(r);
        // The runner keeps only its last messages: those logged and dropped between two steps are lost to the director too.
        const std::vector<ScenarioRunner::RadioMessage>& radio = r.RadioLog();
        const std::size_t first = r.RadioTotal() - radio.size();
        const std::string own = r.SpeakerOf(seat_);
        for (radio_seen_ = std::max(radio_seen_, first); radio_seen_ < r.RadioTotal(); ++radio_seen_) {
            const ScenarioRunner::RadioMessage& m = radio[radio_seen_ - first];
            if (m.callout || !m.HeardAt(seat_) || m.from == own) continue;
            now.push_back({m.time_s, "heard", m.net + ": " + m.from + ": " + m.text});
        }
        if (const CrewPicture* p = r.PictureOf(seat_)) {
            for (const KnownTarget& k : p->All()) {
                if (!known_.insert(k.target).second) continue;
                char d[96];
                if (k.number > 0) {
                    std::snprintf(d, sizeof(d), "target %04d (%s)", k.number, k.source.c_str());
                } else {
                    std::snprintf(d, sizeof(d), "a target (%s)", k.source.c_str());
                }
                now.push_back({r.Time(), "contact", d});
            }
            for (auto it = known_.begin(); it != known_.end();) {  // dropped (destroyed, lost): may come back
                it = p->Find(*it) == nullptr ? known_.erase(it) : std::next(it);
            }
        }
        for (const BoardMark& m : r.PostBoard()) {
            if (m.number <= 0 || !marks_.insert(m.number).second) continue;
            char d[64];
            std::snprintf(d, sizeof(d), "mark %04d on the board", m.number);
            now.push_back({r.Time(), "board", d});
        }
        // The vehicle's power cut at the fuel's reserve: what the seat sees go dark (once, until it comes back).
        const bool cut = r.Fuel() != nullptr && r.Fuel()->PowerCut();
        if (cut && !power_cut_) now.push_back({r.Time(), "power", "the vehicle's power cut: the lights, the scopes and the sets dark"});
        power_cut_ = cut;
        std::set<std::string> owed;
        for (const SeatDuty& d : r.OwedDuties(seat_)) {
            const std::string key = d.Key();
            owed.insert(key);
            if (owed_.count(key) == 0) now.push_back({r.Time(), "duty", d.rule.empty() ? d.id : d.rule});  // the status line shows it
        }
        owed_.swap(owed);
        // An order's drill handed to the seat: a new drill, or the same one begun again.
        if (const ProcedureTracker* t = r.SeatTracker(seat_)) {
            const Procedure& p = t->GetProcedure();
            const bool open = !p.id.empty() && !t->IsComplete();
            const bool begun = open && (p.id != drill_ || !drill_open_ || t->NextIndex() < drill_next_);
            if (begun) now.push_back({r.Time(), "drill", p.name.empty() ? p.id : p.name});
            bool ready = false;
            if (open) {
                const ProcedureStep& st = p.steps[t->NextIndex()];
                ready = t->ElapsedSinceStep() + 1e-9 >= st.min_wait_s && r.Console().equipment.AllHold(st.wait_for, r.Console().panel);
                if (ready && !begun && !drill_ready_ && t->NextIndex() == drill_next_) {
                    now.push_back({r.Time(), "drill", (p.name.empty() ? p.id : p.name) + ": the next step ready"});
                }
            }
            drill_ = p.id;
            drill_open_ = open;
            drill_next_ = t->NextIndex();
            drill_ready_ = ready;
        }
        wakes_.insert(wakes_.end(), now.begin(), now.end());
        return now;
    }

    const std::vector<Wake>& Wakes() const { return wakes_; }
    int Count(const std::string& why = std::string()) const {
        int n = 0;
        for (const Wake& w : wakes_) n += why.empty() || w.why == why ? 1 : 0;
        return n;
    }
    QuietStretches Quiet(double end_s, double min_s) const {
        std::vector<double> t;
        for (const Wake& w : wakes_) t.push_back(w.t_s);
        return MeasureQuiet(t, end_s, min_s);
    }
    // For the debrief: how often the player was woken and how much of the session was quiet.
    std::string Text(double end_s, double min_s = kCompressS) const {
        const QuietStretches q = Quiet(end_s, min_s);
        char b[256];
        std::snprintf(b, sizeof(b),
                      "The director woke the %s %d times (%d heard, %d contacts, %d marks); the longest quiet stretch %.1f h; %.0f %% "
                      "of the session in quiet stretches of %.0f min or more\n",
                      seat_.c_str(), Count(), Count("heard"), Count("contact"), Count("board"), q.longest_s / 3600.0, 100.0 * q.share,
                      min_s / 60.0);
        return b;
    }
    static constexpr double kCompressS = 600.0;  // sam3d: a stretch worth compressing

private:
    void Follow(const ScenarioRunner& r) {
        if (player_.empty() || r.SeatHolder(seat_) == player_) return;
        for (const ConsoleStation& st : r.Console().stations) {
            if (st.id == seat_ || r.SeatHolder(st.id) != player_) continue;
            seat_ = st.id;
            ++seat_changes_;
            // He sat down to what the seat already had: only what reaches it from now wakes him.
            known_.clear();
            if (const CrewPicture* p = r.PictureOf(seat_)) {
                for (const KnownTarget& k : p->All()) known_.insert(k.target);
            }
            owed_.clear();
            for (const SeatDuty& d : r.OwedDuties(seat_)) owed_.insert(d.Key());
            const ProcedureTracker* t = r.SeatTracker(seat_);
            drill_ = t != nullptr ? t->GetProcedure().id : std::string();
            drill_open_ = t != nullptr && !drill_.empty() && !t->IsComplete();
            drill_next_ = t != nullptr ? t->NextIndex() : 0;
            drill_ready_ = true;  // what the seat had ready already wakes nobody
            return;
        }
    }

    std::string seat_;
    std::string player_;
    int seat_changes_ = 0;
    std::size_t radio_seen_ = 0;  // of RadioTotal()
    std::set<std::string> known_;  // the targets in the seat's picture
    std::set<int> marks_;          // the board's numbers seen
    bool power_cut_ = false;       // the vehicle's power cut at the last step
    std::set<std::string> owed_;   // the duties the seat owed at the last step (SeatDuty::Key)
    std::string drill_;            // the seat's drill at the last step, open or not, and its next step
    bool drill_open_ = false;
    std::size_t drill_next_ = 0;
    bool drill_ready_ = false;     // its next step within reach at the last step
    std::vector<Wake> wakes_;
};

}  // namespace campaign
}  // namespace simcore
