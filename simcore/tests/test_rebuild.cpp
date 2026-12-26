#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {
const std::string kData = SIMCORE_DATA_DIR;

AirWarData District() {
    AirWarData d;
    std::string e;
    if (!LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json", d, &e)) std::printf("    %s\n", e.c_str());
    return d;
}

TheatreObject Object(const char* id, ObjectKind kind, double east_m, double repair_h) {
    TheatreObject o;
    o.id = id;
    o.name = id;
    o.kind = kind;
    o.pos = Vec3{east_m, 0.0, 0.0};
    o.repair_h = repair_h;
    return o;
}
}  // namespace

SC_TEST("rebuild (13.5): the engineers take the crossings first, fetch materials, drive there and work; a raid on them") {
    const AirWarData d = District();
    TuningTable t = d.tuning;
    t.values["rebuild.teams"] = 1.0;
    const std::vector<TheatreObject> objects = {Object("depot", ObjectKind::MaterialsDepot, 0.0, 48.0),
                                                Object("bridge_a", ObjectKind::Bridge, 20000.0, 10.0),
                                                Object("factory", ObjectKind::Factory, 5000.0, 4.0),
                                                Object("bridge_b", ObjectKind::Bridge, 40000.0, 10.0),
                                                Object("sam", ObjectKind::SamSite, 1000.0, 4.0)};
    std::vector<ObjectState> truth;
    for (const TheatreObject& o : objects) {
        ObjectState s;
        s.id = o.id;
        s.pos = o.pos;
        truth.push_back(s);
    }
    const auto wreck = [&truth](int i, double h) {
        truth[static_cast<std::size_t>(i)].function = 0.0;
        truth[static_cast<std::size_t>(i)].wrecked_h = h;
    };
    wreck(2, 0.0);  // the factory, first wrecked
    wreck(3, 1.0);
    wreck(1, 0.5);
    wreck(4, 0.0);  // a unit: not the engineers'
    RebuildWorks works;
    std::vector<RebuildNews> news;
    works.Step(2.0, 1.0, objects, truth, t, news);
    // The crossing wrecked first, although the factory went before it; 20 km from the depot by road.
    const double road_h = 20000.0 * 1.3 / 5.6 / 3600.0;
    SC_EXPECT(news.size() == 1 && news[0].kind == RebuildNews::Kind::Sent && news[0].object == 1);
    SC_EXPECT_NEAR(news[0].hours, road_h + 10.0, 1e-9);
    double now = 3.0;
    while (truth[1].function <= 0.0 && now < 30.0) {
        news.clear();
        works.Step(now, 1.0, objects, truth, t, news);
        now += 1.0;
    }
    SC_EXPECT_NEAR(truth[1].function, t.Get("repair.restored_function"), 1e-9);
    SC_EXPECT(now - 1.0 >= 2.0 + road_h + 10.0 - 1.0 && now - 1.0 <= 2.0 + road_h + 10.0 + 1e-9);
    // The same hour the team set off for the other crossing, from the first by way of the depot.
    SC_EXPECT(news.size() == 2 && news[0].kind == RebuildNews::Kind::Opened && news[1].kind == RebuildNews::Kind::Sent && news[1].object == 3);
    SC_EXPECT_NEAR(news[1].hours, (20000.0 + 40000.0) * 1.3 / 5.6 / 3600.0 + 10.0, 1e-9);
    // A raid before the team is there does nothing to it; one while it works takes it for a day.
    const double start = works.Teams()[0].start_h;
    news.clear();
    works.Struck(3, start - 0.5, start - 0.5, t, news);
    SC_EXPECT(news.empty() && works.Teams()[0].site == 3);
    works.Struck(3, start + 1.0, start + 1.0, t, news);
    SC_EXPECT(news.size() == 1 && news[0].kind == RebuildNews::Kind::TeamLost && works.Teams()[0].site == -1);
    news.clear();
    works.Step(start + 2.0, 1.0, objects, truth, t, news);
    SC_EXPECT(news.empty());  // reforming
    // Back a day later, with the materials depot wrecked: the crossing still comes before the depot, and with nothing to
    // draw on it takes three times as long.
    truth[0].function = 0.0;
    truth[0].wrecked_h = start + 2.0;
    news.clear();
    works.Step(start + 1.0 + t.Get("rebuild.team_lost_h") + 0.1, 1.0, objects, truth, t, news);
    SC_EXPECT(news.size() == 1 && news[0].object == 3);
    SC_EXPECT_NEAR(news[0].hours, 0.0 + 30.0, 1e-9);     // where it was, on what is there: 3 x 10 h
}

