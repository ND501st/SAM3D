// Offline campaign review. Preserve the existing campaign save and clock contract.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "simcore/review.hpp"
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

namespace {
using namespace simcore;
using namespace simcore::airwar;
const std::string data = SIMCORE_DATA_DIR;

SC_TEST("individual stores: threat history gates releases and interrupts a second approach") {
    Flight f;
    f.count=2;
    f.weapons=4;
    f.IssueStores();
    auto& lead=f.racks[1];
    auto& wing=f.racks[2];
    lead.approaching=wing.approaching=true;
    lead.releasePoint=wing.releasePoint={0.,0.,1500.};
    const Vec3 planned{20.,0.,1500.},high{20.,0.,2300.};
    lead.AssessRisk(0.,true,false,false,true);
    wing.AssessRisk(0.,false,false,false,true);
    SC_EXPECT(!lead.CanDrop(planned) && !lead.CanDrop(high,true) && !lead.canRetry);
    SC_EXPECT(wing.CanDrop(planned) && wing.canRetry);
    SC_EXPECT(!wing.CanDrop(high) && wing.CanDrop(high,true));
    SC_EXPECT(!wing.CanDrop({3000.,0.,1500.},true));
    lead.AssessRisk(10./3600.,false,false,false,true);
    SC_EXPECT(lead.CanDrop(planned) && !lead.canRetry);
    lead.AssessRisk(31./3600.,false,false,false,true);
    SC_EXPECT(lead.canRetry);
    lead.second=true;
    lead.AssessRisk(32./3600.,false,true,false,true);
    SC_EXPECT(!lead.canRetry && !lead.CanDrop(planned));
    wing.AssessRisk(33./3600.,false,false,false,false);
    SC_EXPECT(!wing.canRetry);
    wing.payload=0;
    SC_EXPECT(!wing.CanDrop(planned) && lead.payload==4);
}

SC_TEST("identity: copied control reports survive an unrelated navigation choice") {
    FlightVoice net;
    FlightCue cue{"tail/1","post",{},.01};
    net.Remember("flight",cue);
    SC_EXPECT(net.confirmations.empty());
    cue.controllerTrack=true;
    net.Remember("flight",cue);
    cue.observed=0.;
    net.Remember("flight",cue);
    cue.subject="tail/2";
    net.Remember("flight",cue);
    SC_EXPECT(net.confirmations.size()==2);
    SC_EXPECT(net.confirmations.at(std::make_pair("flight","tail/1")).observed==.01);
    SC_EXPECT(net.confirmations.count(std::make_pair("other","tail/1"))==0);
}

SC_TEST("identity: local continuity preserves both visual affiliations until a break") {
    using L=AirLabel;
    for (bool friendly:{true,false}) {
        AirIdentity id;
        for (int t=0;t<=50;t+=2) {
            id.Observe(t,true,t==0,friendly,false,.7,.0,.9);
            SC_EXPECT(id.Decide("warsaw_pact",t,false,false,false,false,false)==
                      (friendly?L::Friendly:L::Hostile));
        }
        id.Observe(62.,true,false,friendly,false,.7,.0,.9);
        SC_EXPECT(id.Decide("warsaw_pact",62.,false,false,false,false,false)==L::Bogey);
    }
}

SC_TEST("identity: stale reports cannot maintain clearance in mixed or ageing tracks") {
    using L=AirLabel;
    for (bool mixed:{true,false}) {
        AirIdentity id;
        for (int t=0;t<=186;t+=2) {
            id.Observe(t,true,false,false,false,.7,.9,.9);
            const auto label=id.Decide("ours",t,false,false,t==4,false,mixed && t==30);
            if (t>=4) SC_EXPECT((label==L::Hostile)==(t<=184 && (!mixed || t<30)));
        }
    }
}

SC_TEST("identity: compare eligible radar and infrared stores with range in hand") {
    ChainParams chain;
    Pilot pilot;
    ShotGeometry g;
    g.range_m=7000.;
    AamDef nearIr;
    nearIr.guidance=Guidance::IrAllAspect;
    nearIr.max_head_m=nearIr.max_rear_m=8000.;
    AamDef farIr=nearIr;
    farIr.max_head_m=farIr.max_rear_m=24000.;
    AamDef radar=farIr;
    radar.guidance=Guidance::Sarh;
    radar.min_m=1000.;
    const auto score=[&](const AamDef& m){return ShotPreference(m,chain,g,pilot);};
    SC_EXPECT(PilotFires(nearIr,chain,g) && PilotFires(farIr,chain,g) && PilotFires(radar,chain,g));
    SC_EXPECT(score(farIr)>score(nearIr)+.025);
    SC_EXPECT(score(radar)>score(nearIr)+.025);
    g.range_m=2000.;
    SC_EXPECT(score(nearIr)>score(radar)+.025);
    g.range_m=500.;
    SC_EXPECT(!PilotFires(radar,chain,g));
}

SC_TEST("identity: a copied hostile call survives a short coast but cannot establish a track by itself") {
    FlightCue call{"tail/43","wing",{0.,0.,6000.},0.};
    DeclaredTrack copy;
    copy.Copy(call);
    SC_EXPECT(copy.issued<0.);
    call.confirmed=true;
    copy.Copy(call);
    SC_EXPECT(!copy.Match(6./3600.,{0.,1200.,6000.},true,false));
    SC_EXPECT(!copy.Match(18./3600.,{0.,3600.,6000.},false,false));
    SC_EXPECT(copy.Match(20./3600.,{0.,4000.,6000.},false,false));
    SC_EXPECT(!copy.Match(46./3600.,{0.,9200.,6000.},false,false));
    SC_EXPECT(copy.Match(48./3600.,{0.,9600.,6000.},false,false));
    SC_EXPECT(!copy.Match(50./3600.,{0.,10000.,6000.},false,true));
    SC_EXPECT(copy.issued<0.);
    copy.Copy(call);
    SC_EXPECT(!copy.Match(2./3600.,{20000.,0.,6000.},false,false));
    SC_EXPECT(copy.issued<0.);
    copy.Copy(call);
    SC_EXPECT(!copy.Match(31./3600.,call.point,false,false));
    SC_EXPECT(copy.issued<0.);
    copy.Copy(call);
    for (int t=2;t<=180;t+=2) copy.Match(t/3600.,call.point,false,false);
    SC_EXPECT(!copy.Match(182./3600.,call.point,false,false));
}

SC_TEST("identity: controller declaration requires local correlation and respects friendly veto") {
    for (const auto side:{"ours","warsaw_pact"}) {
        AirIdentity id;
        id.Observe(2.,false,false,false,false,.7,.9,.9);
        SC_EXPECT(id.Decide(side,2.,false,false,false,false,false,false,true)==AirLabel::Bandit);
        id.Observe(4.,true,false,false,false,.7,.9,.9);
        SC_EXPECT(id.Decide(side,4.,false,false,false,false,false,true)==AirLabel::Hostile);
        SC_EXPECT(id.Decide(side,4.,false,false,false,false,true,true)==AirLabel::Bandit);
        SC_EXPECT(id.Decide(side,6.,false,false,false,false,false,true)!=AirLabel::Hostile);
        AirIdentity friendId;
        friendId.Observe(2.,true,false,true,false,.7,.9,.9);
        SC_EXPECT(friendId.Decide(side,2.,false,false,false,false,false,true)==AirLabel::Friendly);
    }
}

SC_TEST("identity: independent evidence and controller rules differ across the five sides") {
    AirIdentity id;
    using L=AirLabel;
    SC_EXPECT(id.Decide("nato",0.,false,false,false,false,false)==L::Unknown);
    id.Observe(0.,true,false,false,false,.7,.9,.9);
    SC_EXPECT(id.Decide("nato",0.,false,false,false,false,false)==L::Bogey);
    id.Observe(2.,true,false,false,false,.7,.9,.9);
    id.Observe(4.,true,false,false,false,.7,.9,.9);
    SC_EXPECT(id.Decide("nato",4.,false,false,false,false,false)==L::Suspect);
    SC_EXPECT(id.Decide("nato",4.,true,false,false,false,false)==L::Hostile);
    SC_EXPECT(id.Decide("nato",4.,true,false,false,false,true)==L::Bandit);
    for (const auto side:{"warsaw_pact","ours"}) {
        SC_EXPECT(id.Decide(side,4.,true,true,false,false,false)==L::Bandit);
        SC_EXPECT(id.Decide(side,4.,false,false,true,false,false)==L::Hostile);
    }
    for (const auto side:{"neutral","rebels"}) {
        SC_EXPECT(id.Decide(side,4.,true,true,true,false,false)==L::Bandit);
        SC_EXPECT(id.Decide(side,4.,false,false,false,true,false)==L::Hostile);
    }
    SC_EXPECT(id.Decide("nato",24.,true,true,true,false,false)==L::Unknown);
    id.Observe(40.,true,false,false,false,.7,.9,.9);
    SC_EXPECT(id.Decide("nato",40.,true,false,false,false,false)==L::Suspect);
}

SC_TEST("identity: mistaken friend, positive reply veto, false friendly and correction") {
    using L=AirLabel;
    for (const auto side:{"nato","warsaw_pact","neutral","rebels","ours"}) {
        AirIdentity contact;
        contact.Observe(0.,false,true,true,true,.6,.01,.001);
        SC_EXPECT(contact.Decide(side,0.,false,false,false,false,true)==L::Hostile);
        contact.Observe(2.,false,true,true,true,.6,.99,.99);
        SC_EXPECT(contact.Decide(side,2.,false,false,false,false,true)==L::Hostile);
        contact.Observe(34.,false,true,true,true,.6,.99,.001);
        SC_EXPECT(contact.Decide(side,34.,true,true,true,true,false)==L::Friendly);
        contact.Observe(70.,false,true,false,true,.6,.99,.001);
        SC_EXPECT(contact.Decide(side,70.,true,true,true,false,false)==L::Friendly);
        contact.Observe(105.,false,true,false,true,.6,.99,.99);
        SC_EXPECT(contact.Decide(side,105.,false,false,false,false,false)==L::Hostile);
    }
}

SC_TEST("identity: controller motion survives radio transit without crossing tracks") {
    FlightCue cue{"tail/1","AWACS",{0.,0.,4000.},0.};
    cue.controllerTrack=true;cue.motion=.7;cue.course={0.,250.,0.};
    SC_EXPECT(cue.Correlates("tail/1",30./3600.,{0.,7500.,4000.}));
    SC_EXPECT(!cue.Correlates("tail/2",30./3600.,{0.,7500.,4000.}));
    SC_EXPECT(!cue.Correlates("tail/1",30./3600.,cue.point));
    SC_EXPECT(!cue.Correlates("tail/1",46./3600.,{0.,11500.,4000.}));
    cue.point.z=0.;
    SC_EXPECT(!cue.Correlates("tail/1",30./3600.,{0.,7500.,4000.}));
    cue.unknownHeight=true;
    SC_EXPECT(cue.Correlates("tail/1",30./3600.,{0.,7500.,4000.}));
    cue.motion=0.;
    SC_EXPECT(!cue.Correlates("tail/1",30./3600.,cue.point));
}

SC_TEST("identity: radar station keeps its own fixes even when its radio circuit is busy") {
    FlightVoice net;net.selective=true;
    net.nodes["post"]={"net",{},true,180000.,true,1};
    FlightCue cue{"tail/2","sensor",{},0.};cue.local=true;
    SC_EXPECT(net.Report(1,"post",cue));
    cue.observed=30./3600.;cue.point.y=7500.;
    SC_EXPECT(!net.Report(2,"post",cue));
    const auto* plot=net.StationFix("post","tail/2");
    SC_EXPECT(plot && VectorPolicy::Quality(*plot,cue.observed)>.14);
    SC_EXPECT(!net.StationFix("other","tail/2") && net.confirmations.empty());
}

SC_TEST("identity: repeated glimpses improve recognition but a distant speck never suffices") {
    VisualRecognition eye;
    SC_EXPECT(!eye.Look(0.,6200.,10000.,.65,1.,true,true,false,.6));
    bool known=false;
    for (int t=2;t<=12;t+=2) known|=eye.Look(t,6200.,10000.,.65,1.,true,true,false,.99);
    SC_EXPECT(known);
    for (int t=14;t<=30;t+=2) SC_EXPECT(!eye.Look(t,9200.,10000.,.9,1.,true,true,false,0.));
    SC_EXPECT(!eye.Look(52.,6200.,10000.,.65,1.,true,true,false,.6));
    SC_EXPECT(eye.Look(54.,1300.,10000.,.65,1.,true,true,false,.99));
    SC_EXPECT(AirLight(5.6,6.,20.)<AirLight(6.,6.,20.) && AirLight(6.,6.,20.)<AirLight(6.4,6.,20.));
    SC_EXPECT(AirLight(20.,6.,20.)<AirLight(19.,6.,20.));
}

SC_TEST("identity: aged identification must be recovered on the same track and cannot outlive evidence") {
    AirIdentity id;
    id.Observe(0.,true,true,false,false,.7,.5,.5);
    SC_EXPECT(id.Decide("ours",0.,false,false,false,false,false)==AirLabel::Hostile);
    for (int t=12;t<=16;t+=2) {
        id.Observe(t,true,false,false,false,.7,.5,.5);
        const auto label=id.Decide("ours",t,false,false,false,false,false,false,false,t==16);
        SC_EXPECT((label==AirLabel::Hostile)==(t==16));
    }
    SC_EXPECT(id.confirmedAt==0.);
    id.BreakTrack();
    id.Observe(18.,true,false,false,false,.7,.5,.5);
    SC_EXPECT(id.Decide("ours",18.,false,false,false,false,false)!=AirLabel::Hostile);
}

SC_TEST("identity: intention alone cannot declare hostile and friend recognition vetoes an attack") {
    AirBehaviour intent;
    for (int t=0;t<=6;t+=2) intent.Observe(t,true,true);
    SC_EXPECT(intent.threat && intent.Established());
    for (bool friendly:{false,true}) {
        AirIdentity id;
        id.Observe(6.,true,false,friendly,false,.7,.9,.9);
        const auto label=id.Decide("ours",6.,false,false,false,false,false,false,false,true,true);
        SC_EXPECT(label==(friendly?AirLabel::Friendly:AirLabel::Suspect));
        const auto confirmed=id.Decide("ours",6.,true,true,false,false,false,false,false,true,true,2.);
        SC_EXPECT(confirmed==(friendly?AirLabel::Friendly:AirLabel::Hostile));
    }
    intent.Observe(8.,false,true);
    SC_EXPECT(!intent.threat);
}

SC_TEST("identity: investigation times out without clearance and a new threat reopens it") {
    IdentificationWatch watch;
    for (int t=0;t<90;t+=2) SC_EXPECT(!watch.Monitor(t,true,false,false));
    SC_EXPECT(watch.Monitor(90.,true,false,false));
    SC_EXPECT(watch.Monitor(100.,false,false,false));
    SC_EXPECT(!watch.Monitor(102.,false,false,true));
    SC_EXPECT(!watch.Monitor(104.,true,false,false));
}

SC_TEST("identity: a received controller fix corroborates only after local association") {
    for (const auto side:{"nato","ours","warsaw_pact"}) {
        AirIdentity id;
        for (int t=30;t<=34;t+=2) {
            id.Observe(t,false,false,false,false,.6,.8,.8);
            const auto result=id.Decide(side,t,false,false,true,false,false,false,false,t==34,false,0.);
            SC_EXPECT((result==AirLabel::Hostile)==(t==34));
        }
        id.Observe(38.,false,false,false,false,.6,.8,.8);
        SC_EXPECT(id.Decide(side,38.,false,false,false,false,false)==AirLabel::Hostile);
        SC_EXPECT(id.confirmedAt==0.);
        SC_EXPECT(id.Decide(side,38.,false,false,true,false,true)!=AirLabel::Hostile);
    }
}

SC_TEST("identity: an observed attack persists without renewing the initial sighting") {
    AirIdentity id;
    for (int t=2;t<=24;t+=2) {
        id.Observe(t,true,false,false,false,.7,.9,.9);
        SC_EXPECT(id.Decide("ours",t,false,false,false,t<=10,false,false,false,true,false,1.)==AirLabel::Hostile);
        SC_EXPECT(id.confirmedAt==1.);
    }
    id.Observe(50.,false,false,false,false,.7,.9,.9);
    SC_EXPECT(id.Decide("ours",50.,false,false,false,false,false)!=AirLabel::Hostile);
}

SC_TEST("identity: AWACS and ground control delivery can corroborate after the thirty second circuit") {
    for (bool awacs:{false,true}) {
        FlightVoice radio;
        radio.selective=true;
        radio.nodes["post"]={"radar",{0.,0.,8000.},true,100000.,awacs,2};
        radio.nodes["flight"]={"net",{0.,28000.,4000.},true};
        FlightCue cue{"tail/42","watch",{0.,0.,4000.},0.};
        cue.local=true;
        bool copied=false;
        const auto read=[](const std::string&){return 0.;};
        const auto log=[&](const command::AirGroundMessage& m,bool){
            if (m.received && m.to=="flight" && m.text.find("controller track")!=std::string::npos)
                copied=m.title==(awacs?"AWACS warning":"Ground control warning");
        };
        SC_EXPECT(radio.Report(0,"post",cue));
        radio.Deliver(1,30./3600.,read,log);
        SC_EXPECT(!copied && radio.confirmations.empty());
        cue.observed=90./3600.;cue.point.y=18000.;
        SC_EXPECT(radio.Report(3,"post",cue));
        radio.Deliver(4,120./3600.,read,log);
        const auto note=radio.confirmations.find({"flight","tail/42"});
        SC_EXPECT(copied && note!=radio.confirmations.end());
        if (note==radio.confirmations.end()) continue;
        AirIdentity id;
        for (int t=120;t<=124;t+=2) {
            const bool match=note->second.Correlates("tail/42",t/3600.,{0.,t*200.,4000.});
            SC_EXPECT(match);
            id.Observe(t,true,false,false,false,.7,.9,.9);
            const auto label=id.Decide(awacs?"nato":"warsaw_pact",t,false,false,match,false,false,
                                       false,false,false,false,note->second.observed*3600.);
            SC_EXPECT((label==AirLabel::Hostile)==(t==124));
        }
        SC_EXPECT(std::abs(id.confirmedAt-90.)<.001);
    }
}

SC_TEST("air association: wartime presumption follows the observer and expires on exit") {
    auto map=LoadCountryMap(data,"maps/pannonia.json");
    SC_EXPECT(map!=nullptr);
    if (!map) return;
    const Vec3 capital{0.,0.,3000.},west{-210000.,0.,3000.},north{0.,220000.,3000.};
    SC_EXPECT(ObservedZone(map.get(),true,"nato",west,200.)==AirZone::Opposing);
    SC_EXPECT(ObservedZone(map.get(),true,"warsaw_pact",{146618.,-5324.,1200.},400.)==AirZone::Uncertain);
    SC_EXPECT(ObservedZone(map.get(),true,"warsaw_pact",north,200.)==AirZone::Opposing);
    SC_EXPECT(ObservedZone(map.get(),true,"nato",north,200.)==AirZone::Other);
    SC_EXPECT(ObservedZone(map.get(),false,"warsaw_pact",north,200.)==AirZone::Defended);
    SC_EXPECT(ObservedZone(map.get(),true,"nato",capital,200.)==AirZone::Defended);
    SC_EXPECT(ObservedZone(map.get(),false,"rebels",capital,200.)==AirZone::Uncertain);
    SC_EXPECT(ObservedZone(map.get(),false,"nato",capital,300000.)==AirZone::Uncertain);
    for (const auto* side:{"nato","warsaw_pact","neutral"}) {
        const auto enemy=ObservedZone(map.get(),false,side,capital,200.);
        SC_EXPECT(enemy==AirZone::Opposing);
        AirIdentity id;
        const auto assess=[&](int t,AirZone zone,bool established,bool mixed=false){
            id.Observe(t,true,false,false,false,.8,.5,.9);
            return id.Decide(side,t,false,false,false,false,mixed,false,false,established,
                             false,-1.,nullptr,AirspaceIntent(zone,established));
        };
        SC_EXPECT(assess(0,enemy,false)!=AirLabel::Hostile);
        SC_EXPECT(assess(2,enemy,true,true)!=AirLabel::Hostile);
        SC_EXPECT(assess(4,enemy,true)==AirLabel::Hostile);
        SC_EXPECT(assess(6,AirZone::Defended,true)!=AirLabel::Hostile);
        SC_EXPECT(assess(8,AirZone::Uncertain,true)!=AirLabel::Hostile);
        SC_EXPECT(assess(10,AirZone::Other,true)!=AirLabel::Hostile);
    }
}

SC_TEST("air association: anonymous crossing retains two parents and withholds clearance through split") {
    AirTrackBook book;
    const auto pair=[](double x,double y){
        return std::vector<AirPlot>{{{x,0.,1200.},90.},{{y,0.,1200.},90.}};
    };
    const auto start=book.Associate(0.,pair(-800.,800.));
    book.Associate(2.,pair(-400.,400.));
    const auto joined=book.Associate(4.,pair(0.,0.));
    SC_EXPECT(joined[0].Hold() && joined[1].Hold() && joined[0].group==joined[1].group);
    const auto split=book.Associate(6.,pair(-400.,400.));
    SC_EXPECT(split[0].number==start[1].number && split[1].number==start[0].number);
    SC_EXPECT(split[0].state==Association::Separating && split[1].Hold());
    const auto again=book.Associate(8.,pair(800.,-800.));
    SC_EXPECT(!again[0].Hold() && again[0].state==Association::Reacquired);
    SC_EXPECT(again[0].number==start[0].number && again[1].number==start[1].number);
    const auto stale=book.Associate(28.,pair(800.,-800.));
    SC_EXPECT(stale[0].number!=again[0].number && stale[1].number!=again[1].number);
}

SC_TEST("air association: transitive group, altitude resolution and independent observers") {
    AirTrackBook radar,eye;
    std::vector<AirPlot> plots={{{0.,0.,600.},100.},{{85.,0.,600.},100.},
                                {{170.,0.,600.},100.},{{0.,0.,1000.},100.}};
    const auto merged=radar.Associate(1.,plots);
    for (int i=0;i<3;++i) {
        SC_EXPECT(merged[i].count==3 && merged[i].group==merged.front().number);
        SC_EXPECT(merged[i].point.x==85. && merged[i].Hold());
    }
    SC_EXPECT(!merged[3].Hold());
    for (auto& plot:plots) plot.resolution=20.;
    for (const auto& b:eye.Associate(1.,plots)) SC_EXPECT(!b.Hold());
}

SC_TEST("air association: one ambiguous return cannot grant a declaration even in opposing territory") {
    AirTrackBook book;
    book.Associate(0.,{{{-300.,0.,0.},120.},{{300.,0.,0.},120.}});
    const auto single=book.Associate(2.,{{{0.,0.,0.},120.}});
    SC_EXPECT(single[0].state==Association::Confused);
    for (const bool friendly:{false,true}) {
        AirIdentity id;
        id.Observe(2.,true,false,friendly,false,.9,.8,.9);
        const auto label=id.Decide("ours",2.,true,true,true,true,false,true,true,true,true,
                                    2.,nullptr,AirspaceIntent(AirZone::Opposing,true),single[0].Hold());
        SC_EXPECT(label==(friendly?AirLabel::Friendly:AirLabel::Bogey));
    }
}

SC_TEST("air association: controllers reject overlapping plots only on the same circuit") {
    FlightVoice desk;
    desk.selective=true;
    desk.nodes["west"].reach=60000.;
    desk.nodes["east"].reach=60000.;
    FlightCue a{"one","",Vec3{100.,200.,1000.},1.,-1,false,false,true};
    auto b=a;b.subject="two";b.point.x+=250.;
    desk.Report(2,"west",a);desk.Report(2,"east",a);desk.Report(2,"west",b);
    SC_EXPECT(!desk.StationFix("west","one") && !desk.StationFix("west","two"));
    SC_EXPECT(desk.StationFix("east","one"));
    b.observed+=10./3600.;b.point.z+=1000.;
    desk.Report(3,"west",b);
    SC_EXPECT(desk.StationFix("west","one"));
    command::SectorReport left=*desk.StationFix("east","one");
    auto right=left;right.subject="three";right.pos.z=0.;
    SC_EXPECT(OverlappingReports(left,right));
    right.observed+=20./3600.;
    SC_EXPECT(!OverlappingReports(left,right));
}

SC_TEST("silent intercept needs credible support and reopens before local acquisition") {
    InterceptChoice x;
    x.eligible=true;x.skill=.85;x.search_m=20000.;
    InterceptCue cue;
    auto& r=cue.report;
    r.subject="raid/2/1/member/1";r.pos.x=45000.;r.sigma=1800.;
    SilentIntercept pilot;
    SC_EXPECT(!pilot.Update(0.,{},cue,x,0.,0.) && !pilot.holding);
    r.controller="sector";r.friendly=true;
    SC_EXPECT(!pilot.Update(0.,{},cue,x,0.,0.));
    r.friendly=false;r.sigma=8000.;
    SC_EXPECT(!pilot.Update(0.,{},cue,x,0.,0.));
    r.sigma=1800.;cue.linked=true;
    SC_EXPECT(pilot.Update(0.,{},cue,x,0.,1.) && pilot.holding && pilot.listen_only);
    r.subject="raid/2/1/member/2";r.observed=2./3600.;
    SC_EXPECT(!pilot.Update(2./3600.,{},cue,x,1.,1.) && pilot.holding);
    SC_EXPECT(pilot.Update(4./3600.,{30000.,0.,0.},cue,x,0.,1.) && !pilot.holding && !pilot.listen_only);
    r.observed=6./3600.;
    SC_EXPECT(!pilot.Update(r.observed,{},cue,x,0.,0.) && !pilot.holding);
}

SC_TEST("a new sector can continue the same silent assignment but cannot transfer it to another flight") {
    InterceptChoice x;
    x.eligible=true;x.search_m=20000.;
    InterceptCue cue;
    cue.linked=true;
    auto& r=cue.report;
    r.controller="sector1_cp";r.subject="raid/9/1/member/1";r.pos.x=60000.;r.sigma=1500.;
    SilentIntercept pilot;
    SC_EXPECT(pilot.Update(0.,{},cue,x,0.,1.) && pilot.holding);
    r.controller="sector2_cp";r.observed=20./3600.;r.subject="raid/9/1/member/2";
    auto legacy=pilot;
    SC_EXPECT(!pilot.Update(30./3600.,{},cue,x,1.,1.) && pilot.holding && pilot.listen_only);
    SC_EXPECT(pilot.post==r.controller);
    x.allow_handoff=false;
    SC_EXPECT(legacy.Update(30./3600.,{},cue,x,0.,0.) && !legacy.holding);
    x.allow_handoff=true;
    r.subject="raid/9/2/member/1";
    SC_EXPECT(pilot.Update(32./3600.,{},cue,x,0.,0.) && !pilot.holding);
}

SC_TEST("silent intercept breaks on stale control, danger, guidance, contact or reassignment") {
    for (int scenario=0;scenario<7;++scenario) {
        SilentIntercept pilot;
        InterceptChoice x;
        x.eligible=true;x.search_m=40000.;
        InterceptCue cue;
        auto& r=cue.report;
        r.controller="awacs";r.subject="tail/3";r.pos.x=62000.;r.sigma=1000.;cue.airborne=true;
        SC_EXPECT(pilot.Update(0.,{},cue,x,0.,1.) && pilot.holding && !pilot.listen_only);
        const double h=(scenario==0?62.:2.)/3600.;
        x.alarm=scenario==1;x.guiding=scenario==2;x.local=scenario==3;
        if (scenario==4) r.subject="tail/4";
        if (scenario==5) x.eligible=false;
        if (scenario==6) r.observed=h+1./3600.;
        SC_EXPECT(pilot.Update(h,{},cue,x,0.,0.) && !pilot.holding);
    }
}

SC_TEST("silent intercept records past transmitter state and does not reroll a declined approach") {
    SilentIntercept pilot;
    InterceptChoice x;
    x.eligible=true;x.search_m=20000.;
    InterceptCue cue;
    auto& r=cue.report;
    r.controller="gci";r.subject="tail/7";r.pos.x=55000.;r.sigma=1200.;
    SC_EXPECT(!pilot.Update(0.,{},cue,x,1.,0.));
    SC_EXPECT(!pilot.Update(2./3600.,{},cue,x,0.,0.) && !pilot.holding);
    pilot.Record(0.,false);pilot.Record(4./3600.,true);pilot.Record(20./3600.,false);
    SC_EXPECT(!pilot.OffAt(3./3600.,true) && pilot.OffAt(5./3600.,false) && !pilot.OffAt(20./3600.,true));
    r.observed=61./3600.;
    SC_EXPECT(pilot.Update(r.observed,{},cue,x,0.,0.) && pilot.holding && pilot.listen_only);
}

SC_TEST("air command keeps flights distinct, waits for both receipts and loses failed desks") {
    command::AirPicture net;
    command::AirPlot p;
    auto& r=p.fix;
    r.raid=2;r.subject="raid/2/1/member/1";r.source="rc/p18/1";
    r.controller="sector";r.receiver=1;r.due=10./3600.;
    net.Send(p);
    r.subject="raid/2/2/member/1";net.Send(p);
    int changes=0;
    const auto step=[&](double t,bool up,const char* hq) {
        net.Step(t/3600.,hq,10.,[&](std::size_t i){return up && i==1;},
                 [&](const command::AirPlot&,bool,bool){++changes;});
    };
    step(9.,true,"hq");
    SC_EXPECT(net.Sectors().empty() && changes==0);
    step(10.,true,"hq");
    SC_EXPECT(net.Sectors().size()==2 && net.National().empty());
    step(20.,true,"hq");
    SC_EXPECT(net.National().size()==2 && changes==4);
    const auto number=net.National().at("raid/2/2").number;
    r.subject="raid/2/2/member/2";r.observed=15./3600.;r.due=25./3600.;
    net.Send(p);step(25.,true,"hq");step(35.,true,"hq");
    SC_EXPECT(net.National().at("raid/2/2").number==number);
    p.advisory=true;r.observed=16./3600.;r.due=36./3600.;net.Send(p);
    step(36.,true,"hq");
    SC_EXPECT(net.Sectors().at("sector/raid/2/2").fix.observed==15./3600.);
    step(40.,true,"");
    SC_EXPECT(net.National().empty() && net.Sectors().size()==2);
    step(41.,false,"");
    SC_EXPECT(!net.Pending());
}

SC_TEST("air command delayed sighting cannot vector, copied loss cancels a pending handoff") {
    command::AirPicture net;
    command::AirPlot p;
    p.fix.subject="raid/7/1/member/2";p.fix.raid=7;p.fix.controller="east";
    const auto step=[&](double t) {
        net.Step(t/3600.,"hq",10.,[](std::size_t){return true;},[](const command::AirPlot&,bool,bool){});
    };
    net.Send(p);step(0.);
    net.ReportLoss("east",p.fix.subject,1./3600.);
    step(10.);SC_EXPECT(!net.Pending());
    p.kind=command::AirSource::Observer;p.advisory=true;p.fix.due=300./3600.;net.Send(p);
    step(299.);SC_EXPECT(net.Sectors().empty());
    step(300.);step(310.);
    SC_EXPECT(net.National().size()==1 && !net.National().begin()->second.Usable(310./3600.));
    step(431.);SC_EXPECT(!net.Pending());
}

SC_TEST("air command maintains motion when different sets and members alternate faster than ten seconds") {
    command::AirPicture net;
    command::AirPlot p;
    p.fix.controller="west";p.fix.raid=3;p.fix.sigma=100.;
    for (int t=0;t<=24;t+=2) {
        p.fix.source=t%6?"p18":"p14";
        p.fix.subject=t%4?"raid/3/1/member/1":"raid/3/1/member/2";
        p.fix.pos.x=200.*t+(t%4?0.:3000.);
        p.fix.due=p.fix.observed=t/3600.;
        net.Send(p);
        net.Step(p.fix.due,"hq",10.,[](std::size_t){return true;},[](const command::AirPlot&,bool,bool){});
    }
    for (const auto* board:{&net.National(),&net.Sectors()}) {
        const auto& r=board->begin()->second.fix;
        SC_EXPECT(r.confidence>.5 && std::abs(r.estimated_velocity.x-200.)<.01);
    }
}

SC_TEST("ground reports count independent sites at each receipt, never promote to control") {
    command::AirPicture net;
    command::AirPlot p;
    p.kind=command::AirSource::Observer;
    auto& r=p.fix;
    r.controller="west";r.subject="raid/3/1/member/1";r.raid=3;r.source="watch/one";r.sigma=1500.;
    const auto step=[&](double t) {
        net.Step(t/3600.,"hq",10.,[](std::size_t){return true;},[](const command::AirPlot&,bool,bool){});
    };
    net.Send(p);step(0.);step(10.);
    const auto& top=net.National().at("raid/3/1");
    SC_EXPECT(top.Reliability()==.10 && top.PlanningWeight()==0. && !top.Usable(10./3600.));
    r.controller="east";r.due=11./3600.;net.Send(p);step(11.);step(21.);
    SC_EXPECT(top.observers==1);
    r.source="watch/two";r.controller="west";r.due=22./3600.;net.Send(p);step(22.);
    SC_EXPECT(net.Sectors().at("west/raid/3/1").observers==2 && top.observers==1);
    step(32.);
    SC_EXPECT(top.observers==2 && top.Reliability()==.35 && top.PlanningWeight()>.0);
    SC_EXPECT(top.received==10./3600. && !top.Usable(32./3600.));
    r.source="watch/three";r.pos.x=25000.;r.due=33./3600.;net.Send(p);step(33.);step(43.);
    SC_EXPECT(top.observers==2);
    r.pos.x=1000.;r.friendly=true;r.due=44./3600.;net.Send(p);step(44.);step(54.);
    SC_EXPECT(top.observers==2);
    r.friendly=false;r.due=55./3600.;net.Send(p);step(55.);step(65.);
    SC_EXPECT(top.observers==3 && top.Reliability()==.50 && !top.Usable(65./3600.));
    step(131.);
    SC_EXPECT(net.National().empty());
}

SC_TEST("late ground evidence boosts a primary fix without changing its position, motion or expiry") {
    for (auto kind:{command::AirSource::Radar,command::AirSource::Pilot,command::AirSource::Battery}) {
        command::AirPicture net;
        command::AirPlot p;
        p.kind=kind;
        auto& r=p.fix;
        r.controller="west";r.subject="raid/4/2/member/1";r.raid=4;r.source="radar/p18/1";
        r.observed=r.due=20./3600.;r.pos.x=850.;
        int changed=0;
        const auto step=[&](double t) {
            net.Step(t/3600.,"hq",10.,[](std::size_t){return true;},
                [&](const command::AirPlot& track,bool national,bool lost){
                    if (national && !lost && track.confidence_update) ++changed;
                });
        };
        net.Send(p);step(20.);step(30.);
        const auto& top=net.National().at("raid/4/2");
        const auto expiry=top.Expiry();
        p.kind=command::AirSource::Observer;r.observed=0.;r.due=40./3600.;r.pos.x=2700.;r.source="radar";
        net.Send(p);step(40.);step(50.);
        SC_EXPECT(top.Reliability()==.80 && changed==0);
        r.source="watch/independent";r.due=60./3600.;net.Send(p);step(60.);
        SC_EXPECT(top.Reliability()==.80);
        step(70.);
        SC_EXPECT(changed==1 && top.Reliability()==.90 && top.PlanningWeight()>1.);
        SC_EXPECT(top.fix.pos.x==850. && top.fix.confidence==0. && top.Expiry()==expiry);
        step(111.);
        SC_EXPECT(net.National().empty());
    }
}

SC_TEST("historic radar support uses observation time, leaves ground evidence advisory, preserves old saves") {
    for (bool modern:{true,false}) for (double dt:{10.,80.}) {
        command::AirPicture net;net.Corroboration(modern);
        command::AirPlot p;
        auto& r=p.fix;
        r.controller="west";r.subject="raid/8/1";r.source="radar/p18/1";r.raid=8;
        const auto step=[&](double t) {
            net.Step(t/3600.,"hq",10.,[](std::size_t){return true;},[](const command::AirPlot&,bool,bool){});
        };
        net.Send(p);step(0.);step(10.);step(91.);
        p.kind=command::AirSource::Observer;r.source="watch/farm";r.observed=dt/3600.;r.due=250./3600.;
        net.Send(p);step(250.);step(260.);
        const auto& top=net.National().at("raid/8/1");
        SC_EXPECT(!top.Usable(260./3600.) && top.advisory);
        SC_EXPECT(top.Reliability()==(!modern?.25:dt<60.?.60:.10));
        SC_EXPECT(top.PlanningWeight()==(!modern?.2:dt<60.?.4:0.));
    }
}

SC_TEST("ground spotting gets harder in darkness and at altitude, rural messages arrive later") {
    using W=command::Watcher;
    for (const auto role:{W::Civilian,W::Reservist,W::Sentry,W::GunCrew}) {
        const command::GroundWatch watch{role};
        SC_EXPECT(watch.Delay(15000.,.5)>watch.Delay(0.,.5));
        SC_EXPECT(watch.Detection(2000.,500.,1.)>watch.Detection(2000.,500.,.17));
        SC_EXPECT(watch.Recognition(3000.,300.,1.)>watch.Recognition(3000.,2600.,1.));
        SC_EXPECT(watch.Detection(12000.,500.,1.)==0. && watch.Recognition(6000.,5500.,1.)==0.);
    }
}
const std::string theatre = "air_war/theatre_pannonia_supply.json";
const std::string kReviewFaction = "air_war/faction_nato.json";

SC_TEST("orbit pass: stations depart during the campaign and use actual fields") {
    for (const std::string faction:{"nato","warsaw_pact"}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,"air_war/faction_"+faction+".json",d,&error));
        auto campaign=std::make_unique<AirCampaign>();
        SC_EXPECT(campaign->Init(d,6,&error));
        std::set<FlightRole> roles;
        for (const auto& p:campaign->Packages()) {
            if (p.tactic!="Station") continue;
            const auto& f=p.flights.front();
            roles.insert(f.role);
            SC_EXPECT(f.route.size()>=3 && f.route.front().t_h>=0.);
            SC_EXPECT(f.route.front().tag=="takeoff" && f.route.back().tag=="land");
            SC_EXPECT(Dist2d(f.route.front().pos,f.route.back().pos)<1.);
            for (std::size_t k=1;k<f.route.size();++k) SC_EXPECT(f.route[k].t_h>f.route[k-1].t_h);
        }
        SC_EXPECT(roles.count(FlightRole::Cap) && roles.count(FlightRole::Elint));
        SC_EXPECT(roles.count(FlightRole::Tanker)==(faction=="nato"?1u:0u));
    }
}

