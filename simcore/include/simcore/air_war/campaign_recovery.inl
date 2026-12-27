// Included in AirCampaign. Local fallbacks take effect without a call to HQ.
// Dispatch is separate. Each post must receive its own copy of the order.
    std::vector<EquipmentMove> equipment_moves_;
    std::map<std::string,BatteryDuty> duties_;
    bool RecoveryOn() const {
        return moves_on_ && data_.adaptive_defence && data_.defence_recovery && !data_.theatre.stores.empty();
    }
    int EquipmentOwner(const std::string& id) const {
        const auto slash=id.find('/');
        const int original=data_.theatre.IndexOf(id.substr(0,slash));
        if (slash==std::string::npos || equipment_moves_.empty()) return original;
        for (auto it=equipment_moves_.rbegin();it!=equipment_moves_.rend();++it) {
            if (it->cargo.id!=id) continue;
            if (it->stage!=EquipmentMove::Delivered) return -1;
            for (auto index:{it->to,it->from})
                for (const auto& part:truth_[index].equipment.parts) if (part.id==id) return static_cast<int>(index);
            return -1;
        }
        return original;
    }
    bool RotationReachable(const ObjectState& st) const {
        const auto& lines=flights_.Lines();
        const auto post=lines.Enabled()?lines.Headquarters(now_h_):std::string("javor_cp");
        const auto cp=data_.theatre.IndexOf(post);
        if (cp<0) return false;
        const auto& hq=truth_[static_cast<std::size_t>(cp)];
        return !hq.overrun && hq.function>.05 && !hq.march &&
               lines.Route(hq.pos,st.pos,now_h_,true).by!=command::Bearer::Out;
    }
    bool OnTransfer(std::size_t i,bool allowSplit=false) const {
        return std::any_of(equipment_moves_.begin(),equipment_moves_.end(),[&](const EquipmentMove& m) {
            if (!m.Active()) return false;
            if (m.from==i && allowSplit && m.stage==EquipmentMove::Moving &&
                now_h_>=m.road.depart_h && truth_[i].equipment.SearchDetachment()) return false;
            return m.from==i || m.to==i;
        });
    }
    bool ExchangeSite(std::size_t i) const {
        const auto& ob=data_.theatre.objects[i];
        const auto& st=truth_[i];
        return !ob.player && !ob.decoy && st.equipment.Detailed() && !st.overrun && st.assessed_function>.05 &&
               !st.march && st.travelling_until_h<=now_h_ && st.equipment.Linked() && !flights_.Supporting(st.equipment);
    }
    // The small national reserve is for failed capabilities. A retained
    // backup can cover a gap. An idle local reserve takes precedence.
    static bool DepotGap(const FireUnit& eq,const FireEquipment& gap) {
        if (!BatteryDuty::Needs(eq,gap) || gap.capacity!=0) return false;
        if (gap.model=="ural_truck" && gap.role=="tow")
            return eq.Count("tow",true)<eq.Count("gun",true);
        return eq.Count(gap.role,true)==0;
    }
    void RequestSpares(int hour,const ObjectState& hq,const command::AirLines& lines) {
        if (hour%2) return;
        // Local releases and requests are matched by identity and model, never
        // just by the broad role, parent type, weapon family or ammunition count.
        EquipmentMove selected;
        double best=-1.;
        for (std::size_t i=0;i<truth_.size();++i) {
            const auto& target=truth_[i];
            const auto& eq=target.equipment;
            if (!eq.Detailed() || !ExchangeSite(i) || OnTransfer(i) ||
                eq.Working()==static_cast<int>(eq.parts.size())) continue;
            for (std::size_t k=0;k<eq.parts.size();++k) {
                const auto& gap=eq.parts[k];
                if (!BatteryDuty::Needs(eq,gap) ||
                    (!watch_.confirmed.count(gap.id) && !watch_.service_returns.count(gap.id))) continue;
                const auto accept=lines.Route(hq.pos,target.pos,now_h_,true);
                if (accept.by==command::Bearer::Out) continue;
                const auto& rear=supply_.Rear();
                if (rear.LimitedSpares() && DepotGap(eq,gap)) {
                    const auto key="unit_"+gap.model;
                    for (const auto& depot:rear.BatteryStores()) {
                        const auto j=depot.first;
                        const auto& store=truth_[j];
                        if (rear.Spares(j,key)<1 || OnTransfer(j) || store.overrun || store.function<=.3 ||
                            !rear.Node(j).active || !rear.Node(j).stock[DieselL] || BehindFront(store.pos)<=0.) continue;
                        const auto release=lines.Route(hq.pos,store.pos,now_h_,true);
                        if (release.by==command::Bearer::Out) continue;
                        const double score=4.+1./(1.+Dist2d(store.pos,target.pos)/50000.);
                        if (score<=best) continue;
                        best=score;
                        selected.from=j;selected.to=i;selected.destination=k;
                        selected.request=gap.id;selected.depot_item=key;
                        selected.release={release,now_h_,hq.id};
                        selected.accept={accept,now_h_,hq.id};
                        selected.road.from=store.pos;selected.road.to=target.pos;
                    }
                }
                for (std::size_t j=0;j<truth_.size();++j) {
                    const auto& donor=truth_[j];
                    const auto& gear=donor.equipment;
                    if (j==i || !ExchangeSite(j) || OnTransfer(j)) continue;
                    for (std::size_t n=0;n<gear.parts.size();++n) {
                        const auto& spare=gear.parts[n];
                        if (!BatteryDuty::Match(gear,spare,eq,gap)) continue;
                        if (spare.reserve && !watch_.damaged_sites.count(donor.id) &&
                            std::none_of(gear.parts.begin(),gear.parts.end(),[&](const auto& p){
                                return p.disabled && watch_.service_returns.count(p.id);
                            })) continue;
                        const Vec3 pos=gear.Place(donor.pos,n);
                        const auto release=lines.Route(hq.pos,pos,now_h_,true);
                        if (release.by==command::Bearer::Out || BehindFront(pos)<=0.) continue;
                        const double score=(spare.reserve?3.:1.)+(eq.Count(gap.role,true)==0?2.:0.)+
                                           1./(1.+Dist2d(pos,target.pos)/50000.);
                        if (score<=best) continue;
                        best=score;
                        selected.depot_item.clear();
                        selected.from=j;selected.source=n;selected.to=i;selected.destination=k;
                        selected.request=gap.id;
                        selected.release={release,now_h_,hq.id};
                        selected.accept={accept,now_h_,hq.id};
                        selected.road.from=pos;selected.road.to=target.pos;
                    }
                }
            }
        }
        if (best<0.) return;
        const auto& source=truth_[selected.from];
        const auto offered=selected.depot_item.empty()?source.equipment.parts[selected.source].id:
                           selected.depot_item+" from "+source.id;
        WatchNews(truth_[selected.to],"Replacement requested",
            selected.request+" · offered "+offered+" · awaiting both posts");
        equipment_moves_.push_back(std::move(selected));
    }
    bool ReleaseEquipment(EquipmentMove& m) {
        const auto& lines=flights_.Lines();
        const auto post=lines.Enabled()?lines.Headquarters(now_h_):std::string("javor_cp");
        auto& src=truth_[m.from];
        const auto& dst=truth_[m.to];
        auto& trip=m.road;
        const bool depot=!m.depot_item.empty();
        const auto& gap=dst.equipment.parts[m.destination];
        if (!DefenceWatch::Received(m.release,lines,post,now_h_) ||
            !DefenceWatch::Received(m.accept,lines,post,now_h_) || !RotationReachable(dst) ||
            !ExchangeSite(m.to) || gap.id!=m.request || Dist2d(trip.to,dst.pos)>1.) return false;
        if (depot) {
            if (!DepotGap(dst.equipment,gap) || m.depot_item!="unit_"+gap.model ||
                src.overrun || src.function<=.3 || Dist2d(trip.from,src.pos)>1.) return false;
        } else if (!ExchangeSite(m.from) ||
                   !BatteryDuty::Match(src.equipment,src.equipment.parts[m.source],dst.equipment,gap) ||
                   Dist2d(trip.from,src.equipment.Place(src.pos,m.source))>1.) return false;
        // Use the campaign road service. Loads without an independent class
        // travel under the first available ground transport profile.
        if (move_rules_.classes.empty()) return false;
        trip.cls=std::max(0,OrderedClass(depot?m.to:m.from));
        const auto& def=move_rules_.classes[static_cast<std::size_t>(trip.cls)];
        trip.start_h=now_h_;
        trip.depart_h=now_h_+std::min(1.,def.pack_h);
        trip.to=dst.equipment.Place(dst.pos,m.destination);
        trip.AddPoint(trip.from);
        trip.arrive_h=trip.depart_h+MarchHours(trip.cls,trip.from,trip.to,trip.depart_h,trip);
        trip.AddPoint(trip.to);
        if (trip.arrive_h<trip.depart_h) return false;
        trip.ready_h=trip.arrive_h+def.checks_h;
        const int fuel=std::max(1,static_cast<int>(std::ceil((trip.road_km+trip.cross_km)*2.)));
        auto& rear=supply_.Rear();
        if (depot) {
            if (!rear.IssueUnit(m.from,m.depot_item,fuel,truth_)) return false;
            const auto& bin=rear.BatteryStores().at(m.from).at(m.depot_item);
            m.cargo.model=gap.model;
            m.cargo.role=gap.role;
            m.cargo.id=src.id+"/"+gap.model+"/"+std::to_string(bin.issued);
            m.stage=EquipmentMove::Moving;
            WatchNews(src,"Reserve component issued",m.cargo.id+" · "+
                std::to_string(rear.Remaining(m.depot_item))+" remaining nationally");
        } else {
            if (!rear.PayTransfer(m.from,fuel) && !rear.PayTransfer(m.to,fuel)) return false;
            m.Depart(src);
        }
        WatchNews(src,"Equipment dispatched",m.cargo.id+" to "+dst.id+" · "+
            std::to_string(m.cargo.loaded)+" loaded · "+std::to_string(fuel)+" L transport allocation");
        return true;
    }
    void FinishEquipment(EquipmentMove& m) {
        const bool home=m.stage==EquipmentMove::Returning;
        auto& st=truth_[home?m.from:m.to];
        auto& trip=m.road;
        if (st.overrun || BehindFront(trip.to)<=0.) {
            m.stage=EquipmentMove::Captured;
            WatchNews(st,"Transfer lost",m.cargo.id+" · delivery point overrun");
            return;
        }
        if (home && !m.depot_item.empty()) {
            // Retain its identity outside the opening stock. Never reissue a spent ticket.
            m.stage=EquipmentMove::Parked;
            WatchNews(st,"Reserve vehicle returned",m.cargo.id+" · held outside the issue ledger");
            return;
        }
        const auto& slot=st.equipment.parts[home?m.source:m.destination];
        if (!st.march && st.travelling_until_h<=now_h_ && st.assessed_function>.05 &&
            Dist2d(st.equipment.Place(st.pos,home?m.source:m.destination),trip.to)<1. &&
            (home?slot.vacant:slot.id==m.request && BatteryDuty::Needs(st.equipment,slot))) {
            m.Install(st,home);
            WatchNews(st,home?"Equipment returned":"Replacement installed",
                m.cargo.id+" · "+std::to_string(m.cargo.loaded)+" loaded"+
                (home?std::string():" · replaced "+m.request+" · "+
                        std::to_string(m.stranded_rounds)+" rounds stranded on wreck"));
            return;
        }
        // An intervening priority order may have moved the recipient.
        if (!home && !truth_[m.from].overrun) {
            const auto end=trip.to;
            const auto cls=trip.cls;
            trip={};trip.cls=cls;trip.from=end;
            trip.to=m.depot_item.empty()?truth_[m.from].equipment.Place(truth_[m.from].pos,m.source):truth_[m.from].pos;
            trip.start_h=trip.depart_h=now_h_;
            trip.AddPoint(trip.from);
            trip.ready_h=trip.arrive_h=now_h_+MarchHours(cls,trip.from,trip.to,now_h_,trip);
            trip.AddPoint(trip.to);
            if (trip.arrive_h<trip.depart_h) {
                trip.to=trip.from;m.stage=EquipmentMove::Parked;
                WatchNews(st,"Equipment held",m.cargo.id+" · route cut");
                return;
            }
            m.stage=EquipmentMove::Returning;
            WatchNews(st,"Delivery diverted",m.cargo.id+" · returning to donor");
        } else {
            m.stage=EquipmentMove::Parked;
            WatchNews(st,"Equipment held",m.cargo.id+" · no receiving section");
        }
    }
    void TravelSample(EquipmentMove& m) {
        if (!review_ || (m.stage!=EquipmentMove::Moving && m.stage!=EquipmentMove::Returning)) return;
        const auto& donor=truth_[m.from].id;
        const auto& goal=m.stage==EquipmentMove::Moving?truth_[m.to].id:donor;
        const auto& road=m.road;
        const auto draw=[&](double h) {
            const auto state=h<road.depart_h?"Packing":h<road.arrive_h?"Transferring":"Checking in";
            double heading=0.;
            review_->EquipmentTransit(h,donor,m.cargo,road.AtHour(h,heading),state,goal);
        };
        if (m.sampled_h>=road.start_h) {
            for (double h=m.sampled_h+15./3600.;h<now_h_;h+=15./3600.)
                if (h>=road.depart_h && h<road.arrive_h) draw(h);
        }
        draw(now_h_);
        m.sampled_h=now_h_;
    }
    void RecoveryStep() {
        for (auto it=equipment_moves_.begin();it!=equipment_moves_.end();) {
            if (it->stage==EquipmentMove::Ordered && !ReleaseEquipment(*it)) {
                WatchNews(truth_[it->to],"Transfer deferred",it->request+" · recheck link, transport and current need");
                it=equipment_moves_.erase(it);
                continue;
            }
            if (it->Active()) {
                TravelSample(*it);
                Vec3 at;
                if (GuardFront() && !OpenAhead(it->road,now_h_,at)) {
                    it->road.to=at;
                    it->stage=front_line_.DistanceTo(at)<0.?EquipmentMove::Captured:EquipmentMove::Parked;
                    if (review_) review_->EquipmentTransit(now_h_,truth_[it->from].id,it->cargo,at,
                        it->stage==EquipmentMove::Captured?"Overrun":"Route cut",truth_[it->from].id);
                } else if (now_h_>=it->road.ready_h) {
                    FinishEquipment(*it);
                    if (review_ && (it->stage==EquipmentMove::Captured || it->stage==EquipmentMove::Parked))
                        review_->EquipmentTransit(now_h_,truth_[it->from].id,it->cargo,it->road.to,
                            it->stage==EquipmentMove::Captured?"Overrun":"Local reserve",truth_[it->from].id);
                }
            }
            ++it;
        }
        for (std::size_t i=0;i<truth_.size();++i) {
            auto& st=truth_[i];
            const auto& ob=data_.theatre.objects[i];
            if (ob.player || ob.decoy || !st.equipment.Detailed() || st.overrun || st.march ||
                st.travelling_until_h>now_h_) continue;
            BatteryDuty::Park(st);
            auto plan=BatteryDuty::Assess(st);
            const auto found=duties_.find(st.id);
            if (plan.title.empty()) {
                if (found!=duties_.end()) {
                    WatchNews(st,"Normal duty restored",found->second.title+" ended");
                    duties_.erase(found);
                }
                continue;
            }
            if (found!=duties_.end() && found->second.title==plan.title && found->second.detail==plan.detail) continue;
            WatchNews(st,"Battery contingency",plan.title+" · "+plan.detail);
            duties_[st.id]=std::move(plan);
        }
    }
