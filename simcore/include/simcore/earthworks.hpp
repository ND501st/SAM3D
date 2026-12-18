// Campaign earthworks belong to places. All costs, ranges, clocks and factors are gameplay estimates.
// An air-war marker represents a group's places. Individual vehicles and personnel have separate local geometry.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "simcore/air_war/data.hpp"

namespace simcore {
namespace works {
enum class Design { None, Scrape, Screen, Bay, Reinforced };
struct Pattern {
    const char* name;
    double labour_h;
    int stores;
    double visible;
    double exposed;
};
inline Pattern Spec(Design kind) {
    switch (kind) {
        case Design::Scrape: return {"shallow scrape", .75, 0, .90, .86};
        case Design::Screen: return {"screened recess", 1.5, 1, .58, .82};
        case Design::Bay: return {"vehicle revetment", 3., 2, .77, .55};
        case Design::Reinforced: return {"reinforced bay", 5., 3, .52, .43};
        default: return {"open ground", 0., 0, 1., 1.};
    }
}
inline Design Choose(double remaining_h, int stores, bool equipment, bool mobile) {
    if (mobile || remaining_h<1.) return Design::None;
    if (equipment && stores>=1 && remaining_h>=2.) return Design::Screen;
    if (stores>=3 && remaining_h>=8.) return Design::Reinforced;
    if (!equipment && stores>=2 && remaining_h>=4.) return Design::Bay;
    if (stores>=1 && remaining_h>=2.) return Design::Screen;
    return Design::Scrape;
}

struct Plot {
    Vec3 point;
    Design design = Design::None;
    std::string holder;
    double hours = 0.;
    double condition = 1.;
    double report_due_h = -1.;
    bool reported_free = false;
    bool Ready() const { return design!=Design::None && hours+1e-8>=Spec(design).labour_h && condition>=.99; }
    double Progress() const { return design==Design::None ? 0. : std::min(1.,hours/Spec(design).labour_h)*condition; }
    double Concealment() const { return (1.-Spec(design).visible)*Progress(); }
    double Shield() const { return (1.-Spec(design).exposed)*Progress(); }
};

// A detached labour section spends its own finite stores. No draws from the fuel or missile account.
struct Section {
    int stock = 4;
    int finished = 0;
    int plot = -1;
    double settled_h = 0.;
    Vec3 last;
    bool stationed = false;
    double Rate() const { return 1.+.04*std::min(3,finished); }
};
struct Register {
    std::vector<Plot> plots;
    std::vector<Section> teams;
    // A handover note is a hint. Only an inspection at the site can confirm availability.
    int Offered(const Vec3& point,double radius) const {
        int result=-1;
        for (std::size_t j=0;j<plots.size();++j) {
            const auto& p=plots[j];
            if (!p.reported_free) continue;
            const double d=(p.point-point).HorizontalLength();
            if (d<=radius) { result=static_cast<int>(j); radius=d; }
        }
        return result;
    }
    void Release(std::size_t i,double now) {
        auto& team=teams[i];
        if (team.plot>=0) {
            auto& p=plots[static_cast<std::size_t>(team.plot)];
            p.holder.clear();
            p.report_due_h=now+.5;
        }
        team.plot=-1;
        team.stationed=false;
    }
    void Mail(double now) {
        for (auto& p:plots) if (p.report_due_h>=0. && now>=p.report_due_h) {
            p.reported_free=p.holder.empty() && p.Ready();
            p.report_due_h=-1.;
        }
    }
    // Every step first releases departures, then assigns arrivals in stable theatre order.
    void Inspect(std::size_t i,const Vec3& point,bool halted,double now) {
        auto& team=teams[i];
        if (!halted || (team.stationed && (team.last-point).HorizontalLength()>15.)) Release(i,now);
        if (halted && !team.stationed) {
            team.stationed=true;
            team.last=point;
            team.settled_h=now;
        }
    }
    const Plot* Work(std::size_t i,const std::string& id,double now,double dt,Design request,bool labour) {
        auto& team=teams[i];
        if (!team.stationed || now-team.settled_h<.25) return nullptr;
        if (team.plot<0) {
            for (std::size_t j=0;j<plots.size();++j) {
                auto& p=plots[j];
                if ((p.point-team.last).HorizontalLength()>15.) continue;
                if (!p.holder.empty()) return nullptr;
                team.plot=static_cast<int>(j);
                p.holder=id;
                p.report_due_h=now+.5;
                break;
            }
        }
        if (team.plot<0) {
            if (!labour || request==Design::None || Spec(request).stores>team.stock) return nullptr;
            team.stock-=Spec(request).stores;
            team.plot=static_cast<int>(plots.size());
            plots.push_back({team.last,request,id});
        }
        auto& p=plots[static_cast<std::size_t>(team.plot)];
        if (labour && request!=Design::None && !p.Ready()) {
            if (p.condition<.99) p.condition=std::min(1.,p.condition+dt*team.Rate()*.5);
            else {
                p.hours=std::min(Spec(p.design).labour_h,p.hours+dt*team.Rate());
                if (p.Ready()) ++team.finished;
            }
        }
        return &p;
    }
};
}  // namespace works
}  // namespace simcore
