// Fictional civilian service in the live map frame. Power is a balanced
// gameplay resource in kW. There is no electrical protection or AC model.
#pragma once
#include "simcore/country_map.hpp"
#include "simcore/scenery/pannonia_placement.hpp"
#include <map>
#include <set>

namespace simcore {
namespace civic {
using scenery::LocationKey;
using scenery::Location;
enum class Kind { Thermal, Hydro, Line, Station, Feeder, Transformer, Building, Lamp };
using Id = std::size_t;
constexpr Id none = static_cast<Id>(-1);
inline bool Customer(Kind k) { return k==Kind::Lamp || k==Kind::Building; }
inline bool Source(Kind k) { return k==Kind::Thermal || k==Kind::Hydro; }
inline bool Lamp(const std::string& s) {
    return s=="P041" || s=="P042" || s=="P043" || s=="P044" || s=="P045" ||
           s=="P046" || s=="P047" || s=="P048" || s=="P049" || s=="P050";
}
inline bool Envelope(MapPart p) {
    return p==MapPart::House || p==MapPart::Flats || p==MapPart::Industrial || p==MapPart::Farm ||
           p==MapPart::Station || p==MapPart::Hangar || p==MapPart::Shelter ||
           p==MapPart::Military || p==MapPart::Bunker;
}
inline LocationKey Address(const scenery::PlacedModel& item) {
    return item.role=="skin" ? item.host : Location(item.key,item.e,item.n);
}
inline double Distance(MapPoint a,MapPoint b) {
    return std::hypot(a.east_m-b.east_m,a.north_m-b.north_m);
}
inline std::string Label(const LocationKey& k) {
    return std::get<0>(k)+"/"+std::to_string(std::get<1>(k))+"/"+std::to_string(std::get<2>(k));
}
struct Node {
    std::string key;
    Kind kind;
    MapPoint at;
    Id input=none, reserve=none, active=none;
    double peak=0., flow=0., capacity=0., loss=0., efficiency=1.;
    double until=0.; // negative is an indefinite local outage
    bool external=false, live=false, existing=false;
    bool Available() const { return until==0. && !external; }
};
struct Balance {
    double produced=0., delivered=0., lost=0., requested=0.;
    Id buildings=0, lamps=0, served=0, lit=0;
};
struct Grid {
    std::vector<Node> nodes;
    std::map<std::string,Id> index;
    std::map<LocationKey,Id> connections;
    std::vector<Id> sources, stations, feeders, transformers, lines, loads;
    // A works needs every essential shop online. Its individual meters
    // can also be queried independently during partial operation.
    std::map<Id,std::vector<Id>> essential;
    std::set<Id> scheduled;
    Balance totals;
    double clock=0.;
    int period=-1;
    bool dirty=true;
    std::uint64_t revision=0;

