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
        Vec3 At(double fraction) const {return start+(end-start)*std::clamp(fraction,0.,1.);}
        Vec3 Velocity() const {return (end-start)*(1./3600.);}
        void Add(const Hull& v) {
            start+=v.pos;
            const Vec3 to=v.moving?v.leg_end:v.pos;
            end+=to;
            if (!count) low=high=v.pos;
            low.x=std::min({low.x,v.pos.x,to.x});
            low.y=std::min({low.y,v.pos.y,to.y});
            high.x=std::max({high.x,v.pos.x,to.x});
            high.y=std::max({high.y,v.pos.y,to.y});
            ++count;
        }
        void Finish(Vec3 fallback) {
            if (!count) {start=end=fallback;return;}
            start=start*(1./count);
            end=end*(1./count);
        }
    };
    bool Manoeuvre() const {return manoeuvre_;}
    Vec3 VehiclePosition(const Hull& v,double h) const {
        if (!manoeuvre_ || !v.moving || !v.Operational()) return v.pos;
        return v.pos+(v.leg_end-v.pos)*std::clamp(h-now_h_,0.,1.);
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
        if (f.spent) {
            if (f.unit.state==UnitState::Dispersed) return "Dispersed";
            return FormationTrack(i).Velocity().HorizontalLength()>.001?"Withdrawing":"Reforming";
        }
        if (f.unit.state==UnitState::March)
            return f.task==Task::Relief?"Relief column":f.task==Task::Counter?"Reserve moving":"March column";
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
            return f.attack_stopped?"Holding":x.crossing_until_h>=0.?"Crossing":"Advancing";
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
        form_tracks_.assign(forms_.size(),Track{});
        reg_tracks_.assign(regs_.size(),Track{});
        for (const auto& fleet:hulls_) for (const auto& v:fleet) {
            if (!v.Operational()) continue;
            form_tracks_[v.formation].Add(v);
            if (v.reg>=0) reg_tracks_[static_cast<std::size_t>(v.reg)].Add(v);
        }
        for (std::size_t i=0;i<forms_.size();++i) form_tracks_[i].Finish(forms_[i].pos);
        for (std::size_t i=0;i<regs_.size();++i) reg_tracks_[i].Finish(regs_[i].pos);
    }
    void CompleteLegs() {
        for (auto& fleet:hulls_) for (auto& v:fleet) {
            if (!v.Operational() || !v.moving) continue;
            v.fuel=std::max(0.,v.fuel-(v.leg_end-v.pos).Length()/3500.);
            v.pos=v.leg_end;
            v.moving=false;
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
                if (!v.Operational() || v.holding<0 || v.ammo<=0.) continue;
                const Vec3 d=v.pos-origin;
                const double reach=x.half_width_m+kSecondEchelonDepthM;
                if (d.x*d.x+d.y*d.y>reach*reach) continue;
                const double offset=(d.x*tangent.x+d.y*tangent.y)*scale;
                const double lateral=std::abs(offset)/std::max(1.,x.half_width_m);
                if (lateral>2.) continue;
                weight[enemy?1:0][offset<0.?0:1]+=readiness*(v.state==HullState::Damaged?.65:1.)*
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
        const Vec3 to=AxisPoint(axis,line);
        const Vec3 delta=to-f.pos;
        const Vec3 dir=delta*(1./std::max(1.,delta.HorizontalLength()));
        const Vec3 cross{-dir.y,dir.x,0.};
        // Separate packets along parallel lanes. Never make a single tail tens
        // of kilometres long by multiplying the entire division's serial.
        const double lane=static_cast<double>((v.slot/40)%7-3)*90.;
        const Vec3 target=to-dir*(100.+35.*(v.slot%40)+1700.*((v.slot/280)%4))+cross*lane;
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