SC_TEST("identity: continuous defence cannot lose a strike aircraft to an unarmed target roll") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    d.tuning.values["attrition.target_guns_site"]=100.;
    d.tuning.values["attrition.max_per_pass"]=1.;
    for (bool continuous:{true,false}) {
        auto truth=campaign->Truth();auto posture=campaign->Posture();
        Package p;p.id=900;p.kind=MissionKind::Strike;p.tot_h=.01;p.target_object="javor_airbase";
        Flight f;f.aircraft="f111f";f.count=1;f.weapon="durandal";f.weapons=2;
        f.delivery=Delivery::Laydown;f.release_index=1;f.aim_pos=truth.at(d.theatre.IndexOf(p.target_object)).pos;
        f.route={{{-408000.,0.,0.},200.,0.,"entry"},{f.aim_pos,200.,.01,"target"},{{-392000.,0.,0.},200.,.02,"exit"}};
        p.flights.push_back(f);
        ResolveContext rc;rc.data=&d;rc.posture=&posture;rc.staff=&campaign->Staff();rc.truth=&truth;
        rc.continuous_surface=continuous;
        for (auto& obj:truth) if (obj.id!=p.target_object) obj.function=0.;
        Resolver resolver;PackageRun run;
        resolver.Begin(p,rc,run,Rng(77));
        resolver.StepTo(p,rc,run,.01001);
        SC_EXPECT(run.out.losses.empty()==continuous);
        SC_EXPECT(run.impacts.empty()!=continuous);
        if (!run.out.losses.empty()) SC_EXPECT(run.out.losses.front().abstract_guns);
    }
}

SC_TEST("support runs: the airborne CAS pair uses the designated squadron and existing reserves") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    d.tuning.values["ground.mode"]=1.;
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    auto check=[](const AirC2& c2,int pairs,int budget) {
        int found=0,total=0;
        for (const auto& pool:c2.Pools()) {
            total+=pool.aircraft;
            if (!pool.close_support) continue;
            ++found;
            SC_EXPECT(pool.airborne && pool.aircraft==2 && pool.squadron=="a10_sqn");
        }
        SC_EXPECT(found==pairs && total<=budget);
    };
    check(campaign->C2(),1,1000);
    for (int k=0;k<4;++k) {
        AirC2 alert;
        // A fresh pool allocation with a larger general squadron than the designated one.
        AirStaff staff=campaign->Staff();
        Rng rng(70);
        alert.Init(d,staff,rng,Rng(71),0.);
        const auto& squadrons=campaign->Squadrons();
        std::vector<double> held;
        for (const auto& squadron:squadrons) held.push_back(squadron.aircraft=="a10a"?(k==1?1.9:2.):4.);
        alert.BuildPools(squadrons,held,k==2?9:90,0.,24.,0,k!=3);
        check(alert,k==0?1:0,k==2?1:10);
    }
}

SC_TEST("support runs: loaded approach keeps the release booking and respects the flight envelope") {
    AircraftType type;
    type.max_mps=200.;type.cruise_mps=170.;type.attack_mps=180.;
    type.accel_mps2=2.5;type.climb_mps=30.;
    Flight flight;flight.release_index=2;
    flight.route={{{0.,0.,0.},25.,.95,"ip"},{{20000.,0.,0.},25.,.99,"pull_up"},
                  {{21000.,0.,0.},900.,1.,"target"},{{31000.,0.,0.},80.,1.1,"egress"}};
    TimeSupportApproach(flight,type);
    const auto& r=flight.route;
    SC_EXPECT(r[2].t_h==1. && r[3].t_h==1.1 && r[1].agl_m==25. && r[2].agl_m==900.);
    SC_EXPECT((r[2].t_h-r[1].t_h)*3600.>48. && (r[1].t_h-r[0].t_h)*3600.>=144.-1.e-6);
    SC_EXPECT(r[0].leg_mps>0. && r[0].leg_mps<145.);
    const double start=r.front().t_h;
    TimeSupportApproach(flight,type);
    SC_EXPECT(std::abs(start-r.front().t_h)<1.e-10);
}

SC_TEST("support runs: a helicopter pair staggers the rise and remasks on recall") {
    using Profile=SupportProfile;
    SC_EXPECT(Profile::Order(false,false,300.,false)==Profile::Low);
    SC_EXPECT(Profile::Order(false,true,1200.,false)==Profile::Rise);
    SC_EXPECT(Profile::Order(false,true,1200.,true)==Profile::Low);
    SC_EXPECT(Profile::Order(false,true,400.,true)==Profile::Rise);
    SC_EXPECT(Profile::Order(true,true,400.,true)==Profile::Mask);
}

SC_TEST("support runs: Su-25 and A-10 releases, threat retention and delayed rocket impacts are per aircraft") {
    for (const bool pact:{false,true}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,pact?"air_war/faction_warsaw_pact.json":kReviewFaction,d,&error));
        auto campaign=std::make_unique<AirCampaign>();
        SC_EXPECT(campaign->Init(d,6,&error));
        Package p;p.id=901;p.kind=MissionKind::Cas;p.tot_h=.01;p.support_run=true;
        Flight f;f.role=FlightRole::Strike;f.aircraft=pact?"su25":"a10a";f.count=3;
        f.weapon=pact?"s8":"hydra70";f.weapons=2;f.delivery=Delivery::GentleDive;f.release_index=1;
        f.aim_pos={-400000.,0.,0.};
        const Vec3 fix{-401800.,0.,200.};
        f.route={{{-408000.,0.,0.},200.,0.,"ip"},{fix,200.,.01,"target"},{{-392000.,0.,0.},200.,.05,"egress"},
                 {{-356000.,0.,0.},100.,.15,"exit"}};
        p.flights.push_back(f);
        auto truth=campaign->Truth();auto posture=campaign->Posture();
        ResolveContext rc;rc.data=&d;rc.posture=&posture;rc.staff=&campaign->Staff();rc.truth=&truth;
        rc.continuous_surface=true;
        Resolver resolver;PackageRun run;
        resolver.Begin(p,rc,run,Rng(77));
        auto& fl=p.flights[0];
        // A spare load has already gone. The pending salvo can use only what remains.
        fl.racks[1].payload=1;
        fl.racks[2].AssessRisk(.01,true,false,false,true);
        fl.racks[3].AssessRisk(.01,false,false,false,true);
        for (int i=1;i<=2;++i) fl.flown[i].emplace_back(.01,fix);
        fl.flown[3]={{.01,fix-Vec3{8000.,0.,0.}},{.01+50./3600.,fix}};
        resolver.StepTo(p,rc,run,.01+2./3600.);
        SC_EXPECT(fl.racks[1].payload==0 && fl.racks[1].salvo==1 && run.impacts.size()==1);
        if (run.impacts.size()!=1) continue;
        const auto hit=run.impacts.front();
        SC_EXPECT(hit.member==1 && hit.time>.01+6./3600. && hit.time<.01+9./3600.);
        SC_EXPECT(fl.racks[2].payload==2 && fl.racks[3].payload==2);
        fl.aim_pos.x+=4000.;
        resolver.StepTo(p,rc,run,.01+26./3600.);
        SC_EXPECT(run.impacts.empty() && run.out.last_target_impact_h==hit.time);
        SC_EXPECT(hit.aim.x==-400000. && fl.aim_pos.x==-396000.);
        SC_EXPECT(!fl.racks[2].approaching && !fl.racks[2].salvo && fl.racks[2].payload==2);
        SC_EXPECT(fl.racks[3].late && fl.racks[3].approaching);
        resolver.StepTo(p,rc,run,.01+55./3600.);
        SC_EXPECT(run.impacts.size()==1);
        if (run.impacts.size()!=1) continue;
        const auto later=run.impacts.front();
        SC_EXPECT(later.member==3 && later.aim.x==-396000. && later.time>hit.time);
        resolver.StepTo(p,rc,run,later.time+1.e-7);
        SC_EXPECT(fl.racks[3].salvo==2 && !fl.racks[3].payload && run.impacts.empty());
        SC_EXPECT(run.out.last_target_impact_h>hit.time && fl.racks[2].payload==2);
    }
}

SC_TEST("combined arms: a repelled pilot retains stores and a vehicle kill removes only its victim") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    Package p;p.id=900;p.kind=MissionKind::Cas;p.tot_h=.01;
    Flight f;f.aircraft="f111f";f.count=3;f.weapon="durandal";f.weapons=2;
    f.delivery=Delivery::Laydown;f.release_index=1;f.aim_pos={-400000.,0.,0.};
    f.route={{{-408000.,0.,0.},200.,0.,"entry"},{f.aim_pos,200.,.01,"target"},{{-392000.,0.,0.},200.,.02,"exit"}};
    p.flights.push_back(f);
    auto truth=campaign->Truth();auto posture=campaign->Posture();
    ResolveContext rc;rc.data=&d;rc.posture=&posture;rc.staff=&campaign->Staff();rc.truth=&truth;
    int calls=0;
    rc.continuous_surface=true;
    rc.defend_pass=[&](const Vec3&,double,bool,std::uint64_t) {
        using Fire=simcore::groundwar::VehicleFire;
        Fire shot;shot.shooter="gv/own/test";
        ++calls;
        shot.effect=calls==1?Fire::Effect::Repel:calls==2?Fire::Effect::Down:Fire::Effect::Harass;
        return shot;
    };
    Resolver resolver;PackageRun run;
    resolver.Begin(p,rc,run,Rng(77));
    resolver.StepTo(p,rc,run,.01001);
    const auto& fl=p.flights.front();
    SC_EXPECT(calls==3 && fl.lost==1 && run.out.losses.size()==1);
    if (!run.out.losses.empty()) SC_EXPECT(run.out.losses.front().slot==2 && run.out.losses.front().mount=="gv/own/test" && !run.out.losses.front().officer);
    SC_EXPECT(fl.withdrawn.count(1)==1 && fl.racks[1].payload>0 && fl.racks[3].payload==0);
    SC_EXPECT(run.impacts.size()==1 && run.impacts.front().member==3);
    resolver.StepTo(p,rc,run,.019);
    SC_EXPECT(calls==3 && run.impacts.empty() && run.out.losses.size()==1);
}

