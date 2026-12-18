#pragma once

// Rebuilding what was wrecked (roadmap 13.5, first form; docs/campaign/02_WHAT_WE_DEFEND.md §3): a wrecked structure is
// not mended where it lies by its own people. It waits for one of the division's few engineer teams, which takes its
// materials from a materials depot still standing and drives to the site, and then works for the object's repair_h; a
// raid that lands on the site while the team is there takes the team with it for a while. The units (batteries, radars,
// guns, troops, their posts) still come back as replacements (AirCampaign::Repair). Under rebuild.mode 1; the
// order the sites are taken in and every figure are game values (tuning rebuild.*).

#include <algorithm>
#include <cstddef>
#include <vector>

#include "simcore/air_war/data.hpp"
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/rear_services.hpp"

namespace simcore {
namespace airwar {

// What the engineers rebuild: the structures, not the units.
inline bool NeedsEngineers(ObjectKind k) {
    switch (k) {
        case ObjectKind::Bridge:
        case ObjectKind::RailJunction:
        case ObjectKind::PowerPlant:
        case ObjectKind::Substation:
        case ObjectKind::Dam:
        case ObjectKind::MaterialsDepot:
        case ObjectKind::Depot:
        case ObjectKind::Refinery:
        case ObjectKind::PipelineStation:
        case ObjectKind::Airfield:
        case ObjectKind::Port:
        case ObjectKind::Broadcast:
        case ObjectKind::Exchange:
        case ObjectKind::Factory: return true;
        default: return false;
    }
}

// The division's priorities, lowest first: the crossings, the railway, power, the materials themselves, supply and fuel,
// the airfields, then the rest.
inline int RebuildPriority(ObjectKind k) {
    switch (k) {
        case ObjectKind::Bridge: return 0;
        case ObjectKind::RailJunction: return 1;
        case ObjectKind::PowerPlant:
        case ObjectKind::Substation:
        case ObjectKind::Dam: return 2;
        case ObjectKind::MaterialsDepot: return 3;
        case ObjectKind::Depot:
        case ObjectKind::Refinery:
        case ObjectKind::PipelineStation: return 4;
        case ObjectKind::Airfield: return 5;
        default: return 6;
    }
}

struct RebuildTeam {
    int site = -1;        // the object it is on its way to or working on (-1 free)
    bool placed = false;  // it has worked somewhere: it sets out from there
    Vec3 at;              // where it is (or where it last worked)
    double start_h = 0.0;  // when its work starts, after the road
    double done_h = 0.0;
    double free_h = 0.0;  // hit at a site: none again until then
};

struct RebuildNews {
    enum class Kind { Sent, Opened, TeamLost };
    Kind kind = Kind::Sent;
    int object = -1;
    double hours = 0.0;  // Sent: till it opens
};

class RebuildWorks {
public:
    const std::vector<RebuildTeam>& Teams() const { return teams_; }
    void Reset() { teams_.clear(); }

