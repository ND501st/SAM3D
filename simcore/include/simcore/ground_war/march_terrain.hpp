// Country-scale ground movement. Geography comes only from CountryDef and
// the same road graph that times strategic orders. Tuning is a game estimate.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <map>
#include <unordered_map>
#include <vector>

#include "simcore/country_map.hpp"
#include "simcore/ground_war/hull.hpp"
#include "simcore/nav/routes.hpp"

namespace simcore::groundwar {

class MarchTerrain {
    struct Reach {MapPoint a,b; double radius;};
    struct Patch {
        Shelter cover;
        std::vector<MapPoint> polygon;
        MapPoint centre{};
        double radius=0.;
    };
    struct Cell {std::vector<std::size_t> water,land;};
    std::vector<Reach> reaches_;
    std::vector<Patch> patches_;
    std::unordered_map<long long,Cell> cells_;
    static int Tile(double m) {return static_cast<int>(std::floor(m/4000.));}
    static long long Key(int x,int y) {return x*1000003LL+y;}
    static Vec3 Point(MapPoint p) {return {p.east_m,p.north_m,0.};}
    static MapPoint Map(Vec3 p) {return {p.x,p.y};}
    template<class F>
    void Index(MapPoint a,MapPoint b,double r,F add) {
        for (int y=Tile(std::min(a.north_m,b.north_m)-r);y<=Tile(std::max(a.north_m,b.north_m)+r);++y)
            for (int x=Tile(std::min(a.east_m,b.east_m)-r);x<=Tile(std::max(a.east_m,b.east_m)+r);++x)
                add(cells_[Key(x,y)]);
    }
    void Edge(MapPoint a,MapPoint b,double radius) {
        reaches_.push_back({a,b,radius});
        Index(a,b,radius,[&](Cell& c){c.water.push_back(reaches_.size()-1);});
    }
    void Area(Shelter cover,const std::vector<MapPoint>& pts) {
        if (pts.empty()) return;
        MapPoint lo=pts.front(),hi=lo;
        MapPoint prior=pts.back();
        for (const auto p:pts) {
            lo.east_m=std::min(lo.east_m,p.east_m);lo.north_m=std::min(lo.north_m,p.north_m);
            hi.east_m=std::max(hi.east_m,p.east_m);hi.north_m=std::max(hi.north_m,p.north_m);
            if (cover==Shelter::Water) Edge(prior,p,.01);
            prior=p;
        }
        patches_.push_back({cover,pts});
        Index(lo,hi,0.,[&](Cell& c){c.land.push_back(patches_.size()-1);});
    }
    static double Gap(MapPoint p,MapPoint a,MapPoint b) {
        return mapgeo::DistToSegment(p.east_m,p.north_m,a.east_m,a.north_m,b.east_m,b.north_m);
    }