SC_TEST("orbit pass: four Durandal carriers receive independent timed outcomes on empty ground") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    Package p;p.id=900;p.kind=MissionKind::Strike;p.tot_h=.01;
    Flight f;f.aircraft="f111f";f.count=4;f.weapon="durandal";f.weapons=2;
    f.delivery=Delivery::Laydown;f.release_index=1;f.aim_pos={-400000.,0.,0.};
    f.route={{{-408000.,0.,0.},200.,0.,"entry"},{f.aim_pos,200.,.01,"target"},{{-392000.,0.,0.},200.,.02,"exit"}};
    p.flights.push_back(f);
    auto truth=campaign->Truth();auto posture=campaign->Posture();
    ResolveContext rc;rc.data=&d;rc.posture=&posture;rc.staff=&campaign->Staff();rc.truth=&truth;
    Resolver resolver;PackageRun run;
    resolver.Begin(p,rc,run,Rng(77));
    resolver.StepTo(p,rc,run,.01001);
    std::set<int> slots;
    for (const auto& event:run.impacts) {
        slots.insert(event.member);
        SC_EXPECT(event.count==1 && event.time>.011);
    }
    SC_EXPECT(slots==std::set<int>({1,2,3,4}));
    resolver.StepTo(p,rc,run,.019);
    SC_EXPECT(run.impacts.empty() && run.out.hit_nothing);
}

SC_TEST("individual stores: ARM reach follows the year fit and release altitude") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    const auto& weasel=*d.faction.Aircraft("f4g");
    const auto& phantom=*d.faction.Aircraft("f4e");
    double minimum=0.;
    SC_EXPECT(d.ArmReach(weasel,100.,&minimum)==18000. && minimum==5000.);
    SC_EXPECT(d.ArmReach(weasel,6000.)==90000.);
    SC_EXPECT(d.ArmReach(weasel,3000.)>d.ArmReach(phantom,3000.));
    SC_EXPECT(d.ArmReach(phantom,100.)==5000.);
    d.theatre.year=1988;
    SC_EXPECT(d.ArmReach(weasel,10000.)==d.warning_library->arms.at(weasel.ArmEm(1988)).max_range_m);
}

SC_TEST("individual stores: withdrawn suppression crews retain only their own defensive shots") {
    for (auto role:{FlightRole::Hunter,FlightRole::Sead,FlightRole::Dead}) {
        Flight f;f.role=role;f.count=2;f.arms=4;f.IssueStores();
        f.withdrawn={1,2};f.breakOff=true;
        SC_EXPECT(!f.ActingLead() && !f.AvailableArms() && !f.SpendArm(1));
        SC_EXPECT(f.SpendArm(1,true) && f.SpendArm(1,true) && !f.SpendArm(1,true));
        SC_EXPECT(f.racks[2].antiRadar==2 && !f.OnTask(1));
        f.members={0,2};
        SC_EXPECT(!f.SpendArm(2,true) && !f.DefensiveArm(0));
    }
    Flight strike;strike.role=FlightRole::Strike;strike.arms=2;strike.IssueStores();
    SC_EXPECT(!strike.SpendArm(1,true));
}

SC_TEST("individual stores: Tiger 20 cannot borrow its wingman’s last weapon") {
    Flight flight;
    flight.count=2;flight.arms=4;flight.weapons=2;flight.weapon="mk82";
    flight.role=FlightRole::Hunter;flight.aim_key="osa_23";
    flight.IssueStores();
    SC_EXPECT(!flight.CanSuppress(1,false,false));
    SC_EXPECT(flight.CanSuppress(1,false,true));
    SC_EXPECT(flight.SpendArm(1));
    SC_EXPECT(!flight.CanSuppress(1,false,true));
    SC_EXPECT(flight.CanSuppress(1,true,false));
    SC_EXPECT(flight.SpendArm(1));
    SC_EXPECT(!flight.SpendArm(1));
    SC_EXPECT(flight.AvailableArms()==2);
    SC_EXPECT(flight.GroundManifest(1,"Shrike")=="Shrike × 0 · mk82 × 2");
    SC_EXPECT(flight.GroundManifest(2,"Shrike")=="Shrike × 2 · mk82 × 2");
    flight.withdrawn.insert(2);
    SC_EXPECT(!flight.SpendArm(2) && flight.AvailableArms()==0);
    flight.withdrawn.clear();
    flight.members={0,2};flight.lost=1;
    SC_EXPECT(!flight.SpendArm(2) && flight.AvailableArms()==0);
}

SC_TEST("individual stores: all factions conserve uneven loads and reject invalid slots") {
    for (const std::string faction:{"nato","warsaw_pact","neutral","rebels"}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,"air_war/faction_"+faction+".json",d,&error));
        for (int count=1;count<=6;++count) for (int total=0;total<=12;++total) {
            Flight flight;flight.count=count;flight.arms=total;flight.IssueStores();
            SC_EXPECT(!flight.SpendArm(0) && !flight.SpendArm(count+1));
            SC_EXPECT(flight.AvailableArms()==total);
            int fired=0;
            for (int slot=1;slot<=count;++slot) {
                while (flight.SpendArm(slot)) ++fired;
                SC_EXPECT(fired+flight.AvailableArms()==total);
            }
            SC_EXPECT(fired==total);
        }
    }
}

SC_TEST("outer air: stores, fuel and altitude affect available performance") {
    const auto loaded=AirProfile::At(600.,9.,95.,300.,1.,1.);
    const auto clean=AirProfile::At(600.,9.,95.,300.,.4,0.);
    const auto high=AirProfile::At(600.,9.,95.,7200.,.4,0.);
    SC_EXPECT(loaded.ceiling<clean.ceiling && loaded.flow>clean.flow);
    SC_EXPECT(loaded.climb<clean.climb && loaded.Pace(200.,490.,2.)<clean.Pace(200.,490.,2.));
    SC_EXPECT(high.flow<clean.flow && high.accel<clean.accel && high.ceiling>clean.ceiling);
    SC_EXPECT(clean.Pace(220.,100.,1.)>100.);
}

SC_TEST("outer air: national campaigns have only their own exterior stations") {
    for (const std::string side:{"nato","warsaw_pact"}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,"air_war/faction_"+side+".json",d,&error));
        int fields=0,batteries=0,radars=0;
        for (const auto& site:d.OuterSites()) {
            SC_EXPECT(site.id.find(side+"_")==0);
            if (site.field) ++fields;
            else if (site.battery) ++batteries;
            else ++radars;
        }
        SC_EXPECT(fields==4 && batteries==3 && radars==3);
        d.outer_air=false;
        SC_EXPECT(d.OuterSites().empty());
    }
}

SC_TEST("watch policy: independent decisions require distinct qualifying casualties") {
    DefenceWatch w;
    FireEquipment item;
    item.role="power";item.id="spare";SC_EXPECT(!w.Confirm("A",item));
    item.role="search";item.id="one";SC_EXPECT(w.Confirm("A",item));
    SC_EXPECT(!w.Confirm("A",item) && !w.Threshold());
    item.role="height";item.id="two";SC_EXPECT(w.Confirm("B",item) && w.Threshold());
    DefenceWatch armed;
    item.role="telar";
    for (int i=0;i<3;++i) {
        SC_EXPECT(!armed.Threshold());
        item.id=std::to_string(i);SC_EXPECT(armed.Confirm("C",item));
    }
    SC_EXPECT(armed.Threshold());
    DefenceWatch::Desk eager,slow;
    eager.officer.def.traits.creativity=1.;
    slow.officer.def.traits.creativity=0.;
    SC_EXPECT(eager.Willingness(3)>slow.Willingness(3));
    int calls=0,yes=0;
    auto emit=[&](const std::string&,const std::string&,const std::string&) {++calls;};
    for (unsigned seed=0;seed<100;++seed) {
        auto first=slow,again=slow;
        w.Review(first,3,seed,emit);
        w.Review(first,4,seed,emit);
        w.Review(again,3,seed,emit);
        SC_EXPECT(first.adopted==again.adopted);
        if (first.adopted) ++yes;
    }
    SC_EXPECT(yes>0 && yes<100 && calls==200);
}

SC_TEST("watch policy: restricted sweeps retain support and respect disabled components on both sides") {
    for (bool nato:{true,false}) {
        AirWarData::OuterSite site;
        site.id="fixture";site.battery=false;site.field=false;
        auto gear=BorderStation(site,nato).equipment;
        auto k=gear.Emitter();
        SC_EXPECT(k<gear.parts.size());
        if (k>=gear.parts.size()) continue;
        const double period=WarningRadar::Type(gear.parts[k].model).period;
        SC_EXPECT(period>0.);
        for (auto mode:{WatchOrder::Routine,WatchOrder::Intermittent,WatchOrder::Reserve}) {
            gear.watch.mode=mode;
            int open=0;
            for (int i=0;i<12;++i) {
                if (gear.Watch(k,(i+.25)*period,true)) ++open;
                SC_EXPECT(gear.Watch(k,(i+.25)*period,true,true));
            }
            SC_EXPECT(open==(mode==WatchOrder::Routine?12:mode==WatchOrder::Reserve?4:6));
        }
        gear.parts[k].DisableFor();
        SC_EXPECT(!gear.Watch(k,0.,true,true));
        site.battery=true;gear=BorderStation(site,nato).equipment;
        SC_EXPECT(gear.Ready(12) && gear.Count("launcher")==4);
        for (auto& part:gear.parts) if (part.role=="guidance" || part.role=="search") part.DisableFor();
        SC_EXPECT(!gear.Ready(12));
    }
}

void CheckWatchCampaign(const std::string& faction) {
    AirWarData d;std::string error;
    const bool loaded=LoadAirWarData(data,theatre,"air_war/faction_"+faction+".json",d,&error);
    SC_EXPECT(loaded);
    if (!loaded) {std::fprintf(stderr,"%s\n",error.c_str());return;}
    d.tuning.values["ground.mode"]=1.;
    d.tuning.values["ad_strategy.mode"]=1.;
    d.tuning.values["air_front.mode"]=2.;
    auto game=std::make_unique<AirCampaign>();
    const bool ready=game->Init(d,6,&error);
    SC_EXPECT(ready);
    if (!ready) {std::fprintf(stderr,"%s\n",error.c_str());return;}
    for (const auto* id:{"rc_hradec","rc_north"}) {
        const int idx=d.theatre.IndexOf(id);
        SC_EXPECT(idx>=0);
        if (idx<0) return;
        // Inject two independent hardware failures into this test instance.
        auto& site=const_cast<ObjectState&>(game->Truth().at(static_cast<std::size_t>(idx)));
        const auto k=site.equipment.Emitter();
        SC_EXPECT(k<site.equipment.parts.size());
        if (k>=site.equipment.parts.size()) return;
        site.equipment.parts[k].DisableFor(RepairGrade::Heavy);
        site.function=site.equipment.Capacity();
    }
    auto count=[&]() {
        int active=0;
        for (std::size_t i=0;i<game->Truth().size();++i)
            if (game->Truth()[i].equipment.watch.mode!=WatchOrder::Routine) {
                SC_EXPECT(!d.theatre.objects[i].player);
                ++active;
            }
        return active;
    };
    while (game->Advance(2.)) game->SkipPlayerMission();
    SC_EXPECT(count()==0);
    while (game->Advance(18.)) game->SkipPlayerMission();
    SC_EXPECT(count()>0);
    int shifts=0,returns=0,ordered=0;
    for (const auto& m:game->UnitMoves()) if (m.key.find("watch/")==0) {
        ++shifts;
        SC_EXPECT(m.ready_h>m.arrive_h && m.arrive_h>m.depart_h && m.depart_h>=m.start_h);
        std::fprintf(stderr,"Move %s, start %.1f h, ready %.2f h\n",m.key.c_str(),m.start_h,m.ready_h);
    }
    for (const auto& e:game->Journal()) if (e.kind=="defence_watch") {
        if (e.text.find("Equipment loss received")==0) {++returns;SC_EXPECT(e.h>=2.);}
        if (e.text.find("Restricted watch ordered")==0) {++ordered;SC_EXPECT(returns>=2);}
    }
    std::fprintf(stderr,"%s restricted sites %d, displacements %d, reports %d, commands %d\n",
                 faction.c_str(),count(),shifts,returns,ordered);
    SC_EXPECT(shifts>0 && returns>=2 && ordered>0);
    // Record just a short sample to check the review export without saving the preceding hours.
    const std::filesystem::path file="test-watch-"+faction+".samlog";
    game->Observe(std::make_shared<review::Recorder>(file));
    while (game->Advance(18.+30./3600.)) game->SkipPlayerMission();
    game->Observe(nullptr);
    std::ifstream in(file);
    std::string line;
    bool duty=false,quiet=false,active=false;
    while (std::getline(in,line)) {
        if (line.find("watch · received")!=std::string::npos) duty=true;
        if (line.find("Ground radar status")==std::string::npos) continue;
        if (line.find("Standby")!=std::string::npos) quiet=true;
        if (line.find("Search")!=std::string::npos) active=true;
    }
    SC_EXPECT(duty && quiet && active);
    in.close();std::filesystem::remove(file);
}
SC_TEST("watch policy: NATO campaign HQ receives losses and dispatches watch and movement orders") {
    CheckWatchCampaign("nato");
}
SC_TEST("watch policy: Pact campaign HQ receives losses and dispatches watch and movement orders") {
    CheckWatchCampaign("warsaw_pact");
}

SC_TEST("outer air: a border battery in contact fires and resolves finite rounds") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    if (!d.country) return;
    // Put the battery in contact with a CAP in this fixture only. The national
    // map deliberately keeps patrols and enemy batteries on opposite sides.
    auto map=d.country->Def();
    for (auto& site:map.sites) {
        if (site.id=="nato_battery_0") site.at={-25000.,-20000.};
        if (site.id=="nato_battery_1") site.at={0.,69000.};
    }
    d.country=CountryMap::Build(std::move(map));
    d.continuous_duty=true;
    d.tuning.values["ground.mode"]=1.;
    d.tuning.values["ad_strategy.mode"]=1.;
    d.tuning.values["air_front.mode"]=2.;
    const std::filesystem::path file="test-outer.samlog";
    {
        auto game=std::make_unique<AirCampaign>();
        SC_EXPECT(game->Init(d,6,&error));
        game->Observe(std::make_shared<review::Recorder>(file));
        while (game->Advance(1.5)) game->SkipPlayerMission();
    }
    std::ifstream in(file);
    std::string line;
    int fired=0,ended=0;
    bool acquired=false,tracking=false;
    while (std::getline(in,line)) {
        if (line.find("Ground radar status")!=std::string::npos) {
            if (line.find("Search · hawk_search")!=std::string::npos) acquired=true;
            if (line.find("Track · hawk_director")!=std::string::npos) tracking=true;
        }
        if (line.find("[\"e\",")!=0 || line.find("\"missiles\",\"nato_battery_")==std::string::npos) continue;
        if (line.find("\"launch\"")!=std::string::npos) ++fired;
        if (line.find("\"end\"")!=std::string::npos) ++ended;
    }
    SC_EXPECT(fired>0 && fired<=24 && ended>0 && ended<=fired);
    SC_EXPECT(acquired && tracking);
    in.close();std::filesystem::remove(file);
}

SC_TEST("air lines: exchange loss, cable detour, relay isolation, manual service and dated repair") {
    AirWarData d;std::string error;
    const bool loaded=LoadAirWarData(data,theatre,kReviewFaction,d,&error);
    SC_EXPECT(loaded);
    if (!loaded) {std::printf("%s\n",error.c_str());return;}
    command::AirLines net;net.Init(d.air_lines);
    std::map<std::string,double> state;
    const auto tick=[&](double t){net.Sample(t,[&](const std::string& id){return state.count(id)?state.at(id):1.;});};
    tick(0.);
    const auto a=d.theatre.Find("varosd_exchange")->pos,b=d.theatre.Find("capital_exchange")->pos;
    SC_EXPECT(net.Enabled() && net.Headquarters(0.)=="javor_cp");
    const auto direct=net.Route(a,b,0.);
    SC_EXPECT(direct.by==command::Bearer::Cable);
    state["capital_road_bridge"]=0.;tick(1.);
    const auto detour=net.Route(a,b,1.);
    SC_EXPECT(detour.by==command::Bearer::Cable && !(direct==detour));
    state["kesmark_rail_bridge"]=0.;tick(2.);
    SC_EXPECT(net.Route(a,b,2.).by==command::Bearer::Out);
    SC_EXPECT(net.Route(a,b,2.,true).by==command::Bearer::Relay);
    state["relay_hradec"]=0.;tick(3.);
    SC_EXPECT(net.Route(a,b,3.,true).by==command::Bearer::Out);
    state.clear();state["substation_capital"]=0.;state["javor_cp"]=0.;tick(4.);
    SC_EXPECT(net.Route(a,b,4.,true,true).by==command::Bearer::Out && net.Route(a,b,4.).by==command::Bearer::Cable);
    SC_EXPECT(net.Headquarters(4.)=="nad_central_cp");
    state["nad_central_cp"]=0.;state["varosd_exchange"]=0.;tick(5.);
    SC_EXPECT(net.Headquarters(5.).empty() && net.Route(a,a,5.).by==command::Bearer::Out);
    state.clear();tick(6.);tick(7.);
    SC_EXPECT(net.Route(a,b,6.)==direct && !net.Held(direct,0.,7.) && net.Held(direct,6.,7.));
    SC_EXPECT(net.History().size()==7 && net.Headquarters(1.)=="javor_cp");
}

SC_TEST("air lines: the desk survives a trunk break and the reserve cannot inherit packets in flight") {
    command::AirLinesDef def;
    def.exchanges={{"x","p",{}},{"y","q",{12000.,0.,0.}}};
    def.trunks={{"x","y","crossing",false}};def.primary="javor_cp";def.reserve="nad_central_cp";
    command::AirLines plant;plant.Init(def);
    const auto sample=[&](double t,const std::string& down) {
        plant.Sample(t/3600.,[&](const std::string& id){return id==down?0.:1.;});
    };
    command::AirPicture board;
    int arrived=0;
    const auto step=[&](double t) {
        const double h=t/3600.;
        board.Step(h,plant.Headquarters(h),10.,[](std::size_t){return true;},
          [&](const command::AirPlot&,bool top,bool lost){if (top&&!lost) ++arrived;},&plant,{12000.,0.,0.});
    };
    command::AirPlot p;p.fix.controller="sector1_cp";p.fix.raid=7;p.fix.subject="raid/7/2";p.fix.source="r";
    sample(0.,"");board.Send(p);step(0.);
    sample(3.,"crossing");sample(6.,"");step(10.);
    SC_EXPECT(board.Sectors().size()==1 && board.National().empty() && board.Traffic().lost==1);
    p.fix.observed=p.fix.due=11./3600.;board.Send(p);step(11.);
    sample(18.,"javor_cp");step(21.);
    SC_EXPECT(board.National().empty() && board.Sectors().size()==1 && arrived==0);
    p.fix.observed=p.fix.due=22./3600.;board.Send(p);step(22.);step(32.);
    SC_EXPECT(arrived==1 && board.National().begin()->second.desk=="nad_central_cp");
    sample(35.,"");step(35.);
    SC_EXPECT(board.National().empty() && board.Sectors().size()==1);
}

SC_TEST("air lines: hand plots queue at receipt and expire without refreshing the observation") {
    command::AirLinesDef def;def.exchanges={{"x","p",{}}};def.backlog_s=12.;def.plot_work_s=12.;
    command::AirLines lines;lines.Init(def);lines.Sample(0.,[](const std::string&){return 1.;});
    command::AirPicture board;
    for (int i=0;i<3;++i) {
        command::AirPlot p;p.kind=command::AirSource::Observer;p.hand_copy=true;
        p.fix.subject="watch/"+std::to_string(i);p.fix.controller="desk";p.fix.due=100./3600.;
        board.Send(p);
    }
    const auto step=[&](double s){board.Step(s/3600.,"",10.,[](std::size_t){return true;},
          [](const command::AirPlot&,bool,bool){},&lines);};
    step(100.);SC_EXPECT(board.Sectors().empty() && board.Traffic().lost==1);
    step(112.);SC_EXPECT(board.Sectors().size()==1 && board.Sectors().begin()->second.fix.observed==0.);
    step(124.);SC_EXPECT(board.Sectors().size()==2 && board.Traffic().desks.at("desk").overflow==1);
    step(245.);SC_EXPECT(!board.Pending());
}

SC_TEST("air lines: a PU-12M slip survives replay during transit, stays advisory and cannot seed old saves") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    auto game=std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d,6,&error));
    if (!game->Lines().Enabled()) {SC_EXPECT(false);return;}
    const auto a=d.theatre.Find("rgt_cp")->pos;
    SC_EXPECT(!game->NotePlotSlip("bad",a,a,1.));
    SC_EXPECT(game->NotePlotSlip("21/7",a,a,0.));
    game->Advance(15./3600.);
    SC_EXPECT(game->SectorPictures().empty() && game->NationalAirPicture().empty());
    auto text=SaveCampaignJson(*game,theatre,kReviewFaction);
    auto loaded=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(text,data,*loaded,&error));
    for (auto* x:{game.get(),loaded.get()}) {
        x->Advance(65./3600.);
        SC_EXPECT(x->SectorPictures().size()==1 && x->NationalAirPicture().empty());
        x->Advance(75./3600.);
        SC_EXPECT(x->NationalAirPicture().size()==1 && x->AirTraffic().delivered==1);
        if (x->NationalAirPicture().empty()) continue;
        const auto& plot=x->NationalAirPicture().begin()->second;
        SC_EXPECT(plot.advisory && plot.desk=="javor_cp" && plot.fix.observed==0. && !plot.Usable(x->Now()));
        x->Advance(200./3600.);SC_EXPECT(x->NationalAirPicture().empty());
    }
    auto legacy=std::make_unique<AirCampaign>();
    SC_EXPECT(legacy->Init(d,6,&error));
    text=SaveCampaignJson(*legacy,theatre,kReviewFaction);
    auto pos=text.find("integrated_air");
    if (pos!=std::string::npos) text.replace(pos,14,"old_setting");
    SC_EXPECT(LoadCampaignJson(text,data,*loaded,&error) && !loaded->Lines().Enabled());
}

SC_TEST("Pannonian bis-L conversion preserves strength and provides six rails, limited look-down and Lazur") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    std::map<std::string,int> count;
    for (const auto& unit:d.air_combat.ours.regiments)
        for (const auto& type:unit.types) count[type.first]+=type.second;
    SC_EXPECT(count["mig21bis"]==32 && count["mig21mf"]==64 && count["mig23ml"]==12);
    SC_EXPECT(d.FighterLink("mig21bis") && d.FighterLink("mig23ml"));
    SC_EXPECT(!d.FighterLink("mig21mf") && !d.FighterLink("mig21mf_r3r"));
    SC_EXPECT(!d.FighterLink("su22m3"));
    const auto load=d.air_combat.LoadOutFor("mig21bis",1985,true);
    std::map<std::string,int> rails;
    for (const auto& item:load.aams) rails[item.first->id]+=item.second;
    SC_EXPECT(rails["r3r"]==2 && rails["r60m"]==4 && load.gun);
    const auto* radar=d.sensors.Find("rp22");
    SC_EXPECT(radar && radar->clutter_m>0. && radar->clutter_m<radar->by_hand_m && radar->by_hand_m<radar->cued_m);
    auto game=std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d,6,&error));
    count.clear();
    for (const auto& f:game->Supply().Rear().Fleet()) ++count[f.type];
    SC_EXPECT(count["mig21bis"]==32 && count["mig21mf"]==64);
    auto text=SaveCampaignJson(*game,theatre,kReviewFaction);
    const auto pos=text.find("fishbed_upgrade");
    SC_EXPECT(pos!=std::string::npos);
    if (pos==std::string::npos) return;
    text.replace(pos,15,"ignored_upgrade");
    auto back=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(text,data,*back,&error));
    count.clear();
    for (const auto& f:back->Supply().Rear().Fleet()) ++count[f.type];
    SC_EXPECT(count["mig21bis"]==24 && count["mig21mf"]==72);
    SC_EXPECT(!back->Data().FighterLink("mig21mf") && back->Data().FighterLink("mig23ml"));
    SC_EXPECT(!back->Data().air_combat.LoadOutFor("mig21bis",1985,true).Carries("r3r"));
}

SC_TEST("pilot warnings: bearings follow heading and external fuel cannot be recreated") {
    SC_EXPECT(ClockCall(0.,1.,1000.,0.,700.)=="my 3 o'clock high");
    SC_EXPECT(ClockCall(1.,0.,-500.,866.,-500.)=="my 8 o'clock low");
    SC_EXPECT(ClockCall(-1.,0.,-1000.,0.,50.)=="my 12 o'clock level");
    SC_EXPECT(ClockCall(0.,-1.,0.,1000.,0.)=="my 6 o'clock level");
    double capacity=3500.,fuel=3350.;
    SC_EXPECT(DropExternalFuel(capacity,fuel,2)==550. && fuel==2800. && capacity==2800.);
    fuel=300.;
    SC_EXPECT(DropExternalFuel(capacity,fuel,1)==0. && fuel==300.);
}

