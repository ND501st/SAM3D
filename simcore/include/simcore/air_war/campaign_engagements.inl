// Included inside CampaignFlights. Persistent state uses aircraft IDs, never
// pointers into the package list (which can move after a campaign step).
private:
    struct Fix {
        double seen=-1.,id=-1.,radar=-1.,report=-1.;
        Vec3 point,velocity;
    };
    struct Crew {
        std::map<std::string,Fix> tracks;
        std::string target,reason;
        double ready=-1.,evading=-1.,started=-1.,last=-1.;
        Vec3 pos,offset,steer,heading;
        int serial=0;
        FightLoad ammo;
        bool loaded=false;
    };
    struct Contact {
        std::string key,type,unit;
        Vec3 pos,nose;
        std::size_t index=0;
        int slot=0;
        Package* package=nullptr;
        PackageRun* run=nullptr;
        Crew* crew=nullptr;
        Pilot pilot;
        bool dead=false;
        bool Own() const { return !package; }
    };
    struct Round {
        unsigned number=0;
        std::string source,target,unit,type,weapon;
        Vec3 start,pos;
        double fired=0.,unsupported=0.,speed=0.;
        Pilot pilot;
        ShotGeometry geometry;
        ShotConditions conditions;
        int serial=0;
        int package=-1;
        GunPass gun;
    };
    std::map<std::string,Crew> crews_;
    std::vector<Round> rounds_;
    unsigned round_id_=0;

    static double AngleTo(const Vec3& dir,const Vec3& line) {
        return std::acos(std::clamp(Dot(dir.Normalized(),line.Normalized()),-1.,1.));
    }
    double Roll(const std::string& key,unsigned lane) const {
        return chain_detail::UniformOf(seed_,em::StringKey(key),slice_,lane);
    }
    static Vec3 Turn(const Vec3& nose,const Vec3& desired,double limit) {
        if (nose.HorizontalLength()<1.e-6) return desired.Normalized();
        const double a=std::atan2(nose.y,nose.x);
        const double delta=std::remainder(std::atan2(desired.y,desired.x)-a,2.*chain_detail::kPi);
        const double b=a+std::clamp(delta,-limit,limit);
        return {std::cos(b),std::sin(b),0.};
    }
    void Kill(Contact& t,const Round& shot,ResolveContext& c,double h) {
        t.dead=true;
        if (t.Own()) {
            auto& plane=c.rear->fleet_[t.index];
            plane.loss_h=h;
            c.rear->Lose(plane,Airframe::Loss::Combat);
            if (c.review) c.review->DutyPoint(t.index,plane,h,t.pos,"Lost",shot.weapon,true);
            active_.erase(t.index);
            return;
        }
        auto& flight=t.package->flights[t.index];
        auto& out=t.run->out;
        LossRecord loss;
        loss.flight=static_cast<int>(t.index);
        loss.fighter=true;
        loss.slot=out.LoseAircraft(flight,loss.flight,false,t.slot);
        loss.where=t.pos;
        loss.by=shot.unit;
        loss.when_h=h;
        loss.officer=flight.officer>=0 && t.slot==1;
        loss.captured=Roll(t.key,7)<.5;
        ++flight.lost;
        out.losses.push_back(loss);
        t.run->events.push_back({AirEvent::Kind::Loss,h,loss.flight,loss.by,t.pos,flight.count-flight.lost});
        if (c.review) c.review->AirCasualty(*t.package,loss);
    }
    // A dead shooter cannot support a radar round, but it does not erase
    // ordnance in flight. Resolve against the original member exactly once.
    template<class Airborne>
    void Travel(std::map<std::string,Contact>& sky,std::vector<Airborne>& groups,
                std::vector<Package>& packages,ResolveContext& c,double h) {
        const auto& ac=c.data->air_combat;
        for (auto it=rounds_.begin();it!=rounds_.end();) {
            auto& r=*it;
            auto found=sky.find(r.target);
            auto* t=found==sky.end() || found->second.dead?nullptr:&found->second;
            const auto* missile=r.speed>0.?ac.Aam(r.weapon):nullptr;
            const double age=(h-r.fired)*3600.;
            std::string result;
            if (!t) result="target unavailable";
            else if (missile) {
                if (IsSemiActive(missile->guidance)) {
                    auto source=sky.find(r.source);
                    if (source==sky.end() || source->second.dead ||
                        !InSearchSector(r.type,source->second.nose,t->pos-source->second.pos) ||
                        (terrain_ && !terrain_->LineOfSight(source->second.pos,source->second.pos.z,t->pos,t->pos.z)))
                        r.unsupported+=step/slices;
                    else r.unsupported=0.;
                }
                const Vec3 delta=t->pos-r.pos;
                const double travel=r.speed*step/slices;
                if (age*r.speed>1.5*std::max(missile->max_head_m,missile->max_rear_m)+travel)
                    result="energy";
                else if (delta.Length()>travel) {
                    r.pos+=delta.Normalized()*travel;
                    if (c.review) c.review->AirMotion(h,"aam/"+std::to_string(r.number),r.pos,delta);
                    ++it;continue;
                } else {
                    r.pos=t->pos;
                    r.conditions.lock_lost_before_impact_s=r.unsupported;
                    auto outcome=ResolveShot(*missile,ac.calibration.chain,r.geometry,r.conditions,r.pilot,
                                             seed_,em::StringKey(r.source),r.serial);
                    result=outcome.kill?"lethal":MissReasonName(outcome.reason);
                }
            } else {
                const auto load=ac.LoadOutFor(r.type,c.data->theatre.year,r.package<0);
                r.pos=t->pos;
                result=load.gun && ResolveGunPass(*load.gun,ac.calibration.chain,r.gun,r.pilot,
                    seed_,em::StringKey(r.source),r.serial).kill?"lethal":"miss";
            }
            if (c.review) c.review->AirRound(h,r.number,r.source,r.target,r.weapon,r.start,r.pos,r.speed,result);
            if (result=="lethal" && t) {
                if (t->Own()) for (auto& g:groups) if (packages[static_cast<std::size_t>(g.package)].id==r.package)
                    g.run.out.our_fighters_lost.push_back(t->unit);
                Kill(*t,r,c,h);
            }
            it=rounds_.erase(it);
        }
    }

    // Each candidate is judged on the same snapshot. A closer crossing or
    // a viable firing window can displace the original assignment.
    void Assess(Contact& s,std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        const auto& d=*c.data;
        const auto& ac=d.air_combat;
        const auto& chain=ac.calibration.chain;
        const auto* doc=ac.Doctrine(s.Own()?"ours":d.faction.id);
        auto& crew=*s.crew;
        const auto load=ac.LoadOutFor(s.type,d.theatre.year,s.Own());
        if (!crew.loaded) {
            const bool armed=!s.Own() || c.rear->fleet_[s.index].armed;
            for (const auto& m:load.aams) crew.ammo.missiles.push_back(armed?m.second:0);
            crew.ammo.gun_s=load.gun && armed?load.gun->firing_s:0.;
            crew.loaded=true;
        }
        const auto radars=d.sensors.Of(s.type,SensorKind::Radar,d.theatre.year,s.Own());
        const auto* radar=radars.empty()?nullptr:radars.front();
        const auto optics=d.sensors.Of(s.type,SensorKind::OpticalAid,d.theatre.year,s.Own());
        const auto ir=d.sensors.Of(s.type,SensorKind::Irst,d.theatre.year,s.Own());
        Contact* best=nullptr;
        double score=-1.e9;
        int selected=-1;
        ShotGeometry geometry;
        std::string why;
        const bool loaded=crew.ammo.gun_s>0. || std::any_of(crew.ammo.missiles.begin(),crew.ammo.missiles.end(),[](int n){return n>0;});
        for (auto& entry:sky) {
            auto& t=entry.second;
            if (s.Own()==t.Own() || t.dead || t.pos.z<50.) continue;
            const auto line=t.pos-s.pos;
            const double range=line.Length();
            if (range>std::max(32000.,radar?std::max(radar->cued_m,radar->by_hand_m):0.)) continue;
            const bool focus=t.key==crew.target;
            const bool forward=InSearchSector(s.type,s.nose,line);
            const auto key=s.key+"|"+t.key;
            const bool cued=s.Own()?active_.at(s.index).raid==t.package->id:
                s.run->priority_contact.count(s.index) && s.run->priority_contact.at(s.index)==t.key &&
                s.run->warned_until.count(s.index) && s.run->warned_until.at(s.index)>=h;
            double reach=radar && forward?(cued?std::max(radar->cued_m,radar->by_hand_m):radar->by_hand_m):0.;
            if (reach>0. && line.z< -300.) reach=radar->clutter_m>0.?radar->clutter_m:.5*reach;
            const double contrast=AirContrast(s.pos,t.pos)*(forward && !optics.empty()?std::max(1.,optics.front()->vid_m/5000.):1.);
            const double glimpse=AirGlimpse(range,9500.*visibility_*contrast,focus);
            if (!glimpse && range>reach && ir.empty()) continue;
            if (terrain_ && !terrain_->LineOfSight(s.pos,s.pos.z,t.pos,t.pos.z)) continue;
            const bool sweep=range<reach && Roll(key,1)<(.25+.5*s.pilot.skill)*(1.-.65*range/reach);
            const bool eye=Roll(key,2)<glimpse*(.25+.55*s.pilot.skill)*(forward?1.:.45);
            const bool heat=forward && !ir.empty() && Dot(t.nose,line)>0. && range<ir.front()->rear_m && Roll(key,3)<.3;
            auto& fix=crew.tracks[t.key];
            const bool report=h-fix.report>=10./3600. || (eye && fix.id<h-20./3600. && range<5000.);
            if (sweep || eye || heat) {
                const bool visual=eye && Sight(h,report?c.review:nullptr,s.key,s.pos,t.key,t.pos,!s.Own(),true,
                    (t.Own()?c.rear->fleet_[t.index].Rotary():t.package->flights[t.index].role==FlightRole::Helicopter)?"Helicopter":"Fixed-wing aircraft",false,false,contrast);
                if (sweep && report && c.review) c.review->AirSearch(h,s.key,t.key,t.pos,!s.Own());
                if (report) fix.report=h;
                if (sweep) fix.radar=h;
                if (visual || (sweep && doc && doc->roe!="vid" && (doc->cooperative_id || cued))) fix.id=h;
                if (fix.seen>=0. && h>fix.seen) fix.velocity=(t.pos-fix.point)/((h-fix.seen)*3600.);
                fix.point=t.pos;fix.seen=h;
            }
            if (fix.seen<0. || (h-fix.seen)*3600.>4.01) continue;
            ShotGeometry g;
            g.range_m=range;g.altitude_m=s.pos.z;g.look_down=line.z< -300.;
            g.aspect_rad=AngleTo(t.nose,line);g.off_boresight_rad=AngleTo(s.nose,line);
            g.launch_g=h<crew.evading?5.:1.5;
            int weapon=-1;
            std::string reason;
            if (!loaded) reason="No air weapons remaining";
            else if (h>fix.id+20./3600.) reason="Awaiting positive identification";
            else if (fix.seen!=h) reason="Reacquiring local track";
            else if (h<crew.ready) reason="Weapon recycling";
            else if (h<crew.evading) reason="Defensive turn";
            else {
                reason="Outside gun range";
                if (doc) for (const auto& choice:doc->shot_order) {
                    if (choice=="gun") {
                        if (load.gun && crew.ammo.gun_s>0. && range<=load.gun->effective_m) {
                            if (g.off_boresight_rad<.14) weapon=-2;
                            else reason="Gun off axis";
                        }
                    } else for (std::size_t j=0;j<load.aams.size();++j) {
                        const auto& m=*load.aams[j].first;
                        if (!crew.ammo.missiles[j] || (choice=="sarh")!=IsSemiActive(m.guidance)) continue;
                        if (IsSemiActive(m.guidance) && (!radar || h-fix.radar>4./3600. || !forward ||
                            (radar->lock_m>0. && range>radar->lock_m))) {reason="No radar lock";continue;}
                        const auto belief=Believe(g,chain,s.pilot,m.guidance,seed_,em::StringKey(key),slice_);
                        const auto zone=CheckEnvelope(m,chain,belief);
                        if (zone.ok) {weapon=static_cast<int>(j);break;}
                        reason=m.id+" · "+MissReasonName(zone.reason);
                    }
                    if (weapon!=-1) break;
                }
            }
            const double priority=(weapon!=-1?80000.:0.)+(focus?1800.:0.)+(cued?750.:0.)+
                (fix.id>=h-20./3600.?3000.:0.)-range-800.*g.off_boresight_rad;
            if (priority>score) {score=priority;best=&t;selected=weapon;geometry=g;why=reason;}
        }

        const auto explain=[&](const std::string& action,const std::string& detail) {
            if (crew.reason!=action+detail && c.review) c.review->AirDecision(h,s.key,s.pos,action,detail);
            crew.reason=action+detail;
        };
        if (!best) {
            if (crew.target.empty()) return;
            const auto& fix=crew.tracks.at(crew.target);
            if ((h-fix.seen)*3600.<18.) {
                explain("Reacquire",crew.target+" · extrapolating last fix");
                crew.steer=fix.point+fix.velocity*((h-fix.seen)*3600.)-s.pos;
            } else {
                explain("Contact faded",crew.target+" · resume assignment");
                crew.target.clear();crew.steer={};
            }
            return;
        }
        auto& t=*best;
        if (crew.target!=t.key) {
            explain(crew.target.empty()?"Acquire":"Switch target",t.key+" · "+t.type);
            crew.target=t.key;
        }
        const auto& fix=crew.tracks.at(t.key);
        crew.steer=fix.point+fix.velocity*std::min(5.,geometry.range_m/500.)-s.pos;
        if (!loaded) crew.steer=-crew.steer;
        if (selected==-1) {
            explain("Hold fire",t.key+" · "+why);
            return;
        }
        Round r;
        r.source=s.key;r.target=t.key;r.unit=s.unit;r.type=s.type;r.pilot=s.pilot;
        r.fired=h;r.start=r.pos=s.pos;r.geometry=geometry;
        r.number=++round_id_;r.serial=++crew.serial;
        if (!s.Own()) r.package=s.package->id;
        if (selected==-2) {
            r.gun.range_m=geometry.range_m;r.gun.window_s=std::min(1.,crew.ammo.gun_s);
            r.gun.target_g=h<t.crew->evading?5.:1.;
            crew.ammo.gun_s-=r.gun.window_s;
            r.weapon=load.gun->id;
            crew.ready=h+2./3600.;
        } else {
            const auto j=static_cast<std::size_t>(selected);
            const auto& m=*load.aams[j].first;
            r.weapon=m.id;r.speed=m.mean_mps;
            --crew.ammo.missiles[j];
            crew.ready=h+6./3600.;
            const bool radarWarning=IsSemiActive(m.guidance) && !d.sensors.Of(t.type,SensorKind::Rwr,d.theatre.year,t.Own()).empty();
            if (Roll(t.key+s.key,4)<(radarWarning?.8:.15*visibility_)+.4*t.pilot.skill) {
                r.conditions.break_timing=std::clamp(geometry.range_m/(r.speed*6.),.1,1.);
                r.conditions.target_g=ac.fight.break_g;
                const bool dispense=!d.sensors.Of(t.type,SensorKind::Countermeasure,d.theatre.year,t.Own()).empty();
                if (dispense) r.conditions.countermeasures=.5;
                if (c.review) {
                    c.review->AirDecision(h,t.key,t.pos,"Defensive break",radarWarning?"Radar warning":"Launch sighted");
                    if (dispense) c.review->AirBreak(h,t.key,t.pos,m.id,IsInfrared(m.guidance));
                }
                // Defer changes to the next movement slice. A simultaneous
                // shot by the other pilot remains possible in this slice.
                breaks_.insert(t.key);
            }
        }
        auto* run=s.Own()?t.run:s.run;
        auto& raid=s.Own()?t:s;
        const auto opponent=s.Own()?s.key:t.key;
        auto& last=lastExchange_[raid.key+"|"+opponent];
        // Statistics only. Group a burst on one pair without suppressing fire.
        if (!last || h-last>30./3600.) {
            ++run->out.air_fights;
            ++run->encounters;
            if (c.review) c.review->AirDecision(h,raid.key,raid.pos,"Air encounter",s.key+" → "+t.key+" · "+r.weapon);
        }
        last=h;
        if (s.Own()) {
            auto& a=c.rear->fleet_[s.index];
            auto& f=active_.at(s.index);
            f.load=crew.ammo;
            if (a.armed && f.task==Task::Patrol) {a.armed=false;++c.rear->book_.used[AirLoads];}
        } else {
            auto& stores=run->stores[static_cast<int>(s.index)];
            if (stores.empty()) {
                FightLoad full;
                for (const auto& m:load.aams) full.missiles.push_back(m.second);
                full.gun_s=load.gun?load.gun->firing_s:0.;
                stores.assign(static_cast<std::size_t>(s.package->flights[s.index].count),full);
            }
            stores[static_cast<std::size_t>(s.slot-1)]=crew.ammo;
        }
        if (c.review) c.review->AirRound(h,r.number,r.source,r.target,r.weapon,r.start,t.pos,r.speed,"");
        crew.reason.clear();
        rounds_.push_back(r);
    }
    std::set<std::string> breaks_;
    std::map<std::string,double> lastExchange_;
