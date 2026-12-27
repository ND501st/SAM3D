// Included by GroundWar. The ground clock issues one-hour legs. All readers
// sample those same legs, including pilots, local missions and the F10 map.
// Constants below are SAM3D game estimates, see docs/fronts/GROUND_MANOEUVRE.md.
public:
    struct Track {
        Vec3 start{}, end{};
        int count=0;
        Vec3 low{},high{};
        bool InRange(const Vec3& p,double radius) const {
            return count && p.x>=low.x-radius && p.x<=high.x+radius &&
                p.y>=low.y-radius && p.y<=high.y+radius;
        }
        // The average of bent paths also bends. Sum changes in velocity at
        // the actual turn times once, so all map and pilot queries are cheap.
        struct Turn {double time; Vec3 point,rate;};
        std::shared_ptr<std::vector<Turn>> turns{};
        Vec3 initial_rate{};
        Vec3 At(double fraction) const {
            const double t=std::clamp(fraction,0.,1.);
            if (!turns || t>=1.) return start+(end-start)*t;
            const auto it=std::upper_bound(turns->begin(),turns->end(),t,
                [](double f,const Turn& turn){return f<turn.time;});
            if (it==turns->begin()) return start+initial_rate*t;
            const auto& last=*(it-1);
            return last.point+last.rate*(t-last.time);
        }
        Vec3 Velocity() const {return (end-start)*(1./3600.);}
        Vec3 VelocityAt(double t) const {
            if (!turns) return Velocity();
            const auto it=std::upper_bound(turns->begin(),turns->end(),t,
                [](double f,const Turn& turn){return f<turn.time;});
            return (it==turns->begin()?initial_rate:(it-1)->rate)*(1./3600.);
        }
        void Add(const Hull& v) {
            start+=v.pos;
            const Vec3 to=v.moving?v.leg_end:v.pos;
            end+=to;
            if (!count) low=high=v.pos;
            low.x=std::min({low.x,v.pos.x,to.x});
            low.y=std::min({low.y,v.pos.y,to.y});
            high.x=std::max({high.x,v.pos.x,to.x});
            high.y=std::max({high.y,v.pos.y,to.y});
            if (!v.moving || v.bends.empty()) initial_rate+=to-v.pos;
            else {
                if (!turns) turns=std::make_shared<std::vector<Turn>>();
                Vec3 rate=(v.bends.front().at-v.pos)*(1./v.bends.front().fraction);
                initial_rate+=rate;
                for (std::size_t j=0;j<v.bends.size();++j) {
                    const auto& p=v.bends[j];
                    const auto next=j+1<v.bends.size()?v.bends[j+1]:HullBend{to,1.};
                    const Vec3 after=(next.at-p.at)*(1./(next.fraction-p.fraction));
                    turns->push_back({p.fraction,{},after-rate});
                    rate=after;
                    low.x=std::min(low.x,p.at.x);low.y=std::min(low.y,p.at.y);
                    high.x=std::max(high.x,p.at.x);high.y=std::max(high.y,p.at.y);
                }
            }
            ++count;
        }
        void Finish(Vec3 fallback) {
            if (!count) {start=end=fallback;return;}
            start=start*(1./count);
            end=end*(1./count);
            if (!turns) return;
            initial_rate=initial_rate*(1./count);
            std::stable_sort(turns->begin(),turns->end(),[](const Turn& a,const Turn& b){return a.time<b.time;});
            Vec3 at=start,rate=initial_rate;
            double prior=0.;
            for (auto& turn:*turns) {
                at+=rate*(turn.time-prior);prior=turn.time;
                rate+=turn.rate*(1./count);
                turn.point=at;turn.rate=rate;
            }
        }
    };
    bool Manoeuvre() const {return manoeuvre_;}
    Vec3 VehiclePosition(const Hull& v,double h) const {
        if (!manoeuvre_ || !v.moving || !v.Operational()) return v.pos;
        const double t=std::clamp(h-now_h_,0.,1.);
        HullBend last{v.pos,0.};
        for (const auto& bend:v.bends) {
            if (t<=bend.fraction) return last.at+(bend.at-last.at)*((t-last.fraction)/(bend.fraction-last.fraction));
            last=bend;
        }
        return last.at+(v.leg_end-last.at)*((t-last.fraction)/(1.-last.fraction));
    }
    Vec3 VehicleVelocity(const Hull& v,double h) const {
        if (!v.moving || !v.Operational()) return {};
        HullBend last{v.pos,0.};
        for (const auto& bend:v.bends) {
            if (h-now_h_<bend.fraction) return (bend.at-last.at)*(1./(3600.*(bend.fraction-last.fraction)));
            last=bend;
        }
        return (v.leg_end-last.at)*(1./(3600.*(1.-last.fraction)));
    }
    Track FormationTrack(std::size_t i) const {
        if (i<form_tracks_.size()) return form_tracks_[i];
        return {forms_[i].pos,forms_[i].pos,0};
    }
    Track RegimentTrack(std::size_t i) const {
        if (i<reg_tracks_.size()) return reg_tracks_[i];
        return {regs_[i].pos,regs_[i].pos,0};
    }
    // This is an objective map label, never a report to a commander.
    const char* Movement(std::size_t i) const {
        const auto& f=forms_[i];
        if (field_cycle_) {
            const auto& body=cycle_[i];
            if (body.destroyed) return "Destroyed";
            if (local_relief_ && !body.present) return "Out of action";
            if (body.cut) return local_relief_?"Pocket defence":"Cut off";
            if (f.spent) return body.gathered?"Rebuilding":"Withdrawing";
            if (AtAssembly(i)) return !body.ready?"Mustering":body.tours?"Rebuilt reserve":"Reserve";
        }
        if (f.spent) {
            if (f.unit.state==UnitState::Dispersed) return "Dispersed";
            return FormationTrack(i).Velocity().HorizontalLength()>.001?"Withdrawing":"Reforming";
        }
        if (f.unit.state==UnitState::March)
            return (f.task==Task::Relief || (field_cycle_ && f.relief_for>=0))?"Relief column":f.task==Task::Counter?"Reserve moving":"March column";
        if (f.second || f.free) return "Reserve";
        const int a=AxisOfFormation(i);
        if (a<0) return "Holding";
        const auto& x=axes_[static_cast<std::size_t>(a)];
        if (x.status==AxisStatus::Counterattacked) {
            if (f.unit.side==Side::Enemy) return "Falling back";
            return f.task==Task::Counter?"Counterattack":"Holding";
        }
        if (x.status!=AxisStatus::Attacking) return "Holding";
        if (f.unit.side==Side::Enemy)
            return f.attack_stopped?"Holding":x.crossing_until_h>=0.?"Crossing":x.pursuit_m>0.?"Exploiting gap":"Advancing";
        if (f.role==DeployRole::FlankScreen) return "Flank screen";
        if (f.role==DeployRole::SecondEchelon && !DepthEngaged(x)) return "In depth";
        return InZone(x)?"Delay":"Defending";
    }
    // Loss of contact on a shoulder reduces the power that can be sustained
    // at the tip. No second loss roll and no new observation for either HQ.
    static double FlankSupport(const Axis& x) {
        if (!x.shaped || x.depth_m<=0.) return 1.;
        const double gap=x.depth_m-std::min(x.wing_m[0],x.wing_m[1]);
        return 1.-.18*std::clamp(gap/std::max(1.,x.half_width_m),0.,1.);
    }
    static bool StepWings(Axis& x,double prior) {
        if (!x.shaped || (x.status!=AxisStatus::Attacking && x.status!=AxisStatus::Counterattacked)) return false;
        bool changed=false;
        for (int j=0;j<2;++j) {
            const double old=x.wing_m[j];
            if (x.pursuit_m>0. && x.status==AxisStatus::Attacking) {
                // The wings can catch up while the head waits at the bank.
                x.wing_m[j]=std::min(x.depth_m,old+x.pursuit_m);
                changed=changed || old!=x.wing_m[j];
                continue;
            }
            const double gain=x.depth_m-prior;
            // Under local opposition the shoulder can give ground even during
            // an advance. A supplied screen can then close the gap on a halt.
            const double pressure=x.pressure[j];
            const double follow=gain>0.?gain*std::clamp(.84+.36*pressure,.25,1.):gain;
            const double regroup=pressure<-.25?450.*(pressure+.25):
                std::min(std::max(0.,prior-old),300.*std::max(0.,pressure+.25));
            x.wing_m[j]=std::clamp(old+follow+regroup,0.,x.depth_m);
            changed=changed || old!=x.wing_m[j];
        }
        return changed;
    }