SC_TEST("pilot warnings: lock continuity holds GCI through a completed break and a search gap") {
    RwrSetDisplay panel;
    panel.range_class=false;panel.quadrant=true;panel.launch_indication=false;panel.shows_name=false;
    const auto lock=ReadWarning(panel,"hidden","unknown",RwrState::Launch,-50.,3.,0.,0.,1.);
    SC_EXPECT(lock.range.empty() && lock.state==RwrState::Lock);
    WarningPressure pressure;
    PilotIntent pilot;PilotInput in;PilotHandoff net;
    pressure.Update(0.,&lock,false,false,true);
    in.alarm=true;
    SC_EXPECT(pilot.Update(in) && pilot.state==PilotState::Evasive);
    SC_EXPECT(net.Due(0.,pilot.HoldsControl()));
    net.Sent(0.,"post",true);
    in.alarm=false;
    in.bids={{PilotTask::Investigate,"other",1.,true}};
    for (int t=2;t<=60;t+=2) {
        pressure.Update(t,t==30?nullptr:&lock,false,false,false);
        in.now=t;in.defensive=pressure.Active(t);
        pilot.Update(in);
        SC_EXPECT(pilot.state==PilotState::Defensive && pilot.owner==PilotTask::Avoid);
        SC_EXPECT(pilot.HoldsControl() && net.Busy(t));
        SC_EXPECT(net.Due(t,pilot.HoldsControl())==(t==60));
    }
    net.Sent(60.,"post",true);
    in.guard=true;
    SC_EXPECT(pilot.Update(in) && pilot.owner==PilotTask::Guard && pilot.HoldsControl());
    SC_EXPECT(pilot.state==PilotState::Defensive && pilot.subject.empty());
    in.now=70.;in.defensive=pressure.Active(in.now);in.bids.clear();
    pilot.Update(in);
    SC_EXPECT(!pilot.HoldsControl() && net.Due(in.now,false));
    net.Sent(in.now,"post",true);
    SC_EXPECT(!net.Busy(in.now));
}

SC_TEST("pilot warnings: sector jumps need confirmation but a launch or break is immediate") {
    WarningPressure pressure;
    WarningIndication w;
    w.state=RwrState::Lock;w.bearing=6.2;
    pressure.Update(0.,&w,false,true,false);
    w.bearing=.1;
    pressure.Update(2.,&w,false,true,false);
    SC_EXPECT(pressure.bearing==.1);
    w.bearing=2.1;
    pressure.Update(4.,&w,true,true,false);
    SC_EXPECT(pressure.urgent && pressure.bearing==.1);
    w.bearing=.1;
    pressure.Update(6.,&w,false,true,false);
    w.bearing=2.1;
    pressure.Update(8.,&w,false,true,false);
    pressure.Update(10.,&w,false,true,false);
    SC_EXPECT(pressure.bearing==.1);
    pressure.Update(12.,&w,false,true,false);
    SC_EXPECT(pressure.bearing==2.1);
    w.bearing=4.;
    pressure.Update(14.,&w,false,true,true);
    SC_EXPECT(pressure.bearing==4.);
    w.state=RwrState::Launch;w.bearing=1.;
    pressure.Update(16.,&w,false,true,false);
    SC_EXPECT(pressure.bearing==1. && !pressure.Guard(16.,1.,true,true));
    w.state=RwrState::Lock;w.bearing=5.;
    pressure.Update(40.,&w,false,true,false);
    SC_EXPECT(pressure.bearing==5.);
}

SC_TEST("pilot warnings: blind sector scan does not demand a reversal or turn the long way around north") {
    WarningPressure pressure;
    pressure.bearing=3.;
    const auto behind=pressure.WatchCourse({0.,1.,0.});
    SC_EXPECT(behind.y>.99 && behind.x>0.);
    pressure.bearing=6.25;
    const auto left=pressure.WatchCourse({0.,1.,0.});
    SC_EXPECT(left.y>.999 && left.x<0. && left.x>-.04);
}

SC_TEST("pilot cover: nearby wingman behind does not require a reversal through the formation") {
    const Vec3 self{0.,0.,3000.},mate{100.,-1200.,3200.};
    const auto point=CoverRendezvous(self,mate,{0.,1.,.2});
    SC_EXPECT(point.y>self.y && point.x==mate.x && point.z==mate.z);
    SC_EXPECT(CoverRendezvous(self,{0.,-15000.,3000.},{0.,1.,0.}).y<0.);
}

SC_TEST("pilot warnings: urgency uses displayed strength and local corroboration, never hidden power") {
    WarningIndication w;
    w.state=RwrState::Search;w.range="strong";w.bearing=1.;
    WarningPressure pressure;
    pressure.Update(0.,&w,true,true,false);
    SC_EXPECT(!pressure.Active(0.));
    w.state=RwrState::Lock;w.range="weak";
    pressure.Update(1.,&w,false,false,false);
    SC_EXPECT(!pressure.Active(1.));
    pressure.Update(3.,&w,true,false,false);
    SC_EXPECT(pressure.Active(3.) && pressure.urgent);
    w.state=RwrState::Search;w.bearing=2.;
    pressure.Update(5.,&w,true,true,false);
    SC_EXPECT(pressure.bearing==1. && !pressure.Active(18.));
    w.state=RwrState::Lock;w.range.clear();w.power=0.;
    pressure.Update(20.,&w,false,false,false);
    SC_EXPECT(!pressure.Active(20.));
    w.range="strong";
    pressure.Update(22.,&w,false,false,false);
    SC_EXPECT(pressure.Active(22.) && pressure.urgent);
    SC_EXPECT(!pressure.Guard(22.,-1.,true,true));
    SC_EXPECT(!pressure.Guard(24.,1.,true,true));
    pressure.Update(26.,&w,true,true,false);
    pressure.Update(30.,&w,true,true,false);
    SC_EXPECT(pressure.Guard(30.,-1.,true,true));
    w.state=RwrState::Launch;
    pressure.Update(32.,&w,true,true,false);
    SC_EXPECT(!pressure.Guard(32.,1.,true,true));
    PilotIntent pilot;PilotInput in;
    in.defensive=true;in.returning=true;pilot.Update(in);
    SC_EXPECT(pilot.state==PilotState::Recover);
    in.alarm=true;pilot.Update(in);
    SC_EXPECT(pilot.state==PilotState::Evasive);
}

SC_TEST("pilot handoff: a newer wingman fix replaces its nearer stale predecessor") {
    FlightCue old{"raid/8/1/member/2","tail/6",{-109000.,32000.,5000.},0.};
    FlightCue update{old.subject,"tail/6",{-95000.,36000.,5000.},52./3600.};
    const auto h=56./3600.;
    const Vec3 here{-114210.,27362.,5000.};
    auto inbox=old;
    SC_EXPECT(old.Priority(here,h,old.subject)>update.Priority(here,h,old.subject));
    inbox.ReceivePeer(update,here,h,old.subject);
    SC_EXPECT(inbox.observed==update.observed);
    old.observed=20./3600.;
    inbox=old;
    inbox.ReceivePeer(update,here,h,old.subject);
    inbox.ReceivePeer(old,here,h,old.subject);
    SC_EXPECT(inbox.observed==update.observed);
    old.observed=0.;old.subject="other";inbox=old;
    inbox.ReceivePeer(update,here,h,old.subject);
    SC_EXPECT(inbox.subject==update.subject);
}

SC_TEST("pilot handoff: Raven dropout does not send a wingman back to an old vector") {
    PilotIntent mind;
    PilotInput in;
    in.bids={{PilotTask::Investigate,"raid/8/1/member/2",.84,false}};
    SC_EXPECT(mind.Update(in) && mind.Controls());
    PilotHandoff net;
    SC_EXPECT(net.Due(0.,true));
    net.Sent(0.,"sector",true);
    // Fishbed recording 05:26:10. Own contact timed out while the
    // lead was still reporting contacts. No new route or firing bid.
    in.now=18.;in.bids.clear();in.search=SearchWindow(18.,true);
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Searching && mind.HoldsControl());
    SC_EXPECT(mind.subject=="raid/8/1/member/2" && mind.Controls());
    SC_EXPECT(net.Due(18.,true,true));
    net.Sent(18.,"sector",false);
    SC_EXPECT(net.Busy(19.) && !net.Due(20.,true,true) && net.Due(28.,true,true));
    net.Sent(28.,"sector",true);
    in.now=32.;in.search=SearchWindow(32.,true);
    SC_EXPECT(!mind.Update(in) && mind.Controls() && !SearchWindow(32.,false));
    in.now=36.;in.search=false;in.bids={{PilotTask::Investigate,"raid/8/1/member/1",.83,false}};
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Committed);
    SC_EXPECT(net.Due(36.,true,false));
    net.Sent(36.,"sector",true);
    in.bids.clear();in.now=54.;in.search=true;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Searching);
    in.now=78.;in.search=SearchWindow(42.,true);
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Rejoin && !mind.Controls());
    SC_EXPECT(net.Due(78.,false));net.Sent(78.,"sector",true);
    SC_EXPECT(!net.Busy(78.));
}
SC_TEST("pilot handoff: search never initiates a fight or overrides a warning or return") {
    PilotIntent mind;PilotInput in;
    in.search=true;mind.Update(in);
    SC_EXPECT(!mind.Controls() && !mind.HoldsControl());
    in.bids={{PilotTask::Investigate,"tail/7",.85,false}};
    mind.Update(in);in.bids.clear();mind.Update(in);
    SC_EXPECT(mind.state==PilotState::Searching);
    in.alarm=true;mind.Update(in);
    SC_EXPECT(mind.state==PilotState::Evasive && mind.HoldsControl() && !mind.Controls());
    in.returning=true;in.alarm=false;mind.Update(in);
    SC_EXPECT(mind.state==PilotState::Recover && !mind.HoldsControl());
}
SC_TEST("pilot handoff: only copied status holds vectors, retries and expiry release control") {
    PilotHandoff status;
    SC_EXPECT(!status.Due(0.,false) && status.Due(1.,true));
    status.Sent(1.,"sector",false);
    SC_EXPECT(!status.Busy(2.) && !status.Due(5.,true) && status.Due(11.,true));
    status.Sent(11.,"sector",true);
    SC_EXPECT(status.Busy(12.) && !status.Due(12.,true) && status.Due(71.,true));
    status.Sent(71.,"sector",true);
    SC_EXPECT(status.Due(72.,false));
    status.Sent(72.,"sector",false);
    SC_EXPECT(status.Busy(101.) && !status.Busy(161.));
    SC_EXPECT(status.Due(162.,true));
    status.Sent(162.,"sector",true);
    SC_EXPECT(status.Due(164.,false));
    status.Sent(164.,"sector",true);
    SC_EXPECT(!status.Busy(164.) && !status.Due(300.,false));
}

SC_TEST("pilot calls: sector relays a dated cue to another flight, never ID or local track") {
    FlightVoice net;
    net.nodes["control"]={"control",{1000.,0.,20.},true,80000.,false,1};
    net.nodes["pair"]={"package",{3000.,0.,3000.},true};
    net.nodes["escort"]={"package",{4000.,0.,2000.},true};
    net.nodes["other"]={"sector",{9000.,0.,2000.},false};
    FlightCue cue{"plot","pair/member/1",{2000.,1000.,3000.},0.};
    SC_EXPECT(!net.Accept(0,"control",cue,"other"));
    SC_EXPECT(net.Accept(0,"control",cue,"pair"));
    SC_EXPECT(!net.Accept(0,"control",cue,"pair"));
    auto reported=net,missed=net;
    const auto ok=[](const std::string&){return 0.;};
    const auto log=[](const command::AirGroundMessage&,bool){};
    net.Deliver(0,0.,ok,log);
    SC_EXPECT(net.copied.empty());
    net.Deliver(1,30./3600.,ok,log);
    SC_EXPECT(net.copied.size()==1 && net.copied.count("escort"));
    if (net.copied.count("escort")) {
        const auto& r=net.copied.at("escort");
        SC_EXPECT(r.observed==0. && !r.local && !r.identified && !r.visual && r.source.find(cue.source)!=std::string::npos);
    }
    reported.StandDown("control","plot",1./3600.);
    reported.Deliver(1,30./3600.,ok,log);
    SC_EXPECT(reported.copied.empty());
    missed.Deliver(1,30./3600.,[](const std::string&){return 1.1;},log);
    SC_EXPECT(missed.copied.empty());
}

SC_TEST("pilot calls: a witnessed loss retires one dated contact from its own board") {
    command::SectorBoard board;
    command::SectorReport p;
    p.raid=1;p.controller="sector";p.subject="one";p.source="tail/4";
    board.Send(p);
    const auto advance=[&](){board.Step(1./3600.,[](std::size_t){return true;},[](const command::SectorReport&){});};
    advance();advance();
    board.StandDown("sector","two",0.);
    board.StandDown("other","one",0.);
    SC_EXPECT(board.Guidance().count(1));
    p.subject="two";p.observed=1./3600.;board.Send(p);
    board.StandDown("sector","one",0.);
    SC_EXPECT(board.Entries().empty() && board.Guidance().empty());
    advance();
    SC_EXPECT(board.Entries().count(1));
}

SC_TEST("pilot intent: attention needs a consistent challenger independent of weapon availability") {
    PilotChoice pick;
    const PilotBid a{PilotTask::Investigate,"A",.65,false}, b{PilotTask::Investigate,"B",.85,false};
    const PilotBid other{PilotTask::Investigate,"C",.90,false};
    pick.Choose({a},.15);
    pick.Choose({a,b},.15);
    SC_EXPECT(pick.current.subject=="A" && pick.alternative.subject=="B");
    pick.Choose({a,other},.15);
    pick.Choose({a,b},.15);
    SC_EXPECT(pick.current.subject=="A");
    pick.Choose({a,b},.15);
    SC_EXPECT(pick.current.subject=="B");
    pick.Choose({a},.15);
    SC_EXPECT(pick.current.subject=="A");
    pick.Choose({},.15);
    SC_EXPECT(pick.current.subject.empty());
}

SC_TEST("pilot intent: monitoring, hysteresis, expiry and rejoin") {
    PilotIntent mind;
    PilotInput in;
    in.bids={{PilotTask::Investigate,"plot",.55,false}};
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Cautious && !mind.Controls());
    in.now=2.;in.bids.front().score=.71;
    SC_EXPECT(mind.Update(in) && mind.Controls());
    in.now=4.;in.bids.front().score=.43;
    SC_EXPECT(!mind.Update(in) && mind.since==2.);
    in.bids.front().score=.29;
    for (int i=0;i<2;++i) {in.now+=2.;SC_EXPECT(!mind.Update(in) && mind.Controls());}
    in.now+=2.;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Rejoin);
    in.station=true;in.bids.clear();
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Mission);
}

SC_TEST("pilot intent: close engagement and repeated evasive warnings resume only valid commitments") {
    PilotIntent mind;
    PilotInput in;
    in.bids={{PilotTask::Investigate,"local",.85,false}};
    mind.Update(in);in.close=true;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::CloseFight);
    in.alarm=true;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Evasive && !mind.Controls());
    SC_EXPECT(!mind.Update(in));
    in.close=false;in.alarm=false;
    SC_EXPECT(mind.Update(in) && mind.Controls() && mind.subject=="local");
    in.bids.push_back({PilotTask::Assist,"lead",.98,true});
    SC_EXPECT(mind.Update(in) && mind.owner==PilotTask::Assist);
    in.alarm=true;mind.Update(in);
    in.bids.clear();in.alarm=false;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Rejoin && mind.subject.empty());
    in.bids={{PilotTask::Screen,"ward",.89,false}};mind.Update(in);
    in.alarm=true;in.returning=true;mind.Update(in);
    in.alarm=false;
    SC_EXPECT(mind.Update(in) && mind.state==PilotState::Recover && !mind.Controls());
}

SC_TEST("review: dated individual track owns waypoint and casualty position") {
    simcore::airwar::Flight f;
    f.flown[2]={{1.,{20.,100.,200.}},{2.,{120.,300.,400.}}};
    SC_EXPECT(f.FlownAt(1.5,2).x==70.);
    SC_EXPECT(f.FlownAt(1.5,2).z==300.);
    SC_EXPECT(f.FlownAt(2.1,2).y==300.);
    SC_EXPECT(f.FlownAt(1.,2).x==20.);
    f.count=3;f.members={2,0,1};
    SC_EXPECT(f.ActingLead()==2 && f.FormationFix(1.,{}).x==20.);
    f.withdrawn.insert(2);
    SC_EXPECT(f.ActingLead()==3);
    f.members[2]=2;
    SC_EXPECT(f.ActingLead()==0);
}
SC_TEST("review: navigation revisions retain lead, fix and motion bounds") {
    FlightNavigator n;
    const Vec3 from{500.,-1000.,300.},ahead{1.,0.,0.},goal{-10000.,10000.,7000.};
    const auto moved=FlightNavigator::Step(from,ahead,goal,450.,2.);
    SC_EXPECT(moved.x>from.x && moved.y>from.y && moved.z==350.);
    SC_EXPECT((moved-from).HorizontalLength()<=450.00001);
    SC_EXPECT(n.Changed(0.,"Proceed","1",0,goal));
    n.Order(nullptr,0.,"tail/1","Proceed","1",0,goal,{goal});
    SC_EXPECT(!n.Changed(.1,"Proceed","1",0,goal));
    SC_EXPECT(n.Changed(.1,"Proceed","2",0,goal));
    SC_EXPECT(n.Changed(.1,"Proceed","1",1,goal));
    SC_EXPECT(n.Changed(.1,"Divert","1",0,goal));
    SC_EXPECT(n.Changed(.1,"Proceed","1",0,from));
    const auto landed=FlightNavigator::Step(from,ahead,{500.,-1000.,0.},100.,2.);
    SC_EXPECT(landed.z==250. && landed.x==500.);
}

SC_TEST("review: shared net and controller hops preserve age, affiliation uncertainty and failures") {
    FlightVoice voice;
    const VoiceStation lead{"patrol",{0.,0.,2000.},false};
    voice.nodes["lead"]=lead;
    voice.nodes["other"]=lead;
    voice.nodes["remote"]={"different",{10000.,0.,1500.},false};
    voice.nodes["enemy"]={"patrol",{1000.,0.,1500.},true};
    voice.nodes["controller"]={"command",{5000.,0.,25.},false,50000.,false,2};
    const FlightCue report{"raid/1/1",{},{3150.,2280.,2200.},0.,1,true,true,true,false};
    voice.Report(0,"lead",report);
    int lost=0;
    const auto log=[&](const command::AirGroundMessage& m,bool){if (!m.received) ++lost;};
    const auto ok=[](const std::string&){return 0.;};
    voice.Deliver(0,0.,ok,log);
    SC_EXPECT(voice.copied.empty());
    voice.Deliver(1,30./3600.,ok,log);
    SC_EXPECT(voice.copied.size()==1 && voice.copied.count("other"));
    const auto cue=voice.copied.at("other");
    SC_EXPECT(!cue.local && !cue.identified && !cue.visual && cue.point.x==3000.);
    voice.Report(1,"other",cue);
    auto dead=voice;
    dead.nodes.erase("controller");
    dead.Deliver(2,60./3600.,ok,log);
    SC_EXPECT(dead.copied.empty());
    voice.Deliver(2,60./3600.,ok,log);
    SC_EXPECT(voice.copied.size()==1 && voice.copied.at("remote").observed==0.);
    voice.Report(3,"lead",FlightCue{"raid/1/1",{},{},90./3600.,1,true,true,true,false});
    voice.Deliver(4,120./3600.,[](const std::string&){return 1.1;},log);
    SC_EXPECT(lost==2 && voice.copied.empty());
    voice.Deliver(5,150./3600.,ok,log);
    SC_EXPECT(voice.copied.empty());
}
SC_TEST("review: close direct observations outrank a prior vector regardless of evaluation order") {
    const FlightCue old{"raid/14/1",{},{24000.,0.,0.},0.,14,false,false,false,false};
    const FlightCue near{"raid/3/2",{},{3279.,0.,0.},0.,3,true,true,true,false};
    for (bool reverse:{false,true}) {
        FlightCue best;
        best.Consider(reverse?near:old,{},0.,old.subject);
        best.Consider(reverse?old:near,{},0.,old.subject);
        SC_EXPECT(best.subject==near.subject);
        SC_EXPECT(!best.Valid(91./3600.));
    }
}
SC_TEST("review: a fading A-10 leaves a bounded course estimate and no knowledge of a new turn") {
    PursuitFix track;
    track.Update("raid/3/4",{-131000.,40000.,3000.},26850./3600.);
    track.Update("raid/3/4",{-136000.,41000.,3000.},26880./3600.);
    SC_EXPECT(track.Fresh(26910./3600.));
    const Vec3 search=track.Predict(26910./3600.);
    SC_EXPECT_NEAR(search.x,-146000.,.01);
    SC_EXPECT_NEAR(search.y,43000.,.01);
    SC_EXPECT(!track.Fresh(26971./3600.));
    track.Update("raid/3/2",{-5000.,0.,3000.},26910./3600.);
    SC_EXPECT_NEAR(track.velocity.Length(),0.,.01);
    const double high=AirContrast({0.,0.,8000.},{12000.,0.,8000.});
    SC_EXPECT(command::VisualLook(12000.,true,high)==command::VisualLevel::Detected);
    SC_EXPECT(command::VisualLook(10000.,true,high*1.3)==command::VisualLevel::Identified);
    SC_EXPECT(command::VisualLook(12000.,true,high*.23)==command::VisualLevel::None);
    SC_EXPECT(command::VisualLook(30000.,true,high*1.3)==command::VisualLevel::None);
}
SC_TEST("review: Raven 90 crosses out of the MiG search sector before the bookmarked pass") {
    const Vec3 nose{7100.,-1195.,0.};
    const Vec3 mig{-79443.045,-10838.666,4500.};
    const auto separation=[&](double seconds) {
        const Vec3 raven=Vec3{-70000.,-10000.,4500.}+Vec3{-53000.,35000.,0.}*((21.576+seconds)/276.147);
        return raven-(mig+nose*(seconds/30.));
    };
    const auto pause=separation(2.377);
    SC_EXPECT_NEAR(pause.Length(),5840.,2.);
    SC_EXPECT(InSearchSector("mig21mf",nose,separation(-10.)));
    SC_EXPECT(!InSearchSector("mig21mf",nose,pause));
    SC_EXPECT(!InSearchSector("mig21mf",{1.,0.,0.},{5000.,0.,1200.}));
    SC_EXPECT(command::VisualLook(pause.Length(),true,1.)==command::VisualLevel::Detected);
}
SC_TEST("review: equipment follows road bends in stable order and disperses at both ends") {
    UnitMove m;
    m.from={};m.to={5000.,5000.,0.};
    m.AddPoint(m.from);m.AddPoint({5000.,0.,0.});m.AddPoint(m.to);
    m.depart_h=1.;m.arrive_h=2.;
    const auto lead=m.MemberAt(1.5,0,5),rear=m.MemberAt(1.5,4,5);
    SC_EXPECT_NEAR(lead.x,5000.,1.e-6);
    SC_EXPECT(lead.y>0. && rear.x<5000.);
    SC_EXPECT_NEAR(rear.y,0.,1.e-6);
    SC_EXPECT_NEAR((m.MemberAt(1.,3,5)-UnitMove::Slot(m.from,3)).Length(),0.,1.e-6);
    SC_EXPECT_NEAR((m.MemberAt(2.,3,5)-UnitMove::Slot(m.to,3)).Length(),0.,1.e-6);
    SC_EXPECT((m.MemberAt(2.,3,5)-m.MemberAt(2.,2,5)).Length()>10.);
}
SC_TEST("review: CAP placement checks the whole orbit against a concave border") {
    const std::vector<MapPoint> border{{-80000.,-90000.},{80000.,-90000.},{80000.,90000.},
        {0.,90000.},{0.,10000.},{-80000.,10000.},{-80000.,-90000.}};
    const Vec3 inward{1.,0.,0.};
    for (const bool racetrack:{true,false}) {
        auto shape=PatrolShape(inward,.5,1.,80000.,racetrack);
        Vec3 gate{-3000.,5000.,4000.};
        SC_EXPECT(!shape.Fits(border,gate));
        SC_EXPECT(shape.Site(border,inward,gate));
        SC_EXPECT(shape.Fits(border,gate) && gate.z==4000.);
        const auto safe=gate;
        SC_EXPECT(shape.Site(border,inward,gate) && Dist2d(safe,gate)==0.);
        if (racetrack) for (double m=0.;m<130000.;m+=250.) {
            const auto point=gate+PatrolTrack(m,shape.axis,shape.leg);
            SC_EXPECT(mapgeo::InPolygon(border,point.x,point.y+350.));
        }
    }
}
SC_TEST("review: CAP racetrack has continuous joins, long straight legs and closes") {
    const Vec3 axis{0.,1.,0.};
    const double lap=2.*(36000.+5200.*3.141592653589793);
    SC_EXPECT_NEAR(PatrolTrack(lap,axis,36000.).Length(),0.,1.e-5);
    SC_EXPECT_NEAR(PatrolTrack(15000.,axis,36000.).y,15000.,1.e-6);
    SC_EXPECT_NEAR(PatrolTrack(.5*lap,axis,36000.).x,-10400.,1.e-5);
    for (double d=10.;d<=lap;d+=10.)
        SC_EXPECT_NEAR((PatrolTrack(d,axis,36000.)-PatrolTrack(d-10.,axis,36000.)).Length(),10.,.001);
}

