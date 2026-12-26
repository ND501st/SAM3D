#pragma once

// AirCampaign uses Service for component and installation repairs. A convoy
// draws real stock and diesel. Site crews start work when the load arrives.
// Step remains the standalone construction exercise for legacy fixtures.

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

struct BatteryLoad {
    BatteryStock stock;
    std::map<std::string,RepairGrade> jobs;
    bool Covers(const std::string& id,RepairGrade grade) const {
        if (stock.empty()) return true; // ordinary construction and legacy loads
        const auto found=jobs.find(id);
        return found!=jobs.end() && found->second==grade;
    }
    static int FieldKits(const FireUnit& gear) {
        return (gear.Supplied("workshop")?0:1)+(gear.Supplied("spares")?0:1);
    }
    static BatteryLoad Pack(const ObjectState& target,int extra,std::size_t depot,const RearServices& rear) {
        BatteryLoad load;
        const int available=std::min(rear.Spares(depot,"lots"),rear.Node(depot).stock[Parts]);
        int count=extra;
        const auto include=[&](const std::string& id,const std::string& model,const SiteRepair& work) {
            if (!work.Waiting() || count+work.Lots()>available) return;
            if (BatteryModule(model)) {
                const auto it=load.stock.find(model);
                if (rear.Spares(depot,model)<=(it==load.stock.end()?0:it->second)) return;
                ++load.stock[model];
            }
            count+=work.Lots();
            load.jobs.emplace(id,work.grade);
        };
        // A missing component must not hold up unrelated jobs on the same site.
        if (target.equipment.Detailed()) for (const auto& part:target.equipment.parts)
            if (part.disabled && !part.vacant) include(part.id,part.model,part.repair);
        include(target.id,"",target.site_work);
        if (!load.jobs.empty()) load.stock["lots"]=count;
        return load;
    }
};