private:
    bool manoeuvre_=false;
    std::vector<Track> form_tracks_,reg_tracks_;
    void UpdateTracks() {
        // A destroyed marker stays at the last casualty. Falling back to
        // a nominal station would move the unit at the moment it died.
        if (local_relief_) ++places_version_;
        form_tracks_.assign(forms_.size(),Track{});
        reg_tracks_.assign(regs_.size(),Track{});
        for (const auto& fleet:hulls_) for (const auto& v:fleet) {
            if (!v.Operational()) continue;
            // A regiment's marker describes its surviving combat vehicles,
            // including those in pockets. Losing the last radio link cannot
            // transfer the marker to a support truck at the rear. Keep
            // historical recordings and support-only regiments unchanged.
            const bool detached=field_cycle_ && v.isolated_h && (!cycle_[v.formation].cut ||
                (gap_response_ && cycle_[v.formation].present>cycle_[v.formation].separated));
            if (v.reg>=0 && (gap_response_ || !detached)) {
                const auto k=static_cast<std::size_t>(v.reg);
                if (!gap_response_ || !local_relief_ || !local_[k].establishment || v.holding>=0)
                    reg_tracks_[k].Add(v);
            }
            if (detached) continue;
            form_tracks_[v.formation].Add(v);
        }
        // Separated vehicles remain selectable and attackable at their
        // real positions even when the formation centre follows the column.
        if (field_cycle_) for (const auto& fleet:hulls_) for (const auto& v:fleet) {
            if (!v.Operational() || !v.isolated_h || (cycle_[v.formation].cut &&
                (!gap_response_ || cycle_[v.formation].present<=cycle_[v.formation].separated))) continue;
            auto& body=form_tracks_[v.formation];
            body.low.x=std::min(body.low.x,v.pos.x);body.low.y=std::min(body.low.y,v.pos.y);
            body.high.x=std::max(body.high.x,v.pos.x);body.high.y=std::max(body.high.y,v.pos.y);
            if (!gap_response_ && v.reg>=0) reg_tracks_[static_cast<std::size_t>(v.reg)].Add(v);
        }
        if (local_relief_) {
            for (std::size_t i=0;i<forms_.size();++i) {
                const auto& f=forms_[i];
                double last=-1.;
                Vec3 fallback=f.pos;
                if (!form_tracks_[i].count) for (const auto& v:hulls_[i])
                    if (v.changed>last) {last=v.changed;fallback=v.pos;}
                form_tracks_[i].Finish(fallback);
                for (int j=0;j<f.regiment_count;++j) {
                    const auto k=static_cast<std::size_t>(f.first_regiment+j);
                    last=-1.;fallback=regs_[k].pos;
                    if (!reg_tracks_[k].count) for (const auto& v:hulls_[i])
                        if (v.reg==static_cast<int>(k) && v.changed>last) {last=v.changed;fallback=v.pos;}
                    reg_tracks_[k].Finish(fallback);
                }
            }
            return;
        }
        for (std::size_t i=0;i<forms_.size();++i) form_tracks_[i].Finish(forms_[i].pos);
        for (std::size_t i=0;i<regs_.size();++i) reg_tracks_[i].Finish(regs_[i].pos);
    }
    void CompleteLegs() {
        for (auto& fleet:hulls_) for (auto& v:fleet) {
            if (!v.Operational() || !v.moving) continue;
            v.fuel=std::max(0.,v.fuel-(paths_?v.travel_m:(v.leg_end-v.pos).Length())/3500.);
            v.pos=v.leg_end;
            v.moving=false;
            if (paths_) {v.bends.clear();v.shelter=terrain_->At(v.pos);}
        }
    }
    void ReadWings(Axis& x,const airwar::LineOfContact& line) const {
        if (x.raid || line.Empty() || (x.status!=AxisStatus::Attacking && x.status!=AxisStatus::Counterattacked)) return;
        x.shaped=true;
        const Vec3 origin=AxisPoint(x,line);
        const Vec3 tangent=line.PointAt(x.along_m+100.)-line.PointAt(x.along_m-100.);
        const double scale=1./std::max(1.,tangent.HorizontalLength());
        double weight[2][2]={};
        for (std::size_t fi=0;fi<forms_.size();++fi) {
            const auto& f=forms_[fi];
            if (f.spent || f.second || f.unit.state==UnitState::March) continue;
            const bool enemy=f.unit.side==Side::Enemy;
            const auto member=[fi](const std::vector<int>& ids){
                return std::find(ids.begin(),ids.end(),static_cast<int>(fi))!=ids.end();
            };
            if (enemy?!member(x.first):!(member(x.defenders) || member(x.counter) ||
                (DepthEngaged(x) && member(x.depth_defenders)))) continue;
            const double readiness=f.unit.supply*f.unit.cohesion;
            for (const auto& v:hulls_[fi]) {
                if (!v.Operational() || v.holding<0 || v.ammo<=0. || v.isolated_h || v.joining) continue;
                const Vec3 d=v.pos-origin;
                const double reach=x.half_width_m+kSecondEchelonDepthM;
                if (d.x*d.x+d.y*d.y>reach*reach) continue;
                const double offset=(d.x*tangent.x+d.y*tangent.y)*scale;
                const double lateral=std::abs(offset)/std::max(1.,x.half_width_m);
                if (lateral>2.) continue;
                const bool defending=enemy==(x.status==AxisStatus::Counterattacked);
                const bool hidden=v.shelter==Shelter::Woods || v.shelter==Shelter::Town;
                const double position=paths_?(v.blocked?.4:defending && hidden?1.25:1.):1.;
                weight[enemy?1:0][offset<0.?0:1]+=position*readiness*(v.state==HullState::Damaged?.65:1.)*
                    (v.fuel>0.?1.:.5)*std::min(1.,2.-lateral);
            }
        }
        // Compare the share committed on each side of the axis. Total strength
        // already enters ResolveSector, so an army's size cannot earn two bonuses.
        for (int j=0;j<2;++j) {
            const auto share=[&](int side) {
                return (2.+weight[side][j])/(4.+weight[side][0]+weight[side][1]);
            };
            x.pressure[j]=(weight[0][0]+weight[0][1]>0. && weight[1][0]+weight[1][1]>0.)
                ?std::clamp(2.*(share(1)-share(0)),-1.,1.):0.;
        }
    }
    // Each committed division owns one piece of the attack frontage.
    // A cavalry screen covers the whole frontage ahead of those pieces.
    void AssaultSpan(const Formation& f,const Axis& x,double& lo,double& hi) const {
        const int scout=Screen(x);
        int count=0,slot=-1;
        const auto& line=f.unit.side==Side::Enemy?x.first:x.counter;
        for (int index:line) {
            if (index==scout || forms_[static_cast<std::size_t>(index)].spent) continue;
            if (&forms_[static_cast<std::size_t>(index)]==&f) slot=count;
            ++count;
        }
        if (slot<0 || count<2) return;
        const double width=(hi-lo)/count;
        lo+=width*slot;
        hi=lo+width;
    }
    Vec3 MarchGoal(const Formation& f,const Axis& axis,const Hull& v,const airwar::LineOfContact& line) const {
        Vec3 to=AxisPoint(axis,line);
        if (paths_ && f.task==Task::Counter) {
            const auto station=std::clamp(axis.along_m+f.approach*.85*axis.half_width_m,0.,line.Length());
            to=line.PointAt(station)+line.InwardNormal(station)*(line.Offset(station)+900.);
        }
        if (field_cycle_) {
            const double sign=v.enemy?-1.:1.;
            to=to+line.InwardNormal(axis.along_m)*(sign*std::max(0.,2000.-sign*line.DistanceTo(to)));
        }
        const Vec3 delta=to-f.pos;
        const Vec3 dir=delta*(1./std::max(1.,delta.HorizontalLength()));
        const Vec3 cross{-dir.y,dir.x,0.};
        // Separate packets along parallel lanes. Never make a single tail tens
        // of kilometres long by multiplying the entire division's serial.
        const double lane=static_cast<double>((v.slot/40)%7-3)*90.;
        const Vec3 target=to-dir*(100.+35.*(v.slot%40)+1700.*((v.slot/280)%4))+cross*lane;
        if (paths_) return target;
        return v.pos+(target-v.pos)*(1./std::max(1.,f.arrival_h-now_h_));
    }
    Vec3 RearGoal(const Formation& f,const Hull& v,const airwar::LineOfContact& line) const {
        const auto place=line.Place(v.pos);
        const auto inward=line.InwardNormal(place.along_m);
        const double sign=v.enemy?-1.:1.;
        const double depth=place.side*place.distance_m-line.Offset(place.along_m);
        const double space=f.unit.state==UnitState::Dispersed?125.:35.;
        const double distance=1000.*data_->tables.troops.reform_depth_km+space*(v.slot%31);
        return v.pos+inward*(sign*std::max(0.,distance-sign*depth));
    }