SC_TEST("review: campaign member positions use the phase table and preserve identity through damage") {
    Flight f;
    f.count = 4;
    f.route.resize(2);
    f.route.front().agl_m = 1200;
    f.route.back().agl_m = 2400;
    f.route.back().pos = {10000,0,0};
    f.route.back().t_h = 1;
    f.slot_table["transit"] = {{}, {400,600,100}, {-400,600,0}, {0,1200,0}};
    const auto member = f.MemberAt(0.5, 2);
    SC_EXPECT_NEAR(member.x,4400.0,1e-6);
    SC_EXPECT_NEAR(member.y,-400.0,1e-6);
    SC_EXPECT_NEAR(member.z,1900.0,1e-6);
    SC_EXPECT(f.RecordAircraft(false) == 1);
    SC_EXPECT(f.RecordAircraft(true) == 2);
    SC_EXPECT(f.RecordAircraft(true,true) == 1);
    SC_EXPECT(f.damaged == 0 && f.members[0] == 2 && f.members[1] == 2 && f.members[2] == 0);
}

SC_TEST("review: repair records belong to survivors of the named flight") {
    PackageOutcome outcome;
    Flight a, b;
    SC_EXPECT(outcome.DamageAircraft(a, 3) == 1);
    SC_EXPECT(outcome.DamageAircraft(b, 6) == 1);
    SC_EXPECT(outcome.LoseAircraft(a, 3, true) == 1);
    SC_EXPECT(outcome.damaged == 1 && outcome.damaged_list.size() == 1);
    SC_EXPECT(outcome.damaged_list.front().flight == 6 && outcome.damaged_list.front().slot == 1);
    SC_EXPECT(a.damaged == 0 && b.damaged == 1);
}

SC_TEST("review: outbound tracks stop home vectors while inbound reports cue an inland rendezvous") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    SC_EXPECT(d.country && d.fighter_coordination);
    if (!d.country) return;
    command::SectorReport report;
    report.pos={-196992.,75163.,5500.};
    report.confidence=.93;
    report.estimated_velocity={-250.,0.,0.};
    Vec3 goal=report.pos;
    SC_EXPECT(!HomeVector(d.country.get(),report,68./3600.,goal));
    report.pos={-165000.,75000.,5000.};
    SC_EXPECT(!HomeVector(d.country.get(),report,68./3600.,goal));
    report.pos={-180000.,75000.,5000.};
    report.estimated_velocity={250.,0.,0.};
    SC_EXPECT(HomeVector(d.country.get(),report,0.,goal));
    SC_EXPECT(d.country->Inside(goal.x,goal.y));
    report.confidence=0.;
    SC_EXPECT(!HomeVector(d.country.get(),report,0.,goal));
    report.pos={-120000.,75000.,5000.};
    goal={-200000.,75000.,5000.};
    SC_EXPECT(HomeVector(d.country.get(),report,0.,goal) && goal.x==report.pos.x);
    std::map<std::string,int> counts;
    for (const auto& sq : d.faction.squadrons) counts[sq.aircraft]+=sq.count;
    // The national theatre fields 1.5 times the district pool.
    SC_EXPECT(counts["f4e"]==45 && counts["rf4c"]==9 && counts["f4g"]==18);
    SC_EXPECT(counts["f16a"]==36 && counts["f15c"]==36);
    SC_EXPECT(d.faction.Aircraft("f4e") && d.faction.Aircraft("f4e")->Has(FlightRole::Escort));
    SC_EXPECT(d.faction.Aircraft("rf4c") && !d.faction.Aircraft("rf4c")->Has(FlightRole::Escort));
}

SC_TEST("review: every theatre target with a profile has equipment or persistent damage sections") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data, theatre, kReviewFaction, d, &error));
    auto game = std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d, 6, &error));
    for (std::size_t i = 0; i < d.theatre.objects.size(); ++i) {
        const auto& def = d.theatre.objects[i];
        if (def.decoy) continue;
        auto equipment = game->Truth()[i].equipment;
        SC_EXPECT(!equipment.parts.empty());
        if (!equipment.Segmented()) continue;
        const int total = d.TargetOf(def).aim_points;
        SC_EXPECT(equipment.Working() == total);
        equipment.SyncSections(0.0);
        SC_EXPECT(equipment.Working() == 0);
        equipment.Restore(1.0);
        SC_EXPECT(equipment.Working() == total);
    }
}

SC_TEST("review: radar companies lose individual vehicles and restore redundant channels") {
    command::OobUnit unit;
    unit.equipment = {{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
    FireUnit company;
    company.Muster(unit, "bor", "", -1);
    SC_EXPECT(company.Working() == 8);
    SC_EXPECT_NEAR(company.Disable(0), 0.875, 1e-9);
    SC_EXPECT(company.Disable(0) == 0.0 && company.Working() == 6);
    company.Restore(0.2);
    SC_EXPECT(company.Working() == 7);
    company.Restore(1.0);
    SC_EXPECT(company.Disable(3) > 0.0);
    SC_EXPECT(company.Disable(3) == 0.0 && company.Working() == 6);
}

SC_TEST("site impacts: nominate only combat equipment, keep the intel error and spread the aircraft") {
    command::OobUnit unit;
    unit.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
    FireUnit company;
    company.Muster(unit,"bor","",-1);
    for (int member=1;member<=12;++member) {
        const auto k=company.StrikeSlot(member);
        SC_EXPECT(k<3);
        // Hidden truth cannot update the assignment.
        company.parts[k].disabled=true;
        SC_EXPECT(company.StrikeSlot(member)==k);
    }
    FireUnit battery;
    battery.Scenario("site","s75",6,1);
    SC_EXPECT(battery.parts[battery.StrikeSlot(1)].role=="guidance");
    SC_EXPECT(battery.parts[battery.StrikeSlot(2)].role=="search");
    SC_EXPECT(battery.parts[battery.StrikeSlot(3)].role=="launcher");
    battery.Scenario("site","osa",8,2);
    SC_EXPECT(battery.StrikeSlot(1)!=battery.StrikeSlot(2));
    SC_EXPECT(battery.parts[battery.StrikeSlot(1)].role=="telar");
    FireUnit sections;
    sections.Sections("bridge","bridge",2);
    SC_EXPECT(sections.StrikeSlot(1)==FireUnit::none);
}

SC_TEST("site impacts: one burst tests the whole footprint, spares distant parts and cannot count a wreck twice") {
    command::OobUnit unit;
    unit.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
    FireUnit company;
    company.Muster(unit,"bor","",-1);
    const auto impact=company.Place({},0);
    int calls=0;
    const auto certain=[&](double p){ ++calls;return p>=1.; };
    const auto result=SiteBurst(company,{},impact,80.,1.,certain);
    SC_EXPECT(result.size()>1 && calls==static_cast<int>(result.size()));
    SC_EXPECT(company.parts[0].disabled);
    SC_EXPECT(company.Working()>0);
    for (std::size_t k=0;k<company.parts.size();++k)
        SC_EXPECT(company.parts[k].disabled==(Dist2d(company.Place({},k),impact)<=80.));
    calls=0;
    SC_EXPECT(SiteBurst(company,{},impact,80.,1.,certain).empty() && !calls);
    SC_EXPECT(SiteBurst(company,{},impact,500.,0.,certain).empty());
    SC_EXPECT(!SiteBurst(company,{},impact,500.,1.,certain).empty());
    SC_EXPECT(!company.Operational() && company.AfterLoss(.6,8)==0.);
    FireUnit guns;
    guns.Scenario("site","s60",-1,1);
    const int n=guns.Working();
    SC_EXPECT(SiteBurst(guns,{},guns.Place({},0),1.,1.,certain).size()==1);
    SC_EXPECT(guns.Working()==n-1 && guns.LocalGuns() && guns.AfterLoss(1.,n)>0.);
}

SC_TEST("site impacts: played cruise duds cannot hit the player, station or a nearby depot") {
    for (bool armed:{false,true}) {
        auto scenario=std::make_unique<ScenarioDef>();
        auto console=std::make_unique<ConsoleData>();
        std::string error;
        const bool loaded=LoadScenarioFile(data+"/scenarios/osa_emcon_tv.json",data,*scenario,*console,&error);
        SC_EXPECT(loaded);
        if (!loaded) return;
        scenario->targets.at(0).appear_at_s=0.;
        auto runner=std::make_unique<ScenarioRunner>(std::move(*scenario),std::move(*console));
        runner->Step(.1);
        AirWarData d;
        WeaponDef weapon;
        weapon.kind="cruise";
        weapon.id="typed";
        weapon.reliability=armed?1.:0.;
        weapon.footprint_m=500.;
        for (auto& value:weapon.effect) value=1.;
        d.weapons.weapons.push_back(weapon);
        RaidManifest m;
        m.package_id=51;
        m.flight_in={true};
        m.flight_exit_h={0.};
        m.own_object="player";
        m.own_enu={7000.,5000.,0.};
        auto& station=m.site_rosters["bor"];
        station.id="bor";
        station.pos=m.own_enu;
        command::OobUnit unit;
        unit.equipment={{"p14",1},{"ural_truck",1}};
        SC_EXPECT(station.function>0.);
        station.equipment.Muster(unit,station.id,"",-1);
        m.objects.push_back({"depot",station.pos});
        RaidAircraft plane;
        plane.target_id="t1";plane.flight=0;plane.missile=true;plane.has_release=true;
        plane.aircraft=weapon.id;plane.hit_chance=1.;
        plane.release_enu=runner->TargetPosition(plane.target_id);plane.aim_enu=station.pos;
        m.aircraft.push_back(plane);
        MissionBridge bridge(m,d,1);
        bridge.Step(*runner);
        const auto result=bridge.Finish(*runner);
        SC_EXPECT(result.equipment_disabled.size()==(armed?2u:0u));
        SC_EXPECT(result.damage.size()==(armed?3u:0u));
        int terminal=0;
        for (const auto& event:runner->Fx().Since(0)) if (event.kind==fx::EventKind::CruiseImpact) {
            ++terminal;
            SC_EXPECT(event.fire==armed);
        }
        SC_EXPECT(terminal==1);
    }
}

SC_TEST("site impacts: played raid records individual station losses once and preserves them on save") {
    auto def=std::make_unique<ScenarioDef>();
    auto console=std::make_unique<ConsoleData>();
    std::string error;
    const bool loaded=LoadScenarioFile(data+"/scenarios/osa_emcon_tv.json",data,*def,*console,&error);
    SC_EXPECT(loaded);
    if (!loaded) return;
    def->targets.at(0).appear_at_s=0.;
    auto runner=std::make_unique<ScenarioRunner>(std::move(*def),std::move(*console));
    runner->Step(.1);
    SC_EXPECT(runner->TargetAlive("t1"));
    AirWarData d;
    d.tuning.values["scenario.bomb_pk_vehicle"]=1.;
    RaidManifest m;
    m.package_id=51;
    m.flight_in={true};
    m.flight_exit_h={0.};
    m.own_object="player";
    auto& station=m.site_rosters["bor"];
    station.id="bor";
    station.pos={7000.,5000.,0.};
    command::OobUnit unit;
    unit.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
    station.equipment.Muster(unit,station.id,"",-1);
    m.objects.push_back({station.id,station.pos});
    // Force a single deterministic burst across the full formation.
    RaidAircraft plane;
    plane.target_id="t1";plane.flight=0;plane.missile=true;plane.has_release=true;
    plane.release_enu=runner->TargetPosition(plane.target_id);plane.aim_enu=station.pos;
    plane.strike_power=.5;plane.hit_chance=1.;
    m.aircraft.push_back(plane);
    MissionBridge bridge(m,d,1);
    bridge.Step(*runner);
    const auto result=bridge.Finish(*runner);
    SC_EXPECT(result.equipment_disabled.size()==8);
    const auto& live=runner->LiveBatteries().at(station.id);
    SC_EXPECT(live.radiated.count(0) && live.radiated.count(1));
    SC_EXPECT(!live.equipment.Operational() && !live.equipment.Working());
    SC_EXPECT(result.damage.size()==1 && result.damage.front().first==station.id && result.damage.front().second==1.);
    save_detail::Reader reader;
    const auto restored=reader.Outcome(save_detail::OutcomeJson(result));
    SC_EXPECT(reader.error.empty() && restored.equipment_disabled==result.equipment_disabled);
    SC_EXPECT(!result.equipment_minor.empty() || !result.equipment_heavy.empty());
    PackageOutcome mixed;
    mixed.equipment_minor={"site/p18/1"};mixed.equipment_heavy={"site/p14/1"};
    mixed.equipment_disabled={"site/p18/1","site/p14/1"};
    const auto saved=reader.Outcome(save_detail::OutcomeJson(mixed));
    SC_EXPECT(saved.equipment_heavy==mixed.equipment_heavy && saved.equipment_minor==mixed.equipment_minor);
    SC_EXPECT(restored.equipment_minor==result.equipment_minor && restored.equipment_heavy==result.equipment_heavy);
    SC_EXPECT(reader.Outcome(save_detail::OutcomeJson(PackageOutcome{})).equipment_disabled.empty());
    SC_EXPECT(reader.error.empty());
}

SC_TEST("site impacts: campaign review distinguishes assigned equipment from collateral and failed stores") {
    const std::filesystem::path file="test-site-impacts.samlog";
    {
        review::Recorder log(file);
        Package p;p.id=9;p.flights.resize(1);p.flights.front().weapon="rockeye";
        log.SiteImpact(p,0,2,.1,{500.,-100.,0.},1,"bor/p14/1",{"bor/p18/1","bor/ural_truck/1"},true);
        log.SiteImpact(p,0,2,.1,{510.,-125.,0.},2,"bor/p14/1",{},false);
    }
    std::ifstream in(file);
    std::string line;
    SC_EXPECT(static_cast<bool>(std::getline(in,line)));
    SC_EXPECT(line.find("raid/9/1/member/2")!=std::string::npos && line.find("bor/p14/1")!=std::string::npos);
    SC_EXPECT(line.find("bor/p18/1")!=std::string::npos && line.find("bor/ural_truck/1")!=std::string::npos);
    SC_EXPECT(static_cast<bool>(std::getline(in,line)) && line.find("Failed to function")!=std::string::npos);
    in.close();
    std::filesystem::remove(file);
}

SC_TEST("site impacts: both campaign resolvers freeze individual aim points at release and honor stale fixes and duds") {
    for (bool pact:{false,true}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,pact?"air_war/faction_warsaw_pact.json":kReviewFaction,d,&error));
        auto base=std::make_unique<AirCampaign>();
        SC_EXPECT(base->Init(d,6,&error));
        auto posture=base->Posture();
        const std::string weapon=pact?"kab500l":"gbu10";
        d.tuning.values["delivery.cep_laser_m"]=.1;
        for (int mode=0;mode<4;++mode) {
            auto truth=base->Truth();
            auto& target=truth.at(d.theatre.IndexOf("rc_hradec"));
            for (auto& item:d.weapons.weapons) if (item.id==weapon) {
                item.reliability=mode==1?0.:1.;
                item.effect[static_cast<int>(TargetClass::Light)]=1.;
            }
            target.cover=0.;
            Package p;p.id=900;p.tot_h=.01;p.kind=MissionKind::Strike;p.target_object=target.id;p.part=DayPart::Day;
            Flight f;f.aircraft=pact?"su24":"f4e";f.count=2;f.weapon=weapon;f.weapons=1;
            f.aim_key=target.id;f.aim_pos=target.pos;f.delivery=Delivery::Standoff;f.release_index=1;
            if (mode==2) f.aim_pos.x+=600.;
            f.route={{f.aim_pos+Vec3{-8000.,0.,0.},1500.,0.,"entry"},{f.aim_pos,1500.,.01,"target"},
                     {f.aim_pos+Vec3{8000.,0.,0.},1500.,.02,"exit"}};
            p.flights.push_back(f);
            ResolveContext rc;rc.data=&d;rc.posture=&posture;rc.staff=&base->Staff();rc.truth=&truth;rc.continuous_surface=true;
            Resolver resolver;PackageRun run;
            resolver.Begin(p,rc,run,Rng(77));
            resolver.StepTo(p,rc,run,.01001);
            SC_EXPECT(run.impacts.size()==2 && target.equipment.Working()==8);
            for (const auto& hit:run.impacts) {
                const auto slot=static_cast<std::size_t>(hit.member-1);
                SC_EXPECT(hit.assigned.part==target.equipment.parts.at(slot).id);
                SC_EXPECT(Dist2d(hit.assigned.point,target.equipment.Place(f.aim_pos,slot))<.01);
            }
            p.flights[0].aim_pos.x+=6000.;
            p.flights[0].aim_key="rc_kisvar";
            if (mode==3) target.pos.y+=600.;
            resolver.StepTo(p,rc,run,.019);
            SC_EXPECT(run.impacts.empty());
            SC_EXPECT(target.equipment.Working()==(mode==0?6:8));
            SC_EXPECT((target.function==0.)==(mode==0));
            SC_EXPECT(run.out.damage.empty()==(mode!=0));
            if (mode==0) {
                SC_EXPECT(target.equipment.parts[0].repair.grade==RepairGrade::Heavy);
                SC_EXPECT(target.equipment.parts[1].repair.grade==RepairGrade::Heavy);
                RearServices rear;rear.Init(d,truth);
                RebuildWorks works;
                std::vector<RebuildNews> news;
                works.Service(500.,d.theatre.objects,truth,d.tuning,news,rear);
                SC_EXPECT(target.function==0. && !target.equipment.Operational() && rear.WorksLoad(Parts)==0);
            }
            if (mode==1) {
                // The supply theatre must have an actual stocked source outside the station.
                target.equipment.parts[0].DisableFor(RepairGrade::Minor);
                target.function=.875;
                RearServices rear;rear.Init(d,truth);
                RebuildWorks works;
                std::vector<RebuildNews> news;
                works.Service(1.,d.theatre.objects,truth,d.tuning,news,rear);
                SC_EXPECT(rear.WorksLoad(Parts)==1 && rear.Balanced());
                const auto& truck=works.Teams().front();
                SC_EXPECT(truck.materials>=0 && truck.site==d.theatre.IndexOf(target.id));
                const double arrive=truck.start_h;
                works.Service(arrive,d.theatre.objects,truth,d.tuning,news,rear);
                SC_EXPECT(target.function==.875 && rear.Account().delivered[Parts]==1);
                works.Service(arrive+48.,d.theatre.objects,truth,d.tuning,news,rear);
                SC_EXPECT(target.function==1. && !target.equipment.parts[0].disabled && rear.Balanced());
            }
        }
    }
}

SC_TEST("review: pending weapons survive flight exit and stop at the impact boundary") {
    PackageRun run;
    Package p;
    const double duration = FlightHours({}, {3500,0,0}, StoreSpeed("shturm"));
    SC_EXPECT_NEAR(duration * 3600.0, 10.0, 1e-9);
    run.impacts.push_back({duration,0,1,{}});
    SC_EXPECT(!run.Done(p) && run.Next(p) == duration);
    ResolveContext c;
    Resolver().StepTo(p, c, run, duration - 1e-6);
    SC_EXPECT(!run.Done(p));
}

