// Included by CampaignFlights. Surveillance never asks for a mission role.
// A plot belongs to one receiver. Only the sector board merges reports.
private:
    // Keep time-bounded evidence for the pass resolver, which can run after the scan.
    struct RadarFix { double h; int raid; std::size_t flight; std::string subject; Vec3 origin; };
    std::map<std::string,std::vector<RadarFix>> fixes_;
    std::map<std::string,double> alerted_;
    bool Guiding(const std::string& id) const {
        return std::any_of(surface_.begin(),surface_.end(),[&](const auto& s){return s.guided && s.controller==id;});
    }
    bool OnWatch(const ObjectState& site,std::size_t k,double h) const {
        const auto alert=alerted_.find(site.id);
        const auto& eq=site.equipment;
        const bool supporting=k<eq.parts.size() && Guiding(eq.parts[k].id);
        return eq.Watch(k,h*3600.,alert!=alerted_.end() && alert->second>=h,supporting);
    }
    bool Tracking(const std::string& id,const std::string& subject,double h) const {
        auto it=fixes_.find(id);
        if (it==fixes_.end()) return false;
        for (const auto& f:it->second) if (f.subject==subject && h>=f.h && (h-f.h)*3600.<=12.) return true;
        return false;
    }
    std::map<std::string,std::string> ground_modes_;
    void RadarModes(double h,const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink,bool silent) {
        if (!sink) return;
        for (const auto& pair:outerBatteries_) {
            const auto& site=pair.second;
            const auto& gear=site.equipment;
            for (std::size_t k=0;k<gear.parts.size();++k) {
                const auto& part=gear.parts[k];
                if (!FireUnit::Radio(part)) continue;
                const bool track=gear.CanSense(k) && Guiding(part.id);
                const bool search=part.model!="hawk_director" && gear.Watch(k,h*3600.,false);
                const char* mode=track?"Track":search?"Search":"Standby";
                auto& last=ground_modes_[part.id];
                if (last==mode) continue;
                last=mode;
                sink->AirDecision(h,part.id,gear.Place(site.pos,k),"Ground radar status",last+" · "+part.model);
            }
        }
        for (std::size_t j=0;j<truth.size();++j) {
            const auto& site=truth[j];
            const auto& obj=d.theatre.objects[j];
            if (!site.equipment.Detailed() || obj.decoy) continue;
            for (std::size_t k=0;k<site.equipment.parts.size();++k) {
                const auto& part=site.equipment.parts[k];
                if (part.vacant || (!FireUnit::Radio(part) && part.role!="height")) continue;
                const bool live=!(obj.player && silent) && !site.overrun && !site.march && site.travelling_until_h<=h &&
                    site.function>.05 && Emitting(site,k,h);
                const bool tracking=live && GroundTrack(part,h);
                const char* mode=!live?"Standby":tracking?"Track":"Search";
                auto& last=ground_modes_[part.id];
                if (last==mode) continue;
                last=mode;
                sink->AirDecision(h,part.id,site.equipment.Place(site.pos,k),"Ground radar status",last+" · "+part.model);
            }
        }
    }
    std::map<int,Plot> warning_batch_;
    std::map<std::string,double> last_height_;
    std::map<std::string,Plot> height_queue_,radar_baselines_;
    void Recommend(const Plot& r) {
        auto& old=warning_batch_[r.raid];
        if (orders_only_ && reporting_ && old.raid>=0) {
            const double now=std::max(r.observed,old.observed);
            const auto quality=VectorPolicy::Quality(r,now),previous=VectorPolicy::Quality(old,now);
            if (quality!=previous) {if (quality>previous) old=r;return;}
        }
        if (old.raid<0 || (r.height_source.empty()!=old.height_source.empty()?
            !r.height_source.empty():r.observed!=old.observed?r.observed>old.observed:
            r.sigma!=old.sigma?r.sigma<old.sigma:std::tie(r.source,r.subject)<std::tie(old.source,old.subject))) old=r;
    }
    struct Mover {
        std::string id;
        Vec3 pos;
        double area;
        const Package* package;
        std::size_t flight;
        const AircraftType* type;
    };
    #include "hq.inl"
    template<class Airborne>
    void Sweep(double h,double dt,const std::vector<Airborne>& groups,const std::vector<Package>& packages,
               const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink,unsigned seed,
               const RearServices& rear,bool silent) {
        std::vector<Mover> movers;
        for (const auto& group:groups) {
            const auto& p=packages[static_cast<std::size_t>(group.package)];
            for (auto fi:group.run.order) {
                const auto& fl=p.flights[fi];
                if (fl.route.empty() || group.run.FlightDone(p,fi) || h<fl.route.front().t_h || h>=fl.route.back().t_h) continue;
                const auto* type=d.faction.Aircraft(fl.aircraft);
                if (!type) continue;
                for (int slot=1;slot<=fl.count;++slot) {
                    if (fl.members.empty()?slot<=fl.lost:fl.members[static_cast<std::size_t>(slot-1)]==2) continue;
                    const auto id="raid/"+std::to_string(p.id)+"/"+std::to_string(fi+1)+"/member/"+std::to_string(slot);
                    movers.push_back({id,fl.FlownAt(h,slot),type->rcs_m2,&p,fi,type});
                }
            }
        }
        for (const auto& item:active_) {
            const auto& plane=rear.fleet_[item.first];
            if (plane.Flying() && item.second.pos.z>0.)
                movers.push_back({Tail(item.first),item.second.pos,plane.Lift()?12.:3.,nullptr,0,nullptr});
        }
        for (auto& pair:fixes_) {
            auto& list=pair.second;
            list.erase(std::remove_if(list.begin(),list.end(),[&](const RadarFix& f){return h-f.h>.25;}),list.end());
        }
        if (movers.empty()) {height_queue_.clear();radar_baselines_.clear();watch_previous_.clear();RadarModes(h,d,truth,sink,silent);return;}
        const auto second=static_cast<unsigned>(std::lround(h*3600.));
        if (orders_only_ && second%60==0) {
            for (auto it=radar_baselines_.begin();it!=radar_baselines_.end();)
                if ((h-it->second.observed)*3600.>120.) it=radar_baselines_.erase(it);else ++it;
        }
        if (reporting_ && second%10==0) GroundObservers(h,second,movers,d,truth,sink);
        for (std::size_t j=0;j<truth.size();++j) {
            const auto& site=truth[j];
            const auto& obj=d.theatre.objects[j];
            const auto& eq=site.equipment;
            if (!eq.Detailed()) continue;
            const auto& parts=eq.parts;
            const bool offline=site.travelling_until_h>h || site.overrun || site.march || site.function<=.05 ||
                               (obj.player && silent) || obj.decoy || !eq.Powered();
            if (offline || !eq.CanSearch()) fixes_.erase(site.id);
            if (offline || !eq.Linked()) alerted_.erase(site.id);
            for (const auto& set:parts) {
                if (set.vacant) continue;
                if (set.role=="height" && (offline || !eq.CanMeasureHeight())) height_queue_.erase(set.id);
                if ((offline || set.disabled) && FireUnit::Radio(set)) fixes_.erase(set.id);
            }
            if (offline) continue;
            const bool linked=eq.Linked();
            std::vector<std::pair<Plot,const Mover*>> hits;
            for (std::size_t k=0;k<parts.size();++k) {
                const auto& set=parts[k];
                const bool tactical=set.role!="search";
                if (set.disabled || !FireUnit::Radio(set)) continue;
                const bool directed=set.model=="s75_radar" || set.model=="s125_radar";
                const auto model=WarningRadar::Type(set.model);
                if (!model.period) continue;
                const auto origin=site.equipment.Place(site.pos,k);
                const auto phase=em::Uniform01(em::DrawHash(seed,em::Stream::AirCombat,em::StringKey(set.id),0u,29u));
                for (const auto& m:movers) {
                    const auto delta=m.pos-origin;
                    if (tactical && delta.Length()>model.limit) continue;
                    const bool cue=tactical && linked && m.package && plots_.count(m.package->id);
                    if (tactical && cue && Dist2d(plots_.at(m.package->id).pos,site.pos)<=model.limit)
                        alerted_[site.id]=h+30./3600.;
                    if (!OnWatch(site,k,h)) continue;
                    if (directed && !cue && !(Guiding(set.id) && Tracking(set.id,m.id,h)) && !std::any_of(hits.begin(),hits.end(),[&](const auto& x){return x.second==&m;})
                        && !Tracking(site.id,m.id,h)) continue;
                    if (!model.Crossed(h*3600.,dt,std::atan2(delta.x,delta.y),phase)) continue;
                    const auto distance=delta.Length();
                    const auto probability=model.Probability(distance,m.pos.z,m.area,0.);
                    if (!probability) continue;
                    const auto key=em::StringKey(set.id+"|"+m.id);
                    const auto draw=em::Uniform01(em::DrawHash(seed,em::Stream::AirCombat,key,second,30u));
                    if (draw>=probability) continue;
                    if (terrain_ && terrain_->HasGround()) {
                        if (!terrain_->LineOfSight(origin,model.mast,m.pos,m.pos.z)) continue;
                    } else if (distance>4120.*(std::sqrt(model.mast)+std::sqrt(m.pos.z))) continue;
                    auto rules=d.own_air.gci;
                    rules.radar_range_m=model.limit;
                    rules.error_m=model.error;
                    if (m.package) {
                        const auto effect=PassInterference(d,*m.package,m.flight,*m.type,origin,h);
                        if (effect.loss>.005) {
                            const auto trace=set.id+"/"+std::to_string(m.package->id);
                            if (sink && jam_notice_[trace]<=h) {
                                sink->SensorJam(*m.package,site,set.id,origin,h,effect);
                                jam_notice_[trace]=h+120./3600.;
                            }
                            if (draw>=probability-effect.loss) continue;
                            rules.error_m*=1.+effect.loss;
                        }
                    }
                    Plot r;
                    r.source=set.id;r.subject=m.id;r.sensor=origin;r.station=j;r.observed=h;r.pos=m.pos;
                    r.friendly=!m.package;r.raid=m.package?m.package->id:0;r.sweep_s=model.period;
                    r=command::SectorBoard::Measure(rules,seed,static_cast<int>(second),r);
                    if (r.raid<0) continue;
                    r.pos.z=0.; // No elevation channel on a two-coordinate set.
                    if (orders_only_) r.MeasureCourse(radar_baselines_[set.id+"|"+m.id]);
                    if (m.package && (tactical || obj.defence.present)) {
                        alerted_[site.id]=h+30./3600.;
                        auto& list=fixes_[tactical?set.id:site.id];
                        list.push_back({h,m.package->id,m.flight,m.id,origin});
                    }
                    if (tactical) {
                        if (reporting_ && linked && !r.friendly) Collect(r,command::AirSource::Battery);
                        const bool lock=m.package && distance<=obj.defence.radius_m;
                        if (sink) sink->SectorContact(h,r,set.id,lock?(cue?"Cued track":"Local track"):"Local sweep");
                        continue;
                    }
                    if (sink) sink->SectorContact(h,r,set.id,"Radar plot");
                    if (!r.friendly) hits.emplace_back(r,&m);
                }
            }
            // One height request at a time. Prefer the least recently serviced aircraft.
            for (std::size_t k=0;k<parts.size();++k) {
                const auto& set=parts[k];
                if (set.role!="height" || set.vacant) continue;
                const auto model=WarningRadar::Type(set.model);
                if (!eq.CanSense(k) || !model.height) {height_queue_.erase(set.id);continue;}
                const auto pending=height_queue_.find(set.id);
                if (pending!=height_queue_.end()) {
                    auto r=pending->second;
                    if (h+1.e-10<r.observed+model.period/3600.) continue;
                    height_queue_.erase(pending);
                    const auto found=std::find_if(movers.begin(),movers.end(),[&](const Mover& m){return m.id==r.subject;});
                    if (found!=movers.end() && (h-r.observed)*3600.<=model.period+dt+.01) {
                        const auto& m=*found;
                        const auto origin=eq.Place(site.pos,k);
                        const auto key=em::StringKey(set.id+"|"+m.id);
                        const auto distance=(m.pos-origin).Length();
                        const auto effect=PassInterference(d,*m.package,m.flight,*m.type,origin,h);
                        if (em::Uniform01(em::DrawHash(seed,em::Stream::AirCombat,key,second,31u))<
                            model.Probability(distance,m.pos.z,m.area,effect.loss) &&
                            (!terrain_ || terrain_->LineOfSight(origin,model.mast,m.pos,m.pos.z))) {
                            r.height_source=set.id;r.height_observed_h=h;
                            const double error=chain_detail::NormalOf(seed,key,second,32)*(.002*distance+60.);
                            r.pos.z=std::max(10.,std::round((m.pos.z+error)/10.)*10.);
                            r.due=std::max(r.due,h+d.own_air.gci.age_auto_s/3600.);
                            if (sink) sink->SectorContact(h,r,set.id,"Height fix");
                            if (reporting_) Collect(r,command::AirSource::Radar);else Recommend(r);
                        }
                    }
                }
                if (hits.empty()) continue;
                auto* chosen=&hits.front();
                for (auto& hit:hits) if (last_height_[set.id+hit.first.subject]<last_height_[set.id+chosen->first.subject]) chosen=&hit;
                last_height_[set.id+chosen->first.subject]=h+1.;
                height_queue_[set.id]=chosen->first;
            }
            for (const auto& hit:hits) {
                if (reporting_) Collect(hit.first,command::AirSource::Radar);else Recommend(hit.first);
            }
        }
        RadarModes(h,d,truth,sink,silent);
    }
    std::map<std::string,double> jam_notice_;
