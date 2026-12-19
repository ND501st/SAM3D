// simcore/engagement.hpp — gameplay-level sensors and engagement outcome.
//
// This is deliberately NOT a physics model of radars or missiles. It decides, from
// the console's state and simple geometry, what the operators would see and whether
// an engagement succeeds, using transparent, tunable game-balance numbers kept in
// data/gameplay/<system>.json:
//
//   * Search radar picture: contacts inside the selected range scale, with line of
//     sight, and either above the clutter height or with MTI on (within its range).
//   * Tracking radar: locks when its acquisition mode is on and the operator has put
//     the azimuth line and range gate on a target, and (with an elevation search) the
//     antenna's beam is on it in elevation: during target designation the antenna scans
//     the search beam the target was found in, otherwise it points where the elevation
//     wheel is. TV tracking locks when its mode is
//     on and the target is inside the lens's field of view. Once locked it follows the
//     target (drives the wheels) until line of sight, altitude, crossing rate or the
//     equipment breaks the lock. It sets the console's capture / too-low / zone inputs.
//   * Crew aiming: each wheel has its own seat (azimuth, elevation, range); the crew
//     member in that seat turns it onto the nearest search-radar contact (or the
//     plotting-board track when the radars are off); elevation by the TV, or by the
//     elevation-search indicator once the target shows on it.
//   * Outcome: a launch starts a shot with a flight time from the game's pacing speed.
//     Guidance is by command from the ground, so losing the track loses the missile.
//     At the end, the chance of a hit is the product of plain factors — target class,
//     tracking method, in the zone at launch, target manoeuvre, crew mistakes — and one
//     draw from the scenario's random stream decides it. The debrief shows every factor.
//
//   * Heading: azimuths the crew sees and sets are in the vehicle's heading-reference frame
//     (a gyro half-compass, ConsoleData::orientation). It follows the hull's turns but only
//     knows north once the crew has oriented it; until then the picture is rotated by its
//     error, and designations given in true azimuth (the plotting board) point wrong.
//     Without an orientation block the frame is true north.
//   * IFF: an interrogation makes friendly aircraft reply on the search scope.
//   * Manual TV tracking (tuning "tv" group): the TV channel follows the wheels. The target must stay inside the lens
//     field around them; NPC seats follow it with a lag, the player turns the wheels; a masked target is carried on in
//     memory; the mean aim error over a flight costs hit chance.
//
// With an EmSensorLink (em_link.hpp; the scenario's "em" block) the search picture and the radar lock come from
// the electromagnetic layer instead of the rules above: the search scope shows the search radar's tracks, and
// the tracking radar is pointed at the wheels' designation and locks on a detected echo in its beam and gate.
// TV tracking, IFF, the zone lamps and the outcome stay as described.
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "simcore/acmi.hpp"
#include "simcore/console_data.hpp"
#include "simcore/crew_callouts.hpp"
#include "simcore/crew_knowledge.hpp"
#include "simcore/debrief.hpp"
#include "simcore/em_link.hpp"
#include "simcore/em/optical.hpp"
#include "simcore/c2_sources.hpp"
#include "simcore/checks.hpp"
#include "simcore/group_designation.hpp"
#include "simcore/kill_assessment.hpp"
#include "simcore/orientation.hpp"
#include "simcore/pu12.hpp"
#include "simcore/radar.hpp"
#include "simcore/world.hpp"

namespace simcore {

// Game-balance numbers. Every field is loaded from data/gameplay/<system>.json.
// Where a vehicle's search antenna stands (above sea level): `antenna_height_m` over the ground under the vehicle at
// `position` (ENU; its east and north), the same rule for the player's vehicle (EngagementModel::Measure) and the
// battery's other launchers (battery_fire.hpp); with no height (0), the vehicle's own point.
inline double SearchAntennaAltitude(const Terrain& terrain, const LocalFrame& frame, const Vec3& position, double antenna_height_m) {
    return antenna_height_m > 0.0 ? terrain.HeightAt(position.x, position.y) + antenna_height_m : frame.AltitudeOf(position);
}

// The search radar's detection limit at `agl_m` over the ground round `position`, as the crew draws it on the working
// map (voenizdat_osa_1991 pp. 240-245, "the SOC's detection limits"): on each of `bearings` bearings from north, the
// farthest range up to `reach_m`, stepping in by `step_m`, at which the antenna sees a target that high over the ground
// there (over the ground, the woods and the buildings, radar.hpp HasLineOfSight): where a target coming in is first seen.
// A bearing with nothing in sight within reach gives the antenna's own place.
inline std::vector<Vec3> SearchDetectionRing(const Terrain& terrain, const LocalFrame& frame, const Vec3& position, double antenna_height_m,
                                             double agl_m, double reach_m, int bearings = 36, double step_m = 500.0) {
    std::vector<Vec3> ring;
    if (bearings < 3 || !(reach_m > 0.0) || !(step_m > 0.0)) return ring;
    const double from_alt = SearchAntennaAltitude(terrain, frame, position, antenna_height_m);
    for (int b = 0; b < bearings; ++b) {
        const double az = 6.283185307179586 * static_cast<double>(b) / static_cast<double>(bearings);
        const double se = std::sin(az), ce = std::cos(az);
        double found = 0.0;
        for (double r = reach_m; r > 0.0; r -= step_m) {
            const Vec3 at{position.x + se * r, position.y + ce * r, 0.0};
            if (HasLineOfSight(terrain, position, from_alt, at, terrain.HeightAt(at.x, at.y) + agl_m, 200.0)) {
                found = r;
                break;
            }
        }
        ring.push_back(Vec3{position.x + se * found, position.y + ce * found, 0.0});
    }
    return ring;
}

// Whether a search antenna there sees `target` over the ground, the woods and the buildings (radar.hpp HasLineOfSight,
// sampled every 100 m, the footprints between the samples at their own spacing).
inline bool SearchAntennaSees(const Terrain& terrain, const LocalFrame& frame, const Vec3& position, double antenna_height_m,
                              const Vec3& target) {
    return HasLineOfSight(terrain, position, SearchAntennaAltitude(terrain, frame, position, antenna_height_m), target,
                          frame.AltitudeOf(target), 100.0);
}

struct EngagementTuning {
    std::string system_id;
    // Firing zone, for the ЦЕЛЬ В ЗОНЕ / ВНИМАНИЕ lamps and the outcome's zone factor.
    double zone_min_range_m = 0.0;
    double zone_max_range_m = 0.0;
    double zone_min_alt_m = 0.0;
    double zone_max_alt_m = 0.0;
    double zone_warning_s = 0.0;
    // Firing zones by approach and speed (optional: without them the box above is the zone for every target).
    // The box's range limits are the head-on zone's; an altitude band applies up to its speed.
    struct SpeedBand {
        double max_speed_mps = 0.0;
        double min_alt_m = 0.0;
        double max_alt_m = 0.0;
        double max_parameter_m = 0.0;  // crossing parameter: how far the target's course passes from the unit (0 = no limit)
    };
    bool has_zones = false;
    std::vector<SpeedBand> head_on;  // ascending speed
    SpeedBand pursuit;               // a receding target
    double pursuit_max_range_m = 0.0;
    double pursuit_range_loss_s = 0.0;  // the receding edge comes in by this many metres per m/s of target speed
    // Head-on: the slant parameter (the distance from the unit to the target's course, through its height) at most
    // max_slant_parameter_m less slant_parameter_loss_s metres per m/s of target speed (0: not checked).
    double max_slant_parameter_m = 0.0;
    double slant_parameter_loss_s = 0.0;
    // The crews' far edge of the launch zone head-on: the target's range at launch, by its height (points of height AGL
    // m, range m; linear between them, flat beyond), for targets up to launch_split_speed_mps and for faster ones.
    bool has_launch_ranges = false;
    double launch_split_speed_mps = 0.0;
    std::vector<std::pair<double, double>> launch_range_slow;
    std::vector<std::pair<double, double>> launch_range_fast;
    SpeedBand optical;               // slow or hovering targets close to the ground ("F"); needs its own range
    double optical_min_range_m = 0.0;
    double optical_max_range_m = 0.0;
    // Guidance methods, chosen by the target's height, elevation and speed (optional).
    bool has_methods = false;
    double low_target_elevation_deg = 0.0;  // below it a low target needs a low-target method
    double gorka_max_agl_m = 0.0;           // the zoom-climb method is used at or below this height
    // Under the threat of anti-radiation missiles (optional "arm"): the range at which the tracking transmitter's high
    // voltage goes on, for the missile to meet the target at the near or the far edge of the zone, by the target's
    // speed (voenizdat_osa_1991 Table 7.3).
    bool has_arm_table = false;
    double arm_split_speed_mps = 300.0;
    double arm_track_on_slow_near_m = 0.0;
    double arm_track_on_slow_far_m = 0.0;
    double arm_track_on_fast_near_m = 0.0;
    double arm_track_on_fast_far_m = 0.0;
    // Manual TV tracking (optional): the TV channel follows the wheels. Without it the servo drives the wheels onto the
    // target by itself once the TV has locked.
    bool has_tv_manual = false;
    double tv_reticle_deg = 0.0;          // the crosshair: aim error is counted in reticles
    double tv_npc_delay_s = 0.0;          // how far behind the target an NPC operator's wheel is
    double tv_memory_s = 0.0;             // a masked target is carried on at the last rates for this long
    double tv_error_penalty = 0.0;        // loss of hit chance per reticle of mean aim error during the flight
    double tv_error_factor_min = 1.0;
    // Range judged from the target's size in the TV picture (roadmap 6.6; optional): the span of each target class
    // (metres, "default" required), how far off the crew's judgement of its size in thousandths is (a fraction, one
    // draw per target), and the smallest span in thousandths they can judge at all.
    std::map<std::string, double> tv_span_m;
    double tv_size_error = 0.0;
    double tv_size_min_mils = 0.0;
    // Search radar.
    double clutter_altitude_m = 0.0;
    // Its antenna's height over the ground under the vehicle, for the line of sight (search.antenna_height_m, as
    // data/em/<system>.json gives the radar's). 0: from the vehicle's own point (a tuning built by hand).
    double search_antenna_height_m = 0.0;
    // The search radar's reach by target height for the working map's detection limits (points of height AGL m, range m;
    // linear between them, flat beyond; empty: none drawn). Not used for detection itself.
    std::vector<std::pair<double, double>> search_detection_m;
    // Tracking.
    double az_tolerance_deg = 0.0;
    double range_gate_m = 0.0;
    double lock_time_s = 0.0;
    double track_min_altitude_m = 0.0;
    double track_clutter_altitude_m = 0.0;  // below it the tracking radar needs СДЦ to hold a target (0 = never)
    double tv_max_range_m = 0.0;
    double max_angular_rate_deg_s = 0.0;
    // With the EM layer: the auto-capture circuit takes the lock once the tracking radar has echoed on `hits` of its
    // last `looks` looks (em_link.hpp).
    int em_capture_looks = 40;
    int em_capture_hits = 22;
    // Crew aiming: the crew role (console station) that turns each wheel.
    std::string aim_az_role;
    std::string aim_el_role;
    std::string aim_range_role;
    double aim_az_rate_deg_s = 0.0;
    double aim_el_rate_deg_s = 0.0;
    double aim_range_rate_mps = 0.0;
    double plotting_board_range_m = 0.0;
    // The TV search on a designation (radars silent): the azimuth sector swept each side of it, and the elevation bars
    // (one field height apart) swept in turn. 0 = none: the wheels sit on the designation.
    double tv_search_half_deg = 0.0;
    int tv_search_bars = 1;
    // Missile pacing (not a flight model): the missile flies along the line of sight at its average speed.
    double missile_average_speed_mps = 0.0;
    double missile_max_flight_time_s = 0.0;
    // Outcome.
    std::map<std::string, double> hit_chance;  // by target class; "default" required
    double tv_factor = 1.0;
    double outside_zone_factor = 1.0;
    double manoeuvre_penalty_per_deg_s = 0.0;
    double manoeuvre_factor_min = 1.0;
    double deviation_penalty = 0.0;
    double deviation_factor_min = 1.0;
    // By guidance method (its short name: "T/T", "Gorka", "F", "N"); a method without one gets 1.
    std::map<std::string, double> method_factor;
    // A missile launched with no range known and ПОМЕХА off: the fuse is armed by range, and there is none (1 = no effect).
    double no_range_fuse_factor = 1.0;
    // The small-target mode (МЦ; the console's track.small_target_control): a target slower than small_target_below_mps
    // met with the mode off gets small_target_off_factor; a faster one met with it on, small_target_fast_on_factor.
    double small_target_below_mps = 100.0;
    double small_target_off_factor = 1.0;
    double small_target_fast_on_factor = 1.0;
    // Faults in the guidance (the console's inputs a scenario or the instructor sets): each one set at the meeting
    // multiplies the chance by its factor (outcome.fault_factors: K3 the fuse never armed, K1 and K2 no commands, ...).
    std::vector<std::pair<std::string, double>> fault_factors;
    // The manoeuvre counts over the last manoeuvre_window_s before the missile's arrival only (roadmap B4,
    // docs/air_battle/04_REACTIONS.md 6.3: a pull in the last seconds gains most, a break flown at launch little).
    // 0: over the whole flight (as before).
    double manoeuvre_window_s = 0.0;
    // Chance of a hit against a low target, as a factor on the class's chance: points (height AGL m, factor), ascending.
    // By class; "default" is used for a class without its own.
    std::map<std::string, std::vector<std::pair<double, double>>> low_altitude;
    // The crew judging a shot's result from its instruments' signs (kill_assessment.hpp; "kill_assessment"), and picking
    // an aircraft in a group the post designated by its centre and a rule (group_designation.hpp; "group"). Without the
    // blocks, these defaults.
    KillAssessmentTuning kill;
    GroupTuning group;

    double MethodFactor(const char* method) const {
        const auto it = method_factor.find(method);
        return it != method_factor.end() ? it->second : 1.0;
    }

    double HitChanceFor(const std::string& target_class) const {
        const auto it = hit_chance.find(target_class);
        return it != hit_chance.end() ? it->second : hit_chance.at("default");
    }

    // The low-altitude factor for a class at a height above the ground: linear between the points, flat beyond them.
    double LowAltitudeFactor(const std::string& target_class, double agl_m) const {
        auto it = low_altitude.find(target_class);
        if (it == low_altitude.end()) it = low_altitude.find("default");
        if (it == low_altitude.end() || it->second.empty()) return 1.0;
        const std::vector<std::pair<double, double>>& pts = it->second;
        if (agl_m <= pts.front().first) return pts.front().second;
        for (std::size_t i = 1; i < pts.size(); ++i) {
            if (agl_m <= pts[i].first) {
                const double f = (agl_m - pts[i - 1].first) / (pts[i].first - pts[i - 1].first);
                return pts[i - 1].second + f * (pts[i].second - pts[i - 1].second);
            }
        }
        return pts.back().second;
    }

    enum class ZoneKind { None, HeadOn, Pursuit, Optical };
    static const char* ToString(ZoneKind k) {
        switch (k) {
            case ZoneKind::None: return "none";
            case ZoneKind::HeadOn: return "head-on";
            case ZoneKind::Pursuit: return "pursuit";
            case ZoneKind::Optical: return "optical";
        }
        return "?";
    }

    // Which firing zone a target is in (None = outside them all). `closing_mps` > 0 means it is coming toward the unit.
    // `parameter_m`: the crossing parameter, checked against a head-on band's limit (< 0: not known, not checked).
    ZoneKind ZoneFor(double range_m, double agl_m, double speed_mps, double closing_mps, double parameter_m = -1.0) const {
        if (!has_zones) {
            const bool in = range_m >= zone_min_range_m && range_m <= zone_max_range_m && agl_m >= zone_min_alt_m &&
                            agl_m <= zone_max_alt_m;
            return in ? ZoneKind::HeadOn : ZoneKind::None;
        }
        if (speed_mps <= optical.max_speed_mps && range_m >= optical_min_range_m && range_m <= optical_max_range_m &&
            agl_m >= optical.min_alt_m && agl_m <= optical.max_alt_m) {
            return ZoneKind::Optical;
        }
        if (closing_mps > 0.0) {
            if (range_m < zone_min_range_m || range_m > zone_max_range_m) return ZoneKind::None;
            for (const SpeedBand& b : head_on) {
                if (speed_mps <= b.max_speed_mps) {
                    if (b.max_parameter_m > 0.0 && parameter_m > b.max_parameter_m) return ZoneKind::None;
                    if (max_slant_parameter_m > 0.0 && parameter_m >= 0.0 &&
                        std::hypot(parameter_m, agl_m) > max_slant_parameter_m - slant_parameter_loss_s * speed_mps) {
                        return ZoneKind::None;
                    }
                    return agl_m >= b.min_alt_m && agl_m <= b.max_alt_m ? ZoneKind::HeadOn : ZoneKind::None;
                }
            }
            return ZoneKind::None;
        }
        const double pursuit_edge_m = pursuit_max_range_m - pursuit_range_loss_s * speed_mps;
        const bool in = speed_mps <= pursuit.max_speed_mps && range_m >= zone_min_range_m && range_m <= pursuit_edge_m &&
                        agl_m >= pursuit.min_alt_m && agl_m <= pursuit.max_alt_m;
        return in ? ZoneKind::Pursuit : ZoneKind::None;
    }

    // Where the missile meets the target (voenizdat_osa_1991 p122-123: the fire-control computer takes the target as
    // flying on straight at its speed; p129: the missile's flight time to the zone's far edge): the missile flies along
    // the line of sight at its average speed. `rel` is the target from the unit (ENU m). ok false: it can't catch it.
    struct Meeting {
        bool ok = false;
        double time_s = 0.0;       // from the launch
        double range_m = 0.0;      // slant range to the meeting point
        double height_m = 0.0;     // the target's height above the ground there (the ground taken as level)
        double closing_mps = 0.0;  // > 0: the target still approaching there (before its course's nearest point)
    };
    Meeting MeetingFor(const Vec3& rel, const Vec3& velocity, double agl_m) const {
        Meeting m;
        const double vm = missile_average_speed_mps;
        if (!(vm > 0.0)) return m;
        // |rel + velocity t| = vm t:  (v.v - vm^2) t^2 + 2 (rel.v) t + rel.rel = 0, the smallest positive root.
        const double a = Dot(velocity, velocity) - vm * vm;
        const double b = 2.0 * Dot(rel, velocity);
        const double c = Dot(rel, rel);
        double t = -1.0;
        if (std::fabs(a) < 1e-9) {
            if (b < 0.0) t = -c / b;
        } else {
            const double disc = b * b - 4.0 * a * c;
            if (disc >= 0.0) {
                const double sq = std::sqrt(disc);
                const double r1 = (-b - sq) / (2.0 * a);
                const double r2 = (-b + sq) / (2.0 * a);
                const double lo = std::fmin(r1, r2);
                const double hi = std::fmax(r1, r2);
                t = lo > 0.0 ? lo : hi;
            }
        }
        if (!(t > 0.0)) return m;
        const Vec3 at = rel + velocity * t;
        m.ok = true;
        m.time_s = t;
        m.range_m = at.Length();
        m.height_m = agl_m + velocity.z * t;
        m.closing_mps = m.range_m > 1.0 ? -Dot(velocity, at / m.range_m) : 0.0;
        return m;
    }

    // The crews' far edge of the launch zone head-on for a target at this height and speed (0: no table).
    double LaunchRangeFor(double agl_m, double speed_mps) const {
        if (!has_launch_ranges) return 0.0;
        return Interpolate(speed_mps <= launch_split_speed_mps ? launch_range_slow : launch_range_fast, agl_m);
    }

    // The launch zone (voenizdat_osa_1991 p14: the targets that, when a missile goes, meet it inside the zone; the
    // computer's ЦЕЛЬ В ЗОНЕ, p121-129): the zone the meeting point is in, within the missile's flight time; head-on also
    // the target's range at most the crews' far edge for its height and speed (p257, Table 7.1), which carries the
    // computer's own speed functions that the book doesn't print.
    ZoneKind LaunchZoneFor(const Vec3& rel, const Vec3& velocity, double agl_m) const {
        const Meeting m = MeetingFor(rel, velocity, agl_m);
        if (!m.ok || (missile_max_flight_time_s > 0.0 && m.time_s > missile_max_flight_time_s)) return ZoneKind::None;
        const double speed = velocity.Length();
        const double vh = std::hypot(velocity.x, velocity.y);
        const double parameter = vh > 1.0 ? std::fabs(rel.x * velocity.y - rel.y * velocity.x) / vh : std::hypot(rel.x, rel.y);
        const ZoneKind k = ZoneFor(m.range_m, m.height_m, speed, m.closing_mps, parameter);
        if (k == ZoneKind::HeadOn && has_launch_ranges && rel.Length() > LaunchRangeFor(agl_m, speed)) return ZoneKind::None;
        return k;
    }

