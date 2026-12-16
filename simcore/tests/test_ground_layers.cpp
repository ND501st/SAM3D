// The ground's surface layers (simcore/scenery/ground_layers.hpp, roadmap T1): the rules, the season, and the mask the
// ground material reads: each cell's layer by its cover and crop, the furrows' heading and the field's own shade.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>

#include "simcore/scenery/country_surface.hpp"
#include "simcore/scenery/ground_layers.hpp"
#include "simcore/scenery/landscape_mask.hpp"
#include "simcore/scenery/town_trees.hpp"
#include "simcore/scenery/stream_surface.hpp"
#include "simcore/terrain_map.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::scenery;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

const DressingRules& Dressing() {
    static DressingRules rules;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::string e;
        if (!LoadDressingRules(kData + "/scenery/map_dressing.json", rules, &e)) std::printf("    %s\n", e.c_str());
    }
    return rules;
}

const GroundLayerRules& Layers() {
    static GroundLayerRules rules;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        std::string e;
        if (!LoadGroundLayers(kData + "/scenery/ground_layers.json", Dressing(), rules, &e)) std::printf("    %s\n", e.c_str());
    }
    return rules;
}

// The rules as JSON with `layers` and `crops` swapped in, for the loader's refusals.
std::string Rules(const std::string& layers, const std::string& crops) {
    return "{\"layers\": [" + layers +
           "], \"cover\": {\"forest\": \"a\", \"marsh\": \"a\", \"town\": \"a\", \"military\": \"a\", \"road\": \"a\", \"water\": \"a\"},"
           " \"crops\": {" + crops + "}}";
}

std::string AllCrops(const std::string& layer) {
    std::string s;
    for (const CropDef& c : Dressing().crops) {
        if (!s.empty()) s += ", ";
        s += "\"" + c.id + "\": {\"states\": [{\"layer\": \"" + layer + "\"}]}";
    }
    return s;
}

}  // namespace

SC_TEST("ground layers: the rules load from the data, and every cover and crop has a layer") {
    const GroundLayerRules& r = Layers();
    SC_EXPECT(!r.layers.empty());
    SC_EXPECT(r.layers.size() <= static_cast<std::size_t>(kMaxGroundLayers));
    for (int k = 0; k < static_cast<int>(Cover::Count); ++k) {
        const int layer = r.cover_layer[static_cast<std::size_t>(k)];
        SC_EXPECT(layer >= 0 && static_cast<std::size_t>(layer) < r.layers.size());
    }
    SC_EXPECT(r.calendar.size() == Dressing().crops.size());
    SC_EXPECT(r.layers[static_cast<std::size_t>(r.LayerOnDay(Cover::Forest, 0, 0, kDefaultGroundDay))].id == "forest_floor");
    for (const GroundLayerDef& d : r.layers) {
        SC_EXPECT(d.tile_m >= 0.25 && d.tile_m <= 64.0);
        // Whole repeats in the material's square, so the textures run on unbroken across its edges.
        const double repeats = kGroundTilePeriodM / d.tile_m;
        SC_EXPECT_NEAR(repeats, std::round(repeats), 1e-9);
    }
    SC_EXPECT(r.layers[static_cast<std::size_t>(r.Index("ploughed"))].rows);
    SC_EXPECT(!r.layers[static_cast<std::size_t>(r.Index("meadow"))].rows);
    // The ploughland's surface varies (plot lab p01): damp and dry patches, and its repeat broken.
    const GroundLayerDef& pl = r.layers[static_cast<std::size_t>(r.Index("ploughed"))];
    SC_EXPECT(pl.patch > 0.0 && pl.patch <= 0.5 && pl.break_up > 0.0 && pl.break_up <= 1.0);
    // Its furrows drawn procedurally, a mouldboard's slice (30-40 cm) and deeper than the drill rows of the sown ground.
    const GroundLayerDef& so = r.layers[static_cast<std::size_t>(r.Index("sown"))];
    SC_EXPECT(pl.furrow_m >= 0.3 && pl.furrow_m <= 0.4);
    SC_EXPECT(so.furrow_m > 0.0 && so.furrow_m < pl.furrow_m && so.furrow_depth_m < pl.furrow_depth_m);
}

