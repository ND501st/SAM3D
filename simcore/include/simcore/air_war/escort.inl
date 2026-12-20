// Included by CampaignFlights. Screening changes navigation, never identification
// or firing permission. Distances and time windows are campaign parameters.
private:
    static bool ProtectedRole(FlightRole role) {
        return role==FlightRole::Recce || role==FlightRole::Strike || role==FlightRole::Jammer ||
               role==FlightRole::Dead || role==FlightRole::Sead || role==FlightRole::Hunter;
    }
    static std::string FlightId(const Contact& s) {
        return s.key.substr(0,s.key.find("/member/"));
    }
    static void Stores(const Contact& s,const LoadOut& load,double h,ReviewObserver* sink) {
        if (!sink) return;
        std::string line;
        for (std::size_t i=0;i<load.aams.size();++i) {
            if (!line.empty()) line+=" · ";
            line+=load.aams[i].first->id+" × "+std::to_string(s.crew->ammo.missiles[i]);
        }
        if (load.gun) line+=" · gun "+std::to_string(std::lround(s.crew->ammo.gun_s))+" s";
        sink->AirDecision(h,s.key,s.pos,"Air weapons remaining",line);
    }
    static bool Missiles(const Crew& crew) {
        return std::any_of(crew.ammo.missiles.begin(),crew.ammo.missiles.end(),[](int n){return n>0;});
    }
    static bool AvailableGuard(const Contact& s) {
        if (s.Own() || s.dead || s.crew->reserve || s.crew->winchester || !Missiles(*s.crew)) return false;
        const auto& f=s.package->flights[s.index];
        return !f.aborted && !f.withdrawn.count(s.slot) &&
            (f.members.empty() || !f.members[static_cast<std::size_t>(s.slot-1)]);
    }
    void EscortOrders(std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        const auto tell=[&](const Contact& s,const std::string& what,const std::string& why) {
            if (c.review) c.review->AirDecision(h,s.key,s.pos,what,why);
        };
        // Allocate one receiving patrol per request. A copied relief call
        // carries the friend's last reported position, never an enemy track.
        if (CommandScan()) {
            for (auto it=relief_orders_.begin();it!=relief_orders_.end();) {
                if (!it->second.Valid(h)) it=relief_orders_.erase(it); else ++it;
            }
            std::map<std::string,const Contact*> choices;
            for (const auto& entry:sky) {
                const auto& s=entry.second;
                if (!AvailableGuard(s) || s.crew->guarding || s.crew->evading>h) continue;
                const auto role=s.package->flights[s.index].role;
                if (role!=FlightRole::Cap && role!=FlightRole::Sweep) continue;
                const auto id=FlightId(s);
                const auto call=voice_.relief.find(id);
                if (call==voice_.relief.end() || !call->second.Valid(h) || relief_orders_.count(id)) continue;
                const auto& cue=call->second;
                const auto distance=Dist2d(s.pos,cue.point);
                if (distance>45000. || relief_until_[cue.subject]>h) continue;
                auto& pick=choices[cue.subject];
                if (!pick || distance<Dist2d(pick->pos,cue.point)) pick=&s;
            }
            for (const auto& pair:choices) {
                const auto& s=*pair.second;
                const auto id=FlightId(s);
                const auto& cue=voice_.relief.at(id);
                relief_orders_[id]=cue;
                relief_until_[cue.subject]=cue.observed+90./3600.;
                tell(s,"Accept escort relief",cue.source+" · "+cue.subject);
            }
        }
        for (auto& entry:sky) {
            auto& s=entry.second;
            if (s.dead || !s.crew->loaded) continue;
            auto& crew=*s.crew;
            const bool patrol=s.Own()?active_.at(s.index).task==Task::Patrol:
                s.package->flights[s.index].role==FlightRole::Escort ||
                s.package->flights[s.index].role==FlightRole::Cap ||
                s.package->flights[s.index].role==FlightRole::Sweep;
            if (!patrol) continue;
            const bool dry=crew.hadMissiles && !Missiles(crew);
            if (dry && !crew.winchester) {
                // Do not break support for the last radar-guided round.
                const bool guiding=std::any_of(rounds_.begin(),rounds_.end(),[&](const Round& r){
                    if (r.source!=s.key) return false;
                    const auto* m=c.data->air_combat.Aam(r.weapon);
                    return m && IsSemiActive(m->guidance);
                });
                if (!guiding) {
                    crew.winchester=true;
                    crew.guarding=false;
                    if (s.Own()) {
                        auto& f=active_.at(s.index);
                        f.phase=Phase::Home;f.since=h;f.raid=-1;f.pursuit={};f.searching=false;f.via=false;
                    } else s.package->flights[s.index].withdrawn.insert(s.slot);
                    tell(s,"Return to base","No air-to-air missiles · disengage and rearm");
                }
            }
            if (s.Own()) continue;
            const auto& fl=s.package->flights[s.index];
            const auto id=FlightId(s);
            const auto relief=relief_orders_.find(id);
            const bool relieving=relief!=relief_orders_.end() && relief->second.Valid(h);
            if (fl.role!=FlightRole::Escort && !relieving) {crew.guarding=false;continue;}
            const Contact* friendFlight=nullptr;
            if (!relieving) for (const auto& peer:sky) {
                const auto& other=peer.second;
                if (other.package!=s.package || other.dead || other.crew->reserve) continue;
                const auto& ward=other.package->flights[other.index];
                if (!ProtectedRole(ward.role) || ward.aborted || ward.ActingLead()!=other.slot) continue;
                if (!friendFlight || Dist2d(s.pos,other.pos)<Dist2d(s.pos,friendFlight->pos)) friendFlight=&other;
            }
            if (!friendFlight && !relieving) {crew.guarding=false;crew.guardReason.clear();continue;}
            const auto ward=relieving?relief->second.subject:FlightId(*friendFlight);
            const auto centre=relieving?relief->second.point:friendFlight->pos;
            const auto load=c.data->air_combat.LoadOutFor(s.type,c.data->theatre.year,false);
            bool longRange=false;
            for (std::size_t i=0;i<load.aams.size();++i)
                if (IsSemiActive(load.aams[i].first->guidance) && crew.ammo.missiles[i]>0) longRange=true;
            int threats=0;
            std::string subject;
            Vec3 plot,velocity;
            double age=0.,score=1.e9;
            const auto consider=[&](const std::string& key,Vec3 point,Vec3 speed,double seconds) {
                const double distance=Dist2d(point,centre);
                if (distance>55000. || Dist2d(s.pos,point)>75000.) return;
                const double rank=distance+.25*Dist2d(point,s.pos)+seconds*175.-(key==crew.target?2000.:0.);
                if (rank<score) {score=rank;subject=key;plot=point;velocity=speed;age=seconds;}
            };
            for (const auto& pair:crew.tracks) {
                const auto& fix=pair.second;
                if (fix.seen<0. || h<fix.seen || (h-fix.seen)*3600.>30.) continue;
                if (Dist2d(fix.point,centre)<55000.) ++threats;
                consider(pair.first,fix.point,fix.velocity,(h-fix.seen)*3600.);
            }
            const auto report=guard_cues_.find(id);
            if (report!=guard_cues_.end() && report->second.Valid(h)) {
                const auto& cue=report->second;
                consider(cue.subject,cue.point,{},cue.Age(h));
            }
            if (friendFlight && !fl.aborted && h>=crew.requestAfter &&
                (dry || crew.reserve || (!longRange && threats>fl.count-fl.lost))) {
                FlightCue call{ward,{},centre,h,-1,false,false,true,false};
                call.relief=true;
                if (voice_.Report(static_cast<int>(std::floor(h*3600./step+1.e-6)),id,call)) {
                    crew.requestAfter=(dry || crew.reserve)?1.e9:h+120./3600.;
                    tell(s,"Request escort relief",ward+(dry?" · missiles depleted":crew.reserve?" · fuel reserve":" · outnumbered, short range only"));
                }
            }
            const bool close=crew.steer.LengthSquared()>0. && crew.steer.Length()<9000.;
            const bool screen=AvailableGuard(s) && (!subject.empty() || relieving);
            if (screen) {
                crew.guardGoal=close?s.pos+crew.steer:subject.empty()?centre:ScreenPoint(centre,plot,velocity,age,!longRange);
                if (!close && s.slot!=fl.ActingLead()) crew.guardGoal.y+=350.;
                const auto why=ward+" · "+(close?"local intercept "+crew.target:subject.empty()?"relief rendezvous":subject);
                if (!crew.guarding || crew.guardReason!=why)
                    tell(s,"Screen package",why+(longRange?" · forward cover":" · close cover"));
                crew.guardReason=why;
            } else if (crew.guarding && !dry) {
                tell(s,"End screen","No current threat or unavailable");
            }
            crew.guarding=screen;
        }
    }
