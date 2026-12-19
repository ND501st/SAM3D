#pragma once

// Rebuilding what was wrecked (roadmap 13.5, first form; docs/campaign/02_WHAT_WE_DEFEND.md §3): a wrecked structure is
// not mended where it lies by its own people. It waits for one of the division's few engineer teams, which takes its
// materials from a materials depot still standing and drives to the site, and then works for the object's repair_h; a
// raid that lands on the site while the team is there takes the team with it for a while. The units (batteries, radars,
// guns, troops, their posts) still come back as replacements (AirCampaign::Repair). Under rebuild.mode 1; the
// order the sites are taken in and every figure are game values (tuning rebuild.*).

#include <algorithm>
#include "simcore/air_war/unit_moves.hpp"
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
    UnitMove haul;
    int cargo = 0;
    bool delivered = false;
    int materials = -1; // depot of the load in transit
    double assigned_condition = 0.;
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
    bool LoseHaul(std::size_t index, int site, double now_h, const TuningTable& tune, RearServices& rear) {
        if (index >= teams_.size()) return false;
        auto& team = teams_[index];
        if (team.site != site || team.delivered || team.cargo <= 0) return false;
        rear.UnloadWorks(team.cargo,true);
        team.cargo = 0;
        team.site = -1;
        team.placed = false;
        team.free_h = now_h + tune.Get("rebuild.team_lost_h");
        return true;
    }

    // The hour from `now_h`: work done opens its object (restored_function, a makeshift the field repair then
    // completes), and free teams are sent to the wrecked sites by priority, the longest wrecked first.
    void Step(double now_h, double dt, const std::vector<TheatreObject>& objects, std::vector<ObjectState>& truth,
              const TuningTable& tune, std::vector<RebuildNews>& news,
              bool runways = false, bool only_runways = false, RearServices* rear = nullptr,
              const std::function<bool(UnitMove&)>& road = {}) {
        const std::size_t n = static_cast<std::size_t>(std::max(0.0, tune.Get("rebuild.teams")));
        if (teams_.size() != n) teams_.resize(n);
        for (RebuildTeam& team : teams_) {
            if (team.site < 0) continue;
            ObjectState& st = truth[static_cast<std::size_t>(team.site)];
            const bool strip = runways && objects[static_cast<std::size_t>(team.site)].kind == ObjectKind::Airfield;
            if (st.overrun || (strip ? st.function != team.assigned_condition || team.materials < 0 : st.function > 0.0)) {  // the enemy's, or open again by another way
                if (team.cargo && rear) rear->UnloadWorks(team.cargo,true);
                team.cargo = 0;
                team.site = -1;
                continue;
            }
            if (!team.delivered && now_h + dt >= team.start_h) {
                if (team.cargo && rear) rear->UnloadWorks(team.cargo,false);
                team.delivered = true;
                team.cargo = 0;
            }
            if (team.delivered && now_h + dt >= team.done_h) {
                st.function = strip ? 1. : tune.Get("repair.restored_function");
                if (strip) st.wrecked_h = -1.;
                news.push_back({RebuildNews::Kind::Opened, team.site, 0.0});
                team.site = -1;
            }
        }
        // District theatres without specialist yards draw the same load from a general depot.
        const bool yards = std::any_of(objects.begin(),objects.end(),[](const auto& o){ return o.kind == ObjectKind::MaterialsDepot; });
        const auto source = yards ? ObjectKind::MaterialsDepot : ObjectKind::Depot;
        for (RebuildTeam& team : teams_) {
            if (team.site >= 0 || now_h < team.free_h) continue;
            bool supplied = false;
            if (runways) for (std::size_t i=0; i<objects.size(); ++i) {
                if (objects[i].kind == source && !truth[i].overrun &&
                    truth[i].function >= tune.Get("rebuild.materials_min")) supplied = true;
            }
            const int best = NextSite(objects, truth, runways, only_runways, supplied);
            if (best < 0) return;
            const std::size_t b = static_cast<std::size_t>(best);
            const TheatreObject& o = objects[b];
            // Materials from the depot nearest to where the team is (or to the site, the first time out).
            const Vec3 from = team.placed ? team.at : truth[b].pos;
            const bool runway_job = runways && o.kind == ObjectKind::Airfield;
            const int lots = runway_job ? std::max(1,static_cast<int>(std::ceil(10.*(1.-truth[b].function)))) : 10;
            int depot = -1;
            UnitMove route;
            for (std::size_t i = 0; i < objects.size(); ++i) {
                if (i == b || objects[i].kind != (runways && o.kind == ObjectKind::Airfield ? source : ObjectKind::MaterialsDepot) || truth[i].overrun) continue;
                if (truth[i].function < tune.Get("rebuild.materials_min")) continue;
                if (rear && (rear->Node(i).stock[Stores] < lots || rear->Node(i).stock[DieselL] < 250)) continue;
                if (depot >= 0 && Dist2d(truth[i].pos, from) >= Dist2d(truth[static_cast<std::size_t>(depot)].pos, from)) continue;
                UnitMove trip;
                trip.from = truth[i].pos;
                trip.to = truth[b].pos;
                trip.AddPoint(trip.from);
                if (runway_job && road && !road(trip)) continue;
                trip.AddPoint(trip.to);
                route = std::move(trip);
                depot = static_cast<int>(i);
            }
            double road_m = 0.0;
            double work_h = o.repair_h;
            if (depot >= 0) {
                const auto pickup = static_cast<std::size_t>(depot);
                if (rear) {
                    if (!rear->LoadWorks(pickup,lots,250,truth)) continue;
                    team.cargo = lots;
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
            if (runways && o.kind == ObjectKind::Airfield) {
                if (depot < 0) continue;
                work_h = RunwayHours(truth[b].function);
            }
            const double m_per_h = std::max(.1,tune.Get("rebuild.road_mps")) * 3600.;
            route.depart_h = now_h + (team.placed && depot >= 0 ? Dist2d(from,route.from)*tune.Get("rebuild.detour")/m_per_h : 0.);
            route.arrive_h = route.on_roads ? route.depart_h + route.arc.back()/m_per_h : now_h + road_h;
            team.haul = std::move(route);
            team.delivered = depot < 0;
            team.materials = depot;
            team.assigned_condition = truth[b].function;
            team.site = best;
            team.placed = true;
            team.at = truth[b].pos;
            team.start_h = team.haul.arrive_h;
            team.done_h = team.start_h + work_h;
            news.push_back({RebuildNews::Kind::Sent, best, team.done_h - now_h});
        }
    }

    // A raid's weapons landed on object `object` at `tot_h`: a team at work there is hit.
    void Struck(int object, double tot_h, double now_h, const TuningTable& tune, std::vector<RebuildNews>& news, RearServices* rear = nullptr) {
        for (RebuildTeam& team : teams_) {
            if (team.site != object || tot_h < team.start_h) continue;
            team.site = -1;
            if (team.cargo && rear) rear->UnloadWorks(team.cargo,true);
            team.cargo = 0;
            team.free_h = now_h + tune.Get("rebuild.team_lost_h");
            news.push_back({RebuildNews::Kind::TeamLost, object, 0.0});
        }
    }

private:
    // The wrecked structure next to be taken: by priority, then the longest wrecked; none a team is on.
    int NextSite(const std::vector<TheatreObject>& objects, const std::vector<ObjectState>& truth,
                 bool runways, bool only_runways, bool supplied) const {
        int best = -1;
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const TheatreObject& o = objects[i];
            const ObjectState& st = truth[i];
            if (only_runways && o.kind != ObjectKind::Airfield) continue;
            if (runways && o.kind == ObjectKind::Airfield) {
                if (st.overrun || st.function >= 1. || !supplied) continue;
            } else if (st.function > 0.0 || st.wrecked_h < 0.0 || st.overrun || !(o.repair_h > 0.0) || !NeedsEngineers(o.kind)) continue;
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
