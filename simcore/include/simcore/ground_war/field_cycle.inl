// Inside GroundWar. Rates, distances and thresholds here are game estimates.
// A reserve and its retiring predecessor always keep their own vehicle IDs.
public:
    bool FieldCycle() const {return field_cycle_;}
    const FieldState& Field(std::size_t i) const {return cycle_[i];}

    // A pocket cannot be escaped just by drawing a straight route back.
    // Check the entire driven segment, including both sides of every bend.
    static bool FriendlyLeg(const airwar::LineOfContact& line,const FieldScreen& screen,
                            bool enemy,Vec3 a,Vec3 b) {
        const auto delta=b-a;
        const int steps=std::max(1,static_cast<int>(std::ceil(delta.HorizontalLength()/300.)));
        const double sign=enemy?-1.:1.;
        const double depth=sign*line.DistanceTo(a);
        if (depth<0.) return false;
        const auto* contact=screen.Closest(enemy,a,550.,[](const FieldScreen::Post&){return true;});
        for (int j=1;j<=steps;++j) {
            const auto p=a+delta*(static_cast<double>(j)/steps);
            if (sign*line.DistanceTo(p)<0.) return false;
            const auto* post=screen.Closest(enemy,p,550.,[](const FieldScreen::Post&){return true;});
            if (post && (post!=contact || sign*line.DistanceTo(p)<=depth ||
                (p-post->pos).HorizontalLength()<=(a-post->pos).HorizontalLength())) return false;
        }
        return true;
    }

