#pragma once
#include "simcore/country_map.hpp"
#include "simcore/vec3.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>
#include <vector>

namespace simcore::airwar {
// Observer-local track numbers. Input order only identifies the output slot.
// All distances are metres and times are seconds on the campaign clock.
enum class Association { New, Tracking, Merged, Confused, Separating, Reacquired };
struct AirPlot {
    Vec3 point;
    double resolution=100.;
};
struct AirBinding {
    int number=0,group=0,count=1;
    Association state=Association::New;
    Vec3 point;
    const char* Hold() const {
        switch(state) {
        case Association::Merged:return "Merged return";
        case Association::Confused:return "Competing associations";
        case Association::Separating:return "Separating returns";
        default:return nullptr;
        }
    }
    std::string Describe() const {
        auto text="Track "+std::to_string(number);
        if (group) text+=" / group "+std::to_string(group)+" x"+std::to_string(count);
        if (state==Association::Reacquired) text+=" reacquired";
        return text;
    }
};

class AirTrackBook {
    struct Parent {
        int number;
        Vec3 point,velocity;
        double last,clear,resolution;
        int recheck=0;
        bool moving=false;
        Vec3 Predict(double now) const {return point+velocity*(now-last);}
    };
    std::vector<Parent> history_;
    int next_=1;
public:
    std::vector<AirBinding> Associate(double now,const std::vector<AirPlot>& plots) {
        history_.erase(std::remove_if(history_.begin(),history_.end(),
            [&](const Parent& p){return now-p.last>18.01;}),history_.end());
        const auto n=plots.size();
        std::vector<AirBinding> out(n);
        if (!n) return out;
        // Components are transitive. A chain of three overlapping returns
        // cannot be reduced to two pairs with the middle return used twice.
        std::vector<std::size_t> root(n);
        std::iota(root.begin(),root.end(),std::size_t{0});
        const auto find=[&](std::size_t i){while (root[i]!=i) i=root[i];return i;};
        struct Match {double cost;std::size_t plot,parent;};
        std::vector<Match> choices;
        for (std::size_t i=0;i<n;++i) {
            const auto& x=plots[i];
            for (std::size_t j=0;j<i;++j)
                if ((x.point-plots[j].point).Length()<std::max(x.resolution,plots[j].resolution))
                    root[find(i)]=find(j);
            for (std::size_t k=0;k<history_.size();++k) {
                const auto& p=history_[k];
                const double age=now-p.last;
                if (age<=0. || (x.point-p.point).Length()>550.*age+1200.) continue;
                const auto delta=x.point-p.Predict(now);
                const double cost=delta.Length()+.45*std::abs(delta.z);
                const double uncertainty=std::max(x.resolution,p.resolution);
                // A plane manoeuvring between scans can depart appreciably
                // from a straight-line forecast. Admit a bounded turn, but
                // prefer an accurate forecast over a coasting alternative.
                const double turn=std::min(650.,110.+42.*age);
                if (cost<=uncertainty+180.+age*(p.moving?turn:550.))
                    choices.push_back({cost+age*30.,i,k});
            }
        }
        std::stable_sort(choices.begin(),choices.end(),[](const Match& a,const Match& b){return a.cost<b.cost;});
        const auto missing=history_.size();
        std::vector<std::size_t> selected(n,missing),owner(missing,n);
        std::vector<double> cost(n);
        std::vector<bool> uncertain(n,false);
        for (const auto& c:choices) if (selected[c.plot]==missing && owner[c.parent]==n) {
            selected[c.plot]=c.parent;owner[c.parent]=c.plot;cost[c.plot]=c.cost;
        }
        // A close second choice (even a coasting parent with no new fix)
        // suspends both assignments. Never clone one parent's identity.
        for (const auto& c:choices) {
            const auto i=c.plot,j=owner[c.parent];
            if (j==i) continue;
            const double margin=std::max(40.,plots[i].resolution*.8);
            if ((selected[i]==missing || c.cost<=cost[i]+margin) && (j==n || c.cost<=cost[j]+margin)) {
                uncertain[i]=true;
                if (j!=n) uncertain[j]=true;
            }
        }
        struct Group {Vec3 sum;int first=0,size=0;};
        std::vector<Group> groups(n);
        for (std::size_t i=0;i<n;++i) {
            if (selected[i]==missing) {
                selected[i]=history_.size();
                history_.push_back({next_++,plots[i].point,{},now,now,plots[i].resolution});
            }
            auto& g=groups[find(i)];
            const int number=history_[selected[i]].number;
            if (!g.first || number<g.first) g.first=number;
            g.sum=g.sum+plots[i].point;++g.size;
        }
        for (std::size_t i=0;i<n;++i) {
            auto& p=history_[selected[i]];
            auto& b=out[i];
            const auto& g=groups[find(i)];
            b.number=p.number;b.point=plots[i].point;
            if (g.size>1 || uncertain[i]) {
                b.state=g.size>1?Association::Merged:Association::Confused;
                if (g.size>1) {b.point=g.sum/double(g.size);b.group=g.first;b.count=g.size;}
                // Coast each hypothesis independently through a short merge.
                // After a long merge restart from the group, with no old ID.
                p.point=now-p.clear<=10.01?p.Predict(now):b.point;
                if (now-p.clear>10.01) {p.velocity={};p.moving=false;}
                p.recheck=2;
            } else {
                if (p.recheck) b.state=--p.recheck?Association::Separating:Association::Reacquired;
                else if (now>p.last) b.state=Association::Tracking;
                if (now>p.last) {
                    auto v=(b.point-p.point)/(now-p.last);
                    if (v.Length()>550.) v=v.Normalized()*550.;
                    p.velocity=p.moving?p.velocity*.35+v*.65:v;p.moving=true;
                }
                p.clear=now;p.point=b.point;
            }
            p.last=now;p.resolution=plots[i].resolution;
        }
        return out;
    }
};

enum class AirZone { Uncertain, Opposing, Defended, Other };
inline AirZone ObservedZone(const CountryMap* map,bool home,const std::string& opponent,
                            const Vec3& point,double error) {
    if (!map || opponent=="rebels" || opponent.empty() || map->Def().outline.size()<3) return AirZone::Uncertain;
    const CountryBorderDef* border=nullptr;
    const double distance=map->DistanceToBorder(point.x,point.y,&border);
    if (distance<=error || !border) return AirZone::Uncertain;
    const auto& outline=map->Def().outline;
    if (mapgeo::DistToLine(outline,point.x,point.y,error)<error ||
        mapgeo::DistToSegment(point.x,point.y,outline.front().east_m,outline.front().north_m,
            outline.back().east_m,outline.back().north_m)<error) return AirZone::Uncertain;
    if (map->Inside(point.x,point.y)) return home?AirZone::Defended:AirZone::Opposing;
    // Outside a junction the closest point on two frontier segments can
    // be the same endpoint. File order or roundoff must never pick a side.
    for (const auto& other:map->Def().borders)
        if (other.neighbour!=border->neighbour &&
            mapgeo::DistToLine(other.points,point.x,point.y)<=distance+2.*error+1.e-5)
            return AirZone::Uncertain;
    if (border->neighbour=="none" || border->neighbour!=opponent) return AirZone::Other;
    return home?AirZone::Opposing:AirZone::Defended;
}
// Never retain a geographical presumption across a border or count
// it as a visual ID, a declaration or independent corroboration.
inline const char* AirspaceIntent(AirZone zone,bool established) {
    return zone==AirZone::Opposing && established?"Unidentified in opposing airspace":nullptr;
}
} // namespace simcore::airwar
