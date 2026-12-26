// simcore/air_war/mission_bridge.hpp — a raid played as a scenario, brought back into the campaign
// (docs/air_war/07_INTEGRATION.md).
//
// The runner (scenario_runner.hpp) flies the raid's aircraft, the crew fights them and the engagement model decides
// the shots. What the runner doesn't do, the bridge does, from the runner's public state each step:
//   * weapon release: a strike, DEAD or helicopter aircraft alive at its release point drops its load; it lands where
//     it was aimed (where the enemy believed the target was, scattered) after its weapon's own flight from the
//     aircraft's height over the ground it lands on, its speed and its path angle (weapon_flight.hpp: a laydown in a few
//     seconds, a level release from 4 km in half a minute; until roadmap FX every load took a fixed
//     `scenario.weapon_fall_s`, 15 s, which is still the time of a load whose weapon is unknown), and hurts what is
//     really there: our vehicle, the battery's other vehicles, a dummy, the defended object (game values in
//     data/gameplay/air_war.json). A load that falls (bombs, dispensers, guided bombs) goes where the aircraft's state
//     throws it, so it is released where that throw reaches the aim (Releases); rockets, missiles and guns, and a weapon
//     not known, within `scenario.release_capture_m` of the release point. Loads still falling when the session ends
//     land in Finish();
//   * anti-radiation missiles: with the EM layer a SEAD or hunter aircraft with a warning receiver carries EM ARMs
//     (the target's "arms", em/arm.hpp): the runner fires and flies them, and the bridge reads their ends (the vehicle
//     hit, a dummy taken, a miss) from ScenarioRunner::ArmResults (roadmap A11). Without (no EM layer, no warning
//     receiver) the gameplay model: in range while our search or tracking radar radiates it fires one; it flies at
//     `scenario.arm_speed_mps` and hits if the radar still radiates when it arrives, or radiated within the seeker's
//     memory if it has one;
//   * the neighbours: our other air defences whose zones reach into the scenario (RaidManifest::neighbours) take their
//     kill chances at the aircraft passing through, by the abstract resolver's rule (its pass chance, fire channels,
//     rounds, the package's SEAD and jamming, night and weather for the optical ones); an aircraft they hit goes down in
//     the scenario, half way through their zone (17.1's first form). The regiment's other Osa batteries fight in the
//     runner's battery fire model instead (ScenarioRunner::NeighbourFights): their kills, missiles and radar time are
//     read from it. Each kill is reported up and the regiment tells the battery on its command net
//     (ScenarioRunner::RegimentTellsDestroyed): the post wipes the mark when it hears it;
//   * what the enemy learns: every second our radars radiate (ELINT), every launch an enemy aircraft sees.
// Every event goes into the runner's log, so the debrief shows it. Finish() turns it all into a PackageOutcome for
// AirCampaign::CompletePlayerMission.
// What it decides it also shows, in the runner's presentation feed (fx/events.hpp, docs/fx/README.md 3.1): the loads'
// release and impact, a cruise missile's warhead, its ARMs' launch and burst, the neighbours' missiles and gun passes.
// The feed changes nothing; where to draw a miss is drawn from a generator of its own, never the bridge's; with the
// runner's feed switched off (ScenarioRunner::SetFxOn) it pushes and draws nothing.
//   * targets of opportunity (roadmap B6, opportunity_session.hpp): its flights' leaders run their chains on what their
//     pilots see, report and fly passes; a fixed-wing aircraft's planned gun or rocket attack is flown as passes too, in
//     place of the release at a waypoint. What a pass that opened fire did is decided here, on what is really near its
//     aim (PassFired), by keyed draws of their own (the bridge's draws fall as without them).
#pragma once

#include "simcore/air_war/photography.hpp"

#include <algorithm>
#include <set>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "simcore/air_war/logistics.hpp"
#include "simcore/air_war/opportunity_session.hpp"
#include "simcore/air_war/raid_scenario.hpp"
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/types.hpp"
#include "simcore/air_war/weapon_flight.hpp"
#include "simcore/fx/events.hpp"
#include "simcore/scenario_runner.hpp"
#include "simcore/scenery/munitions.hpp"

namespace simcore {
namespace airwar {

// A flight load counts pods. The effects feed counts the projectiles in a single
// configured salvo, just like the fixed-wing attack-pass feed. Damage remains one event.
inline int ReleaseVisualCount(const WeaponDef* w, int stores) {
    return stores > 0 && w && w->kind == "rockets" && w->pass.present ? w->pass.rounds : stores;
}

class MissionBridge {
public:
    MissionBridge(const RaidManifest& m, const AirWarData& d, unsigned seed)
        : m_(m), d_(&d), rng_(seed * 2654435761u + 99u), fx_rng_(seed + kFxSeed) {
        // Include surveillance companies and the sensors left behind when
        // a battery is omitted from the firing roster (e.g. no ammunition).
        for (const auto& entry:m_.site_rosters) {
            const auto& site=entry.second;
            if (site.equipment.Emitter()!=FireUnit::none && site.function>.05 && !site.overrun &&
                !site.march && site.travelling_until_h<=m_.start_h &&
                std::none_of(m_.neighbours.begin(),m_.neighbours.end(),[&](const auto& n){return n.id==site.id;}))
                watch_sites_.insert(site.id);
        }
        state_.assign(m_.aircraft.size(), AircraftState{});
        for (std::size_t i = 0; i < m_.aircraft.size(); ++i) state_[i].arms_left = m_.aircraft[i].arms;
        passes_.assign(m_.aircraft.size() * m_.neighbours.size(), Pass{});
        neighbours_.assign(m_.neighbours.size(), NeighbourState{});
        for (std::size_t j = 0; j < m_.neighbours.size(); ++j) neighbours_[j].missiles = m_.neighbours[j].missiles;
        kill_by_.assign(m_.aircraft.size(), std::string());
        opp_.Init(m_, d, seed);
        opp_seed_ = static_cast<std::uint64_t>(seed) * 0xC2B2AE3D27D4EB4Full + 0xB6F1ull;
    }
    MissionBridge(const MissionBridge&) = delete;  // its opportunity run holds its manifest
    MissionBridge& operator=(const MissionBridge&) = delete;

