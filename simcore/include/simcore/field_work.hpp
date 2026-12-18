// Games played by a working pair. All durations and bonuses are design values.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "simcore/nav/movers.hpp"

namespace simcore {
struct FieldRhythm {
    enum class Mode { None, Hammer, Lift };
    Mode mode = Mode::None;
    int matched = 0, missed = 0, run = 0;
    double phase_s = 0., span_s = 0., credit_s = 0.;
    bool tried = false, held = false;
    std::string feedback;
    bool Active() const { return mode != Mode::None; }
    bool Lift() const { return mode == Mode::Lift; }
    double Phase() const { return span_s > 0. ? phase_s / span_s : 0.; }
    void Start(bool lifting, double effort) {
        *this = {};
        mode = lifting ? Mode::Lift : Mode::Hammer;
        // Sample the slower partner once. Tempo cannot jump in mid stroke.
        span_s = (lifting ? 6. : 2.8) / std::clamp(effort, .75, 1.1);
    }
    void Judge(bool good) {
        if (tried) return;
        tried = true;
        held = false;
        if (good) {
            ++matched;
            ++run;
            credit_s += span_s * (run >= 3 ? .42 : .31);
            feedback = Lift() ? "Set together" : "Clean strike";
        } else {
            ++missed;
            run = 0;
            feedback = "Watch the next cue";
        }
    }
    void Press() {
        if (!Active() || tried || held) return;
        if (!Lift()) Judge(std::abs(Phase()-.60)<=.13);
        else if (Phase()>=.21 && Phase()<=.43) held=true;
        else Judge(false);
    }
    void Release() {
        if (held) Judge(Phase()>=.68 && Phase()<=.89);
    }
    double Step(double dt) {
        if (!Active()) return dt;
        phase_s += dt;
        if (!tried && Phase()>(Lift() ? .89 : .73)) Judge(false);
        if (phase_s>=span_s) {
            phase_s=std::fmod(phase_s,span_s);
            tried=held=false;
        }
        const double extra=std::min(credit_s,dt*.8);
        credit_s-=extra;
        return .78*dt+extra;
    }
    std::string Cue() const {
        if (tried) return feedback;
        if (!Lift()) return Phase()<.47 ? "Partner swings" : "Strike now";
        if (held) return Phase()<.68 ? "Hold together" : "Lower now";
        return Phase()<.21 ? "Partner takes hold" : Phase()<.43 ? "Lift now" : "Wait for the next lift";
    }
};

// One works lorry. The local reversing lane is owned by FieldJourney. The
// independent return leg leaves the lane free for a different machine.
struct FieldHaul {
    enum class Leg { Idle, Issue, Out, Local, Back };
    Leg leg = Leg::Idle;
    nav::Route road;
    std::string depot;
    double issue_s = 0., travel_s = 0., blocked_s = 0.;
    bool Busy() const { return leg!=Leg::Idle; }
    bool Coming() const { return leg==Leg::Issue || leg==Leg::Out; }
    bool Driving() const { return leg==Leg::Out || leg==Leg::Back; }
    void Assign(const std::string& id, nav::Route path) {
        depot=id;
        road=std::move(path);
        issue_s=150.;
        travel_s=blocked_s=0.;
        leg=Leg::Issue;
    }
    MapPoint Position(double* yaw=nullptr) const {
        const MapPoint at=nav::PointAlong(road,nav::ArcAfter(road,travel_s),yaw);
        if (yaw && leg==Leg::Back) *yaw+=3.141592653589793;
        return at;
    }
    void Return() {
        if (leg==Leg::Issue) leg=Leg::Idle;
        else if (leg==Leg::Out || leg==Leg::Local) leg=Leg::Back;
        blocked_s=0.;
    }
    void Step(double dt,bool open) {
        if (leg==Leg::Issue) {
            issue_s=std::max(0.,issue_s-dt);
            if (issue_s<=0.) leg=Leg::Out;
        } else if (Driving()) {
            if (!open) { blocked_s+=dt; return; }
            blocked_s=0.;
            if (leg==Leg::Out) {
                travel_s=std::min(road.time_s,travel_s+dt);
                if (travel_s>=road.time_s) leg=Leg::Local;
            } else {
                travel_s=std::max(0.,travel_s-dt);
                if (travel_s<=0.) leg=Leg::Idle;
            }
        }
    }
};
}  // namespace simcore