SC_TEST("review: cruise interception has flight time, charged stock and no aircrew casualty") {
    AirWarData d;
    d.theatre.objects.resize(1);
    auto& obj=d.theatre.objects.front();
    obj.id="test";
    auto& defence=obj.defence;
    defence.present=true;defence.radar=false;defence.radius_m=5000.;
    defence.lethality=2.;defence.missiles=1;
    d.faction.aircraft.resize(1);
    auto& missile=d.faction.aircraft.front();
    missile.id="cruise";missile.missile=true;missile.evasion=0.;
    std::vector<ObjectState> truth(1);
    truth[0].id=obj.id;truth[0].missiles=1;truth[0].supply=1.;
    ResolveContext context;context.data=&d;context.truth=&truth;
    struct Group { int package=0; PackageRun run; };
    std::vector<Group> groups(1);
    auto& run=groups[0].run;
    run.order={0};run.next_leg={0};run.arms_left={0};
    std::vector<Package> packages(1);
    packages[0].flights.resize(1);
    auto& f=packages[0].flights.front();
    f.aircraft=missile.id;f.count=1;f.role=FlightRole::Missile;
    f.route.resize(2);
    f.route.front().pos={3000.,0.,0.};f.route.front().agl_m=150.;
    f.route.back().t_h=30./3600.;f.route.back().agl_m=150.;
    CampaignFlights flights;
    flights.Engagements(groups,packages,context,0.);
    SC_EXPECT(f.lost==0 && truth[0].missiles==0 && run.out.missiles_spent==1);
    for (int t=2;t<=10;t+=2) flights.Engagements(groups,packages,context,t/3600.);
    SC_EXPECT(f.lost==1 && run.out.missiles_downed.size()==1 && run.out.losses.empty());
    SC_EXPECT(run.out.missiles_spent==1 && run.out.damaged==0);
    // A generic AAA site has sections, not individually inventoried guns.
    f.lost=0;f.members.clear();
    truth[0].missiles=-1;
    truth[0].equipment.Sections(obj.id,"aaa",3);
    truth[0].equipment.parts[0].disabled=true;
    defence.lethality=0.;
    CampaignFlights guns;
    for (int t=0;t<=6;t+=2) guns.Engagements(groups,packages,context,t/3600.);
    const auto& parts=truth[0].equipment.parts;
    SC_EXPECT(parts[0].fired==0 && parts[1].fired==1 && parts[2].fired==1);
    SC_EXPECT(run.out.missiles_spent==1 && f.lost==0);
}
SC_TEST("fighter: extended IR reach preserves cover when radar missiles are gone") {
    AamDef ir;
    ir.guidance=Guidance::IrAllAspect;
    ir.max_head_m=15000.;ir.max_rear_m=15000.;
    SC_EXPECT(ExtendedReach(ir));
    ir.max_head_m=20000.;ir.max_rear_m=35000.;
    SC_EXPECT(ExtendedReach(ir));
    ir.max_head_m=8000.;ir.max_rear_m=18000.;
    SC_EXPECT(!ExtendedReach(ir));
    ir.guidance=Guidance::Sarh;
    ir.max_head_m=25000.;
    SC_EXPECT(ExtendedReach(ir));
}
SC_TEST("fighter: stores influence decisions and warnings cancel surprise") {
    SC_EXPECT(ChooseApproach(false,false,true,0.,.7,.25)==ApproachChoice::Offset);
    SC_EXPECT(ChooseApproach(false,true,true,0.,.7,.25)==ApproachChoice::Direct);
    SC_EXPECT(ChooseApproach(false,false,true,.8,.7,.25)==ApproachChoice::Direct);
    SC_EXPECT(ChooseApproach(true,false,true,0.,.7,.25)==ApproachChoice::Support);
    SC_EXPECT(ChooseApproach(true,false,true,.8,.7,.95)==ApproachChoice::Direct);
    const Vec3 line{12000.,0.,0.};
    SC_EXPECT(ApproachVector(ApproachChoice::Offset,line,1).y>0.);
    SC_EXPECT(ApproachVector(ApproachChoice::Offset,line,-1).y<0.);
    SC_EXPECT(Dot(ApproachVector(ApproachChoice::Support,line,1),line)<0.);
}
SC_TEST("fighter: campaign manoeuvres use airframe limits and retain energy") {
    CombatMotion fighter,transport;
    fighter.Configure("mig21bis",nullptr);
    transport.Configure("an26",nullptr);
    const Vec3 at{0.,0.,4000.},nose{1.,0.,0.},goal{0.,8000.,4000.};
    const auto first=fighter.Fly(at,nose,goal,2.,240.,false);
    const auto slow=transport.Fly(at,nose,goal,2.,130.,false);
    SC_EXPECT(first.x>0. && first.y>slow.y && slow.y>=0.);
    SC_EXPECT(fighter.plane.load_g>1. && fighter.plane.load_g<=8.51);
    const double initial=fighter.plane.airspeed_mps;
    fighter.Fly(first,first-at,goal,2.,240.,false);
    SC_EXPECT(fighter.plane.airspeed_mps!=initial && fighter.plane.airspeed_mps>0.);
    AircraftType visiting;
    visiting.max_turn_deg_s=16.;visiting.max_load_g=6.;visiting.accel_mps2=5.;
    fighter.Configure("visitor",&visiting);
    SC_EXPECT(fighter.plane.max_turn_rate_rad_s==DegToRad(16.) && fighter.plane.max_load_g==6.);
}
SC_TEST("escort: cross toward the protected pair before pursuing a distant plot") {
    const Vec3 wolf{-90000.,77000.,5000.},coyote{-100000.,57000.,7600.},plot{-51000.,66000.,4640.};
    const auto close=ScreenPoint(wolf,plot,{},0.,true);
    const auto forward=ScreenPoint(wolf,plot,{},0.,false);
    SC_EXPECT(close.y>coyote.y+15000. && forward.y>coyote.y+12000.);
    SC_EXPECT(std::abs(Dist2d(close,wolf)-9000.)<.01);
    SC_EXPECT(std::abs(Dist2d(forward,wolf)-18000.)<.01);
    SC_EXPECT(close.x>wolf.x && forward.x<plot.x);
    SC_EXPECT(ScreenPoint(wolf,wolf,{},0.,false).x==wolf.x);
}
SC_TEST("escort: direct and controller relief stay separate from hostile tracks") {
    FlightVoice voice;
    voice.nodes["escort"]={"package",{0.,0.,5000.},true};
    voice.nodes["sweep"]={"package",{4000.,0.,5000.},true};
    voice.nodes["cap"]={"other",{10000.,0.,5000.},true};
    voice.nodes["post"]={"control",{4000.,0.,100.},true,50000.,false,1};
    voice.nodes["hostile"]={"package",{2000.,0.,5000.},false};
    FlightCue call{"recce",{}, {9000.,0.,3000.},0.,-1,false,false,true,false};
    call.relief=true;
    voice.Report(0,"escort",call);
    const auto log=[](const command::AirGroundMessage&,bool){};
    const auto clear=[](const std::string&){return 0.;};
    auto failed=voice;
    failed.Deliver(1,30./3600.,[](const std::string&){return 1.;},log);
    SC_EXPECT(failed.relief.empty() && failed.copied.empty());
    voice.Deliver(1,30./3600.,clear,log);
    SC_EXPECT(voice.copied.empty() && voice.relief.size()==1 && voice.relief.count("sweep"));
    voice.Deliver(2,60./3600.,clear,log);
    SC_EXPECT(voice.copied.empty() && voice.relief.size()==1 && voice.relief.count("cap"));
    if (voice.relief.count("cap")) SC_EXPECT(voice.relief.at("cap").observed==0.);
}
SC_TEST("controller: visiting ground and airborne posts deliver uncertain, dated reports") {
    for (bool airborne:{false,true}) {
        FlightVoice voice;
        voice.nodes["post"]={"net",{0.,0.,airborne?8000.:20.},true,50000.,airborne,1};
        voice.nodes["fighter"]={"raid/1",{5000.,0.,2000.},true};
        voice.nodes["beyond"]={"raid/2",{90000.,0.,2000.},true};
        voice.Report(0,"post",{"tail/1",{},{20000.,0.,2200.},0.,-1,false,false,true,false});
        auto lost=voice;
        const auto log=[](const command::AirGroundMessage&,bool){};
        lost.Deliver(1,30./3600.,[](const std::string&){return 1.;},log);
        SC_EXPECT(lost.copied.empty());
        voice.Deliver(1,30./3600.,[](const std::string&){return 0.;},log);
        SC_EXPECT(voice.copied.size()==1 && voice.copied.count("fighter"));
        if (!voice.copied.count("fighter")) continue;
        const auto& cue=voice.copied.at("fighter");
        SC_EXPECT(cue.source.find(airborne?"AWACS warning":"Ground control warning")==0);
        SC_EXPECT(!cue.identified && !cue.local && cue.observed==0.);
    }
}
SC_TEST("ground signals: every game set has a channel and receiver coverage is separate from weapon fit") {
    WarningLibrary lib;
    std::string error;
    SC_EXPECT(lib.Load(data,&error));
    const auto specialist="nato_apr38_class_rwr";
    const auto ordinary="nato_alr46_class_rwr";
    std::set<std::string> keys;
    for (const auto* model:{"p14","p18","p15","p19","p40","prv11","s75_radar","s125_radar","kub_radar","osa_9a33","son9_radar","son30_radar","zsu_23_4"}) {
        const auto channel=GroundSignal(model,false);
        SC_EXPECT(!channel.empty() && keys.insert(channel).second);
        SC_EXPECT(lib.transmitters.count(channel)==1);
        SC_EXPECT(lib.transmitters.count(GroundSignal(model,true))==1);
        SC_EXPECT(lib.CanReceive(specialist,channel));
    }
    for (const auto* model:{"ural_truck","zu23","strela1_9p31","unknown"}) SC_EXPECT(GroundSignal(model,false).empty());
    for (const auto* model:{"p14","p18","p15"}) {
        const auto signal=GroundSignal(model,false);
        SC_EXPECT(!lib.CanReceive(ordinary,signal));
        SC_EXPECT(WarningPower(lib.receivers.at(ordinary),lib.transmitters.at(signal),4000.)==-300.);
        for (const auto& spec:lib.arms) {
            const bool dedicated=signal=="p15_search" && spec.first=="agm45_class_7";
            const bool extension=signal=="p15_search" && spec.first=="agm88a_class_harm";
            SC_EXPECT(lib.Covers(spec.first,signal)==(dedicated || extension));
            SC_EXPECT(lib.Compatible(specialist,spec.first,signal)==(dedicated || extension));
            SC_EXPECT(lib.Compatible(ordinary,spec.first,signal)==dedicated);
        }
    }
    SC_EXPECT(!lib.Covers("unknown",GroundSignal("prv11",false)));
    SC_EXPECT(!lib.Covers("agm78b_class_standard_arm","unknown"));
    SC_EXPECT(lib.Covers("agm78b_class_standard_arm",GroundSignal("prv11",false)));
    SC_EXPECT(lib.Covers("agm88a_class_harm",GroundSignal("s75_radar",true)));
    SC_EXPECT(!lib.Covers("kh58_class",GroundSignal("kub_radar",false)));
    SC_EXPECT(lib.Covers("kh58_class",GroundSignal("kub_radar",true)));
    CampaignSeeker missile(6);
    missile.weapon="kh58_class";
    SC_EXPECT(missile.Start(lib,{14000.,0.,2100.},{},GroundSignal("kub_radar",true)));
    if (!missile.world.Scene().arms.empty()) {
        const auto& scene=missile.world.Scene();
        SC_EXPECT(em::ArmTunedTo(lib.arms.at(missile.weapon),scene.arms.front(),scene.emitters.front()));
        missile.Advance(true,true,1./1800.,nullptr,GroundProfile("kub_radar",false));
        SC_EXPECT(!em::ArmTunedTo(lib.arms.at(missile.weapon),scene.arms.front(),scene.emitters.front()));
    }
    SC_EXPECT(!lib.Covers("agm45_class_shrike",GroundSignal("osa_9a33",true)));
    SC_EXPECT(lib.Covers("agm45_class_shrike",GroundSignal("osa_9a33",false)));
}

SC_TEST("ground signals: review separates bearing, uncertain recognition, expiry and seeker coverage") {
    WarningLibrary lib;
    std::string error;
    SC_EXPECT(lib.Load(data,&error));
    const auto& rx=lib.receivers.at("nato_apr38_class_rwr");
    const auto& panel=lib.displays.at(rx.id);
    const auto& tx=lib.transmitters.at(GroundSignal("p18",false));
    auto hit=ReadWarning(panel,"site/p18/1","Radar",RwrState::Search,-70.,.75,0.,0.,1.01);
    hit.GroundReport(lib,rx,panel,tx,1.,"agm88a_class_harm");
    SC_EXPECT(hit.Fresh(1.) && !hit.Fresh(1.+2./3600.) && !hit.Fresh(.99));
    SC_EXPECT(hit.label=="VHF surveillance family" && hit.compatibility.find("outside seeker band")!=std::string::npos);
    const std::filesystem::path file="test-ground-warning.samlog";
    {
        review::Recorder log(file);
        log.RadarWarning(1.,"jet",true,"APR",hit);
        WarningIndication expired;expired.emitter=hit.emitter;
        log.RadarWarning(1.01,"jet",true,"APR",expired);
        auto lamp=hit;
        lamp.label="Radar";lamp.range.clear();
        lamp.compatibility="kh58_class_low · in seeker band";
        log.RadarWarning(1.02,"lamp",true,"SPO-10",lamp);
    }
    std::ifstream in(file);
    std::string line;
    SC_EXPECT(static_cast<bool>(std::getline(in,line)) && line.find("null,null,null")!=std::string::npos &&
        line.find("VHF surveillance family")!=std::string::npos && line.find("outside seeker band")!=std::string::npos &&
        line.find("p18_search")==std::string::npos && line.find("\"rwr\",42972")!=std::string::npos);
    SC_EXPECT(static_cast<bool>(std::getline(in,line)) && line.find("[\"l\",")==0);
    SC_EXPECT(static_cast<bool>(std::getline(in,line)) && line.find("SPO-10 · Search · Radar\"")!=std::string::npos &&
        line.find("kh58")==std::string::npos && line.find("seeker")==std::string::npos);
    in.close();
    std::filesystem::remove(file);
    auto blank=rx;blank.threat_library="unknown";
    hit.GroundReport(lib,blank,panel,tx,1.,"");
    SC_EXPECT(hit.label=="Unidentified radar" && hit.compatibility.empty());
    auto basic=panel;basic.shows_name=false;
    hit.GroundReport(lib,rx,basic,tx,1.,"kh58_class");
    SC_EXPECT(hit.label=="Radar" && hit.compatibility.empty());
}

SC_TEST("individual ARM inventory: mixed issue, isolated loss, recovery and resupply balance on both sides") {
    for (const std::string side:{"nato","warsaw_pact"}) {
        AirWarData d;std::string error;
        SC_EXPECT(LoadAirWarData(data,theatre,"air_war/faction_"+side+".json",d,&error));
        const auto& plane=*d.faction.Aircraft(side=="nato"?"f4e":"mig25bm");
        ArmInventory ledger;
        ledger.Init(d);
        const int initial=ledger.Free();
        SC_EXPECT(initial==d.faction.logistics.arm_stock);
        Package p;
        Flight f;f.count=2;f.aircraft=plane.id;f.callsign="Unknown";f.role=FlightRole::Hunter;
        BriefArmFit(f,plane,d,nullptr);
        p.flights.push_back(f);
        auto& fl=p.flights[0];
        SC_EXPECT(ledger.Reserve(p,d));
        SC_EXPECT(ledger.Free()==initial-4);
        fl.IssueStores();
        const auto load=fl.arm_load;
        SC_EXPECT(load.size()==3 && load[1].size()==2 && load[1][0]!=load[1][1]);
        SC_EXPECT(fl.SpendArm(1,false,1) && !fl.SpendArm(1,false,1) && fl.Aboard(1,0));
        SC_EXPECT(fl.RecordAircraft(true,false,2)==2);
        ++fl.lost;
        fl.aborted=true;
        SC_EXPECT(!fl.SpendArm(2,true,0));
        ledger.Recover(p);ledger.Recover(p);
        SC_EXPECT(ledger.Free()==initial-3);
        SC_EXPECT(ledger.stock.at(load[1][1]).fired==1 && ledger.stock.at(load[1][0]).returned==1);
        SC_EXPECT(ledger.stock.at(load[2][0]).lost>=1 && ledger.stock.at(load[2][1]).lost>=1);
        ledger.Deliver(.5);ledger.Deliver(2.5);
        SC_EXPECT(ledger.Free()==initial);
        for (const auto& row:ledger.stock) SC_EXPECT(row.second.Balanced() && !row.second.issued);
        ArmInventory scarce;
        d.faction.logistics.arm_stock=1.;
        d.faction.logistics.arm_supply_cycle={load[1][1]};
        scarce.Init(d);
        Package reject;reject.flights.push_back(f);
        SC_EXPECT(!scarce.Reserve(reject,d) && scarce.Free()==1);
        scarce.Deliver(1.);
        SC_EXPECT(scarce.Reserve(reject,d) && scarce.Free()==0 && reject.flights[0].arms==2);
        scarce.Recover(reject);
        SC_EXPECT(scarce.Free()==2);
    }
}

SC_TEST("individual ARM inventory: period issue, incomplete intelligence and no imaginary alternate") {
    AirWarData d;std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,"air_war/faction_nato.json",d,&error));
    const auto& plane=*d.faction.Aircraft("f4g");
    d.theatre.year=1984;
    ArmInventory ledger;ledger.Init(d);
    SC_EXPECT(!ledger.stock.count("agm88a_class_harm"));
    Package p;Flight f;f.aircraft=plane.id;f.count=2;
    IntelEntry report;report.threat_radar=true;report.system="s125";report.key="brief";report.exists=report.function=1.;
    BriefArmFit(f,plane,d,&report);
    SC_EXPECT(!f.arm_report.empty() && !f.arm_secondary.empty());
    p.flights.push_back(f);
    SC_EXPECT(ledger.Reserve(p,d));
    const auto& load=p.flights[0].arm_load;
    SC_EXPECT(load[1][0]=="agm78b_class_standard_arm" && load[1][1]=="agm45_class_7");
    report.suspected_decoy=1.;
    BriefArmFit(f,plane,d,&report);
    SC_EXPECT(f.arm_report.empty() && f.arm_secondary.empty());
    d.theatre.year=1987;
    ledger.Init(d);
    SC_EXPECT(!ledger.stock.count("agm78b_class_standard_arm"));
    d.individual_arms=false;
    ledger.Init(d);
    SC_EXPECT(!ledger.Enabled());
}

SC_TEST("individual ARM inventory: a played loss and non-leading station survive a save") {
    PackageOutcome o;o.arms_fired=1;
    o.arm_use.push_back({1,2,1,"kh58_class"});
    LossRecord loss;loss.flight=1;loss.slot=2;o.losses.push_back(loss);
    save_detail::Reader reader;
    const auto restored=reader.Outcome(save_detail::OutcomeJson(o));
    SC_EXPECT(reader.error.empty() && restored.losses.size()==1 && restored.losses[0].slot==2);
    SC_EXPECT(restored.arm_use.size()==1 && restored.arm_use[0].flight==1 && restored.arm_use[0].slot==2 &&
              restored.arm_use[0].station==1 && restored.arm_use[0].weapon=="kh58_class");
}

SC_TEST("ground signals: phased equipment stays with a flight and respects individual stores") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadFactionFile(data+"/air_war/faction_nato.json",d.faction,&error));
    const auto& plane=*d.faction.Aircraft("f4g");
    const auto lib=std::make_shared<WarningLibrary>();
    SC_EXPECT(lib->Load(data,&error));d.warning_library=lib;
    d.theatre.year=1985;
    int first=0,second=0;
    for (int n=0;n<512;++n) {
        Flight f;f.callsign="Flight "+std::to_string(n);f.count=2;f.aircraft=plane.id;
        f.AssignArms(plane,1985);f.IssueStores();
        SC_EXPECT(f.arm_fit==plane.ArmEm(1985,f.callsign));
        SC_EXPECT(plane.ArmEm(1968,f.callsign).empty());
        SC_EXPECT(plane.ArmEm(1984,f.callsign)=="agm78b_class_standard_arm");
        SC_EXPECT(plane.ArmEm(1987,f.callsign)=="agm88a_class_harm");
        if (f.arm_fit=="agm88a_class_harm") {
            ++first;
            SC_EXPECT(plane.ArmEm(1986,f.callsign)==f.arm_fit);
        } else SC_EXPECT(f.arm_fit=="agm78b_class_standard_arm");
        if (plane.ArmEm(1986,f.callsign)=="agm88a_class_harm") ++second;
        SC_EXPECT(d.ArmReach(plane,7000.,nullptr,f.arm_fit)==lib->arms.at(f.arm_fit).max_range_m);
        const auto selected=f.arm_fit;
        f.callsign="Reassigned";
        SC_EXPECT(f.ArmFit(plane,1987)==selected && f.ArmFit(plane,1984)==selected);
        SC_EXPECT(f.SpendArm(1) && f.racks[1].antiRadar==1 && f.racks[2].antiRadar==2);
        SC_EXPECT(f.GroundManifest(2,selected).find(selected)!=std::string::npos);
    }
    std::printf("    HARM allocation over 512 flights: %d in 1985 and %d in 1986\n",first,second);
    SC_EXPECT(first>75 && first<180 && second>190 && second<320);
    const auto& phantom=*d.faction.Aircraft("f4e");
    Flight briefed;
    briefed.callsign="Flight 42";
    IntelEntry report;
    report.system="s75";
    BriefArmFit(briefed,phantom,d,&report);
    SC_EXPECT(briefed.arm_fit=="agm45_class_ef");
    report.system="s125";
    SC_EXPECT(!d.warning_library->Covers(briefed.arm_fit,GroundSignal("s125_radar",true)));
    BriefArmFit(briefed,phantom,d,&report);
    SC_EXPECT(briefed.arm_fit=="agm45_class_i");
    report.exists=.1;
    BriefArmFit(briefed,phantom,d,&report);
    SC_EXPECT(briefed.arm_fit=="agm45_class_shrike");
    SC_EXPECT(phantom.ArmEm(1985,"Flight 42")=="agm45_class_shrike");
    report.exists=1.;report.system="p15";briefed.role=FlightRole::Hunter;briefed.count=2;
    BriefArmFit(briefed,phantom,d,&report);
    SC_EXPECT(briefed.arm_fit=="agm45_class_7" && briefed.arms==2*phantom.arms);
    const auto& receiver=phantom.RwrEm(1985);
    SC_EXPECT(lib->Compatible(receiver,briefed.arm_fit,GroundSignal("p15",false)));
    for (const auto* radar:{"p14","p18"}) {
        SC_EXPECT(!lib->Compatible(receiver,briefed.arm_fit,GroundSignal(radar,false)));
        SC_EXPECT(!lib->Covers(briefed.arm_fit,GroundSignal(radar,false)));
    }
    SC_EXPECT(!lib->Compatible(receiver,"agm45_class_shrike",GroundSignal("p15",false)));
    d.theatre.year=1967;
    BriefArmFit(briefed,phantom,d,&report);
    SC_EXPECT(briefed.arm_fit=="agm45_class_shrike");
    d.theatre.year=1985;
    report.system="s125";report.key="test";
    std::set<std::string> planned;
    for (int i=0;i<64;++i) {
        briefed.callsign="Test "+std::to_string(i);
        BriefArmFit(briefed,phantom,d,&report);
        planned.insert(briefed.arm_fit);
    }
    SC_EXPECT(planned.size()==2 && planned.count("agm45_class_i") && planned.count("agm45_class_7"));
}

SC_TEST("ground signals: preflight seeker issue survives re-tasking without combining the heads") {
    FactionDef pact;
    WarningLibrary lib;
    std::string error;
    SC_EXPECT(lib.Load(data,&error) && LoadFactionFile(data+"/air_war/faction_warsaw_pact.json",pact,&error));
    const auto* hunter=pact.Aircraft("mig25bm");
    SC_EXPECT(hunter!=nullptr);
    if (!hunter) return;
    std::set<std::string> fits;
    for (int n=0;n<128;++n) {
        Flight flight;
        flight.callsign="Flight "+std::to_string(n);
        flight.count=2;
        flight.AssignArms(*hunter,1985);
        flight.IssueStores();
        const auto fit=flight.arm_fit;
        fits.insert(fit);
        SC_EXPECT(hunter->ArmEm(1985,flight.callsign)==fit && lib.arms.count(fit));
        flight.callsign="Reassigned";
        SC_EXPECT(flight.ArmFit(*hunter,1985)==fit && flight.SpendArm(2));
        SC_EXPECT(flight.GroundManifest(2,fit).find(fit)!=std::string::npos);
        SC_EXPECT(flight.racks[1].antiRadar==2 && flight.racks[2].antiRadar==1);
    }
    SC_EXPECT(fits.size()==3 && hunter->ArmEm(1985)=="kh58_class");
    for (const auto* model:{"s75_radar","s125_radar","zsu_23_4"}) {
        int compatible=0;
        for (const auto& fit:fits) compatible+=lib.Compatible(hunter->RwrEm(1985),fit,GroundSignal(model,true));
        SC_EXPECT(compatible==1);
    }
}

SC_TEST("ground signals: classification uses measured cues and retains only common evidence on ties") {
    WarningLibrary lib;
    std::string error;
    SC_EXPECT(lib.Load(data,&error));
    const auto& rx=lib.receivers.at("nato_apr38_class_rwr");
    auto& book=lib.catalogues.at(rx.threat_library);
    for (int order=0;order<2;++order) {
        for (const auto* id:{"s125_radar_search","s125_radar_track","kub_radar_track"}) {
            const auto& tx=lib.transmitters.at(id);
            auto match=lib.Match(rx,tx);
            em::EmitterSignature sig;
            match.Apply(sig,em::Side::Blue);
            SC_EXPECT(sig.hostile && sig.library_id=="ambiguous_radar" && sig.library_kind=="track");
            SC_EXPECT(lib.Recognition(rx,tx)=="Ambiguous radar");
            SC_EXPECT(lib.Compatible(rx.id,"agm45_class_shrike",id));
        }
        std::reverse(book.entries.begin(),book.entries.end());
    }
    const auto& tx=lib.transmitters.at("s125_radar_track");
    const auto base=*lib.Match(rx,tx).entry;
    for (int mode=0;mode<3;++mode) {
        auto other=base;
        other.id="contradiction";
        if (mode==0) other.kind="missile_guidance";
        if (mode==1) other.kind="jammer";
        if (mode==2) other.owner=em::Side::Blue;
        book.entries={base,other};
        for (int order=0;order<2;++order) {
            const auto match=lib.Match(rx,tx);
            em::EmitterSignature sig;
            match.Apply(sig,em::Side::Blue);
            SC_EXPECT(match.conflict && !sig.hostile && sig.library_id=="unresolved" && sig.library_kind.empty());
            SC_EXPECT(!lib.Compatible(rx.id,"agm88a_class_harm",tx.id));
            std::reverse(book.entries.begin(),book.entries.end());
        }
    }
}

SC_TEST("ground signals: played and campaign eligibility agree across all game channels and carried fits") {
    WarningLibrary lib;
    EmLinkDef defs;
    std::string error;
    const bool loaded=lib.Load(data,&error) && LoadEmLinkDef(data,"em/osa_ak.json","osa_ak_soc","osa_ak_ssc",defs,&error,
        {"em/nato_1985.json","em/pact_1985.json","em/generic.json"});
    SC_EXPECT(loaded);
    if (!loaded) return;
    std::set<std::string> channels;
    for (auto model:{"p14","p18","p15","prv11","s75_radar","s125_radar","kub_radar","osa_9a33","son9_radar","son30_radar","zsu_23_4"})
        for (bool lock:{false,true}) channels.insert(GroundSignal(model,lock));
    SC_EXPECT(channels.size()==18);
    // The command post's played P-19 is a separate definition, outside the campaign roster.
    em::EmLibrary post;
    SC_EXPECT(em::LoadEmLibraryFile(data+"/em/p19.json",post).ok && post.radars.size()==1);
    if (post.radars.empty()) return;
    const auto& p19=post.radars.front().emitter;
    SC_EXPECT(p19.id=="p19");
    lib.transmitters.emplace(p19.id,p19);
    channels.insert(p19.id);
    SC_EXPECT(lib.Compatible("nato_apr38_class_rwr","agm88a_class_harm",p19.id));
    SC_EXPECT(!lib.Compatible("nato_apr38_class_rwr","agm78b_class_standard_arm",p19.id));
    const auto compare=[&](const std::string& rx,const std::vector<std::string>& fits) {
        for (const auto& fit:fits) {
            const auto& spec=lib.arms.at(fit);
            const auto& sensor=spec.cue_receiver.empty()?rx:spec.cue_receiver;
            auto link=std::make_unique<EmSensorLink>(GeoPoint{},nullptr,5u,defs,Vec3{0.,0.,3.});
            link->SetTargetRwr("t",rx,fit);
            link->SyncTarget("t",true,{0.,9000.,1500.},{},5.,false);
            link->Advance(.1);
            auto& scene=link->World().Scene();
            em::EsmState* receiver=nullptr;
            for (auto& slot:scene.esm) if (scene.lib.esm.at(slot.def_index).id==sensor) receiver=&slot;
            SC_EXPECT(receiver!=nullptr);
            if (!receiver) return;
            for (const auto& id:channels) {
                const auto& wave=lib.transmitters.at(id).waveform;
                receiver->contacts.clear();
                em::EsmContact contact;
                contact.sig.freq_hz=wave.freq_hz;
                contact.sig.prf_hz=wave.prf_hz;
                contact.sig.pulse_width_s=wave.pulse_width_s;
                contact.last_seen_s=link->World().Time();
                contact.power_dbw=-60.;
                em::Identify(scene,lib.receivers.at(sensor),em::Side::Blue,contact);
                if (lib.CanReceive(sensor,id)) receiver->contacts.push_back(contact);
                SC_EXPECT(!link->WarningOf("t").launch);
                EmSensorLink::RwrSignal sig;
                const bool played=link->RwrRadarInBand("t",spec.freq_min_hz,spec.freq_max_hz,0.,kPi,sig);
                SC_EXPECT(played==(lib.CanReceive(sensor,id) && lib.Covers(fit,id)));
                SC_EXPECT(played==lib.Compatible(rx,fit,id));
                if (played) {
                    const int serial=link->LaunchArmFrom("t",fit,{100.,200.,0.},sig);
                    SC_EXPECT(serial!=0);
                    if (!spec.cue_receiver.empty()) {
                        SC_EXPECT(id==GroundSignal("p15",false));
                        SC_EXPECT(!lib.CanReceive(rx,id));
                        SC_EXPECT(!link->WarningOf("t").lock);
                        link->SetRwrOn("t",false);
                        SC_EXPECT(!link->RwrRadarInBand("t",spec.freq_min_hz,spec.freq_max_hz,0.,kPi,sig));
                        link->SetRwrOn("t",true);
                        receiver->contacts.push_back(contact);
                        SC_EXPECT(link->RwrRadarInBand("t",spec.freq_min_hz,spec.freq_max_hz,0.,kPi,sig));
                    }
                    if (serial) {
                        const auto& round=scene.arms.back();
                        SC_EXPECT(round.id==serial && scene.lib.arms.at(round.def_index).id==fit);
                    }
                }
            }
            if (!spec.cue_receiver.empty()) {
                em::EsmContact signal;
                signal.sig.freq_hz=lib.transmitters.at(GroundSignal("p15",false)).waveform.freq_hz;
                signal.last_seen_s=link->World().Time();
                signal.power_dbw=-60.;
                receiver->contacts={signal};
                EmSensorLink::RwrSignal sample;
                SC_EXPECT(link->RwrRadarInBand("t",spec.freq_min_hz,spec.freq_max_hz,0.,kPi,sample));
                link->ExpendArmCue("t");
                SC_EXPECT(!link->RwrRadarInBand("t",spec.freq_min_hz,spec.freq_max_hz,0.,kPi,sample));
            }
        }
    };
    compare("nato_alr46_class_rwr",{"agm45_class_shrike","agm45_class_7","agm45_class_ef","agm45_class_g","agm45_class_i"});
    compare("nato_apr38_class_rwr",{"agm78b_class_standard_arm","agm88a_class_harm","agm88a_class_legacy"});
    compare("pact_spo10_class_rwr",{"kh58_class","kh58_class_low","kh58_class_high"});
}

