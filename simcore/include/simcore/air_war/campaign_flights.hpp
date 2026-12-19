// Strategic flight line. Fixed simulation ticks share the raid clock. All timings,
// radii and flow rates below are game estimates. Positions are theatre ENU metres.
#pragma once
#include "simcore/air_war/resolve.hpp"
#include "simcore/ground_war/ground_war.hpp"

namespace simcore::airwar {

class CampaignFlights {
    enum class Task { Patrol, Close, Ferry, Lift, Support, Tanker };
    enum class Phase { Out, Hold, Combat, Home };
    struct Flight {
        Task task = Task::Patrol;
        Phase phase = Phase::Out;
        Vec3 pos, goal;
        double started = 0., since = 0., emitted = -1., fraction = 0.;
        int raid = -1;
        double last_plot = -1., last_observed = -1.;
        int sector = -1;
        bool wing = false;
        std::string last;
    };
    using Duty = Airframe::Duty;
    std::map<std::size_t,Flight> active_;
    using Plot=command::SectorReport;
    command::SectorBoard board_;
    std::map<int,double> next_call_,next_jam_;
    bool network_=false;
    int channels_=0;
    std::string army_;
    Vec3 army_pos_;
    static std::string Tail(std::size_t i) {return "tail/"+std::to_string(i+1);}
    static bool Working(const ObjectState& st) {
        return !st.overrun && !st.march && st.function>=.3 && st.equipment.Operational();
    }
    static std::string Track(const Plot& p) {
        return "Group "+std::to_string(p.raid)+" · grid "+std::to_string(std::lround(p.pos.x/1000.))+
            " E "+std::to_string(std::lround(p.pos.y/1000.))+" N · height "+
            std::to_string(std::lround(p.pos.z/10.)*10)+" m AGL";
    }
    static void Call(ReviewObserver* sink,double h,const std::string& from,const Vec3& origin,
                     const std::string& to,const Vec3& destination,const std::string& title,const std::string& text) {
        if (sink) sink->AirGroundCall({h,from,to,title,text,origin,destination});
    }
    void Link(double h,std::size_t i,const Airframe& a,const Flight& f,const Plot& r,bool first,ReviewObserver* sink) {
        if (!network_ || !sink) return;
        const bool link=a.type=="mig23ml" && !r.manual;
        const auto tail=Tail(i);
        sink->SectorContact(h,r,tail,"Vector received");
        if (f.wing || (!first && h<next_call_[r.raid])) return;
        next_call_[r.raid]=h+120./3600.;
        Call(sink,h,r.controller,r.post,tail,f.pos,link?"Command link · vector":"Voice · vector",
             Track(r)+" · plot "+std::to_string(std::lround((h-r.observed)*3600.))+" s old");
        if (first) Call(sink,h,tail,f.pos,r.controller,r.post,"Flight lead · readback",
                        "Group "+std::to_string(r.raid)+" · vector received");
    }
    std::map<int,Plot> plots_;
    int tick_ = 0;
    double next_pair_ = 0., next_close_ = 0.;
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
        if (!change && h-f.emitted<59./3600.) return;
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
    // Contact updates come from the current warning picture. Never read a
    // future route point or the raid's tasking to steer friendly aircraft.
    void Vector(double h,RearServices& rear,ReviewObserver* sink) {
        for (auto& entry:active_) {
            auto& f=entry.second;
            if (f.raid>=0 && !plots_.count(f.raid) && h-f.last_plot>120./3600.) {
                f.raid=-1;
                if (f.phase==Phase::Out || f.phase==Phase::Hold) {
                    f.phase=Phase::Home; f.since=h;
                    Emit(sink,entry.first,rear.fleet_[entry.first],f,h,"Return","Contact lost");
                }
            }
        }
        std::set<double> busy;
        for (const auto& item:active_) if (item.second.raid>=0 && item.second.phase!=Phase::Home) busy.insert(item.second.started);
        for (const auto& report:plots_) {
            double nearest=125000., start=-1.;
            for (const auto& item:active_) {
                const auto& f=item.second;
                if (f.task!=Task::Patrol || (f.phase!=Phase::Hold && f.phase!=Phase::Out)) continue;
                if (f.raid==report.first) {start=f.started;break;}
                const double distance=Dist2d(f.pos,report.second.pos);
                if (f.raid<0 && distance<nearest) {nearest=distance;start=f.started;}
            }
            if (start<0.) continue;
            if (network_ && !busy.count(start) && static_cast<int>(busy.size())>=channels_) continue;
            busy.insert(start);
            for (auto& item:active_) {
                auto& f=item.second;
                if (f.task!=Task::Patrol || f.started!=start || f.phase==Phase::Home || f.phase==Phase::Combat) continue;
                const bool first=f.raid<0;
                if (network_ && !first && report.second.observed<=f.last_observed) continue;
                f.raid=report.first;f.last_plot=h;f.last_observed=report.second.observed;
                Link(h,item.first,rear.fleet_[item.first],f,report.second,first,sink);
                f.goal=report.second.pos;
                f.goal.z=std::clamp(f.goal.z,900.,5500.);
                if (f.wing) f.goal.y+=350.;
                f.phase=Phase::Out;
                if (first) Emit(sink,item.first,rear.fleet_[item.first],f,h,"Vector",report.second.source+" → raid/"+std::to_string(f.raid));
            }
        }
    }
    void Plan(double h,RearServices& rear,const AirWarData& d,const std::vector<ObjectState>& truth,
              const LineOfContact& line, const std::vector<double>& shares,const groundwar::GroundPicture* pic,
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
        const auto launch=[&](Task task,int sector,Vec3 goal) {
            const bool pair=task!=Task::Tanker;
            std::vector<std::size_t> best;
            double distance=1e20;
            for (std::size_t i=0;i<rear.fleet_.size();++i) {
                const auto& a=rear.fleet_[i];
                if (task==Task::Patrol && !a.interceptor) continue;
                if (task==Task::Close && a.regiment!="fb_regiment") continue;
                if (task==Task::Tanker && a.type!="an26") continue;
                if (a.available_h>h || !rear.Dispatchable(d,a,truth) || (pair && !a.armed)) continue;
                const auto& stock=rear.Node(a.field).stock;
                if (stock[Parts]<2 || stock[JetKg]<a.tank_kg || (pair && !stock[AirLoads])) continue;
                const double leg=Dist2d(truth[a.field].pos,goal);
                if (leg>=distance || (2.*leg/Speed(a)+600.)*Flow(a)>a.fuel_kg*.85) continue;
                if (!pair) { best={i};distance=leg;continue; }
                for (std::size_t j=i+1;j<rear.fleet_.size();++j) {
                    const auto& b=rear.fleet_[j];
                    if (b.field!=a.field || b.type!=a.type || b.regiment!=a.regiment || b.available_h>h ||
                        !b.armed || b.fuel_kg<a.fuel_kg || !rear.Dispatchable(d,b,truth)) continue;
                    best={i,j};distance=leg;break;
                }
            }
            for (const auto i:best) {
                auto& a=rear.fleet_[i];
                const auto action=[&](LineEvent e){return rear.ApplyLine(d,truth,i,e,0,h);};
                if (!pair && !a.tanker && !action(LineEvent::Convert)) continue;
                if (!action(LineEvent::Reserve) || !action(LineEvent::Depart)) continue;
                auto& f=active_[i];
                f.task=task; f.goal=goal; f.pos=truth[a.field].pos; f.started=f.since=h;
                f.sector=sector; f.wing=i!=best.front();
                if (f.wing) f.goal.y+=350.;
                if (network_ && task==Task::Close && !f.wing) {
                    Call(sink,h,army_,army_pos_,Tail(i),f.pos,"Air liaison · support request",
                         "Ground contact in sector "+std::to_string(sector+1)+" · check before release");
                    Call(sink,h,Tail(i),f.pos,army_,army_pos_,"Flight lead · readback","Support assigned · pair departing");
                }
                Emit(sink,i,a,f,h,"Takeoff",task==Task::Close?"Forward report":pair?"Sector cover":"Patrol refuelling");
            }
            return !best.empty();
        };
        int station=0, request=-1;
        double high=-1., urgent=0.;
        for (std::size_t k=0;k<line.SectorCount();++k) {
            const int sector=static_cast<int>(k);
            const double weight=k<shares.size()?shares[k]:0.;
            const double rotation=.12*std::cos(2.*3.14159265359*(k/ double(line.SectorCount())-h/6.));
            const double score=(.2+weight+rotation)/(1.+occupied[sector]*3.);
            if (score>high) { high=score;station=sector; }
            if (pic && h>=covered_[sector]) {
                const double need=Request(*pic,sector,h)*(1.+weight);
                if (need>urgent) {urgent=need;request=sector;}
            }
        }
        if (request>=0 && h>=next_close_ && (!network_ || !army_.empty())) {
            Vec3 mark=SectorPoint(line,pic,static_cast<std::size_t>(request));
            mark.z=700.;
            if (launch(Task::Close,request,mark)) {
                covered_[request]=h+2.;next_close_=h+.5;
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
        if (patrols<2*d.own_air.gci.channels) for (const auto& report:plots_) {
            bool tasked=false;
            for (const auto& item:active_) if (item.second.raid==report.first && item.second.phase!=Phase::Home) tasked=true;
            if (!tasked && launch(Task::Patrol,line.SectorOf(report.second.pos),report.second.pos)) {
                for (auto& item:active_) if (item.second.started==h && item.second.task==Task::Patrol) {
                    auto& f=item.second;
                    f.raid=report.first; f.last_plot=h;f.goal.z=std::clamp(f.goal.z,900.,5500.);
                    f.last_observed=report.second.observed;
                    Link(h,item.first,rear.fleet_[item.first],f,report.second,true,sink);
                    Emit(sink,item.first,rear.fleet_[item.first],f,h,"Scramble",report.second.source+" → raid/"+std::to_string(f.raid));
                }
                next_pair_=h+1./6.;return;
            }
        }
        if (h<next_pair_ || patrols>=2*d.own_air.alert_pairs*(night?1:2)) return;
        const auto k=static_cast<std::size_t>(station);
        const auto& sector=line.Sector(k);
        auto zone=command::AlertZoneOf(d.own_air,SectorPoint(line,pic,k),
            -line.InwardNormal(.5*(sector.from_m+sector.to_m)),(tick_/10)%2==0,seed,static_cast<unsigned>(tick_));
        zone.centre.z=zone.alt_m;
        if (launch(Task::Patrol,station,zone.centre)) next_pair_=h+1./6.;
    }
public:
    template<class Airborne>
    void Picture(double h,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,
                 const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink,unsigned seed) {
        plots_.clear();
        network_=d.sector_reports;
        channels_=d.own_air.gci.channels;
        const auto available=[&](std::size_t j){return j<truth.size() && Working(truth[j]);};
        const auto find=[&](const char* id){return static_cast<std::size_t>(d.theatre.IndexOf(id));};
        const auto one=find("sector1_cp"),two=find("sector2_cp");
        if (network_) {
            army_.clear();
            for (const auto* id:{"army_hq","army_cp_alt","javor_reserve"}) {
                const auto j=find(id);
                if (available(j)) {army_=id;army_pos_=truth[j].pos;break;}
            }
        }
        for (const auto& group:airborne) {
            const auto& p=packages[static_cast<std::size_t>(group.package)];
            if (group.run.fought) continue;
            for (const auto fi:group.run.order) {
                const auto& fl=p.flights[fi];
                if (fl.role!=FlightRole::Strike && fl.role!=FlightRole::Dead && fl.role!=FlightRole::Helicopter) continue;
                if (fl.lost>=fl.count || fl.aborted || fl.route.empty() || h<fl.route.front().t_h ||
                    h>fl.route.back().t_h || group.run.FlightDone(p,fi)) continue;
                double agl=0.;
                auto at=FlightPositionAt(fl,h,&agl);
                if (network_) at.z=agl;
                double best=fl.profile==Profile::Low?65000.:180000.;
                for (std::size_t j=0;j<d.theatre.objects.size();++j) {
                    const auto& obj=d.theatre.objects[j];
                    if (obj.kind!=ObjectKind::EwRadar || obj.decoy) continue;
                    const auto& st=truth[j];
                    if (st.overrun || st.march || st.function<.3 || !st.equipment.Operational()) continue;
                    const double distance=Dist2d(at,st.pos);
                    if (distance>=best) continue;
                    best=distance;
                    auto& plot=plots_[p.id];
                    plot.pos=at;plot.source=obj.id;plot.sensor=st.pos;plot.station=j;plot.raid=p.id;plot.observed=h;
                }
                if (!plots_.count(p.id)) continue;
                if (!network_) break;
                auto report=plots_.at(p.id);
                plots_.erase(p.id);
                const bool north=one<truth.size() && (two>=truth.size() ||
                    Dist2d(report.sensor,truth[one].pos)<=Dist2d(report.sensor,truth[two].pos));
                const auto primary=north?one:two;
                const auto alternate=find(north?"sector1_cp_alt":"sector2_cp_alt");
                report.receiver=available(primary)?primary:available(alternate)?alternate:find("javor_cp");
                if (available(report.receiver)) {
                    const auto& post=truth[report.receiver];
                    report.controller=post.id; report.post=post.pos;
                    report.manual=report.receiver!=primary || post.function<.7;
                }
                auto rules=d.own_air.gci;
                if (const auto* type=d.faction.Aircraft(fl.aircraft)) {
                    const auto effect=PassInterference(d,p,fi,*type,report.sensor,h);
                    if (effect.loss>.005) {
                        if (sink && next_jam_[p.id]<=h) {
                            sink->Jam(p,truth[report.station],h,effect);
                            next_jam_[p.id]=h+120./3600.;
                        }
                        rules.error_m*=1.+effect.loss;
                        if (em::Uniform01(em::DrawHash(seed,em::Stream::AirCombat,command::kOwnAirKey+0x406ull,
                            static_cast<unsigned>(p.id),static_cast<unsigned>(tick_)))<effect.loss) break;
                    }
                }
                report=command::SectorBoard::Measure(rules,seed,tick_,report);
                if (report.raid<0) continue;
                if (sink) sink->SectorContact(h,report,report.source,"Radar plot");
                board_.Send(report);
                break;
            }
        }
        if (!network_) return;
        board_.Step(h,available,[&](const Plot& r){
            if (!sink) return;
            sink->SectorContact(h,r,r.controller,"Board update");
            sink->SectorContact(h,r,"","Warning report");
            Call(sink,h,r.source,r.sensor,r.controller,r.post,r.manual?"Manual board · report":"Automated plot · report",
                 Track(r)+" · received after "+std::to_string(std::lround((h-r.observed)*3600.))+" s");
        });
        plots_=board_.Guidance();
    }
    ScrambleOffer Offer(const RearServices& rear,const Vec3& at,int raid) const {
        ScrambleOffer best;
        double closest=60000.;
        for (const auto& item:active_) {
            const auto& f=item.second;
            const auto& a=rear.fleet_[item.first];
            const double distance=Dist2d(f.pos,at);
            if (f.pos.z<300. || f.task!=Task::Patrol || (f.phase!=Phase::Hold && f.phase!=Phase::Out) || (f.raid!=raid && (f.raid>=0 || distance>25000.)) || !a.armed || distance>=closest) continue;
            for (const auto& other:active_) {
                const auto& b=rear.fleet_[other.first];
                if (other.first==item.first || other.second.pos.z<300. || other.second.task!=Task::Patrol || (other.second.phase!=Phase::Hold && other.second.phase!=Phase::Out) ||
                    other.second.started!=f.started || !b.armed || b.type!=a.type || b.regiment!=a.regiment) continue;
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
            f.phase=Phase::Combat;f.since=h;f.goal=f.pos;
            Emit(sink,i,a,f,h,"Intercept",result.found?"Contact":"Search unsuccessful");
            if (network_ && !f.wing && plots_.count(f.raid) && static_cast<std::size_t>(n)>=result.ours_lost.size()) {
                const auto& r=plots_.at(f.raid);
                Call(sink,h,Tail(i),f.pos,r.controller,r.post,"Flight lead · contact report",
                     "Group "+std::to_string(f.raid)+(result.found?" · contact made":" · no contact"));
            }
            if (result.found && a.armed) {a.armed=false;++rear.book_.used[AirLoads];}
            if (static_cast<std::size_t>(n)<result.ours_lost.size()) {
                a.loss_h=h;rear.Lose(a,Airframe::Loss::Combat);
                active_.erase(i);
            }
        }
    }
    template<class Airborne>
    void Advance(double until,const std::vector<Airborne>& airborne,const std::vector<Package>& packages,RearServices& rear,const AirWarData& d,const std::vector<ObjectState>& truth,
                 const LineOfContact& line,const std::vector<double>& shares,groundwar::GroundWar* ground,
                 ReviewObserver* sink,unsigned seed) {
        if (!rear.On()) return;
        const auto* pic=ground?&ground->Picture(groundwar::Side::Ours):nullptr;
        while (tick_*step<=until*3600.+1e-6) {
            const double h=tick_*step/3600.;
            Picture(h,airborne,packages,d,truth,sink,seed);
            for (auto it=active_.begin();it!=active_.end();) {
                const auto i=it->first;
                auto& a=rear.fleet_[i];
                auto& f=it->second;
                if (!a.Flying()) {it=active_.erase(it);continue;}
                const double speed=Speed(a)*(f.raid>=0 && f.phase==Phase::Out?1.25:1.);
                const double age=(h-f.since)*3600.;
                // Intercepts can fall between ticks. A pair that breaks off at
                // the next tick has only the residual seconds to fly home.
                const double seconds=f.phase==Phase::Combat?std::clamp(age,0.,step):step;
                auto home=[&](){f.phase=Phase::Home;f.since=h;};
                if (a.local) {
                    const bool combat=f.phase==Phase::Combat || (f.raid>=0 && f.phase==Phase::Out);
                    f.fraction+=step*Flow(a)*BurnFactor(combat?1.25:1.,combat?4.:f.phase==Phase::Hold?1.4:1.,combat);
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
                    if (f.phase!=Phase::Home && (a.fuel_kg<=reserve || (f.phase==Phase::Combat && age>=90.))) home();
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
                if (f.phase==Phase::Hold || f.phase==Phase::Combat) {
                    const double radius=f.task==Task::Tanker?6000.:9000.;
                    const double angle=age*speed/radius;
                    f.pos=f.goal+Vec3{radius*std::sin(angle),radius*(1.-std::cos(angle)),0.};
                    if (f.task==Task::Tanker) {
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
                    const Vec3 dest=returning?truth[a.field].pos:f.goal;
                    const double distance=Dist2d(f.pos,dest);
                    const double cruise=a.Rotary()?250.:f.task==Task::Ferry?2500.:std::max(700.,f.goal.z);
                    const double travel=seconds*speed;
                    const double old_z=f.pos.z;
                    if (distance<=travel) {
                        f.pos=dest;
                        if (f.raid>=0 && !returning) f.pos.z=std::clamp(dest.z,old_z-seconds*25.,old_z+seconds*25.);
                        if (returning || f.task==Task::Ferry) {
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
                        if (f.task==Task::Patrol || f.task==Task::Tanker) {
                            f.phase=Phase::Hold;f.since=h;f.goal=f.pos;
                        } else {
                            if (f.task==Task::Close) {
                                const bool fire=(!network_ || !army_.empty()) && pic && Request(*pic,f.sector,h)>0. && a.armed &&
                                    rear.ApplyLine(d,truth,i,LineEvent::Expend,0,h);
                                const bool effect=fire && ground->CloseSupport(f.sector);
                                if (network_ && !f.wing && !army_.empty())
                                    Call(sink,h,Tail(i),f.pos,army_,army_pos_,"Flight lead · support report",
                                         fire?"Stores released · effect unconfirmed":"Pass cancelled · no current clearance");
                                Emit(sink,i,a,f,h,fire?"CAS pass":"Recall",effect?"Disruption confirmed":fire?"No effect":"Report expired");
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
                        f.pos=f.pos+(dest-f.pos)*(travel/distance);
                        const double target_z=std::min(cruise,dest.z+(distance-travel)*.12);
                        f.pos.z=std::clamp(target_z,old_z-seconds*25.,old_z+seconds*25.);
                    }
                }
                Emit(sink,i,a,f,h,f.phase==Phase::Home?"Return":f.phase==Phase::Combat?"Intercept":
                    f.raid>=0?"Vector":f.phase==Phase::Hold?Role(f.task):"Outbound");
                ++it;
            }
            Vector(h,rear,sink);
            // Take custody of scheduled movements exactly once. Their cruise fuel
            // was already paid by rear services. Delivery waits for physical arrival.
            for (std::size_t i=0;i<rear.fleet_.size();++i) {
                auto& a=rear.fleet_[i];
                if (!a.Flying() || a.local || a.guided || a.departed_h>h || a.duty==Duty::Intercept) continue;
                if (!rear.ApplyLine(d,truth,i,LineEvent::Guide,1,h)) continue;
                auto& f=active_[i];
                f.task=a.duty==Duty::Ferry?Task::Ferry:a.cargo?Task::Lift:Task::Support;
                f.started=f.since=h;
                f.pos=truth[a.origin].pos;
                f.goal=truth[f.task==Task::Ferry?a.field:a.receiver].pos;
                if (f.task!=Task::Ferry) f.goal.z=a.Rotary()?250.:700.;
                Emit(sink,i,a,f,h,"Takeoff","Assigned movement");
            }
            if (tick_%10==0 || (!plots_.empty() && tick_%2==0)) Plan(h,rear,d,truth,line,shares,pic,sink,seed);
            if (network_ && sink) sink->ExpireContacts(h);
            ++tick_;
        }
    }
};
} // namespace simcore::airwar
