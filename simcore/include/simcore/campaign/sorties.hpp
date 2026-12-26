// Continuous campaign flight line. At patrol handoff the runner owns the aircraft's
// motion and combat. Outside that window the flight line supplies its Unreal pose.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "simcore/air_war/campaign.hpp"
#include "simcore/campaign/air_staff.hpp"
#include "simcore/campaign/remote_crew.hpp"
#include "simcore/scenario_runner.hpp"

namespace simcore::campaign {
class FlightLine {
    using P = SortiePhase;
    using Event = airwar::LineEvent;
    using Duty = airwar::Airframe::Duty;
    AirStaff staff_;
    double next_dispatch_s_ = 0.;
    bool inventory_ = false;
    struct Field {
        std::size_t object;
        Vec3 centre, axis, right;
        double end, stand;
        std::string type;
        bool support;
        int capacity = 8, shelters = 0;
        bool rotary_only = false;
        Vec3 At(double x, double y = 0.) const { return centre + axis*x + right*y; }
    };
    struct Runtime {
        std::string receiver;
        Field field;
        double orbit_s=2400.;
        bool racetrack=true;
        bool queued = false, joined = false;
        std::size_t shots = 0;
        bool engage = true, external = false, launch = false;
        std::string regiment, why, track;
        AirOrder pending=AirOrder::Reserve;
        Vec3 point;
    };
    std::vector<Field> fields_;
    std::vector<std::size_t> sequence_;
    std::vector<Runtime> runtime_;
    std::vector<Sortie> planes_, passes_;

