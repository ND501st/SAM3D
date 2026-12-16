// Read-only adapter to the same generated layout the game draws. All positions
// use the map frame in metres. The line protocol is private to plan.py.
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include "simcore/terrain_map.hpp"
#include "simcore/scenery/service_drives.hpp"

using namespace simcore;

namespace {
bool Reserved(const MapDef& def, double e, double n, double radius) {
    for (const auto& s : def.sites) {
        if (s.kind == "station" || s.kind == "factory" || s.kind == "power_station") continue;
        if (std::hypot(e - s.centre.east_m, n - s.centre.north_m) < MapData::ClearanceOf(s) + radius) return true;
    }
    return false;
}

void Describe(const MapData& map) {
    const auto& def = map.Def();
    std::cout << "map " << def.map_id << ' ' << def.seed << '\n';
    for (const auto* towns : {&def.settlements, &def.detail_settlements}) {
        for (const auto& t : *towns) {
            std::cout << "zone " << t.id << ' ' << t.kind << ' ' << t.centre.east_m << ' ' << t.centre.north_m
                      << ' ' << t.radius_m << '\n';
        }
    }
    for (const auto& s : def.sites) {
        if (s.kind == "station" || s.kind == "factory" || s.kind == "power_station") {
            std::cout << "zone " << s.id << ' ' << s.kind << ' ' << s.centre.east_m << ' ' << s.centre.north_m
                      << ' ' << MapData::ClearanceOf(s) << '\n';
        }
    }
    for (const auto& b : map.Layout().boxes) {
        if (b.part != MapPart::House && b.part != MapPart::Flats && b.part != MapPart::Farm &&
            b.part != MapPart::Industrial && b.part != MapPart::Station) continue;
        if (Reserved(def, b.east_m, b.north_m, 0.5 * std::hypot(b.length_m, b.width_m))) continue;
        const double ground = map.GroundHeight(b.east_m, b.north_m);
        std::cout << "box " << MapPartName(b.part) << ' ' << b.east_m << ' ' << b.north_m << ' ' << ground << ' '
                  << b.length_m << ' ' << b.width_m << ' ' << b.Top() - ground << ' ' << b.heading_rad << ' ' << b.town_use << '\n';
    }
    for (const auto& s : map.Layout().strips) {
        if (s.points.size() < 2) continue;
        std::cout << "line " << s.id << ' ' << MapSurfaceName(s.surface) << ' ' << s.width_m;
        for (const auto& p : s.points) std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
        std::cout << '\n';
    }
    for (const auto& d : scenery::ServiceDrives(map,nullptr)) {
        const auto& a = d.points.front();
        const auto& b = d.points.back();
        std::cout << "drive " << d.id << ' ' << a.x << ' ' << a.y << ' ' << b.x << ' ' << b.y << ' ' << d.width_m << '\n';
    }
    for (const auto& c : map.Layout().crossings) {
        std::cout << "bridge " << c.line_id << ' ' << c.at.east_m << ' ' << c.at.north_m << ' ' << c.half_length_m << '\n';
    }
    std::cout << "ready\n" << std::flush;
}

// A conservative horizontal disc catches existing trees, structures and pads.
// The five height samples also reject a wet corner or an unsuitable grade.
void Probe(const MapData& map, double e, double n, double half_x, double half_y, double angle) {
    // Negative half-length requests an oriented survey. Short rows of
    // overlapping discs cover a narrow plot without a single oversized
    // clearance circle extending across the neighbouring street.
    const bool survey = half_x < 0.;
    half_x = std::abs(half_x);
    const double radius = std::hypot(half_x, half_y);
    if (Reserved(map.Def(), e, n, radius) || (!survey && map.ObstacleHeightWithin(e, n, radius + 0.1) > 0.0)) {
        std::cout << "occupied\n";
        return;
    }
    const double c = std::cos(angle), s = std::sin(angle), z = map.GroundHeight(e, n);
    double low = z, high = z;
    if (survey) {
        const int nx = static_cast<int>(std::ceil(half_x/2.5)), ny = static_cast<int>(std::ceil(half_y/2.5));
        const double reach = std::hypot(half_x/nx,half_y/ny);
        for (int i=0; i<nx; ++i) for (int j=0; j<ny; ++j) {
            const double u=half_x*((2*i+1.)/nx-1.), v=half_y*((2*j+1.)/ny-1.);
            const double x=e+c*u-s*v, y=n+s*u+c*v;
            if (map.ObstacleHeightWithin(x,y,reach+.05)>0 || map.WaterAt(x,y) || map.PondWetness(x,y)>0) {
                std::cout << "occupied\n";
                return;
            }
            const double h=map.GroundHeight(x,y);
            low=std::min(low,h);
            high=std::max(high,h);
        }
    }
    for (int k = 0; k < 5; ++k) {
        const double u = k == 4 ? 0.0 : ((k & 1) ? half_x : -half_x);
        const double v = k == 4 ? 0.0 : ((k & 2) ? half_y : -half_y);
        const double x = e + u * c - v * s, y = n + u * s + v * c;
        if (map.WaterAt(x, y) || map.PondWetness(x, y) > 0.0 || map.LevelAt(x, y) < 0) {
            std::cout << "wet_or_outside\n";
            return;
        }
        const double h = map.GroundHeight(x, y);
        low = std::min(low, h);
        high = std::max(high, h);
    }
    std::cout << z << ' ' << high - low << '\n';
}
}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    std::string error;
    const auto map = LoadMap(argv[1], argv[2], &error);
    if (!map) {
        std::cerr << error << '\n';
        return 1;
    }
    std::cout << std::setprecision(13);
    Describe(*map);
    double e, n, a, b, angle;
    while (std::cin >> e >> n >> a >> b >> angle) Probe(*map, e, n, a, b, angle);
    return std::cin.eof() ? 0 : 2;
}
