// Game estimates for the hourly ground model. All positions are theatre ENU.
#pragma once
#include <cmath>
#include <unordered_map>
#include "simcore/ground_war/hull.hpp"

namespace simcore::groundwar {

struct FieldState {
    Vec3 rally;
    std::string anchor;
    int retired_axis=-1, site=-1, tours=0, handovers=0, victories=0, abandoned=0;
    int separated=0, located=0, present=0, surrendered=0;
    bool destroyed=false;
    double muster=0., work=1., command=1., flow=1., industry=1., camp=1.;
    double initial_people=0., replacements=.20, restored=0., damage=0.;
    double retired_h=-1., request_h=-1., last_turn=0., fatigue=0., delay=0., rebuild_h=0.;
    bool site_known=false, ready=true, cut=false, gathered=false, released=false, retiring=false;
    std::vector<double> equipment;
};

// Immutable firing positions for an hour. Keep indices, never pointers into
// the vehicle vectors, which can grow when a replacement is issued.
class FieldScreen {
public:
    struct Post {Vec3 pos;std::size_t formation,slot;bool armed;};
private:
    using Grid=std::unordered_map<long long,std::vector<Post>>;
    Grid grid_[2];
    static int Cell(double metres) {return static_cast<int>(std::floor(metres/3000.));}
    static long long Key(int x,int y) {return static_cast<long long>(x)*1000000+y;}
public:
    void Build(const std::vector<std::vector<Hull>>& fleets,bool pockets=false) {
        for (auto& cells:grid_) cells.clear();
        for (const auto& fleet:fleets) for (const auto& v:fleet) {
            if (!v.Operational() || v.holding<0 || (!pockets && (v.isolated_h || v.joining))) continue;
            grid_[v.enemy?1:0][Key(Cell(v.pos.x),Cell(v.pos.y))].push_back(
                {v.pos,v.formation,static_cast<std::size_t>(v.slot),v.ammo>=3.});
        }
    }
    template<class Allowed>
    const Post* Closest(bool enemy,Vec3 p,double radius,Allowed allowed) const {
        const auto& cells=grid_[enemy?0:1];
        const Post* best=nullptr;
        double r2=radius*radius;
        for (int x=Cell(p.x-radius);x<=Cell(p.x+radius);++x) {
            for (int y=Cell(p.y-radius);y<=Cell(p.y+radius);++y) {
                const auto bucket=cells.find(Key(x,y));
                if (bucket==cells.end()) continue;
                for (const auto& post:bucket->second) {
                    const auto d=post.pos-p;
                    const double d2=d.x*d.x+d.y*d.y;
                    if (d2>=r2 || !allowed(post)) continue;
                    best=&post;r2=d2;
                }
            }
        }
        return best;
    }
    bool Occupied(bool enemy,Vec3 p) const {
        return Closest(enemy,p,550.,[](const Post&){return true;})!=nullptr;
    }
};

} // namespace simcore::groundwar