    // Call after every runner.Step().
    void Step(ScenarioRunner& r) {
        const TuningTable& tune = d_->tuning;
        const double t = r.Time();
        const double dt = t - last_t_;
        last_t_ = t;
        if (!watch_bound_) {
            watch_bound_=true;
            for (const auto& id:watch_sites_) {
                const auto& site=m_.site_rosters.at(id);
                auto& b=r.BindBattery(id,site.pos,site.equipment);
                b.equipment=site.equipment;
                b.epoch_s=m_.start_h*3600.-t;b.support_until.clear();
                b.picture.clear();
                b.next.clear();
                for (auto& tx:b.radiated) tx.second=-1.;
            }
        }
        if (nb_launches0_.size() != m_.neighbours.size()) {
            // The fighting neighbours' launches and radar time so far in the session (a package entering a running
            // mission session, 15.3): this package's are those after.
            nb_launches0_.assign(m_.neighbours.size(), 0);
            nb_radar0_.assign(m_.neighbours.size(), 0.0);
            for (std::size_t j = 0; j < m_.neighbours.size(); ++j) {
                const auto& nb=m_.neighbours[j];
                if (r.NeighbourFights(nb.id)) r.SetRoster(nb.id,nb.equipment,false,m_.start_h);
                else {
                    auto& live=r.BindBattery(nb.id,nb.enu,nb.equipment);
                    live.equipment=nb.equipment;
                    live.epoch_s=m_.start_h*3600.-t;live.support_until.clear();
                    live.emissions.clear();
                    // Let the next EM sync turn existing mount emitters off.
                    for (auto& tx:live.radiated) tx.second=-1.;
                    live.picture.clear();
                    live.next.clear();
                }
                nb_launches0_[j] = r.NeighbourLaunches(m_.neighbours[j].id);
                nb_radar0_[j] = r.NeighbourRadarSeconds(m_.neighbours[j].id);
            }
        }
        if (unit_destroyed_) return;
        const ConsoleData& con = r.Console();
        const bool search = con.equipment.IsReady(con.search.antenna) && con.equipment.IsReady(con.search.transmitter);
        const bool track = con.equipment.IsReady(con.track.transmitter);
        const bool radiating = search || track;
        if (radiating && dt > 0.0) {
            emitted_s_ += dt;
            if (search) last_search_t_=t;
            if (track) last_track_t_=t;
        }
        // Launches the enemy sees: a launch is seen when some pilot's picture holds its dust and flash or its smoke trail
        // (roadmap B3: the eyes, the light, the weather and the line of sight; never a distance rule).
        if (r.PerceivedLaunches() > 0) launch_seen_ = true;
        if (const std::vector<std::pair<std::string, Sighting>>* seen = r.LaunchSightings()) {
            for (std::size_t k = sightings_taken_; k < seen->size(); ++k) {
                const Sighting& sg = (*seen)[k].second;
                PackageOutcome::LaunchSighting ls;
                ls.time_s = sg.time_s;
                ls.east_m = (sg.has_origin ? sg.origin_enu : sg.believed_enu).x;
                ls.north_m = (sg.has_origin ? sg.origin_enu : sg.believed_enu).y;
                ls.sigma_m = std::max(300.0, sg.range_sigma_m);
                ls.confidence = sg.confidence;
                ls.by = (*seen)[k].first;
                sightings_.push_back(ls);
            }
            sightings_taken_ = seen->size();
        }
        for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
            const RaidAircraft& a = m_.aircraft[i];
            AircraftState& s = state_[i];
            if (!r.TargetAlive(a.target_id)) continue;
            const Vec3 pos = r.TargetPosition(a.target_id);
            for (const auto& id:watch_sites_) {
                const auto* type=d_->faction.Aircraft(a.aircraft);
                r.ScanBattery(r.BindExistingBattery(id),a.target_id,pos,type?type->rcs_m2:3.,0.);
            }
            s.prev_pos = s.seen ? s.last_pos : pos;
            s.last_pos = pos;
            s.last_t = t;
            s.seen = true;
            if (a.role == FlightRole::Recce && !a.missile) Overflies(r, i, s.prev_pos, pos);
            // A cruise missile at its target: its warhead goes off where it arrives, and it is gone.
            // (Within the release capture: the runner retires a target at its last waypoint before it is quite there.)
            if (a.missile && a.has_release && !s.released && Dist2d(pos, a.release_enu) < tune.Get("scenario.release_capture_m")) {
                s.released = true;
                s.impacted = true;
                Impact imp;
                imp.t = t;
                imp.aircraft = static_cast<int>(i);
                const double hit = a.hit_chance > 0.0 ? a.hit_chance : tune.Get("strike.hit_chance");
                if (const auto* store=d_->Weapon(a.aircraft)) {
                    imp.where=SiteFall(a.aim_enu,CruiseDispersion(*store,hit),rng_);
                    imp.cruise_armed=rng_.Chance(store->reliability);
                } else {
                    const double scatter = 20.0 + 300.0 * (1.0 - hit) * rng_.Uniform();
                    const double ang = rng_.Uniform(0.0, 6.283185307179586);
                    imp.where = a.aim_enu + Vec3{std::cos(ang) * scatter, std::sin(ang) * scatter, 0.0};
                }
                impacts_.push_back(imp);
                FxCruiseImpact(r, a, pos, imp.where, imp.cruise_armed);
                r.DestroyTarget(a.target_id, "its own warhead", false);  // no wreck: its warhead is the CruiseImpact
                Log(r, a.target_id, "reaches its impact point");
                continue;
            }
            // A fixed-wing aircraft's planned gun or rocket attack: flown as passes from run_in_m out (roadmap B6); its
            // first burst or salvo is its release (PassFired).
            const bool flown = opp_.PlannedPass(i);
            if (flown && a.has_release && !s.released && !a.missile && !r.StoresJettisoned(a.target_id) && !opp_.PlannedBegun(i) &&
                Dist2d(pos, a.aim_enu) < tune.Get("opportunity.run_in_m")) {
                opp_.BeginPlanned(r, i, a.aim_enu);
            }
            // Weapons at the release point.
            // (A load thrown off under fire is gone: nothing left to release, roadmap B4.)
            if (!flown && a.has_release && !s.released && !a.missile && !r.StoresJettisoned(a.target_id) && Releases(r, a, s, pos)) {
                s.released = true;
                r.NoteReleased(a.target_id);
                if (a.role == FlightRole::Recce) {
                    photographed_ = true;
                    if (a.image_link) Transmit(i, t, pos);
                    Log(r, a.target_id, a.image_link ? "makes an imaging pass with data link" : "photographs the area");
                } else {
                    Impact imp;
                    imp.aircraft = static_cast<int>(i);
                    const auto* store=d_->Weapon(a.weapon);
                    const auto* type=d_->faction.Aircraft(a.aircraft);
                    imp.direction=a.aim_enu-pos;
                    if (store && type) {
                        const auto sky=m_.poor_weather?Weather::Poor:m_.cloudy?Weather::Cloudy:Weather::Clear;
                        const double cep=DeliveryCep(*store,a.delivery,*type,m_.night?DayPart::Night:DayPart::Day,
                                                     sky,m_.airmanship,tune);
                        imp.cep=cep;
                        imp.where=SiteFall(a.aim_enu,cep,rng_);
                    } else {
                        const double scatter = 120.0 + 200.0 * rng_.Uniform();
                        const double ang = rng_.Uniform(0.0, 6.283185307179586);
                        imp.where = a.aim_enu + Vec3{std::cos(ang) * scatter, std::sin(ang) * scatter, 0.0};
                    }
                    // It lands after its weapon's own flight from here (weapon_flight.hpp): from the aircraft's height over
                    // the ground where it lands, its speed and its own path angle; an unknown weapon after the scenario's
                    // fixed fall.
                    const Vec3 ground = r.GroundEnu(imp.where.x, imp.where.y);
                    const Vec3 vel = r.TargetVelocity(a.target_id);
                    const std::string delivery = DeliveryId(a.delivery);
                    const ReleaseState st = ReleaseStateOf(r.GetWorld().Frame(), pos, vel, delivery);
                    const double agl = r.GetWorld().Frame().AltitudeOf(pos) - r.GroundHeightAt(imp.where.x, imp.where.y);
                    const double flight = a.weapon.empty() ? -1.0
                                                           : WeaponFlightOf(delivery, a.weapon, agl, st.speed_mps, st.path_deg,
                                                                            (ground - pos).Length(), &d_->weapons).time_s;
                    imp.t = t + (flight > 0.0 ? flight : tune.Get("scenario.weapon_fall_s"));
                    impacts_.push_back(imp);
                    FxRelease(r, a, pos, vel, ground, imp.t);
                    if (store && store->kind == "rockets") Log(r, a.target_id, "fires rocket salvo: " + a.weapon);
                    else if (store && (store->kind == "atgm" || store->kind == "missile")) Log(r, a.target_id, "fires missile: " + a.weapon);
                    else Log(r, a.target_id, a.helicopter ? "fires its weapons" : "releases its bombs");
                }
            }
            // Anti-radiation missiles at a radiating radar.
            if (!a.em_arms && s.arms_left > 0 && t - s.last_arm_t > 10.0) {
                const auto* plane=d_->faction.Aircraft(a.aircraft);
                for (int station=0;station<a.arms;++station) {
                    if (std::find(s.used.begin(),s.used.end(),station)!=s.used.end()) continue;
                    const auto& idFit=a.arm_stores.empty()?a.arm_weapon:a.arm_stores[station].weapon;
                    const double lower=a.arm_stores.empty()?a.arm_min_m:a.arm_stores[station].minimum;
                    const double upper=a.arm_stores.empty()?a.arm_range_m:a.arm_stores[station].maximum;
                    const auto eligible=[&](const std::string& channel) {
                        if (!d_->warning_library) return true;
                        return plane && d_->warning_library->Compatible(plane->RwrEm(d_->theatre.year),idFit,channel);
                    };
                    const bool ownSearch=search && eligible("osa_ak_soc");
                    const bool own=ownSearch || (track && eligible("osa_ak_ssc"));
                    const auto local=Dist2d(pos,m_.own_enu);
                    double range=own && local>=lower?std::min(local,upper):upper;
                    Arm arm;
                    arm.channel=ownSearch?"osa_ak_soc":"osa_ak_ssc";
                    for (const auto& live:r.LiveBatteries()) {
                        if (!watch_sites_.count(live.first) && std::none_of(m_.neighbours.begin(),m_.neighbours.end(),
                            [&](const auto& n){return n.id==live.first;})) continue;
                        const auto& b=live.second;
                        for (const auto& signal:b.radiated) {
                            if (signal.second<t || !b.OnWatch(signal.first,t)) continue;
                            const auto& part=b.equipment.parts[signal.first];
                            const auto channel=GroundSignal(part.model,b.Tracking(signal.first,t));
                            if (part.disabled || !eligible(channel)) continue;
                            const auto at=b.At(signal.first);
                            const auto d=Dist2d(pos,at);
                            if (d<lower || d>=range) continue;
                            range=d;
                            arm.site=live.first;
                            arm.channel=channel;
                            arm.receiver=signal.first;
                            arm.point=r.GroundEnu(at.x,at.y);
                            arm.source=b.equipment.parts[signal.first].id;
                        }
                    }
                    if (range < upper) {
                        --s.arms_left;
                        arm.fit=idFit;
                        s.used.push_back(station);
                        s.last_arm_t = t;
                        arm.t = t + range / tune.Get("scenario.arm_speed_mps");
                        arm.aircraft = static_cast<int>(i);
                        arm.memory = d_->warning_library && d_->warning_library->arms.count(idFit)?
                            d_->warning_library->arms.at(idFit).memory:a.arm_memory;
                        arm.last_signal=t;
                        arms_.push_back(arm);
                        FxArmLaunch(r,a,pos,arm);
                        ++arms_fired_;
                        Log(r, a.target_id, "fires an anti-radiation missile at the radar (" + std::to_string(static_cast<int>(range / 1000.0 + 0.5)) + " km)");
                        break;
                    }
                }
            }
        }
        // Targets of opportunity and the passes flown (roadmap B6).
        if (opp_.On()) {
            std::vector<bool> released(state_.size(), false);
            for (std::size_t i = 0; i < state_.size(); ++i) released[i] = state_[i].released;
            opp_.SetReleased(released);
            for (const OpportunityRun::Fire& f : opp_.Step(r)) {
                PassFired(r, f);
                if (unit_destroyed_) return;
            }
        }
        Neighbours(r);
        FxGunShows(r);  // the time-fuzed guns' shells fired this step (roadmap S4)
        ReadEmArms(r);
        if (unit_destroyed_) return;
        // Weapons arriving.
        LandDue(r, t);
        if (unit_destroyed_) return;
        for (Arm& arm : arms_) {
            if (arm.done) continue;
            if (arm.t>t) {
                if (arm.memory && !arm.site.empty()) {
                    const auto& b=r.BindExistingBattery(arm.site);
                    const auto tx=b.radiated.find(arm.receiver);
                    if (tx!=b.radiated.end() && tx->second>=t && b.OnWatch(arm.receiver,t) &&
                        GroundSignal(b.equipment.parts[arm.receiver].model,b.Tracking(arm.receiver,t))==arm.channel)
                        arm.last_signal=t;
                }
                continue;
            }
            arm.done = true;
            const bool searchChannel=arm.channel=="osa_ak_soc";
            const double seen=searchChannel?last_search_t_:last_track_t_;
            const bool on=(searchChannel?search:track) || (arm.memory && t-seen<tune.Get("scenario.arm_memory_s"));
            const RaidAircraft& carrier = m_.aircraft[static_cast<std::size_t>(arm.aircraft)];
            const std::string who = carrier.target_id;
            if (!arm.site.empty()) {
                auto& group=r.BindExistingBattery(arm.site);
                auto& eq=group.equipment;
                const auto last=group.radiated.find(arm.receiver);
                const bool same=group.OnWatch(arm.receiver,t) &&
                    GroundSignal(eq.parts[arm.receiver].model,group.Tracking(arm.receiver,t))==arm.channel;
                const bool active=last!=group.radiated.end() && last->second>=0. &&
                    ((same && last->second>=t) || (arm.memory && t-arm.last_signal<=tune.Get("scenario.arm_memory_s")));
                const bool hit=active && arm.receiver<eq.parts.size() && eq.parts[arm.receiver].id==arm.source &&
                    Dist2d(group.At(arm.receiver),arm.point)<5. && rng_.Chance(tune.Get("scenario.arm_pk")) && eq.Hit(arm.receiver);
                if (hit) {
                    killed_sets_.push_back(arm.source);
                    MountLoss(arm.site,eq);
                }
                FxArmBurst(r,carrier,hit,&arm);
                Log(r,who,(hit?"ARM hit ":"ARM missed ")+arm.source);
                continue;
            }
            if (!on) {
                radar_silenced_ = true;
                FxArmBurst(r, carrier, false,&arm);  // wide of where the radar was when it went silent
                Log(r, who, "ARM: the radar went silent, the missile lost it");
                continue;
            }
            if (rng_.Chance(tune.Get("scenario.arm_pk"))) {
                radar_killed_ = true;
                unit_destroyed_ = true;
                FxArmBurst(r, carrier, true,&arm);
                Log(r, who, "ARM: hit the vehicle's radar - our vehicle is out of action");
            } else {
                FxArmBurst(r, carrier, false,&arm);
                Log(r, who, "ARM: missed");
            }
        }
    }

    bool UnitDestroyed() const { return unit_destroyed_; }
    // The raid as it came into the session, and the launches its pilots have seen so far (roadmap B5: each goes to the
    // enemy's posts as an in-flight report, LivePackages).
    const RaidManifest& Manifest() const { return m_; }
    const std::vector<PackageOutcome::LaunchSighting>& Sightings() const { return sightings_; }
    // The package's flight (index into its flights) an aircraft of the session flies in, or -1 (not this raid's).
    int FlightOfTarget(const std::string& target_id) const {
        for (const RaidAircraft& a : m_.aircraft) {
            if (a.target_id == target_id) return a.flight;
        }
        return -1;
    }
    // Is the package done in the session: every aircraft of it appeared and gone (down, or past its last waypoint at the
    // scenario's circle), its bombs and missiles landed; or the session past the raid's end, or our vehicle destroyed?
    // A package that entered a running mission is then finished and handed back (package_injector.hpp, roadmap 15.3).
    bool Over(const ScenarioRunner& r) const {
        if (unit_destroyed_ || r.Time() >= m_.end_s) return true;
        for (const RaidAircraft& a : m_.aircraft) {
            if (!r.TargetAppeared(a.target_id) || r.TargetAlive(a.target_id)) return false;
        }
        for (const Impact& imp : impacts_)
            if (!imp.done) return false;
        for (const Arm& arm : arms_)
            if (!arm.done) return false;
        return r.ArmsInFlight().empty();
    }
    // When the last load still falling lands (< 0: none falling, or our vehicle out of action, after which Finish lands
    // nothing more). A package over by the clock (Over: the session past the raid's end) can still have loads in the
    // air: a session that runs on lands them at their own times (LandFalling) before it hands the package back
    // (LivePackages), where Finish would land them at once, dated ahead of the session.
    double FallingUntil() const {
        double until = -1.0;
        if (unit_destroyed_) return until;
        for (const Impact& imp : impacts_) {
            if (!imp.done) until = std::max(until, imp.t);
        }
        return until;
    }
    // The loads whose time has come land now, as Step lands them; nothing else of the raid moves on (no release, no
    // ARM, no neighbour's pass). Call after every runner.Step() while a package that is over waits for its loads.
    void LandFalling(ScenarioRunner& r) {
        last_t_ = r.Time();
        if (!unit_destroyed_) LandDue(r, r.Time());
    }
    double EmittedSeconds() const { return emitted_s_; }
    // Targets of opportunity (roadmap B6): the flights' in-flight reports not yet taken (the injector sends them to the
    // posts), and what the leaders did so far.
    std::vector<OpportunityRun::Report> TakeOpportunityReports() {
        auto reports = opp_.TakeReports();
        reports.insert(reports.end(), linked_.begin(), linked_.end());
        linked_.clear();
        return reports;
    }
    const OpportunityRun& Opportunities() const { return opp_; }
    // A controller's mark for one of its flights, heard on the air (roadmap S2, OpportunityRun::Designate).
    void Designate(std::size_t flight, const Vec3& where, double radius_m, const std::string& by, double t_s) {
        opp_.Designate(flight, where, radius_m, by, t_s);
    }
    int ArmsFired() const { return arms_fired_ + em_arms_fired_; }

