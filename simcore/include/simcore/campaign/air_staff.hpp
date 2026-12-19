// Air staff decisions are made on the delivered GCI board. The clock, group radius,
// readiness and channel count come from the campaign's own-air definition.
// Margins, allocation priorities and tanker compatibility are fictional game rules.
#pragma once
#include "simcore/command/own_flights.hpp"
#include "simcore/campaign/sortie_state.hpp"

namespace simcore::campaign {
class AirStaff {
    std::vector<Vec3> groups_;
    double contact_s_ = -1.;
public:
    void Update(const command::OwnAirDef& rules, const std::vector<command::GciTrack>& plots, double now_s) {
        groups_.clear();
        for (const auto& plot : plots) {
            const double age = now_s-plot.seen_s;
            const double delay = rules.gci.automated ? rules.gci.age_auto_s : rules.gci.age_manual_max_s;
            if (age < 0. || age > delay+2.*rules.gci.update_s || !plot.Hostile()) continue;
            const Vec3 at = plot.pos+plot.vel*age;
            bool grouped = false;
            for (auto& centre : groups_) if ((at-centre).HorizontalLength() < rules.duty.group_m) {
                centre = (centre+at)*.5;
                grouped = true;
                break;
            }
            if (!grouped) groups_.push_back(at);
        }
        if (groups_.empty()) contact_s_ = -1.;
        else if (contact_s_ < 0.) contact_s_ = now_s;
    }
    bool Danger(Vec3 point, double radius_m = 30000.) const {
        for (const auto& g : groups_) if ((g-point).HorizontalLength() < radius_m) return true;
        return false;
    }
    bool UnsafeLeg(Vec3 from, Vec3 to) const {
        const Vec3 leg = to-from;
        for (const auto& g : groups_) {
            const Vec3 v = g-from;
            const double t = std::clamp((v.x*leg.x+v.y*leg.y)/std::max(1.,leg.x*leg.x+leg.y*leg.y),0.,1.);
            if ((v-leg*t).HorizontalLength()<22000.) return true;
        }
        return false;
    }
    int Groups() const { return static_cast<int>(groups_.size()); }
    bool Alert(const command::OwnAirDef& rules, Vec3 base, double now_s, double taxi_s, int committed, bool night, Vec3& point) const {
        const auto& d = rules.duty;
        const int hot = (night ? d.night_pairs_r1 : d.day_pairs_r1) + (Groups()>1 ? d.warning_extra_r1 : 0);
        const int warm = night ? d.night_pairs_r2 : d.day_pairs_r2;
        if (committed >= hot+warm || contact_s_<0.) return false;
        double range = d.scramble_reach_m;
        bool found = false;
        for (const auto& g : groups_) {
            const double leg = (g-base).HorizontalLength();
            if (leg <= range) { range = leg; point = g; found = true; }
        }
        for (const auto& state : rules.readiness) if (state.state == (committed < hot ? 1 : 2))
            return found && now_s-contact_s_+taxi_s >= state.takeoff_min_s;
        return found;
    }
};
} // namespace simcore::campaign
