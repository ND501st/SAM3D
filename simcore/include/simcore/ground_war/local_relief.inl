// Inside GroundWar. These are gameplay estimates for the hourly map.
// Only the simulator and objective review see the individual vehicle roster.
public:
    struct LocalReserve {
        Vec3 goal{};
        int establishment=0, present=0, supported=0, arrived=0, issued=0;
        double duty=0., eta=0., rest=0., last_order=-24.;
        bool returning=false, destroyed=false;
        double ReadyFraction() const {return static_cast<double>(supported)/std::max(1,establishment);}
    };
    bool LocalRelief() const {return local_relief_;}
    const LocalReserve& Local(std::size_t k) const {return local_[k];}
    const char* LocalStatus(std::size_t k) const {
        if (!local_relief_ || regs_[k].support) return nullptr;
        const auto& r=regs_[k];
        const auto& s=local_[k];
        if (!s.establishment) return nullptr;
        if (!s.present) return s.destroyed?"Destroyed":"Out of action";
        if (!s.supported || (gap_response_ && 2*s.supported<=s.present)) return "Pocket defence";
        const auto i=static_cast<std::size_t>(r.formation);
        if (AtAssembly(i) || forms_[i].unit.state==UnitState::March) return nullptr;
        if (r.relief_for>=0) return "Regimental relief";
        if (r.relieved_by>=0) return "Awaiting relief";
        if (s.returning) return s.arrived*2<s.present?"Regiment retiring":"Regiment refitting";
        return r.first?"Forward regiment":"Divisional reserve";
    }
