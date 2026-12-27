// simcore/air_war/resolve.hpp — a package flown against the player's side as it truly is, without the player
// (docs/air_war/05_EXECUTION.md).
//
// The same rules the planner estimates with, applied to the truth: every flight's route is walked through every real
// air defence's zone; a defence that works and has rounds engages (a radar defence radiates while it does, so ELINT
// and ARMs can find it; under strict EMCON it engages late, by optics, and less well); SEAD with the package suppresses
// what radiates and fires ARMs at it (a radar that switches off in time beats an ARM without memory: Black Buck,
// docs/research/ENEMY_AIR_RESEARCH_2026-10.md §3); jamming and night and weather change the odds; losses are drawn per
// aircraft. A package that loses too much before the target turns back (the leader's nerve). What reaches the target
// is resolved against what is really there: the target if it is where they aimed, a dummy if one is nearer, empty
// ground if the target moved or never existed. Reconnaissance photographs what is near its route. Everything is
// recorded in a PackageOutcome; the campaign turns it into damage, losses, intelligence and lessons.
#pragma once

#include <algorithm>
#include "simcore/em/world.hpp"
#include "simcore/ground_war/vehicle_fire.hpp"
#include <cmath>
#include <cstddef>
#include <string>
#include <functional>
#include <vector>

#include "simcore/command/air_picture.hpp"
#include "simcore/air_war/air_fight.hpp"
#include "simcore/air_war/data.hpp"
#include "simcore/air_war/front_line.hpp"
#include "simcore/air_war/hot_phase.hpp"
#include "simcore/air_war/logistics.hpp"
#include "simcore/air_war/opportunity.hpp"
#include "simcore/air_war/site_impact.hpp"
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/types.hpp"

namespace simcore {
namespace groundwar { class GroundWar; }
namespace airwar {

class AirCampaign;
struct ObservedRaid;
struct C2Message;
struct PackageRun;

// Optional synchronous observations of committed steps. No game state or random draws flow back.
struct ReviewObserver {
    virtual ~ReviewObserver() = default;
#ifdef SIMCORE_FRONT_STUDY
    virtual bool Withhold(const Package&,const ObjectState&,double) {return false;}
#endif
    virtual void SupportDecision(double,const std::string&,const std::string&,double,bool,const Vec3&) {}
    virtual void RadarWarning(double,const std::string&,bool,const std::string&,const WarningIndication&) {}
    virtual void Filed(const Package&,double) {}
    virtual void FlightStart(const Package&,std::size_t) {}
    virtual void Navigation(double,const std::string&,const std::string&,const std::string&,const std::vector<Vec3>&) {}
    virtual void AirMotion(double,const std::string&,const Vec3&,const Vec3&,double=0.,double=0.) {}
    virtual void CampaignArm(double,const std::string&,const std::string&,const std::string&,const std::string&,
                             const Vec3&,const Vec3&,const std::string&) {}
    virtual void Cruise(const Package&,std::size_t,int,double,const Vec3&,const std::string&) {}
    virtual void SurfaceRound(double,unsigned,const ObjectState&,std::size_t,const std::string&,const std::string&,
                              const Vec3&,const Vec3&,const std::string&,const std::string&) {}
    virtual void AirRound(double,unsigned,const std::string&,const std::string&,const std::string&,
                          const Vec3&,const Vec3&,double,const std::string&) {}
    virtual void AirCasualty(const Package&,const LossRecord&) {}
    virtual void AirBreak(double,const std::string&,const Vec3&,const std::string&,bool) {}
    virtual void EquipmentTransit(double,const std::string&,const FireEquipment&,const Vec3&,
                                  const std::string&,const std::string&) {}
    virtual void DefenceDecision(double,const std::string&,const Vec3&,const std::string&,const std::string&) {}
    virtual void AirDecision(double,const std::string&,const Vec3&,const std::string&,const std::string&) {}
    virtual void GroundBurst(double,const groundwar::VehicleFire&,const std::string&,const Vec3&) {}
    virtual void VehicleChanged(const groundwar::GroundWar&,const std::string&,double) {}
    virtual void SupportImpact(double,const std::string&,const std::string&,const Vec3&,bool) {}
    virtual void ReportedDown(double,const std::string&,const std::string&) {}
    virtual void AirWarning(double,const std::string&,const std::string&,const Vec3&,double,const std::string&,bool,const std::string& = {}) {}
    virtual void AirTrail(double,const std::string&,const std::string&,const Vec3&,bool) {}
    virtual void AirSearch(double,const std::string&,const std::string&,const Vec3&,bool) {}
    virtual void VisualContact(double,const command::VisualReport&,bool) {}
    virtual void AirGroundCall(const command::AirGroundMessage&) {}
    virtual void SensorJam(const Package&,const ObjectState&,const std::string&,const Vec3&,double,const RadarInterference&) {}
    virtual void AirPictureUpdate(double,const command::AirPlot&,bool,bool) {}
    virtual void SectorContact(double,const command::SectorReport&,const std::string&,const std::string&) {}
    virtual void ExpireContacts(double) {}
    virtual void DutyPoint(std::size_t, const Airframe&, double, const Vec3&, const std::string&, const std::string&, bool) {}
    virtual void Frame(const AirCampaign& game, bool force) = 0;
    virtual void Staff(const AirCampaign&, double, const std::vector<IntelReport>&) {}
    virtual void Message(const C2Message&, bool) {}
    virtual void Photo(const Package&, std::size_t, const ObjectState&, double, bool) {}
    virtual void Warning(const ObservedRaid&, double) {}
    virtual void GroundReport(const AirCampaign&, double, bool, std::size_t) {}
    virtual void Coverage(const Package&, std::size_t, const TheatreObject&, const RoutePoint&, const RoutePoint&, double, double) {}
    virtual void Leg(const Package& p, const PackageRun& run, std::size_t flight, std::size_t point,
                     std::size_t events, std::size_t damage, std::size_t losses, std::size_t missiles, bool released) = 0;
    virtual void Weapons(const Package& p, std::size_t flight, const ObjectState& site, double h, int rounds, bool incoming,
                         const Vec3& aircraft, const std::string& weapon,std::size_t receiver=FireUnit::none) = 0;
    virtual void Wounded(const Package&, std::size_t, int, double, const Vec3&, const std::string&) {}
    virtual void SiteImpact(const Package&,std::size_t,int,double,const Vec3&,int,const std::string&,
                            const std::vector<std::string>&,bool,const std::string& = {},bool = false) {}
    virtual void DeliveryEvent(const Package&,std::size_t,int,double,const Vec3&,const std::string&,const std::string&) {}
    virtual void RocketSalvo(const Package&,std::size_t,int,double,double,const Vec3&,const Vec3&) {}
    virtual void AirGround(const Package&, std::size_t, int, double, int, const Vec3&, const Vec3&) {}
    virtual void Intercept(const Package& p, const RearServices& rear, const ScrambleOffer& offer, const AbstractFightResult& fight, const Vec3& at, double h) = 0;
    virtual void Strike(const Package&, std::size_t, const ObjectState&, double, const std::string&, double) = 0;
    virtual void Jam(const Package&, const ObjectState&, double, const RadarInterference&) = 0;
    virtual void Collection(const ObjectState&, double, bool, double) = 0;
    virtual void Outcome(const Package& p, const PackageOutcome& result, double h) = 0;
};

struct ResolveContext {
    std::function<const em::EmitterDef*(const ObjectState&,std::size_t,double)> emission;
    bool continuous_surface=false;
    std::function<groundwar::VehicleFire(const Vec3&,double,bool,std::uint64_t)> defend_pass;
    std::function<std::string(const Vec3&,double,double,const std::string&,const std::string&,double,bool&)> ground_impact;
    ReviewObserver* review = nullptr;
    RearServices* rear = nullptr;
    std::function<std::vector<std::size_t>(const ObjectState&,int,std::size_t,double)> channels;
    std::function<ScrambleOffer(const Vec3&,int)> patrol;
    std::function<FightLoad(std::size_t)> remaining;
    std::function<bool(std::size_t,const std::string&,double)> acquired;
    std::function<Vec3(std::size_t)> position;
    std::function<void(const ScrambleOffer&,const AbstractFightResult&,double)> engage;
    const AirWarData* data = nullptr;
    std::vector<ObjectState>* truth = nullptr;  // parallel to data->theatre.objects
    const BatteryPosture* posture = nullptr;    // the player's battery
    const AirStaff* staff = nullptr;
    Weather weather = Weather::Clear;
    Rng* rng = nullptr;
    // A defence to leave out (the player's battery when its part of the raid was played as a mission).
    std::string skip_defence;
    // A played raid (AirCampaign::CompletePlayerMission): what flew inside this circle between these hours was the
    // scenario's, and the defences there took their chances in it (mission_bridge.hpp); every other part of every route
    // is resolved here, the way in before the scenario as much as the way out after it.
    Vec3 played_centre;
    double played_radius_m = 0.0;
    double played_from_h = 0.0;
    double played_to_h = 0.0;
    double awacs = 0.0;  // the share of the day the enemy's AWACS is on station (docs/air_war/11_SUPPORT.md)
    // The map's ground (route.mode 1, route_planner.hpp): a low flight is seen only where the ground lets a site see it.
    const RouteGround* ground = nullptr;
    // Targets of opportunity at the abstract level (roadmap B6, FindOpportunity): the campaign's seed for their keyed
    // draws (0: none, as before B6) and its phase (the Pact's free hunt).
    std::uint64_t fit_seed = 0;
    std::uint64_t opportunity_seed = 0;
    int phase = 0;
    // Our fighters' corridors as they are (S1, docs/air_battle/08_OUR_FIGHTERS.md section 9; theatre ENU, hours of the day):
    // a package timed into one its staff believes in meets defences near it holding fire for ours at its hours.
    std::vector<command::OwnAirZone> own_corridors;
    // The enemy's losses so far today (roadmap S5: §9.3's husbanding, read under hot_phase.mode 2).
    double losses_today = 0.0;
    // The front's line of contact (track F, F3.3: the ground war moves it; null: the theatre front's base line, as before).
    const LineOfContact* front_line = nullptr;
    // Our fighters by sector as they are (track F, F4.3; AirCampaign::FighterView()): the air battle's fighter threat is
    // the cover where it is fought. Off: the front's number, as before.
    FighterCoverView fighters;
};

// The leg a package's fighters meet its main flights on: the one from its IP (or a helicopter's hide); 1 without one.
inline int FighterLeg(const std::vector<RoutePoint>& r) {
    const int ip = std::max(RouteIndexOf(r, "ip"), RouteIndexOf(r, "hide"));
    return ip >= 0 ? ip : 1;
}

// How much a package's SEAD suppresses a radar defence it meets: its SEAD and hunter aircraft, its SEAD officer's skill
// and how well the package keeps together. Shared by the resolver and a played raid's neighbours (mission_bridge.hpp).
inline double PackageSuppression(const Package& p, const AirStaff& staff, const TuningTable& tune) {
    const int sead = p.Count(FlightRole::Sead) + p.Count(FlightRole::Hunter);
    const Officer* so = staff.HolderPtr(StaffRole::Sead);
    const double sead_skill = so != nullptr ? so->Effective(so->def.skills.sead) : 0.3;
    return tune.Get("attrition.sead_suppression") * std::min(1.0, sead / 2.0) * (0.6 + 0.4 * sead_skill) * (0.5 + 0.5 * p.coordination);
}

// The package leader's airmanship (0.5 without a leader).
inline double PackageAirmanship(const Package& p, const AirStaff& staff) {
    const Officer* leader = p.leader >= 0 ? &staff.officers[static_cast<std::size_t>(p.leader)] : nullptr;
    return leader != nullptr ? leader->Effective(leader->def.skills.airmanship) : 0.5;
}

// The package leader's nerve: the share of the package he will lose before turning back (0.25 + 0.3 x boldness, the
// planner's and his own abort_threshold quirks). One rule for the abstract resolver and the played raid (flights.hpp's
// package, roadmap B1), so the two turn back alike. Phase two (hot_phase.mode 2, roadmap S5, 10_FACTIONS.md §9.3): his
// faction's press_on moved by him, less its husbanding as the day's losses near its tolerance (hot_phase.hpp HotNerve), and
// the planner's quirk as before.
inline double PackageNerve(const Package& p, const AirStaff& staff, const FactionDef* faction = nullptr, int hot_mode = 0, double losses_today = 0.0) {
    const Officer* leader = p.leader >= 0 ? &staff.officers[static_cast<std::size_t>(p.leader)] : nullptr;
    const Officer* pln = p.planner >= 0 ? &staff.officers[static_cast<std::size_t>(p.planner)] : nullptr;
    if (faction != nullptr && hot_mode >= 2 && faction->hot.present) {
        double nerve = HotNerve(*faction, FlightRole::Strike, leader, true, nullptr, losses_today);
        if (pln != nullptr) nerve += 0.1 * pln->Quirk("abort_threshold");
        return ClampTo(nerve, 0.05, 0.9);
    }
    double nerve = 0.25 + 0.3 * (leader != nullptr ? leader->def.traits.boldness : 0.5);
    if (pln != nullptr) nerve += 0.1 * pln->Quirk("abort_threshold");
    if (leader != nullptr) nerve += 0.15 * leader->Quirk("abort_threshold");
    return ClampTo(nerve, 0.05, 0.9);
}

// A share of a route leg, from a to b (fractions 0..1 of it).
struct LegPiece {
    double a = 0.0;
    double b = 1.0;
};

// The parts of the leg r0-r1 the resolver resolves: all of it, less what a played raid's scenario flew (inside its
// circle while it ran).
inline std::vector<LegPiece> ResolvedPieces(const RoutePoint& r0, const RoutePoint& r1, const ResolveContext& c) {
    if (c.played_radius_m <= 0.0) return {LegPiece{}};
    const double dx = r1.pos.x - r0.pos.x, dy = r1.pos.y - r0.pos.y;
    const double fx = r0.pos.x - c.played_centre.x, fy = r0.pos.y - c.played_centre.y;
    const double qa = dx * dx + dy * dy;
    const double qc = fx * fx + fy * fy - c.played_radius_m * c.played_radius_m;
    double t_in = 0.0, t_out = 0.0;
    if (qa <= 0.0) {
        if (qc >= 0.0) return {LegPiece{}};
        t_in = 0.0;
        t_out = 1.0;
    } else {
        const double qb = 2.0 * (fx * dx + fy * dy);
        const double disc = qb * qb - 4.0 * qa * qc;
        if (disc <= 0.0) return {LegPiece{}};
        const double sq = std::sqrt(disc);
        t_in = Clamp01((-qb - sq) / (2.0 * qa));
        t_out = Clamp01((-qb + sq) / (2.0 * qa));
        if (t_out <= t_in) return {LegPiece{}};
    }
    // Played only if the inside part overlaps the scenario's hours.
    const double h_in = r0.t_h + t_in * (r1.t_h - r0.t_h), h_out = r0.t_h + t_out * (r1.t_h - r0.t_h);
    if (std::max(h_in, h_out) < c.played_from_h || std::min(h_in, h_out) > c.played_to_h) return {LegPiece{}};
    std::vector<LegPiece> out;
    if (t_in > 0.0) out.push_back(LegPiece{0.0, t_in});
    if (t_out < 1.0) out.push_back(LegPiece{t_out, 1.0});
    return out;
}

// What a package does in the air that its own side can hear of (roadmap B5, docs/air_battle/05_C2_AND_RETASKING.md
// §4.6): a launch its aircraft saw, a loss, a column found, a release, the package turning back. The abstract command
// posts (c2.hpp) read them as their flights' reports; each is dated when it happened.
struct AirEvent {
    enum class Kind { LaunchSeen, Loss, ColumnFound, Release, TurnedBack, ColumnHelp };
    Kind kind = Kind::LaunchSeen;
    double t_h = 0.0;
    int flight = -1;        // index into the package's flights
    std::string object_id;  // the defence that fired, the column found, the target
    Vec3 where;             // where it happened (the defence's place, the column's)
    int alive = 0;          // the flight's aircraft still flying then (somebody to report it)
};

// A package in the air (roadmap B5, A0): walked leg by leg in the order of time, so it has a place at every hour and its
// posts can act while it flies. Resolver::Begin sets it up, Resolver::StepTo walks every leg that ends by then.
// Isolate a weapon in a local ENU frame centred on its assigned transmitter.
// Copy on write when a campaign is forked for evaluation.
struct CampaignSeeker {
    em::EmWorld world;
    Vec3 origin,launch;
    std::string serial,source,target,weapon;
    bool signal_present=true;
    int station=0;
    explicit CampaignSeeker(unsigned seed):world(GeoPoint{},nullptr,seed) {}
    bool Start(const WarningLibrary& lib,const Vec3& from,const Vec3& to,const std::string& model) {
        const auto spec=lib.arms.find(weapon);
        auto radar=lib.transmitters.find(model);
        if (!lib.Covers(weapon,model)) return false;
        const auto& wave=radar->second.waveform;
        origin=to;launch=from;
        auto& scene=world.Scene();
        scene.lib.arms.push_back(spec->second);
        station=world.AddGroundPlatform(target,em::Side::Blue,0.,0.,4.);
        world.AddEmitter(station,radar->second);
        auto& tx=scene.emitters.front();
        tx.radiating=true;
        tx.pointing_az_rad=AzimuthOf(from-to);
        tx.pointing_el_rad=ElevationOf(from-to);
        em::Platform plane;
        plane.side=em::Side::Red;plane.kind=em::PlatformKind::FixedWing;
        plane.name=source;plane.position=from-to;
        const int carrier=world.AddPlatform(plane);
        return em::LaunchArm(scene,carrier,0,{0.,0.,4.},wave.freq_hz,wave.prf_hz)!=0;
    }
    em::ArmOutcome Advance(bool emitting,bool present,double h,ReviewObserver* review,const em::EmitterDef* current=nullptr) {
        auto& scene=world.Scene();
        auto& tx=scene.emitters.front();
        if (current && tx.def.id!=current->id) {
            tx.def=*current;
            tx.freq_hz=current->waveform.freq_hz;
        }
        tx.radiating=emitting && present;
        if (signal_present!=tx.radiating) {
            signal_present=tx.radiating;
            if (review) review->AirDecision(h,source,launch,signal_present?"ARM emission resumed":"ARM emission ceased",
                serial+" · "+target+" · "+weapon);
        }
        scene.FindPlatform(station)->alive=present;
        const auto& arm=scene.arms.front();
        for (int i=0;i<20 && arm.outcome==em::ArmOutcome::Flying;++i) {
            ++scene.tick;scene.time_s+=.1;
            em::RunArms(scene,.1);
        }
        const auto* missile=scene.FindPlatform(arm.platform_id);
        if (review && arm.outcome==em::ArmOutcome::Flying && missile)
            review->AirMotion(h,serial,origin+missile->position,missile->velocity.Normalized());
        if (review && arm.outcome!=em::ArmOutcome::Flying)
            review->CampaignArm(h,serial,source,target,weapon,launch,origin+arm.burst_point,
                arm.outcome==em::ArmOutcome::Hit?"Hit":"Miss");
        return arm.outcome;
    }
};
struct PendingImpact {
    double time;
    std::size_t flight;
    int count;
    Vec3 aim;
    int radar = -1;
    std::size_t receiver = FireUnit::none;
    std::shared_ptr<CampaignSeeker> seeker{};
    int member = 0;
    SiteAim assigned{};
    Vec3 release{};
    std::string arm_id{};
};

// Campaign averages in m/s, not a local missile guidance model.
inline double FlightHours(const Vec3& from, const Vec3& to, double speed) {
    return std::max(0.1, (to - from).Length() / speed) / 3600.0;
}
inline double StoreSpeed(const std::string& weapon) {
    return weapon == "shturm" ? 350.0 : 300.0;
}

struct PackageRun {
    // Independent release checks on the same clock as movement and impacts.
    struct Pass { double time,end; std::size_t flight; int slot; };
    std::vector<Pass> passes;
    std::vector<PendingImpact> impacts;
    double Next(const Package& p) const {
        double t = 1e30;
        for (const auto& pass : passes) t = std::min(t,pass.time);
        for (const auto& hit : impacts) t = std::min(t, hit.time);
        for (auto fi : order) if (!FlightDone(p, fi)) t = std::min(t, p.flights[fi].route[next_leg[fi]+1].t_h);
        return t;
    }
    std::vector<SortieFuel> fuel;
    std::vector<char> belt_done;  // per flight: its damaged aircraft have met their own belt (S1)
    PackageOutcome out;
    Rng rng{1};
    Rng* ext = nullptr;  // draw from this stream instead (Resolver::Resolve: the caller's)
    std::vector<double> suppressed;  // 0..1 how much each radar was suppressed
    std::vector<bool> engaged;
    bool abort_now = false;
    std::vector<std::size_t> order;     // the flights by their time over the target (decoys and SEAD first)
    std::vector<std::size_t> next_leg;  // per flight: the leg it flies next (its route's size: done)
    std::vector<std::vector<std::string>> photos;  // per flight: what its recce photographed, delivered once it is home (16.1)
    std::vector<int> arms_left;
    std::vector<AirEvent> events;       // since the last read (the posts take them)
    // The route planner's routes (route.mode 1, roadmap B2): one engagement a pass through a defence's reach however many
    // legs it takes (each flight's chord carried on to the pass's end, with the nearest it came for the ARMs), a low flight
    // seen only where the ground lets the site see it, and the corps' suppression at the package's gate.
    bool routed = false;
    bool on_ground = false;
    std::vector<double> corridor_supp;
    std::vector<std::vector<double>> pending;       // per flight, per object
    std::vector<std::vector<double>> pending_dist;  // per flight, per object
    double supp_base = 0.0;
    double airmanship = 0.5;
    double nerve = 0.5;
    int package_size = 1;
    bool begun = false;
    FightStores stores;
    std::map<std::size_t,double> warned_until, next_turn;
    std::map<std::size_t,std::string> priority_contact,air_choice;
    unsigned encounters=0;
    std::vector<bool> fight_home;
    std::vector<bool> fight_jettisoned;

