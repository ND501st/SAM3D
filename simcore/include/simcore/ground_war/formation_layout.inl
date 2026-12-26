// Included by GroundWar. The penetration is the part of the front gained
// in sector combat. It is not the whole frontage occupied by the attacker.
// Widths come from the campaign ground files. All spacing is a game estimate.
public:
    bool FactionFrontages() const { return frontages_; }
private:
    bool frontages_=false;
    enum class FrontRole { None, Pact, FollowOn, Cover, Brigade, Noric, Territorial, LineGroup, Camp };
    struct Strip {
        double lo=0.,hi=0.;
        double Width() const {return hi-lo;}
        double At(double t) const {return lo+t*Width();}
        Strip Slice(int slot,int count) const {
            return {At(double(slot)/count),At(double(slot+1)/count)};
        }
        // Shift the entire interval at a boundary. Clipping individual vehicles
        // to a station piles a whole company on a single point.
        Strip Around(double centre,double desired) const {
            const double width=std::min(Width(),desired);
            const double start=std::clamp(centre-.5*width,lo,std::max(lo,hi-width));
            return {start,start+width};
        }
    };
    struct Deployment {
        FrontRole role=FrontRole::None;
        Strip band;
        double setback=0.;
        const Axis* raid=nullptr;
    };
    double FrontageM(const std::string& kind,const std::string& posture,double fallback) const {
        const auto* row=data_->enemy.doctrine.Frontage(kind,posture);
        return row && row->width_km.Mid()>0.?1000.*row->width_km.Mid():fallback;
    }
    Deployment EnemyLayout(std::size_t fi,const Axis* axis,const airwar::LineOfContact& line) const {
        const auto& f=forms_[fi];
        if (!frontages_ || f.unit.side!=Side::Enemy || f.spent || line.Empty()) return {};
        const auto& enemy=data_->enemy;
        const Strip border{0.,line.Length()};
        const auto sector=[&](int id) {
            const auto& s=line.Sector(static_cast<std::size_t>(id));
            return Strip{std::clamp(s.from_m,0.,line.Length()),std::clamp(s.to_m,0.,line.Length())};
        };
        if (f.raid_axis>=0) {
            // Assign stretches in geographic order, including two groups
            // sharing the same sector. These assignments survive a night raid.
            const auto& x=axes_[static_cast<std::size_t>(f.raid_axis)];
            int slot=0,count=0;
            for (const auto& y:axes_) if (y.raid && y.sector==x.sector) {
                if (y.along_m<x.along_m || (y.along_m==x.along_m && y.id<x.id)) ++slot;
                ++count;
            }
            const Strip held=sector(x.sector).Slice(slot,count);
            return {FrontRole::LineGroup,held.Around(x.along_m,FrontageM(f.kind,"defence",held.Width())),
                    0.,x.status==AxisStatus::Attacking?&x:nullptr};
        }
        // Keep the planned order even if two elements are released at
        // different times or the senior commander changes the destination.
        int ordinal=0,total=1;
        bool followOn=false;
        if (f.plan_axis>=0) {
            const auto& second=enemy.plan.axes[static_cast<std::size_t>(f.plan_axis)].second_echelon;
            const auto it=std::find(second.begin(),second.end(),f.unit.id);
            if (it!=second.end()) {
                ordinal=static_cast<int>(it-second.begin());total=static_cast<int>(second.size());
                followOn=true;
            }
        }
        const bool territorial=enemy.faction=="neutral" && f.kind=="regiment";
        if (!axis) {
            if (!f.second || f.pos.HorizontalLength()<1.) return {};
            // Assembly areas at the actual garrison, on its local tangent.
            const double spread=enemy.plan.has_raids?.4*FrontageM(f.kind,"defence",15000.):
                territorial?FrontageM(f.kind,"defence",8000.):.65*FrontageM(f.kind,"attack",12000.);
            return {FrontRole::Camp,Strip{-.5*spread,.5*spread}.Slice(ordinal,total)};
        }
        if (axis->raid) return {};
        const double centre=axis->along_m;
        const double breach=axis->half_width_m*2.;
        const double division=FrontageM("division","attack",breach);
        if (territorial) {
            // The territorial regiments hold the shoulders behind the
            // brigades. Their arrival never squeezes the division out.
            const double width=FrontageM(f.kind,"defence",division*.5);
            const double side=ordinal*2<total?-1.:1.;
            return {FrontRole::Territorial,border.Around(centre+side*.5*(division+width),width),3200.};
        }
        if (followOn) {
            const double width=FrontageM(f.kind,"breakthrough",division);
            return {FrontRole::FollowOn,border.Around(centre,width).Slice(ordinal,total),3600.};
        }
        const int cover=Screen(*axis);
        if (enemy.faction=="neutral") return {FrontRole::Noric,border.Around(centre,division)};
        if (enemy.faction!="nato" && enemy.faction!="warsaw_pact") return {};
        int slot=0,count=0;
        for (int index:axis->first) {
            const auto& other=forms_[static_cast<std::size_t>(index)];
            if (index==cover || other.spent || other.plan_axis<0) continue;
            const auto& first=enemy.plan.axes[static_cast<std::size_t>(other.plan_axis)].first_echelon;
            if (std::find(first.begin(),first.end(),other.unit.id)==first.end()) continue;
            if (index==static_cast<int>(fi)) slot=count;
            ++count;
        }
        count=std::max(1,count);
        const Strip frontage=sector(axis->sector).Around(centre,division*count);
        if (cover==static_cast<int>(fi)) return {FrontRole::Cover,frontage};
        return {enemy.faction=="nato"?FrontRole::Brigade:FrontRole::Pact,
                frontage.Slice(slot,count),cover>=0?1800.:0.};
    }
    static double LayoutFraction(unsigned x) {
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
        return double(x&65535u)/65536.;
    }
    // The same lead regiment intervals are used for U1 stations and hulls.
    Strip RegimentStrip(const Formation& f,int index,Strip band) const {
        if (index<0) return band;
        const auto& reg=regs_[static_cast<std::size_t>(index)];
        if (reg.support) return band;
        int slot=0,count=0;
        for (int j=f.first_regiment;j<f.first_regiment+f.regiment_count;++j) {
            const auto& r=regs_[static_cast<std::size_t>(j)];
            if (r.support || r.first!=reg.first) continue;
            if (j==index) slot=count;
            ++count;
        }
        return count?band.Slice(slot,count):band;
    }
    Vec3 EnemyPlace(const Deployment& order,const Formation& f,const Hull& v,
                    const airwar::LineOfContact& line,Vec3& facing) const {
        const auto role=order.role;
        const auto* reg=v.reg<0?nullptr:&regs_[static_cast<std::size_t>(v.reg)];
        const bool guns=(reg && reg->support) || v.type=="2s1" || v.type=="2s3" || v.type=="bm21" ||
            v.type=="m109" || v.type=="m110" || v.type=="mlrs" || v.type=="mortar_82";
        const bool irregular=role==FrontRole::LineGroup;
        const bool loose=irregular || role==FrontRole::Territorial || role==FrontRole::Cover ||
            (role==FrontRole::Camp && f.kind!="division");
        const unsigned slot=static_cast<unsigned>(v.slot), size=loose?4u:10u;
        const unsigned seed=static_cast<unsigned>(v.formation+1)*2654435761u;
        const unsigned packet=slot/size;
        // Stable packet centres, with the members separated even at low
        // strength. Surviving vehicles do not reshuffle after a casualty.
        const double rank=(double(slot%size)+.15+.7*LayoutFraction(seed+slot+7u))/size-.5;
        const double t=std::fmod(LayoutFraction(seed)+packet*.61803398875,1.);
        const double row=LayoutFraction(seed+packet+31u),jitter=LayoutFraction(seed+slot+173u);
        Strip strip=RegimentStrip(f,v.reg,order.band);
        // Raid with the groups nearest the crossing. The rest retain
        // their original destinations and keep the wider line occupied.
        const double raidPoint=order.raid?(order.raid->along_m-strip.lo)/std::max(1.,strip.Width()):0.;
        const bool raiding=order.raid && std::abs(t-std::clamp(raidPoint,.17,.83))<.17;
        if (raiding) {
            const auto& x=*order.raid;
            strip=Strip{0.,line.Length()}.Around(x.along_m,2.*x.half_width_m);
        }
        const double span=std::min(strip.Width()*.18,loose?340.:650.);
        double along=strip.At(t)+span*(.5-t+rank);
        if (paths_ && !irregular && !guns && f.axis>=0 && (!reg || reg->first))
            along=TurnStation(f,axes_[static_cast<std::size_t>(f.axis)],v,along,strip.lo,strip.hi,packet);
        if (role==FrontRole::Camp) {
            const double base=line.Place(f.pos).along_m;
            facing=line.InwardNormal(base);
            const auto path=line.PointAt(base+100.)-line.PointAt(base-100.);
            const auto tangent=path*(1./std::max(1.,path.HorizontalLength()));
            return f.pos+tangent*along+facing*((row-.5)*4800.+400.*(jitter-.5));
        }
        double back=order.setback;
        if (irregular) {
            back+=(raiding?300.:900.)+row*(raiding?1100.:3900.)+(guns?1200.:0.);
        } else if (role==FrontRole::Territorial) {
            back+=1500.*row+(guns?1800.:0.);
        } else if (v.holding<0) {
            back+=11500.+2700.*row;
        } else if (guns) {
            back+=7800.+3000.*row;
        } else if (reg && !reg->first) {
            back+=4400.+2600.*row;
        } else if (role==FrontRole::Cover) {
            back+=300.+900.*row;
        } else if (role==FrontRole::Brigade) {
            // Alternate forward and supporting packets in each brigade.
            back+=550.+1450.*row+1350.*(packet%2u);
        } else if (role==FrontRole::Noric) {
            // Two brigades, with the outer flanks set back from the road.
            back+=500.+1800.*row+2600.*std::abs((along-order.band.lo)/std::max(1.,order.band.Width())-.5);
        } else {
            // Staggered leading regiment packets and a trailing section.
            back+=400.+900.*row+1050.*(packet%3u)+500.*std::abs(rank);
        }
        back+=210.*jitter;
        if (f.attack_stopped) back+=kFirstEchelonDepthM;
        facing=line.InwardNormal(along);
        const Vec3 point=line.PointAt(along);
        Vec3 goal=point+facing*(line.Offset(along)-back);
        // At a bend the closest segment can change. Do not issue a goal
        // across another segment of the contact line.
        const double across=line.DistanceTo(goal);
        if (across>0.) goal=goal-line.InwardNormal(line.Place(goal).along_m)*(across+back);
        return goal;
    }
public:
    struct FrontAssignment {const char* name=nullptr;double width_m=0.;};
    // Objective review labels the ordered frontage separately from actual
    // positions. A unit may still be marching or have immobilised vehicles.
    FrontAssignment Assignment(std::size_t fi,const airwar::LineOfContact& line) const {
        const auto& f=forms_[fi];
        const int a=f.unit.state==UnitState::March?f.task_axis:f.axis;
        const auto order=EnemyLayout(fi,a<0?nullptr:&axes_[static_cast<std::size_t>(a)],line);
        const auto width=order.band.Width();
        switch (order.role) {
        case FrontRole::Pact: return {"Regiments in echelon",width};
        case FrontRole::FollowOn: return {"Follow-on echelon",width};
        case FrontRole::Cover: return {"Cavalry screen",width};
        case FrontRole::Brigade: return {"Brigades in depth",width};
        case FrontRole::Noric: return {"Two brigades forward",width};
        case FrontRole::Territorial: return {"Territorial flank guard",width};
        case FrontRole::LineGroup: return {order.raid?"Line groups with raiding party":"Dispersed line groups",width};
        case FrontRole::Camp: return {"Reserve assembly area",width};
        default: return {};
        }
    }