    static void Assign(Runtime& rt, const Field& new_field) {
        const auto role = rt.field.support;
        const auto type = rt.field.type;
        rt.field = new_field;
        rt.field.type = type;
        rt.field.support = role;
    }
    static double Stand(const Field& f, int bay) {
        // Bays alternate left and right from the centre of the paved line.
        return f.stand*(bay%2 ? 1. : -1.)*(1.+2.*(bay/2));
    }
    static bool Open(const airwar::AirCampaign& war, const Field& f, const std::string& type) {
        const auto& o = war.Truth()[f.object];
        return (!f.rotary_only || airwar::RunwayFor(type)==airwar::RunwayClass::Rotary) &&
               airwar::Accepts(o.function,o.overrun,airwar::RunwayFor(type));
    }
    // Reserve a free stand at the closest compatible base. A divert changes
    // the turnaround location, never the tail number, aircraft type or task.
    const Field* Alternate(const Sortie& s, const Runtime& rt, const airwar::AirCampaign& war, bool planned, int* stand=nullptr) const {
        const Field* best = nullptr;
        double distance = 1e30;
        int bay = -1;
        for (const auto& field : fields_) {
            if (!Open(war,field,rt.field.type) || (!inventory_ && field.rotary_only)) continue;
            if (field.object == rt.field.object) continue;
            double d = Range(s.position,field.centre);
            if (inventory_) {
                const auto& rear=war.Supply().Rear();
                const auto& ac=rear.Fleet()[static_cast<std::size_t>(s.fleet)];
                if (!rear.CanUse(field.object,ac,war.Truth())) continue;
                const auto& stock=rear.Node(field.object).stock;
                const bool shortfall=stock[airwar::JetKg]<ac.tank_kg || !stock[airwar::Parts] ||
                    (ac.NeedsLoad() && !stock[airwar::AirLoads]);
                const bool unsafe=staff_.Danger(field.centre) || staff_.UnsafeLeg(s.position,field.centre);
                if (planned && (shortfall || unsafe || war.Truth()[field.object].function<1.)) continue;
                if (!planned && !s.emergency && d>(s.fuel*4200.-180.)*200.) continue;
                if (!s.emergency) d+=(shortfall ? 40000. : 0.)+(unsafe ? 80000. : 0.);
            }
            if (d >= distance) continue;
            const auto& name = war.Data().theatre.objects[field.object].id;
            for (int k=0; k<field.capacity; ++k) {
                bool vacant = true;
                for (const auto& other : planes_) {
                    if (other.field == name && other.bay == k && other.phase != P::Lost) vacant = false;
                }
                if (!vacant) continue;
                best = &field;
                bay = k;
                distance = d;
                break;
            }
        }
        if (stand) *stand=bay;
        return best;
    }
    bool Divert(Sortie& s,Runtime& rt,airwar::AirCampaign& war,bool planned=false) {
        int bay=-1;
        const auto* best=Alternate(s,rt,war,planned,&bay);
        if (!best) return false;
        if (inventory_ && !war.LineAction(s.fleet,Event::Divert,static_cast<int>(best->object))) return false;
        Assign(rt,*best);
        s.field = war.Data().theatre.objects[best->object].id;
        s.bay = bay;
        Begin(s,P::Return);
        return true;
    }
    static bool Flying(P p) { return p == P::Patrol || p == P::Intercept || p == P::Support; }
    static bool Busy(P p) {
        return p == P::TaxiOut || p == P::Takeoff || p == P::Final || p == P::Emergency ||
               p == P::Rollout || p == P::TaxiIn;
    }
    static Vec3 Ground(const ScenarioRunner& r, Vec3 p, double agl = 0.) {
        const auto& w = r.GetWorld();
        return GroundPointInFrame(w.Frame(), p.x, p.y, w.GetTerrain().HeightAt(p.x,p.y) + 1.8 + agl);
    }
    static double Range(Vec3 a, Vec3 b) { return std::hypot(a.x-b.x,a.y-b.y); }
    static void Begin(Sortie& s, P p) {
        s.phase = p;
        s.entry = s.position;
        s.elapsed = 0.;
    }
    static Vec3 Circle(const Field& f, Vec3 start, double turns, double radius) {
        const double a = turns * 2. * kPi;
        return start + f.axis*(radius*std::sin(a)) + f.right*(radius*(1.-std::cos(a)));
    }
    static Vec3 Taxi(const Field& f, double x, double t, bool inbound) {
        const double end = inbound ? f.end : -f.end;
        const double run = std::abs(end-x);
        const double distance = std::clamp((inbound ? 225.+run-t*10. : t*10.), 0., 225.+run);
        if (distance < 45.) return f.At(x,225.-distance);
        if (distance < 45.+run) return f.At(x+std::copysign(distance-45.,end-x),180.);
        return f.At(end,225.+run-distance);
    }
    // Continuous steering in session ENU. The limits here are game tuning.
    // The velocity sent to the simulation and the visible bank both come from
    // this turn. Sampling ahead lets a climbing flight anticipate rising ground.
    static bool Steer(const ScenarioRunner& r, Sortie& s, Vec3 goal, double cruise,
                      double clearance, bool rotary, double dt) {
        const double distance=Range(s.position,goal);
        const double speed=s.velocity.HorizontalLength();
        const double bearing=std::atan2(goal.x-s.position.x,goal.y-s.position.y);
        const double error=std::remainder(bearing-s.heading,kTwoPi);
        const double rate=rotary ? .21 : std::min(.10,7.5/std::max(1.,speed));
        // With a close fix inside the turn circle, extend before turning back.
        // Otherwise a fast aircraft can circle a short leg indefinitely.
        const double radius=speed/rate;
        const bool extend=!rotary && distance>260. && distance<2.*radius*std::abs(std::sin(error));
        const double turn=extend ? 0. : std::clamp(error,-rate*dt,rate*dt);
        s.heading=std::remainder(s.heading+turn,kTwoPi);
        const double bank=std::clamp(std::atan2(speed*turn/dt,kStandardGravity),-.68,.68);
        s.bank_rad+=std::clamp(bank-s.bank_rad,-.3*dt,.3*dt);
        const Vec3 dir{std::sin(s.heading),std::cos(s.heading),0.};
        const double target=rotary ? std::min(cruise,std::sqrt(4.*distance)) :
                            std::min(cruise,std::sqrt(85.*85.+4.*distance));
        const double step=(speed+std::clamp(target-speed,-3.*dt,2.*dt))*dt;
        const Vec3 prev=s.position;
        // A helicopter can brake to a hover. Fixed wing flies through the fix.
        const bool arrived=distance<=std::max(step,rotary ? 2. : 260.);
        const Vec3 next=arrived && rotary ? goal : prev+dir*step;
        const double z=Ground(r,next,clearance).z;
        const double ahead=Ground(r,next+dir*std::min(distance,12.*speed),clearance).z;
        const double climb=(rotary ? 6. : 16.)*dt;
        s.position={next.x,next.y,std::max(z-clearance+50.,prev.z+std::clamp(std::max(z,ahead)-prev.z,-climb,climb))};
        s.velocity=(s.position-prev)/dt;
        return arrived;
    }
    static void Direct(Sortie& s) {
        s.route.bypass=false;
        s.route.review_s=0.;
    }
    // The report board changes on the duty cycle. Re-check it without resetting
    // the actual aircraft position or interrupting the current turn.
    bool Review(Sortie& s, Vec3 goal, double dt) const {
        s.route.review_s-=dt;
        if (s.route.review_s>0.) return true;
        s.route.review_s=2.;
        return staff_.Route(s.position,goal,s.route);
    }
    // Dombas sends an inspection party to the damaged strip. The engineers and
    // material load still travel by road. A rotorcraft uses the apron, never the runway.
    void Shuttle(ScenarioRunner& r, const airwar::AirCampaign& war, Sortie& s, const Field& home, double dt) {
        const auto& truth = war.Truth();
        const double t = s.elapsed += dt;
        const Vec3 prev = s.position;
        const auto& station = truth[home.object].id;
        const bool returning = s.field == station;
        if (s.phase == P::Ready) {
            if (truth[home.object].overrun) return;
            const Field* choice = nullptr;
            for (const auto& f : fields_) {
                const auto& a = truth[f.object];
                if (staff_.Danger(f.centre) || f.object == home.object || a.function >= 1. || !airwar::Accepts(a.function,a.overrun,airwar::RunwayClass::Rotary)) continue;
                if (!choice || truth[choice->object].function > a.function) choice = &f;
            }
            if (!choice) return;
            s.field = truth[choice->object].id;
            s.task = choice->At(100.,330.);
            ++s.launches;
            Begin(s,P::Lift);
            return;
        }
        if (s.phase == P::Refuel) {
            if (!inventory_ && !truth[home.object].overrun) s.fuel = std::min(1.,s.fuel+dt/600.);
            if (t >= 3600. && s.fuel >= 1.) Begin(s,P::Ready);
        } else if (s.phase == P::Unload) {
            if (t >= 120.) {
                s.field = station;
                s.task = home.At(Stand(home,s.bay),225.);
                Begin(s,P::Lift);
            }
        } else {
            s.fuel = std::max(0.,s.fuel-dt/9500.);
            if (s.fuel <= 0.) { Begin(s,P::Lost); return; }
            const int idx = war.Data().theatre.IndexOf(s.field);
            if (idx < 0 || truth[static_cast<std::size_t>(idx)].overrun) {
                if (!returning) { s.field = station; s.task = home.At(Stand(home,s.bay),225.); Begin(s,P::Ferry); }
                else s.velocity = {};
                return;
            }
            if (s.phase == P::Lift) {
                s.position = Ground(r,s.entry,std::min(150.,t*5.));
                if (t >= 30.) Begin(s,P::Ferry);
            } else if (s.phase == P::Ferry) {
                if ((!Review(s,s.task,dt) || staff_.Danger(s.task) || s.emergency ||
                     s.fuel*9500.<Range(s.position,home.centre)/60.+180.) && !returning) {
                    s.field=station;
                    s.task=home.At(Stand(home,s.bay),225.);
                    s.reason="Recall inspection";
                    Direct(s);
                    return;
                }
                if (s.route.bypass) s.reason="Avoid reported traffic";
                else s.reason=returning ? "Return inspection" : "Inspect damaged strip";
                if (Steer(r,s,s.route.bypass ? s.route.waypoint : s.task,60.,150.,true,dt)) {
                    if (!s.route.bypass) Begin(s,P::Descend);
                    Direct(s);
                }
                return;
            } else if (s.phase == P::Descend) {
                s.position = s.entry+(Ground(r,s.task)-s.entry)*std::min(1.,t/30.);
                s.bank_rad=0.;
                if (t >= 30.) Begin(s,returning ? P::Refuel : P::Unload);
            }
        }
        s.velocity = (s.position-prev)/dt;
        if (std::hypot(s.velocity.x,s.velocity.y) > .1) s.heading = std::atan2(s.velocity.x,s.velocity.y);
    }
    static void EnterSky(ScenarioRunner& r, Sortie& s, Runtime& rt) {
        const Field& f = rt.field;
        ScenarioTarget t;
        t.id = s.Flight();
        t.name = t.id;
        t.type = "Air+FixedWing";
        t.model = f.type;
        t.rwr=rt.receiver;
        t.target_class = f.support ? "strike" : "fighter";
        t.friendly = t.iff_table = true;
        t.rcs_m2 = 3.;
        t.bottom_m = 1.5;
        t.size_m = 10.;
        t.speed_mps = 200.;
        t.max_turn_rate_rad_s = DegToRad(10.);
        t.start = s.position;
        t.appear_at_s = r.Time();
        const Vec3 offset = f.right*(int(s.wing)*220.) - f.axis*(int(s.wing)*180.);
        const auto wp = [&](Vec3 v) {
            t.waypoints.push_back(GroundPointInFrame(r.GetWorld().Frame(),v.x,v.y,f.support ? 1600. : 3000.));
        };
        if (f.support) {
            wp(s.task+offset);
            wp(s.task+offset+f.axis*5000.);
        } else if (rt.racetrack) {
            const auto inbound=s.task-f.centre;
            const double distance=inbound.HorizontalLength();
            const auto axis=distance>1.?Vec3{-inbound.y/distance,inbound.x/distance,0.}:f.right;
            const double leg=std::clamp(.5*distance,18000.,46000.);
            for (double m=0.;m<=t.speed_mps*(rt.orbit_s+60.);m+=3000.)
                wp(s.task+offset+airwar::PatrolTrack(m,axis,leg));
        } else {
            for (int k = 0; k < 80; ++k) wp(Circle(f,s.task+offset,k/8.,9000.));
        }
        wp(f.At(-f.end-10000.));
        rt.queued = r.AddTargets({t},"flight line");
        if (!rt.queued) Begin(s,P::Return);
    }
    static void SupportPass(ScenarioRunner& r, Sortie& s, const Aircraft& a, bool rockets=false) {
        s.stores = 0.;
        s.support_store=rockets?"s5":"fab250";
        if (!r.FxOn()) return;
        fx::Event ev;
        ev.kind = fx::EventKind::WeaponRelease;
        ev.t_s = r.Time();
        ev.position = a.position;
        ev.velocity = a.velocity;
        ev.aim = Ground(r,s.task);
        ev.end_t_s = ev.t_s + 4.;
        ev.source = s.Flight();
        ev.world_id = a.id;
        ev.number = 1;
        ev.weapon = s.support_store;
        ev.delivery = rockets ? "rockets" : "level";
        r.Fx().Push(ev);
        ev.kind = fx::EventKind::WeaponImpact;
        ev.t_s = ev.end_t_s;
        ev.position = ev.aim;
        r.Fx().Push(ev);
    }
    // A receiver is detached from patrol only after a safe tanker orbit exists.
    // A single hose has a reciprocal booking. Both ends can independently abort.
    Sortie* Peer(const Sortie& s) {
        if (s.mate<0 || s.mate==s.fleet || static_cast<std::size_t>(s.mate)>=planes_.size()) return nullptr;
        auto& other=planes_[static_cast<std::size_t>(s.mate)];
        return other.mate==s.fleet && other.kit!=s.kit && other.phase==P::Ferry && !other.emergency ? &other : nullptr;
    }
    void Disconnect(Sortie& s) {
        auto* peer=Peer(s);
        if (peer) peer->mate=-1;
        s.mate=-1;
        s.link_s=0.;
        if (s.kit) {
            s.link=LinkStage::None;
            if (!s.emergency) s.reason="Tanker recovering";
            Begin(s,P::Return);
        } else {
            s.link=LinkStage::Breakaway;
            s.entry=s.position;
            // Leave the tanker clear ahead. A normal breakaway lasts twelve
            // seconds before either pilot resumes independent tasking.
            s.orbit=Vec3{std::sin(s.heading-.10),std::cos(s.heading-.10),-.02};
            if (peer && peer->kit) peer->orbit_clear_s=12.;
        }
    }
    static Vec3 HosePoint(const Sortie& tanker) {
        return tanker.position-Vec3{std::sin(tanker.heading)*39.,std::cos(tanker.heading)*39.,4.};
    }
    bool RequestFuel(ScenarioRunner& r, Sortie& s, Runtime& rt) {
        if (!inventory_ || rt.field.type!="mig23ml" || s.phase!=P::Patrol || s.stores<1. ||
            s.fuel>.61 || s.fuel<.38 || s.received_kg || s.leg || s.emergency) return false;
        for (auto& donor : planes_) {
            if (!donor.kit || donor.link!=LinkStage::Orbit || donor.mate>=0 || donor.orbit_clear_s>0. || donor.fuel<.65 ||
                donor.emergency || Range(s.position,donor.position)>55000. || staff_.UnsafeLeg(s.position,donor.position)) continue;
            donor.mate=s.fleet;
            s.mate=donor.fleet;
            r.RecoverFlight(s.Flight());
            rt.joined=rt.queued=false;
            s.leg++;
            s.link=LinkStage::Join;
            s.link_s=0.;
            s.reason="Rendezvous "+donor.Tail();
            Begin(s,P::Ferry);
            return true;
        }
        return false;
    }
    void Refuelling(ScenarioRunner& r,airwar::AirCampaign& war,Sortie& s,Runtime& rt,double dt) {
        const Vec3 prev=s.position;
        s.link_s+=dt;
        if (s.kit) {
            s.orbit_clear_s=std::max(0.,s.orbit_clear_s-dt);
            if (s.emergency || s.elapsed>3000. || s.fuel<.47 || staff_.UnsafeLeg(s.position,s.orbit) ||
                staff_.Danger(s.orbit,40000.)) {
                s.reason="Recall tanker";
                Disconnect(s);
                return;
            }
            if (s.link==LinkStage::Transit) {
                const Vec3 gate=s.orbit+Vec3{0.,9000.,0.};
                const double u=std::min(1.,s.link_s*135./std::max(1.,Range(s.entry,gate)));
                s.position=s.entry+(gate-s.entry)*u;
                if (u>=1.) { s.link=LinkStage::Orbit; s.link_s=0.; }
            } else {
                const double angle=s.link_s*135./9000.;
                s.position=s.orbit+Vec3{9000.*std::sin(angle),9000.*std::cos(angle),0.};
                if (s.mate>=0 && !Peer(s)) s.mate=-1;
                if (s.mate<0 && s.orbit_clear_s<=0. && (s.fuel<.65 || s.link_s>1800.)) Disconnect(s);
            }
        } else if (s.link==LinkStage::Breakaway) {
            s.position=s.entry+s.orbit*(128.*s.link_s);
            if (s.link_s>=12.) {
                s.link=LinkStage::None;
                if (s.emergency || s.received_kg<150 || s.fuel<.48 || staff_.Danger(s.position)) Begin(s,P::Return);
                else {
                    s.reason="Patrol extended";
                    Begin(s,P::Patrol);
                    EnterSky(r,s,rt);
                }
            }
        } else {
            auto* donor=Peer(s);
            if (!donor || donor->link!=LinkStage::Orbit || s.emergency || s.fuel<.29 ||
                s.link_s>480. || staff_.UnsafeLeg(s.position,donor->position)) {
                s.reason="Contact cancelled";
                Disconnect(s);
                return;
            }
            const Vec3 goal=HosePoint(*donor);
            const double distance=(goal-prev).Length();
            s.position=prev+(goal-prev)*std::min(1.,dt*230./std::max(.01,distance));
            if ((goal-s.position).Length()>.05) {
                if (s.link==LinkStage::Contact) Disconnect(s);
            } else if (s.link==LinkStage::Join) {
                s.link=LinkStage::Contact;
                s.link_s=0.;
                s.reason="Connected "+donor->Tail();
            } else if (s.link_s>=2.) {
                const auto& fleet=war.Supply().Rear().Fleet();
                const auto& a=fleet[static_cast<std::size_t>(donor->fleet)];
                const auto& b=fleet[static_cast<std::size_t>(s.fleet)];
                // Settle outstanding burn before deciding how many whole kg fit.
                for (const auto* tail : {donor,&s}) {
                    const auto& ac=fleet[static_cast<std::size_t>(tail->fleet)];
                    const int used=ac.fuel_kg-static_cast<int>(std::round(tail->fuel*ac.tank_kg));
                    if (used>0) war.LineAction(tail->fleet,Event::Burn,used);
                }
                const int kg=std::min({30,660-s.received_kg,b.tank_kg-b.fuel_kg,a.fuel_kg-a.tank_kg/2});
                if (kg<=0 || !war.LineAction(donor->fleet,Event::Offload,kg,s.fleet)) { Disconnect(s); return; }
                donor->fuel-=double(kg)/a.tank_kg;
                s.fuel=std::min(1.,s.fuel+double(kg)/b.tank_kg);
                s.received_kg+=kg;
                s.link_s-=2.;
                if (s.received_kg>=660) { s.reason="Disconnect"; Disconnect(s); }
            }
        }
        s.velocity=(s.position-prev)/dt;
        if (s.link==LinkStage::Contact && Peer(s)) s.heading=Peer(s)->heading;
        else if (s.velocity.HorizontalLength()>.1) s.heading=std::atan2(s.velocity.x,s.velocity.y);
    }
    void Fly(ScenarioRunner& r, Sortie& s, Runtime& rt) {
        if (!rt.queued) { EnterSky(r,s,rt); return; }
        const std::string id = s.Flight();
        const Aircraft* a = r.TargetAircraft(id);
        if (!a || !a->alive) {
            Begin(s,P::Lost);
            return;
        }
        s.position = a->position;
        s.velocity = a->velocity;
        const auto* fight = r.AirFight();
        if (fight && !rt.joined) rt.joined = r.JoinPatrol(id,rt.regiment.empty()?s.base:rt.regiment,rt.field.centre,rt.field.support);
        bool home = false;
        if (fight && rt.joined) {
            using M = airwar::AirFightSession::Mode;
            const M mode = fight->ModeOf(id);
            home = mode == M::Home;
            if (!rt.field.support) {
                s.phase = mode == M::Patrol ? P::Patrol : P::Intercept;
                const auto& shots = fight->Shots();
                while (rt.shots < shots.size()) {
                    if (shots[rt.shots++].shooter == id) s.stores = std::max(0.,s.stores-.25);
                }
            }
        }
        const auto* damage = r.TargetDamage(id);
        if (damage && (damage->abort || damage->fuel_leak || damage->fire)) s.emergency = true;
        if (rt.field.support && !staff_.UnsafeLeg(s.position,s.task) && !s.emergency && !home && s.stores > 0. && Range(s.position,s.task)<1200.) {
            SupportPass(r,s,*a);
            passes_.push_back(s);
            home = true;
        }
        if (!home && !s.emergency && RequestFuel(r,s,rt)) return;
        if (rt.field.support && staff_.UnsafeLeg(s.position,s.task)) { s.reason="Support recalled"; home=true; }
        const double reserve = (Range(s.position,rt.field.centre)/200.+360.)/4200.;
        if (home || s.emergency || s.fuel <= std::max(.28,reserve) || s.elapsed >= rt.orbit_s || s.stores <= 0.) {
            r.RecoverFlight(id);
            rt.joined = rt.queued = false;
            Begin(s,P::Return);
        }
    }
    const Field* FindField(std::size_t object) const {
        for (const auto& f : fields_) if (object == f.object) return &f;
        return nullptr;
    }
    // One review allocates patrol, ground alert, support and tanker slots. Taxi
    // and relief already under way count against the same command budget.
    void Roster(ScenarioRunner& r, airwar::AirCampaign& war, const Vec3* support, double now_h) {
        const auto& rear = war.Supply().Rear();
        const auto& rules = war.Data().own_air;
        const auto& shares = war.FighterShares();
        const auto& front = war.FrontLine();
        const auto& map = r.GetWorld().Frame();
        // FighterShares is the last allocation received by the duty officer.
        // Use the fixed planning line, never live enemy formation coordinates.
        std::vector<std::pair<Vec3,double>> zones;
        if (!front.Empty() && shares.size()==front.SectorCount()) {
            const LocalFrame theatre(war.Data().theatre.origin);
            for (std::size_t k=0;k<shares.size();++k) {
                const auto& sector=front.Sector(k);
                const double along=.5*(sector.from_m+sector.to_m);
                const Vec3 mark=front.PointAt(along)+front.InwardNormal(along)*(rules.alert_inside_min_km*1000.);
                zones.emplace_back(map.GeodeticToEnu(theatre.EnuToGeodetic(mark)),shares[k]);
            }
        }
        staff_.Update(rules,r.DutyPicture(),r.Time());
        const double hour = std::fmod(now_h+war.Data().theatre.start_hour,24.);
        const bool night = hour < rules.duty.night_to_h || hour >= rules.duty.night_from_h;
        int conversions = 0, tankers = 0, scramble = 0, airborne = 0;
        bool inspect = false, needs_tanker = false;
        Vec3 station;
        double last_support_h=-1.;
        std::map<std::string,int> active, alert;
        std::map<std::size_t,int> leaving;
        std::set<std::string> stations;
        std::vector<Vec3> held;
        std::map<std::string,std::size_t> choice;
        std::map<std::string,double> scores;
        for (const auto& f : fields_) {
            const auto& o = war.Truth()[f.object];
            if (!f.rotary_only && !o.overrun && o.function < 1. && !staff_.Danger(f.centre)) inspect = true;
        }
        for (const auto& ac : rear.Fleet()) if (ac.tanker) ++conversions;
        for (auto& s : planes_) {
            const auto& ac = rear.Fleet()[static_cast<std::size_t>(s.fleet)];
            if (conversions < 2 && ac.type=="an26" && !ac.tanker && war.LineAction(s.fleet,Event::Convert)) ++conversions;
            s.kit = ac.tanker;
            if (ac.interceptor && rear.Dispatchable(war.Data(),ac,war.Truth())) {
                const auto& stock=rear.Node(ac.field).stock;
                if (stock[airwar::Parts]>=2 && stock[airwar::JetKg]>=2*ac.tank_kg && stock[airwar::AirLoads]>=2)
                    stations.insert(ac.regiment);
            }
            if (s.order==AirOrder::Support) last_support_h=std::max(last_support_h,s.assigned_h);
            if (!ac.local || s.phase==P::Lost) continue;
            if (s.order == AirOrder::Disperse) { ++leaving[ac.Flying() ? ac.origin : ac.field]; continue; }
            if (ac.tanker) {
                if ((s.phase>=P::TaxiOut && s.phase<=P::Form) || s.phase==P::Ferry) ++tankers;
                continue;
            }
            if (ac.type=="mi8") { ++active[ac.regiment]; continue; }
            if (s.phase<P::TaxiOut || (s.phase>P::Support && s.link==LinkStage::None)) continue;
            if (s.order==AirOrder::Scramble) { ++scramble; ++alert[ac.regiment]; }
            if (ac.interceptor) ++airborne;
            if (ac.Probe() && !s.leg && !s.emergency && s.received_kg==0 && s.stores>=1. && s.fuel>.4) {
                station = s.task;
                needs_tanker = true;
            }
            // Allow a relief pair time to taxi and climb before its predecessor recalls.
            if (s.phase==P::Patrol && (s.elapsed>rules.alert_orbit_s-540. || s.fuel<.38)) continue;
            if (s.order==AirOrder::Patrol) held.push_back(s.task);
            ++active[ac.regiment];
        }
        const int demand = std::min(rules.gci.channels,staff_.Groups()*rules.duty.pairs_per_group);
        for (std::size_t i=0;i<planes_.size();++i) {
            auto& rt = runtime_[i];
            rt.launch = false;
            auto& s = planes_[i];
            const auto& ac = rear.Fleet()[static_cast<std::size_t>(s.fleet)];
            const auto& f = rt.field;
            if (s.phase!=P::Ready || !rear.Dispatchable(war.Data(),ac,war.Truth()) || ac.field!=f.object) continue;
            const auto& stock = rear.Node(ac.field).stock;
            const bool thin = stock[airwar::Parts]<2 || stock[airwar::JetKg]<2*ac.tank_kg ||
                              (ac.NeedsLoad() && stock[airwar::AirLoads]<2);
            const bool danger = staff_.Danger(f.centre);
            const int n = active[ac.regiment];
            Vec3 point = (f.centre+r.Def().unit_position)*.5;
            AirOrder order = AirOrder::Reserve;
            std::string why, key = ac.regiment;
            const double taxi_s = (225.+f.end+Stand(f,s.bay))/10.+std::sqrt(2.*f.end/2.5);
            const bool cold = ac.available_h>now_h;
            if (ac.interceptor && scramble<2*demand && airborne < 2*rules.gci.channels &&
                staff_.Alert(rules,f.centre,r.Time(),taxi_s,alert[ac.regiment]/2,night,point)) {
                order = AirOrder::Scramble;
                why = "GCI alert, groups " + std::to_string(staff_.Groups());
                key = "alert";
            } else if ((danger || thin || war.Truth()[ac.field].function<.8) && ac.interceptor &&
                       !cold && leaving[ac.field]<2 && !staff_.Danger(f.centre,8000.) && Alternate(s,rt,war,true)) {
                order = AirOrder::Disperse;
                key = "disperse";
                why = danger ? "Threat near base" : thin ? "Low station stocks" : "Runway at risk";
            } else if (!thin && !danger) {
                if (ac.tanker && needs_tanker && !tankers && !staff_.UnsafeLeg(f.centre,station)) {
                    order = AirOrder::Tanker;
                    point = station;
                    why = "Extend probe patrol";
                } else if (ac.type=="mi8" && inspect && !n) {
                    order = AirOrder::Inspect;
                    why = "Inspect damaged strip";
                } else if (rt.field.support && support && n<2 && (n || now_h-last_support_h>=.5) && !staff_.UnsafeLeg(f.centre,*support)) {
                    order = AirOrder::Support;
                    point = *support;
                    why = "Forward report";
                } else if (ac.interceptor && n<2*rules.alert_pairs && (ac.regiment!="fighter_rgt_2" || stations.size()<3) &&
                           (!night || ac.regiment=="fighter_rgt_1" || !stations.count("fighter_rgt_1") || staff_.Groups()) &&
                           (ac.regiment=="fighter_rgt_1" || r.Time()>=90. || s.launches) &&
                           airborne<2*rules.gci.channels+2) {
                    order = AirOrder::Patrol;
                    why = n ? "Join patrol" : "Sector cover";
                    double priority=0.;
                    for (std::size_t k=0;k<zones.size();++k) {
                        const auto& zone=zones[k];
                        const double distance=Range(f.centre,zone.first);
                        if (distance>88000.) continue;
                        double weight=zone.second/(1.+distance/60000.);
                        for (const auto& assigned : held) if (Range(assigned,zone.first)<15000.) weight*=.4;
                        if (weight<=priority) continue;
                        priority=weight;
                        point=zone.first;
                        why="Duty sector "+std::to_string(k+1);
                    }
                }
            }
            if (order==AirOrder::Reserve) continue;
            const double score = (order==AirOrder::Scramble ? Range(f.centre,point)/200. + taxi_s : 0.)
                                 + 500.*s.launches - (ac.Probe() && order==AirOrder::Patrol ? 100. : 0.);
            if (choice.count(key) && score>=scores[key]) continue;
            scores[key]=score;
            choice[key]=i;
            rt.pending=order;
            rt.why=why;
            rt.point=point;
            s.wing = order==AirOrder::Scramble ? alert[ac.regiment]%2!=0 : n%2!=0;
        }
        for (const auto& item : choice) {
            auto& rt = runtime_[item.second];
            if (rt.pending==AirOrder::Patrol && choice.count("alert")) continue;
            rt.launch=true;
        }
    }
    // Campaign flights have paid for the scheduled leg, including any load.
    // Adopt it once. The front office cannot land a flight that is still here.
    bool AcceptTrip(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt, double now) {
        const auto& ac=war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        const Field* src=FindField(ac.origin);
        const Field* dst=FindField(ac.field);
        const bool fresh=now-ac.departed_h < .5*(ac.until_h-ac.departed_h);
        if (!src || !dst || (!ac.guided && !war.LineAction(s.fleet,Event::Guide,fresh ? 1 : 0))) return false;
        s.crew={};
        rt.joined=false;
        rt.shots=0;
        const auto& frame=r.GetWorld().Frame();
        const auto project=[&](Vec3 point) {
            return frame.GeodeticToEnu(LocalFrame(war.Data().theatre.origin).EnuToGeodetic(point));
        };
        s.order=AirOrder::Reserve;
        s.reason=ac.duty==Duty::Ferry ? "Relocating" : ac.duty==Duty::Intercept ? "Duty intercept" :
                 ac.cargo ? "Supply lift" : "Sector support";
        s.task=ac.duty==Duty::Ferry ? dst->centre : project(ac.duty==Duty::Support ? war.Truth()[ac.receiver].pos : ac.objective);
        s.route={};
        s.route.prepaid_s=3600.*std::max(0.,ac.until_h-std::max(now,ac.departed_h));
        s.fuel=double(ac.fuel_kg)/ac.tank_kg;
        s.stores=ac.armed ? 1. : 0.;
        s.emergency=false;
        ++s.launches;
        // A campaign joined in progress has no live history. Seed its first
        // fix once, or preserve a saved aircraft's actual pose on migration.
        const double fraction=(now-ac.departed_h)/std::max(1.e-6,ac.until_h-ac.departed_h);
        if (fraction>.04 || (s.phase!=P::Ready && s.phase!=P::Refuel)) {
            const bool inbound=ac.duty==Duty::Ferry || fraction>=.5;
            s.route.leg=inbound ? RemoteLeg::Recover : RemoteLeg::Outbound;
            if (s.phase==P::Ready || s.phase==P::Refuel) {
                const auto a=inbound && ac.duty!=Duty::Ferry ? s.task : src->centre;
                const auto b=inbound ? dst->centre : s.task;
                const double u=ac.duty==Duty::Ferry ? fraction : 2.*fraction-(inbound ? 1. : 0.);
                s.position=Ground(r,a+(b-a)*std::clamp(u,0.,1.),ac.Rotary()?150.:1400.);
                s.heading=std::atan2(b.x-a.x,b.y-a.y);
                s.velocity={std::sin(s.heading)*Cruise(ac),std::cos(s.heading)*Cruise(ac),0.};
            }
            AssignDestination(war,s,rt,ac.field);
            Begin(s,P::Ferry);
        } else {
            if (rt.field.object!=src->object) {
                AssignDestination(war,s,rt,src->object);
                s.position=Ground(r,src->At(Stand(*src,s.bay),225.));
            }
            s.field=war.Truth()[ac.origin].id;
            s.route.leg=RemoteLeg::Depart;
            Begin(s,P::Ready);
        }
        return true;
    }
    static double Cruise(const airwar::Airframe& ac) {
        if (ac.Rotary()) return 62.;
        if (ac.interceptor || ac.type=="su22m3") return 215.;
        return ac.type=="an2" ? 65. : 135.;
    }
    void AssignDestination(const airwar::AirCampaign& war, Sortie& s, Runtime& rt, std::size_t site) {
        if (rt.field.object==site) return;
        const auto* dst=FindField(site);
        if (!dst) return;
        Assign(rt,*dst);
        s.field=war.Truth()[site].id;
        for (int bay=0;bay<dst->capacity;++bay) {
            bool held=false;
            for (const auto& t : planes_) if (&t!=&s && t.field==s.field && t.bay==bay && t.phase!=P::Lost) held=true;
            if (!held) { s.bay=bay; break; }
        }
    }
    static CrewBrief Brief(const ScenarioRunner& r, const airwar::AirCampaign& war,
                           const airwar::Airframe& ac, const Sortie& s) {
        return BriefCrew(ac.type,ac.regiment,ac.duty==Duty::Ferry,ac.interceptor,
                         war.Data().faction.id=="rebels",s.slot,r.Def().seed);
    }
    // Short radio warning within the detachment. The recipient must be listening
    // and the caller must have had a working net at the time of the sighting.
    bool HeardWarning(const Sortie& s, const Runtime& rt, Vec3& point) const {
        for (std::size_t j=0;j<planes_.size();++j) {
            const auto& caller=planes_[j];
            if (&caller==&s || caller.phase!=P::Ferry || !caller.crew.called || caller.crew.report_s<=0. ||
                caller.crew.report_s>8. || caller.phase==P::Lost || runtime_[j].regiment!=rt.regiment ||
                Range(s.position,caller.crew.hazard)>26000.) continue;
            point=caller.crew.hazard;
            return true;
        }
        return false;
    }
    static bool SeeMark(const ScenarioRunner& r, const Sortie& s, Vec3 mark) {
        const auto& w=r.GetWorld();
        const auto& terrain=w.GetTerrain();
        const double alt=terrain.HeightAt(mark.x,mark.y)+2.;
        const auto point=Ground(r,mark);
        return (s.position-point).Length()<=r.Def().optics.visibility_m &&
            HasLineOfSight(terrain,s.position,w.Frame().AltitudeOf(s.position),point,alt,100.);
    }
    // One movement controller. The fighter brain supplies vectors through its
    // usual delayed controller, identification, weapons and pursuit-limit logic.
    bool FighterOrder(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt,
                      const airwar::Airframe& ac, double dt) {
        using Fight=airwar::AirFightSession;
        if (!rt.joined || !r.AirFight()) return false;
        const auto& fight=*r.AirFight();
        const auto& shots=fight.Shots();
        while (rt.shots<shots.size()) {
            if (shots[rt.shots++].shooter!=rt.track) continue;
            if (ac.armed) war.LineAction(s.fleet,Event::Expend);
            s.crew.released=true;
            s.stores=std::max(0.,s.stores-.25);
        }
        const auto mode=fight.ModeOf(rt.track);
        if (ac.duty==Duty::Ferry) {
            if (s.crew.released) {
                s.reason="Transfer · self-defence";
            }
            return false;
        }
        if (s.route.leg!=RemoteLeg::Outbound) return false;
        if (s.emergency || mode==Fight::Mode::Home || s.stores<=0.) {
            s.reason=mode==Fight::Mode::Home ? "Recalled · "+fight.WhyHome(rt.track) : "Interceptor returning";
            s.route.leg=RemoteLeg::Recover;
            s.crew.intent=CrewIntent::Withdraw;
            Direct(s);
            return false;
        }
        const auto* vector=r.LineVector(rt.track);
        if (!vector || mode==Fight::Mode::Patrol) return false;
        s.crew.intent=CrewIntent::Vector;
        s.reason=std::string("Interceptor · ")+Fight::ModeName(mode);
        const double agl=std::clamp(r.GetWorld().Frame().AltitudeOf(vector->point)-
            r.GetWorld().GetTerrain().HeightAt(vector->point.x,vector->point.y),350.,7500.);
        Steer(r,s,vector->point,vector->speed_mps>0. ? vector->speed_mps : Cruise(ac),agl,false,dt);
        Direct(s);
        return true;
    }
    // Return true when a crew command owns this step. Only a confirmed support
    // request can replace the rendezvous with an aim point. A friendly assembly
    // area, stray tracer or anonymous plot is never an attack authorization.
    bool CrewStep(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt,
                  const Vec3* request, double dt, Vec3& goal) {
        const auto& ac=war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        const CrewBrief b=Brief(r,war,ac,s);
        auto& c=s.crew;
        const bool outbound=s.route.leg==RemoteLeg::Outbound;
        if (ac.interceptor && FighterOrder(r,war,s,rt,ac,dt)) return true;
        if (outbound && s.route.leg==RemoteLeg::Recover) return true;
        // A previously resolved intercept has no second issue of missiles.
        if (outbound && ac.interceptor && !ac.armed && !rt.joined) {
            s.reason="Intercept complete";
            s.route.leg=RemoteLeg::Recover;
            Direct(s);
            return true;
        }
        const bool radio=!rt.track.empty() && r.LineRadio(rt.track);
        RemotePicture p;
        p.emergency=s.emergency || (outbound && b.strike && !ac.armed);
        if (radio) {
            p.warning=staff_.NearestReport(s.task,b.warning_m,p.hazard) || HeardWarning(s,rt,p.hazard);
            if (b.strike && request && Range(*request,s.task)<(ac.Rotary()?45000.:85000.) &&
                !staff_.Danger(*request,b.warning_m)) {
                p.aim=*request;
                p.clearance=true;
            }
        }
        p.immediate=!rt.track.empty() && CrewWarning(r.PilotPicture(rt.track),r.Time(),s.position,p.hazard);
        if (p.immediate && c.memory_s<=0. && radio) { c.called=true; c.report_s=12.; }
        if (outbound && p.clearance) goal=p.aim;
        const bool nearby=Range(s.position,goal)<(ac.Rotary()?2200.:5200.);
        const bool observation=b.role==CrewRole::Scout || b.role==CrewRole::Liaison;
        if (outbound && nearby && (observation || (b.strike && p.clearance))) p.visible=SeeMark(r,s,goal);
        const auto before=c.intent;
        const auto intent=CrewDecision(c,b,p,outbound,nearby,dt);
        if (before!=intent) Direct(s);
        if (c.report_s<=0.) c.called=false;
        if (intent==CrewIntent::Withdraw && outbound) {
            s.reason=s.emergency ? "Emergency recovery" :
                observation && c.work_s>=b.check_s ? (radio ? "Observation reported" : "Returning with observations") : b.strike ? "Support withheld" : "Mission recalled";
            s.route.leg=RemoteLeg::Recover;
            Direct(s);
            return true;
        }
        if (intent==CrewIntent::Evade || intent==CrewIntent::Wait || intent==CrewIntent::Check ||
            intent==CrewIntent::Observe) {
            const bool avoid=intent==CrewIntent::Evade || intent==CrewIntent::Wait;
            Vec3 away=s.position-c.hazard;
            away.z=0.;
            Vec3 dir{std::cos(s.heading),-std::sin(s.heading),0.};
            if (avoid && away.Length()>1.) dir=away.Normalized();
            const auto fix=s.position+dir*(ac.Rotary()?2200.:9500.);
            s.reason=intent==CrewIntent::Evade ? "Break · crew warning" :
                     intent==CrewIntent::Wait ? "Stand off · await clear route" :
                     intent==CrewIntent::Check ? (observation ? "Seeking visual contact" : "Verify support request") :
                     b.role==CrewRole::Scout ? "Reconnaissance run" : "Liaison check";
            Steer(r,s,fix,Cruise(ac)*(avoid ? 1. : .8),ac.Rotary()?140.:1300.,ac.Rotary(),dt);
            return true;
        }
        if (intent!=CrewIntent::Commit) {
            if (ac.duty==Duty::Ferry && c.released) c.intent=CrewIntent::Defend;
            return false;
        }
        s.reason=b.role==CrewRole::Gunship ? "Gunship · cleared" :
                 b.role==CrewRole::Trainer ? "Light support · cleared" : "Strike · cleared";
        if (!p.visible || Range(s.position,goal)>(ac.Rotary()?700.:1200.)) return false;
        const auto* aircraft=r.TargetAircraft(rt.track);
        if (!aircraft || !aircraft->alive || !war.LineAction(s.fleet,Event::Expend)) return false;
        c.released=true;
        s.task=c.aim;
        SupportPass(r,s,*aircraft,b.role!=CrewRole::Strike);
        passes_.push_back(s);
        s.reason="Support pass complete";
        s.route.leg=RemoteLeg::Recover;
        Direct(s);
        return true;
    }
    void RemoteFlight(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt, double dt, const Vec3* request) {
        const auto& ac=war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        const auto& f=rt.field;
        const bool rotary=ac.Rotary();
        const double x=Stand(f,s.bay);
        const bool departing=s.route.leg==RemoteLeg::Depart;
        const double t=s.elapsed+=dt;
        const auto prev=s.position;
        const bool open=Open(war,f,ac.type);
        const auto clear=[&]() {
            if (rotary) {
                for (const auto& other : planes_)
                    if (&other!=&s && other.field==s.field && other.phase==P::Lift) return false;
                return true;
            }
            for (const auto& other : planes_) {
                if (&other==&s || other.field!=s.field) continue;
                if (Busy(other.phase) || (departing && (other.phase==P::Stack || other.phase==P::Return)) ||
                    (!s.emergency && other.emergency && other.phase==P::Stack)) return false;
            }
            return true;
        };
        const auto park=[&]() {
            const int remaining=ac.fuel_kg-static_cast<int>(std::round(s.fuel*ac.tank_kg));
            if (remaining>0) war.LineAction(s.fleet,Event::Burn,remaining);
            if (!war.LineAction(s.fleet,Event::Park,static_cast<int>(f.object))) return;
            s.route={};
            s.reason="Ground service";
            s.velocity={};
            s.bank_rad=0.;
            Begin(s,P::Refuel);
        };
        if (s.phase==P::Ready) {
            if (war.Truth()[f.object].overrun) { war.LineAction(s.fleet,Event::DirectHit); Begin(s,P::Lost); return; }
            if (ac.duty==Duty::Support && ac.type=="l39" && !Brief(r,war,ac,s).strike) { park(); return; }
            if (!open || (staff_.Danger(f.centre) && t>180.)) { park(); return; }
            if (staff_.Danger(f.centre) || !clear()) { s.reason="Waiting for departure"; return; }
            s.reason=ac.cargo ? "Supply lift" : ac.duty==Duty::Ferry ? "Relocating" : "Mission departure";
            Begin(s,rotary ? P::Lift : P::TaxiOut);
            return;
        }
        if (s.phase!=P::TaxiIn && s.phase!=P::Rollout) {
            const double extra=std::max(0.,dt-s.route.prepaid_s);
            s.route.prepaid_s=std::max(0.,s.route.prepaid_s-dt);
            s.fuel=std::max(0.,s.fuel-extra/(ac.interceptor ? 4200. : 8000.));
            const int used=ac.fuel_kg-static_cast<int>(std::round(s.fuel*ac.tank_kg));
            if (used>0 && used>=ac.tank_kg/50)
                war.LineAction(s.fleet,Event::Burn,used);
            if (s.fuel<=0. && s.route.prepaid_s<=0.) {
                war.LineAction(s.fleet,Event::Exhaust);
                Begin(s,P::Lost);
                return;
            }
        }
        if (departing && war.Truth()[f.object].overrun && s.phase!=P::Climb && s.phase!=P::Lift) {
            war.LineAction(s.fleet,Event::DirectHit);
            Begin(s,P::Lost);
            return;
        }
        if (!departing && s.phase!=P::Rollout && s.phase!=P::TaxiIn) {
            const bool low=s.route.prepaid_s+s.fuel*(ac.interceptor ? 4200. : 8000.)<Range(s.position,f.centre)/Cruise(ac)+300.;
            // An outbound interceptor is answering the report. Let the
            // controller decide the intercept, then reassess danger on return.
            const bool responding=ac.duty==Duty::Intercept && s.route.leg==RemoteLeg::Outbound && ac.armed;
            if (!open || (!responding && !s.emergency && staff_.Danger(f.centre))) {
                if (Divert(s,rt,war,open)) {
                    s.reason="Diverting to "+s.field;
                    s.route.leg=RemoteLeg::Recover;
                    Direct(s);
                    Begin(s,P::Ferry);
                    return;
                }
                if (!open && (s.phase==P::Descend || s.phase==P::Final || s.phase==P::Emergency)) {
                    s.reason="Go around";
                    Direct(s);
                    Begin(s,P::Ferry);
                    return;
                }
            }
            if (low) s.emergency=true;
        }
        switch (s.phase) {
            case P::TaxiOut: {
                const double duration=(225.+f.end+x)/10.;
                if (!open || staff_.Danger(f.centre)) {
                    s.reason="Departure cancelled";
                    Begin(s,P::TaxiIn);
                    s.rejected=true;
                    s.elapsed=std::max(0.,duration-t+dt);
                    return;
                }
                s.position=Ground(r,Taxi(f,x,t,false));
                if (t>=duration) Begin(s,P::Takeoff);
                break;
            }
            case P::Takeoff:
                if (!open) {
                    Begin(s,P::Rollout);
                    s.elapsed=(1.-std::sqrt(std::max(0.,1.-2.5*(t-dt)*(t-dt)/(2.*f.end))))*4.*f.end/100.;
                    return;
                }
                s.position=Ground(r,f.At(-f.end+std::min(2.*f.end,2.5*t*t)));
                if (2.5*t*t>=2.*f.end) Begin(s,P::Climb);
                break;
            case P::Climb:
            case P::Lift:
                if (rotary) s.position=Ground(r,s.entry,std::min(150.,t*5.));
                else {
                    const double speed=std::clamp(Cruise(ac),s.velocity.HorizontalLength()-2.*dt,s.velocity.HorizontalLength()+2.*dt);
                    s.position=Ground(r,prev+f.axis*(speed*dt),std::min(t,40.)*15.);
                }
                if (t>=(rotary ? 30. : 40.)) {
                    AssignDestination(war,s,rt,ac.field);
                    s.route.leg=ac.duty==Duty::Ferry ? RemoteLeg::Recover : RemoteLeg::Outbound;
                    Begin(s,P::Ferry);
                }
                break;
            case P::Ferry:
            case P::Stack: {
                const bool outbound=s.route.leg==RemoteLeg::Outbound;
                const bool approach=s.phase==P::Stack;
                auto goal=outbound ? s.task : rotary ? f.At(x,225.) : f.At(-f.end-(approach ? 10000. : 18000.));
                const bool blocked=outbound && ac.duty==Duty::Support &&
                    (war.Truth()[ac.receiver].overrun || war.Truth()[ac.receiver].function<=.3);
                if (outbound && (blocked || s.emergency)) {
                    s.reason=blocked ? "Support withdrawn" : "Emergency recovery";
                    s.route.leg=RemoteLeg::Recover;
                    Direct(s);
                    return;
                }
                if (!approach && CrewStep(r,war,s,rt,request,dt,goal)) return;
                // Transport exclusion circles would bar the fighter from
                // reaching its assigned contact before its first vector.
                if (!(outbound && ac.duty==Duty::Intercept) && !Review(s,goal,dt)) {
                    if (outbound) {
                        s.reason="Route withdrawn";
                        s.route.leg=RemoteLeg::Recover;
                        Direct(s);
                        return;
                    }
                    if (!s.emergency && Divert(s,rt,war,true)) {
                        s.reason="Route diversion";
                        Direct(s);
                        Begin(s,P::Ferry);
                        return;
                    }
                }
                if (s.route.bypass) s.reason="Avoid reported traffic";
                else if (outbound && s.crew.intent==CrewIntent::Proceed) s.reason=ac.cargo ? "Supply lift" : ac.duty==Duty::Intercept ? "Duty intercept" : "Sector support";
                else if (s.emergency) s.reason="Emergency recovery";
                else if (s.reason=="Avoid reported traffic") s.reason="Resuming recovery";
                const auto fix=s.route.bypass ? s.route.waypoint : goal;
                const double agl=rotary ? 150. : !outbound && Range(prev,goal)<18000. ? 700. : 1500.;
                if (!Steer(r,s,fix,approach ? 100. : Cruise(ac),agl,rotary,dt)) return;
                if (s.route.bypass) { Direct(s); return; }
                Direct(s);
                if (outbound) {
                    if (ac.cargo) war.LineAction(s.fleet,Event::Deliver);
                    s.reason=ac.cargo ? "Cargo returning" : Brief(r,war,ac,s).strike ? "Support withheld" : "Task complete";
                    s.route.leg=RemoteLeg::Recover;
                } else if (!rotary && !approach) {
                    Begin(s,P::Stack);
                } else if (open && clear()) {
                    s.reason=s.emergency ? "Emergency recovery" : "Cleared to land";
                    Begin(s,rotary ? P::Descend : s.emergency ? P::Emergency : P::Final);
                } else {
                    s.reason="Holding for recovery";
                    Begin(s,P::Ferry);
                }
                return;
            }
            case P::Descend:
                s.position=s.entry+(Ground(r,f.At(x,225.))-s.entry)*std::min(1.,t/30.);
                if (t>=30.) { park(); return; }
                break;
            case P::Emergency:
            case P::Final: {
                const double u=std::min(1.,t/(s.emergency ? 80. : 100.));
                s.position=s.entry+(Ground(r,f.At(-f.end))-s.entry)*u;
                if (u>=1.) Begin(s,P::Rollout);
                break;
            }
            case P::Rollout: {
                const double u=std::min(1.,t*100./(4.*f.end));
                s.position=Ground(r,f.At(f.end*(1.-2.*(1.-u)*(1.-u))));
                if (u>=1.) Begin(s,P::TaxiIn);
                break;
            }
            case P::TaxiIn:
                s.position=Ground(r,s.rejected ? Taxi(f,x,(225.+f.end+x)/10.-t,false) : Taxi(f,x,t,true));
                if (t*10.>=225.+f.end+(s.rejected ? x : -x)) {
                    s.rejected=false;
                    park();
                    return;
                }
                break;
            default: return;
        }
        s.bank_rad=0.;
        s.velocity=(s.position-prev)/dt;
        if (s.velocity.HorizontalLength()>.1) s.heading=std::atan2(s.velocity.x,s.velocity.y);
    }
    bool Mirror(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt, double now, double dt, const Vec3* request) {
        const auto& ac=war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        if (ac.duty==Duty::Lost) {
            if (Flying(s.phase) && rt.queued) r.RecoverFlight(s.Flight());
            Begin(s,P::Lost);
            return true;
        }
        if (ac.local) return false;
        if (ac.Flying()) {
            rt.external=true;
            if (s.route.leg==RemoteLeg::None && !AcceptTrip(r,war,s,rt,now)) return true;
            RemoteFlight(r,war,s,rt,dt,request);
            return true;
        }
        if (!rt.external && ac.field==rt.field.object && ac.duty==Duty::Ready && s.phase==P::Ready) return !rt.launch;
        AssignDestination(war,s,rt,ac.field);
        s.fuel=double(ac.fuel_kg)/ac.tank_kg;
        s.stores=ac.armed ? 1. : 0.;
        rt.external=ac.duty!=Duty::Ready;
        s.position=Ground(r,rt.field.At(Stand(rt.field,s.bay),225.));
        s.velocity={};
        s.emergency=false;
        Begin(s,rt.external ? P::Refuel : P::Ready);
        return true;
    }
    // Also expose paid campaign flights, ferry legs, departures and recoveries
    // to the live fight. No aircraft gets a world target and a pilot at once.
    void Traffic(ScenarioRunner& r, airwar::AirCampaign& war, Sortie& s, Runtime& rt) {
        const auto& ac=war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        const bool visible=ac.Flying() && !Flying(s.phase) && s.phase!=P::Lost &&
            ((s.phase>=P::Climb && s.phase<=P::Emergency) || s.phase==P::Lift || s.phase==P::Descend || s.phase==P::Ferry);
        if (!visible) {
            if (!rt.track.empty()) {
                r.RecoverFlight(rt.track);
                rt.track.clear();
                if (!ac.local) rt.joined=false;
            }
            return;
        }
        const bool fighter=ac.guided && ac.interceptor && (ac.duty==Duty::Ferry || ac.duty==Duty::Intercept);
        const bool eligible=fighter && ac.armed && (ac.duty==Duty::Ferry || s.route.leg!=RemoteLeg::Recover);
        if (rt.track.empty()) {
            const auto id=s.Tail()+"/movement-"+std::to_string(r.Def().targets.size());
            if (!r.AddLineTrack(id,ac.type,s.position,ac.Rotary(),
                                ac.guided ? Brief(r,war,ac,s).skill : -1.,Cruise(ac),rt.receiver)) return;
            rt.track=id;
        }
        if (!r.SyncLineTrack(rt.track,s.position,s.velocity,eligible)) {
            war.LineAction(s.fleet,Event::DirectHit);
            Begin(s,P::Lost);
            r.RecoverFlight(rt.track);
            rt.track.clear();
            return;
        }
        if (eligible && !rt.joined && s.phase==P::Ferry && r.AirFight() && !r.AirFight()->IsOurs(rt.track)) {
            rt.joined=r.JoinPatrol(rt.track,rt.regiment,rt.field.centre,ac.duty==Duty::Ferry);
            rt.shots=r.AirFight()->Shots().size();
        }
        if (fighter && rt.joined && (s.phase!=P::Ferry ||
            (s.route.leg==RemoteLeg::Recover && ac.duty==Duty::Intercept))) r.RecallLinePilot(rt.track);
        Vec3 hazard;
        if (ac.local && s.phase==P::Ferry && (s.kit || s.order==AirOrder::Inspect ||
            s.link==LinkStage::Join || s.link==LinkStage::Contact) &&
            CrewWarning(r.PilotPicture(rt.track),r.Time(),s.position,hazard)) {
            if (s.order==AirOrder::Inspect) {
                s.field=war.Truth()[rt.field.object].id;
                s.task=rt.field.At(Stand(rt.field,s.bay),225.);
                Direct(s);
            } else Disconnect(s);
            s.reason="Crew warning · break off";
        }
        if (const auto* hit=r.TargetDamage(rt.track)) {
            if (hit->fire || hit->abort || hit->fuel_leak) {
                s.emergency=true;
                if (ac.local && !ac.Rotary() && s.link==LinkStage::None && s.phase<=P::Form) Begin(s,P::Return);
            }
        }
    }
    void Account(airwar::AirCampaign& war, Sortie& s, P before) {
        const auto& ac = war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        if (before == P::Ready && s.phase != P::Ready) {
            if (!war.LineAction(s.fleet,Event::Reserve)) {
                --s.launches;
                s.field = war.Truth()[ac.field].id;
                Begin(s,P::Ready);
                return;
            }

        }
        if (!ac.local) return;
        if (before != s.phase && (s.phase == P::Takeoff || (s.phase == P::Lift && before == P::Ready)))
            war.LineAction(s.fleet,Event::Depart);
        if (ac.Flying()) {
            const int used = ac.fuel_kg-static_cast<int>(std::round(s.fuel*ac.tank_kg));
            if (used > 0 && (used >= ac.tank_kg/20 || s.phase != before)) war.LineAction(s.fleet,Event::Burn,used);
            if (s.stores < 1. && ac.armed) war.LineAction(s.fleet,Event::Expend);
            if (s.phase == P::Rollout || s.phase == P::Refuel) war.LineAction(s.fleet,Event::Land);
        }
        if (s.phase == P::Lost) war.LineAction(s.fleet,s.fuel<=0. ? Event::Exhaust : Event::Destroy);
        if (s.phase == P::Ready && !war.LineAction(s.fleet,Event::Release)) {
            s.fuel = double(ac.fuel_kg)/ac.tank_kg;
            Begin(s,ac.fuel_kg < ac.tank_kg ? P::Refuel : P::Rearm);
        }
    }
    bool Service(airwar::AirCampaign& war,Sortie& s,double dt) {
        const auto& rear = war.Supply().Rear();
        const auto& ac = rear.Fleet()[static_cast<std::size_t>(s.fleet)];
        if (!rear.CanUse(ac.field,ac,war.Truth())) { s.reason="Station closed"; return false; }
        const auto& stock=rear.Node(ac.field).stock;
        if (!ac.inspected && !stock[airwar::Parts]) { s.reason="Awaiting parts"; return false; }
        if (s.phase==P::Refuel && ac.fuel_kg<ac.tank_kg && !stock[airwar::JetKg]) { s.reason="Awaiting fuel"; return false; }
        if (s.phase==P::Rearm && ac.NeedsLoad() && !ac.armed && !stock[airwar::AirLoads]) { s.reason="Awaiting stores"; return false; }
        s.reason="Ground service";
        if (!ac.inspected) {
            if (!war.LineAction(s.fleet,Event::Inspect)) return false;

        }
        if (s.phase == P::Refuel) {
            const int amount = std::min(ac.tank_kg-ac.fuel_kg,rear.Node(ac.field).stock[airwar::JetKg]);
            if (amount <= 0 && ac.fuel_kg < ac.tank_kg) return false;
            const double goal = std::min(1.,s.fuel+dt/(ac.Rotary()?600.:480.));
            const int kg = std::min(amount,static_cast<int>(goal*ac.tank_kg)-ac.fuel_kg);
            if (kg > 0 && (kg >= ac.tank_kg/40 || kg == amount)) {
                if (!war.LineAction(s.fleet,Event::Fill,kg)) return false;
            }
            s.fuel = std::min(goal,double(ac.fuel_kg+rear.Node(ac.field).stock[airwar::JetKg])/ac.tank_kg);
        }
        if (s.phase == P::Rearm && ac.NeedsLoad() && !ac.armed && !war.LineAction(s.fleet,Event::Arm)) return false;
        return true;
    }
public:
    Vec3 ServiceTruck(std::size_t i, const ScenarioRunner& r) const {
        const auto& s = planes_[i];
        const auto& f = runtime_[i].field;
        const double travel = std::max(0.,1.-s.elapsed/12.);
        const Vec3 p = f.At(Stand(f,s.bay)+12.,225.-45.*travel);
        return GroundPointInFrame(r.GetWorld().Frame(),p.x,p.y,r.GetWorld().GetTerrain().HeightAt(p.x,p.y));
    }
    bool Danger(Vec3 at) const { return staff_.Danger(at); }
    static bool OnApron(P phase) {
        return phase==P::Ready || phase==P::TaxiOut || phase==P::Takeoff ||
               (phase>=P::Rollout && phase<=P::Rearm) || phase==P::Unload;
    }
    void Impact(airwar::AirCampaign& war,Vec3 point,double radius) {
        if (!inventory_) return;
        for (const auto& s : planes_) {
            if (!OnApron(s.phase)) continue;
            if (Range(point,s.position)<=radius) war.LineAction(s.fleet,Event::DirectHit);
        }
    }
    const std::vector<Sortie>& Passes() const { return passes_; }
    const std::vector<Sortie>& Planes() const { return planes_; }
    const std::string& Model(std::size_t i) const { return runtime_[i].field.type; }
    bool Managed(std::size_t i) const { return !runtime_[i].external; }
    bool DrawPose(std::size_t i, const ScenarioRunner& r) const {
        const auto& s = planes_[i];
        return s.phase != P::Lost && (!Flying(s.phase) || !r.TargetAircraft(s.Flight()));
    }
    void Start(ScenarioRunner& r, const airwar::AirCampaign& war, const std::vector<Sortie>& saved) {
        inventory_ = war.Supply().Rear().On() && !war.Supply().Rear().Fleet().empty();
        next_dispatch_s_ = 0.;
        staff_=AirStaff{};
        fields_.clear();
        sequence_.clear();
        runtime_.clear();
        planes_.clear();
        if (!r.MapGround() || !war.Data().has_own_air || war.Data().tuning.Get("own_air.mode") < 1.) return;
        const auto& objects = war.Data().theatre.objects;
        for (const auto& site : r.Def().map->Def().sites) {
            if (site.kind != "airfield") continue;
            const bool support = site.id == "soltvar_airbase";
            if (!inventory_ && !support && site.id != "kecel_airbase" && site.id != "tiszavar_airbase" && site.id != "bory_airbase") continue;
            const auto it = std::find_if(objects.begin(), objects.end(), [&](const auto& o){ return o.id == site.id; });
            if (it == objects.end()) continue;
            Field f{};
            f.object = static_cast<std::size_t>(it-objects.begin());
            f.support = support;
            f.type = support ? "su22m3" : site.id == "tiszavar_airbase" ? "mig23ml" : "mig21mf";
            r.MapGround()->Link().MapToFrameEN(site.centre.east_m,site.centre.north_m,f.centre.x,f.centre.y);
            f.axis = {std::sin(site.heading_rad),std::cos(site.heading_rad),0.};
            f.right = {f.axis.y,-f.axis.x,0.};
            f.end = .45*site.runway_length_m;
            f.stand = .4*site.runway_length_m/std::max(1,site.count-1);
            if (inventory_) {
                f.capacity = war.Supply().Rear().Stands(war.Data(),f.object);
                if (f.capacity <= 0) continue;
                const auto def=war.Supply().Rear().Node(f.object).def;
                if (def>=0) f.shelters=war.Data().theatre.stores[static_cast<std::size_t>(def)].shelters;
                f.rotary_only = site.id == "dombas_heliport";
                f.stand = f.end / (f.capacity+1.);
            }
            fields_.push_back(f);
            if (inventory_) continue;
            for (int slot = 0; slot < 2; ++slot) {
                Sortie s;
                s.base = site.id;
                s.slot = s.bay = slot;
                s.wing = slot != 0;
                s.field = site.id;
                s.position = Ground(r,f.At(slot ? f.stand : -f.stand,225.));
                s.heading = site.heading_rad-kPi/2.;
                for (const auto& old : saved) if (old.base == s.base && old.slot == slot) s = old;
                planes_.push_back(s);
                runtime_.emplace_back();
                runtime_.back().field = f;
                runtime_.back().racetrack=war.Data().reactive_flights;
                runtime_.back().receiver=war.Data().sensors.FleetReceiver(f.type,war.Data().theatre.year);
            }
        }
        if (inventory_) {
            std::map<std::size_t,int> serial, parked;
            const auto& roster = war.Supply().Rear().Fleet();
            for (std::size_t k=0; k<roster.size(); ++k) {
                const auto& ac = roster[k];
                const auto* host = FindField(ac.field);
                if (!host) continue;
                Sortie s;
                s.fleet = static_cast<int>(k);
                s.base = objects[ac.home].id;
                s.slot = serial[ac.home]++;
                s.field = objects[ac.field].id;
                if (ac.duty != Duty::Lost) s.bay = parked[ac.field]++;
                s.position = Ground(r,host->At(Stand(*host,s.bay),225.));
                s.heading = std::atan2(-host->right.x,-host->right.y);
                s.fuel = double(ac.fuel_kg)/ac.tank_kg;
                s.stores = ac.armed ? 1. : 0.;
                for (const auto& old : saved) {
                    if (old.fleet == s.fleet && old.base == s.base && old.slot == s.slot) { s = old; break; }
                }
                s.kit=ac.tanker;
                if (ac.duty == Duty::Lost) s.phase = P::Lost;
                Runtime rt;
                rt.field = *host;
                // A relocation reserves the destination when dispatched, but a
                // checkpoint during taxi must restore the departure runway.
                if (s.route.leg==RemoteLeg::Depart) {
                    if (const auto* origin=FindField(ac.origin)) rt.field=*origin;
                }
                rt.external=ac.guided;
                rt.field.type = ac.type;
                rt.field.support = ac.regiment == "fb_regiment";
                rt.regiment = ac.regiment;
                rt.orbit_s=war.Data().own_air.alert_orbit_s;
                rt.racetrack=war.Data().reactive_flights;
                rt.receiver=war.Data().sensors.FleetReceiver(ac.type,war.Data().theatre.year);
                rt.engage = ac.interceptor || rt.field.support;
                planes_.push_back(s);
                runtime_.push_back(rt);
            }
            // Move transports before receivers. Both ends of the hose must
            // refer to the same instant even when their roster indices differ.
            for (bool first : {true,false}) for (std::size_t i=0;i<planes_.size();++i)
                if ((runtime_[i].field.type=="an26")==first) sequence_.push_back(i);
            if (!planes_.empty()) r.UseFlightLine();
            return;
        }
        for (std::size_t i=0; i<planes_.size(); ++i) {
            for (const auto& f : fields_) if (planes_[i].field == objects[f.object].id) Assign(runtime_[i],f);
        }
        const int heli = war.Data().theatre.IndexOf("dombas_heliport");
        if (heli >= 0 && !fields_.empty()) {
            Field f{};
            f.object = static_cast<std::size_t>(heli);
            f.type = "mi8";
            f.axis = {0.,1.,0.};
            f.right = {1.,0.,0.};
            const auto& frame = r.GetWorld().Frame();
            f.centre = frame.GeodeticToEnu(LocalFrame(war.Data().theatre.origin).EnuToGeodetic(war.Truth()[f.object].pos));
            Sortie s;
            s.base = s.field = "dombas_heliport";
            s.position = Ground(r,f.centre);
            for (const auto& old : saved) if (old.base == s.base) s = old;
            planes_.push_back(s);
            runtime_.emplace_back();
            runtime_.back().field = f;
            runtime_.back().racetrack=war.Data().reactive_flights;
            runtime_.back().receiver=war.Data().sensors.FleetReceiver(f.type,war.Data().theatre.year);
        }
        for (std::size_t i=0;i<planes_.size();++i) sequence_.push_back(i);
        if (!planes_.empty()) r.UseFlightLine();
    }
    void Step(ScenarioRunner& r, airwar::AirCampaign& war, double dt, const Vec3* support, double now_h = -1.) {
        if (inventory_ && r.Time() >= next_dispatch_s_) {
            Roster(r,war,support,now_h>=0. ? now_h : war.Now());
            next_dispatch_s_ = r.Time()+2.;
        }
        passes_.clear();
        for (const auto i : sequence_) {
            auto& s = planes_[i];
            if (s.phase == P::Lost) continue;
            auto& rt = runtime_[i];
            if (inventory_ && Mirror(r,war,s,rt,now_h >= 0. ? now_h : war.Now(),dt,support)) continue;
            const Field& f = rt.field;
            const P before = s.phase;
            if (inventory_ && (s.phase == P::Refuel || s.phase == P::Rearm || s.phase == P::Repair) &&
                !Service(war,s,dt)) continue;
            if (inventory_ && s.phase==P::Ready && rt.launch) {
                s.crew={};
                s.order=rt.pending;
                s.reason=rt.why;
                s.task=rt.point;
            }
            if (f.type == "mi8") {
                Shuttle(r,war,s,f,dt);
                if (inventory_) Account(war,s,before);
                continue;
            }
            const Sortie* partner = nullptr;
            if (inventory_) {
                if (s.phase == P::Ready || s.phase == P::Hold) {
                    for (std::size_t j=0;j<planes_.size();++j) {
                        const auto& candidate = planes_[j];
                        if (i != j && candidate.order==s.order && runtime_[j].regiment == rt.regiment && !runtime_[j].external &&
                            candidate.phase >= P::TaxiOut && candidate.phase <= P::Support) {
                            partner = &candidate;
                            break;
                        }
                    }
                }
            } else partner = &planes_[i^1u];
            const auto& mate = partner ? *partner : s;
            const bool open = Open(war,f,f.type);
            if (!open && (s.phase == P::Stack || s.phase == P::Return || s.phase == P::Final || s.phase == P::Emergency)) {
                if (Divert(s,rt,war)) continue;
                // No alternate yet. Go around to the holding fix, including after a late closure.
                if (s.phase == P::Final || s.phase == P::Emergency) Begin(s,P::Return);
            }
            if (inventory_ && s.phase==P::Return && open && !s.emergency && staff_.Danger(f.centre) && Divert(s,rt,war,true)) continue;
            bool clear = true, inbound = false;
            for (const auto& other : planes_) {
                if (&s == &other || other.field != s.field || other.base == "dombas_heliport") continue;
                if (Busy(other.phase)) clear = false;
                if (other.phase == P::Stack || other.phase == P::Return) inbound = true;
                if (other.phase == P::Stack && other.emergency && !s.emergency) clear = false;
            }
            const double x = Stand(f,s.bay);
            const double t = s.elapsed += dt;
            const Vec3 prev = s.position;
            const Vec3 gate = s.phase == P::Return || s.phase == P::Stack ? Ground(r,f.At(-f.end-10000.),700.) : Vec3{};
            const Vec3 join = s.phase >= P::Climb && s.phase <= P::Form ? Ground(r,f.At(f.end+6500.),1200.) : Vec3{};
            if ((s.phase >= P::Takeoff && s.phase <= P::Emergency) || s.link!=LinkStage::None) {
                s.fuel = std::max(0.,s.fuel-dt/(s.kit ? 8500. : 4200.));
                if (s.fuel < .12) s.emergency = true;
                if (s.fuel == 0.) { if (rt.queued) r.RecoverFlight(s.Flight()); Begin(s,P::Lost); if (inventory_) Account(war,s,before); continue; }
            }
            if (s.link!=LinkStage::None) {
                Refuelling(r,war,s,rt,dt);
                Account(war,s,before);
                continue;
            }
            if (Flying(s.phase)) {
                Fly(r,s,rt);
                if (inventory_) Account(war,s,before);
                if (std::hypot(s.velocity.x,s.velocity.y) > .1) s.heading = std::atan2(s.velocity.x,s.velocity.y);
                continue;
            }
            switch (s.phase) {
                case P::Ready:
                    if (!open || !clear || inbound || (f.support && !support)) break;
                    if (!inventory_ && s.slot && mate.field == s.field && mate.phase == P::Ready && mate.launches <= s.launches) break;
                    if (!inventory_ && mate.phase != P::Lost && mate.field == s.field && s.launches > mate.launches) break;
                    if (inventory_ && !rt.launch) break;
                    if (!inventory_) s.task = f.support ? *support : (f.centre + r.Def().unit_position)*.5;
                    s.leg=0; s.received_kg=0; s.mate=-1; s.assigned_h=now_h>=0. ? now_h : war.Now();
                    rt.launch=false;
                    if (s.wing && partner) {
                        s.task=mate.task;
                        if (inventory_) s.reason="Join "+mate.Tail();
                    }
                    ++s.launches;
                    Begin(s,P::TaxiOut);
                    break;
                case P::TaxiOut:
                    if (inventory_ && !s.rejected && ((s.order==AirOrder::Support && (!support || staff_.UnsafeLeg(f.centre,s.task))) ||
                        (s.order==AirOrder::Tanker && staff_.UnsafeLeg(f.centre,s.task)))) {
                        s.rejected=true;
                        s.reason="Route withdrawn";
                    }
                    if (!open && !s.rejected) { s.rejected = true; s.elapsed = std::max(0.,t-dt); }
                    if (s.rejected) {
                        s.elapsed = std::max(0.,s.elapsed-2.*dt);
                        s.position = Ground(r,Taxi(f,x,s.elapsed,false));
                        if (s.elapsed <= 0.) {
                            s.rejected = false;
                            --s.launches;
                            Begin(s,P::Ready);
                        }
                        break;
                    }
                    s.position = Ground(r,Taxi(f,x,t,false));
                    if (t*10. >= 225.+f.end+x && open) Begin(s,P::Takeoff);
                    break;
                case P::Takeoff:
                    if (!open) {
                        // Abort the roll and vacate at the far end.
                        s.emergency = true;
                        Begin(s,P::Rollout);
                        const double u = std::min(1.,2.5*t*t/(2.*f.end));
                        s.elapsed = (1.-std::sqrt(1.-u))*4.*f.end/100.;
                        break;
                    }
                    s.position = Ground(r,f.At(-f.end+std::min(2.*f.end,2.5*t*t)));
                    if (2.5*t*t >= 2.*f.end) Begin(s,P::Climb);
                    break;
                case P::Climb:
                    s.position = s.entry + (join-s.entry)*std::min(1.,t/40.);
                    if (t >= 40.) {
                        if (s.order==AirOrder::Tanker) {
                            s.orbit=Ground(r,s.task,2800.);
                            s.link=LinkStage::Transit;
                            s.link_s=0.;
                            Begin(s,P::Ferry);
                        } else if (s.order==AirOrder::Disperse) {
                            if (!Divert(s,rt,war,true)) Begin(s,P::Return);
                        } else Begin(s,P::Hold);
                    }
                    break;
                case P::Hold: {
                    const double turn = t/120.;
                    s.position = Circle(f,join,turn,3400.);
                    if ((partner && (mate.phase == P::Hold || mate.phase == P::Form || mate.phase == P::Lost) &&
                        (!s.wing || mate.phase != P::Hold)) || t > (s.order==AirOrder::Scramble ? 45. : 360.)) Begin(s,P::Form);
                    break;
                }
                case P::Form: {
                    const Vec3 point = join+f.axis*6000.+f.right*(int(s.wing)*220.)-f.axis*(int(s.wing)*180.);
                    s.position = s.entry+(point-s.entry)*std::min(1.,t/60.);
                    if (t >= 60.) {
                        Begin(s,f.support ? P::Support : P::Patrol);
                        EnterSky(r,s,rt);
                    }
                    break;
                }
                case P::Return: {
                    const double d = std::max(1.,Range(s.entry,gate));
                    s.position = s.entry+(gate-s.entry)*std::min(1.,t*200./d);
                    if (t*200. >= d) Begin(s,P::Stack);
                    break;
                }
                case P::Stack:
                    s.position = Circle(f,gate,t/120.,2800.);
                    if (clear && open && (t <= dt || std::fmod(t,120.) < dt)) Begin(s,s.emergency ? P::Emergency : P::Final);
                    break;
                case P::Emergency:
                case P::Final: {
                    const double u = std::min(1.,t/(s.emergency ? 80. : 100.));
                    s.position = Ground(r,f.At(-f.end-10000.*(1.-u)),700.*(1.-u));
                    if (u >= 1.) Begin(s,P::Rollout);
                    break;
                }
                case P::Rollout: {
                    const double u = std::min(1.,t*100./(4.*f.end));
                    s.position = Ground(r,f.At(f.end*(1.-2.*(1.-u)*(1.-u))));
                    if (u >= 1.) Begin(s,P::TaxiIn);
                    break;
                }
                case P::TaxiIn:
                    s.position = Ground(r,Taxi(f,x,t,true));
                    if (t*10. >= 225.+f.end-x) Begin(s,s.emergency ? P::Repair : P::Refuel);
                    break;
                case P::Repair:
                    if (open && t >= 900.) { s.emergency = false; Begin(s,P::Refuel); }
                    break;
                case P::Refuel:
                    if (!inventory_ && open) s.fuel = std::min(1.,s.fuel+dt/480.);
                    if (s.fuel >= 1.) Begin(s,P::Rearm);
                    break;
                case P::Rearm:
                    if (open) s.stores = std::min(1.,s.stores+dt/300.);
                    if (open && s.stores >= 1. && t >= 90.) Begin(s,P::Ready);
                    break;
                default: break;
            }
            if (inventory_) Account(war,s,before);
            s.velocity = (s.position-prev)/dt;
            if (std::hypot(s.velocity.x,s.velocity.y) > .1) s.heading = std::atan2(s.velocity.x,s.velocity.y);
        }
        if (inventory_) for (std::size_t i=0;i<planes_.size();++i) {
            if (planes_[i].phase!=P::Ready || !runtime_[i].track.empty()) Traffic(r,war,planes_[i],runtime_[i]);
            const auto& tail=planes_[i];
            const bool exposed=tail.phase!=P::Ready || tail.bay>=runtime_[i].field.shelters;
            r.SetLineGround(i,tail.position,exposed && OnApron(tail.phase),tail.velocity.HorizontalLength()>1.);

        }
    }
};
}  // namespace simcore::campaign
