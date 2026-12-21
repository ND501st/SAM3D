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
        if (load.gun) line+=std::string(line.empty()?"gun ":" · gun ")+std::to_string(std::lround(s.crew->ammo.gun_s))+" s";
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
    bool Guiding(const Contact& s,const ResolveContext& c) const {
        return std::any_of(rounds_.begin(),rounds_.end(),[&](const Round& r){
            if (r.source!=s.key) return false;
            const auto* m=c.data->air_combat.Aam(r.weapon);
            return m && IsSemiActive(m->guidance);
        });
    }
    // Decisions consume the pilot's fixes and copied reports only. Team members
    // use complementary roles without inheriting the lead's private picture.
    void Tactics(Contact& s,ResolveContext& c,double h) {
        auto& crew=*s.crew;
        const auto old=crew.tacticName;
        crew.offsetActive=false;crew.tacticName.clear();crew.quiet=false;
        if (!crew.loaded || crew.reserve || !Missiles(crew) || s.pos.z<300. || h<crew.evading || Guiding(s,c)) {
            crew.tactic=ApproachChoice::Direct;crew.reconsider=-1.;return;
        }
        bool wing=false;
        if (s.Own()) {
            const auto& f=active_.at(s.index);
            if (f.task!=Task::Patrol || f.phase==Phase::Home) return;
            wing=f.wing;
        } else {
            const auto role=s.package->flights[s.index].role;
            if (!AvailableGuard(s) || (role!=FlightRole::Cap && role!=FlightRole::Sweep && role!=FlightRole::Escort)) return;
            wing=s.slot%2==0;
        }
        const auto load=c.data->air_combat.LoadOutFor(s.fit,c.data->theatre.year,s.Own(),crew.sparrow_draw);
        bool fitted=false,remaining=false;
        for (std::size_t i=0;i<load.aams.size();++i) if (ExtendedReach(*load.aams[i].first)) {
            fitted=true;
            if (crew.ammo.missiles[i]) remaining=true;
        }
        const bool spent=fitted && !remaining;
        const auto id=FlightId(s);
        std::string subject;
        bool copied=false;
        Vec3 line,velocity;
        const auto it=crew.tracks.find(crew.target);
        if (it!=crew.tracks.end() && (h-it->second.seen)*3600.<=18.) {
            subject=it->first;velocity=it->second.velocity;
            line=it->second.point-s.pos+velocity*((h-it->second.seen)*3600.);
        } else {
            const auto call=guard_cues_.find(id);
            if (call==guard_cues_.end() || !call->second.Valid(h) || call->second.Age(h)>45.) return;
            if (orders_only_ && !call->second.local) return;
            copied=!call->second.local;
            const auto& cue=call->second;
            subject=cue.subject;
            const auto& last=crew.lastReport;
            if (last.subject!=subject || last.observed!=cue.observed) {
                const double seconds=(cue.observed-last.observed)*3600.;
                crew.reportedVelocity={};
                if (subject==last.subject && seconds>=4. && seconds<=60.) {
                    const auto v=(cue.point-last.point)/seconds;
                    if (v.Length()<500.) crew.reportedVelocity=v;
                }
                crew.lastReport=cue;
            }
            velocity=crew.reportedVelocity;
            line=cue.point+velocity*std::min(20.,cue.Age(h))-s.pos;
        }
        const double range=line.Length();
        if (range<5500. || range>35000.) {
            crew.reconsider=-1.;crew.tactic=ApproachChoice::Direct;return;
        }
        if (h>=crew.reconsider || crew.tacticTarget!=subject || crew.spentReach!=spent ||
            (crew.warned && crew.tactic==ApproachChoice::Offset)) {
            // A lone report gives no heading. Sometimes the pilot guesses wrong.
            const double closing=velocity.HorizontalLength()>40.?-Dot(velocity.Normalized(),line.Normalized()):
                Roll(s.key+subject,37);
            // Team preference is shared, each pilot still needs their own cue.
            const auto team=s.Own()?active_.at(s.index).lead:id;
            const double split=chain_detail::UniformOf(seed_,em::StringKey(team+"|"+subject),0,36);
            const bool coordinated=split<.25+.45*s.pilot.skill;
            const double draw=coordinated && !spent?(wing || copied?.12:.98):Roll(s.key+subject,35);
            crew.tactic=ChooseApproach(spent,crew.warned,wing,closing,s.pilot.skill,draw);
            crew.tacticTarget=subject;crew.spentReach=spent;crew.reconsider=h+24./3600.;
            crew.side=coordinated && wing?-1:1;
        }
        if (crew.tactic==ApproachChoice::Direct) return;
        if (crew.tactic==ApproachChoice::Offset && velocity.HorizontalLength()>40. &&
            -Dot(velocity.Normalized(),line.Normalized())>=.45) {
            crew.tactic=ApproachChoice::Direct;return;
        }
        // Do not keep suppressing the only search sensor after the local
        // solution starts to fade. Guidance and defensive warnings still win.
        const bool rescan=tactical_handoff_ && (crew.intent.state==PilotState::Searching ||
            (crew.intent.committed && (it==crew.tracks.end() || (h-it->second.seen)*3600.>4.01)));
        crew.quiet=!rescan && crew.tactic==ApproachChoice::Offset && !crew.warned && range>11000. &&
            (!discipline_ || crew.emissions.subject.empty() || h>=crew.emissions.retry);
        crew.offsetActive=true;
        crew.tacticVector=ApproachVector(crew.tactic,line,crew.side);
        crew.tacticName=std::string(crew.tactic==ApproachChoice::Support?"Stand off · short-range only":
            crew.quiet?"Offset · radar silent":"Offset · closing")+" · "+subject;
        if (old!=crew.tacticName && c.review) c.review->AirDecision(h,s.key,s.pos,"Fighter manoeuvre",crew.tacticName);
    }
    // Flight members can request help on their own net. A call gives the
    // receiver a search point only, never a local detection or firing clearance.
    void PairCover(Contact& helper,const std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        auto& crew=*helper.crew;
        if (!AvailableGuard(helper) || Guiding(helper,c)) {crew.coverUntil=-1.;return;}
        const auto old=sky.find(crew.coverPeer);
        if (old==sky.end() || old->second.dead) crew.coverUntil=-1.;
        if (h<crew.nextCoverCall || h<crew.evading) return;
        const auto& flight=helper.package->flights[helper.index];
        for (int slot=1;slot<=flight.count;++slot) {
            if (slot==helper.slot) continue;
            const auto it=sky.find(FlightId(helper)+"/member/"+std::to_string(slot));
            if (it==sky.end() || it->second.dead) continue;
            const auto& peer=it->second;
            const auto& other=*peer.crew;
            if (other.coverPeer==helper.key && other.coverUntil>h) continue;
            const auto fix=other.tracks.find(other.target);
            const bool fresh=fix!=other.tracks.end() && fix->second.seen>=0. && (h-fix->second.seen)*3600.<=15.;
            const bool urgent=other.warned || h<other.evading || breaks_.count(peer.key);
            if (!urgent && !(other.intent.committed && other.intent.owner==PilotTask::Investigate && Dist2d(helper.pos,peer.pos)>6500.) && !(fresh && (other.winchester || other.reserve ||
                Dist2d(peer.pos,fix->second.point)<12000.))) continue;
            if (Dist2d(helper.pos,peer.pos)>45000.) continue;
            crew.nextCoverCall=h+10./3600.;
            const bool heard=command::VoiceReadable(peer.pos,helper.pos,Roll(peer.key+helper.key,49));
            const auto message=fresh?"Close contact · "+other.target:urgent?"Defensive · cover my position":"Regroup · maintain mutual support";
            command::AirGroundMessage call{h,peer.key,helper.key,"Flight net · request cover",message,peer.pos,helper.pos};
            call.received=heard;Transmit(c.review,call);
            if (!heard) return;
            if ((crew.coverPeer!=peer.key || h>=crew.coverUntil) && c.review)
                c.review->AirDecision(h,helper.key,helper.pos,"Cover wingman",peer.key+" · "+message);
            crew.coverPeer=peer.key;crew.coverUntil=h+38./3600.;
            crew.coverPoint=fresh?ScreenPoint(peer.pos,fix->second.point,fix->second.velocity,(h-fix->second.seen)*3600.,false):peer.pos;
            crew.quiet=false;
            return;
        }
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
                if (!AvailableGuard(s) || s.crew->guarding || s.crew->evading>h ||
                    s.crew->handoff.Busy(h*3600.)) continue;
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
            const bool dry=!Missiles(crew) && (crew.hadMissiles || crew.ammo.gun_s<=0.);
            if (dry && !crew.winchester) {
                // Do not break support for the last radar-guided round.
                const bool guiding=Guiding(s,c);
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
            if (c.data->fighter_coordination) PairCover(s,sky,c,h);
            const bool sweep=c.data->fighter_coordination && fl.role==FlightRole::Sweep;
            if (fl.role!=FlightRole::Escort && !sweep && !relieving) {crew.guarding=false;continue;}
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
            const auto load=c.data->air_combat.LoadOutFor(s.fit,c.data->theatre.year,false,crew.sparrow_draw);
            bool longRange=false;
            for (std::size_t i=0;i<load.aams.size();++i)
                if (ExtendedReach(*load.aams[i].first) && crew.ammo.missiles[i]>0) longRange=true;
            int threats=0;
            std::string subject;
            Vec3 plot,velocity;
            double age=0.,score=1.e9;
            const auto consider=[&](const std::string& key,Vec3 point,Vec3 speed,double seconds) {
                if (key==crew.downContact && h-seconds/3600.<=crew.dropBefore+1.e-10) return;
                const double distance=Dist2d(point,centre);
                if (distance>55000. || Dist2d(s.pos,point)>75000.) return;
                const double rank=distance+.25*Dist2d(point,s.pos)+seconds*175.-(key==crew.target?2000.:0.);
                if (rank<score) {score=rank;subject=key;plot=point;velocity=speed;age=seconds;}
            };
            for (const auto& pair:crew.tracks) {
                const auto& fix=pair.second;
                if (fix.identity.label==AirLabel::Friendly) continue;
                if (fix.seen<0. || h<fix.seen || (h-fix.seen)*3600.>30.) continue;
                if (Dist2d(fix.point,centre)<55000.) ++threats;
                consider(pair.first,fix.point,fix.velocity,(h-fix.seen)*3600.);
            }
            const auto report=guard_cues_.find(id);
            if (report!=guard_cues_.end() && report->second.Valid(h)) {
                const auto& cue=report->second;
                if (!orders_only_ || cue.local || cue.motion>0.)
                    consider(cue.subject,cue.point,cue.course,cue.Age(h));
            }
            // The addressed wingman's copy is an area cue, not an ID.
            // It can maintain protection before the next controller scan.
            const auto& peerCue=crew.inbox;
            if (!orders_only_ && peerCue.Valid(h) && peerCue.Age(h)<=45.)
                consider(peerCue.subject,peerCue.point,{},peerCue.Age(h));
            if (friendFlight && !fl.aborted && h>=crew.requestAfter &&
                (dry || crew.reserve || (!longRange && threats>fl.count-fl.lost))) {
                FlightCue call{ward,{},centre,h,-1,false,false,true,false};
                call.relief=true;
                if (voice_.Report(static_cast<int>(std::floor(h*3600./step+1.e-6)),id,call)) {
                    crew.requestAfter=(dry || crew.reserve)?1.e9:h+120./3600.;
                    tell(s,"Request escort relief",ward+(dry?" · missiles depleted":crew.reserve?" · fuel reserve":" · outnumbered, short range only"));
                }
            }
            const bool close=crew.tacticName.empty() && crew.steer.LengthSquared()>0. && crew.steer.Length()<9000.;
            // A sweep can back up a threatened package, without becoming its permanent escort.
            if (sweep && !relieving && !subject.empty() && Dist2d(plot,centre)>35000.) subject.clear();
            // Allow two slices for a flight call to arrive after a cue fades.
            // Hold the old cover point without advancing the contact's date.
            if (c.data->pilot_mode==2 && crew.guarding && !relieving && subject.empty() &&
                crew.screenWard==ward && !crew.screenContact.empty() && crew.screenContact!=crew.downContact &&
                h<=crew.screenUntil && AvailableGuard(s)) continue;
            const bool screen=AvailableGuard(s) && (!subject.empty() || relieving);
            if (screen) {
                crew.guardGoal=close?s.pos+crew.steer:subject.empty()?centre:ScreenPoint(centre,plot,velocity,age,!longRange);
                if (!close && s.slot!=fl.ActingLead()) crew.guardGoal.y+=350.;
                const auto why=ward+" · "+(close?"local intercept "+crew.target:subject.empty()?"relief rendezvous":subject);
                if (!crew.guarding || crew.guardReason!=why)
                    tell(s,"Screen package",why+(longRange?" · forward cover":" · close cover"));
                crew.screenWard=ward;crew.guardReason=why;
                crew.screenContact=subject;crew.screenUntil=h+4.01/3600.;
            } else if (crew.guarding && !dry) {
                tell(s,"End screen","No current threat or unavailable");
            }
            crew.guarding=screen;
        }
    }