    Rng& R() { return ext != nullptr ? *ext : rng; }
    bool FlightDone(const Package& p, std::size_t fi) const { return next_leg[fi] + 1 >= p.flights[fi].route.size(); }
    bool Done(const Package& p) const {
        if (!impacts.empty() || !passes.empty()) return false;
        for (std::size_t fi = 0; fi < p.flights.size() && fi < next_leg.size(); ++fi) {
            if (!FlightDone(p, fi)) return false;
        }
        return true;
    }
    // Where a flight is at `t_h` on its route (its last point past the end).
    static Vec3 PlaceOf(const Flight& fl, double t_h) {
        return FlightPositionAt(fl, t_h);
    }
};

// Send a flight in the air somewhere new from where it is now (a post's divert, a hunter's own leave: roadmap B5): its
// route from the leg it flies goes from its place at `now_h` to `place` and then on to the rest of its route (its last
// point, with `release_there`: its weapons are for the new place), the times moved by the detour at `speed_mps`.
inline bool RedirectFlight(Package& p, PackageRun& run, std::size_t fi, const Vec3& place, double now_h, double speed_mps, bool release_there, double desired_agl_m = -1.) {
    if (fi >= p.flights.size() || fi >= run.next_leg.size() || run.FlightDone(p, fi) || speed_mps <= 0.0) return false;
    Flight& fl = p.flights[fi];
    const std::size_t si = run.next_leg[fi];
    const RoutePoint& r0 = fl.route[si];
    if (now_h < r0.t_h) now_h = r0.t_h;
    RoutePoint here;
    here.pos = FlightPositionAt(fl, now_h, &here.agl_m);
    here.pos.z = r0.pos.z;
    here.t_h = now_h;
    here.tag = "divert";
    RoutePoint there = here;
    there.pos = Vec3{place.x, place.y, r0.pos.z};
    there.t_h = now_h + Dist2d(here.pos, there.pos) / speed_mps / 3600.0;
    there.tag = release_there ? "target" : "divert";
    std::vector<RoutePoint> route(fl.route.begin(), fl.route.begin() + static_cast<std::ptrdiff_t>(si + 1));
    route.push_back(here);
    route.push_back(there);
    if (release_there) {
        RoutePoint home = fl.route.back();
        home.t_h = there.t_h + Dist2d(there.pos, home.pos) / speed_mps / 3600.0;
        route.push_back(home);
        fl.release_index = static_cast<int>(si + 2);
        fl.aim_pos = there.pos;
        fl.released = false;
    } else {
        // On to where it was going, late by the detour.
        const std::size_t next = si + 1;
        const double back_h = there.t_h + Dist2d(there.pos, fl.route[next].pos) / speed_mps / 3600.0;
        const double shift = std::max(0.0, back_h - fl.route[next].t_h);
        if (desired_agl_m>=0.) {
            // Gameplay rate limit on both the diversion and the return to plan.
            const double out=25.*3600.*(there.t_h-now_h);
            const double back=25.*3600.*(fl.route[next].t_h+shift-there.t_h);
            const double resume=fl.route[next].agl_m;
            const double low=std::max(here.agl_m-out,resume-back);
            const double high=std::min(here.agl_m+out,resume+back);
            if (low<=high) route.back().agl_m=std::clamp(desired_agl_m,low,high);
        }
        for (std::size_t k = next; k < fl.route.size(); ++k) {
            RoutePoint q = fl.route[k];
            q.t_h += shift;
            route.push_back(q);
        }
        if (fl.release_index > static_cast<int>(si)) fl.release_index += 2;
    }
    fl.route = route;
    return true;
}

// A flight recalled (roadmap S2): from where it is now straight back to the end of its route, its load kept (aborted: it
// releases nothing). False if it is done or has released already.
inline bool RecallFlight(Package& p, PackageRun& run, std::size_t fi, double now_h, double speed_mps) {
    if (fi >= p.flights.size() || fi >= run.next_leg.size() || run.FlightDone(p, fi) || speed_mps <= 0.0) return false;
    Flight& fl = p.flights[fi];
    if (fl.released || fl.aborted) return false;
    const std::size_t si = run.next_leg[fi];
    const RoutePoint& r0 = fl.route[si];
    if (now_h < r0.t_h) now_h = r0.t_h;
    RoutePoint here;
    here.pos = PackageRun::PlaceOf(fl, now_h);
    here.pos.z = r0.pos.z;
    here.agl_m = r0.agl_m;
    here.t_h = now_h;
    here.tag = "recall";
    RoutePoint home = fl.route.back();
    home.t_h = now_h + Dist2d(here.pos, home.pos) / speed_mps / 3600.0;
    std::vector<RoutePoint> route(fl.route.begin(), fl.route.begin() + static_cast<std::ptrdiff_t>(si + 1));
    route.push_back(here);
    route.push_back(home);
    fl.route = route;
    fl.release_index = -1;
    fl.aborted = true;
    return true;
}

class Resolver {
public:
    // The whole package at once, drawing from `c.rng` (the bench's and the tests' way; the campaign steps it in time).
    // `by_flight`: each flight's whole route before the next's, in the order over the target, as the resolver walked them
    // before roadmap B5 (a campaign replaying a save of version 1, c2.mode 0); else every leg in the order of time.
    PackageOutcome Resolve(Package& p, ResolveContext& c, bool by_flight = false) {
        PackageRun run;
        Begin(p, c, run, Rng(1));
        run.ext = c.rng;
        if (by_flight) {
            for (std::size_t i = 0; i < run.order.size(); ++i) run.order[i] = i;
            std::stable_sort(run.order.begin(), run.order.end(), [&](std::size_t a, std::size_t b) {
                return TargetTime(p.flights[a]) < TargetTime(p.flights[b]);
            });
            c_ = &c;
            run_ = &run;
            legacy_ = true;
            for (const std::size_t fi : run.order) {
                while (!run.FlightDone(p, fi)) Leg(p, fi);
            }
        } else {
            StepTo(p, c, run, 1e18);
        }
        legacy_ = false;
        run.ext = nullptr;
        p.resolved = true;
        return run.out;
    }