SC_TEST("ground layers: the loader refuses a layer twice, an unknown layer, a crop left out, too many layers and a repeat that breaks") {
    GroundLayerRules r;
    std::string e;
    SC_EXPECT(LoadGroundLayers(Rules("{\"id\": \"a\"}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(r.layers.size() == 1);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\"}, {\"id\": \"a\"}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(e.find("twice") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\"}", AllCrops("b")), Dressing(), r, &e));
    SC_EXPECT(e.find("no layer \"b\"") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\"}", "\"wheat\": {\"states\": [{\"layer\": \"a\"}]}"), Dressing(), r, &e));
    SC_EXPECT(e.find("crops: no layers for the crop") != std::string::npos);
    std::string many;
    for (int i = 0; i <= kMaxGroundLayers; ++i) many += std::string(i == 0 ? "" : ", ") + "{\"id\": \"l" + std::to_string(i) + "\"}";
    SC_EXPECT(!LoadGroundLayers(Rules(many, AllCrops("l0")), Dressing(), r, &e));
    SC_EXPECT(e.find("more than") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"tile_m\": 0.1}", AllCrops("a")), Dressing(), r, &e));
    // 1.75 m (a scan's own size) leaves 342.9 repeats in 600 m, a seam every 600 m; 1.875 m fits 320.
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"tile_m\": 1.75}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(e.find("does not divide 600 m") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"patch\": 0.8}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(e.find("patch") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"break_up\": -1}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"rows\": true, \"furrow_m\": 0.02}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(e.find("furrow_m") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"rows\": true, \"furrow_depth_m\": 0.5}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(!LoadGroundLayers(Rules("{\"id\": \"a\", \"furrow_m\": 0.3}", AllCrops("a")), Dressing(), r, &e));
    SC_EXPECT(e.find("rows false") != std::string::npos);
    GroundLayerRules fits;
    SC_EXPECT(LoadGroundLayers(Rules("{\"id\": \"a\", \"tile_m\": 1.875}", AllCrops("a")), Dressing(), fits, &e));
    SC_EXPECT_NEAR(fits.layers[0].tile_m, 1.875, 1e-12);
    // A refusal leaves the rules as they were.
    SC_EXPECT(r.layers.size() == 1 && r.layers[0].id == "a");
}

// The share of `fields` numbered fields of crop `crop` whose layer on `day` is the layer named `id`.
double CalendarShare(const GroundLayerRules& r, int crop, int day, const std::string& id) {
    int hit = 0;
    const int n = 4000;
    for (int k = 1; k <= n; ++k) {
        const std::uint64_t field = (static_cast<std::uint64_t>(Hash32(static_cast<std::uint32_t>(k))) << 32) | Hash32(static_cast<std::uint32_t>(k) ^ 0x9E3779B9u);
        hit += r.layers[static_cast<std::size_t>(r.LayerOnDay(Cover::Field, crop, field, day))].id == id ? 1 : 0;
    }
    return static_cast<double>(hit) / n;
}

