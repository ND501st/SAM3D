#pragma once
#include "simcore/air_war/logistics.hpp"
#include "simcore/earthworks.hpp"

namespace simcore {
namespace airwar {
// Only the construction allocation. The upstream freight system owns "stores".
// Issue() is the single debit point, never missile stocks, fuel or general supply.
struct WorksTraffic {
    struct Yard {
        std::size_t object=0;
        int stores=0, vehicles=0, issued=0;
        int Issue(int wanted) {
            if (vehicles<=0 || wanted<=0 || stores<=0) return 0;
            const int grant=std::min(wanted,stores);
            stores-=grant;
            issued+=grant;
            --vehicles;
            return grant;
        }
    };
    struct Trip {
        std::size_t yard=0;
        SupplyPath route;
        double along=0.,handling=.25;
        int aboard=0;
        bool home=false, held=false;
        bool Busy() const { return !route.pts.empty(); }
        // A load booked to a position cannot follow its section without another movement.
        // A failed delivery rides back with the lorry. Wait on a severed route.
        void Step(double hours,bool open,bool destination,int& stock,Yard& source) {
            if (!Busy()) return;
            held=!open;
            if (!open) return;
            if (!destination && !home) { home=true; handling=0.; }
            const double wait=std::min(hours,handling);
            handling-=wait;
            hours-=wait;
            if (hours<=0.) return;
            const double metres=hours*24000.;
            if (home) {
                along=std::max(0.,along-metres);
                if (along>0.) return;
                source.stores+=aboard;
                ++source.vehicles;
                *this={};
            } else if (along<route.Length()) {
                along=std::min(route.Length(),along+metres);
                if (along>=route.Length()) handling=.20;
            } else {
                const int given=std::min(aboard,std::max(0,4-stock));
                stock+=given;
                aboard-=given;
                home=true;
            }
        }
    };
    std::vector<Yard> yards;
    std::vector<Trip> trips;
    std::vector<double> next;
    int used=0;
    void Init(const AirWarData& data) {
        *this={};
        trips.resize(data.theatre.objects.size());
        next.resize(trips.size(),0.);
        for (std::size_t i=0;i<trips.size();++i) {
            const auto& o=data.theatre.objects[i];
            if (o.decoy) continue;
            if (o.kind==ObjectKind::MaterialsDepot) yards.push_back({i,48,4});
            if (o.kind==ObjectKind::Depot) yards.push_back({i,12,1});
        }
    }
    static bool Working(const ObjectState& st) { return !st.overrun && st.function>=.4; }
    void Serve(std::size_t i,double now,double dt,works::Section& team,const AirWarData& data,
               const std::vector<ObjectState>& truth,const std::set<std::string>& cut) {
        auto& trip=trips[i];
        const bool present=team.stationed && Working(truth[i]);
        if (trip.Busy()) {
            bool open=true;
            for (const auto& id:trip.route.crossings) if (cut.count(id)) open=false;
            auto& yard=yards[trip.yard];
            if ((trip.home || !trip.along) && !Working(truth[yard.object])) open=false;
            trip.Step(dt,open,present && Dist2d(team.last,trip.route.pts.back())<15.,team.stock,yard);
            return;
        }
        if (team.stock>=3 || !present || now<next[i] || now-team.settled_h<.25) return;
        next[i]=now+.5;
        std::vector<std::pair<double,std::size_t>> choice;
        for (std::size_t j=0;j<yards.size();++j) {
            const auto& y=yards[j];
            if (y.vehicles<=0 || y.stores<=0 || !Working(truth[y.object])) continue;
            choice.emplace_back(Dist2d(truth[y.object].pos,team.last),j);
        }
        std::sort(choice.begin(),choice.end());
        for (const auto& option:choice) {
            auto& y=yards[option.second];
            const auto& from=truth[y.object].pos;
            SupplyPath road;
            road.pts.push_back(from);
            if (data.country) {
                const auto& net=data.country->Network(CountryNet::Road);
                const double snap=data.tuning.Get("logistics.snap_m");
                const auto r=net.Route({from.x,from.y},{team.last.x,team.last.y},cut,snap);
                if (!r.found) continue;
                for (const auto& p:r.path) road.pts.push_back({p.east_m,p.north_m,0.});
                road.crossings=r.crossings;
            } else if (!cut.empty()) continue;
            road.pts.push_back(team.last);
            road.Measure();
            const int load=y.Issue(4-team.stock);
            if (!load) continue;
            trip.yard=option.second;
            trip.aboard=load;
            trip.route=std::move(road);
            break;
        }
    }
};
} // namespace airwar
} // namespace simcore