    // A package taking off: its draws from `rng` (a fork keyed by the package: interleaving packages in time changes none
    // of one package's draws).
    void Begin(Package& p, ResolveContext& c, PackageRun& run, Rng rng) {
        const AirWarData& d = *c.data;
        run = PackageRun();
        if (!d.theatre.stores.empty()) {
            run.fuel.resize(p.flights.size());
            for (std::size_t i = 0; i < p.flights.size(); ++i) {
                const auto& fl = p.flights[i];
                if (const auto* type = d.faction.Aircraft(fl.aircraft)) {
                    run.fuel[i].Start(*type);
                    run.fuel[i].offload_kg = fl.tanker_kg;
                }
            }
        }
        run.rng = rng;
        run.out.package_id = p.id;
        run.out.truth_applied = true;
        run.supp_base = PackageSuppression(p, *c.staff, d.tuning);
        run.airmanship = PackageAirmanship(p, *c.staff);
        // The share of the package he will lose before turning back (phase two under hot_phase.mode 2, roadmap S5).
        run.nerve = PackageNerve(p, *c.staff, &d.faction, static_cast<int>(d.tuning.Get("hot_phase.mode")), c.losses_today);
        run.package_size = std::max(1, p.Aircraft());
        run.suppressed.assign(d.theatre.objects.size(), 0.0);
        run.engaged.assign(d.theatre.objects.size(), false);
        // Decoys and SEAD go first in time; a tie keeps the plan's order.
        run.order.resize(p.flights.size());
        for (std::size_t i = 0; i < run.order.size(); ++i) run.order[i] = i;
        std::stable_sort(run.order.begin(), run.order.end(), [&](std::size_t a, std::size_t b) {
            return TargetTime(p.flights[a]) < TargetTime(p.flights[b]);
        });
        // The route planner's routes (route.mode 1): a defence engages once a pass however many legs the pass takes, sees a
        // low flight only where the ground lets it, and the corps suppresses the defences at a gate where the land forces
        // face each other when the package asked for it (jsead_1982).
        const TuningTable& tune = d.tuning;
        const FrontDef* front = d.theatre.FrontFor(d.faction.front);
        run.routed = tune.Get("route.mode") >= 1.0;
        run.on_ground = run.routed && c.ground != nullptr && c.ground->HasGround();
        run.corridor_supp.assign(d.theatre.objects.size(), 0.0);
        if (run.routed && p.corridor_suppression && front != nullptr) {
            for (const EntryPoint& g : front->entries) {
                if (g.id != p.entry) continue;
                bool land = false;
                for (std::size_t oj = 0; oj < d.theatre.objects.size(); ++oj) {
                    const TheatreObject& o = d.theatre.objects[oj];
                    if (o.kind == ObjectKind::Troops && (*c.truth)[oj].function > 0.05 &&
                        Dist2d((*c.truth)[oj].pos, g.pos) < tune.Get("route.land_front_m")) {
                        land = true;
                    }
                }
                for (std::size_t oj = 0; land && oj < d.theatre.objects.size(); ++oj) {
                    if (Dist2d((*c.truth)[oj].pos, g.pos) < tune.Get("route.corridor_halfwidth_m")) run.corridor_supp[oj] = tune.Get("route.corridor_suppression");
                }
            }
        }
        const std::size_t per = run.routed ? d.theatre.objects.size() : 0;
        run.pending.assign(p.flights.size(), std::vector<double>(per, 0.0));
        run.pending_dist.assign(p.flights.size(), std::vector<double>(per, 1e18));
        run.next_leg.assign(p.flights.size(), 0);
        run.photos.assign(p.flights.size(), std::vector<std::string>());
        run.arms_left.assign(p.flights.size(), 0);
        run.fight_home.assign(p.flights.size(), false);
        run.fight_jettisoned.assign(p.flights.size(), false);
        for (std::size_t fi = 0; fi < p.flights.size(); ++fi) {
            Flight& fl = p.flights[fi];
            if (const auto* type = d.faction.Aircraft(fl.aircraft))
                fl.slot_table = d.faction.FormationsFor(FormationClassOf(type->helicopter, fl.role));
            if (fl.racks.empty() || !p.played) fl.IssueStores();
            run.arms_left[fi] = fl.AvailableArms();
            if (d.faction.Aircraft(fl.aircraft) == nullptr || fl.count <= 0) run.next_leg[fi] = fl.route.empty() ? 0 : fl.route.size() - 1;
        }
        run.begun = true;
    }

    // Walk every leg that ends by `t_h`, in the order of time (a tie: the flights' order over the target).
    void StepTo(Package& p, ResolveContext& c, PackageRun& run, double t_h) {
        c_ = &c;
        run_ = &run;
        for (;;) {
            int best = -1;
            double best_t = 0.0;
            for (std::size_t k = 0; k < run.order.size(); ++k) {
                const std::size_t fi = run.order[k];
                if (run.FlightDone(p, fi)) continue;
                const double te = p.flights[fi].route[run.next_leg[fi] + 1].t_h;
                if (te > t_h) continue;
                if (best < 0 || te < best_t) {
                    best = static_cast<int>(fi);
                    best_t = te;
                }
            }
            auto next = std::min_element(run.impacts.begin(), run.impacts.end(),
                [](const auto& x, const auto& y) { return x.time < y.time; });
            auto check=std::min_element(run.passes.begin(),run.passes.end(),
                [](const auto& x,const auto& y){return x.time<y.time;});
            if (check!=run.passes.end() && check->time<=t_h && (best<0 || check->time<=best_t) &&
                (next==run.impacts.end() || check->time<next->time)) {
                const auto pass=*check;
                run.passes.erase(check);
                CheckPass(p,pass);
                continue;
            }
            if (next != run.impacts.end() && next->time <= t_h && (best < 0 || next->time <= best_t)) {
                auto hit = *next;
                run.impacts.erase(next);
                auto& fl = p.flights[hit.flight];
                const auto* a = c.data->faction.Aircraft(fl.aircraft);
                if (hit.radar < 0) {
                    // A retask after release cannot redirect a store already in flight.
                    run.out.last_target_impact_h = hit.time;
                    const auto current = fl.aim_pos;
                    fl.aim_pos = hit.aim;
                    Deliver(p, fl, hit.flight, *a, hit.count, run.airmanship, run.out, hit.time, hit.release, hit.member, true, hit.assigned);
                    fl.aim_pos = current;
                } else {
                    const auto j = static_cast<std::size_t>(hit.radar);
                    auto& st = (*c.truth)[j];
                    const double before=st.function;
                    if (hit.seeker) {
                        if (hit.seeker.use_count()>1) hit.seeker=std::make_shared<CampaignSeeker>(*hit.seeker);
                        const bool present=st.function>.05 && hit.receiver<st.equipment.parts.size() &&
                            !st.equipment.parts[hit.receiver].disabled && Dist2d(st.equipment.Place(st.pos,hit.receiver),hit.aim)<=1.;
                        const bool active=present && !st.march && !st.overrun && st.travelling_until_h<=hit.time &&
                            !(c.data->theatre.objects[j].player && c.posture && c.posture->fight_silent);
                        const auto* current=active && c.emission?c.emission(st,hit.receiver,hit.time):nullptr;
                        const bool emitting=active && (c.emission?current!=nullptr:st.equipment.Watch(hit.receiver,hit.time*3600.,false));
                        const auto outcome=hit.seeker->Advance(emitting,present,hit.time,c.review,current);
                        if (outcome==em::ArmOutcome::Flying) {
                            hit.time+=2./3600.;
                            run.impacts.push_back(std::move(hit));
                            continue;
                        }
                        if (before<=0. || st.march==2 || st.travelling_until_h>hit.time) continue;
                        if (outcome==em::ArmOutcome::Hit && present) {
                            const auto& terminal=hit.seeker->world.Scene();
                            FireArms(fl,*a,c.data->theatre.objects[j],st,hit.count,run.out,run.suppressed[j],hit.receiver,true,
                                SiteRepair::Blast(terminal.arms.front().miss_m,terminal.lib.arms.front().lethal_radius_m));
                        }
                        // The seeker scene contains just the nominated emitter.
                        // Apply the same burst to its neighbours, even on a miss
                        // of that emitter. Already disabled parts cannot die twice.
                        const auto& scene=hit.seeker->world.Scene();
                        const auto& arm=scene.arms.front();
                        const double radius=scene.lib.arms.front().lethal_radius_m;
                        const double dz=arm.burst_point.z-4.; // Start's platform height in the local scene
                        if (arm.burst_s>=0. && std::abs(dz)<=radius) {
                            const int working=st.equipment.Working();
                            const auto at=hit.seeker->origin+arm.burst_point;
                            const auto losses=SiteBurst(st.equipment,st.pos,at,std::sqrt(radius*radius-dz*dz),1.,
                                [](double){return true;});
                            if (!losses.empty()) {
                                const double prior=st.function;
                                st.function=st.equipment.AfterLoss(prior,working);
                                if (prior>st.function) run.out.AddDamage(st.id,prior-st.function);
                                if (prior>0. && st.function<=0.) run.out.destroyed.push_back(st.id);
                                for (const auto& id:losses) run.out.notes.push_back(fl.callsign+" ARM burst disabled "+id);
                            }
                        }
                        if (st.function>=before) continue;
                    } else {
                        if (st.function<=0. || st.march || Dist2d(st.equipment.Place(st.pos,hit.receiver),hit.aim)>1.) continue;
                        if (hit.receiver!=FireUnit::none && (hit.receiver>=st.equipment.parts.size() || st.equipment.parts[hit.receiver].disabled)) continue;
                        FireArms(fl,*a,c.data->theatre.objects[j],st,hit.count,run.out,run.suppressed[j],hit.receiver,false,RepairGrade::Moderate,hit.arm_id);
                    }
                    if (st.function <= 0.0) st.wrecked_h = hit.time;
                    st.equipment.SyncSections(st.function);
                    if (c.rear) c.rear->Damage(*c.data, *c.truth, hit.radar, hit.time);
                    if (c.review && st.function < before)
                        c.review->Strike(p, hit.flight, st, hit.time, hit.seeker?hit.seeker->weapon:hit.arm_id, before);
                }
                continue;
            }
            if (best < 0) break;
            const auto fi = static_cast<std::size_t>(best);
            if (!c.review) {
                Leg(p, fi);
                continue;
            }
            const auto point = run.next_leg[fi], ev = run.events.size(), dmg = run.out.damage.size();
            const auto lost = run.out.losses.size(), missiles = run.out.missiles_downed.size();
            const bool released = p.flights[fi].released;
            Leg(p, fi);
            c.review->Leg(p, run, fi, point, ev, dmg, lost, missiles, released);
        }
    }

private:
    bool legacy_ = false;
    ResolveContext* c_ = nullptr;
    PackageRun* run_ = nullptr;

    Rng& R() { return run_->R(); }

    void Event(AirEvent::Kind kind, double t_h, std::size_t fi, const std::string& id, const Vec3& where, int alive) {
        AirEvent e;
        e.kind = kind;
        e.t_h = t_h;
        e.flight = static_cast<int>(fi);
        e.object_id = id;
        e.where = where;
        e.alive = alive;
        run_->events.push_back(e);
    }

    // The flight is done with its route (shot down, turned back, home): reconnaissance without a release point
    // photographs what was along it.
    // A defence near our fighters' corridor, at its hours, holds fire for ours (S1, mt_1973_nvn pp. 13-14): the share it keeps.
    double OwnCorridorHold(const Package& p, const Vec3& at, double when_h) const {
        const AirWarData& d = *c_->data;
        if (!d.has_own_air || d.tuning.Get("own_air.mode") < 1.0) return 1.0;
        double hod = std::fmod(d.theatre.start_hour + when_h, 24.0);
        if (hod < 0.0) hod += 24.0;
        for (const command::OwnAirZone& z : c_->own_corridors) {
            if (z.id != p.own_corridor || hod < z.from_h || hod > z.to_h || z.DistanceM(at) > d.own_air.learning.near_m) continue;
            return 1.0 - d.own_air.learning.hold_fire;
        }
        return 1.0;
    }
    // Its damaged aircraft come home over its own ground air defence (S1, docs/air_battle/08_OUR_FIGHTERS.md section 10): off
    // its way home (NATO's minimum risk route, the Pact's return corridor) and with its IFF answer failed (Mode 4; Kremniy or
    // Parol), each by a chance, and then its own belt may shoot one down; written in its records as lost to its own fire, in
    // the faction's own words (OwnAdDef). Draws from a fork of the package's stream keyed on kOwnAirKey + 0x900 (none taken).
    void OwnBelt(Package& p, std::size_t fi) {
        const AirWarData& d = *c_->data;
        const OwnAdDef& a = d.faction.own_ad;
        if (!a.present || d.tuning.Get("own_air.mode") < 1.0 || fi >= p.flights.size()) return;
        PackageRun& run = *run_;
        if (run.belt_done.size() < p.flights.size()) run.belt_done.resize(p.flights.size(), 0);
        if (run.belt_done[fi] != 0) return;
        run.belt_done[fi] = 1;
        Flight& fl = p.flights[fi];
        const int damaged = std::min(fl.damaged, fl.count - fl.lost);
        if (damaged <= 0 || fl.route.empty() || fl.role == FlightRole::Missile) return;
        Rng belt = R().Fork(command::kOwnAirKey + 0x900ull + (static_cast<std::uint64_t>(p.id) << 8) + static_cast<std::uint64_t>(fi));
        for (int k = 0; k < damaged; ++k) {
            const bool off = belt.Chance(a.off_mrr_damaged);
            const bool mode4 = belt.Chance(a.mode4_failed_damaged);
            if (!(off && mode4) || !belt.Chance(a.belt_kill)) continue;
            LossRecord lr;
            lr.flight = static_cast<int>(fi);
            lr.by = a.belt;
            lr.where = fl.route.back().pos;
            lr.own_fire = true;
            lr.slot = run.out.LoseAircraft(fl, lr.flight, true);
            lr.when_h = fl.route.back().t_h;
            lr.where = fl.FlownAt(lr.when_h, lr.slot);
            run.out.losses.push_back(lr);
            ++fl.lost;
            Event(AirEvent::Kind::Loss, fl.route.back().t_h, fi, a.belt, lr.where, fl.count - fl.lost);
            run.out.notes.push_back(fl.callsign + ": a damaged aircraft lost to its own " + a.belt + " coming home " + a.route + ", " + a.iff);
        }
    }

