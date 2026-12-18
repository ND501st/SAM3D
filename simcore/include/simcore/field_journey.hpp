// Field transport in the session frame. Distances, delays and handling are game estimates.
// Each vehicle comes from a road transfer point or an off-road holding place surveyed at issue.
#pragma once
#include <algorithm>
#include <cmath>
#include <queue>
#include <functional>
#include <utility>
#include <vector>
#include "simcore/crew_mobility.hpp"
#include "simcore/terrain.hpp"

namespace simcore {
struct FieldJourney {
    enum class State { Idle, Loading, Inbound, Waiting, Returning };
    State state = State::Idle;
    bool plant = false, from_road = false;
    std::vector<Vec3> route;   // from site to hand-off, including a straight final reversing leg
    std::vector<double> arc;
    double along_m = 0., load_s = 0., held_s = 0., speed_mps = 0., heading_rad = 0.;
    bool Busy() const { return state != State::Idle; }
    bool Draw() const { return Busy() && state != State::Loading; }
    bool Waiting() const { return state == State::Waiting; }
    double Cruise() const { return plant ? 3.5 : 4.8; }
    double Remaining() const {
        if (!Busy() || Waiting()) return 0.;
        const bool home = state == State::Returning;
        const double distance = home ? arc.back()-along_m : along_m;
        const double slow = home ? std::max(0.,arc[1]-along_m) : std::min(arc[1],along_m);
        return load_s + slow/1.5 + (distance-slow)/Cruise();
    }
    Vec3 Position(double d) const {
        if (route.empty()) return {};
        auto hi = std::upper_bound(arc.begin(),arc.end(),d);
        if (hi == arc.end()) return route.back();
        if (hi == arc.begin()) return route.front();
        const auto i = static_cast<std::size_t>(hi-arc.begin());
        return route[i-1]+(route[i]-route[i-1])*((d-arc[i-1])/(arc[i]-arc[i-1]));
    }
    Vec3 At() const { return Position(along_m); }
    void Recall() {
        if (state == State::Loading) state = State::Idle;
        else if (Busy()) state = State::Returning;
        speed_mps = load_s = held_s = 0.;
    }

    // A bounded grid around the surveyed approach. Edge tests also apply when
    // shortening the polyline, so no diagonal can jump a stream or wall.
    template<class Free>
    bool Plan(const Vec3& dock, const Vec3& gate, const Vec3& origin, bool heavy, bool road, Free clear) {
        if (Busy()) return false;
        auto segment = [&](Vec3 a, Vec3 b) {
            const int steps = 1 + static_cast<int>((b-a).HorizontalLength()/1.4);
            for (int i=0;i<=steps;++i) if (!clear(a+(b-a)*(double(i)/steps))) return false;
            return true;
        };
        if (!clear(origin) || !segment(dock,gate) || (origin-gate).HorizontalLength()<8.) return false;
        std::vector<Vec3> path{gate};
        if (!segment(gate,origin)) {
            constexpr int side=85, mid=side*side/2;
            auto point = [&](int id) { return gate + Vec3{4.*(id%side-side/2),4.*(id/side-side/2),0.}; };
            using Step=std::pair<double,int>;
            std::priority_queue<Step,std::vector<Step>,std::greater<Step>> todo;
            std::vector<double> costs(side*side,1.e9);
            std::vector<int> parent(side*side,-1);
            costs[mid]=0.;
            todo.push({0.,mid});
            int found=-1;
            while (!todo.empty()) {
                const int k=todo.top().second;
                todo.pop();
                const auto here=point(k);
                if ((here-origin).HorizontalLength()<6. && segment(here,origin)) { found=k; break; }
                for (int y=-1;y<=1;++y) for (int x=-1;x<=1;++x) {
                    const int id=k+x+side*y;
                    if (id<0 || id>=side*side || std::abs(id%side-k%side)>1) continue;
                    const double next=costs[k]+(x && y ? 5.657 : 4.);
                    if (costs[id]<=next) continue;
                    const auto target=point(id);
                    if (!segment(here,target)) continue;
                    costs[id]=next;
                    parent[id]=k;
                    todo.push({next+(target-origin).HorizontalLength(),id});
                }
            }
            if (found<0) return false;
            std::vector<Vec3> back{origin};
            for (int k=found;k!=mid;k=parent[k]) back.push_back(point(k));
            for (std::size_t i=back.size();i>0;) {
                std::size_t j=0;
                while (j+1<i && !segment(path.back(),back[j])) ++j;
                if ((back[j]-path.back()).HorizontalLength()>.001) path.push_back(back[j]);
                i=j;
            }
        } else path.push_back(origin);
        route={dock};
        arc={0.};
        for (const Vec3& q:path) {
            arc.push_back(arc.back()+(q-route.back()).HorizontalLength());
            route.push_back(q);
        }
        from_road=road;
        plant=heavy;
        state=State::Loading;
        along_m=arc.back();
        held_s=speed_mps=load_s=0.;
        load_s=std::max(heavy ? 95. : 22.,(heavy ? 234. : 84.)-Remaining());
        const Vec3 dir=At()-Position(along_m-1.);
        heading_rad=std::atan2(dir.x,dir.y);
        return true;
    }

    template<class Free> void Advance(double dt, Free clear) {
        if (state==State::Loading) {
            load_s=std::max(0.,load_s-dt);
            if (load_s<=0.) state=State::Inbound;
            return;
        }
        if (state!=State::Inbound && state!=State::Returning) return;
        const bool home=state==State::Returning;
        const double sign=home ? 1. : -1.;
        const double left=home ? arc.back()-along_m : along_m;
        const double ahead=std::min(left,4.);
        if (!clear(Position(along_m+sign*ahead)) || !clear(Position(along_m+sign*std::min(left,1.)))) {
            speed_mps=0.;
            held_s+=dt;
            return;
        }
        held_s=0.;
        const Vec3 dir=Position(along_m+2.)-Position(along_m-2.);
        const double delta=std::remainder(std::atan2(dir.x,dir.y)-heading_rad,6.283185307179586);
        heading_rad+=std::clamp(delta,-.7*dt,.7*dt);
        const double limit=along_m<=arc[1] || std::abs(delta)>.4 ? 1.5 : Cruise();
        speed_mps=std::min({speed_mps+1.4*dt,limit,std::sqrt(2.*left)});
        const double move=std::min(left,dt*speed_mps);
        along_m+=sign*move;
        if (left-move<.001) {
            state=home ? State::Idle : State::Waiting;
            along_m=home ? arc.back() : 0.;
            speed_mps=0.;
        }
    }
};
}  // namespace simcore