private:
    bool field_cycle_=false;
    bool gap_response_=false;
    std::vector<FieldState> cycle_;
    FieldScreen screen_;

    bool AtAssembly(std::size_t i) const {
        if (!field_cycle_) return false;
        const auto& f=forms_[i];
        return f.spent || ((f.free || f.second) && f.task==Task::None);
    }
    bool CanCommit(std::size_t i) const {
        if (!field_cycle_) return true;
        const auto& r=cycle_[i];
        return r.ready && !r.cut && forms_[i].unit.Fraction()>=.55 && r.command>.15;
    }
    Vec3 AssemblySlot(std::size_t i,const Hull& v) const {
        // Disperse company packets around the same depot or garrison.
        const double spacing=65.;
        const int n=v.slot+static_cast<int>(i)*89;
        return cycle_[i].rally+Vec3{spacing*(n%35-17),spacing*((n/35)%33-16),0.};
    }
    void SelectRally(std::size_t i,const airwar::LineOfContact& line,const airwar::TheatreDef& th) {
        const auto& f=forms_[i];
        auto& r=cycle_[i];
        const bool enemy=f.unit.side==Side::Enemy;
        const double sign=enemy?-1.:1.;
        const Vec3 origin=FormationTrack(i).start;
        r.rally=f.pos;r.anchor=f.anchor;r.site=-1;r.camp=1.;r.site_known=false;
        const auto place=line.Place(origin);
        const auto rear=line.PointAt(place.along_m)+line.InwardNormal(place.along_m)*
            (line.Offset(place.along_m)+sign*std::max(16000.,1000.*data_->tables.troops.reform_depth_km));
        if (sign*line.DistanceTo(r.rally)<10000.) {
            r.rally=rear;r.anchor.clear();
            double best=22000.;
            for (const auto& site:anchors_.All()) {
                const Vec3 pos{site.at.east_m,site.at.north_m,0.};
                const double range=(pos-rear).HorizontalLength();
                if (site.kind=="position" || range>=best || sign*line.DistanceTo(pos)<12000.) continue;
                best=range;r.rally=pos;r.anchor=site.id;
            }
        }
        // The hostile order of battle already names assembly areas beyond
        // the border. Never assign its reserve to a Pannonian supply point.
        if (enemy) return;
        // A divisional reserve regiment musters at its assigned local
        // garrison. Its own tied troop site already handles air damage.
        // Sending it to the army barracks would uncover the local sector.
        if (f.role==DeployRole::Reserve && f.kind=="regiment" &&
            !f.anchor.empty() && line.DistanceTo(f.pos)>=10000.) return;
        double best=1.e9;
        for (std::size_t j=0;j<th.objects.size();++j) {
            const auto& obj=th.objects[j];
            if (obj.kind!=airwar::ObjectKind::Troops || obj.mobile || TieOf(j)>=0 ||
                obj.id.find("barracks")==std::string::npos || line.DistanceTo(obj.pos)<10000.) continue;
            const double range=(obj.pos-r.rally).HorizontalLength();
            if (range>=best) continue;
            best=range;r.site=static_cast<int>(j);
        }
        if (r.site>=0) {
            const auto& obj=th.objects[static_cast<std::size_t>(r.site)];
            r.rally=obj.pos;r.anchor=obj.id;
        }
    }
    void StartCycle(const airwar::LineOfContact& line,const airwar::TheatreDef& th) {
        field_cycle_=!line.Empty();
        if (!field_cycle_) return;
        cycle_.resize(forms_.size());
        for (std::size_t i=0;i<forms_.size();++i) {
            auto& r=cycle_[i];
            r.initial_people=forms_[i].personnel;
            for (const auto& hd:forms_[i].holdings) r.equipment.push_back(hd.count);
            SelectRally(i,line,th);
            r.site_known=true;
            r.ready=!AtAssembly(i);
        }
    }

    // Local capacity depends on the nearest provider and the national
    // network. A destroyed hub stays in the denominator until repaired.
    struct Capacity {
        double total=0.,closest=1.,range=1.e18;
        int count=0;
        void Add(double km,double value) {
            ++count;total+=value;
            if (km<range) {closest=value;range=km;}
        }
        double Value() const {return count?.55*closest+.45*total/count:1.;}
    };
    void ReadRear(std::size_t i,const GroundEnv& env) {
        auto& r=cycle_[i];
        auto& f=forms_[i];
        if (f.unit.side==Side::Enemy || !env.theatre || !env.truth) return;
        Capacity command,depots,power,works,transport;
        double camp=1.;
        using K=airwar::ObjectKind;
        for (std::size_t j=0;j<env.theatre->objects.size() && j<env.truth->size();++j) {
            const auto& o=env.theatre->objects[j];
            const auto& st=(*env.truth)[j];
            const double value=st.overrun?0.:std::clamp(st.function,0.,1.);
            const double km=(o.pos-r.rally).HorizontalLength()*.001;
            if (static_cast<int>(j)==r.site) camp=value;
            switch (o.kind) {
            case K::Headquarters:case K::CommandPost:command.Add(km,value);break;
            case K::Depot:case K::MaterialsDepot:case K::Refinery:depots.Add(km,value);break;
            case K::Factory:works.Add(km,value);break;
            case K::Bridge:if (local_relief_) transport.Add(km,value);break;
            case K::RailJunction:case K::Port:transport.Add(km,value);break;
            case K::PowerPlant:case K::Substation:case K::Dam:power.Add(km,value);break;
            default:break;
            }
        }
        r.command=command.Value()*(HitKnown(i)?.55:1.);
        r.industry=works.Value()*(.3+.7*power.Value());
        r.flow=depots.Value()*(.35+.65*transport.Value());
        if (r.site_known && camp<r.camp && AtAssembly(i) && r.located>0) {
            // Only the share actually at an untied barracks suffers a new
            // loss. A site remaining down impedes work without killing again.
            const double loss=.18*(r.camp-camp)*r.located/std::max(1,r.present);
            const double before=f.unit.strength;
            std::vector<int> losses;
            for (const auto& hd:f.holdings)
                losses.push_back(static_cast<int>(std::lround(hd.count)-std::lround(hd.count*(1.-loss))));
            ApplyLoss(f,loss,-1.,false);
            f.lost_air+=before-f.unit.strength;
            for (auto& v:hulls_[i]) {
                if (!v.Operational() || v.holding<0 || v.isolated_h || (v.pos-r.rally).HorizontalLength()>3500.) continue;
                auto& due=losses[static_cast<std::size_t>(v.holding)];
                if (due<=0) continue;
                --due;
                v.state=HullState::Lost;v.moving=false;v.changed=now_h_;v.direct=true;
                v.cause="Assembly area hit · "+r.anchor;v.attacker.clear();
            }
            Note(now_h_,GroundNote::AirAttack,-1,static_cast<int>(i),-1,loss);
            log_.back().other=r.site;
            f.unit.cohesion*=1.-loss;
            // Recheck the quorum without advancing isolation twice.
            CountAssembly(i);
            r.damage+=loss;
            r.delay+=12.*(r.camp-camp);
        }
        r.camp=camp;r.site_known=true;
        r.work=r.camp*r.flow*r.industry*r.command;
    }
    bool CanService(const Hull& v,double h) const {
        const auto& r=cycle_[v.formation];
        if (r.cut) return false;
        // Stagger scarce workshop and distribution slots across serials.
        const double capacity=v.Operational() && !v.direct?r.flow:r.work;
        return (v.slot*37+static_cast<int>(h)*17)%100<100.*capacity;
    }

    // Resolve the hourly tables against specific hulls first. A whole
    // write-off already charged to a holding must not cost another vehicle.
    // Both sides fire from the same snapshot before any wrecks are applied.
    void Exchanges() {
        struct Shot {Hull* victim;Hull* source;bool charged;};
        std::vector<Shot> shots;
        for (std::size_t i=0;i<forms_.size();++i) {
            const auto& f=forms_[i];
            if (f.spent || f.last_fought_h!=now_h_-1.) continue;
            auto& fleet=hulls_[i];
            std::vector<int> owing;
            for (const auto& hd:f.holdings) owing.push_back(-static_cast<int>(std::lround(hd.count)+std::lround(hd.repair)));
            for (const auto& v:fleet) if (v.holding>=0 && (v.Operational() || (!v.direct && v.state==HullState::Workshop)))
                ++owing[static_cast<std::size_t>(v.holding)];
            // Where the engagement did not produce a whole loss, allow
            // one local encounter on a staggered watch. Charge it in full.
            bool skirmish=(static_cast<int>(now_h_)+static_cast<int>(i))%5==0;
            for (std::size_t j=0;j<fleet.size();++j) {
                auto& target=fleet[(j+static_cast<std::size_t>(now_h_)*37)%fleet.size()];
                if (!target.Operational() || target.holding<0) continue;
                auto& due=owing[static_cast<std::size_t>(target.holding)];
                if (due<=0 && !skirmish) continue;
                const bool hidden=target.shelter==Shelter::Woods || target.shelter==Shelter::Town;
                const auto* gun=screen_.Closest(target.enemy,target.pos,hidden?2400.:3700.,[&](const FieldScreen::Post& post) {
                    const auto& other=forms_[post.formation];
                    const auto& shooter=hulls_[post.formation][post.slot];
                    return post.armed && !other.spent && other.last_fought_h==now_h_-1. &&
                        other.unit.supply>.1 && shooter.ammo>=3. && shooter.ground_ready_h<=now_h_;
                });
                if (!gun) continue;
                auto& source=hulls_[gun->formation][gun->slot];
                source.ammo-=3.;source.ground_ready_h=now_h_+1.;
                shots.push_back({&target,&source,due>0});
                --due;skirmish=false;
            }
        }
        for (const auto& shot:shots) {
            auto& v=*shot.victim;
            if (!shot.charged) LoseHull(v);
            v.state=HullState::Lost;v.changed=now_h_;v.moving=false;v.direct=true;
            v.cause="Ground fire · "+shot.source->type;v.attacker=shot.source->id;
            ++cycle_[shot.source->formation].victories;
        }
    }
    void LoseHull(const Hull& v) {
        if (v.holding<0) return;
        auto& f=forms_[v.formation];
        auto& stock=f.holdings[static_cast<std::size_t>(v.holding)];
        const double before=f.unit.strength;
        const double lost=std::min(1.,stock.count);
        if (stock.tank) f.tanks_lost+=lost;
        stock.count-=lost;
        f.unit.strength=Strength(f);++strength_version_;
        f.unit.cohesion*=std::max(0.,1.-(before-f.unit.strength)/std::max(.001,before));
    }

    void AccountForPocket(std::size_t i,const airwar::LineOfContact& line) {
        auto& r=cycle_[i];
        for (auto& v:hulls_[i]) {
            if (v.abandoned || v.state==HullState::Lost) continue;
            const double depth=line.DistanceTo(v.pos)*(v.enemy?-1.:1.);
            // The front passed this vehicle. It can hold out or be relieved
            // in place. A new order, repair or timer cannot move it home.
            if (local_relief_) {
                RespondToPocket(v,line,depth);
                continue;
            }
            if (depth<0. || (v.isolated_h && depth<350.)) {
                ++v.isolated_h;
                v.assembled=false;v.blocked=true;
                v.ammo=std::max(0.,v.ammo-1.);
                if (v.isolated_h>=36+v.slot%24) {
                    if (v.Operational()) LoseHull(v);
                    else if (!v.direct && v.holding>=0 && v.state==HullState::Workshop) {
                        auto& hd=forms_[i].holdings[static_cast<std::size_t>(v.holding)];
                        hd.repair=std::max(0.,hd.repair-1.);
                    }
                    v.abandoned=true;v.state=HullState::Disabled;v.changed=now_h_;
                    v.cause="Abandoned after isolation";v.attacker.clear();v.direct=false;
                    ++r.abandoned;
                }
            } else v.isolated_h=0;
        }
        CountAssembly(i);
    }
    void CountAssembly(std::size_t i) {
        const bool support=forms_[i].holdings.empty();
        auto& r=cycle_[i];
        r.separated=r.located=r.present=0;
        for (const auto& v:hulls_[i]) {
            if (!v.Operational() || (!support && v.holding<0)) continue;
            ++r.present;
            if (v.isolated_h) ++r.separated;
            else if ((v.pos-r.rally).HorizontalLength()<=3500.) ++r.located;
        }
        r.destroyed=local_relief_ && !r.present && !hulls_[i].empty() &&
            std::none_of(hulls_[i].begin(),hulls_[i].end(),[&](const Hull& v) {
                return (support || v.holding>=0) && v.state!=HullState::Lost;
            });
        r.cut=r.present==0 || 2*r.separated>=r.present;
        r.gathered=!r.cut && r.located*3>=r.present*2;
    }

    // Training cadres and equipment are finite shares of each original
    // establishment. Do not issue a second vehicle for one in overhaul.
    std::vector<int> WorkshopJobs(std::size_t i) const {
        std::vector<int> counts(forms_[i].holdings.size(),0);
        for (const auto& v:hulls_[i]) if (v.direct && v.holding>=0 &&
            (v.state==HullState::Disabled || v.state==HullState::Workshop)) ++counts[static_cast<std::size_t>(v.holding)];
        return counts;
    }
    void Refit(std::size_t i) {
        auto& f=forms_[i];auto& r=cycle_[i];
        const double pace=r.work*std::clamp(f.unit.supply,.0,1.);
        r.rebuild_h+=pace;
        f.unit.cohesion=std::min(1.,f.unit.cohesion+.025*pace);
        const double portion=std::min(r.replacements,.006*pace);
        if (portion<=0.) return;
        const auto jobs=WorkshopJobs(i);
        const double before=f.unit.strength;
        for (std::size_t k=0;k<f.holdings.size();++k) {
            auto& hd=f.holdings[k];
            const double room=std::max(0.,r.equipment[k]-hd.count-hd.repair-jobs[k]);
            hd.count+=std::min(room,portion*r.equipment[k]);
        }
        f.personnel+=std::min(std::max(0.,r.initial_people-f.personnel),portion*r.initial_people);
        f.unit.strength=Strength(f);
        const double gained=std::max(0.,f.unit.strength-before);
        if (gained>0.) {
            ++strength_version_;
            r.replacements=std::max(0.,r.replacements-gained/std::max(.001,f.base_establishment));
            r.restored+=gained;
        }
    }
    void Assemble(std::size_t i,const airwar::LineOfContact& line,const GroundEnv& env) {
        auto& f=forms_[i];auto& r=cycle_[i];
        if (!f.spent && !r.present && (f.unit.state==UnitState::March ||
            (gap_response_ && r.destroyed && AxisOfFormation(i)>=0))) {
            // An annihilated column must not hold its predecessor or
            // other counterattack columns waiting for an impossible ETA.
            Disperse(i,now_h_,f.cmdr,1.);
        }
        if (f.spent && !r.retiring) {
            r.retiring=true;r.ready=false;r.released=false;r.rebuild_h=0.;r.muster=0.;
            f.free=f.second=false;
            r.request_h=-1.;f.task_axis=-1;
            StandDown(f);
        }
        if (!AtAssembly(i)) return;
        if (env.theatre && (f.unit.side==Side::Enemy?-1.:1.)*line.DistanceTo(r.rally)<5000.) {
            SelectRally(i,line,*env.theatre);
            r.gathered=r.ready=false;r.muster=0.;r.located=0;
        }
        if (!r.gathered || r.camp<.25) {r.ready=false;return;}
        if (r.delay>0.) {r.delay=std::max(0.,r.delay-r.command);r.ready=false;return;}
        if (f.spent) {
            Refit(i);
            if (r.rebuild_h<12. || f.unit.cohesion<.70 || f.unit.Fraction()<.6 ||
                (f.unit.Fraction()<.93 && r.replacements>.001 && r.rebuild_h<36.)) return;
            ++r.tours;r.last_turn=now_h_;r.fatigue=0.;
            r.released=true;r.retiring=false;
            Reform(i,now_h_);
            r.released=false;
        }
        r.muster=std::min(1.,r.muster+r.work/(f.front?12.:6.));
        r.ready=r.muster>=1.-1.e-8;
        if (r.ready) {
            f.pos=r.rally;f.anchor=r.anchor;f.anchor_pos=r.rally;
            if (r.muster<1.) r.muster=1.;
        }
    }

    // Local requests are reported before the senior chooses a replacement.
    // Reservists need a working staff and time to assemble, even at full strength.
    int Spare(Side side,std::size_t a,const airwar::LineOfContact& line) const {
        int pick=-1;
        double best=1.e18;
        for (std::size_t j=0;j<forms_.size();++j) {
            const auto& f=forms_[j];
            if (f.unit.side!=side || f.spent || f.task!=Task::None || !CanCommit(j)) continue;
            if (side==Side::Ours?(!f.free || f.front):!f.second) continue;
            const double distance=(FormationTrack(j).start-AxisPoint(axes_[a],line)).HorizontalLength();
            if (distance<best) {pick=static_cast<int>(j);best=distance;}
        }
        return pick;
    }
    // An unanswered request belongs to the sector even after the last
    // defender has dispersed. Retry after each muster, ahead of rotations.
    void FillGaps(const airwar::LineOfContact& line) {
        const int c=top_[0];
        if (c<0) return;
        const auto& pt=data_->tables.picture;
        for (std::size_t a=0;a<axes_.size();++a) {
            auto& x=axes_[a];
            if (x.vacant_h<0.) continue;
            if (HasDefence(x)) {x.vacant_h=-1.;continue;}
            if (x.status==AxisStatus::Waiting || x.counter_incoming>0 ||
                (!pt.truth && now_h_<x.vacant_h+pt.own_delay_h)) continue;
            const int axis=static_cast<int>(a);
            if (std::any_of(forms_.begin(),forms_.end(),[axis](const Formation& f) {
                return !f.spent && f.task_axis==axis && f.task==Task::Relief;
            })) continue;
            int spare=Spare(Side::Ours,a,line);
            int issuer=c;
            // Escalate a lasting breach to the front commander. Only that
            // post may commit the national reserve. No strip of a quiet axis.
            if (spare<0 && front_form_>=0 && front_cdr_>=0 && now_h_-x.vacant_h>=12. &&
                SeenDepth(Side::Ours,a)>=security_zone_m_) {
                const auto j=static_cast<std::size_t>(front_form_);
                const auto& f=forms_[j];
                if (f.free && !f.spent && f.task==Task::None && CanCommit(j)) {
                    spare=front_form_;issuer=front_cdr_;
                }
            }
            if (spare<0) continue;
            const auto i=static_cast<std::size_t>(spare);
            auto& fresh=forms_[i];
            StandDown(fresh);
            fresh.free=false;fresh.task=Task::Relief;fresh.task_axis=axis;
            // The previous occupant might even be the one returning.
            fresh.relief_for=-1;fresh.unit.state=UnitState::March;
            const double plan=issuer==c?PlanningOf(c,0xBA00ull+a):FrontPlanningOf(issuer,0xBA00ull+a);
            const double at=now_h_+plan/cycle_[i].command+MarchHours(fresh,a,line,now_h_);
            Push(at,EventKind::Arrive,axis,spare,0,Task::Relief);
            Order(now_h_,GroundOrder::ReliefOrdered,issuer,spare,axis,at-now_h_);
            SitOrderTo(now_h_,GroundOrder::ReliefOrdered,issuer,spare,axis,at-now_h_,-1);
        }
    }
    // A neighbouring division on a broad axis is not a replacement on
    // this frontage. Require its leading packets to be in contact here.
    bool CoversPosition(std::size_t i,std::size_t j) const {
        if (!gap_response_) return true;
        const auto& old=form_tracks_[i];
        if (!old.count || !form_tracks_[j].count) return false;
        int available=0,close=0;
        for (const auto& v:hulls_[j]) if (v.Operational() && v.holding>=0 && !v.isolated_h && !v.joining) {
            ++available;
            if ((v.pos-old.start).HorizontalLength()<=kFirstEchelonDepthM) ++close;
        }
        return close>0 && 5*close>=available;
    }
    void RotateLine(std::size_t i,const airwar::LineOfContact& line) {
        const auto& f=forms_[i];
        auto& r=cycle_[i];
        const auto side=f.unit.side;
        const bool ours=side==Side::Ours;
        if (f.spent || f.task!=Task::None || f.asked || AtAssembly(i) || f.cmdr<0 ||
            f.raid_axis>=0 || r.cut || RelievedBy(i)>=0 || r.command<.15) return;
        const int a=AxisOfFormation(i);
        if (a<0) return;
        auto& x=axes_[static_cast<std::size_t>(a)];
        if (x.raid || x.status==AxisStatus::Waiting) return;
        const int c=cmdrs_[static_cast<std::size_t>(f.cmdr)].senior;
        if (c<0) return;
        const double fit=f.unit.Fraction();
        if (r.request_h<0.) {
            if (f.last_fought_h!=now_h_-1. || (fit>.92 && (r.fatigue<18. || fit>.98))) return;
            r.request_h=now_h_;
            Order(now_h_,GroundOrder::WithdrawAsked,f.cmdr,static_cast<int>(i),a,fit);
            ReportAtOnce(i,now_h_,a,SitCause::Asked);
            return;
        }
        if (now_h_-r.request_h<2./r.command || SeenFraction(side,i)>.99) return;
        for (std::size_t j=0;j<forms_.size();++j) {
            if (forms_[j].unit.side!=side) continue;
            if ((forms_[j].relief_for>=0 && forms_[j].task_axis==a) ||
                (cycle_[j].retired_axis==a && now_h_-cycle_[j].retired_h<12.)) return;
        }
        const int spare=Spare(side,static_cast<std::size_t>(a),line);
        if (spare>=0) {
            auto& fresh=forms_[static_cast<std::size_t>(spare)];
            if (!ours) {
                for (auto& y:axes_) y.second.erase(std::remove(y.second.begin(),y.second.end(),spare),y.second.end());
                ++x.incoming;
            }
            StandDown(fresh);
            fresh.free=fresh.second=false;
            fresh.task=ours?Task::Relief:Task::Echelon;
            fresh.task_axis=a;fresh.relief_for=static_cast<int>(i);
            fresh.unit.state=UnitState::March;
            const double at=now_h_+PlanningOf(c,0xB000ull+i)/r.command+
                MarchHours(fresh,static_cast<std::size_t>(a),line,now_h_);
            Push(at,EventKind::Arrive,a,spare,0,fresh.task);
            Order(now_h_,GroundOrder::ReliefOrdered,c,spare,a,at-now_h_,static_cast<int>(i));
            if (ours) SitOrderTo(now_h_,GroundOrder::ReliefOrdered,c,spare,a,at-now_h_,static_cast<int>(i));
            return;
        }
        // A co-holder may take over after sustained fighting. Never leave
        // another frontage bare by retiring a unit spanning several axes.
        if (r.fatigue<36. || SeenFraction(side,i)>.95 || fit>.96) return;
        int covering=-1;
        for (const auto& y:axes_) {
            const auto& holders=ours?y.defenders:y.first;
            if (std::find(holders.begin(),holders.end(),static_cast<int>(i))==holders.end()) continue;
            int other=-1;
            for (int k:holders) {
                const auto j=static_cast<std::size_t>(k);
                if (j!=i && !forms_[j].spent && forms_[j].task==Task::None && CanCommit(j) &&
                    SeenFraction(side,j)>=SeenFraction(side,i) && RelievedBy(j)<0 && CoversPosition(i,j)) {other=k;break;}
            }
            if (other<0) return;
            covering=other;
        }
        if (covering<0) return;
        Order(now_h_,GroundOrder::Relieved,c,static_cast<int>(i),a,0.,covering);
        ++r.handovers;
        Withdraw(i,now_h_);
    }
    void FieldHour(const airwar::LineOfContact& line,const GroundEnv& env) {
        ++places_version_;
        screen_.Build(hulls_);
        Exchanges();
        if (local_relief_) pocket_screen_.Build(hulls_,true);
        for (std::size_t i=0;i<forms_.size();++i) {
            auto& r=cycle_[i];
            r.fatigue=forms_[i].last_fought_h==now_h_-1.?r.fatigue+1.:std::max(0.,r.fatigue-.35);
            AccountForPocket(i,line);
            ReadRear(i,env);
            Assemble(i,line,env);
        }
        if (gap_response_) FillGaps(line);
        for (std::size_t i=0;i<forms_.size();++i) RotateLine(i,line);
        screen_.Build(hulls_);
        if (local_relief_) LocalHour(line);
    }
public:
