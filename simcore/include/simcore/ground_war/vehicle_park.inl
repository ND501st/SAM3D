// Included in GroundWar. The aggregate combat tables still compute attrition.
// Whole vehicles reconcile to each holding, never a second source of losses.
private:
    std::vector<std::vector<Hull>> hulls_;
    std::size_t replacements_=0;
    void Muster(std::size_t fi) {
        auto& fleet=hulls_[fi];
        const auto& f=forms_[fi];
        const auto& tree=OobOf(f.unit.side);
        for (const auto& u:tree.units) {
            if (!InTree(tree,u,f.unit.id,f.unit.side,fi)) continue;
            for (const auto& item:u.equipment) {
                Hull v;
                v.formation=fi;v.type=item.first;v.owner=u.id;v.enemy=f.unit.side==Side::Enemy;
                for (std::size_t k=0;k<f.holdings.size();++k)
                    if (data_->tables.weights[f.holdings[k].weight].first==v.type) v.holding=static_cast<int>(k);
                // Dedicated air defence equipment already belongs to theatre sites.
                if (v.holding<0 && v.type.find("truck")==std::string::npos && v.type!="uaz469") continue;
                for (int j=0;j<f.regiment_count;++j) {
                    const int index=f.first_regiment+j;
                    const auto& reg=regs_[static_cast<std::size_t>(index)];
                    if (tree.Under(u.id,reg.id)) {v.reg=index;v.regiment=reg.id;break;}
                }
                for (int j=0;j<item.second;++j) {
                    v.id=std::string(v.enemy?"gv/enemy/":"gv/own/")+u.id+"/"+v.type+"/"+std::to_string(j+1);
                    v.slot=static_cast<int>(fleet.size());
                    fleet.push_back(v);
                }
            }
        }
    }
    void Reconcile(std::size_t fi) {
        const auto& f=forms_[fi];
        auto& fleet=hulls_[fi];
        for (std::size_t k=0;k<f.holdings.size();++k) {
            const auto& stock=f.holdings[k];
            int need=static_cast<int>(std::lround(stock.count));
            int repair=static_cast<int>(std::lround(stock.repair));
            int model=-1;
            for (std::size_t j=0;j<fleet.size();++j) {
                const auto& v=fleet[j];
                if (v.holding!=static_cast<int>(k)) continue;
                model=static_cast<int>(j);
                if (v.Operational()) --need;
                else if (v.state==HullState::Workshop && !v.direct) --repair;
            }
            if (model<0) continue;
            // A cut-off workshop can neither send its vehicle home nor
            // justify a free replacement. Only release paid overhaul jobs.
            for (auto& v:fleet) {
                if (need<=0 || (field_cycle_ && repair>=0)) break;
                if (v.holding!=static_cast<int>(k) || v.direct || v.state!=HullState::Workshop || v.isolated_h) continue;
                v.state=HullState::Ready;v.changed=now_h_;v.cause="Returned from overhaul";
                --need;++repair;
            }
            // If only the holding's rounding changed, keep any excess
            // isolated workshop job in place until it can be accounted for.
            if (field_cycle_ && repair<0 && need>0) need=std::max(0,need+repair);
            // Whole reinforcements get a new serial. The old wreck stays on the map.
            const int arrivals=need;
            while (need>0) {
                if (local_relief_) {
                    // A division may have several regiments equipped alike.
                    // Restore an actual vacant slot instead of cloning the
                    // last regiment in the roster on every reinforcement.
                    std::map<int,int> vacancies;
                    for (const auto& slot:fleet) if (slot.holding==static_cast<int>(k)) {
                        if (slot.id.find("gv/replacement/")!=0) ++vacancies[slot.reg];
                        if (slot.state!=HullState::Lost) --vacancies[slot.reg];
                    }
                    int deficit=0;
                    for (std::size_t j=0;j<fleet.size();++j) {
                        const auto& slot=fleet[j];
                        if (slot.holding==static_cast<int>(k) && vacancies[slot.reg]>deficit) {
                            deficit=vacancies[slot.reg];model=static_cast<int>(j);
                        }
                    }
                }
                Hull v=fleet[static_cast<std::size_t>(model)];
                v.id="gv/replacement/"+std::to_string(++replacements_);
                v.slot=static_cast<int>(fleet.size());v.state=HullState::Ready;v.direct=false;
                v.changed=now_h_;v.attacker.clear();v.cause="Reinforcement";v.ammo=v.fuel=100.;
                if (field_cycle_) {
                    v.moving=false;v.abandoned=false;v.isolated_h=0;v.assembled=false;
                    v.ground_ready_h=v.aa_ready_h=0.;v.joining=true;
                    v.pocket=PocketAction::None;
                    v.travel_m=v.road_m=0.;v.blocked=v.bridge=false;
                    v.pos=AssemblySlot(fi,v);
                } else if (frontages_ && v.enemy) {
                    // A replacement joins behind the model hull, never on its wreck.
                    const Vec3 across{-v.facing.y,v.facing.x,0.};
                    v.pos=v.pos-v.facing*(90.+40.*((arrivals-need)/11))+across*(40.*((arrivals-need)%11-5));
                    v.moving=false;
                }
                if (paths_) {
                    v.pos=PositionOnLand(v.pos,v.facing,false,false,airwar::LineOfContact{});
                    v.shelter=terrain_->At(v.pos);v.bends.clear();v.moving=false;
                }
                fleet.push_back(v);--need;
            }
            if (need>=0 || fleet.empty()) continue;
            // Rotate the starting slot so all regiments share aggregate attrition.
            const auto offset=(static_cast<std::size_t>(now_h_)*71+fi*17+k*13)%fleet.size();
            for (std::size_t j=0;need<0 && j<fleet.size();++j) {
                auto& v=fleet[(offset+j)%fleet.size()];
                if (v.holding!=static_cast<int>(k) || !v.Operational()) continue;
                v.state=repair>0?HullState::Workshop:HullState::Lost;
                if (repair>0) --repair;
                v.moving=false;v.changed=now_h_;v.direct=false;v.attacker.clear();
                if (local_relief_) v.pocket=PocketAction::None;
                v.cause="Formation attrition · individual cause unknown";++need;
            }
        }
    }
    bool dispersed_=true;
    // Use the same sector and echelon assignments as AssignStations at both U0 and U1.
    // No random stream or level-of-detail dependent choice of positions.
    bool CombatPlace(const Formation& f,const Axis* axis,const airwar::LineOfContact& line,
                     const Hull& v,Vec3& goal,Vec3& facing) const {
        if (!dispersed_ || line.Empty() || f.spent || f.unit.state==UnitState::Reforming) return false;
        const bool counter=manoeuvre_ && f.task==Task::Counter && axis;
        const bool defending=!v.enemy && f.first_sector>=0 && !counter;
        if (!defending && !axis) return false;
        double lo=defending?line.Sector(static_cast<std::size_t>(f.first_sector)).from_m:axis->along_m-axis->half_width_m;
        double hi=defending?line.Sector(static_cast<std::size_t>(f.last_sector)).to_m:axis->along_m+axis->half_width_m;
        if (manoeuvre_ && !defending && axis) AssaultSpan(f,*axis,lo,hi);
        const Regiment* reg=v.reg>=0?&regs_[static_cast<std::size_t>(v.reg)]:nullptr;
        if (reg && reg->relief_for>=0) return false;
        if (reg && reg->first) {
            int ordinal=0, count=0;
            for (int j=f.first_regiment;j<f.first_regiment+f.regiment_count;++j)
                if (regs_[static_cast<std::size_t>(j)].first) {++count;if (j<v.reg) ++ordinal;}
            const double width=(hi-lo)/std::max(1,count);
            lo+=ordinal*width;hi=lo+width;
        }
        // Stable blocks of ten. Separate the small groups within each assigned sector.
        const unsigned slot=static_cast<unsigned>(v.slot);
        const unsigned seed=static_cast<unsigned>(v.formation+1)*2654435761u;
        const auto fraction=[](unsigned x) {
            x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
            return double(x&65535u)/65536.;
        };
        const unsigned group=slot/10u;
        const double centre=std::fmod(fraction(seed)+group*.61803398875,1.);
        const double span=std::min(500.,(hi-lo)*.15);
        double station=std::clamp(lo+span*.5+centre*(hi-lo-span)+
            ((slot%10u)+.2+.6*fraction(seed+slot+7u)-5.)*.1*span,0.,line.Length());
        if (paths_ && counter) station=TurnStation(f,*axis,v,station,lo,hi);
        const bool rear=f.second || f.role==DeployRole::SecondEchelon || (reg && !reg->first);
        const bool guns=(reg && reg->support) || f.role==DeployRole::Support ||
            v.type=="d30" || v.type=="bm21" || v.type=="2s1" || v.type=="2s3" ||
            v.type=="m109" || v.type=="m110" || v.type=="mlrs";
        const double band=v.holding<0?.74:guns?.49:rear?.27:0.;
        const double back=band*kSecondEchelonDepthM+kFirstEchelonDepthM*
            (.08+.76*fraction(seed+group+31u)+.14*fraction(seed+slot+173u));
        const double edge=defending || (manoeuvre_ && axis && axis->shaped)?line.Offset(station):axis->depth_m;
        facing=line.InwardNormal(station)*(v.enemy?1.:-1.);
        double spacing=back;
        if (manoeuvre_ && axis && !axis->raid) {
            const bool screen=v.enemy && Screen(*axis)==static_cast<int>(v.formation);
            if (screen && !guns && v.holding>=0) spacing*=.45;
            else if (v.enemy && Screen(*axis)>=0) spacing+=1300.;
            // A deployed assault group has a leading section and trailing
            // sections on either side. Behind, support remains in depth.
            if (!rear && !guns && v.holding>=0 && f.unit.posture==Posture::Attack)
                spacing+=65.*std::abs(static_cast<double>(slot%10u)-4.5);
            if (f.attack_stopped) spacing+=kFirstEchelonDepthM;
        }
        goal=line.PointAt(station)+line.InwardNormal(station)*edge-facing*spacing;
        return true;
    }
    void DeployFleet(std::size_t fi,const airwar::LineOfContact& line,bool initial) {
        auto& f=forms_[fi];
        const bool ours=f.unit.side==Side::Ours;
        const Axis* axis=nullptr;
        for (const auto& x:axes_) {
            const auto& members=ours?x.defenders:x.first;
            if (std::find(members.begin(),members.end(),static_cast<int>(fi))!=members.end() &&
                !(x.raid && x.status==AxisStatus::Waiting)) {axis=&x;break;}
        }
        if (dispersed_) {
            const int assigned=ours?f.task_axis:f.axis;
            if (assigned>=0 && static_cast<std::size_t>(assigned)<axes_.size()) {
                const auto& x=axes_[static_cast<std::size_t>(assigned)];
                if (!x.raid || x.status!=AxisStatus::Waiting) axis=&x;
            }
        }
        const bool column=f.unit.state==UnitState::March;
        if (frontages_ && !ours && column && f.task_axis>=0) axis=&axes_[static_cast<std::size_t>(f.task_axis)];
        if (manoeuvre_ && !column && !f.spent && f.task==Task::None && !ours && f.axis<0 && f.raid_axis<0)
            axis=nullptr;
        const auto layout=EnemyLayout(fi,axis,line);
        MarchTerrain::Routes cache;
        const bool night=paths_ && env_ && env_->theatre && NightAt(*env_,now_h_);
        if (paths_) {
            if (combined_ && !ours) ReviewFlank(fi,axis,layout.role,line);
            else if (axis && !axis->raid && !ours && !f.approach && !line.Empty())
                f.approach=PickShoulder(*axis,Side::Enemy,f.pos,line);
            // An observed cut is rechecked at the next ground tick.
            auto& known=f.observed.entries;
            known.erase(std::remove_if(known.begin(),known.end(),[&](const auto& entry){
                return !overlay_.Down(entry.crossing,0.);
            }),known.end());
        }
        for (auto& v:hulls_[fi]) {
            if (!v.Operational()) continue;
            Vec3 base=f.pos;
            Vec3 depth{1.,0.,0.};
            const int slot=v.slot;
            if (axis && !line.Empty() && !column && !f.spent) {
                depth=line.InwardNormal(axis->along_m);
                base=line.PointAt(axis->along_m)+depth*axis->depth_m;
                if (!ours) depth=depth*(-1.);
                base=base+depth*((ours?600.:0.)+(v.holding<0?2800.:0.));
            } else if (v.reg>=0 && f.level==UnitLevel::U1 && !column) {
                const auto& r=regs_[static_cast<std::size_t>(v.reg)];
                if (r.pos.HorizontalLength()>1.) base=r.pos;
            }
            const Vec3 along{-depth.y,depth.x,0.};
            auto goal=column?base-depth*(35.*slot):
                base+along*((slot%31-15)*45.+(fi%5)*7.)+depth*((slot/31)*65.+(fi%7)*7.);
            if (AtAssembly(fi)) goal=AssemblySlot(fi,v);
            else if (manoeuvre_ && f.spent && !line.Empty()) goal=RearGoal(f,v,line);
            else if (layout.role!=FrontRole::None) {
                goal=EnemyPlace(layout,f,v,line,v.facing);
                if (column && !paths_) goal=v.pos+(goal-v.pos)*(1./std::max(1.,f.arrival_h-now_h_));
            }
            else if (manoeuvre_ && column && axis && !line.Empty()) goal=MarchGoal(f,*axis,v,line);
            else if (!column) CombatPlace(f,axis,line,v,goal,v.facing);
            if (!initial && axis && !column && v.holding>=0 &&
                (axis->status==AxisStatus::Attacking || axis->status==AxisStatus::Counterattacked))
                v.ammo=std::max(0.,v.ammo-2.);
            if (paths_) {
                v.bends.clear();v.road_m=v.travel_m=0.;v.bridge=v.blocked=v.moving=false;
                if (local_relief_) goal=LocalGoal(v,goal);
                const bool inside=local_relief_ && v.pocket==PocketAction::Gathering;
                if (field_cycle_ && v.isolated_h>0 && !inside) {v.assembled=false;v.blocked=true;continue;}
                goal=PositionOnLand(goal,v.facing,!column && !f.spent && !AtAssembly(fi) && !inside,!column && axis,line);
                if (field_cycle_ && !AtAssembly(fi) && !inside) {
                    // Keep the receiving end of a moving relief on the
                    // friendly bank as the line changes during the march.
                    const double sign=v.enemy?-1.:1.;
                    const double behind=column?3200.:450.;
                    const double gap=behind-sign*line.DistanceTo(goal);
                    if (gap>0.) {
                        const auto normal=line.InwardNormal(line.Place(goal).along_m);
                        goal=PositionOnLand(goal+normal*(sign*gap),v.facing,false,true,line);
                    }
                }
                if (initial) v.pos=goal;
                v.shelter=terrain_->At(v.pos);
                v.assembled=(goal-v.pos).HorizontalLength()<3000.;
                if (!initial && v.fuel>0. && (goal-v.pos).Length()>1.) RouteHull(v,goal,f,cache,night,line);
                if (v.assembled) v.joining=false;
                continue;
            }
            const double dist=(goal-v.pos).Length();
            v.moving=!initial && dist>1. && v.fuel>0.;
            if (initial) v.pos=goal;
            else if (v.moving) {
                const double travel=std::min({dist,24000.,v.fuel*3500.});
                if (manoeuvre_) {
                    v.leg_end=v.pos+(goal-v.pos)*(travel/dist);
                    if (column || f.spent) v.facing=(goal-v.pos)*(1./dist);
                    continue;
                }
                v.pos=v.pos+(goal-v.pos)*(travel/dist);
                v.fuel=std::max(0.,v.fuel-travel/3500.);
            }
        }
    }
