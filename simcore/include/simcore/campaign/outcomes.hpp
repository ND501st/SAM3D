// simcore/campaign/outcomes.hpp — the player's two outcomes, measured (roadmap 14.6, first form;
// docs/campaign/05_THE_SYSTEMS.md §12 and §14, decision B14).
//
// The player cannot change the war; they change two outcomes. Both are kept here as ledgers from the truth, for the
// mission's debrief and the campaign's reveal, never for anyone in play: the combat report from the records
// (report.hpp) stays apart and never sees them.
//   - Assets kept: the object each of the battery's tasks covered, the hours it stood covered and working, the hits on
//     it, and the releases prevented against it (flights whose release point was in the session and that released
//     nothing: shot down first, or broken away); and its rebuilds under cover (14.6, a task to cover a rebuild): the
//     hours it was covered while down, and each time it came back in use with the battery ready over it; and for
//     troops covered, each raid that came within the warning range of them and whether the warning reached them.
//   - Freedom of action denied: what each enemy package that came at the battery brought, spent and lost, with the
//     enemy's own reasons (its plan's rationale); and whether the battery's entry in the enemy's picture held the
//     enemy's suppression phase open (the believed share of working air defences with and without it, against the
//     phase's threshold); and (track F, F6.2, docs/fronts/06_BALANCE.md section 4) the enemy's air front in the battery's
//     sector: the hours its gates stood shut only for the battery's entry (with every other gate open, they would have
//     held without it), the air front's delay the battery bought, and the steps it made there meanwhile.
//   - What was added for the battery (roadmap 13.6, outcomes.replan): each package planned again without its entry, so the
//     SEAD, decoys, ARMs, aircraft and route it brought for the battery show as the difference.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/types.hpp"

