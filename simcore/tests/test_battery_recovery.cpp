#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include "simcore/review.hpp"
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

namespace battery_recovery_test {
using namespace simcore;
using namespace simcore::airwar;

std::size_t Slot(const FireUnit& eq,const std::string& role) {
    for (std::size_t k=0;k<eq.parts.size();++k) if (eq.parts[k].role==role) return k;
    return FireUnit::none;
}

SC_TEST("recovery: all equipment roles have a fallback for temporary and permanent outages") {
    for (const std::string type:{"s75","s125","kub","osa","s60","ks30","zu23","strela1","zsu234","ewr","p19","p40","manpads"}) {
        ObjectState site;
        site.id="unit";
        auto& eq=site.equipment;
        if (type=="ewr" || type=="p19" || type=="p40" || type=="manpads") {
            command::OobUnit roster;
            if (type=="ewr") roster.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
            else if (type=="manpads") roster.equipment={{"strela2",3}};
            else roster.equipment={{type,1},{"ural_truck",1}};
            eq.Muster(roster,site.id,type,type=="manpads"?3:-1);
        } else eq.Scenario(site.id,type,12,3);
        SC_EXPECT(eq.Detailed());
        if (!eq.Detailed()) continue;
        for (std::size_t k=0;k<eq.parts.size();++k) {
            for (auto severity:{RepairGrade::Minor,RepairGrade::Moderate,RepairGrade::Heavy}) {
                auto damaged=site;
                auto& roster=damaged.equipment;
                roster.parts[k].DisableFor(severity);
                const auto duty=BatteryDuty::Assess(damaged);
                SC_EXPECT(!duty.title.empty());
                BatteryDuty::Park(damaged);
                if (severity!=RepairGrade::Heavy) {
                    SC_EXPECT(!roster.SearchDetachment());
                    for (const auto& p:roster.parts) SC_EXPECT(!p.reserve);
                }
                if (type=="ewr" && roster.parts[k].role=="height")
                    SC_EXPECT(roster.CanSearch() && !roster.CanMeasureHeight() && duty.title=="Two-dimensional watch");
                if ((type=="s60" || type=="ks30") && roster.parts[k].role=="guidance")
                    SC_EXPECT(roster.LocalGuns() && duty.title=="Local gun sights");
            }
        }
        for (auto& part:eq.parts) part.DisableFor(RepairGrade::Heavy);
        SC_EXPECT(!eq.CanSearch() && !eq.CanFire() && !BatteryDuty::Assess(site).title.empty());
    }
}

SC_TEST("recovery: search separates, remaining vehicles stay parked and replacement keeps identity and load") {
    ObjectState donor,dest;
    donor.id="donor";dest.id="host";
    donor.missiles=dest.missiles=6;
    auto& a=donor.equipment;
    auto& b=dest.equipment;
    a.Scenario(donor.id,"s75",6,1);b.Scenario(dest.id,"s75",6,1);
    const auto k=Slot(a,"launcher");
    const auto sensor=Slot(a,"search");
    a.parts.at(Slot(a,"guidance")).DisableFor(RepairGrade::Heavy);
    b.parts.at(k).DisableFor(RepairGrade::Heavy);
    SC_EXPECT(a.SearchDetachment() && !a.CanFire() && a.CanSearch());
    BatteryDuty::Park(donor);
    SC_EXPECT(a.parts.at(k).reserve && !a.parts.at(sensor).reserve);
    const auto old=a.Place(donor.pos,k);
    donor.pos.x+=16000.;
    SC_EXPECT(Dist2d(old,a.Place(donor.pos,k))==0. && Dist2d(old,a.Place(donor.pos,sensor))>10000.);
    FireUnit other;other.Scenario("other","s125",4,1);
    const auto mismatch=Slot(other,"launcher");
    other.parts.at(mismatch).DisableFor(RepairGrade::Heavy);
    SC_EXPECT(!BatteryDuty::Match(a,a.parts[k],other,other.parts[mismatch]));
    SC_EXPECT(BatteryDuty::Match(a,a.parts[k],b,b.parts[k]));
    EquipmentMove m;m.source=k;m.destination=k;
    auto id=a.parts[k].id;
    m.Depart(donor);
    SC_EXPECT(a.parts[k].vacant && a.parts[k].id.empty() && !a.parts[k].loaded);
    SC_EXPECT(a.Loaded()==donor.missiles && a.Loaded()+m.cargo.loaded+b.Loaded()==12);
    SC_EXPECT(!b.parts[k].id.empty() && b.Available(dest.missiles)==5);
    m.Install(dest,false);
    SC_EXPECT(b.parts[k].id==id && b.parts[k].loaded==1 && b.Available(dest.missiles)==6);
    SC_EXPECT(a.Loaded()+b.Loaded()+m.stranded_rounds==12);
    SC_EXPECT(b.Fire(6,dest.missiles)==6 && b.Loaded()==0);
}

SC_TEST("recovery: retain the last service team and keep repairable slots for their crews") {
    command::OobUnit roster;roster.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2}};
    FireUnit a,b;a.Muster(roster,"a","",-1);b.Muster(roster,"b","",-1);
    const auto k=Slot(a,"power");
    b.parts.at(k).DisableFor(RepairGrade::Moderate);
    SC_EXPECT(!BatteryDuty::Match(a,a.parts[k],b,b.parts[k]));
    b.parts[k].DisableFor(RepairGrade::Heavy);
    SC_EXPECT(BatteryDuty::Match(a,a.parts[k],b,b.parts[k]));
    a.parts.at(k+1).DisableFor(RepairGrade::Heavy);
    SC_EXPECT(!BatteryDuty::Match(a,a.parts[k],b,b.parts[k]));
}