    struct Link {std::size_t to; double cost; bool road;};
    struct Vertex {
        Vec3 at;
        int crossing=-1;
        std::vector<Link> links{};
    };
    std::vector<Vertex> net_;
    std::unordered_map<long long,std::vector<std::size_t>> local_;
    std::size_t first_field_=0;
    std::size_t Insert(Vec3 p,int crossing=-1) {
        const auto i=net_.size();
        net_.push_back({p,crossing});
        if (crossing<0 && At(p)!=Shelter::Water) local_[Key(Tile(p.x),Tile(p.y))].push_back(i);
        return i;
    }
    void Join(std::size_t a,std::size_t b,bool road) {
        const auto p=net_[a].at,q=net_[b].at;
        if (road) {
            // Only a road deck permits a river crossing. Never treat a
            // road line that clips a reservoir as a causeway.
            for (const auto& patch:patches_) if (patch.cover==Shelter::Water) {
                const auto& shore=patch.polygon;
                if (mapgeo::InPolygon(shore,p.x,p.y)) return;
                auto prior=shore.back();
                for (const auto& point:shore) {
                    double t=0.,u=0.;
                    if (mapgeo::Intersect(Map(p),Map(q),prior,point,t,u)) return;
                    prior=point;
                }
            }
        }
        const double cost=(p-q).HorizontalLength()/(road?1.:FieldSpeed(p,q,1.));
        net_[a].links.push_back({b,cost,road});
        net_[b].links.push_back({a,cost,road});
    }
    template<class F>
    void Around(Vec3 p,F visit) const {
        for (int y=Tile(p.y)-1;y<=Tile(p.y)+1;++y) for (int x=Tile(p.x)-1;x<=Tile(p.x)+1;++x) {
            const auto it=local_.find(Key(x,y));
            if (it!=local_.end()) for (auto i:it->second) visit(i);
        }
    }
    // Retain every road vertex and crossing. Extra points on long edges
    // provide places to join or leave the road from a dry bank. Between
    // roads a coarse mesh allows a march around a lake or a meandering bank.
    void Network(const MapDef& g,const nav::RoadGraph& roads) {
        for (const auto& n:roads.Nodes()) Insert(Point(n.at),n.crossing);
        for (const auto& edge:roads.Edges()) {
            auto last=static_cast<std::size_t>(edge.a);
            const auto end=static_cast<std::size_t>(edge.b);
            const Vec3 from=net_[last].at,delta=net_[end].at-from;
            const int pieces=1+static_cast<int>(delta.HorizontalLength()/850.);
            for (int k=1;k<=pieces;++k) {
                const auto next=k==pieces?end:Insert(from+delta*(double(k)/pieces));
                Join(last,next,true);
                last=next;
            }
        }
        first_field_=net_.size();
        constexpr double step=2400.;
        for (double y=g.south_m;y<=g.north_m;y+=step) for (double x=g.west_m;x<=g.east_m;x+=step) {
            const Vec3 p{x,y,0.};
            if (At(p)==Shelter::Water) continue;
            const auto i=Insert(p);
            Around(p,[&](std::size_t j) {
                if (i!=j && (p-net_[j].at).HorizontalLength()<step*1.42 && Dry(p,net_[j].at)) Join(i,j,false);
            });
        }
    }
    std::size_t Access(Vec3 p) const {
        auto best=net_.size();
        double distance=4000.;
        Around(p,[&](std::size_t i) {
            const double d=(p-net_[i].at).HorizontalLength()*(i<first_field_?.7:1.);
            if (d<distance && !net_[i].links.empty() && Dry(p,net_[i].at)) {best=i;distance=d;}
        });
        return best;
    }
    // Transient indices never escape the local search cache. A cut is
    // looked up by the crossing's country id, as for strategic march orders.
    using Chain=std::vector<std::pair<std::size_t,bool>>;
    Chain Find(std::size_t start,std::size_t goal,double field,double speed,const nav::RoadGraph& roads,
               const nav::Overlay& known) const {
        struct Visit {double hours=1e18;std::size_t prior=0;bool road=false;};
        std::vector<Visit> visits(net_.size());
        using Item=std::pair<double,std::size_t>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
        const auto estimate=[&](std::size_t i){return (net_[i].at-net_[goal].at).HorizontalLength()/std::max(field,speed);};
        visits[start].hours=0.;
        queue.push({estimate(start),start});
        while (!queue.empty()) {
            const auto item=queue.top();queue.pop();
            const auto i=item.second;
            if (i==goal) {
                Chain path;
                for (auto j=i;j!=start;j=visits[j].prior) path.emplace_back(j,visits[j].road);
                std::reverse(path.begin(),path.end());
                return path;
            }
            if (item.first>visits[i].hours+estimate(i)+1e-10) continue;
            for (const auto& link:net_[i].links) {
                const auto j=link.to;
                const double cost=visits[i].hours+link.cost/(link.road?speed:field);
                if (cost>=visits[j].hours) continue;
                const int index=net_[j].crossing;
                if (index>=0 && known.Down(roads.Crossings()[static_cast<std::size_t>(index)].id,0.)) continue;
                visits[j]={cost,i,link.road};
                queue.push({cost+estimate(j),j});
            }
        }
        return {};
    }
public:
    MarchTerrain(const CountryDef& country,const nav::RoadGraph& roads) {
        const auto& g=country.ground;
        for (const auto& r:g.rivers)
            for (std::size_t j=1;j<r.points.size();++j) Edge(r.points[j-1],r.points[j],std::max(.01,r.width_m*.5));
        for (const auto& p:g.lakes) Area(Shelter::Water,p.points);
        for (const auto& p:g.marshes) Area(Shelter::Marsh,p.points);
        for (const auto& p:g.forests) Area(Shelter::Woods,p.points);
        for (const auto& town:country.settlements) {
            patches_.push_back({Shelter::Town,{},town.centre,town.radius_m});
            Index(town.centre,town.centre,town.radius_m,[&](Cell& c){c.land.push_back(patches_.size()-1);});
        }
        Network(g,roads);
    }
    Shelter At(Vec3 p) const {
        const auto it=cells_.find(Key(Tile(p.x),Tile(p.y)));
        if (it==cells_.end()) return Shelter::Exposed;
        for (auto k:it->second.water) {
            const auto& r=reaches_[k];
            if (Gap(Map(p),r.a,r.b)<r.radius) return Shelter::Water;
        }
        for (auto k:it->second.land) {
            const auto& a=patches_[k];
            if (a.radius>0.?(Point(a.centre)-p).HorizontalLength()<a.radius:
                !a.polygon.empty() && mapgeo::InPolygon(a.polygon,p.x,p.y)) return a.cover;
        }
        return Shelter::Exposed;
    }
    // Test the whole link, including grazing a bend in a wide river. End
    // points may both be dry despite an intervening island or narrow stream.
    bool Dry(Vec3 from,Vec3 to) const {
        if (At(from)==Shelter::Water || At(to)==Shelter::Water) return false;
        const auto a=Map(from),b=Map(to);
        const Vec3 delta=to-from;
        const int steps=1+Tile(std::max(std::abs(delta.x),std::abs(delta.y)));
        auto start=from;
        for (int i=1;i<=steps;++i) {
            const auto end=from+delta*(double(i)/steps);
            for (int y=Tile(std::min(start.y,end.y));y<=Tile(std::max(start.y,end.y));++y)
            for (int x=Tile(std::min(start.x,end.x));x<=Tile(std::max(start.x,end.x));++x) {
                const auto it=cells_.find(Key(x,y));
                if (it==cells_.end()) continue;
                for (auto k:it->second.water) {
                    const auto& r=reaches_[k];
                    if (std::max(r.a.east_m,r.b.east_m)+r.radius<std::min(start.x,end.x) ||
                        std::min(r.a.east_m,r.b.east_m)-r.radius>std::max(start.x,end.x) ||
                        std::max(r.a.north_m,r.b.north_m)+r.radius<std::min(start.y,end.y) ||
                        std::min(r.a.north_m,r.b.north_m)-r.radius>std::max(start.y,end.y)) continue;
                    double t=0.,u=0.;
                    if (mapgeo::Intersect(a,b,r.a,r.b,t,u) || Gap(r.a,a,b)<r.radius || Gap(r.b,a,b)<r.radius) return false;
                }
            }
            start=end;
        }
        return true;
    }

