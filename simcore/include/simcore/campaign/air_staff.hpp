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
    // Use only the controller's delivered picture. Keep an existing dogleg
    // while it is safe, even if the opposite side becomes marginally shorter.
    bool Route(Vec3 from, Vec3 goal, SupportRoute& route) const {
        if (!UnsafeLeg(from,goal)) { route.bypass=false; return true; }
        if (route.bypass && (route.waypoint-from).HorizontalLength()>1500. &&
            !UnsafeLeg(from,route.waypoint) && !UnsafeLeg(route.waypoint,goal)) return true;
        route.bypass=false;
        Vec3 leg=goal-from;
        leg.z=0.;
        const auto axis=leg.Normalized();
        const Vec3 right{axis.y,-axis.x,0.};
        double best=leg.Length()+110000.;
        for (const auto& g : groups_) {
            Vec3 offset=from-g;
            offset.z=0.;
            // Already within the exclusion circle. Fly out before replanning.
            if (offset.Length()<22000.) {
                route.waypoint=g+(offset.Length()>1. ? offset.Normalized() : right)*31000.;
                route.bypass=true;
                return true;
            }
            for (double width : {32000.,48000.,68000.}) for (double side : {-1.,1.}) {
                const Vec3 turn=g+right*(width*side);
                const double cost=(turn-from).HorizontalLength()+(turn-goal).HorizontalLength();
                if (cost>=best || UnsafeLeg(from,turn) || UnsafeLeg(turn,goal)) continue;
                route.waypoint=turn;
                route.bypass=true;
                best=cost;
            }
        }
        return route.bypass;
    }
    bool NearestReport(Vec3 at, double within_m, Vec3& point) const {
        bool found=false;
        for (const auto& group : groups_) {
            const double distance=(group-at).HorizontalLength();
            if (distance>=within_m) continue;
            within_m=distance;
            point=group;
            found=true;
        }
        return found;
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
