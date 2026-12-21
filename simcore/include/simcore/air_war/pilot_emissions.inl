// Called on the two-second pilot clock before RWR and local radar sensing.
// Only a copied order or controller warning can start a controlled approach.
    void Emissions(Contact& s,ResolveContext& c,double h) {
        const auto& d=*c.data;
        auto& crew=*s.crew;
        auto& state=crew.emissions;
        InterceptChoice choice;
        choice.allow_handoff=d.fishbed_upgrade;
        choice.skill=s.pilot.skill;choice.visibility=visibility_;
        choice.alarm=crew.warned || h<crew.evading || h<crew.smokeUntil;
        choice.local=!crew.intent.attention.current.subject.empty() || h<crew.coverUntil ||
            crew.intent.state==PilotState::Searching;
        choice.guiding=Guiding(s,c);
        InterceptCue cue;
        if (s.Own()) {
            const auto& flight=active_.at(s.index);
            choice.eligible=flight.task==Task::Patrol && flight.phase!=Phase::Home &&
                flight.raid>=0 && flight.raid==flight.vector_cue.report.raid;
            cue=flight.vector_cue;
            choice.discipline=cue.linked?.90:.30;
        } else {
            const auto role=s.package->flights[s.index].role;
            choice.eligible=AvailableGuard(s) && (role==FlightRole::Escort ||
                role==FlightRole::Sweep || role==FlightRole::Cap);
            choice.discipline=d.faction.radio.discipline_gci_fighters;
            const auto id=FlightId(s);
            const auto it=pilot_reports_.find(id);
            if (it!=pilot_reports_.end()) {
                const auto& call=it->second;
                const bool awacs=call.source.rfind("AWACS warning",0)==0;
                if (!call.local && !call.relief && !call.trail &&
                    (awacs || call.source.rfind("Ground control warning",0)==0)) {
                    const auto plot=visiting_plots_.find(id+"|"+call.source+"|"+call.subject);
                    if (plot!=visiting_plots_.end() && plot->second.observed==call.observed) {
                        cue.report=plot->second;cue.report.controller=call.source;cue.airborne=awacs;
                    }
                }
            }
        }
        choice.eligible=choice.eligible && s.pos.z>=300. && !crew.reserve &&
            !crew.winchester && Missiles(crew) && !crew.withdrawing;
        if (choice.eligible && cue.Fresh(h)) {
            const auto sets=d.sensors.Of(s.fit,SensorKind::Radar,d.theatre.year,s.Own());
            if (!sets.empty()) choice.search_m=sets.front()->by_hand_m;
            choice.passive=!d.sensors.Of(s.type,SensorKind::Irst,d.theatre.year,s.Own()).empty();
        }
        const auto& report=cue.report;
        const auto team=s.Own()?active_.at(s.index).lead:FlightId(s);
        const auto key=em::StringKey((team.empty()?s.key:team)+"|"+cue.Track());
        const auto when=static_cast<unsigned>(std::lround(std::max(0.,report.observed)*3600.));
        const auto priorPost=state.post;
        const char* change=state.Update(h,s.pos,cue,choice,chain_detail::UniformOf(seed_,key,when,93),
                                            chain_detail::UniformOf(seed_,key,when,94));
        if (choice.guiding || choice.alarm || (change && !state.holding) || crew.intent.state==PilotState::Searching)
            crew.quiet=false;
        state.Record(h,crew.RadarOff());
        if (!change && state.holding && priorPost!=state.post && c.review)
            c.review->AirDecision(h,s.key,s.pos,"Controller handoff",priorPost+" → "+state.post+" · radar standby maintained");
        if (!change || !c.review) return;
        std::string detail=change;
        if (state.holding) {
            if (s.Own()) detail+=" · "+report.controller;
            else detail=report.controller;
            detail+=" · plot age "+std::to_string(std::lround((h-report.observed)*3600.))+
                " s · motion confidence "+std::to_string(std::lround(report.confidence*100.))+"%";
            detail+=state.listen_only?" · routine radio silent":" · voice available";
        }
        c.review->AirDecision(h,s.key,s.pos,state.holding?"Silent intercept":"Resume radar search",detail);
    }
