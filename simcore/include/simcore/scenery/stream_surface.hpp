// Visual stage for seasonal channels. Permanent rivers already have surveyed
// profiles. Small brooks follow a drainage path sampled before local detail.
#pragma once
#include "simcore/terrain_map.hpp"
#include <functional>
#include <unordered_map>

namespace simcore {
namespace scenery {

inline MapStrip StreamSurface(const MapStrip& raw) {
    MapStrip strip = raw;
    if (strip.surface != MapSurface::Water || strip.id.rfind("brook_", 0) != 0 || strip.points.empty()) return strip;
    // Back water up behind small riffles by at most 25 cm. Where local
    // detail rises above that level the bed hides this intermittent stream.
    double ceiling = strip.points.front().z + 0.25;
    for (auto& p : strip.points) {
        ceiling = std::min(ceiling, p.z + 0.25);
        p.z = std::min(p.z, ceiling);
    }
    for (std::size_t i = strip.points.size() - 1; i > 0; --i) {
        strip.points[i - 1].z = std::max(strip.points[i - 1].z, strip.points[i].z);
    }
    return strip;
}


// Flow direction and bank geometry for rendering. No changes to the
// surveyed stage, crossing levels, navigable water mask or terrain heights.
struct ReachVertex {
    double east_m, north_m, level_m;
    double edge_m;       // metres to the waterline on either surface
    double response;     // relative current on water, exposure on land
};
struct ReachRow {
    double flow_e, flow_n;
    ReachVertex water[5];
    // Both margins are ordered from left to right looking downstream.
    ReachVertex left[3],right[3];
    bool margins;
};

// Independent shore ribbons would dam each tributary and continue into
// its receiving channel. Look up *other* channels at either bank. The
// spatial index is local to a render level and includes its drawn widths.
class ChannelMouths {
    struct Segment { MapPoint a,b; double half; std::size_t owner; };
    std::unordered_map<long long,std::vector<Segment>> cells_;
    mapgeo::SegmentIndex dry_{96.};
    static long long Cell(double x) { return static_cast<long long>(std::floor(x/128.)); }
    static long long Key(long long x,long long y) { return x*1000003LL+y; }
    void AddLine(const std::string& id,double width,const std::vector<MapPoint>& line) {
        const double half=.5*width, pad=half+32.;
        for (std::size_t i=1;i<line.size();++i) {
            const MapPoint a=line[i-1],b=line[i];
            const long long x0=Cell(std::min(a.east_m,b.east_m)-pad), x1=Cell(std::max(a.east_m,b.east_m)+pad);
            const long long y0=Cell(std::min(a.north_m,b.north_m)-pad), y1=Cell(std::max(a.north_m,b.north_m)+pad);
            for (long long x=x0;x<=x1;++x) for (long long y=y0;y<=y1;++y) {
                if (mapgeo::DistToSegment((static_cast<double>(x)+.5)*128.,(static_cast<double>(y)+.5)*128.,
                                         a.east_m,a.north_m,b.east_m,b.north_m)>pad+91.) continue;
                cells_[Key(x,y)].push_back({a,b,half,Owner(id)});
            }
        }
    }
public:
    static std::size_t Owner(const std::string& id) { return std::hash<std::string>{}(id); }
    void Add(const MapStrip& channel) {
        std::vector<MapPoint> line;
        for (const auto& p:channel.points) line.push_back({p.x,p.y});
        if (channel.surface==MapSurface::Water) AddLine(channel.id,channel.width_m,line);
        else dry_.Add(line,.5*channel.width_m);
    }
    bool ApronClear(std::size_t owner,double east,double north,double radius) const {
        return !dry_.Near(east,north,radius) && Clearance(owner,east,north)>radius;
    }
    void Add(const MapLineDef& river,double width) { AddLine(river.id,width,river.points); }