SC_TEST("rebuild (13.5): a campaign with engineers rebuilds the same way again when loaded") {
    AirWarData d = District();
    d.tuning.values["rebuild.mode"] = 1.0;
    AirCampaign c;
    SC_EXPECT(c.Init(d, 11));
    while (c.Now() < 72.0) {
        if (c.Advance(72.0)) c.SkipPlayerMission();
    }
    int engineer_lines = 0;
    for (const JournalEntry& j : c.Journal()) engineer_lines += j.who == "engineers" ? 1 : 0;
    std::printf("    %d engineer entries in three days\n", engineer_lines);
    AirCampaign again;
    std::string e;
    SC_EXPECT(LoadCampaignJson(SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json"), kData, again, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT_NEAR(again.Data().tuning.Get("rebuild.mode"), 1.0, 1e-12);
    SC_EXPECT(again.Journal().size() == c.Journal().size());
    bool same = again.Journal().size() == c.Journal().size();
    for (std::size_t i = 0; same && i < c.Journal().size(); ++i) same = c.Journal()[i].text == again.Journal()[i].text;
    SC_EXPECT(same);
}

// Controlled stock and clock. No pre-positioned parts at the damaged site.
namespace {
struct ServiceCase {
    AirWarData data;
    std::vector<ObjectState> truth;
    RearServices rear;
    RebuildWorks works;
    std::vector<RebuildNews> news;
    bool connected=true;
    explicit ServiceCase(int parts=12) {
        data.tuning.values["rebuild.teams"]=1.;
        data.theatre.objects={Object("shop",ObjectKind::Factory,0.,24.),Object("site",ObjectKind::EwRadar,30000.,1.)};
        StoreDef store;
        store.object="shop";
        store.capacity[Parts]=parts;
        store.capacity[Stores]=10;
        store.capacity[DieselL]=5000;
        store.initial_pct=100;
        data.theatre.stores={store};
        truth.resize(2);
        truth[0].id="shop";truth[1].id="site";truth[1].pos.x=30000.;
        command::OobUnit unit;
        unit.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
        truth[1].equipment.Muster(unit,"site","",-1);
        rear.Init(data,truth);
    }
    void Stock(const BatteryStock& opening) {
        data.theatre.objects.front().kind=ObjectKind::Depot;
        auto& store=data.theatre.stores.front();
        store.battery_stock=opening;
        store.daily[Parts]=12;
        data.theatre.objects.push_back(Object("capital_power",ObjectKind::PowerPlant,5000.,24.));
        truth.emplace_back();truth.back().id="capital_power";
        rear.Init(data,truth);
    }
    void Step(double h) {
        works.Service(h,data.theatre.objects,truth,data.tuning,news,rear,[&](UnitMove& trip) {
            trip.on_roads=true;
            trip.AddPoint({15000.,3000.,0.});
            return connected;
        });
        SC_EXPECT(rear.Balanced());
    }
};
}

SC_TEST("watch policy: generator consumes stock and exhaustion leaves hardware intact") {
    for (const auto mode:{WatchOrder::Routine,WatchOrder::Intermittent}) {
        ServiceCase c;
        StoreDef site;
        site.object="site";site.capacity[DieselL]=16;site.initial_pct=100;
        c.data.theatre.stores.push_back(site);
        c.data.theatre.objects.push_back(Object("fuel_truck",ObjectKind::Convoy,0.,0.));
        c.truth.emplace_back();c.truth.back().id="fuel_truck";
        SupplyLineDef line;
        line.from="shop";line.to="site";line.freight[DieselL]=16;line.vehicles=1;
        c.data.theatre.supply_lines.push_back(line);
        c.rear.Init(c.data,c.truth);
        auto& gear=c.truth[1].equipment;
        gear.watch.mode=mode;
        const double before=gear.Capacity();
        c.rear.Work(c.data,c.truth,1.,nullptr,nullptr);
        SC_EXPECT(gear.Powered());
        c.rear.Work(c.data,c.truth,1.,nullptr,nullptr);
        SC_EXPECT(gear.Powered()==(mode!=WatchOrder::Routine));
        c.rear.Work(c.data,c.truth,1.,nullptr,nullptr);
        SC_EXPECT(!gear.CanSearch() && gear.Capacity()==before && c.rear.Balanced());
        SC_EXPECT(c.rear.Load(c.data,c.truth,2,0,30000.));
        SC_EXPECT(!gear.CanSearch() && c.rear.Unload(c.truth,2,0));
        c.rear.Work(c.data,c.truth,1.,nullptr,nullptr);
        SC_EXPECT(gear.CanSearch() && c.rear.Balanced());
    }
}

SC_TEST("watch policy: fewer tractors require another trip and missing field kits must be delivered") {
    command::OobUnit battery;
    battery.equipment={{"s60_gun",6},{"ural_truck",6}};
    FireUnit gun;
    gun.Muster(battery,"gun","s60",-1);
    SC_EXPECT(gun.CanMove() && gun.MarchFactor()==1.);
    gun.parts.back().DisableFor();
    SC_EXPECT(gun.CanMove() && gun.MarchFactor()==3.);
    for (int stock:{2,3}) {
        ServiceCase c(stock);
        auto& site=c.truth[1];
        site.equipment=FireUnit();
        battery.equipment={{"osa_9a33",2},{"9v210m3",1},{"zip2",1}};
        site.equipment.Muster(battery,"site","osa",8);
        for (auto& p:site.equipment.parts)
            if (p.role=="workshop" || p.role=="spares") p.DisableFor(RepairGrade::Heavy);
        site.equipment.parts[0].DisableFor(RepairGrade::Minor);
        site.function=site.equipment.Capacity();
        c.Step(0.);
        SC_EXPECT(c.rear.WorksLoad(Parts)==(stock==3?3:0));
        if (stock==3) {
            const auto delivery=c.works.Teams().front().start_h;
            SC_EXPECT(delivery>=6.);
            c.Step(delivery);
            SC_EXPECT(c.rear.Account().used[Parts]==3 && site.equipment.parts[0].disabled);
            c.Step(delivery+48.);
            SC_EXPECT(!site.equipment.parts[0].disabled && !site.equipment.Supplied("workshop"));
        }
    }
}

SC_TEST("battery: deliveries stay in stock without a loader and a partial team restores only part of the racks") {
    ServiceCase c;
    StoreDef local;
    local.object="site";local.initial_pct=100;local.capacity[S75]=12;local.capacity[DieselL]=5000;
    c.data.theatre.stores.front().capacity[S75]=12;
    c.data.theatre.stores.push_back(local);
    c.data.theatre.objects.push_back(Object("truck",ObjectKind::Convoy,0.,0.));
    c.truth.emplace_back();c.truth.back().id="truck";
    SupplyLineDef line;
    line.from="shop";line.to="site";line.freight[S75]=12;line.vehicles=1;
    c.data.theatre.supply_lines.push_back(line);
    auto& obj=c.data.theatre.objects[1];
    obj.kind=ObjectKind::SamSite;obj.defence.present=true;
    obj.defence.system="s75m2";obj.defence.missiles=6;
    auto& site=c.truth[1];
    command::OobUnit u;
    u.equipment={{"p18",1},{"s75_radar",1},{"s75_launcher",6},{"s75_transloader",2}};
    auto& eq=site.equipment;
    site.missiles=6;
    eq.Muster(u,"site","s75m2",6);
    SC_EXPECT(eq.Fire(6,site.missiles)==6);
    eq.parts[8].disabled=eq.parts[9].disabled=true;
    c.rear.Init(c.data,c.truth);
    SC_EXPECT(c.rear.Node(1).stock[S75]==0);
    SC_EXPECT(c.rear.Load(c.data,c.truth,2,0,30000.));
    SC_EXPECT(c.rear.Unload(c.truth,2,0));
    const auto advance=[&](){c.rear.Work(c.data,c.truth,1.,nullptr,nullptr);};
    advance();
    SC_EXPECT(c.rear.Node(1).stock[S75]==12 && !site.missiles && !eq.Loaded());
    eq.parts[8].disabled=false;
    advance();
    SC_EXPECT(c.rear.Node(1).stock[S75]==9 && site.missiles==3 && eq.Loaded()==3);
    eq.parts[5].disabled=true; // an empty but inaccessible rail
    advance();
    SC_EXPECT(c.rear.Node(1).stock[S75]==7 && site.missiles==5 && eq.Loaded()==5);
    SC_EXPECT(c.rear.Account().used[S75]==5 && c.rear.Balanced());
}

SC_TEST("site repair: mixed grades at one EWR station use delivered parts and keep a heavy loss") {
    ServiceCase c;
    auto& site=c.truth[1];auto& gear=site.equipment;
    gear.parts[0].DisableFor(RepairGrade::Minor);
    gear.parts[1].DisableFor(RepairGrade::Moderate);
    gear.parts[5].DisableFor(RepairGrade::Heavy);
    site.function=0.;
    c.connected=false;
    c.Step(0.);c.Step(480.);
    SC_EXPECT(c.news.empty() && c.rear.WorksLoad(Parts)==0 && !gear.Operational());
    c.connected=true;
    c.Step(481.);
    const auto delivery=c.works.Teams().front().start_h;
    SC_EXPECT(delivery>481. && c.rear.WorksLoad(Parts)==4);
    SC_EXPECT(c.rear.Account().delivered[Parts]==0 && c.rear.Account().used[DieselL]==250);
    c.Step(delivery-.001);
    SC_EXPECT(gear.parts[0].repair.Waiting());
    c.Step(delivery);
    SC_EXPECT(c.rear.Account().delivered[Parts]==4 && c.rear.Account().used[Parts]==4);
    c.Step(delivery+47.999);
    SC_EXPECT(gear.Working()==5 && site.function==0.);
    c.Step(delivery+48.);
    SC_EXPECT(gear.Working()==6 && !gear.parts[0].disabled && gear.parts[1].disabled && site.function==.75);
    c.Step(delivery+335.999);
    SC_EXPECT(gear.parts[1].disabled);
    c.Step(delivery+336.);
    SC_EXPECT(!gear.parts[1].disabled && site.function==.875);
    c.Step(delivery+5000.);
    gear.Restore(1.);
    SC_EXPECT(gear.parts[5].disabled && site.function==.875 && c.rear.Account().used[Parts]==4);
}

SC_TEST("site repair: no stock, lost load or absent supply system cannot heal a SAM radar") {
    ServiceCase c(3);
    c.data.theatre.objects[1].kind=ObjectKind::SamSite;
    auto& site=c.truth[1];
    site.equipment.Scenario(site.id,"s75",6,1);
    SC_EXPECT(site.equipment.Hit(site.equipment.StrikeSlot(1)));
    site.function=0.;
    c.Step(0.);
    SC_EXPECT(c.works.LoseHaul(0,1,.1,c.data.tuning,c.rear));
    SC_EXPECT(c.rear.Account().lost[Parts]==3 && c.rear.WorksLoad(Parts)==0);
    c.Step(900.);
    SC_EXPECT(!site.equipment.Operational() && site.function==0. && c.rear.Account().delivered[Parts]==0);
    c.rear=RearServices{};
    c.Step(1800.);
    SC_EXPECT(!site.equipment.Operational() && site.function==0.);
}

SC_TEST("site repair: only delivered materials restore infrastructure and further strikes cancel paid work") {
    ServiceCase c;
    auto& site=c.truth[1];
    site.equipment={};site.equipment.Sections(site.id,"airfield",4);
    c.data.theatre.objects[1].kind=ObjectKind::Airfield;
    site.function=.75;c.Step(0.);
    const auto first=c.works.Teams().front().start_h;
    c.Step(first);
    SC_EXPECT(c.rear.Account().delivered[Stores]==1 && site.site_work.due_h==first+48.);
    site.function=.5;c.Step(first+1.);
    const auto second=c.works.Teams().front().start_h;
    c.Step(second);
    SC_EXPECT(c.rear.Account().delivered[Stores]==4 && site.site_work.due_h==second+336.);
    c.Step(first+48.);
    SC_EXPECT(site.function==.5);
    c.Step(second+336.);
    SC_EXPECT(site.function==1. && site.equipment.Working()==4);
    site.function=.25;c.Step(second+337.);c.Step(second+900.);
    SC_EXPECT(site.site_work.grade==RepairGrade::Heavy && site.function==.25 && c.rear.Account().delivered[Stores]==4);
}

SC_TEST("site repair: delivered kits do not multiply when a site moves or a convoy is copied") {
    ServiceCase c;
    auto& site=c.truth[1];
    site.equipment.parts[0].DisableFor(RepairGrade::Minor);
    site.function=.875;c.Step(0.);
    auto copy=c;
    site.pos.x+=30000.;
    const double first=c.works.Teams().front().start_h;
    c.Step(first);
    SC_EXPECT(c.rear.Account().lost[Parts]==1 && site.equipment.parts[0].repair.Waiting());
    copy.Step(first);copy.Step(first+48.);
    SC_EXPECT(copy.truth[1].function==1. && copy.rear.Account().used[Parts]==1);
    SC_EXPECT(site.function==.875 && c.rear.Account().delivered[Parts]==0);
}

SC_TEST("spares: missing module does not block a different repair and output cannot refill the last module") {
    ServiceCase c;
    c.Stock({{"lots",5},{"p18",1}});
    auto& site=c.truth[1];
    auto& gear=site.equipment;
    gear.parts[0].DisableFor(RepairGrade::Minor);
    gear.parts[1].DisableFor(RepairGrade::Minor);
    gear.parts[3].DisableFor(RepairGrade::Minor);
    site.function=gear.Capacity();
    c.connected=false;
    c.Step(0.);
    SC_EXPECT(c.rear.Remaining("lots")==5 && c.rear.Remaining("p18")==1);
    c.connected=true;
    c.Step(1.);
    SC_EXPECT(c.rear.Remaining("lots")==3 && !c.rear.Remaining("p18") && c.rear.WorksLoad(Parts)==2);
    const double due=c.works.Teams().front().start_h;
    c.Step(due);c.Step(due+48.);
    SC_EXPECT(gear.parts[0].disabled && !gear.parts[1].disabled && !gear.parts[3].disabled);
    gear.parts[1].DisableFor(RepairGrade::Minor);
    site.function=gear.Capacity();
    c.rear.Work(c.data,c.truth,48.,nullptr,nullptr);
    c.Step(500.);c.Step(1000.);
    SC_EXPECT(c.rear.Node(0).stock[Parts]==12 && c.rear.Account().produced[Parts]==2);
    SC_EXPECT(c.rear.Remaining("lots")==3 && c.rear.Account().used[Parts]==2 && gear.parts[1].disabled);
}

SC_TEST("spares: a lost load spends the last lots and a short depot cannot part-pay a moderate repair") {
    for (int lots:{2,3}) {
        ServiceCase c;
        c.Stock({{"lots",lots},{"p18",2}});
        auto& site=c.truth[1];
        auto& part=site.equipment.parts[1];
        part.DisableFor(RepairGrade::Moderate);
        site.function=site.equipment.Capacity();
        c.Step(0.);
        if (lots==3) {
            SC_EXPECT(c.works.LoseHaul(0,1,.1,c.data.tuning,c.rear));
            SC_EXPECT(c.rear.Remaining("lots")==0 && c.rear.Remaining("p18")==1);
        } else {
            SC_EXPECT(c.rear.Remaining("lots")==2 && c.rear.Remaining("p18")==2);
        }
        c.Step(500.);c.Step(1000.);
        SC_EXPECT(c.rear.LimitedSpares() && part.repair.Waiting() && !c.rear.WorksLoad(Parts));
        SC_EXPECT(c.rear.Account().lost[Parts]==(lots==3?3:0));
    }
}

SC_TEST("spares: complete units cannot be duplicated or bought with general parts after a depot loss") {
    for (bool captured:{false,true}) {
        ServiceCase c;
        c.Stock({{"lots",2},{"p18",1},{"unit_p18",1},{"unit_ural_truck",1}});
        SC_EXPECT(!c.rear.IssueUnit(0,"unit_p18",5001,c.truth));
        SC_EXPECT(!c.rear.IssueUnit(0,"p18",250,c.truth));
        SC_EXPECT(c.rear.IssueUnit(0,"unit_p18",250,c.truth));
        SC_EXPECT(!c.rear.IssueUnit(0,"unit_p18",250,c.truth) && c.rear.Account().used[DieselL]==250);
        if (captured) c.truth[0].overrun=true;
        else c.truth[0].function=0.;
        c.rear.Damage(c.data,c.truth,0);
        c.truth[0].overrun=false;c.truth[0].function=1.;
        c.rear.Damage(c.data,c.truth,0);
        c.rear.Work(c.data,c.truth,72.,nullptr,nullptr);
        const auto& stock=c.rear.BatteryStores().at(0);
        SC_EXPECT(stock.at("unit_p18").issued==1 && stock.at("unit_p18").lost==0);
        SC_EXPECT(stock.at("unit_ural_truck").lost==1 && stock.at("lots").lost==2 && stock.at("p18").lost==1);
        SC_EXPECT(!c.rear.Remaining("lots") && c.rear.LimitedSpares() && c.rear.Balanced());
    }
}

SC_TEST("spares: older actions retain the former repair rule") {
    ServiceCase c;
    c.data.finite_battery_stock=false;
    c.Stock({{"lots",1}});
    auto& site=c.truth[1];
    site.equipment.parts[1].DisableFor(RepairGrade::Moderate);
    site.function=site.equipment.Capacity();
    c.Step(0.);
    SC_EXPECT(!c.rear.LimitedSpares() && c.rear.WorksLoad(Parts)==3);
}

SC_TEST("spares: a dispatched kit cannot change recipient or pay for worse damage on arrival") {
    ServiceCase c;
    c.Stock({{"lots",3},{"p18",1}});
    auto& site=c.truth[1];
    auto& gear=site.equipment;
    gear.parts[1].DisableFor(RepairGrade::Moderate);
    site.function=gear.Capacity();c.Step(0.);
    const double due=c.works.Teams().front().start_h;
    SC_EXPECT(c.rear.WorksLoad(Parts)==3 && !c.rear.Remaining("lots"));
    gear.parts[0].DisableFor(RepairGrade::Minor);
    gear.parts[1].DisableFor(RepairGrade::Heavy);
    site.function=gear.Capacity();c.Step(due);c.Step(due+500.);
    SC_EXPECT(gear.parts[0].repair.Waiting() && gear.parts[1].disabled && !c.rear.Remaining("p18"));
    SC_EXPECT(c.rear.Account().used[Parts]==3 && !c.rear.WorksLoad(Parts));
}