SC_TEST("ground signals: a played mount switches channel without cloning or leaving an emitter on") {
    EmLinkDef def;
    std::string error;
    SC_EXPECT(LoadEmLinkDef(data,"em/osa_ak.json","osa_ak_soc","osa_ak_ssc",def,&error));
    auto link=std::make_unique<EmSensorLink>(GeoPoint{},nullptr,7u,def,Vec3{});
    const auto size=link->World().Scene().emitters.size();
    for (bool tracking:{false,true,false}) {
        const auto& profile=*GroundProfile("kub_radar",tracking);
        link->SetForeignEmitter("mount:site/kub/1",{1000.,2000.,0.},profile,true);
        const auto& tx=link->World().Scene().emitters.back();
        SC_EXPECT(link->World().Scene().emitters.size()==size+1);
        SC_EXPECT(tx.InAir() && tx.def.id==GroundSignal("kub_radar",tracking));
        SC_EXPECT((tx.freq_hz>0.?tx.freq_hz:tx.def.waveform.freq_hz)==profile.waveform.freq_hz);
    }
    link->SetForeignEmitter("mount:site/kub/1",{},*GroundProfile("kub_radar",false),false);
    SC_EXPECT(!link->SiteSearchRadiating("mount:site/kub/1"));
}

SC_TEST("review: strategic ARM seeker follows emissions and cannot damage an absent platform") {
    WarningLibrary lib;
    std::string error;
    SC_EXPECT(lib.Load(data,&error));
    CampaignSeeker check(123);
    check.weapon="kh58_class";
    SC_EXPECT(!check.Start(lib,{14000.,0.,2100.},{},"unknown"));
    SC_EXPECT(!check.Start(lib,{14000.,0.,2100.},{},GroundSignal("osa_9a33",true)));
    SC_EXPECT(check.Start(lib,{14000.,0.,2100.},{},GroundSignal("osa_9a33",false)));
    for (bool live:{false,true}) {
        CampaignSeeker seeker(123);
        seeker.weapon="agm88a_class_harm";
        SC_EXPECT(seeker.Start(lib,{14000.,0.,2100.},{},"osa_ak_ssc"));
        if (seeker.world.Scene().arms.empty()) continue;
        auto result=em::ArmOutcome::Flying;
        for (int tick=1;tick<=180 && result==em::ArmOutcome::Flying;++tick)
            result=seeker.Advance(live,live,tick/1800.,nullptr);
        SC_EXPECT(result!=em::ArmOutcome::Flying);
        const auto& arm=seeker.world.Scene().arms.front();
        if (live) SC_EXPECT(arm.last_heard_s>0.);
        else SC_EXPECT(result==em::ArmOutcome::Missed && arm.hit_platform==0);
    }
}
SC_TEST("controller: heading comes from the reporting set and survives relay without a new fix") {
    command::SectorReport anchor,r;
    r.raid=2;r.subject="raid/2/1/member/1";r.source="rc/p18/1";
    r.controller="sector";r.receiver=1;r.sigma=300.;
    r.MeasureCourse(anchor);
    SC_EXPECT(r.Heading()=="Heading unknown");
    r.observed=5./3600.;r.pos.x=1200.;r.MeasureCourse(anchor);
    SC_EXPECT(r.confidence==0.);
    r.observed=15./3600.;r.pos.x=3600.;r.MeasureCourse(anchor);
    SC_EXPECT(r.Heading().find("090°")!=std::string::npos);
    SC_EXPECT(r.PlanningPoint(r.observed).x>r.pos.x);
    SC_EXPECT(r.PlanningPoint(r.observed+181./3600.).x==r.pos.x);
    command::AirPicture board;
    command::AirPlot report;
    r.due=25./3600.;report.fix=r;report.course_reported=true;
    board.Send(report);
    const auto advance=[&](double t){
        board.Step(t/3600.,"hq",10.,[](std::size_t){return true;},
                   [](const command::AirPlot&,bool,bool){});
    };
    advance(25.);SC_EXPECT(board.National().empty());advance(35.);
    SC_EXPECT(board.National().size()==1);
    if (!board.National().empty()) {
        const auto& fix=board.National().begin()->second.fix;
        SC_EXPECT(fix.observed==r.observed && fix.pos.x==3600. && fix.Heading()==r.Heading());
    }
    SC_EXPECT(command::CourseDegrees({0.,1.,0.},.8)==0);
    SC_EXPECT(command::CourseDegrees({-1.,0.,0.},.5)==270);
    SC_EXPECT(command::CourseDegrees({0.,-1.,0.},.5)==180);
    auto rough=r;rough.confidence=.12;rough.sigma=2000.;rough.estimated_velocity={0.,175.,0.};
    SC_EXPECT(rough.Heading()=="Rough heading 000°");
    SC_EXPECT(rough.PlanningPoint(r.observed).y>0.);
    SC_EXPECT(!VectorPolicy::Approve(rough,{3000.,1000.,0.},r.observed));
}
SC_TEST("controller: a fresh sighting cannot displace a CAP or a better intercept") {
    command::SectorReport first;
    first.subject="raid/1/2/member/1";first.raid=1;first.observed=1.;first.sigma=500.;
    first.pos={60000.,0.,3000.};first.confidence=.9;first.estimated_velocity={-200.,0.,0.};
    const Vec3 fighter{0.,0.,3000.};
    const auto aim=first.Project(fighter,1.,300.,0.);
    SC_EXPECT(VectorPolicy::Approve(first,aim,1.));
    SC_EXPECT(!VectorPolicy::Approve(first,first.Project(fighter,1.,300.,.99),1.));
    const double h=1.+30./3600.;
    auto fresh=first;fresh.observed=h;fresh.pos.x-=6000.;
    const auto update=fresh.Project(fighter,h,300.,0.);
    SC_EXPECT(!VectorPolicy::Approve(fresh,fresh.pos,h,&first));
    fresh.confidence=.35;
    SC_EXPECT(!VectorPolicy::Approve(fresh,update,h,&first));
    fresh.confidence=.95;
    fresh.subject="raid/1/3/member/1";
    SC_EXPECT(!VectorPolicy::Approve(fresh,update,h,&first));
    fresh.subject="raid/1/2/member/2";
    SC_EXPECT(VectorPolicy::Approve(fresh,update,h,&first));
    SC_EXPECT(!VectorPolicy::Approve(first,aim,h,&fresh));
    SC_EXPECT(!VectorPolicy::Approve(first,aim,1.+100./3600.));
    fresh.confidence=0.;
    SC_EXPECT(!VectorPolicy::Approve(fresh,update,h));
}
SC_TEST("controller: reserve isolated reports for nearby crews without better information") {
    for (bool airborne:{true,false}) {
        FlightVoice voice;voice.selective=true;
        voice.nodes["post"]={"net",{0.,0.,airborne?8000.:20.},true,90000.,airborne,2};
        voice.nodes["near"]={"raid/1",{16000.,0.,2000.},true};
        voice.nodes["assigned"]={"raid/3",{16000.,0.,2000.},true};
        voice.nodes["assigned"].covered="tail/1";
        voice.nodes["far"]={"raid/2",{40000.,0.,2000.},true};
        const auto roll=[](const std::string&){return 0.;};
        std::vector<std::string> calls;
        const auto log=[&](const command::AirGroundMessage& m,bool){calls.push_back(m.text);};
        voice.Report(0,"post",{"tail/1",{},{20000.,0.,2200.},0.,-1,false,false,true,false});
        voice.Deliver(1,30./3600.,roll,log);
        SC_EXPECT(voice.copied.size()==1 && voice.copied.count("near"));
        SC_EXPECT(calls.size()==1 && calls.front().find("advisory only")!=std::string::npos);
        // The controller kept its first observation even though the distant crew never heard it.
        voice.Report(3,"post",{"tail/1",{},{35000.,0.,2200.},90./3600.,-1,false,false,true,false});
        voice.Deliver(4,120./3600.,roll,log);
        SC_EXPECT(voice.copied.size()==1 && voice.copied.count("far"));
        SC_EXPECT(calls.size()==2 && calls.back().find("controller track")!=std::string::npos);
        SC_EXPECT(voice.copied.count("far") && voice.copied.at("far").motion>0.);
    }
}
SC_TEST("controller: project only fresh observations, retain the reported point") {
    command::SectorReport first,latest;
    first.raid=latest.raid=1;
    latest.pos={6000.,0.,0.};latest.observed=30./3600.;
    latest.UpdateMotion(first);
    SC_EXPECT(latest.Project({},40./3600.,300.,0.).x>latest.pos.x);
    SC_EXPECT(latest.Project({},40./3600.,300.,1.).x==6000.);
    SC_EXPECT(latest.Project({},200./3600.,300.,0.).x==6000.);
    SC_EXPECT(first.Project({},0.,300.,0.).x==0.);
    SC_EXPECT(latest.pos.x==6000.);
    SC_EXPECT(std::abs(latest.Project({},40./3600.,300.,0.).x-24000.)<.01);
    SC_EXPECT(std::abs(latest.Project({20000.,0.,0.},40./3600.,200.,0.).x-14000.)<.01);
    SC_EXPECT(latest.Project({},40./3600.,150.,0.).x==6000.);
    command::SectorReport different;
    different.raid=1;different.subject="other";different.observed=60./3600.;
    different.UpdateMotion(latest);
    SC_EXPECT(different.confidence==0.);
}

SC_TEST("battery: national roster splits regimental radars, militia teams and shared transport once") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    const auto get=[&](const std::string& id) -> const FireUnit& {
        return campaign->Truth().at(static_cast<std::size_t>(d.theatre.IndexOf(id))).equipment;
    };
    const auto& a=get("kesmark_p40");
    const auto& b=get("ludas_p19");
    SC_EXPECT(a.Count("search")==1 && b.Count("search")==1);
    SC_EXPECT(a.parts.front().model=="p40" && b.parts.front().model=="p19");
    SC_EXPECT(a.Count("support")+b.Count("support")==4 && a.Count("liaison")+b.Count("liaison")==2);
    SC_EXPECT(a.CanSearch() && b.CanSearch() && !a.CanMeasureHeight() && !b.CanFire());
    SC_EXPECT(get("dam_manpads").Count("launcher")+get("ps_main_manpads").Count("launcher")==6);
    SC_EXPECT(get("dam_aaa").Count("gun")==2);
    SC_EXPECT(get("osa_21").Count("workshop")==1 && get("osa_21").Count("spares")==1);
    SC_EXPECT(get("s60_3").Count("tow")==8 && get("ks30_east").Count("tow")==4);
}

SC_TEST("battery: search, height, power and transport fail separately") {
    command::OobUnit u;
    u.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2},{"ural_truck",3}};
    FireUnit eq;
    eq.Muster(u,"station","",-1);
    SC_EXPECT(eq.CanMeasureHeight() && !eq.CanFire() && eq.CanMove());
    eq.parts[0].DisableFor();
    eq.parts[3].DisableFor();
    SC_EXPECT(eq.CanSearch() && eq.CanSense(1) && eq.CanSense(2) && !eq.CanSense(0));
    eq.parts[2].DisableFor();
    SC_EXPECT(eq.CanSearch() && !eq.CanMeasureHeight() && eq.Watch(1,1.,false));
    eq.parts[5].DisableFor();
    SC_EXPECT(eq.MarchFactor()>1. && eq.CanMove());
    SC_EXPECT_NEAR(eq.CrewCondition(eq.Capacity()),1.,1.e-8);
    SC_EXPECT_NEAR(eq.CrewCondition(eq.Capacity()*.6),.6,1.e-8);
    eq.parts[6].DisableFor();eq.parts[7].DisableFor();
    SC_EXPECT(!eq.CanMove() && eq.CanSense(1));
    eq.parts[4].DisableFor();
    SC_EXPECT(!eq.Powered() && !eq.Watch(1,1.,true) && !eq.InService() && eq.Emitter()==FireUnit::none);
}

SC_TEST("battery: the height clock survives a newer sweep, expires alone and never jumps to a wingman") {
    command::AirPicture net;
    command::AirPlot p;
    auto& r=p.fix;
    r.raid=2;r.subject="raid/2/1/member/1";r.source="rc/p18/1";r.controller="sector";r.receiver=1;
    int expired=0;
    const auto step=[&](double t) {
        net.Step(t/3600.,"hq",0.,[](std::size_t){return true;},
                 [&](const command::AirPlot& row,bool,bool lost){if (row.height_expired && !lost) ++expired;});
    };
    const auto send=[&](double obs,double due,double height) {
        r.observed=obs/3600.;r.due=due/3600.;r.pos={obs,100.,height<0.?0.:3500.};
        r.height_source=height<0.?"":"rc/prv11/1";r.height_observed_h=height<0.?-1.:height/3600.;
        net.Send(p);step(due);
    };
    const auto current=[&]() -> const command::AirPlot& {return net.National().at("raid/2/1");};
    send(10.,12.,-1.);
    send(6.,14.,12.);
    SC_EXPECT(current().fix.pos.x==10. && current().fix.pos.z==3500.);
    send(23.,25.,-1.);
    SC_EXPECT(current().fix.pos.x==23. && current().fix.pos.z==3500.);
    SC_EXPECT_NEAR(net.NextEvent()*3600.,52.,1.e-6);
    step(52.);
    SC_EXPECT(expired==2 && current().height_h<0. && current().fix.height_source.empty());
    SC_EXPECT(current().fix.pos.z==0. && current().fix.pos.x==23. && current().Usable(52./3600.));
    send(54.,61.,60.);
    r.subject="raid/2/1/member/2";
    send(62.,63.,-1.);
    SC_EXPECT(current().fix.pos.z==0. && current().height_h<0.);
}

SC_TEST("battery: launcher damage leaves the controller live, director damage leaves search live") {
    command::OobUnit u;
    u.equipment={{"p18",1},{"s75_radar",1},{"s75_launcher",6},{"s75_transloader",2},{"diesel_generator",1}};
    FireUnit eq;
    eq.Muster(u,"site","s75",6);
    int rounds=6;
    const auto controller=eq.parts[1].id;
    SC_EXPECT(eq.Fire(6,rounds)==6 && eq.ReloadRoom(6)==6);
    eq.parts[8].DisableFor();
    SC_EXPECT(eq.ReloadRoom(6)==3);
    eq.parts[9].DisableFor();
    SC_EXPECT(eq.ReloadRoom(6)==0);
    eq.parts[9].disabled=false;
    rounds=eq.ReloadRoom(6);eq.Reconcile(rounds);
    eq.parts[9].DisableFor();
    SC_EXPECT(eq.Fire(1,rounds)==1 && rounds==2);
    eq.parts[eq.salvo.front()].DisableFor();
    SC_EXPECT(eq.Controls(controller) && eq.CanFire());
    eq.parts[1].DisableFor();
    SC_EXPECT(!eq.Controls(controller) && !eq.CanFire() && eq.CanSearch() && eq.InService());
    SC_EXPECT(!eq.Ready(rounds) && eq.Watch(0,0.,false) && eq.AfterLoss(1.,11)>0.);
    eq.parts[10].DisableFor();
    SC_EXPECT(!eq.CanSearch() && !eq.InService());
}

SC_TEST("battery: command loss leaves local TELARs, director loss leaves local sights and tow loss stops movement") {
    command::OobUnit u;
    u.equipment={{"pu12m",1},{"osa_9a33",4},{"tzm_9t217",2}};
    FireUnit eq;
    eq.Muster(u,"local","osa",24);
    SC_EXPECT(eq.Linked() && !eq.Watch(2,0.,false));
    eq.parts[0].DisableFor();
    SC_EXPECT(!eq.Linked() && eq.Watch(2,0.,false) && eq.Available(24)==24);
    eq.parts[2].DisableFor();
    SC_EXPECT(!eq.CanSense(2) && eq.Available(24)==18 && eq.CanSense(1));
    u.equipment={{"s60_gun",6},{"son9_radar",1},{"ural_truck",2}};
    eq.Muster(u,"gun","s60",-1);
    SC_EXPECT(!eq.LocalGuns() && eq.CanFire());
    eq.parts[0].DisableFor();
    SC_EXPECT(eq.LocalGuns() && eq.Ready(-1) && eq.Emitter()==FireUnit::none);
    eq.parts[7].DisableFor();eq.parts[8].DisableFor();
    SC_EXPECT(!eq.CanMove() && eq.Ready(-1));
    for (std::size_t i=1;i<=6;++i) eq.parts[i].DisableFor();
    SC_EXPECT(!eq.CanFire() && !eq.InService());
}

SC_TEST("battery: played mission search produces no altitude and surviving sensors retain only their own plots") {
    auto def=std::make_unique<ScenarioDef>();
    auto console=std::make_unique<ConsoleData>();
    std::string error;
    const bool loaded=LoadScenarioFile(data+"/scenarios/osa_emcon_tv.json",data,*def,*console,&error);
    SC_EXPECT(loaded);
    if (!loaded) return;
    auto runner=std::make_unique<ScenarioRunner>(std::move(*def),std::move(*console));
    runner->Step(.1);
    command::OobUnit u;
    u.equipment={{"p14",1},{"p18",1},{"prv11",1},{"diesel_generator",2}};
    FireUnit eq;
    eq.Muster(u,"station","",-1);
    auto& b=runner->BindBattery("station",{},eq);
    const Vec3 target{12000.,0.,3000.};
    for (int i=0;i<10;++i) runner->ScanBattery(b,"plane"+std::to_string(i),target,10.,0.);
    bool search=false,height=false;
    for (const auto& row:b.picture) {
        if (row.first.first==2) height=row.second.height_agl>0.;
        else {search=true;SC_EXPECT(row.second.point.z==0. && row.second.height_agl<0.);}
    }
    SC_EXPECT(search && height);
    b.equipment.parts[2].DisableFor();
    runner->ScanBattery(b,"plane0",target,10.,0.);
    SC_EXPECT(!b.picture.empty() && b.radiated.at(2)<0.);
    for (const auto& row:b.picture) SC_EXPECT(row.first.first<2);
    b.equipment.parts[3].DisableFor();b.equipment.parts[4].DisableFor();
    runner->ScanBattery(b,"plane0",target,10.,0.);
    SC_EXPECT(b.picture.empty() && b.next.empty());
}

SC_TEST("battery: director, dispersed mounts, disabled receiver and gun section") {
    FireUnit eq;
    for (const auto& name:{"s75m2","s125m1","kub"}) {
        eq.Scenario("site",name,6,1);
        int rounds=6;
        const auto director=eq.Emitter(),mount=eq.NextMount();
        SC_EXPECT(director!=mount && eq.parts[director].role=="guidance");
        SC_EXPECT(!eq.Hit(mount));
        eq.BatteryVolley(2,rounds);
        SC_EXPECT(rounds==4 && eq.salvo.size()==2);
        SC_EXPECT(eq.Hit(director) && !eq.Hit(director) && !eq.Ready(rounds));
    }
    eq.Scenario("mobile","osa",24,4);
    int rounds=24;
    SC_EXPECT(eq.Watch(0,0.,false) && !eq.Watch(1,0.,false) && eq.Watch(1,120.,false));
    SC_EXPECT(eq.Watch(3,0.,true));
    SC_EXPECT(eq.Hit(1) && eq.Operational() && eq.Available(rounds)==18);
    eq.BatteryVolley(2,rounds,{1,2,3});
    SC_EXPECT(eq.salvo.size()==2 && eq.salvo[0]==2 && eq.salvo[1]==3 && rounds==22);
    UnitMove trip;
    trip.to={5000.,200.,0.};trip.arrive_h=1.;
    SC_EXPECT((eq.Place({},0)-eq.Place({},2)).Length()==3000.);
    SC_EXPECT((eq.Place({},2,&trip,1.)-eq.Place(trip.to,2)).Length()<.001);
    eq.Scenario("gun","zsu234",-1,4);
    int gun=-1;
    eq.BatteryVolley(2,gun);
    SC_EXPECT(eq.salvo.size()==2 && eq.parts[0].fired==1 && gun==-1);
    SC_EXPECT(eq.Hit(2) && eq.Operational());
    eq.Scenario("optic","strela1",16,4);
    SC_EXPECT(eq.Emitter()==FireUnit::none);
    eq.Scenario("aaa","s60",-1,1);
    SC_EXPECT(eq.Hit(eq.Emitter()) && !eq.Operational());
}

SC_TEST("review: campaign launchers share one stock and depend on their fire control") {
    command::OobUnit unit;
    unit.equipment = {{"s75_launcher", 6}, {"s75_radar", 1}, {"p18", 1}, {"diesel_generator", 1}, {"s75_transloader", 2}};
    FireUnit fire;
    int count = 6;
    fire.Muster(unit, "site", "s75m2", count);
    SC_EXPECT(fire.parts.size() == 11 && fire.Loaded() == 6);
    SC_EXPECT(fire.Fire(2, count) == 2 && fire.Loaded() == 4 && count == 4);
    SC_EXPECT(fire.salvo.size() == 2 && fire.salvo[0] != fire.salvo[1]);
    fire.RadarHit();
    SC_EXPECT(!fire.Ready(count) && fire.Fire(1, count) == 0 && count == 4);
    fire.Restore(0.4);
    SC_EXPECT(fire.Ready(count) && fire.Fire(8, count) == 4 && !fire.Ready(count));
    count = 3;
    fire.Reconcile(count);
    SC_EXPECT(fire.Loaded() == count && fire.Ready(count));
    unit.equipment = {{"osa_9a33", 4}};
    count = 24;
    fire.Muster(unit, "battery", "osa", count);
    fire.RadarHit();
    SC_EXPECT(fire.Fire(2, count) == 2 && fire.Loaded() == 22 && fire.parts[0].loaded == 6);
    SC_EXPECT(fire.Available(count) == 16);
    SC_EXPECT(fire.Fire(20, count) == 16 && count == 6 && !fire.Ready(count));
    fire.Reconcile(++count);
    SC_EXPECT(fire.Available(count) == 1 && fire.Fire(2, count) == 1 && count == 6);
    fire.Restore(1.0);
    SC_EXPECT(fire.Available(count) == 6);
}