    void Finish(Package& p, std::size_t fi) {
        OwnBelt(p, fi);
        Flight& fl = p.flights[fi];
        run_->next_leg[fi] = fl.route.empty() ? 0 : fl.route.size() - 1;
        const AircraftType* a = c_->data->faction.Aircraft(fl.aircraft);
        if (a != nullptr && fl.role == FlightRole::Recce && !fl.breakOff && !fl.released && fl.release_index < 0 && fl.lost < fl.count && (!c_->data->adaptive_tasking || !fl.aborted)) Photograph(p, fi, *a, run_->out.recce_seen, fl.route.empty() ? p.tot_h : fl.route.back().t_h);
        // What it photographed at its release point reaches its staff only if it is home (roadmap 16.1).
        if (fi < run_->photos.size() && !run_->photos[fi].empty()) {
            std::vector<std::string>& photos = run_->photos[fi];
            if (fl.lost < fl.count) {
                if (c_->review) for (const auto& id : photos) {
                    const int k = c_->data->theatre.IndexOf(id);
                    if (k >= 0 && !fl.route.empty())
                        c_->review->Photo(p, fi, (*c_->truth)[static_cast<std::size_t>(k)], fl.route.back().t_h, true);
                }
                run_->out.recce_seen.insert(run_->out.recce_seen.end(), photos.begin(), photos.end());
            } else {
                run_->out.notes.push_back(fl.callsign + " lost with its photographs");
                std::string by;
                for (const LossRecord& l : run_->out.losses) {
                    if (l.flight == static_cast<int>(fi)) by = l.by;
                }
                run_->out.photos_lost_by.push_back(by);
            }
            photos.clear();
        }
    }

    // The air battle over the package at `t_h` (roadmap B8): our fighters against its fighters and its strikers, the losses
    // written to each flight where it is then, with our regiment as the one that shot it down. Its draws come from a fork
    // of the package's stream (taking none from it) and the chain's keyed draws.
    void AirBattle(Package& p, double t_h, const Vec3& where,const ScrambleOffer* attacked=nullptr,int initiator=-1) {
        ResolveContext& c = *c_;
        PackageRun& run = *run_;
        PackageOutcome& out = run.out;
        const AirWarData& d = *c.data;
        const AbstractAirFight fight(d);
        AbstractFightSetup setup = AbstractAirFight::SetupFor(d, p, c.awacs, c.weather, c.fighters, where);
        setup.fit_seed = c.fit_seed;
        setup.fight_h = t_h;
        setup.fields = c.truth;
        ScrambleOffer offer;
        if (c.rear) {
            offer = attacked ? *attacked : c.patrol ? c.patrol(where,p.id) : c.rear->Offer(d, *c.truth, where);
            if (offer.aircraft.empty()) return;
            setup.on_station = static_cast<bool>(c.patrol);
            setup.regiment = offer.regiment;
            setup.fit = offer.type;
            setup.available = static_cast<int>(offer.aircraft.size());
        }
        std::vector<int> alive(p.flights.size(), 0);
        for (std::size_t fi = 0; fi < p.flights.size(); ++fi) alive[fi] = std::max(0, p.flights[fi].count - p.flights[fi].lost);
        const bool recurrent=d.recurrent_air && d.reactive_flights && d.sector_reports && d.field_perception && c.patrol;
        if (recurrent) {
            setup.remaining=&run.stores;setup.initiator=initiator;
            if (c.position) for (auto tail:offer.aircraft) setup.tails.emplace_back("tail/"+std::to_string(tail+1),c.position(tail));
            if (c.remaining) for (auto tail:offer.aircraft) setup.friendly.push_back(c.remaining(tail));
            setup.warned.resize(alive.size());
            for (std::size_t fi=0;fi<alive.size();++fi) {
                const auto& fl=p.flights[fi];
                if ((initiator>=0 && static_cast<int>(fi)!=initiator) || run.FlightDone(p,fi) || fl.aborted || run.fight_home[fi] || fl.route.empty() ||
                    t_h<fl.route.front().t_h || t_h>fl.route.back().t_h ||
                    Dist2d(PackageRun::PlaceOf(fl,t_h),where)>30000.) alive[fi]=0;
                if (alive[fi] && c.acquired) {
                    const auto subject="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
                    for (auto tail:offer.aircraft) if (c.acquired(tail,subject,t_h)) setup.local_fix=true;
                }
                setup.warned[fi]=run.warned_until.count(fi) && run.warned_until.at(fi)>=t_h;
            }
        }
        const auto sequence=recurrent?++run.encounters:0u;
        Rng fork = R().Fork(0xB8F16B47ull ^ static_cast<std::uint64_t>(p.id) ^ (static_cast<std::uint64_t>(sequence)<<32));
        const std::uint64_t seed = fork.Next();
        const AbstractFightResult res = fight.Resolve(p, alive, setup, seed);
        if (c.rear) {
            if (recurrent && !res.casualties.empty()) {
                const auto before=offer.aircraft;
                offer.aircraft.clear();
                for (auto i:res.casualties) offer.aircraft.push_back(before[static_cast<std::size_t>(i)]);
                for (auto tail:before) if (std::find(offer.aircraft.begin(),offer.aircraft.end(),tail)==offer.aircraft.end()) offer.aircraft.push_back(tail);
            }
            if (c.engage) c.engage(offer,res,t_h);
            else c.rear->Fly(offer, res.dispatched, static_cast<int>(res.ours_lost.size()), res.found, t_h);
            if (c.review) c.review->Intercept(p, *c.rear, offer, res, where, t_h);
        }
        if (!res.found) return;
        ++out.air_fights;
        Rng more(seed ^ 0x5EEDB8ull);
        for (const AbstractFightResult::Loss& l : res.enemy_lost) {
            if (l.flight < 0 || static_cast<std::size_t>(l.flight) >= p.flights.size()) continue;
            Flight& fl = p.flights[static_cast<std::size_t>(l.flight)];
            if (fl.lost >= fl.count) continue;
            LossRecord lr;
            lr.flight = l.flight;
            lr.by = l.by;
            lr.fighter = true;
            lr.where = PackageRun::PlaceOf(fl, t_h);
            lr.officer = fl.officer >= 0 && fl.lost == 0;
            lr.captured = more.Chance(0.5);
            lr.slot = out.LoseAircraft(fl, lr.flight,false,l.slot);
            lr.when_h = t_h;
            lr.where = fl.FlownAt(t_h, lr.slot);
            out.losses.push_back(lr);
            ++fl.lost;
            Event(AirEvent::Kind::Loss, t_h, static_cast<std::size_t>(l.flight), l.by, lr.where, fl.count - fl.lost);
        }
        for (const std::string& by : res.ours_lost) out.our_fighters_lost.push_back(by);
        out.fight_attacked_flights += res.attacked;
        out.fight_jettison_drawn += res.jettison_drawn;
        out.fight_aborted += static_cast<int>(res.aborted.size());
        for (const int fi : res.aborted) {
            run.fight_home[static_cast<std::size_t>(fi)] = true;
            out.aborted_flights.push_back(fi);
        }
        for (const int fi : res.jettisoned) {
            if (run.fight_jettisoned[static_cast<std::size_t>(fi)]) continue;
            run.fight_jettisoned[static_cast<std::size_t>(fi)] = true;
            out.jettisoned_flights.push_back(fi);
        }
        std::string note = "our fighters (" + std::to_string(res.ours_up) + ") found it";
        if (res.met_cover) note += ", met its fighters";
        if (res.reached) note += ", reached its strikers";
        note += ": " + std::to_string(res.enemy_lost.size()) + " of its aircraft and " + std::to_string(res.ours_lost.size()) + " of ours shot down";
        out.notes.push_back(note);
    }

