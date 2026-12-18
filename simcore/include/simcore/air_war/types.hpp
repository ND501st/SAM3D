// simcore/air_war/types.hpp — the enemy air command's shared vocabulary (docs/air_war/).
//
// The enemy air command plans and flies the other side's air war at campaign scale: officers with characters plan raids
// on what their intelligence believes, the raids are flown (as scenarios the player plays, or resolved abstractly), and
// the staff learns from what it believes happened. This header holds what every part shares: the kinds of things on
// the map, mission and flight roles, the campaign clock, and a small portable random generator (every draw comes from
// the campaign seed, so a campaign replays exactly).
//
// Positions are in the theatre's own ENU frame (metres, x east, y north) at the theatre origin; heights are separate.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/vec3.hpp"

namespace simcore {
namespace airwar {

// The four kinds of adversary (docs/research/ENEMY_AIR_RESEARCH_2026-10.md §2).
enum class Tier { Inferior, NearPeer, Peer, Superior };

inline const char* TierName(Tier t) {
    switch (t) {
        case Tier::Inferior: return "inferior";
        case Tier::NearPeer: return "near_peer";
        case Tier::Peer: return "peer";
        case Tier::Superior: return "superior";
    }
    return "?";
}

inline bool ParseTier(const std::string& s, Tier& out) {
    for (Tier t : {Tier::Inferior, Tier::NearPeer, Tier::Peer, Tier::Superior}) {
        if (s == TierName(t)) {
            out = t;
            return true;
        }
    }
    return false;
}

// What a friendly (the player's side's) object is, as a target.
enum class ObjectKind {
    SamSite,      // a SAM battery or site (the player's Osa battery is one)
    Aaa,          // guns around a target
    EwRadar,      // an early-warning radar (P-19, P-40): feeds the PU-12 (c2.regiment) and the warning nets
    CommandPost,  // a command post (brigade, division)
    Airfield,
    Bridge,
    RailJunction,
    Depot,
    PowerPlant,
    Headquarters,
    Troops,  // a formation in the field near the front
    Factory,
    City,  // protected by politics more often than by guns
    // The nation's infrastructure (the nation on the map, N0; docs/campaign/10_BRIEFING_FORCES_AND_NATION.md §3).
    Refinery,         // crude oil into fuel: the fuel system's heart
    PipelineStation,  // a pipeline's border or pumping station: where the oil comes in
    Substation,       // the grid between the power stations and the consumers (power, like PowerPlant)
    Dam,              // a hydroelectric dam (power, like PowerPlant)
    MaterialsDepot,   // spans, pontoons, rails, cable, spares: what rebuilds need (docs/campaign/02_WHAT_WE_DEFEND.md §3)
    Port,             // a river port
    Government,       // the ministries, the General Staff
    Broadcast,        // state radio and television
    Exchange,         // a telephone exchange or trunk node: the wire the command pipeline runs on
    // The supply lines' columns on the move (docs/air_war/14_LOGISTICS.md): generated from the theatre's supply_lines.
    Convoy,  // a road column of trucks: ammunition, fuel, food
    Train,   // a supply or troop train: wagons, flatcars with tanks, the men
    Column,  // an armoured column on the march: march replacements, tanks and carriers moving up
    Count
};

inline const char* ObjectKindName(ObjectKind k) {
    switch (k) {
        case ObjectKind::SamSite: return "sam_site";
        case ObjectKind::Aaa: return "aaa";
        case ObjectKind::EwRadar: return "ew_radar";
        case ObjectKind::CommandPost: return "command_post";
        case ObjectKind::Airfield: return "airfield";
        case ObjectKind::Bridge: return "bridge";
        case ObjectKind::RailJunction: return "rail_junction";
        case ObjectKind::Depot: return "depot";
        case ObjectKind::PowerPlant: return "power_plant";
        case ObjectKind::Headquarters: return "headquarters";
        case ObjectKind::Troops: return "troops";
        case ObjectKind::Factory: return "factory";
        case ObjectKind::City: return "city";
        case ObjectKind::Refinery: return "refinery";
        case ObjectKind::PipelineStation: return "pipeline_station";
        case ObjectKind::Substation: return "substation";
        case ObjectKind::Dam: return "dam";
        case ObjectKind::MaterialsDepot: return "materials_depot";
        case ObjectKind::Port: return "port";
        case ObjectKind::Government: return "government";
        case ObjectKind::Broadcast: return "broadcast";
        case ObjectKind::Exchange: return "exchange";
        case ObjectKind::Convoy: return "convoy";
        case ObjectKind::Train: return "train";
        case ObjectKind::Column: return "column";
        case ObjectKind::Count: break;
    }
    return "?";
}

inline bool ParseObjectKind(const std::string& s, ObjectKind& out) {
    for (int i = 0; i < static_cast<int>(ObjectKind::Count); ++i) {
        const ObjectKind k = static_cast<ObjectKind>(i);
        if (s == ObjectKindName(k)) {
            out = k;
            return true;
        }
    }
    return false;
}

inline bool IsAirDefence(ObjectKind k) { return k == ObjectKind::SamSite || k == ObjectKind::Aaa; }

// A supply line's column on the move: found by armed reconnaissance, not struck where it was last seen.
inline bool IsColumn(ObjectKind k) { return k == ObjectKind::Convoy || k == ObjectKind::Train || k == ObjectKind::Column; }

// What a package is for. The doctrine's apportionment shares sorties between these.
enum class MissionKind {
    Strike,      // interdiction or counter-air on a fixed target (bridge, depot, airfield, HQ, troops)
    Dead,        // destruction of a located air-defence site (or EW radar)
    Hunter,      // armed suppression patrol: hunter-killer teams, "the hunt" over a suspected battery; fires on emitters
    Recce,       // find: photograph a corridor or an area
    Bda,         // look again at what was struck
    Cas,         // support of the own troops near the line, on call
    Harassment,  // a night nuisance raid by a few light aircraft
    HeloRaid,    // attack or armed utility helicopters near the line, popping up from cover
    Deception,   // a decoy or demonstration wave to make the defences radiate and fire
    Missile,     // a cruise missile salvo at a fixed target (no crew: the missiles are spent either way)
    ArmedRecce,  // armed reconnaissance of a supply line: search a stretch of road or railway, strike what is found on it
                 // (NATO's interdiction of the follow-on forces, the Soviet "free hunt", свободная охота)
    Count
};

inline const char* MissionKindName(MissionKind m) {
    switch (m) {
        case MissionKind::Strike: return "strike";
        case MissionKind::Dead: return "dead";
        case MissionKind::Hunter: return "hunter";
        case MissionKind::Recce: return "recce";
        case MissionKind::Bda: return "bda";
        case MissionKind::Cas: return "cas";
        case MissionKind::Harassment: return "harassment";
        case MissionKind::HeloRaid: return "helo_raid";
        case MissionKind::Deception: return "deception";
        case MissionKind::Missile: return "missile";
        case MissionKind::ArmedRecce: return "armed_recce";
        case MissionKind::Count: break;
    }
    return "?";
}

inline bool ParseMissionKind(const std::string& s, MissionKind& out) {
    for (int i = 0; i < static_cast<int>(MissionKind::Count); ++i) {
        const MissionKind m = static_cast<MissionKind>(i);
        if (s == MissionKindName(m)) {
            out = m;
            return true;
        }
    }
    return false;
}

constexpr int kMissionKinds = static_cast<int>(MissionKind::Count);

// What one flight of a package does (the Soviet "tactical groups" and NATO's package roles: mai_tactics_vvs §3.3.3,
// afmag_1989_slam).
enum class FlightRole {
    Strike,      // the strike group: bombs or rockets on the target
    Dead,        // bombs on an air-defence site
    Sead,        // ARMs with the package: fires on what radiates
    Hunter,      // the hunter of a hunter-killer team (finds and fires on emitters)
    Escort,      // fighter escort / clearing the airspace
    Jammer,      // stand-off or escort jamming
    Recce,       // reconnaissance (and additional reconnaissance and marking)
    Decoy,       // decoy drones or a demonstration group
    Helicopter,  // armed helicopters
    Missile,     // cruise missiles: a salvo flown like a flight, from a carrier or a launch area to the target
    // Support (docs/air_war/11_SUPPORT.md): flown as orbits by the day, not in a package.
    Awacs,       // airborne early warning and control (E-3, A-50): the defender's fighters met warned and vectored
    Tanker,      // air refuelling (KC-135, KC-10): deep strikes beyond the receivers' own radius, full loads
    Elint,       // stand-off electronic intelligence (RC-135, Nimrod R1, Il-20): the defenders' radars heard and fixed
    // Fighters with a package but not beside it (docs/air_battle/07_AIR_TO_AIR.md, B8): any type that can escort may fly them.
    Sweep,       // a fighter sweep ahead of the package on its route: clears the air before the strikers come
    Cap,         // a combat air patrol held over the target area or a barrier while the package is in
    Count
};

inline const char* FlightRoleName(FlightRole r) {
    switch (r) {
        case FlightRole::Strike: return "strike";
        case FlightRole::Dead: return "dead";
        case FlightRole::Sead: return "sead";
        case FlightRole::Hunter: return "hunter";
        case FlightRole::Escort: return "escort";
        case FlightRole::Jammer: return "jammer";
        case FlightRole::Recce: return "recce";
        case FlightRole::Decoy: return "decoy";
        case FlightRole::Helicopter: return "helicopter";
        case FlightRole::Missile: return "missile";
        case FlightRole::Awacs: return "awacs";
        case FlightRole::Tanker: return "tanker";
        case FlightRole::Elint: return "elint";
        case FlightRole::Sweep: return "sweep";
        case FlightRole::Cap: return "cap";
        case FlightRole::Count: break;
    }
    return "?";
}

inline bool ParseFlightRole(const std::string& s, FlightRole& out) {
    for (int i = 0; i < static_cast<int>(FlightRole::Count); ++i) {
        const FlightRole r = static_cast<FlightRole>(i);
        if (s == FlightRoleName(r)) {
            out = r;
            return true;
        }
    }
    return false;
}

// How a flight crosses the defended area.
enum class Profile { Low, Medium, High };

inline const char* ProfileName(Profile p) {
    switch (p) {
        case Profile::Low: return "low";
        case Profile::Medium: return "medium";
        case Profile::High: return "high";
    }
    return "?";
}

// How a flight puts its weapons on the target (docs/air_war/10_WEAPONS.md): the attack profile at the target, after
// the transit Profile. Each has its release distance short of the target, its exposure to the target's own guns and
// missiles, and its accuracy (game values in data/gameplay/air_war.json "delivery.*").
enum class Delivery {
    Laydown,    // level at low level over the target, retarded bombs or dispensers (JP233, BL755, FAB-500ShN)
    Loft,       // low ingress, pull-up some km short, the bombs thrown in a climb; no overflight (SAAF toss, Tornado 1991)
    PopUp,      // low ingress, pop up to a few hundred metres to a km or two, roll in, dive, release, back down
    Dive,       // from medium altitude, a steep dive to release (computing sights)
    Level,      // level from medium or high altitude, above the guns and shoulder-fired missiles
    Standoff,   // a guided weapon launched from its range, turning away (Maverick, Kh-29, GBU-15)
    HoverFire,  // a helicopter unmasking from cover to fire missiles or rockets, then down again
    // Roadmap B6 (docs/air_battle/06_OPPORTUNITY.md 5.2): the gun's and the rockets' passes, flown (attack_pass.hpp).
    Strafe,      // a low-angle gun pass: the A-10's from the 1979 test, open fire at about 1.1 km in a 3 deg dive (cdat_array20_1980)
    GentleDive,  // cannon and rockets from a shallow 10-25 deg dive, the Pact's conventional attack (mt_1970_bukhantsev)
    Count
};
constexpr int kDeliveries = static_cast<int>(Delivery::Count);

inline const char* DeliveryName(Delivery d) {
    switch (d) {
        case Delivery::Laydown: return "laydown";
        case Delivery::Loft: return "loft";
        case Delivery::PopUp: return "popup";
        case Delivery::Dive: return "dive";
        case Delivery::Level: return "level";
        case Delivery::Standoff: return "standoff";
        case Delivery::HoverFire: return "hover_fire";
        case Delivery::Strafe: return "strafe";
        case Delivery::GentleDive: return "gentle_dive";
        case Delivery::Count: break;
    }
    return "?";
}

inline bool ParseDelivery(const std::string& s, Delivery& out) {
    for (int i = 0; i < kDeliveries; ++i) {
        const Delivery d = static_cast<Delivery>(i);
        if (s == DeliveryName(d)) {
            out = d;
            return true;
        }
    }
    return false;
}

// Whether a delivery is flown from low level (the transit profile Low) or from medium altitude and above.
inline bool DeliveryIsLow(Delivery d) {
    return d == Delivery::Laydown || d == Delivery::Loft || d == Delivery::PopUp || d == Delivery::HoverFire || d == Delivery::Strafe ||
           d == Delivery::GentleDive;
}

// What an aim point of a target is, as the weapons see it (docs/air_war/10_WEAPONS.md).
enum class TargetClass {
    Soft,      // trucks, aircraft in the open, tents, fuel tanks, rolling stock
    Light,     // light buildings, radars and launchers, guns, transformers
    Armour,    // tanks and armoured vehicles
    Hard,      // bridge spans, bunkers, heavy buildings
    VeryHard,  // hardened shelters, dams, deep bunkers
    Runway,    // a runway or taxiway to be cut
    Count
};
constexpr int kTargetClasses = static_cast<int>(TargetClass::Count);

inline const char* TargetClassName(TargetClass c) {
    switch (c) {
        case TargetClass::Soft: return "soft";
        case TargetClass::Light: return "light";
        case TargetClass::Armour: return "armour";
        case TargetClass::Hard: return "hard";
        case TargetClass::VeryHard: return "very_hard";
        case TargetClass::Runway: return "runway";
        case TargetClass::Count: break;
    }
    return "?";
}

inline bool ParseTargetClass(const std::string& s, TargetClass& out) {
    for (int i = 0; i < kTargetClasses; ++i) {
        const TargetClass c = static_cast<TargetClass>(i);
        if (s == TargetClassName(c)) {
            out = c;
            return true;
        }
    }
    return false;
}

// Time-of-day buckets the planners think in.
enum class DayPart { Night, Dawn, Day, Dusk };
constexpr int kDayParts = 4;

inline const char* DayPartName(DayPart d) {
    switch (d) {
        case DayPart::Night: return "night";
        case DayPart::Dawn: return "dawn";
        case DayPart::Day: return "day";
        case DayPart::Dusk: return "dusk";
    }
    return "?";
}

inline bool ParseDayPart(const std::string& s, DayPart& out) {
    for (DayPart d : {DayPart::Night, DayPart::Dawn, DayPart::Day, DayPart::Dusk}) {
        if (s == DayPartName(d)) {
            out = d;
            return true;
        }
    }
    return false;
}

// Local hour 0-24 -> bucket: night 21-04, dawn 04-07, day 07-18, dusk 18-21 (sam3d).
inline DayPart DayPartAt(double local_hour) {
    double h = std::fmod(local_hour, 24.0);
    if (h < 0.0) h += 24.0;
    if (h < 4.0 || h >= 21.0) return DayPart::Night;
    if (h < 7.0) return DayPart::Dawn;
    if (h < 18.0) return DayPart::Day;
    return DayPart::Dusk;
}

// The hour a planner aims at inside a bucket (its middle).
inline double DayPartHour(DayPart d) {
    switch (d) {
        case DayPart::Night: return 1.0;
        case DayPart::Dawn: return 5.5;
        case DayPart::Day: return 12.0;
        case DayPart::Dusk: return 19.5;
    }
    return 12.0;
}

enum class Weather { Clear, Cloudy, Poor };

// The share of the days that are not clear on a day of the year (1-365) in Central Europe (roadmap S7, weather.mode 1):
// crawford_1977_rand, a ceiling below 5,000 ft or visibility below 5 nmi about 85 % of the time in winter and 50 % in
// summer; held from December to February and from June to August, the months between a straight line (a game value).
inline double NotClearShare(int day_of_year) {
    const double winter = 0.85, summer = 0.5;
    const int d = ((day_of_year - 1) % 365 + 365) % 365 + 1;
    if (d <= 59 || d >= 335) return winter;            // December, January, February
    if (d >= 152 && d <= 243) return summer;           // June, July, August
    if (d < 152) return winter + (summer - winter) * static_cast<double>(d - 59) / (152.0 - 59.0);   // spring
    return summer + (winter - summer) * static_cast<double>(d - 243) / (335.0 - 243.0);               // autumn
}

inline const char* WeatherName(Weather w) {
    switch (w) {
        case Weather::Clear: return "clear";
        case Weather::Cloudy: return "cloudy";
        case Weather::Poor: return "poor";
    }
    return "?";
}

// Where an item of the enemy's knowledge came from (docs/air_war/03_INTELLIGENCE.md).
// InFlightReport (roadmap B5): a flight's report in the air through a post, there in minutes (c2.hpp).
enum class IntelSource { None, Satellite, AirRecce, Elint, Comint, Humint, PilotReport, LaunchSighting, Prior, InFlightReport };

inline const char* IntelSourceName(IntelSource s) {
    switch (s) {
        case IntelSource::None: return "none";
        case IntelSource::Satellite: return "satellite";
        case IntelSource::AirRecce: return "air reconnaissance";
        case IntelSource::Elint: return "ELINT";
        case IntelSource::Comint: return "radio intercept";
        case IntelSource::Humint: return "agents";
        case IntelSource::PilotReport: return "pilot reports";
        case IntelSource::LaunchSighting: return "launch sighting";
        case IntelSource::Prior: return "pre-war survey";
        case IntelSource::InFlightReport: return "in-flight report";
    }
    return "?";
}

// A portable, sequential random generator: SplitMix64 (Steele, Lea & Flood, OOPSLA 2014). No std:: distributions,
// whose output differs between standard libraries.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 1) : state_(seed) {}

