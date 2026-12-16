// The distant uplands in the country panorama. The close grids have their own
// cover and meadow rules. Values are visual estimates for fictional Pannonia.
#pragma once

#include "simcore/scenery/far_cover.hpp"

namespace simcore {
namespace scenery {

inline CoverGrid CountrySurface(const MapData& map, const CountryMap& country, const DressingRules& rules, double cell_m = 250.0) {
    CoverGrid g = BakeFarCover(map, country, rules, cell_m);
    const auto crop = [&](const char* id) {
        for (std::size_t i = 0; i < rules.crops.size(); ++i) {
            if (rules.crops[i].id == id) return static_cast<int>(i);
        }
        return -1;
    };
    const int grass = crop("tall_grass"), grazed = crop("pasture"), hay = crop("hay");
    if (grass < 0 || grazed < 0 || hay < 0) return g;
    const MapGrid& inner = map.FarGrid();
    const MapGrid& outer = map.CountryGrid();
    for (int r = 0; r < g.rows; ++r) {
        for (int c = 0; c < g.cols; ++c) {
            const std::size_t i = g.Index(c, r);
            if (g.cover[i] != static_cast<std::uint8_t>(Cover::Field)) continue;
            const double e = g.CentreEast(c), n = g.CentreNorth(r);
            if (map.Def().InCore(e, n)) continue;
            const MapGrid& grid = inner.Covers(e, n) ? inner : outer;
            if (!grid.Covers(e, n)) continue;
            const double height = grid.SampleTri(e, n);
            const double variation = noise::Value(map.Def().seed ^ 0x4d45u, e, n, 1700.0);
            // The arable plain gives way to hay, pasture and finally rough grass.
            // Use the local grade too, so a low spur is not ploughed up its face.
            const double step = grid.spacing_m;
            const double de = grid.SampleTri(e + step, n) - grid.SampleTri(e - step, n);
            const double dn = grid.SampleTri(e, n + step) - grid.SampleTri(e, n - step);
            const double grade = std::hypot(de, dn) / (2.0 * step);
            const double line = height + 140.0 * (variation - 0.5);
            if (line > 810.0 || grade > 0.16) g.crop[i] = static_cast<std::uint8_t>(grass);
            else if (line > 490.0 || grade > 0.09) g.crop[i] = static_cast<std::uint8_t>(grazed);
            else if (line > 300.0 || grade > 0.055) g.crop[i] = static_cast<std::uint8_t>(hay);
        }
    }
    return g;
}

// Break crop strips at the back of residential lots. Sample only open field
// cells next to a garden, preserving water, roads and all existing buildings.
inline CoverRaster CountryGardens(const MapData& map, const DressingRules& rules, MapDressing* trees = nullptr) {
    CoverRaster raster = BakeCover(map, rules);
    std::size_t lawn = 0;
    while (lawn < rules.crops.size() && rules.crops[lawn].id != "pasture") ++lawn;
    if (lawn == rules.crops.size() || map.Def().town_buildings_per_km2 <= 0.0) return raster;
    std::vector<TreeInstance> candidates;
    for (auto& g : raster.grids) {
        for (int r = 2; r < g.rows - 2; ++r) {
            for (int c = 2; c < g.cols - 2; ++c) {
                if (g.CoverOf(c, r) != Cover::Field) continue;
                int neighbours = 0;
                for (int y = -2; y <= 2; ++y) {
                    for (int x = -2; x <= 2; ++x) {
                        if (x * x + y * y <= 5 && g.CoverOf(c + x, r + y) == Cover::Town) ++neighbours;
                    }
                }
                if (neighbours == 0) continue;
                const double e = g.CentreEast(c), n = g.CentreNorth(r);
                const auto key = noise::Mix64(map.Def().seed ^ static_cast<std::uint64_t>(std::llround(e)) * 7919ull ^
                                              static_cast<std::uint64_t>(std::llround(n)));
                if (neighbours == 1 && (key & 1)) continue;
                g.crop[g.Index(c, r)] = static_cast<std::uint8_t>(lawn);
                if (!trees || (key >> 8) % 12 != 0 || raster.GridAt(e, n) != &g || raster.InPondMargin(e, n, 100, 4)) continue;
                TreeInstance t;
                t.east_m = e + (static_cast<int>((key >> 16) & 7) - 3.5);
                t.north_m = n + (static_cast<int>((key >> 20) & 7) - 3.5);
                t.base_m = map.GroundHeight(t.east_m, t.north_m);
                t.height_m = 6.0f + static_cast<float>((key >> 24) & 7);
                t.crown_m = 0.64f * t.height_m;
                t.yaw_rad = static_cast<float>((key >> 32) & 255) * 0.02454f;
                t.kind = static_cast<std::uint8_t>((key & 4) ? TreeKind::Maple : TreeKind::Hornbeam);
                candidates.push_back(t);
            }
        }
    }
    // Thin evenly across the whole country if we reach the existing tree budget.
    if (trees && trees->trees.size() < 1499999) {
        const auto count = std::min(candidates.size(), 1499999 - trees->trees.size());
        for (std::size_t i = 0; i < count; ++i) trees->trees.push_back(candidates[i * candidates.size() / count]);
    }
    return raster;
}

}  // namespace scenery
}  // namespace simcore