struct RebuildTeam {
    BatteryLoad battery;
    UnitMove haul;
    Goods goods=Stores;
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
    enum class Kind { Sent, Opened, TeamLost, Dispatched, Delivered, Serviced };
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
        rear.UnloadWorks(team.cargo,true,team.goods);
        team.cargo = 0;
        team.site = -1;
        team.placed = false;
        team.free_h = now_h + tune.Get("rebuild.team_lost_h");
        return true;
    }

    static bool Site(const TheatreObject& o) {
        return !o.decoy && (NeedsEngineers(o.kind) || IsAirDefence(o.kind) || o.kind==ObjectKind::EwRadar ||
            o.kind==ObjectKind::CommandPost || o.kind==ObjectKind::Headquarters || o.kind==ObjectKind::Government);
    }

    // An outage caused by lost channels is not a separate building casualty.
    // Divide out the surviving roster before grading any aggregate damage.
    static double Capacity(const FireUnit& eq) {
        return eq.Capacity();
    }
    static void Assess(ObjectState& st) {
        const double capacity=Capacity(st.equipment);
        if (capacity>0. && st.function+1.e-8<capacity*st.assessed_function) {
            st.assessed_function=st.function/capacity;
            st.site_work={st.assessed_function>=.75?RepairGrade::Minor:
                          st.assessed_function>=.5?RepairGrade::Moderate:RepairGrade::Heavy,-1.};
        }
        if (st.equipment.Detailed()) for (auto& part:st.equipment.parts)
            if (part.disabled && part.repair.grade==RepairGrade::None) part.DisableFor();
    }

    static int Needs(const ObjectState& st) {
        int lots=st.site_work.Waiting()?st.site_work.Lots():0;
        if (st.equipment.Detailed()) for (const auto& p:st.equipment.parts)
            if (p.disabled && p.repair.Waiting()) lots+=p.repair.Lots();
        return lots;
    }

    // Repair convoys use the existing engineer slots and the mission's HaulHit
    // path. Local crews work after unloading, releasing the truck for other jobs.
    void Service(double h,const std::vector<TheatreObject>& objects,std::vector<ObjectState>& truth,
                 const TuningTable& tune,std::vector<RebuildNews>& news,RearServices& rear,
                 const std::function<bool(UnitMove&)>& road={}) {
        if (teams_.empty()) teams_.resize(static_cast<std::size_t>(std::max(0.,tune.Get("rebuild.teams"))));
        for (std::size_t j=0;j<truth.size();++j) {
            auto& st=truth[j];
            if (!Site(objects[j]) || st.overrun || st.function>=1.) continue;
            Assess(st);
            bool changed=false;
            if (st.site_work.Complete(h)) {
                st.site_work={};
                st.assessed_function=1.;
                changed=true;
            }
            if (st.equipment.Detailed()) for (auto& part:st.equipment.parts) {
                if (!part.disabled || !part.repair.Complete(h)) continue;
                part.disabled=false;
                part.repair={};
                changed=true;
            }
            if (changed) {
                st.function=Capacity(st.equipment)*st.assessed_function;
                if (st.function>0.) st.wrecked_h=-1.;
                st.equipment.SyncSections(st.function);
                news.push_back({RebuildNews::Kind::Serviced,static_cast<int>(j),0.});
            }
        }
        if (!rear.On()) return; // No stock ledger means no new repair deliveries.
        for (auto& team:teams_) {
            if (team.site<0) continue;
            auto& st=truth[static_cast<std::size_t>(team.site)];
            const bool cancelled=st.overrun || st.march==2 || Dist2d(st.pos,team.haul.to)>1. || !Needs(st);
            if (!cancelled && h<team.start_h) continue;
            rear.UnloadWorks(team.cargo,cancelled,team.goods);
            if (!cancelled) {
                const auto pay=[&](const std::string& id,SiteRepair& work) {
                    if (!work.Waiting() || team.cargo<work.Lots() || !team.battery.Covers(id,work.grade)) return;
                    team.cargo-=work.Lots();
                    work.Deliver(team.start_h);
                };
                pay(st.id,st.site_work);
                if (st.equipment.Detailed()) for (auto& part:st.equipment.parts) if (part.disabled) pay(part.id,part.repair);
                news.push_back({RebuildNews::Kind::Delivered,team.site,0.});
                team.placed=true;
                team.at=team.haul.to;
            } else team.placed=false;
            team.delivered=!cancelled;
            team.cargo=0;
            team.site=-1;
        }
        for (auto& team:teams_) {
            if (team.site>=0 || team.free_h>h) continue;
            std::vector<std::size_t> jobs;
            for (std::size_t j=0;j<truth.size();++j) {
                const auto& st=truth[j];
                if (st.function>=1. || st.overrun || st.march || st.travelling_until_h>h ||
                    !Site(objects[j]) || !Needs(st)) continue;
                if (std::none_of(teams_.begin(),teams_.end(),[j](const auto& t){return t.site==static_cast<int>(j);}))
                    jobs.push_back(j);
            }
            std::stable_sort(jobs.begin(),jobs.end(),[&](auto x,auto y) {
                return RebuildPriority(objects[x].kind)<RebuildPriority(objects[y].kind);
            });
            bool sent=false;
            for (auto j:jobs) {
                const auto& target=truth[j];
                const auto goods=NeedsEngineers(objects[j].kind)?Stores:Parts;
                // A missing support vehicle requires a field kit on the same
                // dispatched load. The material is debited with the repair.
                const int kits=BatteryLoad::FieldKits(target.equipment);
                const bool limited=rear.LimitedSpares() &&
                    (IsAirDefence(objects[j].kind) || objects[j].kind==ObjectKind::EwRadar);
                const int full=Needs(target)+kits;
                std::vector<std::size_t> depots;
                for (std::size_t i=0;i<truth.size();++i) {
                    const auto kind=objects[i].kind;
                    if (i==j || (kind!=ObjectKind::Depot && kind!=ObjectKind::MaterialsDepot &&
                        kind!=ObjectKind::Factory && kind!=ObjectKind::Port)) continue;
                    if (limited && rear.Spares(i,"lots")<=kits) continue;
                    if (rear.CanSupplyWorks(i,limited?kits+1:full,250,truth,goods)) depots.push_back(i);
                }
                std::stable_sort(depots.begin(),depots.end(),[&](auto x,auto y) {
                    return Dist2d(truth[x].pos,target.pos)<Dist2d(truth[y].pos,target.pos);
                });
                for (auto i:depots) {
                    BatteryLoad load;
                    int lots=full;
                    if (limited) {
                        load=BatteryLoad::Pack(target,kits,i,rear);
                        if (load.jobs.empty()) continue;
                        lots=load.stock.at("lots");
                    }
                    UnitMove trip;
                    trip.from=truth[i].pos;
                    trip.to=target.pos;
                    trip.AddPoint(trip.from);
                    if (road && !road(trip)) continue;
                    trip.AddPoint(trip.to);
                    const double speed=std::max(.1,tune.Get("rebuild.road_mps"))*3600.;
                    const double detour=tune.Get("rebuild.detour");
                    // Time to assemble an external workshop or spares kit before dispatch.
                    // All repairs still require the full load and normal on-site work time.
                    const double prep=(target.equipment.Supplied("workshop")?0.:4.)+
                                      (target.equipment.Supplied("spares")?0.:2.);
                    trip.depart_h=h+prep+(team.placed?Dist2d(team.at,trip.from)*detour/speed:0.);
                    const double distance=trip.on_roads?trip.arc.back():Dist2d(trip.from,trip.to)*detour;
                    trip.arrive_h=trip.depart_h+std::max(1.,distance)/speed;
                    if (!rear.LoadWorks(i,lots,250,truth,goods,load.stock)) continue;
                    team.battery=std::move(load);
                    team.haul=std::move(trip);
                    team.cargo=lots;
                    team.goods=goods;
                    team.materials=static_cast<int>(i);
                    team.delivered=false;
                    team.site=static_cast<int>(j);
                    team.start_h=team.done_h=team.haul.arrive_h;
                    news.push_back({RebuildNews::Kind::Dispatched,team.site,team.start_h-h});
                    sent=true;
                    break;
                }
                if (sent) break;
            }
            if (!sent) break;
        }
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
            if (team.cargo && rear) rear->UnloadWorks(team.cargo,true,team.goods);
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
