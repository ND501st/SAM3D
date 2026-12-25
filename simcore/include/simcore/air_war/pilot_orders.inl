// Included inside CampaignFlights after escort.inl. These routines consume
// the pilot's own fixes and accepted calls, never a target's world position.
private:
    void ObservePilot(Contact& s,double h) {
        auto& crew=*s.crew;
        auto& mind=crew.intent;
        if (mind.since<0.) {
            const auto trait=chain_detail::UniformOf(seed_,em::StringKey(s.key),0,83);
            mind.variation=.06*(trait-.5)+.05*(.5-s.pilot.skill);
        }
        std::vector<PilotBid> options;
        for (const auto& item:crew.tracks) {
            const auto& fix=item.second;
            if (fix.identity.label==AirLabel::Friendly || fix.watch.until>h*3600.) continue;
            const double age=(h-fix.seen)*3600.;
            if (item.first==crew.downContact && fix.seen<=crew.dropBefore) continue;
            if (fix.seen<0. || age<0. || age>=18.-1.e-6) continue;
            const auto delta=fix.point+fix.velocity*age-s.pos;
            const auto metres=delta.Length();
            const auto strength=.28+.53*std::clamp(1.-metres/35000.,0.,1.)
                +((h-fix.id)*3600.<=20.?.12:0.)+.07*std::max(0.,Dot(delta.Normalized(),s.nose));
            options.push_back({PilotTask::Investigate,item.first,strength*(1.-age/25.),
                               metres<3500. && age<2.});
        }
        mind.attention.Choose(options,mind.Margin());
    }

    void DecidePilot(Contact& s,ResolveContext& c,double h) {
        auto& crew=*s.crew;
        auto& mind=crew.intent;
        const bool live=c.data->pilot_mode==2;
        const auto& attention=mind.attention.current;
        PilotInput input;
        input.now=h*3600.;
        input.alarm=h<crew.evading;
        input.watch=crew.warned || !attention.subject.empty();
        bool patrol=false,damaged=false;
        if (s.Own()) {
            const auto& f=active_.at(s.index);
            patrol=f.task==Task::Patrol;
            input.returning=f.phase==Phase::Home;
            input.station=f.phase==Phase::Hold || Dist2d(f.pos,f.goal)<2000.;
            if (input.returning) input.constraint="Return order";
        } else {
            const auto& fl=s.package->flights[s.index];
            patrol=fl.role==FlightRole::Escort || fl.role==FlightRole::Sweep || fl.role==FlightRole::Cap;
            damaged=!fl.members.empty() && fl.members[static_cast<std::size_t>(s.slot-1)]==1;
            input.returning=fl.aborted || crew.clean || crew.reserve || crew.winchester || fl.withdrawn.count(s.slot);
            input.station=crew.regained;
            if (input.returning) input.constraint=crew.clean?"Payload jettisoned":crew.reserve?"Fuel reserve":crew.winchester?"Missiles expended":"Recall";
            else if (damaged) input.constraint="Damage · stay with flight";
        }
        const auto& received=s.Own()?guard_cues_:pilot_reports_;
        const auto heard=received.find(FlightId(s));
        const auto* report=heard!=received.end() && heard->second.Readable(h)?
            &heard->second:nullptr;
        if (crew.inbox.Readable(h) && (!report || crew.inbox.observed>report->observed))
            report=&crew.inbox;
        if (report && report->subject==crew.downContact && report->observed<=crew.dropBefore) report=nullptr;
        input.watch|=report!=nullptr;
        const bool armed=Missiles(crew) || crew.ammo.gun_s>0.;
        bool avoid=!armed || (s.Own() && !patrol);
        bool urgentContact=false;
        Vec3 estimate{};
        double age=-1.,distance=0.;
        std::string source;
        const bool local=!attention.subject.empty();
        std::string contact=attention.subject;
        double confidence=0.;
        if (local) {
            const auto& fix=crew.tracks.at(contact);
            age=(h-fix.seen)*3600.;
            estimate=fix.point+fix.velocity*age;
            distance=Dist2d(s.pos,estimate);
            source=fix.source;
            // Mission aircraft distinguish a passing observation from an
            // immediate concern. Closing is estimated from successive fixes.
            const auto direction=(estimate-s.pos).Normalized();
            const bool closing=fix.velocity.HorizontalLength()>25. && Dot(direction,fix.velocity)<-60.;
            const bool alarm=crew.warned && Dot(crew.cue,direction)>.65;
            const bool known=(h-fix.id)*3600.<=20.;
            const bool direct=alarm || (closing && (known || distance<14000.));
            const bool continuing=mind.committed && mind.purpose.current.subject==contact;
            const bool canRespond=patrol || direct || continuing || (known && distance<8000.);
            if (!patrol && !Missiles(crew) && !continuing) avoid=true;
            urgentContact=distance<4500. && (direct || patrol || known) && age<=4.01;
            const auto rangeFactor=std::clamp(1.-distance/(patrol?35000.:26000.),0.,1.);
            const double value=(patrol?.51:.30)+.43*rangeFactor+(direct?.20:0.)+
                (known?.09:0.)+.08*(s.pilot.skill-.5);
            confidence=std::clamp(value,0.,1.)*(1.-age/26.);
            if (!canRespond && !urgentContact) confidence=std::min(.50,confidence);
            // Lost local contact is a bounded search. A fading fix cannot
            // initiate a new manoeuvre or be renewed by extrapolation.
            if (age>4.01 && !continuing) confidence=std::min(.45,confidence);
            if (continuing && age>4.01 && distance<23000.) confidence=std::max(.36,confidence);
            if (!patrol && continuing && !direct && !crew.warned && distance>16000.)
                confidence*=.5;
        } else if (report) {
            contact=report->subject;estimate=report->point;age=report->Age(h);
            distance=Dist2d(s.pos,estimate);source=report->Evidence();
            // A radio warning raises vigilance. Only a local fix, a real
            // order or dedicated support task can take over the controls.
            if (!orders_only_ && !report->trail && distance<=35000.) {
                const double weight=patrol?.74:report->identified && distance<12000.?.68:.37;
                confidence=weight*(1.-age/52.);
            }
        }
        const bool nearContact=local && distance<(mind.close?11000.:9000.) && !avoid;
        input.close=nearContact;
        const auto predicted=local?estimate+crew.tracks.at(contact).velocity*std::min(5.,distance/500.)-s.pos:estimate-s.pos;
        const bool home=!s.Own() || (InHome(s.pos) && InHome(estimate) &&
            InHome(s.pos+predicted) && (!crew.offsetActive || InHome(s.pos+crew.tacticVector)));
        if (!input.returning && !damaged) {
            if (!home) input.constraint="National boundary";
            if (home && !contact.empty() && confidence>0. && (!avoid || (local && distance<14000.))) {
                const bool urgent=urgentContact;
                input.bids.push_back({avoid?PilotTask::Avoid:PilotTask::Investigate,contact,
                    urgent?1.:confidence,urgent});
            }
            if (crew.guarding && !s.Own()) input.bids.push_back({PilotTask::Screen,crew.screenWard,.88,false});
            if (h<crew.coverUntil && (!s.Own() || (patrol && InHome(crew.coverPoint))))
                input.bids.push_back({PilotTask::Assist,crew.coverPeer,.98,!nearContact});
            if (Guiding(s,c)) for (const auto& round:rounds_) {
                if (round.source!=s.key) continue;
                const auto* weapon=c.data->air_combat.Aam(round.weapon);
                const auto track=crew.tracks.find(round.target);
                if (!weapon || !IsSemiActive(weapon->guidance) || track==crew.tracks.end()) continue;
                const auto& fix=track->second;
                if (fix.seen<0. || (h-fix.seen)*3600.>=18. || (s.Own() && !InHome(fix.point))) continue;
                input.bids.push_back({PilotTask::Support,round.target,1.1,true});
                break;
            }
        }
        // Losing a return is not a release request. A recent call about
        // the same formation buys scan time only. It cannot supply steering.
        Vec3 searchGoal{};
        double searchAge=0.;
        bool supporting=false;
        if (tactical_handoff_ && patrol && !local && armed && !damaged && !input.returning &&
            mind.committed && mind.purpose.current.task==PilotTask::Investigate) {
            const auto& id=mind.purpose.current.subject;
            const auto previousFix=crew.tracks.find(id);
            if (previousFix!=crew.tracks.end() && previousFix->second.seen>=0. &&
                !(id==crew.downContact && previousFix->second.seen<=crew.dropBefore)) {
                const auto& fix=previousFix->second;
                searchAge=(h-fix.seen)*3600.;
                const auto group=[](const std::string& k){return k.substr(0,k.find("/member/"));};
                supporting=report && !report->local && !report->trail && report->observed>fix.seen &&
                    group(report->subject)==group(id);
                if (fix.watch.until<=h*3600. && SearchWindow(searchAge,supporting)) {
                    auto velocity=fix.velocity;
                    if (velocity.Length()>450.) velocity=velocity.Normalized()*450.;
                    searchGoal=fix.point+velocity*std::min(30.,searchAge+4.);
                    searchGoal.z=std::clamp(searchGoal.z,300.,12000.);
                    if (Dist2d(searchGoal,s.pos)<2000.) searchGoal=s.pos+s.nose*4000.;
                    input.search=!s.Own() || (InHome(s.pos) && InHome(searchGoal));
                }
            }
        }
        // Keep control between breaks. A fighter can contest a frontal lock
        // using a local fix, without accepting a new task or identifying the emitter.
        auto& warning=crew.pressure;
        const Vec3 sector{std::sin(warning.bearing),std::cos(warning.bearing),0.};
        if (live && warning.Active(input.now) && !input.returning) {
            input.defensive=true;
            input.guard=warning.Guard(input.now,Dot(s.nose,sector),patrol && armed && !damaged,
                crew.fuel.Share()>.25 && Missiles(crew));
            input.constraint=warning.launch?"Guidance warning · retain control":
                warning.urgent?"Urgent lock · retain control":"Radar lock · retain control until clear";
        }
        const auto previous=mind.state;
        const bool controlled=mind.HoldsControl();
        const bool changed=mind.Update(input);
        // The previous intercept was superseded by pilot control. On a
        // genuine release resume the filed station pending a new solution.
        if (tactical_handoff_ && s.Own() && patrol && controlled && !mind.HoldsControl() &&
            !input.returning) {
            auto& f=active_.at(s.index);
            f.raid=-1;f.goal=f.station;f.vector_cue={};f.pursuit={};f.searching=false;
            f.local_h=-1.;f.via=false;f.phase=Phase::Out;f.since=h;
            // A short gap between locks must not command an immediate
            // reversal to CAP. Fresh guidance, danger and recovery preempt.
            const bool steady=(previous==PilotState::Defensive || previous==PilotState::Evasive) &&
                s.nose.HorizontalLength()>.1 && InHome(s.pos);
            f.resume_until=steady?h+12./3600.:-1.;
            f.resume_course=Vec3{s.nose.x,s.nose.y,0.}.Normalized();
            if (c.review) c.review->AirDecision(h,s.key,s.pos,"Release intercept",steady?
                "Previous order retired · steady for up to 12 s pending guidance":
                "Previous order retired · return to station pending fresh guidance");
        }
        // Keep the selected point tied to the selected task. A report cannot
        // provide local identification or enable a release.
        if (mind.state!=PilotState::Defensive || !input.guard) crew.guardContact.clear();
        if (mind.Controls()) {
            crew.decisionAction=TaskLabel(mind.owner);
            if (mind.state==PilotState::Defensive) {
                contact.clear();
                if (input.guard) {
                    // Look for a compatible observation independently of the
                    // prior investigation. Never use the receiver's emitter ID.
                    crew.decisionGoal=s.pos+warning.WatchCourse(s.nose)*5000.;
                    double best=-1.;
                    for (const auto& item:crew.tracks) {
                        const auto& fix=item.second;
                        const double elapsed=(h-fix.seen)*3600.;
                        // Retain a compatible local fix through a short scan
                        // gap. This affects steering only, never clearance.
                        const bool incumbent=item.first==crew.guardContact;
                        if (fix.seen<0. || elapsed>(incumbent?10.01:4.01) || fix.identity.label==AirLabel::Friendly ||
                            (item.first==crew.downContact && fix.seen<=crew.dropBefore)) continue;
                        const auto delta=fix.point+fix.velocity*elapsed-s.pos;
                        const double alignment=Dot(delta.Normalized(),sector);
                        if (alignment<(incumbent?.45:.70)) continue;
                        const double score=alignment+.35/(1.+delta.Length()/10000.)-.02*elapsed+(incumbent?.35:0.);
                        if (score<=best) continue;
                        best=score;contact=item.first;age=elapsed;source=fix.source;
                        crew.decisionGoal=s.pos+delta+fix.velocity*std::min(5.,delta.Length()/500.);
                    }
                    crew.guardContact=contact;
                    crew.decisionAction=contact.empty()?"Defensive · watch warning sector":"Defensive · contest local contact";
                } else {
                    crew.decisionGoal=s.pos-sector*5000.;
                    crew.decisionAction="Defensive · separate from radar lock";
                }
                if (s.Own() && !InHome(crew.decisionGoal)) crew.decisionGoal=active_.at(s.index).station;
            } else if (mind.state==PilotState::Searching) {
                crew.decisionGoal=searchGoal;
                crew.decisionAction="Reacquire · last local course";
                contact=mind.subject;source=supporting?"Local estimate · supporting report":"Last local estimate";
                age=searchAge;
            } else if (mind.owner==PilotTask::Assist) {
                crew.decisionGoal=crew.coverPoint;crew.decisionAction+=" · "+crew.coverPeer;
                source="Flight net";
            } else if (mind.owner==PilotTask::Screen) {
                crew.decisionGoal=crew.guardGoal;crew.decisionAction+=" · "+crew.guardReason;
                source="Package screen";
            } else if (mind.owner==PilotTask::Support) {
                const auto& fix=crew.tracks.at(mind.subject);
                crew.decisionGoal=fix.point;source=fix.source;age=(h-fix.seen)*3600.;
            } else if (mind.owner==PilotTask::Avoid) {
                crew.decisionGoal=s.pos+(s.pos-estimate).Normalized()*6000.;
            } else if (crew.offsetActive && crew.tacticTarget==mind.subject && !mind.close) {
                crew.decisionGoal=s.pos+crew.tacticVector;crew.decisionAction=crew.tacticName;
            } else {
                crew.decisionGoal=s.pos+predicted;
                crew.decisionAction+=local?" · local contact":" · received report";
            }
        }
        if (!changed || !c.review) return;
        const auto pct=[](double value){return std::to_string(std::lround(100.*std::min(1.,value)))+"%";};
        const auto& rival=mind.purpose.alternative.subject.empty()?mind.attention.alternative:mind.purpose.alternative;
        std::string detail=std::string(PilotLabel(mind.state))+" · "+TaskLabel(mind.owner);
        if (!mind.subject.empty()) detail+=" · "+mind.subject;
        detail+="\n"+mind.reason+"\nPrevious "+PilotLabel(previous);
        if (mind.owner==PilotTask::Assist || mind.owner==PilotTask::Screen)
            detail+=mind.owner==PilotTask::Assist?"\nSource · Flight net":"\nSource · Package screen";
        else if (!contact.empty()) detail+="\nObservation "+(mind.owner==PilotTask::Support?mind.subject:contact)+
            " · "+source+" · "+std::to_string(std::lround(age))+" s old";
        if (live && !crew.clearance.empty()) detail+="\nWeapons at decision · "+crew.clearance;
        if (mind.state==PilotState::Searching) detail+="\nSearch only · no firing clearance";
        else if (mind.state==PilotState::Defensive) detail+="\nRWR · "+std::to_string(int(std::lround(input.now-warning.last)))+" s since last lock";
        else if (mind.Controls()) detail+="\nPriority "+pct(mind.purpose.current.score);
        if (!rival.subject.empty()) detail+="\nAlternative "+std::string(TaskLabel(rival.task))+" · "+rival.subject+" · "+pct(rival.score);
        c.review->AirDecision(h,s.key,s.pos,live?"Pilot state":"Pilot proposal",detail);
    }