    // ВНИМАНИЕ (voenizdat_osa_1991 p121, p129, eq. 2.24): the launch zone, or an approaching target within the zone's far
    // edge plus the missile's flight time to it and the warning time at its speed over the ground:
    // range <= Rmax + (Rmax / vm + warning) x Vground (10.3 km + 36 s x Vground on the Osa).
    bool AttentionFor(const Vec3& rel, const Vec3& velocity, double agl_m) const {
        if (LaunchZoneFor(rel, velocity, agl_m) != ZoneKind::None) return true;
        const double range = rel.Length();
        if (range < 1.0 || !(missile_average_speed_mps > 0.0) || -Dot(velocity, rel / range) <= 0.0) return false;
        const double vh = std::hypot(velocity.x, velocity.y);
        return range <= zone_max_range_m + (zone_max_range_m / missile_average_speed_mps + zone_warning_s) * vh;
    }

    // Piecewise linear through (x, y) points in ascending x, flat beyond the ends.
    static double Interpolate(const std::vector<std::pair<double, double>>& pts, double x) {
        if (pts.empty()) return 0.0;
        if (x <= pts.front().first) return pts.front().second;
        for (std::size_t i = 1; i < pts.size(); ++i) {
            if (x <= pts[i].first) {
                const double f = (x - pts[i - 1].first) / (pts[i].first - pts[i - 1].first);
                return pts[i - 1].second + f * (pts[i].second - pts[i - 1].second);
            }
        }
        return pts.back().second;
    }

    enum class GuidanceMethod { ThreePoint, ZoomClimb, Optical, Jammer };
    static const char* ToString(GuidanceMethod m) {
        switch (m) {
            case GuidanceMethod::ThreePoint: return "T/T";
            case GuidanceMethod::ZoomClimb: return "Gorka";
            case GuidanceMethod::Optical: return "F";
            case GuidanceMethod::Jammer: return "N";
        }
        return "?";
    }

    // The guidance method the system picks: the optical one for slow or hovering targets near the ground (the crew
    // doesn't use ПОМЕХА there), method Н when the ПОМЕХА switch is on (firing at a jammer, or with the range tracked
    // by hand), the zoom climb for fast low targets below the elevation limit, otherwise the ordinary one.
    GuidanceMethod MethodFor(double agl_m, double elevation_deg, double speed_mps, bool jam_switch = false) const {
        if (!has_methods) return GuidanceMethod::ThreePoint;
        if (has_zones && speed_mps <= optical.max_speed_mps && agl_m <= optical.max_alt_m) return GuidanceMethod::Optical;
        if (jam_switch) return GuidanceMethod::Jammer;
        if (elevation_deg < low_target_elevation_deg && agl_m <= gorka_max_agl_m) return GuidanceMethod::ZoomClimb;
        return GuidanceMethod::ThreePoint;
    }
};

namespace detail {

class TuningLoader : public ConsoleLoader {
public:
    bool LoadTuning(const json::Value& root, EngagementTuning& t) {
        if (!Keys(root, "", {"system_id", "status", "notes", "zone", "zones", "methods", "tv", "arm", "search", "track", "aim", "missile", "outcome",
                             "kill_assessment", "group"}) ||
            !RequireString(root, "", "system_id", t.system_id)) {
            return false;
        }
        std::string status;
        if (!RequireString(root, "", "status", status)) return false;
        const json::Value* g = nullptr;
        if (!Group(root, "zone", {"min_range_m", "max_range_m", "min_altitude_m", "max_altitude_m", "warning_s"}, g) ||
            !Num(*g, "zone", "min_range_m", t.zone_min_range_m, 0.0) ||
            !Num(*g, "zone", "max_range_m", t.zone_max_range_m, t.zone_min_range_m + 1.0) ||
            !Num(*g, "zone", "min_altitude_m", t.zone_min_alt_m, 0.0) ||
            !Num(*g, "zone", "max_altitude_m", t.zone_max_alt_m, t.zone_min_alt_m + 1.0) ||
            !Num(*g, "zone", "warning_s", t.zone_warning_s, 0.0)) {
            return false;
        }
        if (root.Find("zones") != nullptr && !LoadZones(root, t)) return false;
        if (root.Find("tv") != nullptr) {
            if (!Group(root, "tv", {"reticle_deg", "npc_delay_s", "memory_s", "error_penalty_per_reticle", "error_factor_min",
                                    "span_m", "size_error", "size_min_mils"}, g) ||
                !Num(*g, "tv", "reticle_deg", t.tv_reticle_deg, 0.01) || !Num(*g, "tv", "npc_delay_s", t.tv_npc_delay_s, 0.0) ||
                !Num(*g, "tv", "memory_s", t.tv_memory_s, 0.0) ||
                !Num(*g, "tv", "error_penalty_per_reticle", t.tv_error_penalty, 0.0) ||
                !Num(*g, "tv", "error_factor_min", t.tv_error_factor_min, 0.0)) {
                return false;
            }
            if (t.tv_error_factor_min > 1.0) return Fail("tv.error_factor_min", "must be from 0 to 1");
            if (const json::Value* sp = g->Find("span_m")) {
                if (!sp->Is(json::Type::Object)) return Fail("tv.span_m", "expected an object of class: metres");
                for (std::size_t i = 0; i < sp->keys.size(); ++i) {
                    if (!sp->items[i].Is(json::Type::Number) || !(sp->items[i].number > 0.0)) {
                        return Fail(Join("tv.span_m", sp->keys[i]), "expected metres > 0");
                    }
                    t.tv_span_m[sp->keys[i]] = sp->items[i].number;
                }
                if (t.tv_span_m.count("default") == 0) return Fail("tv.span_m", "needs a \"default\" entry");
                if (!Num(*g, "tv", "size_error", t.tv_size_error, 0.0) || !Num(*g, "tv", "size_min_mils", t.tv_size_min_mils, 0.0)) {
                    return false;
                }
            }
            t.has_tv_manual = true;
        }
        if (root.Find("methods") != nullptr) {
            if (!Group(root, "methods", {"low_target_elevation_deg", "gorka_max_agl_m"}, g) ||
                !Num(*g, "methods", "low_target_elevation_deg", t.low_target_elevation_deg, 0.0) ||
                !Num(*g, "methods", "gorka_max_agl_m", t.gorka_max_agl_m, 0.0)) {
                return false;
            }
            t.has_methods = true;
        }
        if (root.Find("arm") != nullptr) {
            if (!Group(root, "arm", {"split_speed_mps", "slow_near_km", "slow_far_km", "fast_near_km", "fast_far_km"}, g) ||
                !Num(*g, "arm", "split_speed_mps", t.arm_split_speed_mps, 1.0) ||
                !Num(*g, "arm", "slow_near_km", t.arm_track_on_slow_near_m, 0.1) || !Num(*g, "arm", "slow_far_km", t.arm_track_on_slow_far_m, 0.1) ||
                !Num(*g, "arm", "fast_near_km", t.arm_track_on_fast_near_m, 0.1) || !Num(*g, "arm", "fast_far_km", t.arm_track_on_fast_far_m, 0.1)) {
                return false;
            }
            for (double* m : {&t.arm_track_on_slow_near_m, &t.arm_track_on_slow_far_m, &t.arm_track_on_fast_near_m, &t.arm_track_on_fast_far_m}) {
                *m *= 1000.0;
            }
            t.has_arm_table = true;
        }
        if (!Group(root, "search", {"clutter_altitude_m", "antenna_height_m", "detection_m"}, g) ||
            !Num(*g, "search", "clutter_altitude_m", t.clutter_altitude_m, 0.0) ||
            !OptionalNumber(*g, "search", "antenna_height_m", t.search_antenna_height_m) ||
            (g->Find("detection_m") != nullptr && !LoadPoints(*g, "search.detection_m", "detection_m", t.search_detection_m))) {
            return false;
        }
        if (t.search_antenna_height_m < 0.0) return Fail("search.antenna_height_m", "must be >= 0");
        if (!Group(root, "track",
                   {"az_tolerance_deg", "range_gate_m", "lock_time_s", "min_altitude_m", "clutter_altitude_m",
                    "tv_max_range_m", "max_angular_rate_deg_s", "em_capture_looks", "em_capture_hits"},
                   g) ||
            !Num(*g, "track", "az_tolerance_deg", t.az_tolerance_deg, 0.01) ||
            !Num(*g, "track", "range_gate_m", t.range_gate_m, 1.0) ||
            !Num(*g, "track", "lock_time_s", t.lock_time_s, 0.0) ||
            !Num(*g, "track", "min_altitude_m", t.track_min_altitude_m, 0.0) ||
            !OptionalNumber(*g, "track", "clutter_altitude_m", t.track_clutter_altitude_m) ||
            !Num(*g, "track", "tv_max_range_m", t.tv_max_range_m, 1.0) ||
            !Num(*g, "track", "max_angular_rate_deg_s", t.max_angular_rate_deg_s, 0.1) ||
            !OptionalInt(*g, "track", "em_capture_looks", t.em_capture_looks) ||
            !OptionalInt(*g, "track", "em_capture_hits", t.em_capture_hits)) {
            return false;
        }
        if (t.em_capture_looks < 1) return Fail("track.em_capture_looks", "must be >= 1");
        if (t.em_capture_hits < 1 || t.em_capture_hits > t.em_capture_looks) {
            return Fail("track.em_capture_hits", "must be from 1 to em_capture_looks");
        }
        if (!Group(root, "aim", {"azimuth_role", "elevation_role", "range_role", "az_rate_deg_s", "el_rate_deg_s",
                                 "range_rate_mps", "plotting_board_range_m", "tv_search_half_deg", "tv_search_bars"},
                   g) ||
            !RequireString(*g, "aim", "azimuth_role", t.aim_az_role) ||
            !RequireString(*g, "aim", "elevation_role", t.aim_el_role) ||
            !RequireString(*g, "aim", "range_role", t.aim_range_role) ||
            !Num(*g, "aim", "az_rate_deg_s", t.aim_az_rate_deg_s, 0.1) ||
            !Num(*g, "aim", "el_rate_deg_s", t.aim_el_rate_deg_s, 0.1) ||
            !Num(*g, "aim", "range_rate_mps", t.aim_range_rate_mps, 1.0) ||
            !Num(*g, "aim", "plotting_board_range_m", t.plotting_board_range_m, 0.0) ||
            !OptionalNumber(*g, "aim", "tv_search_half_deg", t.tv_search_half_deg)) {
            return false;
        }
        double bars = 1.0;
        if (!OptionalNumber(*g, "aim", "tv_search_bars", bars)) return false;
        if (t.tv_search_half_deg < 0.0) return Fail("aim.tv_search_half_deg", "must be >= 0");
        if (bars < 1.0 || bars > 9.0 || bars != std::floor(bars)) return Fail("aim.tv_search_bars", "must be a whole number from 1 to 9");
        t.tv_search_bars = static_cast<int>(bars);
        if (!Group(root, "missile", {"average_speed_mps", "max_flight_time_s"}, g) ||
            !Num(*g, "missile", "average_speed_mps", t.missile_average_speed_mps, 1.0) ||
            !Num(*g, "missile", "max_flight_time_s", t.missile_max_flight_time_s, 0.1)) {
            return false;
        }
        if (!Group(root, "outcome",
                   {"hit_chance", "low_altitude", "tv_factor", "outside_zone_factor", "manoeuvre_penalty_per_deg_s",
                    "manoeuvre_factor_min", "deviation_penalty", "deviation_factor_min", "method_factor", "no_range_fuse_factor",
                    "small_target_below_mps", "small_target_off_factor", "small_target_fast_on_factor", "fault_factors", "manoeuvre_window_s"},
                   g) ||
            !Factor(*g, "tv_factor", t.tv_factor) || !Factor(*g, "outside_zone_factor", t.outside_zone_factor) ||
            !Num(*g, "outcome", "manoeuvre_penalty_per_deg_s", t.manoeuvre_penalty_per_deg_s, 0.0) ||
            !Factor(*g, "manoeuvre_factor_min", t.manoeuvre_factor_min) ||
            !Num(*g, "outcome", "deviation_penalty", t.deviation_penalty, 0.0) ||
            !Factor(*g, "deviation_factor_min", t.deviation_factor_min)) {
            return false;
        }
        const json::Value* hc = g->Find("hit_chance");
        if (hc == nullptr || !hc->Is(json::Type::Object)) {
            return Fail("outcome.hit_chance", "expected an object of class: chance");
        }
        for (std::size_t i = 0; i < hc->keys.size(); ++i) {
            const json::Value& v = hc->items[i];
            if (!v.Is(json::Type::Number) || v.number < 0.0 || v.number > 1.0) {
                return Fail(Join("outcome.hit_chance", hc->keys[i]), "expected a number from 0 to 1");
            }
            t.hit_chance[hc->keys[i]] = v.number;
        }
        if (t.hit_chance.count("default") == 0) return Fail("outcome.hit_chance", "needs a \"default\" entry");
        if (const json::Value* mf = g->Find("method_factor")) {
            if (!mf->Is(json::Type::Object)) return Fail("outcome.method_factor", "expected an object of method: factor");
            for (std::size_t i = 0; i < mf->keys.size(); ++i) {
                const std::string& k = mf->keys[i];
                if (k != "T/T" && k != "Gorka" && k != "F" && k != "N") {
                    return Fail(Join("outcome.method_factor", k), "unknown method (T/T, Gorka, F, N)");
                }
                const json::Value& v = mf->items[i];
                if (!v.Is(json::Type::Number) || v.number < 0.0 || v.number > 1.0) {
                    return Fail(Join("outcome.method_factor", k), "expected a number from 0 to 1");
                }
                t.method_factor[k] = v.number;
            }
        }
        if (g->Find("no_range_fuse_factor") != nullptr && !Factor(*g, "no_range_fuse_factor", t.no_range_fuse_factor)) return false;
        if (g->Find("small_target_below_mps") != nullptr &&
            !Num(*g, "outcome", "small_target_below_mps", t.small_target_below_mps, 0.0)) {
            return false;
        }
        if (g->Find("small_target_off_factor") != nullptr && !Factor(*g, "small_target_off_factor", t.small_target_off_factor)) return false;
        if (g->Find("small_target_fast_on_factor") != nullptr &&
            !Factor(*g, "small_target_fast_on_factor", t.small_target_fast_on_factor)) {
            return false;
        }
        if (const json::Value* ff = g->Find("fault_factors")) {
            if (!ff->Is(json::Type::Object)) return Fail("outcome.fault_factors", "expected an object of input: factor");
            for (std::size_t i = 0; i < ff->keys.size(); ++i) {
                const json::Value& v = ff->items[i];
                if (!v.Is(json::Type::Number) || v.number < 0.0 || v.number > 1.0) {
                    return Fail(Join("outcome.fault_factors", ff->keys[i]), "expected a number from 0 to 1");
                }
                t.fault_factors.emplace_back(ff->keys[i], v.number);
            }
        }
        if (g->Find("manoeuvre_window_s") != nullptr && !Num(*g, "outcome", "manoeuvre_window_s", t.manoeuvre_window_s, 0.0)) return false;
        if (!LoadLowAltitude(*g, t)) return false;
        if (root.Find("kill_assessment") != nullptr && !LoadKillAssessment(root, t.kill)) return false;
        if (root.Find("group") != nullptr && !LoadGroup(root, t.group)) return false;
        return true;
    }

private:
    bool Chance(const json::Value& g, const char* group, const char* key, double& out) {
        if (!Num(g, group, key, out, 0.0)) return false;
        if (out > 1.0) return Fail(Join(group, key), "must be from 0 to 1");
        return true;
    }
    bool LoadKillAssessment(const json::Value& root, KillAssessmentTuning& k) {
        const char* G = "kill_assessment";
        const json::Value* g = nullptr;
        if (!Group(root, G,
                   {"judge_role", "judge_min_s", "judge_max_s", "watch_s", "mark_gone_s", "scope_gone_s", "near_burst_chance",
                    "early_burst_chance", "elevation_drop_chance", "tv_fire_chance", "elevation_drop_deg_s", "strobe_match_deg",
                    "beside_m", "ambiguous_wrong_chance", "recheck_s", "decisive", "weight", "delay_s"},
                   g) ||
            !RequireString(*g, G, "judge_role", k.judge_role) || !Num(*g, G, "judge_min_s", k.judge_min_s, 0.0) ||
            !Num(*g, G, "judge_max_s", k.judge_max_s, k.judge_min_s) || !Num(*g, G, "watch_s", k.watch_s, 0.0) ||
            !Num(*g, G, "mark_gone_s", k.mark_gone_s, 0.0) || !Num(*g, G, "scope_gone_s", k.scope_gone_s, 0.0) ||
            !Chance(*g, G, "near_burst_chance", k.near_burst_chance) || !Chance(*g, G, "early_burst_chance", k.early_burst_chance) ||
            !Chance(*g, G, "elevation_drop_chance", k.elevation_drop_chance) || !Chance(*g, G, "tv_fire_chance", k.tv_fire_chance) ||
            !Num(*g, G, "elevation_drop_deg_s", k.elevation_drop_deg_s, 0.0) || !Num(*g, G, "strobe_match_deg", k.strobe_match_deg, 0.0) ||
            !Num(*g, G, "beside_m", k.beside_m, 0.0) || !Chance(*g, G, "ambiguous_wrong_chance", k.ambiguous_wrong_chance) ||
            !Num(*g, G, "recheck_s", k.recheck_s, 0.0) || !Num(*g, G, "decisive", k.decisive, 0.01)) {
            return false;
        }
        if (k.near_burst_chance + k.early_burst_chance > 1.0) return Fail(Join(G, "near_burst_chance"), "with early_burst_chance at most 1");
        for (const char* name : {"weight", "delay_s"}) {
            const std::string table = name;
            const json::Value* w = g->Find(table);
            const std::string p = Join(G, table);
            if (w == nullptr) return Fail(p, "required: a number for each sign");
            if (!w->Is(json::Type::Object)) return Fail(p, "expected an object of sign: number");
            for (std::size_t i = 0; i < w->keys.size(); ++i) {
                KillSign s = KillSign::Burst;
                if (!KillSignFromId(w->keys[i], s)) return Fail(Join(p, w->keys[i]), "unknown sign");
                if (!w->items[i].Is(json::Type::Number)) return Fail(Join(p, w->keys[i]), "expected a number");
                const double v = w->items[i].number;
                const bool for_hit = s <= KillSign::TvFire;
                if (table == "delay_s" && v < 0.0) return Fail(Join(p, w->keys[i]), "must be >= 0");
                if (table == "weight" && (for_hit ? v <= 0.0 : v >= 0.0)) {  // a hit's sign weighs for it, a miss's against
                    return Fail(Join(p, w->keys[i]), for_hit ? "a hit's sign: must be > 0" : "a miss's sign: must be < 0");
                }
                (table == "weight" ? k.weight : k.delay_s)[static_cast<std::size_t>(s)] = v;
            }
            if (w->keys.size() != kKillSignCount) return Fail(p, "needs every sign (" + std::to_string(kKillSignCount) + ")");
        }
        return true;
    }
    bool LoadGroup(const json::Value& root, GroupTuning& gt) {
        const json::Value* g = nullptr;
        return Group(root, "group", {"post_unresolved_m", "search_m", "link_m", "same_azimuth_deg"}, g) &&
               Num(*g, "group", "post_unresolved_m", gt.post_unresolved_m, 0.0) && Num(*g, "group", "search_m", gt.search_m, 1.0) &&
               Num(*g, "group", "link_m", gt.link_m, 0.0) && Num(*g, "group", "same_azimuth_deg", gt.same_azimuth_deg, 0.0);
    }
    bool LoadSpeedBand(const json::Value& v, const std::string& path, EngagementTuning::SpeedBand& b) {
        return Num(v, path.c_str(), "max_speed_mps", b.max_speed_mps, 0.0) &&
               Num(v, path.c_str(), "min_altitude_m", b.min_alt_m, 0.0) &&
               Num(v, path.c_str(), "max_altitude_m", b.max_alt_m, b.min_alt_m + 1.0);
    }

    bool LoadZones(const json::Value& root, EngagementTuning& t) {
        const json::Value* z = nullptr;
        if (!Group(root, "zones", {"head_on", "pursuit", "optical", "max_slant_parameter_m", "slant_parameter_loss_s", "launch_range_m"}, z) ||
            !OptionalNumber(*z, "zones", "max_slant_parameter_m", t.max_slant_parameter_m) ||
            !OptionalNumber(*z, "zones", "slant_parameter_loss_s", t.slant_parameter_loss_s)) {
            return false;
        }
        if (t.max_slant_parameter_m < 0.0) return Fail("zones.max_slant_parameter_m", "must be >= 0");
        if (t.slant_parameter_loss_s < 0.0) return Fail("zones.slant_parameter_loss_s", "must be >= 0");
        if (z->Find("launch_range_m") != nullptr && !LoadLaunchRanges(*z->Find("launch_range_m"), t)) return false;
        const json::Value* ho = z->Find("head_on");
        if (ho == nullptr || !ho->Is(json::Type::Array) || ho->items.empty()) {
            return Fail("zones.head_on", "expected a non-empty list of speed bands");
        }
        double last = 0.0;
        for (std::size_t i = 0; i < ho->items.size(); ++i) {
            const std::string p = Index("zones.head_on", i);
            EngagementTuning::SpeedBand b;
            if (!Keys(ho->items[i], p, {"max_speed_mps", "min_altitude_m", "max_altitude_m", "max_parameter_m"}) ||
                !LoadSpeedBand(ho->items[i], p, b) || !OptionalNumber(ho->items[i], p, "max_parameter_m", b.max_parameter_m)) {
                return false;
            }
            if (b.max_parameter_m < 0.0) return Fail(Join(p, "max_parameter_m"), "must be >= 0");
            if (!(b.max_speed_mps > last)) return Fail(p, "speed bands must be in ascending order of max_speed_mps");
            last = b.max_speed_mps;
            t.head_on.push_back(b);
        }
        const json::Value* pu = z->Find("pursuit");
        const json::Value* op = z->Find("optical");
        if (pu == nullptr || op == nullptr) return Fail("zones", "needs head_on, pursuit and optical");
        if (!Keys(*pu, "zones.pursuit", {"max_speed_mps", "min_altitude_m", "max_altitude_m", "max_range_m", "range_loss_s"}) ||
            !LoadSpeedBand(*pu, "zones.pursuit", t.pursuit) ||
            !Num(*pu, "zones.pursuit", "max_range_m", t.pursuit_max_range_m, t.zone_min_range_m + 1.0) ||
            !OptionalNumber(*pu, "zones.pursuit", "range_loss_s", t.pursuit_range_loss_s) ||
            !Keys(*op, "zones.optical", {"max_speed_mps", "min_altitude_m", "max_altitude_m", "min_range_m", "max_range_m"}) ||
            !LoadSpeedBand(*op, "zones.optical", t.optical) ||
            !Num(*op, "zones.optical", "min_range_m", t.optical_min_range_m, 0.0) ||
            !Num(*op, "zones.optical", "max_range_m", t.optical_max_range_m, t.optical_min_range_m + 1.0)) {
            return false;
        }
        if (t.pursuit_range_loss_s < 0.0) return Fail("zones.pursuit.range_loss_s", "must be >= 0");
        t.has_zones = true;
        return true;
    }

    // zones.launch_range_m: { "split_speed_mps": v, "slow": [[height_m, range_m], ...], "fast": [...] }.
    bool LoadLaunchRanges(const json::Value& v, EngagementTuning& t) {
        const char* p = "zones.launch_range_m";
        if (!Keys(v, p, {"split_speed_mps", "slow", "fast"}) || !Num(v, p, "split_speed_mps", t.launch_split_speed_mps, 1.0) ||
            !LoadPoints(v, Join(p, "slow"), "slow", t.launch_range_slow) || !LoadPoints(v, Join(p, "fast"), "fast", t.launch_range_fast)) {
            return false;
        }
        t.has_launch_ranges = true;
        return true;
    }

    // A required non-empty list of [x, y] points, x ascending, y > 0.
    bool LoadPoints(const json::Value& obj, const std::string& path, const char* key, std::vector<std::pair<double, double>>& out) {
        const json::Value* list = obj.Find(key);
        if (list == nullptr || !list->Is(json::Type::Array) || list->items.empty()) return Fail(path, "expected a non-empty list of [x, y]");
        for (const json::Value& pt : list->items) {
            if (!pt.Is(json::Type::Array) || pt.items.size() != 2 || !pt.items[0].Is(json::Type::Number) ||
                !pt.items[1].Is(json::Type::Number) || !(pt.items[1].number > 0.0) ||
                (!out.empty() && !(pt.items[0].number > out.back().first))) {
                return Fail(path, "expected [x, y] pairs in ascending x with y > 0");
            }
            out.emplace_back(pt.items[0].number, pt.items[1].number);
        }
        return true;
    }

    bool LoadLowAltitude(const json::Value& outcome, EngagementTuning& t) {
        const json::Value* la = outcome.Find("low_altitude");
        if (la == nullptr) return true;
        if (!la->Is(json::Type::Object)) {
            return Fail("outcome.low_altitude", "expected an object of class: [[height_m, factor], ...]");
        }
        for (std::size_t i = 0; i < la->keys.size(); ++i) {
            const std::string p = Join("outcome.low_altitude", la->keys[i]);
            const json::Value& list = la->items[i];
            if (!list.Is(json::Type::Array) || list.items.empty()) {
                return Fail(p, "expected a non-empty list of [height_m, factor]");
            }
            std::vector<std::pair<double, double>> pts;
            for (const json::Value& pt : list.items) {
                if (!pt.Is(json::Type::Array) || pt.items.size() != 2 || !pt.items[0].Is(json::Type::Number) ||
                    !pt.items[1].Is(json::Type::Number) || pt.items[1].number < 0.0 || pt.items[1].number > 1.0 ||
                    (!pts.empty() && !(pt.items[0].number > pts.back().first))) {
                    return Fail(p, "expected ascending [height_m, factor] pairs with factors from 0 to 1");
                }
                pts.emplace_back(pt.items[0].number, pt.items[1].number);
            }
            t.low_altitude[la->keys[i]] = std::move(pts);
        }
        return true;
    }

    bool Group(const json::Value& root, const char* key, std::initializer_list<const char*> fields,
               const json::Value*& out) {
        out = root.Find(key);
        if (out == nullptr) return Fail(key, "required");
        if (!out->Is(json::Type::Object)) return Fail(key, "expected an object");
        for (const std::string& k : out->keys) {
            bool ok = k == "source" || k == "notes";
            for (const char* f : fields) ok = ok || k == f;
            if (!ok) return Fail(Join(key, k), "unknown key");
        }
        return true;
    }

    bool Num(const json::Value& g, const char* group, const char* key, double& out, double minimum) {
        if (g.Find(key) == nullptr) return Fail(Join(group, key), "required");
        if (!OptionalNumber(g, group, key, out)) return false;
        if (out < minimum) return Fail(Join(group, key), "must be >= " + std::to_string(minimum));
        return true;
    }

    bool Factor(const json::Value& g, const char* key, double& out) {
        if (!Num(g, "outcome", key, out, 0.0)) return false;
        if (out > 1.0) return Fail(Join("outcome", key), "must be from 0 to 1");
        return true;
    }
};

}  // namespace detail

inline bool LoadEngagementTuning(const std::string& json_text, EngagementTuning& out, std::string* error = nullptr) {
    json::Value root;
    std::string parse_error;
    if (!json::Parse(json_text, root, &parse_error)) {
        if (error != nullptr) *error = parse_error;
        return false;
    }
    EngagementTuning t;
    detail::TuningLoader loader;
    if (!loader.LoadTuning(root, t)) {
        if (error != nullptr) *error = loader.Message();
        return false;
    }
    out = std::move(t);
    return true;
}

inline bool LoadEngagementTuningFile(const std::string& path, EngagementTuning& out, std::string* error = nullptr) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error != nullptr) *error = "cannot open " + path;
        return false;
    }
    std::ostringstream text;
    text << file.rdbuf();
    if (!LoadEngagementTuning(text.str(), out, error)) {
        if (error != nullptr) *error = path + ": " + *error;
        return false;
    }
    return true;
}

// A target as the engagement model sees it.
struct EngagementTarget {
    std::string id;
    std::string target_class = "default";
    int world_id = -1;  // -1 until it appears
    bool evade_on_launch = false;
    double evade_turn_rate_rad_s = 0.0;
    bool friendly = false;  // replies to IFF interrogation
    bool transponder = false;  // an enemy with our IFF system that answers on its code (S1: the Pact's allies on Kremniy)
    int iff_code = 0;       // the code its transponder is set to now (roadmap B10; replies only to the same; -1 off)
    double size_m = 4.5;    // critical dimension for the TV sight (em/optical.hpp; a fighter's side, estimate)

    double span_m = 0.0;    // its span as the TV sight sees it (0: the tuning's for its class)
};

// RadarOnJam: the tracking radar follows a noise jammer in angle; its echo is drowned, so there is no radar range.
enum class TrackMethod { None, Radar, Tv, RadarOnJam };

inline const char* ToString(TrackMethod m) {
    switch (m) {
        case TrackMethod::None: return "none";
        case TrackMethod::Radar: return "radar";
        case TrackMethod::Tv: return "TV";
        case TrackMethod::RadarOnJam: return "radar on the jammer";
    }
    return "?";
}

struct Contact {
    std::string target_id;
    double range_m = 0.0;
    double azimuth_deg = 0.0;  // -180..180 in the vehicle's heading-reference frame (true north once oriented)
    double elevation_deg = 0.0;
    bool control_reply = false;  // IFF replies only: to a control interrogation (ЗАПРОС К)
    int beam = -1;               // search echoes with the EM layer: the elevation beam it came in (0 = I ...), else -1
    double snr_db = kUnknownSnrDb;  // search echoes with the EM layer: signal to noise and jamming (dB); unknown otherwise
    static constexpr double kUnknownSnrDb = -1000.0;
};

// A noise jammer's strobe on the search scope: its direction (crew frame, like the echoes) and strength (J/N, dB).
struct ScopeStrobe {
    double azimuth_deg = 0.0;
    double jn_db = 0.0;
};

// Full width of the TV sight's field of view for the lens selected now (0 if the console has no TV).
inline double TvFieldOfViewDeg(const ConsoleData& console) {
    const TrackSensorDef& d = console.track;
    if (d.tv_camera.empty()) return 0.0;
    const bool narrow = !d.fov_control.empty() && console.panel.Get(d.fov_control) == 1;
    return narrow ? d.fov_narrow_deg : d.fov_wide_deg;
}

// The TV reticle's marks (roadmap 6.6): one every `reticle_deg` out from the centre along a crosshair arm, as fractions
// of that half of the screen (`half_field_deg` of the lens field), as far as `limit` of it. The crew read a target's
// size against them (3 thousandths = 0.18 deg: in the narrow lens, 1.44 deg wide, a mark every quarter of the half
// width; in the wide one every 7.5 %).
inline std::vector<double> ReticleMarks(double half_field_deg, double reticle_deg, double limit = 0.8) {
    std::vector<double> out;
    if (!(half_field_deg > 0.0) || !(reticle_deg > 0.0)) return out;
    for (int k = 1; k < 200; ++k) {
        const double f = k * reticle_deg / half_field_deg;
        if (f > limit + 1e-9) break;
        out.push_back(f);
    }
    return out;
}

// One number from [0, 1) drawn from a std::mt19937, the same on every platform.
inline double Uniform01(std::mt19937& rng) { return static_cast<double>(rng()) / 4294967296.0; }

// What happened in the engagement this step, for the crew's callouts (crew_callouts.hpp): who spoke it is the
// runner's business; the model only says what each instrument showed.
struct EngagementEvent {
    enum class Kind { Contact, Track, TrackLost, OnJammer, BurnThrough, IffFriend, IffNoReply, Hit, Miss };
    Kind kind = Kind::Contact;
    double t = 0.0;
    std::string target;
    double az_deg = 0.0;   // the crew's frame
    double range_m = 0.0;
    TrackMethod method = TrackMethod::None;
    std::string detail;
    // Hit and Miss: the missile's number and what the instruments showed of its target at that moment (the kill
    // assessment's start, kill_assessment.hpp). The crew learns the result from those signs, not from this event.
    int shot = 0;
    MeetingView view;
};

// Which aiming seats have an NPC in them. A seat the player sits in (or nobody) is left alone.
struct AimCrew {
    bool azimuth = false;
    bool elevation = false;
    bool range = false;
    // The skill of the NPC in each aiming seat (docs/crew/05_SKILL.md): wheel speed as a factor on the tuning's aim
    // rates; how far behind the target the TV wheels follow (s; < 0: the tuning's tv npc_delay_s); random aim error
    // on the TV wheels (deg, per step); the error of a range set by hand (m, one draw per target).
    double az_rate_factor = 1.0;
    double el_rate_factor = 1.0;
    double range_rate_factor = 1.0;
    double az_lag_s = -1.0;
    double el_lag_s = -1.0;
    double az_noise_deg = 0.0;
    double el_noise_deg = 0.0;
    double range_error_m = 0.0;
    // Knowledge (roadmap 8.5): the target the commander ordered taken ("" = the nearest contact), and what the NPC in
    // the range seat knows (null: he aims by the search picture, as before). With it he puts the range wheel only on an
    // echo he sees on his own range indicator or on a range he was told.
    std::string assigned;
    const CrewPicture* range_knows = nullptr;
    // Contacts the commander has called false (decoys made out on the TV, roadmap E6): the wheels leave them alone.
    std::set<std::string> ignore;
    // The helper (docs/crew/14_HELPER.md): work out where each wheel's NPC would bring it even where a player sits, for
    // EngagementModel::WheelWanted. Only the NPCs' wheels move.
    bool advise = false;
};

class EngagementModel {
public:
    EngagementModel(EngagementTuning tuning, Vec3 unit_position)
        : tuning_(std::move(tuning)), unit_(unit_position) {}

    // One step, after the World has moved the targets and before triggers and equipment run.
    void Step(double t, double dt, World& world, ConsoleData& console, std::vector<EngagementTarget>& targets,
              SessionLog& log, std::mt19937& rng, const AimCrew& aim_crew) {
        if (!console.has_sensors) return;
        time_ = t;
        UpdateOrientation(t, dt, console, log, aim_crew.elevation, aim_crew.advise);
        AidTracking(dt, console);
        UpdateBeams(dt, console);
        Measure(dt, world, targets);
        ResolveShots(t, world, console, targets, log, rng);
        if (em_ != nullptr) StepEm(dt, world, console, targets);
        UpdateSearch(t, console, log);
        UpdateIff(t, console, log);
        if (method_ == TrackMethod::None) {
            Aim(dt, console, aim_crew);
            Slew(dt, console);
        }
        UpdateTvRange();
        UpdateTrack(t, dt, console, log, aim_crew);
        UpdateTrackReturns(console);
        SetInputs(console);
    }

    // Call when the launch button fires with the circuit armed.
    // `jam_switch`: the ПОМЕХА toggle is on, so the guidance commands are formed by method Н.
    void OnLaunch(double t, int number, World& world, std::vector<EngagementTarget>& targets, SessionLog& log,
                  bool jam_switch = false) {
        Shot s;
        s.number = number;
        s.launch_t = t;
        s.launch_pos = unit_;
        const std::string who = "Missile " + std::to_string(number);
        if (method_ == TrackMethod::None) {
            s.done = true;
            ++misses_;
            log.Record({t, DebriefEntry::Kind::Miss, who, "-", "launched with no target track: unguided"});
            shots_.push_back(s);
            return;
        }
        const Geometry& g = geo_.at(tracked_);
        if (g.friendly) log.Record({t, DebriefEntry::Kind::Deviation, who, tracked_, "fired at a friendly aircraft"});
        s.target_id = tracked_;
        s.method = method_;
        s.zone = ZoneOf(g);
        s.in_zone = s.zone != EngagementTuning::ZoneKind::None;
        s.guidance = tuning_.MethodFor(g.agl_m, g.el_deg, g.speed_mps, jam_switch);
        s.range_known = range_known_now_;
        // The missile flies to where it meets the target (the target flying on straight); beyond its flight time it
        // destroys itself (voenizdat_osa_1991 p22: at 25-28 s).
        const EngagementTuning::Meeting meet = tuning_.MeetingFor(g.rel, g.velocity, g.agl_m);
        s.flight_time_s = meet.ok ? meet.time_s : tuning_.missile_max_flight_time_s;
        s.out_of_reach = !meet.ok || s.flight_time_s > tuning_.missile_max_flight_time_s;
        if (s.out_of_reach) s.flight_time_s = tuning_.missile_max_flight_time_s;
        char detail[340];
        std::snprintf(detail, sizeof(detail), "guided at %s, %.1f km, %s track%s", tracked_.c_str(), g.range_m / 1000.0,
                      ToString(method_), s.in_zone ? ", in the zone" : ", OUTSIDE the zone");
        if (tuning_.has_zones || tuning_.has_methods) {
            const std::size_t n = std::strlen(detail);
            std::snprintf(detail + n, sizeof(detail) - n, " (%s zone, %s method, %.0f m up, %.0f m/s)",
                          EngagementTuning::ToString(s.zone), EngagementTuning::ToString(s.guidance), g.agl_m, g.speed_mps);
        }
        if (!s.range_known) {
            const std::size_t n = std::strlen(detail);
            std::snprintf(detail + n, sizeof(detail) - n, "; NO RANGE%s", jam_switch ? " (method N)" : ", ПОМЕХА off");
        }
        if (meet.ok) {
            const std::size_t n = std::strlen(detail);
            std::snprintf(detail + n, sizeof(detail) - n, "; meeting at %.1f km in %.0f s", meet.range_m / 1000.0, meet.time_s);
        }
        log.Record({t, DebriefEntry::Kind::Scenario, who, tracked_, detail});
        shots_.push_back(s);
        for (EngagementTarget& tg : targets) {
            if (tg.id == tracked_ && tg.evade_on_launch) Evade(world, tg, t, log);
        }
    }

    // Missiles in flight for display: an illustrative straight path from the launch point to the target,
    // advanced by the fraction of the flight time elapsed. Not a flight path. `launch_t_s` and `flight_time_s` (the
    // time it was given to the meeting) let the game phase the motor (fx/trajectories.hpp).
    struct MissileView {
        int number = 0;
        Vec3 position;
        Vec3 velocity;
        double launch_t_s = 0.0;
        double flight_time_s = 0.0;
    };

    std::vector<MissileView> MissilesInFlight(double t, World& world, const std::vector<EngagementTarget>& targets) const {
        std::vector<MissileView> out;
        for (const Shot& s : shots_) {
            if (s.done) continue;
            MissileView v;
            if (ViewOf(s, t, world, targets, v)) out.push_back(v);
        }
        return out;
    }

    // One shot's display state at `t` on the same illustrative line, finished or not (its end, for the presentation
    // feed: fx/events.hpp). False for an unknown number or a shot with no target.
    bool ShotView(int number, double t, World& world, const std::vector<EngagementTarget>& targets, MissileView& out) const {
        for (const Shot& s : shots_) {
            if (s.number == number) return ViewOf(s, t, world, targets, out);
        }
        return false;
    }

    // Tacview: an illustrative missile path (straight line from the unit to the target), not a flight path.
    void WriteAcmi(AcmiWriter& acmi, double t, World& world, const std::vector<EngagementTarget>& targets) {
        for (Shot& s : shots_) {
            const int id = kMissileAcmiBase + s.number;
            if (s.done) {
                if (s.acmi_shown) acmi.RemoveObject(id);
                s.acmi_shown = false;
                continue;
            }
            const Aircraft* a = TargetAircraft(world, targets, s.target_id);
            if (a == nullptr) continue;
            const double f = Clamp((t - s.launch_t) / s.flight_time_s, 0.0, 1.0);
            const Vec3 pos = s.launch_pos + (a->position - s.launch_pos) * f;
            acmi.WriteObject(id, pos, a->position - s.launch_pos,
                             "Type=Weapon+Missile,Name=Missile " + std::to_string(s.number) +
                                 " (illustrative path),Color=Red");
            s.acmi_shown = true;
        }
    }

    // Use the electromagnetic layer for the search picture and the radar lock (null = the gameplay rules). The link
    // must outlive the model.
    void SetEmLink(EmSensorLink* link) { em_ = link; }
    // Aim by the battery command post's designations when the radars are silent (null = by the truth, within
    // plotting_board_range_m): what the battery commander has told the crew by radio. The board must outlive the model.
    void SetPlottingBoard(const PlottingBoard* board) { board_ = board; }
    // The battery's command network (c2_sources.hpp): the crew aims by what the source it listens to has told it. Takes
    // the place of a plotting board. The network must outlive the model.
    void SetAirPicture(const C2Network* c2) { c2_ = c2; }
    bool EmActive() const { return em_ != nullptr; }

    // The unit moved (driven by the player or an AI driver).
    void SetUnitPosition(const Vec3& unit_position) { unit_ = unit_position; }
    // The hull's true heading, degrees clockwise from north (driven by the player or the scenario).
    void SetUnitHeading(double heading_deg) { unit_heading_deg_ = heading_deg; }
    // The code the interrogator asks on: the one the crew set from the code table that reached it (roadmap B10). A
    // transponder on another code does not reply.
    void SetIffCode(int code) { iff_code_ = code; }
    int IffCode() const { return iff_code_; }

    // The light and the air for the TV sight (scenario "environment"; em/optical.hpp).
    void SetOpticalConditions(const em::OpticalConditions& c) { optics_ = c; }
    const em::OpticalConditions& OpticalConditions() const { return optics_; }
    // What the TV sight makes of a target through the lens selected now: seen, recognised (a drone told from an
    // aircraft), or why not. Passive: nothing radiates.
    em::OpticalLook TvLook(const ConsoleData& console, const std::string& target_id) const {
        auto it = geo_.find(target_id);
        if (it == geo_.end() || !it->second.alive) return em::OpticalLook{};
        return TvLookAt(console, it->second);
    }
    double UnitHeadingDeg() const { return unit_heading_deg_; }
    // The heading the crew's frame works in (the gyro's idea of the hull's heading, through the Qc follow-up), and the
    // frame conversion: an azimuth in the crew's frame (wheels, scope) to true azimuth from north.
    double GyroHeadingDeg() const { return frame_heading_deg_; }
    // The vehicle was oriented before the session began: the gyro holds the hull's true heading.
    void SetOriented() {
        gyro_heading_deg_ = frame_heading_deg_ = Wrap360(unit_heading_deg_);
        last_unit_heading_deg_ = unit_heading_deg_;
        oriented_ = true;
    }
    // The gyro holds a heading set from the crew chief's Qc (or the session began oriented); lost with the gyro.
    bool Oriented() const { return oriented_; }
    // The crew chief's Qc from his compass work at this halt (degrees), or none (he has none yet, or the vehicle moved).
    void SetCommandedQc(double qc_deg) {
        qc_known_ = true;
        qc_commanded_deg_ = Wrap360(qc_deg);
    }
    void ClearCommandedQc() { qc_known_ = false; }
    // A target's pilot dispensed chaff at `t_s` (roadmap B4, without the EM layer): a missile reaching it within
    // `window_s` after has its chance times `factor`.
    void NoteChaff(const std::string& target_id, double t_s, double factor, double window_s) { chaff_[target_id] = ChaffNote{t_s, factor, window_s}; }
    // Damage states (roadmap R1, B4): asked at each hit whether it leaves the aircraft flying on, heavily damaged (the
    // runner draws it); unset, every hit destroys.
    void SetHitSurvives(std::function<bool(const std::string&, int)> f) { hit_survives_ = std::move(f); }
    bool QcKnown() const { return qc_known_; }
    double CommandedQcDeg() const { return qc_commanded_deg_; }
    // The site's latitude (degrees, north positive), for the gyro's drift, and the gyro's own drift (deg/h, signed).
    void SetSiteLatitude(double latitude_deg) { site_latitude_deg_ = latitude_deg; }
    double SiteLatitudeDeg() const { return site_latitude_deg_; }
    void SetGyroOwnDrift(double deg_h) { gyro_own_drift_deg_h_ = deg_h; }
    // The magnetrons' drift off tune (Hz, vehicle_systems.hpp): felt by a receiver whose frequency control is on manual.
    void SetMagnetronDriftHz(double hz) { magnetron_drift_hz_ = hz; }
    double IndicatedToTrueDeg(double indicated_deg) const {
        return Wrap180(indicated_deg + unit_heading_deg_ - frame_heading_deg_);
    }
    // The TV picture (roadmap 6.6): the tracked target's span in thousandths while the TV holds it (0 otherwise), and the
    // range the crew make of it by the formula of the thousandth (0 when they can't: no span known, too small to judge).
    double TvSpanMils() const { return tv_span_mils_; }
    double TvRangeEstimateM() const { return tv_range_estimate_m_; }
    // What supplies the indication on the range wheel during the present track. Null for angles alone.
    const char* TrackedRangeSource(const ConsoleData& console) const {
        switch (RangeFrom(console)) {
            case RangeSource::Radar: return "tracking radar";
            case RangeSource::RangeOnly: return "radar range only";
            case RangeSource::Search: return "search radar";
            case RangeSource::Board: return "command board";
            case RangeSource::TvSize: return "TV size estimate";
            case RangeSource::None: return nullptr;
        }
        return nullptr;
    }
    // The range the zone is judged by comes from the TV picture: no radar range, nothing on the search scope or the board.
    bool RangeFromTvSize(const ConsoleData& console) const { return RangeFrom(console) == RangeSource::TvSize; }
    // A target that has answered the IFF as a friend at some time (the crew remembers it).
    bool KnownFriend(const std::string& id) const { return replied_.count(id) != 0; }
    // Interrogated and silent: a contact on the scope during an interrogation that didn't answer.
    bool NoReply(const std::string& id) const { return silent_.count(id) != 0 && replied_.count(id) == 0; }

    // The crew lets the track go ("Цель сбросить": the wheels off the target). The servo stops; the target may be taken
    // again later. False if nothing is tracked.
    bool DropTrack(double t, SessionLog& log, const std::string& why) {
        if (method_ == TrackMethod::None) return false;
        log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, "track dropped: " + why});
        events_.push_back({EngagementEvent::Kind::TrackLost, t, tracked_, 0.0, 0.0, method_, "dropped"});
        if (em_ != nullptr) em_->ClearLock();
        method_ = TrackMethod::None;
        tracked_.clear();
        return true;
    }
    // IFF replies painted on the search scope this step.
    const std::vector<Contact>& IffReplies() const { return iff_replies_; }
    const Vec3& UnitPosition() const { return unit_; }

    const std::vector<Contact>& SearchPicture() const { return picture_; }
    // The jamming strobes on the search scope (EM layer only) and where the search antenna points now (crew frame,
    // degrees; kNoAntenna when not known: the gameplay rules have no antenna).
    const std::vector<ScopeStrobe>& SearchStrobes() const { return strobes_; }
    static constexpr double kNoAntenna = -1000.0;
    // The id the IFF's check marks carry among the replies (no target has it).
    static constexpr const char* kIffCheckMark = "iff_check";
    double SearchAntennaAzimuthDeg() const { return search_antenna_az_deg_; }
    // The search antenna's elevation beam this turn (0 = I, 1 = II, 2 = III), -1 if the console has no beam selector.
    int SearchBeam() const { return search_beam_; }
    // Echoes on the tracking radar's range indicator: targets inside its beam (the azimuth line, within the
    // tracking tolerance) up to its displayed range, with line of sight, while it radiates. Low targets still show:
    // the radar measures their range even when it can't hold them in angle.
    const std::vector<Contact>& TrackReturns() const { return track_returns_; }
    TrackMethod Method() const { return method_; }
    // The tracking antenna's elevation now, the elevations its beam centre passed over in the last step (a span
    // while it scans during target designation), and the search beam it searches (-1 if the console has no
    // elevation search).
    double AntennaElevationDeg() const { return antenna_el_deg_; }
    double SweptElevationLowDeg() const { return swept_low_deg_; }
    double SweptElevationHighDeg() const { return swept_high_deg_; }
    int ElevationBeam() const { return el_beam_; }
    const std::string& TrackedTarget() const { return tracked_; }
    const EngagementTuning& Tuning() const { return tuning_; }
    int Hits() const { return hits_; }
    int Misses() const { return misses_; }
    // A shot by its launch number: resolved (hit, miss or lost), and how long it was given to fly (0 if unknown).
    // A shot the crew's own act ends in flight (ВОЗВРАТ resetting its range finder): a miss, logged with `why`.
    void LoseShot(double t, int number, SessionLog& log, const std::string& why) {
        for (Shot& s : shots_) {
            if (s.number != number || s.done) continue;
            Finish(s, false);
            log.Record({t, DebriefEntry::Kind::Miss, "Missile " + std::to_string(number), s.target_id, why});
            events_.push_back({EngagementEvent::Kind::Miss, t, s.target_id, 0.0, 0.0, s.method, why, number});
        }
    }

    bool ShotDone(int number) const {
        for (const Shot& s : shots_) {
            if (s.number == number) return s.done;
        }
        return true;
    }
    double ShotFlightTime(int number) const {
        for (const Shot& s : shots_) {
            if (s.number == number) return s.done ? 0.0 : s.flight_time_s;
        }
        return 0.0;
    }

    // What the instruments showed since the last call (contacts, captures, losses, results), oldest first.
    std::vector<EngagementEvent> TakeEvents() {
        std::vector<EngagementEvent> out;
        out.swap(events_);
        return out;
    }

    bool ShotsInFlight() const {
        for (const Shot& s : shots_) {
            if (!s.done) return true;
        }
        return false;
    }
    // Missiles in the air at one target (a salvo's first, before the second goes).
    int ShotsInFlightAt(const std::string& target_id) const {
        int n = 0;
        for (const Shot& s : shots_) n += !s.done && s.target_id == target_id ? 1 : 0;
        return n;
    }