    // The munitions library (data/scenery/munitions.json; null: none) a gun neighbour's rounds in its GunPass are counted
    // by, as the game draws them: its munition's rate_rpm. Without one the bridge's own table (GunRoundsPerMin).
    void SetMunitions(const scenery::MunitionLibrary* lib) { munitions_ = lib; }

    // A new route for one of the package's flights (ScenarioRunner::RerouteFlight, roadmap B1), its weapons now for
    // `aim`: its aircraft release there, and the neighbours' passes they are in are decided again on their new track.
    // `by_radio`: a post's order said on its net (roadmap S2); false, and nothing changed, if the leader did not hear it.
    bool Reroute(ScenarioRunner& r, const std::string& flight, std::vector<RouteLeg> legs, const Vec3& aim, const std::string& by,
                 std::string* why = nullptr, bool by_radio = false) {
        int fi = -1;
        for (std::size_t k = 0; k < m_.flight_ids.size(); ++k) {
            if (m_.flight_ids[k] == flight) fi = static_cast<int>(k);
        }
        if (fi < 0) {
            if (why != nullptr) *why = "no flight '" + flight + "' in package " + std::to_string(m_.package_id);
            return false;
        }
        if (!r.RerouteFlight(flight, std::move(legs), aim, by, why, by_radio)) return false;
        if (const FlightState* fs = r.Flight(flight)) {
            if (!fs->orders.empty() && !fs->orders.back().heard) {
                if (why != nullptr) *why = "the leader did not hear the call";
                return false;
            }
        }
        for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
            RaidAircraft& a = m_.aircraft[i];
            if (a.flight != fi) continue;
            if (a.has_release) {
                a.release_enu = aim;
                a.aim_enu = aim;
                a.site_aim.clear();
            }
        }
        return true;
    }

    // What happened, for AirCampaign::CompletePlayerMission.
    PackageOutcome Finish(ScenarioRunner& r) {
        PackageOutcome o;
        o.package_id = m_.package_id;
        o.played = true;
        o.truth_applied = false;
        // The loads still falling when the session ended (a raid ends once its aircraft are gone, and a level release
        // falls half a minute) land as Step would have landed them, in their order, until our vehicle is out of action.
        std::vector<Impact*> falling;
        for (Impact& imp : impacts_) {
            if (!imp.done) falling.push_back(&imp);
        }
        std::stable_sort(falling.begin(), falling.end(), [](const Impact* x, const Impact* y) { return x->t < y->t; });
        for (Impact* imp : falling) {
            if (unit_destroyed_) break;
            imp->done = true;
            Explode(r, *imp, imp->t);
        }
        ReadNeighbourKills(r);
        // Ending the played session can leave a neighbour's round between
        // its release and the next guidance tick. Close that visual track
        // without inventing another casualty after control has ended.
        if (unit_destroyed_) {
            for (std::size_t i=0;i<m_.aircraft.size();++i) for (std::size_t j=0;j<m_.neighbours.size();++j) {
                auto& pending=passes_[i*m_.neighbours.size()+j];
                if (pending.arrival<0. || m_.neighbours[j].defence.missiles<0) continue;
                FxSamEnd(r,i,j,false);
                pending.arrival=-1.;
            }
        }
        // Our fighters' kills in the air battle (roadmap B8): written with the regiment, counted apart.
        std::vector<bool> by_fighter(m_.aircraft.size(), false);
        if (const AirFightSession* af = r.AirFight()) {
            const auto belongs = [&](const std::string& target) {
                return std::any_of(m_.aircraft.begin(),m_.aircraft.end(),[&](const auto& a){ return a.target_id == target; });
            };
            bool fought = false;
            for (const AirFightSession::Kill& k : af->Kills()) {
                if (!belongs(k.target) && !belongs(k.shooter)) continue;
                fought = true;
                for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
                    if (m_.aircraft[i].target_id != k.target || !kill_by_[i].empty() || !af->IsOurs(k.shooter)) continue;
                    kill_by_[i] = k.by;
                    by_fighter[i] = true;
                }
                if (af->IsOurs(k.target)) o.our_fighters_lost.push_back(af->RegimentOf(k.target));
            }
            for (const auto& shot : af->Shots()) fought = fought || belongs(shot.target) || belongs(shot.shooter);
            if (fought) ++o.air_fights;
        }
        // Which aircraft went down: our missiles' hits (the engagement model's HIT), a neighbour's ("destroyed by
        // <neighbour>"), the battery's launchers ("<launcher> destroys <target>", unless it "takes back the kill of" it)
        // and anything else the world destroyed ("destroyed").
        std::vector<bool> down(m_.aircraft.size(), false);
        const std::string kDestroys = "destroys ", kTakesBack = "takes back the kill of ";
        for (const DebriefEntry& e : r.Log().Entries()) {
            // Our hit that left it flying, heavily damaged (damage states, roadmap B4), is not a kill: its crash is.
            const bool hit = e.kind == DebriefEntry::Kind::Hit && e.detail.find("it flies on") == std::string::npos;
            const bool scen = e.kind == DebriefEntry::Kind::Scenario;
            const bool destroyed = scen && e.detail.compare(0, 9, "destroyed") == 0;
            for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
                const std::string& id = m_.aircraft[i].target_id;
                if ((hit || destroyed) && id == e.what) down[i] = true;
                // A neighbour's damage that brought it down later (a decoy shot down is never anyone's kill).
                if (destroyed && id == e.what && kill_by_[i].empty() && !m_.aircraft[i].drone) {
                    for (const RaidNeighbour& nb : m_.neighbours) {
                        if (e.detail == "destroyed by " + nb.name) kill_by_[i] = nb.id;
                    }
                }
                if (scen && e.detail == kDestroys + id) down[i] = true;
                if (scen && e.detail == kTakesBack + id) down[i] = false;
            }
        }
        const std::size_t nf = m_.flight_in.size();
        std::vector<bool> flight_released(nf, false), flight_has_release(nf, false), flight_alive(nf, false);
        for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
            const RaidAircraft& a = m_.aircraft[i];
            const std::size_t fi = static_cast<std::size_t>(std::max(0, a.flight));
            if (fi >= flight_released.size()) continue;
            if (a.has_release) flight_has_release[fi] = true;
            if (state_[i].released) flight_released[fi] = true;
            if (!down[i]) flight_alive[fi] = true;
            // Damaged and got away (roadmap S4): its flight and its level, for the campaign's repair.
            if (!down[i] && !a.missile && !a.drone && d_->tuning.Get("damage.mode") >= 1.0) {
                if (const AircraftDamage* dm = r.TargetDamage(a.target_id)) {
                    if (dm->level == DamageLevel::Moderate || dm->level == DamageLevel::Heavy) {
                        PackageOutcome::DamagedRecord d;
                        d.flight = a.flight;
                        d.heavy = dm->level == DamageLevel::Heavy;
                        o.damaged_list.push_back(d);
                        ++o.damaged;
                    }
                }
            }
            if (!down[i] || a.drone) continue;
            if (a.missile) {
                // Shot down before it struck: the defence's (the battery's or a neighbour's), never a crew lost.
                if (!state_[i].impacted) o.missiles_downed.push_back(kill_by_[i].empty() ? m_.own_object : kill_by_[i]);
                continue;
            }
            LossRecord l;
            l.flight = a.flight;
            l.slot = a.index+1;
            l.by = kill_by_[i].empty() ? m_.own_object : kill_by_[i];
            l.fighter = by_fighter[i];
            l.where = state_[i].last_pos;
            // In the theatre's frame for the campaign (roadmap S7, learning.mode 1: the staff's suspicion where it was lost;
            // before, the scenario's frame was passed on as it was).
            if (d_->tuning.Get("learning.mode") >= 1.0) {
                const LocalFrame scen(m_.origin), theatre(d_->theatre.origin);
                l.where = theatre.GeodeticToEnu(scen.EnuToGeodetic(Vec3{l.where.x, l.where.y, 0.0}));
                l.where.z = 0.0;
            }
            l.officer = a.officer;
            l.captured = rng_.Chance(0.5);
            o.losses.push_back(l);
        }
        // A flight aborted when it was ordered home before its release (flights.hpp, roadmap B1): by its leader, its
        // package's commander, or each of its pilots on his own (damaged). Orders from outside it are its retasks.
        for (std::size_t fi = 0; fi < flight_released.size(); ++fi) {
            const std::string fid = fi < m_.flight_ids.size() ? m_.flight_ids[fi] : std::string();
            const FlightState* fs = fid.empty() ? nullptr : r.Flight(fid);
            if (fs != nullptr) {
                for (const OrderRecord& rec : fs->orders) {
                    if (rec.by == "leader" || rec.by == "package" || rec.by == "pilot" || !rec.heard) continue;
                    RetaskRecord rt;
                    rt.flight = static_cast<int>(fi);
                    rt.kind = OrderKindId(rec.kind);
                    rt.by = rec.by;
                    rt.t_s = rec.t_s;
                    o.retasks.push_back(rt);
                }
            }
            if (flight_released[fi]) {
                o.released_flights.push_back(static_cast<int>(fi));
            } else if (flight_has_release[fi] && flight_alive[fi]) {
                bool home = fs == nullptr;  // a manifest without its flights (an older save): broke away as before
                if (fs != nullptr) {
                    std::vector<int> member_home;
                    for (const OrderRecord& rec : fs->orders) {
                        if (rec.kind != OrderKind::ReturnHome || !rec.heard) continue;
                        if (rec.target < 0) home = true;
                        else member_home.push_back(rec.target);
                    }
                    bool all = !fs->slots.empty();
                    for (const FlightSlot& sl : fs->slots) {
                        if (sl.alive && std::find(member_home.begin(), member_home.end(), sl.target) == member_home.end()) all = false;
                    }
                    home = home || all;
                }
                if (home) o.aborted_flights.push_back(static_cast<int>(fi));
            }
        }
        // Where each flight was last seen in the session (roadmap S7, route.mode 2): the rest of the raid flies on from there.
        if (d_->tuning.Get("route.mode") >= 2.0) {
            const LocalFrame scen(m_.origin), theatre(d_->theatre.origin);
            for (std::size_t fi = 0; fi < nf; ++fi) {
                int best = -1;
                for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
                    const RaidAircraft& a = m_.aircraft[i];
                    if (a.flight != static_cast<int>(fi) || down[i] || !state_[i].seen || a.missile || a.drone) continue;
                    if (best < 0 || state_[i].last_t > state_[static_cast<std::size_t>(best)].last_t) best = static_cast<int>(i);
                }
                if (best < 0) continue;
                const AircraftState& s = state_[static_cast<std::size_t>(best)];
                PackageOutcome::FlownRecord f;
                f.flight = static_cast<int>(fi);
                f.at = theatre.GeodeticToEnu(scen.EnuToGeodetic(Vec3{s.last_pos.x, s.last_pos.y, 0.0}));
                f.at.z = 0.0;
                f.t_h = m_.start_h + s.last_t / 3600.0;
                o.flown.push_back(f);
            }
        }
        Jettisoned(r, flight_released, o);
        o.delivered = delivered_;
        o.hit_nothing = delivered_ && !hit_something_;
        ReadEmArms(r);
        o.damage = damage_;
        o.radars_killed=killed_sets_;
        o.equipment_disabled=disabled_parts_;
        o.equipment_minor=minor_parts_;
        o.equipment_heavy=heavy_parts_;
        o.decoys_hit = decoys_hit_;
        o.destroyed = destroyed_;
        o.missiles_spent = r.Launches();
        o.arms_fired = arms_fired_ + em_arms_fired_;
        for (std::size_t i=0;i<m_.aircraft.size();++i) {
            const auto& carrier=m_.aircraft[i];
            if (!carrier.arms) continue;
            const auto& used=carrier.em_arms?r.ArmStationsFired(carrier.target_id):state_[i].used;
            for (int ix:used) {
                if (ix<0 || ix>=carrier.arms) continue;
                o.arm_use.push_back({carrier.flight,carrier.index+1,carrier.arm_indices.empty()?ix:carrier.arm_indices[ix],
                    carrier.arm_stores.empty()?carrier.arm_weapon:carrier.arm_stores[ix].weapon});
            }
        }
        if (emitted_s_ > 0.0) o.AddEmission(m_.own_object, emitted_s_);
        if (launch_seen_) o.fired.push_back(m_.own_object);
        o.sightings = sightings_;
        if (radar_killed_) {
            o.radars_killed.push_back(m_.own_object);
        } else if (radar_silenced_) {
            o.radars_suppressed.push_back(m_.own_object);
        }
        Photographs(down, o);
        for (std::size_t j = 0; j < m_.neighbours.size(); ++j) {
            const std::string& id = m_.neighbours[j].id;
            const bool fights = r.NeighbourFights(id);
            const NeighbourState& ns = neighbours_[j];
            const bool based = j < nb_launches0_.size();
            const int spent = fights ? r.NeighbourLaunches(id) - (based ? nb_launches0_[j] : 0) : ns.spent;
            const double emitted = fights ? r.NeighbourRadarSeconds(id) - (based ? nb_radar0_[j] : 0.0) : ns.emitted_s;
            if (fights ? spent == 0 && emitted <= 0.0 : !ns.fired) continue;
            o.fired.push_back(id);
            const auto site=r.LiveBatteries().find(id);
            if (!fights && site!=r.LiveBatteries().end() && !site->second.emissions.empty()) {
                for (const auto& item:site->second.emissions) o.AddEmission(item.first,item.second);
            } else if (emitted>0.) o.AddEmission(id,emitted);
            if (spent > 0) o.missiles_by.push_back({id, spent});
        }
        OpportunityRecords(o);
        o.notes = notes_;
        return o;
    }

    // Reconnaissance (roadmap 16.1): best photo score per aircraft and object in the session: the
    // battery where its vehicle stands now and where its others stand, its dummies, the other theatre objects, the
    // neighbours (in that order).
    void Overflies(const ScenarioRunner& r, std::size_t i, const Vec3& from, const Vec3& to) {
        if (recce_scores_.size() != m_.aircraft.size()) {
            recce_scores_.assign(m_.aircraft.size(), std::vector<double>());
            recce_netted_.assign(m_.aircraft.size(), 0);
            recce_visible_.assign(m_.aircraft.size(),1.);
        }
        std::vector<double>& scores = recce_scores_[i];
        const std::size_t n = 1 + m_.dummies.size() + m_.objects.size() + m_.neighbours.size();
        if (scores.size() != n) scores.assign(n, -1.0);
        const auto& plane = m_.aircraft[i];
        const auto* type = d_->faction.Aircraft(plane.aircraft);
        if (!type) return;
        const auto fit = MissionCamera(*d_, *type, plane.radar_photo);
        const Weather sky = m_.poor_weather ? Weather::Poor : m_.cloudy ? Weather::Cloudy : Weather::Clear;
        const double dark = r.LightNow().night_share;
        const DayPart part = d_->legacy_recce ? (m_.night ? DayPart::Night : DayPart::Day) :
                             dark >= 0.9 ? DayPart::Night : dark > 0.1 ? DayPart::Dusk : DayPart::Day;
        const double light = ImageLight(*d_, *type, plane.oblique_photo, plane.radar_photo, part, sky);
        const auto score = [&](const Vec3& p) {
            const double q = PhotoScore(fit, plane.oblique_photo, plane.aim_enu, p, from, to,
                                         !plane.radar_photo && part == DayPart::Night,
                                         plane.radar_photo ? Weather::Clear : sky);
            return q < 0.0 || light <= 0.0 ? -1.0 : q * light;
        };
        const auto pass = [&](std::size_t k, const Vec3& p) { scores[k] = std::max(scores[k], score(p)); };
        // Use camouflage at the best exposure, before the vehicle can move or deploy a net.
        double battery = score(r.UnitPosition());
        Vec3 nearest=r.UnitPosition();
        for (const auto& v:m_.battery) {
            const double quality = score(v.second);
            if (quality > battery) { battery = quality; nearest = v.second; }
        }
        if (battery > scores[0]) {
            scores[0] = battery;
            recce_netted_[i] = Netted(r) ? 1 : 0;
            recce_visible_[i]=r.VehicleSeenShare(nearest);
        }
        std::size_t k = 1;
        for (const auto& dm : m_.dummies) pass(k++, dm.second);
        for (const auto& ob : m_.objects) pass(k++, ob.second);
        for (const RaidNeighbour& nb : m_.neighbours) pass(k++, nb.enu);
    }
    static bool Netted(const ScenarioRunner& r) {
        for (const em::ViewWork& w : r.Works()) {
            if (w.nets && (w.position - r.UnitPosition()).HorizontalLength() <= 15.0) return true;
        }
        return false;
    }
    std::vector<std::string> PhotoObjects() const {
        std::vector<std::string> ids(1, m_.own_object);
        for (const auto& dm : m_.dummies) ids.push_back(dm.first);
        for (const auto& ob : m_.objects) ids.push_back(ob.first);
        for (const RaidNeighbour& nb : m_.neighbours) ids.push_back(nb.id);
        return ids;
    }

    double PhotoChance(std::size_t i, std::size_t k, const AircraftType& type) const {
        double pd = type.recce_quality * recce_scores_[i][k];
        if (k == 0 && recce_visible_[i] < 1.0) pd *= recce_visible_[i];
        else if (k == 0 && recce_netted_[i]) pd *= 0.6;
        return pd;
    }

    void Transmit(std::size_t i, double time_s, const Vec3& pos) {
        if (i >= recce_scores_.size()) return;
        const auto& plane = m_.aircraft[i];
        const auto* type = d_->faction.Aircraft(plane.aircraft);
        if (!type) return;
        const auto ids = PhotoObjects();
        Rng draws(opp_seed_ ^ (0xAF428CED3A0F721Bull + i));
        for (std::size_t k = 0; k < ids.size() && k < recce_scores_[i].size(); ++k) {
            if (recce_scores_[i][k] < 0 || !draws.Chance(PhotoChance(i, k, *type))) continue;
            linked_.push_back({plane.flight, "image/" + ids[k], plane.aim_enu, pos, 800.0, time_s});
        }
    }

    // In a standalone raid the injector has not collected the in-flight reports.
    void Photographs(const std::vector<bool>& down, PackageOutcome& o) {
        for (const auto& report : linked_) o.image_reports.push_back(report.what.substr(6));
        if (d_->tuning.Get("intel.recce_home") < 1.0) {
            if (photographed_) o.recce_seen.push_back(m_.own_object);
            return;
        }
        Rng draws(opp_seed_ ^ 0x9E3779B97F4A7C15ull);
        const auto ids = PhotoObjects();
        for (std::size_t i = 0; i < recce_scores_.size() && i < down.size(); ++i) {
            const std::vector<double>& closest = recce_scores_[i];
            if (closest.size() != ids.size()) continue;
            const RaidAircraft& a = m_.aircraft[i];
            if (a.image_link) continue;
            bool over = false;
            for (const double c : closest) over = over || c >= 0.0;
            if (!over) continue;
            if (down[i]) {
                notes_.push_back(a.target_id + " shot down: its photographs lost");
                o.photos_lost_by.push_back(kill_by_[i].empty() ? m_.own_object : kill_by_[i]);
                continue;
            }
            const AircraftType* type = d_->faction.Aircraft(a.aircraft);
            if (!type) continue;
            for (std::size_t k = 0; k < ids.size(); ++k) {
                if (closest[k] < 0.0 || !draws.Chance(PhotoChance(i, k, *type))) continue;
                if (std::find(o.recce_seen.begin(), o.recce_seen.end(), ids[k]) == o.recce_seen.end()) o.recce_seen.push_back(ids[k]);
            }
        }
    }

    // Under fire (roadmap B4): the flights that threw their stores off short of their release point, and the tanks and
    // loads that fell, from the session's reactions (the truth, for the campaign and the debrief's ledger only).
    void Jettisoned(const ScenarioRunner& r, const std::vector<bool>& flight_released, PackageOutcome& o) const {
        const std::vector<ScenarioTarget>& targets = r.Def().targets;
        for (const JettisonRecord& j : r.Reactions().Jettisons()) {
            if (j.target < 0 || static_cast<std::size_t>(j.target) >= targets.size()) continue;
            const std::string& id = targets[static_cast<std::size_t>(j.target)].id;
            for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
                const RaidAircraft& a = m_.aircraft[i];
                if (a.target_id != id) continue;
                o.tanks_dropped += j.tanks;
                if (!j.stores) continue;
                ++o.stores_dropped;
                const int fi = a.flight;
                if (fi < 0 || static_cast<std::size_t>(fi) >= flight_released.size() || flight_released[static_cast<std::size_t>(fi)]) continue;
                if (std::find(o.jettisoned_flights.begin(), o.jettisoned_flights.end(), fi) == o.jettisoned_flights.end()) o.jettisoned_flights.push_back(fi);
            }
        }
    }

    // Aircraft and missiles the neighbours have shot down so far, as the outcome records them (a drone's loss is
    // recorded nowhere, so none is counted here).
    int NeighbourKills() const {
        int n = 0;
        for (std::size_t i = 0; i < kill_by_.size(); ++i) n += kill_by_[i].empty() || m_.aircraft[i].drone ? 0 : 1;
        return n;
    }