SC_TEST("recovery campaign: two sites exchange a reserve through a recorded road transfer") {
    AirWarData d;
    std::string error;
    const bool loaded=LoadAirWarData(SIMCORE_DATA_DIR,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error);
    SC_EXPECT(loaded);if (!loaded) return;
    d.tuning.values["ground.mode"]=1.;d.tuning.values["ad_strategy.mode"]=1.;d.tuning.values["air_front.mode"]=2.;
    auto game=std::make_unique<AirCampaign>();
    const bool ready=game->Init(d,6,&error);SC_EXPECT(ready);if (!ready) return;
    const auto i=d.theatre.IndexOf("s75_capital_nw"),j=d.theatre.IndexOf("s75_capital_e");
    SC_EXPECT(i>=0 && j>=0);if (i<0 || j<0) return;
    auto& source=const_cast<ObjectState&>(game->Truth().at(static_cast<std::size_t>(i)));
    auto& target=const_cast<ObjectState&>(game->Truth().at(static_cast<std::size_t>(j)));
    source.equipment.parts.at(Slot(source.equipment,"guidance")).DisableFor(RepairGrade::Heavy);
    const auto k=Slot(target.equipment,"launcher");
    target.equipment.parts.at(k).DisableFor(RepairGrade::Heavy);
    source.function=source.equipment.Capacity();target.function=target.equipment.Capacity();
    const auto wreck=target.equipment.parts[k].id;
    while (game->Advance(2.)) game->SkipPlayerMission();
    SC_EXPECT(target.equipment.parts[k].disabled && source.equipment.SearchDetachment());
    const std::string path="test-battery-transfer.samlog";
    game->Observe(std::make_shared<review::Recorder>(path));
    while (game->Advance(4.)) game->SkipPlayerMission();
    double finish=0.;
    for (const auto& m:game->EquipmentMoves()) if (m.request==wreck) finish=std::ceil(m.road.ready_h);
    SC_EXPECT(finish>4. && finish<36.);
    SC_EXPECT(target.equipment.parts[k].id==wreck && target.equipment.parts[k].disabled);
    // Keep only a short departure and arrival sample. No recording during the middle leg.
    while (game->Advance(5.)) game->SkipPlayerMission();
    game->Observe(nullptr);
    const auto arrival=std::max(8.,finish);
    if (arrival<36.) while (game->Advance(arrival)) game->SkipPlayerMission();
    std::fprintf(stderr,"Scheduled check-in hour %.0f\n",finish);
    const std::string arrivalPath="test-battery-arrival.samlog";
    game->Observe(std::make_shared<review::Recorder>(arrivalPath));
    game->Observe(nullptr);
    std::ifstream input(path);std::string row;
    bool onRoad=false,installed=false;
    while (std::getline(input,row)) {
        onRoad|=row.find("Transferring")!=std::string::npos;
    }
    input.close();std::remove(path.c_str());
    std::ifstream atSite(arrivalPath);
    while (std::getline(atSite,row)) installed|=row.find("Attached from s75_capital_nw")!=std::string::npos;
    atSite.close();std::remove(arrivalPath.c_str());
    SC_EXPECT(onRoad && installed);
    SC_EXPECT(target.equipment.parts[k].id!=wreck && !target.equipment.parts[k].disabled);
    std::set<std::string> ids;
    for (const auto& st:game->Truth()) for (const auto& part:st.equipment.parts)
        if (!part.vacant) SC_EXPECT(!part.id.empty() && ids.insert(part.id).second);
    int n=0;
    for (const auto& m:game->EquipmentMoves()) if (m.stage==EquipmentMove::Delivered && m.request==wreck) {
        ++n;
        SC_EXPECT(m.road.start_h>=3. && m.road.arrive_h>m.road.depart_h && m.road.ready_h>m.road.arrive_h);
        SC_EXPECT(ids.count(m.cargo.id)==1);
    }
    SC_EXPECT(n==1 && game->Supply().Rear().Balanced());
    bool routine=false;
    for (const auto& e:game->Journal()) if (e.kind=="defence_watch") {
        std::fprintf(stderr,"%.1f %s %s\n",e.h,e.who.c_str(),e.text.c_str());
        if (e.text.find("Routine rotation")==0) routine=true;
    }
    SC_EXPECT(routine);
}