    Id Find(const std::string& key) const {
        const auto it=index.find(key);
        return it==index.end() ? none : it->second;
    }
    Id Connection(const LocationKey& key) const {
        const auto it=connections.find(key);
        return it==connections.end() ? none : it->second;
    }
    bool Powered(Id id) const { return id<nodes.size() && nodes[id].live; }
    bool Operating(Id id) const {
        if (!Powered(id)) return false;
        const auto it=essential.find(id);
        if (it==essential.end()) return true;
        return std::all_of(it->second.begin(),it->second.end(),[&](Id meter){return Powered(meter);});
    }
    // A visual rebuild may change instance indices. Only carry local repairs
    // by stable service name. The scenario reasserts its own availability.
    void Resume(const Grid& previous) {
        clock=previous.clock;
        for (const auto& n:previous.nodes) if (n.until!=0.) {
            const Id id=Find(n.key);
            if (id==none) continue;
            nodes[id].until=n.until;
            if (n.until>0.) scheduled.insert(id);
        }
        dirty=true;
    }
    // A local repair cannot silently cancel a closure owned by the scenario.
    bool Fault(Id id,double seconds=0.) {
        if (id>=nodes.size() || !std::isfinite(seconds) || seconds<0.) return false;
        auto& n=nodes[id];
        if (n.until<0.) return true;
        n.until=seconds==0. ? -1. : std::max(n.until,clock+seconds);
        if (n.until>0.) scheduled.insert(id); else scheduled.erase(id);
        dirty=true;
        return true;
    }
    bool Repair(Id id) {
        if (id>=nodes.size()) return false;
        if (nodes[id].until!=0.) { nodes[id].until=0.; scheduled.erase(id); dirty=true; }
        return true;
    }
    void External(Id id,bool down) {
        if (id<nodes.size() && nodes[id].external!=down) { nodes[id].external=down; dirty=true; }
    }
    void Restart() {
        scheduled.clear();
        for (auto& n:nodes) { n.until=0.; n.external=false; }
        dirty=true;
        clock=0.;
    }
    // Peak loads in this fictional system. Lamps are supplied in daylight
    // but draw no power. The time band changes only at dawn and dusk.
    bool Advance(double now,bool dark) {
        if (!std::isfinite(now)) return false;
        if (now<clock) Restart();
        clock=now;
        if (!scheduled.empty()) {
            auto it=scheduled.begin();
            bool expired=false;
            while (it!=scheduled.end()) {
                if (nodes[*it].until>now) {++it; continue;}
                nodes[*it].until=0.;
                it=scheduled.erase(it);
                expired=true;
            }
            if (expired) dirty=true;
        }
        if (!dirty && period==int(dark)) return false;
        period=int(dark); dirty=false; ++revision;
        totals={};
        for (auto& n:nodes) { n.flow=0.; n.loss=0.; n.active=none; n.live=false; }
        for (Id i:sources) nodes[i].live=nodes[i].Available();
        for (const auto* level:{&lines,&stations,&feeders,&transformers}) for (Id i:*level) {
            auto& n=nodes[i];
            if (!n.Available()) continue;
            n.active=Powered(n.input) ? n.input : Powered(n.reserve) ? n.reserve : none;
            n.live=n.active!=none;
        }
        // Admit complete service connections in stable order. Check the
        // entire path before charging any edge, so a shortfall never leaks
        // demand or overloads an upstream branch.
        for (Id i:loads) {
            auto& n=nodes[i];
            const bool lamp=n.kind==Kind::Lamp;
            if (lamp) ++totals.lamps; else ++totals.buildings;
            const bool industrial=n.key.rfind("meter/industrial/",0)==0;
            const double kw=lamp ? (dark ? n.peak : 0.) :
                n.peak*(industrial ? (dark ? .60 : .94) : (dark ? .88 : .67));
            totals.requested+=kw;
            if (!n.Available() || !Powered(n.input)) continue;
            double demand=kw;
            bool accepted=true;
            for (Id j=n.input;j!=none;j=nodes[j].active) {
                const auto& p=nodes[j];
                demand/=p.efficiency;
                if (demand+p.flow>p.capacity+.000001) {accepted=false; break;}
            }
            if (!accepted) continue;
            n.active=n.input;
            n.live=true;
            n.flow=kw;
            if (lamp) {if (dark) ++totals.lit;} else ++totals.served;
            totals.delivered+=kw;
            demand=kw;
            for (Id j=n.input;j!=none;j=nodes[j].active) {
                auto& p=nodes[j];
                const double input=demand/p.efficiency;
                p.flow+=input;
                p.loss+=input-demand;
                totals.lost+=input-demand;
                demand=input;
            }
        }
        for (Id i:sources) totals.produced+=nodes[i].flow;
        return true;
    }
    Id Add(std::string key,Kind kind,MapPoint at,Id input=none,double efficiency=1.) {
        const Id i=nodes.size();
        const auto r=index.emplace(key,i);
        if (!r.second) return r.first->second;
        nodes.push_back({std::move(key),kind,at,input});
        nodes.back().efficiency=efficiency;
        dirty=true;
        return i;
    }
    Id Closest(const std::vector<Id>& ids,MapPoint at,Id omit=none) const {
        Id best=none;
        double dist=1.e30;
        for (Id i:ids) if (i!=omit) {
            const double d=Distance(at,nodes[i].at);
            if (d<dist) { dist=d; best=i; }
        }
        return best;
    }
    // Rate from the intact peak, including the upstream losses. A regional
    // reserve can carry part of a neighbouring district during an outage.
    void Rate() {
        for (Id i:loads) {
            double kw=nodes[i].peak;
            for (Id j=nodes[i].input;j!=none;j=nodes[j].input) {
                kw/=nodes[j].efficiency;
                nodes[j].capacity+=kw;
            }
        }
        for (Id i:stations) if (nodes[i].reserve!=none)
            nodes[nodes[i].reserve].capacity=nodes[nodes[i].input].capacity;
        double sum=0.;
        for (Id i:sources) sum+=nodes[i].capacity;
        for (auto& n:nodes) {
            if (Source(n.kind)) n.capacity=std::max(n.capacity*1.20,sum*.18);
            else if (!Customer(n.kind)) n.capacity=std::ceil(n.capacity*1.15+1.);
        }
        Advance(0.,false);
    }
};

inline bool NationalStation(const std::string& key) {
    return key.rfind("substation_",0)==0;
}
inline bool ThermalSite(const std::string& key) {
    return key.size()>6 && key.compare(key.size()-6,6,"_power")==0;
}
inline double Demand(const MapBox& b) {
    const double area=b.length_m*std::max(b.width_m,2.);
    if (b.part==MapPart::Industrial) return std::min(460.,8.+area*.065);
    if (b.part==MapPart::Flats) return 4.+.007*area*std::max(1.,b.height_m/3.);
    if (b.part==MapPart::Farm) return 1.+area*.012;
    return std::min(40.,.6+.008*area);
}

// Service address of a footprint survives a change of model, LOD and frame.
// Multiple shop bays in a single envelope share a service connection.
inline Grid Build(const MapData& map,const CountryDef* country,const scenery::PlacementSet* plan) {
    Grid g;
    const auto& def=map.Def();
    std::map<std::string,std::pair<Kind,MapPoint>> works;
    std::map<std::string,MapPoint> towns;
    if (country) {
        const MapFrameLink local(def.origin,country->ground.origin);
        const auto project=[&](MapPoint p){return local.FrameToMap(p.east_m,p.north_m);};
        for (const auto& s:country->sites) {
            if (NationalStation(s.id)) works[s.id]={Kind::Station,project(s.at)};
            if (ThermalSite(s.id)) works[s.id]={Kind::Thermal,project(s.at)};
        }
        for (const auto& s:country->landmarks)
            if (s.kind=="dam") works[s.id]={Kind::Hydro,project(s.at)};
        for (const auto& s:country->settlements) towns[s.id]=project(s.centre);
    }
    for (const auto& site:def.sites) {
        if (site.kind=="power_station") works[site.id]={Kind::Thermal,site.centre};
        if (site.kind=="substation") works[site.id]={Kind::Station,site.centre};
    }
    for (const auto* table:{&def.settlements,&def.detail_settlements})
        for (const auto& t:*table) towns[t.id]=t.centre;
    for (const auto& w:works) if (Source(w.second.first))
        g.sources.push_back(g.Add(w.first,w.second.first,w.second.second));
    if (g.sources.empty()) return g; // unrelated custom maps have no public grid
    for (const auto& w:works) if (w.second.first==Kind::Station) {
        const auto at=w.second.second;
        const auto cable=[&](Id source) {
            const double km=Distance(g.nodes[source].at,at)*.001;
            const Id line=g.Add("line/"+g.nodes[source].key+"/"+w.first,Kind::Line,at,source,
                                std::max(.94,.998-.00025*km));
            g.lines.push_back(line);
            return line;
        };
        const Id source=g.Closest(g.sources,at);
        const Id station=g.Add(w.first,Kind::Station,at,cable(source),.988);
        g.stations.push_back(station);
        const Id extra=g.Closest(g.sources,at,source);
        if (extra!=none && NationalStation(w.first)) {
            const Id reserve=cable(extra);
            g.nodes[station].reserve=reserve;
        }
    }
    if (g.stations.empty()) return Grid{};
    for (const auto& t:towns) {
        const Id input=g.Closest(g.stations,t.second);
        const double km=Distance(g.nodes[input].at,t.second)*.001;
        g.feeders.push_back(g.Add("town/"+t.first,Kind::Feeder,t.second,input,std::max(.94,.992-km*.00045)));
    }
    if (g.feeders.empty()) return g;
    // Keep the settlement list independent of the scenery cache. Outlying
    // loads get their own local branch when they are far from any town.
    std::map<std::pair<int,int>,Id> rural;
    const auto branch=[&](MapPoint at) {
        const auto t=g.Closest(g.feeders,at);
        if (Distance(at,g.nodes[t].at)<7700.) return t;
        const int x=static_cast<int>(std::floor(at.east_m/4000.));
        const int y=static_cast<int>(std::floor(at.north_m/4000.));
        const auto k=std::make_pair(x,y);
        if (!rural.count(k)) rural[k]=g.Add("rural/"+std::to_string(x)+"/"+std::to_string(y),
                                            Kind::Feeder,at,g.Closest(g.stations,at),.968);
        return rural[k];
    };
    std::map<Id,std::vector<Id>> secondary;
    std::map<Id,Id> count;
    std::map<LocationKey,std::pair<MapPoint,double>> addresses;
    std::set<LocationKey> lights;
    for (const auto& b:map.Layout().boxes) if (Envelope(b.part))
        addresses[Location(MapPartName(b.part),b.east_m,b.north_m)]={{b.east_m,b.north_m},Demand(b)};
    if (plan) for (const auto& group:plan->models) for (const auto& p:group.second) {
        const MapPoint at{p.e,p.n};
        const auto k=Address(p);
        if (p.key=="P054") {
            const Id f=branch(at);
            const Id tr=g.Add("pole/"+Label(k),Kind::Transformer,at,f,.978);
            g.nodes[tr].existing=true;
            g.transformers.push_back(tr);
            secondary[f].push_back(tr);
            g.connections[k]=tr;
        } else if (p.key.front()=='B' && p.role!="skin") {
            addresses[k]={at,p.role=="dock" ? 52. : 4.};
        } else if (Lamp(p.key)) {
            const double kw=p.key=="P042" ? .36 : p.key=="P049" ? .045 :
                p.key=="P045" ? .5 : p.key=="P050" ? .25 : .15;
            addresses[k]={at,kw};
            lights.insert(k);
        }
    }
    mapgeo::SegmentIndex rights(160.);
    for (const auto& s:map.Layout().strips) {
        std::vector<MapPoint> path;
        for (const auto& p:s.points) path.push_back({p.x,p.y});
        rights.Add(path,s.width_m*.5);
    }
    mapgeo::Occupancy occupied(40.);
    if (plan) {
        for (const auto& q:plan->quays) occupied.Take(q.e,q.n,69.);
        for (const auto& group:plan->models) for (const auto& p:group.second) {
            if (p.role=="skin") continue;
            occupied.Take(p.e,p.n,p.key.front()=='B' ? 26. : 1.5);
        }
    }
    // Survey a small plot, including the four corners. An integral plant
    // room is used where a free standing kiosk would obstruct access.
    const auto site=[&](MapPoint from,MapPoint& at) {
        for (int i=0;i<128;++i) {
            const double a=i*2.3999632297, d=11.+.64*i;
            const double e=from.east_m+std::cos(a)*d,n=from.north_m+std::sin(a)*d;
            if (!occupied.Free(e,n,5.) || rights.Near(e,n,5.) ||
                map.ObstacleHeightWithin(e,n,5.)>0 || map.WaterAt(e,n)) continue;
            const double z=map.GroundHeight(e,n);
            bool ok=true;
            for (double x:{-2.,2.}) for (double y:{-2.,2.})
                if (map.WaterAt(e+x,n+y) || std::abs(map.GroundHeight(e+x,n+y)-z)>.58) ok=false;
            if (!ok) continue;
            at={e,n};
            occupied.Take(e,n,5.);
            return true;
        }
        return false;
    };
    // Each civilian plant is a separately switched branch behind its
    // settlement or rural supply. Scope it to the reserved site footprint.
    std::vector<Id> plants;
    std::vector<std::pair<const MapSiteDef*,Id>> compounds;
    for (const auto& s:def.sites) {
        if (s.kind!="waterworks" && s.kind!="factory" && s.kind!="mine" &&
            s.kind!="grain_mill" && s.kind!="station") continue;
        const Id f=g.Add("works/"+s.id,Kind::Feeder,s.centre,branch(s.centre),.996);
        plants.push_back(f);
        compounds.emplace_back(&s,f);
    }
    for (const auto& pair:addresses) {
        const auto at=pair.second.first;
        const auto& key=pair.first;
        const bool lamp=lights.count(key)!=0;
        Id f=branch(at);
        if (lamp || std::get<0>(key)=="industrial" || std::get<0>(key)=="station") {
            for (const auto& c:compounds) {
                if (Distance(at,c.first->centre)>MapData::ClearanceOf(*c.first)) continue;
                f=c.second;
                break;
            }
        }
        auto& pool=secondary[f];
        Id transfer=none;
        double best=lamp ? 750. : 450.;
        for (Id tr:pool) {
            const double d=Distance(at,g.nodes[tr].at);
            if (d>=best || (!lamp && count[tr]>=96)) continue;
            best=d; transfer=tr;
        }
        if (transfer==none) {
            MapPoint cabinet=at;
            const bool exterior=site(at,cabinet);
            transfer=g.Add("tx/"+Label(key),Kind::Transformer,cabinet,f,.981);
            g.nodes[transfer].existing=!exterior;
            g.transformers.push_back(transfer);
            pool.push_back(transfer);
        }
        if (!lamp) ++count[transfer];
        const Id load=g.Add("meter/"+Label(key),lamp ? Kind::Lamp : Kind::Building,at,transfer,.992);
        if (!lamp && g.nodes[f].key.rfind("works/",0)==0) g.essential[f].push_back(load);
        g.nodes[load].peak=pair.second.second;
        g.connections[key]=load;
        g.loads.push_back(load);
    }
    for (const auto& kv:rural) g.feeders.push_back(kv.second);
    g.feeders.insert(g.feeders.end(),plants.begin(),plants.end());
    g.Rate();
    return g;
}
} // namespace civic
} // namespace simcore