    std::uint64_t Next() {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    // [0, 1)
    double Uniform() { return static_cast<double>(Next() >> 11) * (1.0 / 9007199254740992.0); }
    double Uniform(double lo, double hi) { return lo + (hi - lo) * Uniform(); }
    bool Chance(double p) { return Uniform() < p; }
    // Standard normal (Box-Muller).
    double Normal() {
        double u = Uniform();
        if (u < 1e-12) u = 1e-12;
        const double v = Uniform();
        return std::sqrt(-2.0 * std::log(u)) * std::cos(6.283185307179586 * v);
    }
    double Normal(double mean, double sd) { return mean + sd * Normal(); }
    // 0 .. n-1
    int Index(int n) { return n <= 1 ? 0 : static_cast<int>(Next() % static_cast<std::uint64_t>(n)); }
    // An index by weight (non-negative weights; all zero: uniform).
    int Weighted(const std::vector<double>& w) {
        double total = 0.0;
        for (double x : w) total += x > 0.0 ? x : 0.0;
        if (total <= 0.0) return Index(static_cast<int>(w.size()));
        double r = Uniform() * total;
        for (std::size_t i = 0; i < w.size(); ++i) {
            const double x = w[i] > 0.0 ? w[i] : 0.0;
            if (r < x) return static_cast<int>(i);
            r -= x;
        }
        return static_cast<int>(w.size()) - 1;
    }
    // A child generator for an independent stream (e.g. one per officer), stable whatever is drawn elsewhere.
    Rng Fork(std::uint64_t key) const {
        Rng r(state_ ^ (key * 0xD1B54A32D192ED03ull + 0x632BE59BD9B4E019ull));
        r.Next();
        return r;
    }
    std::uint64_t State() const { return state_; }

private:
    std::uint64_t state_;
};

inline double Clamp01(double x) { return x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); }
inline double ClampTo(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double Lerp(double a, double b, double t) { return a + (b - a) * t; }

// Horizontal distance (the z of theatre positions is ignored).
inline double Dist2d(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Distance from p to the segment a-b in the horizontal, and where along it (0..1) the closest point is.
inline double SegmentDistance2d(const Vec3& p, const Vec3& a, const Vec3& b, double* along = nullptr) {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double len2 = dx * dx + dy * dy;
    double t = len2 > 0.0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2 : 0.0;
    t = Clamp01(t);
    if (along != nullptr) *along = t;
    return std::hypot(a.x + dx * t - p.x, a.y + dy * t - p.y);
}

// Distance from a point to a front line (polyline), horizontal.
inline double DistanceToLine(const std::vector<Vec3>& line, const Vec3& p) {
    double best = 1e18;
    for (std::size_t i = 0; i + 1 < line.size(); ++i) best = std::min(best, SegmentDistance2d(p, line[i], line[i + 1]));
    return best;
}

// Length of the part of segment a-b inside a circle (centre c, radius r), horizontal.
inline double ChordInCircle2d(const Vec3& a, const Vec3& b, const Vec3& c, double r,
                              double* enter = nullptr, double* leave = nullptr) {
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double fx = a.x - c.x, fy = a.y - c.y;
    const double qa = dx * dx + dy * dy;
    if (qa <= 0.0) return 0.0;
    const double qb = 2.0 * (fx * dx + fy * dy);
    const double qc = fx * fx + fy * fy - r * r;
    const double disc = qb * qb - 4.0 * qa * qc;
    if (disc <= 0.0) return 0.0;
    const double s = std::sqrt(disc);
    double t0 = (-qb - s) / (2.0 * qa);
    double t1 = (-qb + s) / (2.0 * qa);
    t0 = Clamp01(t0);
    t1 = Clamp01(t1);
    if (enter) *enter = t0;
    if (leave) *leave = t1;
    return t1 > t0 ? (t1 - t0) * std::sqrt(qa) : 0.0;
}

inline std::string FormatHour(double campaign_h, double start_hour) {
    const double abs_h = start_hour + campaign_h;
    const int day = static_cast<int>(std::floor(abs_h / 24.0)) + 1;
    double h = std::fmod(abs_h, 24.0);
    if (h < 0.0) h += 24.0;
    const int hh = static_cast<int>(std::floor(h));
    const int mm = static_cast<int>(std::floor((h - hh) * 60.0 + 1e-6));
    char buf[96];
    std::snprintf(buf, sizeof(buf), "D%d %02d:%02d", day, hh, mm);
    return buf;
}

}  // namespace airwar
}  // namespace simcore