    // One leg of one flight: the defences it passes, the defender's fighters, the leader's nerve, the release.
    void Leg(Package& p, std::size_t oi) {
        ResolveContext& c = *c_;
        PackageRun& run = *run_;
        PackageOutcome& out = run.out;
        const AirWarData& d = *c.data;
        const TuningTable& tune = d.tuning;
        const FrontDef* front = d.theatre.FrontFor(d.faction.front);
        Flight& fl = p.flights[oi];
        const AircraftType* a = d.faction.Aircraft(fl.aircraft);
        const std::size_t si = run.next_leg[oi];
        int alive = fl.count - fl.lost;
        if (a == nullptr || alive <= 0) {
            Finish(p, oi);
            return;
        }
        const bool main = fl.role == FlightRole::Strike || fl.role == FlightRole::Dead || fl.role == FlightRole::Helicopter;
        int& arms_left = run.arms_left[oi];
        arms_left=fl.AvailableArms();
        const RoutePoint& r0 = fl.route[si];
        const RoutePoint& r1 = fl.route[si + 1];
        const bool before_release = fl.release_index < 0 || static_cast<int>(si) < fl.release_index;
        if (oi < run.fuel.size()) {
            auto& fuel = run.fuel[oi];
            fuel.Leg(fl, si);
            if (before_release && fuel.Share() <= a->bingo_share && fuel.offload_kg <= 0.0) {
                fl.aborted = true;
                out.aborted_flights.push_back(static_cast<int>(oi));
                out.notes.push_back(fl.callsign + " returned at fuel reserve");
                Finish(p, oi);
                return;
            }
        }
        const bool sent_home = oi < run.fight_home.size() && run.fight_home[oi];
        if (main && (run.abort_now || sent_home) && before_release) {
            fl.aborted = true;
            Finish(p, oi);
            return;
        }
        const int fighter_leg = FighterLeg(fl.route);
        const bool masked = run.on_ground && c.ground != nullptr && (fl.profile == Profile::Low || a->helicopter);
        const std::vector<LegPiece> pieces = ResolvedPieces(r0, r1, c);
        std::vector<std::pair<double, double>> spans;
        for (std::size_t pi = 0; pi < pieces.size(); ++pi) {
            const LegPiece& piece = pieces[pi];
            const Vec3 p0 = piece.a <= 0.0 ? r0.pos : r0.pos + (r1.pos - r0.pos) * piece.a;
            const Vec3 p1 = piece.b >= 1.0 ? r1.pos : r0.pos + (r1.pos - r0.pos) * piece.b;
            for (std::size_t oj = 0; oj < d.theatre.objects.size(); ++oj) {
                const TheatreObject& def = d.theatre.objects[oj];
                ObjectState& st = (*c.truth)[oj];
                if (c.continuous_surface) continue;
                if (!def.defence.present || st.function <= 0.05 || def.decoy || st.march != 0) continue;  // a unit on a move fires nothing (F4.2)
                if (!c.skip_defence.empty() && def.id == c.skip_defence) continue;
                if (!st.equipment.Ready(st.missiles) || (c.rear && def.defence.missiles > 0 && st.supply <= 0.0)) continue;
                if (def.defence.max_target_mps > 0.0 && a->cruise_mps > def.defence.max_target_mps) continue;  // too fast for it
                double enter = 0.0, leave = 0.0;
                const double effective_radius=st.equipment.LocalGuns()?std::min(9500.,def.defence.radius_m):def.defence.radius_m;
                double chord = ChordInCircle2d(p0, p1, st.pos, effective_radius, &enter, &leave);
                // Preserve the actual visible parts before adjacent legs are combined into a single engagement.
                const bool watch = c.review && chord > 0.0 && alive > 0 && !(def.defence.radar && def.player && c.posture->fight_silent);
                if (watch) {
                    spans.clear();
                    if (!run.routed || !masked) spans.emplace_back(enter, leave);
                }
                double arm_dist = -1.0;
                if (run.routed && chord > 0.0 && masked) {
                    chord = c.ground->Seen(def.id, st.pos, def.defence.radius_m, p0, p1, r0.agl_m + (r1.agl_m - r0.agl_m) * piece.a,
                                               r0.agl_m + (r1.agl_m - r0.agl_m) * piece.b, true, nullptr, watch ? &spans : nullptr);
                }
                if (watch) for (const auto& span : spans)
                    c.review->Coverage(p, oi, def, r0, r1, piece.a + span.first * (piece.b - piece.a),
                                       piece.a + span.second * (piece.b - piece.a));
                if (run.routed) {
                    double& pending = run.pending[oi][oj];
                    double& pending_dist = run.pending_dist[oi][oj];
                    if (chord > 0.0) {
                        const double dist = SegmentDistance2d(st.pos, p0, p1);
                        // The pass goes on into the next leg: one engagement for the whole pass, where it ends.
                        const bool last_piece = pi + 1 == pieces.size();
                        const bool at_release = static_cast<int>(si + 1) == fl.release_index;
                        if (last_piece && !at_release && si + 2 < fl.route.size()) {
                            const RoutePoint& r2 = fl.route[si + 2];
                            double next = ChordInCircle2d(r1.pos, r2.pos, st.pos, def.defence.radius_m);
                            if (next > 0.0 && masked) next = c.ground->Seen(def.id, st.pos, def.defence.radius_m, r1.pos, r2.pos, r1.agl_m, r2.agl_m, true);
                            if (next > 0.0) {
                                pending += chord;
                                pending_dist = std::min(pending_dist, dist);
                                continue;
                            }
                        }
                        chord += pending;
                        arm_dist = std::min(pending_dist, dist);
                    }
                    pending = 0.0;
                    pending_dist = 1e18;
                }
                if (chord <= 0.0) continue;
                double along = 0.0;
                SegmentDistance2d(st.pos, p0, p1, &along);
                const double when_h = r0.t_h + (piece.a + along * (piece.b - piece.a)) * (r1.t_h - r0.t_h);
                const bool radar = def.defence.radar && !st.equipment.LocalGuns();
                const bool emcon = def.player ? c.posture->fight_silent : false;
                if (st.travelling_until_h>when_h) continue;
                auto& eq=st.equipment;
                std::vector<std::size_t> orders;
                if (eq.Detailed()) {
                    if (radar && c.channels && !emcon) orders=c.channels(st,p.id,oi,when_h);
                    else for (std::size_t n=0;n<eq.parts.size();++n) {
                        const auto k=eq.NextMount(n);
                        if (k==FireUnit::none) break;
                        orders.push_back(k);
                    }
                    if (orders.empty() && !(radar && !emcon && arms_left>0 &&
                        (fl.role==FlightRole::Sead || fl.role==FlightRole::Hunter))) continue;
                    // A shared missile director requires illumination. Optical mounts can remain silent.
                    if (!orders.empty() && emcon && radar && st.missiles>=0 && eq.Director(orders.front())!=orders.front()) continue;
                }
                const auto rx=orders.empty()?FireUnit::none:eq.Director(orders.front());
                // Search may be radiating even when the director has no hold.
                auto emitter=rx;
                if (radar && !emcon && eq.Detailed() && orders.empty()) {
                    for (std::size_t k=0;k<eq.parts.size();++k) {
                        if (eq.parts[k].role=="search" && eq.Watch(k,when_h*3600.,false)) {emitter=k;break;}
                    }
                    if (emitter==FireUnit::none) continue;
                }
                if (radar && !emcon && emitter!=FireUnit::none && eq.watch.mode!=WatchOrder::Routine &&
                    !eq.Watch(emitter,when_h*3600.,true)) continue;
                const auto origin=eq.Place(st.pos,emitter);
                const auto& source=emitter==FireUnit::none?def.id:eq.parts[emitter].id;
                // A radar defence radiates while it engages (not under EMCON): ELINT hears it; SEAD fires at it.
                if (radar && !emcon) {
                    out.AddEmission(source, chord / std::max(50.0, a->cruise_mps) + 30.0);
                    if (arms_left > 0 && (fl.role == FlightRole::Sead || fl.role == FlightRole::Hunter)) {
                        const double dist = arm_dist >= 0.0 ? arm_dist : SegmentDistance2d(st.pos, p0, p1);
                        const double separation=eq.Detailed()?SegmentDistance2d(origin,p0,p1):dist;
                        const auto signal=emitter!=FireUnit::none?GroundSignal(eq.parts[emitter].model,rx!=FireUnit::none):
                            (def.defence.system=="osa"?GroundSignal("osa_9a33",true):std::string{});
                        int shots=0;
                        for (int slot=1;slot<=fl.count && shots<2;++slot) {
                            if (!fl.CanSuppress(slot,fl.aim_key==st.id,true)) continue;
                            for (int index=0;index<fl.AssignedArms(slot);++index) {
                                if (!fl.Aboard(slot,index)) continue;
                                const auto& weapon=fl.Round(slot,index,fl.ArmFit(*a,d.theatre.year));
                                double minimum=0.;
                                const double reach=d.ArmReach(*a,.5*(r0.agl_m+r1.agl_m),&minimum,weapon);
                                if (d.warning_library && (eq.Detailed() || !signal.empty() || !fl.arm_load.empty()) &&
                                    !d.warning_library->Compatible(a->RwrEm(d.theatre.year),weapon,signal)) continue;
                                if (separation<minimum || separation>reach || !fl.SpendArm(slot,false,index)) continue;
                                ++shots;++out.arms_fired;
                                const Vec3 launch{r1.pos.x, r1.pos.y, r1.agl_m};
                                if (legacy_) FireArms(fl,*a,def,st,1,out,run.suppressed[oj],emitter,false,RepairGrade::Moderate,weapon);
                                else {
                                    const double impact=r1.t_h+FlightHours(launch,origin,600.);
                                    run.impacts.push_back({impact,oi,1,origin,static_cast<int>(oj),emitter});
                                    run.impacts.back().arm_id=weapon;
                                    if (c.review) c.review->Weapons(p,oi,st,r1.t_h,1,true,launch,weapon,emitter);
                                }
                                break;
                            }
                        }
                        arms_left=fl.AvailableArms();
                    }
                }
                if (eq.Detailed() && orders.empty()) continue;
                // The preceding ARM may have taken out the last loaded fire channel on this very pass.
                const int available = st.equipment.Available(st.missiles);
                if (!available || st.function <= 0.05) continue;
                if (a->drone && fl.role == FlightRole::Decoy) {
                    // A decoy draws fire: the defence wastes rounds and shows itself, and the SEAD behind the
                    // decoys knows where to aim (the Bekaa, 1982).
                    if (!run.engaged[oj]) {
                        run.engaged[oj] = true;
                        const int before_shots = st.missiles;
                        Spend(st, 1 + R().Index(2), out,orders);
                        if (c.review && (st.missiles<before_shots || !eq.salvo.empty()))
                            c.review->Weapons(p,oi,st,when_h,st.missiles<0?static_cast<int>(eq.salvo.size()):before_shots-st.missiles,
                                              false,p0+(p1-p0)*along,def.defence.system,emcon?FireUnit::none:rx);
                        if (radar && run.supp_base > 0.0) run.suppressed[oj] = std::max(run.suppressed[oj], tune.Get("attrition.decoy_exposure"));
                        out.fired.push_back(def.id);
                        if (R().Chance(0.6)) ++fl.lost;  // drones are meant to be lost; not counted as losses
                    }
                    continue;
                }
                double env = 1.0;
                if (!radar && p.part == DayPart::Night) env *= tune.Get("attrition.night");
                if (!radar && c.weather == Weather::Poor) env *= tune.Get("attrition.poor_weather");
                if (emcon) env *= tune.Get("attrition.emcon_lethality");
                double supp = radar && !emcon ? std::max(run.supp_base, run.suppressed[oj]) : 0.0;
                if (radar && !emcon && run.routed) supp = std::max(supp, run.corridor_supp[oj]);
                const auto condition=eq.CrewCondition(st.function);
                env*=condition;
                if (!p.own_corridor.empty() && p.own_corridor_found) env *= OwnCorridorHold(p, st.pos, when_h);
                const auto interference = radar && (!emcon || d.legacy_package_jamming)
                    ? PassInterference(d, p, oi, *a, origin, when_h) : RadarInterference{};
                const double k = PassKillChance(def.defence.lethality, chord, def.defence.radius_m, fl.profile, a->helicopter,
                                                def.defence.low_cover, def.defence.medium_cover, radar, supp,
                                                interference.loss * tune.Get("attrition.jamming"), env,
                                                Clamp01(a->evasion + 0.3 * (run.airmanship - 0.5)), tune, masked);
                if (k <= 0.0) continue;
                if (c.review && interference.loss > 0.0 && tune.Get("attrition.jamming") > 0.0)
                    c.review->SensorJam(p,st,source,origin,when_h,interference);
                run.engaged[oj] = true;
                int shots = 0;
                int targets = EngagedAircraft(def.defence.channels, condition, alive);
                if (!orders.empty()) targets=std::min(targets,static_cast<int>(orders.size()));
                if (available>0) targets=std::min(targets,available);
                if (orders.empty()) targets=std::min(targets,2);
                const bool shared=rx!=FireUnit::none && eq.parts[rx].role=="guidance";
                if (shared) targets=std::min(targets,1);
                for (int n = 0; n < targets; ++n) {
                    const auto& shooter=orders.empty()?def.id:eq.parts[orders[static_cast<std::size_t>(n)]].id;
                    ++shots;
                    if (a->missile) {
                        // A cruise missile shot down: the defence's, never a crew lost.
                        if (R().Chance(k)) {
                            ++fl.lost;
                            out.missiles_downed.push_back(def.id);
                        }
                        continue;
                    }
                    if (R().Chance(k)) {
                        LossRecord lr;
                        lr.flight = static_cast<int>(oi);
                        lr.by=def.id;
                        lr.mount=shooter;
                        lr.where = p0 + (p1 - p0) * along;
                        lr.officer = fl.officer >= 0 && fl.lost == 0;
                        lr.captured = R().Chance(0.5);
                        lr.slot = out.LoseAircraft(fl, lr.flight);
                        lr.when_h = when_h;
                        lr.where = fl.FlownAt(when_h, lr.slot);
                        out.losses.push_back(lr);
                        ++fl.lost;
                        Event(AirEvent::Kind::Loss, when_h, oi, def.id, lr.where, fl.count - fl.lost);
                    } else if (R().Chance(0.5 * k)) {
                        const int slot = out.DamageAircraft(fl, static_cast<int>(oi));
                        if (slot && c.review) c.review->Wounded(p, oi, slot, when_h, fl.FlownAt(when_h, slot), shooter);
                    }
                }
                alive = fl.count - fl.lost;
                if (shots > 0) {
                    const int before_shots = st.missiles;
                    // Additional mounts support the same engagement, with no extra kill roll.
                    if (shared && orders.size()>1 && !a->missile && chord>def.defence.radius_m)
                        shots=st.missiles<0?static_cast<int>(orders.size()):2;
                    Spend(st,shots,out,orders);
                    if (c.review && (st.missiles<before_shots || !eq.salvo.empty()))
                            c.review->Weapons(p,oi,st,when_h,st.missiles<0?static_cast<int>(eq.salvo.size()):before_shots-st.missiles,
                                              false,p0+(p1-p0)*along,def.defence.system,emcon?FireUnit::none:rx);
                    out.fired.push_back(def.id);
                    if (!a->missile) Event(AirEvent::Kind::LaunchSeen, when_h, oi, def.id, st.pos, alive);
                }
            }
        }
        // Legacy abstract flights still use their planned crossing. No flight
        // consumes an opportunity from another member of its package.
        const bool reactive=c.patrol && c.data->reactive_flights && c.data->field_perception && c.data->sector_reports;
        if (!(reactive && c.data->recurrent_air) && front != nullptr && main && alive>0 &&
            (reactive ? !c.patrol(r1.pos,p.id).aircraft.empty() : static_cast<int>(si)==fighter_leg)) {
            AirBattle(p, r1.t_h, r1.pos);
            alive = fl.count - fl.lost;
        }
        // The leader's nerve: on the losses so far in time.
        if (main && before_release && static_cast<double>(out.Lost()) / run.package_size >= run.nerve && !run.abort_now) {
            run.abort_now = true;
            out.aborted = true;
            out.notes.push_back("the package turned back after losing " + std::to_string(out.Lost()) + " of " + std::to_string(run.package_size));
            Event(AirEvent::Kind::TurnedBack, r1.t_h, oi, p.target_object, r1.pos, alive);
        }
        // Weapons at the release point.
        const bool jettisoned = oi < run.fight_jettisoned.size() && run.fight_jettisoned[oi];
        if (!fl.breakOff && static_cast<int>(si + 1) == fl.release_index && alive > 0 && !fl.aborted && !fl.released && !jettisoned) {
            if (main || fl.role == FlightRole::Missile || (fl.role==FlightRole::Hunter && fl.weapons>0)) {
                // A flown strike reaches the planned time, then each survivor
                // finishes its own approach. No member borrows the lead's position.
                if (!fl.flown.empty() && fl.weapons>0 && p.kind!=MissionKind::ArmedRecce &&
                    fl.role!=FlightRole::Missile && si+2<fl.route.size()) {
                    const double end=std::min(r1.t_h+24./3600.,fl.route.back().t_h);
                    for (int slot=1;slot<=fl.count;++slot) {
                        auto& rack=fl.racks[slot];
                        if (!fl.OnTask(slot) || !rack.payload || !fl.flown.count(slot)) continue;
                        // A formation offset is not the pilot's aim point.
                        rack.releasePoint={r1.pos.x,r1.pos.y,r1.agl_m};
                        rack.approaching=true;
                        auto individual=R().Fork((std::uint64_t(p.id)<<32) ^ (oi<<16) ^ std::size_t(slot));
                        rack.draw=individual.Next();
                        const double wait=individual.Uniform(.2,1.95);
                        run.passes.push_back({std::min(end,r1.t_h+wait/3600.),end,oi,slot});
                    }
                } else {
                    int present=alive;
                    std::vector<int> releasing;
                    Vec3 release{r1.pos.x,r1.pos.y,r1.agl_m};
                    if (!fl.flown.empty()) {
                        present=0;
                        for (int slot=1;slot<=fl.count;++slot) {
                            if (fl.members.empty()?slot<=fl.lost:fl.members[static_cast<std::size_t>(slot-1)]==2) continue;
                            const auto at=fl.FlownAt(r1.t_h,slot);
                            const auto aim=fl.MemberPoint(si+1,slot);
                            if (fl.withdrawn.count(slot)) continue;
                            if (!fl.flown.count(slot) || Dist2d(at,aim)>1500. || std::abs(at.z-aim.z)>500.) {
                                if (c.review) c.review->AirDecision(r1.t_h,"raid/"+std::to_string(p.id)+"/"+
                                    std::to_string(oi+1)+"/member/"+std::to_string(slot),at,"Pass cancelled","Missed assigned release position");
                                continue;
                            }
                            if (fl.weapons>0 && fl.racks[slot].payload<=0) continue;
                            releasing.push_back(slot);
                            if (!present) release=at;
                            ++present;
                        }
                    }
                    if (fl.flown.empty() && fl.weapons>0) {
                        for (int slot=1;slot<=fl.count;++slot)
                            if (fl.OnTask(slot) && fl.racks[slot].payload>0) releasing.push_back(slot);
                        present=static_cast<int>(releasing.size());
                    }
                    if (present && (p.kind!=MissionKind::ArmedRecce || a->missile || FindColumn(p,fl,oi,*a,out,r1.t_h))) {
                        for (const int slot:releasing) if (fl.weapons>0) {
                            if (c.defend_pass && Repelled(p,oi,slot,r1.t_h,
                                fl.flown.empty()?fl.MemberPoint(si+1,slot):fl.FlownAt(r1.t_h,slot),a->helicopter,false)) continue;
                            fl.racks[slot].payload=0;
                            if (c.review) c.review->AirDecision(r1.t_h,"raid/"+std::to_string(p.id)+"/"+
                                std::to_string(oi+1)+"/member/"+std::to_string(slot),fl.FlownAt(r1.t_h,slot),
                                "Ground weapons remaining",fl.GroundManifest(slot,fl.ArmFit(*a,d.theatre.year)));
                            const auto origin=fl.flown.empty()?fl.MemberPoint(si+1,slot):fl.FlownAt(r1.t_h,slot);
                            Deliver(p,fl,oi,*a,1,run.airmanship,out,r1.t_h,origin,slot);
                        }
                        if (!fl.weapons && a->missile) {
                            for (int slot=1;slot<=present;++slot)
                                Deliver(p,fl,oi,*a,1,run.airmanship,out,r1.t_h,release,
                                    releasing.empty()?slot:releasing.at(static_cast<std::size_t>(slot-1)));
                        } else if (!fl.weapons) Deliver(p, fl, oi, *a, present, run.airmanship, out, r1.t_h, release);
                    }
                }
                alive = fl.count - fl.lost;
            }
            if (fl.role == FlightRole::Recce) {
                const bool hold = tune.Get("intel.recce_home") >= 1.0 && oi < run.photos.size();
                Photograph(p, oi, *a, fl.image_link ? out.image_reports : hold ? run.photos[oi] : out.recce_seen, r1.t_h);
            }
            fl.released = true;
        }
        if (alive > 0 && !fl.aborted) FindOpportunity(p, fl, oi, *a, r0, r1, out);
        run.next_leg[oi] = si + 1;
        if (alive <= 0 || run.FlightDone(p, oi)) Finish(p, oi);
    }