private:
    struct AircraftState {
        bool released = false;
        bool seen = false;
        int arms_left = 0;
        std::vector<int> used;
        double last_arm_t = -1e9;
        Vec3 last_pos;
        Vec3 prev_pos;  // where it was the step before
        double last_t = -1.0;  // the session's time it was last where last_pos says
        bool impacted = false;  // a cruise missile that struck (gone by its own warhead, not shot down)
        double release_d = 1e18;  // its distance to its release point over the ground the step before
        double release_fit = std::numeric_limits<double>::quiet_NaN();  // ln(aim ahead / throw) the step before (Releases)
    };
    struct Pass {
        std::size_t mount=FireUnit::none,controller=FireUnit::none;
        double arrival=-1.,next=0.;
    };
    struct NeighbourState {
        int missiles = -1;
        int spent = 0;
        bool fired = false;
        double emitted_s = 0.0;
        std::vector<std::pair<int, int>> engaged;  // (flight, its aircraft engaged in their pass)
    };
    struct Impact {
        double t = 0.0;
        int aircraft = -1;
        Vec3 where, direction{};
        double cep=0.;
        bool cruise_armed=true;  // drawn once at arrival for both damage and effects
        bool done = false;
        int opp = 0;                 // a dive-bombing pass's (roadmap S4): its pass number, its draws keyed; 0 a release
        OpportunityRun::Fire fire;   // that pass
    };
    std::vector<std::string> killed_sets_,disabled_parts_,minor_parts_,heavy_parts_;
    struct Arm {
        std::string site,source,channel,fit;
        double last_signal=-1.e9;
        std::size_t receiver=FireUnit::none;
        Vec3 point;
        double t = 0.0;
        int aircraft = -1;
        bool memory = false;
        bool done = false;
    };

    RaidManifest m_;
    bool watch_bound_=false;
    std::set<std::string> watch_sites_;
    const AirWarData* d_;
    Rng rng_;
    std::mt19937 fx_rng_;  // the presentation feed's own draws (never rng_: the bridge's chances fall as without it)
    std::vector<AircraftState> state_;
    std::vector<Impact> impacts_;
    std::vector<Arm> arms_;
    double last_t_ = 0.0;
    double emitted_s_ = 0.0;
    double last_search_t_=-1.e9,last_track_t_=-1.e9;
    bool launch_seen_ = false;
    std::vector<PackageOutcome::LaunchSighting> sightings_;
    std::size_t sightings_taken_ = 0;
    bool unit_destroyed_ = false;
    bool radar_killed_ = false;
    bool radar_silenced_ = false;
    std::vector<OpportunityRun::Report> linked_;
    bool photographed_ = false;
    std::vector<std::vector<double>> recce_scores_;  // per aircraft (a recce's), per object: best exposure (Overflies)
    std::vector<double> recce_visible_;
    std::vector<char> recce_netted_;                  // per aircraft: the battery under its nets at that closest pass
    bool delivered_ = false;
    bool hit_something_ = false;
    int arms_fired_ = 0;
    int em_arms_fired_ = 0;
    std::size_t em_arms_read_ = 0;
    std::vector<std::pair<std::string, double>> damage_;
    std::vector<std::string> decoys_hit_;
    std::vector<std::string> destroyed_;
    std::vector<std::string> notes_;
    std::vector<Pass> passes_;  // aircraft x neighbours
    std::vector<NeighbourState> neighbours_;
    std::vector<int> nb_launches0_;   // per neighbour: the session's launches by it when this package came in
    std::vector<double> nb_radar0_;   // and its radar time
    std::vector<std::string> kill_by_;  // per aircraft: the neighbour that shot it down
    const scenery::MunitionLibrary* munitions_ = nullptr;
    OpportunityRun opp_;          // targets of opportunity and the passes flown (roadmap B6)
    std::uint64_t opp_seed_ = 0;  // the passes' effect draws (keyed: em::Stream::Opportunity)
    int pass_fires_ = 0;

    // When an aircraft releases its load (docs/air_war/05_EXECUTION.md "release"). Rockets, missiles, guns, a weapon not
    // known and a recce's camera: within `scenario.release_capture_m` of its release point. A load that falls goes where
    // the aircraft's state throws it (weapon_flight.hpp), so it is released where the throw from here best meets the aim
    // ahead along its track (the aim within the capture of its line: a flight's aircraft fly their formation's slots
    // apart and aim at one point): at the step where the throw comes to reach the aim (the
    // aim's distance ahead over the throw crosses 1), or, where it never quite does, at the step after the two came
    // closest. The window for it is the attack run: where the plan puts the release point over the target (level,
    // laydown: a throw short of it is where the bombs go), its farthest throw (in a vacuum) and kReleaseMarginM more;
    // for a toss or a dive, from the point the attack starts (the pull-up, the roll-in: data/gameplay/air_war.json's
    // delivery.*); for a pop-up, from its apex (planner.hpp MainRoute: half way between the pull-up and the release
    // point), and only once it is past the top of its climb and going down (its path angle at or below the horizontal):
    // a pop-up attack rolls in and releases in its dive, never in the climb (that would be a toss); and never less than
    // the capture. At the latest it is released at its release point: within the runner's waypoint capture, or turning
    // away from it inside the capture (a route that turns away there).
    // (The routes' tosses level off before their release point and their dives point short of the target, so those come
    // nearest early in the attack; see docs/fx/README.md 3.1.)
    static constexpr double kReleaseMarginM = 500.0;     // sam3d
    static constexpr double kWaypointCaptureM = 500.0;   // the runner's (aircraft.hpp waypoint_capture_radius_m)
    double AttackWindow(const RaidAircraft& a, double h, const ReleaseState& st, double capture) const {
        const TuningTable& tune = d_->tuning;
        const double short_m = Dist2d(a.release_enu, a.aim_enu);  // the release point's distance short of the aim
        double start_m = -1.0;  // the attack's start, short of the aim
        if (a.delivery == Delivery::Loft) start_m = tune.Get("delivery.loft_pull_m");
        if (a.delivery == Delivery::PopUp) start_m = 0.5 * (tune.Get("delivery.popup_pull_m") + short_m);  // its apex
        if (a.delivery == Delivery::Dive) start_m = tune.Get("delivery.dive_roll_in_m");
        if (start_m >= 0.0) return std::max(capture, start_m - short_m);
        return std::max(capture, VacuumThrow(h, st.speed_mps, st.path_deg) + kReleaseMarginM);
    }
    bool Releases(const ScenarioRunner& r, const RaidAircraft& a, AircraftState& s, const Vec3& pos) {
        const double capture = d_->tuning.Get("scenario.release_capture_m");
        const double d = Dist2d(pos, a.release_enu);
        const double prev_d = s.release_d;
        s.release_d = d;
        const double prev_fit = s.release_fit;
        s.release_fit = std::numeric_limits<double>::quiet_NaN();
        const bool falls = a.role != FlightRole::Recce && !a.weapon.empty() && Falls(WeaponPathOf(a.weapon, &d_->weapons));
        if (!falls) return d < capture;
        const LocalFrame& frame = r.GetWorld().Frame();
        const std::string delivery = DeliveryId(a.delivery);
        const ReleaseState st = ReleaseStateOf(frame, pos, r.TargetVelocity(a.target_id), delivery);
        if (st.ground_mps < 1.0) return d < capture;
        const double h = frame.AltitudeOf(pos) - r.GroundHeightAt(a.aim_enu.x, a.aim_enu.y);
        if (d >= AttackWindow(a, h, st, capture)) return false;
        const bool latest = d <= kWaypointCaptureM || (d < capture && d > prev_d);
        if (a.delivery == Delivery::PopUp && st.path_deg > 0.0) return latest;  // still climbing to its apex
        const Vec3 to_aim = r.GroundEnu(a.aim_enu.x, a.aim_enu.y) - pos;
        const double along = Dot(to_aim, st.along);
        const double up = Dot(to_aim, st.up);
        const double cross = std::sqrt(std::max(0.0, to_aim.LengthSquared() - along * along - up * up));
        if (cross > capture) return latest;
        const WeaponFlight wf = WeaponFlightOf(delivery, a.weapon, h, st.speed_mps, st.path_deg, to_aim.Length(), &d_->weapons);
        if (wf.throw_m < 1.0) return latest;
        const double fit = std::log(std::max(1.0, along) / wf.throw_m);  // 0: the throw lands it on the aim
        s.release_fit = fit;
        if (std::isnan(prev_fit)) return latest;  // the first look: nothing to compare with yet
        if ((fit <= 0.0) != (prev_fit <= 0.0)) return true;  // the throw has come to reach the aim
        // A pop-up in its dive with the aim still beyond his throw holds on, down to his release point: since the climb is
        // flown as a path angle (roadmap S4) he tops out early and dives toward his release height, his throw shrinking
        // faster than the aim comes nearer, until it reaches the aim.
        if (a.delivery == Delivery::PopUp && fit > 0.0) return latest;
        if (std::fabs(fit) > std::fabs(prev_fit)) return true;  // they came closest a step ago: no nearer from here
        return latest;
    }

    // The neighbours' fire (see the header): each aircraft's pass through each zone is rolled once, as it enters.
    static constexpr double kRegimentTellsS = 90.0;  // sam3d: the neighbour reports up, the regiment passes it on
    // The fighting neighbours' kills, as the runner's fire model made them.
    void ReadNeighbourKills(ScenarioRunner& r) {
        for (const auto& k : r.NeighbourKills()) {
            for (std::size_t i = 0; i < m_.aircraft.size(); ++i) {
                if (m_.aircraft[i].target_id != k.first || !kill_by_[i].empty()) continue;
                kill_by_[i] = k.second;
                for (const RaidNeighbour& nb : m_.neighbours) {
                    if (nb.id != k.second) continue;
                    notes_.push_back(k.first + " shot down by " + nb.name);
                    r.RegimentTellsDestroyed(k.first, nb.name, kRegimentTellsS);
                }
            }
        }
    }

    std::map<std::string,double> channel_ready_;
    void Neighbours(ScenarioRunner& r) {
        ReadNeighbourKills(r);
        const auto now=r.Time();
        for (std::size_t j=0;j<m_.neighbours.size();++j) {
            const auto& nb=m_.neighbours[j];
            if (r.NeighbourFights(nb.id)) continue;
            auto& group=r.BindBattery(nb.id,nb.enu,nb.equipment);
            auto& gear=group.equipment;
            auto& ns=neighbours_[j];
            const auto& ad=nb.defence;
            const bool gun=ad.missiles<0;
            for (std::size_t i=0;i<m_.aircraft.size();++i) {
                const auto& a=m_.aircraft[i];
                auto& ps=passes_[i*m_.neighbours.size()+j];
                if (!state_[i].seen) continue;
                if (!r.TargetAlive(a.target_id)) {
                    if (ps.arrival>=0. && !gun) FxSamEnd(r,i,j,false);
                    ps.arrival=-1.;continue;
                }
                const auto& pos=state_[i].last_pos;
                const auto* plane=d_->faction.Aircraft(a.aircraft);
                const bool visual=gear.LocalGuns();
                const bool seen=visual?r.VisualGunSight(group.At(gear.NextMount()),pos):
                    !ad.radar || r.ScanBattery(group,a.target_id,pos,plane?plane->rcs_m2:3.,ad.radius_m);
                if (ps.arrival>=0.) {
                    if (now<ps.arrival) continue;
                    const bool held=ps.controller==FireUnit::none || group.Holds(ps.controller,a.target_id,now);
                    const auto shot=static_cast<std::uint64_t>(ps.arrival*1000.)+j*1000003ull+i;
                    ps.arrival=-1.;
                    const auto chance=ad.lethality*gear.CrewCondition(nb.function)*(gun?.35:.85)*(1.-Clamp01(a.evasion))*
                        (ad.radar && !visual?1.-NeighbourInterference(r,i,nb):1.);
                    const bool hit=held && rng_.Chance(Clamp01(chance)) &&
                        (ad.radar || gun || !r.FlaresDecoy(a.target_id,shot));
                    if (!gun) FxSamEnd(r,i,j,hit);
                    if (!hit) continue;
                    const bool down=r.DamageStates()?r.MissileDamage(a.target_id,true,0.,nb.name):r.DestroyTarget(a.target_id,nb.name);
                    if (down) {kill_by_[i]=nb.id;r.RegimentTellsDestroyed(a.target_id,nb.name,kRegimentTellsS);}
                    continue;
                }
                if (now<ps.next || !seen || nb.function<=.05 || !gear.Ready(ns.missiles) ||
                    (ad.max_target_mps>0. && a.speed_mps>ad.max_target_mps) ||
                    (a.profile==Profile::Low?!ad.low_cover:!ad.medium_cover)) continue;
                const auto mount=gear.NextMount();
                const auto rx=gear.Director(mount);
                const auto channel=group.Id(nb.id,rx==FireUnit::none?mount:rx);
                const double distance=(pos-group.At(mount)).Length();
                if (distance>ad.radius_m || now<channel_ready_[channel]) continue;
                ps.mount=mount;
                ps.controller=ad.radar && !gun?rx:FireUnit::none;
                const double duration=gun?1.5:std::max(.1,distance/700.);
                ps.arrival=now+duration;
                if (ps.controller!=FireUnit::none)
                    group.support_until[ps.controller]=std::max(group.support_until[ps.controller],ps.arrival);
                ps.next=channel_ready_[channel]=now+std::max(duration,gun?6.:16.);
                if (ad.radar && !visual) {ns.emitted_s+=duration;group.emissions[channel]+=duration;}
                ns.fired=true;
                Spend(ns,gear,1);
                if (gun) FxGunPass(r,i,j,duration);
                else FxSamLaunch(r,i,j,duration);
            }
        }
    }

    // Only transmitters actually present and switched on can reach a neighbouring site.
    double NeighbourInterference(ScenarioRunner& r, std::size_t i, const RaidNeighbour& nb) const {
        if (d_->legacy_package_jamming || m_.jam <= 0.0) return m_.jam;
        const auto* type = d_->faction.Aircraft(m_.aircraft[i].aircraft);
        if (!type) return 0.0;
        const auto relative = [&](std::size_t k) {
            const Vec3 pos = state_[k].last_pos;
            const double agl = r.GetWorld().Frame().AltitudeOf(pos) - r.GroundHeightAt(pos.x, pos.y);
            return AboveSite(pos, agl, nb.enu);
        };
        const Vec3 target = relative(i);
        CampaignLook search(*d_, target, false), track(*d_, target, true);
        for (std::size_t k = 0; k < m_.aircraft.size(); ++k) {
            const auto& source = m_.aircraft[k];
            if (k != i && source.role != FlightRole::Jammer) continue;
            if (!state_[k].seen || !r.TargetAlive(source.target_id)) continue;
            if (r.Em() && !r.Em()->TargetJamming(source.target_id)) continue;
            if (source.role == FlightRole::Jammer) {
                const auto* carrier = d_->faction.Aircraft(source.aircraft);
                if (carrier) search.Add(carrier->standoff_jammer_em, relative(k), 1, source.flight);
            } else {
                track.Add(type->self_jammer_em, target, 1, source.flight);
            }
        }
        return m_.jam * std::max(search.Result(type->rcs_m2).loss, track.Result(type->rcs_m2).loss);
    }

    static void Spend(NeighbourState& ns,FireUnit& gear,int n) {
        const int before=ns.missiles;
        gear.BatteryVolley(n,ns.missiles);
        ns.spent+=before-ns.missiles;
    }

    // Use the same condition ledger for direct hits and conventional bursts.
    void MountLoss(const std::string& id,const FireUnit& eq) {
        const auto apply=[&](double& condition) {
            const auto loss=eq.InService()?condition/(eq.Working()+1.):condition;
            AddDamage(id,loss);
            condition-=loss;
        };
        if (watch_sites_.count(id)) apply(m_.site_rosters.at(id).function);
        else for (auto& nb:m_.neighbours) if (nb.id==id) apply(nb.function);
    }
    void ReadEmArms(ScenarioRunner& r) {
        em_arms_fired_ = r.ArmsFired();
        const std::vector<EmSensorLink::ArmResult>& res = r.ArmResults();
        for (; em_arms_read_ < res.size(); ++em_arms_read_) {
            const EmSensorLink::ArmResult& a = res[em_arms_read_];
            if (a.hit && a.hit_what.compare(0,7,"Site b:")==0) {
                const auto vehicle=a.hit_what.substr(7);
                if (std::find(destroyed_.begin(),destroyed_.end(),vehicle)==destroyed_.end()) {
                    destroyed_.push_back(vehicle);
                    AddDamage(m_.own_object,.2);
                }
                continue;
            }
            if (a.hit && a.hit_what.compare(0,7,"Site n:")==0) {
                const auto call=a.hit_what.substr(7);
                for (auto& nb:m_.neighbours) {
                    auto& gear=nb.equipment;
                    std::size_t slot=0;
                    for (std::size_t k=0;k<gear.parts.size();++k) {
                        const auto& part=gear.parts[k];
                        if (part.role!="telar" || call!=nb.id+"/"+std::to_string(++slot) || part.disabled) continue;
                        const int before=gear.Working();
                        killed_sets_.push_back(part.id);
                        gear.Hit(k);
                        const double loss=nb.function-gear.AfterLoss(nb.function,before);
                        AddDamage(nb.id,loss);
                        nb.function-=loss;
                        break;
                    }
                }
                continue;
            }
            if (a.hit && a.hit_what.compare(0,11,"Site mount:")==0) {
                const auto id=a.hit_what.substr(11);
                if (std::find(killed_sets_.begin(),killed_sets_.end(),id)!=killed_sets_.end()) continue;
                killed_sets_.push_back(id);
                const auto parent=id.substr(0,id.find('/'));
                const auto live=r.LiveBatteries().find(parent);
                if (live!=r.LiveBatteries().end()) MountLoss(parent,live->second.equipment);
                continue;
            }
            if (a.hit && a.hit_what == "unit") {
                radar_killed_ = true;
                unit_destroyed_ = true;
                notes_.push_back(a.carrier + " ARM: hit the vehicle's radar - our vehicle is out of action");
                continue;
            }
            if (a.hit && a.hit_what == "dummy") {
                const std::string* best = nullptr;
                double best_m = 1e18;
                for (const auto& dm : m_.dummies) {
                    const double d = Dist2d(dm.second, a.burst_point);
                    if (d < best_m) {
                        best_m = d;
                        best = &dm.first;
                    }
                }
                if (best != nullptr && std::find(decoys_hit_.begin(), decoys_hit_.end(), *best) == decoys_hit_.end()) {
                    decoys_hit_.push_back(*best);
                    destroyed_.push_back(*best);
                }
                notes_.push_back(a.carrier + " ARM: a dummy position is hit");
                continue;
            }
            radar_silenced_ = true;
            notes_.push_back(a.carrier + " ARM: missed");
        }
    }

    // `at_t`: when it happened (< 0: now).
    void Log(ScenarioRunner& r, const std::string& who, const std::string& what, double at_t = -1.0) {
        r.Log().Record({at_t >= 0.0 ? at_t : r.Time(), DebriefEntry::Kind::Scenario, "enemy air", who, what});
        notes_.push_back(who + " " + what);
    }

    void AddDamage(const std::string& id, double x) {
        for (auto& e : damage_) {
            if (e.first == id) {
                e.second += x;
                return;
            }
        }
        damage_.push_back({id, x});
    }

    // The loads whose time has come by `t` land at `t`, in their order, until our vehicle is out of action.
    void LandDue(ScenarioRunner& r, double t) {
        for (Impact& imp : impacts_) {
            if (imp.done || imp.t > t) continue;
            imp.done = true;
            Explode(r, imp, imp.t);
            if (unit_destroyed_) return;
        }
    }

    // The load arrives at `at_t` (now in Step; its own time in Finish): what it hurts, and (a cruise missile's warhead
    // shown already) its WeaponImpact in the feed, set alight when it hit something.
    void Explode(ScenarioRunner& r, const Impact& imp, double at_t) {
        const bool burnt = Blast(r, imp, at_t);
        const RaidAircraft& a = m_.aircraft[static_cast<std::size_t>(imp.aircraft)];
        if (imp.opp>0 && !imp.fire.bombs) {
            if (r.FxOn()) {
                fx::Event end=FxEvent(fx::EventKind::WeaponImpact,at_t);
                end.position=end.aim=imp.where;
                end.source=a.target_id;
                end.world_id=r.TargetWorldId(a.target_id);
                end.number=imp.fire.pass.rounds;
                end.weapon=imp.fire.weapon;
                end.delivery=IsRocketPass(imp.fire)?"gentle_dive":"strafe";
                end.end=fx::BurstEnd::Ground;
                end.fire=burnt;
                r.Fx().Push(end);
            }
        } else if (!a.missile) FxImpact(r, a, imp.where, burnt, at_t);
        if (imp.opp > 0) opp_.NoteResult(imp.fire, blast_kills_, blast_what_);  // the pilots' claims from what it did
    }
    int blast_kills_ = 0;
    std::string blast_what_;

    // A dive-bombing pass released its load at what it found (roadmap S4): it falls from here (weapon_flight.hpp) and
    // lands about the aim by the dive's circular error (delivery.cep_dive_m, by eye at night times its factor), drawn by
    // keys; what it hurts is the bridge's Blast when it lands.
    void BombsFired(ScenarioRunner& r, const OpportunityRun::Fire& f) {
        const TuningTable& tune = d_->tuning;
        const RaidAircraft& a = m_.aircraft[f.aircraft];
        AircraftState& s = state_[f.aircraft];
        s.released = true;  // its load is gone (owed to its target or not)
        r.NoteReleased(a.target_id);
        const int n = ++pass_fires_;
        const AircraftType* type = d_->faction.Aircraft(a.aircraft);
        const bool night_eye = m_.night && (type == nullptr || !type->night);
        const double cep = tune.Get("delivery.cep_dive_m") * (night_eye ? tune.Get("delivery.night_visual_factor") : 1.0);
        const double u1 = OppDraw(opp_seed_, f.aircraft, static_cast<std::uint64_t>(n), 42, 0);
        const double u2 = OppDraw(opp_seed_, f.aircraft, static_cast<std::uint64_t>(n), 43, 0);
        const double miss = cep * std::sqrt(-std::log(std::max(1e-12, 1.0 - u1)) / std::log(2.0));  // half within the CEP
        Impact imp;
        imp.aircraft = static_cast<int>(f.aircraft);
        imp.cep=cep;
        imp.opp = n;
        imp.fire = f;
        imp.where = Vec3{f.aim.x + std::cos(6.283185307179586 * u2) * miss, f.aim.y + std::sin(6.283185307179586 * u2) * miss, 0.0};
        const Vec3 pos = r.TargetPosition(a.target_id);
        const Vec3 vel = r.TargetVelocity(a.target_id);
        const Vec3 ground = r.GroundEnu(imp.where.x, imp.where.y);
        const std::string delivery = DeliveryId(Delivery::Dive);
        const ReleaseState st = ReleaseStateOf(r.GetWorld().Frame(), pos, vel, delivery);
        const double agl = r.GetWorld().Frame().AltitudeOf(pos) - r.GroundHeightAt(imp.where.x, imp.where.y);
        const double fall = WeaponFlightOf(delivery, f.weapon, agl, st.speed_mps, st.path_deg, (ground - pos).Length(), &d_->weapons).time_s;
        imp.t = r.Time() + (fall > 0.0 ? fall : tune.Get("scenario.weapon_fall_s"));
        impacts_.push_back(imp);
        FxRelease(r, a, pos, vel, ground, imp.t);
        Log(r, a.target_id, "dive-bombs what it found");
    }

    // What the load hurts; true if it hit something (a vehicle, an object; not a near miss or a dummy).
    // Keep the runner's firing roster and the played outcome in step. A radar
    // company can be present in the scenario without being a firing neighbour.
    template<class Chance>
    int StrikeSite(ScenarioRunner& r,ObjectState& site,const Vec3& at,double radius,double effect,
                   Chance&& chance,const std::string& source,double when,const SurfacePattern& pattern) {
        auto station=std::find_if(m_.neighbours.begin(),m_.neighbours.end(),[&](const auto& n){return n.id==site.id;});
        auto& condition=station==m_.neighbours.end()?site.function:station->function;
        const bool separate=r.NeighbourFights(site.id);
        auto& roster=watch_sites_.count(site.id)?r.BindExistingBattery(site.id).equipment:
            station==m_.neighbours.end()?site.equipment:separate?station->equipment:
            r.BindBattery(site.id,site.pos,station->equipment).equipment;
        const int working=roster.Working();
        const auto losses=SiteBurst(roster,site.pos,at,radius,effect*site.LossShare(),chance,&pattern);
        if (losses.empty()) return 0;
        const double after=roster.AfterLoss(condition,working);
        if (condition>after) AddDamage(site.id,condition-after);
        condition=after;
        if (separate) r.SetRoster(site.id,roster,false);
        for (const auto& id:losses) {
            disabled_parts_.push_back(id);
            for (const auto& part:roster.parts) if (part.id==id) {
                if (part.repair.grade==RepairGrade::Minor) minor_parts_.push_back(id);
                if (part.repair.grade==RepairGrade::Heavy) heavy_parts_.push_back(id);
            }
            Log(r,source,"Disabled "+id,when);
        }
        return static_cast<int>(losses.size());
    }

    bool Blast(ScenarioRunner& r, const Impact& imp, double at_t) {
        const TuningTable& tune = d_->tuning;
        const RaidAircraft& a = m_.aircraft[static_cast<std::size_t>(imp.aircraft)];
        // A dive-bombing pass's load (roadmap S4) draws by keys of its own (em::Stream::Opportunity), so the bridge's own
        // stream falls as without it; a release draws on the bridge's stream as before.
        int draw = 0;
        const auto chance = [&](double p) {
            if (imp.opp <= 0) return rng_.Chance(p);
            return OppDraw(opp_seed_, static_cast<std::size_t>(imp.aircraft), static_cast<std::uint64_t>(imp.opp), 44, static_cast<std::uint64_t>(draw++)) < p;
        };
        blast_kills_ = 0;
        blast_what_.clear();
        const bool pass=imp.opp>0 && !imp.fire.bombs;
        const auto& id=a.missile?a.aircraft:imp.opp>0?imp.fire.weapon:a.weapon;
        const auto* store=d_->Weapon(id);
        const auto* type=d_->faction.Aircraft(a.aircraft);
        // Hand-authored scenarios can still have an untyped load.
        WeaponDef fallback;
        if (!store) {
            fallback.footprint_m=tune.Get("scenario.bomb_lethal_m")*(a.helicopter?.6:1.);
            fallback.reliability=1.;
            for (auto& effect:fallback.effect)
                effect=tune.Get(a.helicopter?"scenario.rocket_pk_vehicle":"scenario.bomb_pk_vehicle");
            if (pass) fallback.pass=imp.fire.pass;
        }
        const auto& weapon=store?*store:fallback;
        const SurfacePattern pattern{weapon,tune,imp.direction,pass,imp.fire.under_fire,m_.night && (!type || !type->night)};
        if (!imp.opp || imp.fire.contact<0) delivered_=true;
        const auto note=[&](const std::string& what,int count=1) {
            if (blast_what_.empty()) blast_what_=what;
            blast_kills_+=count;
            hit_something_=true;
        };
        const std::string label=pass?(IsRocketPass(imp.fire)?"rockets":"guns"):a.missile?"warhead":"bombs";
        // One visual release per load. The strikes and fuze checks are per
        // store. A strafe or rocket salvo is already a whole pass.
        const int count=pass || a.missile || !store?1:std::max(1,a.weapons);
        for (int n=0;n<count;++n) {
            Vec3 where=imp.where;
            if (n && imp.cep>0.) {
                if (!imp.opp) where=SiteFall(a.aim_enu,imp.cep,rng_);
                else {
                    const auto u=[&](int key){return OppDraw(opp_seed_,imp.fire.aircraft,imp.opp,key,n);};
                    const double miss=imp.cep*std::sqrt(-std::log(std::max(1e-12,1.-u(42)))/std::log(2.));
                    const double angle=6.283185307179586*u(43);
                    where=imp.fire.aim+Vec3{miss*std::cos(angle),miss*std::sin(angle),0.};
                }
            }
            if (a.missile?!imp.cruise_armed:!chance(WeaponReliability(weapon,imp.opp?Delivery::Dive:a.delivery))) {
                Log(r,a.target_id,label+": "+id+" dud",at_t);
                continue;
            }
            const auto hits=[&](const Vec3& at,TargetClass cls,double exposure=1.,bool moving=false) {
                const double p=pattern.ChanceAt(cls,pattern.Separation(where,at),moving)*exposure;
                return p>0. && chance(Clamp01(p));
            };
            // Crew shock is separate from the per-vehicle traffic rolls.
            r.FieldImpact(where,pattern.Radius(TargetClass::Soft),false);
            if (!unit_destroyed_ && hits(m_.own_enu,TargetClass::Light,r.VehicleLossShare(m_.own_enu))) {
                unit_destroyed_=true;
                AddDamage(m_.own_object,.25);
                note(m_.own_object);
                Log(r,a.target_id,label+": our vehicle is hit and out of action",at_t);
            }
            for (const auto& v:m_.battery) {
                if (!hits(v.second,TargetClass::Light,r.VehicleLossShare(v.second)) ||
                    !r.StrikeBatteryVehicle(v.first,a.target_id,id)) continue;
                note(v.first);
                AddDamage(m_.own_object,v.first=="PU-12"?.15:.2);
                Log(r,a.target_id,label+": vehicle "+v.first+" of the battery is hit",at_t);
            }
            for (const auto& dm:m_.dummies) {
                if (std::find(decoys_hit_.begin(),decoys_hit_.end(),dm.first)!=decoys_hit_.end() ||
                    !hits(dm.second,TargetClass::Soft)) continue;
                decoys_hit_.push_back(dm.first);
                destroyed_.push_back(dm.first);
                Log(r,a.target_id,label+": a dummy position is destroyed",at_t);
            }
            for (const auto& item:r.LineGround()) {
                if (!item.active || !hits(item.at,TargetClass::Soft,1.,item.moving)) continue;
                r.FieldImpact(item.at,1.);
                note(item.owner);
            }
            if (const auto* roads=r.Nav()) {
                std::vector<std::string> struck;
                for (const auto& mv:roads->GetMovers().All()) {
                    if (mv.state==nav::MoverState::Waiting || mv.state==nav::MoverState::BrokenDown || mv.route.path.empty() ||
                        (mv.state==nav::MoverState::Arrived && !mv.IsHull()) || (mv.ground_war && !mv.AirTarget())) continue;
                    const auto point=nav::PointAlong(mv.route,mv.IsHull()?nav::DisplayArc(mv):mv.arc_m);
                    const auto cls=mv.kind=="combat_vehicle"?TargetClass::Armour:TargetClass::Soft;
                    if (hits({point.east_m,point.north_m,0.},cls,1.,mv.state==nav::MoverState::Moving)) struck.push_back(mv.id);
                }
                for (const auto& mover:struck) if (r.StrikeMover(mover,a.target_id)) note("mover:"+mover);
            }
            for (auto& entry:m_.site_rosters) {
                auto& site=entry.second;
                if (Dist2d(where,site.pos)>pattern.Radius(TargetClass::Soft)+2000.) continue;
                const int losses=StrikeSite(r,site,where,weapon.footprint_m,1.,chance,a.target_id,at_t,pattern);
                if (losses) note(site.id,losses);
            }
            for (const auto& ob:m_.objects) {
                if (m_.site_rosters.count(ob.first)) continue;
                const auto* def=d_->theatre.Find(ob.first);
                const auto profile=def?d_->TargetOf(*def):TargetProfileDef{};
                if (!hits(ob.second,profile.target_class)) continue;
                note(ob.first);
                AddDamage(ob.first,1./std::max(1,profile.aim_points));
                Log(r,a.target_id,label+": "+(def?def->name:ob.first)+" hit",at_t);
            }
        }
        if (!blast_kills_) Log(r,a.target_id,label+": no effective hit",at_t);
        return blast_kills_>0;
    }

    // A burst is committed at release. Resolve against positions at arrival.
    void PassFired(ScenarioRunner& r, const OpportunityRun::Fire& f) {
        if (f.bombs) {
            BombsFired(r, f);
            return;
        }
        const auto& a=m_.aircraft[f.aircraft];
        auto& s=state_[f.aircraft];
        if (f.first_planned && !s.released) {
            s.released=true;
            r.NoteReleased(a.target_id);
        }
        if (f.contact<0) delivered_=true;
        Impact imp;
        imp.opp=++pass_fires_;
        imp.aircraft=static_cast<int>(f.aircraft);
        imp.fire=f;
        imp.where=f.aim;
        imp.direction=f.aim-r.TargetPosition(a.target_id);
        imp.t=r.Time()+imp.direction.Length()/(IsRocketPass(f)?kFxRocketMps:kFxRoundMps);
        impacts_.push_back(imp);
        FxPass(r,a,f);
    }
    // Rockets (a salvo of a few) or a gun (a burst of many rounds).
    bool IsRocketPass(const OpportunityRun::Fire& f) const {
        const WeaponDef* w = d_->Weapon(f.weapon);
        return w && w->kind == "rockets";
    }

    // The outcome's opportunity records, with the theatre object each report or claim is taken to be about (the nearest of
    // our vehicle, a dummy or an object within kClaimMatchM of where he believed it: the enemy cannot tell a dummy from a
    // battery), and a note of each act for the journal.
    static constexpr double kClaimMatchM = 1500.0;  // sam3d
    void OpportunityRecords(PackageOutcome& o) {
        for (PackageOutcome::OpportunityRecord rec : opp_.Records()) {
            const Vec3 at{rec.east_m, rec.north_m, 0.0};
            double best = kClaimMatchM;
            const auto consider = [&](const Vec3& p, const std::string& id) {
                const double dist = Dist2d(p, at);
                if (dist < best) {
                    best = dist;
                    rec.object = id;
                }
            };
            if (rec.believed == "battery" || rec.believed == "vehicles") {
                consider(m_.own_enu, m_.own_object);
                for (const auto& dm : m_.dummies) consider(dm.second, dm.first);
            }
            for (const auto& ob : m_.objects) consider(ob.second, ob.first);
            const std::string callsign = rec.flight >= 0 && static_cast<std::size_t>(rec.flight) < m_.flight_ids.size() &&
                                                 !m_.flight_ids[static_cast<std::size_t>(rec.flight)].empty()
                                             ? m_.flight_ids[static_cast<std::size_t>(rec.flight)]
                                             : std::string("a flight");
            if (rec.passes > 0) {
                notes_.push_back(callsign + " attacked a " + rec.believed + " it found (" + std::to_string(rec.passes) + " pass" +
                                 (rec.passes > 1 ? "es" : "") + "), claims " + std::to_string(rec.claimed));
            } else if (rec.act == "report") {
                notes_.push_back(callsign + " reported a " + rec.believed + (rec.reported_in_flight ? " in flight" : " at the debrief"));
            }
            o.opportunities.push_back(rec);
        }
    }

    // A pass in the feed: its burst or salvo leaving the aircraft, and landing at the aim.
    void FxPass(ScenarioRunner& r, const RaidAircraft& a, const OpportunityRun::Fire& f) {
        if (!r.FxOn()) return;
        const Vec3 pos = r.TargetPosition(a.target_id);
        const Vec3 vel = r.TargetVelocity(a.target_id);
        const bool rockets = IsRocketPass(f);
        const double arrive = r.Time() + (f.aim - pos).Length() / (rockets ? kFxRocketMps : kFxRoundMps);
        fx::Event e = FxEvent(fx::EventKind::WeaponRelease, r.Time());
        e.position = pos;
        e.velocity = vel;
        e.aim = f.aim;
        e.end_t_s = arrive;
        e.source = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = f.pass.rounds;
        e.weapon = f.weapon;
        e.delivery = rockets ? "gentle_dive" : "strafe";
        r.Fx().Push(e);
    }
    static constexpr double kFxRoundMps = 1000.0;   // sam3d: a cannon round's mean speed to the aim
    static constexpr double kFxRocketMps = 600.0;   // sam3d: a rocket's

    // ---- The presentation feed (fx/events.hpp): pushed into the runner's feed, never read back. Draws from fx_rng_.
    static constexpr unsigned kFxSeed = 0xB41D6Eu;     // sam3d: the presentation generator's seed, after the bridge's
    static constexpr double kFxSamFlightS = 20.0;      // a neighbour's missile shown flying at most this long (sam3d)
    static constexpr double kFxRailsM = 3.5;           // its launcher's rails above the ground (sam3d)
    static constexpr double kFxSamLaunchSpeedMps = 30.0;  // off the rails, for the drawing (sam3d)
    static constexpr double kFxHitOffsetM = 5.0;       // a hit's burst within the warhead's reach (sam3d)
    static constexpr double kFxPastMinM = 500.0;       // a missile that missed flies on this far past its target (sam3d)
    static constexpr double kFxPastMaxM = 2000.0;
    static constexpr double kFxPastMps = 500.0;
    static constexpr double kFxArmWideMinM = 30.0;     // an ARM that missed or lost the radar bursts this far wide (sam3d)
    static constexpr double kFxArmWideMaxM = 80.0;
    static constexpr double kFxRadarUpM = 4.0;         // our radar's antenna above the ground (sam3d)

    double FxDraw() { return static_cast<double>(fx_rng_()) / 4294967296.0; }
    double FxBetween(double lo, double hi) { return lo + (hi - lo) * FxDraw(); }
    static fx::Event FxEvent(fx::EventKind kind, double t) {
        fx::Event e;
        e.kind = kind;
        e.t_s = t;
        e.end_t_s = t;
        return e;
    }
    // weapons.json's name for a delivery ("" for none).
    static std::string DeliveryId(Delivery d) { return d == Delivery::Count ? std::string() : std::string(DeliveryName(d)); }
    // The aircraft's speed over the ground now (its type's cruise speed if it has none), never under 1 m/s.
    static double FxSpeed(const ScenarioRunner& r, const RaidAircraft& a) {
        const double v = r.TargetVelocity(a.target_id).HorizontalLength();
        return std::max(1.0, v > 1.0 ? v : a.speed_mps);
    }
    // A neighbour's site on the ground, and its missile's rails.
    Vec3 FxSite(const ScenarioRunner& r,std::size_t i,std::size_t j,std::string* owner=nullptr) const {
        const auto& nb=m_.neighbours[j];
        const auto k=passes_[i*m_.neighbours.size()+j].mount;
        if (owner) *owner=k<nb.equipment.parts.size()?nb.equipment.parts[k].id:nb.id;
        const auto pos=nb.equipment.Place(nb.enu,k);
        return r.GroundEnu(pos.x,pos.y);
    }
    // A point lo..hi m from `at` over the ground, on the ground.
    Vec3 FxWide(const ScenarioRunner& r, const Vec3& at, double lo, double hi) {
        const double ang = FxBetween(0.0, kTwoPi);
        const double d = FxBetween(lo, hi);
        return r.GroundEnu(at.x + std::cos(ang) * d, at.y + std::sin(ang) * d);
    }

    void FxCruiseImpact(ScenarioRunner& r, const RaidAircraft& a, const Vec3& pos, const Vec3& where, bool armed) {
        if (!r.FxOn()) return;
        fx::Event e = FxEvent(fx::EventKind::CruiseImpact, r.Time());
        e.position = pos;
        e.velocity = r.TargetVelocity(a.target_id);
        e.aim = r.GroundEnu(where.x, where.y);
        e.source = a.target_id;
        e.target = m_.own_object;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = 1;
        e.weapon = a.aircraft;
        e.fire = armed;
        r.Fx().Push(e);
    }

    void FxRelease(ScenarioRunner& r, const RaidAircraft& a, const Vec3& pos, const Vec3& vel, const Vec3& ground, double impact_t) {
        if (!r.FxOn()) return;
        fx::Event e = FxEvent(fx::EventKind::WeaponRelease, r.Time());
        e.position = pos;
        e.velocity = vel;
        e.aim = ground;
        e.end_t_s = impact_t;
        e.source = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = ReleaseVisualCount(d_->Weapon(a.weapon), a.weapons);
        e.weapon = a.weapon;
        e.delivery = DeliveryId(a.delivery);
        r.Fx().Push(e);
    }

    // At `at_t`: now in Step, the load's own time when it lands after the session (Finish).
    void FxImpact(ScenarioRunner& r, const RaidAircraft& a, const Vec3& where, bool burnt, double at_t) {
        if (!r.FxOn()) return;
        fx::Event e = FxEvent(fx::EventKind::WeaponImpact, at_t);
        e.position = e.aim = r.GroundEnu(where.x, where.y);
        e.source = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = ReleaseVisualCount(d_->Weapon(a.weapon), a.weapons);
        e.weapon = a.weapon;
        e.delivery = DeliveryId(a.delivery);
        e.end = fx::BurstEnd::Ground;
        e.fire = burnt;
        r.Fx().Push(e);
    }

    // Our radar's antenna, over the ground where the vehicle stands (ENU z is not up far from the origin).
    static Vec3 FxRadar(const ScenarioRunner& r) {
        const Vec3 unit = r.UnitPosition();
        return r.GroundEnu(unit.x, unit.y) + Vec3{0.0, 0.0, kFxRadarUpM};
    }
    // The bridge's ARM model: its launch at our radar, and its burst (on the radar, or wide of it).
    void FxArmLaunch(ScenarioRunner& r, const RaidAircraft& a, const Vec3& pos, const Arm& arm) {
        if (!r.FxOn()) return;
        fx::Event e = FxEvent(fx::EventKind::ArmLaunch, r.Time());
        e.position = pos;
        e.velocity = r.TargetVelocity(a.target_id);
        e.aim=arm.site.empty()?FxRadar(r):arm.point;
        e.end_t_s=arm.t;
        e.source = a.target_id;
        e.target=arm.site.empty()?m_.own_object:arm.source;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = 1;
        e.weapon = arm.fit.empty()?a.arm_weapon:arm.fit;
        r.Fx().Push(e);
    }
    void FxArmBurst(ScenarioRunner& r, const RaidAircraft& a, bool hit,const Arm* arm=nullptr) {
        if (!r.FxOn()) return;
        fx::Event e = FxEvent(fx::EventKind::ArmBurst, r.Time());
        e.position=e.aim=hit?(arm && !arm->site.empty()?arm->point:FxRadar(r)):FxWide(r,arm && !arm->site.empty()?arm->point:r.UnitPosition(),kFxArmWideMinM,kFxArmWideMaxM);
        e.end = hit ? fx::BurstEnd::Hit : fx::BurstEnd::Ground;
        e.source = a.target_id;
        e.target=arm && !arm->site.empty()?arm->source:m_.own_object;
        e.number = 1;
        e.weapon = arm && !arm->fit.empty()?arm->fit:a.arm_weapon;
        r.Fx().Push(e);
    }

    // A gun neighbour's pass at an aircraft: from now for `pass_s`, the rounds its guns fire in it. Rounds a minute, the
    // site's guns as one stream, as the game draws them: the munitions library's rate_rpm for the system's round when the
    // bridge has the library (SetMunitions), else the same figures as data/scenery/munitions.json's rounds (wiki_guns,
    // the mount's cyclic rate; the game's drawing breaks it into bursts): the ZSU-23-4 3400 (its four barrels), the
    // ZU-23-2 2000 (two), the S-60 120, the KS-30 12; other AAA as the ZU-23, which the theatres' "aaa" sites are
    // (theatre_pannonia.json: "ZU-23 guns at the Kesmark bridges").
    double GunRoundsPerMin(const std::string& system) const {
        if (munitions_ != nullptr) {
            const scenery::MunitionSpec* m = munitions_->Resolve(system);
            if (m != nullptr && m->IsRound() && m->rate_rpm > 0.0) return m->rate_rpm;
        }
        if (system == "zsu234") return 3400.0;
        if (system == "s60") return 120.0;
        if (system == "ks30") return 12.0;
        return 2000.0;  // zu23, aaa
    }
    // With the guns' tables (AirWarData::aaa, data/gameplay/aaa.json; roadmap S4) the pass is shown as the testbed's
    // guns fire (aaa.hpp): its fire control's errors drawn for the pass, a contact gun's GunPass carrying them, a
    // time-fuzed gun's shells fired one by one at the aircraft as it flies on and bursting where the fuze puts them
    // (FlakBurst, exact: no offset of the picture's own). What the pass does stays its chance per pass (Engage); these
    // are the presentation's own draws (fx_rng_).
    void FxGunPass(ScenarioRunner& r, std::size_t i, std::size_t j, double pass_s) {
        if (!r.FxOn()) return;
        const RaidAircraft& a = m_.aircraft[i];
        const RaidNeighbour& nb = m_.neighbours[j];
        const GunDef* g = d_->aaa.Gun(nb.defence.system);
        const FireControlDef* fc = g != nullptr ? d_->aaa.Control(g->fire_control) : nullptr;
        GunShow show;
        if (g != nullptr) {
            show.aircraft = i;
            show.neighbour = j;
            show.start_s = show.next_group_s = r.Time();
            show.end_s = r.Time() + std::max(0.0, pass_s);
            show.errors = fc != nullptr ? DrawPassErrors(*fc, r.TargetVelocity(a.target_id), m_.night, fx_rng_) : PassErrors{};
            if (g->time_fuze) {
                gun_shows_.push_back(show);
                FxGunShows(r);
                return;
            }
        }
        fx::Event e = FxEvent(fx::EventKind::GunPass, r.Time());
        if (g != nullptr) {
            e.aim_across_rad = show.errors.across_rad;
            e.aim_up_rad = show.errors.up_rad;
            e.range_share = show.errors.range_share;
            e.lead_error = show.errors.velocity_mps;
            e.correction_per_s = fc != nullptr ? fc->correction_per_s : 0.0;
            e.spread_mrad = g->dispersion_mrad;
        }
        e.position = FxSite(r,i,j,&e.source);
        e.aim = r.TargetPosition(a.target_id);
        e.end_t_s = r.Time() + std::max(0.0, pass_s);
        e.target = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = static_cast<int>(std::lround(GunRoundsPerMin(nb.defence.system) / 60.0 * std::max(0.0, pass_s)));
        e.weapon = nb.defence.system;
        r.Fx().Push(e);
    }

    // A time-fuzed gun's pass shown shell by shell (roadmap S4): each group due by now aimed where the fire control
    // predicts the aircraft (its errors as corrected so far), each shell's burst where its fuze puts it (aaa.hpp).
    struct GunShow {
        std::size_t aircraft = 0;
        std::size_t neighbour = 0;
        double start_s = 0.0;
        double end_s = 0.0;
        double next_group_s = 0.0;
        double rounds_due = 0.0;
        PassErrors errors;
    };
    std::vector<GunShow> gun_shows_;
    static constexpr double kGunMuzzleUpM = 2.0;  // the guns' muzzles over the ground (as the runner's and the picture's)
    void FxGunShows(ScenarioRunner& r) {
        for (std::size_t k = 0; k < gun_shows_.size();) {
            GunShow& s = gun_shows_[k];
            const RaidAircraft& a = m_.aircraft[s.aircraft];
            const RaidNeighbour& nb = m_.neighbours[s.neighbour];
            const GunDef* g = d_->aaa.Gun(nb.defence.system);
            const int wid = r.TargetWorldId(a.target_id);
            if (g == nullptr || !r.TargetAlive(a.target_id) || s.next_group_s >= s.end_s || !r.FxOn()) {
                gun_shows_.erase(gun_shows_.begin() + static_cast<std::ptrdiff_t>(k));
                continue;
            }
            const FireControlDef* fc = d_->aaa.Control(g->fire_control);
            const Vec3 pos = r.TargetPosition(a.target_id);
            const Vec3 vel = r.TargetVelocity(a.target_id);
            const Vec3 muzzle = FxSite(r,s.aircraft,s.neighbour) + Vec3{0.0, 0.0, kGunMuzzleUpM};
            while (s.next_group_s <= r.Time() + 1e-9 && s.next_group_s < s.end_s) {
                const double fired_s = s.next_group_s;
                s.rounds_due += g->rate_rpm / 60.0 * g->group_s;
                s.next_group_s += g->group_s;
                const int n = static_cast<int>(std::floor(s.rounds_due + 1e-9));
                if (n <= 0) continue;
                s.rounds_due -= n;
                const PassErrors e = fc != nullptr ? Corrected(s.errors, *fc, fired_s - s.start_s) : PassErrors{};
                const GunAim aim = AimGun(*g, muzzle, pos - vel * (r.Time() - fired_s), vel, e);
                for (int q = 0; q < n; ++q) {
                    const ShellBurst b = TimeShellBurst(*g, muzzle, aim, fx_rng_);
                    fx::Event ev = FxEvent(fx::EventKind::FlakBurst, fired_s);
                    ev.end_t_s = fired_s + b.after_s;
                    ev.position = muzzle;
                    ev.velocity = b.dir * g->muzzle_mps;
                    ev.aim = b.position;
                    FxSite(r,s.aircraft,s.neighbour,&ev.source);
                    ev.target = a.target_id;
                    ev.world_id = wid;
                    ev.weapon = nb.defence.system;
                    r.Fx().Push(ev);
                }
            }
            ++k;
        }
    }

    // A missile neighbour's round: SamLaunch from its site toward the aircraft, SamEnd where it bursts. Both carry the
    // aircraft's World id, so the game follows it (fx/events.hpp).
    void FxSamLaunch(ScenarioRunner& r, std::size_t i, std::size_t j, double flight_s) {
        if (!r.FxOn()) return;
        const RaidAircraft& a = m_.aircraft[i];
        const RaidNeighbour& nb = m_.neighbours[j];
        fx::Event e = FxEvent(fx::EventKind::SamLaunch, r.Time());
        e.position = FxSite(r,i,j,&e.source) + Vec3{0.0, 0.0, kFxRailsM};
        e.aim = state_[i].last_pos;
        const Vec3 to = e.aim - e.position;
        const double el = Clamp(ElevationOf(to), DegToRad(20.0), DegToRad(60.0));  // a launcher's elevation (sam3d)
        e.velocity = DirectionFromAzEl(AzimuthOf(to), el) * kFxSamLaunchSpeedMps;
        e.end_t_s = r.Time() + std::max(0.0, flight_s);
        e.target = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = 1;
        e.weapon = nb.defence.system;
        r.Fx().Push(e);
    }
    // ... at the aircraft where the bridge last saw it (this step's place while it flies, its last once it is gone).
    void FxSamEnd(ScenarioRunner& r, std::size_t i, std::size_t j, bool hit) {
        if (!r.FxOn()) return;
        const RaidAircraft& a = m_.aircraft[i];
        const RaidNeighbour& nb = m_.neighbours[j];
        fx::Event e = FxEvent(fx::EventKind::SamEnd, r.Time());
        e.position = FxSite(r,i,j,&e.source) + Vec3{0.0, 0.0, kFxRailsM};
        const Vec3 at = state_[i].last_pos;
        e.target = a.target_id;
        e.world_id = r.TargetWorldId(a.target_id);
        e.number = 1;
        e.weapon = nb.defence.system;
        if (hit) {
            e.end = fx::BurstEnd::Hit;
            const double az = FxBetween(0.0, kTwoPi);
            const double elev = std::asin(FxBetween(-1.0, 1.0));
            e.aim = at + DirectionFromAzEl(az, elev) * FxBetween(0.0, kFxHitOffsetM);
        } else {  // it flies on past the aircraft and destroys itself
            e.end = fx::BurstEnd::SelfDestruct;
            Vec3 dir = at - e.position;
            dir = dir.LengthSquared() > 1.0 ? dir.Normalized() : Vec3{0.0, 0.0, 1.0};
            const double past = FxBetween(kFxPastMinM, kFxPastMaxM);
            e.aim = at + dir * past;
            e.velocity = dir * kFxPastMps;
            e.end_t_s = r.Time() + past / kFxPastMps;
        }
        r.Fx().Push(e);
    }
    // As the pass goes on: the round leaves its site when the aircraft is far enough in, and bursts at the hit (the
    // hit itself is the bridge's: Neighbours), or where a hit would have been for a miss, or as the aircraft leaves.
};

}  // namespace airwar
}  // namespace simcore