namespace simcore {
namespace campaign {

// One object a task of the battery covered.
struct CoveredAsset {
    std::string place;            // the task's covered place (an anchor)
    std::string object;           // the theatre object it stands at ("" none: not in the air war)
    std::string name;
    double covered_h = 0.0;       // the battery ready for action on its task
    double working_h = 0.0;       // those hours weighted by the object's working share
    double function_start = 1.0;  // its working share when first covered
    double function_now = 1.0;
    int hits = 0;                 // the played packages' hits on it
    double damage = 0.0;          // the working share they removed
    int releases_prevented = 0;   // flights against it that released nothing
    bool down = false;            // below the working share it is in use at (OutcomeLedger::SetInUseAt)
    double down_covered_h = 0.0;  // covered while down: its rebuild under cover
    int rebuilds_covered = 0;     // back in use while covered
    int raids_near = 0;           // troops covered: raids that came within the warning range of them (the truth)
    int raids_warned = 0;         // those the warning («Воздух») reached them in
    double warned_after_s = 0.0;  // summed: from the first in reach to the warning (0 when it stood already)
};

// A march the battery covered (roadmap 14.6; 03_THE_BATTERY_MISSION.md: the column arrives on time, unhurt): when it was
// to be ready at the march's end, when it was, and the column's vehicles the enemy struck on the way.
struct ColumnCovered {
    std::string task;      // the task's id
    std::string to;        // the march's end, as its place is named
    double due_s = 0.0;    // the plan's ready-by (session seconds)
    double ready_s = -1.0; // ready at the end («к бою готова»; < 0: not yet)
    int struck = 0;        // the battery's vehicles struck from the order to the end
};

// One enemy package that came at the battery: what it brought, spent and lost, and why it came.
struct PackageLedger {
    int id = 0;
    std::string name;
    std::string kind;              // its mission kind
    std::string target;            // its target as the enemy labelled it
    std::string target_object;     // the real object behind it ("" a ghost)
    bool against_battery = false;  // planned against the battery itself
    int aircraft = 0;
    int missiles = 0;              // cruise missiles
    int sead = 0, jammers = 0, decoys = 0, escorts = 0;
    int arms_fired = 0;            // anti-radiation missiles it fired in the session
    int downed_by_battery = 0;     // its aircraft and missiles the battery shot down
    int downed_by_others = 0;      // by our other defences
    int downed_by_fighters = 0;    // by our fighters (roadmap B8; counted apart from downed_by_others)
    int our_fighters_lost = 0;     // our fighters its aircraft shot down
    int release_flights = 0;       // flights with their release point in the session
    int released = 0;              // ... that released
    int prevented_downed = 0;      // ... that released nothing, all shot down first
    int prevented_broke_away = 0;  // ... that released nothing and broke away
    int prevented_jettisoned = 0;  // ... that released nothing, their stores thrown off under fire (roadmap B4)
    std::vector<std::string> why;  // the enemy's own reasons
    // The ARMs it carried and its main flights' route, and the same package planned without the battery in the enemy's
    // picture (roadmap 14.6; AirCampaign::CompareWithoutBattery): known, planned at all, and its numbers then.
    int arms_carried = 0;
    double route_km = 0.0;
    bool without_known = false;
    bool without_planned = false;
    int without_aircraft = 0, without_suppression = 0, without_jammers = 0, without_escorts = 0, without_arms = 0;
    double without_route_km = 0.0;
    std::string profile, without_profile;
    // Its reconnaissance (roadmap 16.1): its recce aircraft, the objects photographed and brought home (the battery among
    // them or not), and its recce aircraft shot down with their photographs, by the battery and by our others.
    int recce = 0;
    int photographed = 0;
    bool battery_photographed = false;
    int recce_denied_by_battery = 0, recce_denied_by_others = 0;
    int Prevented() const { return prevented_downed + prevented_broke_away + prevented_jettisoned; }
};

// Whether the battery's entry in the enemy's picture holds the enemy's present phase open.
struct SuppressionCheck {
    double h = 0.0;               // the campaign's hour
    std::string phase;
    double threshold = -1.0;      // the believed share of working SAM radars below which it moves on (< 0: never on them)
    bool known = false;           // the battery is in the enemy's picture at all
    double with_battery = 1.0;
    double without_battery = 1.0;
    bool HoldsOpen() const { return threshold >= 0.0 && with_battery >= threshold && without_battery < threshold; }
};

// The enemy's air front in the battery's sector at a moment (F6.2), on the last planning cycle's measure (what its air
// staff decided on, air_front.hpp): the believed radar SAM cover over the sector's next band and our mobile air defence
// there believed destroyed, with the battery's entry and without it (its believed working share taken off the sums, the
// band's baseline kept: a unit gone lowers the cover as a destroyed one does), against the gates as the chief's traits move
// them; and whether the rest of the gates were open (the band contested, something worth flying for, losses under the
// line, room for a step, the politics and a surge's rest).
struct AirFrontCheck {
    double h = 0.0;
    int sector = -1;            // the battery's sector of the line of contact (-1: no air front, air_front.mode 0)
    std::string sector_id;
    double depth_m = 0.0;       // the sector's air front beyond the line of contact
    int advances = 0;           // its steps forward and back so far
    int pullbacks = 0;
    bool known = false;         // the battery's entry in the picture, its ring reaching the next band
    double cover_with = 0.0, cover_without = 0.0;
    double mobile_with = 1.0, mobile_without = 1.0;
    double gate_cover = 0.0, gate_mobile = 1.0;
    bool contested = false;
    bool others_open = false;   // every gate but the cover and the mobile air defence open
    static bool Gates(double cover, double mobile, double gate_cover, double gate_mobile) {
        return cover <= gate_cover + 1e-9 && mobile >= gate_mobile - 1e-9;
    }
    bool OpenWith() const { return contested && others_open && Gates(cover_with, mobile_with, gate_cover, gate_mobile); }
    bool OpenWithout() const { return contested && others_open && Gates(cover_without, mobile_without, gate_cover, gate_mobile); }
    // The battery's entry is what keeps the sector's air front where it is.
    bool HoldsBack() const { return sector >= 0 && !OpenWith() && OpenWithout(); }
};

// The battery's own theatre object ("" none).
inline std::string OwnObject(const airwar::AirCampaign& c) {
    const int i = c.PlayerIndex();
    return i >= 0 && static_cast<std::size_t>(i) < c.Data().theatre.objects.size() ? c.Data().theatre.objects[static_cast<std::size_t>(i)].id
                                                                                     : std::string();
}

// Roadmap 18.4: the regiment's word on the object a battery covers, as its keepers report it up. Its working share in
// four bands (3 undamaged, 2 damaged and in use, 1 badly damaged, 0 out of use: at or below 0.3, where an object no longer
// stands, as raid_scenario.hpp's); said when the band changes, and after a raid on it whatever it did. sam3d words and bands.
inline int CoveredBand(double function) { return function >= 0.95 ? 3 : function >= 0.6 ? 2 : function > 0.3 ? 1 : 0; }
inline std::string CoveredWords(const std::string& name, int band, int was, bool raid) {
    if (band == was && !raid) return std::string();
    std::string n = name;
    if (n.compare(0, 4, "The ") == 0) n[0] = 't';
    if (n.compare(0, 4, "the ") != 0) n = "the " + n;
    const char* w = nullptr;
    if (band == was) {
        w = band == 3 ? "attacked, no damage" : band == 0 ? "attacked again, still out of use" : "attacked, no new damage";
    } else if (band < was) {
        w = band == 2 ? (raid ? "hit in the raid, damaged, still in use" : "damaged, still in use")
          : band == 1 ? (raid ? "hit hard in the raid, barely in use" : "badly damaged, barely in use")
                      : (raid ? "destroyed in the raid, out of use" : "out of use");
    } else {
        w = band == 3 ? "repaired" : "partly repaired, in use again";
    }
    return "Regiment to the battery: " + n + ": " + w + ".";
}

// A theatre object's working share now (1 if the theatre has no such object).
inline double ObjectFunction(const airwar::AirCampaign& c, const std::string& object) {
    for (const airwar::ObjectState& s : c.Truth()) {
        if (s.id == object) return s.function;
    }
    return 1.0;
}

// Sector s's measure `cov` (SectorCoverBook::Measure) as it would be without the believed entry `e`: its believed
// working share off the radar SAM and the mobile air defence sums where its ring reaches the band, the baselines kept (a
// unit gone counts as one destroyed). Returns whether it reached the band; `cover` and `mobile_destroyed` are left as
// they are when it does not.
inline bool CoverWithout(const airwar::LineOfContact& line, std::size_t s, const airwar::SectorCover& cov, const airwar::IntelEntry& e, double& cover,
                         double& mobile_destroyed) {
    const bool sam = e.IsSamRadar(), mobile = airwar::IsMobileAirDefence(e);
    if (!sam && !mobile) return false;
    const airwar::FrontPlace pl = line.Place(e.pos);
    const double depth = pl.side * pl.distance_m - line.Offset(pl.along_m);
    if (!airwar::RingReachesBand(line, s, pl.along_m, depth, e.threat_radius_m, cov.near_m, cov.far_m)) return false;
    const double working = e.BelievedThere() * airwar::Clamp01(e.function);
    if (sam && cov.sam_baseline > 0.0) cover = airwar::Clamp01((cov.sam_working - working) / cov.sam_baseline);
    if (mobile && cov.mobile_baseline > 0.0) mobile_destroyed = airwar::Clamp01(1.0 - (cov.mobile_working - working) / cov.mobile_baseline);
    return true;
}

// The enemy's air front in the sector where the battery stands now (none without an air front).
inline AirFrontCheck CheckAirFront(const airwar::AirCampaign& c, double h) {
    using namespace airwar;
    AirFrontCheck a;
    a.h = h;
    const int player = c.PlayerIndex();
    const LineOfContact& line = c.FrontLine();
    const AirFrontDef& def = c.Data().faction.air_front;
    if (player < 0 || line.Empty() || !def.present || c.AirFront().sectors.size() != line.SectorCount() ||
        c.SectorCovers().size() != line.SectorCount()) {
        return a;
    }
    const int si = line.SectorOf(c.Truth()[static_cast<std::size_t>(player)].pos);
    if (si < 0 || static_cast<std::size_t>(si) >= line.SectorCount()) return a;
    const std::size_t s = static_cast<std::size_t>(si);
    const SectorFront& f = c.AirFront().sectors[s];
    const SectorCover& cov = c.SectorCovers()[s];
    a.sector = si;
    a.sector_id = line.Sector(s).id;
    a.depth_m = f.depth_m;
    a.advances = f.advances;
    a.pullbacks = f.pullbacks;
    a.contested = f.contested;
    a.cover_with = a.cover_without = cov.cover;
    a.mobile_with = a.mobile_without = cov.mobile_destroyed;
    AirFrontRules rules;
    AirFrontInputs in;
    AirFrontChief who;
    c.AirFrontDecisionInputs(rules, in, who);
    const AirFrontGates g = GatesOf(def, rules, who);
    a.gate_cover = g.cover;
    a.gate_mobile = g.mobile;
    // The battery's believed entry over the band, taken off the measure's sums.
    if (const IntelEntry* e = c.Intel().Find(OwnObject(c))) a.known = CoverWithout(line, s, cov, *e, a.cover_without, a.mobile_without);
    // The rest of the gates, as DecideAirFront reads them.
    const int day = SectorLossWindow::DayOf(h);
    const SectorLossWindow& losses = c.SectorLosses();
    const bool over = losses.Sorties(si, day, def.loss_days) >= rules.min_sorties && losses.Rate(si, day, def.loss_days) > g.loss_line;
    const bool override_losses = h < f.crisis_until_h && def.crisis == AirFrontCrisis::Advance;
    const bool may_move = def.kind != AirFrontKind::Border || in.event_fired;
    const double cap = AirFrontCap(def, line, s, in.politics_max_depth_m, may_move);
    const double reward = s < c.AirFrontRewards().size() ? c.AirFrontRewards()[s] : 0.0;
    a.others_open = may_move && reward >= g.min_reward && (!over || override_losses) && f.depth_m + rules.step_m <= cap + 1e-6 &&
                    (def.kind != AirFrontKind::Surge || h >= f.rest_until_h);
    return a;
}

inline SuppressionCheck CheckSuppression(const airwar::AirCampaign& c, double h) {
    SuppressionCheck s;
    s.h = h;
    const std::vector<airwar::PhaseDef>& phases = c.Data().faction.doctrine.phases;
    if (c.Phase() >= 0 && static_cast<std::size_t>(c.Phase()) < phases.size()) {
        const airwar::PhaseDef& ph = phases[static_cast<std::size_t>(c.Phase())];
        s.phase = ph.name;
        // The last phase has nowhere to move on to.
        if (static_cast<std::size_t>(c.Phase()) + 1 < phases.size()) s.threshold = ph.until_iads;
    }
    const std::string own = OwnObject(c);
    s.known = !own.empty() && c.Intel().Find(own) != nullptr;
    s.with_battery = c.Intel().BelievedIadsShare();
    s.without_battery = c.Intel().BelievedIadsShare(own);
    return s;
}

// One played package's ledger: the package as planned, its outcome, the flights whose release point was in the
// session (indices into its flights), and the battery's own object.
inline PackageLedger LedgerOf(const airwar::Package& p, const airwar::PackageOutcome& o, const std::vector<int>& release_flights,
                              const std::string& own_object) {
    using airwar::FlightRole;
    PackageLedger l;
    l.id = p.id;
    l.name = p.name;
    l.kind = airwar::MissionKindName(p.kind);
    l.target = p.target_label;
    l.target_object = p.target_object;
    l.against_battery = !own_object.empty() && p.target_object == own_object;
    l.aircraft = p.Aircraft();
    l.missiles = p.Missiles();
    l.sead = p.Count(FlightRole::Sead) + p.Count(FlightRole::Hunter);
    l.jammers = p.Count(FlightRole::Jammer);
    l.decoys = p.Count(FlightRole::Decoy);
    l.escorts = p.Count(FlightRole::Escort) + p.Count(FlightRole::Sweep) + p.Count(FlightRole::Cap);
    l.arms_fired = o.arms_fired;
    for (const airwar::LossRecord& loss : o.losses) (loss.fighter ? l.downed_by_fighters : loss.by == own_object ? l.downed_by_battery : l.downed_by_others) += 1;
    l.our_fighters_lost = static_cast<int>(o.our_fighters_lost.size());
    for (const std::string& by : o.missiles_downed) (by == own_object ? l.downed_by_battery : l.downed_by_others) += 1;
    const auto has = [](const std::vector<int>& v, int f) { return std::find(v.begin(), v.end(), f) != v.end(); };
    for (int f : release_flights) {
        ++l.release_flights;
        if (has(o.released_flights, f)) {
            ++l.released;
        } else if (has(o.jettisoned_flights, f)) {
            ++l.prevented_jettisoned;  // its stores thrown off short of the release point (it may have turned for home too)
        } else if (has(o.aborted_flights, f)) {
            ++l.prevented_broke_away;
        } else {
            ++l.prevented_downed;  // the bridge's "broke away" needs some of it alive: none released, none left
        }
    }
    l.why = p.rationale;
    l.arms_carried = p.ArmsCarried();
    l.route_km = p.MainRouteKm();
    l.profile = airwar::ProfileName(p.profile);
    const airwar::Package::WithoutBattery& w = p.without_battery;
    l.without_known = w.known;
    l.without_planned = w.planned;
    l.without_aircraft = w.aircraft;
    l.without_suppression = w.suppression;
    l.without_jammers = w.jammers;
    l.without_escorts = w.escorts;
    l.without_arms = w.arms;
    l.without_route_km = w.route_km;
    l.without_profile = w.planned ? airwar::ProfileName(w.profile) : "";
    l.recce = p.Count(FlightRole::Recce);
    l.photographed = static_cast<int>(o.recce_seen.size());
    l.battery_photographed = !own_object.empty() && std::find(o.recce_seen.begin(), o.recce_seen.end(), own_object) != o.recce_seen.end();
    for (const std::string& by : o.photos_lost_by) (by == own_object ? l.recce_denied_by_battery : l.recce_denied_by_others) += 1;
    return l;
}

// What the battery's believed threat cost the enemy in its plans (roadmap 13.6, from AirCampaign::CostOfBattery): the
// debrief's lines, from the truth. Empty with no cycle planned again.
inline std::string BatteryCostText(const airwar::BatteryCost& c) {
    if (c.cycles == 0) return std::string();
    const auto n = [](int x) { return std::to_string(x); };
    const auto signed_n = [](int x) { return (x > 0 ? "+" : "") + std::to_string(x); };
    char km[48];
    std::snprintf(km, sizeof(km), "%+.0f km", c.route_km);
    std::string out = "    What the battery cost the enemy's plans (each of " + n(c.cycles) + " planning cycles planned again without it in the picture):\n";
    out += "      " + n(c.packages) + " packages near the battery; " + n(c.only_for_it) + " of them (" + n(c.only_aircraft) +
           " aircraft) planned only for it; " + n(c.denied) + " that would have come near it not planned (" + n(c.denied_aircraft) +
           " aircraft); " + n(c.routed_clear) + " routed clear of it\n";
    out += "      in the packages planned either way: " + signed_n(c.aircraft) + " aircraft, " + signed_n(c.suppression) + " suppressing, " +
           signed_n(c.jammers) + " jamming, " + signed_n(c.decoys) + " decoys, " + signed_n(c.escorts) + " escorting, " + signed_n(c.arms) +
           " ARMs carried, " + km + " on the main flights' routes, " + n(c.profile_changed) + " flown at another height\n";
    for (const std::string& line : c.notes) out += "        " + line + "\n";
    return out;
}

class OutcomeLedger {
public:
    // A task's covered object (once per place): its working share when first covered.
    void Cover(const std::string& place, const std::string& object, const std::string& name, double function_now) {
        if (Find(place) != nullptr) return;
        CoveredAsset a;
        a.place = place;
        a.object = object;
        a.name = name.empty() ? place : name;
        a.function_start = a.function_now = function_now;
        a.down = !a.object.empty() && function_now < in_use_at_;
        assets_.push_back(a);
    }
    // A raid that came within the warning range of the troops covered at `place` (14.6), over: warned or not, and the
    // seconds from the first in reach to the warning.
    void TroopsRaid(const std::string& place, bool warned, double after_s) {
        CoveredAsset* a = Mutable(place);
        if (a == nullptr) return;
        ++a->raids_near;
        if (!warned) return;
        ++a->raids_warned;
        a->warned_after_s += std::max(0.0, after_s);
    }
    // A covered march (once per task): its end and its ready-by.
    void Column(const std::string& task, const std::string& to, double due_s) {
        for (const ColumnCovered& c : columns_) {
            if (c.task == task) return;
        }
        ColumnCovered c;
        c.task = task;
        c.to = to;
        c.due_s = due_s;
        columns_.push_back(c);
    }
    // The column's vehicles struck so far on the march (kept until it is ready at the end), then ready there.
    void ColumnStruck(const std::string& task, int struck) {
        if (ColumnCovered* c = MutableColumn(task)) {
            if (c->ready_s < 0.0) c->struck = std::max(c->struck, struck);
        }
    }
    void ColumnReady(const std::string& task, double ready_s) {
        if (ColumnCovered* c = MutableColumn(task)) {
            if (c->ready_s < 0.0) c->ready_s = ready_s;
        }
    }
    const std::vector<ColumnCovered>& Columns() const { return columns_; }
    // The working share an object is in use at (a bridge's logistics.bridge_open; 0.5 by default).
    void SetInUseAt(double share) { in_use_at_ = share; }
    // `dt_s` with the battery ready for action on its task covering `place`; the object's working share now. Back in use
    // now, it was rebuilt under cover.
    void Covered(const std::string& place, double dt_s, double function_now) {
        CoveredAsset* a = Mutable(place);
        if (a == nullptr) return;
        a->covered_h += dt_s / 3600.0;
        a->working_h += dt_s / 3600.0 * std::max(0.0, std::min(1.0, function_now));
        a->function_now = function_now;
        if (a->object.empty()) return;
        const bool down = function_now < in_use_at_;
        if (down) a->down_covered_h += dt_s / 3600.0;
        if (a->down && !down) ++a->rebuilds_covered;
        a->down = down;
    }
    // The object's working share now, covered or not (the raids resolved off the scene count too; one back in use
    // uncovered is no rebuild under cover).
    void Seen(const std::string& place, double function_now) {
        CoveredAsset* a = Mutable(place);
        if (a == nullptr) return;
        a->function_now = function_now;
        if (!a->object.empty()) a->down = function_now < in_use_at_;
    }
    // A package back from the session: its ledger, and its hits and prevented releases on the covered objects.
    void Played(const airwar::Package& p, const airwar::PackageOutcome& o, const std::vector<int>& release_flights,
                const std::string& own_object) {
        const PackageLedger l = LedgerOf(p, o, release_flights, own_object);
        for (CoveredAsset& a : assets_) {
            if (a.object.empty()) continue;
            for (const auto& d : o.damage) {
                if (d.first != a.object) continue;
                ++a.hits;
                a.damage += d.second;
            }
            if (p.target_object == a.object) a.releases_prevented += l.Prevented();
        }
        packages_.push_back(l);
    }
    void Check(const SuppressionCheck& s) { checks_.push_back(s); }
    // The air front in the battery's sector at a moment, standing for the next `dt_h` hours (F6.2): the hours its gates
    // were shut only for the battery's entry add to the delay; the steps made since the first check are counted.
    void AirFront(const AirFrontCheck& a, double dt_h) {
        if (a.sector < 0) return;
        if (air_front_checks_ == 0) {
            air_front_first_ = a;
        } else if (a.sector != air_front_last_.sector) {
            // The battery moved to another sector: the steps count from where that sector's front stood.
            steps_before_ += air_front_last_.advances - air_front_first_.advances;
            back_before_ += air_front_last_.pullbacks - air_front_first_.pullbacks;
            air_front_first_ = a;
        }
        air_front_last_ = a;
        ++air_front_checks_;
        air_front_h_ += dt_h;
        if (a.HoldsBack()) air_front_held_h_ += dt_h;
    }
    // The hours the battery's entry held the enemy's air front in its sector (the gates open without it).
    double AirFrontHeldH() const { return air_front_held_h_; }
    // The hours the air front was watched (checks with a sector).
    double AirFrontWatchedH() const { return air_front_h_; }
    // Its steps forward and back in the battery's sectors since the first check.
    int AirFrontSteps() const { return air_front_checks_ > 0 ? steps_before_ + air_front_last_.advances - air_front_first_.advances : 0; }
    int AirFrontPullbacks() const { return air_front_checks_ > 0 ? back_before_ + air_front_last_.pullbacks - air_front_first_.pullbacks : 0; }
    const AirFrontCheck* LastAirFront() const { return air_front_checks_ > 0 ? &air_front_last_ : nullptr; }

