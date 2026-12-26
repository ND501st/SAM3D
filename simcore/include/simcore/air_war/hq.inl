// Included inside the campaign flight controller after Mover is defined.
// A set may paint several members between transmissions. Send a single
// measured fix per site and flight, retaining a height request if fulfilled.
    using Report=command::AirPlot;
    // The display merges a formation. A controller checking a particular
    // return still has the last delivered measurement of that member.
    std::map<std::pair<std::string,std::string>,Plot> identificationPlots_;
    bool DeskDistinct(const std::string& desk,const Plot& plot) const {
        for (auto i=identificationPlots_.lower_bound({desk,""});i!=identificationPlots_.end() &&
             i->first.first==desk;++i)
            if (OverlappingReports(plot,i->second)) return false;
        return true;
    }
    double pruneIdentification_=-1.;
    std::map<std::pair<std::size_t,std::string>,Report> collecting_;
    std::map<std::string,double> next_watch_;
    std::map<std::string,Vec3> watch_previous_;
    double previous_watch_h_=-1.;
    void Collect(const Plot& r,command::AirSource kind) {
        auto& p=collecting_[{r.station,r.subject.substr(0,r.subject.find("/member/"))}];
        auto& prior=p.fix;
        // Keep a separate clock for a height fix arriving after a newer sweep.
        if (prior.raid>=0 && prior.subject==r.subject) {
            if (r.height_observed_h>prior.height_observed_h) {
                prior.height_observed_h=r.height_observed_h;prior.height_source=r.height_source;prior.pos.z=r.pos.z;
            }
            if (r.observed>prior.observed || (r.observed==prior.observed && r.sigma<prior.sigma)) {
                auto merged=r;
                merged.height_observed_h=prior.height_observed_h;merged.height_source=prior.height_source;merged.pos.z=prior.pos.z;
                prior=std::move(merged);p.kind=kind;
            }
            return;
        }
        if (prior.raid<0 || (r.height_source.empty()!=prior.height_source.empty()?
            !r.height_source.empty():r.observed>prior.observed ||
            (r.observed==prior.observed && r.sigma<prior.sigma))) {
            p.fix=r;p.kind=kind;
        }
    }
    void Submit(Report p,double h,const AirWarData& d,const std::vector<ObjectState>& truth) {
        auto& r=p.fix;
        if (p.kind==command::AirSource::Battery && r.station<truth.size() && !truth[r.station].equipment.Linked()) return;
        const auto find=[&](const char* id){return static_cast<std::size_t>(d.theatre.IndexOf(id));};
        const auto up=[&](std::size_t i){return i<truth.size() && Working(truth[i]);};
        const auto one=find("sector1_cp"),two=find("sector2_cp");
        const bool north=one<truth.size() && (two>=truth.size() ||
            Dist2d(r.sensor,truth[one].pos)<=Dist2d(r.sensor,truth[two].pos));
        const auto primary=north?one:two,alt=find(north?"sector1_cp_alt":"sector2_cp_alt");
        r.receiver=up(primary)?primary:up(alt)?alt:find("javor_cp");
        if (lines_.Enabled()) {
            // A national transfer never turns HQ into a sector controller.
            const auto other=north?two:one,other_alt=find(north?"sector2_cp_alt":"sector1_cp_alt");
            r.receiver=truth.size();
            for (const auto j:{primary,alt,other,other_alt}) {
                if (!up(j)) continue;
                const auto wire=lines_.Route(r.sensor,truth[j].pos,h,p.kind!=command::AirSource::Observer);
                if (wire.by==command::Bearer::Out) continue;
                r.receiver=j;break;
            }
            if (!up(r.receiver)) {
                // Civilian callers need a working telephone. A military crew
                // can attempt a voice report to its own local post.
                if (p.kind==command::AirSource::Observer) return;
                r.receiver=up(primary)?primary:alt;
                if (!up(r.receiver)) return;
                auto mast=truth[r.receiver].pos;mast.z=25.;
                auto source=r.sensor;source.z=15.;
                if (!command::VoiceReadable(source,mast,Draw(r.source+"/report"))) return;
                p.leg={command::Bearer::Voice,0};
            }
            p.integrated=true;p.submitted_h=h;
        }
        if (!up(r.receiver)) return;
        const auto& desk=truth[r.receiver];
        r.controller=desk.id;r.post=desk.pos;
        if (p.kind==command::AirSource::Battery) {
            // A tactical data copy still passes through a regimental operator.
            // Keep it distinct from a direct radar feed and from voice.
            r.manual=!lines_.Enabled() || !p.post_copy;
            r.due=std::max(r.due,h+20./3600.);
        }
        if (lines_.Enabled()) {
            const auto& rules=lines_.Def();
            const bool digital=p.kind!=command::AirSource::Observer && !r.manual &&
                d.own_air.gci.automated && desk.function>=.7 &&
                (r.station>=truth.size() || truth[r.station].function>=.7);
            if (p.leg.by!=command::Bearer::Voice) {
                p.leg=digital?lines_.Route(r.sensor,r.post,h,true,true):command::AirCircuit{};
                if (p.leg.by==command::Bearer::Out) {
                    p.leg=lines_.Route(r.sensor,r.post,h,p.kind!=command::AirSource::Observer);
                    if (p.leg.by==command::Bearer::Out) return;
                    r.manual=true;
                }
            } else r.manual=true;
            p.hand_copy=r.manual || p.kind==command::AirSource::Battery;
            if (p.kind==command::AirSource::Battery && !r.manual) r.due=std::max(r.due,h+rules.voice_s/3600.);
            if (r.manual && p.kind!=command::AirSource::Observer) r.due=std::max(r.due,h+rules.voice_s/3600.);
            if (p.leg.by==command::Bearer::Relay) r.due=std::max(r.due,h+rules.relay_s/3600.);
        } else if (primary!=r.receiver || desk.function<.7 || !d.own_air.gci.automated) {
            auto rules=d.own_air.gci;rules.automated=false;
            command::OwnGciPicture link;
            link.Init(rules,r.sensor,seed_,em::StringKey(r.source)^static_cast<unsigned>(tick_));
            r.manual=true;r.due=std::max(r.due,h+link.AgeS(1)/3600.);
        }
        p.course_reported=orders_only_;
        desks_.Send(std::move(p));
    }
    void TickBoards(double h,const AirWarData& d,const std::vector<ObjectState>& truth,ReviewObserver* sink) {
        if (std::lround(h*3600.)%10==0) {
            for (auto& item:collecting_) Submit(std::move(item.second),h,d,truth);
            collecting_.clear();
        }
        if (h>=pruneIdentification_) {
            pruneIdentification_=h+60./3600.;
            for (auto it=identificationPlots_.begin();it!=identificationPlots_.end();) {
                if ((h-it->second.observed)*3600.>45.01) it=identificationPlots_.erase(it);
                else ++it;
            }
        }
        if (!desks_.Pending()) return;
        const auto up=[&](std::size_t i){return i<truth.size() && Working(truth[i]);};
        auto cp=static_cast<std::size_t>(d.theatre.IndexOf("nad_central_cp"));
        if (lines_.Enabled()) cp=static_cast<std::size_t>(d.theatre.IndexOf(lines_.Headquarters(h)));
        const bool auto_link=up(cp) && truth[cp].function>=.7 && d.own_air.gci.automated;
        if (!lines_.Enabled() && !up(cp)) cp=static_cast<std::size_t>(d.theatre.IndexOf("javor_cp"));
        desks_.Step(h,up(cp)?truth[cp].id:"",auto_link?10.:60.,up,[&](const Report& p,bool national,bool lost) {
            if (d.dynamic_identity && !p.confidence_update) {
                const auto key=std::make_pair(p.desk,p.fix.subject);
                if (lost || p.withdrawn || p.fix.friendly) identificationPlots_.erase(key);
                else if (p.Usable(h) && (p.kind==command::AirSource::Radar || p.kind==command::AirSource::Battery))
                    identificationPlots_[key]=p.fix;
            }
            if (!sink) return;
            sink->AirPictureUpdate(h,p,national,lost);
            if (national || lost || p.confidence_update || p.kind==command::AirSource::Pilot) return;
            const auto& r=p.fix;
            Call(sink,h,r.source,r.sensor,r.controller,r.post,
                 p.kind==command::AirSource::Observer?"Observer · report":
                 p.kind==command::AirSource::Battery?"Battery · report":
                 r.manual?"Manual board · report":"Automated plot · report",
                 (p.description.empty()?Track(r):p.description+(orders_only_?" · "+Track(r):""))+
                 (orders_only_?" · "+r.Heading():"")+" · received after "+
                 std::to_string(std::lround((h-r.observed)*3600.))+" s");
        },lines_.Enabled()?&lines_:nullptr,up(cp)?truth[cp].pos:Vec3{},auto_link);
    }

    void GroundObservers(double h,unsigned second,const std::vector<Mover>& movers,const AirWarData& d,
                         const std::vector<ObjectState>& truth,ReviewObserver* sink) {
        using Role=command::Watcher;
        if (!d.country) return;
        const auto& places=d.country->Def().settlements;
        const auto look=[&](const std::string& id,const std::string& name,Vec3 origin,Role role) {
            const command::GroundWatch watch{role};
            origin.z=0.;
            for (const auto& m:movers) {
                const double range=(m.pos-origin).Length();
                if (range>11000. || m.pos.z<=0.) continue;
                const auto key=id+"/"+m.id.substr(0,m.id.find("/member/"));
                if (next_watch_[key]>h) continue;
                const auto roll=[&](unsigned lane) {
                    return em::Uniform01(em::DrawHash(seed_,em::Stream::AirCombat,em::StringKey(key),second,lane));
                };
                if (roll(60)>=watch.Detection(range,m.pos.z,visibility_) ||
                    (terrain_ && terrain_->HasGround() && !terrain_->LineOfSight(origin,3.,m.pos,m.pos.z))) continue;
                next_watch_[key]=h+180./3600.;
                double nearest=100000.;
                for (const auto& place:places) if (place.kind!="village")
                    nearest=std::min(nearest,std::hypot(place.centre.east_m-origin.x,place.centre.north_m-origin.y));
                Report p;
                p.kind=command::AirSource::Observer;p.checked=d.corroborate_sightings;p.advisory=true;p.desk=id;
                const double confidence=watch.Recognition(range,m.pos.z,visibility_);
                const bool recognised=roll(61)<confidence;
                const bool mistake=visual_errors_ && roll(62)<.18*(1.-confidence);
                auto& r=p.fix;
                r.friendly=recognised && ((!m.package)!=mistake);
                p.description=std::string(role==Role::Civilian?"Civilian":role==Role::Reservist?"Reservist":
                    role==Role::GunCrew?"Gun crew":"Sentry")+" at "+name+" · "+
                    (!recognised?"Unidentified aircraft":r.friendly?"Possible friendly":"Possible hostile");
                r.source=id;r.sensor=origin;r.subject=m.id;r.observed=h;r.manual=true;
                r.due=h+watch.Delay(nearest,roll(63))/3600.;
                r.sigma=1500.+.35*range;
                r.pos={std::round((m.pos.x+r.sigma*(2.*roll(64)-1.))/1000.)*1000.,
                       std::round((m.pos.y+r.sigma*(2.*roll(65)-1.))/1000.)*1000.,0.};
                // The watcher can estimate direction only over a visible
                // interval. No target flight plan, speed or exact nose angle.
                const auto before=watch_previous_.find(m.id);
                if (orders_only_ && before!=watch_previous_.end() &&
                    (h-previous_watch_h_)*3600.<=10.001 && before->second.z>0. &&
                    (before->second-origin).Length()<=11000. &&
                    (!terrain_ || !terrain_->HasGround() || terrain_->LineOfSight(origin,3.,before->second,before->second.z))) {
                    const auto delta=m.pos-before->second;
                    if (delta.HorizontalLength()>300.) {
                        const double skill=role==Role::Civilian?.12:role==Role::Reservist?.18:.25;
                        r.confidence=skill*std::clamp(visibility_,.25,1.);
                        const auto direction=Vec3{delta.x,delta.y,0.}.Normalized();
                        r.estimated_velocity=command::ReportedCourse(direction*175.,r.confidence,
                            (roll(66)-.5)*(110.-200.*r.confidence));
                    }
                }
                if (sink) sink->AirPictureUpdate(h,p,false,false);
                Submit(std::move(p),h,d,truth);
            }
        };
        for (const auto& place:places) {
            const auto role=em::StringKey(place.id)%3==0?Role::Reservist:Role::Civilian;
            look("watch/"+place.id,place.name,{place.centre.east_m,place.centre.north_m,0.},role);
        }
        for (std::size_t j=0;j<truth.size();++j) {
            const auto& obj=d.theatre.objects[j];const auto& st=truth[j];
            if (obj.kind!=ObjectKind::Aaa && obj.kind!=ObjectKind::Airfield && obj.kind!=ObjectKind::EwRadar) continue;
            if (obj.decoy || !Working(st) || st.travelling_until_h>h) continue;
            look(st.id,obj.name,st.pos,obj.kind==ObjectKind::Aaa?Role::GunCrew:Role::Sentry);
        }
        if (orders_only_) {
            watch_previous_.clear();previous_watch_h_=h;
            for (const auto& m:movers) watch_previous_[m.id]=m.pos;
        }
    }