private:
    bool local_relief_=false;
    std::vector<LocalReserve> local_;
    FieldScreen pocket_screen_;

    void StartLocalRelief() {
        local_relief_=true;
        local_.resize(regs_.size());
        for (const auto& fleet:hulls_) for (const auto& v:fleet) {
            if (v.reg<0 || v.holding<0) continue;
            auto& state=local_[static_cast<std::size_t>(v.reg)];
            ++state.establishment;
            if (v.Operational()) {++state.present;++state.supported;}
        }
        for (std::size_t i=0;i<forms_.size();++i) CountAssembly(i);
    }
    bool AllowedLeg(const Hull& v,const airwar::LineOfContact& line,Vec3 a,Vec3 b) const {
        if (!local_relief_ || !v.isolated_h) return FriendlyLeg(line,screen_,v.enemy,a,b);
        // Gathering is strictly internal. Never cross the front or move
        // through occupied ground under the cover of a consolidation order.
        if (v.pocket!=PocketAction::Gathering) return false;
        const int count=std::max(1,static_cast<int>(std::ceil((b-a).HorizontalLength()/200.)));
        for (int k=0;k<=count;++k) {
            const Vec3 point=a+(b-a)*(static_cast<double>(k)/count);
            if ((v.enemy?-1.:1.)*line.DistanceTo(point)>=0. || screen_.Occupied(v.enemy,point)) return false;
        }
        return true;
    }
    void Surrender(Hull& v) {
        auto& f=forms_[v.formation];
        if (v.Operational()) LoseHull(v);
        else if (!v.direct && v.holding>=0 && v.state==HullState::Workshop) {
            auto& hd=f.holdings[static_cast<std::size_t>(v.holding)];
            hd.repair=std::max(0.,hd.repair-1.);
        }
        v.pocket=PocketAction::Surrendered;v.state=HullState::Lost;
        v.direct=false;v.changed=now_h_;v.moving=v.assembled=false;
        v.cause="Surrendered in pocket";v.attacker.clear();
        ++cycle_[v.formation].surrendered;
    }
    void RespondToPocket(Hull& v,const airwar::LineOfContact& line,double depth) {
        const bool falling=v.pocket==PocketAction::FallingBack;
        const auto& f=forms_[v.formation];
        v.pocket=PocketAction::None;
        if (depth>=0. && (!v.isolated_h || depth>=350.)) {
            v.isolated_h=0;
            // Give an exposed group a head start before encirclement.
            if (v.Operational() && !AtAssembly(v.formation) && f.unit.state!=UnitState::March &&
                ((falling && depth<1700.) || (depth<850. &&
                 (f.unit.Fraction()<.94 || f.unit.posture!=Posture::Attack) &&
                 pocket_screen_.Closest(v.enemy,v.pos,1800.,[](const FieldScreen::Post&){return true;})))) {
                v.pocket=PocketAction::FallingBack;
                v.rally_point=v.pos+line.InwardNormal(line.Place(v.pos).along_m)*((v.enemy?-1.:1.)*(2200.-depth));
            }
            return;
        }
        ++v.isolated_h;
        v.assembled=false;v.blocked=true;
        // An adjacent survivor can rally to a stationary packet, including
        // another regiment. Stable ordering avoids pairs swapping places.
        const auto* ally=pocket_screen_.Closest(!v.enemy,v.pos,2700.,[&](const FieldScreen::Post& p) {
            return (p.formation!=v.formation || p.slot!=static_cast<std::size_t>(v.slot)) &&
                line.DistanceTo(p.pos)*(v.enemy?-1.:1.)<0.;
        });
        const bool pressured=screen_.Occupied(v.enemy,v.pos);
        const bool close=ally && (ally->pos-v.pos).HorizontalLength()<170.;
        v.ammo=std::max(0.,v.ammo-(pressured?12.:close?2.:5.));
        if (!v.Operational() || (!ally && (pressured || depth< -1200. || v.fuel<=0.)) ||
            v.ammo<=0. || (pressured && (f.unit.cohesion<.45 || f.unit.Fraction()<.4))) {
            Surrender(v);
            return;
        }
        v.pocket=PocketAction::Holding;
        if (!ally || close || pressured || depth>=0. || v.fuel<=0.) return;
        const auto* leader=pocket_screen_.Closest(!v.enemy,v.pos,2700.,[&](const FieldScreen::Post& p) {
            return (p.formation<v.formation || (p.formation==v.formation && p.slot<static_cast<std::size_t>(v.slot))) &&
                line.DistanceTo(p.pos)*(v.enemy?-1.:1.)<0. && !screen_.Occupied(v.enemy,p.pos);
        });
        if (leader) {
            const auto delta=leader->pos-v.pos;
            v.rally_point=leader->pos-delta*((75.+v.slot%55)/delta.HorizontalLength());
            v.pocket=PocketAction::Gathering;
        }
    }
    Vec3 LocalGoal(const Hull& v,Vec3 normal) const {
        if (v.pocket==PocketAction::Gathering || v.pocket==PocketAction::FallingBack) return v.rally_point;
        if (v.reg<0 || AtAssembly(v.formation) || forms_[v.formation].unit.state==UnitState::March) return normal;
        const auto k=static_cast<std::size_t>(v.reg);
        const auto& state=local_[k];
        if (!state.returning && regs_[k].relief_for<0) return normal;
        return state.goal+Vec3{75.*(v.slot%21-10),75.*((v.slot/21)%21-10),0.};
    }
    void TallyRegiments(std::size_t i) {
        const auto& f=forms_[i];
        for (int j=0;j<f.regiment_count;++j) {
            auto& s=local_[static_cast<std::size_t>(f.first_regiment+j)];
            s.present=s.supported=s.arrived=0;
            s.destroyed=true;
        }
        for (const auto& v:hulls_[i]) {
            if (v.reg<0 || v.holding<0) continue;
            auto& s=local_[static_cast<std::size_t>(v.reg)];
            if (v.state!=HullState::Lost) s.destroyed=false;
            if (!v.Operational()) continue;
            ++s.present;
            if (v.isolated_h || v.joining) continue;
            ++s.supported;
            if ((v.pos-s.goal).HorizontalLength()<=3000.) ++s.arrived;
        }
    }
    // Issue a real replacement only against an irrecoverable loss.
    // The division's own rebuild draws on exactly the same allowance.
    void LocalIssue(std::size_t i,std::size_t k) {
        auto& f=forms_[i];auto& reserve=cycle_[i];auto& s=local_[k];
        if (s.present>=s.establishment || reserve.replacements<=0.) return;
        const auto jobs=WorkshopJobs(i);
        auto& fleet=hulls_[i];
        for (const auto& lost:fleet) {
            if (lost.reg!=static_cast<int>(k) || lost.holding<0 || lost.state!=HullState::Lost) continue;
            const auto type=static_cast<std::size_t>(lost.holding);
            auto& hd=f.holdings[type];
            if (reserve.equipment[type]-hd.count-hd.repair-jobs[type]<1.) continue;
            int missing=0;
            for (const auto& other:fleet) if (other.reg==lost.reg && other.holding==lost.holding) {
                if (other.id.find("gv/replacement/")!=0) ++missing;
                if (other.state!=HullState::Lost) --missing;
            }
            if (missing<=0) continue;
            const double before=f.unit.strength;
            ++hd.count;
            const double after=Strength(f);
            const double cost=(after-before)/std::max(.001,f.base_establishment);
            if (cost<=0. || cost>reserve.replacements) {--hd.count;continue;}
            Hull added=lost;
            added.id="gv/replacement/"+std::to_string(++replacements_);
            added.slot=static_cast<int>(fleet.size());
            added.pos=PositionOnLand(s.goal+Vec3{25.*(s.issued%10),25.*(s.issued/10),0.},
                                     added.facing,false,false,airwar::LineOfContact{});
            added.state=HullState::Ready;added.ammo=added.fuel=100.;
            added.direct=added.abandoned=added.joining=added.blocked=added.moving=added.assembled=false;
            added.isolated_h=0;added.pocket=PocketAction::None;added.bends.clear();
            added.attacker.clear();added.cause="Divisional replacement";added.changed=now_h_;
            added.aa_ready_h=added.ground_ready_h=added.travel_m=added.road_m=0.;
            fleet.push_back(std::move(added));
            reserve.replacements-=cost;reserve.restored+=after-before;
            f.unit.strength=after;++strength_version_;++s.issued;
            for (int j=0;j<f.regiment_count;++j) {
                const auto n=static_cast<std::size_t>(f.first_regiment+j);
                auto& reg=regs_[n];reg.part=(reg.part*before+(n==k?after-before:0.))/after;
            }
            return;
        }
    }
    Vec3 Behind(Vec3 at,bool enemy,double metres,const airwar::LineOfContact& line) const {
        const auto station=line.Place(at).along_m;
        const auto inward=line.InwardNormal(station);
        const auto p=line.PointAt(station)+inward*(line.Offset(station)+(enemy?-metres:metres));
        return PositionOnLand(p,inward,false,true,line);
    }
    void LocalHour(const airwar::LineOfContact& line) {
        for (std::size_t i=0;i<forms_.size();++i) {
            auto& f=forms_[i];
            if (!f.regiment_count) continue;
            const auto& rear=cycle_[i];
            const bool enemy=f.unit.side==Side::Enemy;
            const bool detached=AtAssembly(i) || f.unit.state==UnitState::March || rear.cut;
            TallyRegiments(i);
            int tired=-1,spare=-1;
            double urgent=0.,fresh=0.;
            bool pending=false;
            const auto start=static_cast<std::size_t>(f.first_regiment);
            const auto end=start+static_cast<std::size_t>(f.regiment_count);
            for (std::size_t k=start;k<end;++k) {
                auto& r=regs_[k];auto& s=local_[k];
                if (r.support || !s.establishment) continue;
                if (detached) {
                    r.relief_for=r.relieved_by=-1;
                    s.returning=false;s.rest=s.duty=0.;
                    continue;
                }
                if (r.relief_for>=0) {
                    pending=true;
                    const auto old=static_cast<std::size_t>(r.relief_for);
                    if (s.supported*2<s.present || !s.present || now_h_>s.eta+12.) {
                        regs_[old].relieved_by=r.relief_for=-1;
                        s.last_order=now_h_;RegimentPostures(i);
                    } else if (now_h_>=s.eta && s.arrived*2>=s.present) {
                        auto& retiring=local_[old];
                        retiring.returning=true;retiring.rest=0.;retiring.last_order=now_h_;
                        retiring.goal=Behind(s.goal,enemy,9500.,line);
                        s.last_order=now_h_;s.duty=0.;
                        RegimentArrive(k,old,now_h_);
                    }
                    continue;
                }
                if (s.returning) {
                    if ((enemy?-1.:1.)*line.DistanceTo(s.goal)<3500.) {
                        s.goal=Behind(s.goal,enemy,9500.,line);
                        continue;
                    }
                    if (!s.present || 2*s.arrived<s.present) continue;
                    const double prior=s.rest;
                    const double capacity=rear.command*rear.flow*rear.industry*f.unit.supply;
                    s.rest+=capacity;
                    r.cohesion=std::min(1.,r.cohesion+.045*capacity);
                    if (static_cast<int>(s.rest)>static_cast<int>(prior)) LocalIssue(i,k);
                    if (s.rest>=6. && s.ReadyFraction()>=.55 && r.cohesion>=.6 &&
                        (s.ReadyFraction()>=.9 || s.rest>=12.)) {
                        s.returning=false;s.duty=0.;s.last_order=now_h_;
                    }
                    continue;
                }
                if (r.first) {
                    if (f.last_fought_h==now_h_-1.) ++s.duty;
                    else s.duty=std::max(0.,s.duty-.25);
                    const auto wear=1.-std::min(1.,s.ReadyFraction());
                    const double priority=s.duty+32.*wear+(r.asked?24.:0.);
                    if (priority>=12. && priority>urgent && s.supported && r.relieved_by<0 &&
                        now_h_-s.last_order>=4.) {urgent=priority;tired=static_cast<int>(k);}
                } else if (s.ReadyFraction()>=.60 && now_h_-s.last_order>=2. &&
                           s.ReadyFraction()*r.cohesion>fresh) {
                    spare=static_cast<int>(k);fresh=s.ReadyFraction()*r.cohesion;
                }
            }
            if (detached) {RegimentPostures(i);continue;}
            if (pending || tired<0 || spare<0 || rear.command<.2 || RelievedBy(i)>=0) continue;
            const auto a=static_cast<std::size_t>(tired),b=static_cast<std::size_t>(spare);
            if (fresh+.1<local_[a].ReadyFraction()*regs_[a].cohesion && !regs_[a].asked) continue;
            auto& relief=local_[b];
            relief.goal=Behind(RegimentTrack(a).start,enemy,2400.,line);
            const double march=1.+RegimentReaction(b,0x5E63ull)/rear.command;
            relief.eta=now_h_+march;relief.arrived=0;
            regs_[a].relieved_by=spare;regs_[b].relief_for=tired;regs_[b].state=UnitState::March;
            RegimentOrder(now_h_,GroundOrder::RegimentReliefOrdered,f.cmdr,i,AxisOfFormation(i),tired,spare,march);
        }
    }
public:
