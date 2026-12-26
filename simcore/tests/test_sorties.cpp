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
            SC_EXPECT(!pass.support_store.empty());
            replay.SupportPass(request,pass.Flight(),pass.support_store,{100.,250.,0.});
        }
    }
    SC_EXPECT(landed && served && replay.Supply().Rear().Balanced());
    const auto with_pass=airwar::SaveCampaignJson(replay,session.TheatreFile(),session.FactionFile());
    airwar::AirCampaign after_pass;
    SC_EXPECT(airwar::LoadCampaignJson(with_pass,data,after_pass,&error));
    SC_EXPECT(!after_pass.Actions().empty() && after_pass.Actions().back().kind==airwar::CampaignAction::Kind::SupportPass);
    if (!after_pass.Actions().empty()) {
        SC_EXPECT(after_pass.Actions().back().what==replay.Actions().back().what);
        SC_EXPECT(after_pass.Actions().back().from.y==250.);
    }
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
    auto ambush = works;
    auto transit = rear;
    SC_EXPECT(ambush.LoseHaul(0,static_cast<int>(field),2.,d.tuning,transit));
    SC_EXPECT(!ambush.LoseHaul(0,static_cast<int>(field),2.,d.tuning,transit));
    SC_EXPECT(transit.Balanced() && !transit.WorksLoad() && transit.Account().lost[Stores]==3);
    SC_EXPECT(ambush.Teams().front().free_h>2. && ambush.Teams().front().site<0);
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

SC_TEST("Daylight patrol takes fuel from an individual tanker and resumes on its own account") {
    using namespace campaign;
    using namespace airwar;
    const std::string data=SIMCORE_DATA_DIR;
    CampaignsData cd;
    MissionSessionDef md;
    CampaignSave header;
    std::string error;
    SC_EXPECT(LoadCampaignsData(data,"campaign/campaigns.json",cd,&error));
    SC_EXPECT(NewCampaign(cd,"rebels",data,"battery_commander",md,header,&error));
    md.day=2;
    md.start_hour=10.;
    auto game=std::make_unique<MissionSession>();
    SC_EXPECT(game->Start(md,data,&error));
    const auto& line=game->Sorties();
    const auto& rear=game->Campaign()->Supply().Rear();
    std::map<std::string,int> activity;
    bool connected=false, extended=false;
    CampaignSave snapshot;
    int receiving=-1, sending=-1;
    for (int j=0;j<42000 && !extended;++j) {
        game->Step(.1);
        if (j%5!=0) continue;
        for (const auto& s : line.Planes()) {
            const auto& ac=rear.Fleet()[static_cast<std::size_t>(s.fleet)];
            if (!ac.Probe() && !ac.tanker) continue;
            const int stage=static_cast<int>(s.phase)*10+static_cast<int>(s.link);
            if (activity[s.Tail()]!=stage && (ac.local || s.launches)) {
                std::printf("  %.1f %s %d fuel %.3f, %d kg %s\n",game->Runner().Time(),s.Tail().c_str(),stage,s.fuel,s.received_kg,s.reason.c_str());
                std::fflush(stdout);
            }
            activity[s.Tail()]=stage;
            if (s.link==LinkStage::Contact && !connected && s.received_kg>0) {
                connected=true;
                SC_EXPECT(ac.Probe() && s.mate>=0 && s.mate<int(line.Planes().size()));
                const auto& donor=line.Planes()[static_cast<std::size_t>(s.mate)];
                SC_EXPECT(donor.kit && donor.mate==s.fleet && donor.link==LinkStage::Orbit);
                SC_EXPECT_NEAR((donor.position-s.position).Length(),39.2,2.);
                sending=donor.fleet;
                receiving=s.fleet;
                MissionSession::Seam seam;
                seam.kind="task";
                seam.air_war=SaveCampaignJson(*game->Campaign(),game->TheatreFile(),game->FactionFile());
                seam.battery=game->BatteryNow();
                SC_EXPECT(LoadCampaignSaveJson(CampaignSaveJson(SaveOfSeam(header,*game,seam)),snapshot,&error));
                SC_EXPECT(snapshot.battery.sorties.size()==line.Planes().size());
                SC_EXPECT(rear.Balanced());
            }
            if (s.phase==SortiePhase::Patrol && s.received_kg>=600 && s.link==LinkStage::None) extended=true;
        }
    }
    SC_EXPECT(std::count_if(rear.Fleet().begin(),rear.Fleet().end(),[](const auto& ac){ return ac.tanker; })==2);
    SC_EXPECT(connected && extended && rear.Balanced());
    auto replay=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(SaveCampaignJson(*game->Campaign(),game->TheatreFile(),game->FactionFile()),data,*replay,&error));
    SC_EXPECT(replay->Supply().Rear().Balanced());
    for (std::size_t i=0;i<rear.Fleet().size();++i) {
        const auto& again=replay->Supply().Rear().Fleet()[i];
        SC_EXPECT(again.fuel_kg==rear.Fleet()[i].fuel_kg && again.tanker==rear.Fleet()[i].tanker);
    }
    if (receiving<0 || sending<0 || snapshot.battery.sorties.empty()) return;
    const auto index=static_cast<std::size_t>(receiving);
    const auto peer=static_cast<std::size_t>(sending);
    SC_EXPECT(snapshot.battery.sorties[index].mate==sending && snapshot.battery.sorties[peer].mate==receiving);
    const auto saved_kg=snapshot.battery.sorties[index].received_kg;
    auto resume=std::make_unique<MissionSession>();
    if (!resume->Start(ResumeCampaign(snapshot,data),data,&error)) {
        std::printf("  resuming during transfer: %s\n",error.c_str());
        SC_EXPECT(false);
        return;
    }
    const auto& resumed=resume->Sorties().Planes();
    SC_EXPECT(resumed[index].received_kg==saved_kg);
    for (int j=0;j<650;++j) resume->Step(.1);
    SC_EXPECT(resumed[index].received_kg==660 && resumed[index].phase==SortiePhase::Patrol);
    SC_EXPECT(resume->Campaign()->Supply().Rear().Balanced());
    SC_EXPECT(!resume->MutableCampaign()->LineAction(sending,LineEvent::Convert));
    // The surviving receiver disconnects if its donor is lost after loading the same save.
    auto lost=std::make_unique<MissionSession>();
    SC_EXPECT(lost->Start(ResumeCampaign(snapshot,data),data,&error));
    lost->Step(.1);
    lost->Step(.1);
    const auto& target=lost->Sorties().Planes()[peer];
    bool down=false;
    for (const auto& aircraft : lost->Runner().GetWorld().AircraftList()) {
        if (aircraft.line_driven && aircraft.name.find(target.Tail()+"/movement-")==0) {
            down=lost->Runner().DestroyTarget(aircraft.name,"test");
            break;
        }
    }
    SC_EXPECT(down);
    for (int j=0;j<150;++j) lost->Step(.1);
    const auto& survivor=lost->Sorties().Planes()[index];
    SC_EXPECT(survivor.link==LinkStage::None && survivor.mate<0 && survivor.received_kg==saved_kg);
    SC_EXPECT(lost->Campaign()->Supply().Rear().Balanced());
}

SC_TEST("Air staff uses reported groups, readiness, warning age and route danger") {
    campaign::AirStaff staff;
    command::OwnAirDef rules;
    rules.readiness.emplace_back();
    command::GciTrack report;
    report.seen_s=90.;
    report.pos={10000.,1000.,2000.};
    auto friendly=report, stale=report;
    friendly.friend_reply=true;
    stale.seen_s=0.;
    staff.Update(rules,{friendly,stale},100.);
    SC_EXPECT(staff.Groups()==0 && !staff.Danger({}));
    auto second=report;
    second.pos.x+=100.;
    staff.Update(rules,{report,second},100.);
    SC_EXPECT(staff.Groups()==1);
    SC_EXPECT(staff.UnsafeLeg({-30000.,0.,0.},{40000.,0.,0.}));
    Vec3 point;
    SC_EXPECT(!staff.Alert(rules,{},100.,150.,0,false,point));
    report.seen_s+=40.;
    staff.Update(rules,{report},140.);
    SC_EXPECT(staff.Alert(rules,{},140.,150.,0,false,point));
    SC_EXPECT(!staff.Alert(rules,{200000.,0.,0.},140.,150.,0,false,point));
    SC_EXPECT(!staff.Alert(rules,{},140.,150.,2,true,point));
    staff.Update(rules,{report},300.);
    SC_EXPECT(!staff.Alert(rules,{},300.,150.,0,false,point) && !staff.Danger(point));
}

SC_TEST("Ground impact retires just the exposed taxiing tail, including after replay") {
    using namespace campaign;
    using namespace airwar;
    const std::string data=SIMCORE_DATA_DIR;
    CampaignsData cd;
    MissionSessionDef md;
    CampaignSave header;
    std::string error;
    SC_EXPECT(LoadCampaignsData(data,"campaign/campaigns.json",cd,&error));
    SC_EXPECT(NewCampaign(cd,"rebels",data,"battery_commander",md,header,&error));
    auto game=std::make_unique<MissionSession>();
    SC_EXPECT(game->Start(md,data,&error));
    game->Step(.1);
    const auto& lead=game->Sorties().Planes().front();
    SC_EXPECT(lead.phase==SortiePhase::TaxiOut);
    SC_EXPECT(game->Runner().LineGround().front().active);
    game->Runner().FieldImpact(lead.position,3.);
    game->Step(.1);
    SC_EXPECT(lead.phase==SortiePhase::Lost);
    SC_EXPECT(!game->Runner().LineGround().front().active);
    auto replay=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(SaveCampaignJson(*game->Campaign(),game->TheatreFile(),game->FactionFile()),data,*replay,&error));
    const auto& rear=replay->Supply().Rear();
    SC_EXPECT(rear.Fleet()[0].duty==Airframe::Duty::Lost && rear.Fleet()[1].duty!=Airframe::Duty::Lost);
    SC_EXPECT(rear.Balanced());
}

SC_TEST("Air staff disperses a fighter from a dry station to an open supplied stand") {
    using namespace campaign;
    using namespace airwar;
    const std::string data=SIMCORE_DATA_DIR;
    AirWarData d;
    std::string why;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&why));
    auto war=std::make_unique<AirCampaign>();
    SC_EXPECT(war->Init(d,17));
    ScenarioDef scenario;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(data+"/scenarios/pu12m_mission_cover.json",data,scenario,console,&why));
    auto runner=std::make_unique<ScenarioRunner>(std::move(scenario),std::move(console));
    FlightLine line;
    line.Start(*runner,*war,{});
    const auto& rear=war->Supply().Rear();
    const auto field=rear.Fleet().front().field;
    SC_EXPECT(war->IssueStores("kecel_airbase","jet_kg",rear.Node(field).stock[JetKg]));
    for (int j=0;j<2400;++j) {
        runner->Step(.1);
        line.Step(*runner,*war,.1,nullptr);
    }
    const auto& lead=line.Planes().front();
    SC_EXPECT(lead.order==AirOrder::Disperse && lead.field!=lead.base);
    const auto dest=rear.Fleet().front().field;
    SC_EXPECT(dest!=field && rear.Node(dest).stock[JetKg]>0 && rear.Node(dest).stock[Parts]>0);
    SC_EXPECT(rear.Balanced());
}

SC_TEST("Reported contacts launch a persistent alert section through the duty officer") {
    using namespace simcore::airwar;
    using namespace simcore::campaign;
    const std::string data=SIMCORE_DATA_DIR;
    std::string error;
    AirWarData d;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&error));
    auto duty=std::make_unique<AirCampaign>();
    SC_EXPECT(duty->Init(d,1));
    AirWarData mission;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia.json","air_war/faction_nato.json",mission,&error));
    auto sector=std::make_unique<AirCampaign>();
    SC_EXPECT(sector->Init(mission,1));
    sector->Posture().emission=.1;
    sector->Posture().relocate_every_h=20.;
    RaidScenario raid;
    while (sector->Now()<144.) {
        if (!sector->Advance(144.)) continue;
        raid=RaidScenarioBuilder().Build(*sector,*sector->PlayerMission());
        if (raid.ok) break;
        sector->SkipPlayerMission();
    }
    SC_EXPECT(raid.ok);
    if (!raid.ok) return;
    ScenarioDef def;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(data+"/scenarios/pu12m_mission_cover.json",data,def,console,&error));
    auto runner=std::make_unique<ScenarioRunner>(std::move(def),std::move(console));
    FlightLine line;
    line.Start(*runner,*duty,{});
    SC_EXPECT(InjectPackage(*runner,raid,data,0.).ok);
    ScenarioTarget contact;
    contact.id=contact.name="unidentified";
    contact.type="Air+FixedWing";
    contact.rcs_m2=20.;
    contact.speed_mps=145.;
    contact.start=GroundPointInFrame(runner->GetWorld().Frame(),10000.,9000.,4500.);
    contact.waypoints={GroundPointInFrame(runner->GetWorld().Frame(),-78000.,-5000.,4500.)};
    SC_EXPECT(runner->AddTargets({contact},"test"));
    double plot=-1., order=-1.;
    int count=0;
    for (int j=0;j<4200 && count<2;++j) {
        runner->Step(.1);
        if (plot<0.) for (const auto& k:runner->DutyPicture()) if (k.Hostile()) plot=runner->Time();
        line.Step(*runner,*duty,.1,nullptr);
        count=0;
        for (const auto& s:line.Planes()) if (s.order==AirOrder::Scramble && s.launches>0) {
            if (order<0.) order=runner->Time();
            ++count;
        }
    }
    std::printf("   GCI plot %.1fs, first alert %.1fs, %d aircraft\n",plot,order,count);
    SC_EXPECT(plot>=0. && order>=plot && count==2);
    SC_EXPECT(runner->OwnScrambles().empty() && duty->Supply().Rear().Balanced());
    // A background scramble may have paid for combat already. Only the
    // unspent member can join the active controller and receive a recall.
    auto& rear=const_cast<RearServices&>(duty->Supply().Rear());
    const auto& fleet=rear.Fleet();
    std::vector<std::size_t> pair;
    for (std::size_t k=0;k<fleet.size() && pair.size()<2;++k)
        if (fleet[k].interceptor && rear.Dispatchable(d,fleet[k],duty->Truth()) && fleet[k].armed) pair.push_back(k);
    if (pair.size()!=2 || !runner->AirFight()) { SC_EXPECT(false); return; }
    for (auto k:pair) {
        ScrambleOffer offer;
        offer.aircraft={k};
        offer.distance_m=60000.;
        offer.objective=duty->Truth()[fleet[k].field].pos+Vec3{60000.,0.,0.};
        rear.Fly(offer,1,0,k==pair.back(),0.);
    }
    const auto& active=line.Planes()[pair.front()];
    const auto& spent=line.Planes()[pair.back()];
    const auto tick=[&]() {
        runner->Step(.1);
        line.Step(*runner,*duty,.1,nullptr,.25*fleet[pair.front()].until_h);
    };
    for (int j=0;j<10;++j) tick();
    SC_EXPECT(spent.route.leg==RemoteLeg::Recover && !fleet[pair.back()].armed);
    std::string pilot;
    int tracks=0;
    for (const auto& target:runner->Def().targets) {
        if (target.id.find(active.Tail()+"/movement-")==0) { ++tracks; pilot=target.id; }
        if (target.id.find(spent.Tail()+"/movement-")==0) SC_EXPECT(runner->AirFight()->RegimentOf(target.id).empty());
    }
    std::printf("   %s tracks=%d pilot=%s active=%s spent=%s\n",active.Tail().c_str(),tracks,
                runner->AirFight()->RegimentOf(pilot).c_str(),active.reason.c_str(),spent.reason.c_str());
    SC_EXPECT(tracks==1 && runner->AirFight()->RegimentOf(pilot)==fleet[pair.front()].regiment);
    SC_EXPECT(active.route.leg==RemoteLeg::Outbound);
    runner->RecallLinePilot(pilot);
    for (int j=0;j<140 && active.route.leg==RemoteLeg::Outbound;++j) tick();
    SC_EXPECT(active.route.leg==RemoteLeg::Recover && rear.Balanced());
}

SC_TEST("Remote support uses recent reports to choose a stable detour and returns to a clear route") {
    campaign::AirStaff controller;
    campaign::SupportRoute route;
    command::OwnAirDef rules;
    command::GciTrack report;
    report.seen_s=95.;
    report.pos={0.,1000.,4000.};
    const Vec3 from{-70000.,0.,0.}, to{70000.,0.,0.};
    controller.Update(rules,{report},100.);
    SC_EXPECT(controller.Route(from,to,route) && route.bypass);
    const auto turn=route.waypoint;
    SC_EXPECT(!controller.UnsafeLeg(from,turn) && !controller.UnsafeLeg(turn,to));
    report.pos.y-=50.;
    controller.Update(rules,{report},101.);
    SC_EXPECT(controller.Route(from,to,route) && route.bypass && (turn-route.waypoint).Length()<.01);
    SC_EXPECT(!controller.Route(from,report.pos,route));
    controller.Update(rules,{report},500.);
    SC_EXPECT(controller.Route(from,to,route) && !route.bypass);
}

SC_TEST("Remote support cargo follows the aircraft through a turn, checkpoint, recall and recovery") {
    using namespace airwar;
    using namespace campaign;
    const std::string data=SIMCORE_DATA_DIR;
    AirWarData d;
    std::string e;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&e));
    auto war=std::make_unique<AirCampaign>();
    SC_EXPECT(war->Init(d,6,&e));
    ScenarioDef scenario;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(data+"/scenarios/pu12m_mission_cover.json",data,scenario,console,&e));
    auto runner=std::make_unique<ScenarioRunner>(std::move(scenario),std::move(console));
    // Advance just the supply network to a regular dispatch review, without enemy raids.
    auto& lines=const_cast<SupplyNetwork&>(war->Supply());
    auto& truth=const_cast<std::vector<ObjectState>&>(war->Truth());
    const auto& rear=lines.Rear();
    const auto tick=[&]() { lines.Step(d,truth,1.,true,nullptr,&war->FrontLine()); };
    for (int h=0;h<6;++h) tick();
    FlightLine line;
    line.Start(*runner,*war,{});
    const auto& fleet=rear.Fleet();
    std::vector<std::size_t> lifts;
    for (std::size_t i=0;i<fleet.size();++i)
        if (fleet[i].cargo && !fleet[i].Rotary()) lifts.push_back(i);
    SC_EXPECT(lifts.size()>=2 && line.Planes().size()==fleet.size());
    if (lifts.size()<2 || line.Planes().size()!=fleet.size()) return;
    const auto a=lifts[0], b=lifts[1];
    const auto& lead=fleet[a];
    const auto& abort=fleet[b];
    int seconds=0;
    const auto step=[&]() {
        line.Step(*runner,*war,1.,nullptr,6.+seconds/3600.);
        ++seconds;
    };
    while (seconds<800 && line.Planes()[b].route.leg!=RemoteLeg::Outbound) step();
    SC_EXPECT(lead.guided && abort.guided && lead.cargo==20 && abort.cargo==20);
    SC_EXPECT(!war->LineAction(static_cast<int>(a),LineEvent::Guide));
    tick(); // past the nominal deadline, still airborne with freight booked
    SC_EXPECT(lead.guided && lead.cargo==20 && abort.guided && abort.cargo==20 && rear.Balanced());
    CampaignSave save, back;
    save.mission="support";
    save.adversary="nato";
    save.air_war="{}";
    save.battery.sorties=line.Planes();
    save.battery.sorties[b].emergency=true;
    auto& route=save.battery.sorties[a].route;
    route.bypass=true;
    route.review_s=2.;
    route.waypoint=save.battery.sorties[a].position+Vec3{0.,40000.,0.};
    SC_EXPECT(LoadCampaignSaveJson(CampaignSaveJson(save),back,&e));
    if (back.battery.sorties.size()!=fleet.size()) { SC_EXPECT(false); return; }
    line.Start(*runner,*war,back.battery.sorties);
    const auto& ship=line.Planes()[a];
    SC_EXPECT(ship.route.bypass && ship.route.review_s==2. && (ship.route.waypoint-route.waypoint).Length()<.01);
    const auto pos=ship.position;
    const double heading=ship.heading;
    step();
    SC_EXPECT((ship.position-pos).Length()<=160. && std::abs(std::remainder(ship.heading-heading,kTwoPi))<=.101);
    SC_EXPECT(std::abs(ship.bank_rad)>.01);
    SC_EXPECT(line.Planes()[b].route.leg==RemoteLeg::Recover && abort.cargo==20);
    bool dropped=false, recalled=false, diverted=false;
    const auto base=lead.field;
    const auto original=truth[base].function;
    const auto initial=rear.Node(base).stock[Rations];
    while (seconds<6000 && (lead.guided || abort.guided)) {
        step();
        if (!recalled && !abort.guided) {
            recalled=true;
            SC_EXPECT(!abort.cargo && rear.Node(base).stock[Rations]==initial+20);
        }
        if (!dropped && !lead.cargo) {
            dropped=true;
            SC_EXPECT(lead.guided && (ship.position-ship.task).HorizontalLength()<500.);
            SC_EXPECT(!war->LineAction(static_cast<int>(a),LineEvent::Deliver));
        }
        if (!diverted && ship.phase==SortiePhase::Final) {
            truth[base].function=0.;
            const auto before=ship.position;
            step();
            diverted=lead.field!=base;
            SC_EXPECT(diverted && (ship.position-before).Length()<160.);
            truth[base].function=original;
        }
    }
    std::printf("  support delivery %d, recall %d, diversion %d, recovered at %ds\n",dropped,recalled,diverted,seconds);
    SC_EXPECT(dropped && recalled && diverted && lead.duty==Airframe::Duty::Service && abort.duty==Airframe::Duty::Service);
    SC_EXPECT(rear.Balanced());
}

SC_TEST("Remote supply dispatcher in a continuous daylight campaign replays guided flights") {
    using namespace campaign;
    using namespace airwar;
    const std::string data=SIMCORE_DATA_DIR;
    CampaignsData cd;
    MissionSessionDef md;
    CampaignSave header;
    std::string error;
    SC_EXPECT(LoadCampaignsData(data,"campaign/campaigns.json",cd,&error));
    SC_EXPECT(NewCampaign(cd,"rebels",data,"battery_commander",md,header,&error));
    md.day=2;
    md.start_hour=9.98;
    auto game=std::make_unique<MissionSession>();
    SC_EXPECT(game->Start(md,data,&error));
    auto& war=*game->MutableCampaign();
    const auto& rear=war.Supply().Rear();
    const auto& line=game->Sorties();
    for (int j=0;j<3000;++j) game->Step(.1);
    int guided=0,cargo=0;
    for (const auto& s:line.Planes()) {
        const auto& ac=rear.Fleet()[static_cast<std::size_t>(s.fleet)];
        if(!ac.guided) continue;
        ++guided;
        cargo+=ac.cargo;
        std::printf("  %s %s, stage %d, cargo %d reason=%s bank=%.3f\n",s.Tail().c_str(),ac.type.c_str(),int(s.phase),ac.cargo,s.reason.c_str(),s.bank_rad);
    }
    std::printf("After review %.4f support %d, transfers %d, guided %d cargo %d\n",war.Now(),rear.SupportSorties(),rear.SupportTransfers(),guided,cargo);
    std::fflush(stdout);
    SC_EXPECT(guided>0 && cargo>0 && rear.Balanced());
    auto replay=std::make_unique<AirCampaign>();
    const auto snapshot=SaveCampaignJson(war,game->TheatreFile(),game->FactionFile());
    if(!LoadCampaignJson(snapshot,data,*replay,&error)){std::printf("%s\n",error.c_str());SC_EXPECT(false);return;}
    const auto& after=replay->Supply().Rear();
    SC_EXPECT(after.Balanced() && rear.Account().used==after.Account().used);
    for(std::size_t i=0;i<rear.Fleet().size();++i){
        const auto& x=rear.Fleet()[i]; const auto& y=after.Fleet()[i];
        SC_EXPECT(x.guided==y.guided && x.cargo==y.cargo && x.fuel_kg==y.fuel_kg);
    }
}

SC_TEST("Remote crew decisions separate airframes, assignments, warning age and fire authority") {
    using namespace campaign;
    using namespace airwar;
    using I=CrewIntent;
    const auto lift=BriefCrew("an26","lift",false,false,false,1,42);
    const auto utility=BriefCrew("an2","lift",false,false,false,2,42);
    const auto gunship=BriefCrew("mi24d","rotary",false,false,false,3,42);
    const auto scout=BriefCrew("su22m3","recce_squadron",false,false,false,4,42);
    const auto strike=BriefCrew("su22m3","fb_regiment",false,false,false,5,42);
    SC_EXPECT(!scout.strike && strike.strike && gunship.strike && gunship.check_s!=strike.check_s);
    SC_EXPECT(!BriefCrew("mi24d","rotary",true,false,false,3,42).strike);
    SC_EXPECT(BriefCrew("mig23ml","fighter",true,true,false,3,42).role==CrewRole::Ferry);
    SC_EXPECT(BriefCrew("mig23ml","fighter",false,true,false,3,42).role==CrewRole::Interceptor);
    SC_EXPECT(!BriefCrew("l39","training_regiment",false,false,false,2,42).strike);
    SC_EXPECT(BriefCrew("l39","training_regiment",false,false,true,2,42).strike);
    SC_EXPECT(!BriefCrew("l39","training_regiment",false,false,true,12,42).strike);
    Sighting seen;
    seen.time_s=1.;
    seen.confidence=.8;
    seen.by=SightBy::Eye;
    seen.kind=SightKind::Aircraft;
    Vec3 hazard;
    SC_EXPECT(!CrewWarning({seen},2.,{},hazard));
    seen.kind=SightKind::Tracer;
    SC_EXPECT(CrewWarning({seen},2.,{},hazard));
    SC_EXPECT(!CrewWarning({seen},6.,{},hazard));
    seen.by=SightBy::Rwr;
    seen.rwr=RwrState::Search;
    SC_EXPECT(!CrewWarning({seen},2.,{},hazard));
    seen.rwr=RwrState::Launch;
    SC_EXPECT(CrewWarning({seen},2.,{},hazard));
    RemoteCrew heavy, light, recon, crew;
    RemotePicture p;
    p.warning=true;
    SC_EXPECT(CrewDecision(heavy,lift,p,true,true,45.)==I::Wait);
    SC_EXPECT(CrewDecision(light,utility,p,true,true,45.)==I::Withdraw);
    p.warning=false;
    SC_EXPECT(CrewDecision(heavy,lift,p,true,false,1.)==I::Proceed);
    p.clearance=true;
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,10.)==I::Check);
    p.visible=true;
    SC_EXPECT(CrewDecision(recon,scout,p,true,true,1.)==I::Observe);
    SC_EXPECT(CrewDecision(recon,scout,p,true,true,9.)==I::Withdraw);
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,1.)==I::Commit);
    p.clearance=false;
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,1.)==I::Check && !crew.confirm_s);
    p.clearance=true;
    p.immediate=true;
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,1.)==I::Evade);
    p.immediate=false;
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,1.)==I::Evade);
    crew.released=true;
    SC_EXPECT(CrewDecision(crew,gunship,p,true,true,1.)==I::Withdraw);
    p.emergency=true;
    SC_EXPECT(CrewDecision(heavy,lift,p,true,false,1.)==I::Withdraw);
}

SC_TEST("Remote crew flies one confirmed support pass and preserves the spent load") {
    using namespace campaign;
    using namespace airwar;
    const std::string data=SIMCORE_DATA_DIR;
    std::string e;
    AirWarData d;
    SC_EXPECT(LoadAirWarData(data,"air_war/theatre_pannonia_supply.json","air_war/faction_nato.json",d,&e));
    auto war=std::make_unique<AirCampaign>();
    SC_EXPECT(war->Init(d,6));
    ScenarioDef scenario;
    ConsoleData console;
    SC_EXPECT(LoadScenarioFile(data+"/scenarios/pu12m_mission_cover.json",data,scenario,console,&e));
    auto runner=std::make_unique<ScenarioRunner>(std::move(scenario),std::move(console));
    auto& lines=const_cast<SupplyNetwork&>(war->Supply());
    auto& truth=const_cast<std::vector<ObjectState>&>(war->Truth());
    for (std::size_t k=0;k<truth.size();++k)
        if (d.theatre.objects[k].kind==ObjectKind::Troops) truth[k].function=.65;
    for (int h=0;h<6;++h) lines.Step(d,truth,1.,true,nullptr,&war->FrontLine());
    const auto& rear=lines.Rear();
    const auto& fleet=rear.Fleet();
    std::size_t i=0;
    while (i<fleet.size() && !(fleet[i].regiment=="fb_regiment" && fleet[i].support_load)) ++i;
    if (i==fleet.size()) { SC_EXPECT(false); return; }
    const auto& jet=fleet[i];
    const auto used=rear.Account().used[AirLoads];
    FlightLine line;
    line.Start(*runner,*war,{});
    const double now=jet.departed_h;
    line.Step(*runner,*war,.1,nullptr,now);
    SC_EXPECT(jet.guided && jet.armed && rear.Balanced());
    SC_EXPECT(!war->LineAction(static_cast<int>(i),LineEvent::Guide,1));
    const auto taken=rear.Account().used[AirLoads];
    SC_EXPECT(taken<used);
    auto saved=line.Planes();
    auto& s=saved[i];
    s.phase=SortiePhase::Ferry;
    s.route.leg=RemoteLeg::Outbound;
    s.route.prepaid_s=4000.;
    s.position=GroundPointInFrame(runner->GetWorld().Frame(),2000.,1000.,1800.);
    s.heading=0.;
    s.velocity={0.,215.,0.};
    s.task=s.position+Vec3{0.,2000.,0.};
    const Vec3 request=s.task+Vec3{0.,1500.,0.};
    line.Start(*runner,*war,saved);
    int passes=0;
    for (int j=0;j<350;++j) {
        runner->Step(.1);
        line.Step(*runner,*war,.1,j<10 ? nullptr : &request,now);
        for (const auto& pass:line.Passes()) if (pass.fleet==s.fleet) {
            ++passes;
            SC_EXPECT(j>=10 && (pass.task-request).Length()<.01 && pass.crew.released);
        }
    }
    const auto& flown=line.Planes()[i];
    std::printf("   %s passes=%d confirm=%.1f reason=%s\n",flown.Tail().c_str(),passes,flown.crew.confirm_s,flown.reason.c_str());
    SC_EXPECT(passes==1 && !jet.armed && flown.route.leg==RemoteLeg::Recover);
    SC_EXPECT(!war->LineAction(s.fleet,LineEvent::Expend));
    SC_EXPECT(rear.Account().used[AirLoads]==taken+1 && rear.Balanced());
    CampaignSave save,back;
    save.mission="support";
    save.adversary="nato";
    save.air_war="{}";
    save.battery.sorties=line.Planes();
    save.battery.sorties[i].crew.memory_s=3.5;
    save.battery.sorties[i].crew.called=true;
    save.battery.sorties[i].crew.report_s=7.;
    SC_EXPECT(LoadCampaignSaveJson(CampaignSaveJson(save),back,&e));
    if (back.battery.sorties.size()!=fleet.size()) { SC_EXPECT(false); return; }
    const auto& crew=back.battery.sorties[i].crew;
    SC_EXPECT(crew.released && crew.called && crew.memory_s==3.5 && crew.report_s==7.);
    SC_EXPECT((crew.aim-request).Length()<.01);
}