SC_TEST("review: runway denial, mixed hits, capture and legacy parking losses") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data, theatre, kReviewFaction, d, &error));
    const int site = d.theatre.IndexOf("dombas_heliport");
    SC_EXPECT(site >= 0);
    if (site < 0) return;
    const auto i = static_cast<std::size_t>(site);
    const auto lost = [&](double runway, double total, bool capture) {
        auto game = std::make_unique<AirCampaign>();
        SC_EXPECT(game->Init(d, 6, &error));
        auto truth = game->Truth();
        auto rear = game->Supply().Rear();
        const auto stock = rear.Node(i).stock;
        rear.RunwayHit(d, i, runway);
        truth[i].function = 1.0 - total;
        truth[i].overrun = capture;
        rear.Damage(d, truth);
        if (runway == total && !capture && d.tuning.Get("logistics.parking_mode") == 1.0)
            SC_EXPECT(stock == rear.Node(i).stock);
        SC_EXPECT(rear.Node(i).runway_drop == 0.0);
        SC_EXPECT(rear.Balanced());
        return std::count_if(rear.Fleet().begin(), rear.Fleet().end(), [](const Airframe& f) {
            return f.duty == Airframe::Duty::Lost;
        });
    };
    SC_EXPECT(lost(0.75, 0.75, false) == 0);
    SC_EXPECT(lost(0.25, 0.75, false) == lost(0.0, 0.5, false));
    SC_EXPECT(lost(1.0, 1.0, true) == 64);
    d.tuning.values["logistics.parking_mode"] = 0.0;
    SC_EXPECT(lost(0.75, 0.75, false) > 0);
}

SC_TEST("review: observation preserves campaign replay and every emitted row parses") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data, theatre, kReviewFaction, d, &error));
    const auto file = std::filesystem::path("test-campaign-review.samlog");
    auto run = [&](bool capture) {
        auto game = std::make_unique<AirCampaign>();
        SC_EXPECT(game->Init(d, 6, &error));
        if (capture) game->Observe(std::make_shared<review::Recorder>(file));
        while (game->Advance(14.0)) game->SkipPlayerMission();
        return SaveCampaignJson(*game, theatre, kReviewFaction);
    };
    const auto save = run(true);
    SC_EXPECT(save == run(false));
    auto replay = std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(save, data, *replay, &error));
    SC_EXPECT(replay->Data().tuning.Get("logistics.parking_mode") == 1.0);
    SC_EXPECT_NEAR(replay->Now(), 14.0, 1e-6);
    std::ifstream in(file);
    std::string line;
    bool header = false, end = false, signal = false, field = false;
    int equipment = 0;
    bool staff = false, collection = false, defence = false, warning = false, radius = false;
    while (std::getline(in, line)) {
        json::Value row;
        SC_EXPECT(json::Parse(line, row));
        if (line.find("[\"n\",\"s75_capital_nw/") == 0) ++equipment;
        header |= line.find("[\"m\",1,") == 0;
        end |= line.find("[\"end\",50400000]") == 0;
        signal |= line.find("\"elint\"") != std::string::npos;
        field |= line.find("\"dombas_heliport\"") != std::string::npos;
        staff |= line.find("[\"k\",0,\"enemy\",") == 0 && line.find("\"Prior\"") != std::string::npos;
        warning |= line.find("\"Warning net\"") != std::string::npos && line.find("\"Raid report\"") != std::string::npos;
        collection |= line.find("[\"q\",") == 0;
        defence |= line.find("[\"i\",") == 0;
        radius |= line.find("[\"n\",\"osa_21\",") == 0 && line.find(",\"osa\",10000]") != std::string::npos;
    }
    SC_EXPECT(header && end && signal && field && equipment == 11);
    SC_EXPECT(staff && warning && collection && defence && radius);
    in.close();
    std::filesystem::remove(file);
}
SC_TEST("review: coverage is clipped to the visible portion of a flight") {
    const Vec3 p0{-2000.0, 0.0, 0.0}, p1{2000.0, 0.0, 0.0};
    double entry = -1.0, leave = -1.0;
    SC_EXPECT_NEAR(ChordInCircle2d(p0, p1, {}, 1000.0, &entry, &leave), 2000.0, 1e-9);
    SC_EXPECT_NEAR(entry, 0.25, 1e-9);
    SC_EXPECT_NEAR(leave, 0.75, 1e-9);
    RouteGround ground;
    std::vector<std::pair<double, double>> spans;
    const auto distance = ground.Seen("site", {}, 1000.0, p0, p1, 100.0, 100.0, false, nullptr, &spans);
    SC_EXPECT_NEAR(distance, 2000.0, 1e-9);
    SC_EXPECT(spans.size() == 1);
    if (spans.empty()) return;
    SC_EXPECT_NEAR(spans.front().first, entry, 1e-9);
    SC_EXPECT_NEAR(spans.front().second, leave, 1e-9);
    ground.Seen("site", {0.0, 2000.0, 0.0}, 1000.0, p0, p1, 100.0, 100.0, false, nullptr, &spans);
    SC_EXPECT(spans.size() == 1);
}
SC_TEST("review: a TV-only Osa track uses the command board with both radars silent") {
    auto def = std::make_unique<ScenarioDef>();
    auto console = std::make_unique<ConsoleData>();
    std::string error;
    const auto file = std::filesystem::path("test-optical-review.samlog");
    const bool loaded = LoadScenarioFile(data + "/scenarios/osa_emcon_tv.json", data, *def, *console, &error);
    SC_EXPECT(loaded);
    if (!loaded) return;
    auto runner = std::make_unique<ScenarioRunner>(std::move(*def), std::move(*console));
    review::Recorder log(file);
    log.SceneStep(*runner, "Station", 0.0, true);
    int samples = 0;
    while (!runner->Finished() && runner->Time() < 500.0) {
        runner->Step(0.05);
        log.SceneStep(*runner, "Station");
        if (runner->Engagement().Method() == TrackMethod::Tv) ++samples;
    }
    log.Close();
    SC_EXPECT(samples > 0);
    std::ifstream in(file);
    std::string line;
    bool filed=false,steered=false;
    bool acquired = false, ended = false, destroyed = false, credited = false, ranges = false;
    while (std::getline(in, line)) {
        if (line.find("[\"j\",")==0 && line.find("\"Station/a/1\"")!=std::string::npos) {
            if (line.find("\"Filed\"")!=std::string::npos) filed=true;
            else steered=true;
        }
        ranges |= line.find("[\"n\",\"Station/post\",") == 0 &&
                  line.find(",\"osa_ak\",10300,[[50,27000],[5000,40000]]") != std::string::npos;
        if (line.find("[\"l\",") == 0 && acquired) ended = true;
        if (line.find("[\"s\",") == 0 && line.find("\"Station/a/1\"") != std::string::npos &&
            line.find("\"Destroyed\"") != std::string::npos) destroyed = true;
        if (line.find("\"kills\",\"Station/a/1\"") != std::string::npos &&
            line.find("Missile 1") != std::string::npos) credited = true;
        if (line.find("[\"k\",") != 0) continue;
        if (line.find("\"optic\"") != std::string::npos &&
            line.find("range from command board") != std::string::npos) acquired = true;
        SC_EXPECT(line.find("\"search\"") == std::string::npos);
        SC_EXPECT(line.find("\"echo\"") == std::string::npos);
        SC_EXPECT(line.find("\"track\"") == std::string::npos);
    }
    SC_EXPECT(filed && steered);
    SC_EXPECT(acquired && ended && destroyed && credited && ranges);
    in.close();
    std::filesystem::remove(file);
}

SC_TEST("review: a gun sight uses the layer's range and angular errors") {
    PassErrors errors;
    errors.range_share = -0.2;
    errors.across_rad = 0.01;
    errors.up_rad = 0.02;
    const Vec3 p = GunMeasurement({0.0, 0.0, 2.0}, {0.0, 1000.0, 2.0}, errors);
    SC_EXPECT_NEAR(p.x, 10.0, 1e-9);
    SC_EXPECT_NEAR(p.y, 800.0, 1e-9);
    SC_EXPECT_NEAR(p.z, 22.0, 1e-9);
}

SC_TEST("Continuous friendly duty uses the same roster with and without recording and on load") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    d.continuous_duty=true;
    d.tuning.values["ground.mode"]=1.;
    d.tuning.values["ad_strategy.mode"]=1.;
    d.tuning.values["air_front.mode"]=2.;
    auto campaign=std::make_unique<AirCampaign>();
    SC_EXPECT(campaign->Init(d,6,&error));
    const std::filesystem::path file="test-duty.samlog";
    campaign->Observe(std::make_shared<review::Recorder>(file));
    while (campaign->Advance(.5)) campaign->SkipPlayerMission();
    const auto& rear=campaign->Supply().Rear();
    SC_EXPECT(rear.Sorties()>=2 && rear.Balanced());
    const auto saved=SaveCampaignJson(*campaign,theatre,kReviewFaction);
    std::set<int> windows;
    bool deliberate=false;
    for (const auto& p:campaign->Packages()) {
        windows.insert(static_cast<int>(p.tot_h*2.));
        for (const auto& text:p.rationale)
            deliberate|=text.find("staff judgement")!=std::string::npos;
        SC_EXPECT(p.exposure_s>=0. && p.longest_s>=0.);
    }
    SC_EXPECT(deliberate && windows.size()>4);
    SC_EXPECT(campaign->Ground()!=nullptr);
    if (campaign->Ground()) {
        auto battle=std::make_unique<groundwar::GroundWar>(*campaign->Ground());
        bool exercised=false;
        for (const auto& axis:battle->Axes()) {
            for (int index:axis.defenders) {
                const auto n=static_cast<std::size_t>(index);
                const double prior=battle->Formations()[n].unit.cohesion;
                SC_EXPECT(!battle->FriendlySupportHit(-1,index));
                if (!battle->FriendlySupportHit(axis.sector,index)) continue;
                SC_EXPECT(battle->Formations()[n].unit.cohesion<prior);
                for (std::size_t k=0;k<battle->Formations().size();++k)
                    if (k!=n) SC_EXPECT(battle->Formations()[k].unit.cohesion==campaign->Ground()->Formations()[k].unit.cohesion);
                exercised=true;
                break;
            }
            if (exercised) break;
        }
        SC_EXPECT(exercised);
    }
    auto copy=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(saved,data,*copy,&error));
    SC_EXPECT(copy->Data().adaptive_tasking && copy->Data().vector_discipline && copy->Data().tactical_handoff);
    SC_EXPECT(copy->Data().recurrent_air && copy->Data().routine_relief);
    SC_EXPECT(copy->Data().pilot_mode==2);
    SC_EXPECT(copy->Packages().size()==campaign->Packages().size());
    for (std::size_t i=0;i<std::min(copy->Packages().size(),campaign->Packages().size());++i) {
        const auto& planned=campaign->Packages()[i];
        const auto& restored=copy->Packages()[i];
        SC_EXPECT(planned.tot_h==restored.tot_h && planned.tactic==restored.tactic);
        SC_EXPECT(planned.rationale==restored.rationale && planned.Aircraft()==restored.Aircraft());
    }
    SC_EXPECT(copy->Data().continuous_duty && copy->Data().sector_reports && copy->Data().field_perception && copy->Data().visual_errors);
    for (auto* game:{campaign.get(),copy.get()}) {
        while (game->Advance(8.)) game->SkipPlayerMission();
        SC_EXPECT(game->Supply().Rear().Balanced());
    }
    const auto& other=copy->Supply().Rear();
    SC_EXPECT(rear.Sorties()==other.Sorties() && rear.Sorties()>2);
    SC_EXPECT(rear.Account().used==other.Account().used);
    SC_EXPECT(rear.Fleet().size()==other.Fleet().size());
    for (std::size_t i=0;i<rear.Fleet().size();++i) {
        const auto& a=rear.Fleet()[i];
        const auto& b=other.Fleet()[i];
        SC_EXPECT(a.duty==b.duty && a.fuel_kg==b.fuel_kg && a.field==b.field && a.armed==b.armed);
    }
    campaign.reset();
    bool patrol=false,recovery=false,vector=false,pass=false,received=false,ack=false,held=false,intercepted=false;
    // These are individual combat events, separate from the command board.
    std::set<std::string> launched,finished;
    std::map<std::string,std::set<std::string>> shooters;
    bool member_motion=false,tail_motion=false,held_weapon=false,member_fuel=false,tail_fuel=false;
    bool warning_ours=false,warning_enemy=false;
    std::ifstream input(file);
    for (std::string row;std::getline(input,row);) {
        if (row.rfind("[\"a\",",0)==0) {
            if (std::count(row.begin(),row.end(),',')==8) {
                member_fuel|=row.find("/member/")!=std::string::npos;
                tail_fuel|=row.find("tail/")!=std::string::npos;
            }
            member_motion|=row.find("/member/")!=std::string::npos;
            tail_motion|=row.find("tail/")!=std::string::npos;
        }
        if (row.find(",\"rwr\",")!=std::string::npos) {
            warning_ours|=row.find("\"SPO-10\"")!=std::string::npos;
            warning_enemy|=row.find("\"ALR-46/69 class\"")!=std::string::npos;
            SC_EXPECT(row.find("null,null,null")!=std::string::npos);
        }
        if (row.find("\"Hold fire\"")!=std::string::npos) held_weapon=true;
        if (row.find("\"AAM\",null,")!=std::string::npos) {
            const auto id=row.find("\"aam/");
            SC_EXPECT(id!=std::string::npos);
            if (id==std::string::npos) continue;
            const auto key=row.substr(id,row.find('"',id+1)-id);
            if (row.find("[\"launch\",")!=std::string::npos) {
                SC_EXPECT(launched.insert(key).second);
                const auto fired=row.find("Fired by ");
                const auto raid=row.find("raid/");
                if (fired!=std::string::npos && raid!=std::string::npos) {
                    const auto time=row.substr(5,row.find(',',5)-5);
                    const auto package=row.substr(raid,row.find('/',raid+5)-raid);
                    shooters[time+package].insert(row.substr(fired,row.find("\\n",fired)-fired));
                }
            } else {
                SC_EXPECT(launched.count(key)==1 && finished.insert(key).second);
            }
        }
        if (row.find("tail/")==std::string::npos) continue;
        if (row.find("\"radio\"")!=std::string::npos && row.find(" · vector\"")!=std::string::npos) {
            received=true;
            SC_EXPECT((row.find(" m AGL")!=std::string::npos || row.find("height unknown")!=std::string::npos) && row.find("height 0 m")==std::string::npos);
        }
        SC_EXPECT(row.find("Last reported area")==std::string::npos);
        if (row.rfind("[\"j\",",0)==0)
            SC_EXPECT(row.find("RWR · check")==std::string::npos);
        SC_EXPECT(row.find("Search reported area · unconfirmed")==std::string::npos);
        ack|=row.find("Flight lead · readback")!=std::string::npos;
        vector|=row.find("CAP · Vector")!=std::string::npos;
        pass|=row.find("CAS · CAS pass")!=std::string::npos;
        if (row.find("CAS · Recall")!=std::string::npos && row.find("No visual identification")!=std::string::npos) {
            SC_EXPECT(row.find(" · armed")!=std::string::npos);
            held=true;
        }
        intercepted|=row.find("Voice intercept · ")!=std::string::npos;
        patrol|=row.find("\"CAP\"")!=std::string::npos;
        recovery|=row.find("\"Recovery\"")!=std::string::npos;
    }
    SC_EXPECT(warning_ours && warning_enemy);
    SC_EXPECT(member_fuel && tail_fuel);
    SC_EXPECT(member_motion && tail_motion && held_weapon && !finished.empty());
    SC_EXPECT(std::any_of(shooters.begin(),shooters.end(),[](const auto& item){return item.second.size()>1;}));
    SC_EXPECT(patrol && recovery && vector && (pass || held) && received && ack && intercepted);
    input.close();
    std::filesystem::remove(file);
}
SC_TEST("ground vehicles: divisional inventory, local identity, supplies, repair and terminal loss") {
    using namespace groundwar;
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data,theatre,kReviewFaction,d,&error));
    d.tuning.values["ground.mode"]=1.;
    auto war=std::make_unique<AirCampaign>();
    SC_EXPECT(war->Init(d,6,&error));
    SC_EXPECT(war->Ground()!=nullptr);
    if (!war->Ground()) return;
    auto g=std::make_unique<GroundWar>(*war->Ground());
    std::map<std::string,int> counts;
    std::set<std::string> ids;
    std::size_t enemy=0;
    const Hull* tank=nullptr;
    for (const auto& fleet:g->MotorPool()) for (const auto& v:fleet) {
        SC_EXPECT(ids.insert(v.id).second);
        enemy+=v.enemy?1:0;
        if (g->Formations()[v.formation].unit.id!="mrd_9") continue;
        ++counts[v.type];
        if (v.type=="t55" && v.Operational()) tank=&v;
    }
    SC_EXPECT(enemy>0 && tank!=nullptr);
    double widest=0.;
    for (const auto& fleet:g->MotorPool()) {
        if (fleet.empty()) continue;
        const auto& f=g->Formations()[fleet.front().formation];
        if (f.first_sector<0 || f.unit.side!=Side::Ours) continue;
        for (const auto& v:fleet) {
            SC_EXPECT(std::abs(v.facing.HorizontalLength()-1.)<1e-6);
            widest=std::max(widest,(v.pos-fleet.front().pos).HorizontalLength());
        }
    }
    std::printf("    Maximum deployed separation %.1f km\n",widest/1000.);
    SC_EXPECT(widest>3000.);
    SC_EXPECT(counts["t55"]==156 && counts["bmp1"]==93 && counts["btr60"]==93);
    SC_EXPECT(counts["ural_truck"]==116);
    if (!tank) return;
    const auto nearby=U2Near(*g,war->FrontLine(),tank->pos,300.,OurTypes(g->Data()));
    SC_EXPECT(std::count_if(nearby.begin(),nearby.end(),[&](const U2Unit& u){
        return u.id==tank->id && u.vehicles==1 && (u.place-tank->pos).Length()<.001;
    })==1);
    const auto fi=tank->formation;
    const auto before=g->Formations()[fi].unit.strength;
    SC_EXPECT(g->StrikeHull(tank->id,0.,"aircraft","test",.1));
    SC_EXPECT(tank->state==HullState::Damaged && g->FleetReadiness(fi)<1.);
    SC_EXPECT(g->StrikeHull(tank->id,1.,"aircraft","test",.5));
    SC_EXPECT(!tank->Operational() && g->Formations()[fi].unit.strength<before);
    g->ServiceVehicles(6.,[](const Hull&,int){return false;});
    g->ServiceVehicles(20.,[](const Hull&,int){return false;});
    SC_EXPECT(tank->state==HullState::Workshop);
    g->ServiceVehicles(21.,[](const Hull&,int good){return good==Parts;});
    SC_EXPECT(tank->Operational() && std::abs(g->Formations()[fi].unit.strength-before)<1e-6);
    SC_EXPECT(war->VehicleHit(tank->id,"test",tank->pos));
    SC_EXPECT(!war->VehicleHit(tank->id,"test",tank->pos));
    const auto saved=SaveCampaignJson(*war,theatre,kReviewFaction);
    auto restored=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(saved,data,*restored,&error));
    if (restored->Ground() && !restored->Ground()->MotorPool().empty()) {
        const auto& vehicles=restored->Ground()->MotorPool()[fi];
        SC_EXPECT(std::any_of(vehicles.begin(),vehicles.end(),[&](const Hull& v){
            return v.id==tank->id && v.state==HullState::Lost && v.attacker=="test";
        }));
    } else SC_EXPECT(false);
}

SC_TEST("review: recognition errors persist until a clearer look or a fresh encounter") {
    using command::RecognitionRisk;
    using command::VisualLevel;
    using command::UncertainReleaseChance;
    const double choice=UncertainReleaseChance(VisualLevel::Detected,3600.,1.,false);
    SC_EXPECT(choice>0. && choice<1.);
    SC_EXPECT(UncertainReleaseChance(VisualLevel::Detected,3600.,1.,true)<choice);
    SC_EXPECT(UncertainReleaseChance(VisualLevel::Detected,5500.,1.,false)<choice);
    SC_EXPECT(UncertainReleaseChance(VisualLevel::None,7000.,1.,false)==0.);
    SC_EXPECT(UncertainReleaseChance(VisualLevel::Identified,700.,1.,false)==0.);
    const double close=RecognitionRisk(700.,false,1.,false);
    const double front=RecognitionRisk(700.,false,1.,true);
    const double edge=RecognitionRisk(3000.,false,1.,true);
    SC_EXPECT(0.<close && close<front && front<edge && edge<1.);
    SC_EXPECT(RecognitionRisk(700.,false,.5,true)>front);
    command::VisualAssessment contact;
    SC_EXPECT(contact.Update(1,edge,.12));
    SC_EXPECT(contact.Update(2,edge,.99));
    SC_EXPECT(!contact.Update(3,front,.01));
    SC_EXPECT(contact.Update(5,front,.01));
    SC_EXPECT(!contact.Update(8,edge,.99));
}

SC_TEST("review: visual detection precedes classification and voice drops beyond the horizon") {
    using command::VisualLook;
    using command::VisualLevel;
    SC_EXPECT(VisualLook(8200.,true,1.)==VisualLevel::Detected);
    SC_EXPECT(VisualLook(8200.,false,1.)==VisualLevel::None);
    SC_EXPECT(VisualLook(2000.,false,1.)==VisualLevel::Identified);
    SC_EXPECT(VisualLook(2000.,false,.23)==VisualLevel::None);
    SC_EXPECT(VisualLook(700.,false,.17)==VisualLevel::Detected);
    SC_EXPECT(command::VoiceReadable({0.,0.,25.},{30000.,0.,100.},.5));
    SC_EXPECT(!command::VoiceReadable({0.,0.,25.},{100000.,0.,100.},.01));
    SC_EXPECT(command::VoiceReadable({0.,0.,25.},{100000.,0.,3000.},.5));
}

SC_TEST("review: independent warning sets, coverage, sweep phase and height limits") {
    const auto tall=WarningRadar::Type("p14"), mobile=WarningRadar::Type("p18"), alt=WarningRadar::Type("prv11");
    SC_EXPECT(!tall.height && !mobile.height && alt.height);
    SC_EXPECT_NEAR(tall.Reach(12000.,1.),370000.,.001);
    SC_EXPECT_NEAR(mobile.Reach(500.,3.),60000.,.001);
    SC_EXPECT(mobile.Probability(45000.,5000.,3.,0.)>.9);
    SC_EXPECT(mobile.Probability(45000.,5000.,3.,1.)==0.);
    SC_EXPECT(alt.Probability(45000.,50.,3.,0.)==0.);
    SC_EXPECT(mobile.Reach(1000.,1.)<mobile.Reach(1000.,5.));
    int a=0,b=0;
    for (int t=0;t<60;t+=2) {
        if (tall.Crossed(t,2.,.3,.25)) ++a;
        if (mobile.Crossed(t,2.,.3,.25)) ++b;
    }
    SC_EXPECT(a==3 && b==6);
    command::SectorReport r;
    r.raid=19;r.subject="raid/19/1/member/1";r.pos={45000.,0.,0.};r.source="rc_hradec/p14/1";
    auto first=command::SectorBoard::Measure({},6,8,r);
    r.source="rc_hradec/p18/1";
    auto other=command::SectorBoard::Measure({},6,8,r);
    SC_EXPECT(first.pos.x!=other.pos.x && first.pos.z==0.);
    r.source="rc_hradec/p14/1";
    SC_EXPECT(command::SectorBoard::Measure({},6,8,r).pos.x==first.pos.x);
}
SC_TEST("review: sector reporting separates radar, command and pilot times and rejects stale reports") {
    command::SectorBoard net;
    command::SectorReport plot{};
    plot.controller="primary"; plot.raid=7; plot.observed=1.; plot.due=1.+10./3600.;
    int count=0;
    bool up=true;
    auto step=[&](int seconds) {
        net.Step(1.+seconds/3600.,[&](std::size_t){return up;},
                 [&](const command::SectorReport&){++count;});
    };
    net.Send(plot);
    step(0);
    SC_EXPECT(net.Entries().empty() && net.Guidance().empty());
    step(30);
    SC_EXPECT(count==1 && net.Entries().size()==1 && net.Guidance().empty());
    step(60);
    SC_EXPECT(net.Guidance().at(7).observed==1.);
    plot.observed=.99; plot.due=1.+180./3600.; plot.manual=true;
    net.Send(plot);
    step(120);
    SC_EXPECT(net.Entries().empty() && net.Guidance().empty());
    step(180);
    SC_EXPECT(count==1 && net.Entries().empty());
    plot.observed=1.05; plot.due=1.1;
    net.Send(plot);
    up=false;step(361);
    up=true;step(391);
    SC_EXPECT(count==1 && net.Entries().empty() && net.Guidance().empty());
}
}  // namespace