    double Clearance(std::size_t owner,double east,double north) const {
        const auto hit=cells_.find(Key(Cell(east),Cell(north)));
        double best=32.;
        if (hit!=cells_.end()) for (const auto& s:hit->second) {
            if (s.owner==owner) continue;
            best=std::min(best,mapgeo::DistToSegment(east,north,s.a.east_m,s.a.north_m,s.b.east_m,s.b.north_m)-s.half);
        }
        return best;
    }
};

template<class Ground, class Sheltered, class Emit>
void SampleReach(const MapStrip& s,bool regional,const Ground& ground,const Sheltered& sheltered,const Emit& emit,
                 const ChannelMouths* mouths=nullptr) {
    if (s.points.size()<2 || s.width_m<=0. || s.surface!=MapSurface::Water) return;
    const double half=s.width_m*.5;
    const auto owner=ChannelMouths::Owner(s.id);
    const bool still=s.id.rfind("pond_",0)==0 || s.id.rfind("lake_",0)==0;
    const double spacing=regional ? 36. : (half<4. ? 13. : 9.);
    std::vector<Vec3> path;
    path.push_back(s.points.front());
    for (std::size_t i=1;i<s.points.size();++i) {
        const auto& a=s.points[i-1];
        const auto& b=s.points[i];
        const double len=std::hypot(b.x-a.x,b.y-a.y);
        if (len<.001) continue;
        const int steps=still ? 1 : static_cast<int>(std::ceil(len/spacing));
        for (int j=1;j<=steps;++j) path.push_back(a+(b-a)*(double(j)/steps));
    }
    if (path.size()<2) return;
    std::vector<double> chain(path.size(),0.);
    for (std::size_t i=1;i<path.size();++i)
        chain[i]=chain[i-1]+std::hypot(path[i].x-path[i-1].x,path[i].y-path[i-1].y);
    const auto along=[&](double d) {
        if (d<=0.) return path.front();
        if (d>=chain.back()) return path.back();
        const auto k=static_cast<std::size_t>(std::upper_bound(chain.begin(),chain.end(),d)-chain.begin());
        return path[k-1]+(path[k]-path[k-1])*((d-chain[k-1])/(chain[k]-chain[k-1]));
    };
    for (std::size_t i=0;i<path.size();++i) {
        const auto& centre=path[i];
        const auto& before=path[i>0 ? i-1 : i];
        const auto& after=path[std::min(i+1,path.size()-1)];
        const Vec3 delta=after-before;
        const double len=std::hypot(delta.x,delta.y);
        if (len<.001) continue;
        // A normal that snaps at an angular survey station sends the inside
        // bank back across its previous triangles. Rotate the sections over
        // a width-dependent distance, preserving every centre and level.
        const double radius=half*1.9+12.;
        const Vec3 chord=along(chain[i]+radius)-along(chain[i]-radius);
        const double span=std::hypot(chord.x,chord.y);
        const bool smooth=!still && span>.001;
        const double e=smooth ? chord.x/span : delta.x/len;
        const double n=smooth ? chord.y/span : delta.y/len;
        // Extend the diagonal section to the surveyed perpendicular width
        // on both legs of the bend. Limit the miter on hairpins.
        const auto cosine=[&](const Vec3& d) {
            const double length=std::hypot(d.x,d.y);
            return length<.001 ? 1. : (d.x*e+d.y*n)/length;
        };
        const double scale=still ? 1. : 1./std::max(.70,std::min(cosine(centre-before),cosine(after-centre)));
        const double de=n*scale,dn=-e*scale;
        // Sample the bend over a reach rather than a single tessellation
        // edge. Positive is a left turn, with an inner bar to port.
        const auto& a=path[i>4 ? i-4 : 0];
        const auto& b=path[std::min(i+4,path.size()-1)];
        const double bend=Clamp(3.8*((centre.x-a.x)*(b.y-centre.y)-(centre.y-a.y)*(b.x-centre.x))/
            std::max(.01,std::hypot(centre.x-a.x,centre.y-a.y)*std::hypot(b.x-centre.x,b.y-centre.y)),-1.,1.);
        const double gradient=std::max(0.,-delta.z/len);
        const double speed=still ? 0. : Clamp(.43+gradient*68.+std::abs(bend)*.14,.35,1.);
        ReachRow row{};
        row.flow_e=e;
        row.flow_n=n;
        row.margins=!still;
        row.water[2]={centre.x,centre.y,centre.z,half,speed};
        const auto at=[&](double cross,double height,double edge,double factor) {
            return ReachVertex{centre.x+de*cross,centre.y+dn*cross,height,edge,factor};
        };
        for (int side:{-1,1}) {
            const double x=centre.x+de*side*half,y=centre.y+dn*side*half;
            const double slow=std::max(0.,-side*bend),cut=std::max(0.,side*bend);
            const double patch=noise::Value(253,x,y,46.);
            const double grain=noise::Value(583,x,y,15.);
            const bool fixed=still || sheltered(x,y);
            const double relief=fixed ? 0. : std::min(3.2,.087*half)*
                (.81*(patch-.5)+.7*(grain-.5)-.69*slow+.23*cut);
            const double edge=half+relief;
            const double shelf=std::min(.43*edge,2.6+5.2*patch+5.*slow);
            row.water[2+2*side]=at(side*edge,centre.z,0.,0.);
            row.water[2+side]=at(side*(edge-shelf),centre.z,shelf,speed*(.7-.32*slow+.26*cut));
            if (still) continue;

            const double reach=fixed ? 2.2 : std::min(6.+half*.62,4.8+5.7*patch+5.8*slow-1.8*cut);
            const auto bank=[&](double d) {
                const double off=side*(edge+d);
                return ground(centre.x+de*off,centre.y+dn*off);
            };
            const double outer=bank(reach);
            const double middle=reach*(.32+.19*grain);
            const double rock=Clamp(.12+.53*cut+.34*grain-.25*slow+(outer-centre.z)/reach*.54,0.,1.);
            auto* land=side<0 ? row.left : row.right;
            // A submerged toe leaves no daylight even on coarse terrain.
            // The last edge goes just beneath the original ground.
            land[1-side]=at(side*(edge-std::min(.28,edge*.12)),centre.z-.048,0.,rock);
            const double bench=std::max(centre.z+.17+.18*grain+.21*cut,bank(middle)+.065);
            land[1]=at(side*(edge+middle),bench,middle,rock);
            // Where the terrain raster dips below the stage, spread the
            // landward slope of the levee. Keep the wet edge, bench and
            // upstream profile unchanged. Only extend into clear ground.
            double foot=reach,level=outer;
            if (!regional && !fixed && mouths && half>=8. && cut<.65 && bench-outer>.55) {
                const double grade=.21+.11*patch+.15*cut;
                const double extra=Clamp((bench-outer)/grade-(reach-middle),0.,7.5);
                if (extra>.15) {
                    const auto mid=at(side*(edge+reach+.5*extra),0.,0.,0.);
                    const auto end=at(side*(edge+reach+extra),0.,0.,0.);
                    const double buffer=scale*.5*extra+spacing*.62;
                    if (!sheltered(end.east_m,end.north_m) &&
                        mouths->ApronClear(owner,mid.east_m,mid.north_m,buffer)) {
                        const double candidate=bank(reach+extra);
                        // Do not bridge a second depression or climb a
                        // terrace just to make the strip wider.
                        if (std::abs(bench-candidate)/(reach+extra-middle)<(bench-outer)/(reach-middle)
                            && candidate<bench) {
                            foot+=extra;
                            level=candidate;
                        }
                    }
                }
            }
            land[1+side]=at(side*(edge+foot),level-.065,foot,rock);
            if (mouths) {
                const auto& lip=land[1];
                const double clear=mouths->Clearance(owner,lip.east_m,lip.north_m);
                // Leave room for half a sampling interval at narrow mouths.
                // Taper both edges at the same rate so no gravel fin remains.
                const double dry=Clamp((clear-.5*spacing)/std::max(6.,.35*spacing),0.,1.);
                if (dry<1.) for (int j=0;j<3;++j) {
                    auto& v=land[j];
                    const double bed=std::min(v.level_m,centre.z-.65);
                    v.level_m=bed+dry*(v.level_m-bed);
                    v.response=1.-dry*(1.-v.response);
                }
            }
        }
        emit(row);
    }
}
}  // namespace scenery
}  // namespace simcore