    // The hour from `now_h`: work done opens its object (restored_function, a makeshift the field repair then
    // completes), and free teams are sent to the wrecked sites by priority, the longest wrecked first.
    void Step(double now_h, double dt, const std::vector<TheatreObject>& objects, std::vector<ObjectState>& truth,
              const TuningTable& tune, std::vector<RebuildNews>& news, RearServices* rear = nullptr) {
        const std::size_t n = static_cast<std::size_t>(std::max(0.0, tune.Get("rebuild.teams")));
        if (teams_.size() != n) teams_.resize(n);
        for (RebuildTeam& team : teams_) {
            if (team.site < 0) continue;
            ObjectState& st = truth[static_cast<std::size_t>(team.site)];
            if (st.overrun || st.function > 0.0) {  // the enemy's, or open again by another way
                team.site = -1;
                continue;
            }
            if (now_h + dt >= team.done_h) {
                st.function = tune.Get("repair.restored_function");
                news.push_back({RebuildNews::Kind::Opened, team.site, 0.0});
                team.site = -1;
            }
        }
        for (RebuildTeam& team : teams_) {
            if (team.site >= 0 || now_h < team.free_h) continue;
            const int best = NextSite(objects, truth);
            if (best < 0) return;
            const std::size_t b = static_cast<std::size_t>(best);
            const TheatreObject& o = objects[b];
            // Materials from the depot nearest to where the team is (or to the site, the first time out).
            const Vec3 from = team.placed ? team.at : truth[b].pos;
            int depot = -1;
            for (std::size_t i = 0; i < objects.size(); ++i) {
                if (i == b || objects[i].kind != ObjectKind::MaterialsDepot || truth[i].overrun) continue;
                if (truth[i].function < tune.Get("rebuild.materials_min")) continue;
                if (rear && (rear->Node(i).stock[Stores] < 10 || rear->Node(i).stock[DieselL] < 250)) continue;
                if (depot < 0 || Dist2d(truth[i].pos, from) < Dist2d(truth[static_cast<std::size_t>(depot)].pos, from))
                    depot = static_cast<int>(i);
            }
            double road_m = 0.0;
            double work_h = o.repair_h;
            if (depot >= 0) {
                const auto pickup = static_cast<std::size_t>(depot);
                if (rear) {
                    if (!rear->Issue(pickup, Stores, 10, truth)) continue;
                    rear->Issue(pickup, DieselL, 250, truth);
                }
                const Vec3 d = truth[pickup].pos;
                road_m = (team.placed ? Dist2d(from, d) : 0.0) + Dist2d(d, truth[b].pos);
            } else if (rear) {
                return;  // no unaccounted local materials in the inventory campaign
            } else {  // no materials left anywhere: what can be found on the spot
                road_m = team.placed ? Dist2d(from, truth[b].pos) : 0.0;
                work_h *= tune.Get("rebuild.no_materials_factor");
            }
            const double road_h = road_m * tune.Get("rebuild.detour") / std::max(0.1, tune.Get("rebuild.road_mps")) / 3600.0;
            team.site = best;
            team.placed = true;
            team.at = truth[b].pos;
            team.start_h = now_h + road_h;
            team.done_h = team.start_h + work_h;
            news.push_back({RebuildNews::Kind::Sent, best, team.done_h - now_h});
        }
    }

    // A raid's weapons landed on object `object` at `tot_h`: a team at work there is hit.
    void Struck(int object, double tot_h, double now_h, const TuningTable& tune, std::vector<RebuildNews>& news) {
        for (RebuildTeam& team : teams_) {
            if (team.site != object || tot_h < team.start_h) continue;
            team.site = -1;
            team.free_h = now_h + tune.Get("rebuild.team_lost_h");
            news.push_back({RebuildNews::Kind::TeamLost, object, 0.0});
        }
    }

private:
    // The wrecked structure next to be taken: by priority, then the longest wrecked; none a team is on.
    int NextSite(const std::vector<TheatreObject>& objects, const std::vector<ObjectState>& truth) const {
        int best = -1;
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const TheatreObject& o = objects[i];
            const ObjectState& st = truth[i];
            if (st.function > 0.0 || st.wrecked_h < 0.0 || st.overrun || !(o.repair_h > 0.0) || !NeedsEngineers(o.kind)) continue;
            bool taken = false;
            for (const RebuildTeam& t : teams_) taken = taken || t.site == static_cast<int>(i);
            if (taken) continue;
            if (best < 0) {
                best = static_cast<int>(i);
                continue;
            }
            const std::size_t b = static_cast<std::size_t>(best);
            const int pi = RebuildPriority(o.kind), pb = RebuildPriority(objects[b].kind);
            if (pi < pb || (pi == pb && st.wrecked_h < truth[b].wrecked_h)) best = static_cast<int>(i);
        }
        return best;
    }

    std::vector<RebuildTeam> teams_;
};

}  // namespace airwar
}  // namespace simcore
