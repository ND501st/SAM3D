// Continuous campaign engagements. Only stable identifiers and value types cross a tick.
private:
    struct SurfaceShot {
        unsigned serial;
        std::size_t station,mount;
        std::string target,source,controller,weapon;
        Vec3 from,point;
        double probability,expires;
        bool gun,guided;
    };
    std::vector<SurfaceShot> surface_;
    unsigned surface_serial_=0;
    std::map<std::string,double> ready_h_,exposed_h_;
    void Surface(std::map<std::string,Contact>& sky,ResolveContext& c,double h) {
        const auto& d=*c.data;
        const auto report=[&](const SurfaceShot& shot,const Vec3& at,const std::string& result) {
            if (c.review) c.review->SurfaceRound(h,shot.serial,(*c.truth)[shot.station],shot.mount,shot.target,
                shot.weapon,shot.from,at,shot.controller,result);
        };
        for (auto it=surface_.begin();it!=surface_.end();) {
            auto& shot=*it;
            const auto found=sky.find(shot.target);
            auto& site=(*c.truth)[shot.station];
            const auto& eq=site.equipment;
            std::string result;
            if (found==sky.end() || found->second.dead) result="Target lost";
            else if (h>shot.expires) result="Expired";
            else if (shot.guided && (site.march || site.travelling_until_h>h || !eq.Operational() ||
                     site.function<=.05 || eq.parts[shot.mount].disabled || !Tracking(shot.controller,shot.target,h)))
                result="Guidance lost";
            else {
                auto& t=found->second;
                const auto delta=t.pos-shot.point;
                const auto travel=700.*step/slices;
                if (!shot.gun && delta.Length()>travel) {
                    shot.point=shot.point+delta.Normalized()*travel;
                    if (c.review) c.review->AirMotion(h,"surface/"+std::to_string(shot.serial),shot.point,delta.Normalized());
                    ++it;continue;
                }
                shot.point=t.pos;
                auto& fl=t.package->flights[t.index];
                auto& out=t.run->out;
                const auto draw=Roll(shot.source+"|"+shot.target+std::to_string(shot.serial),61);
                result="Miss";
                if (draw<shot.probability) {
                    LossRecord loss;
                    loss.flight=static_cast<int>(t.index);
                    loss.slot=out.LoseAircraft(fl,loss.flight,false,t.slot);
                    if (loss.slot) {
                        result="Destroyed";t.dead=true;++fl.lost;
                        loss.by=site.id;loss.mount=shot.source;loss.when_h=h;loss.where=t.pos;
                        loss.captured=Roll(t.key,62)<.5;loss.officer=fl.officer>=0 && t.slot==1;
                        out.losses.push_back(loss);
                        t.run->events.push_back({AirEvent::Kind::Loss,h,loss.flight,site.id,t.pos,fl.count-fl.lost});
                        if (c.review) c.review->AirCasualty(*t.package,loss);
                    }
                } else if (draw<1.4*shot.probability && fl.RecordAircraft(false,false,t.slot)) {
                    ++out.damaged;
                    out.damaged_list.push_back({static_cast<int>(t.index),false,t.slot});
                    result="Damaged";
                    if (c.review) c.review->Wounded(*t.package,t.index,t.slot,h,t.pos,shot.source);
                }
            }
            report(shot,shot.point,result);
            it=surface_.erase(it);
        }
        for (std::size_t j=0;j<c.truth->size();++j) {
            const auto& obj=d.theatre.objects[j];
            const auto& ad=obj.defence;
            auto& st=(*c.truth)[j];
            auto& eq=st.equipment;
            if (!ad.present || obj.decoy || st.overrun || st.march || st.travelling_until_h>h ||
                st.function<=.05 || obj.id==c.skip_defence || !eq.Ready(st.missiles)) continue;
            const bool gun=st.missiles<0;
            if (!gun && st.supply<=0.) continue;
            const bool silent=obj.player && c.posture && c.posture->fight_silent;
            const auto limit=std::max(1,ad.channels);
            int busy=0;
            for (const auto& shot:surface_) if (shot.station==j) ++busy;
            for (int lane=busy;lane<limit;++lane) {
                const auto mount=eq.NextMount();
                if (eq.Detailed() && mount==FireUnit::none) break;
                const auto rx=eq.Director(mount);
                const auto& shooter=eq.Detailed()?eq.parts[mount].id:st.id;
                const bool radar=ad.radar && !silent;
                if (silent && ad.radar && rx!=mount && !gun) break;
                const auto& channel=radar && rx!=FireUnit::none?eq.parts[rx].id:shooter;
                const auto origin=eq.Place(st.pos,mount);
                Contact* pick=nullptr;
                double best=0.;
                for (auto& row:sky) {
                    auto& t=row.second;
                    if (t.Own() || t.dead || t.pos.z<=0.) continue;
                    const auto distance=(t.pos-origin).Length();
                    const auto* plane=d.faction.Aircraft(t.type);
                    if (!plane) continue;
                    auto& arms=t.run->arms_left[t.index];
                    if (radar && arms>0 && distance<plane->arm_range_m && rx!=FireUnit::none &&
                        exposed_h_[t.key]<=h && Tracking(channel,t.key,h)) {
                        const auto aim=eq.Place(st.pos,rx);
                        t.run->impacts.push_back({h+FlightHours(t.pos,aim,600.),t.index,1,aim,static_cast<int>(j),rx});
                        --arms;++t.run->out.arms_fired;
                        exposed_h_[t.key]=h+20./3600.;
                        if (c.review) c.review->Weapons(*t.package,t.index,st,h,1,true,t.pos,plane->ArmEm(d.theatre.year),rx);
                    }
                    if (distance>ad.radius_m || ready_h_[channel]>h || ready_h_[shooter]>h ||
                        (ad.max_target_mps>0. && plane->cruise_mps>ad.max_target_mps) ||
                        (t.pos.z<500.?!ad.low_cover:!ad.medium_cover)) continue;
                    if (radar && rx!=FireUnit::none && !Tracking(channel,t.key,h)) continue;
                    if (!radar && distance>9500.*visibility_) continue;
                    if (terrain_ && terrain_->HasGround() && !terrain_->LineOfSight(origin,4.,t.pos,t.pos.z)) continue;
                    if (std::any_of(surface_.begin(),surface_.end(),[&](const auto& s){
                        return s.station==j && (s.target==t.key || s.controller==channel);
                    })) continue;
                    const double score=1.-distance/ad.radius_m+.2*std::max(0.,Dot(t.nose,(origin-t.pos).Normalized()));
                    if (!pick || score>best) {best=score;pick=&t;}
                }
                if (!pick) {
                    if (!eq.Detailed()) break;
                    eq.cursor=(mount+1)%eq.parts.size();continue;
                }
                auto& t=*pick;
                const auto* plane=d.faction.Aircraft(t.type);
                const auto interference=radar?PassInterference(d,*t.package,t.index,*plane,eq.Place(st.pos,rx),h):RadarInterference{};
                auto& out=t.run->out;
                const int before=st.missiles;
                eq.BatteryVolley(1,st.missiles);
                if (!gun && before==st.missiles) break;
                out.missiles_spent+=before-st.missiles;
                out.fired.push_back(st.id);
                if (radar) out.AddEmission(channel,step/slices);
                const double chance=Clamp01(ad.lethality*st.function*(1.-interference.loss)*
                    (1.-Clamp01(plane->evasion))*(gun?.35:.85));
                surface_.push_back({++surface_serial_,j,mount,t.key,shooter,channel,ad.system,origin,origin,
                    chance,h+(gun?4.:ad.radius_m/350.+6.)/3600.,gun,radar && !gun && rx!=FireUnit::none});
                ready_h_[channel]=ready_h_[shooter]=h+(gun?6.:16.)/3600.;
                report(surface_.back(),t.pos,{});
                t.run->events.push_back({AirEvent::Kind::LaunchSeen,h,static_cast<int>(t.index),st.id,origin,1});
                if (!eq.Ready(st.missiles)) break;
            }
        }
    }