public:
    bool RoundsInFlight() const { return !rounds_.empty(); }
    template<class Airborne>
    void Engagements(std::vector<Airborne>& groups,std::vector<Package>& packages,ResolveContext& c,double h) {
        std::map<std::string,Contact> sky;
        const auto& d=*c.data;
        const auto pilot=[&](bool own) {
            const auto* doc=d.air_combat.Doctrine(own?"ours":d.faction.id);
            return Pilot{doc?doc->skill:.5,0.,false};
        };
        for (auto& item:active_) {
            const auto& f=item.second;
            const auto& a=c.rear->fleet_[item.first];
            const auto key=Tail(item.first);
            auto& crew=crews_[key];
            if (crew.started!=f.started) {crew={};crew.started=f.started;}
            crew.last=h;
            sky[key]={key,a.type,a.regiment,f.pos,f.direction,item.first,0,nullptr,nullptr,&crew,pilot(true)};
        }
        for (auto& group:groups) {
            auto& p=packages[static_cast<std::size_t>(group.package)];
            auto& run=group.run;
            for (auto fi:run.order) {
                auto& fl=p.flights[fi];
                if (fl.role==FlightRole::Missile || fl.aborted || fl.lost>=fl.count ||
                    run.FlightDone(p,fi) || fl.route.empty() || h<fl.route.front().t_h || h>=fl.route.back().t_h) continue;
                auto pl=pilot(false);
                if (c.staff && fl.officer>=0 && static_cast<std::size_t>(fl.officer)<c.staff->officers.size() && !fl.lost) {
                    const auto& officer=c.staff->officers[static_cast<std::size_t>(fl.officer)];
                    pl.skill=.5*(pl.skill+officer.Effective(officer.def.skills.airmanship));
                }
                const auto flight="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
                for (int slot=1;slot<=fl.count;++slot) {
                    if (!fl.members.empty()?fl.members[static_cast<std::size_t>(slot-1)]==2:slot<=fl.lost) continue;
                    const auto key=flight+"/member/"+std::to_string(slot);
                    auto& crew=crews_[key];
                    const auto base=fl.MemberAt(h,slot);
                    const auto dir=fl.MemberAt(h+1./3600.,slot)-base;
                    // Individual manoeuvres depart from the assigned slot,
                    // then rejoin it smoothly before the next mission waypoint.
                    const double remaining=(fl.route[run.next_leg[fi]+1].t_h-h)*3600.;
                    const double limit=std::clamp(remaining*120.,0.,4500.);
                    const bool evade=h<crew.evading;
                    const bool turn=crew.steer.LengthSquared()>0. && crew.steer.Length()<22000.;
                    const double dt=step/slices;
                    if (crew.last>=0. && (turn || evade) && crew.offset.HorizontalLength()+600.<limit) {
                        const Vec3 aim=evade?Vec3{-crew.heading.y,crew.heading.x,0.}*(slot%2?1.:-1.):crew.steer;
                        const auto heading=Turn(crew.heading,aim,.32);
                        const auto next=crew.pos+heading*(dt*dir.HorizontalLength());
                        crew.offset.x=next.x-base.x;
                        crew.offset.y=next.y-base.y;
                        crew.offset.z+=std::clamp(aim.z,-25.*dt,25.*dt);
                    } else {
                        crew.offset+=(-crew.offset).Normalized()*std::min(crew.offset.Length(),dt*140.);
                    }
                    crew.offset.z=std::clamp(crew.offset.z,-std::min(400.,base.z*.5),400.);
                    const auto pos=base+crew.offset;
                    const auto nose=crew.last<0.?dir:pos-crew.pos;
                    crew.pos=pos;crew.last=h;crew.heading=nose;
                    if (c.review) c.review->AirMotion(h,key,pos,nose);
                    sky[key]={key,fl.aircraft,fl.callsign,pos,nose,fi,slot,&p,&run,&crew,pl};
                }
            }
        }
        Travel(sky,groups,packages,c,h);
        breaks_.clear();
        for (auto& item:sky) {
            auto& s=item.second;
            if (!s.dead && s.pos.z>=50.) Assess(s,sky,c,h);
        }
        for (auto& item:sky) {
            auto& s=item.second;
            if (s.dead) continue;
            auto& crew=*s.crew;
            if (breaks_.count(s.key)) crew.evading=h+8./3600.;
            if (!s.Own()) continue;
            auto& f=active_.at(s.index);
            if (f.phase==Phase::Home && h>=crew.evading) continue;
            const bool pursuit=f.task==Task::Patrol && crew.steer.LengthSquared()>0. && crew.steer.Length()<22000.;
            if (h<crew.evading || pursuit) {
                auto aim=h<crew.evading?Vec3{-s.nose.y,s.nose.x,0.}:crew.steer;
                f.dodge=Turn(s.nose,aim,.32);
                f.dodge.z=std::clamp(aim.z/2000.,-.08,.08);
                f.dodge_until=h+(step/slices)/3600.;
            }
        }
        if (CommandScan()) for (auto it=crews_.begin();it!=crews_.end();) {
            if (h-it->second.last>120./3600.) it=crews_.erase(it);
            else ++it;
        }
    }
