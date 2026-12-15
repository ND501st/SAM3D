// Run from the repository root against live maps and their current placement caches.
#include "simcore/scenery/civil_power.hpp"
#include "simcore/scenery/electric_works.hpp"
#include <iostream>
#include <set>
#include <stdexcept>
using namespace simcore;
namespace {
void Require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void Audit(const civic::Grid& g) {
    const auto& b=g.totals;
    Require(std::abs(b.produced-b.lost-b.delivered)<1.e-5,"unbalanced");
    for (const auto& n:g.nodes) {
        if (n.live && !civic::Source(n.kind)) Require(g.Powered(n.active),"powered downstream of open circuit");
        Require(!n.live || n.Available(),"failed node online");
        Require(civic::Customer(n.kind) || n.flow<=n.capacity+.00001,"over budget");
    }
}
void CheckMap(const std::string& district,const CountryDef& country) {
    std::string error;
    const std::string layout=district=="kesmark_range-wet" ? "kesmark_range" : district;
    const auto map=LoadMap("data","maps/"+layout+".json",&error);
    if (!map) throw std::runtime_error(layout+": "+error);
    scenery::PlacementSet plan;
    Require(scenery::LoadPlacements("build/placement/"+district+"/assignments.txt",*map,plan) && plan.skipped==0,"stale layout");
    std::set<const scenery::RoadSkin*> roads;
    for (const auto& strip:map->Layout().strips) {
        if (const auto* road=plan.Road(strip)) roads.insert(road);
    }
    Require(roads.size()==plan.roads.size(),"unmatched road endpoints, rebuild the placement plan");
    auto g=civic::Build(*map,&country,&plan);
    for (const auto& t:country.settlements) Require(g.Find("town/"+t.id)!=civic::none,"missing town");
    std::size_t buildings=0,lamps=0,skins=0,poles=0;
    for (int i=41;i<=50;++i) Require(civic::Lamp("P0"+std::to_string(i)),"unregistered light");
    for (const auto& b:map->Layout().boxes) if (civic::Envelope(b.part)) {
        const auto id=g.Connection(scenery::Location(MapPartName(b.part),b.east_m,b.north_m));
        Require(g.Powered(id),"unserved envelope");
        ++buildings;
    }
    for (const auto& row:plan.models) for (const auto& p:row.second) {
        if (p.key.front()=='B' || civic::Lamp(p.key) || p.key=="P054") {
            const auto id=g.Connection(civic::Address(p));
            Require(g.Powered(id),"unconnected model");
            if (p.key=="P054") ++poles;
            else if (civic::Lamp(p.key)) ++lamps;
            else if (p.role=="skin") ++skins;
            else ++buildings;
        }
    }
    Require(buildings==g.totals.buildings && g.totals.lit==0 && g.totals.lamps==lamps,"meter count");
    g.Advance(2.,true);
    Audit(g);
    const auto normal=g.totals;
    Require(normal.served==buildings && normal.lit==lamps && lamps>0,"initial darkness");
    std::cout<<district<<" towns "<<country.settlements.size()<<" sources "<<g.sources.size()<<" stations "<<g.stations.size()
        <<" lines "<<g.lines.size()<<" transformers "<<g.transformers.size()<<" poles "<<poles<<" buildings "<<buildings
        <<" skin instances "<<skins<<" lamps "<<lamps<<" generation kW "<<normal.produced<<" losses "<<normal.lost<<'\n';
    Require(!g.essential.empty(),"no works service");
    for (const auto id:g.feeders) if (g.nodes[id].key.rfind("works/",0)==0)
        Require(g.essential.count(id) && !g.essential.at(id).empty(),"empty works branch");
    if (district=="kesmark_range") {
        auto base=civic::Build(*map,&country,nullptr);
        base.Advance(2.,true);
        Audit(base);
        Require(base.totals.served==base.totals.buildings && base.totals.served>0 &&
                !base.totals.lamps && base.essential.size()==g.essential.size(),"legacy service");
        for (const auto& pair:g.essential)
            Require(base.Operating(base.Find(g.nodes[pair.first].key)),"legacy works");
        std::cout<<"base buildings "<<base.totals.served<<" works "<<base.essential.size()<<'\n';
    }
    auto copy=g;
    for (const auto& site:g.essential) {
        Require(g.Operating(site.first),"works unavailable");
        const auto breaker=g.nodes[site.second.front()].input;
        g.Fault(breaker,90.);
        g.Advance(2.,false);
        Require(!g.Operating(site.first) && !g.Powered(site.second.front()),"daytime works outage");
        g.Repair(breaker);g.Advance(2.,true);
        Require(g.Operating(site.first),"works not restored");
    }
    const auto yard=g.essential.begin()->first;
    copy.Fault(yard,6.);copy.Advance(3.,true);
    g.Resume(copy);g.Advance(4.,true);
    Require(!g.Operating(yard),"redraw repaired outage");
    g.Advance(8.,true);
    Require(g.Operating(yard),"restoration after redraw");
    g.Advance(2.,true);
    for (const auto& town:country.settlements) {
        const auto id=g.Find("town/"+town.id);
        g.Fault(id);
        g.Advance(2.,true);
        const auto missing=normal.served-g.totals.served, dark=normal.lit-g.totals.lit;
        std::cout<<"branch "<<district<<" "<<town.id<<" "<<missing<<" "<<dark<<" "
            <<normal.delivered-g.totals.delivered<<'\n';
        Require(missing>0,"country settlement has no active building meters");
        g.Repair(id);g.Advance(2.,true);
        Require(g.totals.produced==normal.produced && g.totals.served==buildings && g.totals.lit==lamps,"settlement recovery");
    }
    const auto village=g.Find("town/vrbice");
    g.Fault(village);g.Advance(2.,true);
    Require(g.totals.served<buildings && !g.Powered(village),"village still powered");
    g.Repair(village);g.Advance(2.,true);
    const auto town=g.Find("town/capital");
    const auto other=g.Find("town/kesmark");
    Require(g.Powered(town) && g.Powered(other),"two towns");
    Require(g.Fault(town,12.),"fault");
    g.Advance(3.,true);
    Audit(g);
    Require(!g.Powered(town) && g.Powered(other) && g.totals.served<buildings && g.totals.lit<lamps,"local isolation");
    g.External(town,true);
    g.Advance(14.,true);
    Require(!g.Powered(town),"local repair incorrectly cleared external loss");
    g.External(town,false);
    g.Advance(15.,true);
    Require(g.totals.served==buildings && g.totals.lit==lamps,"restoration");
    auto meter=g.loads.front();
    const auto tx=g.nodes[meter].input;
    const auto feed=g.nodes[tx].input;
    const auto bus=g.nodes[feed].input;
    g.Fault(tx); g.Fault(bus); g.Advance(16.,true);
    g.Repair(tx); g.Advance(20.,true);
    Require(!g.Powered(meter),"upstream lock");
    g.Repair(bus); g.Advance(21.,true);
    Require(g.Powered(meter),"nested repair");
    g.Fault(meter,20.); g.Fault(meter,1.); g.Advance(39.,true);
    Require(!g.Powered(meter) && g.Powered(tx),"timer shortened");
    g.Advance(41.,true);
    Require(g.Powered(meter),"timed restoration");
    for (auto station:g.stations) if (g.nodes[station].reserve!=civic::none) {
        const auto wire=g.nodes[station].input;
        g.Fault(wire);g.Advance(42.,true);
        Require(g.nodes[station].active==g.nodes[station].reserve && !g.Powered(wire),"standby switching");
        Audit(g);
        g.Repair(wire);g.Advance(42.,true);
    }
    for (auto i:g.sources) g.Fault(i);
    g.Advance(44.,true);
    Require(!g.totals.lit && !g.totals.served && g.totals.produced==0.,"unpowered service");
    for (auto i:g.sources) g.Repair(i);
    g.Advance(45.,true);
    Audit(g);
    Require(g.totals.produced==normal.produced && g.totals.served==buildings && g.totals.lit==lamps,"repair drift");
    Require(!g.Advance(46.,true) && !g.Fault(civic::none),"idle work");
    g.Fault(town); g.Advance(47.,true);g.Advance(0.,true);
    Require(g.Powered(town),"session reset");
}
}
int main(int argc,char** argv) {
    try {
        for (auto k:{civic::Fixture::Brick,civic::Fixture::Kiosk,civic::Fixture::Pylon,civic::Fixture::Span,
                     civic::Fixture::Yard,civic::Fixture::Hall,civic::Fixture::Feeder}) {
            const auto a=civic::MakeFixture(k,true),b=civic::MakeFixture(k,false);
            Require(a.mesh.indices.size()>b.mesh.indices.size() && !b.mesh.indices.empty(),"missing LOD");
            Require(k==civic::Fixture::Span || !a.collision.empty(),"missing collision");
            if (k==civic::Fixture::Pylon) Require(a.collision.size()>4,"uncovered legs");
        }
        std::string error;
        const auto country=LoadCountryMap("data","maps/pannonia.json",&error);
        Require(country!=nullptr && argc>1,"expected district ids");
        for (int i=1;i<argc;++i) CheckMap(argv[i],country->Def());
    } catch (const std::exception& ex) { std::cerr<<ex.what()<<'\n';return 1; }
}