    // Targets of opportunity at the abstract level (roadmap B6, docs/air_battle/06_OPPORTUNITY.md section 8's A0): a flight
    // that is not on an armed reconnaissance (FindColumn) may find a column on the move its leg passes within
    // logistics.search_m, at the column find chance times opportunity.a0_find_scale times its type's ease; its leader then
    // runs the chain (opportunity.hpp) on it: identified, his faction's rules, his stores (a built-in gun, or rockets no
    // longer owed to his target), worth and his tendency. An attack takes opportunity.a0_column_hit of the column's
    // working share per aircraft and loses one to its guns at opportunity.a0_column_guns; a report goes to the posts
    // (its faction's report_in_flight) or waits for the debrief. One find a leg. Every draw keyed (em::Stream::Opportunity:
    // the campaign's seed, the package, the flight, the column): the resolver's own stream falls as without it.
    void FindOpportunity(Package& p, Flight& fl, std::size_t oi, const AircraftType& a, const RoutePoint& r0, const RoutePoint& r1,
                         PackageOutcome& out) {
        const ResolveContext& c = *c_;
        const AirWarData& d = *c.data;
        const TuningTable& tune = d.tuning;
        if (c.opportunity_seed == 0 || tune.Get("opportunity.mode") < 1.0) return;
        if (p.kind == MissionKind::ArmedRecce || a.missile || a.drone || a.opportunity_ease <= 0.0) return;
        if (fl.role == FlightRole::Missile || fl.role == FlightRole::Decoy || fl.role == FlightRole::Jammer || fl.role == FlightRole::Awacs ||
            fl.role == FlightRole::Tanker || fl.role == FlightRole::Elint)
            return;
        int alive = fl.count - fl.lost;
        if (d.pilot_mode==2) for (int slot:fl.withdrawn)
            if (fl.members.empty()?slot>fl.lost:fl.members[static_cast<std::size_t>(slot-1)]!=2) --alive;
        if (alive <= 0) return;
        // A leg through a played raid's circle at its time was the session's (opportunity_session.hpp).
        if (c.played_radius_m > 0.0 && SegmentDistance2d(c.played_centre, r0.pos, r1.pos) < c.played_radius_m && r1.t_h >= c.played_from_h &&
            r0.t_h <= c.played_to_h)
            return;
        // His stores: a gun built in, or rockets no longer owed to his target.
        const bool due = !fl.released && fl.release_index >= 0;
        const WeaponDef* gun = nullptr;
        for (const auto& ld : a.loads) {
            const WeaponDef* w = d.Weapon(ld.first);
            if (w != nullptr && w->kind == "gun" && w->pass.present) gun = w;
        }
        const WeaponDef* planned = fl.weapon.empty() ? nullptr : d.Weapon(fl.weapon);
        // Reserve the primary pass and count only members that still carry a load.
        const auto available = [&](int slot) {
            if (!fl.OnTask(slot)) return false;
            // The timed pass is still pending after the scheduled leg ends.
            // A local opportunity must not take its committed stores.
            if (p.support_run && fl.racks[slot].approaching) return false;
            const auto rounds = fl.racks[slot].payload;
            return rounds > 0 && (fl.released || (!d.legacy_reports && SparePass(p.kind, rounds, due)));
        };
        int loaded=0;
        if (planned && planned->kind=="rockets" && planned->pass.present)
            for (int slot=1;slot<=fl.count;++slot) if (available(slot)) ++loaded;
        const bool rockets=loaded>0;
        const double reach = tune.Get("logistics.search_m");
        const double find = GroundSearchChance(d, a, fl.role, p.part, c.weather) * tune.Get("opportunity.a0_find_scale") * a.opportunity_ease;
        const FrontDef* front = d.theatre.FrontFor(d.faction.front);
        const std::uint64_t pkey = static_cast<std::uint64_t>(p.id) * 64u + oi;
        for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
            const TheatreObject& o = d.theatre.objects[i];
            ObjectState& st = (*c.truth)[i];
            if (!IsColumn(o.kind) || st.function <= 0.05 || (st.leg != 1 && st.leg != 3) || o.id == p.target_object) continue;
            if (SegmentDistance2d(st.pos, r0.pos, r1.pos) > reach) continue;
            if (OppDraw(c.opportunity_seed, pkey, i + 1u, 50, 0) >= find) continue;
            OppSituation s;
            s.mission = p.kind;
            s.role = fl.role;
            s.helicopter = a.helicopter;
            s.ease = a.opportunity_ease;
            s.bingo_share = a.bingo_share;
            s.target = OppTarget::Column;
            s.confidence = 0.8;
            s.watched_s = 60.0;
            s.range_m = 1e5;  // the abstract level: room for a pass
            s.moving = true;
            // Behind our side's line of contact (its base line to the bit while nothing has moved it, F2.1).
            s.depth_km = c.front_line != nullptr && !c.front_line->Empty() ? c.front_line->AbsDistance(st.pos) / 1000.0
                                                 : (front != nullptr ? DistanceToLine(front->line, st.pos) / 1000.0 : 0.0);
            const C2FreeHuntDef& fh = d.faction.c2.free_hunt;
            s.free_hunt_zone = fh.from_phase >= 0 && c.phase >= fh.from_phase && s.depth_km <= fh.depth_km;
            s.night = p.part == DayPart::Night;
            s.primary_due = due;
            s.has_gun = gun != nullptr;
            s.has_rockets = rockets;
            s.fuel_share = oi < run_->fuel.size() ? run_->fuel[oi].Share() : 0.7;
            s.slot_slack_s = due ? tune.Get("opportunity.slot_slack_s") : 1e9;
            s.speed_mps = a.cruise_mps;
            s.release_m = gun != nullptr ? gun->pass.open_fire_m : (rockets ? planned->pass.open_fire_m : 0.0);
            s.exposure = tune.Get(gun != nullptr ? "delivery.exposure_strafe" : "delivery.exposure_gentle_dive");
            const OppLeader ld = LeaderOf(p, fl);
            const OppDecision dec = RunChain(d.faction.opportunity, s, ld, tune, c.opportunity_seed, pkey, i + 1u);
            PackageOutcome::OpportunityRecord rec;
            rec.flight = static_cast<int>(oi);
            rec.t_h = 0.5 * (r0.t_h + r1.t_h);
            rec.believed = OppTargetName(s.target);
            rec.east_m = st.pos.x;
            rec.north_m = st.pos.y;
            rec.act = OppActName(dec.act);
            rec.stopped = OppStepName(dec.stopped);
            rec.why = dec.why;
            rec.object = o.id;
            rec.truth = o.id;
            rec.misidentified = dec.misidentified;
            if (dec.act == OppAct::Attack || dec.act == OppAct::GunRun) {
                const auto* fired=dec.act==OppAct::Attack && rockets?planned:gun;
                std::vector<int> shooters;
                for (int slot=1;slot<=fl.count;++slot)
                    if (fl.OnTask(slot) && (fired!=planned || !rockets || available(slot))) shooters.push_back(slot);
                if (dec.act==OppAct::Attack && rockets) {
                    alive=loaded;
                    for (int slot=1;slot<=fl.count;++slot) if (available(slot)) {
                        if (fl.released) fl.racks[slot].payload=0;
                        else --fl.racks[slot].payload;
                        if (c.review) c.review->AirDecision(rec.t_h,"raid/"+std::to_string(p.id)+"/"+
                            std::to_string(oi+1)+"/member/"+std::to_string(slot),fl.FlownAt(rec.t_h,slot),
                            "Ground weapons remaining",fl.GroundManifest(slot,fl.ArmFit(a,d.theatre.year)));
                    }
                }
                const double before = st.function;
                int lost = 0;
                // Continuous campaigns resolve actual fire against the aircraft.
                for (int n = 0; !c.continuous_surface && n < alive; ++n) {
                    if (OppDraw(c.opportunity_seed, pkey, i + 1u, 51, static_cast<std::uint64_t>(n)) < tune.Get("opportunity.a0_column_guns")) ++lost;
                }
                // A pass is a single burst or salvo per participating aircraft.
                // The old tuning is the loss from a successful pass, never an automatic hit.
                int effective=0;
                if (fired) {
                    const auto cls=d.TargetOf(o).target_class;
                    const SurfacePattern pattern{*fired,tune,r1.pos-r0.pos,true,false,s.night&&!a.night};
                    for (int slot:shooters) {
                        const auto draw=[&](int cue){return OppDraw(c.opportunity_seed,pkey,i+1u,cue,static_cast<std::uint64_t>(slot));};
                        const bool armed=draw(56)<fired->reliability;
                        const bool damaged=armed && draw(57)<pattern.ChanceAt(cls,0.,true)*st.LossShare();
                        effective+=damaged;
                        if (c.review) c.review->SiteImpact(p,oi,slot,rec.t_h,st.pos,1,o.id,{},armed,fired->id,damaged);
                    }
                }
                st.function = std::max(0.0, st.function - tune.Get("opportunity.a0_column_hit") * effective);
                if (st.function <= 0.05) st.function = 0.0;
                st.equipment.SyncSections(st.function);
                if (st.function <= 0.0) st.wrecked_h = rec.t_h;
                if (c.rear) c.rear->Damage(d, *c.truth, static_cast<int>(i), rec.t_h);
                out.AddDamage(o.id, before - st.function);
                if (c.review && st.function < before)
                    c.review->Strike(p, oi, st, rec.t_h, fired?fired->id:fl.weapon, before);
                if (st.function <= 0.05 && before > 0.05) {
                    st.function = 0.0;
                    out.destroyed.push_back(o.id);
                }
                for (int n = 0; n < lost; ++n) {
                    LossRecord lr;
                    lr.flight = static_cast<int>(oi);
                    lr.by = o.id;
                    lr.abstract_guns = true;
                    lr.where = st.pos;
                    lr.officer = fl.officer >= 0 && fl.lost == 0;
                    lr.captured = OppDraw(c.opportunity_seed, pkey, i + 1u, 52, static_cast<std::uint64_t>(n)) < 0.5;
                    lr.slot = out.LoseAircraft(fl, lr.flight);
                    lr.when_h = rec.t_h;
                    lr.where = fl.FlownAt(rec.t_h, lr.slot);
                    out.losses.push_back(lr);
                    ++fl.lost;
                }
                rec.passes = 1;
                rec.kills = before - st.function > 0.0 ? 1 : 0;
                rec.claimed = Claim(rec.kills, s.night, OppDraw(c.opportunity_seed, pkey, i + 1u, 53, 0), OppDraw(c.opportunity_seed, pkey, i + 1u, 54, 0), tune);
                out.notes.push_back(fl.callsign + " found " + o.name + " on its way and attacked it");
            } else if (dec.act == OppAct::Report || dec.act == OppAct::ReccePass) {
                rec.reported_in_flight = ColumnNet(d, p.kind);
                if (rec.reported_in_flight) Event(d.legacy_reports ? AirEvent::Kind::ColumnFound : AirEvent::Kind::ColumnHelp, rec.t_h, oi, o.id, st.pos, fl.count - fl.lost);
            }
            out.opportunities.push_back(rec);
            return;  // one find a leg
        }
    }

    // The leader of a flight as the chain reads him: its own officer, else the package's leader, else its planner.
    OppLeader LeaderOf(const Package& p, const Flight& fl) const {
        OppLeader ld;
        const int oi = fl.officer >= 0 ? fl.officer : (p.leader >= 0 ? p.leader : p.planner);
        if (c_->staff != nullptr && oi >= 0 && static_cast<std::size_t>(oi) < c_->staff->officers.size()) {
            const Officer& o = c_->staff->officers[static_cast<std::size_t>(oi)];
            ld.traits = o.def.traits;
            ld.press_on = o.HasQuirk("press_on");
            ld.by_the_book = o.HasQuirk("by_the_book");
            ld.loss_shy = o.HasQuirk("loss_shy");
            ld.chases_kills = o.HasQuirk("chases_kills");
            ld.stress = o.stress;
            ld.skill = o.def.skills.airmanship;
        }
        return ld;
    }


    static double TargetTime(const Flight& fl) {
        for (const RoutePoint& r : fl.route) {
            if (r.tag == "target" || r.tag == "orbit") return r.t_h;
        }
        return fl.route.empty() ? 0.0 : fl.route.front().t_h;
    }

    // Armed reconnaissance (logistics.hpp): the flight searches its stretch of road or railway and attacks the first
    // column it sees on the move there, nearest first; a column loading or unloading is inside its depot or with its
    // troops. Nothing found, it brings its weapons home.
    bool FindColumn(Package& p, Flight& fl, std::size_t fi, const AircraftType& a, PackageOutcome& out, double t_h) {
        const AirWarData& d = *c_->data;
        const double reach = d.tuning.Get("logistics.search_m");
        const double find = GroundSearchChance(d, a, fl.role, p.part, c_->weather);
        std::vector<std::pair<double, std::size_t>> on_road;
        for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
            const ObjectState& st = (*c_->truth)[i];
            if (!IsColumn(d.theatre.objects[i].kind) || st.function <= 0.0 || (st.leg != 1 && st.leg != 3)) continue;
            const double dist = Dist2d(st.pos, fl.aim_pos);
            if (dist <= reach) on_road.push_back({dist, i});
        }
        std::sort(on_road.begin(), on_road.end());
        for (const auto& c : on_road) {
            if (!R().Chance(find)) continue;
            const TheatreObject& o = d.theatre.objects[c.second];
            fl.aim_pos = (*c_->truth)[c.second].pos;
            p.target_object = o.id;
            p.found = o.id;
            out.recce_seen.push_back(o.id);
            out.notes.push_back(fl.callsign + " found " + o.name + (o.kind == ObjectKind::Train ? " on the railway" : " on the road"));
            Event(AirEvent::Kind::ColumnFound, t_h, fi, o.id, fl.aim_pos, fl.count - fl.lost);
            return true;
        }
        out.hit_nothing = true;
        out.notes.push_back(fl.callsign + " found nothing on its stretch and brought its weapons home");
        return false;
    }

