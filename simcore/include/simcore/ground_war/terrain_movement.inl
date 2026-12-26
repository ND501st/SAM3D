// Inside GroundWar. Local path estimates are deliberately separate from
// the army commander's reported strength, pace and decision to commit.
public:
    bool TerrainMovement() const {return paths_;}
    bool CombinedArms() const {return combined_;}
private:
    bool combined_=false;
#include "simcore/ground_war/flanks.inl"
private:
    std::shared_ptr<const MarchTerrain> terrain_;
    bool paths_=false;

    // The staff compare two approaches on the map at their reported depth.
    // A counter goes to a shoulder from the rear, then turns toward the tip.
    // An attacker prefers a covered and traversable approach from its own side.
    int PickShoulder(const Axis& x,Side side,Vec3 from,const airwar::LineOfContact& line) const {
        const auto a=static_cast<std::size_t>(&x-axes_.data());
        const double depth=SeenDepth(side,a);
        const auto score=[&](int sign) {
            const double station=std::clamp(x.along_m+sign*.85*x.half_width_m,0.,line.Length());
            const auto direction=line.InwardNormal(station)*(side==Side::Enemy?1.:-1.);
            const auto tip=line.PointAt(station)+line.InwardNormal(station)*depth;
            double value=-.00008*(tip-from).HorizontalLength();
            if (combined_) value+=FlankBias(x,side,sign);
            for (double m:{600.,1500.,3000.}) {
                const auto p=tip-direction*m;
                const auto cover=terrain_->At(p);
                if (cover==Shelter::Woods || cover==Shelter::Town) value+=.75;
                if (cover==Shelter::Marsh) value-=1.;
                if (!terrain_->Dry(p,tip)) value-=1.5;
                if (roads_->DistanceToRoad({p.x,p.y})<900.) value+=.5;
            }
            return value;
        };
        return score(-1)>=score(1)?-1:1;
    }
    // Displace only leading packets. Leave the rest pinning the centre,
    // and preserve the intervals of adjacent attacking regiments.
    double TurnStation(const Formation& f,const Axis& x,const Hull& v,double station,double lo,double hi,unsigned packet=0) const {
        if (!f.approach || v.holding<0 || f.spent || f.attack_stopped) return station;
        const bool counter=f.task==Task::Counter;
        if (combined_ && !counter) {
            const auto mode=f.flank;
            if (mode==Formation::Flank::Hold || x.status!=AxisStatus::Attacking) return station;
            const auto flank=x.along_m+f.approach*.85*x.half_width_m;
            // Only the selected flank's strips turn. Interleaved packets
            // maintain contact in the centre and on the opposite wing.
            if ((f.approach<0?lo>=x.along_m:hi<=x.along_m) ||
                packet%(mode==Formation::Flank::Probe?4u:2u)!=0) return station;
            const double weight=mode==Formation::Flank::Press?.55:mode==Formation::Flank::Secure?.38:.25;
            return station+weight*(std::clamp(flank,lo,hi)-station);
        }
        if (!counter && (x.status!=AxisStatus::Attacking || (v.slot/10)%3!=0)) return station;
        const double weight=counter?.60*std::clamp(x.depth_m/std::max(1.,x.half_width_m),.15,1.):.42;
        const double shoulder=std::clamp(x.along_m+f.approach*.85*x.half_width_m,lo,hi);
        return station+weight*(shoulder-station);
    }
    Vec3 PositionOnLand(Vec3 goal,Vec3 facing,bool seek,bool checkSide,const airwar::LineOfContact& line) const {
        const auto cover=terrain_->At(goal);
        const auto sheltered=[](Shelter c){return c==Shelter::Town || c==Shelter::Woods;};
        const bool wet=cover==Shelter::Water;
        if (!wet && (!seek || sheltered(cover))) return goal;
        Vec3 best=goal;
        const Vec3 across{-facing.y,facing.x,0.};
        bool have=!wet && cover!=Shelter::Marsh;
        const bool guard=checkSide && !line.Empty();
        // Same search pattern for neighbours preserves their spacing.
        for (double radius:{180.,420.,800.,1500.,3000.,6000.,12000.}) {
            if (!wet && radius>800.) break;
            for (auto delta:{facing*(-1.),across,across*(-1.),(across-facing)*.7071,(across+facing)*(-.7071),facing}) {
                const auto p=goal+delta*radius;
                const auto c=terrain_->At(p);
                if (c==Shelter::Water || c==Shelter::Marsh || (have && !sheltered(c))) continue;
                if (guard && line.DistanceTo(goal)*line.DistanceTo(p)<0.) continue;
                if (!wet && !terrain_->Dry(goal,p)) continue;
                if (sheltered(c) || wet) return p;
                best=p;have=true;
            }
        }
        return best;
    }
    bool ColumnReady(std::size_t i) const {
        if (!paths_ || i>=hulls_.size()) return true;
        int assigned=0,assembled=0;
        for (const auto& v:hulls_[i]) if (v.Operational() && (v.holding>=0 || (field_cycle_ && forms_[i].holdings.empty()))) {
            ++assigned;
            if (v.assembled) ++assembled;
        }
        if (field_cycle_ && (!assigned || cycle_[i].cut || !cycle_[i].ready)) return false;
        return assembled*2>=assigned;
    }
    // The sector tables rate the axis as a whole. Account for dispersion
    // within it, without a second attrition roll or exposing it to HQ.
    double LocalPower(std::size_t fi,bool holding) const {
        if (!paths_ || fi>=hulls_.size()) return 1.;
        int n=0;
        double total=0.;
        for (const auto& v:hulls_[fi]) {
            if (!v.Operational() || v.holding<0) continue;
            const bool cover=v.shelter==Shelter::Town || v.shelter==Shelter::Woods;
            total+=(v.isolated_h || v.joining)?0.:v.blocked?.25:!v.assembled?.7:holding && cover?1.12:1.;
            ++n;
        }
        if (field_cycle_) {
            const auto& state=cycle_[fi];
            return (n?total/n:state.cut?0.:1.)*(.5+.5*state.flow)*(.7+.3*state.command);
        }
        return n?total/n:1.;
    }
    void RouteHull(Hull& v,Vec3 goal,Formation& f,MarchTerrain::Routes& cache,bool night,const airwar::LineOfContact& line) {
        const bool column=f.unit.state==UnitState::March;
        const auto plan=terrain_->Plan(v.pos,goal,*roads_,column_,f.observed,night,cache);
        const double remaining=column?std::max(1.,f.arrival_h-now_h_):1.;
        // Successive vehicles in each serial file through the same road
        // junction at different times, then fan out to their own endpoints.
        const double spacing=column && plan.hours>1.?35.*(v.slot%40)/24000.:0.;
        double budget=std::min(1.-spacing,plan.hours/remaining);
        if (field_cycle_) {
            const auto& state=cycle_[v.formation];
            const double fit=std::clamp(f.unit.strength/std::max(.001,f.base_establishment),.0,1.);
            budget=std::min(budget,(.45+.55*fit)*(.4+.6*state.flow)*(.7+.3*state.command));
        }
        const double fuel=std::min(24000.,v.fuel*3500.);
        double elapsed=0.;
        v.leg_end=v.pos;
        v.blocked=plan.blocked;
        for (const auto& step:plan.steps) {
            const auto delta=step.point-v.leg_end;
            double fraction=std::min({1.,(budget-elapsed)/std::max(1e-12,step.hours),
                                      (fuel-v.travel_m)/std::max(.001,step.metres)});
            if (step.crossing>=0) {
                const auto& id=roads_->Crossings()[static_cast<std::size_t>(step.crossing)].id;
                // An unreported air strike only stops a column when it
                // reaches the approach. Replan on the following order.
                if (overlay_.Down(id,0.) && (1.-fraction)*step.metres<=300.) {
                    fraction=std::min(fraction,1.-300./std::max(1.,step.metres));
                    v.blocked=true;
                    if (!f.observed.Down(id,0.)) {f.observed.Cut(id,id,0.);cache.clear();}
                }
            }
            if (fraction<=0.) break;
            Vec3 end=v.leg_end+delta*fraction;
            if (fraction<1. && terrain_->At(end)==Shelter::Water) {
                // Do not park on a deck at the hourly boundary. Stop at
                // the last dry vertex or short of the bank.
                double lo=0.,hi=fraction;
                for (int k=0;k<18;++k) {
                    const double t=.5*(lo+hi);
                    if (terrain_->Dry(v.leg_end,v.leg_end+delta*t)) lo=t;else hi=t;
                }
                fraction=std::max(0.,lo-10./std::max(1.,step.metres));
                end=v.leg_end+delta*fraction;
            }
            if (field_cycle_ && !FriendlyLeg(line,screen_,v.enemy,v.leg_end,end)) {
                v.blocked=true;
                break;
            }
            if (step.metres*fraction>.001) {
                if (elapsed>0.) v.bends.push_back({v.leg_end,elapsed});
                else if (column || f.spent) v.facing=delta*(1./step.metres);
                v.leg_end=end;
                v.travel_m+=step.metres*fraction;
                elapsed+=step.hours*fraction;
                if (step.road) v.road_m+=step.metres*fraction;
                if (step.crossing>=0 && fraction>=1.) v.bridge=true;
            }
            if (fraction<1.) break;
        }
        while (terrain_->At(v.leg_end)==Shelter::Water && v.travel_m>0.) {
            const auto previous=v.bends.empty()?HullBend{v.pos,0.}:v.bends.back();
            const double back=(previous.at-v.leg_end).Length();
            v.travel_m=std::max(0.,v.travel_m-back);
            v.road_m=std::max(0.,v.road_m-back);
            v.leg_end=previous.at;elapsed=previous.fraction;v.bridge=false;
            if (v.bends.empty()) break;
            v.bends.pop_back();
        }
        v.moving=v.travel_m>1.;
        if (v.moving) for (auto& bend:v.bends) bend.fraction/=elapsed;
        else v.bends.clear();
        // A goal can be a hundred metres away across the river but still
        // be hours away by the road. Count only a dry final approach.
        v.assembled=!v.blocked && plan.metres<3000. && terrain_->Dry(v.pos,goal);
    }