    // One road spine per pair of local assembly areas in this formation
    // this hour. Individual hulls keep their own start, exit, pace and fuel.
    using Routes=std::map<std::pair<std::size_t,std::size_t>,Chain>;
    struct Step {Vec3 point;double metres,hours;bool road;int crossing;};
    struct Path {
        std::vector<Step> steps;
        double hours=0.,metres=0.;
        bool blocked=false;
        void Add(Vec3 from,Vec3 to,double m_per_h,bool road=false,int crossing=-1) {
            const double m=(to-from).Length();
            if (m<.001 && crossing<0) return;
            steps.push_back({to,m,m/std::max(1.,m_per_h),road,crossing});
            hours+=steps.back().hours;metres+=m;
        }
    };
    double FieldSpeed(Vec3 from,Vec3 to,double speed) const {
        switch (At((from+to)*.5)) {
        case Shelter::Marsh:return speed*.35;
        case Shelter::Woods:return speed*.65;
        case Shelter::Town:return speed*.8;
        default:return speed;
        }
    }
    Path Plan(Vec3 from,Vec3 to,const nav::RoadGraph& roads,const nav::Mobility& column,
              const nav::Overlay& known,bool night,Routes& cache) const {
        const double field=std::max(1.,3600.*column.cross_country_mps);
        const double speed=std::clamp(3600.*column.RoadMps(nav::Road::Main)*(night?column.night_factor:1.),1.,24000.);
        const double distance=(to-from).Length();
        Path best;
        const bool dry=Dry(from,to);
        if (dry) {
            best.Add(from,to,FieldSpeed(from,to,field));
            if (distance<1800.) return best;
        }
        const auto a=Access(from),b=Access(to);
        if (a!=net_.size() && b!=net_.size() && a!=b) {
            auto entry=cache.try_emplace(std::make_pair(a,b));
            if (entry.second) entry.first->second=Find(a,b,field,speed,roads,known);
            const auto& chain=entry.first->second;
            if (!chain.empty()) {
                Path way;
                Vec3 p=net_[a].at;
                // Resume between two vertices without driving backwards
                // to the previous waypoint before every new ground hour.
                const auto first=net_[chain.front().first].at;
                if ((from-p).Length()+(first-from).Length()<=(first-p).Length()+.001) p=from;
                else way.Add(from,p,FieldSpeed(from,p,field));
                for (const auto& leg:chain) {
                    const auto& next=net_[leg.first];
                    way.Add(p,next.at,leg.second?speed:FieldSpeed(p,next.at,field),leg.second,next.crossing);
                    p=next.at;
                }
                way.Add(p,to,FieldSpeed(p,to,field));
                if (!dry || way.hours<best.hours) best=std::move(way);
            }
        }
        if (dry || !best.steps.empty()) return best;
        // No proven crossing. Close to the near bank, with space to turn.
        double lo=0.,hi=1.;
        for (int k=0;k<18;++k) {
            const double t=.5*(lo+hi);
            if (Dry(from,from+(to-from)*t)) lo=t;else hi=t;
        }
        best.blocked=true;
        best.Add(from,from+(to-from)*std::max(0.,lo-150./std::max(1.,distance)),field);
        return best;
    }
};
} // namespace simcore::groundwar
