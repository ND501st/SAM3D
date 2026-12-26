// Strategic flight line. Fixed simulation ticks share the raid clock. All timings,
// radii and flow rates below are game estimates. Positions are theatre ENU metres.
#pragma once
#include "simcore/air_war/resolve.hpp"
#include "simcore/air_war/flight_picture.hpp"
#include "simcore/air_war/silent_intercept.hpp"
#include "simcore/air_war/pilot_intent.hpp"
#include "simcore/air_war/air_identity.hpp"
#include "simcore/air_war/track_association.hpp"
#include <tuple>
#include "simcore/air_war/combat_motion.hpp"
#include "simcore/air_war/unit_moves.hpp"
#include "simcore/air_war/warning_radar.hpp"
#include "simcore/ground_war/ground_war.hpp"

namespace simcore::airwar {

// Both the local sortie handoff and the strategic controller use the load
// that was expended. Do not pull an off-centre hit onto the nearest vehicle.
inline bool SupportStore(groundwar::GroundWar& ground,const AirWarData& d,const std::string& weapon,
                         Vec3 point,Vec3 direction,double h,const std::string& pilot,int sector,
                         int identified,bool friendly,ReviewObserver* sink,unsigned seed) {
    const auto* w=d.Weapon(weapon);
    if (!w) return false;
    Rng rolls(seed);
    const bool pass=w->kind=="gun" || w->kind=="rockets";
    const SurfacePattern pattern{*w,d.tuning,direction,pass};
    const auto impact=pass?point:SiteFall(point,d.tuning.Get("delivery.cep_dive_m"),rolls);
    const bool armed=rolls.Chance(w->reliability);
    bool hit=false;
    if (armed && ground.MotorPool().empty()) {
        // Older campaigns represent only the formation.
        hit=rolls.Chance(pattern.ChanceAt(TargetClass::Light,pattern.Separation(point,impact))) &&
            (friendly?ground.FriendlySupportHit(sector,identified):ground.CloseSupport(sector,identified));
    } else if (armed) {
        std::set<std::size_t> disrupted;
        for (const auto& group:ground.MotorPool()) for (const auto& v:group) {
            if (!v.Operational()) continue;
            const auto distance=pattern.Separation(impact,ground.VehiclePosition(v,h));
            const auto& formation=ground.Formations()[v.formation];
            const auto cls=v.holding<0?TargetClass::Soft:
                formation.holdings[static_cast<std::size_t>(v.holding)].tank?TargetClass::Armour:TargetClass::Light;
            const double probability=pattern.ChanceAt(cls,distance,v.moving);
            if (probability<=0. || !rolls.Chance(probability) ||
                !ground.StrikeHull(v.id,h,pilot,weapon,rolls.Uniform())) continue;
            hit=true;
            if (sink) sink->VehicleChanged(ground,v.id,h);
            if (disrupted.insert(v.formation).second) {
                const int fi=static_cast<int>(v.formation);
                if (v.enemy) ground.CloseSupport(sector,fi);
                else ground.FriendlySupportHit(sector,fi);
                if (sink) sink->SupportImpact(h,pilot,v.id,impact,!v.enemy);
            }
        }
    }
    if (sink) sink->AirDecision(h,pilot,impact,!armed?"Dud · CAS load":hit?"Hit · CAS load":"Miss · CAS load",weapon);
    return hit;
}

// Along-track distance on a closed patrol, with tangent joins and no
// discontinuity at the station gate. Scale is a gameplay estimate.
inline Vec3 PatrolTrack(double metres,Vec3 axis,double leg) {
    constexpr double radius=5200., bend=3.141592653589793*radius;
    const Vec3 side{-axis.y,axis.x,0.};
    const double d=std::fmod(metres+.5*leg,2.*(leg+bend));
    const bool back=d>=leg+bend;
    const double t=back?d-leg-bend:d;
    const double a=std::max(0.,t-leg)/radius;
    const double x=std::min(t,leg)-.5*leg+radius*std::sin(a);
    const double y=radius*(1.-std::cos(a));
    return axis*(back?-x:x)+side*(back?2.*radius-y:y);
}

// The front moves. Routine patrols must also fit the fixed national outline.
// The orbit starts at the middle of one straight leg, not at its centre.
struct PatrolOrbit {
    Vec3 axis;
    double leg=0.;
    bool Fits(const std::vector<MapPoint>& border,Vec3 gate) const {
        if (border.size()<3) return true;
        const bool circle=leg<=0.;
        const auto centre=gate+(circle?Vec3{0.,9000.,0.}:Vec3{-axis.y,axis.x,0.}*5200.);
        // Check the spine of the stadium. One kilometre extra covers half
        // the sample spacing, with 4 km for the wing and joining turns.
        const double clearance=(circle?9000.:5200.)+5000.;
        const int steps=std::max(1,static_cast<int>(std::ceil(leg/2000.)));
        for (int i=0;i<=steps;++i) {
            const auto at=centre+axis*(leg*(double(i)/steps-.5));
            if (!mapgeo::InPolygon(border,at.x,at.y) ||
                mapgeo::DistToLine(border,at.x,at.y,clearance)<clearance ||
                mapgeo::DistToSegment(at.x,at.y,border.front().east_m,border.front().north_m,
                                     border.back().east_m,border.back().north_m)<clearance) return false;
        }
        return true;
    }
    bool Site(const std::vector<MapPoint>& border,Vec3 inward,Vec3& gate) const {
        if (Fits(border,gate)) return true;
        // Prefer a small shift inland before trying either neighbouring sector.
        const Vec3 along{inward.y,-inward.x,0.};
        for (int i=1;i<=24;++i) {
            for (int j=0;j<=2*i;++j) {
                const int lateral=(j+1)/2*(j%2?1:-1);
                const auto candidate=gate+(inward*double(i-std::abs(lateral))+along*double(lateral))*5000.;
                if (Fits(border,candidate)) {gate=candidate;return true;}
            }
        }
        return false;
    }
};
inline PatrolOrbit PatrolShape(Vec3 inward,double angle,double scale,double width,bool racetrack) {
    if (!racetrack) return {};
    const auto ca=std::cos(angle),sa=std::sin(angle);
    return {{ca*inward.y+sa*inward.x,sa*inward.y-ca*inward.x,0.},std::clamp(.52*scale*width,18000.,46000.)};
}

// RP-21 display sector, MiG-21 Online, Funkmessvisier. Other sets
// retain the generic campaign sector. Aircraft heading is horizontal.
inline bool InSearchSector(const std::string& type,const Vec3& nose,const Vec3& delta) {
    const double horizontal=delta.HorizontalLength();
    const bool rp21=type=="mig21mf";
    return delta.x*nose.x+delta.y*nose.y>(rp21?.866025403784:.55)*horizontal*nose.HorizontalLength()
        && (!rp21 || std::abs(delta.z)<=.212556562*horizontal);
}

// Gameplay estimates. High contrast against sky aids acquisition. The
// distant trail is a cue only, independent of airframe classification.
inline double AirContrast(const Vec3& here,const Vec3& there) {
    return 1.+std::clamp((std::min(here.z,there.z)-1000.)/5000.,0.,1.)*
        (there.z+500.<here.z?.25:.75);
}
inline double AirGlimpse(double range,double limit,bool focused) {
    if (limit<=0. || range>limit) return 0.;
    return std::clamp((focused?1.35:1.)*(1.4-range/limit),.1,1.);
}
struct PursuitFix {
    std::string subject;
    Vec3 point{},velocity{};
    double observed=-1.;
    bool Fresh(double h) const {return observed>=0. && h>=observed && (h-observed)*3600.<=90.0001;}
    void Update(const std::string& id,Vec3 fix,double h) {
        const double seconds=(h-observed)*3600.;
        if (subject==id && Fresh(h) && seconds>=5.-1.e-6) {
            velocity=(fix-point)*(1./seconds);
            const double speed=velocity.HorizontalLength();
            if (speed>350.) velocity=velocity*(350./speed);
            velocity.z=std::clamp(velocity.z,-25.,25.);
        } else if (subject!=id || !Fresh(h)) velocity={};
        point=fix;observed=h;subject=id;
    }
    Vec3 Predict(double h) const {
        auto estimate=point+velocity*std::clamp((h-observed)*3600.+30.,0.,90.);
        estimate.z=std::clamp(estimate.z,500.,6500.);
        return estimate;
    }
};

// Discrete orders, continuous height. Distances and heights are game
// estimates. A change of order never moves a helicopter or grants a sighting.
struct SupportProfile {
    enum Phase { Transit, Low, Rise, Mask };
    Phase phase=Transit;

