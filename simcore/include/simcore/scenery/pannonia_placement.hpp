// Generated, deterministic district proposals. Bind them to the live layout
// in the map frame. Host / strip identity and grade take precedence over art.
#pragma once
#include "simcore/terrain_map.hpp"
#include <fstream>
#include <map>
#include <tuple>

namespace simcore {
namespace scenery {

using LocationKey = std::tuple<std::string, long long, long long>;
inline LocationKey Location(const std::string& type, double x, double y) {
    return {type, std::llround(x * 100), std::llround(y * 100)};
}

struct PlacedModel {
    std::string key, role;
    double e, n, h, angle, sx, sy, sz, centre_x, centre_y;
    LocationKey host;
    int tile_x, tile_y;
    MapPoint Pivot() const {
        const double c = std::cos(angle), s = std::sin(angle);
        return {e - c * centre_x * sx + s * centre_y * sy, n - s * centre_x * sx - c * centre_y * sy};
    }
};
struct RoadBand { double start, end; int layer; double width; };
struct RoadSkin {
    int layer = -1, detail = -1;
    double x0, y0, x1, y1;
    std::vector<RoadBand> bands;
};
struct SurfacePatch {
    int layer;
    double e, n, h, angle, length, width, repeat;
    std::string role;
};

// Quay origin is the river margin, positive local Y points inland.
struct RiverQuay {
    double e=0,n=0,angle=0,stage=0,deck=0;
    std::string mode;
    MapPoint Point(double x,double y) const {
        const double c=std::cos(angle),s=std::sin(angle);
        return {e+c*x-s*y,n+s*x+c*y};
    }
    bool Contains(double east,double north,double extra=0.) const {
        const double c=std::cos(angle),s=std::sin(angle);
        const double x=(east-e)*c+(north-n)*s,y=(north-n)*c-(east-e)*s;
        return std::abs(x)<=56.+extra && y>=-5.-extra && y<=38.+extra;
    }
    bool Valid(const MapData& map) const {
        if (mode!="timber" && mode!="bulk" && mode!="cargo") return false;
        if (std::abs(e)>250000 || std::abs(n)>250000 || std::abs(angle)>kPi+.001 ||
            std::abs(deck-stage-1.45)>.001) return false;
        const auto toe=Point(0,84);
        if (std::abs(map.GroundHeight(toe.east_m,toe.north_m)-deck)>4.06) return false;
        // A changed or moved channel invalidates its whole quay.
        const auto berth=Point(0,-10);
        for (const auto& s:map.Layout().strips) if (s.surface==MapSurface::Water && s.width_m>=50.) {
            for (std::size_t i=1;i<s.points.size();++i) {
                const auto& a=s.points[i-1];
                const auto& b=s.points[i];
                const double dist=mapgeo::DistToSegment(berth.east_m,berth.north_m,a.x,a.y,b.x,b.y);
                if (dist<s.width_m*.5-4 && std::abs(stage-a.z)<.35) return true;
            }
        }
        return false;
    }
};

struct PlacementSet {
    std::vector<RiverQuay> quays;
    std::multimap<std::string, RoadSkin> roads;
    std::vector<SurfacePatch> patches;
    std::map<std::string, std::vector<PlacedModel>> models;
    int skipped = 0;
    const RoadSkin* Road(const MapStrip& line) const {
        if (line.points.empty()) return nullptr;
        const auto& a = line.points.front();
        const auto& b = line.points.back();
        const auto candidates = roads.equal_range(line.id);
        for (auto it = candidates.first; it != candidates.second; ++it) {
            const auto& skin = it->second;
            if (std::abs(a.x-skin.x0)<.001 && std::abs(a.y-skin.y0)<.001 &&
                std::abs(b.x-skin.x1)<.001 && std::abs(b.y-skin.y1)<.001) return &skin;
        }
        return nullptr;
    }
};

// Files are local products of tools/placement/plan.py. Rebind skin envelopes
// by their centimetre keys. The original box remains authoritative in simcore.
inline bool LoadPlacements(const std::string& path, const MapData& map, PlacementSet& output) {
    std::ifstream in(path);
    std::string type, district, date;
    std::uint64_t seed;
    if (!(in >> type >> district >> seed >> date) || type != "PANNONIA4" || district != map.Def().map_id ||
        seed != map.Def().seed || date != "1985-10-15") return false;
    std::map<LocationKey, const MapBox*> hosts;
    for (const auto& b : map.Layout().boxes) {
        if (b.part == MapPart::House || b.part == MapPart::Flats || b.part == MapPart::Farm ||
            b.part == MapPart::Industrial || b.part == MapPart::Station)
            hosts[Location(MapPartName(b.part), b.east_m, b.north_m)] = &b;
    }
    PlacementSet next;
    std::size_t count = 0;
    const auto layer = [](int k) { return k >= 0 && k < 72; };
    while (in >> type && ++count < 500000) {
        if (type == "END") {
            if (next.roads.empty() || next.models.empty()) return false;
            output = std::move(next);
            return true;
        }
        if (type == "Q") {
            RiverQuay q;
            if (!(in>>q.e>>q.n>>q.angle>>q.stage>>q.deck>>q.mode) || next.quays.size()>=32 || !q.Valid(map)) return false;
            for (const auto& other:next.quays) if (std::hypot(other.e-q.e,other.n-q.n)<200.) return false;
            next.quays.push_back(q);
        } else if (type == "L") {
            RoadSkin s;
            std::string name;
            int total;
            if (!(in >> name >> s.x0 >> s.y0 >> s.x1 >> s.y1 >> s.layer >> s.detail >> total) || total < 0 || total > 10000 ||
                !layer(s.layer) || !layer(s.detail)) return false;
            for (int j = 0; j < total; ++j) {
                RoadBand b;
                if (!(in >> b.start >> b.end >> b.layer >> b.width) || !layer(b.layer) ||
                    b.start < 0 || b.end < b.start || b.width <= 0) return false;
                s.bands.push_back(b);
            }
            next.roads.emplace(name, std::move(s));
        } else if (type == "D") {
            SurfacePatch p;
            if (!(in >> p.layer >> p.e >> p.n >> p.h >> p.angle >> p.length >> p.width >> p.repeat >> p.role)
                || !layer(p.layer) || p.length <= 0 || p.width <= 0 || p.length > 1000 || p.width > 100) return false;
            next.patches.push_back(p);
        } else if (type == "M") {
            PlacedModel m;
            std::string part;
            double x,y;
            if (!(in >> m.key >> m.role >> m.e >> m.n >> m.h >> m.angle >> m.sx >> m.sy >> m.sz >>
                  m.centre_x >> m.centre_y >> part >> x >> y) || m.key.size() != 4 ||
                m.key.find_first_not_of("0123456789",1) != std::string::npos ||
                (m.key[0] != 'B' && m.key[0] != 'P') || m.sx <= 0 || m.sy <= 0 || m.sz <= 0 ||
                std::abs(m.e)>250000 || std::abs(m.n)>250000) return false;
            m.tile_x = static_cast<int>(std::floor(m.e / 256.0));
            m.tile_y = static_cast<int>(std::floor(m.n / 256.0));
            m.host = Location(part,x,y);
            if (m.role == "skin") {
                auto it = hosts.find(m.host);
                if (it == hosts.end()) {
                    // The proposal stores coordinates to 0.1 mm. Resolve
                    // centimetre rounding ties with a submillimetre test.
                    for (double dx : {-0.001,0.0,0.001}) for (double dy : {-0.001,0.0,0.001}) {
                        const auto q = hosts.find(Location(part,x+dx,y+dy));
                        if (q != hosts.end() && std::hypot(q->second->east_m-x,q->second->north_m-y)<0.001) it=q;
                    }
                }
                if (it == hosts.end() || std::abs(map.GroundHeight(x,y)-m.h) > 0.10) { ++next.skipped; continue; }
                m.host = it->first;
            } else if (m.role=="dock") {
                bool found=false;
                for (const auto& q:next.quays)
                    if (q.Contains(m.e,m.n) && std::abs(q.deck+.015-m.h)<.001) found=true;
                if (!found) return false;
            } else if (std::abs(map.GroundHeight(m.e,m.n)-m.h) > 0.17) { ++next.skipped; continue; }
            next.models[m.key].push_back(m);
        } else return false;
    }
    return false;
}

}  // namespace scenery
}  // namespace simcore
