// CPU-only travelling ring check. The two calls for every sample use the
// same centre. Alternate their order to avoid always warming the same path.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "simcore/scenery/clutter.hpp"
#include "simcore/scenery/country_surface.hpp"

using namespace simcore;
using namespace simcore::scenery;

static bool Same(const ClutterPlant& a, const ClutterPlant& b) {
    return a.east_m == b.east_m && a.north_m == b.north_m && a.height_m == b.height_m && a.width_m == b.width_m &&
           a.yaw_rad == b.yaw_rad && a.kind == b.kind && a.part == b.part && a.tint == b.tint && a.brightness == b.brightness;
}

int main() {
    DressingRules dressing;
    GroundLayerRules layers;
    ClutterRules rules;
    if (!LoadDressingRules("data/scenery/map_dressing.json", dressing) ||
        !LoadGroundLayers("data/scenery/ground_layers.json", dressing, layers) ||
        !LoadClutterRules("data/scenery/clutter.json", rules) ||
        !LoadClutterRecipes("data/scenery/recipes", layers, rules)) return 1;
    const auto map = LoadMap("data", "maps/kesmark_range.json");
    if (!map) return 2;
    const auto cover = CountryGardens(*map, dressing);
    ClutterWindow window;
    int completed = 0;
    for (int day : {288, 171}) {
        for (const auto& road : map->Def().roads) {
            if (road.id != "c_lazne" && road.id != "h_dubnik") continue;
            double start = 0.0, walked = 0.0;
            std::size_t examined = 0, hits = 0, misses = 0, peak = 0;
            std::vector<double> times[2];
            for (std::size_t j = 1; j < road.points.size(); ++j) {
                const auto& a = road.points[j-1];
                const auto& b = road.points[j];
                const double dx = b.east_m - a.east_m, dy = b.north_m - a.north_m, len = std::hypot(dx, dy);
                while (walked < start + len && walked < 4000.0) {
                    const double e = a.east_m + dx * (walked - start) / len;
                    const double n = a.north_m + dy * (walked - start) / len;
                    std::vector<ClutterPlant> sample[2];
                    const int first = static_cast<int>(times[0].size() % 2);
                    for (int idx : {first, 1 - first}) {
                        const auto t = std::chrono::steady_clock::now();
                        ClutterAround(rules, cover, dressing, layers, day, e, n, sample[idx], idx == 1 ? &window : nullptr);
                        times[idx].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
                    }
                    hits += window.hits;
                    misses += window.misses;
                    peak = std::max(peak, window.Bytes());
                    if (!std::equal(sample[0].begin(), sample[0].end(), sample[1].begin(), sample[1].end(), Same)) {
                        std::fprintf(stderr, "Mismatch on %s day %d at %.0f m\n", road.id.c_str(), day, walked);
                        return 3;
                    }
                    examined += sample[0].size();
                    walked += rules.rebuild_m;
                }
                start += len;
            }
            if (examined == 0 || walked < 4000.0 || !hits || peak > 16u * 1024u * 1024u) return 4;
            std::printf("%s day %d %.0fm %zu queries %zu matched plants, cache %zu bytes, %.2f%% hits, median cold / warm ms:",
                        road.id.c_str(), day, walked, times[0].size(), examined, peak,
                        100.0 * static_cast<double>(hits) / static_cast<double>(hits + misses));
            for (auto& series : times) {
                std::sort(series.begin(), series.end());
                std::printf(" %.2f", 0.5 * (series[(series.size()-1)/2] + series[series.size()/2]));
            }
            std::printf("\n");
            ++completed;
        }
    }
    return completed == 4 ? 0 : 5;
}
