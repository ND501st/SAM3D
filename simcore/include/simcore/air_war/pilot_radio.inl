// Included inside CampaignFlights. Radio reports are estimates. Receiving
// one never sets a pilot's radar, visual ID, or weapon clearance.
private:
    bool ControlBusy(const std::string& key,double h) const {
        const auto it=crews_.find(key);
        return it!=crews_.end() && it->second.handoff.Busy(h*3600.);
    }
    bool PilotFlying(const std::string& key) const {
        const auto it=crews_.find(key);
        return tactical_handoff_ && it!=crews_.end() && it->second.intent.HoldsControl();
    }
    bool SameElement(const Contact& s,const Contact& t) const {
        if (s.Own()!=t.Own() || s.key==t.key) return false;
        if (!s.Own()) return s.package==t.package && s.index==t.index;
        // A fallen pilot can already have been removed from active_.
        return !s.unit.empty() && s.unit==t.unit && s.crew->started==t.crew->started &&
            !s.crew->element.empty() && s.crew->element==t.crew->element;
    }
    struct PilotNet {
        std::string post;
        Vec3 station;
        std::vector<Contact*> peers;
    };
    PilotNet NetFor(const Contact& s,std::map<std::string,Contact>& sky) const {
        PilotNet net;
        for (const auto& node:voice_.nodes) {
            const auto& rx=node.second;
            if (rx.enemy==s.Own() || rx.reach<=0. || (rx.point-s.pos).Length()>rx.reach) continue;
            const bool assigned=s.crew->handoff.post==node.first;
            if (!assigned && !net.post.empty() && (rx.point-s.pos).Length()>=(net.station-s.pos).Length()) continue;
            net.post=node.first;net.station=rx.point;
            if (assigned) break;
        }
        for (auto& item:sky) {
            auto& t=item.second;
            if (!t.dead && t.pos.z>=50. && SameElement(s,t)) net.peers.push_back(&t);
        }
        return net;
    }
    bool PilotVoice(const Contact& s,ResolveContext& c,double h,const std::string& receiver,
                    Vec3 point,const std::string& title,const std::string& text,bool reply=false) const {
        if (receiver.empty()) return false;
        command::AirGroundMessage m{h,s.key,receiver,title,text,s.pos,point};
        if (reply) {std::swap(m.from,m.to);std::swap(m.origin,m.destination);}
        m.received=command::VoiceReadable(s.pos,point,Roll(s.key+receiver+title,75)) &&
            (!terrain_ || terrain_->LineOfSight(s.pos,s.pos.z,point,point.z));
        if (s.Own()) Transmit(c.review,m);
        else if (c.review) c.review->AirGroundCall(m);
        return m.received;
    }
    static std::string RelativeCall(const Contact& s,const Vec3& point) {
        const auto delta=point-s.pos;
        return ClockCall(s.nose.x,s.nose.y,delta.x,delta.y,delta.z);
    }
    static std::string VoiceGrid(Vec3 p) {
        return "grid "+std::to_string(std::lround(p.x/1000.))+" E "+
            std::to_string(std::lround(p.y/1000.))+" N · "+std::to_string(std::lround(p.z/500.)*500)+" m";
    }
    std::map<std::string,double> declared_;
    void PostContact(const Contact& s,ResolveContext& c,double h,const PilotNet& net,
                     const FlightCue& cue,bool identified) {
        if (c.review) c.review->AirWarning(h,net.post,cue.subject,cue.point,cue.observed,s.key,!s.Own(),command::CourseText(cue.course,cue.motion));
        voice_.Accept(tick_,net.post,cue,FlightId(s));
        if (!identified && !reporting_) return;
        if (s.Own() && network_ && cue.raid>=0) {
            const int index=c.data->theatre.IndexOf(net.post);
            if (index>=0) {
                Plot p;
                p.raid=cue.raid;p.receiver=static_cast<std::size_t>(index);
                p.controller=net.post;p.post=net.station;p.sensor=s.pos;
                p.source=s.key;p.subject=cue.subject;p.observed=cue.observed;
                p.pos=cue.point;p.height_source="Pilot estimate";p.sigma=1500.;p.manual=true;p.due=h+15./3600.;
                if (reporting_) {
                    command::AirPlot report;
                    p.confidence=cue.motion;p.estimated_velocity=cue.course;
                    report.course_reported=orders_only_;
                    report.fix=p;report.kind=command::AirSource::Pilot;report.advisory=!identified;
                    report.description=identified?"Bandit":"Bogey";
                    if (lines_.Enabled()) {
                        report.hand_copy=true;report.integrated=true;report.submitted_h=h;
                        report.leg={command::Bearer::Voice,0};
                    }
                    desks_.Send(std::move(report));
                } else board_.Send(p);
            }
        }
        // Do not re-certify a remembered label through a radio echo.
        if (!identified || (c.data->dynamic_identity && !cue.confirmed)) return;
        const auto key=net.post+"/"+cue.subject;
        if (declared_.count(key) && declared_.at(key)>h) return;
        declared_[key]=h+60./3600.;
        const auto* rules=c.data->air_combat.Doctrine(s.Own()?"ours":c.data->faction.id);
        const bool controlled=rules && rules->roe=="controller";
        const auto announce=[&](const Contact& receiver) {
            const bool received=PilotVoice(receiver,c,h,net.post,net.station,controlled?"GCI · Hostile":"GCI · Bandit",
                VoiceGrid(cue.point)+(controlled?" · hostile on report from "+s.key:
                    c.data->dynamic_identity?" · check local clearance":" · maintain visual ID"),true);
            if (received && controlled && c.data->dynamic_identity)
                receiver.crew->tracks[cue.subject].declaration.Copy(cue);
        };
        announce(s);
        // A controller call on the element frequency must actually reach
        // each receiver. No implicit clearance for other flights in a raid.
        if (controlled && c.data->dynamic_identity) for (const auto* peer:net.peers) {
            if ((net.station-peer->pos).Length()<=voice_.nodes.at(net.post).reach) announce(*peer);
        }
    }
    // A pilot can ask for a check without requesting another vector.
    // The pilot's own call, even when relayed, cannot be its corroboration.
    void CheckIdentity(Contact& s,ResolveContext& c,double h,const PilotNet& net,const FlightCue& request) {
        const auto rx=voice_.nodes.find(net.post);
        if (rx==voice_.nodes.end()) return;
        const bool airborne=rx->second.airborne;
        FlightCue answer;
        std::string heading;
        const auto consider=[&](const Plot& radar,const std::string& channel) {
            if (radar.observed<=answer.observed || VectorPolicy::Quality(radar,h)<.14) return;
            FlightCue result{radar.subject,channel,radar.pos,radar.observed,radar.raid};
            result.course=radar.estimated_velocity;result.motion=radar.confidence;
            result.controllerTrack=true;result.unknownHeight=radar.pos.z<=0.;
            const auto estimate=request.point+(request.motion>=.2?request.course*request.Age(h):Vec3{});
            if (!result.Correlates(request.subject,h,estimate)) return;
            answer=result;heading=radar.Heading();
        };
        if (s.Own()) {
            const auto local=identificationPlots_.find({net.post,request.subject});
            if (local!=identificationPlots_.end() && lines_.Up(net.post,h) && DeskDistinct(net.post,local->second))
                consider(local->second,"Sector radar");
            // A crew may be working the alternate voice post while the
            // sector's main desk is receiving the radar plots (or vice versa).
            // Only consult that paired desk over an intact control circuit.
            const auto suffix=net.post.find("_alt");
            const auto paired=suffix==std::string::npos?net.post+"_alt":net.post.substr(0,suffix);
            const auto other=identificationPlots_.find({paired,request.subject});
            if (other!=identificationPlots_.end() && DeskDistinct(paired,other->second) && lines_.Enabled() && lines_.Up(paired,h) &&
                lines_.Up(net.post,h) && voice_.nodes.count(paired) &&
                lines_.Route(net.station,voice_.nodes.at(paired).point,h,true).by!=command::Bearer::Out)
                consider(other->second,"Sector relay");
            // National copies have already incurred the uplink delay. The
            // answering post needs a live circuit back to that same HQ.
            const auto hq=lines_.Enabled()?lines_.Headquarters(h):std::string("nad_central_cp");
            const auto known=identificationPlots_.find({hq,request.subject});
            const auto i=static_cast<std::size_t>(c.data->theatre.IndexOf(hq));
            if (known!=identificationPlots_.end() && DeskDistinct(hq,known->second) && c.truth && i<c.truth->size() &&
                Working((*c.truth)[i]) && lines_.Up(net.post,h) &&
                lines_.Route(net.station,(*c.truth)[i].pos,h,true).by!=command::Bearer::Out)
                consider(known->second,"Air HQ");
        } else if (const auto* radar=voice_.StationFix(net.post,request.subject)) {
            consider(*radar,airborne?"AWACS":"Ground control");
        }
        const std::string title=airborne?"AWACS · ID check":"GCI · ID check";
        auto detail=std::string("No independent match · identification pending");
        if (answer.controllerTrack) {
            auto grid=VoiceGrid(answer.point);
            if (answer.unknownHeight) grid=grid.substr(0,grid.find(" N · ")+2)+" · height unknown";
            detail="Independent track · "+answer.source+" · "+grid+" · "+heading+" · "+
                std::to_string(std::lround(answer.Age(h)))+" s old · verify locally";
        }
        if (PilotVoice(s,c,h,net.post,net.station,title,detail,true) && answer.controllerTrack)
            s.crew->tracks.at(request.subject).assistance=answer;
    }
    void PilotCalls(Contact& s,std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        auto& crew=*s.crew;
        const auto& mind=crew.intent;
        const double t=h*3600.;
        // The original grid and observation time survive the radio delay.
        // A new association or loss of the answering station cancels the call.
        if (crew.checkDue>=0. && t>=crew.checkDue) {
            const auto& request=crew.pendingCheck;
            const auto fix=crew.tracks.find(request.subject);
            const auto post=voice_.nodes.find(crew.checkPost);
            if (post!=voice_.nodes.end() && post->second.enemy!=s.Own() &&
                (post->second.point-s.pos).Length()<=post->second.reach &&
                fix!=crew.tracks.end() && fix->second.separated<request.observed &&
                !fix->second.binding.Hold() && request.Age(h)<=18.01 &&
                (h-fix->second.seen)*3600.<=10.01)
                CheckIdentity(s,c,h,PilotNet{crew.checkPost,post->second.point,{}},request);
            crew.checkDue=-1.;crew.pendingCheck={};
        }
        const bool busy=mind.HoldsControl();
        const bool search=mind.state==PilotState::Searching;
        const bool wasSearching=crew.handoff.searching;
        const bool status=crew.handoff.Due(t,busy,search);
        const bool firing=!crew.launch.empty();
        // Weapons, warnings, losses and a real handoff take priority over silence.
        if (crew.emissions.listen_only && !firing && !status) return;
        const auto& subject=firing?crew.launchTarget:mind.attention.current.subject;
        const auto it=crew.tracks.find(subject);
        const bool current=!subject.empty() && it!=crew.tracks.end() && !it->second.binding.Hold() && it->second.seen>=0. && (h-it->second.seen)*3600.<=4.01;
        const bool known=current && (h-it->second.id)*3600.<=20.;
        const auto key=subject+(known?"/id":"/unknown");
        const bool ask=current && crew.checkDue<0. && !known && !firing && c.data->dynamic_identity &&
            it->second.behaviour.Established() && t>=it->second.queryAfter &&
            (it->second.behaviour.threat || t-it->second.behaviour.first>=8.);
        const bool report=current && (firing || (t>=crew.nextReport && (ask || key!=crew.announced || t>=crew.nextUpdate)));
        if (!status && !report) return;
        const auto net=NetFor(s,sky);
        const bool nato=!s.Own() && c.data->faction.id=="nato";
        if (status) {
            const bool held=crew.handoff.Busy(t);
            const bool judy=nato && current && subject==mind.subject && mind.owner==PilotTask::Investigate;
            const bool regained=wasSearching && current && subject==mind.subject && mind.Controls();
            const std::string title=!busy?"Pilot · Disengaged":search?"Pilot · Contact lost":
                regained?"Pilot · Reacquired":held?"Pilot · Status":
                judy?"Pilot · Judy":"Pilot · Committed";
            auto line=std::string(PilotLabel(mind.state))+" · "+TaskLabel(mind.owner);
            if (tactical_handoff_) {
                if (search) line+=" · searching, retain control";
                else if (!busy) line+=mind.state==PilotState::Recover?" · returning":" · request control";
                else if (mind.state==PilotState::Evasive || mind.state==PilotState::Defensive) line+=" · defensive";
                else if (current && mind.owner==PilotTask::Investigate)
                    line+=nato?" · own intercept":" · target acquired, engaging";
            }
            const bool heard=PilotVoice(s,c,h,net.post,net.station,title,line);
            crew.handoff.Sent(t,net.post,heard);
            if (heard && (!held || !busy || (search && !wasSearching)))
                PilotVoice(s,c,h,net.post,net.station,"GCI · Roger",busy?"Holding vectors · warnings only":
                    mind.state==PilotState::Recover?"Recovery copied":"Resuming control",true);
        }
        if (!report) return;
        const auto& fix=it->second;
        const Vec3 point{1000.*std::round(fix.point.x/1000.),1000.*std::round(fix.point.y/1000.),
                         500.*std::round(fix.point.z/500.)};
        FlightCue cue{subject,s.key,point,fix.seen,fix.raid};
        cue.confirmed=known && fix.identity.visualUntil>=t;
        if (orders_only_ && fix.velocity.HorizontalLength()>=25.) {
            const double certainty=std::string(fix.source)=="Radar"?.60:known?.45:.28;
            cue.course=command::ReportedCourse(fix.velocity,certainty);
            if (cue.course.HorizontalLength()>0.) cue.motion=certainty;
        }
        const std::string kind=nato?(known?"Bandit":"Bogey"):(known?"Enemy aircraft":"Unknown aircraft");
        const std::string title=firing?"Pilot · "+crew.launch:key==crew.announced?"Pilot · Contact update":"Pilot · "+kind;
        auto line=firing?crew.roundDetail:kind+" · "+RelativeCall(s,fix.point)+" · "+VoiceGrid(point)+" · "+fix.source+" · age "+
            std::to_string(std::lround(cue.Age(h)))+" s · "+PilotLabel(mind.state);
        if (orders_only_) line+=(firing?" · "+VoiceGrid(point):std::string{})+" · "+command::CourseText(cue.course,cue.motion);
        if (firing && net.post.empty() && net.peers.empty() && c.review)
            c.review->AirDecision(h,s.key,s.pos,title,line+" · no receiver");
        crew.launch.clear();
        crew.announced=key;crew.nextReport=t+8.;crew.nextUpdate=t+25.;
        const bool query=ask && !net.post.empty() && fix.identity.label!=AirLabel::Friendly;
        if (ask) crew.tracks.at(subject).queryAfter=t+30.;
        if (query) {
            line+=" · request identification";
        }
        if (PilotVoice(s,c,h,net.post,net.station,title,line)) {
            if (query) {
                crew.pendingCheck=cue;crew.checkPost=net.post;
                crew.checkDue=t+(voice_.nodes.at(net.post).airborne?4.:6.);
            }
            PostContact(s,c,h,net,cue,known);
        }
        for (auto* peer:net.peers) {
            if (!PilotVoice(s,c,h,peer->key,peer->pos,title,line)) continue;
            if (cue.confirmed && c.data->dynamic_identity)
                peer->crew->tracks[subject].wingReport=cue;
            if (tactical_handoff_) peer->crew->inbox.ReceivePeer(cue,peer->pos,h,peer->crew->target);
            else peer->crew->inbox.Consider(cue,peer->pos,h,peer->crew->target);
            if (c.review) c.review->AirWarning(h,peer->key,subject,point,fix.seen,s.key,!s.Own(),command::CourseText(cue.course,cue.motion));
        }
    }
    void WitnessLosses(std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        for (const auto& lost:sky) {
            const auto& t=lost.second;
            if (!t.dead) continue;
            for (auto& item:sky) {
                auto& s=item.second;
                if (s.dead || s.uncrewed || s.pos.z<50.) continue;
                const bool friendly=SameElement(s,t);
                const auto fix=s.crew->tracks.find(t.key);
                if (!friendly && (fix==s.crew->tracks.end() || (h-fix->second.seen)*3600.>5.)) continue;
                const double chance=AirGlimpse((t.pos-s.pos).Length(),9500.*visibility_*AirContrast(s.pos,t.pos),true);
                if (Roll(s.key+t.key,76)>=chance*(.4+.6*s.pilot.skill) ||
                    (terrain_ && !terrain_->LineOfSight(s.pos,s.pos.z,t.pos,t.pos.z))) continue;
                const auto net=NetFor(s,sky);
                const bool id=!friendly && (h-fix->second.id)*3600.<=20.;
                const std::string title=friendly?"Pilot · Friendly down":!id?"Pilot · Aircraft down":
                    !s.Own() && c.data->faction.id=="nato"?"Pilot · Splash":"Pilot · Enemy down";
                const auto line=std::string("Observed · ")+(friendly?t.key+" · ":"")+RelativeCall(s,t.pos)+" · "+VoiceGrid(t.pos);
                const auto dropped=[&](Contact& who) {
                    if (friendly) return;
                    who.crew->downContact=t.key;who.crew->dropBefore=h;
                    if (c.review) c.review->ReportedDown(h,who.key,t.key);
                };
                dropped(s);
                if (PilotVoice(s,c,h,net.post,net.station,title,line) && id) {
                    if (c.review) c.review->ReportedDown(h,net.post,t.key);
                    voice_.StandDown(net.post,t.key,h);
                    board_.StandDown(net.post,t.key,h);
                    if (reporting_ && s.Own()) desks_.ReportLoss(net.post,t.key,h);
                }
                for (auto* peer:net.peers)
                    if (PilotVoice(s,c,h,peer->key,peer->pos,title,line)) dropped(*peer);
            }
        }
    }
