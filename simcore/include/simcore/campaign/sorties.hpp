// Continuous campaign flight line. At patrol handoff the runner owns the aircraft's
// motion and combat. Outside that window the flight line supplies its Unreal pose.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "simcore/air_war/campaign.hpp"
#include "simcore/campaign/sortie_state.hpp"
#include "simcore/scenario_runner.hpp"

namespace simcore::campaign {
class FlightLine {
    using P = SortiePhase;
    using Event = airwar::LineEvent;
    using Duty = airwar::Airframe::Duty;
    double next_dispatch_s_ = 0.;
    bool inventory_ = false;
    struct Field {
        std::size_t object;
        Vec3 centre, axis, right;
        double end, stand;
        std::string type;
        bool support;
        int capacity = 8;
        bool rotary_only = false;
        Vec3 At(double x, double y = 0.) const { return centre + axis*x + right*y; }
    };
    struct Runtime {
        Field field;
        bool queued = false, joined = false;
        std::size_t shots = 0;
        bool engage = true, external = false, launch = false;
        std::string regiment;
    };
    std::vector<Field> fields_;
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
    bool Divert(Sortie& s, Runtime& rt, airwar::AirCampaign& war) {
        const Field* best = nullptr;
        double distance = 1e30;
        int bay = -1;
        for (const auto& field : fields_) {
            if (!Open(war,field,rt.field.type) || (!inventory_ && field.rotary_only)) continue;
            const double d = Range(s.position,field.centre);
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
                if (f.object == home.object || a.function >= 1. || !airwar::Accepts(a.function,a.overrun,airwar::RunwayClass::Rotary)) continue;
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
                const double u = std::min(1.,t*60./std::max(1.,Range(s.entry,s.task)));
                s.position = Ground(r,s.entry+(s.task-s.entry)*u,150.);
                if (u >= 1.) Begin(s,P::Descend);
            } else if (s.phase == P::Descend) {
                s.position = Ground(r,s.task,std::max(0.,150.-t*5.));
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
        } else {
            for (int k = 0; k < 80; ++k) wp(Circle(f,s.task+offset,k/8.,9000.));
        }
        wp(f.At(-f.end-10000.));
        rt.queued = r.AddTargets({t},"flight line");
        if (!rt.queued) Begin(s,P::Return);
    }
    static void SupportPass(ScenarioRunner& r, Sortie& s, const Aircraft& a) {
        s.stores = 0.;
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
        ev.weapon = "fab250";
        ev.delivery = "level";
        r.Fx().Push(ev);
        ev.kind = fx::EventKind::WeaponImpact;
        ev.t_s = ev.end_t_s;
        ev.position = ev.aim;
        r.Fx().Push(ev);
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
        if (rt.field.support && !s.emergency && !home && s.stores > 0. && Range(s.position,s.task)<1200.) {
            SupportPass(r,s,*a);
            passes_.push_back(s);
            home = true;
        }
        const double reserve = (Range(s.position,rt.field.centre)/200.+360.)/4200.;
        if (home || s.emergency || s.fuel <= std::max(.28,reserve) || s.elapsed >= 2400. || s.stores <= 0.) {
            r.RecoverFlight(id);
            rt.joined = rt.queued = false;
            Begin(s,P::Return);
        }
    }
    const Field* FindField(std::size_t object) const {
        for (const auto& f : fields_) if (object == f.object) return &f;
        return nullptr;
    }
    // Only the inventory campaign has reserve aircraft. Keep one pair per
    // fighter regiment and a single CAS section. Least-used available tails
    // relieve the returning section. Disabled fields cannot monopolise a task.
    void Roster(const airwar::AirCampaign& war, bool support) {
        const auto& rear = war.Supply().Rear();
        std::map<std::string,int> active;
        std::map<std::string,std::size_t> choice;
        bool inspect = false;
        for (const auto& f : fields_) {
            const auto& o = war.Truth()[f.object];
            if (!f.rotary_only && !o.overrun && o.function < 1.) inspect = true;
        }
        for (std::size_t i=0;i<planes_.size();++i) {
            auto& rt = runtime_[i];
            rt.launch = false;
            const auto& s = planes_[i];
            const auto& ac = rear.Fleet()[static_cast<std::size_t>(s.fleet)];
            const bool heli = ac.type == "mi8";
            if (!rt.engage && !heli) continue;
            if (ac.local && (heli || (s.phase >= P::TaxiOut && s.phase <= P::Support))) ++active[ac.regiment];
            if (s.phase != P::Ready || !rear.Dispatchable(war.Data(),ac,war.Truth()) ||
                (rt.field.support && !support) || (heli && !inspect)) continue;
            const auto it = choice.find(ac.regiment);
            if (it == choice.end() || planes_[it->second].launches > s.launches) choice[ac.regiment] = i;
        }
        for (const auto& item : choice) {
            auto& rt = runtime_[item.second];
            const int n = active[item.first];
            if (n >= (rt.engage ? 2 : 1)) continue;
            rt.launch = true;
            planes_[item.second].wing = n != 0;
        }
    }
    // Other campaign tasks retain their existing dispatch, loads and timing.
    // Project the recorded trip into the observer, including ferry destinations.
    bool Mirror(ScenarioRunner& r, const airwar::AirCampaign& war, Sortie& s, Runtime& rt, double now) {
        const auto& ac = war.Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
        if (ac.duty == Duty::Lost) {
            if (Flying(s.phase) && rt.queued) r.RecoverFlight(s.Flight());
            Begin(s,P::Lost);
            return true;
        }
        if (ac.local) return false;
        if (ac.field != rt.field.object) {
            const auto* dest = FindField(ac.field);
            if (!dest) return true;
            Assign(rt,*dest);
            s.field = war.Truth()[ac.field].id;
            for (int bay=0;bay<dest->capacity;++bay) {
                bool held = false;
                for (const auto& t : planes_) if (&t != &s && t.field == s.field && t.bay == bay && t.phase != P::Lost) held = true;
                if (!held) { s.bay = bay; break; }
            }
            rt.external = true;
        }
        s.fuel = double(ac.fuel_kg)/ac.tank_kg;
        s.stores = ac.armed ? 1. : 0.;
        if (!ac.Flying() && !rt.external && ac.duty == Duty::Ready && s.phase == P::Ready) return !rt.launch;
        const auto& dest = rt.field;
        const Vec3 stand = dest.At(Stand(dest,s.bay),225.);
        rt.external = ac.duty != Duty::Ready;
        if (!ac.Flying()) {
            s.position = Ground(r,stand);
            s.velocity = {};
            s.phase = rt.external ? P::Refuel : P::Ready;
            s.elapsed = 0.;
            return true;
        }
        const auto* origin = FindField(ac.origin);
        if (!origin) return true;
        const double duration = std::max(1.,(ac.until_h-ac.departed_h)*3600.);
        const double t = std::clamp((now-ac.departed_h)*3600.,0.,duration);
        const double u = t/duration;
        const auto& frame = r.GetWorld().Frame();
        Vec3 middle = (origin->centre+dest.centre)*.5;
        if (ac.duty == Duty::Support) middle = frame.GeodeticToEnu(LocalFrame(war.Data().theatre.origin).EnuToGeodetic(war.Truth()[ac.receiver].pos));
        if (ac.duty == Duty::Intercept) middle = frame.GeodeticToEnu(LocalFrame(war.Data().theatre.origin).EnuToGeodetic(ac.objective));
        // Sample the paid campaign trip, including its runway legs. The campaign
        // owns the departure and arrival clocks even after a mid-flight reload.
        const double x0 = Stand(*origin,s.bay%origin->capacity);
        const double x1 = Stand(dest,s.bay);
        const auto pose = [&](double v,P& phase) {
            const double height = ac.Rotary() ? 130. : 1600.;
            const auto lane = [&](Vec3 p,Vec3 q,double frac,double z) {
                return Ground(r,p+(q-p)*frac,z);
            };
            if (ac.Rotary()) {
                const auto pad = origin->At(x0,225.);
                if (v < .06) { phase=P::Lift; return Ground(r,pad,height*v/.06); }
                if (v >= .94) { phase=P::Descend; return Ground(r,stand,height*(1.-v)/.06); }
                phase=P::Ferry;
                return v < .5 ? lane(pad,middle,(v-.06)/.44,height) : lane(middle,stand,(v-.5)/.44,height);
            }
            if (v < .09) {
                phase=P::TaxiOut;
                return Ground(r,Taxi(*origin,x0,v/.09*(225.+origin->end+x0)/10.,false));
            }
            if (v < .13) {
                phase=P::Takeoff;
                const double roll=(v-.09)/.04;
                return Ground(r,origin->At(origin->end*(2.*roll*roll-1.)));
            }
            const auto climb = origin->At(origin->end+6500.);
            const auto gate = dest.At(-dest.end-10000.);
            if (v < .2) {
                phase=P::Climb;
                const double frac=(v-.13)/.07;
                return lane(origin->At(origin->end),climb,frac,height*frac);
            }
            if (v < .75) {
                phase=P::Ferry;
                return v < .475 ? lane(climb,middle,(v-.2)/.275,height) : lane(middle,gate,(v-.475)/.275,height);
            }
            if (!Open(war,dest,ac.type)) {
                phase=P::Stack;
                return Ground(r,Circle(dest,gate,(now-ac.departed_h-.75*duration/3600.)*30.,2800.),height);
            }
            if (v < .87) {
                phase=P::Final;
                const double frac=(v-.75)/.12;
                return lane(gate,dest.At(-dest.end),frac,height*(1.-frac));
            }
            if (v < .91) {
                phase=P::Rollout;
                const double roll=(.91-v)/.04;
                return Ground(r,dest.At(dest.end*(1.-2.*roll*roll)));
            }
            phase=P::TaxiIn;
            return Ground(r,Taxi(dest,x1,(v-.91)/.09*(225.+dest.end-x1)/10.,true));
        };
        const Vec3 prev = s.position;
        const double delta_s = t-s.elapsed;
        s.position = pose(u,s.phase);
        s.velocity = delta_s>0. && delta_s<5. ? (s.position-prev)/delta_s : Vec3{};
        if (s.velocity.HorizontalLength()>.1) s.heading = std::atan2(s.velocity.x,s.velocity.y);
        if (u >= 1. && s.phase != P::Stack) { s.phase=P::Refuel; s.velocity={}; }
        s.elapsed = t;
        return true;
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
        if (!rear.CanUse(ac.field,ac,war.Truth())) return false;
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
        fields_.clear();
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
                if (ac.duty == Duty::Lost) s.phase = P::Lost;
                Runtime rt;
                rt.field = *host;
                rt.field.type = ac.type;
                rt.field.support = ac.regiment == "fb_regiment";
                rt.regiment = ac.regiment;
                rt.engage = ac.interceptor || rt.field.support;
                planes_.push_back(s);
                runtime_.push_back(rt);
            }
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
        }
        if (!planes_.empty()) r.UseFlightLine();
    }
    void Step(ScenarioRunner& r, airwar::AirCampaign& war, double dt, const Vec3* support, double now_h = -1.) {
        if (inventory_ && r.Time() >= next_dispatch_s_) {
            Roster(war,support != nullptr);
            next_dispatch_s_ = r.Time()+2.;
        }
        passes_.clear();
        for (std::size_t i = 0; i < planes_.size(); ++i) {
            auto& s = planes_[i];
            if (s.phase == P::Lost) continue;
            auto& rt = runtime_[i];
            if (inventory_ && Mirror(r,war,s,rt,now_h >= 0. ? now_h : war.Now())) continue;
            const Field& f = rt.field;
            const P before = s.phase;
            if (inventory_ && (s.phase == P::Refuel || s.phase == P::Rearm || s.phase == P::Repair) &&
                !Service(war,s,dt)) continue;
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
                        if (i != j && runtime_[j].regiment == rt.regiment && !runtime_[j].external &&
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
            if (s.phase >= P::Takeoff && s.phase <= P::Emergency) {
                s.fuel = std::max(0.,s.fuel-dt/4200.);
                if (s.fuel < .12) s.emergency = true;
                if (s.fuel == 0.) { if (rt.queued) r.RecoverFlight(s.Flight()); Begin(s,P::Lost); if (inventory_) Account(war,s,before); continue; }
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
                    s.task = f.support ? *support : (f.centre + r.Def().unit_position)*.5;
                    if (s.wing && partner) s.task = mate.task;
                    ++s.launches;
                    Begin(s,P::TaxiOut);
                    break;
                case P::TaxiOut:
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
                    if (t >= 40.) Begin(s,P::Hold);
                    break;
                case P::Hold: {
                    const double turn = t/120.;
                    s.position = Circle(f,join,turn,3400.);
                    if ((partner && (mate.phase == P::Hold || mate.phase == P::Form || mate.phase == P::Lost) &&
                        (!s.wing || mate.phase != P::Hold)) || t > 360.) Begin(s,P::Form);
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
    }
};
}  // namespace simcore::campaign
