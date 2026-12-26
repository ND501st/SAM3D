// Aircraft can observe a launch plume, or copy a flight member's call.
// The observer gets a sector, not a seeker type, target ID or firing cue.
private:
    static bool PlumeInView(const Contact& s,const Vec3& origin,bool ground,double light,double roll) {
        const auto delta=origin-s.pos;
        const auto limit=(ground?25000.:18000.)*std::sqrt(light);
        const double facing=Dot(s.nose,delta.Normalized());
        const double chance=std::clamp(1.-delta.Length()/std::max(1.,limit),0.,1.)*
            (.35+.6*s.pilot.skill)*(facing<-.4?.42:1.)*std::min(1.,light);
        return roll<chance;
    }
    // Fuel capacity already includes the fitted tanks. Allocate a share of
    // that existing fuel to them and draw external fuel first.
    void DropStores(Contact& s,ResolveContext& c,double h,const std::string& key,
                    CueSource cue,bool ground) {
        auto& crew=*s.crew;
        if (h<crew.nextDrop) return;
        crew.nextDrop=h+12./3600.;
        const auto& d=*c.data;
        const auto& table=d.reactions;
        const auto* profile=table.Profile(s.Own()?"our_side":d.faction.id);
        if (!profile) return;
        auto row=ChooseRow(*profile,cue,ground?ThreatClass::Unknown:ThreatClass::Fighter);
        // The home profile is a placeholder. Only CAS carries a disposable
        // ground load. Patrol missiles and guns stay on the aircraft.
        if (s.Own() && active_.at(s.index).task==Task::Close) row.jettison=.25;
        const auto choice=DecideFlight(table,row,s.pilot.stress,s.pilot.skill,
            Roll(key,81),Roll(key,82),Roll(key,83));
        if (!choice.jettison) return;
        if (!s.Own() && crew.defensive.tanks>0) {
            const int count=crew.defensive.tanks;
            crew.defensive.tanks=0;
            s.run->out.tanks_dropped+=count;
            auto& fuel=crew.fuel;
            const auto lost=DropExternalFuel(fuel.capacity_kg,fuel.left_kg,count);
            if (c.review) c.review->AirDecision(h,s.key,s.pos,"Tanks jettisoned",
                std::to_string(count)+" · "+std::to_string(std::lround(lost))+" kg fuel discarded");
        }
        if (choice.tanks_only || crew.clean) return;
        std::string load;
        if (s.Own()) {
            auto& f=active_.at(s.index);
            if (f.task!=Task::Close || f.phase==Phase::Home ||
                !c.rear->ApplyLine(d,*c.truth,s.index,LineEvent::Expend,0,h)) return;
            f.phase=Phase::Home;f.since=h;load="Ground support load";
        } else {
            auto& fl=s.package->flights[s.index];
            if (fl.aborted || fl.withdrawn.count(s.slot) || fl.weapons<=0 || fl.weapon.empty() ||
                (fl.role!=FlightRole::Strike && fl.role!=FlightRole::Dead && fl.role!=FlightRole::Helicopter && fl.role!=FlightRole::Hunter)) return;
            if (fl.racks.empty() || !fl.racks[s.slot].payload || (fl.released && !fl.racks[s.slot].approaching)) return;
            fl.racks[s.slot].payload=0;
            const auto* model=d.faction.Aircraft(fl.aircraft);
            if (c.review && model) c.review->AirDecision(h,s.key,s.pos,"Ground weapons remaining",
                fl.GroundManifest(s.slot,fl.ArmFit(*model,d.theatre.year)));
            fl.withdrawn.insert(s.slot);
            ++s.run->out.stores_dropped;
            load=fl.weapon+" × "+std::to_string(fl.weapons);
        }
        crew.clean=true;
        if (s.Own() && c.review) c.review->AirDecision(h,s.key,s.pos,"Ground weapons remaining","CAS load × 0");
        if (c.review) c.review->AirDecision(h,s.key,s.pos,"Payload jettisoned",load+" · pass cancelled");
    }
    struct BreakResponse {bool turn=false,chaff=false,flares=false;};
    BreakResponse Defend(Contact& s,ResolveContext& c,double h,const Vec3& origin,bool ground,
                          CueSource cue,const std::string& key) {
        auto& crew=*s.crew;
        const auto& table=c.data->reactions;
        if (!crew.equipped) {
            crew.defensive=table.LoadoutOf(s.type,c.data->theatre.year);
            crew.equipped=true;
        }
        const std::string reason=cue==CueSource::Rwr?"Radar warning":
            cue==CueSource::Eye?"Smoke sighted":"Smoke warning copied";
        const auto bearing=cue==CueSource::Rwr?s.pos+crew.cue*1000.:origin;
        const auto detail=reason+" · "+RelativeCall(s,bearing);
        if (c.review) c.review->AirDecision(h,s.key,s.pos,"Defensive break",detail);
        crew.smokeBearing=(bearing-s.pos).Normalized();
        crew.smokeUntil=h+8./3600.;
        breaks_.insert(s.key);
        BreakResponse response{true};
        if (h>=crew.nextDispense && DrawDispense(table,s.pilot.skill,Roll(key,84))!=Dispense::Never) {
            // Smoke alone cannot distinguish radar from infrared. Use a mixed
            // burst where fitted. A receiver-only warning calls for chaff.
            auto& stores=crew.defensive;
            const auto spend=[&](int& left,double count,bool flare) {
                const int fired=std::min(left,static_cast<int>(count));
                if (fired<=0) return false;
                left-=fired;
                if (c.review) c.review->AirBreak(h,s.key,s.pos,reason+" · "+std::to_string(fired)+
                    " used · "+std::to_string(left)+" remaining",flare);
                return true;
            };
            response.chaff=spend(stores.chaff,table.chaff_salvo,false);
            response.flares=cue!=CueSource::Rwr && spend(stores.flares,table.flare_salvo,true);
            if (response.chaff || response.flares) crew.nextDispense=h+3./3600.;
        }
        DropStores(s,c,h,key,cue,ground);
        return response;
    }
    BreakResponse WarnLaunch(std::map<std::string,Contact>& sky,Contact& t,ResolveContext& c,double h,
                             Vec3 origin,bool ground,bool radiating,const std::string& round) {
        if (t.uncrewed) return {};
        const auto key=round+"/"+t.key;
        Contact* witness=nullptr;
        // One warning per element and launch. A nearby wingman can see a
        // plume in the threatened pilot's blind sector.
        for (auto& item:sky) {
            auto& s=item.second;
            if (s.dead || !s.crew || s.pos.z<50. || (&s!=&t &&
                (!SameElement(s,t) || Dist2d(s.pos,t.pos)>7000.))) continue;
            if (!PlumeInView(s,origin,ground,visibility_,Roll(key+s.key,78)) ||
                (terrain_ && !terrain_->LineOfSight(s.pos,s.pos.z,origin,std::max(15.,origin.z)))) continue;
            witness=&s;
            if (&s==&t) break;
        }
        bool copied=false;
        if (witness) {
            auto& s=*witness;
            // Attribute a plume only to a unique, recent local contact.
            if (c.data->dynamic_identity && !ground) {
                std::string match;
                for (const auto& entry:s.crew->tracks) {
                    const auto& fix=entry.second;
                    if (fix.seen<0. || (h-fix.seen)*3600.>4. || (fix.point-origin).Length()>1200.) continue;
                    if (!match.empty()) {match.clear();break;}
                    match=entry.first;
                }
                if (!match.empty()) s.crew->witnessed[match]=h+12./3600.;
            }
            const auto net=NetFor(s,sky);
            const std::string title="Pilot · Smoke in the air";
            const auto line=RelativeCall(s,origin)+(ground?" · ground launch":" · air launch")+" · "+VoiceGrid(origin);
            if (c.review) c.review->AirDecision(h,s.key,s.pos,"Launch plume spotted",line);
            PilotVoice(s,c,h,net.post,net.station,title,line);
            for (auto* peer:net.peers) {
                if (!PilotVoice(s,c,h,peer->key,peer->pos,title,line)) continue;
                if (peer==&t) copied=true;
                else if (Dist2d(peer->pos,s.pos)<2500. && Roll(key+peer->key,79)<.30)
                    Defend(*peer,c,h,origin,ground,CueSource::Radio,key+peer->key);
            }
        }
        const bool alarm=radiating && t.crew->warned && Dot(t.crew->cue,(origin-t.pos).Normalized())>.65;
        const auto source=witness==&t?CueSource::Eye:copied?CueSource::Radio:CueSource::Rwr;
        if (source==CueSource::Rwr && !alarm) return {};
        if (Roll(key,80)>(source==CueSource::Eye?.70:copied?.53:.48)+.35*t.pilot.skill) return {};
        return Defend(t,c,h,origin,ground,source,key);
    }
    void LaunchWarnings(std::map<std::string,Contact>& sky,ResolveContext& c,double h,unsigned previous) {
        for (auto& r:rounds_) {
            if (r.fired!=h || r.speed<=0.) continue;
            const auto* m=c.data->air_combat.Aam(r.weapon);
            if (!m) continue;
            const auto action=WarnLaunch(sky,sky.at(r.target),c,h,r.start,false,IsSemiActive(m->guidance),"aam/"+std::to_string(r.number));
            if (!action.turn) continue;
            r.conditions.break_timing=std::clamp(r.geometry.range_m/(r.speed*6.),.1,1.);
            r.conditions.target_g=c.data->air_combat.fight.break_g;
            if (IsInfrared(m->guidance)?action.flares:action.chaff) r.conditions.countermeasures=.5;
        }
        for (auto& shot:surface_) {
            if (shot.serial<=previous || shot.gun || !sky.count(shot.target)) continue;
            auto& t=sky.at(shot.target);
            if (t.dead) continue;
            const auto action=WarnLaunch(sky,t,c,h,shot.from,true,shot.guided,"surface/"+std::to_string(shot.serial));
            if (action.turn) shot.probability*=.85;
            const bool infrared=shot.weapon.find("strela")!=std::string::npos;
            if (infrared?action.flares:shot.guided && action.chaff) shot.probability*=.85;
        }
    }
