// Included inside CampaignFlights. Persistent state uses aircraft IDs, never
// pointers into the package list (which can move after a campaign step).
private:
    struct Fix {
        AirIdentity identity;
        AirBinding binding;
        double separated=-1.,friendlyUntil=-1.,dangerUntil=-1.;
        VisualRecognition recognition;
        AirBehaviour behaviour;
        IdentificationWatch watch;
        FlightCue assistance{},wingReport{};
        double queryAfter=-1.;
        DeclaredTrack declaration;
        double seen=-1.,id=-1.,radar=-1.,report=-1.;
        Vec3 point,velocity;
        const char* source="Local observation";
        int raid=-1;
    };
    struct Crew {
        SupportProfile support;
        std::map<std::string,Fix> tracks;
        AirTrackBook book;
        std::map<std::string,double> witnessed;
        PilotIntent intent;
        PilotHandoff handoff;
        FlightCue inbox;
        FlightCue pendingCheck;
        std::string checkPost;
        double checkDue=-1.;
        Loadout defensive;
        bool equipped=false,clean=false;
        double nextDispense=-1.,nextDrop=-1.,smokeUntil=-1.;
        Vec3 smokeBearing;
        const Vec3& Danger(double h) const {return h<smokeUntil?smokeBearing:cue;}
        std::string announced,launch,roundDetail,launchTarget,element;
        double nextReport=-1.,nextUpdate=-1.,dropBefore=-1.;
        std::string downContact;
        Vec3 decisionGoal;
        std::string decisionAction,clearance,screenWard;
        bool offsetActive=false,regained=false;
        std::string target,reason;
        double ready=-1.,evading=-1.,started=-1.,last=-1.;
        Vec3 pos,steer,heading,tacticVector;
        FlightCue lastReport;
        Vec3 reportedVelocity;
        FlightNavigator nav;
        bool withdrawing=false,gatePassed=false,fighterCover=false;
        double cueReady=-1.,scanUntil=-1.;
        Vec3 scanDirection{};
        CombatMotion motion;
        ApproachChoice tactic=ApproachChoice::Direct;
        std::string tacticTarget,tacticName;
        double reconsider=-1.;
        bool spentReach=false,quiet=false;
        SilentIntercept emissions;
        std::string last_emission;
        bool RadarOff() const {return quiet || emissions.holding;}
        bool SilentAt(double h) const {return emissions.OffAt(h,quiet);}
        int side=1;
        SortieFuel fuel;
        double actualSpeed=0.;
        bool reserve=false,winchester=false,hadMissiles=false,passReviewed=false;
        bool guarding=false;
        double screenUntil=-1.;
        std::string screenContact;
        Vec3 guardGoal{};
        std::string guardReason;
        Vec3 coverPoint,coverVelocity{};
        double coverReport=-1.;
        std::string guardContact;
        std::string coverPeer;
        double coverUntil=-1.,nextCoverCall=-1.;
        double requestAfter=-1.;
        int serial=0;
        double sparrow_draw=0.5;
        FightLoad ammo;
        bool loaded=false,warned=false;
        double alarm_ready=-1.;
        WarningPressure pressure;
        Vec3 cue;
    };
    struct Contact {
        std::string key,type,unit,fit;
        Vec3 pos,nose;
        std::size_t index=0;
        int slot=0;
        Package* package=nullptr;
        PackageRun* run=nullptr;
        Crew* crew=nullptr;
        Pilot pilot;
        bool dead=false,uncrewed=false;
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
        loss.officer=!t.uncrewed && flight.officer>=0 && t.slot==1;
        loss.captured=!t.uncrewed && Roll(t.key,7)<.5;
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
                        !InSearchSector(source->second.fit,source->second.nose,t->pos-source->second.pos) ||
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
                if ((r.package<0)==t->Own() && c.review)
                    c.review->AirDecision(h,r.source,r.pos,"Friendly loss",r.target+" · "+r.weapon+" · "+std::to_string(r.number));
                if (t->Own()) for (auto& g:groups) if (packages[static_cast<std::size_t>(g.package)].id==r.package)
                    g.run.out.our_fighters_lost.push_back(t->unit);
                Kill(*t,r,c,h);
            }
            it=rounds_.erase(it);
        }
    }

    // The panel is separate from sighting memory. A bearing never creates an
    // aircraft track, supplies an identification or enters the sector board.
    using Panel=std::map<std::string,WarningIndication>;
    std::map<std::string,Panel> panels_;
    // Store indications are sampled on the same tick as AntiRadar. They
    // never enter the warning panel or cause a defensive reaction by themselves.
    std::map<std::string,Panel> store_cues_;
    std::map<std::string,double> arm_notice_;
    static const WarningIndication* Urgent(const Panel& panel) {
        const WarningIndication* best=nullptr;
        for (const auto& item:panel) {
            const auto& w=item.second;
            if (!best || w.state>best->state || (w.state==best->state && w.power>best->power)) best=&w;
        }
        return best;
    }
    void DropPanel(const std::string& id,ReviewObserver* sink,double h) {
        const auto it=panels_.find(id);
        if (it==panels_.end()) return;
        if (sink) for (const auto& item:it->second) {
            WarningIndication drop;
            drop.emitter=item.first;
            sink->RadarWarning(h,id,false,{},drop);
        }
        panels_.erase(it);
    }
    void Listen(std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        store_cues_.clear();
        const auto& d=*c.data;
        if (!d.warning_library) return;
        const auto& lib=*d.warning_library;
        for (auto it=panels_.begin();it!=panels_.end();) {
            const auto key=it++->first;
            auto s=sky.find(key);
            if (s==sky.end() || s->second.dead || s->second.pos.z<50.) DropPanel(key,c.review,h);
        }
        // Aircraft search scans are emissions even when the echo is too
        // weak for detection. Locks require a recent local radar return.
        std::map<std::string,const SensorDef*> transmit;
        for (const auto& entry:sky) {
            const auto& s=entry.second;
            if (s.dead || s.uncrewed || s.pos.z<50.) continue;
            auto sets=d.sensors.Of(s.fit,SensorKind::Radar,d.theatre.year,s.Own());
            if (sets.empty()) continue;
            if (!s.crew->RadarOff()) transmit.emplace(s.key,sets.front());
            if (c.review) {
                // Record transmitter state independently of returns and RWR reception.
                const std::string mode=s.crew->RadarOff()?"Standby":Guiding(s,c)?"Guidance":"Search";
                if (s.crew->last_emission!=mode) {
                    s.crew->last_emission=mode;
                    std::string detail=mode+" · "+sets.front()->id;
                    if (s.Own() && active_.at(s.index).command_link) detail+=" · Lazur fitted";
                    if (s.Own() && d.fishbed_upgrade && s.type=="mig21bis")
                        detail+=" · bis-L · R-25-300 · twin outboard rails";
                    c.review->AirDecision(h,s.key,s.pos,"Radar status",detail);
                }
            }
        }
        for (auto& entry:sky) {
            auto& s=entry.second;
            if (s.dead || s.uncrewed || s.pos.z<50.) continue;
            auto& pilot=*s.crew;
            const auto* type=s.Own()?nullptr:d.faction.Aircraft(s.type);
            const auto fit=s.Own()?d.sensors.FleetReceiver(s.type,d.theatre.year):
                type?type->RwrEm(d.theatre.year):std::string{};
            const auto rx=lib.receivers.find(fit);
            const auto display=lib.displays.find(fit);
            if (rx==lib.receivers.end() || display==lib.displays.end()) continue;
            const auto& receiver=rx->second;
            const auto& face=display->second;
            const auto* stores=type && s.package?&s.package->flights[s.index]:nullptr;
            std::string carried;
            if (stores && s.slot>0 && static_cast<std::size_t>(s.slot)<stores->racks.size()) {
                for (int k=0;k<stores->AssignedArms(s.slot);++k) if (stores->Aboard(s.slot,k)) {
                    const auto& fitId=stores->Round(s.slot,k,stores->ArmFit(*type,d.theatre.year));
                    if (carried.empty()) carried=fitId;
                    const auto item=lib.arms.find(fitId);
                    if (item!=lib.arms.end() && !item->second.cue_receiver.empty()) {carried=fitId;break;}
                }
            }
            const em::EsmDef* cue=nullptr;
            if (!carried.empty()) {
                const auto head=lib.arms.find(carried);
                if (head!=lib.arms.end() && !head->second.cue_receiver.empty()) {
                    const auto sensor=lib.receivers.find(head->second.cue_receiver);
                    if (sensor!=lib.receivers.end()) cue=&sensor->second;
                }
            }
            const std::string name=face.quadrant?"SPO-10":!face.shows_name?"SPO-15L":
                fit=="nato_alr46_class_rwr"?"ALR-46/69 class":face.name;
            const auto heading=std::atan2(s.nose.x,s.nose.y);
            const auto old=panels_.find(s.key);
            Panel next;
            if (old!=panels_.end()) for (const auto& held:old->second)
                if (held.second.until>h+1.e-10) next.insert(held);
            const auto hear=[&](const std::string& id,const std::string& label,const Vec3& at,
                                RwrState mode,const std::string& radar,double nominal,bool ground=false) {
                const auto delta=at-s.pos;
                const auto found=lib.transmitters.find(radar);
                if (cue && ground && found!=lib.transmitters.end() && lib.Compatible(fit,carried,radar)) {
                    const double strength=WarningPower(*cue,found->second,delta.Length());
                    const double chance=.32*std::clamp((strength-cue->sensitivity_dbw)/10.,.15,1.);
                    if (strength>=cue->sensitivity_dbw && Roll("store/"+s.key+"|"+id,21)<chance &&
                        (!terrain_ || terrain_->LineOfSight(s.pos,s.pos.z,at,at.z))) {
                        auto& indication=store_cues_[s.key][id];
                        indication.channel=radar;indication.sample_h=h;indication.power=strength;
                        indication.until=h+cue->contact_timeout_s/3600.;
                        indication.state=RwrState::Search;
                    }
                }
                double power=-300.;
                if (found!=lib.transmitters.end()) power=WarningPower(receiver,found->second,delta.Length());
                else if (nominal>0.) {
                    // Strategic ground sites without an EM definition only
                    // supply a relative signal estimate inside their zone.
                    power=-80.+20.*std::log10(nominal/std::max(1.,delta.Length()));
                }
                if (power<receiver.sensitivity_dbw) return;
                if (terrain_ && !terrain_->LineOfSight(s.pos,s.pos.z,at,at.z)) return;
                const auto key="rwr/"+s.key+"|"+id;
                const double chance=(mode==RwrState::Search?.32:.94)*std::clamp((power-receiver.sensitivity_dbw)/10.,.15,1.);
                if (Roll(key,21)>chance) return;
                const double noise=chain_detail::NormalOf(seed_,em::StringKey(key),slice_,22);
                auto hit=ReadWarning(face,id,label,mode,power,std::atan2(delta.x,delta.y),heading,noise,
                                     h+receiver.contact_timeout_s/3600.);
                if (ground && found!=lib.transmitters.end()) {
                    hit.GroundReport(lib,receiver,face,found->second,h,carried);
                    if (stores && !stores->arm_load.empty()) {
                        bool issued=false,remaining=false;
                        for (int k=0;k<stores->AssignedArms(s.slot);++k) {
                            const auto& idFit=stores->arm_load[s.slot][k];
                            if (!lib.Covers(idFit,radar)) continue;
                            issued=true;
                            if (stores->Aboard(s.slot,k)) {
                                remaining=true;
                                hit.compatibility=idFit+" · in seeker band";break;
                            }
                        }
                        if (!remaining) hit.compatibility=issued?"Compatible weapon expended":"Incompatible seeker";
                    }
                }
                // An intermittent scan does not clear a still-live lock.
                const auto kept=next.find(id);
                if (kept==next.end() || kept->second.state<=hit.state) next[id]=hit;
            };
            for (const auto& item:transmit) {
                const auto& tx=sky.at(item.first);
                if (tx.Own()==s.Own()) continue;
                const auto& set=*item.second;
                const auto delta=s.pos-tx.pos;
                if (!InSearchSector(tx.fit,tx.nose,delta)) continue;
                const auto fix=tx.crew->tracks.find(s.key);
                const bool lock=tx.crew->target==s.key && fix!=tx.crew->tracks.end() &&
                    (h-fix->second.radar)*3600.<=4.001 && delta.Length()<=(set.lock_m>0.?set.lock_m:set.by_hand_m);
                bool guidance=false;
                for (const auto& r:rounds_) if (r.source==tx.key && r.target==s.key && r.unsupported==0.) {
                    const auto* m=d.air_combat.Aam(r.weapon);
                    if (m && IsSemiActive(m->guidance)) guidance=true;
                }
                hear(tx.key,set.id,tx.pos,guidance?RwrState::Launch:lock?RwrState::Lock:RwrState::Search,set.radar_def,0.);
            }
            if (!s.Own() && c.truth) for (std::size_t i=0;i<d.theatre.objects.size();++i) {
                const auto& obj=d.theatre.objects[i];
                const auto& site=(*c.truth)[i];
                const auto& ad=obj.defence;
                if (site.travelling_until_h>h || (!site.equipment.Detailed() && (!ad.present || !ad.radar)) || obj.decoy || !Working(site) || obj.id==c.skip_defence ||
                    (obj.player && c.posture && c.posture->fight_silent) ||
                    (!site.equipment.Detailed() && (!site.equipment.Ready(site.missiles) || (ad.missiles>0 && site.supply<=0.)))) continue;
                if (site.equipment.Detailed()) {
                    const auto& eq=site.equipment;
                    for (std::size_t n=0;n<eq.parts.size();++n) {
                        const auto& part=eq.parts[n];
                        if (!Emitting(site,n,h)) continue;
                        const auto model=WarningRadar::Type(part.model);
                        auto at=eq.Place(site.pos,n);at.z=model.mast;
                        const bool lock=part.role!="search" && part.role!="height" &&
                            Tracking(part.id,s.key,h) && Dist2d(at,s.pos)<=ad.radius_m;
                        if (!lock && (part.model=="s75_radar" || part.model=="s125_radar")) continue;
                        if (Dist2d(at,s.pos)>model.limit) continue;
                        // A lock on somebody else changes a combined set's signal,
                        // but does not turn on this aircraft's lock lamp.
                        const auto channel=GroundSignal(part.model,GroundTrack(part,h));
                        if (channel.empty()) continue;
                        hear(part.id,"Radar",at,lock?RwrState::Lock:RwrState::Search,channel,0.,true);
                    }
                    continue;
                }
                const auto dist=Dist2d(site.pos,s.pos);
                if (dist>ad.radius_m || (ad.max_target_mps>0. && type && type->cruise_mps>ad.max_target_mps)) continue;
                Vec3 at=site.pos;at.z=5.;
                // The leg resolver exposes a radiating zone, not a timed SAM
                // guidance channel. Never synthesize a missile-launch light.
                const bool lock=dist<ad.radius_m*.7;
                hear(site.id,ad.system,at,lock?RwrState::Lock:RwrState::Search,
                     ad.system=="osa"?(lock?"osa_ak_ssc":"osa_ak_soc"):"",ad.radius_m);
            }
            if (Roll("alarm/"+s.key,23)<face.false_alarms_per_h*step/slices/3600.) {
                auto alarm=ReadWarning(face,"","Unknown",RwrState::Search,-90.,
                    2.*chain_detail::kPi*Roll("alarm/"+s.key,24),heading,0.,h+4./3600.);
                next[""]=alarm;
            }
            while (next.size()>static_cast<std::size_t>(face.max_display)) {
                const auto weakest=std::min_element(next.begin(),next.end(),[](const auto& x,const auto& y){
                    if (x.second.state!=y.second.state) return x.second.state<y.second.state;
                    return x.second.power<y.second.power;
                });
                next.erase(weakest);
            }
            if (c.review) {
                if (old!=panels_.end()) for (const auto& item:old->second) if (!next.count(item.first)) {
                    WarningIndication drop;drop.emitter=item.first;
                    c.review->RadarWarning(h,s.key,!s.Own(),name,drop);
                }
                for (const auto& item:next) {
                    const auto& w=item.second;
                    if (old!=panels_.end() && old->second.count(item.first)) {
                        const auto& before=old->second.at(item.first);
                        if (before.until==w.until || (before.state==w.state && before.range==w.range &&
                            before.label==w.label && before.compatibility==w.compatibility &&
                            std::abs(before.bearing-w.bearing)<.001)) continue;
                    }
                    c.review->RadarWarning(h,s.key,!s.Own(),name,w);
                    if (stores && !stores->arm_load.empty() && !w.compatibility.empty()) {
                        const auto notice=[&](const std::string& reason) {
                            auto& when=arm_notice_[s.key+"|"+item.first+"|"+reason];
                            if (when>h) return;
                            c.review->AirDecision(h,s.key,s.pos,reason,w.label+" · "+item.first);
                            when=h+180./3600.;
                        };
                        if (w.compatibility=="Incompatible seeker" || w.compatibility=="Compatible weapon expended")
                            notice(w.compatibility);
                        if (!stores->arm_report.empty() && !stores->aim_key.empty() &&
                            (item.first==stores->aim_key || item.first.find(stores->aim_key+"/")==0) &&
                            w.channel!=stores->arm_report && w.channel!=stores->arm_secondary)
                            notice("Signal differs from briefing");
                    }
                }
            }
            const auto* strongest=Urgent(next);
            pilot.warned=strongest && strongest->state>=RwrState::Lock;
            if (strongest) {
                pilot.cue={std::sin(strongest->bearing),std::cos(strongest->bearing),0.};
                const auto* prior=old==panels_.end()?nullptr:Urgent(old->second);
                if (pilot.warned && (!prior || prior->state<strongest->state) &&
                    h>=pilot.alarm_ready && Roll(s.key,25)<.35+.55*s.pilot.skill) {
                    pilot.alarm_ready=h+12./3600.;
                    pilot.evading=h+(strongest->state==RwrState::Launch?8.:4.)/3600.;
                    if (c.review) c.review->AirDecision(h,s.key,s.pos,"Defensive break",
                        name+(strongest->state==RwrState::Launch?" · guidance warning":" · lock warning"));
                }
                if (pilot.warned && d.pilot_mode==2) {
                    // A bearing can agree with a fresh onboard observation.
                    // This increases urgency only. It cannot identify the source.
                    bool nearby=false;
                    for (const auto& track:pilot.tracks) {
                        const auto& fix=track.second;
                        if (fix.seen<0. || (h-fix.seen)*3600.>6.01 || fix.identity.label==AirLabel::Friendly) continue;
                        const auto offset=fix.point-s.pos;
                        if (offset.Length()<10000. && Dot(offset.Normalized(),pilot.cue)>(face.quadrant?.70:.90)) {
                            nearby=true;break;
                        }
                    }
                    pilot.pressure.Update(h*3600.,strongest,nearby,Dot(s.nose,pilot.cue)<.45,h<pilot.evading);
                }
            } else pilot.cue={};
            if (next.empty()) panels_.erase(s.key);
            else panels_[s.key]=std::move(next);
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
        if (!s.Own() && !crew.loaded) crew.sparrow_draw=SparrowDraw(seed_,s.key);
        const auto load=ac.LoadOutFor(s.fit,d.theatre.year,s.Own(),crew.sparrow_draw);
        if (!crew.loaded) {
            const bool armed=!s.Own() || c.rear->fleet_[s.index].armed;
            for (const auto& m:load.aams) crew.ammo.missiles.push_back(armed?m.second:0);
            crew.ammo.gun_s=load.gun && armed?load.gun->firing_s:0.;
            crew.hadMissiles=std::any_of(crew.ammo.missiles.begin(),crew.ammo.missiles.end(),[](int n){return n>0;});
            crew.loaded=true;
            if (crew.hadMissiles || crew.ammo.gun_s>0.) Stores(s,load,h,c.review);
        }
        const auto radars=d.sensors.Of(s.fit,SensorKind::Radar,d.theatre.year,s.Own());
        const auto* radar=radars.empty() || crew.RadarOff()?nullptr:radars.front();
        const auto optics=d.sensors.Of(s.type,SensorKind::OpticalAid,d.theatre.year,s.Own());
        const auto ir=d.sensors.Of(s.type,SensorKind::Irst,d.theatre.year,s.Own());
        Contact* best=nullptr;
        double score=-1.e9;
        int selected=-1;
        ShotGeometry geometry;
        std::string why;
        const bool loaded=crew.ammo.gun_s>0. || std::any_of(crew.ammo.missiles.begin(),crew.ammo.missiles.end(),[](int n){return n>0;});
        const bool dynamic=d.dynamic_identity && d.pilot_mode==2;
        struct Sample {
            Contact* target;
            bool sweep,eye,heat,cued,forward;
            double contrast,visualReach;
            std::size_t slot;
        };
        std::vector<Sample> samples;
        std::vector<AirPlot> returns;
        for (auto& entry:sky) {
            auto& t=entry.second;
            const bool friendly=s.Own()==t.Own();
            if (t.dead || t.pos.z<50. || (friendly && (!dynamic || &s==&t || SameElement(s,t)))) continue;
            const auto line=t.pos-s.pos;
            const double range=line.Length();
            // Nearby, unrelated friendly flights can be mistaken in a mixed fight.
            if (friendly && (range>12000. || !crew.intent.HoldsControl())) continue;
            if (range>std::max(32000.,radar?std::max(radar->cued_m,radar->by_hand_m):0.)) continue;
            const bool focus=t.key==crew.target;
            const bool forward=InSearchSector(s.fit,s.nose,line);
            const auto key=s.key+"|"+t.key;
            const bool cued=!friendly && (s.Own()?active_.at(s.index).raid==t.package->id:
                s.run->priority_contact.count(s.index) && s.run->priority_contact.at(s.index)==t.key &&
                s.run->warned_until.count(s.index) && s.run->warned_until.at(s.index)>=h);
            double reach=radar && forward?(cued?std::max(radar->cued_m,radar->by_hand_m):radar->by_hand_m):0.;
            if (reach>0. && line.z< -300.) reach=radar->clutter_m>0.?radar->clutter_m:.5*reach;
            const double contrast=AirContrast(s.pos,t.pos)*(forward && !optics.empty()?std::max(1.,optics.front()->vid_m/5000.):1.);
            const bool directed=Dot(crew.cue,line.Normalized())>.7 ||
                (h<crew.scanUntil && Dot(crew.scanDirection,line.Normalized())>.7);
            const double visualReach=9500.*(dynamic?airVisibility_:visibility_)*contrast;
            const double glimpse=AirGlimpse(range,visualReach,focus || directed);
            if (!glimpse && range>reach && ir.empty()) continue;
            if (terrain_ && !terrain_->LineOfSight(s.pos,s.pos.z,t.pos,t.pos.z)) continue;
            const bool sweep=range<reach && Roll(key,1)<(.25+.5*s.pilot.skill)*(1.-.65*range/reach);
            const bool eye=Roll(key,2)<glimpse*(.25+.55*s.pilot.skill)*(forward?1.:.45);
            const bool heat=forward && !ir.empty() && Dot(t.nose,line)>0. && range<ir.front()->rear_m && Roll(key,3)<.3;
            samples.push_back({&t,sweep,eye,heat,cued,forward,contrast,visualReach,returns.size()});
            if (dynamic && (sweep || eye || heat)) {
                const double cell=eye?std::clamp(.003*range,20.,90.):
                    sweep?std::clamp(.012*range,75.,580.):std::clamp(.019*range,100.,400.);
                const Vec3 offset{Roll(key,140)-.5,Roll(key,141)-.5,Roll(key,142)-.5};
                returns.push_back({t.pos+offset*(.36*cell),cell});
            }
        }
        const auto bindings=crew.book.Associate(h*3600.,returns);
        // A coasting contact must not continue to own a number that was
        // just assigned to another return. Keys here route the result to
        // the world actor only after anonymous association has finished.
        if (dynamic && !bindings.empty()) {
            for (auto& old:crew.tracks) {
                auto& prior=old.second;
                if (!prior.binding.number || (h-prior.seen)*3600.>18.01) continue;
                for (const auto& obs:samples) {
                    if (!(obs.eye || obs.sweep || obs.heat) || obs.target->key==old.first ||
                        bindings[obs.slot].number!=prior.binding.number) continue;
                    // Keep the original expiry. Reassigning a possible friendly
                    // must neither erase the veto nor make it perpetual.
                    const double protect=prior.friendlyUntil;
                    if (protect>=h) {
                        auto& next=crew.tracks[obs.target->key];
                        next.friendlyUntil=std::max(next.friendlyUntil,std::min(protect,h+12./3600.));
                    }
                    const auto pursuit=prior.watch;
                    prior={};prior.separated=h;prior.watch=pursuit;
                    prior.friendlyUntil=protect;
                    if (c.review) c.review->AirDecision(h,s.key,s.pos,"Air identity",old.first+
                        " · Unknown · Track reassigned · Track "+std::to_string(bindings[obs.slot].number)+" · Hold");
                    crew.witnessed.erase(old.first);
                    break;
                }
            }
        }
        for (const auto& sample:samples) {
            auto& t=*sample.target;
            const bool sweep=sample.sweep,eye=sample.eye,heat=sample.heat,cued=sample.cued,forward=sample.forward;
            const double contrast=sample.contrast,visualReach=sample.visualReach;
            const bool friendly=s.Own()==t.Own(),focus=t.key==crew.target;
            const auto key=s.key+"|"+t.key;
            const auto line=t.pos-s.pos;
            const double range=line.Length();
            auto& fix=crew.tracks[t.key];
            const bool report=h-fix.report>=10./3600. || (eye && fix.id<h-20./3600. && range<5000.);
            if (sweep || eye || heat) {
                const bool rotary=t.Own()?c.rear->fleet_[t.index].Rotary():t.package->flights[t.index].role==FlightRole::Helicopter;
                const double gap=fix.seen<0.?0.:(h-fix.seen)*3600.;
                const auto link=dynamic?bindings[sample.slot]:AirBinding{};
                const auto measured=dynamic?link.point:t.pos;
                const bool changed=dynamic && fix.binding.number!=link.number;
                const bool broken=fix.seen>=0. && (changed || gap>18.01 ||
                    (measured-fix.point).Length()>1200.+gap*550.);
                const bool heldPlot=link.Hold()!=nullptr;
                const bool notice=changed || fix.binding.group!=link.group ||
                    fix.binding.count!=link.count || fix.binding.Hold()!=link.Hold() ||
                    link.state==Association::Reacquired;
                if (dynamic && (broken || heldPlot)) {
                    // A resolved friendly remains protected through a short
                    // ambiguity. A prior hostile must be identified afresh.
                    if (broken) fix.identity={};
                    else fix.identity.BreakTrack();
                    fix.id=fix.radar=-1.;fix.recognition={};fix.behaviour={};
                    fix.declaration={};fix.velocity={};
                    fix.assistance={};fix.wingReport={};fix.separated=h;
                    crew.witnessed.erase(t.key);
                }
                fix.binding=link;
                const double profile=1.-std::abs(Dot(t.nose.Normalized(),line.Normalized()));
                const bool recognised=dynamic && !heldPlot && eye && fix.recognition.Look(h*3600.,range,
                    visualReach,s.pilot.skill,profile,focus,forward,crew.warned,Roll(key,133));
                const bool visual=eye && (friendly?(dynamic?recognised:command::VisualLook(range,true,visibility_*contrast)==command::VisualLevel::Identified):Sight(h,report?c.review:nullptr,s.key,s.pos,t.key,t.pos,!s.Own(),true,
                    rotary?"Helicopter":"Fixed-wing aircraft",false,false,contrast,dynamic?int(recognised):-1));
                if (!friendly && sweep && report && c.review) c.review->AirSearch(h,s.key,t.key,t.pos,!s.Own());
                if (report) fix.report=h;
                if (sweep) fix.radar=h;
                if (!dynamic && (visual || (sweep && doc && doc->roe!="vid" && (doc->cooperative_id || cued)))) fix.id=h;
                if (dynamic) {
                    auto& id=fix.identity;
                    const auto old=id.label;
                    const auto priorBasis=id.basis;
                    const auto seconds=h*3600.;
                    bool mixed=false;
                    for (const auto& other:crew.tracks) {
                        if (&other.second==&fix || (h-other.second.seen)*3600.>10.) continue;
                        if ((other.second.point-measured).Length()<4000. &&
                            (friendly || other.second.identity.label==AirLabel::Friendly)) {mixed=true;break;}
                    }
                    // A reply is a game abstraction of a recognised friendly. Without
                    // an IFF fit, reduce recognition reliability.
                    const auto* fit=ac.Fit(t.fit);
                    const double recognition=Roll(key,131)*(fit && fit->iff!="none"?1.:.5);
                    id.Observe(seconds,sweep,visual,friendly,mixed || crew.warned,s.pilot.skill,recognition,Roll(key,132));
                    // Intent is inferred from successive measured positions.
                    // A non-reply, parallel flight or search indication is not an attack.
                    const bool approaching=gap>0. && gap<=10.01 && !broken &&
                        Dot((measured-fix.point)*(1./gap),line.Normalized())< -80.;
                    const bool aligned=crew.warned && Dot(crew.cue,line.Normalized())>.80;
                    if (!heldPlot) fix.behaviour.Observe(seconds,approaching,aligned);
                    const auto& addressed=voice_.confirmations;
                    const auto copy=addressed.find({FlightId(s),t.key});
                    const FlightCue* support=nullptr;
                    const FlightCue* witness=nullptr;
                    const auto accept=[&](const FlightCue& cue) {
                        if (heldPlot || cue.observed<=fix.separated || !cue.Correlates(t.key,h,measured)) return;
                        // A controller plot that fits two locally observed aircraft
                        // equally well cannot certify either one by its simulator ID.
                        const auto projected=cue.point+(cue.motion>=.2 && cue.course.HorizontalLength()>=25.?cue.course*cue.Age(h):Vec3{});
                        auto error=[&](Vec3 at){
                            auto diff=at-projected;
                            if (cue.unknownHeight) diff.z=0.;
                            return diff.Length();
                        };
                        for (const auto& other:bindings)
                            if (other.number!=link.number && error(other.point)<=error(measured)+200.) return;
                        if (cue.controllerTrack && (!support || cue.observed>support->observed)) support=&cue;
                        if (cue.confirmed && (!witness || cue.observed>witness->observed)) witness=&cue;
                    };
                    if (copy!=addressed.end()) accept(copy->second);
                    accept(fix.assistance);accept(fix.wingReport);accept(crew.inbox);
                    FlightCue vector;
                    if (s.Own()) {
                        const auto& plot=active_.at(s.index).vector_cue.report;
                        if (plot.subject==t.key && plot.source!=s.key && DeskDistinct(plot.controller,plot) && VectorPolicy::Quality(plot,h)>=.14) {
                            vector={plot.subject,plot.controller,plot.pos,plot.observed,plot.raid};
                            vector.course=plot.estimated_velocity;vector.motion=plot.confidence;
                            vector.controllerTrack=true;vector.unknownHeight=plot.pos.z<=0.;accept(vector);
                        }
                    }
                    const auto plume=crew.witnessed.find(t.key);
                    const bool attack=plume!=crew.witnessed.end() && plume->second>=h;
                    const bool verified=witness!=nullptr;
                    const bool control=support!=nullptr;
                    const double stamp=attack?plume->second*3600.-12.:
                        control?support->observed*3600.:verified?witness->observed*3600.:-1.;
                    const char* channel=control && support->source.find("AWACS")!=std::string::npos?
                        "AWACS correlation":control && support->source=="Air HQ"?"Air HQ correlation":
                        control && support->source=="Sector relay"?"Sector relay correlation":
                        control && s.Own()?"Sector radar correlation":"Ground control correlation";
                    const bool declared=!heldPlot && fix.declaration.issued>fix.separated &&
                        fix.declaration.Match(h,measured,mixed,
                        id.reply || (id.visualFriend && seconds<=id.visualUntil) || id.retained==AirLabel::Friendly);
                    const auto zone=heldPlot?AirZone::Uncertain:ObservedZone(d.country.get(),s.Own(),
                        d.faction.id,measured,returns[sample.slot].resolution);
                    const auto* intent=AirspaceIntent(zone,fix.behaviour.Established());
                    id.Decide(s.Own()?"ours":d.faction.id,seconds,verified,verified,control,attack,mixed,
                        declared,fix.declaration.issued>=0.,fix.behaviour.Established(),fix.behaviour.threat,stamp,channel,intent,
                        heldPlot?link.Hold():fix.friendlyUntil>=h?"Checking prior friendly":nullptr);
                    if (id.label==AirLabel::Friendly && (id.reply || id.visualAt==seconds))
                        fix.friendlyUntil=h+180./3600.;
                    fix.id=id.label==AirLabel::Hostile?h:-1.;
                    if (attack || aligned || fix.behaviour.threat || (approaching && range<6000.))
                        fix.dangerUntil=seconds+6.;
                    if (id.label==AirLabel::Hostile || id.label==AirLabel::Friendly || seconds<fix.dangerUntil)
                        fix.watch={};
                    if (c.review && (notice || old!=id.label || priorBasis!=id.basis || seconds-id.lastNotice>=16.)) {
                        id.lastNotice=seconds;
                        c.review->AirDecision(h,s.key,s.pos,"Air identity",t.key+" · "+AirLabelText(id.label)+
                            " · "+id.basis+" · "+(eye?"Visual":sweep?"Radar":"IRST")+" "+
                            std::to_string(std::lround(range))+" m · "+std::to_string(fix.behaviour.fixes)+(fix.behaviour.fixes==1?" fix":" fixes")+
                            (fix.behaviour.threat?" · closing under lock":"")+
                            (id.retained!=AirLabel::Unknown?" · ID age "+std::to_string(std::lround(seconds-id.confirmedAt))+" s":"")+
                            " · "+link.Describe()+(broken?" · New association":"")+
                            (intent && id.basis==intent?" · Plot "+std::to_string(std::lround(measured.x))+" E "+
                                std::to_string(std::lround(measured.y))+" N":std::string{})+
                            (fix.id==h?" · Cleared":" · Hold"));
                    }
                }
                if (fix.seen>=0. && h>fix.seen && !broken && !heldPlot && fix.seen>fix.separated)
                    fix.velocity=(measured-fix.point)/((h-fix.seen)*3600.);
                fix.point=measured;fix.seen=h;
                fix.raid=t.Own()?-1:t.package->id;
                fix.source=eye?"Visual":sweep?"Radar":"IRST";
            }
            if (dynamic && fix.identity.label==AirLabel::Friendly) continue;
            if (fix.seen<0. || (h-fix.seen)*3600.>4.01) continue;
            ShotGeometry g;
            g.range_m=range;g.altitude_m=s.pos.z;g.look_down=line.z< -300.;
            g.aspect_rad=AngleTo(t.nose,line);g.off_boresight_rad=AngleTo(s.nose,line);
            const auto& flightModel=s.Own()?active_.at(s.index).motion:crew.motion;
            g.launch_g=flightModel.active?flightModel.plane.load_g:h<crew.evading?5.:1.5;
            int weapon=-1;
            std::string reason;
            if (!loaded) reason="No air weapons remaining";
            else if (dynamic && fix.identity.label!=AirLabel::Hostile)
                reason=std::string(AirLabelText(fix.identity.label))+" · "+fix.identity.basis;
            else if (h>fix.id+20./3600.) reason="Awaiting positive identification";
            else if (fix.seen!=h) reason="Reacquiring local track";
            else if (h<crew.ready) reason="Weapon recycling";
            else if (h<crew.evading) reason="Defensive turn";
            else {
                reason="Outside gun range";
                double bestShot=-1.;
                if (doc) for (const auto& choice:doc->shot_order) {
                    if (choice=="gun") {
                        if (load.gun && crew.ammo.gun_s>0. && range<=load.gun->effective_m) {
                            if (g.off_boresight_rad<.14 && weapon==-1) weapon=-2;
                            else reason="Gun off axis";
                        }
                    } else for (std::size_t j=0;j<load.aams.size();++j) {
                        const auto& m=*load.aams[j].first;
                        if (!crew.ammo.missiles[j] || (choice=="sarh")!=IsSemiActive(m.guidance)) continue;
                        if (!ExtendedReach(m) && crew.tactic==ApproachChoice::Support && h<crew.reconsider && range>5000.) {
                            reason="Preserve remaining short-range missiles";continue;
                        }
                        if (IsSemiActive(m.guidance) && (!radar || h-fix.radar>4./3600. || !forward ||
                            (radar->lock_m>0. && range>radar->lock_m))) {reason="No radar lock";continue;}
                        const auto belief=Believe(g,chain,s.pilot,m.guidance,seed_,em::StringKey(key),slice_);
                        const auto zone=CheckEnvelope(m,chain,belief);
                        if (zone.ok) {
                            const double rating=ShotPreference(m,chain,belief,s.pilot);
                            // Preserve doctrine order for near ties.
                            if (rating>bestShot+.025) {bestShot=rating;weapon=static_cast<int>(j);}
                            continue;
                        }
                        reason=m.id+" · "+MissReasonName(zone.reason);
                    }
                    if (weapon==-2) break;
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
        // The pilot knows how long they have been chasing even if a
        // return was lost, reassigned or split. Count missed scans too.
        if (dynamic && crew.intent.owner==PilotTask::Investigate) {
            const auto item=crew.tracks.find(crew.intent.subject);
            if (item!=crew.tracks.end()) {
                auto& fix=item->second;
                const double now=h*3600.;
                const bool fresh=(h-fix.seen)*3600.<=4.01;
                const bool resolved=fresh && (fix.identity.label==AirLabel::Hostile ||
                    fix.identity.label==AirLabel::Friendly);
                const bool held=fix.watch.until>now;
                if (fix.watch.Monitor(now,true,resolved,now<fix.dangerUntil) && !held && c.review)
                    c.review->AirDecision(h,s.key,s.pos,"Monitor contact",item->first+
                        " · ID unresolved after pursuit · continue scanning");
            }
        }
        if (d.pilot_mode) ObservePilot(s,h);
        if (d.pilot_mode==2) {
            // The contact under investigation is independent of the instantaneous
            // best legal shot. A short-lived opening never writes the flight goal.
            const auto& attention=crew.intent.attention.current.subject;
            if (crew.target!=attention) {
                if (attention.empty()) explain("Contact faded",crew.target+" · observation expired");
                else explain(crew.target.empty()?"Acquire":"Switch target",attention);
                crew.target=attention;
            }
            crew.steer={};crew.withdrawing=!loaded;
            crew.clearance=loaded?"No current firing solution":"Unarmed";
            if (!attention.empty()) {
                const auto& tracked=crew.tracks.at(attention);
                const auto age=(h-tracked.seen)*3600.;
                const auto distance=Dist2d(tracked.point,s.pos);
                crew.steer=tracked.point+tracked.velocity*(age+std::min(5.,distance/500.))-s.pos;
                if (!loaded) crew.steer=-crew.steer;
                if (age>4.01) {
                    explain("Reacquire",attention+" · extrapolating last fix");
                    crew.clearance="Reacquiring";
                }
            }
            if (!best) return;
        } else if (!best) {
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
        if (d.pilot_mode!=2 && crew.target!=t.key) {
            explain(crew.target.empty()?"Acquire":"Switch target",t.key+" · "+t.type);
            crew.target=t.key;
        }
        if (d.pilot_mode!=2) {
            const auto& fix=crew.tracks.at(t.key);
            crew.steer=fix.point+fix.velocity*std::min(5.,geometry.range_m/500.)-s.pos;
            crew.withdrawing=!loaded;
            if (!loaded) crew.steer=-crew.steer;
        } else crew.clearance=(selected==-1?"Hold · "+why:"Release")+" · "+t.key;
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
            const bool radarWarning=IsSemiActive(m.guidance) && t.crew->warned &&
                Dot(t.crew->cue,(s.pos-t.pos).Normalized())>.65;
            const double launchSight=visibility_*std::clamp(1.-geometry.range_m/18000.,0.,1.)*(.25+.5*t.pilot.skill);
            if (d.pilot_mode!=2 && Roll(t.key+s.key,4)<(radarWarning?.8:launchSight)) {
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
            if (s.Own()!=t.Own()) {++run->out.air_fights;++run->encounters;}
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
        if (s.Own()==t.Own() && c.review) c.review->AirDecision(h,s.key,s.pos,"Friendly fire",t.key+" · "+r.weapon+" · mistaken identity");
        if (c.review) c.review->AirRound(h,r.number,r.source,r.target,r.weapon,r.start,t.pos,r.speed,"");
        Stores(s,load,h,c.review);
        crew.reason.clear();
        if (d.pilot_mode==2 && selected>=0) {
            const bool nato=!s.Own() && d.faction.id=="nato";
            const bool semi=IsSemiActive(load.aams[static_cast<std::size_t>(selected)].first->guidance);
            crew.launch=nato?(semi?"Fox One":"Fox Two"):(semi?"Radar missile away":"Infrared missile away");
            crew.launchTarget=t.key;
            crew.roundDetail=r.weapon+" · round "+std::to_string(r.number)+" · "+RelativeCall(s,crew.tracks.at(t.key).point)+" · "+VoiceGrid(crew.tracks.at(t.key).point);
        }
        rounds_.push_back(r);
    }
    std::set<std::string> breaks_;
    std::map<std::string,double> lastExchange_;
public:
    #include "surface_clock.inl"
    #include "escort.inl"
    #include "pilot_orders.inl"
    #include "pilot_radio.inl"
    #include "pilot_smoke.inl"
    #include "pilot_emissions.inl"
public:
    bool RoundsInFlight() const { return !surface_.empty() || !rounds_.empty() || !panels_.empty() || desks_.Pending(); }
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
            if (crew.started!=f.started) {crew={};crew.started=f.started;crew.element=f.lead;}
            crew.last=h;
            sky[key]={key,a.type,a.regiment,f.combat_fit,f.pos,f.direction,item.first,0,nullptr,nullptr,&crew,pilot(true)};
        }
        bool tankerReady=false;
        if (d.OuterAir()) for (const auto& group:groups) {
            const auto& task=packages[static_cast<std::size_t>(group.package)];
            for (const auto& plane:task.flights) if (plane.role==FlightRole::Tanker && !plane.aborted &&
                !plane.breakOff && plane.ActingLead() && plane.route.size()>2 &&
                h>=plane.route[1].t_h && h<=plane.route[plane.route.size()-2].t_h) tankerReady=true;
        }
        for (auto& group:groups) {
            auto& p=packages[static_cast<std::size_t>(group.package)];
            auto& run=group.run;
            for (auto fi:run.order) {
                auto& fl=p.flights[fi];
                if (fl.lost>=fl.count ||
                    run.FlightDone(p,fi) || fl.route.empty() || h<fl.route.front().t_h || h>=fl.route.back().t_h) continue;
                if (c.review && run.next_leg[fi]==0) c.review->FlightStart(p,fi);
                auto pl=pilot(false);
                if (c.staff && fl.officer>=0 && static_cast<std::size_t>(fl.officer)<c.staff->officers.size() && fl.ActingLead()==1) {
                    const auto& officer=c.staff->officers[static_cast<std::size_t>(fl.officer)];
                    pl.skill=.5*(pl.skill+officer.Effective(officer.def.skills.airmanship));
                }
                const auto flight="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1);
                int leadSlot=fl.ActingLead();
                for (int slot=1;slot<=fl.count;++slot) {
                    if (!fl.members.empty()?fl.members[static_cast<std::size_t>(slot-1)]==2:slot<=fl.lost) continue;
                    const auto key=flight+"/member/"+std::to_string(slot);
                    auto& crew=crews_[key];
                    const auto base=fl.MemberAt(h,slot);
                    const auto dir=fl.MemberAt(h+1./3600.,slot)-base;
                    if (fl.role==FlightRole::Missile) {
                        sky[key]={key,fl.aircraft,fl.callsign,fl.aircraft,base,dir.Normalized(),fi,slot,&p,&run,nullptr,pl};
                        if (c.review) c.review->Cruise(p,fi,slot,h,base,{});
                        continue;
                    }
                    if (!leadSlot) leadSlot=slot;
                    const auto lead=fl.withdrawn.count(slot)?key:flight+"/member/"+std::to_string(leadSlot);
                    const auto next=run.next_leg[fi]+1;
                    const auto waypoint=fl.MemberPoint(next,slot);
                    const auto& leg=fl.route[next];
                    const double dt=step/slices;
                    const double remaining=std::max(dt,(leg.t_h-h)*3600.);
                    const auto at=crew.last<0.?base:crew.pos;
                    const auto* aircraft=d.faction.Aircraft(fl.aircraft);
                    const double top=aircraft?std::max(aircraft->cruise_mps,aircraft->attack_mps):dir.HorizontalLength();
                    const double speed=std::clamp(dir.HorizontalLength(),1.,std::max(1.,top*1.15));
                    const double error=Dist2d(at,base);
                    const bool managed=d.pilot_mode==2;
                    const bool evade=h<crew.evading || (managed && crew.intent.state==PilotState::Evasive);
                    const bool tactical=managed?crew.offsetActive:!crew.tacticName.empty();
                    const bool merge=crew.steer.LengthSquared()>0. && crew.steer.Length()<9000.;
                    const bool pursuing=tactical || (crew.steer.LengthSquared()>0. && crew.steer.Length()<22000.);
                    const bool slack=remaining>12. && error<std::min(5000.,remaining*speed*.32);
                    const bool damaged=!fl.members.empty() && fl.members[static_cast<std::size_t>(slot-1)]==1;
                    if (crew.last<0. && aircraft) {
                        if (c.review && (fl.arms || fl.weapons))
                            c.review->AirDecision(fl.route.front().t_h,key,fl.MemberPoint(0,slot),"Ground weapons remaining",
                                fl.GroundManifest(slot,fl.ArmFit(*aircraft,d.theatre.year)));
                        if (c.review && !fl.arm_load.empty())
                            c.review->AirDecision(fl.route.front().t_h,key,fl.MemberPoint(0,slot),"ARM briefing",
                                fl.arm_report.empty()?"No reliable emitter report":fl.arm_report+
                                (fl.arm_secondary.empty()?"":" · alternate "+fl.arm_secondary));
                        crew.fuel.Start(*aircraft);
                        crew.fuel.offload_kg=fl.tanker_kg;
                    }
                    if (aircraft && crew.fuel.Share()<=aircraft->bingo_share && !crew.reserve) {
                        crew.reserve=true;
                        if (c.review) c.review->AirDecision(h,key,at,"Reserve","End pursuit · recover");
                    }
                    const bool suppressor=fl.role==FlightRole::Hunter || fl.role==FlightRole::Sead;
                    auto& rack=fl.racks[slot];
                    const bool payloadDue=rack.payload>0 && (!fl.released || rack.approaching);
                    if (fl.OnTask(slot) && !crew.reserve && !crew.clean && !crew.winchester) {
                        const bool empty=suppressor && !rack.antiRadar;
                        if (empty && !payloadDue) {
                            crew.winchester=true;
                            fl.withdrawn.insert(slot);
                            if (c.review) c.review->AirDecision(h,key,at,"Return to base",
                                rack.payload?"Suppression complete · pass closed · stores retained":"No mission weapons remaining");
                        } else if (empty && !crew.passReviewed) {
                            crew.passReviewed=true;
                            if (c.review) c.review->AirDecision(h,key,at,"Reassess","No ARM · continue assigned secondary pass");
                        } else if (fl.released && !rack.approaching && fl.weapons && !crew.passReviewed) {
                            crew.passReviewed=true;
                            if (c.review) c.review->AirDecision(h,key,at,"Reassess",
                                rack.payload?"No release · stores retained":suppressor?"Secondary away · retain suppression task":"Delivery complete · egress");
                        }
                    }
                    const bool recovering=fl.breakOff || crew.reserve || crew.winchester || crew.clean;
                    if (p.support_run && !crew.passReviewed && payloadDue && (recovering || fl.aborted) &&
                        (fl.role==FlightRole::Strike || fl.role==FlightRole::Helicopter)) {
                        crew.passReviewed=true;
                        if (c.review) c.review->AirDecision(h,key,at,"Pass cancelled",
                            fl.aborted?"Recalled before release":crew.reserve?"Recovery reserve reached":
                            crew.clean?"Stores jettisoned":"Flight withdrew before release");
                    }
                    const bool guard=crew.guarding && !damaged && !fl.aborted && !recovering;
                    const bool cover=h<crew.coverUntil && !damaged && !fl.aborted && !recovering;
                    const bool fighter=d.fighter_coordination && (fl.role==FlightRole::Sweep || fl.role==FlightRole::Cap ||
                        fl.role==FlightRole::Escort) && Missiles(crew);
                    crew.fighterCover=fighter && !recovering && !damaged;
                    crew.regained=error<=std::max(600.,speed*dt);
                    const bool free=(managed?crew.intent.Controls():cover || guard || (pursuing && (fighter || slack || tactical || merge)))
                        && !damaged && !fl.aborted && !recovering;
                    Vec3 goal=waypoint;
                    std::string action=fl.aborted?"Recall · return ordered":"Proceed · "+leg.tag;
                    if (managed && free && !evade) {
                        goal=crew.decisionGoal;
                        action=crew.decisionAction;
                    } else if (!managed && cover && !evade && !merge) {
                        goal=crew.coverPoint;
                        action="Cover wingman · "+crew.coverPeer;
                    } else if (!managed && guard && !evade && (!tactical || (fighter && crew.tactic==ApproachChoice::Support))) {
                        goal=crew.guardGoal;
                        action="Screen · "+crew.guardReason;
                    } else if (evade || free) {
                        Vec3 aim=evade?Vec3{-crew.heading.y,crew.heading.x,0.}*(slot%2?1.:-1.):tactical?crew.tacticVector:crew.steer;
                        if (evade && (crew.warned || h<crew.smokeUntil) && Dot(aim,crew.Danger(h))>0.) aim=-aim;
                        goal=at+aim.Normalized()*std::min(8000.,speed*12.);
                        goal.z=std::max(50.,goal.z);
                        action=evade?"Evade · warning":tactical?crew.tacticName:crew.withdrawing?"Separate · stores depleted":"Investigate · local contact";
                    } else if (error>speed*dt+450. && !fl.aborted) {
                        action=damaged?"Rejoin · damage":!managed && pursuing?"Rejoin · scheduled fix due":"Rejoin · regain station";
                    }
                    // While rolling out of a diversion, blend towards the current
                    // active leg. No old waypoint is pushed back into the route.
                    const double rejoinAge=h*3600.-crew.intent.handoff;
                    const bool easing=managed && !evade && !free && !damaged && !recovering && !fl.aborted &&
                        crew.intent.state==PilotState::Rejoin && rejoinAge>0. && rejoinAge<10. && remaining>12.;
                    if (easing) {
                        const auto scale=rejoinAge/10.;
                        const auto towards=(waypoint-at).Normalized();
                        const auto blend=crew.heading.Normalized()*(1.-scale)+towards*scale;
                        if (blend.LengthSquared()>.001) goal=at+blend.Normalized()*std::min(5000.,Dist2d(at,waypoint));
                    }
                    if (slot>leadSlot && !evade && !free && !fl.aborted && !recovering && !easing) {
                        const auto& leader=crews_.at(lead);
                        const auto drift=leader.pos-fl.MemberAt(h,leadSlot);
                        if (drift.HorizontalLength()>450. && drift.HorizontalLength()<3500. &&
                            Dist2d(at,leader.pos)<4500. && remaining>20. && !damaged && visibility_>.25 &&
                            (!terrain_ || terrain_->LineOfSight(at,at.z,leader.pos,leader.pos.z))) {
                            goal=base+drift+dir*6.;
                            action="Regroup · leader in sight";
                        }
                    }
                    // Bearing cues narrow an existing search on either side.
                    // A warning alone cannot create a contact or weapons clearance.
                    if (fighter && !free && !evade && !recovering && !crew.warned &&
                        h>=crew.cueReady && crew.cue.HorizontalLength()>.5 && crew.inbox.Valid(h) &&
                        !crew.inbox.relief && !crew.inbox.trail && crew.inbox.Age(h)<35. &&
                        Dot((crew.inbox.point-at).Normalized(),crew.cue)>.68 && Dot(crew.heading,crew.cue)<.94) {
                        crew.cueReady=h+18./3600.;
                        crew.scanUntil=h+7./3600.;crew.scanDirection=crew.cue;
                        if (c.review) c.review->AirDecision(h,key,at,"RWR correlation","Bearing near received plot · search only");
                    }
                    if (recovering && !evade) {
                        goal=fl.MemberPoint(fl.route.size()-1,slot);
                        if (fl.hasGate && !crew.gatePassed) {
                            if (!InHome(at) || Dist2d(at,fl.recoveryGate)<1500.) crew.gatePassed=true;
                            else {
                                goal=fl.recoveryGate;
                                if (fl.splitReturn && h<fl.dashUntil && Dist2d(at,goal)>18000.) {
                                    const auto out=(goal-at).Normalized();
                                    goal=goal+Vec3{-out.y,out.x,0.}*(slot%2?12000.:-12000.);
                                }
                            }
                        }
                        if (fl.route.back().tag=="land") {
                            // A breakaway is no longer following the scheduled
                            // leg. Descend against distance to the home field.
                            const double distance=Dist2d(at,goal);
                            const double height=aircraft && aircraft->helicopter?150.:
                                crew.reserve && !crew.warned?4100.:std::clamp(at.z,900.,5000.);
                            goal.z=fl.hasGate && !crew.gatePassed?height:std::min(height,.06*distance);
                        }
                        action=fl.breakOff?(h<fl.dashUntil?"Dash · disengage":"Recover · task cancelled"):crew.clean?"Recover · payload jettisoned":crew.winchester?
                            (suppressor?"Recover · mission weapons depleted":"Recover · missiles depleted"):"Recover · fuel reserve";
                        fl.withdrawn.insert(slot);
                    }
                    const bool onPass=rack.approaching && !rack.busy && fl.OnTask(slot) &&
                        (!p.support_run || (!evade && !free && !recovering));
                    if (onPass) {
                        goal=rack.extending?rack.outbound:rack.releasePoint;
                        action=rack.extending?"Reposition for second pass":rack.second?"Second pass":"Complete individual pass";
                    }
                    const bool performance=d.OuterAir() && aircraft && !aircraft->drone;
                    const bool heavy=fl.role==FlightRole::Strike || fl.role==FlightRole::Dead || fl.role==FlightRole::Helicopter;
                    const double stores=crew.clean?0.:rack.payload?1.:rack.antiRadar?.5:
                        heavy && !fl.released?1.:crew.winchester || fl.released?0.:.26;
                    const double altitude=at.z+(terrain_?terrain_->Height(at.x,at.y):0.);
                    const auto profile=performance?AirProfile::At(std::max(aircraft->max_mps,top),
                        aircraft->accel_mps2,aircraft->climb_mps,altitude,crew.fuel.Share(),stores,aircraft->helicopter):AirProfile{};
                    const bool departing=performance && fl.route.front().tag=="takeoff" && next==1;
                    const bool landing=performance && leg.tag=="land";
                    const bool escape=performance && crew.fuel.fast_jet && !crew.reserve && !damaged &&
                        (h<fl.dashUntil || crew.clean || (heavy && fl.released && !rack.payload && int(next)<=fl.release_index+2));
                    if (performance && !free && !evade) {
                        if (escape && !landing && !recovering) action="Dash · stores clear";
                        if (departing) action="Depart · "+fl.route.front().feature;
                        if (landing) action="Land · "+leg.feature;
                        if (crew.reserve && fl.route.back().tag!="land" && !aircraft->helicopter && remaining>150. && !landing && !crew.warned)
                            goal.z=std::max(goal.z,4100.);
                    }
                    if (performance && evade && !aircraft->helicopter)
                        goal.z=std::clamp(at.z+(at.z>1200.?-1.:1.)*profile.climb*9.,120.,11500.);
                    // Keep the filed hide and weapon height. Only begin the
                    // short rise when this member reaches its own final leg.
                    const bool pop=p.support_run && fl.role==FlightRole::Helicopter && !evade && !free &&
                        (recovering || fl.released || leg.tag=="target" || leg.tag=="hide");
                    if (pop) {
                        const auto phase=SupportProfile::Order(recovering || (fl.released && !rack.approaching),
                            leg.tag=="target" || rack.approaching,Dist2d(at,goal),slot%2==0);
                        crew.support.Change(phase,c.review,h,key,at);
                        if (phase==SupportProfile::Low) goal.z=std::min(goal.z,d.tuning.Get("route.helo_hide_agl_m"));
                        if (phase==SupportProfile::Mask && !landing) goal.z=std::min(goal.z,20.);
                    }
                    if (crew.nav.Changed(h,action,lead,static_cast<int>(next),goal)) {
                        if (c.review && !crew.nav.leader.empty() && crew.nav.leader!=lead)
                            c.review->AirDecision(h,key,at,"Succession","Surviving lead · "+lead);
                        std::vector<Vec3> path;
                        if (Dist2d(goal,waypoint)>1.) path.push_back(goal);
                        if (recovering) {
                            path={goal};
                            if (fl.hasGate && !crew.gatePassed) path.push_back(fl.route.back().pos);
                        }
                        else for (auto k=next;k<fl.route.size();++k) path.push_back(fl.MemberPoint(k,slot));
                        crew.nav.Order(c.review,h,key,action,lead,static_cast<int>(next),goal,path);
                    }
                    const double demand=Dist2d(at,goal)/(remaining+dt);
                    const bool screening=managed?free && crew.intent.owner==PilotTask::Screen:guard;
                    const double pace=screening && !evade?std::max(speed,top):recovering && aircraft?aircraft->cruise_mps:evade || free || action.find("Regroup")==0?speed:
                        std::clamp(demand,.8*speed,(damaged?1.05:1.32)*speed);
                    const bool manoeuvring=crew.last>=0. && (evade || (managed?free:cover || (free && (merge || tactical))));
                    if (!manoeuvring) crew.motion.active=false;
                    else if (!crew.motion.active) crew.motion.Configure(fl.aircraft,aircraft);
                    double commanded=pace;
                    if (performance) {
                        // The plan already shortened clean egress legs. Applying
                        // the full dash a second time leaves jets parked at the fix.
                        const double timed=Dist2d(at,goal)/(remaining+dt);
                        const double dash=std::max(pace,aircraft->cruise_mps*1.45);
                        const double requested=free || evade || onPass?pace:recovering?(escape?dash:pace):
                            departing || landing?timed:std::min(escape?dash:pace,timed);
                        if (crew.last<0.) crew.actualSpeed=departing?20.:pace;
                        commanded=profile.Pace(crew.actualSpeed,requested,dt);
                    }
                    auto pos=crew.last<0.?base:manoeuvring?
                        crew.motion.Fly(at,crew.heading,goal,dt,aircraft?aircraft->cruise_mps:speed,evade,
                            performance?&profile:nullptr,performance?crew.actualSpeed:0.):
                        FlightNavigator::Step(at,crew.heading,goal,dt*commanded,dt);
                    if (performance && !manoeuvring && crew.last>=0.) {
                        const double verticalTime=onPass || pop?dt:recovering && !evade && fl.route.back().tag=="land"?
                            std::max(dt,std::min(10.,Dist2d(at,goal)/std::max(1.,commanded))):remaining;
                        const double desired=(goal.z-at.z)/std::max(dt,verticalTime);
                        pos.z=at.z+dt*std::clamp(desired,-profile.climb,profile.climb);
                    }
                    const auto nose=crew.last<0.?dir:pos-crew.pos;
                    const bool landed=performance && recovering && pos.z<1. && Dist2d(pos,fl.route.back().pos)<10.;
                    if (crew.last>=0. && !landed) {
                        const double mps=Dist2d(at,pos)/dt;
                        crew.actualSpeed=(pos-at).Length()/dt;
                        crew.fuel.Burn(dt*(performance?profile.flow:1.),performance?crew.actualSpeed:mps,manoeuvring?crew.motion.plane.load_g:free?4.:1.,crew.fuel.fast_jet && mps>1.35*crew.fuel.cruise_mps);
                        if (crew.fuel.offload_kg>0. && (!d.OuterAir() || (tankerReady && !InHome(pos) && !evade && !free))) {
                            const double before=crew.fuel.left_kg;
                            crew.fuel.Rendezvous();
                            if (crew.fuel.left_kg>before && c.review)
                                c.review->AirDecision(h,key,pos,"Tanker transfer",std::to_string(int(crew.fuel.left_kg-before))+" kg · allocated receiver");
                        }
                    }
                    fl.flown[slot].emplace_back(h,pos);
                    crew.pos=pos;crew.last=h;crew.heading=nose;
                    if (c.review) c.review->AirMotion(h,key,pos,nose,crew.fuel.left_kg,crew.fuel.capacity_kg);
                    // An early return can reach its station before the rest
                    // of the flight. Keep recording it but retire it from combat.
                    if (landed) continue;
                    // A drone remains a target following its filed flight, without
                    // generating pilot decisions, observations or radio traffic.
                    sky[key]={key,fl.aircraft,fl.callsign,fl.aircraft,pos,nose,fi,slot,&p,&run,&crew,pl,
                              false,d.pilot_mode==2 && aircraft && aircraft->drone};
                }
            }
        }
        Travel(sky,groups,packages,c,h);
        const auto lastSurface=surface_serial_;
        Surface(sky,c,h);
        // Cruise tracks have no pilot, radio, onboard search or combat load.
        for (auto it=sky.begin();it!=sky.end();) {
            if (!it->second.crew) it=sky.erase(it); else ++it;
        }
        if (d.pilot_mode==2) WitnessLosses(sky,c,h);
        if (discipline_) for (auto& item:sky) {
            auto& s=item.second;
            if (!s.dead && !s.uncrewed) Emissions(s,c,h);
        }
        Listen(sky,c,h);
        breaks_.clear();
        for (auto& item:sky) {
            auto& s=item.second;
            if (s.uncrewed) continue;
            AntiRadar(s,c,h);
            if (!s.dead && s.pos.z>=50.) Assess(s,sky,c,h);
        }
        if (d.pilot_mode==2) LaunchWarnings(sky,c,h,lastSurface);
        for (auto& entry:sky) if (!entry.second.dead && !entry.second.uncrewed) Tactics(entry.second,c,h);
        EscortOrders(sky,c,h);
        for (auto& item:sky) {
            auto& s=item.second;
            if (s.dead || s.uncrewed) continue;
            auto& crew=*s.crew;
            if (breaks_.count(s.key)) crew.evading=std::max(crew.evading,h+8./3600.);
            // Reassess after this scan's receiver, smoke and pilot decisions,
            // before the resolver checks for a release on the same clock.
            if (!s.Own()) {
                auto& flight=s.package->flights[s.index];
                if (flight.weapons>0 && static_cast<std::size_t>(s.slot)<flight.racks.size()) {
                    auto& rack=flight.racks[s.slot];
                    const auto* model=d.faction.Aircraft(flight.aircraft);
                    const bool damaged=!flight.members.empty() && flight.members[s.slot-1]==1;
                    const bool warning=s.run->warned_until.count(s.index) && s.run->warned_until.at(s.index)>=h;
                    const bool avoiding=crew.intent.owner==PilotTask::Avoid || crew.intent.state==PilotState::CloseFight;
                    const bool danger=h<crew.evading || crew.warned || h<crew.smokeUntil || avoiding ||
                        crew.intent.state==PilotState::Evasive || crew.intent.attention.current.urgent;
                    rack.AssessRisk(h,danger,warning || crew.intent.state==PilotState::Cautious,
                        crew.intent.Controls() || crew.reserve || crew.clean || crew.winchester,
                        model && !damaged && crew.fuel.Share()>model->bingo_share+.1);
                }
            }
            if (s.Own() && crew.coverReport>=0. && h<crew.coverUntil) {
                const auto next=crew.coverPoint+crew.coverVelocity*((h-crew.coverReport)*3600.);
                if (InHome(next)) {
                    crew.coverPoint=next;crew.coverReport=h;
                } else crew.coverUntil=h;
            }
            if (s.Own() && active_.at(s.index).task==Task::Patrol && h>=crew.nextCoverCall &&
                h>=crew.evading && !crew.warned && !Guiding(s,c)) {
                const auto& self=active_.at(s.index);
                for (const auto& pair:sky) {
                    const auto& mate=pair.second;
                    if (!mate.Own() || mate.key==s.key || mate.dead || mate.uncrewed) continue;
                    const auto& wing=active_.at(mate.index);
                    if (self.lead.empty() || self.lead!=wing.lead || self.started!=wing.started ||
                        wing.phase==Phase::Home || !InHome(mate.pos) || Dist2d(s.pos,mate.pos)>45000.) continue;
                    // A pilot already covering us is not a fresh engagement.
                    // Never generate reciprocal requests from the assist itself.
                    if (mate.crew->coverPeer==s.key && mate.crew->coverUntil>h) continue;
                    if (!mate.crew->warned && h>=mate.crew->evading &&
                        !(mate.crew->intent.committed && mate.crew->intent.owner==PilotTask::Investigate &&
                          !crew.intent.close && Dist2d(s.pos,mate.pos)>6500.)) continue;
                    // Use the course reported in the call, not a live trail
                    // of the wingman's position between radio updates.
                    const auto course=Vec3{mate.nose.x,mate.nose.y,0.}.Normalized();
                    const auto cover=CoverRendezvous(s.pos,mate.pos,course);
                    if (!InHome(cover)) continue;
                    crew.nextCoverCall=h+35./3600.;
                    command::AirGroundMessage call{h,mate.key,s.key,"Flight net · request cover","Regroup · cover my position",mate.pos,s.pos};
                    call.received=command::VoiceReadable(mate.pos,s.pos,Roll(mate.key+s.key,49));
                    Transmit(c.review,call);
                    if (call.received) {
                        crew.coverPeer=mate.key;crew.coverUntil=h+45./3600.;crew.coverPoint=cover;
                        crew.coverReport=h;
                        crew.coverVelocity=course*std::clamp(wing.actualSpeed,150.,400.);
                        if (c.review) c.review->AirDecision(h,s.key,s.pos,"Cover wingman",mate.key);
                    }
                    break;
                }
            }
            if (d.pilot_mode) DecidePilot(s,c,h);
            if (!s.Own()) continue;
            auto& f=active_.at(s.index);
            if (f.phase==Phase::Home && h>=crew.evading) continue;
            const bool managed=d.pilot_mode==2;
            const bool tactical=!crew.tacticName.empty();
            // Compare only the indicated bearing with the vector. An RWR
            // supplies neither identity nor target range. Keep the GCI order.
            if (managed && f.phase==Phase::Out && f.task==Task::Patrol && f.raid>=0 &&
                !crew.intent.HoldsControl() && !crew.warned && h>=crew.evading && !f.pursuit.Fresh(h) && h>=crew.cueReady &&
                f.vector_cue.Fresh(h) && crew.cue.HorizontalLength()>.5) {
                auto expected=f.vector_cue.report.pos-s.pos;expected.z=0.;
                const double agreement=Dot(expected.Normalized(),crew.cue);
                if (agreement>.55 && Dot(s.nose,crew.cue)<.94) {
                    crew.scanDirection=crew.cue;crew.scanUntil=h+8./3600.;crew.cueReady=h+16./3600.;
                    if (c.review) c.review->AirDecision(h,s.key,s.pos,"RWR correlation","Bearing near controller estimate · search only");
                }
            }
            const bool pursuit=managed?crew.intent.Controls() && InHome(crew.decisionGoal):f.task==Task::Patrol && (tactical || (crew.steer.LengthSquared()>0. && crew.steer.Length()<22000.))
                && InHome(s.pos) && InHome(s.pos+(tactical?crew.tacticVector:crew.steer));
            if (h<crew.evading || pursuit) {
                auto aim=h<crew.evading?Vec3{-s.nose.y,s.nose.x,0.}:managed?crew.decisionGoal-s.pos:crew.tacticName.empty()?crew.steer:crew.tacticVector;
                if (h<crew.evading && (crew.warned || h<crew.smokeUntil) && Dot(aim,crew.Danger(h))>0.) aim=-aim;
                f.evading=h<crew.evading || (managed?crew.intent.owner==PilotTask::Avoid:crew.withdrawing);
                f.manoeuvre=managed && crew.intent.state==PilotState::Defensive?crew.decisionAction:
                    f.evading?"":managed?crew.decisionAction:crew.tacticName;
                f.dodge=aim.Normalized();
                f.dodge.z=std::clamp(aim.z/2000.,-.32,.32);
                f.dodge_until=h+(step/slices)/3600.;
            }
        }
        // All pilots decide against the same snapshot before new calls arrive.
        if (d.pilot_mode==2) for (auto& item:sky)
            if (!item.second.dead && !item.second.uncrewed && item.second.pos.z>=50.) PilotCalls(item.second,sky,c,h);
        if (CommandScan()) for (auto it=crews_.begin();it!=crews_.end();) {
            if (h-it->second.last>120./3600.) it=crews_.erase(it);
            else ++it;
        }
    }