private:
    static constexpr int kMissileAcmiBase = 0x7F000;

    struct Geometry {
        bool alive = false;
        double range_m = 0.0;
        double az_deg = 0.0;
        double el_deg = 0.0;
        double agl_m = 0.0;
        double true_az_deg = 0.0;  // from north; az_deg is in the crew's frame
        bool friendly = false;
        bool transponder = false;
        int iff_code = 0;
        double size_m = 4.5;  // critical dimension for the TV

        double closing_mps = 0.0;
        double speed_mps = 0.0;
        double parameter_m = 0.0;  // crossing parameter: distance from the unit to the target's course, over the ground
        Vec3 rel;                  // the target from the unit (ENU m)
        Vec3 velocity;
        double angular_rate_deg_s = 0.0;
        double turn_rate_deg_s = 0.0;
        // The line of sight and the cloud between the unit and the target, worked out when first asked this step from
        // where both were at Measure (roadmap B12: a far aircraft's profile is thousands of ground samples, and most
        // steps nobody asks). The same answer as working them out at Measure.
        bool Los() const {
            if (los_state < 0) {
                los_state = terrain != nullptr && HasLineOfSight(*terrain, from, from_alt_m, pos, alt_m, 100.0) ? 1 : 0;
            }
            return los_state == 1;
        }
        double CloudTransmission() const {
            if (cloud_state < 0.0) {
                cloud_state = weather != nullptr && weather->HasClouds() ? weather->CloudTransmission(from, from_unit_alt_m, pos, alt_m) : 1.0;
            }
            return cloud_state;
        }
        const Terrain* terrain = nullptr;
        const Weather* weather = nullptr;
        Vec3 from;                   // the unit, at Measure
        double from_alt_m = 0.0;     // its search antenna's altitude
        double from_unit_alt_m = 0.0;
        Vec3 pos;                    // the target, at Measure
        double alt_m = 0.0;
        mutable int los_state = 0;   // -1 not yet worked out, 0 no, 1 yes
        mutable double cloud_state = 1.0;  // < 0 not yet worked out
        std::vector<std::array<double, 3>> history;  // (time, az, el) of the last few seconds, for a lagging operator
        Vec3 prev_velocity;
        Vec3 prev_los_dir;
        bool has_prev = false;
        std::string target_class;
        double span_m = 0.0;  // the scenario's span for it (0: its class's)
    };

    struct Shot {
        int number = 0;
        std::string target_id;
        double launch_t = 0.0;
        double flight_time_s = 0.0;
        Vec3 launch_pos;
        TrackMethod method = TrackMethod::None;
        bool in_zone = false;
        bool out_of_reach = false;
        bool done = false;
        bool acmi_shown = false;
        double max_turn_deg_s = 0.0;
        EngagementTuning::ZoneKind zone = EngagementTuning::ZoneKind::None;
        EngagementTuning::GuidanceMethod guidance = EngagementTuning::GuidanceMethod::ThreePoint;
        double tv_error_sum_deg_s = 0.0;  // manual TV tracking: aim error integrated over the flight
        double tv_time_s = 0.0;
        bool range_known = true;  // the system had a range at launch (radar, range-only radar or the range by hand)
    };

    static double Wrap180(double deg) {
        double d = std::fmod(deg + 180.0, 360.0);
        if (d < 0.0) d += 360.0;
        return d - 180.0;
    }

    // The target azimuth expressed within the wheel's limits, nearest to where the wheel is now.
    static double WheelAzimuth(double az_deg, double wheel_deg, double limit_deg) {
        const double base = Wrap180(az_deg);
        double best = base;
        double best_err = 1e9;
        for (double c : {base - 360.0, base, base + 360.0}) {
            if (std::fabs(c) > limit_deg) continue;
            const double err = std::fabs(c - wheel_deg);
            if (err < best_err) {
                best = c;
                best_err = err;
            }
        }
        return best;
    }

    static Aircraft* TargetAircraft(World& world, const std::vector<EngagementTarget>& targets, const std::string& id) {
        for (const EngagementTarget& t : targets) {
            if (t.id == id && t.world_id >= 0) return world.FindAircraft(t.world_id);
        }
        return nullptr;
    }

    // A shot's place on its illustrative line at `t` (MissilesInFlight, ShotView).
    static bool ViewOf(const Shot& s, double t, World& world, const std::vector<EngagementTarget>& targets, MissileView& out) {
        if (s.flight_time_s <= 0.0) return false;
        const Aircraft* a = TargetAircraft(world, targets, s.target_id);
        if (a == nullptr) return false;
        const double f = Clamp((t - s.launch_t) / s.flight_time_s, 0.0, 1.0);
        const Vec3 path = a->position - s.launch_pos;
        out.number = s.number;
        out.position = s.launch_pos + path * f;
        out.velocity = path / s.flight_time_s;
        out.launch_t_s = s.launch_t;
        out.flight_time_s = s.flight_time_s;
        return true;
    }

    void Measure(double dt, World& world, const std::vector<EngagementTarget>& targets) {
        const LocalFrame& frame = world.Frame();
        const Terrain& terrain = world.GetTerrain();
        const double unit_alt = frame.AltitudeOf(unit_);
        const double antenna_alt = SearchAntennaAltitude(terrain, frame, unit_, tuning_.search_antenna_height_m);
        for (const EngagementTarget& tg : targets) {
            Geometry& g = geo_[tg.id];
            g.target_class = tg.target_class;
            g.span_m = tg.span_m;
            g.friendly = tg.friendly;
            g.transponder = tg.transponder;
            g.iff_code = tg.iff_code;
            g.size_m = tg.size_m;

            const Aircraft* a = tg.world_id >= 0 ? world.FindAircraft(tg.world_id) : nullptr;
            g.alive = a != nullptr && a->alive;
            if (!g.alive) continue;
            const Vec3 los = a->position - unit_;
            const double alt = frame.AltitudeOf(a->position);
            g.range_m = los.Length();
            g.true_az_deg = Wrap180(RadToDeg(AzimuthOf(los)));
            g.az_deg = Wrap180(g.true_az_deg - unit_heading_deg_ + frame_heading_deg_);
            g.el_deg = RadToDeg(ElevationOf(los));
            g.agl_m = alt - terrain.HeightAt(a->position.x, a->position.y);
            g.terrain = &terrain;
            g.weather = &world.GetWeather();
            g.from = unit_;
            g.from_alt_m = antenna_alt;
            g.from_unit_alt_m = unit_alt;
            g.pos = a->position;
            g.alt_m = alt;
            g.los_state = -1;
            g.cloud_state = -1.0;
            const Vec3 dir = los.Normalized();
            g.rel = los;
            g.velocity = a->velocity;
            g.closing_mps = -Dot(a->velocity, dir);
            g.speed_mps = a->velocity.Length();
            const double vh = std::hypot(a->velocity.x, a->velocity.y);
            g.parameter_m = vh > 1.0 ? std::fabs(los.x * a->velocity.y - los.y * a->velocity.x) / vh : std::hypot(los.x, los.y);
            g.history.push_back({time_, g.az_deg, g.el_deg});
            while (g.history.size() > 2 && g.history[1][0] < time_ - 3.0) g.history.erase(g.history.begin());
            if (g.has_prev && dt > 0.0) {
                g.angular_rate_deg_s = RadToDeg(AngleBetween(g.prev_los_dir, dir)) / dt;
                g.turn_rate_deg_s = RadToDeg(AngleBetween(g.prev_velocity, a->velocity)) / dt;
            }
            g.prev_los_dir = dir;
            g.prev_velocity = a->velocity;
            g.has_prev = true;
        }
    }

    // The beam selector: each position is a programme of beams, one per turn. With the EM layer the search radar
    // steps through it for real and this reads back the beam it radiates; without, the programme is stepped by
    // the antenna's turns. Sets the beam lamps' inputs.
    void UpdateBeams(double dt, ConsoleData& console) {
        const SearchSensorDef& d = console.search;
        if (d.beam_control.empty()) return;
        const int pos = console.panel.Get(d.beam_control);
        if (pos < 0 || pos >= static_cast<int>(d.beam_programs.size())) return;
        const std::vector<int>& program = d.beam_programs[static_cast<std::size_t>(pos)];
        const Equipment& eq = console.equipment;
        const bool turning = eq.IsReady(d.antenna);
        const bool radiating = turning && eq.IsReady(d.transmitter);
        if (em_ != nullptr) em_->SetSearchBeamProgram(program);
        if (em_ != nullptr && radiating) {
            search_beam_ = em_->ActiveSearchBeam();
        } else {
            if (turning) {
                beam_turn_ += dt / d.rotation_period_s;
                while (beam_turn_ >= 1.0) {
                    beam_turn_ -= 1.0;
                    ++beam_step_;
                }
            }
            search_beam_ = program[beam_step_ % program.size()];
        }
        for (std::size_t i = 0; i < d.beam_inputs.size(); ++i) {
            console.equipment.SetInput(d.beam_inputs[i], static_cast<int>(i) == search_beam_);
        }
    }

    // Hand the EM layer this step's world: where the unit and the targets are, which radars radiate and whether the
    // search radar's MTI is selected; then let it run to now.
    void StepEm(double dt, World& world, const ConsoleData& console, const std::vector<EngagementTarget>& targets) {
        em_->SetCaptureRule(tuning_.em_capture_looks, tuning_.em_capture_hits);
        em_->SetUnit(unit_);
        for (const EngagementTarget& tg : targets) {
            if (tg.world_id < 0) continue;
            const Aircraft* a = world.FindAircraft(tg.world_id);
            if (a != nullptr) em_->SyncTarget(tg.id, a->alive, a->position, a->velocity, a->rcs_m2, tg.friendly, tg.iff_code, tg.transponder);

        }
        const SearchSensorDef& s = console.search;
        const Equipment& eq = console.equipment;
        const bool mti = !s.mti_control.empty() && console.panel.Get(s.mti_control) == 1;
        em_->SetSearch(eq.IsReady(s.antenna) && eq.IsReady(s.transmitter), mti);
        const TrackSensorDef& tr = console.track;
        em_->SetTrack(eq.IsReady(tr.transmitter), !tr.mti_control.empty() && console.panel.Get(tr.mti_control) == 1,
                      !tr.rgpo_control.empty() && console.panel.Get(tr.rgpo_control) == 1);
        const ReceiverReading srx = ReadReceiver(s.receiver, console.panel);
        em_->SetSearchReceiver(srx.external, srx.comp_mps, srx.mistune_hz + (srx.manual_afc ? magnetron_drift_hz_ : 0.0), srx.sa);
        const ReceiverReading trx = ReadReceiver(tr.receiver, console.panel);
        em_->SetTrackReceiver(trx.comp_mps, trx.mistune_hz + (trx.manual_afc ? magnetron_drift_hz_ : 0.0));
        em_->SetReceiverLossDb(ReceiverLossDb(console, true), ReceiverLossDb(console, false));
        em_->Advance(dt);
    }

    // The launch zone at the range the system has: `g.range_m` may be the range set by hand (along the true line of sight).
    EngagementTuning::ZoneKind ZoneOf(const Geometry& g) const {
        return tuning_.LaunchZoneFor(RelAtRange(g), g.velocity, g.agl_m);
    }
    static Vec3 RelAtRange(const Geometry& g) {
        const double r = g.rel.Length();
        return r > 1.0 ? g.rel * (g.range_m / r) : g.rel;
    }
    bool InZone(const Geometry& g) const { return ZoneOf(g) != EngagementTuning::ZoneKind::None; }

    static int Mistakes(const SessionLog& log) {
        const DebriefSummary s = log.Summary();
        return s.early_actions + s.out_of_order_actions;
    }

    // What the instruments show of a shot's target now (its geometry before a hit takes it out of the sky): the tracking
    // radar's range channel and antenna, the TV, the search scope and what is beside it there.
    MeetingView MeetingOf(const ConsoleData& console, const std::string& id, const Geometry& g) const {
        MeetingView v;
        const bool tracked = method_ != TrackMethod::None && tracked_ == id;
        v.radar_range = tracked && method_ == TrackMethod::Radar;
        v.antenna_on = tracked;
        v.noise_tracked = tracked && method_ == TrackMethod::RadarOnJam;
        const TrackSensorDef& d = console.track;
        v.on_tv = tracked && !d.tv_camera.empty() && console.equipment.IsReady(d.tv_camera) && TvLookAt(console, g).seen;
        v.elevation_deg = g.el_deg;
        const KillAssessmentTuning& k = tuning_.kill;
        const Contact* own = nullptr;
        for (const Contact& c : picture_) {
            if (c.target_id == id) own = &c;
        }
        v.on_scope = own != nullptr;
        for (const ScopeStrobe& st : strobes_) v.strobe = v.strobe || std::fabs(Wrap180(st.azimuth_deg - g.az_deg)) <= k.strobe_match_deg;
        if (own == nullptr) return v;
        for (const Contact& c : picture_) {
            if (&c == own) continue;
            const double a = DegToRad(c.azimuth_deg), b = DegToRad(own->azimuth_deg);
            const double dx = c.range_m * std::sin(a) - own->range_m * std::sin(b);
            const double dy = c.range_m * std::cos(a) - own->range_m * std::cos(b);
            if (dx * dx + dy * dy > k.beside_m * k.beside_m) continue;
            // An aircraft's echo beside it is its group; an echo of no aircraft (a chaff cloud, em_link.hpp's ghosts), its chaff.
            if (geo_.count(c.target_id) != 0) {
                v.group = true;
            } else {
                v.chaff = true;
            }
        }
        return v;
    }

    void ResolveShots(double t, World& world, const ConsoleData& console, const std::vector<EngagementTarget>& targets,
                      SessionLog& log, std::mt19937& rng) {
        for (Shot& s : shots_) {
            if (s.done) continue;
            const std::string who = "Missile " + std::to_string(s.number);
            const auto it = geo_.find(s.target_id);
            if (it == geo_.end() || !it->second.alive) {
                Finish(s, false);
                log.Record({t, DebriefEntry::Kind::Miss, who, s.target_id, "target already down"});
                events_.push_back({EngagementEvent::Kind::Miss, t, s.target_id, 0.0, 0.0, s.method, "target already down", s.number});
                continue;
            }
            const Geometry& g = it->second;
            if (method_ == TrackMethod::None || tracked_ != s.target_id) {
                Finish(s, false);
                log.Record({t, DebriefEntry::Kind::Miss, who, s.target_id, "track lost: no guidance commands"});
                events_.push_back({EngagementEvent::Kind::Miss, t, s.target_id, g.az_deg, g.range_m, s.method, "track lost", s.number,
                                   MeetingOf(console, s.target_id, g)});
                continue;
            }
            const bool in_window = tuning_.manoeuvre_window_s <= 0.0 || t + 1e-9 >= s.launch_t + s.flight_time_s - tuning_.manoeuvre_window_s;
            if (in_window && g.turn_rate_deg_s > s.max_turn_deg_s) s.max_turn_deg_s = g.turn_rate_deg_s;
            if (t + 1e-9 < s.launch_t + s.flight_time_s) continue;
            if (s.out_of_reach) {
                Finish(s, false);
                log.Record({t, DebriefEntry::Kind::Miss, who, s.target_id, "out of reach: flight time ran out"});
                events_.push_back({EngagementEvent::Kind::Miss, t, s.target_id, g.az_deg, g.range_m, s.method, "out of reach", s.number,
                                   MeetingOf(console, s.target_id, g)});
                continue;
            }
            const double base = tuning_.HitChanceFor(g.target_class);
            const double method = s.method == TrackMethod::Tv ? tuning_.tv_factor : 1.0;
            const double zone = s.in_zone ? 1.0 : tuning_.outside_zone_factor;
            const double manoeuvre =
                std::fmax(tuning_.manoeuvre_factor_min, 1.0 - tuning_.manoeuvre_penalty_per_deg_s * s.max_turn_deg_s);
            const int mistakes = Mistakes(log);
            const double crew = std::fmax(tuning_.deviation_factor_min, 1.0 - tuning_.deviation_penalty * mistakes);
            const double altitude = tuning_.LowAltitudeFactor(g.target_class, g.agl_m);
            double aim = 1.0;
            double aim_error_deg = 0.0;
            if (s.method == TrackMethod::Tv && tuning_.has_tv_manual) {
                aim_error_deg = s.tv_time_s > 0.0 ? s.tv_error_sum_deg_s / s.tv_time_s : 0.0;
                aim = std::fmax(tuning_.tv_error_factor_min,
                                1.0 - tuning_.tv_error_penalty * aim_error_deg / tuning_.tv_reticle_deg);
            }
            // The guidance method's own factor (method N: no range, the fuse armed early), and the fuse with no range.
            const double guidance = tuning_.MethodFactor(EngagementTuning::ToString(s.guidance));
            const bool unfused = !s.range_known && s.guidance != EngagementTuning::GuidanceMethod::Jammer;
            const double fuse = unfused ? tuning_.no_range_fuse_factor : 1.0;
            // Chaff the target dispensed in the window before the missile's arrival (roadmap B4; without the EM layer).
            double chaff = 1.0;
            const auto ch = chaff_.find(s.target_id);
            if (ch != chaff_.end() && ch->second.t_s <= t + 1e-9 && t - ch->second.t_s <= ch->second.window_s) chaff = ch->second.factor;
            // The small-target mode (МЦ): the fuze and the loop set for a small slow target, or not.
            double mc_factor = 1.0;
            const std::string& mc = console.track.small_target_control;
            if (!mc.empty()) {
                const bool on = console.panel.Get(mc) == console.track.small_target_on_position;
                const bool slow = g.speed_mps < tuning_.small_target_below_mps;
                if (slow && !on) mc_factor = tuning_.small_target_off_factor;
                if (!slow && on) mc_factor = tuning_.small_target_fast_on_factor;
            }
            double fault = 1.0;  // the guidance's faults (outcome.fault_factors), the first set one named in the debrief
            const char* fault_id = nullptr;
            for (const auto& ff : tuning_.fault_factors) {
                if (!console.equipment.HasInput(ff.first) || !console.equipment.GetInput(ff.first)) continue;
                fault *= ff.second;
                if (fault_id == nullptr) fault_id = ff.first.c_str();
            }
            const double p = base * method * zone * manoeuvre * crew * altitude * aim * guidance * fuse * mc_factor * fault * chaff;
            char aim_text[160] = "";  // only a TV shot is aimed by hand
            if (s.method == TrackMethod::Tv && tuning_.has_tv_manual) {
                std::snprintf(aim_text, sizeof(aim_text), " x TV aim %.2f (%.2f deg off the crosshair)", aim, aim_error_deg);
            }
            if (guidance != 1.0) {
                const std::size_t n = std::strlen(aim_text);
                std::snprintf(aim_text + n, sizeof(aim_text) - n, " x method %s %.2f", EngagementTuning::ToString(s.guidance), guidance);
            }
            if (unfused) {
                const std::size_t n = std::strlen(aim_text);
                std::snprintf(aim_text + n, sizeof(aim_text) - n, " x fuse %.2f (no range, ПОМЕХА off)", fuse);
            }
            if (mc_factor != 1.0) {
                const std::size_t n = std::strlen(aim_text);
                std::snprintf(aim_text + n, sizeof(aim_text) - n, " x МЦ %.2f", mc_factor);
            }
            if (fault_id != nullptr) {
                const std::size_t n = std::strlen(aim_text);
                std::snprintf(aim_text + n, sizeof(aim_text) - n, " x fault %s %.2f", fault_id, fault);
            }
            if (chaff != 1.0) {
                const std::size_t n = std::strlen(aim_text);
                std::snprintf(aim_text + n, sizeof(aim_text) - n, " x chaff %.2f", chaff);
            }
            const double draw = Uniform01(rng);
            const bool hit = draw < p;
            // With damage states (roadmap R1, B4) a hit may leave it heavily damaged and flying on (the runner's draw).
            const bool survives = hit && hit_survives_ && hit_survives_(s.target_id, s.number);
            char detail[480];
            std::snprintf(detail, sizeof(detail),
                          "%s: chance %.2f = %s %.2f x %s track %.2f x zone %.2f x manoeuvre %.2f (%.0f deg/s) x "
                          "crew %.2f (%d mistakes) x height %.2f (%.0f m up)%s; draw %.2f",
                          hit ? "HIT" : "MISS", p, g.target_class.c_str(), base, ToString(s.method), method, zone,
                          manoeuvre, s.max_turn_deg_s, crew, mistakes, altitude, g.agl_m, aim_text, draw);
            if (survives) {
                const std::size_t n = std::strlen(detail);
                std::snprintf(detail + n, sizeof(detail) - n, "; heavily damaged, it flies on");
            }
            log.Record({t, hit ? DebriefEntry::Kind::Hit : DebriefEntry::Kind::Miss, who, s.target_id, detail});
            Finish(s, hit);
            events_.push_back({hit ? EngagementEvent::Kind::Hit : EngagementEvent::Kind::Miss, t, s.target_id, g.az_deg, g.range_m, s.method,
                               std::string(), s.number, MeetingOf(console, s.target_id, g)});
            if (hit && !survives) {
                Aircraft* a = TargetAircraft(world, targets, s.target_id);
                if (a != nullptr) a->alive = false;
            }
        }
    }

    void Finish(Shot& s, bool hit) {
        s.done = true;
        if (hit) {
            ++hits_;
        } else {
            ++misses_;
        }
    }

    void UpdateSearch(double t, const ConsoleData& console, SessionLog& log) {
        picture_.clear();
        strobes_.clear();
        search_antenna_az_deg_ = em_ != nullptr ? Wrap180(em_->SearchAntennaAzimuthDeg() - unit_heading_deg_ + frame_heading_deg_) : kNoAntenna;
        const SearchSensorDef& d = console.search;
        if (!console.equipment.IsReady(d.antenna) || !console.equipment.IsReady(d.transmitter)) return;
        const int scale = console.panel.Get(d.range_control);
        if (scale < 0 || scale >= static_cast<int>(d.range_scales_m.size())) return;
        const std::pair<double, double>& window = d.range_scales_m[static_cast<std::size_t>(scale)];
        const bool mti = !d.mti_control.empty() && console.panel.Get(d.mti_control) == 1;
        if (em_ != nullptr) {  // the search radar's own tracks, in the crew's heading frame
            for (const EmSensorLink::Contact& c : em_->SearchPicture()) {
                if (c.range_m < window.first || c.range_m > window.second) continue;
                const double az = Wrap180(c.true_az_deg - unit_heading_deg_ + frame_heading_deg_);
                Contact blip{c.target_id, c.range_m, az, c.el_deg};
                blip.beam = c.beam;
                blip.snr_db = c.snr_db;
                picture_.push_back(blip);
                if (seen_by_search_.insert(c.target_id).second) {
                    events_.push_back({EngagementEvent::Kind::Contact, t, c.target_id, az, c.range_m, TrackMethod::None, std::string()});
                    char detail[96];
                    std::snprintf(detail, sizeof(detail), "contact %.1f km, azimuth %.0f deg", c.range_m / 1000.0, az);
                    log.Record({t, DebriefEntry::Kind::Scenario, "SOC", c.target_id, detail});
                }
            }
            for (const EmSensorLink::Strobe& st : em_->SearchStrobes()) {
                strobes_.push_back({Wrap180(st.true_az_deg - unit_heading_deg_ + frame_heading_deg_), st.jn_db});
            }
            return;
        }
        // A degraded receiver (checks.hpp) sees only so far into the longest scale (the radar equation's fourth root).
        double reach_m = 0.0;
        for (const auto& sc : d.range_scales_m) reach_m = std::fmax(reach_m, sc.second);
        reach_m *= ReceiverRangeFactor(ReceiverLossDb(console, true));
        for (const auto& kv : geo_) {
            const Geometry& g = kv.second;
            if (!g.alive || g.range_m < window.first || g.range_m > window.second || g.range_m > reach_m || !g.Los()) continue;
            if (mti ? g.range_m > d.mti_max_range_m : g.agl_m < tuning_.clutter_altitude_m) continue;
            picture_.push_back({kv.first, g.range_m, g.az_deg, g.el_deg});
            if (seen_by_search_.insert(kv.first).second) {
                events_.push_back({EngagementEvent::Kind::Contact, t, kv.first, g.az_deg, g.range_m, TrackMethod::None, std::string()});
                char detail[96];
                std::snprintf(detail, sizeof(detail), "contact %.1f km, azimuth %.0f deg", g.range_m / 1000.0, g.az_deg);
                log.Record({t, DebriefEntry::Kind::Scenario, "SOC", kv.first, detail});
            }
        }
    }

    static double Toward(double from, double to, double max_step) {
        const double d = to - from;
        return std::fabs(d) <= max_step ? to : from + (d > 0.0 ? max_step : -max_step);
    }

    // The aiming crew turn their wheels toward the nearest contact, as the scope shows it. A locked wheel doesn't turn.
    void Aim(double dt, ConsoleData& console, const AimCrew& crew) {
        if (!crew.azimuth && !crew.elevation && !crew.range && !crew.advise) return;
        const TrackSensorDef& d = console.track;
        struct Aimpoint {
            double range_m = 0.0;
            double az_deg = 0.0;  // the crew's frame
            double el_deg = 0.0;
        };
        Aimpoint best;
        bool have = false;
        std::string best_id;
        bool range_known = false;
        for (const Contact& c : picture_) {  // the target the commander ordered taken, else the nearest
            if (crew.ignore.count(c.target_id) != 0) continue;
            const bool assigned = !crew.assigned.empty() && c.target_id == crew.assigned;
            const bool keep_assigned = have && !crew.assigned.empty() && best_id == crew.assigned;
            if (!have || assigned || (!keep_assigned && c.range_m < best.range_m)) {
                best = {c.range_m, c.azimuth_deg, c.elevation_deg};
                best_id = c.target_id;
                have = true;
            }
            range_known = true;
        }
        const bool tv_search = !d.tv_camera.empty() && console.equipment.IsReady(d.tv_camera);
        bool from_board = false;
        double board_true_az = 0.0;
        std::map<std::string, double> board_range;  // each designation's range, led along its track to now
        if (!have && tv_search && (board_ != nullptr || c2_ != nullptr)) {  // radars silent: the last designations, a minute old at worst
            double best_r = tuning_.plotting_board_range_m;
            bool have_assigned = false;  // the target the commander ordered taken, else the nearest
            const std::vector<BoardMark> marks = c2_ != nullptr ? c2_->Known(time_) : board_->Known(time_);
            for (const BoardMark& newest : marks) {
                // The crew leads a designation along the track of plots (the board shows the last few): from its two newest
                // marks, carried forward to now.
                const BoardMark* before = nullptr;
                bool latest = true;
                for (const BoardMark& o : marks) {
                    if (o.target_id != newest.target_id || &o == &newest) continue;
                    if (o.time_s > newest.time_s) latest = false;
                    if (o.time_s < newest.time_s && (before == nullptr || o.time_s > before->time_s)) before = &o;
                }
                if (!latest) continue;
                BoardMark m = newest;
                if (before != nullptr && newest.time_s - before->time_s > 1.0) {
                    const Vec3 vel = (newest.position - before->position) / (newest.time_s - before->time_s);
                    m.position = newest.position + vel * (time_ - newest.time_s);
                }
                const PlottingBoard::Designation des = PlottingBoard::Designate(m, unit_);
                board_range[m.target_id] = des.range_m;
                const bool assigned = !crew.assigned.empty() && m.target_id == crew.assigned;
                if (des.range_m > tuning_.plotting_board_range_m || have_assigned || (!assigned && des.range_m > best_r)) continue;
                have_assigned = assigned;
                best_r = des.range_m;
                best = {des.range_m, Wrap180(des.azimuth_deg), des.elevation_deg};
                best_id = m.target_id;
                board_true_az = Wrap180(des.azimuth_deg);
                have = true;
                from_board = true;
            }
        } else if (!have && tv_search) {  // radars silent: azimuth from the plotting board (no board: the truth)
            const Geometry* near_g = nullptr;
            for (const auto& kv : geo_) {
                const Geometry& g = kv.second;
                if (g.alive && g.range_m <= tuning_.plotting_board_range_m &&
                    (near_g == nullptr || g.range_m < near_g->range_m)) {
                    near_g = &g;
                }
            }
            if (near_g != nullptr) {
                best = {near_g->range_m, near_g->az_deg, near_g->el_deg};
                board_true_az = near_g->true_az_deg;
                have = true;
                from_board = true;
            }
        }
        if (!have) {
            tv_search_s_ = 0.0;
            return;
        }
        if (from_board) {
            // On the board's word alone the target may be anywhere near the mark (plotted a scan or two ago, read out up to
            // a minute ago). Once it shows on his TV screen the crew centre it there; until then, within the TV's reach, they
            // search: the azimuth swept across the sector each side of the designation, the elevation a field height up or
            // down each sweep.
            auto on_screen = geo_.find(candidate_);
            if (candidate_method_ == TrackMethod::Tv && on_screen != geo_.end() && on_screen->second.alive) {
                best = {on_screen->second.range_m, on_screen->second.az_deg, on_screen->second.el_deg};
                best_id = on_screen->first;
                board_true_az = on_screen->second.true_az_deg;
                tv_search_s_ = 0.0;
            } else if (tuning_.tv_search_half_deg > 0.0 && tuning_.aim_az_rate_deg_s > 0.0 && best.range_m <= tuning_.tv_max_range_m) {
                const double sweep_s = 2.0 * tuning_.tv_search_half_deg / (tuning_.aim_az_rate_deg_s * crew.az_rate_factor);
                const double phase = std::fmod(tv_search_s_, 2.0 * sweep_s) / sweep_s;  // 0..2: out and back
                const double offset = tuning_.tv_search_half_deg * (phase < 1.0 ? 2.0 * phase - 1.0 : 3.0 - 2.0 * phase);
                const int sweeps = static_cast<int>(tv_search_s_ / sweep_s);
                const int bars = tuning_.tv_search_bars;
                const double bar = static_cast<double>(sweeps % bars - (bars - 1) / 2);
                board_true_az = Wrap180(board_true_az + offset);
                best.el_deg += bar * 2.0 * TvHalfFov(console) * d.fov_height_ratio;
                tv_search_s_ += dt;
            }
        } else {
            tv_search_s_ = 0.0;
        }
        const bool az_locked = !d.lock_control.empty() && console.panel.Get(d.lock_control) < 1;
        if ((crew.azimuth || crew.advise) && !az_locked) {
            const double wheel_az = console.panel.GetValue(d.az_wheel);
            // The board gives true azimuth, set on the wheel as it is: right only if the vehicle is oriented.
            const double want_az = WheelAzimuth(from_board ? board_true_az : best.az_deg, wheel_az, d.az_limit_deg);
            Want(d.az_wheel, want_az, best_id, crew.assigned);
            if (crew.azimuth) console.panel.SetValue(d.az_wheel, Toward(wheel_az, want_az, tuning_.aim_az_rate_deg_s * crew.az_rate_factor * dt));
        }
        if (crew.range || crew.advise) {
            double want_r = -1.0;
            if (crew.range_knows == nullptr) {
                if (range_known) want_r = best.range_m;
            } else {  // his own range indicator first, then the board's range led on, then what he was told
                for (const Contact& c : track_returns_) {
                    if (c.target_id == best_id) want_r = c.range_m;
                }
                // The echo shows on his indicator only as the elevation search's beam crosses the target (once a sweep);
                // between, he keeps the gate where he saw it, led on as he saw it close (sam3d: back on the range he was
                // told, up to a report old, the gate swung off the echo between sweeps and a high target was never
                // captured).
                IndicatorEcho& seen = indicator_echo_[best_id];
                if (want_r >= 0.0) {
                    const double gap_s = time_ - seen.t;
                    if (seen.t >= 0.0 && gap_s > 0.05 && gap_s <= kIndicatorMemoryS) {
                        const double rate = (want_r - seen.range_m) / gap_s;
                        seen.rate_mps = seen.has_rate ? 0.5 * (seen.rate_mps + rate) : rate;
                        seen.has_rate = true;
                    } else if (gap_s > kIndicatorMemoryS) {
                        seen.has_rate = false;
                    }
                    seen.range_m = want_r;
                    seen.t = time_;
                } else if (seen.t >= 0.0 && time_ - seen.t <= kIndicatorMemoryS) {
                    want_r = std::fmax(0.0, seen.range_m + (seen.has_rate ? seen.rate_mps * (time_ - seen.t) : 0.0));
                }
                const auto led = board_range.find(best_id);
                if (want_r < 0.0 && led != board_range.end()) want_r = led->second;
                if (want_r < 0.0) {
                    const KnownTarget* k = crew.range_knows->Find(best_id);
                    if (k != nullptr && k->has_range) want_r = k->range_m;
                }
            }
            if (want_r >= 0.0) {
                Want(d.range_wheel, want_r, best_id, crew.assigned);
                const double wheel_r = console.panel.GetValue(d.range_wheel);
                if (crew.range) console.panel.SetValue(d.range_wheel, Toward(wheel_r, want_r, tuning_.aim_range_rate_mps * crew.range_rate_factor * dt));
            }
        }
        // The elevation seat aims by the TV, or by the elevation-search indicator once the target shows on it
        // (under the azimuth line while the tracking radar radiates).
        bool on_indicator = false;
        if (d.beam_width_deg > 0.0) {
            for (const Contact& c : track_returns_) on_indicator = on_indicator || c.target_id == best_id;
        }
        if ((crew.elevation || crew.advise) && (tv_search || on_indicator)) {
            Want(d.el_wheel, best.el_deg, best_id, crew.assigned);
            const double wheel_el = console.panel.GetValue(d.el_wheel);
            if (crew.elevation) console.panel.SetValue(d.el_wheel, Toward(wheel_el, best.el_deg, tuning_.aim_el_rate_deg_s * crew.el_rate_factor * dt));
        }
    }

    static double TvHalfFov(const ConsoleData& console) { return 0.5 * TvFieldOfViewDeg(console); }
    // Where the wheels' NPCs would bring them (AimCrew::advise), by wheel id: the value, the target it is on, when.
    struct WheelWant {
        double value = 0.0;
        std::string target;
        double t = 0.0;
    };
    std::map<std::string, WheelWant> wanted_;
    // Where the range operator last saw each target's echo on his range indicator, and how fast it moved there.
    struct IndicatorEcho {
        double range_m = 0.0;
        double t = -1.0;
        double rate_mps = 0.0;
        bool has_rate = false;
    };
    std::map<std::string, IndicatorEcho> indicator_echo_;
    static constexpr double kIndicatorMemoryS = 6.0;  // sam3d: three sweeps of the elevation search
    // A want not renewed this long is gone (the NPC would leave the wheel). One on the target the commander ordered taken
    // isn't replaced by another target's for kOrderedHoldS: the ordered target out of the picture for a few scans (a low
    // flier in the clutter) leaves the wheel where it was last seen, it doesn't send it to the next echo (sam3d: an NPC's
    // wheel barely moves in such a moment; a mark that flips between targets would turn a player's onto the wrong one).
    static constexpr double kWantFreshS = 1.0;
    static constexpr double kOrderedHoldS = 8.0;
    void Want(const std::string& wheel, double value, const std::string& target = std::string(), const std::string& assigned = std::string()) {
        const auto it = wanted_.find(wheel);
        if (it != wanted_.end() && !assigned.empty() && target != assigned && it->second.target == assigned && time_ - it->second.t < kOrderedHoldS) {
            return;
        }
        wanted_[wheel] = {value, target, time_};
    }

