// Road and single-track river spans. Axes are east, north, up in map metres.
// Guard detail is separate from the continuous wheel surface.
#pragma once
#include "simcore/terrain_map.hpp"
#include "simcore/scenery/map_meshes.hpp"

namespace simcore {
namespace scenery {

struct BridgeGeometry {
    TriMesh detail;
    TriMesh collision;
};

// No ordinary road/rail ribbon beneath the middle or its shoulders. The two
// components overlap by 20 m at grade, beyond the ends of the structure.
inline bool BridgeReplaces(const MapCrossing& c, double e, double n) {
    return std::hypot(e-c.at.east_m,n-c.at.north_m)<c.half_length_m+100.0;
}

// Survey lines may turn at the crossing marker. Give the two half-spans
// the same tangent there, blend out on the approaches, and keep both the
// survey marker and the joints to ordinary road or track exactly fixed.
inline MapPoint BridgeCentre(const MapCrossing& c,double station) {
    const auto p=c.Centre(station);
    const double run=c.half_length_m+c.ramp_m-35.;
    if (std::abs(station)>=run || station==0) return p;
    const auto a=c.Centre(-1), b=c.Centre(1);
    const double de=b.east_m-a.east_m, dn=b.north_m-a.north_m;
    const double len=std::hypot(de,dn);
    if (len<1. || len>1.999999) return p;
    const double weight=noise::Smooth(1.-std::abs(station)/run);
    return {p.east_m+weight*(c.at.east_m+station*de/len-p.east_m),
            p.north_m+weight*(c.at.north_m+station*dn/len-p.north_m)};
}

template<class Ground>
inline BridgeGeometry MakeBridge(const MapCrossing& c,const Ground& ground,bool down) {
    using namespace map_mesh_detail;
    BridgeGeometry out;
    SolidBuilder art(out.detail), physics(out.collision);
    const Colour slab{.27f,.25f,.212f}, ballast{.182f,.151f,.13f}, pitch{.082f,.083f,.079f};
    const Colour steel{.055f,.091f,.094f}, white{.68f,.646f,.53f}, red{.43f,.054f,.026f}, sleeper{.092f,.064f,.046f};
    const double w=c.width_m*.5, half=c.half_length_m;
    const auto point=[&](double d,double lateral,double lift) {
        const MapPoint mid=BridgeCentre(c,d),a=BridgeCentre(c,d-5),b=BridgeCentre(c,d+5);
        const double dx=b.east_m-a.east_m,dy=b.north_m-a.north_m;
        const double scale=lateral/std::max(.1,std::hypot(dx,dy));
        const double h=c.Surface(std::abs(d),ground(mid.east_m,mid.north_m)+(c.rail ? .45 : .25));
        return Vec3{mid.east_m+dy*scale,mid.north_m-dx*scale,h+lift};
    };
    // Sweep a short section between two cross sections. Adjacent segments
    // have identical end coordinates, including at a bend or a slope break.
    const auto run=[&](double a,double b,double y,double radius,double lo,double hi,
                       Colour wall,Colour top,bool solid=false) {
        if (b<=a || radius<=0 || hi<=lo) return;
        const auto ring=[&](double z) {
            return std::vector<Vec3>{point(a,y-radius,z),point(a,y+radius,z),point(b,y+radius,z),point(b,y-radius,z)};
        };
        const std::vector<std::vector<Vec3>> rings{ring(lo),ring(hi)};
        art.Loft(rings,{wall},wall,top);
        if (solid) physics.Loft(rings,{wall},wall,top);
    };
    for (double side : {-1.,1.}) {
        const double start=down ? c.GapHalf() : 0.0;
        const int spans=std::max(1,static_cast<int>(std::ceil(half/kBridgePierSpacingM)));
        const double spacing=half/spans;
        for (int k=1; k<=spans; ++k) {
            const double s=side*k*spacing;
            if (std::abs(s)<start+1) continue;
            const auto p=BridgeCentre(c,s);
            const double base=std::min(-2.0,ground(p.east_m,p.north_m)-c.deck_m-1.2);
            const double thickness=k==spans ? 1.9 : .79;
            run(s-thickness,s+thickness,0,k==spans ? w : w*.63,base,-1.26,kConcreteDark,slab);
            run(s-1.15,s+1.15,0,w-.22,-1.46,-.88,slab,slab);
        }
        const auto part=[&](double a,double b,double y,double width,double bottom,double top,Colour tint,bool solid=false) {
            run(side>0 ? a : -b,side>0 ? b : -a,y,width,bottom,top,tint,tint,solid);
        };
        for (double s=start; s<half; s+=4) {
            const double end=std::min(s+4,half);
            const double a=side>0 ? s : -end,b=side>0 ? end : -s;
            run(a,b,0,w,-.58,0,slab,c.rail ? ballast : pitch,true);
            for (double edge : {-1.,1.}) {
                part(s,end,edge*(w-.91),.19,-1.12,-.55,steel);
                part(s,end,edge*(w-.38),.37,0,.18,slab,true);
                part(s,end,edge*(w-.2),.06,.94,1.04,steel);
                part(s,end,edge*(w-.2),.04,.54,.61,steel);
                part(s,std::min(end,s+.12),edge*(w-.2),.075,.16,1,steel);
                if (!c.rail) part(s,end,edge*(w-.92),.06,.003,.014,white);
            }
            if (!c.rail && c.width_m>=8 && static_cast<int>((s-start)/4)%2==0)
                part(s,std::min(s+2.8,end),0,.07,.003,.015,white);
        }
        for (double s=half; s<half+c.ramp_m; s+=4) {
            const double end=std::min(s+4,half+c.ramp_m);
            run(side>0 ? s : -end,side>0 ? end : -s,0,w-.22,-1.5,0,ballast,c.rail ? ballast : pitch,true);
            for (double edge : {-1.,1.}) {
                if (s<half+44) {
                    part(s,end,edge*(w-.42),.068,.58,.78,steel);
                    part(s,s+.17,edge*(w-.42),.09,-.25,.66,slab);
                }
            }
        }
        if (c.rail) {
            for (double s=start; s<half+c.ramp_m; s+=.68) {
                part(s,s+.22,0,1.36,0,.105,sleeper);
                for (double edge : {-1.,1.}) part(s,s+.68,edge*.7175,.052,.10,.22,kConcreteDark);
            }
        }
        if (down) {
            // Broken ends and a full-width closure, with no floor in the gap.
            for (int k=-3; k<=3; ++k) {
                part(start-.55-.32*(k*k%3),start,k*w/4,w/9,-.61,-.11,kConcreteDark);
            }
            for (double edge : {-1.,1.}) part(start+4,start+4.22,edge*(w-1.1),.1,0,1.32,sleeper);
            part(start+4,start+4.2,0,w-.45,.55,1.22,white,true);
            for (int k=-3; k<=3; ++k) part(start+3.985,start+4.215,k*w*.24,.21,.56,1.21,red);
        }
    }
    if (!down) {
        const double bottom=std::min(-2.,ground(c.at.east_m,c.at.north_m)-c.deck_m-1);
        run(-.9,.9,0,w*.65,bottom,-1.34,kConcreteDark,slab);
        run(-1.3,1.3,0,w-.22,-1.46,-.88,slab,slab);
    }
    return out;
}
} // namespace scenery
} // namespace simcore