    static Phase Order(bool returning,bool finalLeg,double metres,bool wing) {
        if (returning) return Mask;
        // The two crews take a look in succession, each at its own fix.
        return finalLeg && metres<=(wing?900.:1500.) ? Rise : Low;
    }
    void Change(Phase next,ReviewObserver* sink,double h,const std::string& key,const Vec3& at) {
        if (next==phase) return;
        phase=next;
        if (sink) sink->AirDecision(h,key,at,"Helicopter profile",
            next==Rise?"Pop-up · observe":next==Mask?"Remask · depart":"Low approach · terrain follow");
    }
};

// One integrator for the two campaign controllers. Coordinates are ENU, z is AGL.
// Nominal route times are guidance, never a substitute for the last position.
struct FlightNavigator {
    std::string mode,leader;
    Vec3 destination{};
    double revised=-1.;
    int leg=-1;
    static Vec3 Step(Vec3 at,Vec3 nose,Vec3 goal,double travel,double seconds) {
        const Vec3 delta=goal-at;
        const double range=delta.HorizontalLength();
        if (range>1.e-6 && travel>0.) {
            double angle=std::atan2(delta.y,delta.x);
            if (nose.HorizontalLength()>1.e-6 && range>travel) {
                const double old=std::atan2(nose.y,nose.x);
                const double limit=.16*seconds;
                angle=old+std::clamp(std::remainder(angle-old,6.283185307179586),-limit,limit);
            }
            at.x+=std::min(range,travel)*std::cos(angle);
            at.y+=std::min(range,travel)*std::sin(angle);
        }
        at.z+=std::clamp(delta.z,-25.*seconds,25.*seconds);
        return at;
    }
    bool Changed(double h,const std::string& action,const std::string& lead,int index,Vec3 goal) const {
        return mode!=action || leader!=lead || leg!=index ||
            ((h-revised)*3600.>=10. && (goal-destination).Length()>300.);
    }
    void Order(ReviewObserver* sink,double h,const std::string& id,const std::string& action,
               const std::string& lead,int index,Vec3 goal,const std::vector<Vec3>& path) {
        mode=action;leader=lead;leg=index;revised=h;destination=goal;
        if (sink) sink->Navigation(h,id,action,lead,path);
    }
};

// Guidance uses only the controller's dated plot. An inbound contact
// outside the frontier can cue a rendezvous on our side of the border.
inline bool HomeVector(const CountryMap* country,const command::SectorReport& report,double h,Vec3& goal) {
    if (!country) return true;
    const auto inside=[&](Vec3 p){return country->Inside(p.x,p.y);};
    const double age=std::clamp((h-report.observed)*3600.,0.,150.);
    const bool moving=report.confidence>=.5 && report.estimated_velocity.HorizontalLength()>25.;
    const auto at=moving?report.pos+report.estimated_velocity*age:report.pos;
    if (inside(at)) {
        if (!inside(goal)) goal=at;
        return true;
    }
    if (!moving || age>=150.) return false;
    for (int seconds=15;seconds<=120;seconds+=15) {
        const auto entry=at+report.estimated_velocity*seconds;
        if (!inside(entry)) continue;
        if (!inside(goal)) goal=entry;
        return true;
    }
    return false;
}

class CampaignFlights {
    enum class Task { Patrol, Close, Ferry, Lift, Support, Tanker };
    enum class Phase { Out, Hold, Combat, Home };
    struct Flight {
        Task task = Task::Patrol;
        Phase phase = Phase::Out;
        Vec3 pos, goal;
        FlightNavigator nav;
        std::string lead;
        std::string combat_fit;
        bool evading=false;
        CombatMotion motion;
        std::string manoeuvre;
        Vec3 fix{},planned{};
        bool via=false;
        std::string feature;
        void Course(const RouteGround* map,Vec3 dest,double altitude) {
            planned=dest;via=false;feature.clear();
            const double distance=Dist2d(pos,dest);
            if (!map || distance<30000.) return;
            const int k=map->Nearest((pos+dest)*.5,std::min(4500.,distance*.075));
            if (k<0) return;
            const auto& item=map->Features()[static_cast<std::size_t>(k)];
            fix=item.pos;fix.z=altitude;feature=item.id;via=true;
        }
        void File(ReviewObserver* sink,double h,const std::string& id,Vec3 field) const {
            if (!sink) return;
            std::vector<Vec3> path{pos};
            if (via) path.push_back(fix);
            path.push_back(goal);
            if (task!=Task::Ferry) path.push_back(field);
            sink->Navigation(h,id,"Filed",lead.empty()?id:lead,path);
        }
        PursuitFix pursuit;
        FlightCue best;
        InterceptCue vector_cue;
        bool command_link=false;
        double actualSpeed=0.;
        double boost_s=0.;
        bool boosting=false;
        std::string decision;
        double dodge_until=-1.,resume_until=-1.;
        Vec3 resume_course{};
        Vec3 dodge{};
        bool searching=false;
        Vec3 station{},direction{},previous{},anchor{};
        FightLoad load{{},-1.};
        bool HasStores(const Airframe& a) const {
            return a.armed || load.gun_s>0. || std::any_of(load.missiles.begin(),load.missiles.end(),[](int n){return n>0;});
        }
        double local_h=-1.,radar_range=0.,clutter=0.;
        double started = 0., since = 0., emitted = -1., fraction = 0.;
        int raid = -1;
        double last_plot = -1., last_observed = -1.;
        int sector = -1;
        bool wing = false;
        SupportProfile support;
        PatrolOrbit orbit;
        std::string last;
    };
    FlightVoice voice_;
    std::map<std::string,FlightCue> pilot_reports_,guard_cues_,relief_orders_;
    std::map<std::string,double> relief_until_;
    // History belongs to the receiving flight. An undelivered call cannot
    // contribute a velocity estimate, even when another flight copied it.
    std::map<std::string,command::SectorReport> visiting_plots_;
    std::map<std::string,command::SectorReport> visiting_orders_;
    bool reactive_=false,recurrent_=false;
    const RouteGround* terrain_=nullptr;
    using Duty = Airframe::Duty;
    std::map<std::size_t,Flight> active_;
    using Plot=command::SectorReport;
    std::shared_ptr<const CountryMap> home_map_;
    bool InHome(Vec3 point) const {return !home_map_ || home_map_->Inside(point.x,point.y);}
    bool CanVector(const Plot& report,double h) const {
        auto goal=report.pos;
        return HomeVector(home_map_.get(),report,h,goal);
    }
    void ShiftWing(Flight& f) const {
        if (!f.wing) return;
        auto offset=f.goal;offset.y+=350.;
        if (InHome(offset)) f.goal=offset;
    }
    command::SectorBoard board_;
    bool reporting_=false,discipline_=false,orders_only_=false,tactical_handoff_=false;
    command::AirPicture desks_;
    command::AirLines lines_;
    std::vector<std::size_t> signal_hosts_;
    std::map<int,double> next_call_;
    bool network_=false;
    int channels_=0;
    std::string army_;
    Vec3 army_pos_;
    static std::string Tail(std::size_t i) {return "tail/"+std::to_string(i+1);}
    static bool Working(const ObjectState& st) {
        return !st.overrun && !st.march && (st.equipment.Detailed()?st.function>.05 && st.equipment.InService():st.function>=.3);
    }
    static std::string Track(const Plot& p) {
        return "Group "+std::to_string(p.raid)+" · grid "+std::to_string(std::lround(p.pos.x/1000.))+
            " E "+std::to_string(std::lround(p.pos.y/1000.))+" N · height "+
            (p.pos.z>0.?std::to_string(std::lround(p.pos.z/10.)*10)+" m AGL":"unknown");
    }
    bool perception_=false, visual_errors_=false;
    std::map<std::string,command::VisualAssessment> assessments_;
    unsigned seed_=0;
    double visibility_=1.,airVisibility_=1.;
    std::vector<std::pair<std::string,Vec3>> listeners_;
    std::vector<command::VisualReport> pending_sightings_;
    std::map<std::string,Plot> eye_reports_;
    double eye_prune_=-1.;
    std::vector<std::pair<std::string,Vec3>> relays_;
    std::map<std::string,double> next_sighting_;
    double Draw(const std::string& key) const {
        return em::Uniform01(em::DrawHash(seed_,em::Stream::AirRadio,em::StringKey(key),
            static_cast<unsigned>(tick_),0u));
    }
    void Transmit(ReviewObserver* sink,command::AirGroundMessage m) const {
        if (!sink) return;
        const bool voice=perception_ && m.origin.z+m.destination.z>0. &&
            (m.title.find("Pilot · ")==0 || m.title.find("GCI · ")==0 || m.title=="Voice · vector" || m.title.find("Flight net")==0 || m.title=="Ground control warning" || m.title.find("Flight lead · ")==0);
        if (voice) {
            Vec3 tx=m.origin;
            if (tx.z<=0.) tx.z=25.;
            for (const auto& station:listeners_) {
                const auto key=m.from+m.title+station.first;
                if (!command::VoiceReadable(tx,station.second,Draw(key)) || Draw(key+"/net")>.28) continue;
                m.listener=station.first;
                m.receiver=station.second;
                // Hearing an incomplete call does not disclose its missing words.
                m.fragment=Draw(key+"/copy")<.35?m.text:"… "+m.text.substr(0,m.text.find(" · "))+" … [broken]";
                break;
            }
        }
        sink->AirGroundCall(m);
    }
    void Call(ReviewObserver* sink,double h,const std::string& from,const Vec3& origin,
                     const std::string& to,const Vec3& destination,const std::string& title,const std::string& text) {
        if (!sink) return;
        command::AirGroundMessage m{h,from,to,title,text,origin,destination};
        if (perception_ && origin.z>0. && title.find("Flight lead · ")==0) {
            Vec3 station=destination;station.z=25.;
            m.received=command::VoiceReadable(origin,station,Draw(from+title+to));
        }
        Transmit(sink,m);
    }
    // Ground scrambles go through the field. Once airborne a pair must
    // actually copy the vector. A missed call leaves its old order in force.
    bool LinkAvailable(const Flight& f,const Plot& r,double h) const {
        return f.command_link && !r.manual && lines_.Up(r.controller,h,true);
    }
    bool Copied(double h,std::size_t i,const Flight& f,const Plot& r,ReviewObserver* sink) {
        if (!lines_.Up(r.controller,h)) return false;
        if (!perception_ || f.pos.z<=0. || LinkAvailable(f,r,h)) return true;
        auto post=r.post;post.z=25.;
        const auto key=r.controller+"/"+std::to_string(f.started)+"/"+std::to_string(r.raid);
        if (command::VoiceReadable(post,f.pos,Draw(key))) return true;
        if (!f.wing && sink && h>=next_call_[r.raid]) {
            next_call_[r.raid]=h+60./3600.;
            command::AirGroundMessage m{h,r.controller,Tail(i),"Voice · vector",Track(r),r.post,f.pos};
            m.received=false;
            Transmit(sink,m);
        }
        return false;
    }
    Vec3 VectorPoint(const Plot& r,const Vec3& from,double h,const Airframe& aircraft) const {
        const auto draw=em::Uniform01(em::DrawHash(seed_,em::Stream::AirCombat,static_cast<unsigned>(r.raid),
            static_cast<unsigned>(std::lround(r.observed*3600.)),65u));
        auto goal=r.Project(from,h,Speed(aircraft)*1.25,draw);
        // A failed solve returns the fix itself. Do not let clipping to
        // national airspace turn that fallback into an apparent solution.
        if (orders_only_ && !VectorPolicy::Approve(r,goal,h)) return r.pos;
        HomeVector(home_map_.get(),r,h,goal);
        return goal;
    }
    void Link(double h,std::size_t i,const Airframe& a,Flight& f,const Plot& r,bool first,ReviewObserver* sink) {
        const bool link=LinkAvailable(f,r,h);
        if ((discipline_ || orders_only_) && network_) f.vector_cue={r,link,false};
        if (!network_ || !sink) return;
        const auto tail=Tail(i);
        sink->SectorContact(h,r,tail,"Vector received");
        const auto goal=VectorPoint(r,f.pos,h,a);
        sink->AirDecision(h,tail,goal,Dist2d(goal,r.pos)>1.?"Projected intercept":"Last reported area",
            r.controller+(orders_only_?" · "+r.Heading():"")+" · report age "+std::to_string(std::lround((h-r.observed)*3600.))+" s · motion confidence "+
            std::to_string(std::lround(r.confidence*100.))+"% · lead "+std::to_string(std::lround(Dist2d(goal,r.pos)))+" m");
        // Each applied correction is observable even inside the reminder cooldown.
        if (f.wing || (!orders_only_ && !first && h<next_call_[r.raid])) return;
        next_call_[r.raid]=h+120./3600.;
        auto order=r;
        if (orders_only_) order.pos=goal;
        Call(sink,h,r.controller,r.post,tail,f.pos,link?"Command link · vector":"Voice · vector",
             (orders_only_?"Intercept · ":"")+Track(order)+(orders_only_?" · target "+r.Heading():"")+" · plot "+std::to_string(std::lround((h-r.observed)*3600.))+" s old");
        if (first && !(discipline_ && link)) Call(sink,h,tail,f.pos,r.controller,r.post,"Flight lead · readback",
                        "Group "+std::to_string(r.raid)+" · vector received");
    }
    std::map<int,Plot> plots_;
    Officer duty_;
    bool adaptive_=false;
    struct Watch { int sector=-1; double at=0.,quality=0.,height=0.; };
    std::map<int,Watch> history_;
    std::map<int,double> last_cover_;
    std::vector<std::pair<int,Plot>> priorities_;
    std::map<std::size_t,double> fieldAlert_;
    std::vector<AirWarData::OuterSite> outerSites_;
    std::map<std::string,FlightCue> watchReports_;
    std::map<std::string,double> alertRunway_;
    std::set<std::string> advancedFlights_;
    std::map<std::string,ObjectState> outerBatteries_;
    double watch_skill_=0.;
    void ReviewBoard(double h,const LineOfContact& line,const std::vector<double>& shares) {
        priorities_.clear();
        for (const auto& item:plots_) {
            if (!CanVector(item.second,h)) continue;
            if (orders_only_ && VectorPolicy::Quality(item.second,h)<.14) continue;
            priorities_.push_back(item);
        }
        if (!adaptive_ || line.Empty()) return;
        // One vote per group, and only after the board releases it for guidance.
        // Memory can influence a patrol, never supply a vector or an identification.
        for (auto it=history_.begin();it!=history_.end();) {
            if (h-it->second.at>2.) it=history_.erase(it); else ++it;
        }
        if (reporting_) for (const auto& item:desks_.National()) {
            const auto& p=item.second;
            const auto& r=p.fix;
            if (r.friendly) continue;
            if (p.PlanningWeight()<=0.) continue;
            const double weight=p.PlanningWeight()/(1.+r.sigma/3000.+std::max(0.,h-r.observed)*30.);
            const auto forecast=orders_only_?r.PlanningPoint(h):r.pos;
            history_[-static_cast<int>(p.number)]={line.SectorOf(forecast),r.observed,weight,r.pos.z};
        }
        duty_.stress=std::min(1.,.08+.07*plots_.size());
        watch_skill_=duty_.Effective(duty_.def.skills.planning);
        std::map<int,double> scores;
        for (const auto& item:plots_) {
            const auto& r=item.second;
            const auto sector=line.SectorOf(orders_only_?r.PlanningPoint(h):r.pos);
            const double share=sector>=0 && static_cast<std::size_t>(sector)<shares.size()?shares[static_cast<std::size_t>(sector)]:0.;
            const double quality=1./(1.+r.sigma/3000.+std::max(0.,h-r.observed)*30.);
            const auto old=history_.find(item.first);
            const auto known=desks_.National().find(r.subject.substr(0,r.subject.find("/member/")));
            const bool repeated=reporting_?(known!=desks_.National().end() && known->second.Usable(h) &&
                (!lines_.Enabled() || (known->second.fix.controller==r.controller &&
                 lines_.Held(known->second.uplink,known->second.sector_h,h)))):
                old!=history_.end() && h-old->second.at<.1;
            if (!reporting_) history_[item.first]={sector,r.observed,quality,r.pos.z};
            auto random=Rng(seed_).Fork(Fnv1a("order/"+std::to_string(item.first)+"/"+std::to_string(tick_/10)));
            scores[item.first]=quality*(.5+duty_.def.traits.skepticism)+share*(1.+duty_.Quirk("doctrine_weight"))+
                (repeated?.18:0.)+random.Uniform(0.,.4*(1.-watch_skill_));
        }
        std::stable_sort(priorities_.begin(),priorities_.end(),[&](const auto& x,const auto& y){
            return scores.at(x.first)>scores.at(y.first);
        });
    }
    int tick_ = 0;
    std::map<std::string,int> patrol_duty_;
    std::map<std::size_t,int> tail_duty_;
    double next_pair_ = 0., next_close_ = 0.;
    double support_due_[2]={};
    bool helicopter_first_=true;
    std::map<int,double> covered_;
    static constexpr double step = 30.;
    static const char* Role(Task t) {
        switch(t) {
        case Task::Patrol:return "CAP";
        case Task::Close:return "CAS";
        case Task::Ferry:return "Ferry";
        case Task::Lift:return "Supply lift";
        case Task::Tanker:return "Tanker";
        default:return "Support";
        }
    }
    static double Speed(const Airframe& a) {
        return a.Rotary()?65.:a.Lift()?130.:a.interceptor?240.:225.;
    }
    static double Flow(const Airframe& a) {
        return a.interceptor?.48:a.tank_kg/8000.;
    }
    static void Emit(ReviewObserver* sink, std::size_t i, const Airframe& a, Flight& f,
                     double h, const std::string& state, const std::string& reason={}) {
        if (!sink) return;
        const bool change=f.last!=state || !reason.empty();
        if (!change && h-f.emitted<29./3600.) return;
        std::string detail=Role(f.task);
        if (f.sector>=0) detail+=" · sector "+std::to_string(f.sector+1);
        if (!reason.empty()) detail+=" · "+reason;
        sink->DutyPoint(i,a,h,f.pos,state,detail,change);
        f.emitted=h;
        f.last=state;
    }
    // Only delivered reports may create a support task. Recheck on arrival.
    static double Request(const groundwar::GroundPicture& pic,int sector,double h) {
        double own=0., enemy=0.;
        for (const auto& u:pic.units) {
            using Source=groundwar::PictureSource;
            const double age=h-u.observed_h;
            if (u.out || u.sector!=sector || age<0. || age>6. || u.source==Source::None || u.source==Source::Prior) continue;
            (u.source==Source::Own?own:enemy)+=1./(1.+age);
        }
        return own>0.?enemy/(1.+own):0.;
    }
    static Vec3 SectorPoint(const LineOfContact& line,const groundwar::GroundPicture* pic,std::size_t k) {
        const auto& s=line.Sector(k);
        const double along=.5*(s.from_m+s.to_m);
        Vec3 p=line.PointAt(along);
        if (pic && !pic->line_m.empty()) {
            const auto index=std::min(pic->line_m.size()-1,static_cast<std::size_t>(std::max(0.,along/line.StationSpacing())));
            p=p+line.InwardNormal(along)*pic->line_m[index];
        }
        return p;
    }
    bool Sight(double h,ReviewObserver* sink,const std::string& observer,const Vec3& here,
               const std::string& target,Vec3 at,bool enemy,bool aircraft,const std::string& type,
               bool friendly=false,bool contested=false,double contrast=1.,int resolved=-1) {
        const auto level=resolved>=0?(resolved?command::VisualLevel::Identified:command::VisualLevel::Detected):
            command::VisualLook((at-here).Length(),aircraft,visibility_*contrast);
        if (level==command::VisualLevel::None) return false;
        const bool id=level==command::VisualLevel::Identified;
        const auto key=observer+"/"+target+"/"+type;
        const double risk=id && visual_errors_?command::RecognitionRisk((at-here).Length()/contrast,aircraft,visibility_,contested):0.;
        bool mistake=false, correction=false;
        if (id && visual_errors_) {
            auto& memory=assessments_[key];
            const bool was_wrong=memory.last+1>=tick_ && memory.mistaken;
            mistake=memory.Update(tick_,risk,Draw("recognition/"+key));
            correction=was_wrong && !mistake;
        }
        const bool perceived_friend=aircraft?false:friendly!=mistake;
        const bool hostile=id && !perceived_friend;
        if (!sink) return hostile;
        std::string label=type;
        if (aircraft && mistake) label=type=="Helicopter"?"Fixed-wing aircraft":"Helicopter";
        if (!aircraft && visual_errors_) label=(perceived_friend?"Friendly · ":"Opposing · ")+type;
        const double grid=id?250.:1000.;
        at.x=std::round(at.x/grid)*grid;at.y=std::round(at.y/grid)*grid;
        at.z=aircraft?std::max(10.,std::round(at.z/50.)*50.):0.;
        command::VisualReport v{observer,target,id?label:aircraft?"Aircraft":"Ground movement",at,h,enemy,aircraft,id};
        if (orders_only_) {
            if (eye_reports_.size()>2048 && eye_prune_<=h) {
                eye_prune_=h+60./3600.;
                for (auto it=eye_reports_.begin();it!=eye_reports_.end();)
                    if ((h-it->second.observed)*3600.>120.) it=eye_reports_.erase(it);else ++it;
            }
            Plot look;look.subject=target;look.source=observer;look.observed=h;
            look.pos=at;look.sigma=grid;look.manual=true;
            look.MeasureCourse(eye_reports_[key]);
            v.heading=look.Heading();
        }
        v.assessed_friendly=id && perceived_friend;
        v.error=mistake;v.correction=correction;v.risk=risk;
        v.actual=aircraft?type:(friendly?"Friendly · ":"Opposing · ")+type;
        sink->VisualContact(h,v,false);
        if (id && !enemy && !aircraft && !army_.empty() && (correction || h>=next_sighting_[observer+"/"+target])) {
            next_sighting_[observer+"/"+target]=h+120./3600.;
            auto post=army_pos_;post.z=25.;
            std::string receiver=army_;
            for (const auto& relay:relays_) {
                if (Dist2d(relay.second,here)>=Dist2d(post,here)) continue;
                post=relay.second;receiver=relay.first;
            }
            const std::string title="Flight lead · visual report";
            Call(sink,h,observer,here,receiver,post,title,label+" · grid "+
                 std::to_string(std::lround(at.x/1000.))+" E "+std::to_string(std::lround(at.y/1000.))+" N"+(v.heading.empty()?"":" · "+v.heading));
            if (command::VoiceReadable(here,post,Draw(observer+title+receiver))) pending_sightings_.push_back(v);
        }
        return hostile;
    }
    int ObserveGround(double h,ReviewObserver* sink,const groundwar::GroundWar& ground,const LineOfContact& line,
                      const Flight& flight,std::size_t tail,const Airframe& a,Vec3* aim=nullptr,bool may_fire=false,bool* uncertain=nullptr,std::string* target_id=nullptr) {
        const auto& forms=ground.Formations();
        const auto pilot=Tail(tail);
        int confirmed=-1;
        double best=1e30, unknown_distance=1e30;
        int unknown=-1;
        Vec3 unknown_at{};
        std::string unknown_id;
        bool friend_seen=false;
        const auto consider=[&](int index,const Vec3& anchor,bool friendly,int sector) {
            const auto fi=static_cast<std::size_t>(index);
            const auto& unit=forms[fi];
            const auto* hull=ground.NearestHull(fi,flight.pos,6500.*visibility_,h);
            if (!ground.MotorPool().empty() && !hull) return;
            const Vec3 point=hull?ground.VehiclePosition(*hull,h):anchor;
            const auto id=hull?hull->id:"force/"+unit.unit.id;
            const auto label=hull?(hull->holding<0?"Support vehicle":"Combat vehicle"):"Forward ground elements";
            if (hull && !friendly)
                Sight(h,sink,id,point,pilot,flight.pos,true,true,a.Rotary()?"Helicopter":"Fixed-wing aircraft");
            const bool hostile=Sight(h,sink,pilot,flight.pos,id,point,false,false,label,friendly,true);
            const auto distance=(point-flight.pos).Length();
            if (sector!=flight.sector) return;
            if (!hostile) {
                const auto level=command::VisualLook(distance,false,visibility_);
                if (level==command::VisualLevel::Identified) friend_seen=true;
                if (level==command::VisualLevel::Detected && distance<unknown_distance) {
                    unknown=index;unknown_distance=distance;unknown_at=point;unknown_id=id;
                }
                return;
            }
            if ((visual_errors_ || ground.Manoeuvre()) && distance>=best) return;
            confirmed=index;best=distance;
            if (target_id) *target_id=id;
            if (aim) *aim=point;
        };
        for (const auto& axis:ground.Axes()) {
            // GroundWar::EnemyAtLine includes the screen before the offensive.
            // A dormant raiding axis, in contrast, has no troops at the crossing.
            if (axis.raid && axis.status==groundwar::AxisStatus::Waiting) {
                // Daylight ends the raid, not the line group's occupation
                // of its sector. Only actual hulls can be seen here.
                if (ground.CombinedArms()) for (std::size_t i=0;i<forms.size();++i) {
                    const auto& unit=forms[i];
                    if (unit.spent || unit.raid_axis<0 ||
                        &ground.Axes()[static_cast<std::size_t>(unit.raid_axis)]!=&axis) continue;
                    consider(static_cast<int>(i),unit.pos,false,axis.sector);
                }
                continue;
            }
            const auto point=line.PointAt(axis.along_m)+line.InwardNormal(axis.along_m)*axis.depth_m;
            if (!ground.Manoeuvre() && (point-flight.pos).Length()>9500.*visibility_) continue;
            for (int index:axis.first) {
                const auto& unit=forms[static_cast<std::size_t>(index)];
                if (unit.spent || unit.second || (unit.axis<0 && unit.raid_axis<0)) continue;
                consider(index,point,false,axis.sector);
                if (!ground.Manoeuvre()) break;
            }
            // Represent the defending screen just inside the reported front.
            // The pilot ranks perceived hostile contacts without consulting their side.
            if (visual_errors_) for (int index:axis.defenders) {
                const auto& unit=forms[static_cast<std::size_t>(index)];
                if (!groundwar::GroundWar::ForwardDefender(unit)) continue;
                consider(index,point+line.InwardNormal(axis.along_m)*600.,true,axis.sector);
                if (!ground.Manoeuvre()) break;
            }
        }
        for (std::size_t i=0;i<forms.size();++i) {
            const auto& unit=forms[i];
            const auto centre=ground.FormationTrack(i).At(h-ground.Now());
            if (unit.spent || unit.unit.side!=groundwar::Side::Enemy ||
                (centre-flight.pos).Length()>9500.*visibility_) continue;
            const auto id="force/"+unit.unit.id;
            Sight(h,sink,id,centre,pilot,flight.pos,true,true,a.Rotary()?"Helicopter":"Fixed-wing aircraft");
            Sight(h,sink,pilot,flight.pos,id,centre,false,false,"Ground formation");
        }
        if (visual_errors_ && may_fire && confirmed<0 && unknown>=0) {
            const double chance=command::UncertainReleaseChance(command::VisualLevel::Detected,unknown_distance,
                                                                visibility_,friend_seen);
            const bool engage=Draw("CAS decision/"+pilot)<chance;
            if (uncertain) *uncertain=true;
            if (sink) sink->SupportDecision(h,pilot,unknown_id,
                                           chance,engage,unknown_at);
            if (engage) {
                if (aim) *aim=unknown_at;
                if (target_id) *target_id=unknown_id;
                return unknown;
            }
        }
        return confirmed;
    }
    // Contact updates come from the current warning picture. Never read a
    // future route point or the raid's tasking to steer friendly aircraft.
    void Vector(double h,RearServices& rear,ReviewObserver* sink) {
        for (auto& entry:active_) {
            auto& f=entry.second;
            if (home_map_ && f.task==Task::Patrol && (f.phase==Phase::Out || f.phase==Phase::Hold)) {
                const bool local=f.pursuit.Fresh(h);
                const auto plot=plots_.find(f.raid);
                const bool outside=local?!InHome(f.pursuit.Predict(h)):
                    !InHome(f.goal) || (plot!=plots_.end() && !CanVector(plot->second,h) &&
                        (!orders_only_ || (VectorPolicy::Quality(plot->second,h)>=.14 &&
                            (f.vector_cue.report.subject.empty() || f.vector_cue.Track()==
                             plot->second.subject.substr(0,plot->second.subject.find("/member/"))))));
                if (outside && (f.raid>=0 || f.local_h>=0.)) {
                    f.raid=-1;f.local_h=-1.;f.pursuit={};f.searching=false;f.via=false;
                    f.phase=Phase::Out;f.since=h;f.goal=f.station;
                    if (!f.evading) f.dodge_until=-1.;
                    if (sink) sink->AirDecision(h,Tail(entry.first),f.pos,"End intercept","Estimate outside national airspace · resume patrol");
                }
            }
            // The controller can miss a call. The pilot still owns the
            // aircraft and will not resume an old order during a local search.
            if (PilotFlying(Tail(entry.first))) continue;
            // Keep a dated estimate for the same flight through short fades.
            // The pilot never reads the unseen target position for guidance.
            if (f.raid>=0 && f.pursuit.Fresh(h) && f.HasStores(rear.fleet_[entry.first]) &&
                (f.phase==Phase::Out || f.phase==Phase::Hold)) {
                f.phase=Phase::Out;f.goal=f.pursuit.Predict(h);
                ShiftWing(f);
                if (h-f.local_h>1.e-7 && !f.searching) {
                    f.searching=true;
                    Emit(sink,entry.first,rear.fleet_[entry.first],f,h,"Search","Contact faded · estimated course · "+f.pursuit.subject);
                }
                continue;
            }
            if (f.raid<0 && f.local_h>=0. && h-f.local_h>60./3600. && (f.phase==Phase::Out || f.phase==Phase::Hold)) {
                f.local_h=-1.;f.goal=f.station;f.phase=Phase::Out;f.via=false;
                Emit(sink,entry.first,rear.fleet_[entry.first],f,h,"Resume","Unconfirmed cue expired");
            }
            if (f.raid>=0 && (orders_only_ || !plots_.count(f.raid)) && h-f.last_plot>120./3600.) {
                f.raid=-1;f.pursuit={};f.searching=false;
                if (f.phase==Phase::Out || f.phase==Phase::Hold) {
                    if (reactive_ && f.task==Task::Patrol) {
                        f.phase=Phase::Out;f.since=h;f.goal=f.station;f.local_h=-1.;
                        Emit(sink,entry.first,rear.fleet_[entry.first],f,h,"Resume","Contact faded · return to patrol");
                        continue;
                    }
                    f.phase=Phase::Home; f.since=h;
                    Emit(sink,entry.first,rear.fleet_[entry.first],f,h,"Return","Contact lost");
                }
            }
        }
        std::set<double> busy;
        for (const auto& item:active_) if (item.second.raid>=0 && item.second.phase!=Phase::Home) busy.insert(item.second.started);
        for (const auto& report:priorities_) {
            double nearest=125000., start=-1.;
            for (const auto& item:active_) {
                const auto& f=item.second;
                if (f.task!=Task::Patrol || (f.phase!=Phase::Hold && f.phase!=Phase::Out)) continue;
                if (ControlBusy(Tail(item.first),h)) continue;
                if (f.raid==report.first) {start=f.started;break;}
                const auto projected=VectorPoint(report.second,f.pos,h,rear.fleet_[item.first]);
                if (orders_only_ && !VectorPolicy::Approve(report.second,projected,h)) continue;
                const double distance=Dist2d(f.pos,projected);
                if (f.raid<0 && distance<nearest) {nearest=distance;start=f.started;}
            }
            if (start<0.) continue;
            if (network_ && !busy.count(start) && static_cast<int>(busy.size())>=channels_) continue;
            busy.insert(start);
            for (auto& item:active_) {
                auto& f=item.second;
                if (f.task!=Task::Patrol || f.started!=start || f.phase==Phase::Home || f.phase==Phase::Combat) continue;
                if (ControlBusy(Tail(item.first),h)) continue;
                const bool first=f.raid<0;
                if (reactive_ && (h-f.local_h<45./3600. || f.pursuit.Fresh(h))) continue;
                if (network_ && !first && report.second.observed<=f.last_observed) continue;
                const auto projected=VectorPoint(report.second,f.pos,h,rear.fleet_[item.first]);
                if (orders_only_ && ((!first && f.raid!=report.first) ||
                    !VectorPolicy::Approve(report.second,projected,h,first?nullptr:&f.vector_cue.report))) continue;
                if (!Copied(h,item.first,f,report.second,sink)) continue;
                if (PilotFlying(Tail(item.first))) {
                    if (sink) sink->AirDecision(h,Tail(item.first),f.pos,"Vector declined",
                        "Controller missed status · pilot retains tactical control");
                    continue;
                }
                f.raid=report.first;f.last_plot=h;f.last_observed=report.second.observed;
                Link(h,item.first,rear.fleet_[item.first],f,report.second,first,sink);
                f.goal=projected;
                f.goal.z=std::clamp(f.goal.z>0.?f.goal.z:f.pos.z,900.,5500.);
                ShiftWing(f);
                f.phase=Phase::Out;
                if (first) Emit(sink,item.first,rear.fleet_[item.first],f,h,"Vector",report.second.source+" → raid/"+std::to_string(f.raid));
            }
        }
    }
    void Plan(double h,RearServices& rear,const AirWarData& d,const std::vector<ObjectState>& truth,
              const LineOfContact& line, const std::vector<double>& shares,const groundwar::GroundPicture* pic,const groundwar::GroundWar* ground,
              ReviewObserver* sink, unsigned seed) {
        if (line.Empty() || !line.SectorCount()) return;
        std::map<int,int> occupied;
        int patrols=0, tankers=0;
        bool probe=false;
        for (const auto& item:active_) {
            const auto& f=item.second;
            if (f.phase==Phase::Home) continue;
            if (f.task==Task::Patrol) {
                ++occupied[f.sector]; ++patrols;
                const auto& a=rear.fleet_[item.first];
                probe|=a.Probe() && a.fuel_kg<a.tank_kg*.7;
            }
            if (f.task==Task::Tanker) ++tankers;
        }
        std::string orders;
        double patrolAngle=0.,patrolScale=1.;
        auto watch=Rng(seed).Fork(Fnv1a("watch/"+std::to_string(tick_)));
        const bool joint=ground && ground->CombinedArms() && perception_;
        const auto launch=[&](Task task,int sector,Vec3 goal,bool alert=false,const Plot* order=nullptr,int from=-1,int lift=-1) {
            const bool pair=task!=Task::Tanker;
            Vec3 stationGate=goal;
            PatrolOrbit shape;
            if (task==Task::Patrol && sector>=0 && static_cast<std::size_t>(sector)<line.SectorCount()) {
                const auto& band=line.Sector(static_cast<std::size_t>(sector));
                const auto inward=line.InwardNormal(.5*(band.from_m+band.to_m));
                shape=PatrolShape(inward,patrolAngle,patrolScale,band.to_m-band.from_m,reactive_);
                // A scramble point expires with its contact. Preserve a separate
                // home station even when the initial intercept is abroad.
                if (alert) {
                    stationGate=SectorPoint(line,pic,static_cast<std::size_t>(sector))+inward*25000.;
                    stationGate.z=std::clamp(goal.z,1500.,5500.);
                }
                if (d.country && !shape.Site(d.country->Def().outline,inward,stationGate)) return false;
                if (!alert || from>=0) goal=stationGate;
            }
            std::vector<std::size_t> best;
            double distance=1e20;
            std::map<std::string,int> roster;
            if (task==Task::Patrol) for (const auto& a:rear.fleet_)
                if (a.interceptor && a.duty!=Duty::Lost) ++roster[a.type];
            for (std::size_t i=0;i<rear.fleet_.size();++i) {
                const auto& a=rear.fleet_[i];
                if (from>=0 && static_cast<int>(a.field)!=from) continue;
                if (task==Task::Patrol && !a.interceptor) continue;
                if (task==Task::Close && a.regiment!="fb_regiment" && a.type!="mi24d") continue;
                if (lift>=0 && a.Rotary()!=(lift==1)) continue;
                if (task==Task::Tanker && a.type!="an26") continue;
                if (a.available_h>h || !rear.Dispatchable(d,a,truth) || (pair && !a.armed)) continue;
                const auto& stock=rear.Node(a.field).stock;
                if (stock[Parts]<2 || stock[JetKg]<a.tank_kg || (pair && !stock[AirLoads])) continue;
                auto aim=goal;
                if (orders_only_ && order) {
                    aim=VectorPoint(*order,truth[a.field].pos,h,a);
                    if (!VectorPolicy::Approve(*order,aim,h)) continue;
                }
                const double leg=Dist2d(truth[a.field].pos,aim);
                const double required=(2.*leg/Speed(a)+600.)*Flow(a);
                if (required>a.fuel_kg*.85) continue;
                if (!pair) { if (leg<distance) {best={i};distance=leg;} continue; }
                // Alert launches prioritise arrival time. For routine cover, spread
                // duty across eligible fleets in proportion to surviving strength.
                double score=task==Task::Close && a.type=="mi24d" && leg<95000.?leg*.6:leg;
                if (task==Task::Patrol) {
                    const auto fit=AssignedFit(d.air_combat,a.type,d.theatre.year,true,seed_,Tail(i));
                    const auto sets=d.sensors.Of(fit,SensorKind::Radar,d.theatre.year,true);
                    const double reach=sets.empty()?0.:sets.front()->by_hand_m;
                    const double load=double(patrol_duty_[a.type])/std::max(1,roster[a.type]);
                    score=std::round(leg/100.)*100.+(alert?4000.:190000.)*load-(alert?.12:.45)*reach;
                }
                for (std::size_t j=i+1;j<rear.fleet_.size();++j) {
                    const auto& b=rear.fleet_[j];
                    if (b.field!=a.field || b.type!=a.type || b.regiment!=a.regiment || b.available_h>h ||
                        !b.armed || required>b.fuel_kg*.85 || !rear.Dispatchable(d,b,truth)) continue;
                    const double cost=score+(task==Task::Patrol?(alert?50.:1200.)*(tail_duty_[i]+tail_duty_[j]):0.);
                    if (cost<distance) {best={i,j};distance=cost;}
                }
            }
            for (const auto i:best) {
                auto& a=rear.fleet_[i];
                const auto action=[&](LineEvent e){return rear.ApplyLine(d,truth,i,e,0,h);};
                if (!pair && !a.tanker && !action(LineEvent::Convert)) continue;
                if (!action(LineEvent::Reserve) || !action(LineEvent::Depart)) continue;
                if (task==Task::Patrol) {++patrol_duty_[a.type];++tail_duty_[i];}
                auto& f=active_[i];
                f.task=task; f.goal=goal; if (task==Task::Close && a.Rotary()) f.goal.z=180.; f.pos=truth[a.field].pos; f.started=f.since=h;
                if (orders_only_ && order) f.goal=VectorPoint(*order,f.pos,h,a);
                f.sector=sector; f.wing=i!=best.front(); f.lead=Tail(best.front());
                if (task==Task::Patrol) ShiftWing(f);
                else if (f.wing) f.goal.y+=350.;
                f.combat_fit=AssignedFit(d.air_combat,a.type,d.theatre.year,true,seed_,Tail(i));
                f.command_link=d.FighterLink(f.combat_fit);
                if (d.fishbed_upgrade && a.type=="mig21bis") f.boost_s=180.;
                f.station=f.goal;
                if (task==Task::Patrol) {
                    f.orbit=shape;f.station=stationGate;
                    if (f.wing) f.station.y+=350.;
                }
                f.direction=f.goal-f.pos;
                f.direction.z=0.;
                if (d.reactive_flights && (task==Task::Patrol || d.recurrent_air)) {
                    const auto sets=d.sensors.Of(f.combat_fit,SensorKind::Radar,d.theatre.year,true);
                    if (!sets.empty()) {
                        f.radar_range=sets.front()->by_hand_m;
                        f.clutter=sets.front()->clutter_m;
                    }
                }
                if (network_ && task==Task::Close && !f.wing) {
                    Call(sink,h,army_,army_pos_,Tail(i),f.pos,"Air liaison · support request",
                         "Ground contact in sector "+std::to_string(sector+1)+" · check before release");
                    Call(sink,h,Tail(i),f.pos,army_,army_pos_,"Flight lead · readback","Support assigned · pair departing");
                }
                f.anchor=f.pos;
                f.Course(terrain_,f.goal,f.goal.z);
                f.File(sink,h,Tail(i),truth[a.field].pos);
                if (sink && task==Task::Close) sink->AirDecision(h,Tail(i),f.pos,"Ground weapons remaining",
                    a.armed?"CAS load × 1":"CAS load × 0");
                Emit(sink,i,a,f,h,"Takeoff",task==Task::Close?"Forward report":!pair?"Patrol refuelling":orders.empty()?"Sector cover":orders);
            }
            return !best.empty();
        };
        int station=0, request=-1;
        double high=-1., urgent=0., pressure=0.,lowShare=0.;
        for (std::size_t k=0;k<line.SectorCount();++k) {
            const int sector=static_cast<int>(k);
            const double weight=k<shares.size()?shares[k]:0.;
            const double rotation=.12*std::cos(2.*3.14159265359*(k/ double(line.SectorCount())-h/6.));
            double score=(.2+weight+rotation)/(1.+occupied[sector]*3.);
            double recent=0.,low=0.;
            if (adaptive_) {
                for (const auto& entry:history_) {
                    const auto& w=entry.second;
                    if (w.sector!=sector) continue;
                    const double strength=w.quality*std::exp(-2.*std::max(0.,h-w.at));
                    recent+=strength;
                    if (w.height<=0.) low+=.5*strength;
                    else if (w.height<2000.) low+=strength;
                }
                const double gap=last_cover_.count(sector)?Clamp01((h-last_cover_.at(sector))/2.):1.;
                const double variety=duty_.def.traits.creativity+.4*duty_.Quirk("axis_vary");
                score=(.14+weight*(1.+duty_.Quirk("doctrine_weight"))+.42*gap+
                       watch_skill_*.45*std::min(1.5,recent)+watch.Uniform(0.,.25*variety))/(1.+occupied[sector]*3.);
            }
            if (score>high) { high=score;station=sector;pressure=recent;lowShare=low/std::max(.001,recent); }
            if (pic && h>=covered_[sector]) {
                const double need=Request(*pic,sector,h)*(1.+weight);
                if (need>urgent) {urgent=need;request=sector;}
            }
        }
        if (joint && request>=0 && (!network_ || !army_.empty()) && visibility_>=.3) {
            // The two desks compete for fresh requests, not aircraft.
            // A pair already outbound owns its sector until it clears.
            std::vector<std::pair<double,int>> queue;
            for (std::size_t k=0;k<line.SectorCount();++k) {
                const int sector=static_cast<int>(k);
                if (h<covered_[sector]) continue;
                const double need=Request(*pic,sector,h);
                if (need<=0.) continue;
                const bool busy=std::any_of(active_.begin(),active_.end(),[&](const auto& item) {
                    const auto& flight=item.second;
                    return flight.task==Task::Close && flight.phase!=Phase::Home && flight.sector==sector;
                });
                if (!busy) queue.emplace_back(-need*(1.+(k<shares.size()?shares[k]:0.)),sector);
            }
            std::sort(queue.begin(),queue.end());
            const int first=helicopter_first_?1:0;
            for (int desk:{first,1-first}) {
                if (h<support_due_[desk]) continue;
                for (const auto& entry:queue) {
                    const int sector=entry.second;
                    if (h<covered_[sector]) continue;
                    auto mark=SectorPoint(line,pic,static_cast<std::size_t>(sector));
                    double latest=-1.;
                    for (const auto& report:pic->axes) {
                        if (report.sector!=sector || report.observed_h<=latest || report.observed_h>h || h-report.observed_h>6.) continue;
                        mark=line.PointAt(report.along_m)+line.InwardNormal(report.along_m)*report.depth_m;
                        latest=report.observed_h;
                    }
                    double priority=-1.;
                    for (const auto& unit:pic->units) {
                        if (unit.out || !unit.located || unit.sector!=sector || unit.source!=groundwar::PictureSource::Contact ||
                            unit.contact_h>h || h-unit.contact_h>6.) continue;
                        const double value=unit.power/(1.+h-unit.contact_h);
                        if (value>priority) {priority=value;mark=unit.contact;}
                    }
                    mark.z=700.;
                    if (!launch(Task::Close,sector,mark,false,nullptr,-1,desk)) continue;
                    covered_[sector]=h+(d.support_runs?.14:.20);
                    support_due_[desk]=h+(d.support_runs?(desk?.20:.16):(desk?.30:.25));
                    helicopter_first_=desk==0;
                    break;
                }
            }
        } else if (!joint && request>=0 && h>=next_close_ && (!network_ || !army_.empty())) {
            Vec3 mark=SectorPoint(line,pic,static_cast<std::size_t>(request));
            if (perception_ && ground && pic) {
                double recent=0.;
                for (std::size_t k=0;k<ground->Axes().size() && k<pic->axes.size();++k) {
                    const auto& axis=ground->Axes()[k];
                    const auto& report=pic->axes[k];
                    if (axis.sector!=request || report.observed_h<=recent || report.observed_h>h || h-report.observed_h>6.) continue;
                    recent=report.observed_h;
                    mark=line.PointAt(axis.along_m)+line.InwardNormal(axis.along_m)*report.depth_m;
                }
            }
            mark.z=700.;
            if (launch(Task::Close,request,mark)) {
                covered_[request]=h+1.;next_close_=h+.35;
            }
        }
        if (probe && !tankers) for (const auto& item:active_) {
            const auto& f=item.second;
            if (f.task!=Task::Patrol || !rear.fleet_[item.first].Probe() || f.phase!=Phase::Hold) continue;
            launch(Task::Tanker,f.sector,f.goal);break;
        }
        const double hour=std::fmod(h+d.theatre.start_hour,24.);
        const bool night=hour<d.own_air.duty.night_to_h || hour>=d.own_air.duty.night_from_h;
        if (d.own_air.alert_pairs<=0) return;
        // The duty desk sees only received plots. Several converging reports
        // can clear ready pairs from a threatened runway, including on a feint.
        if (d.OuterAir() && reporting_) for (auto field:rear.fields_) {
            if (h<fieldAlert_[field]) continue;
            const auto base=truth[field].pos;
            std::set<std::string> groups;
            double risk=0.;
            for (const auto& contact:desks_.National()) {
                const auto& report=contact.second;
                const auto& plot=report.fix;
                const double age=(h-plot.observed)*3600.;
                if (plot.friendly || age<0. || age>90. || report.PlanningWeight()<=0. ||
                    plot.estimated_velocity.HorizontalLength()<30.) continue;
                const auto projected=plot.PlanningPoint(h);
                const auto dir=plot.estimated_velocity.Normalized();
                const auto delta=base-projected;
                const double ahead=Dot(delta,dir);
                if (ahead<=0. || ahead>135000. || (delta-dir*ahead).HorizontalLength()>24500.) continue;
                if (groups.insert(plot.subject).second)
                    risk+=report.PlanningWeight()*(1.-age/150.)*(ahead<70000.?1.5:1.);
            }
            if (groups.size()<2 || risk<1.0-.35*watch_skill_) continue;
            orders="Field alert · "+truth[field].id+" · converging tracks "+std::to_string(groups.size());
            auto point=base;point.z=3400.;
            if (launch(Task::Patrol,line.SectorOf(point),point,true,nullptr,static_cast<int>(field))) {
                fieldAlert_[field]=h+1./30.;
                if (sink) sink->AirDecision(h,truth[field].id,base,"Field scramble",orders);
            }
        }
        if (patrols<2*d.own_air.gci.channels) for (const auto& report:priorities_) {
            bool tasked=false;
            for (const auto& item:active_) if (item.second.raid==report.first && item.second.phase!=Phase::Home) tasked=true;
            if (adaptive_) orders="Alert pair · "+report.second.source+" · "+duty_.def.name;
            auto gate=report.second.pos;
            if (!HomeVector(home_map_.get(),report.second,h,gate)) continue;
            if (!tasked && launch(Task::Patrol,line.SectorOf(gate),gate,true,&report.second)) {
                for (auto& item:active_) if (item.second.started==h && item.second.task==Task::Patrol) {
                    auto& f=item.second;
                    f.goal=VectorPoint(report.second,f.pos,h,rear.fleet_[item.first]);
                    f.raid=report.first; f.last_plot=h;f.goal.z=f.goal.z>0.?std::clamp(f.goal.z,900.,5500.):2500.;
                    f.last_observed=report.second.observed;
                    Link(h,item.first,rear.fleet_[item.first],f,report.second,true,sink);
                    Emit(sink,item.first,rear.fleet_[item.first],f,h,"Scramble",report.second.source+" → raid/"+std::to_string(f.raid));
                }
                next_pair_=h+1./6.;return;
            }
        }
        // Keep a sector pair available when every airborne patrol is committed.
        const bool needCover=adaptive_ && patrols>=2 && !priorities_.empty() &&
            std::none_of(active_.begin(),active_.end(),[](const auto& item) {
                const auto& f=item.second;
                return f.task==Task::Patrol && f.phase!=Phase::Home && f.raid<0;
            });
        if (h<next_pair_ || patrols>=2*d.own_air.alert_pairs*(night?1:2)+(needCover?2:0)) return;
        const auto k=static_cast<std::size_t>(station);
        const auto& sector=line.Sector(k);
        bool low=(tick_/10)%2==0;
        double interval=1./6.;
        if (adaptive_) {
            const bool responding=pressure>.12;
            const double heightBias=duty_.Quirk("low_level")-duty_.Quirk("medium_altitude");
            low=watch.Chance(ClampTo(.5+.3*heightBias+(responding?(lowShare-.5)*watch_skill_:0.),.12,.88));
            const bool cross=watch.Chance(.12+.35*duty_.def.traits.creativity+.2*duty_.Quirk("axis_vary"));
            patrolAngle=cross?watch.Uniform(.45,.94):watch.Uniform(-.22,.22);
            if (watch.Chance(.5)) patrolAngle=-patrolAngle;
            patrolScale=watch.Uniform(.72,1.18);
            interval=watch.Uniform(.15,.32)*(responding?.8:1.1);
            orders=std::string(responding?"Reported activity":"Coverage gap")+" · "+(low?"low":"high")+
                   (cross?" crossing patrol":" sector patrol")+" · "+duty_.def.name+" · "+duty_.quirks.front().name+
                   " · judgement "+std::to_string(std::lround(watch_skill_*100.))+"%";
        }
        auto zone=command::AlertZoneOf(d.own_air,SectorPoint(line,pic,k),
            -line.InwardNormal(.5*(sector.from_m+sector.to_m)),low,seed,static_cast<unsigned>(tick_));
        if (adaptive_) {
            const auto normal=line.InwardNormal(.5*(sector.from_m+sector.to_m));
            auto shifted=zone.centre+Vec3{-normal.y,normal.x,0.}*watch.Uniform(-16500.,16500.)+
                normal*watch.Uniform(-4000.,14000.);
            if (InHome(shifted)) zone.centre=shifted;
        }
        zone.centre.z=zone.alt_m;
        if (needCover) orders="Relief patrol · committed sectors";
        if (launch(Task::Patrol,station,zone.centre)) {
            next_pair_=h+interval;
            last_cover_[station]=h;
        }
    }
public:
    void AssignDuty(const AirWarData& d,unsigned seed,const std::string& commander,const Traits& traits) {
        // A repeatable duty desk under the sector commander. No access to
        // the opposing staff roster or their upcoming missions.
        auto draw=Rng(seed).Fork(Fnv1a("fighter_rgt_duty/"+commander));
        duty_=Officer{};
        duty_.def.name=commander.empty()?"Sector duty":commander;
        duty_.def.traits=traits;
        duty_.def.skills.planning=Clamp01(.30+.42*traits.methodical+draw.Uniform(-.16,.24));
        const char* choices[]={"pattern_breaker","by_the_book","low_level_purist","medium_altitude_man"};
        const auto* perk=d.Quirk(choices[static_cast<int>(draw.Uniform()*4.)]);
        if (perk) duty_.quirks.push_back(*perk);
        adaptive_=d.adaptive_tasking && perk;
    }
    Vec3 Position(std::size_t tail) const {return active_.at(tail).pos;}
    bool Acquired(std::size_t tail,const std::string& subject,double h) const {
        const auto& fix=active_.at(tail).pursuit;
        return fix.subject==subject && h>=fix.observed && (h-fix.observed)*3600.<=10.0001;
    }
    FightLoad Remaining(std::size_t tail) const { return active_.at(tail).load; }
    // Command and radio clocks stay at 30 seconds. Movement, fire control
    // and ordnance share a two-second clock across every airborne group.
    static constexpr int slices=15;
    int slice_=0;
    double NextScan() const { return slice_*(step/slices)/3600.; }
    bool CommandScan() const { return slice_%slices==1; }
    // A played post can pass on only a real, transmitted, locally plotted
    // return. Its number has no identity in the strategic flight catalogue.
    void PostSlip(double h,const std::string& slip,Vec3 from,Vec3 where,double observed,
                  const AirWarData& d,const std::vector<ObjectState>& truth) {
        command::AirPlot p;
        p.kind=command::AirSource::Battery;p.advisory=true;
        p.post_copy=true;p.description="PU-12M · ASPD-U · regiment copy";
        auto& r=p.fix;
        r.subject="report/"+slip;r.source="bty21_cp";r.sensor=from;
        r.pos=where;r.pos.z=0.;r.sigma=1500.;r.observed=observed;r.due=h;
        r.station=truth.size();
        Submit(std::move(p),h,d,truth);
    }
    // In a played campaign the mission owns its own aircraft. Sample only
    // background groups here, with no strategic pilot or weapon progression.
    double next_watch_scan_h_=0.;
    template<class Airborne,class WeatherAt>
    void WatchUntil(double until,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,
                    const RearServices& rear,const AirWarData& d,const std::vector<ObjectState>& truth,
                    ReviewObserver* sink,unsigned seed,WeatherAt weather) {
        if (!lines_.Enabled()) return;
        reporting_=true;perception_=true;seed_=seed;visual_errors_=d.visual_errors;
        desks_.Corroboration(d.corroborate_sightings);
        if (airborne.empty() && collecting_.empty()) {
            next_watch_scan_h_=std::max(next_watch_scan_h_,(std::floor(until*3600.+1.e-7)+1.)/3600.);
            StepPostSlips(until,d,truth,sink);
            RadarModes(until,d,truth,sink,false);
            return;
        }
        while (next_watch_scan_h_<=until+1.e-10) {
            const double h=next_watch_scan_h_;
            next_watch_scan_h_+=1./3600.;
            const auto sky=weather(h);
            const auto hour=std::fmod(h+d.theatre.start_hour,24.);
            const bool dark=hour<d.own_air.duty.night_to_h || hour>=d.own_air.duty.night_from_h;
            const double weatherFactor=sky==Weather::Poor?.23:sky==Weather::Cloudy?.72:1.;
            visibility_=weatherFactor*(dark?.17:1.);
            airVisibility_=weatherFactor*AirLight(hour,d.own_air.duty.night_to_h,d.own_air.duty.night_from_h);
            Sweep(h,1.,airborne,packages,d,truth,sink,seed,rear,true);
            TickBoards(h,d,truth,sink);
        }
    }
    void StepPostSlips(double h,const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink) {
        if (!lines_.Enabled()) return;
        for (double due=desks_.NextEvent();due<=h+1.e-10;due=desks_.NextEvent()) TickBoards(due,d,truth,sink);
        if (desks_.Pending()) TickBoards(h,d,truth,sink);
    }
    const command::AirLines& Lines() const {return lines_;}
    const command::TrafficLog& Traffic() const {return desks_.Traffic();}
    const command::AirPicture::Board& SectorPictures() const {return desks_.Sectors();}
    void ConnectLines(const AirWarData& d) {
        if (d.integrated_air && d.national_picture && d.sector_reports && d.field_perception && d.theatre.year>=1985)
        {
            auto layout=d.air_lines;
            layout.workshops=d.signal_service;
            lines_.Init(layout);
        }
    }
    std::map<std::string,double> inspected_;
    void InspectLines(double h,const std::vector<ObjectState>& truth) {
        if (!lines_.Def().workshops) return;
        for (const auto& st:truth) if (st.wrecked_h>=0. && st.wrecked_h<=h) {
            const auto it=inspected_.find(st.id);
            if (it!=inspected_.end() && it->second>=st.wrecked_h) continue;
            inspected_[st.id]=st.wrecked_h;
            lines_.Impact(st.pos,h);
        }
    }
    void SampleLines(double h,const AirWarData& d,const std::vector<ObjectState>& truth) {
        if (lines_.Def().exchanges.empty()) return;
        std::size_t index=0;
        lines_.Sample(h,[&](const std::string& id){
            if (index==signal_hosts_.size()) signal_hosts_.push_back(static_cast<std::size_t>(d.theatre.IndexOf(id)));
            const auto j=signal_hosts_[index++];
            return j<truth.size() && Working(truth[j])?truth[j].function:0.;
        });
    }
    const command::AirPicture::Board& NationalAirPicture() const {return desks_.National();}
    void Terrain(const RouteGround* terrain) { terrain_=terrain; }
    // One clock for both sides. Local sightings expire independently of flight plans.
    void React(Package& p,PackageRun& run,ResolveContext& c,double h) {
        if (!reactive_ || !c.rear) return;
        const auto& d=*c.data;
        const auto* doc=d.air_combat.Doctrine(d.faction.id);
        const double doctrine=doc?doc->skill:.5;
        // Release only already allocated fighter reserves. Their own controlling
        // post must have a recent report on the approach to the package.
        if (!watchReports_.empty() && d.OuterAir()) {
            bool authority=false;
            for (const auto& rule:d.faction.c2.authority)
                if (rule.post=="radar_control" && rule.act=="scramble" && rule.from_year<=d.theatre.year) authority=true;
            if (authority) for (const auto fi:run.order) {
                auto& fl=p.flights[fi];
                if (fl.aborted || run.FlightDone(p,fi) || fl.route.size()<4 || fl.route.front().tag!="takeoff" ||
                    (fl.role!=FlightRole::Sweep && fl.role!=FlightRole::Cap && fl.role!=FlightRole::Escort)) continue;
                const auto& base=fl.route.front();
                const auto flight="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
                const double delay=90.+90.*(1.-doctrine);
                const double advance=(base.t_h-h)*3600.-delay;
                if (advance<30. || advance>420. || advancedFlights_.count(flight) || alertRunway_[base.feature]>h) continue;
                const FlightCue* cue=nullptr;
                double nearest=125000.;
                for (const auto& item:watchReports_) {
                    const auto& fix=item.second;
                    if (!fix.Valid(h)) continue;
                    const double distance=Dist2d(fix.point,fl.route[2].pos);
                    if (distance<nearest) {nearest=distance;cue=&fix;}
                }
                if (!cue) continue;
                advancedFlights_.insert(flight);
                alertRunway_[base.feature]=h+delay/3600.;
                // Keep the original objective time. A measured fix biases the
                // join towards the threatened flank. Updates use normal GCI.
                fl.route.front().t_h-=advance/3600.;
                auto& join=fl.route[1];
                join.t_h-=.5*advance/3600.;
                auto offset=cue->point-join.pos;offset.z=0.;
                join.pos=join.pos+offset.Normalized()*std::min(advance*40.,offset.Length()*.15);
                if (c.review) c.review->AirDecision(h,base.feature,base.pos,"Alert launch",
                    fl.callsign+" · "+cue->source+" · departure advanced "+std::to_string(int(advance))+" s");
            }
        }
        for (const auto fi:run.order) {
            auto& fl=p.flights[fi];
            const auto* model=d.faction.Aircraft(fl.aircraft);
            if (d.pilot_mode==2 && model && model->drone) continue;
            if (!fl.ActingLead() || fl.aborted || run.fight_home[fi] || fl.lost>=fl.count || fl.role==FlightRole::Missile ||
                run.FlightDone(p,fi) || fl.route.empty() || h<fl.route.front().t_h || h>=fl.route.back().t_h) continue;
            double agl=0.;
            auto at=FlightPositionAt(fl,h,&agl);at.z=agl;
            at=fl.FormationFix(h,at);agl=at.z;
            const auto id="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
            double skill=doctrine;
            if (c.staff && fl.officer>=0 && fl.ActingLead()==1 && static_cast<std::size_t>(fl.officer)<c.staff->officers.size()) {
                const auto& officer=c.staff->officers[static_cast<std::size_t>(fl.officer)];
                skill=.5*(doctrine+officer.Effective(officer.def.skills.airmanship));
            }
            const auto leadPilot=crews_.find(id+"/member/"+std::to_string(fl.ActingLead()));
            const auto* leadCrew=leadPilot==crews_.end()?nullptr:&leadPilot->second;
            const bool escort=fl.role==FlightRole::Escort || fl.role==FlightRole::Cap || fl.role==FlightRole::Sweep;
            const auto sets=d.sensors.Of(fl.aircraft,SensorKind::Radar,d.theatre.year,false);
            const auto nose=fl.route[run.next_leg[fi]+1].pos-at;
            FlightCue best;
            const auto previous=run.priority_contact[fi];
            for (const auto& item:active_) {
                const auto& own=item.second;
                if (own.pos.z<50. || (own.pos-at).Length()>150000.) continue;
                const auto tail=Tail(item.first);
                const auto key=id+"/"+tail;
                FlightCue sight;
                for (int back=25;back>=0;back-=5) {
                    const double when=h-back/3600.;
                    if (when<own.started || when<fl.route.front().t_h) continue;
                    const auto point=own.pos+(own.previous-own.pos)*(back/step);
                    if (point.z<50.) continue;
                    double altitude=0.;
                    auto here=FlightPositionAt(fl,when,&altitude);here.z=altitude;
                    here=fl.FormationFix(when,here);altitude=here.z;
                    const auto delta=point-here;
                    const double range=delta.Length();
                    if (range>100000.) continue;
                    const auto heading=back?at-here:nose;
                    const bool ahead=delta.x*heading.x+delta.y*heading.y>.5*delta.HorizontalLength()*heading.HorizontalLength();
                    const bool focused=previous==tail && run.warned_until.count(fi) && run.warned_until.at(fi)>=h;
                    const double contrast=AirContrast(here,point)*(focused?1.3:1.);
                    const double glimpse=AirGlimpse(range,9500.*visibility_*contrast,focused);
                    double reach=sets.empty()?0.:sets.front()->by_hand_m;
                    if (delta.z < -300. && !sets.empty()) reach=sets.front()->clutter_m>0.?sets.front()->clutter_m:.5*reach;
                    const bool possible=point.z>7500. && range<30000.*visibility_;
                    if (!glimpse && range>=reach && !possible) continue;
                    if (terrain_ && !terrain_->LineOfSight(here,altitude,point,point.z)) continue;
                    const auto sample=back?key+"/"+std::to_string(back):key;
                    const double weight=back?.32:1.;
                    const bool visual=glimpse>0. && Draw("eye/"+sample)<weight*glimpse*(.4+.55*skill)*(ahead?1.:.55);
                    const bool radar=(!leadCrew || !leadCrew->SilentAt(when)) && range<reach && (fl.aircraft=="mig21mf"?InSearchSector(fl.aircraft,heading,delta):ahead)
                        && Draw("set/"+sample)<weight*(.45+.5*skill)*(1.-.6*range/reach);
                    const bool trail=!back && possible && Draw("trail/"+sample)<skill*.65;
                    if (!visual && !radar && (!trail || !sight.subject.empty())) continue;
                    if (trail && !visual && !radar && c.review) c.review->AirTrail(when,id,tail,point,true);
                    if (radar && c.review) c.review->AirSearch(when,id,tail,point,true);
                    const bool identified=visual && Sight(when,c.review,id,here,tail,point,true,true,
                        c.rear->fleet_[item.first].Rotary()?"Helicopter":"Fixed-wing aircraft",false,false,contrast);
                    const double grid=visual?250.:radar?1000.:5000.;
                    Vec3 estimate{grid*std::round(point.x/grid),grid*std::round(point.y/grid),250.*std::round(point.z/250.)};
                    sight={tail,{},estimate,when,-1,visual,identified || sight.identified,true,!visual && !radar};
                }
                best.Consider(sight,at,h,previous);
            }
            const auto& radio=d.faction.radio;
            const bool silent=(leadCrew && leadCrew->emissions.listen_only) ||
                (!escort && (best.point-at).Length()>9000. && Draw("silence/"+id)<radio.discipline);
            // React follows Advance, which has already incremented tick_.
            // Timestamp both sides by the observation clock.
            if (!silent && best.Valid(h)) voice_.Report(static_cast<int>(std::lround(h*3600./step)),id,best);
            const auto copied=voice_.copied.find(id);
            if (copied!=voice_.copied.end() && (!orders_only_ || !best.local)) best.Consider(copied->second,at,h,previous);
            auto contact=best.point;
            const auto evidence=best.Valid(h)?best.Evidence():std::string{};
            // A recent launch cue is a reason to evade, never an air track.
            if (evidence.empty() && !escort && h>=run.next_turn[fi]) {
                for (const auto& ev:run.events) {
                    if (ev.kind!=AirEvent::Kind::LaunchSeen || ev.flight!=static_cast<int>(fi) ||
                        h<ev.t_h || h-ev.t_h>30./3600. || Dist2d(ev.where,at)>18000.*visibility_ ||
                        Draw("flash/"+id+ev.object_id)>skill ||
                        (terrain_ && !terrain_->LineOfSight(at,agl,ev.where,30.))) continue;
                    const auto* type=d.faction.Aircraft(fl.aircraft);
                    const double len=nose.HorizontalLength();
                    if (type && len>1. && h>fl.route[run.next_leg[fi]].t_h &&
                        RedirectFlight(p,run,fi,at+Vec3{-nose.y,nose.x,0.}*(2500./len),h,type->cruise_mps,false)) {
                        run.next_turn[fi]=h+180./3600.;
                        if (c.review) c.review->AirDecision(h,id,at,"Evade","Ground launch flash or trail");
                    }
                    break;
                }
            }
            if (evidence.empty()) {
                if (run.warned_until.count(fi) && run.warned_until[fi]<h) {
                    run.warned_until.erase(fi);run.priority_contact.erase(fi);run.air_choice.erase(fi);
                    if (c.review) c.review->AirDecision(h,id,at,"Contact faded","Continue assigned route");
                }
                continue;
            }
            const bool changed=previous!=best.subject;
            if (d.pilot_mode) pilot_reports_[id]=best;
            run.priority_contact[fi]=best.subject;
            run.warned_until[fi]=h+60./3600.;
            const auto* type=d.faction.Aircraft(fl.aircraft);
            const double range=(at-contact).Length();
            const bool direct=best.local && !best.trail;
            const bool urgent=direct && range<9000.;
            const auto loads=run.stores.find(static_cast<int>(fi));
            bool armed=false;
            for (int slot=1;slot<=fl.count && !armed;++slot) {
                if (!fl.OnTask(slot)) continue;
                if (loads==run.stores.end() || loads->second.size()<static_cast<std::size_t>(slot)) {
                    armed=!d.air_combat.LoadOutFor(fl.aircraft,d.theatre.year,false).Empty();
                } else {
                    const auto& l=loads->second[slot-1];
                    armed=l.gun_s>0. || std::any_of(l.missiles.begin(),l.missiles.end(),[](int n){return n>0;});
                }
            }
            const bool engage=urgent && best.identified && best.Age(h)<=10.0001 && armed &&
                (escort || fl.role==FlightRole::Strike || fl.role==FlightRole::Dead || fl.role==FlightRole::Sead ||
                 fl.role==FlightRole::Hunter || fl.role==FlightRole::Decoy);
            const auto explain=[&](const std::string& action,const std::string& why) {
                const auto key=action+(action=="Monitor"?"":best.subject)+evidence;
                if (c.review && run.air_choice[fi]!=key)
                    c.review->AirDecision(h,id,at,action,evidence+" · "+best.subject+" · "+why);
                run.air_choice[fi]=key;
            };
            const bool investigate=escort && armed;
            const bool controlled=!best.local && (best.source.find("AWACS warning")==0 ||
                best.source.find("Ground control warning")==0);
            if (controlled && type && investigate) {
                auto& last=visiting_plots_[id+"|"+best.source+"|"+best.subject];
                if (last.subject.empty() || best.observed>last.observed) {
                    command::SectorReport fix;
                    fix.subject=best.subject;fix.pos=best.point;fix.observed=best.observed;
                    fix.manual=best.source.find("Ground control")==0;
                    fix.sigma=fix.manual?1500.:1000.;
                    if (orders_only_) {
                        fix.estimated_velocity=best.course;fix.confidence=best.motion;
                    } else fix.UpdateMotion(last);
                    last=fix;
                }
                if (best.observed==last.observed) {
                    const auto draw=em::Uniform01(em::DrawHash(seed_,em::Stream::AirCombat,
                        em::StringKey(id+best.subject),static_cast<unsigned>(std::lround(last.observed*3600.)),66u));
                    contact=last.Project(at,h,type->cruise_mps,draw);
                }
            }
            // An unfavourable picture can veto the task even when its report
            // is too imprecise to steer a pursuit. Never use the opposing roster.
            const bool probing=fl.role==FlightRole::Cap && std::any_of(fl.route.begin(),fl.route.end(),
                [](const RoutePoint& wp){return wp.tag=="probe";});
            if (d.OuterAir() && type && (!escort || probing) && !fl.breakOff && !best.trail &&
                !best.relief && best.Age(h)<42. && h>=run.next_turn[fi] && agl>60.) {
                bool covered=false;
                double help=1.e9;
                for (const auto& pair:crews_) {
                    const auto& ally=pair.second;
                    if (!ally.fighterCover || pair.first.find("raid/")!=0 || pair.first.find(id+"/")==0 ||
                        ally.last<0. || h-ally.last>5./3600. || ally.reserve || !Missiles(ally)) continue;
                    help=std::min(help,Dist2d(ally.pos,at));
                }
                covered=help<22000.;
                const double speed=std::max(30.,type->cruise_mps);
                const double toSafety=fl.hasGate?Dist2d(at,fl.recoveryGate)/speed:120.;
                const double closing=Dot(nose.Normalized()*speed-best.course,(contact-at).Normalized());
                const bool vulnerable=!armed || fl.role==FlightRole::Recce || type->helicopter;
                const bool ahead=Dot(nose.Normalized(),(contact-at).Normalized())>.25;
                const double risk=std::clamp(.10+.24*skill+(vulnerable?.42:0.)+(range<15000.?.22:0.)+
                    (closing>120.?.1:0.)+(toSafety>help/280.?.04:.09)-(covered?.39:0.)-(direct?0.:.09),.06,.98);
                if (range<(vulnerable?54000.:34000.) && (ahead || range<21000. || closing>80.) &&
                    Draw("risk/"+id+"/"+best.subject)<risk) {
                    if (!fl.heldOnce && !fl.released && ahead && range>26000. && !InHome(at) &&
                        h>fl.route[run.next_leg[fi]].t_h && RedirectFlight(p,run,fi,at+(at-contact).Normalized()*12000.,h,speed,false)) {
                        fl.heldOnce=true;run.next_turn[fi]=h+90./3600.;
                        explain("Hold short","Delay entry · request fighter cover");continue;
                    }
                    fl.breakOff=true;
                    fl.splitReturn=!escort && fl.count>1 && !covered && Draw("split/"+id)<risk;
                    fl.dashUntil=h+std::clamp(toSafety,45.,170.)/3600.;
                    explain(fl.splitReturn?"Split and withdraw":"Break off",controlled?"Controller warning · return ordered":
                        covered?"Pilot decision · return under cover":"Pilot decision · unsupported");
                    for (int slot=1;slot<=fl.count;++slot) fl.withdrawn.insert(slot);
                    continue;
                }
            }
            if (orders_only_ && !direct && (escort || !best.local)) {
                if (!controlled || !type || !investigate) {
                    explain("Monitor","Sighting only · maintain assigned course");continue;
                }
                const auto& fix=visiting_plots_.at(id+"|"+best.source+"|"+best.subject);
                const auto old=visiting_orders_.find(id);
                if (fix.observed!=best.observed || !VectorPolicy::Approve(fix,contact,h,
                        old==visiting_orders_.end()?nullptr:&old->second)) {
                    explain("Monitor","No improved solution · retain assignment");continue;
                }
                // Keep the measured point for situational awareness. The route
                // may use the solution only after the pilot accepts the diversion.
            }
            if (investigate && !best.trail) {
                guard_cues_[id]=best;
                // A bodyguard flies a member-level screen. Do not move the
                // package route or start its diversion cooldown at the same time.
                if ((fl.role==FlightRole::Escort || (d.fighter_coordination && fl.role==FlightRole::Sweep)) && std::any_of(p.flights.begin(),p.flights.end(),[&](const auto& peer) {
                    return ProtectedRole(peer.role) && peer.ActingLead() && !peer.aborted && !peer.route.empty() &&
                           peer.route.front().t_h<=h && h<peer.route.back().t_h;
                })) {
                    explain("Guard package","Check threat against protected flight");
                    continue;
                }
            }
            // Information still reaches the flight during a handoff. An
            // acknowledged busy lead cannot be given a new routine diversion.
            if (leadPilot!=crews_.end() && (leadPilot->second.handoff.Busy(h*3600.) ||
                (tactical_handoff_ && leadPilot->second.intent.HoldsControl()))) continue;
            if (type && (h>=run.next_turn[fi] || (urgent && changed)) && range<(investigate?24000.:9000.) &&
                h>fl.route[run.next_leg[fi]].t_h && fl.route[run.next_leg[fi]+1].t_h>h+3./3600.) {
                const auto delta=contact-at;
                const double leg=delta.HorizontalLength();
                const Vec3 dir=leg>1.?Vec3{delta.x/leg,delta.y/leg,0.}:Vec3{1.,0.,0.};
                const Vec3 offset=investigate && leg>500.?dir*std::min(6500.,leg*.6):Vec3{-dir.y,dir.x,0.}*3500.;
                const double desired=investigate?contact.z:at.z+(at.z<1000. || contact.z<at.z?700.:-700.);
                if (RedirectFlight(p,run,fi,at+offset,h,type->cruise_mps,false,desired)) {
                    if (orders_only_ && controlled && investigate)
                        visiting_orders_[id]=visiting_plots_.at(id+"|"+best.source+"|"+best.subject);
                    if (controlled && investigate && c.review) {
                        const auto lead=Dist2d(contact,best.point);
                        c.review->AirDecision(h,id,contact,lead>1.?"Projected intercept":"Last reported area",
                            evidence+" · "+best.subject+" · report age "+std::to_string(std::lround(best.Age(h)))+
                            " s · lead "+std::to_string(std::lround(lead))+" m");
                    }
                    run.next_turn[fi]=h+(urgent?60.:180.)/3600.;
                    explain(investigate?"Investigate":"Evade","Resume assigned route after diversion");
                    continue;
                }
            }
            explain(engage?"Defend":"Monitor",engage?"Close identified contact":
                h<run.next_turn[fi]?"Previous manoeuvre in progress":urgent?"Maintain route through waypoint":"Outside diversion range");
        }
    }
    #include "campaign_engagements.inl"
    // The observing tail can change its own task. It cannot put a local
    // return on the sector board or confer identification on another pilot.
    void Look(Flight& f,const Airframe& a,std::size_t i,double h,int raid,const Vec3& end,
              const std::string& target,const std::string& type,ReviewObserver* sink,double skill,
              const airwar::Flight* route) {
        // Sample both legs at the same instant. A short crossing can fall
        // entirely between campaign ticks. Orders still change at tick end.
        const auto key=Tail(i)+"/"+target;
        bool visual=false,identified=false,radar=false,trail=false;
        double distance=0.,observed=h;
        const bool focused=f.pursuit.subject==target && f.pursuit.Fresh(h);
        Vec3 at{};
        const bool sweep=route && (end-f.pos).Length()<std::max(30000.,f.radar_range)+35000.;
        for (int back=sweep?25:0;back>=0;back-=5) {
            const double when=h-back/3600.;
            if (when<f.started || (route && when<route->route.front().t_h)) continue;
            const Vec3 here=back?f.pos+(f.previous-f.pos)*(back/step):f.pos;
            Vec3 point=end;
            if (back) {
                double height=0.;
                point=FlightPositionAt(*route,when,&height);point.z=height;
                point=route->FormationFix(when,point);
            }
            const auto delta=point-here;
            const double range=delta.Length();
            if (here.z<250. || range>std::max(30000.*visibility_,f.radar_range)) continue;
            if (terrain_ && !terrain_->LineOfSight(here,here.z,point,point.z)) continue;
            const bool forward=delta.x*f.direction.x+delta.y*f.direction.y>.55*delta.HorizontalLength()*f.direction.HorizontalLength();
            const auto suffix=back?"/"+std::to_string(back):std::string{};
            // Partial looks are correlated. Keep the full tick opportunity
            // and give intervening glimpses a reduced chance (game estimate).
            const double weight=back?.32:1.;
            const double contrast=AirContrast(here,point)*(focused?1.3:1.);
            const double glimpse=AirGlimpse(range,9500.*visibility_*contrast,focused);
            const bool eye=glimpse>0. && Draw("look/"+key+suffix)<weight*glimpse*(.35+.6*skill)*(forward?1.:focused?.85:.58);
            const double reach=delta.z < -300.? (f.clutter>0.?f.clutter:.5*f.radar_range):f.radar_range;
            const auto observer=crews_.find(Tail(i));
            const bool hit=(observer==crews_.end() || !observer->second.SilentAt(when)) && range<reach && InSearchSector(f.combat_fit,f.direction,delta) &&
                Draw("scan/"+key+suffix)<weight*(.45+.5*skill)*(1.-.6*range/reach);
            if (!eye && !hit) {
                if (!back && !visual && !radar && point.z>7500. && range<30000.*visibility_ &&
                    Draw("contrail/"+Tail(i)+target)<skill*.65) {
                    trail=true;at=point;
                    if (sink) sink->AirTrail(h,Tail(i),target,point,false);
                }
                continue;
            }
            if (hit && sink) sink->AirSearch(when,Tail(i),target,point,false);
            if (eye && Sight(when,sink,Tail(i),here,target,point,false,true,type,false,false,contrast)) identified=true;
            visual=visual || eye;radar=radar || hit;
            at=point;distance=range;observed=when;
        }
        if (!radar && !visual && !trail) return;
        if (route) {
            const double grid=identified?250.:trail?5000.:1000.;
            Vec3 estimate{grid*std::round(at.x/grid),grid*std::round(at.y/grid),250.*std::round(at.z/250.)};
            f.best.Consider({target,{},estimate,observed,raid,visual,identified,true,trail},f.pos,h,
                f.pursuit.Fresh(h)?f.pursuit.subject:"");
            return;
        }
        if (f.phase==Phase::Home || f.phase==Phase::Combat) return;
        if (f.task==Task::Patrol && !InHome(at)) return;
        if (!radar && !visual && trail) {
            if (f.task==Task::Patrol && f.raid<0 && h-f.local_h>60./3600.) {
                f.local_h=h;f.goal={5000.*std::round(at.x/5000.),5000.*std::round(at.y/5000.),f.station.z};
                f.phase=Phase::Out;f.since=h;
                Emit(sink,i,a,f,h,"Investigate","Possible contrail · unclassified");
            }
            return;
        }
        if (f.task!=Task::Patrol) {
            if (identified && type=="Fixed-wing aircraft" && distance<4500. && f.task==Task::Close) {
                f.phase=Phase::Home; f.since=h;
                Emit(sink,i,a,f,h,"Break off","Close aircraft sighted · abandon support pass");
            }
            return;
        }
        if (!f.HasStores(a) || (f.raid>=0 && f.raid!=raid && h-f.last_plot<60./3600.)) return;

        const bool first=f.raid!=raid || h-f.local_h>60./3600.;

        const double grid=identified?250.:1000.;
        f.goal={grid*std::round(at.x/grid),grid*std::round(at.y/grid),std::clamp(250.*std::round(at.z/250.),500.,6500.)};
        ShiftWing(f);
        f.raid=raid;f.last_plot=f.local_h=h;f.phase=Phase::Out;
        if (first) Emit(sink,i,a,f,h,"Investigate",std::string(identified?"Visual identification":radar?"Onboard radar return":"Visual contact")+" · "+target);
    }
    // Deliberate once per pilot after all flights have been observed. A
    // controller can cue a search, never supply the pilot's local fix.
    void Decide(Flight& f,const Airframe& a,std::size_t i,double h,ReviewObserver* sink) {
        const auto self=Tail(i);
        auto& cue=f.best;
        const auto pilot=crews_.find(self);
        if (cue.Valid(h) && (pilot==crews_.end() || !pilot->second.emissions.listen_only))
            voice_.Report(tick_,self,cue);
        const auto heard=voice_.copied.find(self);
        if (heard!=voice_.copied.end() && (!orders_only_ || !cue.local))
            cue.Consider(heard->second,f.pos,h,f.pursuit.subject);
        if (!cue.Valid(h)) {f.decision.clear();return;}
        if (!cue.trail && f.task==Task::Patrol && (!orders_only_ || cue.local)) guard_cues_[self]=cue;
        const double range=(cue.point-f.pos).Length();
        const bool direct=cue.local && !cue.trail;
        const bool danger=direct && range<9000.;
        const auto note=[&](const std::string& action,const std::string& reason) {
            const auto key=action+(action=="Monitor" || action=="Continue recovery"?"":cue.subject)+cue.Evidence();
            if (key!=f.decision && sink)
                sink->AirDecision(h,self,f.pos,action,cue.Evidence()+" · "+cue.subject+" · "+reason);
            f.decision=key;
        };
        if (f.phase==Phase::Home && !danger) {note("Continue recovery","Return order in force");return;}
        if (f.phase==Phase::Home) {
            note("Continue recovery","Close contact · preserve landing reserve");return;
        }
        if (f.task!=Task::Patrol || !f.HasStores(a)) {
            const bool exposed=(f.task==Task::Close || f.task==Task::Lift || f.task==Task::Support) &&
                !cue.trail && range<(cue.identified?22000.:12000.) && (direct || cue.confirmed);
            if (exposed && (range<4500. || Draw("abort/"+self+"/"+cue.subject)<.55+.3*watch_skill_)) {
                f.phase=Phase::Home;f.since=h;
                auto apart=(f.pos-cue.point).Normalized();
                const auto across=Vec3{-apart.y,apart.x,0.}*(f.wing?-.58:.58);
                if (InHome(f.pos+(apart+across)*6500.)) apart=(apart+across).Normalized();
                f.dodge=apart;f.evading=true;f.dodge_until=h+25./3600.;
                f.manoeuvre="Dash · break contact";
                Emit(sink,i,a,f,h,"Break off","Air threat · separate and return");
            } else if (danger && h>=f.dodge_until && f.phase!=Phase::Combat) {
                const auto away=f.pos-cue.point;
                const double length=away.HorizontalLength();
                f.dodge=length>1.?Vec3{away.x/length,away.y/length,0.}:Vec3{1.,0.,0.};
                f.manoeuvre.clear();f.evading=true;f.dodge_until=h+30./3600.;
                note("Evade","Separate before resuming task");
            } else note("Monitor","Maintain assigned task");
            return;
        }
        if (PilotFlying(self)) {note("Monitor","Pilot retains tactical control");return;}
        if (!InHome(cue.point)) {
            note("Monitor","Outside national airspace · no pursuit");return;
        }
        if (pilot!=crews_.end()) {
            const auto contact=pilot->second.tracks.find(cue.subject);
            if (contact!=pilot->second.tracks.end() && contact->second.watch.until>h*3600.) {
                note("Monitor","Identification pending · maintain assignment");return;
            }
        }
        const bool focused=f.pursuit.Fresh(h) && f.pursuit.subject==cue.subject;
        if (!direct) {
            if (orders_only_) {
                note("Monitor","Sighting only · maintain assigned course");return;
            }
            if (ControlBusy(self,h) || f.pursuit.Fresh(h) || f.phase==Phase::Combat || range>45000. ||
                (f.raid>=0 && f.raid!=cue.raid && h-f.last_plot<60./3600.)) {
                note("Monitor","Keep current assignment");return;
            }
            f.goal=cue.point;f.goal.z=std::clamp(f.goal.z,900.,6500.);
            f.phase=Phase::Out;f.local_h=h;f.since=h;
            note("Investigate","Search reported area · unconfirmed");
            return;
        }
        if (f.phase==Phase::Combat && !danger) {note("Monitor","Separating from engagement");return;}
        const bool change=(f.raid>=0 && f.raid!=cue.raid) || (f.pursuit.Fresh(h) && !focused);
        const bool regain=focused && f.searching;
        const bool initial=!focused;
        f.goal=cue.point;f.goal.z=std::clamp(f.goal.z,500.,6500.);
        f.pursuit.Update(cue.subject,f.goal,cue.observed);
        f.raid=cue.raid;f.last_plot=f.local_h=h;f.phase=Phase::Out;f.searching=false;
        if (initial || regain || f.decision.empty()) {
            const std::string action=regain?"Reacquired":change?"Switch target":"Investigate";
            Emit(sink,i,a,f,h,action,cue.Evidence()+" · "+cue.subject+
                (change?" · higher priority local contact":" · pursue local fix"));
        }
        f.decision="Pursue"+cue.subject;
    }
    template<class Airborne,class Posts>
    void Circuits(double h,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,
                  const AirWarData& d,const Posts& posts,const RearServices& rear,ReviewObserver* sink,double support) {
        if (outerSites_.empty() && d.OuterAir()) {
            outerSites_=d.OuterSites();
            for (const auto& post:outerSites_) if (!post.field)
                outerBatteries_.emplace(post.id,BorderStation(post,d.faction.id=="nato"));
        }
        auto& nodes=voice_.nodes;
        nodes.clear();
        for (const auto& item:active_) {
            const auto& f=item.second;
            if (f.pos.z<50.) continue;
            const auto& a=rear.fleet_[item.first];
            auto& node=nodes[Tail(item.first)];
            node={"regiment/"+a.regiment+"/"+std::to_string(f.sector),f.pos,false};
            if (orders_only_ && (f.pursuit.Fresh(h) || (f.raid>=0 && (h-f.last_plot)*3600.<60.)))
                node.covered=f.pursuit.Fresh(h)?f.pursuit.subject:f.vector_cue.report.subject;
        }
        for (const auto& relay:relays_) nodes[relay.first]={"Sector",relay.second,false,150000.,false,std::max(1,channels_)};
        for (const auto& group:airborne) {
            const auto& package=packages[static_cast<std::size_t>(group.package)];
            for (auto fi:group.run.order) {
                const auto& fl=package.flights[fi];
                const auto* model=d.faction.Aircraft(fl.aircraft);
                if (d.pilot_mode==2 && model && model->drone) continue;
                if (fl.aborted || fl.lost>=fl.count || fl.role==FlightRole::Missile || fl.route.empty() ||
                    h<fl.route.front().t_h || h>=fl.route.back().t_h || group.run.FlightDone(package,fi)) continue;
                double z=0.;
                auto at=FlightPositionAt(fl,h,&z);at.z=z;
                at=fl.FormationFix(h,at);
                const auto id="raid/"+std::to_string(package.id);
                nodes[id+"/"+std::to_string(fi+1)]={id,at,true};
            }
        }
        for (const auto& post:posts) {
            const bool awacs=post.kind=="airborne_warning";
            if (!post.alive || (!awacs && post.kind!="radar_control") || post.def<0 ||
                static_cast<std::size_t>(post.def)>=d.faction.c2.posts.size()) continue;
            const auto& def=d.faction.c2.posts[static_cast<std::size_t>(post.def)];
            if (def.from_year>d.theatre.year || def.net.empty() || def.net!=d.faction.radio.air_radio) continue;
            bool allowed=false;
            for (const auto& rule:d.faction.c2.authority)
                if (rule.post==post.kind && rule.act=="warn" && rule.from_year<=d.theatre.year) allowed=true;
            if (!allowed) continue;
            const auto id="post/"+post.id;
            if (awacs && em::Uniform01(em::DrawHash(seed_,em::Stream::AirRadio,em::StringKey(id),
                static_cast<unsigned>(tick_/120),0u))>=support) continue;
            auto at=post.at;at.z=awacs?8000.:20.;
            nodes[id]={def.net,at,true,def.reach_km*1000.,awacs,std::max(1,static_cast<int>(d.faction.radio.gci_channels_per_post))};
            std::set<std::pair<int,int>> cells;
            for (const auto& item:active_) {
                const auto& pos=item.second.pos;
                if (pos.z<100. || (pos-at).Length()>def.reach_km*1000. ||
                    (!awacs && (pos-at).Length()>4120.*(std::sqrt(at.z)+std::sqrt(pos.z))) ||
                    Draw(id+Tail(item.first))>(pos.z<500.?.1:.35) ||
                    (terrain_ && !terrain_->LineOfSight(at,at.z,pos,pos.z))) continue;
                if (!cells.emplace(static_cast<int>(std::round(pos.x/5000.)),static_cast<int>(std::round(pos.y/5000.))).second) continue;
                auto measured=pos;
                const double uncertainty=awacs?1000.:1500.;
                measured.x+=uncertainty*(2.*Draw("east/"+id+Tail(item.first))-1.);
                measured.y+=uncertainty*(2.*Draw("north/"+id+Tail(item.first))-1.);
                voice_.Report(tick_,id,{Tail(item.first),{},measured,h,-1,false,false,true,false});
            }
        }
        // Fixed stations submit measured plots only through an available
        // controlling post. They are not pilot voice receivers themselves.
        for (const auto& watch:outerSites_) {
            if (watch.field) continue;
            const auto& station=outerBatteries_.at(watch.id);
            const auto& gear=station.equipment;
            if (!gear.Watch(0,h*3600.,false)) continue;
            const auto origin=gear.Place(station.pos,0);
            const auto& receiver=gear.parts[0];
            std::string postId;
            for (const auto& node:nodes) if (node.second.enemy && !node.second.airborne &&
                node.second.reach>0. && Dist2d(node.second.point,watch.pos)<=node.second.reach) {
                postId=node.first;break;
            }
            for (const auto& item:active_) {
                const auto pos=item.second.pos;
                const double range=Dist2d(pos,origin);
                if (pos.z<50. || range>watch.radius || range>4120.*(4.+std::sqrt(pos.z)) ||
                    (terrain_ && !terrain_->LineOfSight(origin,16.,pos,pos.z))) continue;
                const auto tail=Tail(item.first);
                if (Draw(watch.id+tail)>.90-.40*range/watch.radius) continue;
                auto measured=pos;
                measured.x+=1000.*(Draw("x"+watch.id+tail)-.5);
                measured.y+=1000.*(Draw("y"+watch.id+tail)-.5);
                if (receiver.model=="p18" || receiver.model=="hawk_search") measured.z=0.;
                if (sink) sink->AirSearch(h,receiver.id,tail,measured,true);
                if (postId.empty() || !gear.Linked()) continue;
                FlightCue cue{tail,receiver.id,measured,h,-1,false,false,true,false};
                if (voice_.Report(tick_,postId,cue)) watchReports_[tail]=cue;
            }
        }
        voice_.Deliver(tick_,h,[&](const std::string& key){return Draw("copy/"+key);},
            [&](const command::AirGroundMessage& m,bool enemy){
                if (!sink) return;
                if (enemy) sink->AirGroundCall(m); else Transmit(sink,m);
            });
        if (sink) for (const auto& copy:voice_.copied)
            sink->AirWarning(h,copy.first,copy.second.subject,copy.second.point,copy.second.observed,
                copy.second.source,nodes.at(copy.first).enemy,command::CourseText(copy.second.course,copy.second.motion));
        for (auto& item:active_) Decide(item.second,rear.fleet_[item.first],item.first,h,sink);
    }
    #include "campaign_warning.inl"
    template<class Airborne>
    void Picture(double h,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,
                 const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink,unsigned seed,const RearServices& rear) {
        plots_.clear();
        network_=d.sector_reports;
        channels_=d.own_air.gci.channels;
        const auto available=[&](std::size_t j){return j<truth.size() && Working(truth[j]);};
        const auto find=[&](const char* id){return static_cast<std::size_t>(d.theatre.IndexOf(id));};
        const auto one=find("sector1_cp"),two=find("sector2_cp");
        if (network_) {
            army_.clear();
            relays_.clear();
            if (perception_) for (const auto* id:{"sector1_cp","sector2_cp","sector1_cp_alt","sector2_cp_alt"}) {
                const auto j=find(id);
                if (!available(j)) continue;
                auto antenna=truth[j].pos;antenna.z=25.;
                relays_.emplace_back(id,antenna);
            }
            for (const auto* id:{"army_hq","army_cp_alt","javor_reserve"}) {
                const auto j=find(id);
                if (available(j)) {army_=id;army_pos_=truth[j].pos;break;}
            }
        }
        for (const auto& group:airborne) {
            const auto& p=packages[static_cast<std::size_t>(group.package)];
            for (const auto fi:group.run.order) {
                const auto& fl=p.flights[fi];
                if (fl.lost>=fl.count || fl.role==FlightRole::Missile || fl.route.empty() || h<fl.route.front().t_h ||
                    h>fl.route.back().t_h || group.run.FlightDone(p,fi)) continue;
                double agl=0.;
                auto at=FlightPositionAt(fl,h,&agl);
                if (network_) at.z=agl;
                at=fl.FormationFix(h,at);agl=at.z;
                if (perception_ && (sink || reactive_)) {
                    const auto target="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
                    const std::string type=fl.role==FlightRole::Helicopter?"Helicopter":"Fixed-wing aircraft";
                    const auto* doc=d.air_combat.Doctrine("ours");
                    for (auto& flying:active_) {
                        auto& own=flying.second;
                        if (reactive_) {
                            Look(own,rear.fleet_[flying.first],flying.first,h,p.id,at,target,type,sink,doc?doc->skill:.5,d.recurrent_air?&fl:nullptr);
                            continue;
                        }
                        if (own.pos.z>0. && (own.pos-at).Length()<=9500.*visibility_)
                            Sight(h,sink,Tail(flying.first),own.pos,target,at,false,true,type);
                    }
                    for (std::size_t j=0;j<truth.size();++j) {
                        const auto& site=truth[j];
                        if ((site.pos-at).Length()>9500.*visibility_ || !Working(site)) continue;
                        const auto kind=d.theatre.objects[j].kind;
                        if (kind!=ObjectKind::EwRadar && kind!=ObjectKind::Airfield) continue;
                        Sight(h,sink,site.id,site.pos,target,at,false,true,type);
                    }
                }
            }
        }
        if (reporting_) {
            // One control assignment per raid. The desks retain each flight.
            for (const auto& item:desks_.Sectors()) {
                const auto& p=item.second;
                if (!p.Usable(h)) continue;
                if (CanVector(p.fix,h)) Recommend(p.fix);
                else {
                    // Keep outbound evidence to stand down an existing intercept.
                    auto& outbound=plots_[p.fix.raid];
                    if (outbound.raid<0 || p.fix.observed>outbound.observed) outbound=p.fix;
                }
            }
            for (const auto& item:warning_batch_) plots_[item.first]=item.second;
            warning_batch_.clear();
            return;
        }
        for (auto& candidate:warning_batch_) {
            auto& report=candidate.second;
            if (!network_) {plots_[candidate.first]=report;continue;}
            const bool north=one<truth.size() && (two>=truth.size() ||
                Dist2d(report.sensor,truth[one].pos)<=Dist2d(report.sensor,truth[two].pos));
            const auto primary=north?one:two;
            const auto alternate=find(north?"sector1_cp_alt":"sector2_cp_alt");
            report.receiver=available(primary)?primary:available(alternate)?alternate:find("javor_cp");
            if (!available(report.receiver)) continue;
            const auto& post=truth[report.receiver];
            report.controller=post.id;report.post=post.pos;
            report.manual=report.receiver!=primary || post.function<.7 || !d.own_air.gci.automated;
            if (report.manual) {
                auto rules=d.own_air.gci;rules.automated=false;
                command::OwnGciPicture link;
                link.Init(rules,report.sensor,seed,em::StringKey(report.source)^static_cast<unsigned>(tick_));
                report.due=report.observed+link.AgeS(1)/3600.;
            }
            board_.Send(report);
        }
        warning_batch_.clear();
        if (!network_) return;
        board_.Step(h,available,[&](const Plot& r){
            if (!sink) return;
            sink->SectorContact(h,r,r.controller,"Board update");
            sink->SectorContact(h,r,"","Warning report");
            if (r.source.find("tail/")==0) return; // pilot call was already recorded
            Call(sink,h,r.source,r.sensor,r.controller,r.post,r.manual?"Manual board · report":"Automated plot · report",
                 Track(r)+" · received after "+std::to_string(std::lround((h-r.observed)*3600.))+" s");
        });
        plots_=board_.Guidance();
    }
    ScrambleOffer Offer(const RearServices& rear,const Vec3& at,int raid) const {
        ScrambleOffer best;
        double closest=reactive_?30000.:60000.;
        for (const auto& item:active_) {
            const auto& f=item.second;
            const auto& a=rear.fleet_[item.first];
            const double distance=Dist2d(f.pos,at);
            if (reactive_ && f.raid!=raid) continue;
            if (f.pos.z<300. || f.task!=Task::Patrol || (f.phase!=Phase::Hold && f.phase!=Phase::Out) || (f.raid!=raid && (f.raid>=0 || distance>25000.)) || !f.HasStores(a) || distance>=closest) continue;
            if (f.best.local && f.best.identified && f.best.raid==raid && distance<9000. &&
                Acquired(item.first,f.best.subject,(tick_-1)*step/3600.)) {
                best={at,a.regiment,a.type,{item.first},distance};closest=distance;
            }
            for (const auto& other:active_) {
                const auto& b=rear.fleet_[other.first];
                if (other.second.pursuit.Fresh((tick_-1)*step/3600.) && other.second.raid!=raid) continue;
                if (other.first==item.first || other.second.pos.z<300. || other.second.task!=Task::Patrol || (other.second.phase!=Phase::Hold && other.second.phase!=Phase::Out) ||
                    other.second.started!=f.started || !other.second.HasStores(b) || b.type!=a.type || b.regiment!=a.regiment) continue;
                if (terrain_ && Dist2d(other.second.pos,f.pos)>15000.) continue;
                best={at,a.regiment,a.type,{item.first,other.first},distance};closest=distance;break;
            }
        }
        return best;
    }
    void Engage(RearServices& rear,const ScrambleOffer& offer,const AbstractFightResult& result,double h,ReviewObserver* sink) {
        for (int n=0;n<result.dispatched && static_cast<std::size_t>(n)<offer.aircraft.size();++n) {
            const auto i=offer.aircraft[static_cast<std::size_t>(n)];
            auto& a=rear.fleet_[i];
            auto& f=active_.at(i);
            if (!result.found && recurrent_) {
                if (f.pursuit.Fresh(h)) { f.phase=Phase::Out;f.goal=f.pursuit.Predict(h); }
                f.searching=true;
                Emit(sink,i,a,f,h,"Search",f.pursuit.Fresh(h)?"No new fix · estimated course · "+f.pursuit.subject:
                    "No local fix · continue search on last vector");
                continue;
            }
            const bool defend=result.challenged;
            if (!defend) {
                f.phase=Phase::Combat;f.since=h;f.goal=f.pos;
                Emit(sink,i,a,f,h,"Intercept",result.found?"Contact":"Search unsuccessful");
            } else if (sink) sink->AirDecision(h,Tail(i),f.pos,"Defend","Opposing flight initiated encounter");
            if (network_ && !f.wing && plots_.count(f.raid) && static_cast<std::size_t>(n)>=result.ours_lost.size()) {
                const auto& r=plots_.at(f.raid);
                Call(sink,h,Tail(i),f.pos,r.controller,r.post,"Flight lead · contact report",
                     "Group "+std::to_string(f.raid)+(result.found?" · contact made":" · no contact"));
            }
            if (result.found && a.armed && f.task==Task::Patrol) {a.armed=false;++rear.book_.used[AirLoads];}
            if (static_cast<std::size_t>(n)<result.ours_lost.size()) {
                a.loss_h=h;rear.Lose(a,Airframe::Loss::Combat);
                active_.erase(i);
            } else {
                const auto survivor=static_cast<std::size_t>(n)-result.ours_lost.size();
                if (survivor<result.survivors.size()) f.load=result.survivors[survivor];
            }
        }
    }
    template<class Airborne,class Posts,class WeatherAt>
    void Advance(double until,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,RearServices& rear,const AirWarData& d,const std::vector<ObjectState>& truth,
                 const LineOfContact& line,const std::vector<double>& shares,groundwar::GroundWar* ground,
                 ReviewObserver* sink,unsigned seed,const Posts& posts,WeatherAt weather,double support=0.,bool silent=false) {
        if (!rear.On() || NextScan()>until+1e-11) return;
        home_map_=d.fighter_coordination?d.country:nullptr;
        perception_=d.sector_reports && d.field_perception;
        orders_only_=d.vector_discipline && perception_;
        tactical_handoff_=orders_only_ && d.tactical_handoff && d.pilot_mode==2 && d.recurrent_air;
        voice_.selective=orders_only_;
        discipline_=d.silent_intercepts && d.pilot_mode==2 && d.recurrent_air && perception_;
        desks_.Corroboration(d.corroborate_sightings);
        reporting_=perception_ && d.national_picture && d.theatre.IndexOf("nad_central_cp")>=0;
        reactive_=perception_ && d.reactive_flights;
        recurrent_=reactive_ && d.recurrent_air;
        visual_errors_=perception_ && d.visual_errors;
        seed_=seed;
        if (!recurrent_ || slice_%slices==0 || airborne.empty()) {
            listeners_.clear();
            if (perception_ && sink) for (const auto& p:posts) {
                if (!p.alive || (p.kind!="fac" && p.kind!="radar_control" && p.kind!="airborne_warning")) continue;
                auto at=p.at;at.z=p.kind=="airborne_warning"?8000.:20.;
                listeners_.emplace_back("post/"+p.id,at);
            }
        }
        const auto* pic=ground?&ground->Picture(groundwar::Side::Ours):nullptr;
        const double dt=recurrent_?step/slices:step;
        while (NextScan()<=until+1e-11) {
            const double h=NextScan();
            const bool commandTick=slice_%slices==0;
            slice_+=recurrent_?1:slices;
            Sweep(h,dt,airborne,packages,d,truth,sink,seed,rear,silent);
            if (reporting_) TickBoards(h,d,truth,sink);
            if (commandTick) {
                const auto sky=weather(h);
                const auto hour=std::fmod(h+d.theatre.start_hour,24.);
                const bool dark=hour<d.own_air.duty.night_to_h || hour>=d.own_air.duty.night_from_h;
                const double weatherFactor=sky==Weather::Poor?.23:sky==Weather::Cloudy?.72:1.;
                visibility_=weatherFactor*(dark?.17:1.);
                airVisibility_=weatherFactor*AirLight(hour,d.own_air.duty.night_to_h,d.own_air.duty.night_from_h);
                if (!d.recurrent_air) Picture(h,airborne,packages,d,truth,sink,seed,rear);
                if (perception_ && sink) {
                    for (const auto& v:pending_sightings_) sink->VisualContact(h,v,true);
                    pending_sightings_.clear();
                }
            }
            for (auto it=active_.begin();it!=active_.end();) {
                const auto i=it->first;
                auto& a=rear.fleet_[i];
                auto& f=it->second;
                if (!a.Flying()) {it=active_.erase(it);continue;}
                const Vec3 previous=f.pos;
                if (f.wing) {
                    bool present=false;
                    for (const auto& other:active_) if (other.second.started==f.started &&
                        Tail(other.first)==f.lead && other.second.phase!=Phase::Home) present=true;
                    if (!present) {
                        f.wing=false;f.lead=Tail(i);
                        Emit(sink,i,a,f,h,"Succession","Leader unavailable · assume command");
                    }
                }
                if (commandTick) {f.previous=recurrent_?f.anchor:previous;f.best={};}
                // Bis-L R-25 emergency power. Time budget and extra flow are campaign estimates.
                const bool dash=(f.raid>=0 && f.phase==Phase::Out) || (f.task==Task::Close && h<f.dodge_until && f.evading);
                const bool boosted=f.boost_s>=dt && f.pos.z>=300. && f.pos.z<4000. &&
                    (dash || (h<=f.dodge_until && f.evading)) && f.phase!=Phase::Home;
                if (boosted!=f.boosting && sink)
                    sink->AirDecision(h,Tail(i),f.pos,"R-25 emergency power",boosted?"Engaged":"Released");
                f.boosting=boosted;
                if (boosted) f.boost_s-=dt;
                const bool performance=d.OuterAir();
                if (performance && !f.motion.active) f.motion.Configure(a.type,nullptr);
                const double stores=a.armed?(f.task==Task::Close?1.:.3):f.task==Task::Lift?.8:0.;
                const auto profile=AirProfile::At(f.motion.plane.max_speed_mps,f.motion.plane.accel_mps2,
                    f.motion.plane.max_climb_mps,f.pos.z+(terrain_?terrain_->Height(f.pos.x,f.pos.y):0.),
                    double(a.fuel_kg)/std::max(1,a.tank_kg),stores,a.Rotary());
                const bool leave=performance && f.phase==Phase::Home && f.task==Task::Close &&
                    !a.armed && a.fuel_kg>a.tank_kg*.42 && h-f.since<90./3600.;
                const double demand=Speed(a)*(boosted?1.4:leave?1.45:dash?1.25:1.);
                const double speed=performance?profile.Pace(f.actualSpeed,demand,dt):demand;
                const double age=(h-f.since)*3600.;
                // Intercepts can fall between ticks. A pair that breaks off at
                // the next tick has only the residual seconds to fly home.
                const double seconds=f.phase==Phase::Combat?std::clamp(age,0.,dt):dt;
                auto home=[&](){f.phase=Phase::Home;f.since=h;};
                if (a.local) {
                    const bool combat=boosted || f.phase==Phase::Combat || (f.raid>=0 && f.phase==Phase::Out) || f.motion.active;
                    f.fraction+=dt*Flow(a)*(boosted?1.35:1.)*(performance?profile.flow:1.)*BurnFactor(performance?speed/Speed(a):f.motion.active?f.motion.plane.airspeed_mps/Speed(a):combat?1.25:1.,f.motion.active?f.motion.plane.load_g:combat?4.:f.phase==Phase::Hold?1.4:1.,combat);
                    const int burn=std::min(a.fuel_kg,static_cast<int>(f.fraction));
                    f.fraction-=burn;
                    MoveGoods(a.fuel_kg,rear.book_.used[JetKg],burn);
                    if (a.fuel_kg==0) {
                        Emit(sink,i,a,f,h,"Emergency","Fuel exhausted");
                        a.loss_h=h;rear.Lose(a,Airframe::Loss::NoFuel);
                        if (sink) sink->DutyPoint(i,a,h,f.pos,"Lost","Fuel exhausted",true);
                        it=active_.erase(it);continue;
                    }
                    const double reserve=Flow(a)*(Dist2d(f.pos,truth[a.field].pos)/Speed(a)+300.);
                    if (f.phase!=Phase::Home && a.fuel_kg<=reserve) {home();Emit(sink,i,a,f,h,"Return","Recovery reserve reached");}
                    if (f.phase==Phase::Combat && age>=90.) {
                        if (reactive_ && d.recurrent_air && f.HasStores(a)) {
                            f.phase=Phase::Out;f.goal=f.station;f.since=h;f.raid=-1;f.local_h=-1.;f.pursuit={};f.searching=false;
                            Emit(sink,i,a,f,h,"Resume","Separated · weapons remaining");
                            ++it;continue;
                        } else home();
                    }
                }
                if (f.phase==Phase::Home && !rear.CanUse(a.field,a,truth)) {
                    double range=1e20;
                    auto dest=a.field;
                    for (auto field:rear.fields_) {
                        const double leg=Dist2d(f.pos,truth[field].pos);
                        if (leg<range && rear.CanUse(field,a,truth) && leg*Flow(a)/speed<a.fuel_kg) {
                            range=leg;dest=field;
                        }
                    }
                    if (dest!=a.field) {
                        a.field=dest;++rear.rebases_;
                        Emit(sink,i,a,f,h,"Divert","Recovery runway closed");
                    }
                }
                const bool dodging=h<=f.dodge_until+1.e-8 && (f.phase!=Phase::Home || recurrent_);
                const bool orbit=f.phase==Phase::Hold || f.phase==Phase::Combat;
                const auto field=truth[a.field].pos;
                const auto assigned=f.phase==Phase::Home?field:
                    f.task==Task::Patrol && !InHome(f.goal)?f.station:f.goal;
                const auto lead=f.lead.empty()?Tail(i):f.lead;
                auto order=[&](const std::string& action,Vec3 goal) {
                    const int phase=static_cast<int>(f.phase);
                    if (f.nav.Changed(h,action,lead,phase,goal)) {
                        std::vector<Vec3> path{goal};
                        if (dodging || (!orbit && f.via)) path.push_back(assigned);
                        if (f.phase!=Phase::Home && f.task!=Task::Ferry) path.push_back(field);
                        f.nav.Order(sink,h,Tail(i),action,lead,phase,goal,path);
                    }
                };
                if (!dodging) f.motion.active=false;
                if (dodging) {
                    order(!f.manoeuvre.empty()?f.manoeuvre:f.evading?"Separate · defensive break":"Investigate · local contact",previous+f.dodge*(speed*10.));
                    if (!f.motion.active) f.motion.Configure(a.type,nullptr);
                    f.pos=f.motion.Fly(previous,f.direction,previous+f.dodge*(speed*10.),seconds,Speed(a)*(boosted?1.12:1.),f.evading,
                        performance?&profile:nullptr,performance?f.actualSpeed:0.);
                    f.pos.z=std::max(50.,f.pos.z);
                    f.since=h;
                    if (f.phase==Phase::Hold) f.phase=Phase::Out;
                } else if (f.phase==Phase::Out && f.raid<0 && h<f.resume_until &&
                           InHome(previous+f.resume_course*(speed*12.))) {
                    const auto ahead=previous+f.resume_course*(speed*12.);
                    order("Rejoin · steady pending guidance",ahead);
                    f.pos=FlightNavigator::Step(previous,f.direction,ahead,seconds*speed,seconds);
                } else if (orbit) {
                    const double radius=f.task==Task::Tanker?6000.:9000.;
                    const double angle=(age+12.)*speed/radius;
                    if (performance && f.task==Task::Patrol && f.phase==Phase::Hold)
                        f.station.z=std::clamp(f.goal.z+650.*std::sin(age/93.+f.sector),950.,8500.);
                    if (f.phase==Phase::Hold && f.task==Task::Patrol && f.orbit.leg>0.) {
                        f.pos=f.station+PatrolTrack((age+12.)*speed,f.orbit.axis,f.orbit.leg);
                    } else f.pos=f.goal+Vec3{radius*std::sin(angle),radius*(1.-std::cos(angle)),0.};
                    order(f.phase==Phase::Combat?"Engagement · hold":"On station · orbit",f.pos);
                    f.pos=FlightNavigator::Step(previous,f.direction,f.pos,seconds*speed,seconds);
                    if (commandTick && f.task==Task::Tanker) {
                        for (const auto& receiver:active_) {
                            auto& b=rear.fleet_[receiver.first];
                            if (!b.Probe() || receiver.second.phase!=Phase::Hold || b.fuel_kg>=b.tank_kg*.8 ||
                                Dist2d(f.pos,receiver.second.pos)>3000. || std::abs(f.pos.z-receiver.second.pos.z)>300.) continue;
                            const int qty=std::min({150,b.tank_kg-b.fuel_kg,a.fuel_kg-a.tank_kg/3});
                            if (qty>0 && rear.ApplyLine(d,truth,i,LineEvent::Offload,qty,h,static_cast<int>(receiver.first)))
                                Emit(sink,i,a,f,h,"Refuel",std::to_string(qty)+" kg to tail "+std::to_string(receiver.first+1));
                            break;
                        }
                    }
                    if (age>=d.own_air.alert_orbit_s) home();
                } else {
                    const bool returning=f.phase==Phase::Home;
                    if (f.raid>=0 && !returning) f.via=false;
                    else if (Dist2d(assigned,f.planned)>100.) f.Course(terrain_,assigned,a.Rotary()?250.:std::max(700.,previous.z));
                    const bool stationLeg=f.task==Task::Patrol && !returning && Dist2d(assigned,f.station)<=1.;
                    if (stationLeg && f.via && d.country && !d.country->Inside(f.fix.x,f.fix.y)) f.via=false;
                    auto dest=f.via?f.fix:assigned;
                    const bool pop=d.support_runs && ground && ground->CombinedArms() && a.Rotary() && f.task==Task::Close;
                    if (pop) {
                        const auto phase=SupportProfile::Order(returning,!f.via,Dist2d(previous,dest),f.wing);
                        f.support.Change(phase,sink,h,Tail(i),previous);
                        if (!returning || f.via) dest.z=phase==SupportProfile::Rise?80.:25.;
                    }
                    order(f.via?(returning?"Recover via ":"Proceed via ")+f.feature:
                          returning?"Recover · assigned airfield":stationLeg && f.raid>=0?"Regroup · home patrol":f.searching?"Search · estimated course":
                          f.pursuit.Fresh(h)?"Pursue · pilot fix":f.raid>=0?"Intercept · current estimate":
                          f.wing?"Regroup · assigned station":"Proceed · assignment",dest);
                    const double distance=Dist2d(f.pos,dest);
                    const double cruise=pop?std::max(25.,dest.z):a.Rotary()?250.:f.task==Task::Ferry?2500.:std::max(700.,f.goal.z);
                    const double vertical=seconds*(pop?std::min(8.,profile.climb):25.);
                    const double travel=seconds*speed;
                    const double old_z=f.pos.z;
                    if (distance<=travel && std::abs(dest.z-old_z)<=vertical) {
                        f.pos=dest;
                        if (f.raid>=0 && !returning) f.pos.z=std::clamp(dest.z,old_z-seconds*25.,old_z+seconds*25.);
                        if (f.via) {
                            f.via=false;
                        } else if (returning || f.task==Task::Ferry) {
                            if (!rear.CanUse(a.field,a,truth)) {
                                if (!returning) {home();++it;continue;}
                                a.loss_h=h;rear.Lose(a,Airframe::Loss::NoField);
                                if (sink) sink->DutyPoint(i,a,h,f.pos,"Lost","No recovery field",true);
                            } else {
                                // Park returns undelivered freight to the actual landing
                                // field and cancels the original receiver's reservation.
                                if (a.guided) {
                                    rear.ApplyLine(d,truth,i,LineEvent::Park,static_cast<int>(a.field),h);
                                } else {
                                    a.local=false;a.duty=Duty::Service;a.until_h=h+1.;
                                }
                                Emit(sink,i,a,f,h,"Recovery","Turnaround");
                            }
                            it=active_.erase(it);continue;
                        }
                        if (f.task==Task::Patrol && Dist2d(f.pos,f.station)>1.) {
                            // Never turn a transient report or intercept into a CAP orbit.
                            // A fresh vector can still interrupt the flight back.
                            f.goal=f.station;f.phase=Phase::Out;f.since=h;f.via=false;
                            f.local_h=-1.;f.searching=false;
                            if (sink) sink->AirDecision(h,Tail(i),f.pos,"Resume patrol","Intercept point reached · rejoin home station");
                        } else if (f.task==Task::Patrol || f.task==Task::Tanker) {
                            f.phase=Phase::Hold;f.since=h;f.goal=f.pos;
                        } else {
                            if (f.task==Task::Close) {
                                Vec3 aim{};
                                const bool authorised=(!network_ || !army_.empty()) && pic && Request(*pic,f.sector,h)>0. && a.armed;
                                bool uncertain=false;
                                std::string target_id;
                                const int seen=perception_ && ground?ObserveGround(h,sink,*ground,line,f,i,a,&aim,authorised,&uncertain,&target_id):-1;
                                const bool joint=ground && ground->CombinedArms() && perception_;
                                if (joint && a.armed) {
                                    const auto shot=ground->DefendPass(groundwar::Side::Enemy,f.pos,h,visibility_,a.Rotary(),
                                        Fnv1a(Tail(i)+"/"+std::to_string(std::llround(f.started*3600.))));
                                    using Effect=groundwar::VehicleFire::Effect;
                                    if (sink && shot.effect!=Effect::None) sink->GroundBurst(h,shot,Tail(i),f.pos);
                                    if (shot.effect==Effect::Down) {
                                        a.loss_h=h;rear.Lose(a,Airframe::Loss::Combat);
                                        if (sink) sink->DutyPoint(i,a,h,f.pos,"Lost","Vehicle fire · "+shot.shooter,true);
                                        it=active_.erase(it);continue;
                                    }
                                    if (shot.effect==Effect::Repel) {
                                        Emit(sink,i,a,f,h,"Recall","Vehicle fire · stores retained");
                                        home();++it;continue;
                                    }
                                }
                                const bool cleared=!perception_ || seen>=0;
                                const bool fire=cleared && authorised &&
                                    rear.ApplyLine(d,truth,i,LineEvent::Expend,0,h);
                                if (fire && sink) {
                                    sink->AirDecision(h,Tail(i),f.pos,"Ground weapons remaining","CAS load × 0");
                                    sink->AirDecision(h,Tail(i),f.pos,"Release · CAS load",target_id+(a.Rotary()?" · s5":" · fab250"));
                                }
                                const bool friendly=fire && seen>=0 &&
                                    ground->Formations()[static_cast<std::size_t>(seen)].unit.side==groundwar::Side::Ours;
                                const auto store=a.Rotary()?"s5":"fab250";
                                if (fire && seen<0) aim=f.pos;
                                const bool effect=fire && ground && SupportStore(*ground,d,store,aim,aim-f.pos,h,Tail(i),
                                    f.sector,seen,friendly,sink,static_cast<unsigned>(em::DrawHash(seed_,em::Stream::Opportunity,
                                        em::StringKey(Tail(i)),static_cast<unsigned>(tick_),0u)));
                                if (visual_errors_ && effect && sink && seen>=0 && ground->MotorPool().empty())
                                    sink->SupportImpact(h,Tail(i),target_id,aim,friendly);
                                if (network_ && !f.wing && !army_.empty())
                                    Call(sink,h,Tail(i),f.pos,army_,army_pos_,"Flight lead · support report",
                                         fire?(uncertain?"Stores released · identification uncertain":"Stores released · effect unconfirmed"):!cleared?"Pass cancelled · no visual identification":"Pass cancelled · no current clearance");
                                Emit(sink,i,a,f,h,fire?"CAS pass":"Recall",fire && visual_errors_?(uncertain?"Stores released · identification uncertain":"Stores released · effect unconfirmed"):effect?"Disruption confirmed":fire?"No effect":!cleared?"No visual identification":"Report expired");
                            } else if (f.task==Task::Lift) {
                                const bool delivered=rear.ApplyLine(d,truth,i,LineEvent::Deliver,0,h);
                                Emit(sink,i,a,f,h,"Delivery",delivered?"Delivered":"Receiver unavailable");
                            } else {
                                if (a.armed) rear.ApplyLine(d,truth,i,LineEvent::Expend,0,h);
                                Emit(sink,i,a,f,h,"Support","Reached assignment");
                            }
                            home();
                        }
                    } else {
                        f.pos=FlightNavigator::Step(previous,f.direction,dest,travel,seconds);
                        const double target_z=distance<=travel?dest.z:std::min(cruise,dest.z+std::max(0.,distance-travel)*.12);
                        f.pos.z=std::clamp(target_z,old_z-vertical,old_z+vertical);
                    }
                }
                if (!dodging && d.recurrent_air && f.task==Task::Patrol)
                    f.pos.z=std::clamp(f.pos.z,previous.z-25.*seconds,previous.z+25.*seconds);
                if (seconds>0.) f.actualSpeed=(f.pos-previous).Length()/seconds;
                if ((f.pos-previous).HorizontalLength()>1.) f.direction=f.pos-previous;
                if (commandTick) f.anchor=f.pos;
                if (recurrent_ && sink) sink->AirMotion(h,Tail(i),f.pos,f.direction,a.fuel_kg,a.tank_kg);
                if (commandTick && perception_ && (sink || visual_errors_) && ground && f.pos.z>0. && !(f.task==Task::Close && f.pos.x==f.goal.x && f.pos.y==f.goal.y))
                    ObserveGround(h,sink,*ground,line,f,i,a);
                Emit(sink,i,a,f,h,f.phase==Phase::Home?"Return":f.phase==Phase::Combat?"Intercept":
                    dodging && !f.manoeuvre.empty()?f.manoeuvre.c_str():dodging && f.evading?"Defensive break":
                    f.raid>=0?(f.searching?"Search":f.pursuit.Fresh(h)?"Local pursuit":"Vector"):f.phase==Phase::Hold?Role(f.task):"Outbound");
                ++it;
            }
            if (sink && !commandTick && slice_%3==0) sink->ExpireContacts(h);
            if (!commandTick) continue;
            if (d.recurrent_air) Picture(h,airborne,packages,d,truth,sink,seed,rear);
            if (reactive_ && d.recurrent_air) Circuits(h,airborne,packages,d,posts,rear,sink,support);
            ReviewBoard(h,line,shares);
            Vector(h,rear,sink);
            // Take custody of scheduled movements exactly once. Their cruise fuel
            // was already paid by rear services. Delivery waits for physical arrival.
            for (std::size_t i=0;i<rear.fleet_.size();++i) {
                auto& a=rear.fleet_[i];
                if (!a.Flying() || a.local || a.guided || a.departed_h>h || a.duty==Duty::Intercept) continue;
                if (!rear.ApplyLine(d,truth,i,LineEvent::Guide,1,h)) continue;
                auto& f=active_[i];
                f.combat_fit=AssignedFit(d.air_combat,a.type,d.theatre.year,true,seed_,Tail(i));
                f.task=a.duty==Duty::Ferry?Task::Ferry:a.cargo?Task::Lift:Task::Support;
                f.started=f.since=h;
                f.pos=truth[a.origin].pos;
                f.goal=truth[f.task==Task::Ferry?a.field:a.receiver].pos;
                if (f.task!=Task::Ferry) f.goal.z=a.Rotary()?250.:700.;
                f.anchor=f.pos;
                f.Course(terrain_,f.goal,a.Rotary()?250.:f.task==Task::Ferry?2500.:700.);
                f.File(sink,h,Tail(i),truth[a.field].pos);
                Emit(sink,i,a,f,h,"Takeoff","Assigned movement");
            }
            if (tick_%10==0 || (!plots_.empty() && tick_%2==0)) Plan(h,rear,d,truth,line,shares,pic,ground,sink,seed);
            if (network_ && sink) sink->ExpireContacts(h);
            ++tick_;
        }
    }
};
} // namespace simcore::airwar