public:
    // Where the NPC at a wheel would bring it now (with AimCrew::advise on): false when he would leave it.
    bool WheelWanted(const std::string& wheel, double& value) const {
        const auto it = wanted_.find(wheel);
        if (it == wanted_.end() || time_ - it->second.t > kWantFreshS) return false;
        value = it->second.value;
        return true;
    }
    // Whether the equipment turns this hand wheel itself now, and why (nullptr: a hand turns it): the tracking servo on a
    // radar lock (the angles, and the range while the radar has it), the elevation search scanning the antenna while
    // nothing is tracked, ПОЛУАВТОМАТ's range. A hand on it changes nothing then; the helper offers no such wheel.
    const char* WheelDrivenBy(const ConsoleData& console, const std::string& wheel) const {
        const TrackSensorDef& d = console.track;
        const bool angle = wheel == d.az_wheel || wheel == d.el_wheel;
        if ((method_ == TrackMethod::Radar || method_ == TrackMethod::RadarOnJam) && !tracked_.empty()) {
            if (angle) return "the tracking radar holds the target: its servo turns the antenna";
            if (wheel == d.range_wheel && method_ == TrackMethod::Radar && RangeKnown(console)) return "the tracking radar holds the target's range";
        }
        if (method_ == TrackMethod::Tv && wheel == d.range_wheel && RangeFrom(console) == RangeSource::RangeOnly) {
            return "ПОЛУАВТОМАТ follows the target's range";
        }
        if (method_ == TrackMethod::None && wheel == d.el_wheel && el_beam_ >= 0 && !d.el_search_mode.empty() &&
            console.equipment.IsReady(d.el_search_mode)) {
            return "the elevation search scans the antenna up and down";
        }
        return nullptr;
    }