int CropIndex(const std::string& id) {
    for (std::size_t i = 0; i < Dressing().crops.size(); ++i) {
        if (Dressing().crops[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

SC_TEST("ground layers: the crop calendar on 15 October is the patchwork of the photographs") {
    const GroundLayerRules& r = Layers();
    const int day = kDefaultGroundDay;
    const int wheat = CropIndex("wheat"), maize = CropIndex("maize"), sunflower = CropIndex("sunflower"), ploughed = CropIndex("ploughed"), pasture = CropIndex("pasture");
    SC_EXPECT(wheat >= 0 && maize >= 0 && sunflower >= 0 && ploughed >= 0 && pasture >= 0);
    // Every crop's state is one of its October layers.
    const auto october = [&](int crop, std::initializer_list<const char*> ids) {
        for (int k = 1; k <= 500; ++k) {
            const std::uint64_t field = (static_cast<std::uint64_t>(Hash32(static_cast<std::uint32_t>(k))) << 32) | Hash32(static_cast<std::uint32_t>(k) ^ 0x9E3779B9u);
            const std::string& id = r.layers[static_cast<std::size_t>(r.LayerOnDay(Cover::Field, crop, field, day))].id;
            bool ok = false;
            for (const char* want : ids) ok = ok || id == want;
            if (!ok) return false;
        }
        return true;
    };
    SC_EXPECT(october(wheat, {"stubble", "ploughed", "sown"}));
    SC_EXPECT(october(maize, {"dry_stalks", "maize_stubble", "ploughed"}));
    SC_EXPECT(october(sunflower, {"dry_stalks", "ploughed"}));
    SC_EXPECT(october(ploughed, {"ploughed", "sown"}));
    SC_EXPECT(october(pasture, {"meadow"}));
    // The open ground's classes (terrain roadmap L13 step 1): hay mown short wears the meadow's layer.
    const int hay = CropIndex("hay"), tall = CropIndex("tall_grass");
    SC_EXPECT(hay >= 0 && tall >= 0);
    SC_EXPECT(october(hay, {"meadow"}));
    SC_EXPECT(october(tall, {"tall_grass"}));
    // The research (T11): maize mostly in by mid-October (87 percent by the 16th), wheat stubble mostly ploughed under.
    const double maize_standing = CalendarShare(r, maize, day, "dry_stalks");
    SC_EXPECT(maize_standing > 0.05 && maize_standing < 0.25);
    SC_EXPECT(CalendarShare(r, wheat, day, "ploughed") > 0.6);
    SC_EXPECT(CalendarShare(r, wheat, day, "stubble") < 0.3);
    SC_EXPECT(CalendarShare(r, ploughed, day, "sown") > 0.1);
    std::printf("    15 October: %.0f%% of maize still standing, %.0f%% of wheat ground ploughed, %.0f%% sown\n", 100.0 * maize_standing,
                100.0 * CalendarShare(r, wheat, day, "ploughed"), 100.0 * CalendarShare(r, ploughed, day, "sown"));
}

SC_TEST("ground layers: a field's state never goes backwards through the year, and the year's start is the first state") {
    const GroundLayerRules& r = Layers();
    for (std::size_t crop = 0; crop < r.calendar.size(); ++crop) {
        const std::vector<GroundLayerRules::CropState>& states = r.calendar[crop];
        for (int k = 1; k <= 300; ++k) {
            const std::uint64_t field = (static_cast<std::uint64_t>(Hash32(static_cast<std::uint32_t>(k))) << 32) | Hash32(static_cast<std::uint32_t>(k) ^ 0x9E3779B9u);
            SC_EXPECT(r.LayerOnDay(Cover::Field, static_cast<int>(crop), field, 1) == states[0].layer);
            int last_state = 0;
            for (int day = 1; day <= 366; ++day) {
                int state = 0;  // the state in force: the last whose own day has come
                for (std::size_t i = 1; i < states.size(); ++i) {
                    if (r.OwnDay(states[i], static_cast<int>(i), field) <= day) state = static_cast<int>(i);
                }
                SC_EXPECT(state >= last_state);
                SC_EXPECT(r.LayerOnDay(Cover::Field, static_cast<int>(crop), field, day) == states[static_cast<std::size_t>(state)].layer);
                last_state = state;
            }
            // Each state is entered inside its window.
            for (std::size_t i = 1; i < states.size(); ++i) {
                const int own = r.OwnDay(states[i], static_cast<int>(i), field);
                SC_EXPECT(own >= states[i].from_day && own <= states[i].to_day);
            }
        }
    }
}

SC_TEST("ground layers: the calendar's loader refuses overlapping windows, a state without a window and a window off the year") {
    GroundLayerRules r;
    std::string e;
    const std::string layers = "{\"id\": \"a\"}, {\"id\": \"b\"}";
    const auto crops = [&](const std::string& states) {
        std::string s;
        for (const CropDef& c : Dressing().crops) s += std::string(s.empty() ? "" : ", ") + "\"" + c.id + "\": {\"states\": [" + states + "]}";
        return s;
    };
    SC_EXPECT(LoadGroundLayers(Rules(layers, crops("{\"layer\": \"a\"}, {\"layer\": \"b\", \"from_day\": 10, \"to_day\": 20}")), Dressing(), r, &e));
    SC_EXPECT(!LoadGroundLayers(Rules(layers, crops("{\"layer\": \"a\"}, {\"layer\": \"b\", \"from_day\": 10, \"to_day\": 20}, {\"layer\": \"a\", \"from_day\": 20, \"to_day\": 30}")), Dressing(), r, &e));
    SC_EXPECT(e.find("overlaps") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules(layers, crops("{\"layer\": \"a\"}, {\"layer\": \"b\"}")), Dressing(), r, &e));
    SC_EXPECT(e.find("needs a from_day") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules(layers, crops("{\"layer\": \"a\"}, {\"layer\": \"b\", \"from_day\": 300, \"to_day\": 400}")), Dressing(), r, &e));
    SC_EXPECT(e.find("1..366") != std::string::npos);
    SC_EXPECT(!LoadGroundLayers(Rules(layers, crops("")), Dressing(), r, &e));
    SC_EXPECT(e.find("no \"states\"") != std::string::npos);
}

SC_TEST("ground layers: the furrows' heading as a texel, half a turn round to the same furrows") {
    SC_EXPECT(HeadingTexel(0.0) == 0);
    SC_EXPECT(HeadingTexel(0.5 * kPi) == 128);
    SC_EXPECT(HeadingTexel(kPi - 1e-9) == 0);
    SC_EXPECT(HeadingTexel(kPi) == 0);
    SC_EXPECT(HeadingTexel(-0.25 * kPi) == 192);
    SC_EXPECT(HeadingTexel(0.25 * kPi + kPi) == 64);
}

SC_TEST("ground layers: a field runs along its furrows' heading, and its width across them") {
    // Walking 300 m both ways along the heading stays in the same field (1.2-2 km long) more often than 300 m both ways
    // across it (700-1000 m wide). The ground material turns the furrows' textures by this heading.
    FieldGrid grid;
    grid.seed = 0x5EEDu;
    int along = 0, across = 0, n = 0;
    for (int i = 0; i < 40; ++i) {
        for (int j = 0; j < 40; ++j) {
            const double e = 137.0 + i * 977.0, nn = -211.0 + j * 1013.0;
            const double h = FieldHeading(grid, e, nn);
            const double de = std::sin(h), dn = std::cos(h);
            const std::uint64_t p = FieldParcel(grid, e, nn);
            along += FieldParcel(grid, e + 300.0 * de, nn + 300.0 * dn) == p && FieldParcel(grid, e - 300.0 * de, nn - 300.0 * dn) == p;
            across += FieldParcel(grid, e + 300.0 * dn, nn - 300.0 * de) == p && FieldParcel(grid, e - 300.0 * dn, nn + 300.0 * de) == p;
            ++n;
        }
    }
    std::printf("    along %d of %d, across %d\n", along, n, across);
    SC_EXPECT(along > n * 4 / 10);
    SC_EXPECT(along > across + n / 6);
}

SC_TEST("ground layers: the mask carries each cell's layer, its furrows' heading and its field's own shade") {
    std::string e;
    std::shared_ptr<const MapData> map = LoadMapCached(kData, "maps/kesmark_range.json", &e);
    SC_EXPECT(map != nullptr);
    if (!map) {
        std::printf("    %s\n", e.c_str());
        return;
    }
    const CoverRaster cover = BakeCover(*map, Dressing());
    SC_EXPECT(!cover.grids.empty());
    const GroundLayerRules& r = Layers();
    for (const CoverGrid& g : cover.grids) {
        const GroundMask m = BakeGroundMask(g, Dressing(), r, kDefaultGroundDay);
        SC_EXPECT(m.cols == g.cols && m.rows == g.rows);
        SC_EXPECT(m.texels.size() == static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows) * 4);
        SC_EXPECT(m.id == g.id);
        int bad = 0, fields = 0, rows = 0;
        for (int row = 0; row < g.rows; row += 7) {
            for (int c = 0; c < g.cols; c += 7) {
                const std::size_t i = g.Index(c, row);
                const Cover k = static_cast<Cover>(g.cover[i]);
                const std::uint8_t* t = m.At(c, row);
                const int layer = r.LayerOnDay(k, g.crop[i], k == Cover::Field ? FieldParcel(g.fields, g.CentreEast(c), g.CentreNorth(row)) : 0, kDefaultGroundDay);
                bad += t[0] != layer;
                if (k == Cover::Field) {
                    ++fields;
                    const double ce = g.CentreEast(c), cn = g.CentreNorth(row);
                    bad += t[1] != HeadingTexel(FieldHeading(g.fields, ce, cn));
                    bad += t[3] != (r.layers[static_cast<std::size_t>(layer)].rows ? 255 : 128);
                    bad += (t[2] >= 128) != (g.strips[i] != 0);
                    rows += t[3] == 255;
                } else {
                    bad += t[1] != 0 || t[2] != 64 || t[3] != 0;
                }
            }
        }
        std::printf("    %s: %d x %d cells, %d fields sampled, %d with rows\n", g.id.c_str(), g.cols, g.rows, fields, rows);
        SC_EXPECT(bad == 0);
        SC_EXPECT(fields > 0);
    }
    // One field, one shade: two cells of the same parcel carry the same B; the bake is the same twice.
    const CoverGrid& g = cover.grids.back();
    const GroundMask a = BakeGroundMask(g, Dressing(), r, 180), b = BakeGroundMask(g, Dressing(), r, 180);
    SC_EXPECT(a.texels == b.texels);
    int same = 0, pairs = 0;
    for (int row = 0; row + 1 < g.rows && pairs < 2000; row += 3) {
        for (int c = 0; c + 1 < g.cols && pairs < 2000; c += 3) {
            if (g.cover[g.Index(c, row)] != static_cast<std::uint8_t>(Cover::Field) || g.cover[g.Index(c + 1, row)] != static_cast<std::uint8_t>(Cover::Field)) continue;
            if (FieldParcel(g.fields, g.CentreEast(c), g.CentreNorth(row)) !=
                FieldParcel(g.fields, g.CentreEast(c + 1), g.CentreNorth(row))) {
                continue;
            }
            ++pairs;
            same += a.At(c, row)[2] == a.At(c + 1, row)[2];
        }
    }
    SC_EXPECT(pairs > 100);
    SC_EXPECT(same == pairs);
}

SC_TEST("far cover: the country's land cover over the far ground at 250 m, its fields the map's own fields past the map proper") {
    std::string e;
    const std::shared_ptr<const MapData> map = LoadMapCached(kData, "maps/kesmark_range.json", &e);
    const std::shared_ptr<const CountryMap> country = LoadCountryMap(kData, "maps/pannonia.json", &e);
    SC_EXPECT(map != nullptr && country != nullptr);
    if (!map || !country) return;
    const auto t0 = std::chrono::steady_clock::now();
    MapDressing gardens;
    const auto local = CountryGardens(*map, Dressing(), &gardens);
    SC_EXPECT(!gardens.trees.empty());
    const auto drives = ServiceDrives(*map, nullptr);
    std::set<std::string> connected_sites;
    for (const auto& drive : drives) {
        SC_EXPECT(connected_sites.insert(drive.id).second);
        SC_EXPECT(drive.points.size()>=2);
        for (std::size_t i=1; i<drive.points.size(); ++i) {
            const auto& a=drive.points[i-1];
            const auto& b=drive.points[i];
            SC_EXPECT(!map->WaterAt(b.x,b.y));
            SC_EXPECT(std::abs(a.z-b.z)<=.09*std::hypot(b.x-a.x,b.y-a.y)+1e-8);
        }
    }
    for (const auto& site:map->Def().sites) {
        if (site.kind=="station" || site.kind=="factory")
            SC_EXPECT(connected_sites.count("drive_"+site.id)==1);
    }
    const auto trees = TownTrees(*map, nullptr, drives);
    std::printf("    %zu street and garden trees before entrance exclusions\n", trees.size());
    SC_EXPECT(trees.size()>5000);
    mapgeo::SegmentIndex paved(64);
    for (const auto& line : map->Layout().strips) {
        if (line.surface==MapSurface::Water) continue;
        std::vector<MapPoint> path;
        for (const auto& p : line.points) path.push_back({p.x,p.y});
        paved.Add(path,.5*line.width_m);
    }
    for (const auto& t : trees) {
        SC_EXPECT(!map->WaterAt(t.east_m,t.north_m));
        SC_EXPECT(!paved.Near(t.east_m,t.north_m,3.5));
    }
    const auto report_missing = [](const auto& towns, const auto& connected) {
        for (const auto& s : towns) {
            if (!connected.count(s.id)) std::printf("    no side lanes at %s (%s)\n", s.id.c_str(), s.kind.c_str());
        }
    };
    std::set<std::string> places;
    double lane_m = 0;
    for (const auto& lane : map->Layout().strips) {
        if (lane.id.rfind("street_",0)!=0) continue;
        places.insert(lane.id.substr(7,lane.id.rfind('_')-7));
        SC_EXPECT(lane.points.size() >= 2);
        for (std::size_t k = 0; k < lane.points.size(); ++k) {
            const auto& p = lane.points[k];
            SC_EXPECT(std::abs(p.z - map->GroundHeight(p.x, p.y) - 0.25) < 1e-6);
            SC_EXPECT(!map->WaterAt(p.x,p.y));
            if (k) lane_m += std::hypot(p.x - lane.points[k-1].x, p.y - lane.points[k-1].y);
        }
    }
    std::printf("    %.1f km of lanes through %zu settlements\n", lane_m / 1000.0, places.size());
    report_missing(map->Def().settlements, places);
    report_missing(map->Def().detail_settlements, places);
    SC_EXPECT(places.size() > 50 && lane_m > 500000 && lane_m < 3500000);

    for (const auto& t : gardens.trees) {
        SC_EXPECT(local.At(t.east_m, t.north_m) == Cover::Field);
        SC_EXPECT(Dressing().crops[local.CropAt(t.east_m, t.north_m)].id == "pasture");
    }
    const CoverGrid far = CountrySurface(*map, *country, Dressing());
    int high_cells = 0;
    for (int row = 0; row < far.rows; row += 4) {
        for (int col = 0; col < far.cols; col += 4) {
            const auto i = far.Index(col, row);
            if (far.cover[i] != static_cast<std::uint8_t>(Cover::Field)) continue;
            if (map->GroundHeight(far.CentreEast(col), far.CentreNorth(row)) < 950.0) continue;
            SC_EXPECT(Dressing().crops[far.crop[i]].id == "tall_grass");
            ++high_cells;
        }
    }
    SC_EXPECT(high_cells > 100);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    SC_EXPECT(far.id == "far");
    SC_EXPECT(far.cols == 1440 && far.rows == 1440 && far.cell_m == 250.0);
    SC_EXPECT(far.cover.size() == static_cast<std::size_t>(far.cols) * static_cast<std::size_t>(far.rows));
    std::size_t by_cover[static_cast<std::size_t>(Cover::Count)] = {};
    for (const std::uint8_t c : far.cover) ++by_cover[c];
    std::printf("    the far cover in %.0f ms: %zu field, %zu forest, %zu marsh, %zu town, %zu water cells\n", ms,
                by_cover[static_cast<std::size_t>(Cover::Field)], by_cover[static_cast<std::size_t>(Cover::Forest)],
                by_cover[static_cast<std::size_t>(Cover::Marsh)], by_cover[static_cast<std::size_t>(Cover::Town)],
                by_cover[static_cast<std::size_t>(Cover::Water)]);
    // Open land is most of the country, and the country has woods, towns and water too.
    SC_EXPECT(by_cover[static_cast<std::size_t>(Cover::Field)] > far.cover.size() / 2);
    SC_EXPECT(by_cover[static_cast<std::size_t>(Cover::Forest)] > 0 && by_cover[static_cast<std::size_t>(Cover::Town)] > 0);
    // The fields are the map's fields: the crop at a field cell is the crop of the same field in the map proper's own cover.
    const CoverRaster raster = BakeCover(*map, Dressing());
    const CoverGrid& proper = raster.grids.back();
    int same_field = 0, same_crop = 0, looked = 0;
    for (int r = 0; r < proper.rows && looked < 4000; r += 17) {
        for (int c = 0; c < proper.cols && looked < 4000; c += 17) {
            const double ce = proper.CentreEast(c), cn = proper.CentreNorth(r);
            const std::size_t fi = far.IndexAt(ce, cn);
            // The far cell's crop is its centre's field: compare at the far cell's own centre against the map proper's cell there.
            const double fe = far.CentreEast(static_cast<int>(std::floor((ce - far.west_m) / far.cell_m))), fn = far.CentreNorth(static_cast<int>(std::floor((cn - far.south_m) / far.cell_m)));
            const std::size_t pc = proper.IndexAt(fe, fn);
            if (proper.cover[pc] != static_cast<std::uint8_t>(Cover::Field) || far.cover[fi] != static_cast<std::uint8_t>(Cover::Field)) continue;
            ++looked;
            same_field += FieldAt(far.fields, fe, fn).id == FieldAt(proper.fields, fe, fn).id ? 1 : 0;
            same_crop += far.crop[fi] == proper.crop[pc] ? 1 : 0;
        }
    }
    std::printf("    the far cover against the map proper: %d of %d fields, %d crops the same\n", same_field, looked, same_crop);
    SC_EXPECT(looked > 500);
    SC_EXPECT(same_field == looked);  // one field grid near and far
    // The map proper's 25 m cell round the far cell's centre can lie across a field's edge from it: nearly all, not all.
    SC_EXPECT(same_crop * 100 >= looked * 95);
    // A mask baked from it is the same twice (every client).
    const GroundMask a = BakeGroundMask(far, Dressing(), Layers(), 288), b = BakeGroundMask(far, Dressing(), Layers(), 288);
    SC_EXPECT(a.texels == b.texels && a.cols == far.cols);
}

SC_TEST("realism: gardens, woodland and wet margins trace their own footprints across grid boundaries") {
    CoverGrid g;
    g.cols = g.rows = 40;
    g.cell_m = 20.0;
    g.west_m = g.south_m = -400.0;
    MapLayout layout;
    MapStrip river;
    river.surface = MapSurface::Water;
    river.width_m = 22.0;
    river.points = {{-800.0, 0.0, 0.0}, {800.0, 0.0, 0.0}};
    layout.strips.push_back(river);
    MapBox box;
    box.north_m = 150;
    layout.boxes.push_back(box);
    box.north_m = -150;
    box.part = MapPart::Canopy;
    box.width_m = 90;
    box.length_m = 140;
    layout.boxes.push_back(box);
    MapGrid grid;
    const auto a = LandscapeMask(g, layout, grid, grid, nullptr, MapDef{});
    SC_EXPECT(a.cols == 80 && a.rows == 80 && a.cell_m == 10.0);
    SC_EXPECT(a.At(0, 40)[1] == 255 && a.At(79, 39)[1] == 255);
    SC_EXPECT(a.At(40, 41)[1] > a.At(40, 43)[1] && a.At(40, 46)[1] == 0);
    SC_EXPECT(a.At(40, 55)[2] == 255 && a.At(40, 55)[0] == 0);
    SC_EXPECT(a.At(40, 25)[0] == 255 && a.At(40, 25)[2] == 0);
    g.west_m = 0;
    const auto b = LandscapeMask(g, layout, grid, grid, nullptr, MapDef{});
    for (int row = 0; row < a.rows; ++row) {
        SC_EXPECT(std::equal(a.At(40, row), a.At(40, row) + 40 * 4, b.At(0, row)));
    }
}

SC_TEST("realism: regional weights follow sea-level heights across the fine and outer grids") {
    CoverGrid g;
    g.id = "far";
    g.cell_m = 250;
    g.cols = g.rows = 2;
    g.west_m = g.south_m = 0;
    MapGrid inner;
    inner.cols = inner.rows = 2;
    inner.spacing_m = 250.0;
    inner.values = {500.0, 500.0, 1500.0, 1500.0};
    MapGrid outer = inner;
    outer.spacing_m = 500.0;
    outer.values = {2000.0, 2000.0, 2000.0, 2000.0};
    const auto mask = LandscapeMask(g, MapLayout{}, inner, outer, nullptr, MapDef{});
    SC_EXPECT(mask.cols == 6 && mask.rows == 6);
    SC_EXPECT(std::abs(mask.cell_m * mask.cols - 500.0) < 1e-6);
    SC_EXPECT(mask.At(0, 0)[3] < mask.At(0, 1)[3] && mask.At(0, 1)[3] < mask.At(0, 2)[3]);
    SC_EXPECT(mask.At(0, 1)[3] == 85 && mask.At(3, 1)[3] == 170 && mask.At(0, 3)[3] == 170);
}

SC_TEST("rivers: wet margins follow bends, preserve stage and lock the bank at a quay") {
    MapStrip stream;
    stream.id="arm";
    stream.surface=MapSurface::Water;
    stream.width_m=62.;
    stream.points={{0.,0.,122.},{0.,0.,122.},{0.,140.,119.},{60.,205.,118.},{60.,290.,118.}};
    const auto ground=[](double,double){return 122.5;};
    const auto fixed=[](double,double north){return north>30. && north<82.;};
    for (bool regional:{false,true}) {
        double last=123.;
        int count=0,protectedRows=0;
        bool changed=false;
        SampleReach(stream,regional,ground,fixed,[&](const ReachRow& r){
            const auto& mid=r.water[2];
            SC_EXPECT(r.margins);
            SC_EXPECT(mid.level_m<=last+1.e-8);
            SC_EXPECT(std::abs(std::hypot(r.flow_e,r.flow_n)-1.)<1.e-8);
            last=mid.level_m;
            double prev=-100.;
            for (const auto& v:r.water) {
                SC_EXPECT(v.level_m==mid.level_m && v.response>=0. && v.response<=1.);
                const double across=(v.east_m-mid.east_m)*r.flow_n-(v.north_m-mid.north_m)*r.flow_e;
                SC_EXPECT(across>prev);
                prev=across;
            }
            SC_EXPECT(r.water[0].response==0. && r.water[4].response==0. && mid.response>0.);
            SC_EXPECT(r.left[2].level_m<last && r.right[0].level_m<last);
            SC_EXPECT(r.left[0].level_m<122.5 && r.right[2].level_m<122.5);
            if (mid.north_m<110.) {
                if (fixed(0.,mid.north_m)) {
                    ++protectedRows;
                    SC_EXPECT(std::abs(r.water[0].east_m+31.)<1.e-8);
                    SC_EXPECT(std::abs(r.water[4].east_m-31.)<1.e-8);
                } else changed|=std::abs(r.water[0].east_m+31.)>.001;
            }
            ++count;
        });
        SC_EXPECT(count>6 && protectedRows>0 && changed && last==118.);
    }
    stream.id="pond_9";
    SampleReach(stream,false,ground,fixed,[](const ReachRow& r){
        SC_EXPECT(!r.margins);
        for (const auto& p:r.water) SC_EXPECT(p.response==0.);
    });
}

SC_TEST("rivers: sloping levees keep their waterline and stop short of developed strips") {
    MapStrip river;
    river.id="levee";
    river.surface=MapSurface::Water;
    river.width_m=64.;
    river.points={{0.,-60.,100.},{0.,60.,100.}};
    MapStrip road=river;
    road.id="lane";
    road.surface=MapSurface::Track;
    road.width_m=6.;
    road.points={{43.,-70.,98.},{43.,70.,98.}};
    ChannelMouths open,developed;
    open.Add(river);
    developed.Add(river);
    developed.Add(road);
    const auto rows=[&](const ChannelMouths* index,bool fixed) {
        std::vector<ReachRow> result;
        SampleReach(river,false,[](double,double){return 98.;},[&](double,double){return fixed;},
                    [&](const ReachRow& row){ result.push_back(row); },index);
        return result;
    };
    const auto base=rows(nullptr,false),soft=rows(&open,false),lane=rows(&developed,false),pier=rows(&open,true);
    SC_EXPECT(!base.empty() && base.size()==soft.size() && base.size()==lane.size() && base.size()==pier.size());
    for (std::size_t i=0;i<soft.size();++i) {
        SC_EXPECT(soft[i].right[2].edge_m>base[i].right[2].edge_m);
        SC_EXPECT(soft[i].right[2].edge_m<=base[i].right[2].edge_m+7.5);
        SC_EXPECT(soft[i].water[4].east_m==base[i].water[4].east_m);
        SC_EXPECT(soft[i].right[1].edge_m==base[i].right[1].edge_m);
        SC_EXPECT(lane[i].right[2].edge_m==base[i].right[2].edge_m);
        SC_EXPECT(lane[i].left[0].edge_m==soft[i].left[0].edge_m);
        SC_EXPECT(pier[i].right[2].edge_m==2.2);
    }
}

SC_TEST("rivers: banks taper below stage at confluences and stay intact on the opposite bank") {
    MapStrip mainStem;
    mainStem.id="trunk";
    mainStem.surface=MapSurface::Water;
    mainStem.width_m=110.;
    mainStem.points={{0.,-144.,100.},{0.,0.,100.},{0.,144.,100.}};
    MapStrip feeder=mainStem;
    feeder.id="arm";
    feeder.width_m=26.;
    feeder.points={{180.,0.,101.},{0.,0.,100.}};
    ChannelMouths channels;
    channels.Add(mainStem);
    channels.Add(feeder);
    const auto ground=[](double,double){return 101.5;};
    const auto fixed=[](double,double){return false;};
    for (bool regional:{false,true}) {
        bool mouth=false,end=false;
        SampleReach(mainStem,regional,ground,fixed,[&](const ReachRow& r) {
            SC_EXPECT(r.left[1].level_m>100.);
            SC_EXPECT(r.water[2].level_m==100.);
            if (std::abs(r.water[2].north_m)<1.) {
                for (const auto& v:r.right) SC_EXPECT(v.level_m<100.);
                mouth=true;
            } else if (std::abs(r.water[2].north_m)>75.) SC_EXPECT(r.right[1].level_m>100.);
        },&channels);
        SampleReach(feeder,regional,ground,fixed,[&](const ReachRow& r) {
            if (r.water[2].east_m>=40.) return;
            for (const auto& v:r.left) SC_EXPECT(v.level_m<r.water[2].level_m);
            for (const auto& v:r.right) SC_EXPECT(v.level_m<r.water[2].level_m);
            end=true;
        },&channels);
        SC_EXPECT(mouth && end);
    }
}

SC_TEST("rivers: both banks advance through the Rava bridge turn without folding back") {
    MapStrip line;
    line.id="rava";
    line.surface=MapSurface::Water;
    line.width_m=90.;
    line.points={{12600.,-4700.,110.},{12000.,-6000.,108.},{13400.,-7800.,105.}};
    for (bool regional:{false,true}) {
        ReachRow previous{};
        bool bridge=false;
        SampleReach(line,regional,[](double,double){return 109.;},[](double,double){return true;},
            [&](const ReachRow& row) {
                const auto& mid=row.water[2];
                if (std::hypot(mid.east_m-12000.,mid.north_m+6000.)<.001) {
                    bridge=true;
                    SC_EXPECT(std::abs(mid.level_m-108.)<.001);
                }
                if (previous.margins) {
                    const auto advance=[&](const ReachVertex& a,const ReachVertex& b) {
                        const double x=b.east_m-a.east_m, y=b.north_m-a.north_m;
                        SC_EXPECT(x*previous.flow_e+y*previous.flow_n>0.);
                        SC_EXPECT(x*row.flow_e+y*row.flow_n>0.);
                    };
                    for (int k=0;k<3;++k) {
                        advance(previous.left[k],row.left[k]);
                        advance(previous.right[k],row.right[k]);
                    }
                    for (int k=0;k<5;++k) advance(previous.water[k],row.water[k]);
                }
                previous=row;
            });
        SC_EXPECT(bridge);
    }
}

SC_TEST("works: production bays clear their neighbours, chimney, access gates and loading spur") {
    for (const char* site:{"kesmark_sugar","csepely_works","place_kamenec_factory","place_kralovo_factory",
                          "place_starov_factory","place_zelezna_factory","place_novy_most_factory"}) {
        const auto works=WorksFor(site);
        const auto along=[](const WorksHall& b){return .5*(b.cross ? b.width : b.length);};
        const auto across=[](const WorksHall& b){return .5*(b.cross ? b.length : b.width);};
        SC_EXPECT(works.halls.size()>=5);
        for (const auto& b:works.halls) {
            const double x=along(b),y=across(b);
            SC_EXPECT(b.f-x>-156. && b.f+x<123. && b.r+y<114. && std::abs(b.r)>y+5.);
            SC_EXPECT(std::abs(b.f-works.stack_f)>x+3. || std::abs(b.r-works.stack_r)>y+3.);
            SC_EXPECT(std::abs(b.f-works.spur_f)>x+5. ||
                b.r-y>std::max(0.,works.spur_end)+5. || b.r+y<std::min(0.,works.spur_end)-5.);
            for (const auto& c:works.halls) if (&b!=&c)
                SC_EXPECT(std::abs(b.f-c.f)>x+along(c)+2. || std::abs(b.r-c.r)>y+across(c)+2.);
        }
    }
}
