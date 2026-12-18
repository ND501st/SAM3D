#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace simcore {
// Personal counters are independent of the battery's shared kitchen and morale.
// Seconds of credited sleep and elapsed sleep are deliberately different.
struct WatchRest {
    enum class Place { Awake, Chair, Shelter };
    struct Person {
        std::string seat;
        double awake_h=0., debt_h=0., chair_s=0., shelter_s=0., credited_s=0.;
        double shift_s=0., since_s=0., cooldown_s=0.;
        double pace=1.;
        Place place=Place::Awake;
        bool Sleeping() const { return place!=Place::Awake; }
        void Wake() {
            if (!Sleeping()) return;
            place=Place::Awake;
            cooldown_s=900.;
            shift_s=0.;
        }
        void Advance(double dt,double daily,double quality) {
            if (dt<=0.) return;
            cooldown_s=std::max(0.,cooldown_s-dt);
            debt_h+=dt*daily/(24.*3600.);
            if (!Sleeping()) {
                awake_h+=dt/3600.;
                since_s+=dt;
            } else {
                const bool chair=place==Place::Chair;
                (chair ? chair_s : shelter_s)+=dt;
                // Time to settle after every interruption. An upright nap cannot
                // reset the whole night or repay the last two hours of debt.
                const double before=shift_s;
                shift_s+=dt;
                since_s=0.;
                const double credit=std::max(0.,shift_s-std::max(120.,before))*(chair ? .40 : quality);
                credited_s+=credit;
                const double floor=chair ? 2. : 0.;
                debt_h-=std::min(std::max(0.,debt_h-floor),credit/3600.);
                awake_h=std::max(0.,awake_h-credit*(chair ? 1. : 3.)/3600.);
            }
            debt_h=std::clamp(debt_h,0.,48.);
        }
    };
    std::vector<Person> people;
    Person* Get(const std::string& seat) {
        for (auto& p:people) if (p.seat==seat) return &p;
        return nullptr;
    }
    const Person* Get(const std::string& seat) const {
        for (const auto& p:people) if (p.seat==seat) return &p;
        return nullptr;
    }
    std::string Slip(const std::string& seat) const {
        const auto* p=Get(seat);
        if (!p) return {};
        return " Chair "+std::to_string(int(p->chair_s/60.))+" min, shelter "+
            std::to_string(int(p->shelter_s/60.))+" min. Sleep credited "+std::to_string(int(p->credited_s/60.))+
            " min. Owed "+std::to_string(int(p->debt_h*60.))+" min.";
    }
};
} // namespace simcore