private:

    void UpdateTrackReturns(const ConsoleData& console) {
        track_returns_.clear();
        const TrackSensorDef& d = console.track;
        if (!console.equipment.IsReady(d.transmitter)) return;
        if (em_ != nullptr) {  // echoes the antenna's beam really picks up, wherever the range gate is
            std::string locked;
            const bool is_locked = method_ == TrackMethod::Radar && em_->Locked(&locked);
            for (const auto& kv : geo_) {
                const Geometry& g = kv.second;
                if (!g.alive || g.range_m > d.max_range_m) continue;
                if ((is_locked && kv.first == locked) || em_->EchoVisible(kv.first, swept_low_deg_, swept_high_deg_)) {
                    track_returns_.push_back({kv.first, g.range_m, g.az_deg, g.el_deg});
                    if (kv.first == tracked_) {
                        range_echo_for_ = tracked_;
                        range_echo_s_ = time_;
                    }
                }
            }
            return;
        }
        const double wheel_az = console.panel.GetValue(d.az_wheel);
        const double reach_m = TrackReachM(console);
        for (const auto& kv : geo_) {
            const Geometry& g = kv.second;
            if (!g.alive || g.range_m > reach_m || !g.Los()) continue;
            const bool in_beam =
                std::fabs(WheelAzimuth(g.az_deg, wheel_az, d.az_limit_deg) - wheel_az) <= tuning_.az_tolerance_deg;
            if (in_beam || (kv.first == tracked_ && method_ == TrackMethod::Radar)) {
                track_returns_.push_back({kv.first, g.range_m, g.az_deg, g.el_deg});
            }
        }
    }

    // The tracking radar's reach without the EM layer: its range, less what a degraded receiver costs (checks.hpp).
    static double TrackReachM(const ConsoleData& console) {
        return console.track.max_range_m * ReceiverRangeFactor(ReceiverLossDb(console, false));
    }

    // Why a lock on target g by `method` can't be held right now; nullptr if it can.
    const char* LockProblem(const ConsoleData& console, const Geometry& g, TrackMethod method) const {
        const TrackSensorDef& d = console.track;
        const Equipment& eq = console.equipment;
        if (!g.alive) return "target down";
        if (!eq.IsReady(d.slew)) return "antenna not free to turn";
        if ((method == TrackMethod::Radar || method == TrackMethod::RadarOnJam) && em_ != nullptr) {  // the radar equation decides, not these rules
            if (!eq.IsReady(d.transmitter)) return "transmitter off";
            return nullptr;
        }
        if (!g.Los()) return "no line of sight";
        if (g.angular_rate_deg_s > tuning_.max_angular_rate_deg_s) return "target crossing too fast";
        if (method == TrackMethod::Radar) {
            if (!eq.IsReady(d.transmitter)) return "transmitter off";
            if (g.range_m > TrackReachM(console)) return "beyond tracking range";
            if (g.agl_m < tuning_.track_min_altitude_m) return "target too low for the radar";
            if (g.agl_m < tuning_.track_clutter_altitude_m && !d.mti_control.empty() && console.panel.Get(d.mti_control) != 1) {
                return "target lost in ground clutter (СДЦ off)";
            }
            return nullptr;
        }
        if (d.tv_mode.empty() || !eq.IsReady(d.tv_mode) || !eq.IsReady(d.tv_camera)) return "TV tracking off";
        const em::OpticalLook look = TvLookAt(console, g);
        if (!look.seen) return look.why_not;
        return nullptr;
    }

    // The TV's look at a target's geometry: contrast against the anchored threshold, lines through the lens in use.
    em::OpticalLook TvLookAt(const ConsoleData& console, const Geometry& g) const {
        const double threshold = optical_.contrast_threshold > 0.0
                                     ? optical_.contrast_threshold
                                     : em::AnchorThreshold(optical_.inherent_contrast, tuning_.tv_max_range_m, em::kReferenceVisibilityM);
        const double fov_h = DegToRad(TvFieldOfViewDeg(console) * console.track.fov_height_ratio);
        em::OpticalConditions seen = optics_;  // through the light filter in the beam (СВЕТОФИЛЬТР)
        const TrackSensorDef& d = console.track;
        if (!d.filter_control.empty()) {
            const int f = console.panel.Get(d.filter_control);
            if (f >= 0 && f < static_cast<int>(d.filter_visibility.size())) seen.visibility_m *= d.filter_visibility[static_cast<std::size_t>(f)];
        }
        return em::Look(optical_, threshold, seen, g.range_m, g.size_m, fov_h, g.Los(), g.CloudTransmission());
    }

    // Where the system's range comes from now: the tracking radar's lock, its range-only mode (ПОЛУАВТОМАТ, angles by
    // the TV), or by hand: angles from the TV or from the radar on a jammer, and the range operator keeping the range
    // wheel on the target's blip on the search scope (Korovin: in heavy jamming, angles from the TV sight, range from
    // the search radar), or, with the search radar silent or jammed too, to the range the battery commander last gave
    // for it (the plotting board's designation, up to a minute old). By hand the range is the wheel's, whoever turns it.
    enum class RangeSource { None, Radar, RangeOnly, Search, Board, TvSize };
    RangeSource RangeFrom(const ConsoleData& console) const {
        if (method_ == TrackMethod::Radar) return RangeSource::Radar;
        const TrackSensorDef& d = console.track;
        if (method_ == TrackMethod::Tv && !d.range_only_mode.empty() && console.equipment.IsReady(d.range_only_mode) &&
            RangeOnlyEcho()) {
            return RangeSource::RangeOnly;
        }
        if (method_ == TrackMethod::Tv || method_ == TrackMethod::RadarOnJam) {
            if (SearchContact(tracked_) != nullptr) return RangeSource::Search;
            if (BoardRange(tracked_) > 0.0) return RangeSource::Board;
        }
        if (method_ == TrackMethod::Tv && tv_range_estimate_m_ > 0.0) return RangeSource::TvSize;
        return RangeSource::None;
    }
    // The range-only radar ranges on the tracked target's echo in its beam. With the EM layer the echo can be drowned (a
    // noise jammer on the target, too far, under the ground): then there is no range from it, and the range is by hand.
    // It coasts through a short fade on the TV's memory time (the same memory mode: ePap).
    bool RangeOnlyEcho() const {
        if (em_ == nullptr) return true;
        return range_echo_for_ == tracked_ && !tracked_.empty() && time_ - range_echo_s_ <= tuning_.tv_memory_s + 1e-9;
    }
    static bool ByHand(RangeSource s) { return s == RangeSource::Search || s == RangeSource::Board || s == RangeSource::TvSize; }

    // The range the battery commander last gave for this target (its newest board mark), 0 if none.
    double BoardRange(const std::string& id) const {
        if (c2_ == nullptr && board_ == nullptr) return 0.0;
        double range = 0.0, newest = -1.0;
        for (const BoardMark& m : c2_ != nullptr ? c2_->Known(time_) : board_->Known(time_)) {
            if (m.target_id != id || m.time_s < newest) continue;
            newest = m.time_s;
            range = PlottingBoard::Designate(m, unit_).range_m;
        }
        return range;
    }
    bool RangeKnown(const ConsoleData& console) const { return RangeFrom(console) != RangeSource::None; }

    const Contact* SearchContact(const std::string& id) const {
        for (const Contact& c : picture_) {
            if (c.target_id == id) return &c;
        }
        return nullptr;
    }

    // The TV and the tracking antenna are one mount: with the TV on the target the radar's beam is too.
    void SlaveAntennaToTv(const ConsoleData& console) {
        if (em_ == nullptr) return;
        em_->ClearDesignation();
        const TrackSensorDef& d = console.track;
        em_->PointTrackAntenna(IndicatedToTrueDeg(console.panel.GetValue(d.az_wheel)), console.panel.GetValue(d.el_wheel));
    }

    // ПОЛУАВТОМАТ engaged with no echo to range on (drowned in the jamming): said once for each target, and again when
    // the echo comes back.
    void NoteRangeOnlyEcho(double t, const ConsoleData& console, SessionLog& log) {
        const TrackSensorDef& d = console.track;
        const bool engaged = !d.range_only_mode.empty() && console.equipment.IsReady(d.range_only_mode);
        const bool lost = engaged && !RangeOnlyEcho();
        if (tracked_ != range_only_for_) {
            range_only_for_ = tracked_;
            range_only_lost_ = false;
        }
        if (lost == range_only_lost_) return;
        range_only_lost_ = lost;
        log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_,
                    lost ? "range-only: no echo in the beam (too weak, or jammed), the range by hand"
                         : "range-only: the echo is back, the range from the radar"});
    }

    // The range by hand: an NPC range operator turns the wheel onto the tracked target's blip on the search scope, or
    // to the range the commander gave.
    void FollowRangeByHand(double dt, ConsoleData& console, const AimCrew& crew) {
        const RangeSource source = RangeFrom(console);
        if (!ByHand(source)) return;
        if (!crew.range) {  // a player's wheel: where the NPC would put it (the helper)
            const Contact* blip = source == RangeSource::Search ? SearchContact(tracked_) : nullptr;
            if (crew.advise && (blip != nullptr || source != RangeSource::Search)) {
                Want(console.track.range_wheel, blip != nullptr ? blip->range_m : BoardRange(tracked_));
            }
            return;
        }
        if (range_bias_for_ != tracked_) {  // a crewmate's error setting a range by hand, one draw per target
            range_bias_for_ = tracked_;
            range_bias_m_ = crew.range_error_m > 0.0 ? crew.range_error_m * AimNormal() : 0.0;
        }
        const double want = (source == RangeSource::Search  ? SearchContact(tracked_)->range_m
                             : source == RangeSource::Board ? BoardRange(tracked_)
                                                            : tv_range_estimate_m_) +
                            range_bias_m_;
        const TrackSensorDef& d = console.track;
        const double wheel_r = console.panel.GetValue(d.range_wheel);
        console.panel.SetValue(d.range_wheel, Toward(wheel_r, want, tuning_.aim_range_rate_mps * crew.range_rate_factor * dt));
    }

    // The jamming gone from the beam, the echo shows on the tracking radar's range indicator: the range operator turns
    // the gate onto it (an NPC by his skill; a player's wheel stays where he puts it, the helper shows where).
    void RangeGateOntoEcho(double dt, ConsoleData& console, const AimCrew& crew, double echo_m) {
        const TrackSensorDef& d = console.track;
        if (!crew.range) {
            if (crew.advise) Want(d.range_wheel, echo_m);
            return;
        }
        const double wheel_r = console.panel.GetValue(d.range_wheel);
        console.panel.SetValue(d.range_wheel, Toward(wheel_r, echo_m, tuning_.aim_range_rate_mps * crew.range_rate_factor * dt));
    }

    // Manual TV tracking: the target has to stay in the lens field around where the wheels point. An NPC in a wheel's seat
    // follows the target a little behind it and no faster than the wheel turns; a wheel in the player's hands stays
    // where the player puts it. A target masked by terrain is carried on at the last rates until the memory runs out.
    // Returns false (and logs why) when the lock is lost.
    // БАЛАНС АВТОМАТА: the range automaton's discriminator off balance holds the gate off the echo's centre, by up to
    // range_balance_m at either end of the knob (by analogy with OK81-4M's БАЛАНС, voenizdat_osa_1991 p119).
    static double RangeBalanceM(const ConsoleData& console) {
        const TrackSensorDef& d = console.track;
        if (d.range_balance_control.empty()) return 0.0;
        const ControlDef* c = console.panel.Find(d.range_balance_control);
        const double mid = 0.5 * (c->min_value + c->max_value);
        const double half = 0.5 * (c->max_value - c->min_value);
        return (console.panel.GetValue(d.range_balance_control) - mid) / half * d.range_balance_m;
    }

    // ПА, aided tracking (voenizdat_osa_1991 p87-88, p73, p85): the wheels' turns feed an integrator per channel that
    // turns the antenna on at the rate it holds, so it carries on when the hand stops (and through a masked TV picture:
    // the memory). Entered from a radar track it takes over at the target's rate (the follow-ups track by rate in ТСЦ).
    // БАЛАНС ПА clears a channel's rate (SAM3D's reading of the button). Every turn counts, the hand's or an NPC's.
    void AidTracking(double dt, ConsoleData& console) {
        const TrackSensorDef& d = console.track;
        const Equipment& eq = console.equipment;
        const double az = console.panel.GetValue(d.az_wheel);
        const double el = console.panel.GetValue(d.el_wheel);
        const bool on = d.pa_gain_per_s > 0.0 && eq.IsReady(d.tv_mode) && eq.IsReady(d.slew);
        if (!on) {
            if (dt > 0.0) {  // the wheels' rate as the follow-ups see it (to take over from a radar track)
                const double k = 0.3;
                wheel_rate_az_deg_s_ += k * ((az - aid_last_az_) / dt - wheel_rate_az_deg_s_);
                wheel_rate_el_deg_s_ += k * ((el - aid_last_el_) / dt - wheel_rate_el_deg_s_);
            }
            aiding_ = false;
            aid_rate_az_deg_s_ = aid_rate_el_deg_s_ = 0.0;
            aid_last_az_ = az;
            aid_last_el_ = el;
            return;
        }
        if (!aiding_) {
            aiding_ = true;
            const bool radar = method_ == TrackMethod::Radar || method_ == TrackMethod::RadarOnJam;
            aid_rate_az_deg_s_ = radar ? wheel_rate_az_deg_s_ : 0.0;
            aid_rate_el_deg_s_ = radar ? wheel_rate_el_deg_s_ : 0.0;
        } else {
            aid_rate_az_deg_s_ += d.pa_gain_per_s * (az - aid_last_az_);
            aid_rate_el_deg_s_ += d.pa_gain_per_s * (el - aid_last_el_);
        }
        if (!d.pa_balance_az.empty() && console.panel.Get(d.pa_balance_az) == 1) aid_rate_az_deg_s_ = 0.0;
        if (!d.pa_balance_el.empty() && console.panel.Get(d.pa_balance_el) == 1) aid_rate_el_deg_s_ = 0.0;
        aid_rate_az_deg_s_ = std::clamp(aid_rate_az_deg_s_, -d.pa_max_az_deg_s, d.pa_max_az_deg_s);
        aid_rate_el_deg_s_ = std::clamp(aid_rate_el_deg_s_, -d.pa_max_el_deg_s, d.pa_max_el_deg_s);
        console.panel.SetValue(d.az_wheel, az + aid_rate_az_deg_s_ * dt);
        console.panel.SetValue(d.el_wheel, el + aid_rate_el_deg_s_ * dt);
        aid_last_az_ = console.panel.GetValue(d.az_wheel);
        aid_last_el_ = console.panel.GetValue(d.el_wheel);
    }

    // The fast slew lever (ВЛЕВО — 0 — ВПРАВО): off its middle, the drive turns the antenna at its rate, left
    // anticlockwise. In РУ or ЦУ only (voenizdat_osa_1991 p87-88): no target held (a track drives the antenna itself)
    // and not in ПА, the TV's angle tracking; the antenna free to turn and the azimuth wheel unlocked (SetValue keeps
    // to the wheel's lock and its ±330° stops).
    void Slew(double dt, ConsoleData& console) {
        const TrackSensorDef& d = console.track;
        if (d.slew_control.empty() || !console.equipment.IsReady(d.slew)) return;
        if (!d.tv_mode.empty() && console.equipment.IsReady(d.tv_mode)) return;
        const int lever = console.panel.Get(d.slew_control);
        if (lever == 1) return;
        const double sign = lever == 0 ? -1.0 : 1.0;
        console.panel.Nudge(d.az_wheel, sign * d.slew_rate_deg_s * dt);
    }

    bool TrackTvByHand(double t, double dt, ConsoleData& console, SessionLog& log, const AimCrew& crew) {
        const TrackSensorDef& d = console.track;
        const Equipment& eq = console.equipment;
        const Geometry& g = geo_.at(tracked_);
        const char* problem = nullptr;
        if (!g.alive) {
            problem = "target down";
        } else if (!eq.IsReady(d.slew)) {
            problem = "antenna not free to turn";
        } else if (d.tv_mode.empty() || !eq.IsReady(d.tv_mode) || !eq.IsReady(d.tv_camera)) {
            problem = "TV tracking off";
        } else if (const char* unseen = TvLookAt(console, g).why_not) {
            if (std::strcmp(unseen, "no line of sight") != 0) problem = unseen;  // masked: the memory below carries it
        }
        const double wheel_az = console.panel.GetValue(d.az_wheel);
        const double wheel_el = console.panel.GetValue(d.el_wheel);
        double error_deg = 0.0;
        if (problem == nullptr) {
            if (!g.Los()) {
                tv_masked_s_ += dt;
                if (tv_masked_s_ > tuning_.tv_memory_s) {
                    problem = "masked: the memory ran out";
                }  // memory: ПА's integrator carries the antenna on at its rates (AidTracking)
            } else {
                tv_masked_s_ = 0.0;
                const double az_err = WheelAzimuth(g.az_deg, wheel_az, d.az_limit_deg) - wheel_az;
                const double el_err = g.el_deg - wheel_el;
                const double half = TvHalfFov(console);
                if (std::fabs(az_err) > half || std::fabs(el_err) > half * d.fov_height_ratio) {
                    problem = "target left the TV field";
                } else {
                    error_deg = std::sqrt(az_err * az_err + el_err * el_err);
                }
            }
        }
        if (problem != nullptr) {
            log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, std::string("track lost: ") + problem});
            events_.push_back({EngagementEvent::Kind::TrackLost, t, tracked_, 0.0, 0.0, method_, problem});
            method_ = TrackMethod::None;
            tracked_.clear();
            tv_masked_s_ = 0.0;
            return false;
        }
        if (g.Los() && crew.advise) {  // where the target is now, for a player's wheels (the helper)
            if (d.lock_control.empty() || console.panel.Get(d.lock_control) >= 1) Want(d.az_wheel, WheelAzimuth(g.az_deg, wheel_az, d.az_limit_deg));
            Want(d.el_wheel, g.el_deg);
        }
        if (g.Los()) {
            // The NPC seats follow the target as it was a moment ago (each seat's own lag), with their own aim error.
            double az = g.az_deg, el = g.el_deg;
            const double az_t = time_ - (crew.az_lag_s >= 0.0 ? crew.az_lag_s : tuning_.tv_npc_delay_s);
            const double el_t = time_ - (crew.el_lag_s >= 0.0 ? crew.el_lag_s : tuning_.tv_npc_delay_s);
            for (const std::array<double, 3>& smp : g.history) {
                if (smp[0] <= az_t) az = smp[1];
                if (smp[0] <= el_t) el = smp[2];
            }
            if (crew.az_noise_deg > 0.0) az += crew.az_noise_deg * AimNormal();
            if (crew.el_noise_deg > 0.0) el += crew.el_noise_deg * AimNormal();
            // The narrow lens magnifies the picture: they hold the target as closely on the screen, so their error in
            // angle shrinks with the field (sam3d; the wide lens is the reference the seat's lag and noise are set for).
            if (d.fov_wide_deg > 0.0) {
                const double magnified = TvFieldOfViewDeg(console) / d.fov_wide_deg;
                az = g.az_deg + (az - g.az_deg) * magnified;
                el = g.el_deg + (el - g.el_deg) * magnified;
            }
            const bool az_locked = !d.lock_control.empty() && console.panel.Get(d.lock_control) < 1;
            if (crew.azimuth && !az_locked) {
                console.panel.SetValue(d.az_wheel, Toward(wheel_az, WheelAzimuth(az, wheel_az, d.az_limit_deg),
                                                           tuning_.aim_az_rate_deg_s * crew.az_rate_factor * dt));
            }
            if (crew.elevation) {
                console.panel.SetValue(d.el_wheel, Toward(wheel_el, el, tuning_.aim_el_rate_deg_s * crew.el_rate_factor * dt));
            }
            for (Shot& s : shots_) {
                if (!s.done && s.method == TrackMethod::Tv && s.target_id == tracked_) {
                    s.tv_error_sum_deg_s += error_deg * dt;
                    s.tv_time_s += dt;
                }
            }
        }
        if (RangeFrom(console) == RangeSource::RangeOnly) console.panel.SetValue(d.range_wheel, g.range_m + RangeBalanceM(console));
        NoteRangeOnlyEcho(t, console, log);
        FollowRangeByHand(dt, console, crew);
        antenna_el_deg_ = swept_low_deg_ = swept_high_deg_ = console.panel.GetValue(d.el_wheel);
        SlaveAntennaToTv(console);
        return true;
    }

    // The tracking radar follows a jammer in angle (no range). The servo turns the wheels to the measured angles; the
    // range gate stays on the range wheel, so the radar takes the echo again by itself if it burns through. When the
    // noise stops, the radar carries on at the last angular rates (the memory mode, the TV's memory time: ePap) while the
    // range operator brings the gate onto the echo, now on his range indicator; with the echo in the gate the radar locks
    // (the burn-through below). Returns false (and logs why) when there is nothing left to follow.
    bool TrackJammer(double t, double dt, ConsoleData& console, SessionLog& log, const AimCrew& crew) {
        const TrackSensorDef& d = console.track;
        const Geometry& g = geo_.at(tracked_);
        const char* problem = LockProblem(console, g, TrackMethod::RadarOnJam);
        std::string id;
        EmSensorLink::Contact est;
        if (problem == nullptr && em_->Locked(&id, &est) && id == tracked_) {
            method_ = TrackMethod::Radar;
            char detail[96];
            std::snprintf(detail, sizeof(detail), "burn-through: the echo is back in the gate at %.1f km, radar range again", est.range_m / 1000.0);
            log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, detail});
            events_.push_back({EngagementEvent::Kind::BurnThrough, t, tracked_, 0.0, est.range_m, TrackMethod::Radar, std::string()});
            jam_quiet_ = false;
            return true;
        }
        const bool jammed = em_->JamTracked(&id, &est) && id == tracked_;
        if (problem == nullptr && !jammed && jam_angles_for_ == tracked_) {
            // The strobe gone (the noise stopped, or flickers below the strobe threshold): the memory, said once a target.
            if (!jam_quiet_) {
                jam_quiet_ = true;
                jam_quiet_s_ = t;
                if (jam_quiet_said_for_ != tracked_) {
                    jam_quiet_said_for_ = tracked_;
                    log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_,
                                "the jamming stopped: memory on the last angles, the range gate onto the echo"});
                }
            }
            if (t - jam_quiet_s_ > tuning_.tv_memory_s + 1e-9) {
                problem = "the jamming stopped: the memory ran out before the gate took the echo";
            } else {
                const double held_s = t - jam_meas_s_;
                const double true_az = Wrap180(jam_az_deg_ + jam_rate_az_deg_s_ * held_s);
                const double el = jam_el_deg_ + jam_rate_el_deg_s_ * held_s;
                const double az_deg = Wrap180(true_az - unit_heading_deg_ + frame_heading_deg_);
                console.panel.SetValue(d.az_wheel, WheelAzimuth(az_deg, console.panel.GetValue(d.az_wheel), d.az_limit_deg));
                console.panel.SetValue(d.el_wheel, el);
                RangeGateOntoEcho(dt, console, crew, g.range_m);
                em_->Designate(true_az, el, console.panel.GetValue(d.range_wheel));
                antenna_el_deg_ = swept_low_deg_ = swept_high_deg_ = el;
                return true;
            }
        } else if (problem == nullptr && !jammed) {
            problem = "the jamming stopped: nothing to follow in angle";
        }
        if (problem != nullptr) {
            log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, std::string("track lost: ") + problem});
            events_.push_back({EngagementEvent::Kind::TrackLost, t, tracked_, 0.0, 0.0, method_, problem});
            em_->ClearLock();
            method_ = TrackMethod::None;
            tracked_.clear();
            return false;
        }
        // What the memory would carry on with: the strobe's angles, smoothed (they are as noisy as the jamming makes
        // them), and their slow rates.
        if (jam_angles_for_ != tracked_) {
            jam_angles_for_ = tracked_;
            jam_rate_az_deg_s_ = jam_rate_el_deg_s_ = 0.0;
            jam_az_deg_ = est.true_az_deg;
            jam_el_deg_ = est.el_deg;
        } else if (t - jam_meas_s_ > 0.0) {
            const double since = t - jam_meas_s_;
            const double held_az = Wrap180(jam_az_deg_ + jam_rate_az_deg_s_ * since);
            const double held_el = jam_el_deg_ + jam_rate_el_deg_s_ * since;
            const double k_angle = 0.2, k_rate = 0.05;
            const double az_err = Wrap180(est.true_az_deg - held_az), el_err = est.el_deg - held_el;
            jam_az_deg_ = Wrap180(held_az + k_angle * az_err);
            jam_el_deg_ = held_el + k_angle * el_err;
            jam_rate_az_deg_s_ += k_rate * az_err / since;
            jam_rate_el_deg_s_ += k_rate * el_err / since;
        }
        jam_quiet_ = false;
        jam_meas_s_ = t;
        const double az_deg = Wrap180(est.true_az_deg - unit_heading_deg_ + frame_heading_deg_);
        console.panel.SetValue(d.az_wheel, WheelAzimuth(az_deg, console.panel.GetValue(d.az_wheel), d.az_limit_deg));
        console.panel.SetValue(d.el_wheel, est.el_deg);
        FollowRangeByHand(dt, console, crew);
        em_->Designate(est.true_az_deg, est.el_deg, console.panel.GetValue(d.range_wheel));
        antenna_el_deg_ = swept_low_deg_ = swept_high_deg_ = est.el_deg;
        return true;
    }

    void UpdateTrack(double t, double dt, ConsoleData& console, SessionLog& log, const AimCrew& crew) {
        const TrackSensorDef& d = console.track;
        if (method_ == TrackMethod::Tv && tuning_.has_tv_manual) {
            if (TrackTvByHand(t, dt, console, log, crew)) return;
        } else if (method_ == TrackMethod::RadarOnJam && em_ != nullptr) {
            if (TrackJammer(t, dt, console, log, crew)) return;
        } else if (method_ != TrackMethod::None) {
            const Geometry& g = geo_.at(tracked_);
            const char* problem = LockProblem(console, g, method_);
            // The radar's own lock: the filter's estimate drives the servo, and a lock that has gone is lost. If the echo
            // went because jamming drowned it, the radar follows the jammer in angle instead (no range).
            const bool radar_em = method_ == TrackMethod::Radar && em_ != nullptr;
            EmSensorLink::Contact estimate;
            if (problem == nullptr && radar_em) {
                std::string id;
                if (!em_->Locked(&id, &estimate) || id != tracked_) {
                    if (em_->JamTracked(&id) && id == tracked_) {
                        method_ = TrackMethod::RadarOnJam;
                        log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_,
                                    "range lost in the jamming: the radar follows the jammer in angle (ПОМЕХА: method N)"});
                        events_.push_back({EngagementEvent::Kind::OnJammer, t, tracked_, g.az_deg, 0.0, TrackMethod::RadarOnJam, std::string()});
                        if (TrackJammer(t, dt, console, log, crew)) return;  // false: it logged why and dropped the track
                    } else {
                        problem = "radar lost the echo";
                    }
                }
            }
            if (method_ == TrackMethod::None) {
                // handed over to the jammer and lost at once: look again below
            } else if (problem == nullptr) {  // the tracking servo follows the target
                const double az_deg = radar_em ? Wrap180(estimate.true_az_deg - unit_heading_deg_ + frame_heading_deg_) : g.az_deg;
                const double el_deg = radar_em ? estimate.el_deg : g.el_deg;
                const double range_m = radar_em ? estimate.range_m : g.range_m;
                console.panel.SetValue(d.az_wheel, WheelAzimuth(az_deg, console.panel.GetValue(d.az_wheel), d.az_limit_deg));
                console.panel.SetValue(d.el_wheel, el_deg);
                if (RangeKnown(console)) console.panel.SetValue(d.range_wheel, range_m + RangeBalanceM(console));
                antenna_el_deg_ = swept_low_deg_ = swept_high_deg_ = el_deg;
                if (method_ == TrackMethod::Tv) {
                    NoteRangeOnlyEcho(t, console, log);
                    SlaveAntennaToTv(console);
                }
                return;
            } else {
                log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, std::string("track lost: ") + problem});
            events_.push_back({EngagementEvent::Kind::TrackLost, t, tracked_, 0.0, 0.0, method_, problem});
                if (radar_em) em_->ClearLock();
                method_ = TrackMethod::None;
                tracked_.clear();
            }
        }
        // Looking for a lock: radar first, then TV. Targets are checked in id order (deterministic).
        UpdateElevationSearch(dt, console);
        const double wheel_az = console.panel.GetValue(d.az_wheel);
        const double wheel_el = console.panel.GetValue(d.el_wheel);
        const double wheel_r = console.panel.GetValue(d.range_wheel);
        const bool radar_mode = console.equipment.IsReady(d.radar_mode);
        const double half_fov = d.tv_mode.empty() ? 0.0 : TvHalfFov(console);
        std::string found;
        TrackMethod found_method = TrackMethod::None;
        if (em_ != nullptr) {
            // Point the tracking radar where the wheels say (the acquisition mode must be engaged and the antenna free
            // to turn); it finds the target itself. The beam's elevation is the scan's, or the elevation wheel's.
            const Equipment& eq = console.equipment;
            const bool aiming = radar_mode && eq.IsReady(d.transmitter) && eq.IsReady(d.slew);
            std::string locked;
            if (aiming) {
                em_->Designate(IndicatedToTrueDeg(wheel_az), antenna_el_deg_, wheel_r);
                auto it = em_->Captured(&locked) ? geo_.find(locked) : geo_.end();
                if (it != geo_.end() && it->second.alive) {
                    found = locked;
                    found_method = TrackMethod::Radar;
                } else if (em_->JamTracked(&locked) && (it = geo_.find(locked)) != geo_.end() && it->second.alive) {
                    found = locked;  // designated onto a jamming strobe: the radar takes the jammer in angle
                    found_method = TrackMethod::RadarOnJam;
                }
            } else {
                em_->ClearLock();
            }
        }
        for (const auto& kv : geo_) {
            const Geometry& g = kv.second;
            if (!g.alive) continue;
            if (!found.empty() && em_ != nullptr) break;  // the radar has it; TV only looks when the radar has nothing
            const double az_err = std::fabs(WheelAzimuth(g.az_deg, wheel_az, d.az_limit_deg) - wheel_az);
            if (em_ == nullptr && radar_mode && az_err <= tuning_.az_tolerance_deg && std::fabs(g.range_m - wheel_r) <= tuning_.range_gate_m &&
                LockProblem(console, g, TrackMethod::Radar) == nullptr) {
                found = kv.first;
                found_method = TrackMethod::Radar;
                break;
            }
            if (found.empty() && half_fov > 0.0 && az_err <= half_fov && std::fabs(g.el_deg - wheel_el) <= half_fov * d.fov_height_ratio &&
                LockProblem(console, g, TrackMethod::Tv) == nullptr) {
                found = kv.first;
                found_method = TrackMethod::Tv;
            }
        }
        if (found != candidate_ || found_method != candidate_method_) {
            candidate_ = found;
            candidate_method_ = found_method;
            candidate_time_s_ = 0.0;
        } else if (!found.empty()) {
            candidate_time_s_ += dt;
        }
        if (found.empty() || candidate_time_s_ + 1e-9 < tuning_.lock_time_s) return;
        // The radar captures when the antenna's beam is on the target in elevation as well (the OS81-10M
        // auto-capture circuit fires as the scan crosses it, voenizdat_osa_1991 p95).
        if (em_ == nullptr && candidate_method_ == TrackMethod::Radar && !BeamOnTarget(d, geo_.at(candidate_))) return;
        method_ = candidate_method_;
        tracked_ = candidate_;
        candidate_.clear();
        candidate_method_ = TrackMethod::None;
        candidate_time_s_ = 0.0;
        const Geometry& g = geo_.at(tracked_);
        char detail[96];
        if (method_ == TrackMethod::RadarOnJam) {  // the crew has no range for it
            std::snprintf(detail, sizeof(detail), "%s track, no range, azimuth %.0f deg", ToString(method_), g.az_deg);
        } else {
            std::snprintf(detail, sizeof(detail), "%s track, %.1f km, azimuth %.0f deg", ToString(method_),
                          g.range_m / 1000.0, g.az_deg);
        }
        log.Record({t, DebriefEntry::Kind::Scenario, "SSC", tracked_, detail});
        events_.push_back({EngagementEvent::Kind::Track, t, tracked_, g.az_deg, g.range_m, method_, std::string()});
    }

    // The gyro half-compass: it turns with the hull; slaved to the course setter it turns towards the setter's
    // value (fast after СОГЛАСОВАНИЕ, until they agree). Without power it loses its orientation and starts again
    // taking the hull to face north. Left to itself it drifts (orientation.hpp): the Earth's rate at the site's
    // latitude less what the latitude correction cancels (with РЕЛЕ — Qc back at РЕЛЕ), plus its own drift. The crew
    // chief's Qc comes from his compass work (SetCommandedQc); when the setter is connected an NPC in the elevation
    // seat (the deputy commander) turns the setter to it, and the latitude scale to the site's latitude (from the map).
    void UpdateOrientation(double t, double dt, ConsoleData& console, SessionLog& log, bool npc_sets_heading, bool advise = false) {
        const double turned = Wrap180(unit_heading_deg_ - last_unit_heading_deg_);
        last_unit_heading_deg_ = unit_heading_deg_;
        if (!console.has_orientation) {
            gyro_heading_deg_ = frame_heading_deg_ = unit_heading_deg_;  // no heading reference modelled: the frame is true north
            return;
        }
        const OrientationDef& o = console.orientation;
        if (!o.qc_known_input.empty()) console.equipment.SetInput(o.qc_known_input, qc_known_);
        // Without power, or with МК — ГПК — АК off ГПК (o.compass_control), the gyro half-compass holds no heading.
        if (!console.equipment.IsReady(o.gyro) ||
            (!o.compass_control.empty() && console.panel.Get(o.compass_control) != o.compass_position)) {
            gyro_heading_deg_ = 0.0;
            fast_sync_ = false;
            oriented_ = false;
            if (!o.synced_input.empty()) console.equipment.SetInput(o.synced_input, false);
            if (!o.oriented_input.empty()) console.equipment.SetInput(o.oriented_input, false);
            FollowUp(console);
            return;
        }
        gyro_heading_deg_ = Wrap360(gyro_heading_deg_ + turned);
        const bool setting = console.panel.Get(o.mode_control) == o.set_position;
        if (setting && !was_setting_ && qc_known_) {
            char detail[96];
            std::snprintf(detail, sizeof(detail), "Qc = %s (%.1f deg, by compass)", MilsText(qc_commanded_deg_).c_str(),
                          qc_commanded_deg_);
            log.Record({t, DebriefEntry::Kind::Scenario, "Commander", "orientation", detail});
        }
        was_setting_ = setting;
        if (setting && advise) {  // where the NPC turns the setter and the latitude scale (the helper)
            if (qc_known_) Want(o.setter, qc_commanded_deg_);
            if (!o.latitude_control.empty()) Want(o.latitude_control, site_latitude_deg_);
        }
        if (setting && npc_sets_heading) {
            auto turn_to = [&](const std::string& wheel, double want, bool wraps) {
                const double now = console.panel.GetValue(wheel);
                const double err = wraps ? Wrap180(want - Wrap360(now)) : want - now;
                const double step = tuning_.aim_az_rate_deg_s * dt;
                const double next = std::fabs(err) <= step ? want : now + (err > 0.0 ? step : -step);
                console.panel.SetValue(wheel, wraps ? Wrap360(next) : next);
            };
            if (qc_known_) turn_to(o.setter, qc_commanded_deg_, true);
            if (!o.latitude_control.empty()) turn_to(o.latitude_control, site_latitude_deg_, false);
        }
        // The setter reaches the gyro only through ПОТРЕБИТЕЛИ at ОСН. (o.consumers_control).
        const bool connected = o.consumers_control.empty() || console.panel.Get(o.consumers_control) == o.consumers_position;
        const bool slaved = setting && connected && console.panel.Get(o.relay_control) == o.relay_position;
        bool synced = false;
        if (slaved) {
            if (console.panel.Get(o.sync_button) == 1) fast_sync_ = true;
            const double want = Wrap360(console.panel.GetValue(o.setter));
            const double err = Wrap180(want - gyro_heading_deg_);
            const double step = (fast_sync_ ? o.sync_rate_deg_s : o.slew_rate_deg_s) * dt;
            gyro_heading_deg_ = std::fabs(err) <= step ? want : Wrap360(gyro_heading_deg_ + (err > 0.0 ? step : -step));
            synced = std::fabs(Wrap180(want - gyro_heading_deg_)) < 0.05;
            if (synced) fast_sync_ = false;  // the scale stops
            if (synced && qc_known_) oriented_ = true;
        } else {
            fast_sync_ = false;
            // The latitude correction reaches the gyro only through φ at РУЧН. (o.latitude_switch, voenizdat_osa_1991
            // p48, p50-51); at АВТ. it would come from ПУ-11, which SAM3D does not model: none then.
            const bool latitude_in = o.latitude_switch.empty() || console.panel.Get(o.latitude_switch) == o.latitude_switch_position;
            const bool corrected = console.panel.Get(o.relay_control) != o.relay_position && latitude_in;
            const double set_lat = o.latitude_control.empty() ? site_latitude_deg_ : console.panel.GetValue(o.latitude_control);
            gyro_heading_deg_ = Wrap360(gyro_heading_deg_ + dt * GyroDriftDegPerS(o.earth_rate_deg_h, site_latitude_deg_, set_lat,
                                                                                    corrected, gyro_own_drift_deg_h_));
        }
        if (!o.synced_input.empty()) console.equipment.SetInput(o.synced_input, synced);
        if (!o.oriented_input.empty()) console.equipment.SetInput(o.oriented_input, oriented_);
        FollowUp(console);
    }

    // The Qc follow-up (СС on OR-31M, voenizdat_osa_1991 p51, p41): it carries the gyro's heading to the scales and the
    // scope's sweep; switched off, the crew's frame keeps the Qc it had and turns with the hull.
    void FollowUp(const ConsoleData& console) {
        const OrientationDef& o = console.orientation;
        // ОТКАЗ Qc (voenizdat_osa_1991 p51): a phase of the gyro unit's supply lost, the follow-up stops as with СС off.
        if (!o.qc_fault_input.empty() && console.equipment.GetInput(o.qc_fault_input)) return;
        if (o.follow_up_control.empty() || console.panel.Get(o.follow_up_control) == o.follow_up_position) {
            frame_heading_deg_ = gyro_heading_deg_;
        }
    }

    static double Wrap360(double deg) {
        double d = std::fmod(deg, 360.0);
        if (d < 0.0) d += 360.0;
        return d;
    }

    // IFF: a press interrogates for a while; friendly aircraft in range reply (gated: only those on the scope).
    void UpdateIff(double t, ConsoleData& console, SessionLog& log) {
        iff_replies_.clear();
        const SearchSensorDef& d = console.search;
        if (d.iff_query.empty()) return;
        const bool ready = console.equipment.IsReady(d.iff_ready);
        // КОНТР. ИНД. held: the check signal's marks at their ranges on the sweep where the antenna points
        // (voenizdat_osa_1991 p66), drawn round the scope as the sweep turns. Not a reply: no target owns them.
        if (ready && !d.iff_check_control.empty() && console.panel.Get(d.iff_check_control) == 1) {
            const double az = search_antenna_az_deg_ != kNoAntenna ? search_antenna_az_deg_ : 0.0;
            for (double r : d.iff_check_ranges_m) iff_replies_.push_back({std::string(kIffCheckMark), r, az, 0.0, false});
        }
        if (ready && console.panel.Get(d.iff_query) == 1) {
            iff_until_s_ = t + d.iff_query_time_s;
            iff_control_ = false;
        }
        if (ready && !d.iff_control_query.empty() && console.panel.Get(d.iff_control_query) == 1) {
            iff_until_s_ = t + d.iff_query_time_s;
            iff_control_ = true;
        }
        const bool active = ready && t < iff_until_s_ + 1e-9;
        if (!d.iff_interrogating_input.empty()) console.equipment.SetInput(d.iff_interrogating_input, active);
        if (em_ != nullptr) {
            em_->SetInterrogating(active);
            em_->SetInterrogatorCode(iff_code_);
        }

        // The contacts on the scope within the interrogator's range while it asks; those that never answered are reported
        // when it stops ("Ответа нет!": not identified as friends).
        if (active) {
            for (const Contact& c : picture_) {
                if (c.range_m <= d.iff_max_range_m) asked_.insert(c.target_id);
            }
        } else if (!asked_.empty()) {
            for (const std::string& id : asked_) {
                if (replied_.count(id) != 0) continue;
                silent_.insert(id);
                const Contact* c = SearchContact(id);
                events_.push_back({EngagementEvent::Kind::IffNoReply, t, id, c != nullptr ? c->azimuth_deg : 0.0, c != nullptr ? c->range_m : 0.0,
                                   TrackMethod::None, std::string()});
                log.Record({t, DebriefEntry::Kind::Scenario, "IFF", id, "no reply"});
            }
            asked_.clear();
        }
        if (!active) return;
        if (em_ != nullptr) {  // replies ride on the search radar's own tracks, from the transponder that answered
            for (const EmSensorLink::Contact& c : em_->SearchPicture()) {
                if (!c.iff || c.range_m > d.iff_max_range_m) continue;
                const double az = Wrap180(c.true_az_deg - unit_heading_deg_ + frame_heading_deg_);
                iff_replies_.push_back({c.target_id, c.range_m, az, c.el_deg, iff_control_});
                if (replied_.insert(c.target_id).second) {
                    events_.push_back({EngagementEvent::Kind::IffFriend, t, c.target_id, az, c.range_m, TrackMethod::None, std::string()});
                    char detail[96];
                    std::snprintf(detail, sizeof(detail), "IFF reply: friend, %.1f km, azimuth %.0f deg", c.range_m / 1000.0, az);
                    log.Record({t, DebriefEntry::Kind::Scenario, "IFF", c.target_id, detail});
                }
            }
            return;
        }
        const bool gated = !d.iff_gate_control.empty() && console.panel.Get(d.iff_gate_control) == 0;  // КЛАПАН, down
        for (const auto& kv : geo_) {
            const Geometry& g = kv.second;
            if (!g.alive || !(g.friendly || g.transponder) || g.iff_code != iff_code_ || g.range_m > d.iff_max_range_m || !g.Los()) continue;
            if (gated) {
                bool on_scope = false;
                for (const Contact& c : picture_) on_scope = on_scope || c.target_id == kv.first;
                if (!on_scope) continue;
            }
            iff_replies_.push_back({kv.first, g.range_m, g.az_deg, g.el_deg, iff_control_});
            if (replied_.insert(kv.first).second) {
                events_.push_back({EngagementEvent::Kind::IffFriend, t, kv.first, g.az_deg, g.range_m, TrackMethod::None, std::string()});
                char detail[96];
                std::snprintf(detail, sizeof(detail), "IFF reply: friend, %.1f km, azimuth %.0f deg", g.range_m / 1000.0,
                              g.az_deg);
                log.Record({t, DebriefEntry::Kind::Scenario, "IFF", kv.first, detail});
            }
        }
    }

    // A triangle wave over [low, high]: low at phase 0, high at 0.5, low again at 1.
    static double ScanAt(double phase, double low, double high) {
        double p = std::fmod(phase, 1.0);
        if (p < 0.0) p += 1.0;
        return low + (high - low) * (p < 0.5 ? 2.0 * p : 2.0 - 2.0 * p);
    }

    // The search beam the elevation search uses: the beam selector's, or in the automatic programmes the lowest
    // beam holding the target the search radar sees nearest the azimuth line (else the first beam).
    int SelectBeam(const ConsoleData& console) const {
        const TrackSensorDef& d = console.track;
        if (d.beams_deg.empty()) return -1;
        const int pos = console.panel.Get(d.beam_control);
        if (pos >= 0 && pos < static_cast<int>(d.beam_by_position.size()) &&
            d.beam_by_position[static_cast<std::size_t>(pos)] >= 0) {
            return d.beam_by_position[static_cast<std::size_t>(pos)];
        }
        const double wheel_az = console.panel.GetValue(d.az_wheel);
        double best_err = 1e9;
        double el_deg = 0.0;
        for (const Contact& c : picture_) {
            const double err = std::fabs(WheelAzimuth(c.azimuth_deg, wheel_az, d.az_limit_deg) - wheel_az);
            if (err <= 5.0 && err < best_err) {
                best_err = err;
                el_deg = c.elevation_deg;
            }
        }
        // No echo near the azimuth line: the programme's first beam (not the scan's own angle, which would chase itself).
        if (best_err > 5.0) return 0;
        int best = 0;
        double best_gap = 1e9;
        for (std::size_t i = 0; i < d.beams_deg.size(); ++i) {
            const double low = d.beams_deg[i].first;
            const double high = d.beams_deg[i].second;
            const double gap = el_deg < low ? low - el_deg : el_deg > high ? el_deg - high : 0.0;
            if (gap < best_gap) {
                best = static_cast<int>(i);
                best_gap = gap;
            }
        }
        return best;
    }

    // Where the tracking antenna points in elevation while no target is tracked: scanning the search beam during
    // target designation (it drives the elevation wheel then), otherwise wherever the wheel is.
    void UpdateElevationSearch(double dt, ConsoleData& console) {
        const TrackSensorDef& d = console.track;
        const double wheel_el = console.panel.GetValue(d.el_wheel);
        el_beam_ = SelectBeam(console);
        const bool scanning = el_beam_ >= 0 && console.equipment.IsReady(d.el_search_mode);
        if (!scanning || dt <= 0.0) {
            antenna_el_deg_ = swept_low_deg_ = swept_high_deg_ = wheel_el;
            return;
        }
        const double low = d.beams_deg[static_cast<std::size_t>(el_beam_)].first;
        const double high = d.beams_deg[static_cast<std::size_t>(el_beam_)].second;
        // Sample the sweep finely enough that it can't jump over a beam width.
        const int samples = 1 + static_cast<int>(std::ceil(dt / (d.scan_period_s / 64.0)));
        swept_low_deg_ = swept_high_deg_ = ScanAt(scan_phase_, low, high);
        for (int i = 1; i <= samples; ++i) {
            const double e = ScanAt(scan_phase_ + dt / d.scan_period_s * i / samples, low, high);
            swept_low_deg_ = std::fmin(swept_low_deg_, e);
            swept_high_deg_ = std::fmax(swept_high_deg_, e);
        }
        scan_phase_ = std::fmod(scan_phase_ + dt / d.scan_period_s, 1.0);
        antenna_el_deg_ = ScanAt(scan_phase_, low, high);
        console.panel.SetValue(d.el_wheel, antenna_el_deg_);
    }

    // Whether the antenna's beam passed over the target's elevation in the last step (always, without an
    // elevation search).
    bool BeamOnTarget(const TrackSensorDef& d, const Geometry& g) const {
        if (!(d.beam_width_deg > 0.0)) return true;
        const double half = 0.5 * d.beam_width_deg;
        return g.el_deg >= swept_low_deg_ - half && g.el_deg <= swept_high_deg_ + half;
    }

    void SetInputs(ConsoleData& console) {
        const TrackSensorDef& d = console.track;
        Equipment& eq = console.equipment;
        Geometry by_hand;  // by hand the zone is judged at the range the wheel shows
        const Geometry* g = tracked_.empty() ? nullptr : &geo_.at(tracked_);
        const RangeSource source = g != nullptr ? RangeFrom(console) : RangeSource::None;
        if (ByHand(source)) {
            by_hand = *g;
            by_hand.range_m = console.panel.GetValue(d.range_wheel);
            g = &by_hand;
        }
        const bool range_known = source != RangeSource::None;
        range_known_now_ = range_known;
        const bool in_zone = range_known && InZone(*g);
        // ЗАХВАТ: the radar holds the target (on a jammer it holds it in angle only).
        if (!d.captured_input.empty()) {
            eq.SetInput(d.captured_input, method_ == TrackMethod::Radar || method_ == TrackMethod::RadarOnJam);
        }
        if (!d.tv_track_input.empty()) eq.SetInput(d.tv_track_input, method_ == TrackMethod::Tv);
        // Vц ≤ 100: the radar holds a slow target (one of method φ's conditions, voenizdat_osa_1991 p130).
        if (!d.slow_input.empty()) {
            eq.SetInput(d.slow_input, (method_ == TrackMethod::Radar || method_ == TrackMethod::RadarOnJam) && !tracked_.empty() &&
                                          geo_.at(tracked_).speed_mps <= d.slow_mps);
        }
        if (!d.range_pulled_input.empty()) eq.SetInput(d.range_pulled_input, em_ != nullptr && em_->RangePulled());
        if (!d.in_zone_input.empty()) eq.SetInput(d.in_zone_input, in_zone);
        // The deputy commander judges the range of a target on the TV by its size in the crosshair (samsim_osa p33-35):
        // taken as in the zone at its true range, whatever the range wheel says.
        if (!d.crosshair_input.empty()) {
            eq.SetInput(d.crosshair_input, method_ == TrackMethod::Tv && !tracked_.empty() && InZone(geo_.at(tracked_)));
        }
        if (!d.near_zone_input.empty()) {
            eq.SetInput(d.near_zone_input, range_known && tuning_.AttentionFor(RelAtRange(*g), g->velocity, g->agl_m));
        }
        if (!d.too_low_input.empty()) {
            // НЛЦ: the target under the azimuth line (or being tracked) is too low for the radar. One hidden behind the
            // ground lights nothing: the radar has nothing of it.
            bool low = false;
            const double wheel_az = console.panel.GetValue(d.az_wheel);
            for (const auto& kv : geo_) {
                const Geometry& tg = kv.second;
                if (!tg.alive || tg.range_m > d.max_range_m || !tg.Los()) continue;
                const bool aimed = std::fabs(WheelAzimuth(tg.az_deg, wheel_az, d.az_limit_deg) - wheel_az) <= 5.0;
                if ((aimed || kv.first == tracked_) && tg.agl_m < tuning_.track_min_altitude_m) low = true;
            }
            eq.SetInput(d.too_low_input, low);
        }
    }

    // Break away: turn hard onto a beam heading, away from the missile's line of sight.
    void Evade(World& world, const EngagementTarget& tg, double t, SessionLog& log) {
        Aircraft* a = world.FindAircraft(tg.world_id);
        if (a == nullptr || !a->alive) return;
        const Vec3 los = (a->position - unit_).Normalized();
        Vec3 beam{-los.y, los.x, 0.0};
        if (Dot(beam, a->velocity) < 0.0) beam = -beam;
        a->max_turn_rate_rad_s = tg.evade_turn_rate_rad_s;
        a->waypoints = {a->position + beam.Normalized() * 30000.0};
        a->next_waypoint = 0;
        log.Record({t, DebriefEntry::Kind::Scenario, tg.id, "evading", "breaks away onto a beam heading"});
    }

    EngagementTuning tuning_;
    EmSensorLink* em_ = nullptr;  // not owned
    const PlottingBoard* board_ = nullptr;  // not owned
    const C2Network* c2_ = nullptr;         // not owned; takes the board's place when set
    Vec3 unit_;
    std::map<std::string, Geometry> geo_;  // ordered by id: deterministic iteration
    std::vector<Contact> picture_;
    std::vector<ScopeStrobe> strobes_;
    double search_antenna_az_deg_ = kNoAntenna;
    std::vector<Contact> track_returns_;
    std::string range_echo_for_;    // the tracked target whose echo the tracking radar saw last, and when
    double range_echo_s_ = -1e9;
    std::string range_only_for_;    // the target NoteRangeOnlyEcho last spoke of
    bool range_only_lost_ = false;  // ... and whether range-only had no echo then
    std::set<std::string> seen_by_search_;
    std::set<std::string> replied_;
    std::set<std::string> asked_;   // on the scope during the interrogation going on
    std::set<std::string> silent_;  // asked, and never answered
    std::vector<Contact> iff_replies_;
    double iff_until_s_ = -1.0;
    bool iff_control_ = false;
    int iff_code_ = 0;

    double unit_heading_deg_ = 0.0;
    em::OpticalSensorDef optical_;    // the TV sight as a camera (em/optical.hpp)
    em::OpticalConditions optics_;    // the light and the air (scenario "environment")
    double last_unit_heading_deg_ = 0.0;
    double gyro_heading_deg_ = 0.0;
    double frame_heading_deg_ = 0.0;  // the gyro's heading as the follow-up carries it to the crew's frame
    bool fast_sync_ = false;
    bool was_setting_ = false;
    bool oriented_ = false;
    bool qc_known_ = false;
    double qc_commanded_deg_ = 0.0;
    double site_latitude_deg_ = 0.0;
    double gyro_own_drift_deg_h_ = 0.0;
    double magnetron_drift_hz_ = 0.0;
    TrackMethod method_ = TrackMethod::None;
    std::string tracked_;
    std::string candidate_;
    TrackMethod candidate_method_ = TrackMethod::None;
    double candidate_time_s_ = 0.0;
    double tv_search_s_ = 0.0;  // how long the crew have searched with the TV on a designation
    double antenna_el_deg_ = 0.0;
    double swept_low_deg_ = 0.0;
    double swept_high_deg_ = 0.0;
    double scan_phase_ = 0.0;
    int el_beam_ = -1;
    int search_beam_ = -1;
    double time_ = 0.0;
    double tv_masked_s_ = 0.0;
    // ПА's integrator (AidTracking): its rates, the wheels where it left them, and the wheels' rate before it.
    bool aiding_ = false;
    double aid_rate_az_deg_s_ = 0.0;
    double aid_rate_el_deg_s_ = 0.0;
    double aid_last_az_ = 0.0;
    double aid_last_el_ = 0.0;
    double wheel_rate_az_deg_s_ = 0.0;
    double wheel_rate_el_deg_s_ = 0.0;
    // The jammer track's memory: the strobe's last angles (true azimuth), when measured, their rates; when the strobe went.
    std::string jam_angles_for_;
    std::string jam_quiet_said_for_;
    bool jam_quiet_ = false;
    double jam_quiet_s_ = 0.0;
    double jam_meas_s_ = 0.0;
    double jam_az_deg_ = 0.0;
    double jam_el_deg_ = 0.0;
    double jam_rate_az_deg_s_ = 0.0;
    double jam_rate_el_deg_s_ = 0.0;
    double beam_turn_ = 0.0;
    std::size_t beam_step_ = 0;
    std::vector<Shot> shots_;
    struct ChaffNote {
        double t_s = 0.0;
        double factor = 1.0;
        double window_s = 0.0;
    };
    std::map<std::string, ChaffNote> chaff_;
    std::function<bool(const std::string&, int)> hit_survives_;
    int hits_ = 0;
    int misses_ = 0;
    bool range_known_now_ = false;  // the system has a range for the tracked target (set each step)
    std::vector<EngagementEvent> events_;
    // The crew's aim errors (skill): their own random stream, so the outcome draws don't move when skill is off.
    std::mt19937 aim_rng_{20261016u};
    std::string range_bias_for_;
    double range_bias_m_ = 0.0;
    // Range from the TV picture: the tracked target's span in thousandths, the crew's estimate from it (0: none), and
    // the per-target error of their judgement of its size.
    double tv_span_mils_ = 0.0;
    double tv_range_estimate_m_ = 0.0;
    std::string tv_size_for_;
    double tv_size_error_ = 0.0;

    double SpanOf(const std::string& id) const {
        const auto g = geo_.find(id);
        if (g != geo_.end() && g->second.span_m > 0.0) return g->second.span_m;
        const std::string cls = g != geo_.end() ? g->second.target_class : std::string("default");
        const auto it = tuning_.tv_span_m.find(cls);
        if (it != tuning_.tv_span_m.end()) return it->second;
        const auto d = tuning_.tv_span_m.find("default");
        return d != tuning_.tv_span_m.end() ? d->second : 0.0;
    }
    // While the TV holds the target: its span in the picture, and the range the crew make of it by the formula of the
    // thousandth (range = size x 1000 / thousandths), with their error judging the size. The formula treats a
    // thousandth as 1/1000 of a radian (it is 1/955), so it reads about 5 % long, as it does for real crews.
    void UpdateTvRange() {
        tv_span_mils_ = 0.0;
        tv_range_estimate_m_ = 0.0;
        if (method_ != TrackMethod::Tv || tuning_.tv_span_m.empty()) return;
        const auto g = geo_.find(tracked_);
        if (g == geo_.end() || !g->second.alive || g->second.range_m <= 1.0 || !g->second.Los()) return;
        const double span = SpanOf(tracked_);
        if (span <= 0.0) return;
        tv_span_mils_ = (span / g->second.range_m) * (6000.0 / (2.0 * 3.14159265358979323846));
        if (tv_span_mils_ < tuning_.tv_size_min_mils) return;
        if (tv_size_for_ != tracked_) {
            tv_size_for_ = tracked_;
            tv_size_error_ = tuning_.tv_size_error > 0.0 ? tuning_.tv_size_error * AimNormal() : 0.0;
        }
        const double judged_mils = tv_span_mils_ * std::max(0.2, 1.0 + tv_size_error_);
        tv_range_estimate_m_ = span * 1000.0 / judged_mils;
    }
    double AimNormal() {  // a standard normal draw (Box-Muller), the same on every platform
        const double u1 = (static_cast<double>(aim_rng_()) + 1.0) / 4294967297.0;
        const double u2 = static_cast<double>(aim_rng_()) / 4294967296.0;
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * u2);
    }
};

}  // namespace simcore
