#include "simcore/command/air_picture.hpp"
#include "test_framework.hpp"

namespace {
using namespace simcore::command;
AirLinesDef FixtureLines() {
    AirLinesDef d;
    d.primary="javor_cp";d.reserve="nad_central_cp";d.workshops=true;
    d.exchanges={{"a","pa",{}},{"b","pb",{10000.,0.,0.}}};
    d.trunks={{"a","b","bridge",false,{5000.,0.,0.}}};
    return d;
}
double Intact(const std::string&) {return 1.;}

SC_TEST("signal service: standby depletes between steps and partial recharge survives a second cut") {
    AirLines l;l.Init(FixtureLines());
    const auto off=[](const std::string& key){return key=="pa"?0.:1.;};
    l.Sample(0.,off);l.Sample(8.,Intact);
    SC_EXPECT(l.Up("a",5.99) && !l.Up("a",5.99,true));
    SC_EXPECT(!l.Up("a",6.) && l.Up("a",8.,true));
    l.Sample(10.,off);l.Sample(12.,off);
    SC_EXPECT(l.Up("a",10.99) && !l.Up("a",11.) && l.Up("b",12.,true));
}

SC_TEST("signal service: crews travel to mapped breaks, queue the third and exclude relays") {
    auto def=FixtureLines();
    def.trunks.push_back({"a","b","north",false,{5000.,0.,0.}});
    def.trunks.push_back({"a","b","south",false,{5000.,0.,0.}});
    def.trunks.push_back({"a","b","radio",true});
    AirLines l;l.Init(def);l.Sample(0.,Intact);
    l.Impact({2500.,76.,0.},0.);
    SC_EXPECT(!l.Cables()[0].broken);
    l.Impact({2500.,50.,0.},0.);l.Sample(0.,Intact);
    SC_EXPECT(l.Cables()[2].broken && l.Cables()[2].crew<0 && !l.Cables()[3].broken);
    SC_EXPECT(l.Parties()[0].Position(.03125).x==1000.);
    SC_EXPECT(l.Route({},{10000.,0.,0.},0.,true).by==Bearer::Relay);
    l.Sample(4.,Intact);
    SC_EXPECT(!l.Up("bridge",1.57) && l.Up("bridge",1.58));
    SC_EXPECT(!l.Up("south",3.) && l.Up("south",3.1));
    SC_EXPECT(l.Parties()[0].job<0 && l.Parties()[1].job<0);
}

SC_TEST("signal service: splicing cannot substitute for a missing carrier") {
    AirLines l;l.Init(FixtureLines());l.Sample(0.,Intact);
    l.Sample(1.,[](const std::string& id){return id=="bridge"?0.:1.;});
    l.Sample(4.,Intact);
    SC_EXPECT(!l.Cables()[0].broken && !l.Up("bridge",3.) && l.Up("bridge",4.));
}

SC_TEST("signal service: separate entry, check and national receipts preserve the local copy") {
    AirLines l;l.Init(FixtureLines());l.Sample(0.,Intact);
    AirPicture b;
    AirPlot p;p.fix.controller="sector1_cp";p.fix.subject="raid/7/2";p.fix.raid=7;p.fix.source="r";
    int n=0;
    const auto step=[&](double seconds){
        b.Step(seconds/3600.,"javor_cp",10.,[](std::size_t){return true;},
            [&](const AirPlot&,bool top,bool lost){if (top && !lost) ++n;},&l,{10000.,0.,0.});
    };
    b.Send(p);step(0.);step(2.);
    SC_EXPECT(b.Sectors().size()==1 && b.Traffic().corps.count("sector1_cp")==1);
    if (b.Traffic().corps.empty()) return;
    const auto& post=b.Traffic().corps.begin()->second;
    SC_EXPECT(post.entry.ledger.size()==1 && post.control.ledger.empty());
    step(4.);step(13.);
    SC_EXPECT(post.control.ledger.size()==1 && post.board.size()==1 && n==0);
    step(14.);
    SC_EXPECT(n==1);
}
}

namespace {
SC_TEST("signal service: a momentary outage interrupts checking and a relief call uses voice") {
    AirLines l;l.Init(FixtureLines());l.Sample(0.,Intact);
    AirPicture b;
    AirPlot p;p.fix.controller="sector1_cp";p.fix.subject="raid/5/1";p.fix.raid=5;p.fix.source="r";
    const auto step=[&](double seconds) {
        b.Step(seconds/3600.,"javor_cp",10.,[](std::size_t){return true;},
            [](const AirPlot&,bool,bool){},&l,{10000.,0.,0.});
    };
    b.Send(p);step(0.);step(2.);
    l.Sample(2.5/3600.,[](const std::string& key){return key=="sector1_cp"?0.:1.;});
    l.Sample(3./3600.,Intact);step(4.);
    SC_EXPECT(b.Traffic().lost==1 && b.National().empty());
    p.fix.controller="sector1_cp_alt";p.fix.observed=p.fix.due=p.submitted_h=5./3600.;
    b.Send(p);step(5.);step(53.);
    SC_EXPECT(b.National().empty() && b.Traffic().manual==0);
    step(65.);
    SC_EXPECT(b.National().size()==1 && b.Traffic().manual==1);
    if (b.Traffic().corps.empty()) {SC_EXPECT(false);return;}
    const auto& post=b.Traffic().corps.begin()->second;
    SC_EXPECT(post.bypass==1 && post.entry.served==1 && post.control.served==0);
}

SC_TEST("signal service: each saturated journal rejects excess work without delaying the other desk") {
    Workstation first,second;
    double due=0.;
    for (int i=0;i<49;++i) {
        due=0.;
        SC_EXPECT(first.Reserve(due,2.,96.));
    }
    due=0.;
    SC_EXPECT(!first.Reserve(due,2.,96.) && first.refused==1);
    SC_EXPECT(second.Reserve(due,2.,96.) && second.refused==0);
    SC_EXPECT_NEAR(due*3600.,2.,1.e-6);
    for (unsigned i=0;i<40;++i) {
        AirPlot p;p.number=i;
        second.Record(p,i/3600.);
    }
    SC_EXPECT(second.served==40 && second.ledger.size()==32 && second.ledger.front().number==8);
}
}
