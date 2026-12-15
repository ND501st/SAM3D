// Short, draped service connections. Try real forecourt edges and gate
// positions in order of distance to a live road. Never cross the railway,
// a river or a building in order to make a connection.
#pragma once
#include "simcore/scenery/pannonia_placement.hpp"

namespace simcore {
namespace scenery {

inline std::vector<MapStrip> ServiceDrives(const MapData& map,const PlacementSet* plan) {
    mapgeo::SegmentIndex obstacles(80);
    for (const auto& b:map.Layout().boxes) {
        if (b.part==MapPart::Pad || b.part==MapPart::Marsh || b.part==MapPart::Canopy) continue;
        const double e=.5*b.length_m*std::sin(b.heading_rad), n=.5*b.length_m*std::cos(b.heading_rad);
        obstacles.Add({{b.east_m-e,b.north_m-n},{b.east_m+e,b.north_m+n}},.5*b.width_m);
    }
    if (plan) for (const auto& group:plan->models) for (const auto& p:group.second)
        if (p.role!="skin") obstacles.Add({{p.e,p.n},{p.e+.1,p.n}},1.);
    for (const auto& s:map.Layout().strips) if (s.surface==MapSurface::Rail) {
        std::vector<MapPoint> path;
        for (const auto& p:s.points) path.push_back({p.x,p.y});
        obstacles.Add(path,.5*s.width_m+3.);
    }
    if (map.Def().far_ground) for (const auto& rail:map.Def().far_ground->railways)
        obstacles.Add(rail.points,.5*rail.width_m+3.);
    std::vector<MapStrip> result;
    for (const auto& site:map.Def().sites) {
        const bool station=site.kind=="station";
        if (!station && site.kind!="factory") continue;
        const auto local=[&](double f,double r) {
            const double x=std::sin(site.heading_rad), y=std::cos(site.heading_rad);
            return MapPoint{site.centre.east_m+x*f+y*r,site.centre.north_m+y*f-x*r};
        };
        const std::vector<MapPoint> gates=station ?
            std::vector<MapPoint>{local(0,-55),local(-38,-48),local(38,-48)} :
            std::vector<MapPoint>{local(-161,-118),local(-161,0),local(128,0),local(128,119),local(-161,119)};
        struct Link { MapPoint a,b; double len; };
        std::vector<Link> choices;
        const auto consider=[&](const MapPoint& a,const MapPoint& b,bool regional,double z1,double z2) {
            const double x=b.east_m-a.east_m, y=b.north_m-a.north_m;
            for (const auto& gate:gates) {
                const double t=Clamp(((gate.east_m-a.east_m)*x+(gate.north_m-a.north_m)*y)/std::max(.01,x*x+y*y),0.,1.);
                const MapPoint end{a.east_m+t*x,a.north_m+t*y};
                const double len=std::hypot(end.east_m-gate.east_m,end.north_m-gate.north_m);
                if (len>1500) continue;
                if (regional ? map.LaysCountryLinesAt(end.east_m,end.north_m) :
                        std::abs(z1+t*(z2-z1)-map.GroundHeight(end.east_m,end.north_m))>.5) continue;
                choices.push_back({gate,end,len});
            }
        };
        for (const auto& road:map.Layout().strips) {
            if ((road.surface!=MapSurface::MainRoad && road.surface!=MapSurface::Road) || road.id.rfind("yard_",0)==0) continue;
            for (std::size_t i=1;i<road.points.size();++i) {
                const auto& a=road.points[i-1];
                const auto& b=road.points[i];
                if (std::abs(a.x-site.centre.east_m)>1800 || std::abs(a.y-site.centre.north_m)>1800) continue;
                consider({a.x,a.y},{b.x,b.y},false,a.z,b.z);
            }
        }
        // A works outside the detailed towns can face a regional road
        // drawn by the country pass. Use only stretches it actually draws.
        if (choices.empty() && map.Def().far_ground) for (const auto& road:map.Def().far_ground->roads) {
            if (road.line_class=="track") continue;
            for (std::size_t i=1;i<road.points.size();++i) consider(road.points[i-1],road.points[i],true,0,0);
        }
        std::stable_sort(choices.begin(),choices.end(),[](const Link& a,const Link& b){return a.len<b.len;});
        for (const auto& path:choices) {
            if (path.len<=4.) break;
            const int count=static_cast<int>(std::ceil(path.len/3.));
            MapStrip line;
            line.id="drive_"+site.id;
            line.width_m=5.;
            for (int i=0;i<=count;++i) {
                const double t=double(i)/count;
                const double e=path.a.east_m+t*(path.b.east_m-path.a.east_m);
                const double n=path.a.north_m+t*(path.b.north_m-path.a.north_m);
                const double z=map.GroundHeight(e,n)+.20;
                if (map.WaterAt(e,n) || obstacles.Near(e,n,3.2) ||
                    (i && std::abs(z-line.points.back().z)>.09*path.len/count)) break;
                line.points.push_back({e,n,z});
            }
            if (static_cast<int>(line.points.size())!=count+1) continue;
            result.push_back(std::move(line));
            break;
        }
    }
    return result;
}

} // namespace scenery
} // namespace simcore