SC_TEST("spares campaign: two permanent losses compete for one depot radar and receive only one") {
    AirWarData d;
    std::string error;
    const bool loaded=LoadAirWarData(SIMCORE_DATA_DIR,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error);
    if (!loaded) std::fprintf(stderr,"%s\n",error.c_str());
    SC_EXPECT(loaded);if (!loaded) return;
    d.tuning.values["ground.mode"]=1.;d.tuning.values["ad_strategy.mode"]=1.;d.tuning.values["air_front.mode"]=2.;
    auto game=std::make_unique<AirCampaign>();
    const bool ready=game->Init(d,6,&error);SC_EXPECT(ready);if (!ready) return;
    const auto& rear=game->Supply().Rear();
    int modules=0,units=0;
    for (const auto& store:rear.BatteryStores()) for (const auto& item:store.second) {
        if (BatteryModule(item.first)) modules+=item.second.opening;
        else if (item.first!="lots") units+=item.second.opening;
    }
    SC_EXPECT(rear.BatteryStores().size()==5 && rear.Remaining("lots")==24 && modules==18 && units==23);
    SC_EXPECT(rear.Remaining("unit_ural_truck")==20 && rear.Remaining("unit_diesel_generator")==2);
    SC_EXPECT(rear.Remaining("unit_p18")==1 && rear.Remaining("unit_s75_radar")==0);
    for (auto id:{"s75_capital_nw","s75_capital_e"}) {
        auto& st=const_cast<ObjectState&>(game->Truth().at(static_cast<std::size_t>(d.theatre.IndexOf(id))));
        st.equipment.parts.at(Slot(st.equipment,"search")).DisableFor(RepairGrade::Heavy);
        st.function=st.equipment.Capacity();
    }
    while (game->Advance(4.)) game->SkipPlayerMission();
    double finish=0.;
    for (const auto& m:game->EquipmentMoves()) if (m.depot_item=="unit_p18") finish=std::ceil(m.road.ready_h);
    SC_EXPECT(finish>4. && finish<36. && !rear.Remaining("unit_p18"));
    if (finish>4. && finish<36.) while (game->Advance(finish+2.)) game->SkipPlayerMission();
    int issued=0,found=0;
    for (const auto& m:game->EquipmentMoves()) if (m.depot_item=="unit_p18" && !m.cargo.id.empty()) {
        ++issued;
        SC_EXPECT(m.stage==EquipmentMove::Delivered && m.cargo.id=="central_ammo_depot/p18/1");
    }
    for (const auto& st:game->Truth()) for (const auto& part:st.equipment.parts)
        if (part.id=="central_ammo_depot/p18/1") ++found;
    SC_EXPECT(issued==1 && found==1 && rear.Balanced() && !rear.Remaining("unit_p18"));
    const std::string path="test-battery-stock.samlog";
    game->Observe(std::make_shared<review::Recorder>(path));game->Observe(nullptr);
    std::ifstream input(path);std::string row;
    bool listed=false;
    while (std::getline(input,row)) if (row.find("Air defence reserve")!=std::string::npos &&
        row.find("Whole p18 0/1")!=std::string::npos) listed=true;
    input.close();std::remove(path.c_str());
    SC_EXPECT(listed);
}

SC_TEST("spares replay: national and depot stock survive a campaign save") {
    const std::string theatre="air_war/theatre_pannonia_supply.json",faction="air_war/faction_warsaw_pact.json";
    AirWarData d;
    std::string error;
    const bool loaded=LoadAirWarData(SIMCORE_DATA_DIR,theatre,faction,d,&error);
    SC_EXPECT(loaded);if (!loaded) return;
    d.tuning.values["ground.mode"]=1.;d.tuning.values["ad_strategy.mode"]=1.;d.tuning.values["air_front.mode"]=2.;
    auto game=std::make_unique<AirCampaign>(),copy=std::make_unique<AirCampaign>();
    const bool ready=game->Init(d,6,&error);SC_EXPECT(ready);if (!ready) return;
    while (game->Advance(6.)) game->SkipPlayerMission();
    const auto& before=game->Supply().Rear();
    const bool restored=LoadCampaignJson(SaveCampaignJson(*game,theatre,faction),SIMCORE_DATA_DIR,*copy,&error);
    if (!restored) std::fprintf(stderr,"%s\n",error.c_str());
    SC_EXPECT(restored);if (!restored) return;
    const auto& after=copy->Supply().Rear();
    SC_EXPECT(before.LimitedSpares() && after.LimitedSpares() && after.Balanced());
    SC_EXPECT(before.BatteryStores().size()==after.BatteryStores().size());
    int used=0,lost=0;
    for (const auto& depot:before.BatteryStores()) for (const auto& item:depot.second) {
        const auto& bin=after.BatteryStores().at(depot.first).at(item.first);
        used+=bin.issued;lost+=bin.lost;
        SC_EXPECT(item.second.left==bin.left && item.second.issued==bin.issued && item.second.lost==bin.lost);
    }
    SC_EXPECT(used+lost>0);
    std::fprintf(stderr,"After reload %d issued, %d lost in storage, %d lots remaining\n",used,lost,after.Remaining("lots"));
}
} // namespace battery_recovery_test
