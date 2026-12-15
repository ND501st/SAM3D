#include "simcore/scenery/bridge_span.hpp"
#include "simcore/nav/routes.hpp"
#include "test_framework.hpp"
using namespace simcore;

SC_TEST("bridge: a wheeled route is cut and restored, and neither model has a phantom centre span") {
    MapLineDef road,river;
    road.id="lane";
    road.line_class="main";
    road.points={{-6000,0},{0,0},{5500,2500}};
    river.id="stream";
    river.width_m=50;
    river.points={{0,-5000},{0,5000}};
    const auto graph=nav::RoadGraph::Build({&road},{river});
    nav::Mobility car;
    car.road_mps.fill(13);
    car.cross_country_mps=2;
    nav::RouteRequest q;
    q.from=road.points.front();
    q.to=road.points.back();
    q.mobility=&car;
    q.swim=false;
    nav::Overlay changes;
    const auto route=graph.Find(q,changes);
    SC_EXPECT(route.found && route.crossings.size()==1);
    changes.Cut("closed","lane@stream",1,3);
    q.h=2;
    SC_EXPECT(!graph.Find(q,changes).found);
    q.h=3;
    SC_EXPECT(graph.Find(q,changes).found);
    MapCrossing c;
    c.at={0,0};
    c.deck_m=8;
    c.width_m=9;
    c.half_length_m=65;
    c.approach[0]={road.points.front()};
    c.approach[1]={road.points.back()};
    const auto left=scenery::BridgeCentre(c,-1.), right=scenery::BridgeCentre(c,1.);
    SC_EXPECT(std::hypot(left.east_m+right.east_m,left.north_m+right.north_m)<.001);
    for (double d : {-185.,0.,185.}) {
        const auto p=c.Centre(d),aligned=scenery::BridgeCentre(c,d);
        SC_EXPECT(std::hypot(aligned.east_m-p.east_m,aligned.north_m-p.north_m)<1e-8);
    }
    for (bool rail : {false,true}) for (bool down : {false,true}) {
        c.rail=rail;
        const auto b=scenery::MakeBridge(c,[](double,double){return 2.;},down);
        for (const auto* mesh : {&b.collision,&b.detail}) {
            SC_EXPECT(!mesh->Empty());
            bool middle=false;
            for (std::size_t i=0;i<mesh->indices.size();i+=3) {
                double lo=1e9,hi=-1e9;
                for (int k=0;k<3;++k) {
                    const auto& p=mesh->positions[mesh->indices[i+k]];
                    lo=std::min(lo,p.x);
                    hi=std::max(hi,p.x);
                }
                if (lo<=0 && hi>=0) middle=true;
            }
            SC_EXPECT(middle!=down);
        }
    }
}

SC_TEST("bridge: all live road and rail spans and town lots on the Kesmark map") {
    std::string error;
    auto map=LoadMap(SIMCORE_DATA_DIR,"maps/kesmark_range.json",&error);
    SC_EXPECT(map!=nullptr);
    if (!map) return;
    const auto& layout=map->Layout();
    int roads=0,rail=0,shops=0,civic=0,lanes=0;
    std::unordered_set<std::string> ids;
    for (const auto& c:layout.crossings) {
        SC_EXPECT(ids.insert(c.key).second);
        if (c.rail) ++rail; else ++roads;
        const auto ground=[&](double x,double y){return map->GroundHeight(x,y);};
        const auto b=scenery::MakeBridge(c,ground,false);
        SC_EXPECT(!b.collision.Empty());
        for (const auto& p:b.collision.positions) SC_EXPECT(std::isfinite(p.x+p.y+p.z));
    }
    for (const auto& b:layout.boxes) if (b.town_use) {
        SC_EXPECT(!map->WaterAt(b.east_m,b.north_m));
        if (b.town_use==1) ++shops; else ++civic;
    }
    for (const auto& line:layout.strips) if (line.id.rfind("street_",0)==0) {
        ++lanes;
        for (const auto& p:line.points) SC_EXPECT(!map->WaterAt(p.x,p.y));
    }
    std::printf("%d road and %d rail spans, %d streets, %d shops and %d civic sites\n",roads,rail,lanes,shops,civic);
    SC_EXPECT(roads>20 && rail>=4 && lanes>2000 && shops>500 && civic>30);
}