public:
    bool Supporting(const FireUnit& eq) const {
        return std::any_of(surface_.begin(),surface_.end(),[&](const auto& s){
            return s.guided && eq.Controls(s.controller);
        });
    }
    bool GroundTrack(const FireEquipment& part,double h) const {
        if (part.role=="search" || part.role=="height") return false;
        if (Guiding(part.id)) return true;
        const auto it=fixes_.find(part.id);
        return it!=fixes_.end() && std::any_of(it->second.begin(),it->second.end(),
            [h](const RadarFix& fix){return h>=fix.h && (h-fix.h)*3600.<=12.;});
    }
    bool Emitting(const ObjectState& site,std::size_t k,double h) const {
        if (!site.equipment.CanSense(k)) return false;
        const auto& set=site.equipment.parts[k];
        if (set.role=="height") {
            const auto pending=height_queue_.find(set.id);
            return !set.disabled && pending!=height_queue_.end() &&
                (h-pending->second.observed)*3600.<=WarningRadar::Type(set.model).period;
        }
        if (!OnWatch(site,k,h)) return false;
        const auto& part=site.equipment.parts[k];
        if (part.model!="s75_radar" && part.model!="s125_radar") return true;
        return GroundTrack(part,h);
    }
    std::vector<std::size_t> Channels(const ObjectState& site,int raid,std::size_t fi,double h) const {
        std::vector<std::size_t> ready;
        const auto& eq=site.equipment;
        if (!eq.CanFire()) return ready;
        for (std::size_t i=0;i<eq.parts.size();++i) {
            const auto k=(eq.cursor+i)%eq.parts.size();
            const auto& part=eq.parts[k];
            if (part.disabled || (part.role!="gun" && part.loaded<=0)) continue;
            const auto rx=eq.Director(k);
            if (rx==FireUnit::none || !OnWatch(site,rx,h)) continue;
            const auto it=fixes_.find(eq.parts[rx].id);
            if (it==fixes_.end()) continue;
            const auto at=eq.Place(site.pos,rx);
            for (auto f=it->second.rbegin();f!=it->second.rend();++f) {
                if ((h-f->h)*3600.>24.) break;
                if (f->h<=h+1.e-10 && f->raid==raid && f->flight==fi && Dist2d(f->origin,at)<1.) {
                    ready.push_back(k);break;
                }
            }
        }
        return ready;
    }