    const std::vector<CoveredAsset>& Assets() const { return assets_; }
    const std::vector<PackageLedger>& Packages() const { return packages_; }
    const std::vector<SuppressionCheck>& Checks() const { return checks_; }
    const CoveredAsset* Find(const std::string& place) const {
        for (const CoveredAsset& a : assets_) {
            if (a.place == place) return &a;
        }
        return nullptr;
    }

    // The debrief's section. `end`: the phase check at the debrief's moment (none: the last kept).
    std::string Text(const SuppressionCheck* end = nullptr, const airwar::BatteryCost* cost = nullptr) const {
        std::string out = "The battery's two outcomes (from the truth, for the debrief; nobody in the battery knows them):\n";
        out += "  Assets kept:\n";
        if (assets_.empty() && columns_.empty()) out += "    no object covered\n";
        for (const ColumnCovered& c : columns_) {
            out += "    the march to " + c.to + " (" + c.task + "): ";
            if (c.ready_s < 0.0) {
                out += "not yet ready at its end";
            } else {
                const long long late_min = std::llround((c.ready_s - c.due_s) / 60.0);
                out += late_min <= 0 ? "ready on time (" + std::to_string(-late_min) + " min before the ready-by)"
                                     : "ready " + std::to_string(late_min) + " min after the ready-by";
            }
            out += "; " + std::to_string(c.struck) + " of the column's vehicles struck on the way\n";
        }
        for (const CoveredAsset& a : assets_) {
            out += "    " + a.name + " (" + a.place + "): covered " + Hours(a.covered_h) + ", " +
                   (a.covered_h > 0.0 ? Pct(a.working_h / a.covered_h) + " of it working" : std::string("never ready over it")) +
                   "; working " + Pct(a.function_start) + " when first covered, " + Pct(a.function_now) + " now";
            out += "; " + std::to_string(a.hits) + (a.hits == 1 ? " hit" : " hits") + " on it in the battery's fights";
            if (a.hits > 0) out += " (" + Pct(a.damage) + " of its working taken)";
            out += "; " + std::to_string(a.releases_prevented) + " flight" + (a.releases_prevented == 1 ? "" : "s") +
                   " against it released nothing";
            if (a.down_covered_h > 0.0 || a.rebuilds_covered > 0) {
                out += "; covered " + Hours(a.down_covered_h) + " while down, " + std::to_string(a.rebuilds_covered) +
                       (a.rebuilds_covered == 1 ? " rebuild" : " rebuilds") + " finished under cover";
            }
            if (a.raids_near > 0) {
                char after[400] = "";  // room for any double (GCC's -Wformat-truncation)
                if (a.raids_warned > 0) std::snprintf(after, sizeof(after), ", %.0f s on average after the first came within reach", a.warned_after_s / a.raids_warned);
                out += "; " + std::to_string(a.raids_near) + (a.raids_near == 1 ? " raid" : " raids") + " within reach of the troops, " +
                       std::to_string(a.raids_warned) + " warned" + after;
            }
            out += "\n";
        }
        out += "  Freedom of action denied:\n";
        if (packages_.empty()) out += "    no package came at the battery\n";
        for (const PackageLedger& l : packages_) {
            out += "    package " + std::to_string(l.id) + " '" + l.name + "', " + l.kind + " on " + l.target +
                   (l.against_battery ? " (the battery itself)" : "") + ": " + std::to_string(l.aircraft) + " aircraft";
            if (l.missiles > 0) out += " and " + std::to_string(l.missiles) + " cruise missiles";
            std::string brought;
            const auto add = [&brought](int n, const char* what) {
                if (n > 0) brought += (brought.empty() ? "" : ", ") + std::to_string(n) + " " + what;
            };
            add(l.sead, "suppressing");
            add(l.jammers, "jamming");
            add(l.decoys, "decoys");
            add(l.escorts, "escorting");
            if (!brought.empty()) out += " (" + brought + ")";
            out += "; " + std::to_string(l.arms_fired) + " anti-radiation missiles fired; " + std::to_string(l.downed_by_battery) +
                   " shot down by the battery, " + std::to_string(l.downed_by_others) + " by our others";
            if (l.downed_by_fighters > 0 || l.our_fighters_lost > 0) {
                out += ", " + std::to_string(l.downed_by_fighters) + " by our fighters (" + std::to_string(l.our_fighters_lost) + " of ours lost)";
            }
            if (l.release_flights > 0) {
                out += "; of " + std::to_string(l.release_flights) + " flights to release here " + std::to_string(l.released) + " released, " +
                       std::to_string(l.prevented_downed) + " shot down first, " + std::to_string(l.prevented_broke_away) + " broke away";
                if (l.prevented_jettisoned > 0) out += ", " + std::to_string(l.prevented_jettisoned) + " threw their stores off";
            }
            if (l.recce > 0 || l.photographed > 0) {
                out += "; reconnaissance: " + std::to_string(l.photographed) + " object" + (l.photographed == 1 ? "" : "s") +
                       " photographed and brought home" + (l.battery_photographed ? " (the battery among them)" : " (not the battery)");
                const int denied = l.recce_denied_by_battery + l.recce_denied_by_others;
                if (denied > 0) {
                    out += ", " + std::to_string(denied) + " recce aircraft shot down with their photographs (" + std::to_string(l.recce_denied_by_battery) +
                           " by the battery)";
                }
            }
            out += "\n";
            if (l.without_known) {
                if (!l.without_planned) {
                    out += "      without the battery in the enemy's picture: not planned\n";
                } else {
                    char km[48];
                    std::snprintf(km, sizeof(km), "%.0f km", l.without_route_km);
                    out += "      without the battery in the enemy's picture: " + std::to_string(l.without_aircraft) + " aircraft, " +
                           std::to_string(l.without_suppression) + " suppressing, " + std::to_string(l.without_jammers) + " jamming, " +
                           std::to_string(l.without_escorts) + " escorting, " + std::to_string(l.without_arms) + " ARMs carried (" +
                           std::to_string(l.arms_carried) + " with it), " + l.without_profile + ", " + km + " route\n";
                }
            }
            for (const std::string& w : l.why) out += "      its reason: " + w + "\n";
        }
        const SuppressionCheck* last = end != nullptr ? end : checks_.empty() ? nullptr : &checks_.back();
        if (last != nullptr) {
            out += "    The enemy's phase '" + last->phase + "'";
            if (last->threshold < 0.0) {
                out += " does not end on the air defences";
            } else {
                out += " (it moves on below " + Pct(last->threshold) + " of the SAM radars believed working): " + Pct(last->with_battery) +
                       " believed with the battery, " + Pct(last->without_battery) + " without it" +
                       (!last->known ? "; the battery is not in its picture"
                                     : last->HoldsOpen() ? "; the battery holds it open" : "; the battery does not tip it");
            }
            out += "\n";
        }
        if (const AirFrontCheck* af = LastAirFront()) {
            out += "    The enemy's air front in the battery's sector '" + af->sector_id + "': " + Km(af->depth_m) +
                   " beyond the line of contact, " + std::to_string(AirFrontSteps()) + " step" + (AirFrontSteps() == 1 ? "" : "s") + " forward and " +
                   std::to_string(AirFrontPullbacks()) + " back while watched (" + Hours(air_front_h_) + "); held there by the battery's entry " +
                   Hours(air_front_held_h_) + " (its gates open without it)\n";
        }
        if (cost != nullptr) out += BatteryCostText(*cost);
        return out;
    }

private:
    CoveredAsset* Mutable(const std::string& place) {
        for (CoveredAsset& a : assets_) {
            if (a.place == place) return &a;
        }
        return nullptr;
    }
    ColumnCovered* MutableColumn(const std::string& task) {
        for (ColumnCovered& c : columns_) {
            if (c.task == task) return &c;
        }
        return nullptr;
    }
    static std::string Hours(double h) {
        char b[32];
        std::snprintf(b, sizeof(b), "%.1f h", h);
        return b;
    }
    static std::string Km(double m) {
        char b[64];
        std::snprintf(b, sizeof(b), "%.0f km", m / 1000.0);
        return b;
    }
    static std::string Pct(double x) {
        char b[16];
        std::snprintf(b, sizeof(b), "%.0f %%", 100.0 * x);
        return b;
    }

    std::vector<CoveredAsset> assets_;
    std::vector<ColumnCovered> columns_;
    double in_use_at_ = 0.5;  // sam3d, as logistics.bridge_open: the share an object is in use at
    std::vector<PackageLedger> packages_;
    std::vector<SuppressionCheck> checks_;
    AirFrontCheck air_front_first_, air_front_last_;
    int air_front_checks_ = 0;
    int steps_before_ = 0, back_before_ = 0;
    double air_front_h_ = 0.0, air_front_held_h_ = 0.0;
};

}  // namespace campaign
}  // namespace simcore