    void Spend(ObjectState& st,int n,PackageOutcome& out,const std::vector<std::size_t>& orders) {
        const auto before=st.missiles;
        st.equipment.BatteryVolley(n,st.missiles,orders);
        out.missiles_spent+=before-st.missiles;
    }

    void FireArms(Flight& fl, const AircraftType& a, const TheatreObject& def, ObjectState& st, int shots,
                  PackageOutcome& out, double& suppression,std::size_t receiver,bool confirmed=false,RepairGrade grade=RepairGrade::Moderate,const std::string& fit={}) {
        const TuningTable& tune = c_->data->tuning;

        const bool memory=c_->data->warning_library && c_->data->warning_library->arms.count(fit)?
            c_->data->warning_library->arms.at(fit).memory:a.arm_memory;
        // The defenders' discipline: the player's battery by his posture, others by an average crew.
        const double discipline = def.player ? c_->posture->emcon_discipline : 0.5;
        for (int s = 0; s < shots; ++s) {
            const bool switched_off = !confirmed && R().Chance(discipline);
            const double pk = switched_off ? tune.Get(memory ? "attrition.arm_kill_memory_off" : "attrition.arm_kill_no_memory_off")
                                           : tune.Get("attrition.arm_kill");
            if (confirmed || R().Chance(pk)) {
                // One of its fire-control radars is gone; with the last, the battery is out of the fight.
                const double before = st.function;
                auto& eq=st.equipment;
                if (receiver!=FireUnit::none) {
                    if (!eq.Hit(receiver,grade)) return;
                    st.function*=static_cast<double>(eq.Working())/(eq.Working()+1.);
                } else st.function=std::max(0.,st.function-1./std::max(1,def.defence.radars));
                if (st.function <= 0.05 || !st.equipment.InService()) st.function = 0.0;
                out.AddDamage(def.id, before - st.function);
                out.radars_killed.push_back(def.id);
                if (st.function <= 0.0) {
                    out.destroyed.push_back(def.id);
                    out.notes.push_back(fl.callsign + "'s ARM destroyed the radar of " + def.name);
                    suppression = 1.0;
                    return;
                }
                out.notes.push_back(fl.callsign + "'s ARM destroyed one of the radars of " + def.name);
                suppression = std::max(suppression, 0.7);
                continue;
            }
            if (switched_off) {
                suppression = std::max(suppression, 0.7);
                out.radars_suppressed.push_back(def.id);
            }
        }
    }

    bool Repelled(Package& p,std::size_t fi,int slot,double h,const Vec3& at,bool rotary,bool betweenLegs) {
        if (!c_->defend_pass || (p.kind!=MissionKind::Cas && p.kind!=MissionKind::HeloRaid)) return false;
        auto& fl=p.flights[fi];
        const auto target="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1)+"/member/"+std::to_string(slot);
        const auto shot=c_->defend_pass(at,h,rotary,Fnv1a(target));
        using Effect=groundwar::VehicleFire::Effect;
        if (shot.effect==Effect::None) return false;
        if (c_->review) c_->review->GroundBurst(h,shot,target,at);
        if (shot.effect==Effect::Harass) return false;
        if (shot.effect==Effect::Down) {
            auto& out=run_->out;
            LossRecord loss;
            loss.mount=shot.shooter;loss.flight=static_cast<int>(fi);loss.where=at;loss.when_h=h;
            loss.officer=fl.officer>=0 && slot==1;
            loss.captured=Rng(c_->fit_seed).Fork(Fnv1a(target+"/capture")).Chance(.5);
            loss.slot=out.LoseAircraft(fl,loss.flight,false,slot);
            ++fl.lost;out.losses.push_back(loss);
            Event(AirEvent::Kind::Loss,h,fi,loss.by,at,fl.count-fl.lost);
            if (betweenLegs && c_->review) c_->review->AirCasualty(p,loss);
        } else fl.withdrawn.insert(slot);
        if (c_->review) c_->review->AirDecision(h,target,at,"Pass cancelled",
            shot.effect==Effect::Down?"Lost to vehicle fire":"Vehicle fire · stores retained");
        return true;
    }

    void CheckPass(Package& p,PackageRun::Pass pass) {
        auto& fl=p.flights[pass.flight];
        auto& rack=fl.racks[pass.slot];
        rack.approaching=false;
        if (!rack.payload || !fl.OnTask(pass.slot)) return;
        const auto at=fl.FlownAt(pass.time,pass.slot);
        const auto key="raid/"+std::to_string(p.id)+"/"+std::to_string(pass.flight+1)+"/member/"+std::to_string(pass.slot);
        const auto* a=c_->data->faction.Aircraft(fl.aircraft);
        const bool risk=pass.time<rack.dangerUntil;
        const bool cancelled=fl.breakOff || run_->fight_jettisoned[pass.flight] || run_->FlightDone(p,pass.flight) ||
            (rack.second && !rack.canRetry);
        rack.approaching=!cancelled;
        const double distance=Dist2d(at,rack.releasePoint);
        const double height=std::abs(at.z-rack.releasePoint.z);
        const auto* store=c_->data->Weapon(fl.weapon);
        const bool bomb=store && (store->kind=="bomb" || store->kind=="retarded_bomb" ||
            store->kind=="cluster" || store->kind=="runway" || store->kind=="guided_bomb");
        // Wait while still converging. Accept a poorer height only near
        // the crossing or at the end of the available time.
        const bool alternate=bomb && !risk && (distance<=650. || pass.time>=pass.end);
        // A late inbound member can still finish the first approach after
        // rejoining. It must actually be closing, with fuel and recovery
        // time left. A fresh threat or diversion ends this extra window.
        const bool clear=!rack.late || (rack.spareFuel && !risk && !rack.busy);
        const bool raised=!p.support_run || !a->helicopter || height<=std::max(3.,.25*rack.releasePoint.z);
        if (clear && raised && rack.CanDrop(at,alternate || (!bomb && height<=500.))) {
            rack.approaching=false;
            if (Repelled(p,pass.flight,pass.slot,pass.time,at,a->helicopter,true)) return;
            rack.aimError=.25*distance/1500.+.25*height/500.;
            // Target defences can still stop this member before the release.
            // This check runs between legs, outside the normal Leg review callback.
            const auto losses=run_->out.losses.size();
            Deliver(p,fl,pass.flight,*a,1,run_->airmanship,run_->out,pass.time,at,pass.slot);
            if (run_->out.losses.size()>losses) {
                if (c_->review) {
                    c_->review->AirDecision(pass.time,key,at,"Pass cancelled","Lost before release");
                    c_->review->AirCasualty(p,run_->out.losses.back());
                }
                return;
            }
            if (c_->review) c_->review->AirDecision(pass.time,key,at,"Release decision",
                std::string(rack.second?"Second pass":rack.late?"Late first pass":"First pass")+(height>150.?" · alternate altitude · reduced accuracy":" · on profile")+
                " · "+std::to_string(int(at.z))+" m AGL · planned "+std::to_string(int(rack.releasePoint.z))+" m");
            rack.payload=0;
            if (c_->review) c_->review->AirDecision(pass.time,key,at,"Ground weapons remaining",
                fl.GroundManifest(pass.slot,fl.ArmFit(*a,c_->data->theatre.year)));
        } else if (!cancelled && pass.time<pass.end && (!rack.late || (rack.spareFuel && !rack.busy))) {
            if (rack.extending && (Dist2d(at,rack.outbound)<900. || (pass.end-pass.time)*3600.<65.))
                rack.extending=false;
            pass.time=std::min(pass.end,pass.time+2./3600.);
            run_->passes.push_back(pass);
        } else if (!cancelled && p.support_run && p.kind==MissionKind::Cas && !rack.late && !rack.second &&
                   !rack.busy && rack.spareFuel && distance>1500. &&
                   Dist2d(fl.FlownAt(pass.time-6./3600.,pass.slot),rack.releasePoint)>distance+150. &&
                   (fl.route.back().t_h-pass.time)*3600.>180.) {
            rack.late=true;
            if (c_->review) c_->review->AirDecision(pass.time,key,at,"Reassess","Late inbound · finish first approach");
            pass.end=pass.time+90./3600.;
            pass.time+=2./3600.;
            run_->passes.push_back(pass);
        } else if (!cancelled && bomb && !rack.second && !rack.late && rack.canRetry && distance<9000. &&
                   (fl.route.back().t_h-pass.time)*3600.>150.) {
            rack.second=rack.extending=true;
            auto away=at-rack.releasePoint;
            away.z=0.;
            rack.outbound=at+(away.Length()>1.?away.Normalized():Vec3{1.,0.,0.})*4500.;
            rack.outbound.z=rack.releasePoint.z;
            pass.end=pass.time+90./3600.;
            if (c_->review) c_->review->AirDecision(pass.time,key,at,"Reassess","Reposition · one more pass");
            pass.time+=2./3600.;
            run_->passes.push_back(pass);
        } else {
            rack.approaching=false;
            if (c_->review) c_->review->AirDecision(pass.time,key,at,"Pass cancelled",risk?"Threat · stores retained":cancelled?"Task ended before release":
                "No release · position error "+std::to_string(int(distance))+" m · altitude error "+std::to_string(int(height))+" m");
        }
    }

    void Deliver(Package& p, Flight& fl, std::size_t flight_index, const AircraftType& a, int alive, double airmanship, PackageOutcome& out,
                 double t_h, const Vec3& release, int member=0, bool impact = false, SiteAim assigned = {}) {
        if (!impact) assigned=AssignSiteAim(*c_->data,*c_->truth,fl,p.target_object,member);
        Vec3 resultAt=assigned.point;
        const auto record=[&](const char* result,const std::string& object) {
            if (member && c_->review) c_->review->DeliveryEvent(p,flight_index,member,t_h,
                std::string(result)=="Release"?release:resultAt,result,object);
        };
        const AirWarData& d = *c_->data;
        const TuningTable& tune = d.tuning;

        // What is really near the aim point: the target where they aimed, a dummy, or nothing.
        int hit_obj = -1;
        double best = 1e18;
        const double stale = tune.Get("strike.stale_miss_m");
        for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
            const TheatreObject& o = d.theatre.objects[i];
            if (o.kind == ObjectKind::City || (*c_->truth)[i].march == 2) continue;  // a unit on the road is at no place (F4.2)
            const double dist = Dist2d((*c_->truth)[i].pos, fl.aim_pos);
            const double reach = o.decoy ? tune.Get("strike.decoy_area_m") : stale;
            if (dist < reach && dist < best) {
                best = dist;
                hit_obj = static_cast<int>(i);
            }
        }
        // A crew may recognise the assigned site within the existing
        // search area. Resolve once before release. A stale grid over
        // empty ground, a different object or a blind attack gets no fix.
        if (!impact && !p.interdiction.empty() && hit_obj>=0 && !a.missile &&
            assigned.part.empty() && p.part!=DayPart::Night && c_->weather!=Weather::Poor) {
            const auto& seen=(*c_->truth)[static_cast<std::size_t>(hit_obj)];
            if (seen.id==p.target_object && seen.function>0.) {
                const double visibility=c_->weather==Weather::Clear?.85:.45;
                auto visual=R().Fork(Fnv1a("recognition/"+std::to_string(p.id)+"/"+std::to_string(flight_index)+"/"+std::to_string(member)));
                if (visual.Chance(visibility*seen.SeenShare()*(1.-.5*best/stale))) {
                    // Leave residual observation error and all weapon rolls.
                    assigned.point=seen.pos+Vec3{visual.Normal(0.,35.),visual.Normal(0.,35.),0.};
                    resultAt=assigned.point;
                    if (c_->review) c_->review->AirDecision(t_h,"raid/"+std::to_string(p.id)+"/"+
                        std::to_string(flight_index+1),assigned.point,"Visual confirmation",p.target_label);
                }
            }
        }
        double acc = tune.Get("strike.hit_chance") * p.load_factor;
        // Its weapons (docs/air_war/10_WEAPONS.md): how accurately they fall, as delivered now. A guided weapon that
        // can't be guided after all (cloud over the laser spot, darkness for a TV seeker) falls like a bomb from height.
        const auto& weapon=a.missile?a.id:fl.weapon;
        const WeaponDef* wd = d.Weapon(weapon);
        const bool burst=wd && (wd->kind=="gun" || wd->kind=="rockets") && fl.weapons>0;
        const bool guided = wd && (wd->kind == "missile" || wd->kind == "atgm") && fl.weapons > 0;
        // Bombs released alongside an ATGM must not get a zero-time hit by construction.
        const bool falling = wd && fl.weapons > 0 && (wd->kind == "bomb" || wd->kind == "guided_bomb" ||
            wd->kind == "retarded_bomb" || wd->kind == "cluster" || wd->kind == "runway");
        const bool salvo=p.support_run && wd && wd->kind=="rockets" && member>0 &&
            static_cast<std::size_t>(member)<fl.racks.size() && !legacy_;
        if (!impact) {
            if (hit_obj >= 0) {
                const auto j = static_cast<std::size_t>(hit_obj);
                AttackRun(p, fl, flight_index, a, alive, airmanship, out, t_h, d.theatre.objects[j], (*c_->truth)[j],member);
            }
            if (alive <= 0) return;
            if (salvo) fl.racks[member].salvo=fl.racks[member].payload;
            record("Release",p.target_object);
            if (member && c_->review && !assigned.part.empty())
                c_->review->AirDecision(t_h,"raid/"+std::to_string(p.id)+"/"+std::to_string(flight_index+1)+
                    "/member/"+std::to_string(member),assigned.point,"Assigned aim point",assigned.part);
        }
        if ((guided || falling || burst) && !impact && !legacy_) {
            out.delivered = true;
            const double fall = std::sqrt(2.0 * std::max(1.0, release.z) / 9.81) / 3600.0;
            const double arrival = t_h + (falling ? fall : FlightHours(release, assigned.point,
                wd->kind=="gun"?800.:StoreSpeed(fl.weapon)));
            run_->impacts.push_back({arrival, flight_index, alive, fl.aim_pos});
            run_->impacts.back().member=member;
            run_->impacts.back().assigned=assigned;
            run_->impacts.back().release=release;
            if (salvo && c_->review) c_->review->RocketSalvo(p,flight_index,member,t_h,arrival,release,assigned.point);
            if (guided && c_->review) c_->review->AirGround(p, flight_index, member, t_h, alive * fl.weapons, release, assigned.point);
            return;
        }
        out.delivered = true;
        double cep = 0.0;
        if (wd != nullptr) {
            cep = a.missile?CruiseDispersion(*wd,a.hit_chance>0.?a.hit_chance:acc):
                DeliveryCep(*wd, fl.delivery, a, p.part, c_->weather, airmanship, tune);
            if (member>0 && static_cast<std::size_t>(member)<fl.racks.size())
                cep*=1.+fl.racks[member].aimError;
            const bool night = p.part == DayPart::Night;
            bool lost = false;
            if (wd->guidance == "laser") {
                lost = c_->weather == Weather::Poor || (night && !a.night) ||
                       (c_->weather == Weather::Cloudy && !R().Chance(tune.Get("delivery.cloudy_laser")));
            }
            if (wd->guidance == "tv") lost = night || c_->weather == Weather::Poor;
            if (lost) {
                cep = tune.Get("delivery.cep_level_m") * tune.Get("delivery.poor_weather_factor");
                out.notes.push_back(fl.callsign + "'s " + wd->name + " lost its guidance");
            }
            acc = 1.0 - std::pow(0.5, (wd->footprint_m / cep) * (wd->footprint_m / cep));
        } else if (a.missile) {
            acc = a.hit_chance > 0.0 ? a.hit_chance : tune.Get("strike.hit_chance");  // its own guidance, day or night
        } else {
            if (p.part == DayPart::Night && !a.night) acc *= tune.Get("strike.night_accuracy");
            if (p.part == DayPart::Night) acc *= 0.85;
            if (c_->weather == Weather::Poor) acc *= tune.Get("strike.poor_weather_accuracy");
            if (fl.profile == Profile::Low && !a.helicopter) acc *= 0.9 + 0.1 * tune.Get("strike.toss_accuracy");
        }
        // Collateral: bombs near a town.
        for (const TheatreObject& o : d.theatre.objects) {
            if (o.kind == ObjectKind::City && Dist2d(o.pos, fl.aim_pos) < o.radius_m + tune.Get("strike.collateral_m")) {
                out.collateral += alive * (1.0 - acc) * 0.5;
            }
        }
        // A dispersed formation can be many km from its strategic
        // logistics anchor. Resolve one actual impact, never both.
        const auto* troopTarget=d.theatre.Find(p.target_object);
        if (c_->ground_impact && member>0 && troopTarget && troopTarget->kind==ObjectKind::Troops &&
            (p.kind==MissionKind::Cas || p.kind==MissionKind::HeloRaid)) {
            const auto key="raid/"+std::to_string(p.id)+"/"+std::to_string(flight_index+1)+"/member/"+std::to_string(member);
            bool hit=false;
            const auto vehicle=c_->ground_impact(fl.aim_pos,t_h,std::min(best,stale),key,fl.weapon,acc,hit);
            if (!vehicle.empty()) {
                record(hit?"Hit · combat vehicle":"Miss · combat vehicle",vehicle);
                ++out.vehicle_passes;
                if (hit) ++out.vehicle_hits;
                return;
            }
        }
        if (hit_obj < 0) {
            record("Miss · empty aim point",p.target_object);
            out.hit_nothing = true;
            out.notes.push_back(fl.callsign + " bombed empty ground: nothing at the aim point");
            return;
        }
        const TheatreObject& o = d.theatre.objects[static_cast<std::size_t>(hit_obj)];
        ObjectState& st = (*c_->truth)[static_cast<std::size_t>(hit_obj)];

