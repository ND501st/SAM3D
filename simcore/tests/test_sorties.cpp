#include "simcore/campaign/campaign_save.hpp"
#include "test_framework.hpp"

using namespace simcore;
SC_TEST("Campaign duty pairs depart, fly, land, service and launch again") {
    using P = campaign::SortiePhase;
    const std::string data = SIMCORE_DATA_DIR;
    campaign::CampaignsData cd;
    campaign::MissionSessionDef md;
    campaign::CampaignSave header;
    std::string error;
    SC_EXPECT(campaign::LoadCampaignsData(data,"campaign/campaigns.json",cd,&error));
    SC_EXPECT(campaign::NewCampaign(cd,"rebels",data,"battery_commander",md,header,&error));
    campaign::MissionSession session;
    if (!session.Start(md,data,&error)) {
        std::printf("%s\n",error.c_str());
        SC_EXPECT(false);
        return;
    }
    const auto& line = session.Sorties();
    const auto& rear = session.Campaign()->Supply().Rear();
    SC_EXPECT(line.Planes().size() == rear.Fleet().size() && line.Planes().size() == 254);
    SC_EXPECT(rear.Balanced());
    std::set<std::string> names;
    for (const auto& s : line.Planes()) SC_EXPECT(names.insert(s.Tail()).second);
    const auto parts = rear.Account().used[airwar::Parts];
    const auto fuel = rear.Account().used[airwar::JetKg];
    if (line.Planes().empty()) return;
    std::set<P> seen;
    int changes = 0;
    for (int j=0; j<52000; ++j) {
        session.Step(.1);
        const auto& lead = line.Planes().front();
        if (seen.insert(lead.phase).second) {
            std::printf("  %s t=%.1f phase=%d fuel=%.3f\n",lead.Tail().c_str(),session.Runner().Time(),static_cast<int>(lead.phase),lead.fuel);
            std::fflush(stdout);
        }
        if (j%10 == 0) for (const auto& a : line.Planes()) {
            if (a.phase == P::Lost) continue;
            const auto* ac = session.Runner().TargetAircraft(a.Flight());
            if (line.DrawPose(static_cast<std::size_t>(&a-line.Planes().data()),session.Runner()) == (ac != nullptr)) ++changes;
        }
        if (lead.phase == P::Ready && lead.launches > 0) break;
    }
    SC_EXPECT(changes == 0);
    for (auto p : {P::TaxiOut,P::Takeoff,P::Climb,P::Hold,P::Form,P::Patrol,P::Return,P::Final,P::Rollout,P::TaxiIn,P::Refuel,P::Rearm})
        SC_EXPECT(seen.count(p) == 1);
    SC_EXPECT(line.Planes().front().phase == P::Ready && !rear.Fleet().front().local);
    SC_EXPECT(line.Planes().front().fuel==1. && rear.Fleet().front().fuel_kg==rear.Fleet().front().tank_kg);
    SC_EXPECT(rear.Account().used[airwar::Parts] > parts && rear.Account().used[airwar::JetKg] > fuel);
    SC_EXPECT(rear.Balanced());
    bool relief = false;
    for (const auto& tail : line.Planes()) if (tail.base=="kecel_airbase" && tail.slot>=2 && tail.launches) relief = true;
    SC_EXPECT(relief);
    int passes = 0;
    for (const auto& action : session.Campaign()->Actions())
        if (action.kind == airwar::CampaignAction::Kind::SupportPass) ++passes;
    std::printf("    sector support passes %d\n",passes);
    SC_EXPECT(session.Runner().TerrainStrikes() == 0);
    campaign::MissionSession::Seam seam;
    seam.air_war = airwar::SaveCampaignJson(*session.Campaign(),session.TheatreFile(),session.FactionFile());
    seam.battery = session.BatteryNow();
    auto saved = campaign::SaveOfSeam(header,session,seam);
    campaign::CampaignSave loaded;
    SC_EXPECT(campaign::LoadCampaignSaveJson(campaign::CampaignSaveJson(saved),loaded,&error));
    SC_EXPECT(loaded.battery.sorties.size() == line.Planes().size());
    airwar::AirCampaign replay;
    SC_EXPECT(airwar::LoadCampaignJson(seam.air_war,data,replay,&error));
    SC_EXPECT(replay.Actions().size() == session.Campaign()->Actions().size());
    const auto& again = replay.Supply().Rear();
    SC_EXPECT(again.Balanced() && rear.Account().used == again.Account().used);
    SC_EXPECT(again.Fleet().size() == rear.Fleet().size());
    for (std::size_t i=0; i<again.Fleet().size(); ++i) {
        const auto& l=rear.Fleet()[i];
        const auto& v=again.Fleet()[i];
        SC_EXPECT(l.field==v.field && l.duty==v.duty && l.fuel_kg==v.fuel_kg && l.armed==v.armed && l.local==v.local);
    }
    // Simulate a report received during a quiet opening. The Su-22s stay on
    // their shared task, while a helicopter can still land at a closed airfield.
    ScenarioDef support_def;
    ConsoleData support_console;
    SC_EXPECT(LoadScenarioFile(md.scenario,data,support_def,support_console,&error));
    ScenarioRunner support_runner(std::move(support_def),std::move(support_console));
    auto& state = const_cast<std::vector<airwar::ObjectState>&>(replay.Truth());
    const auto& theatre = replay.Data().theatre;
    state[static_cast<std::size_t>(theatre.IndexOf("kecel_airbase"))].function=0.;
    state[static_cast<std::size_t>(theatre.IndexOf("soltvar_airbase"))].function=1.;
    campaign::FlightLine dispatch;
    dispatch.Start(support_runner,replay,loaded.battery.sorties);
    const Vec3 request = support_runner.Def().unit_position;
    bool landed = false, served = false;
    for (int j=0; j<20000 && !(landed && served); ++j) {
        support_runner.Step(.1);
        dispatch.Step(support_runner,replay,.1,&request);
        for (const auto& tail:dispatch.Planes()) if (tail.phase==P::Unload) landed=true;
        for (const auto& pass : dispatch.Passes()) {
            served = pass.stores==0.;
            replay.SupportPass(request,pass.Flight());
        }
    }
    SC_EXPECT(landed && served && replay.Supply().Rear().Balanced());
    const auto with_pass=airwar::SaveCampaignJson(replay,session.TheatreFile(),session.FactionFile());
    airwar::AirCampaign after_pass;
    SC_EXPECT(airwar::LoadCampaignJson(with_pass,data,after_pass,&error));
    SC_EXPECT(!after_pass.Actions().empty() && after_pass.Actions().back().kind==airwar::CampaignAction::Kind::SupportPass);
    if (!loaded.battery.sorties.empty()) {
        const auto& a = loaded.battery.sorties.front();
        SC_EXPECT(a.Flight() == line.Planes().front().Flight());
        SC_EXPECT(a.phase == line.Planes().front().phase);
        SC_EXPECT((a.position-line.Planes().front().position).Length() < 1.);
    }
}
SC_TEST("Airfield damage restricts traffic until materials and work are complete") {
    using namespace simcore::airwar;
    SC_EXPECT(Accepts(.8,false,RunwayFor("mig21mf")));
    SC_EXPECT(!Accepts(.8,false,RunwayFor("su22m3")));
    SC_EXPECT(!Accepts(.49,false,RunwayFor("mig21bis")));
    SC_EXPECT(Accepts(0.,false,RunwayClass::Rotary));
    SC_EXPECT(!Accepts(1.,true,RunwayClass::Rotary));
    SC_EXPECT(RunwayHours(.99)==4. && RunwayHours(0.)==48.);
    std::vector<TheatreObject> objects(2);
    objects[0].kind = ObjectKind::Airfield;
    objects[1].kind = ObjectKind::MaterialsDepot;
    std::vector<ObjectState> truth(2);
    truth[0].function = .75;
    truth[1].function = 0.;
    truth[1].pos.x = 50000.;
    RebuildWorks works;
    std::vector<RebuildNews> news;
    TuningTable tuning;
    const auto step = [&](double t) { works.Step(t,.25,objects,truth,tuning,news,true,true); };
    step(0.);
    step(100.);
    SC_EXPECT(news.empty() && truth[0].function == .75);
    truth[1].function = 1.;
    step(101.);
    const auto team = works.Teams().front();
    SC_EXPECT(team.start_h > 101. && team.materials == 1);
    SC_EXPECT_NEAR(team.done_h-team.start_h,12.,1e-6);
    step(team.start_h);
    SC_EXPECT(truth[0].function == .75);
    truth[0].function = .1;
    step(team.start_h+1.);
    const double done = works.Teams().front().done_h;
    SC_EXPECT(done > team.done_h);
    step(done-.5);
    SC_EXPECT(truth[0].function == .1);
    step(done-.25);
    SC_EXPECT(truth[0].function == 1.);
}

SC_TEST("Persistent aircraft divert, hold on closure, and join a live raid without a second launch") {
    using namespace simcore::airwar;
    using P = campaign::SortiePhase;
    const std::string data = SIMCORE_DATA_DIR;
    std::string e;
    AirWarData war;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia.json","air_war/faction_nato.json",war,&e));
    AirCampaign c;
    SC_EXPECT(c.Init(war,1));
    c.Posture().emission = .1;
    c.Posture().relocate_every_h = 20.;
    RaidScenario raid;
    while (c.Now() < 144.) {
        if (!c.Advance(144.)) continue;
        raid = RaidScenarioBuilder().Build(c,*c.PlayerMission());
        if (raid.ok) break;
        c.SkipPlayerMission();
    }
    SC_EXPECT(raid.ok);
    if (!raid.ok) return;
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(data+"/scenarios/pu12m_mission_cover.json",data,def,console,&e));
    ScenarioRunner r(std::move(def),std::move(console));
    campaign::FlightLine line;
    line.Start(r,c,{});
    auto saved = line.Planes();
    SC_EXPECT(saved.size() == 4);
    if (saved.size() != 4) return;
    // Only the fixture mutates truth. Force a late closure at the landing decision.
    auto& truth = const_cast<std::vector<ObjectState>&>(c.Truth());
    auto& a = truth[static_cast<std::size_t>(war.theatre.IndexOf("kecel_airbase"))];
    auto& b = truth[static_cast<std::size_t>(war.theatre.IndexOf("tiszavar_airbase"))];
    // The runway can change after dispatch, including during a takeoff roll.
    a.function = .5;
    b.function = .5;
    for (int j=0; j<100; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::TaxiOut);
    SC_EXPECT(line.Planes()[2].phase == P::Ready);
    a.function = .49;
    for (int j=0; j<110; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Ready);
    SC_EXPECT(line.Planes()[0].launches == 0);
    SC_EXPECT((line.Planes()[0].position-saved[0].position).Length() < 1.);
    a.function = 1.;
    for (int j=0; j<3000 && line.Planes()[0].phase!=P::Takeoff; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Takeoff);
    for (int j=0; j<60; ++j) line.Step(r,c,.1,nullptr);
    a.function = .1;
    line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Rollout);
    for (int j=0; j<4000 && line.Planes()[0].phase!=P::Repair; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Repair);
    SC_EXPECT(line.Planes()[1].phase == P::Ready);
    a.function = 0.;
    b.function = .8;
    saved[0].phase = P::Final;
    saved[0].launches = 1;
    saved[0].emergency = true;
    line.Start(r,c,saved);
    line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].field == "tiszavar_airbase");
    SC_EXPECT(line.Planes()[0].phase == P::Return);
    SC_EXPECT(line.Planes()[2].phase == P::Ready);
    for (int j=0; j<8000 && line.Planes()[0].phase!=P::Emergency; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Emergency);
    b.function = .1;
    line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Stack);
    for (int j=0; j<1300; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Stack);
    b.function = 1.;
    for (int j=0; j<1300 && line.Planes()[0].phase==P::Stack; ++j) line.Step(r,c,.1,nullptr);
    SC_EXPECT(line.Planes()[0].phase == P::Emergency);
    a.function = 1.;
    saved[0].phase = P::Patrol;
    saved[0].emergency = false;
    saved[0].position = GroundPointInFrame(r.GetWorld().Frame(),-14000.,-10000.,3000.);
    saved[0].task = Vec3{5000.,5000.,0.};
    line.Start(r,c,saved);
    const auto inj = InjectPackage(r,raid,data,0.);
    SC_EXPECT(inj.ok);
    // An early, conspicuous test contact so this exercises a real vector even if
    // the randomly selected package has not yet entered the sector.
    ScenarioTarget contact;
    contact.id = "range_contact";
    contact.name = contact.id;
    contact.type = "Air+FixedWing";
    contact.start = GroundPointInFrame(r.GetWorld().Frame(),10000.,9000.,4000.);
    contact.waypoints = {GroundPointInFrame(r.GetWorld().Frame(),-30000.,5000.,4000.)};
    contact.rcs_m2 = 20.;
    contact.speed_mps = 180.;
    SC_EXPECT(r.AddTargets({contact},"test"));
    for (int j=0; j<1600; ++j) {
        r.Step(.1);
        line.Step(r,c,.1,nullptr);
    }
    SC_EXPECT(r.AirFight() && r.AirFight()->IsOurs(saved[0].Flight()));
    SC_EXPECT(r.OwnScrambles().empty());
    SC_EXPECT(r.AirFight() && r.AirFight()->VectorsHeard()>0);
    if (r.AirFight()) std::printf("    dynamic air fight, %zu aircraft, %d vectors\n",r.AirFight()->FighterCount(),r.AirFight()->VectorsSent());
}

SC_TEST("Flight line bookings exclude scrambles and cannot overdraw service stocks") {
    using namespace simcore::airwar;
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(SIMCORE_DATA_DIR,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error));
    auto game = std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d,13));
    auto truth = game->Truth();
    RearServices rear;
    rear.Init(d,truth);
    const auto field = static_cast<std::size_t>(d.theatre.IndexOf("kecel_airbase"));
    const auto dst = static_cast<std::size_t>(d.theatre.IndexOf("javor_airbase"));
    const auto offer = rear.Offer(d,truth,truth[field].pos);
    SC_EXPECT(!offer.aircraft.empty());
    if (offer.aircraft.empty()) return;
    const auto k = offer.aircraft.front();
    const auto apply = [&](LineEvent ev,int value=0) { return rear.ApplyLine(d,truth,k,ev,value,1.); };
    SC_EXPECT(apply(LineEvent::Reserve));
    SC_EXPECT(!apply(LineEvent::Reserve));
    for (auto id:rear.Offer(d,truth,truth[field].pos).aircraft) SC_EXPECT(id!=k);
    SC_EXPECT(apply(LineEvent::Depart) && apply(LineEvent::Burn,900));
    SC_EXPECT(apply(LineEvent::Expend) && !apply(LineEvent::Expend));
    truth[dst].function=.3;
    SC_EXPECT(!apply(LineEvent::Divert,static_cast<int>(dst)));
    truth[dst].function=.7;
    SC_EXPECT(apply(LineEvent::Divert,static_cast<int>(dst)));
    SC_EXPECT(apply(LineEvent::Land) && !apply(LineEvent::Release));
    const auto before=rear.Node(dst).stock;
    SC_EXPECT(apply(LineEvent::Inspect));
    SC_EXPECT(!apply(LineEvent::Inspect));
    SC_EXPECT(apply(LineEvent::Fill,900) && !apply(LineEvent::Fill,1));
    SC_EXPECT(apply(LineEvent::Arm) && !apply(LineEvent::Arm));
    SC_EXPECT(apply(LineEvent::Release) && !apply(LineEvent::Release));
    SC_EXPECT(rear.Node(dst).stock[JetKg]==before[JetKg]-900);
    SC_EXPECT(rear.Node(dst).stock[AirLoads]==before[AirLoads]-1);
    SC_EXPECT(rear.Node(dst).stock[Parts]==before[Parts]-1);
    SC_EXPECT(rear.Balanced());
    // Starved aircraft cannot release and an unpaid issue cannot create stores.
    SC_EXPECT(apply(LineEvent::Reserve) && apply(LineEvent::Depart));
    SC_EXPECT(apply(LineEvent::Burn,150) && apply(LineEvent::Expend) && apply(LineEvent::Land));
    SC_EXPECT(rear.Issue(dst,JetKg,rear.Node(dst).stock[JetKg],truth));
    SC_EXPECT(rear.Issue(dst,AirLoads,rear.Node(dst).stock[AirLoads],truth));
    SC_EXPECT(rear.Issue(dst,Parts,rear.Node(dst).stock[Parts],truth));
    SC_EXPECT(!apply(LineEvent::Inspect) && !apply(LineEvent::Fill,150) && !apply(LineEvent::Arm));
    SC_EXPECT(!apply(LineEvent::Release) && rear.Balanced());
    SC_EXPECT(apply(LineEvent::Destroy) && !apply(LineEvent::Reserve));
    SC_EXPECT(rear.Balanced());
}

SC_TEST("Runway material loads wait for a route and remain in transit until unloaded") {
    using namespace simcore::airwar;
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(SIMCORE_DATA_DIR,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error));
    auto game = std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d,13));
    auto truth=game->Truth();
    RearServices rear;
    rear.Init(d,truth);
    RebuildWorks works;
    std::vector<RebuildNews> news;
    const auto field=static_cast<std::size_t>(d.theatre.IndexOf("kecel_airbase"));
    truth[field].function=.75;
    bool route=false;
    const auto step=[&](double h) {
        works.Step(h,.01,d.theatre.objects,truth,d.tuning,news,true,true,&rear,[&](UnitMove& m) {
            if (!route) return false;
            m.on_roads=true;
            m.AddPoint(m.from+Vec3{1000.,2000.,0.});
            return true;
        });
        SC_EXPECT(rear.Balanced());
    };
    step(0.);
    SC_EXPECT(rear.WorksLoad()==0 && news.empty());
    route=true;
    step(2.);
    SC_EXPECT(!news.empty() && rear.WorksLoad()==3);
    if (news.empty()) return;
    SC_EXPECT(rear.Account().used[DieselL]==250 && rear.Account().used[Stores]==0);
    const auto sent=works.Teams().front();
    SC_EXPECT(sent.haul.path.size()==3 && sent.start_h>2.);
    auto resumed = works;
    auto stocks = rear;
    truth[field].function=.25;
    step(2.01);
    SC_EXPECT(rear.Account().lost[Stores]==3 && rear.WorksLoad()==8);
    auto copy = truth;
    std::vector<RebuildNews> notices;
    resumed.Step(2.01,.01,d.theatre.objects,copy,d.tuning,notices,true,true,&stocks,[](UnitMove& m) {
        m.on_roads=true;
        m.AddPoint(m.from+Vec3{1000.,2000.,0.});
        return true;
    });
    SC_EXPECT(stocks.Balanced() && stocks.Account().lost == rear.Account().lost && stocks.WorksLoad()==rear.WorksLoad());
    SC_EXPECT_NEAR(resumed.Teams().front().done_h,works.Teams().front().done_h,1e-9);
    const auto next=works.Teams().front();
    SC_EXPECT_NEAR(next.done_h-next.start_h,36.,1e-6);
    step(next.start_h);
    SC_EXPECT(rear.WorksLoad()==0 && rear.Account().used[Stores]==8 && rear.Account().delivered[Stores]==8);
    step(next.done_h-1.);
    SC_EXPECT(truth[field].function==.25);
    step(next.done_h);
    SC_EXPECT(truth[field].function==1.);
}