public:
    void StartVehicles(const airwar::LineOfContact& line,bool dispersed=true,bool manoeuvre=false,bool frontages=true,bool paths=false,bool combined=false,
                       const airwar::TheatreDef* field_theatre=nullptr,bool local_relief=false) {
        if (!hulls_.empty()) return;
        dispersed_=dispersed;
        manoeuvre_=manoeuvre && dispersed;
        frontages_=manoeuvre_ && frontages;
        paths_=frontages_ && paths && terrain_ && roads_;
        combined_=paths_ && combined;
        hulls_.resize(forms_.size());
        for (std::size_t i=0;i<forms_.size();++i) {
            Muster(i);DeployFleet(i,line,true);Reconcile(i);
        }
        if (manoeuvre_) UpdateTracks();
        if (combined_ && field_theatre) StartCycle(line,*field_theatre);
        if (field_cycle_ && local_relief) StartLocalRelief();
    }
    const std::vector<std::vector<Hull>>& MotorPool() const {return hulls_;}
    const Hull* NearestHull(std::size_t fi,const Vec3& at,double limit,double h=-1.) const {
        if (fi>=hulls_.size()) return nullptr;
        if (manoeuvre_ && fi<form_tracks_.size() && !form_tracks_[fi].InRange(at,limit)) return nullptr;
        const Hull* result=nullptr;
        for (const auto& v:hulls_[fi]) {
            if (!v.Operational()) continue;
            const auto d=(VehiclePosition(v,h)-at).Length();
            if (d<limit) {limit=d;result=&v;}
        }
        return result;
    }
    // One response from the local screen per committed pass. A convoy
    // cannot multiply its odds by the number of hulls or rendering frames.
    VehicleFire DefendPass(Side defender,const Vec3& at,double h,double visibility,bool rotary,std::uint64_t pass) {
        VehicleFire shot;
        if (!combined_ || at.z<=0. || at.z>2700. || visibility<=0.) return shot;
        Hull* gun=nullptr;
        double best=0.;
        for (std::size_t i=0;i<hulls_.size();++i) {
            const auto& f=forms_[i];
            if (f.unit.side!=defender || f.spent || !form_tracks_[i].InRange(at,2700.)) continue;
            for (auto& v:hulls_[i]) {
                const auto from=VehiclePosition(v,h);
                const double value=VehicleFire::Quality(v,(from-at).Length(),visibility,h);
                if (value<=best) continue;
                best=value;gun=&v;shot.from=from;
            }
        }
        if (!gun) return shot;
        gun->ammo-=3.;gun->aa_ready_h=h+1./60.;
        shot.shooter=gun->id;shot.type=gun->type;shot.mount=VehicleFire::Fit(gun->type);
        shot.effect=VehicleFire::Resolve(best,rotary,root_.Fork(pass^0xBF6F1A5CAull).Uniform());
        return shot;
    }
    bool StrikeHull(const std::string& id,double h,const std::string& by,const std::string& weapon,double draw,const Vec3* impact=nullptr) {
        for (auto& fleet:hulls_) for (auto& v:fleet) {
            if (v.id!=id || !v.Operational()) continue;
            auto& f=forms_[v.formation];
            if (impact) {
                v.pos=*impact;
                if (paths_) {v.bends.clear();v.moving=false;v.shelter=terrain_->At(v.pos);}
            }
            v.attacker=by;v.cause=weapon;v.direct=true;v.changed=h;
            if (draw<.30 && v.state==HullState::Ready) {
                v.state=HullState::Damaged;
                if (manoeuvre_ && impact) UpdateTracks();
                return true;
            }
            if (manoeuvre_ && !impact) v.pos=VehiclePosition(v,h);
            if (paths_) {v.bends.clear();v.shelter=terrain_->At(v.pos);}
            v.state=draw<.65?HullState::Disabled:HullState::Lost;
            if (local_relief_) v.pocket=PocketAction::None;
            v.moving=false;
            if (v.holding>=0) {
                auto& hd=f.holdings[static_cast<std::size_t>(v.holding)];
                const double before=f.unit.strength;
                hd.count=std::max(0.,hd.count-1.);
                if (hd.tank) ++f.tanks_lost;
                f.unit.strength=Strength(f);
                f.lost_air+=std::max(0.,before-f.unit.strength);
                if (combined_ && f.unit.side==Side::Ours) {
                    for (const auto& tie:ties_) if (tie.formation==static_cast<int>(v.formation) &&
                        (tie.regiment<0 || tie.regiment==v.reg)) {
                        SitStruck(v.formation,tie,std::max(0.,before-f.unit.strength),h,v.pos);
                        break;
                    }
                }
                ++strength_version_;
                if (!f.spent) WakeAfterReaction(f.cmdr,h,0xA1B0000ull+v.formation);
            }
            if (local_relief_) {CountAssembly(v.formation);TallyRegiments(v.formation);}
            if (manoeuvre_) UpdateTracks();
            return true;
        }
        return false;
    }
    double FleetReadiness(std::size_t fi) const {
        if (fi>=hulls_.size()) return 1.;
        double total=0.,ready=0.;
        for (const auto& v:hulls_[fi]) {
            // A disabled weighted combat vehicle is already absent from strength.
            if (!v.Operational() && v.holding>=0) continue;
            ++total;
            if (v.Operational() && v.fuel>0. && v.ammo>0.) ready+=v.state==HullState::Damaged?.65:1.;
        }
        return total>0.?ready/total:1.;
    }
    template<class Issue>
    void ServiceVehicles(double h,Issue issue) {
        bool recovered=false;
        for (auto& fleet:hulls_) for (auto& v:fleet) {
            auto& f=forms_[v.formation];
            if ((f.spent && !field_cycle_) || v.isolated_h || v.abandoned ||
                f.unit.supply<.25 || v.state==HullState::Lost) continue;
            if (field_cycle_ && (!CanService(v,h) || (f.spent && !cycle_[v.formation].gathered && !v.Operational()))) continue;
            if (v.Operational() && v.fuel<30. && issue(v,airwar::DieselL)) v.fuel=100.;
            if (v.Operational() && v.ammo<30. && issue(v,airwar::Stores)) v.ammo=100.;
            if (!v.direct || h-v.changed<4.) continue;
            if (v.state==HullState::Disabled) {
                v.state=HullState::Workshop;v.changed=h;v.cause="Recovery";continue;
            }
            if (v.state==HullState::Workshop && h-v.changed<12.) continue;
            if (!issue(v,airwar::Parts)) continue;
            if (v.state==HullState::Workshop && v.holding>=0) {
                auto& hd=f.holdings[static_cast<std::size_t>(v.holding)];
                hd.count+=1.;if (hd.tank) ++f.tanks_returned;
                f.unit.strength=Strength(f);++strength_version_;
            }
            recovered=recovered || !v.Operational();
            v.state=HullState::Ready;v.changed=h;v.cause="Repaired";v.direct=false;v.attacker.clear();
        }
        if (manoeuvre_ && recovered) UpdateTracks();
    }