        if (alive <= 0) return;
        if (o.decoy) {
            record(st.function>0.?"Hit · decoy":"No effect · wreck",o.id);
            if (st.function > 0.0) {
                st.function = 0.0;
                if (c_->review) c_->review->Strike(p, flight_index, st, t_h, weapon, 1.0);
                out.decoys_hit.push_back(o.id);
                out.notes.push_back(fl.callsign + " destroyed a dummy: " + o.name);
            }
            return;
        }
        // An offline site can still contain intact equipment. Stores already
        // released against it finish their flight without a second site kill.
        if (st.function <= 0.05 && !(wd && st.equipment.Detailed() && st.equipment.Working()>0)) {
            record("No effect · wreck",o.id);
            out.notes.push_back(fl.callsign + " found " + o.name + " already wrecked");
            return;
        }
        if (o.id != p.target_object && !p.target_object.empty()) out.notes.push_back(fl.callsign + " hit " + o.name + " instead");
        double removed = 0.0;
        if (wd != nullptr) {
            // Each weapon on one of the aim points still working; each it puts out of action is gone. Under the fire of
            // a defence that works and isn't suppressed, the aim is worse.
            const TargetProfileDef tp = d.TargetOf(o);
            if (!a.missile && o.defence.present && st.function > 0.3 && !p.Has(FlightRole::Sead)) cep *= tune.Get("delivery.under_fire_factor");
            const int aim = std::max(1, tp.aim_points);
            const int units=salvo?fl.racks[member].salvo:fl.weapons;
            const int per_aircraft = a.missile?1:std::max(0, static_cast<int>(std::lround(units * p.load_factor)));
            const SurfacePattern pattern{*wd,tune,assigned.point-release,burst,
                o.defence.present && st.function>.3 && !p.Has(FlightRole::Sead),p.part==DayPart::Night&&!a.night};
            const auto seed=member>0 && static_cast<std::size_t>(member)<fl.racks.size()?fl.racks[member].draw:0;
            Rng personal(seed);
            auto& rolls=seed?personal:R();
            if (st.equipment.Detailed()) {
                const int working=st.equipment.Working();
                const double radius=WeaponFootprint(*wd,tp.target_class,tune);
                const double effect=st.LossShare();
                const auto chance=[&](double odds){ return rolls.Chance(odds); };
                for (int i=0;i<alive*per_aircraft;++i) {
                    const auto at=SiteFall(assigned.point,cep,rolls);
                    const bool armed=chance(WeaponReliability(*wd,fl.delivery));
                    const bool first=st.equipment.Working()==working;
                    std::vector<std::string> losses;
                    if (armed) losses=SiteBurst(st.equipment,st.pos,at,radius,effect,chance,&pattern);
                    if (!i || (first && !losses.empty())) resultAt=at;
                    if (c_->review) c_->review->SiteImpact(p,flight_index,member,t_h,at,i+1,assigned.part,losses,armed,weapon);
                }
                if (st.equipment.Working()<working) {
                    if (st.function<=0.) {
                        record("Hit · site already inactive",o.id);
                        if (c_->review) c_->review->Strike(p,flight_index,st,t_h,weapon,st.function);
                        return;
                    }
                    removed=st.function-st.equipment.AfterLoss(st.function,working);
                }
            } else {
                const int working=static_cast<int>(std::ceil(st.function*aim-1e-9));
                int killed=0;
                for (int i=0;i<alive*per_aircraft;++i) {
                    const auto at=SiteFall(assigned.point,cep,rolls);
                    const bool armed=rolls.Chance(WeaponReliability(*wd,fl.delivery));
                    const auto separation=pattern.Separation(st.pos,at);
                    const bool damaged=armed && killed<working &&
                        rolls.Chance(pattern.ChanceAt(tp.target_class,separation,IsColumn(o.kind))*st.LossShare());
                    if (!i || (damaged && !killed)) resultAt=at;
                    killed+=damaged;
                    if (c_->review) c_->review->SiteImpact(p,flight_index,member,t_h,at,i+1,o.id,{},armed,weapon,damaged);
                }
                removed=static_cast<double>(killed)/aim;
            }
        } else if (st.equipment.Detailed() && !assigned.part.empty()) {
            // Legacy weapons with no footprint retain their direct-hit roll.
            // They cannot select a support vehicle or jump to another site.
            const int working=st.equipment.Working();
            for (int n=0;n<alive;++n) {
                const auto slot=st.equipment.StrikeSlot(std::max(1,member)+n);
                if (slot==FireUnit::none || st.equipment.parts[slot].disabled) continue;
                if (assigned.part.substr(0,assigned.part.find('/'))!=o.id) continue;
                if (R().Chance(acc*st.LossShare())) st.equipment.parts[slot].DisableFor();
            }
            if (st.equipment.Working()<working) removed=st.function-st.equipment.AfterLoss(st.function,working);
        } else {
            for (int n = 0; n < alive; ++n) {
                if (R().Chance(acc*st.LossShare())) removed += a.strike_power * (1.0 - 0.7 * o.hardness);
            }
        }
        if (removed <= 0.0) {
            record("Miss",o.id);
            out.notes.push_back(fl.callsign + " missed " + o.name);
            return;
        }
        const double before = st.function;
#ifdef SIMCORE_FRONT_STUDY
        // Only front_study.cpp compiles the paired no-damage control.
        if (!p.interdiction.empty() && p.target_object==o.id && c_->review && c_->review->Withhold(p,st,t_h)) return;
#endif
        record("Hit",o.id);
        st.function = std::max(0.0, st.function - removed);
        if (st.function <= 0.05) st.function = 0.0;
        st.equipment.SyncSections(st.function);
        if (st.function <= 0.0) st.wrecked_h = t_h;
        out.AddDamage(o.id, before - st.function);
        if (c_->review && st.function < before) c_->review->Strike(p, flight_index, st, t_h, weapon, before);
        if (st.function <= 0.05 && before > 0.05) {
            out.destroyed.push_back(o.id);
            out.notes.push_back(fl.callsign + " wrecked " + o.name);
        } else {
            out.notes.push_back(fl.callsign + " damaged " + o.name + " (" + std::to_string(static_cast<int>((before - st.function) * 100.0 + 0.5)) +
                                "%)");
        }
        if (c_->rear && wd && wd->kind == "runway")
            c_->rear->RunwayHit(d, static_cast<std::size_t>(hit_obj), before - st.function);
        if (c_->rear) c_->rear->Damage(d, *c_->truth, hit_obj, t_h);
        if (IsAirDefence(o.kind) && st.missiles > 0 && st.function < 0.3) {
            st.missiles = 0;
            st.equipment.Reconcile(0);
        }
    }

    void AttackRun(const Package& p, Flight& fl, std::size_t flight_index, const AircraftType& a, int& alive,
                   double airmanship, PackageOutcome& out, double t_h, const TheatreObject& o, const ObjectState& st,int member) {
        const auto& tune = c_->data->tuning;
        // Only abstract runs approximate local guns. A radar, bridge or
        // column must never score an extra kill on the continuous clock.
        if (c_->continuous_surface) return;
        // The guns around the target, on the attack run (not at a missile).
        if (!o.decoy && !o.defence.present && st.function > 0.05 && !a.missile) {
            double env = 1.0;
            if (p.part == DayPart::Night) env *= tune.Get("attrition.night");
            if (c_->weather == Weather::Poor) env *= tune.Get("attrition.poor_weather");
            const double k = TargetGunsChance(o.kind, FlightExposure(fl, a.helicopter, tune), Clamp01(a.evasion + 0.3 * (airmanship - 0.5)),
                                              env * st.function, tune);
            const int attacking = alive;
            for (int n = 0; n < attacking && k > 0.0; ++n) {
                if (!R().Chance(k)) continue;
                LossRecord lr;
                lr.flight = static_cast<int>(flight_index);
                lr.by = o.id;
                lr.abstract_guns = true;
                lr.where = st.pos;
                lr.officer = fl.officer >= 0 && fl.lost == 0;
                lr.captured = R().Chance(0.5);
                lr.slot = out.LoseAircraft(fl, lr.flight,false,member);
                lr.when_h = t_h;
                lr.where = fl.FlownAt(t_h, lr.slot);
                out.losses.push_back(lr);
                ++fl.lost;
                --alive;
            }
            if (alive <= 0) {
                out.notes.push_back(fl.callsign + " was shot down over " + o.name);
                return;
            }
        }
    }

    void Photograph(const Package& p, std::size_t fi, const AircraftType& a, std::vector<std::string>& seen, double h) {
        const auto& fl = p.flights[fi];
        const auto part = p.part;
        const AirWarData& d = *c_->data;
        const auto camera = MissionCamera(d, a, fl.radar_photo);
        const double light = ImageLight(d, a, fl.oblique_photo, fl.radar_photo, part, c_->weather);
        for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
            const TheatreObject& o = d.theatre.objects[i];
            const ObjectState& st = (*c_->truth)[i];
            double score = -1.0;
            if (fl.flown.empty()) {
                score = RoutePhotoScore(camera, fl, st.pos, part == DayPart::Night, c_->weather, d.legacy_recce);
            }
            for (const auto& member:fl.flown) {
                if (!fl.members.empty() && fl.members[static_cast<std::size_t>(member.first-1)]==2) continue;
                const auto& path=member.second;
                for (std::size_t n=1;n<path.size() && path[n].first<=h;++n)
                    score=std::max(score,PhotoScore(camera,fl.oblique_photo,fl.aim_pos,st.pos,
                        path[n-1].second,path[n].second,part==DayPart::Night && !fl.radar_photo,
                        fl.radar_photo ? Weather::Clear : c_->weather));
            }
            if (score < 0.0) continue;
            double pd = a.recce_quality * score;
            if (o.player && c_->posture->nets) pd *= 0.6;
            pd *= light * st.SeenShare();
            if (R().Chance(pd)) {
                seen.push_back(o.id);
                if (c_->review) c_->review->Photo(p, fi, st, h, false);
            }
        }
    }
};

}  // namespace airwar
}  // namespace simcore
