// Small trees on the public verge and behind the street frontage. Use
// the final plan to keep footways, forecourts and field gates clear.
#pragma once
#include "simcore/scenery/map_dressing.hpp"
#include "simcore/scenery/service_drives.hpp"

namespace simcore {
namespace scenery {

// The legacy field trees are generated before the parcel programme is available.
inline void ReserveDevelopedGround(mapgeo::SegmentIndex& hard, const PlacementSet* plan,
                                   const std::vector<MapStrip>& drives, bool parcelsOnly) {
    for (const auto& link:drives) {
        const auto& a=link.points.front();
        const auto& b=link.points.back();
        hard.Add({{a.x,a.y},{b.x,b.y}},.5*link.width_m+1.);
    }
    if (plan) {
        for (const auto& q:plan->quays) {
            hard.Add({q.Point(-56,16),q.Point(56,16)},23.);
            const auto a=q.Point(0,38), b=q.Point(0,84);
            hard.Add({a,b},6.);
        }
        for (const auto& p : plan->patches) {
            if (parcelsOnly && p.role!="ground" && p.role!="port_drive") continue;
            const double x=.5*p.length*std::cos(p.angle), y=.5*p.length*std::sin(p.angle);
            hard.Add({{p.e-x,p.n-y},{p.e+x,p.n+y}},.5*p.width);
        }
    }
}

inline std::vector<TreeInstance> TownTrees(const MapData& map, const PlacementSet* plan,
                                            const std::vector<MapStrip>& drives = {}) {
    mapgeo::SegmentIndex hard(48), planted(28);
    const auto reserve = [&](double e,double n,double dx,double dy,double length,double width) {
        const double l = .5 * length;
        hard.Add({{e-dx*l,n-dy*l},{e+dx*l,n+dy*l}},.5*width);
    };
    for (const auto& b : map.Layout().boxes) {
        if (b.part==MapPart::Canopy || b.part==MapPart::Marsh) continue;
        reserve(b.east_m,b.north_m,std::sin(b.heading_rad),std::cos(b.heading_rad),b.length_m,b.width_m);
    }
    for (const auto& road : map.Layout().strips) {
        std::vector<MapPoint> path;
        for (const auto& p : road.points) path.push_back({p.x,p.y});
        hard.Add(path,road.width_m*.5 + (road.surface==MapSurface::Rail ? 4.0 : 1.25));
    }
    ReserveDevelopedGround(hard,plan,drives,false);
    if (plan) {
        for (const auto& group : plan->models) for (const auto& p : group.second)
            reserve(p.e,p.n,1,0,.1,3.5);
    }
    std::vector<TreeInstance> out;
    // Tree guards belong to a surveyed market edge. Other foliage stays
    // outside this paving, so seed the corresponding saplings explicitly.
    if (plan) {
        const auto guards=plan->models.find("P199");
        if (guards!=plan->models.end()) for (const auto& p:guards->second) {
            if (p.role!="sapling") continue;
            TreeInstance t;
            t.east_m=p.e;
            t.north_m=p.n;
            t.base_m=p.h-.17;
            t.height_m=5.75f;
            t.crown_m=3.25f;
            t.yaw_rad=static_cast<float>(p.angle);
            t.kind=static_cast<std::uint8_t>(TreeKind::Maple);
            out.push_back(t);
            planted.Add({{p.e,p.n},{p.e+.01,p.n}},.01);
        }
    }
    for (const auto& street : map.Layout().strips) {
        if (street.id.rfind("street_",0)!=0 || street.points.size()<2) continue;
        const auto& a=street.points.front();
        const auto& b=street.points.back();
        const double distance=std::hypot(b.x-a.x,b.y-a.y);
        if (distance<16) continue;
        const double dx=(b.x-a.x)/distance, dy=(b.y-a.y)/distance;
        auto key=map.Def().seed;
        for (const char c : street.id) key=noise::Mix64(key ^ static_cast<unsigned char>(c));
        const TreeKind avenue=(key&1) ? TreeKind::Maple : TreeKind::Hornbeam;
        const double spacing=13.0+(key>>5)%7;
        for (double side : {-1.,1.}) for (double s=8; s<distance-7; s+=spacing) {
            key=noise::Mix64(key);
            if (key%5==0) continue;
            // A regular avenue where there is room, a smaller fruit tree
            // surrogate on the garden side when the street is built up.
            for (int row=0; row<2; ++row) {
                const double offset=side*(.5*street.width_m+(row ? 20.+((key>>7)%15) : 4.35));
                const double along=s+(row ? .65*((key>>12)%11) : 0.);
                const double e=a.x+dx*along-dy*offset,n=a.y+dy*along+dx*offset;
                if (hard.Near(e,n,2.45) || planted.Near(e,n,7.) || map.WaterAt(e,n)) continue;
                const double h=map.GroundHeight(e,n);
                if (std::abs(h-map.GroundHeight(e+2,n+2))>.65) continue;
                TreeInstance t;
                t.east_m=e;
                t.north_m=n;
                t.base_m=h-.27;
                t.height_m=(row ? 5.5f : 8.f)+.36f*static_cast<float>((key>>17)%10);
                t.crown_m=t.height_m*(row ? .68f : .59f);
                t.yaw_rad=.02454f*static_cast<float>((key>>25)&255);
                t.kind=static_cast<std::uint8_t>(row ? ((key&4) ? TreeKind::Acacia : TreeKind::Maple) : avenue);
                out.push_back(t);
                planted.Add({{e,n},{e+.01,n}},.01);
                break;
            }
        }
    }
    // Irregular groups of alder, willow and scrub following the mapped
    // channel. Moist outer bends and quiet reaches carry different densities.
    for (const auto& stream:map.Layout().strips) {
        if (stream.surface!=MapSurface::Water || stream.width_m<12 || stream.id.rfind("pond_",0)==0) continue;
        double station=3.;
        for (std::size_t i=1;i<stream.points.size();++i) {
            const auto& a=stream.points[i-1];
            const auto& b=stream.points[i];
            const double dx=b.x-a.x, dy=b.y-a.y, len=std::hypot(dx,dy);
            if (len<.01) continue;
            for (;station<len;station+=5.8) for (double side:{-1.,1.}) {
                const double ce=a.x+station*dx/len,cn=a.y+station*dy/len;
                const auto key=noise::Mix64(map.Def().seed ^ static_cast<std::uint64_t>(std::llround(ce))*7919u ^
                                            static_cast<std::uint64_t>(std::llround(cn)) ^ (side<0 ? 1731u : 8531u));
                const double offset=side*(stream.width_m*.5+4.+.43*((key>>8)%41));
                const double e=ce+offset*dy/len,n=cn-offset*dx/len;
                const double moisture=noise::Value(map.Def().seed+(side>0?323u:911u),e,n,183.);
                if (moisture<.34 || (key&255)/255.>moisture || hard.Near(e,n,2.5) ||
                    planted.Near(e,n,3.2) || map.WaterAt(e,n) || map.ObstacleHeightWithin(e,n,3)>0) continue;
                const double h=map.GroundHeight(e,n);
                if (std::abs(h-a.z)>5 || std::abs(h-map.GroundHeight(e+2,n+2))>1.) continue;
                TreeInstance tree;
                tree.east_m=e;
                tree.north_m=n;
                tree.base_m=h-.22;
                const bool scrub=((key>>20)%5)<2;
                tree.kind=static_cast<std::uint8_t>(scrub ? TreeKind::Elder :
                        (((key>>23)%3)==0 ? TreeKind::Willow : TreeKind::Alder));
                tree.height_m=(scrub ? 2.2f : 7.f)+static_cast<float>((key>>26)%21)*(scrub ? .09f : .38f);
                tree.crown_m=tree.height_m*(scrub ? 1.1f : .72f);
                tree.yaw_rad=.02454f*static_cast<float>((key>>31)&255);
                out.push_back(tree);
                planted.Add({{e,n},{e+.01,n}},.01);
            }
            station-=len;
        }
    }
    return out;
}
} // namespace scenery
} // namespace simcore
