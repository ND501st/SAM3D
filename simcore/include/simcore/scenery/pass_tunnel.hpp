// Pannonia's Javor saddle. Plan on the actual country alignment, in metres.
// This describes the scenery deck and portals. The elevation grid stays solid.
#pragma once
#include "simcore/terrain_map.hpp"

namespace simcore {
namespace scenery {

struct PassTunnel {
    MapPoint west{}, east{};
    double z_west = 0, z_east = 0;
    bool valid() const { return east.east_m > west.east_m; }
    double Level(double e) const {
        return z_west + (z_east - z_west) * (e - west.east_m) / (east.east_m - west.east_m);
    }
    double Length() const {
        return std::hypot(east.east_m - west.east_m, east.north_m - west.north_m);
    }
};

// The surveyed line through the saddle is one tangent. If a route is moved
// or the ridge is removed, fall back to the ordinary ground-following strip.
template<class Height>
PassTunnel JavorTunnel(const MapLineDef& line, const Height& height) {
    const bool rail = line.id == "r_northeast";
    if (!rail && line.id != "m_northeast") return {};
    for (std::size_t i = 1; i < line.points.size(); ++i) {
        const auto& a = line.points[i - 1];
        const auto& b = line.points[i];
        if (a.east_m > 53000 || b.east_m < 59000 || a.north_m < 58000 || b.north_m > 65000) continue;
        const auto north = [&](double x) {
            return a.north_m + (x - a.east_m) * (b.north_m - a.north_m) / (b.east_m - a.east_m);
        };
        const auto level = [&](double x) { return (rail ? 122.5 : 121.0) + (x - 56000.0) * 0.0015; };
        const auto depth = [&](double x) { return height(x, north(x)) - level(x); };
        if (depth(53000) >= 0 || depth(59000) >= 0 || depth(56000) < 35) return {};
        const auto portal = [&](double outside) {
            double inside = 56000;
            for (int j = 0; j < 22; ++j) {
                const double mid = (outside + inside) * 0.5;
                if (depth(mid) > 0) inside = mid;
                else outside = mid;
            }
            return MapPoint{outside, north(outside)};
        };
        const auto west = portal(53000), east = portal(59000);
        if (east.east_m - west.east_m < 500) return {};
        for (double e = west.east_m + 375; e < east.east_m - 375; e += 50)
            if (depth(e) < 12) return {};
        return {west, east, level(west.east_m), level(east.east_m)};
    }
    return {};
}

}  // namespace scenery
}  // namespace simcore
