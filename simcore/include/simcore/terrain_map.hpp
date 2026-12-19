// simcore/terrain_map.hpp — a generated map: the ground, its towns, woods, roads and military sites, built from a map
// file (data/maps/<id>.json) the same way on every machine.
//
// The sim and the picture share it: the sim's line of sight runs over the same baked heights the game draws, and the
// woods' and buildings' heights are kept as an obstacle grid for the propagation work still to come (roadmap E9). The
// detail is deliberately the least that reads from a vehicle or an aircraft: every house, wood block, revetment and
// runway is one box.
//
// Frames. The map is laid out in its own ENU frame (its "origin", normally the theatre's), east and north in metres
// on the tangent plane, heights above sea level. A scenario plays in its own frame; MapTerrain looks the map up from
// the scenario's east and north through the Earth-centred frame, and MapFrameLink turns a point of the map (its east,
// north and height) into the scenario's ENU, which bends the ground away with the Earth's curvature: 150 km out it
// lies 1.8 km below the scenario's horizontal plane, which is where the sim's aircraft fly over it.
//
// Ground beyond the map ("far_km") is drawn coarser and carries only what the file lists there by name (towns, sites,
// roads) and scattered woods, so aircraft coming in from the borders fly over land, not off an edge. A district of a
// country names the country's file as its "far_ground": beyond the map proper the ground is then the country's (its
// ranges, gorges, lakes and rivers), so what stands there, what the sim sees and what the game draws are one ground.
//
// One ground (roadmap R5). The ground is a few lattices, finest first (MapData::DrawnLevels: the map proper, the far
// ground, the country's 1 km grid, the 4 km land beyond it), and each is sampled on the triangles the game draws (each
// cell split along its (c+1, r)-(c, r+1) diagonal: MapGrid::SampleTri, Unreal's SimMapActor), so a height the sim
// takes is a height on the drawn mesh. The game places every vertex by MapFrameLink::GroundPoint (the point of the
// scenario's frame straight under the map's east and north, at the height), the vertical the sim uses (geo.hpp
// GroundPointInFrame). DrawnGroundAgrees checks the two.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "simcore/clutter.hpp"
#include "simcore/console_data.hpp"
#include "simcore/crew_data.hpp"
#include "simcore/farm_fields.hpp"
#include "simcore/geo.hpp"
#include "simcore/json.hpp"
#include "simcore/noise.hpp"
#include "simcore/terrain.hpp"
#include "simcore/scenery/works_plan.hpp"
#include "simcore/vec3.hpp"

namespace simcore {

// ---------------------------------------------------------------------------------------------- the map file

struct MapPoint {
    double east_m = 0.0;
    double north_m = 0.0;
};

struct MapLineDef {
    std::string id;
    std::string name;
    std::string line_class;  // road: main, secondary, track; "rail"; "river"
    double width_m = 6.0;
    std::vector<MapPoint> points;
    // Optional river stage at each vertex in metres above sea level, upstream first.
    std::vector<double> stage_m{};
    struct Bounds { double west, south, east, north; };
    std::vector<Bounds> reaches{};

    void IndexReaches() {
        reaches.clear();
        if (stage_m.empty()) return;
        for (std::size_t i = 0; i + 1 < points.size(); i += 16) {
            Bounds b{points[i].east_m, points[i].north_m, points[i].east_m, points[i].north_m};
            for (std::size_t j = i + 1; j < points.size() && j <= i + 16; ++j) {
                b.west = std::min(b.west, points[j].east_m);
                b.east = std::max(b.east, points[j].east_m);
                b.south = std::min(b.south, points[j].north_m);
                b.north = std::max(b.north, points[j].north_m);
            }
            reaches.push_back(b);
        }
    }

    // Returns the distance and interpolated water level on the nearest reach.
    bool StageAt(double e, double n, double& distance, double& level, double* grade = nullptr) const {
        bool found = false;
        for (std::size_t k = 0; k < reaches.size(); ++k) {
            const Bounds& b = reaches[k];
            if (e < b.west - distance || e > b.east + distance || n < b.south - distance || n > b.north + distance) continue;
            for (std::size_t i = 16 * k + 1; i < points.size() && i <= 16 * (k + 1); ++i) {
                const auto& a = points[i - 1];
                const double x = points[i].east_m - a.east_m, y = points[i].north_m - a.north_m;
                const double u = e - a.east_m, v = n - a.north_m;
                const double t = std::clamp((u * x + v * y) / std::max(1e-8, x * x + y * y), 0.0, 1.0);
                const double dx = u - t * x, dy = v - t * y;
                if (dx * dx + dy * dy >= distance * distance) continue;
                found = true;
                distance = std::sqrt(dx * dx + dy * dy);
                level = stage_m[i - 1] + t * (stage_m[i] - stage_m[i - 1]);
                if (grade) {
                    // The triangles at a cascade also straddle the next reach.
                    *grade = 0.0;
                    for (std::size_t j = i > 1 ? i - 1 : i; j < points.size() && j <= i + 1; ++j) {
                        const double length = std::hypot(points[j].east_m - points[j - 1].east_m, points[j].north_m - points[j - 1].north_m);
                        *grade = std::max(*grade, (stage_m[j - 1] - stage_m[j]) / std::max(1.0, length));
                    }
                }
            }
        }
        return found;
    }
};

struct MapHillDef {
    std::string id;
    MapPoint centre;
    double radius_m = 1000.0;
    double height_m = 0.0;
};

struct MapReliefDef {
    double wavelength_m = 1000.0;
    double amplitude_m = 0.0;
};

// A range of hills along a line, its crest rising and falling into peaks and saddles; or, as a valley, the trough a
// river has cut through the hills along it (docs/COUNTRY_MAP.md).
struct MapRidgeDef {
    std::string id;
    std::vector<MapPoint> points;
    double half_width_m = 5000.0;
    double height_m = 0.0;  // a ridge's crest above its foot; a valley's floor below its shoulders
};

// Hill country (roadmap L11, docs/scenery/TERRAIN_ROADMAP.md A.5; the look target's K1, docs/scenery/LOOK_TARGET.md): a
// region of the map whose ground rolls in hills, its forms `relief_m` from the lowest ground to the highest at full
// weight. The weight rises from nothing at the outline to full `blend_m` inside it (by an uneven line, so no outline
// shows), and where regions overlap the stronger wins, so rolling ground can ring hilly ground.
struct MapLandformRegionDef {
    std::string id;
    std::vector<MapPoint> points;  // its outline (closed by the loader into `ring`)
    std::vector<MapPoint> ring;    // the outline, first point repeated at the end
    double relief_m = 0.0;
    double blend_m = 4000.0;
};

// A brook the hill country's drainage made (roadmap L11, A.5 step 2): its line, smoothed off the bake's cells, from its
// head downstream to where it joins another brook or leaves the hills, with the area it drains at each point.
struct MapBrookDef {
    std::string id;
    std::vector<MapPoint> points;
    std::vector<double> area_m2;  // drained at each point
};

// The hill country as baked from its drainage (LandformBakeFor below): the height it adds to the ground on a grid, the
// area each cell drains, and its brooks. Shared by every map whose landform is the same (a district and its country).
struct LandformBake {
    double west_m = 0.0, south_m = 0.0, spacing_m = 50.0;
    int cols = 0, rows = 0;
    std::vector<float> height;  // added to the ground, m
    std::vector<float> area;    // drained through the cell, m^2
    std::vector<MapBrookDef> brooks;

    bool Empty() const { return cols < 2 || rows < 2; }
    // The height added at a point: bilinear between the cells; nothing outside the bake.
    double Height(double e, double n) const {
        if (Empty()) return 0.0;
        const double x = (e - west_m) / spacing_m, y = (n - south_m) / spacing_m;
        if (x < 0.0 || y < 0.0 || x > cols - 1 || y > rows - 1) return 0.0;
        const int c = std::min(cols - 2, static_cast<int>(x)), r = std::min(rows - 2, static_cast<int>(y));
        const double fx = x - c, fy = y - r;
        const std::size_t i = static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c);
        const std::size_t up = i + static_cast<std::size_t>(cols);
        const double a = height[i], b = height[i + 1], cc = height[up], d = height[up + 1];
        return (a * (1.0 - fx) + b * fx) * (1.0 - fy) + (cc * (1.0 - fx) + d * fx) * fy;
    }
    // The area drained through the cell holding a point, m^2 (0 outside the bake).
    double Area(double e, double n) const {
        if (Empty()) return 0.0;
        const long c = std::lround((e - west_m) / spacing_m), r = std::lround((n - south_m) / spacing_m);
        if (c < 0 || r < 0 || c >= cols || r >= rows) return 0.0;
        return area[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)];
    }
    bool Inside(double e, double n) const {
        return !Empty() && e >= west_m && n >= south_m && e <= west_m + spacing_m * (cols - 1) && n <= south_m + spacing_m * (rows - 1);
    }

    // The ground's measures (roadmap A.5 step 3), of the hills' own part of the ground, across a cell each way.
    // The slope's tangent.
    double SlopeTan(double e, double n) const {
        const double d = spacing_m;
        const double dx = (Height(e + d, n) - Height(e - d, n)) / (2.0 * d), dy = (Height(e, n + d) - Height(e, n - d)) / (2.0 * d);
        return std::hypot(dx, dy);
    }
    double SlopeDeg(double e, double n) const { return std::atan(SlopeTan(e, n)) * 57.29577951308232; }
    // The topographic wetness index, ln(a / tan b) (Beven and Kirkby 1979): a the area drained per metre of contour (the
    // cell's area over its width), b the slope. About 4-7 on a hillside, 8-11 in a hollow, 12 and more on a valley floor.
    double Wetness(double e, double n) const {
        return std::log(std::max(Area(e, n), spacing_m * spacing_m) / spacing_m / std::max(SlopeTan(e, n), 0.005));
    }
    // How much higher the ground is than the ring `reach_m` round it (positive on a crest or spur, negative in a hollow).
    double Rise(double e, double n, double reach_m) const {
        double ring = 0.0;
        for (int k = 0; k < 8; ++k) {
            const double a = k * 0.7853981633974483;
            ring += Height(e + reach_m * std::cos(a), n + reach_m * std::sin(a));
        }
        return Height(e, n) - ring / 8.0;
    }
};

// Land use following the ground in the hill country (roadmap A.5 step 4, D12; data/scenery/land_use.json, read by LoadMap):
// woods on the steep sides and the crests, meadow on the wet valley floors and on slopes too steep to plough. Estimates
// until sourced, judged by eye against the look target (docs/scenery/LOOK_TARGET.md K2).
struct MapLandUseDef {
    bool laid = false;
    double wood_slope_deg = 11.0;     // a side this steep is wooded
    double wood_slope_spread_deg = 3.0;  // the threshold wanders this much either way (slow noise), so woods' edges wind
    double crest_rise_m = 6.0;        // a crest this far above the ground 250 m round it is wooded...
    double crest_share = 0.5;         // ...on this share of the crests (noise)
    double min_relief_m = 3.0;        // nowhere the hills add less than this (their blend into the plain)
    double meadow_wetness = 11.0;     // a valley floor this wet is meadow
    double meadow_slope_deg = 8.0;    // a slope this steep (but not wooded) is pasture, not ploughed
    double brook_row_share = 0.6;     // of a brook's 100 m pieces, the share with a row of alders on one bank (A.3.20)
    std::string meadow_crop = "pasture";  // the dressing's crop on the meadows that are grazed
    // The meadows' open ground by its use (terrain roadmap L13 step 1, A.3.39): a wet valley floor mown for hay, left
    // unmown in patches (wet_tall_cut: where the patches' noise is under it); a steep slope grazed within graze_m of a
    // village or a farmstead (the reach wandering a quarter either way), left to tall grass beyond.
    std::string hay_crop = "hay";          // the dressing's crop on a mown floor
    std::string tall_crop = "tall_grass";  // ...on unmown or ungrazed ground
    double graze_m = 2000.0;
    double wet_tall_cut = 0.3;
    // Scrub in the open (L13 step 2, A.3.41): blackthorn, hawthorn and dog rose on the grazed slopes and in the tall grass,
    // each a box of the layout (MapBox::scrub) so the sight lines see it. One candidate a cell of scrub_cell_m, kept by its
    // class's share (none on a mown floor) times 1 + scrub_slope_gain a degree over meadow_slope_deg (at most
    // scrub_slope_most times) and by patches about 400 m across (a parcel left longer or grazed harder). Within scrub_wood_m
    // of a wood a candidate is a thicket by thicket_wood (the wood's mantle spreading, the succession to wood), elsewhere
    // by thicket_tall in the tall grass and never on a grazed slope; of the rest clump_share are clumps, the others lone
    // bushes. Sizes: a lone bush scrub_bush_m across, a clump scrub_clump_m, a thicket scrub_thicket_m long (each 0.7-1.3
    // times); heights scrub_height_min_m-scrub_height_max_m.
    double scrub_cell_m = 40.0;
    double scrub_pasture = 0.05;
    double scrub_tall = 0.2;
    double scrub_slope_gain = 0.08;
    double scrub_slope_most = 2.5;
    double scrub_wood_m = 60.0;
    double thicket_wood = 0.5;
    double thicket_tall = 0.15;
    double clump_share = 0.4;
    double scrub_bush_m = 4.0;
    double scrub_clump_m = 10.0;
    double scrub_thicket_m = 30.0;
    double scrub_height_min_m = 1.8;
    double scrub_height_max_m = 3.5;
    // The lines fit the ground (A.5 step 5, the look target's K8): no road or railway steeper than its class's grade. Each
    // line's profile is held to the grade (halfway between the highest and the lowest profiles that keep it, so cut and
    // fill balance) and the ground cut or filled to it: the formation level, its sides at `side_slope` (run per rise).
    double max_grade_main = 0.06;     // a main road
    double max_grade_road = 0.08;     // a secondary road
    double max_grade_track = 0.14;    // a field or forest track
    double max_grade_rail = 0.025;    // the railway
    double side_slope = 1.5;          // a cutting's or an embankment's side, metres out per metre down or up
    double formation_m = 6.0;         // the formation beyond the strip's edge each side (shoulder and ditch)
    double formation_min_half_m = 25.0;  // never narrower than this each side, so the 50 m ground has a node on it
    // Sunken lanes (A.5 step 5, A.3.34): where a farm track climbs a bank steeper than a track's grade in the hills' loess,
    // a share of the climbs are lanes worn into the slope (De Geeter, Poesen and Vanmaercke's 132 lanes of the Belgian loess
    // belt: depth 0.5-10 m, mean 2.5; floor 0.8-11 m, mean 2.3; top 5-28 m, mean 10; deepest where the slope is steepest).
    // Each is drawn on its own tiles of finer ground (`lane_grid_m`), one per core cell it touches.
    double lane_share = 0.5;          // of the climbs, the share worn into lanes
    double lane_depth_m = 2.5;        // a lane's depth at its deepest (the middle of its draw)...
    double lane_depth_spread = 2.0;   // ...times or divided by up to this
    double lane_floor_m = 4.0;        // its floor's width
    double lane_bank_run = 1.5;       // its banks' run per metre of depth (rounded at top and foot)
    double lane_min_rise_m = 3.0;     // a climb rising less is not a lane
    double lane_grid_m = 2.0;         // the tiles' spacing (divides the core's)
    double lane_row_share = 0.5;      // of a lane's 40 m pieces, each side, the share with shrubs and trees on the bank's top
    // A village's pond (A.5 step 6's p22, A.3.34; the look target's K-f): one by each village of the map proper, in the
    // lowest open ground at its edge, long along the contour, its bed and banks on tiles of finer ground as a lane's.
    double pond_radius_m = 16.0;      // half its length (drawn 0.8-1.2 times)
    double pond_aspect = 0.6;         // its width to its length
    double pond_depth_m = 1.5;        // its bed below the water at the middle
    double pond_drop_m = 0.4;         // the water below the lowest of its rim
    double pond_shore_m = 4.0;        // its bank's run from the water's edge up to the ground round it
    double pond_max_dam_m = 1.5;      // where the ground falls away more than this from its bank's top, no pond there
    double pond_trees = 2.0;          // waterside trees on its bank
};

// How the hill country drains (terrain.landform.drainage; game values, judged by eye against the look target and the
// hill plots, docs/scenery/TERRAIN_ROADMAP.md A.5). The forms' noise is no longer the ground: it only decides where the
// water goes. From the hills' outline inwards every cell is reached once, lowest first (a priority flood, Barnes,
// Lehman and Mulla 2014, with the forms as the priority), so each cell has one downstream of it and no basin is closed;
// the area drained is summed down that tree. Where it passes `channel_area_m2` a valley runs, its bed falling towards
// the outline at `channel_slope` times (channel_area / area)^concavity (the slope-area relation of streams: steep high
// up, gentle lower down); away from its nearest valley the ground rises at `hillslope`, rounding off towards a crest at
// a share of the region's relief, and a valley draining more has a wider flat floor (up to `floor_m` each side).
struct MapLandformDrainageDef {
    double spacing_m = 50.0;            // the bake's grid (the core's spacing, so their nodes coincide)
    double channel_area_m2 = 150000.0;  // where a valley starts
    double channel_slope = 0.02;        // its bed's fall at its head
    double concavity = 0.5;             // how fast the bed flattens with the area drained
    double hillslope = 0.18;            // the valley sides' slope at their foot (tan)
    double steepness_spread = 0.6;      // the crests' height varies by this share either way (slow noise)
    double floor_m = 60.0;              // a big valley's flat floor, each side of its brook
    double trunk_share = 0.6;           // the share of slow noise in the priority (so trunk valleys run far)
    double trunk_wavelength_m = 6000.0;
    double inland_tilt = 0.5;           // the priority's rise per 20 km in from the outline (valleys run outwards)
    double brook_area_m2 = 3.0e6;       // a valley draining this much carries a brook (a map line)
};

// The landform: one field of forms over the whole map (warped value noise with a ridged share, so the hills wind and
// have crests and spurs, turned off the noise's lattice). Since A.5 step 2 the forms set where the water goes and the
// ground is baked from the drainage (MapLandformDrainageDef): valleys that all run out of the hills, ridges between.
struct MapLandformDef {
    double exaggeration = 1.0;     // the owner's dial: every region's relief times this
    double wavelength_m = 2500.0;  // the main forms' size, crest to crest
    double warp_m = 800.0;         // how far the forms are pushed sideways (domain warping)
    double ridged = 0.35;          // the share of ridged noise (crests and spurs) against rounded fBm
    std::vector<MapLandformRegionDef> regions;
    MapLandformDrainageDef drainage;
    // Optional regional drainage inputs. The local bake keeps its original
    // priority field and resolution. These are used only for the outer basin.
    std::vector<MapRidgeDef> divides;
    std::vector<MapLineDef> outlets;
    std::vector<std::vector<MapPoint>> lowlands;  // closed outlines
    std::vector<MapHillDef> towns;  // centre and built-up radius
    std::shared_ptr<const LandformBake> bake;  // set by the loader (LandformBakeFor)
};

// A lake or reservoir: the ground under it lies below its level, deepening from the shore.
struct MapLakeDef {
    std::string id;
    std::string name;
    std::vector<MapPoint> points;  // its shore, closed
    double level_m = 0.0;          // its surface above sea level
    double depth_m = 5.0;          // at a kilometre from the shore and beyond
};

struct MapSettlementDef {
    std::string id;
    std::string name;
    std::string kind;  // village, town, city
    MapPoint centre;
    double radius_m = 500.0;
    int buildings = 50;
    double heading_rad = 0.0;  // the town's street grid
};

struct MapPolygonDef {
    std::string id;
    std::string name;
    std::vector<MapPoint> points;
};

// A detail area (roadmap R6): a square of finer ground where play happens close up, one more drawn level of the map's
// ground (MapData::DrawnLevels). Its edges fall on the nodes of the level it lies in (the map proper's or the far
// ground's), so a coarse cell is wholly inside it (not drawn) or wholly outside. Its ground is the coarse level's
// triangles at its own spacing plus a little micro relief, faded to nothing at its edge, along lines, on sites and in
// towns; its obstacle heights at a finer spacing.
struct MapDetailDef {
    std::string id;
    MapPoint centre;
    double half_m = 5000.0;   // half its side
    double spacing_m = 10.0;  // its ground's
    double micro_m = 0.0;     // the micro relief's amplitude
    // The meso relief (roadmap L3, docs/scenery/TERRAIN_ROADMAP.md D5): the plain's swells and swales, bands of zero-mean
    // value noise (wavelength 60-2000 m, amplitude to 3 m), faded as the micro relief is.
    std::vector<MapReliefDef> meso;
    double MesoTotalM() const {
        double t = 0.0;
        for (const MapReliefDef& r : meso) t += r.amplitude_m;
        return t;
    }
    bool Contains(double e, double n) const { return std::fabs(e - centre.east_m) <= half_m && std::fabs(n - centre.north_m) <= half_m; }
};

// Representative clutter heights for the far ground's towns the map does not lay out (ITU-R P.1812 section 3.2 Table 2,
// simcore/clutter.hpp; data/gameplay/clutter.json, read by LoadMap): dense urban within `dense_share` of a town's radius,
// suburban beyond (TownClutterClass). 0: none.
using MapClutterDef = ClutterHeights;

struct MapSiteDef {
    std::string id;
    std::string name;
    std::string kind;  // see MapSiteKinds()
    MapPoint centre;
    double heading_rad = 0.0;
    int count = 0;  // launchers, guns, tanks, shelters, tents, sheds: what the kind repeats
    double runway_length_m = 2500.0;
    double runway_width_m = 60.0;
    std::vector<MapPoint> vehicles;  // an Osa position's launcher revetments
};

inline const std::vector<std::string>& MapSiteKinds() {
    static const std::vector<std::string> kinds = {"osa_position", "dummy_position", "gun_site", "fuel_depot", "airfield",
                                                   "sam_site", "field_post", "technical_battery", "radar_post", "barracks",
                                                   "bunker", "tower", "factory", "station", "power_station",
                                                   "mine", "grain_mill", "waterworks", "substation"};
    return kinds;
}

// The plain's fields and what is laid along them (roadmap T4, docs/scenery/T3_T4_PLAN.md): farm tracks along some of the
// fields' long sides, tree rows along some tracks and roads, groves round the tanyas. In the file: laid; left out: none
// (the fields are still the default grid's). The rows and groves block sight, so they are the map's, not the dressing's.
struct MapFarmlandDef {
    bool laid = false;
    FieldGrid fields;               // the fields' sizes (the seed is the map's: MapData::Fields)
    double track_share = 0.5;       // of the fields' long sides that carry a farm track
    double track_width_m = 4.0;
    double row_share = 0.3;         // of a farm track's length planted with a tree row
    double road_row_share = 0.5;    // of a main or secondary road's length inside the map proper
    double row_width_m = 7.0;
    double row_height_min_m = 12.0, row_height_max_m = 22.0;
    double site_clear_m = 600.0;    // no row or grove this close to a site's centre (its sectors stay open)
    double position_clear_m = 0.0;  // nor this close to an Osa or dummy position's (its crews fell them; 0: site_clear_m)
    double grove_width_m = 20.0;    // a tanya's grove, round three of its sides
    double grove_height_min_m = 12.0, grove_height_max_m = 18.0;
};

struct MapDef {
    std::string map_id;
    std::string name;
    std::string description;
    GeoPoint origin;
    std::uint64_t seed = 1;
    double west_m = -20000.0, east_m = 20000.0, south_m = -20000.0, north_m = 20000.0;  // the map proper
    double far_m = 150000.0;  // ground drawn out to this far from the origin (a square)
    double airspace_radius_m = 250000.0;
    double airspace_ceiling_m = 25000.0;
    // Ground.
    double base_m = 0.0;
    double core_spacing_m = 50.0;
    double far_spacing_m = 500.0;
    double roughness_m = 0.1;
    std::vector<MapReliefDef> relief;
    std::vector<MapHillDef> hills;
    std::vector<MapRidgeDef> ridges;
    std::vector<MapRidgeDef> valleys;
    double valley_depth_m = 0.0;
    double valley_half_width_m = 500.0;
    std::vector<MapLakeDef> lakes;
    std::shared_ptr<const LandformBake> interior;
    MapLandformDef landform;  // the hill country (terrain.landform, roadmap L11)
    MapLandUseDef land_use;   // land use on the hills' ground (data/scenery/land_use.json)
    // Lines and places.
    std::vector<MapLineDef> rivers;
    std::vector<MapLineDef> roads;
    std::vector<MapLineDef> railways;
    std::vector<MapSettlementDef> settlements;
    // Towns laid out in the detail areas (roadmap R6, "detail_settlements"): on their own random stream, after the rest,
    // so the map proper's layout is the same with or without them; their streets along the country's roads there.
    std::vector<MapSettlementDef> detail_settlements;
    std::vector<MapDetailDef> detail;  // the detail areas (terrain.detail)
    MapClutterDef clutter;
    MapFarmlandDef farmland;
    int farmsteads = 0;
    int rural_stream_offset = -1;  // optional draw index to preserve a district across town revisions
    int farm_buildings_min = 2, farm_buildings_max = 4;
    std::vector<MapPolygonDef> forests;
    std::vector<MapPolygonDef> marshes;
    std::vector<MapSiteDef> sites;
    // Woods.
    double block_m = 100.0;
    double far_block_m = 400.0;
    double canopy_min_m = 14.0, canopy_max_m = 24.0;
    int scatter_count = 0;
    double scatter_min_m = 150.0, scatter_max_m = 700.0;
    int far_scatter_count = 0;
    double far_scatter_min_m = 600.0, far_scatter_max_m = 3000.0;
    double riverside_min_m = 0.0, riverside_max_m = 0.0, riverside_share = 0.0;
    // The ground beyond the map proper when it is a country's: the file ("far_ground", e.g. maps/pannonia.json) and its
    // terrain, rivers and lakes as LoadMap read them (in the same frame: the file's origin is the map's). None: the map's
    // own terrain carries on out to far_m.
    double town_buildings_per_km2 = 0.0;  // opt in to street layouts outside the district
    std::string far_ground_file;
    std::shared_ptr<const MapDef> far_ground;
    // The country's grid spacing (its "grid_km"), as the country is drawn beyond the far ground (with far_ground: its
    // own extent is far_ground's west_m .. north_m).
    double far_grid_m = 1000.0;

    bool InCore(double e, double n) const { return e >= west_m && e <= east_m && n >= south_m && n <= north_m; }
    // The detail area holding (east, north), or null.
    const MapDetailDef* DetailAt(double e, double n) const {
        for (const MapDetailDef& d : detail) {
            if (d.Contains(e, n)) return &d;
        }
        return nullptr;
    }
    bool InDetail(double e, double n) const { return DetailAt(e, n) != nullptr; }
};

// ---------------------------------------------------------------------------------------------- what is built

// Every kind of box the map is made of; the game gives each kind its colour and shape.
enum class MapPart {
    House, Flats, Industrial, Farm, Military, Hangar, Shelter, Tower, Station, Tank, Chimney, CoolingTower, Bridge,
    Canopy, Marsh, Revetment, Pad, Runway, Mast, Tent, Bunker, Launcher, TreeRow, Count
};

inline const char* MapPartName(MapPart p) {
    switch (p) {
    case MapPart::House: return "house";
    case MapPart::Flats: return "flats";
    case MapPart::Industrial: return "industrial";
    case MapPart::Farm: return "farm";
    case MapPart::Military: return "military";
    case MapPart::Hangar: return "hangar";
    case MapPart::Shelter: return "shelter";
    case MapPart::Tower: return "tower";
    case MapPart::Station: return "station";
    case MapPart::Tank: return "tank";
    case MapPart::Chimney: return "chimney";
    case MapPart::CoolingTower: return "cooling_tower";
    case MapPart::Bridge: return "bridge";
    case MapPart::Canopy: return "canopy";
    case MapPart::Marsh: return "marsh";
    case MapPart::Revetment: return "revetment";
    case MapPart::Pad: return "pad";
    case MapPart::Runway: return "runway";
    case MapPart::Mast: return "mast";
    case MapPart::Tent: return "tent";
    case MapPart::Bunker: return "bunker";
    case MapPart::Launcher: return "launcher";
    case MapPart::TreeRow: return "tree_row";
    case MapPart::Count: break;
    }
    return "?";
}

// Round parts (tanks, chimneys, cooling towers) are cylinders `length_m` across; the rest are boxes.
inline bool MapPartIsRound(MapPart p) { return p == MapPart::Tank || p == MapPart::Chimney || p == MapPart::CoolingTower; }

// One box: its footprint centre in the map frame, its bottom above sea level, `length_m` along `heading_rad` (true),
// `width_m` across it.
struct MapBox {
    MapPart part = MapPart::House;
    double east_m = 0.0;
    double north_m = 0.0;
    double base_m = 0.0;
    double length_m = 10.0;
    double width_m = 10.0;
    double height_m = 5.0;
    double heading_rad = 0.0;
    // A wood's top on a slope (terrain roadmap A.3.20): it rises this much per metre east and north of its centre, as the
    // ground under it does, so it stands its height over the ground across the block (a level top was buried uphill and
    // twice as tall downhill). 0 for everything else: a building's roof is level.
    double rise_e = 0.0, rise_n = 0.0;
    int town_use = 0;  // 1 retail, 2 parish, 3 council, 4 works yard
    bool by_water = false;  // a tree row along a brook (A.3.20): alders, not the fields' poplars and black locust
    bool by_pond = false;   // a village pond's waterside tree (A.3.37): one willow, never gapped (by_water too)
    bool scrub = false;     // scrub in the open (L13, A.3.41): a lone bush, a clump or a thicket of the dressing's scrub_mix
    double Top() const { return base_m + height_m; }
    // Its top over (east, north), above sea level.
    double TopAt(double e, double n) const { return base_m + height_m + rise_e * (e - east_m) + rise_n * (n - north_m); }
};

enum class MapSurface { Water, MainRoad, Road, Track, Rail };

inline const char* MapSurfaceName(MapSurface s) {
    switch (s) {
    case MapSurface::Water: return "water";
    case MapSurface::MainRoad: return "main_road";
    case MapSurface::Road: return "road";
    case MapSurface::Track: return "track";
    case MapSurface::Rail: return "rail";
    }
    return "?";
}

// A ribbon laid on the ground: its centre line sampled every few tens of metres (east, north, height above sea level).
struct MapStrip {
    std::string id;
    MapSurface surface = MapSurface::Road;
    double width_m = 6.0;
    std::vector<Vec3> points;
};

// Where a road or the railway crosses a river: the bridge.
struct MapCrossing {
    std::string line_id;
    std::string river_id;
    MapPoint at;
    double heading_rad = 0.0;  // the line's
    double deck_m = 0.0;       // the deck's height above sea level
    double half_length_m = 0.0;
    double width_m = 0;
    bool rail = false;
    std::string key{};
    // Directed polylines from midstream to each bank. A river crossing can
    // itself be a bend in the route, so one box cannot carry both ramps.
    std::vector<MapPoint> approach[2]{};
    MapPoint Centre(double station) const {
        const auto& path=approach[station<0 ? 0 : 1];
        MapPoint prev=at;
        double d=std::abs(station);
        for (std::size_t i=0; i<path.size(); ++i) {
            const double dx=path[i].east_m-prev.east_m, dy=path[i].north_m-prev.north_m;
            const double len=std::hypot(dx,dy);
            if (len<1e-5) continue;
            if (d<=len || i+1==path.size()) return {prev.east_m+dx*d/len,prev.north_m+dy*d/len};
            d-=len;
            prev=path[i];
        }
        return {at.east_m+station*std::sin(heading_rad),at.north_m+station*std::cos(heading_rad)};
    }
    double GapHalf() const { return std::min(16.0,half_length_m*.38); }
    double Along(double e,double n) const {
        return (e-at.east_m)*std::sin(heading_rad)+(n-at.north_m)*std::cos(heading_rad);
    }
    double Across(double e,double n) const {
        return (e-at.east_m)*std::cos(heading_rad)-(n-at.north_m)*std::sin(heading_rad);
    }
    static constexpr double ramp_m = 120.0;
    double Surface(double distance,double ground) const {
        if (distance <= half_length_m) return deck_m;
        const double f=Clamp((distance-half_length_m)/ramp_m,0.0,1.0);
        return std::max(ground,deck_m+(ground-deck_m)*f);
    }
};

struct MapLabel {
    std::string id;
    std::string name;
    std::string kind;
    MapPoint at;
};

struct MapLayout {
    std::vector<MapBox> boxes;
    std::vector<MapStrip> strips;
    std::vector<MapCrossing> crossings;
    std::vector<MapLabel> labels;

    std::size_t CountOf(MapPart p) const {
        std::size_t n = 0;
        for (const MapBox& b : boxes) n += b.part == p ? 1 : 0;
        return n;
    }
};

// A square grid of heights (row 0 southmost, column 0 westmost): bilinear between samples (Sample), or on the two
// triangles each cell is drawn as (SampleTri: the ground).
struct MapGrid {
    double west_m = 0.0;
    double south_m = 0.0;
    double spacing_m = 100.0;
    int cols = 0;
    int rows = 0;
    std::vector<double> values;

    bool Covers(double e, double n) const {
        return cols > 1 && rows > 1 && e >= west_m && n >= south_m && e <= west_m + spacing_m * (cols - 1) &&
               n <= south_m + spacing_m * (rows - 1);
    }
    double At(int c, int r) const { return values[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)]; }
    double& At(int c, int r) { return values[static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c)]; }
    double Sample(double e, double n) const {
        const double fx = Clamp((e - west_m) / spacing_m, 0.0, static_cast<double>(cols - 1));
        const double fy = Clamp((n - south_m) / spacing_m, 0.0, static_cast<double>(rows - 1));
        const int x0 = std::min(static_cast<int>(fx), cols - 2), y0 = std::min(static_cast<int>(fy), rows - 2);
        const double tx = fx - x0, ty = fy - y0;
        return (At(x0, y0) * (1 - tx) + At(x0 + 1, y0) * tx) * (1 - ty) + (At(x0, y0 + 1) * (1 - tx) + At(x0 + 1, y0 + 1) * tx) * ty;
    }
    // The cell (c, r) holding (east, north) (clamped onto the grid; its corners c..c+1, r..r+1).
    void CellOf(double e, double n, int& c, int& r) const {
        const double fx = Clamp((e - west_m) / spacing_m, 0.0, static_cast<double>(cols - 1));
        const double fy = Clamp((n - south_m) / spacing_m, 0.0, static_cast<double>(rows - 1));
        c = std::min(static_cast<int>(fx), cols - 2);
        r = std::min(static_cast<int>(fy), rows - 2);
    }
    // The height on the triangle of its cell, as the game draws it. The contract with Unreal's SimMapActor: a cell's
    // corners A (c, r), B (c+1, r), C (c, r+1), D (c+1, r+1) make the triangles {A, B, C} and {B, D, C}, split along the
    // diagonal B-C (from (c+1, r) to (c, r+1)).
    double SampleTri(double e, double n) const {
        int x0 = 0, y0 = 0;
        CellOf(e, n, x0, y0);
        const double tx = Clamp((e - west_m) / spacing_m - x0, 0.0, 1.0), ty = Clamp((n - south_m) / spacing_m - y0, 0.0, 1.0);
        if (tx + ty <= 1.0) {
            const double h00 = At(x0, y0);
            return h00 + (At(x0 + 1, y0) - h00) * tx + (At(x0, y0 + 1) - h00) * ty;
        }
        const double h11 = At(x0 + 1, y0 + 1);
        return h11 + (At(x0, y0 + 1) - h11) * (1.0 - tx) + (At(x0 + 1, y0) - h11) * (1.0 - ty);
    }
    double EastOf(int c) const { return west_m + spacing_m * c; }
    double NorthOf(int r) const { return south_m + spacing_m * r; }
};

// ---------------------------------------------------------------------------------------------- geometry helpers

namespace mapgeo {

inline double DistToSegment(double px, double py, double ax, double ay, double bx, double by, double* along = nullptr) {
    const double dx = bx - ax, dy = by - ay;
    const double len2 = dx * dx + dy * dy;
    double f = len2 > 0.0 ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0.0;
    f = Clamp(f, 0.0, 1.0);
    if (along != nullptr) *along = f;
    return std::hypot(px - (ax + f * dx), py - (ay + f * dy));
}

// A caller interested only in a bank or ridge can bound the search. Discard
// segment boxes outside that band before projecting onto a winding line.
inline double DistToLine(const std::vector<MapPoint>& pts, double e, double n, double best = 1e18) {
    for (std::size_t i = 1; i < pts.size(); ++i) {
        const MapPoint& a = pts[i - 1];
        const MapPoint& b = pts[i];
        if (std::max(a.east_m, b.east_m) < e - best || std::min(a.east_m, b.east_m) > e + best ||
            std::max(a.north_m, b.north_m) < n - best || std::min(a.north_m, b.north_m) > n + best) continue;
        best = std::min(best, DistToSegment(e, n, a.east_m, a.north_m, b.east_m, b.north_m));
    }
    return best;
}

inline bool InPolygon(const std::vector<MapPoint>& poly, double e, double n) {
    bool in = false;
    for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const MapPoint& a = poly[i];
        const MapPoint& b = poly[j];
        if ((a.north_m > n) != (b.north_m > n) &&
            e < (b.east_m - a.east_m) * (n - a.north_m) / (b.north_m - a.north_m) + a.east_m) {
            in = !in;
        }
    }
    return in;
}

// Where segments a-b and c-d cross: the fraction along a-b, or false.
inline bool Intersect(const MapPoint& a, const MapPoint& b, const MapPoint& c, const MapPoint& d, double& t_ab, double& t_cd) {
    const double rx = b.east_m - a.east_m, ry = b.north_m - a.north_m;
    const double sx = d.east_m - c.east_m, sy = d.north_m - c.north_m;
    const double den = rx * sy - ry * sx;
    if (std::fabs(den) < 1e-9) return false;
    const double qx = c.east_m - a.east_m, qy = c.north_m - a.north_m;
    t_ab = (qx * sy - qy * sx) / den;
    t_cd = (qx * ry - qy * rx) / den;
    return t_ab >= 0.0 && t_ab <= 1.0 && t_cd >= 0.0 && t_cd <= 1.0;
}

// Segments in buckets, to ask quickly whether a point is close to any road, rail or river.
class SegmentIndex {
public:
    explicit SegmentIndex(double cell_m = 250.0) : cell_(cell_m) {}

    void Add(const std::vector<MapPoint>& pts, double half_width_m) {
        for (std::size_t i = 1; i < pts.size(); ++i) {
            const Seg s{pts[i - 1], pts[i], half_width_m};
            const std::size_t index = segs_.size();
            segs_.push_back(s);
            const long long x0 = Cell(std::min(s.a.east_m, s.b.east_m)), x1 = Cell(std::max(s.a.east_m, s.b.east_m));
            const long long y0 = Cell(std::min(s.a.north_m, s.b.north_m)), y1 = Cell(std::max(s.a.north_m, s.b.north_m));
            for (long long y = y0; y <= y1; ++y) {
                for (long long x = x0; x <= x1; ++x) {
                    const double cx = (static_cast<double>(x) + 0.5) * cell_, cy = (static_cast<double>(y) + 0.5) * cell_;
                    if (DistToSegment(cx, cy, s.a.east_m, s.a.north_m, s.b.east_m, s.b.north_m) <= cell_ * 0.75) {
                        buckets_[Key(x, y)].push_back(index);
                    }
                }
            }
        }
    }

    // Is (e, n) within `clear_m` of any segment's edge? `clear_m` must stay under half a cell.
    bool Near(double e, double n, double clear_m) const {
        const long long cx = Cell(e), cy = Cell(n);
        for (long long y = cy - 1; y <= cy + 1; ++y) {
            for (long long x = cx - 1; x <= cx + 1; ++x) {
                const auto it = buckets_.find(Key(x, y));
                if (it == buckets_.end()) continue;
                for (std::size_t i : it->second) {
                    const Seg& s = segs_[i];
                    if (DistToSegment(e, n, s.a.east_m, s.a.north_m, s.b.east_m, s.b.north_m) < s.half_width + clear_m) return true;
                }
            }
        }
        return false;
    }

    // How far (east, north) lies from the nearest segment's edge (0 on it), up to `cap_m` (under half a cell).
    double EdgeDistance(double e, double n, double cap_m) const {
        double best = cap_m;
        const long long cx = Cell(e), cy = Cell(n);
        for (long long y = cy - 1; y <= cy + 1; ++y) {
            for (long long x = cx - 1; x <= cx + 1; ++x) {
                const auto it = buckets_.find(Key(x, y));
                if (it == buckets_.end()) continue;
                for (std::size_t i : it->second) {
                    const Seg& s = segs_[i];
                    const double d = DistToSegment(e, n, s.a.east_m, s.a.north_m, s.b.east_m, s.b.north_m) - s.half_width;
                    best = std::min(best, std::max(0.0, d));
                }
            }
        }
        return best;
    }

private:
    struct Seg {
        MapPoint a, b;
        double half_width;
    };
    long long Cell(double v) const { return static_cast<long long>(std::floor(v / cell_)); }
    static long long Key(long long x, long long y) { return x * 1000003LL + y; }

    double cell_;
    std::vector<Seg> segs_;
    std::unordered_map<long long, std::vector<std::size_t>> buckets_;
};

// Footprints already taken (circles), so a new house does not stand in another.
class Occupancy {
public:
    explicit Occupancy(double cell_m = 40.0) : cell_(cell_m) {}

    bool Free(double e, double n, double radius_m) const {
        const long long cx = Cell(e), cy = Cell(n);
        const long long reach = 1 + static_cast<long long>(std::ceil(radius_m / cell_));
        for (long long y = cy - reach; y <= cy + reach; ++y) {
            for (long long x = cx - reach; x <= cx + reach; ++x) {
                const auto it = buckets_.find(x * 1000003LL + y);
                if (it == buckets_.end()) continue;
                for (const Circle& c : it->second) {
                    if (std::hypot(c.e - e, c.n - n) < c.r + radius_m) return false;
                }
            }
        }
        return true;
    }
    // A circle up to a cell across is filed by its centre (Free's reach finds it); a wider one (a site's clearance) in
    // every bucket its square covers, so a query far from its centre but inside it still meets it.
    void Take(double e, double n, double radius_m) {
        if (radius_m <= cell_) {
            buckets_[Cell(e) * 1000003LL + Cell(n)].push_back({e, n, radius_m});
            return;
        }
        for (long long y = Cell(n - radius_m); y <= Cell(n + radius_m); ++y) {
            for (long long x = Cell(e - radius_m); x <= Cell(e + radius_m); ++x) buckets_[x * 1000003LL + y].push_back({e, n, radius_m});
        }
    }

private:
    struct Circle {
        double e, n, r;
    };
    long long Cell(double v) const { return static_cast<long long>(std::floor(v / cell_)); }
    double cell_;
    std::unordered_map<long long, std::vector<Circle>> buckets_;
};

}  // namespace mapgeo

// The landform's shape at a point, 0..1 (the share of the local relief): a contrast-stretched blend of fBm and ridged
// noise on warped coordinates. Pure: the same (seed, point) always gives the same value.
inline double LandformShape(const MapLandformDef& l, std::uint64_t seed, double e, double n) {
    // Turned 27 degrees, so no form lines up with the noise's lattice (and the map's north).
    const double ca = 0.8910065241883679, sa = 0.4539904997395468;
    const double x0 = ca * e - sa * n, y0 = sa * e + ca * n;
    const std::uint64_t s0 = noise::Mix64(seed ^ 0x4C414E44464F524Dull);  // "LANDFORM"
    const double ww = 1.7 * l.wavelength_m;
    const double x = x0 + l.warp_m * (2.0 * noise::Fbm(noise::Mix64(s0 + 1), x0, y0, ww, 2) - 1.0);
    const double y = y0 + l.warp_m * (2.0 * noise::Fbm(noise::Mix64(s0 + 2), x0, y0, ww, 2) - 1.0);
    const double round = noise::Fbm(noise::Mix64(s0 + 3), x, y, l.wavelength_m, 4);
    const double fold = 1.0 - std::fabs(2.0 * noise::Fbm(noise::Mix64(s0 + 4), x, y, 1.4 * l.wavelength_m, 3) - 1.0);
    const double f = (1.0 - l.ridged) * round + l.ridged * fold * fold;
    // The blend gathers round its middle; stretch it so the forms use their whole relief, softly at both ends (a valley
    // floor flattens, a crest rounds). kLandformMid and kLandformSpread are measured (test_terrain_map's landform test).
    constexpr double kLandformMid = 0.54, kLandformSpread = 0.36;
    const double t = std::clamp((f - kLandformMid) / kLandformSpread + 0.5, 0.0, 1.0);
    return noise::Smooth(t);
}

// The local relief the landform reaches at a point: the strongest region's, by its weight there; 0 outside them all.
inline double LandformRelief(const MapLandformDef& l, std::uint64_t seed, double e, double n) {
    double best = 0.0;
    for (const MapLandformRegionDef& r : l.regions) {
        if (r.relief_m <= best || r.ring.size() < 4 || !mapgeo::InPolygon(r.points, e, n)) continue;
        // The edge of full weight wanders up to a third of the blend inwards, so the hills do not end on a line.
        const double inside = mapgeo::DistToLine(r.ring, e, n) - r.blend_m * 0.35 * noise::Value(seed ^ 0x0B1E7D0ull, e, n, 3000.0);
        const double w = noise::Smooth(std::clamp(inside / r.blend_m, 0.0, 1.0));
        best = std::max(best, r.relief_m * w);
    }
    return best * l.exaggeration;
}

// How far a point lies inside the landform's regions (the deepest), 0 outside them all.
inline double LandformInside(const MapLandformDef& l, double e, double n) {
    double best = 0.0;
    for (const MapLandformRegionDef& r : l.regions) {
        if (r.ring.size() < 4 || !mapgeo::InPolygon(r.points, e, n)) continue;
        best = std::max(best, mapgeo::DistToLine(r.ring, e, n));
    }
    return best;
}

namespace landform_detail {

// Every cell's nearest marked cell (its index; -1 where none), by jump flooding: passes of halving reach, each cell
// taking a neighbour's nearest when it is nearer. Near-exact for these fields, linear in the cells per pass.
inline void NearestMarked(int cols, int rows, std::vector<int>& near_of) {
    const auto d2 = [cols](int a, int b) {
        if (a < 0) return 1LL << 62;
        const long long dc = a % cols - b % cols, dr = a / cols - b / cols;
        return dc * dc + dr * dr;
    };
    int k = 1;
    while (k < std::max(cols, rows)) k *= 2;
    // Halving reaches, then 2 and 1 again (JFA+2), which mends the few cells one sweep leaves wrong.
    std::vector<int> reaches;
    for (k /= 2; k >= 1; k /= 2) reaches.push_back(k);
    reaches.push_back(2);
    reaches.push_back(1);
    for (int reach : reaches) {
        k = reach;
        {
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    const int i = r * cols + c;
                    int best = near_of[static_cast<std::size_t>(i)];
                    long long bd = d2(best, i);
                    for (int dr = -k; dr <= k; dr += k) {
                        for (int dc = -k; dc <= k; dc += k) {
                            const int rr = r + dr, cc = c + dc;
                            if ((dr == 0 && dc == 0) || rr < 0 || cc < 0 || rr >= rows || cc >= cols) continue;
                            const int cand = near_of[static_cast<std::size_t>(rr * cols + cc)];
                            const long long cd = d2(cand, i);
                            if (cd < bd || (cd == bd && cand >= 0 && cand < best)) {
                                best = cand;
                                bd = cd;
                            }
                        }
                    }
                    near_of[static_cast<std::size_t>(i)] = best;
                }
            }
        }
    }
}

// Chaikin's corner cutting, twice, keeping the ends: a brook's line off the grid's steps.
inline void SmoothLine(std::vector<MapPoint>& pts, std::vector<double>& area) {
    for (int it = 0; it < 2 && pts.size() >= 3; ++it) {
        std::vector<MapPoint> p{pts.front()};
        std::vector<double> a{area.front()};
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
            const MapPoint& u = pts[i];
            const MapPoint& v = pts[i + 1];
            p.push_back({0.75 * u.east_m + 0.25 * v.east_m, 0.75 * u.north_m + 0.25 * v.north_m});
            p.push_back({0.25 * u.east_m + 0.75 * v.east_m, 0.25 * u.north_m + 0.75 * v.north_m});
            a.push_back(0.75 * area[i] + 0.25 * area[i + 1]);
            a.push_back(0.25 * area[i] + 0.75 * area[i + 1]);
        }
        p.push_back(pts.back());
        a.push_back(area.back());
        pts.swap(p);
        area.swap(a);
    }
}

inline std::shared_ptr<const LandformBake> Bake(const MapLandformDef& l, std::uint64_t seed) {
    auto out = std::make_shared<LandformBake>();
    const MapLandformDrainageDef& dr = l.drainage;
    double west = 1e300, south = 1e300, east = -1e300, north = -1e300, relief_ref = 0.0;
    for (const MapLandformRegionDef& r : l.regions) {
        for (const MapPoint& p : r.points) {
            west = std::min(west, p.east_m);
            east = std::max(east, p.east_m);
            south = std::min(south, p.north_m);
            north = std::max(north, p.north_m);
        }
        relief_ref = std::max(relief_ref, r.relief_m);
    }
    const double sp = dr.spacing_m;
    if (l.regions.empty() || relief_ref <= 0.0 || l.exaggeration <= 0.0 || sp <= 0.0) return out;
    out->spacing_m = sp;
    out->west_m = std::floor(west / sp) * sp;
    out->south_m = std::floor(south / sp) * sp;
    out->cols = static_cast<int>(std::lround((std::ceil(east / sp) * sp - out->west_m) / sp)) + 1;
    out->rows = static_cast<int>(std::lround((std::ceil(north / sp) * sp - out->south_m) / sp)) + 1;
    const int cols = out->cols, rows = out->rows;
    const std::size_t count = static_cast<std::size_t>(cols) * static_cast<std::size_t>(rows);
    const auto east_of = [&](int i) { return out->west_m + (i % cols) * sp; };
    const auto north_of = [&](int i) { return out->south_m + (i / cols) * sp; };

    // The relief each cell reaches, how hard its crests rise, and the order the flood takes it in.
    const double relief_full = relief_ref * l.exaggeration;
    std::vector<double> rel(count), prio(count), steep(count);
    std::vector<char> outlet(count, 0);
    const std::uint64_t ts = noise::Mix64(seed ^ 0x5452554E4B53ull);   // "TRUNKS"
    const std::uint64_t ss = noise::Mix64(seed ^ 0x5354454550ull);     // "STEEP"
    // At country scale, seed the flood on the existing river valleys, lake
    // shores and alluvial plains. The smaller Kesmark bake is independent.
    const bool regional = !l.divides.empty();
    std::vector<double> uplift(regional ? count : 0);
    mapgeo::SegmentIndex water(14000.0);
    for (const auto& river : l.outlets) water.Add(river.points, river.width_m * 0.5);
    for (const auto& ring : l.lowlands) water.Add(ring, 0.0);
    // The trunks' slow forms: the landform's own shape at a longer wavelength, on its own stream.
    MapLandformDef slow;
    slow.wavelength_m = dr.trunk_wavelength_m;
    slow.warp_m = 0.5 * dr.trunk_wavelength_m;
    slow.ridged = 0.0;
    for (int i = 0; i < static_cast<int>(count); ++i) {
        const double e = east_of(i), n = north_of(i);
        const std::size_t u = static_cast<std::size_t>(i);
        rel[u] = LandformRelief(l, seed, e, n);
        if (regional && rel[u] > 0.0) {
            double dist = water.EdgeDistance(e, n, 6200.0);
            for (const auto& ring : l.lowlands) {
                if (mapgeo::InPolygon(ring, e, n)) { dist = 0.0; break; }
            }
            // Keep the floodplain low even between nodes of the coarser country grid.
            const double reach = 2600.0 + 2100.0 * noise::Value(seed ^ 277, e, n, 7200.0);
            const double apron = noise::Smooth(std::clamp((dist - 1450.0) / reach, 0.0, 1.0));
            double settlement = 1.0;
            for (const auto& town : l.towns) {
                const double x = e - town.centre.east_m, y = n - town.centre.north_m;
                const double radius = town.radius_m + 4400.0;
                if (x * x + y * y >= radius * radius) continue;
                const double t = (std::hypot(x, y) - town.radius_m - 400.0) / 4000.0;
                settlement = std::min(settlement, 0.10 + 0.90 * noise::Smooth(std::clamp(t, 0.0, 1.0)));
            }
            const double edge_weight = std::min(1.0, rel[u] / (relief_full * 0.4));
            rel[u] *= apron * settlement;
            if (rel[u] > 0.0) {
                // Warped divides steer the drainage before the channels are
                // incised. Overlapping spurs meet without adding two summits.
                const double x = e + 2150.0 * (noise::Value(seed ^ 411, e, n, 3800.0) - 0.5);
                const double y = n + 2150.0 * (noise::Value(seed ^ 412, e, n, 3800.0) - 0.5);
                for (const auto& ridge : l.divides) {
                    const double d = mapgeo::DistToLine(ridge.points, x, y, ridge.half_width_m);
                    if (d >= ridge.half_width_m) continue;
                    const double profile = 1.0 - d / ridge.half_width_m;
                    uplift[u] = std::max(uplift[u], ridge.height_m * profile * std::sqrt(profile));
                }
                const double peaks = 0.70 + 0.48 * noise::Value(seed ^ 413, e, n, 4200.0);
                uplift[u] *= peaks * edge_weight * apron * settlement * l.exaggeration;
            }
        }
        const int c = i % cols, r = i / cols;
        outlet[u] = (rel[u] < 0.01 * relief_full || c == 0 || r == 0 || c == cols - 1 || r == rows - 1) ? 1 : 0;
        if (outlet[u]) continue;
        prio[u] = (1.0 - dr.trunk_share) * LandformShape(l, seed, e, n) + dr.trunk_share * LandformShape(slow, ts, e, n) +
                  dr.inland_tilt * LandformInside(l, e, n) / 20000.0;
        if (regional) prio[u] += uplift[u] / 460.0;
        steep[u] = 1.0 - dr.steepness_spread + 2.0 * dr.steepness_spread * noise::Fbm(ss, e, n, 3000.0, 2);
    }

    // The flood: from every outlet at once, then always the lowest cell on its edge; the cell that reached a cell is the
    // one downstream of it. Ties go by index, so the tree is the same on every machine.
    std::vector<int> down(count, -1), order;
    order.reserve(count);
    std::vector<char> seen(count, 0);
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> edge;
    for (int i = 0; i < static_cast<int>(count); ++i) {
        if (!outlet[static_cast<std::size_t>(i)]) continue;
        seen[static_cast<std::size_t>(i)] = 1;
        edge.push({-1.0, i});
    }
    while (!edge.empty()) {
        const int i = edge.top().second;
        edge.pop();
        order.push_back(i);
        const int c = i % cols, r = i / cols;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int cc = c + dx, rr = r + dy;
                if ((dx == 0 && dy == 0) || cc < 0 || rr < 0 || cc >= cols || rr >= rows) continue;
                const int j = rr * cols + cc;
                if (seen[static_cast<std::size_t>(j)]) continue;
                seen[static_cast<std::size_t>(j)] = 1;
                down[static_cast<std::size_t>(j)] = i;
                edge.push({prio[static_cast<std::size_t>(j)], j});
            }
        }
    }
    // The area drained, summed from the heads down.
    std::vector<double> area(count, sp * sp);
    for (std::size_t k = order.size(); k-- > 0;) {
        const int i = order[k];
        const int j = down[static_cast<std::size_t>(i)];
        if (j >= 0) area[static_cast<std::size_t>(j)] += area[static_cast<std::size_t>(i)];
    }
    const auto step_to = [cols, sp](int i, int j) { return (i % cols != j % cols && i / cols != j / cols) ? sp * std::sqrt(2.0) : sp; };
    // The valleys' beds, falling down the tree to the outline (0 there).
    std::vector<double> bed(count, 0.0);
    std::vector<int> near_of(count, -1);
    for (int i : order) {
        const std::size_t u = static_cast<std::size_t>(i);
        const int j = down[u];
        const bool channel = outlet[u] || area[u] >= dr.channel_area_m2;
        if (!channel) continue;
        near_of[u] = i;
        if (j < 0) continue;
        bed[u] = bed[static_cast<std::size_t>(j)] +
                 step_to(i, j) * dr.channel_slope * std::pow(dr.channel_area_m2 / area[u], dr.concavity) * rel[u] / relief_ref;
    }
    NearestMarked(cols, rows, near_of);

    // The ground: the nearest valley's bed, its floor, then its side rising and rounding off towards a crest.
    std::vector<double> h(count, 0.0);
    for (int i = 0; i < static_cast<int>(count); ++i) {
        const std::size_t u = static_cast<std::size_t>(i);
        const int s = near_of[u];
        if (s < 0) continue;
        const std::size_t su = static_cast<std::size_t>(s);
        const double dist = std::hypot(east_of(i) - east_of(s), north_of(i) - north_of(s));
        const double floor_half = dr.floor_m * std::clamp(std::log10(area[su] / dr.channel_area_m2) / 2.0, 0.0, 1.0);
        const double x = std::max(0.0, dist - floor_half);
        const double cap = rel[u] * (0.25 + 0.5 * steep[u]);
        h[u] = bed[su] + (cap > 1e-6 ? cap * (1.0 - std::exp(-dr.hillslope * x / cap)) : 0.0);
    }
    // Larger channels cut deeper into the parent divide. Apply this before
    // the talus and spill passes so these flanks are included in both.
    if (regional) {
        for (std::size_t i = 0; i < count; ++i) {
            if (outlet[i]) continue;
            const double incision = 0.32 * area[i] / (area[i] + 4.0 * dr.channel_area_m2);
            h[i] += uplift[i] * (1.0 - incision);
        }
    }
    // Where the sides of two valleys of different heights meet, the nearer valley changes from one cell to the next and
    // the ground would step: bring the higher side down to a slope of `kTalus` at most (a chamfer pass each way, which
    // only lowers a cell to just above a neighbour, so every cell still drains through it).
    constexpr double kTalus = 0.5;  // 27 degrees
    const double diag = sp * std::sqrt(2.0);
    for (int pass = 0; pass < 2; ++pass) {
        const bool fwd = pass == 0;
        const int dir = fwd ? -1 : 1;  // the cells the sweep has passed
        const int nb[4][2] = {{dir, 0}, {-1, dir}, {0, dir}, {1, dir}};
        for (int k = 0; k < static_cast<int>(count); ++k) {
            const int i = fwd ? k : static_cast<int>(count) - 1 - k;
            const int c = i % cols, r = i / cols;
            double& hi = h[static_cast<std::size_t>(i)];
            for (const auto& o : nb) {
                const int cc = c + o[0], rr = r + o[1];
                if (cc < 0 || rr < 0 || cc >= cols || rr >= rows) continue;
                const double reach = (o[0] != 0 && o[1] != 0) ? diag : sp;
                hi = std::min(hi, h[static_cast<std::size_t>(rr * cols + cc)] + kTalus * reach);
            }
        }
    }
    // Where two valleys' sides meet badly a hollow can be left: fill it to its sill (a second flood, on the ground), so
    // the bake has no closed basin at all.
    std::fill(seen.begin(), seen.end(), static_cast<char>(0));
    for (int i = 0; i < static_cast<int>(count); ++i) {
        if (!outlet[static_cast<std::size_t>(i)]) continue;
        seen[static_cast<std::size_t>(i)] = 1;
        edge.push({h[static_cast<std::size_t>(i)], i});
    }
    while (!edge.empty()) {
        const double level = edge.top().first;
        const int i = edge.top().second;
        edge.pop();
        const int c = i % cols, r = i / cols;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int cc = c + dx, rr = r + dy;
                if ((dx == 0 && dy == 0) || cc < 0 || rr < 0 || cc >= cols || rr >= rows) continue;
                const std::size_t j = static_cast<std::size_t>(rr * cols + cc);
                if (seen[j]) continue;
                seen[j] = 1;
                h[j] = std::max(h[j], level);
                edge.push({h[j], static_cast<int>(j)});
            }
        }
    }
    out->height.resize(count);
    out->area.resize(count);
    for (std::size_t u = 0; u < count; ++u) {
        out->height[u] = static_cast<float>(h[u]);
        out->area[u] = static_cast<float>(area[u]);
    }

    // The brooks: each from its head (no brook flows into it) down to where it meets one already traced or the outline.
    std::vector<char> brook(count, 0), fed(count, 0), traced(count, 0);
    for (std::size_t u = 0; u < count; ++u) brook[u] = (!outlet[u] && area[u] >= dr.brook_area_m2) ? 1 : 0;
    for (std::size_t u = 0; u < count; ++u) {
        const int j = down[u];
        if (brook[u] && j >= 0) fed[static_cast<std::size_t>(j)] = 1;
    }
    for (int i = 0; i < static_cast<int>(count); ++i) {
        const std::size_t u = static_cast<std::size_t>(i);
        if (!brook[u] || fed[u]) continue;
        MapBrookDef b;
        int at = i;
        while (true) {
            const std::size_t a = static_cast<std::size_t>(at);
            b.points.push_back({east_of(at), north_of(at)});
            b.area_m2.push_back(area[a]);
            if (traced[a] || outlet[a]) break;
            traced[a] = 1;
            const int j = down[a];
            if (j < 0) break;
            at = j;
        }
        if (b.points.size() < 3) continue;
        SmoothLine(b.points, b.area_m2);
        b.id = "brook_" + std::to_string(out->brooks.size() + 1);
        out->brooks.push_back(std::move(b));
    }
    return out;
}

}  // namespace landform_detail

// The hill country's bake for a landform and seed: built once per process and shared, so a district and the country it
// lies in (whose files carry the same landform) hold the very same ground, to the last bit.
inline std::shared_ptr<const LandformBake> LandformBakeFor(const MapLandformDef& l, std::uint64_t seed) {
    std::string key = std::to_string(seed);
    const auto add = [&key](double v) {
        char buf[40];
        std::snprintf(buf, sizeof(buf), ",%.17g", v);
        key += buf;
    };
    for (double v : {l.exaggeration, l.wavelength_m, l.warp_m, l.ridged, l.drainage.spacing_m, l.drainage.channel_area_m2,
                     l.drainage.channel_slope, l.drainage.concavity, l.drainage.hillslope, l.drainage.steepness_spread, l.drainage.floor_m,
                     l.drainage.trunk_share, l.drainage.trunk_wavelength_m, l.drainage.inland_tilt, l.drainage.brook_area_m2}) {
        add(v);
    }
    for (const MapLandformRegionDef& r : l.regions) {
        key += ";" + r.id;
        add(r.relief_m);
        add(r.blend_m);
        for (const MapPoint& p : r.points) {
            add(p.east_m);
            add(p.north_m);
        }
    }
    const auto line = [&](const std::vector<MapPoint>& pts) {
        key += "|";
        for (const auto& p : pts) { add(p.east_m); add(p.north_m); }
    };
    for (const auto& r : l.divides) { key += "d"; add(r.height_m); add(r.half_width_m); line(r.points); }
    for (const auto& r : l.outlets) { key += "w"; add(r.width_m); line(r.points); }
    for (const auto& ring : l.lowlands) { key += "p"; line(ring); }
    for (const auto& t : l.towns) { key += "t"; add(t.centre.east_m); add(t.centre.north_m); add(t.radius_m); }
    static std::mutex lock;
    static std::map<std::string, std::shared_ptr<const LandformBake>> cache;
    std::lock_guard<std::mutex> guard(lock);
    std::shared_ptr<const LandformBake>& held = cache[key];
    if (!held) held = landform_detail::Bake(l, seed);
    return held;
}

// How deep a river's bed is cut below the ground around it.
constexpr double kRiverBedDepthM = 2.0;
// The bed reaches this far beyond the water's edge, shallowing to nothing (a game value).
constexpr double kRiverBedBankM = 15.0;

// The ground as a map file's terrain shapes it, before any site is levelled: the relief, the hills, the river valleys
// and beds. One function for every map, so a district (the Kesmark range) and the country it lies in (simcore/
// country_map.hpp) share the same ground wherever their files share the same terrain.
// A valley's floor stays this far above the plain's base (the river runs out of the hills onto the plain).
constexpr double kValleyFloorAbovePlainM = 15.0;

// Fine bank relief belongs to the district lattice, like the local road
// grade corrections. Leave the shared analytic terrain invariant.
inline double NaturalGround(const MapDef& d, double e, double n, bool fine_banks = false) {
    if (d.far_ground && !d.InCore(e, n)) return NaturalGround(*d.far_ground, e, n);  // beyond a district: its country's
    double h = d.base_m;
    std::uint64_t s = d.seed;
    for (const MapReliefDef& r : d.relief) {
        s = noise::Mix64(s);
        h += r.amplitude_m * (2.0 * noise::Value(s, e, n, r.wavelength_m) - 1.0);
    }
    for (const MapHillDef& hill : d.hills) {
        const double dist = std::hypot(e - hill.centre.east_m, n - hill.centre.north_m);
        if (dist < hill.radius_m) h += hill.height_m * 0.5 * (1.0 + std::cos(kPi * dist / hill.radius_m));
    }
    // The hill country, rising from the plain (before the valleys and rivers, which cut through it).
    if (d.landform.bake) h += d.landform.bake->Height(e, n);
    // Ranges: across, a smooth rise to the crest; along it, peaks and saddles (two thirds to four thirds of its height).
    for (std::size_t i = 0; i < d.ridges.size(); ++i) {
        const MapRidgeDef& r = d.ridges[i];
        const double dist = mapgeo::DistToLine(r.points, e, n, r.half_width_m);
        if (dist >= r.half_width_m) continue;
        const double across = 0.5 * (1.0 + std::cos(kPi * dist / r.half_width_m));
        const std::uint64_t rs = noise::Mix64(d.seed ^ (0x9E3779B97F4A7C15ULL * (i + 1)));
        const double along = 2.0 / 3.0 + (2.0 / 3.0) * noise::Value(rs, e, n, 1.5 * r.half_width_m);
        // Wind secondary spurs down the flanks. Fade with the parent ridge before
        // cutting the river gorges, keeping the alluvial plain and valley floors intact.
        const double bend = 1800.0 * (noise::Value(rs ^ 31, e, n, 4200.0) - 0.5);
        const double spur = 1.0 - 2.0 * std::fabs(2.0 * noise::Value(rs ^ 32, e + bend, n - bend, 2400.0) - 1.0);
        const double fold = 2.0 * noise::Value(rs ^ 33, e, n, 1100.0) - 1.0;
        h += r.height_m * across * (along + 0.13 * spur + 0.055 * fold);
    }
    // Valleys the rivers cut through the hills: a smooth trough along their line, never below the plain they run out to.
    for (const MapRidgeDef& v : d.valleys) {
        const double dist = mapgeo::DistToLine(v.points, e, n, v.half_width_m);
        if (dist >= v.half_width_m) continue;
        const double above_plain = std::max(0.0, h - (d.base_m + kValleyFloorAbovePlainM));
        h -= std::min(v.height_m, above_plain) * 0.5 * (1.0 + std::cos(kPi * dist / v.half_width_m));
    }
    if (d.interior) h += d.interior->Height(e, n);
    // Resistant beds form discontinuous scarps on the folded uplands. Offset
    // the bedding along strike so individual outcrops end in gullies. Cut the
    // channel afterwards so each bank descends to the same graded river.
    if (d.interior && h > 305.0) {
        const double rock = noise::Value(d.seed ^ 0x1d45u, e, n, 4700.0);
        const double seam = noise::Value(d.seed ^ 0xc2a7u, e + 0.46 * n, n, 870.0);
        const double strength = noise::Smooth(std::clamp((h - 305.0) / 390.0, 0.0, 1.0))
                              * noise::Smooth(std::clamp((rock - 0.23) / 0.47, 0.0, 1.0));
        const double phase = (h + 0.023 * e + 0.009 * n + 82.0 * seam) / 238.0;
        const double band = phase - std::floor(phase);
        const double scarp = noise::Smooth(std::clamp((band - 0.43) / 0.115, 0.0, 1.0)) - band;
        const double spine = std::abs(2.0 * noise::Value(d.seed ^ 0xeff1u, e + 390.0 * seam, n, 680.0) - 1.0);
        h += strength * (154.0 * scarp + 65.0 * (0.38 - spine));
    }
    // Confluences have a common bed. Summing the cuts leaves a pit where rivers meet.
    double incision = 0.0;
    double nearest = 1800.0, stage = 0.0, half = 0.0, grade = 0.0;
    for (const MapLineDef& r : d.rivers) {
        if (!r.stage_m.empty()) {
            if (r.StageAt(e, n, nearest, stage, &grade)) half = 0.5 * r.width_m;
            continue;
        }
        const double bed = 0.5 * r.width_m + kRiverBedBankM;
        const double dist = mapgeo::DistToLine(r.points, e, n, std::max(bed, d.valley_half_width_m));
        double cut = 0.0;
        if (dist < d.valley_half_width_m && d.valley_depth_m > 0.0)
            cut = d.valley_depth_m * 0.5 * (1.0 + std::cos(kPi * dist / d.valley_half_width_m));
        if (dist < bed) cut += kRiverBedDepthM * noise::Smooth(1.0 - dist / bed);
        incision = std::max(incision, cut);
    }
    h -= incision;
    if (half > 0.0) {
        // A low inset floodplain fits the coarse regional triangles as well
        // as the close river mesh. A variable rock shoulder breaks up gorges.
        const double shore = std::max(0.0, nearest - half);
        const double support = std::clamp(grade * 160.0, 0.0, 62.0);
        const double weather = noise::Value(d.seed ^ 0x55f1u, e, n, 1150.0);
        const double relief = std::max(0.0, h - stage);
        const double canyon = noise::Smooth(std::clamp((relief - 36.0) / 240.0, 0.0, 1.0));
        const double reach = 960.0 + 540.0 * weather;
        const double ramp = noise::Smooth(std::clamp((shore - 170.0) / (reach - 170.0), 0.0, 1.0));
        const double wall = noise::Smooth(std::clamp((shore - 320.0 - 260.0 * weather) / 270.0, 0.0, 1.0));
        const double bed = stage - 2.15 - support + 1.55 * noise::Smooth(std::min(1.0, shore / 205.0));
        const double terrace = bed + 2.2 * noise::Smooth(std::clamp((shore - 155.0) / 245.0, 0.0, 1.0));
        h = terrace + (h - terrace) * (ramp + 0.64 * canyon * (wall - ramp));
        // The wide regional channel compensates for 250 m sampling. In a
        // detailed district that profile left the road down on the bed for
        // hundreds of metres beyond the visible water. Raise a dry bank on
        // the finer lattice, tapering the correction to zero at the seam.
        if (fine_banks && d.far_ground && shore>0.0) {
            const double edge=std::min({e-d.west_m,d.east_m-e,n-d.south_m,d.north_m-n});
            const double lip=stage-2.15-support+3.0*noise::Smooth(Clamp(shore/98.0,0.0,1.0));
            h+=std::max(0.0,lip-h)*noise::Smooth(Clamp(edge/800.0,0.0,1.0));
        }
    }
    // Under a lake the ground lies below its level, deepening from the shore over a kilometre.
    for (const MapLakeDef& l : d.lakes) {
        if (l.points.size() < 3 || !mapgeo::InPolygon(l.points, e, n)) continue;
        std::vector<MapPoint> shore = l.points;
        shore.push_back(l.points.front());
        const double from_shore = mapgeo::DistToLine(shore, e, n);
        h = std::min(h, l.level_m - 0.5 - l.depth_m * noise::Smooth(std::min(1.0, from_shore / 1000.0)));
    }
    return h;
}

// Where (east, north) lies off an ellipse's edge (negative inside), along the ray from its middle: the ellipse centred at
// (centre_e, centre_n), half length `rx` along `heading` (from north) and half width `ry` (a village pond's, A.3.34).
inline double EllipseEdgeDistance(double centre_e, double centre_n, double rx, double ry, double heading, double e, double n) {
    const double ue = std::sin(heading), un = std::cos(heading);
    const double de = e - centre_e, dn = n - centre_n;
    const double x = de * ue + dn * un, y = de * un - dn * ue;
    const double rho = std::hypot(x, y);
    if (rho < 1e-9) return -ry;
    return rho - rx * ry / std::hypot(ry * x / rho, rx * y / rho);
}

// ---------------------------------------------------------------------------------------------- the built map

class MapData {
public:
    // Bakes the ground and lays the map out. Takes a second or two for a 40 km map with its detail areas. The order
    // matters: the detail areas' ground fades its micro relief off the lines (the indices, with the country's lines
    // imported into the areas), and the map proper is laid before the detail areas' towns, which draw on their own
    // random streams, so the map proper's layout does not depend on them.
    static std::shared_ptr<const MapData> Build(MapDef def) {
        std::shared_ptr<MapData> m(new MapData(std::move(def)));
        m->Bake();
        m->SetLevels(false);
        m->ImportDetailLines();
        m->BuildIndices();
        m->BakeLanes();
        m->BuildWaterGrid();
        m->BakeDetail();
        m->Lay();
        m->LayDetailSettlements();
        m->BakeObstacles();
        return m;
    }
    MapData(const MapData&) = delete;             // DrawnLevels points into it
    MapData& operator=(const MapData&) = delete;

    const MapDef& Def() const { return def_; }
    const MapLayout& Layout() const { return layout_; }
    const MapGrid& CoreGrid() const { return core_; }
    const MapGrid& FarGrid() const { return far_; }
    // With a country's far ground (far_ground): its ground at its own grid spacing over its extent, and the land beyond
    // its borders at 4 km, 100 km out (the lattices the game draws there; empty without far_ground).
    const MapGrid& CountryGrid() const { return country_; }
    const MapGrid& BeyondGrid() const { return beyond_; }
    const MapGrid& ObstacleGrid() const { return obstacles_; }
    // The detail areas' ground and obstacle grids, in the order of Def().detail (roadmap R6).
    const std::vector<MapGrid>& DetailGrids() const { return detail_ground_; }
    const std::vector<MapGrid>& DetailObstacleGrids() const { return detail_obstacles_; }
    bool InDetail(double e, double n) const { return def_.InDetail(e, n); }
    // The country's roads, railways and rivers through the detail areas beyond the map proper, clipped to each area and
    // a kilometre round it (the country's ids; laid as strips and bridges, and kept clear of by the areas' towns). Not
    // in Def(): the route service and NearestRoad keep the country's own lines.
    struct DetailLines {
        std::vector<MapLineDef> roads, railways, rivers;
    };
    const DetailLines& ImportedLines() const { return detail_lines_; }
    // Whether the map lays the country's lines at (east, north) as its own (roadmap S9): in the map proper, in a detail
    // area, or in the kilometre round a detail area beyond the map proper that the country's lines are imported into
    // (ImportDetailLines). A drawing of the country's own lines leaves these places out, so no line is drawn twice.
    bool LaysCountryLinesAt(double e, double n) const {
        if (def_.InCore(e, n) || def_.InDetail(e, n)) return true;
        for (const MapDetailDef& a : def_.detail) {
            double w = 0.0, s = 0.0, ea = 0.0, nn = 0.0;
            if (ImportBox(a, w, s, ea, nn) && e >= w && e <= ea && n >= s && n <= nn) return true;
        }
        return false;
    }
    // The levelled sites (a centre, a radius, the height levelled to): what the ground is flattened for.
    struct Flat {
        double e, n, r, h;
    };
    const std::vector<Flat>& Flats() const { return flats_; }
    // Whether (east, north) lies within `clear_m` (under 125 m) of the edge of a road, railway or river (the map's and the
    // detail areas' imported ones), or of a river's: what the map's dressing keeps its trees off (scenery/map_dressing.hpp).
    // The plain's fields (farm_fields.hpp): the map's farmland sizes with the map's own seed.
    FieldGrid Fields() const {
        FieldGrid g = def_.farmland.fields;
        g.seed = Seed32(noise::Mix64(def_.seed ^ 0xF1E1D5ull));
        return g;
    }
    bool NearLine(double e, double n, double clear_m) const { return lines_.Near(e, n, clear_m); }
    // Whether (east, north) lies within `clear_m` of water: a river's strip, or a village pond's ellipse (A.3.37; the
    // layout keeps clear of the pond's whole capsule, water_, which reaches past the ellipse's ends onto its bank).
    bool NearWater(double e, double n, double clear_m) const {
        if (river_water_.Near(e, n, clear_m)) return true;
        for (const Pond& p : ponds_) {
            if (std::hypot(e - p.c.east_m, n - p.c.north_m) > p.rx + clear_m) continue;
            if (PondEdgeDistance(p, e, n) < clear_m) return true;
        }
        return false;
    }
    // Whether (east, north) is water (roadmap E9's sea areas; Terrain::WaterAt): on a river of the map or its detail
    // areas within half its width, in one of the map's lakes, or beyond the map proper on its country's lakes and rivers.
    // The village ponds are not (BuildWaterGrid leaves them out).
    bool WaterAt(double e, double n) const { return has_water_ && water_grid_.Maybe(e, n) && WaterAtExact(e, n); }
    // The same without the grid's quick no (what the grid is tested against).
    bool WaterAtExact(double e, double n) const {
        if (!has_water_) return false;
        if (river_water_.Near(e, n, 0.0)) return true;
        const bool beyond = def_.far_ground != nullptr && !def_.InCore(e, n);
        for (const LakeBox& b : lake_boxes_) {
            if ((b.country && !beyond) || e < b.w || e > b.e || n < b.s || n > b.n) continue;
            const MapLakeDef& l = b.country ? def_.far_ground->lakes[b.index] : def_.lakes[b.index];
            if (mapgeo::InPolygon(l.points, e, n)) return true;
        }
        return beyond && far_water_.Near(e, n, 0.0);
    }
    bool HasWater() const { return has_water_; }

    // The ground's lattices as they are drawn, finest first: the detail areas (roadmap R6), the map proper, the far
    // ground, the country's, the land beyond (those it has). A coarser level leaves out only the cells lying wholly
    // inside a finer level (DrawsCell), so no point is left without ground; the ground at a point is the finest level
    // covering it (LevelAt), on that cell's triangles. Every level's edges fall on the next coarser level's nodes (a
    // detail area's on the map proper's or the far ground's, the country's lattice grown to the 4 km beyond's), so a
    // coarse cell is wholly inside a finer level or wholly outside it, and every point of the ground is drawn by
    // exactly one cell (NoGroundDrawnTwice).
    // A finer level of detail anywhere is a level added here, never in the game alone.
    std::vector<const MapGrid*> DrawnLevels() const { return levels_; }
    // Whether level `level` of DrawnLevels draws its cell (c, r) (corners c..c+1, r..r+1): not wholly inside a finer one.
    bool DrawsCell(std::size_t level, int c, int r) const {
        if (level >= levels_.size()) return false;
        if (IsLaneTile(level)) return true;  // nothing finer under a lane's tile
        if (levels_[level] == &core_ && lane_tile_at_.count(LaneCellKey(c, r)) != 0) return false;
        const MapGrid& g = *levels_[level];
        const double w = g.EastOf(c), s = g.NorthOf(r), e = g.EastOf(c + 1), n = g.NorthOf(r + 1);
        for (std::size_t j = 0; j < level; ++j) {
            if (IsLaneTile(j)) continue;  // no cell but the core's lies wholly in one
            const MapGrid& f = *levels_[j];
            if (f.Covers(w, s) && f.Covers(e, s) && f.Covers(w, n) && f.Covers(e, n)) return false;
        }
        return true;
    }
    // The sunken lanes' tiles among DrawnLevels (A.3.34): each a core cell's square of finer ground, after the detail
    // areas and before the map proper; FinerLevelCount the levels before the map proper (the detail areas and the tiles).
    bool IsLaneTile(std::size_t level) const { return level >= lane_first_ && level < lane_end_; }
    std::size_t FinerLevelCount() const { return lane_end_; }
    // How deep the sunken lanes cut the ground at (east, north), 0 off them; how many there are.
    double LaneDepthAt(double e, double n) const {
        double d = 0.0;
        for (const Lane& l : lanes_) d = std::max(d, LaneCut(l, e, n));
        return d;
    }
    std::size_t LaneCount() const { return lanes_.size(); }
    // A lane's foot and head (east, north) and its depth at the deepest.
    void LaneEnds(std::size_t i, MapPoint& foot, MapPoint& head, double& depth_m) const {
        foot = lanes_[i].a;
        head = lanes_[i].b;
        depth_m = lanes_[i].depth_m;
    }

    // The villages' ponds (A.3.34): how many, and one's middle, half length and width, heading (the length's, from north),
    // and its water's level above sea level.
    std::size_t PondCount() const { return ponds_.size(); }
    void PondAt(std::size_t i, MapPoint& centre, double& half_length_m, double& half_width_m, double& heading_rad, double& level_m) const {
        const Pond& p = ponds_[i];
        centre = p.c;
        half_length_m = p.rx;
        half_width_m = p.ry;
        heading_rad = p.heading;
        level_m = p.level_m;
    }
    // How wet the ground at (east, north) is by a pond (A.3.35): 1 at its water's edge and under it, falling smoothly to 0
    // at kPondWetM beyond its shore (the ground's darker, smoother margin; presentation only).
    static constexpr double kPondWetM = 2.0;  // the wet margin beyond the shore (a game value)
    double PondWetness(double e, double n) const {
        double wet = 0.0;
        for (const Pond& p : ponds_) {
            if (std::hypot(e - p.c.east_m, n - p.c.north_m) >= p.reach_m) continue;
            const double t = std::clamp(PondEdgeDistance(p, e, n) / (p.shore_m + kPondWetM), 0.0, 1.0);
            wet = std::max(wet, 1.0 - t * t * (3.0 - 2.0 * t));
        }
        return wet;
    }

    // The level of DrawnLevels the ground at (east, north) is drawn by (-1: none, beyond every lattice: Analytic).
    int LevelAt(double e, double n) const {
        int index = -1;
        LevelGridAt(e, n, &index);
        return index;
    }

    // The ground's height above sea level at (east, north) of the map frame: on the triangles of the lattice drawn
    // there (LevelAt), the analytic ground beyond every lattice.
    double GroundHeight(double e, double n) const {
        const MapGrid* g = LevelGridAt(e, n, nullptr);
        return g != nullptr ? g->SampleTri(e, n) : Analytic(e, n);
    }

    // How high woods and buildings stand above the ground (roadmap E9): the tallest box whose footprint holds (east,
    // north), as it is laid (roadmap R6: no wider; a building's edge is its edge), anywhere on the map; beyond the map
    // proper and the detail areas where no box stands, in the far ground's towns the map does not lay out, a
    // representative clutter height (MapClutterDef).
    double ObstacleHeight(double e, double n) const {
        const double top = ObstacleTop(e, n);
        return top > Terrain::kNoObstacleTop ? std::max(0.0, top - GroundHeight(e, n)) : 0.0;
    }
    // The top of what stands at (east, north), above sea level (Terrain::kNoObstacleTop: nothing).
    double ObstacleTop(double e, double n) const {
        double top = Terrain::kNoObstacleTop;
        const FootCells* cells = CellsAt(e, n);
        if (cells != nullptr) {
            const std::size_t i = cells->Cell(e, n);
            for (std::uint32_t k = cells->first[i]; k < cells->first[i + 1]; ++k) {
                const Foot& f = feet_[cells->feet[k]];
                if (f.top > top && f.Holds(e, n)) top = std::max(top, f.TopAt(e, n));
            }
        } else {
            const auto it = loose_.find(CellKey(e, n, kLooseCellM));
            if (it != loose_.end()) {
                for (std::uint32_t k : it->second) {
                    const Foot& f = feet_[k];
                    if (f.top > top && f.Holds(e, n)) top = std::max(top, f.TopAt(e, n));
                }
            }
        }
        if (top > Terrain::kNoObstacleTop) return top;
        const double clutter = cells == nullptr ? Clutter(e, n) : 0.0;
        return clutter > 0.0 ? GroundHeight(e, n) + clutter : Terrain::kNoObstacleTop;
    }
    // No box over the ground segment from (e0, n0) to (e1, n1) stands higher than this (above sea level;
    // Terrain::kNoObstacleTop: none there), and `spacing_m` is the narrowest of those boxes' sides (no less than
    // kFootSpacingFloorM): what a path looks at them at (Terrain::ObstacleTopBoundM). The bound is the tallest top in the
    // 500 m blocks the segment's bounds reach and, when that is not already under `below_m` and the segment is short,
    // in its finer cells. The clutter of the towns not laid out is not a footprint: a path's own samples carry it.
    double ObstacleTopBound(double e0, double n0, double e1, double n1, double below_m, double& spacing_m) const {
        spacing_m = 0.0;
        const double w = std::min(e0, e1), ea = std::max(e0, e1), s = std::min(n0, n1), nn = std::max(n0, n1);
        double top = Terrain::kNoObstacleTop, side = 1e300;
        if (blocks_.Overlaps(w, s, ea, nn)) blocks_.Bound(w, s, ea, nn, top, side);
        if (top <= Terrain::kNoObstacleTop) return top;
        if (top >= below_m && (ea - w) * (nn - s) <= kFineBoundAreaM2) {  // short: the finer cells' bound
            double fine_top = Terrain::kNoObstacleTop, fine_side = 1e300;
            for (const FootCells& c : rects_) {
                if (c.Overlaps(w, s, ea, nn)) c.Bound(w, s, ea, nn, fine_top, fine_side);
            }
            // Some of it beyond every dense grid: the loose cells too.
            if (CellsAt(w, s) == nullptr || CellsAt(w, nn) == nullptr || CellsAt(ea, s) == nullptr || CellsAt(ea, nn) == nullptr) {
                for (long long y = CellIndex(s, kLooseCellM); y <= CellIndex(nn, kLooseCellM); ++y) {
                    for (long long x = CellIndex(w, kLooseCellM); x <= CellIndex(ea, kLooseCellM); ++x) {
                        const auto it = loose_.find(PairKey(x, y));
                        if (it == loose_.end()) continue;
                        for (std::uint32_t k : it->second) {
                            fine_top = std::max(fine_top, feet_[k].top);
                            fine_side = std::min(fine_side, feet_[k].side);
                        }
                    }
                }
            }
            top = fine_top;
            side = fine_side;
        }
        if (top > Terrain::kNoObstacleTop) spacing_m = side;
        return top;
    }
    // Every box over the ground segment from (e0, n0) to (e1, n1) whose top is no lower than `below_m`, told to `sink`
    // with where the segment goes in and comes out of its footprint (Terrain::ObstacleChords; roadmap R6's review: a ray
    // cutting a corner is not stepped over). The segment walks every cell it passes through (a corner clipped too) in
    // each dense grid it reaches and, unless it lies in one, the loose cells; a box is told once per grid, in the cell
    // where the walk first meets it. The clutter of the towns not laid out is not a footprint.
    void ObstacleChords(double e0, double n0, double e1, double n1, double below_m, ObstacleChordSink& sink) const {
        const double de = e1 - e0, dn = n1 - n0;
        bool going = true;
        const auto tell = [&](std::uint32_t k, double cell_in, double cell_out, double walk_in) {
            const Foot& f = feet_[k];
            if (f.top < below_m) return;
            double t_in = 0.0, t_out = 1.0;
            if (!f.Chord(e0, n0, de, dn, t_in, t_out)) return;
            const double first = std::max(t_in, walk_in);  // where the walk first meets it
            if (first < cell_in - kWalkEps || first > cell_out + kWalkEps) return;
            going = sink.Chord(t_in, t_out, f.TopAt(e0 + de * t_in, n0 + dn * t_in), f.TopAt(e0 + de * t_out, n0 + dn * t_out));
        };
        const double w = std::min(e0, e1), s = std::min(n0, n1), ea = std::max(e0, e1), nn = std::max(n0, n1);
        bool inside_one = false;
        for (const FootCells& c : rects_) {
            if (!going) return;
            if (!c.Overlaps(w, s, ea, nn)) continue;
            inside_one = inside_one || (c.Covers(e0, n0) && c.Covers(e1, n1));
            double walk_in = 0.0;
            WalkCells(e0, n0, e1, n1, c.west_m, c.south_m, c.cell_m, c.cols, c.rows, walk_in,
                      [&](long long col, long long row, double t0, double t1) {
                          const std::size_t i = static_cast<std::size_t>(row) * static_cast<std::size_t>(c.cols) + static_cast<std::size_t>(col);
                          if (c.top[i] < below_m) return true;
                          for (std::uint32_t k = c.first[i]; k < c.first[i + 1] && going; ++k) tell(c.feet[k], t0, t1, walk_in);
                          return going;
                      });
        }
        if (inside_one || !going || loose_.empty()) return;
        double walk_in = 0.0;
        WalkCells(e0, n0, e1, n1, 0.0, 0.0, kLooseCellM, -1, -1, walk_in, [&](long long col, long long row, double t0, double t1) {
            const auto it = loose_.find(PairKey(col, row));
            if (it == loose_.end()) return true;
            for (std::size_t j = 0; j < it->second.size() && going; ++j) tell(it->second[j], t0, t1, walk_in);
            return going;
        });
    }
    // The tallest box (its top over the ground at its centre) whose footprint comes within `radius_m` of (east, north);
    // 0: none. A spot's clearance looked at whole (roadmap R6's review: a house between a few points is not missed).
    double ObstacleHeightWithin(double e, double n, double radius_m) const {
        double most = 0.0;
        const auto near_enough = [&](std::uint32_t k) {
            const Foot& f = feet_[k];
            const double de = e - f.e, dn = n - f.n;
            double d = 0.0;
            if (f.round) {
                d = std::max(0.0, std::hypot(de, dn) - f.half_l);
            } else {
                const double u = std::max(0.0, std::fabs(de * f.sin_h + dn * f.cos_h) - f.half_l);
                const double v = std::max(0.0, std::fabs(de * f.cos_h - dn * f.sin_h) - f.half_w);
                d = std::hypot(u, v);
            }
            if (d <= radius_m) most = std::max(most, f.top0 - GroundHeight(f.e, f.n));
        };
        const double w = e - radius_m, ea = e + radius_m, s = n - radius_m, nn = n + radius_m;
        for (const FootCells& c : rects_) {
            if (!c.Overlaps(w, s, ea, nn)) continue;
            for (int r = c.Row(s); r <= c.Row(nn); ++r) {
                for (int col = c.Col(w); col <= c.Col(ea); ++col) {
                    const std::size_t i = static_cast<std::size_t>(r) * static_cast<std::size_t>(c.cols) + static_cast<std::size_t>(col);
                    for (std::uint32_t k = c.first[i]; k < c.first[i + 1]; ++k) near_enough(c.feet[k]);
                }
            }
        }
        for (long long y = CellIndex(s, kLooseCellM); y <= CellIndex(nn, kLooseCellM); ++y) {
            for (long long x = CellIndex(w, kLooseCellM); x <= CellIndex(ea, kLooseCellM); ++x) {
                const auto it = loose_.find(PairKey(x, y));
                if (it == loose_.end()) continue;
                for (std::uint32_t k : it->second) near_enough(k);
            }
        }
        return most;
    }
    // The narrowest side of any box that blocks sight (no less than kFootSpacingFloorM; 0: none), and the tallest top
    // of any (above sea level; Terrain::kNoObstacleTop: none).
    double NarrowestObstacle() const { return narrowest_m_; }
    double TallestObstacleTop() const { return tallest_top_m_; }
    // How high anything stands over the ground under it at most: a box's top over the lowest of its corners and its
    // middle with 5 m to spare, or the far ground's towns' clutter.
    double TallestObstacle() const { return tallest_m_; }
    // Below this a wall is not looked at finer (a revetment's 2.5 m bank): a game value.
    static constexpr double kFootSpacingFloorM = 4.0;

    // How far a site keeps the map's buildings and woods off its centre (its levelled ground reaches as far, but for an
    // airfield's and a town's sites).
    static double ClearanceOf(const MapSiteDef& s) { return SiteClearance(s); }

    // The river's surface where it passes (east, north).
    double WaterHeight(double e, double n) const {
        double distance = 0.5, stage = 0.0;
        const auto& rivers = def_.far_ground && !def_.InCore(e, n) ? def_.far_ground->rivers : def_.rivers;
        for (const auto& line : rivers) if (line.StageAt(e, n, distance, stage)) return stage;
        return std::max(Analytic(e, n) + kBedDepthM - 0.3, GroundHeight(e, n) + 0.3);
    }

    // The ground as the file shapes it (relief, hills, the valley, the flattened sites), before baking.
    double Analytic(double e, double n) const {
        double h = Natural(e, n);
        h = FitToLines(e, n, h);
        for (const Flat& f : flats_) {
            const double d = std::hypot(e - f.e, n - f.n);
            if (d >= f.r) continue;
            const double blend = std::min(0.4 * f.r, 500.0);  // level out to r - blend, then back to the ground
            const double w = d <= f.r - blend ? 1.0 : 1.0 - noise::Smooth((d - (f.r - blend)) / blend);
            h += (f.h - h) * w;
        }
        return h;
    }

private:
    static constexpr double kBedDepthM = kRiverBedDepthM;

    explicit MapData(MapDef def) : def_(std::move(def)) {}

    // The lattice drawing the ground at (east, north) and its place in DrawnLevels (null, -1: none).
    const MapGrid* LevelGridAt(double e, double n, int* index) const {
        for (std::size_t i = 0; i < levels_.size(); ++i) {
            if (i == lane_first_ && lane_end_ > lane_first_) {  // the lanes' tiles: by the core cell (A.3.34)
                const int tile = LaneTileAt(e, n);
                if (tile >= 0) {
                    if (index != nullptr) *index = static_cast<int>(lane_first_) + tile;
                    return levels_[lane_first_ + static_cast<std::size_t>(tile)];
                }
                i = lane_end_ - 1;
                continue;
            }
            if (levels_[i]->Covers(e, n)) {
                if (index != nullptr) *index = static_cast<int>(i);
                return levels_[i];
            }
        }
        if (index != nullptr) *index = -1;
        return nullptr;
    }

    // The drawn levels, finest first: the detail areas (once baked, by spacing), then the map proper, the far ground,
    // the country's lattice, the land beyond.
    void SetLevels(bool with_detail) {
        levels_.clear();
        if (with_detail) {
            std::vector<std::size_t> order(detail_ground_.size());
            for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::stable_sort(order.begin(), order.end(),
                             [this](std::size_t a, std::size_t b) { return detail_ground_[a].spacing_m < detail_ground_[b].spacing_m; });
            for (std::size_t i : order) {
                if (detail_ground_[i].cols > 1 && detail_ground_[i].rows > 1) levels_.push_back(&detail_ground_[i]);
            }
        }
        lane_first_ = levels_.size();
        for (const MapGrid& g : lane_tiles_) levels_.push_back(&g);
        lane_end_ = levels_.size();
        for (const MapGrid* g : {&core_, &far_, &country_, &beyond_}) {
            if (g->cols > 1 && g->rows > 1) levels_.push_back(g);
        }
    }

    static std::uint64_t HashId(const std::string& id) {  // FNV-1a
        std::uint64_t h = 0xCBF29CE484222325ull;
        for (char ch : id) {
            h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(ch));
            h *= 0x100000001B3ull;
        }
        return h;
    }

    // A box that blocks sight as the paths look it up (roadmap R6): its footprint (the turned rectangle, or the round
    // part's circle), its top above sea level, its narrowest side.
    struct Foot {
        // `top` its highest (what every bound reads); `top0` its top at its centre, rising `ge` and `gn` per metre east and
        // north (MapBox::rise_e, rise_n: a wood on a slope; 0 and top0 == top for anything level).
        double e = 0.0, n = 0.0, sin_h = 0.0, cos_h = 1.0, half_l = 0.0, half_w = 0.0, top = 0.0, side = 0.0;
        double top0 = 0.0, ge = 0.0, gn = 0.0;
        bool round = false;
        double TopAt(double pe, double pn) const { return top0 + ge * (pe - e) + gn * (pn - n); }
        bool Holds(double pe, double pn) const {
            const double de = pe - e, dn = pn - n;
            if (round) return de * de + dn * dn <= half_l * half_l;
            return std::fabs(de * sin_h + dn * cos_h) <= half_l && std::fabs(de * cos_h - dn * sin_h) <= half_w;
        }
        // Where the ground segment from (e0, n0) along (de, dn) (t from 0 to 1) is inside it: [t_in, t_out]. False:
        // never.
        bool Chord(double e0, double n0, double de, double dn, double& t_in, double& t_out) const {
            const double we = e0 - e, wn = n0 - n;
            t_in = 0.0;
            t_out = 1.0;
            if (round) {
                const double a = de * de + dn * dn, b = 2.0 * (we * de + wn * dn), c = we * we + wn * wn - half_l * half_l;
                if (a < 1e-18) return c <= 0.0;
                const double disc = b * b - 4.0 * a * c;
                if (disc < 0.0) return false;
                const double root = std::sqrt(disc);
                t_in = std::max(0.0, (-b - root) / (2.0 * a));
                t_out = std::min(1.0, (-b + root) / (2.0 * a));
                return t_in <= t_out;
            }
            // The slabs along its length and across its width.
            const double p0[2] = {we * sin_h + wn * cos_h, we * cos_h - wn * sin_h};
            const double dp[2] = {de * sin_h + dn * cos_h, de * cos_h - dn * sin_h};
            const double half[2] = {half_l, half_w};
            for (int k = 0; k < 2; ++k) {
                if (std::fabs(dp[k]) < 1e-12) {
                    if (std::fabs(p0[k]) > half[k]) return false;
                    continue;
                }
                double ta = (-half[k] - p0[k]) / dp[k], tb = (half[k] - p0[k]) / dp[k];
                if (ta > tb) std::swap(ta, tb);
                t_in = std::max(t_in, ta);
                t_out = std::min(t_out, tb);
                if (t_in > t_out) return false;
            }
            return true;
        }
        // Its bounds' half extents east and north.
        double HalfE() const { return round ? half_l : half_l * std::fabs(sin_h) + half_w * std::fabs(cos_h); }
        double HalfN() const { return round ? half_l : half_l * std::fabs(cos_h) + half_w * std::fabs(sin_h); }
    };
    // Which footprints reach each cell of a rectangle (the map proper, a detail area), and per cell the tallest top and
    // the narrowest side among them.
    struct FootCells {
        double west_m = 0.0, south_m = 0.0, cell_m = 50.0;
        int cols = 0, rows = 0;
        std::vector<std::uint32_t> first;  // cols * rows + 1: the cell's footprints are feet[first[i] .. first[i + 1])
        std::vector<std::uint32_t> feet;
        std::vector<double> top, side;
        bool Covers(double e, double n) const {
            return e >= west_m && n >= south_m && e < west_m + cell_m * cols && n < south_m + cell_m * rows;
        }
        bool Overlaps(double w, double s, double e, double n) const {
            return e >= west_m && n >= south_m && w < west_m + cell_m * cols && s < south_m + cell_m * rows;
        }
        int Col(double e) const { return std::max(0, std::min(cols - 1, static_cast<int>(std::floor((e - west_m) / cell_m)))); }
        int Row(double n) const { return std::max(0, std::min(rows - 1, static_cast<int>(std::floor((n - south_m) / cell_m)))); }
        std::size_t Cell(double e, double n) const {
            return static_cast<std::size_t>(Row(n)) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(Col(e));
        }
        void Bound(double w, double s, double e, double n, double& top_m, double& side_m) const {
            for (int r = Row(s); r <= Row(n); ++r) {
                for (int c = Col(w); c <= Col(e); ++c) {
                    const std::size_t i = static_cast<std::size_t>(r) * static_cast<std::size_t>(cols) + static_cast<std::size_t>(c);
                    if (top[i] <= Terrain::kNoObstacleTop) continue;
                    top_m = std::max(top_m, top[i]);
                    side_m = std::min(side_m, side[i]);
                }
            }
        }
    };
    // The dense cells holding (east, north): a detail area's, else the map proper's; null beyond them (the loose cells).
    const FootCells* CellsAt(double e, double n) const {
        for (const FootCells& c : rects_) {
            if (c.Covers(e, n)) return &c;
        }
        return nullptr;
    }
    static long long CellIndex(double v, double cell_m) { return static_cast<long long>(std::floor(v / cell_m)); }
    static long long PairKey(long long x, long long y) { return x * 2000003LL + y; }
    static long long CellKey(double e, double n, double cell_m) { return PairKey(CellIndex(e, cell_m), CellIndex(n, cell_m)); }
    // The cells of a lattice (west, south, cell; cols and rows, or -1: unbounded) the ground segment from (e0, n0) to
    // (e1, n1) passes through, in order, every one: `visit(col, row, t_in, t_out)`, the segment's fractions in it;
    // false stops. `walk_in`: where the segment comes into a bounded lattice (0 when it starts inside).
    template <class Visit>
    static void WalkCells(double e0, double n0, double e1, double n1, double west, double south, double cell, long long cols,
                          long long rows, double& walk_in, Visit visit) {
        const double de = e1 - e0, dn = n1 - n0;
        double ta = 0.0, tb = 1.0;
        if (cols > 0 && rows > 0) {  // clipped to the lattice
            const double lo[2] = {west, south};
            const double hi[2] = {west + cell * static_cast<double>(cols), south + cell * static_cast<double>(rows)};
            const double p0[2] = {e0, n0}, dp[2] = {de, dn};
            for (int k = 0; k < 2; ++k) {
                if (std::fabs(dp[k]) < 1e-12) {
                    if (p0[k] < lo[k] || p0[k] > hi[k]) return;
                    continue;
                }
                double t0 = (lo[k] - p0[k]) / dp[k], t1 = (hi[k] - p0[k]) / dp[k];
                if (t0 > t1) std::swap(t0, t1);
                ta = std::max(ta, t0);
                tb = std::min(tb, t1);
            }
            if (ta > tb) return;
        }
        walk_in = ta;
        const auto index = [&](double v, double origin, long long count) {
            long long i = static_cast<long long>(std::floor((v - origin) / cell));
            if (count > 0) i = std::max(0LL, std::min(count - 1, i));
            return i;
        };
        const double start = ta + std::min(1e-9, 0.5 * (tb - ta));  // the start cell from a point just inside, off an edge
        long long cx = index(e0 + de * start, west, cols), cy = index(n0 + dn * start, south, rows);
        const long long step_x = de > 0.0 ? 1 : -1, step_y = dn > 0.0 ? 1 : -1;
        constexpr double kNever = 1e300;
        const auto next_edge = [&](long long ci, long long step, double origin, double p, double d) {
            if (std::fabs(d) < 1e-12) return kNever;
            const double edge = origin + cell * static_cast<double>(step > 0 ? ci + 1 : ci);
            return (edge - p) / d;
        };
        double tx = next_edge(cx, step_x, west, e0, de), ty = next_edge(cy, step_y, south, n0, dn);
        const double dtx = std::fabs(de) < 1e-12 ? kNever : cell / std::fabs(de);
        const double dty = std::fabs(dn) < 1e-12 ? kNever : cell / std::fabs(dn);
        double t = ta;
        const long long most = 4 + static_cast<long long>(std::fabs(de) / cell) + static_cast<long long>(std::fabs(dn) / cell);
        for (long long guard = 0; guard <= most; ++guard) {
            const double t_out = std::min({tx, ty, tb});
            if (!visit(cx, cy, t, t_out)) return;
            if (t_out >= tb) return;
            t = t_out;
            if (tx <= ty) {
                cx += step_x;
                tx += dtx;
            } else {
                cy += step_y;
                ty += dty;
            }
            if (cols > 0 && (cx < 0 || cx >= cols || cy < 0 || cy >= rows)) return;
        }
    }
    static constexpr double kWalkEps = 1e-9;              // of a segment: a cut met on a cell's edge is told in both cells
    static constexpr double kLooseCellM = 50.0;           // beyond the map proper and the detail areas
    static constexpr double kPitWaterClearM = 25.0;       // a gun pit no nearer the water (a game value)
    static constexpr double kBlockM = 500.0;              // the coarse bound's blocks
    static constexpr double kFineBoundAreaM2 = 250000.0;  // a segment whose bounds are no larger is bounded by the finer cells

    // Beyond the map proper and the detail areas where no box stands: the clutter of the far ground's towns the map does
    // not lay out.
    double Clutter(double e, double n) const {
        for (const ClutterTown& t : clutter_towns_) {
            if (std::fabs(e - t.e) >= t.r || std::fabs(n - t.n) >= t.r) continue;
            const double d = std::hypot(e - t.e, n - t.n);
            if (d < t.r) return def_.clutter.HeightOf(TownClutterClass(t.village ? "village" : "town", d, t.r, def_.clutter.dense_share));
        }
        return 0.0;
    }
    static long long CanopyKey(double e, double n) {
        return static_cast<long long>(std::floor(e / 10.0)) * 2000003LL + static_cast<long long>(std::floor(n / 10.0));
    }

    // Relief, hills and the river valley: the ground before the sites are levelled.
    double Natural(double e, double n) const { return NaturalGround(def_, e, n, true); }

public:
    // The hill country's land use at a point (A.5 step 4, MapLandUseDef): a wood on a steep side or a crest.
    bool LandUseWood(double e, double n) const {
        const MapLandUseDef& u = def_.land_use;
        if (!u.laid || !def_.landform.bake) return false;
        const LandformBake& bake = *def_.landform.bake;
        if (!bake.Inside(e, n) || bake.Height(e, n) < u.min_relief_m) return false;
        const std::uint64_t ls = noise::Mix64(def_.seed ^ 0x4C414E44555345ull);  // "LANDUSE"
        const double threshold = u.wood_slope_deg + u.wood_slope_spread_deg * (2.0 * noise::Fbm(ls, e, n, 700.0, 2) - 1.0);
        if (bake.SlopeDeg(e, n) >= threshold) return true;
        return bake.Rise(e, n, 250.0) >= u.crest_rise_m && noise::Value(ls + 1, e, n, 900.0) < u.crest_share;
    }
    // Meadow: a wet valley floor, or a slope too steep to plough that is not wooded.
    bool LandUseMeadow(double e, double n) const { return LandUseGrass(e, n) != GrassUse::None; }
    // Which use the meadow there is put to (L13 step 1, A.3.39): a wet floor mown for hay or, in patches, left unmown; a
    // steep slope grazed near a village or a farmstead, else left to tall grass. None off the meadows.
    enum class GrassUse { None, Hay, Pasture, Tall };
    GrassUse LandUseGrass(double e, double n) const {
        const MapLandUseDef& u = def_.land_use;
        if (!u.laid || !def_.landform.bake) return GrassUse::None;
        const LandformBake& bake = *def_.landform.bake;
        if (!bake.Inside(e, n) || bake.Height(e, n) < u.min_relief_m) return GrassUse::None;
        const std::uint64_t gs = noise::Mix64(def_.seed ^ 0x4752415353ull);  // "GRASS"
        if (bake.Wetness(e, n) >= u.meadow_wetness) return noise::Value(gs, e, n, 300.0) < u.wet_tall_cut ? GrassUse::Tall : GrassUse::Hay;
        if (bake.SlopeDeg(e, n) < u.meadow_slope_deg) return GrassUse::None;
        return GrazedWithin(e, n, u.graze_m * (0.75 + 0.5 * noise::Value(gs + 1, e, n, 600.0))) ? GrassUse::Pasture : GrassUse::Tall;
    }
    // Whether (east, north) lies within `reach_m` of a village's edge or of a farmstead (its stock grazes that far).
    bool GrazedWithin(double e, double n, double reach_m) const {
        if (NearSettlement(e, n, reach_m)) return true;
        for (const Farmstead& f : farmsteads_) {
            if (std::hypot(e - f.e, n - f.n) < reach_m) return true;
        }
        return false;
    }

private:

    static double SiteClearance(const MapSiteDef& s) {
        if (s.kind == "airfield") return 0.5 * s.runway_length_m + 400.0;
        if (s.kind == "mine") return 180.0;
        if (s.kind == "grain_mill" || s.kind == "waterworks" || s.kind == "substation") return 110.0;
        if (s.kind == "power_station" ) return 450.0;
        if (s.kind == "osa_position" || s.kind == "factory") return 260.0;
        if (s.kind == "fuel_depot" || s.kind == "sam_site" || s.kind == "technical_battery" || s.kind == "barracks") return 220.0;
        if (s.kind == "dummy_position" || s.kind == "field_post" || s.kind == "radar_post" || s.kind == "station") return 140.0;
        if (s.kind == "gun_site") return 100.0;
        if (s.kind == "bunker") return 80.0;
        return 35.0;  // a tower
    }

    static double SiteFlatRadius(const MapSiteDef& s) {
        if (s.kind == "airfield") return 0.5 * s.runway_length_m + 600.0;
        if (s.kind == "factory") return 207.0;
        if (s.kind == "station") return 116.0;
        if (s.kind == "tower" || s.kind == "barracks") return 0.0;  // in a town
        return SiteClearance(s);
    }

    // ------------------------------------------------------------------ sunken lanes (A.5 step 5, A.3.34)

    // A lane: from its foot (where it fans out, downhill) to its head, deepest at `peak` (the share of the way up, where
    // the slope under it was steepest), its floor and its banks.
    struct Lane {
        MapPoint a, b;
        double depth_m = 0.0, peak = 0.5, floor_half_m = 2.0, bank_run = 1.5;
        double Reach() const { return floor_half_m + bank_run * depth_m; }
    };
    // How deep lane `l` cuts the ground at (east, north): its depth along it rising from nothing at the foot to the full
    // depth at the peak and falling to nothing at the head (smoothstep each way); across, the floor at that depth and the
    // banks rounded up to the ground over `bank_run` per metre of it. 0 off the lane.
    static double LaneCut(const Lane& l, double e, double n) {
        const double dx = l.b.east_m - l.a.east_m, dy = l.b.north_m - l.a.north_m, len2 = dx * dx + dy * dy;
        if (len2 <= 0.0) return 0.0;
        const double t = ((e - l.a.east_m) * dx + (n - l.a.north_m) * dy) / len2;
        if (t <= 0.0 || t >= 1.0) return 0.0;
        const double x = std::fabs((e - l.a.east_m) * dy - (n - l.a.north_m) * dx) / std::sqrt(len2);
        const double along = t < l.peak ? noise::Smooth(t / l.peak) : noise::Smooth((1.0 - t) / (1.0 - l.peak));
        const double d = l.depth_m * along;
        if (d <= 0.0) return 0.0;
        if (x <= l.floor_half_m) return d;
        const double run = l.bank_run * d;
        if (x >= l.floor_half_m + run) return 0.0;
        return d * (1.0 - noise::Smooth((x - l.floor_half_m) / run));
    }
    // A village's pond: its middle, half length and width, the length's heading, the water's level, its bed's depth, its
    // bank's run, and how far from its middle it changes the ground (its bank and any dam).
    struct Pond {
        MapPoint c;
        double rx = 16.0, ry = 10.0, heading = 0.0, level_m = 0.0, depth_m = 1.5, shore_m = 4.0, reach_m = 0.0;
        std::string id;
    };
    static constexpr double kPondFreeboardM = 0.3;  // its bank's top over the water (a game value)
    static constexpr double kPondCrestM = 2.0;      // a dam's crest beyond its bank before it falls at 1 in 2 (a game value)
    // Where (east, north) lies off the pond's edge (negative inside), along the ray from its middle.
    static double PondEdgeDistance(const Pond& p, double e, double n) {
        return EllipseEdgeDistance(p.c.east_m, p.c.north_m, p.rx, p.ry, p.heading, e, n);
    }
    // The ground at (east, north) with the pond, `h` the ground there without it: under the water its bed, from the water's
    // edge at 0.15 m under the water up over shore_m to the ground round it, and where that ground lies lower than the
    // bank's top (the water's level and the freeboard), a dam (its crest kPondCrestM wide, then falling at 1 in 2 to it).
    static double PondGround(const Pond& p, double e, double n, double h) {
        if (std::hypot(e - p.c.east_m, n - p.c.north_m) >= p.reach_m) return h;
        const double d = PondEdgeDistance(p, e, n);
        const double edge = p.level_m - 0.15;
        if (d < 0.0) return std::min(h, edge - p.depth_m * noise::Smooth(Clamp(-d / (0.6 * p.ry), 0.0, 1.0)));
        const double top = p.level_m + kPondFreeboardM;
        if (d <= p.shore_m) return edge + (std::max(h, top) - edge) * noise::Smooth(d / p.shore_m);
        return std::max(h, top - 0.5 * std::max(0.0, d - p.shore_m - kPondCrestM));
    }
    static long long LaneCellKey(long long c, long long r) { return c * 1000003LL + r; }
    static constexpr double kLaneClimbShare = 0.5;  // a lane runs on while the ground climbs at this share of a track's grade
    static constexpr double kLaneMinLengthM = 50.0;  // shorter, no lane (game values)
    // The tile drawing (east, north) (an index into lane_tiles_), -1: none.
    int LaneTileAt(double e, double n) const {
        if (lane_tile_at_.empty()) return -1;
        const long long c = static_cast<long long>(std::floor((e - core_.west_m) / core_.spacing_m));
        const long long r = static_cast<long long>(std::floor((n - core_.south_m) / core_.spacing_m));
        const auto it = lane_tile_at_.find(LaneCellKey(c, r));
        return it == lane_tile_at_.end() ? -1 : it->second;
    }

    // Each farm track's line inside the map proper, as the fields lay them (a share of the long sides between parcels, each
    // estate's own, clipped to its square): fn(p, q).
    template <class F>
    void ForEachTrackLine(F&& fn) const {
        const MapFarmlandDef& fd = def_.farmland;
        const FieldGrid grid = Fields();
        const double est = grid.estate_m;
        const std::uint32_t tag = grid.seed ^ 0x7A5C0DEu;
        const double cx0 = def_.west_m, cx1 = def_.east_m, cy0 = def_.south_m, cy1 = def_.north_m;
        for (std::int32_t iy = static_cast<std::int32_t>(std::floor(cy0 / est)); iy <= static_cast<std::int32_t>(std::floor(cy1 / est)); ++iy) {
            for (std::int32_t ix = static_cast<std::int32_t>(std::floor(cx0 / est)); ix <= static_cast<std::int32_t>(std::floor(cx1 / est)); ++ix) {
                const FieldEstate e = EstateAt(grid, ix, iy);
                const double sh = std::sin(e.heading_rad), ch = std::cos(e.heading_rad);
                const double xs[2] = {ix * est, (ix + 1) * est}, ys[2] = {iy * est, (iy + 1) * est};
                double vmin = 1e18, vmax = -1e18, umin = 1e18, umax = -1e18;
                for (double x : xs) {
                    for (double y : ys) {
                        const double u = x * sh + y * ch, v = x * ch - y * sh;
                        vmin = std::min(vmin, v);
                        vmax = std::max(vmax, v);
                        umin = std::min(umin, u);
                        umax = std::max(umax, u);
                    }
                }
                for (std::int32_t k = static_cast<std::int32_t>(std::ceil(vmin / e.width_m)); k * e.width_m <= vmax; ++k) {
                    if (Unit24(FieldHash(tag, ix * 1031 + k, iy)) >= fd.track_share) continue;
                    const double v = k * e.width_m;
                    MapPoint p{umin * sh + v * ch, umin * ch - v * sh}, q{umax * sh + v * ch, umax * ch - v * sh};
                    // The estate's square (an estate's border cuts the fields, and its rows are its own), inside the map proper.
                    if (!ClipSegment(std::max(xs[0], cx0), std::max(ys[0], cy0), std::min(xs[1], cx1), std::min(ys[1], cy1), p, q)) continue;
                    fn(p, q);
                }
            }
        }
    }

    // An empty tile of finer ground on the core cell `key`, `per` of its cells to a side.
    MapGrid TileOf(long long key, int per, double spacing) const {
        const long long r = key % 1000003LL, c = key / 1000003LL;
        MapGrid g;
        g.spacing_m = spacing;
        g.west_m = core_.EastOf(static_cast<int>(c));
        g.south_m = core_.NorthOf(static_cast<int>(r));
        g.cols = per + 1;
        g.rows = per + 1;
        g.values.assign(static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows), 0.0);
        return g;
    }

    // The sunken lanes (A.3.34): along each farm track's line, sampled every 25 m on the map proper's ground, each climb
    // steeper than a track's grade (the steps in a row that are) is a lane if it draws one (`lane_share`) and rises enough,
    // from a sample below it (its foot, where the wash fans out) to a sample above (its head), in the open: in the map
    // proper, out of the detail areas, off the lines, the water, the brooks, the named forests, the towns, the marshes,
    // the sites and the hills' woods. Its tiles: every core cell its banks reach, none shared with another lane (the later
    // one is dropped), each the core's triangles at `lane_grid_m` less the lane's cut, so its edges are the core's.
    void BakeLanes() {
        const MapLandUseDef& u = def_.land_use;
        if (!u.laid || !def_.landform.bake || !def_.farmland.laid || core_.cols < 2) return;
        const MapGrid& core = core_;
        const double cell = core_.spacing_m;
        const int per = static_cast<int>(std::lround(cell / u.lane_grid_m));
        if (per < 2 || std::fabs(per * u.lane_grid_m - cell) > 1e-6) return;  // the tiles' nodes must fall on the core's
        constexpr double kStepM = 25.0;
        const std::uint32_t tag = Fields().seed ^ 0x1A4E5u;
        mapgeo::SegmentIndex brooks(250.0);
        for (const MapBrookDef& b : def_.landform.bake->brooks) brooks.Add(b.points, 2.0);
        std::vector<std::vector<long long>> cells_of;
        std::unordered_set<long long> taken;
        int line_index = 0;
        const auto open = [&](double e, double n, double reach) {
            if (!def_.InCore(e, n) || def_.DetailAt(e, n) != nullptr) return false;
            if (lines_.Near(e, n, reach + 5.0) || water_.Near(e, n, reach + 12.0) || brooks.Near(e, n, reach + 10.0)) return false;
            if (InForest(e, n) || NearSettlement(e, n, reach + 40.0) || !occupied_.Free(e, n, reach + 20.0) || LandUseWood(e, n)) return false;
            for (const MapPolygonDef& m : def_.marshes) {
                if (mapgeo::InPolygon(m.points, e, n)) return false;
            }
            return true;
        };
        const auto try_lane = [&](const std::vector<MapPoint>& pts, const std::vector<double>& h, std::size_t s0, std::size_t s1,
                                  std::size_t steepest) {
            const std::uint32_t draw = FieldHash(tag, line_index, static_cast<std::int32_t>(s0));
            if (u.lane_share <= 0.0 || Unit24(draw) >= u.lane_share || std::fabs(h[s1] - h[s0]) < u.lane_min_rise_m) return;
            Lane l;
            const bool up = h[s1] >= h[s0];
            l.a = up ? pts[s0] : pts[s1];
            l.b = up ? pts[s1] : pts[s0];
            const double len = std::hypot(l.b.east_m - l.a.east_m, l.b.north_m - l.a.north_m);
            if (len < kLaneMinLengthM) return;
            const MapPoint mid{0.5 * (pts[steepest].east_m + pts[steepest + 1].east_m), 0.5 * (pts[steepest].north_m + pts[steepest + 1].north_m)};
            l.peak = Clamp(std::hypot(mid.east_m - l.a.east_m, mid.north_m - l.a.north_m) / len, 0.2, 0.8);
            l.depth_m = u.lane_depth_m * std::pow(u.lane_depth_spread, 2.0 * Unit24(Hash32(draw ^ 0x9u)) - 1.0);
            l.floor_half_m = 0.5 * u.lane_floor_m;
            l.bank_run = u.lane_bank_run;
            const double reach = l.Reach();
            const int k = std::max(1, static_cast<int>(std::ceil(len / 10.0)));
            for (int i = 0; i <= k; ++i) {
                const double f = static_cast<double>(i) / k;
                if (!open(l.a.east_m + (l.b.east_m - l.a.east_m) * f, l.a.north_m + (l.b.north_m - l.a.north_m) * f, reach)) return;
            }
            // The core cells its banks reach: any whose centre lies within the reach and half a cell's diagonal.
            std::vector<long long> cells;
            const auto col = [&](double e) { return static_cast<long long>(std::floor((e - core_.west_m) / cell)); };
            const auto row = [&](double n) { return static_cast<long long>(std::floor((n - core_.south_m) / cell)); };
            const double grow = reach + cell;
            for (long long r = row(std::min(l.a.north_m, l.b.north_m) - grow); r <= row(std::max(l.a.north_m, l.b.north_m) + grow); ++r) {
                for (long long c = col(std::min(l.a.east_m, l.b.east_m) - grow); c <= col(std::max(l.a.east_m, l.b.east_m) + grow); ++c) {
                    const double ce = core_.west_m + (static_cast<double>(c) + 0.5) * cell, cn = core_.south_m + (static_cast<double>(r) + 0.5) * cell;
                    if (mapgeo::DistToSegment(ce, cn, l.a.east_m, l.a.north_m, l.b.east_m, l.b.north_m) >= reach + 0.7072 * cell) continue;
                    if (c < 0 || r < 0 || c >= core_.cols - 1 || r >= core_.rows - 1 || taken.count(LaneCellKey(c, r)) != 0) return;
                    for (int corner = 0; corner < 4; ++corner) {
                        const double e = core_.west_m + static_cast<double>(c + (corner & 1)) * cell, n = core_.south_m + static_cast<double>(r + (corner >> 1)) * cell;
                        if (!def_.InCore(e, n) || def_.DetailAt(e, n) != nullptr) return;
                    }
                    cells.push_back(LaneCellKey(c, r));
                }
            }
            for (long long key : cells) taken.insert(key);
            lanes_.push_back(l);
            cells_of.push_back(std::move(cells));
        };
        ForEachTrackLine([&](const MapPoint& p, const MapPoint& q) {
            ++line_index;
            const double len = std::hypot(q.east_m - p.east_m, q.north_m - p.north_m);
            const std::size_t steps = static_cast<std::size_t>(std::max(1, static_cast<int>(std::ceil(len / kStepM))));
            std::vector<MapPoint> pts;
            std::vector<double> h;
            for (std::size_t i = 0; i <= steps; ++i) {
                const double f = static_cast<double>(i) / static_cast<double>(steps);
                pts.push_back({p.east_m + (q.east_m - p.east_m) * f, p.north_m + (q.north_m - p.north_m) * f});
                h.push_back(GroundHeight(pts.back().east_m, pts.back().north_m));
            }
            const double step_m = len / static_cast<double>(steps);
            const auto steep = [&](std::size_t i) { return std::fabs(h[i + 1] - h[i]) > u.max_grade_track * step_m; };
            std::size_t i = 0;
            while (i < steps) {
                if (!steep(i)) {
                    ++i;
                    continue;
                }
                std::size_t j = i, steepest = i;
                while (j < steps && steep(j)) {
                    if (std::fabs(h[j + 1] - h[j]) > std::fabs(h[steepest + 1] - h[steepest])) steepest = j;
                    ++j;
                }
                // The whole climb: on down and up from the steep steps while the ground still climbs the same way at half a
                // track's grade or more (a lane runs the length of its slope, De Geeter et al.'s mean 285 m), and a step
                // beyond each end (its head, and its foot where the wash fans out).
                const double sign = h[j] >= h[i] ? 1.0 : -1.0;
                const auto climbs = [&](std::size_t k) { return sign * (h[k + 1] - h[k]) > kLaneClimbShare * u.max_grade_track * step_m; };
                std::size_t s0 = i, s1 = j;
                while (s0 > 0 && climbs(s0 - 1)) --s0;
                while (s1 < steps && climbs(s1)) ++s1;
                try_lane(pts, h, s0 > 0 ? s0 - 1 : 0, std::min(s1 + 1, steps), steepest);
                i = std::max(j, s1);
            }
        });
        // The villages' ponds (A.3.34): one by each village of the map proper, in the lowest open ground round its edge (16
        // bearings at three distances), long along the contour there, its water the lowest of its rim less pond_drop_m;
        // passed over where a dam would be higher than pond_max_dam_m, or its ground touches a lane's or another's.
        std::vector<std::vector<long long>> pond_cells_of;
        // A pond's ground: in the map proper, out of the detail areas, off the lines (its village's streets), the water, the
        // brooks, the named forests, the hills' woods, the marshes and the sites.
        const auto pond_open = [&](double e, double n, double reach) {
            if (!def_.InCore(e, n) || def_.DetailAt(e, n) != nullptr) return false;
            if (lines_.Near(e, n, reach + 3.0) || water_.Near(e, n, reach + 15.0) || brooks.Near(e, n, reach + 5.0)) return false;
            if (InForest(e, n) || LandUseWood(e, n) || !occupied_.Free(e, n, reach + 10.0)) return false;
            for (const MapPolygonDef& m : def_.marshes) {
                if (mapgeo::InPolygon(m.points, e, n)) return false;
            }
            return true;
        };
        for (const MapSettlementDef& s : def_.settlements) {
            if (s.kind != "village" || !def_.InCore(s.centre.east_m, s.centre.north_m) || u.pond_radius_m <= 0.0) continue;
            const std::uint32_t draw = FieldHash(tag ^ 0x90D5u, static_cast<std::int32_t>(std::llround(s.centre.east_m)), static_cast<std::int32_t>(std::llround(s.centre.north_m)));
            Pond pond;
            pond.id = s.id;
            pond.rx = u.pond_radius_m * (0.8 + 0.4 * Unit24(draw));
            pond.ry = pond.rx * u.pond_aspect;
            pond.depth_m = u.pond_depth_m;
            pond.shore_m = u.pond_shore_m;
            struct Spot {
                double h, e, n;
            };
            std::vector<Spot> spots;
            for (const double share : {0.6, 0.85, 1.1}) {
                for (int k = 0; k < 16; ++k) {
                    const double b = 2.0 * kPi * (k + 0.5 * Unit24(Hash32(draw ^ static_cast<std::uint32_t>(k)))) / 16.0;
                    const double e = s.centre.east_m + (share * s.radius_m) * std::sin(b), n = s.centre.north_m + (share * s.radius_m) * std::cos(b);
                    if (pond_open(e, n, pond.rx + pond.shore_m)) spots.push_back({core.SampleTri(e, n), e, n});
                }
            }
            std::sort(spots.begin(), spots.end(), [](const Spot& x, const Spot& y) { return x.h < y.h; });
            for (const Spot& spot : spots) {
                pond.c = {spot.e, spot.n};
                // Along the contour: across the slope's fall.
                const double ge = core.SampleTri(spot.e + 20.0, spot.n) - core.SampleTri(spot.e - 20.0, spot.n);
                const double gn = core.SampleTri(spot.e, spot.n + 20.0) - core.SampleTri(spot.e, spot.n - 20.0);
                pond.heading = std::hypot(ge, gn) > 1e-6 ? std::atan2(-gn, ge) : 0.0;
                const double ue = std::sin(pond.heading), un = std::cos(pond.heading);
                double rim = 1e18, ring = 1e18;
                for (int k = 0; k < 32; ++k) {
                    const double a = 2.0 * kPi * k / 32.0;
                    const double x = std::cos(a), y = std::sin(a);
                    for (const double out : {0.0, pond.shore_m}) {
                        const double xe = (pond.rx + out) * x, ye = (pond.ry + out) * y;
                        const double h = core.SampleTri(spot.e + xe * ue + ye * un, spot.n + xe * un - ye * ue);
                        if (out == 0.0) rim = std::min(rim, h);
                        else ring = std::min(ring, h);
                    }
                }
                pond.level_m = rim - u.pond_drop_m;
                const double dam = std::max(0.0, pond.level_m + kPondFreeboardM - ring);
                if (dam > u.pond_max_dam_m) continue;
                pond.reach_m = pond.rx + pond.shore_m + kPondCrestM + 2.0 * dam + 4.0;
                std::vector<long long> cells;
                bool fits = true;
                const auto col = [&](double e) { return static_cast<long long>(std::floor((e - core_.west_m) / cell)); };
                const auto row = [&](double n) { return static_cast<long long>(std::floor((n - core_.south_m) / cell)); };
                for (long long r = row(spot.n - pond.reach_m - cell); fits && r <= row(spot.n + pond.reach_m + cell); ++r) {
                    for (long long c = col(spot.e - pond.reach_m - cell); fits && c <= col(spot.e + pond.reach_m + cell); ++c) {
                        const double ce = core_.west_m + (static_cast<double>(c) + 0.5) * cell, cn = core_.south_m + (static_cast<double>(r) + 0.5) * cell;
                        if (std::hypot(ce - spot.e, cn - spot.n) >= pond.reach_m + 0.7072 * cell) continue;
                        fits = c >= 0 && r >= 0 && c < core_.cols - 1 && r < core_.rows - 1 && taken.count(LaneCellKey(c, r)) == 0;
                        for (int corner = 0; fits && corner < 4; ++corner) {
                            const double e = core_.west_m + static_cast<double>(c + (corner & 1)) * cell, n = core_.south_m + static_cast<double>(r + (corner >> 1)) * cell;
                            fits = def_.InCore(e, n) && def_.DetailAt(e, n) == nullptr;
                        }
                        cells.push_back(LaneCellKey(c, r));
                    }
                }
                if (!fits) continue;
                for (long long key : cells) taken.insert(key);
                ponds_.push_back(pond);
                pond_cells_of.push_back(std::move(cells));
                break;
            }
        }
        // The tiles, and the indices the layout keeps off them with.
        for (std::size_t pi = 0; pi < ponds_.size(); ++pi) {
            const Pond& pond = ponds_[pi];
            const double ue = std::sin(pond.heading), un = std::cos(pond.heading);
            const std::vector<MapPoint> axis = {{pond.c.east_m - pond.rx * ue, pond.c.north_m - pond.rx * un}, {pond.c.east_m + pond.rx * ue, pond.c.north_m + pond.rx * un}};
            pond_reach_.Add(axis, pond.ry + pond.shore_m);
            water_.Add(axis, pond.ry);
            occupied_.Take(pond.c.east_m, pond.c.north_m, pond.rx + pond.shore_m);
            for (long long key : pond_cells_of[pi]) {
                MapGrid g = TileOf(key, per, u.lane_grid_m);
                for (int gr = 0; gr < g.rows; ++gr) {
                    for (int gc = 0; gc < g.cols; ++gc) {
                        const double e = g.EastOf(gc), n = g.NorthOf(gr);
                        g.At(gc, gr) = PondGround(pond, e, n, core_.SampleTri(e, n));
                    }
                }
                lane_tile_at_[key] = static_cast<int>(lane_tiles_.size());
                lane_tiles_.push_back(std::move(g));
            }
        }
        for (std::size_t li = 0; li < lanes_.size(); ++li) {
            const Lane& l = lanes_[li];
            lane_floor_.Add({l.a, l.b}, l.floor_half_m);
            lane_reach_.Add({l.a, l.b}, l.Reach());
            for (long long key : cells_of[li]) {
                MapGrid g = TileOf(key, per, u.lane_grid_m);
                for (int gr = 0; gr < g.rows; ++gr) {
                    for (int gc = 0; gc < g.cols; ++gc) {
                        const double e = g.EastOf(gc), n = g.NorthOf(gr);
                        g.At(gc, gr) = core_.SampleTri(e, n) - LaneCut(l, e, n);
                    }
                }
                lane_tile_at_[key] = static_cast<int>(lane_tiles_.size());
                lane_tiles_.push_back(std::move(g));
            }
        }
    }

    // ------------------------------------------------------------------ the lines fit the ground (A.5 step 5)

    // A span of a road's or the railway's held profile where it leaves the natural ground: its ends at the formation's
    // level, the formation's half width, the side slope, and the most it cuts or fills (for its reach).
    struct LineFit {
        double ae, an, az, be, bn, bz, half_m, side, reach_m;
    };
    static constexpr double kFitCellM = 250.0;   // the index's cells
    static constexpr double kFitStepM = 20.0;    // the profile's samples along a line
    static constexpr double kFitMinM = 0.3;      // nearer the natural ground than this, no cut or fill
    static constexpr double kFitEdgeM = 500.0;   // faded out over this to the map proper's edge (the country beyond)
    static long long FitKey(long long c, long long r) { return c * 1000003LL + r; }

    // The ground at (east, north) cut or filled to the nearest line's formation (`h` the natural ground there).
    double FitToLines(double e, double n, double h) const {
        if (fits_.empty() || !def_.InCore(e, n)) return h;
        const auto it = fit_cells_.find(FitKey(static_cast<long long>(std::floor(e / kFitCellM)), static_cast<long long>(std::floor(n / kFitCellM))));
        if (it == fit_cells_.end()) return h;
        double best_d = 1e18, best_w = 0.0, best_z = h;
        for (const int i : it->second) {
            const LineFit& f = fits_[static_cast<std::size_t>(i)];
            const double dx = f.be - f.ae, dy = f.bn - f.an, len2 = dx * dx + dy * dy;
            const double t = len2 > 0.0 ? Clamp(((e - f.ae) * dx + (n - f.an) * dy) / len2, 0.0, 1.0) : 0.0;
            const double d = std::hypot(e - (f.ae + dx * t), n - (f.an + dy * t));
            if (d >= f.reach_m || d >= best_d) continue;
            const double z = f.az + (f.bz - f.az) * t;
            const double side = f.side * std::fabs(z - h);  // the side's run down or up to the natural ground
            if (d >= f.half_m + side) continue;
            best_d = d;
            best_z = z;
            best_w = d <= f.half_m ? 1.0 : 1.0 - (d - f.half_m) / side;
        }
        if (best_w <= 0.0) return h;
        const double to_edge = std::min(std::min(e - def_.west_m, def_.east_m - e), std::min(n - def_.south_m, def_.north_m - n));
        return h + (best_z - h) * best_w * noise::Smooth(Clamp(to_edge / kFitEdgeM, 0.0, 1.0));
    }

    // Each road's and the railway's profile held to its class's grade: sampled every 20 m on the natural ground, the
    // highest profile under the ground that keeps the grade (cut only) and the lowest over it (fill only), both by two
    // sweeps, and their mean (it keeps the grade too); then the spans that leave the ground by more than 0.3 m, indexed.
    // Not within 40 m of a river's bank: the bridges' ramps lift the strip there (Strip). The hills only, inside the map.
    void BakeLineFits() {
        const MapLandUseDef& u = def_.land_use;
        if (!u.laid || !def_.landform.bake) return;
        const auto fit = [&](const MapLineDef& line, double grade) {
            std::vector<double> se, sn, sh, ss;
            for (std::size_t i = 1; i < line.points.size(); ++i) {
                const MapPoint& a = line.points[i - 1];
                const MapPoint& b = line.points[i];
                const double len = std::hypot(b.east_m - a.east_m, b.north_m - a.north_m);
                const int k = std::max(1, static_cast<int>(std::ceil(len / kFitStepM)));
                for (int j = (i == 1 ? 0 : 1); j <= k; ++j) {
                    const double f = static_cast<double>(j) / k;
                    const double e = a.east_m + (b.east_m - a.east_m) * f, n = a.north_m + (b.north_m - a.north_m) * f;
                    ss.push_back(se.empty() ? 0.0 : ss.back() + std::hypot(e - se.back(), n - sn.back()));
                    se.push_back(e);
                    sn.push_back(n);
                    sh.push_back(Natural(e, n));
                }
            }
            const std::size_t m = sh.size();
            if (m < 2) return;
            std::vector<double> lo = sh, hi = sh;
            for (std::size_t i = 1; i < m; ++i) {
                lo[i] = std::min(lo[i], lo[i - 1] + grade * (ss[i] - ss[i - 1]));
                hi[i] = std::max(hi[i], hi[i - 1] - grade * (ss[i] - ss[i - 1]));
            }
            for (std::size_t i = m - 1; i-- > 0;) {
                lo[i] = std::min(lo[i], lo[i + 1] + grade * (ss[i + 1] - ss[i]));
                hi[i] = std::max(hi[i], hi[i + 1] - grade * (ss[i + 1] - ss[i]));
            }
            const double half = std::max(0.5 * line.width_m + u.formation_m, u.formation_min_half_m);
            for (std::size_t i = 1; i < m; ++i) {
                const double za = 0.5 * (lo[i - 1] + hi[i - 1]), zb = 0.5 * (lo[i] + hi[i]);
                const double dev = std::max(std::fabs(za - sh[i - 1]), std::fabs(zb - sh[i]));
                if (dev < kFitMinM || !def_.InCore(se[i], sn[i])) continue;
                bool by_river = false;
                for (const MapLineDef& r : def_.rivers) {
                    by_river = by_river || mapgeo::DistToLine(r.points, se[i], sn[i]) < 0.5 * r.width_m + 40.0;
                }
                if (by_river) continue;
                LineFit lf{se[i - 1], sn[i - 1], za, se[i], sn[i], zb, half, u.side_slope, half + u.side_slope * (dev + 2.0)};
                const int idx = static_cast<int>(fits_.size());
                fits_.push_back(lf);
                const double r = lf.reach_m;
                const long long c0 = static_cast<long long>(std::floor((std::min(lf.ae, lf.be) - r) / kFitCellM));
                const long long c1 = static_cast<long long>(std::floor((std::max(lf.ae, lf.be) + r) / kFitCellM));
                const long long r0 = static_cast<long long>(std::floor((std::min(lf.an, lf.bn) - r) / kFitCellM));
                const long long r1 = static_cast<long long>(std::floor((std::max(lf.an, lf.bn) + r) / kFitCellM));
                for (long long c = c0; c <= c1; ++c) {
                    for (long long rr = r0; rr <= r1; ++rr) fit_cells_[FitKey(c, rr)].push_back(idx);
                }
            }
        };
        for (const MapLineDef& r : def_.roads) {
            fit(r, r.line_class == "main" ? u.max_grade_main : (r.line_class == "track" ? u.max_grade_track : u.max_grade_road));
        }
        for (const MapLineDef& r : def_.railways) fit(r, u.max_grade_rail);
    }

    // How far (east, north) is from the nearest river's bed (NaturalGround's: half its width and 15 m), the map's own and
    // its far ground's; negative inside it.
    double FromRiverBed(double e, double n) const {
        double best = 1e300;
        for (const std::vector<MapLineDef>* list : {&def_.rivers, def_.far_ground ? &def_.far_ground->rivers : nullptr}) {
            if (list == nullptr) continue;
            for (const MapLineDef& r : *list) best = std::min(best, mapgeo::DistToLine(r.points, e, n) - (0.5 * r.width_m + kRiverBedBankM));
        }
        return best;
    }

    void Bake() {
        // A site's levelled ground stops short of a river's bed (roadmap S9: the guns on the Rava's bank): its radius no
        // more than its centre's distance from the bed, none for a site standing in it, so the bed is never filled.
        for (const MapSiteDef& s : def_.sites) {
            const double r = std::min(SiteFlatRadius(s), FromRiverBed(s.centre.east_m, s.centre.north_m));
            if (r > 0.0) flats_.push_back({s.centre.east_m, s.centre.north_m, r, Natural(s.centre.east_m, s.centre.north_m)});
        }
        BakeLineFits();
        const auto fill = [this](MapGrid& g, double west, double south, double east, double north, double spacing) {
            g.spacing_m = spacing;
            g.west_m = west;
            g.south_m = south;
            g.cols = static_cast<int>(std::lround((east - west) / spacing)) + 1;
            g.rows = static_cast<int>(std::lround((north - south) / spacing)) + 1;
            g.values.assign(static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows), 0.0);
            for (int r = 0; r < g.rows; ++r) {
                for (int c = 0; c < g.cols; ++c) g.At(c, r) = Analytic(g.EastOf(c), g.NorthOf(r));
            }
        };
        fill(core_, def_.west_m, def_.south_m, def_.east_m, def_.north_m, def_.core_spacing_m);
        fill(far_, -def_.far_m, -def_.far_m, def_.far_m, def_.far_m, def_.far_spacing_m);
        // Match the actual regional triangles along the full district edge.
        // Analytic heights only coincide at shared vertices. Over the last
        // coarse cell, ease the additional detail out before placing scenery.
        if (def_.far_ground && far_.spacing_m > core_.spacing_m &&
            far_.Covers(core_.west_m, core_.south_m) &&
            far_.Covers(core_.EastOf(core_.cols-1), core_.NorthOf(core_.rows-1))) {
            const int band = static_cast<int>(std::ceil(far_.spacing_m / core_.spacing_m));
            for (int y = 0; y < core_.rows; ++y) {
                const int dy = std::min(y, core_.rows - 1 - y);
                for (int x = 0; x < core_.cols; ++x) {
                    const int edge = std::min({dy, x, core_.cols - 1 - x});
                    if (edge >= band) continue;
                    const double blend = noise::Smooth(edge * core_.spacing_m / far_.spacing_m);
                    const double coarse = far_.SampleTri(core_.EastOf(x), core_.NorthOf(y));
                    double& h = core_.At(x, y);
                    h = coarse + blend * (h - coarse);
                }
            }
        }
        if (!def_.far_ground || def_.far_grid_m <= 0.0) return;
        // The country's ground as it is drawn beyond the far ground (country_map.hpp's BakeGround: its natural ground at
        // its grid's nodes over its extent), and the land beyond its borders at 4 km, 100 km out (the same frame: the
        // far ground's origin is the map's). Nodes wholly under the far ground are never drawn or sampled: left 0.
        const MapDef& cg = *def_.far_ground;
        const auto lattice = [this, &cg](MapGrid& g, double west, double south, int cols, int rows, double spacing) {
            g.spacing_m = spacing;
            g.west_m = west;
            g.south_m = south;
            g.cols = cols;
            g.rows = rows;
            g.values.assign(static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows), 0.0);
            const double inside = def_.far_m - 2.0 * spacing;  // under the far ground, two cells in from its edge
            for (int r = 0; r < g.rows; ++r) {
                for (int c = 0; c < g.cols; ++c) {
                    const double e = g.EastOf(c), n = g.NorthOf(r);
                    if (std::fabs(e) < inside && std::fabs(n) < inside) continue;
                    g.At(c, r) = NaturalGround(cg, e, n);
                    // On the outer kilometre lattice a narrow channel can pass
                    // between all four corners of a cell. Give it a low terrace
                    // up to one node away, feathered out to the original banks.
                    if (spacing < kBeyondSpacingM && std::max(std::abs(e), std::abs(n)) > def_.far_m) {
                        double distance = 1.65 * spacing, water = 0.0, fall = 0.0;
                        bool river = false;
                        for (const auto& line : cg.rivers) river |= line.StageAt(e, n, distance, water, &fall);
                        if (river) {
                            const double weight = noise::Smooth(std::clamp(1.65 - distance / spacing, 0.0, 1.0));
                            const double bed = water - 1.8 - std::min(100.0, 0.45 * spacing * fall);
                            g.At(c, r) += std::min(0.0, bed - g.At(c, r)) * weight;
                        }
                    }
                }
            }
        };
        // The country's lattice covers the country and the far ground both (pannonia ends 140 km north, the far ground
        // 150 km), grown in whole cells of the 4 km lattice beyond (pannonia's 330 by 320 km becomes 332 by 332), so
        // every level's edge falls on the next coarser level's nodes and a coarse cell lies wholly inside a finer level
        // or wholly outside it: no strip drawn twice, no coarse triangle over the finer ground (roadmap R5's review,
        // NoGroundDrawnTwice). The country's ground there is its natural ground, as everywhere.
        const double sp = def_.far_grid_m;
        const double per = kBeyondSpacingM / sp;  // country cells to a beyond cell (4 at 1 km)
        const double snap = std::round(per) == per ? kBeyondSpacingM : sp;
        const auto whole = [snap](double span) { return std::ceil(span / snap - 1e-9) * snap; };
        const double west = cg.west_m - whole(std::max(0.0, cg.west_m + def_.far_m));
        const double south = cg.south_m - whole(std::max(0.0, cg.south_m + def_.far_m));
        const double east = west + whole(std::max(cg.east_m, def_.far_m) - west);
        const double north = south + whole(std::max(cg.north_m, def_.far_m) - south);
        lattice(country_, west, south, static_cast<int>(std::lround((east - west) / sp)) + 1,
                static_cast<int>(std::lround((north - south) / sp)) + 1, sp);
        lattice(beyond_, west - kBeyondM, south - kBeyondM, static_cast<int>(std::lround((east - west + 2.0 * kBeyondM) / kBeyondSpacingM)) + 1,
                static_cast<int>(std::lround((north - south + 2.0 * kBeyondM) / kBeyondSpacingM)) + 1, kBeyondSpacingM);
    }
    static constexpr double kBeyondM = 100000.0;        // the land drawn beyond the country's borders (a game value)
    static constexpr double kBeyondSpacingM = 4000.0;

    // ------------------------------------------------------------------ laying the map out

    void Box(MapPart part, double e, double n, double length, double width, double height, double heading, double sink = 0.5,
             bool by_lane = false) {
        // Nothing built or grown in a sunken lane or a pond (A.3.34) but the trees on their banks.
        if (!by_lane && (!lanes_.empty() || !ponds_.empty()) &&
            (part == MapPart::House || part == MapPart::Farm || part == MapPart::Canopy || part == MapPart::TreeRow)) {
            const double ue = std::sin(heading), un = std::cos(heading);
            const int k = std::max(1, static_cast<int>(std::ceil(length / 5.0)));
            for (int i = 0; i <= k; ++i) {
                const double f = length * (static_cast<double>(i) / k - 0.5);
                if (lane_reach_.Near(e + ue * f, n + un * f, 0.5 * width) || pond_reach_.Near(e + ue * f, n + un * f, 0.5 * width)) return;
            }
        }
        MapBox b;
        b.part = part;
        b.east_m = e;
        b.north_m = n;
        b.base_m = GroundHeight(e, n) - sink;
        b.length_m = length;
        b.width_m = width;
        b.height_m = height + sink;
        b.heading_rad = heading;
        layout_.boxes.push_back(b);
    }

    // ------------------------------------------------------------------ detail areas (roadmap R6)

    // The country's roads, railways and rivers through each detail area beyond the map proper (an area inside it has
    // the district's own lines), clipped to the area and a kilometre round it.
    // The box a detail area's imported lines are clipped to (the area and a kilometre round it); false for an area whose
    // box reaches the map proper (the map proper's own lines serve it) or when there is no far ground to import from.
    bool ImportBox(const MapDetailDef& a, double& w, double& s, double& e, double& n) const {
        constexpr double kMarginM = 1000.0;
        w = a.centre.east_m - a.half_m - kMarginM;
        e = a.centre.east_m + a.half_m + kMarginM;
        s = a.centre.north_m - a.half_m - kMarginM;
        n = a.centre.north_m + a.half_m + kMarginM;
        return def_.far_ground && !(w < def_.east_m && e > def_.west_m && s < def_.north_m && n > def_.south_m);
    }

    void ImportDetailLines() {
        if (!def_.far_ground) return;
        for (const MapDetailDef& a : def_.detail) {
            double w = 0.0, s = 0.0, e = 0.0, n = 0.0;
            if (!ImportBox(a, w, s, e, n)) continue;
            const auto clip = [&](const std::vector<MapLineDef>& from, std::vector<MapLineDef>& to) {
                for (const MapLineDef& line : from) {
                    std::vector<std::vector<MapPoint>> runs;
                    bool open = false;
                    for (std::size_t i = 1; i < line.points.size(); ++i) {
                        MapPoint p = line.points[i - 1], q = line.points[i];
                        if (!ClipSegment(w, s, e, n, p, q)) {
                            open = false;
                            continue;
                        }
                        if (!open) runs.push_back({p});
                        else if (std::hypot(runs.back().back().east_m - p.east_m, runs.back().back().north_m - p.north_m) > 0.01) runs.push_back({p});
                        runs.back().push_back(q);
                        open = true;  // the next segment carries on this run if it starts where this one ended
                    }
                    for (std::size_t k = 0; k < runs.size(); ++k) {
                        if (runs[k].size() < 2) continue;
                        MapLineDef c = line;
                        if (runs.size() > 1) c.id += "#" + std::to_string(k + 1);
                        c.points = runs[k];
                        if (!line.stage_m.empty()) {
                            c.stage_m.clear();
                            for (const auto& q : c.points) {
                                double distance = 1e12, level = 0.0;
                                line.StageAt(q.east_m, q.north_m, distance, level);
                                c.stage_m.push_back(level);
                            }
                            c.IndexReaches();
                        }
                        to.push_back(std::move(c));
                    }
                }
            };
            clip(def_.far_ground->roads, detail_lines_.roads);
            clip(def_.far_ground->railways, detail_lines_.railways);
            clip(def_.far_ground->rivers, detail_lines_.rivers);
        }
    }

    // Liang-Barsky: clips p-q to the box; false if none of it is inside.
    static bool ClipSegment(double w, double s, double e, double n, MapPoint& p, MapPoint& q) {
        const double dx = q.east_m - p.east_m, dy = q.north_m - p.north_m;
        double t0 = 0.0, t1 = 1.0;
        const double pp[4] = {-dx, dx, -dy, dy};
        const double qq[4] = {p.east_m - w, e - p.east_m, p.north_m - s, n - p.north_m};
        for (int k = 0; k < 4; ++k) {
            if (pp[k] == 0.0) {
                if (qq[k] < 0.0) return false;
                continue;
            }
            const double r = qq[k] / pp[k];
            if (pp[k] < 0.0) t0 = std::max(t0, r);
            else t1 = std::min(t1, r);
        }
        if (t0 > t1) return false;
        const MapPoint a = p;
        p = {a.east_m + t0 * dx, a.north_m + t0 * dy};
        q = {a.east_m + t1 * dx, a.north_m + t1 * dy};
        return true;
    }

    // What buildings, woods and the detail ground's micro relief keep clear of: the lines (the map's and the detail
    // areas' imported ones), the water, the sites. And the far ground's towns the map does not lay out (their clutter).
    void BuildIndices() {
        for (const MapLineDef& r : def_.roads) lines_.Add(r.points, 0.5 * r.width_m);
        for (const MapLineDef& r : def_.railways) lines_.Add(r.points, 0.5 * r.width_m);
        for (const MapLineDef& r : def_.rivers) {
            water_.Add(r.points, 0.5 * r.width_m);
            river_water_.Add(r.points, 0.5 * r.width_m);
            lines_.Add(r.points, 0.5 * r.width_m);
        }
        for (const MapLineDef& r : detail_lines_.roads) lines_.Add(r.points, 0.5 * r.width_m);
        for (const MapLineDef& r : detail_lines_.railways) lines_.Add(r.points, 0.5 * r.width_m);
        for (const MapLineDef& r : detail_lines_.rivers) {
            water_.Add(r.points, 0.5 * r.width_m);
            river_water_.Add(r.points, 0.5 * r.width_m);
            lines_.Add(r.points, 0.5 * r.width_m);
        }
        for (const MapSiteDef& s : def_.sites) {
            occupied_.Take(s.centre.east_m, s.centre.north_m, SiteClearance(s));
        }
        // The water a path's reflection and smooth earth look for (WaterAt): the rivers above, the map's lakes, and beyond
        // the map proper its country's lakes and rivers.
        has_water_ = !def_.rivers.empty() || !detail_lines_.rivers.empty();
        const auto add_lake = [&](const MapLakeDef& l, bool country, std::size_t index) {
            if (l.points.size() < 3) return;
            LakeBox b{1e300, 1e300, -1e300, -1e300, country, index};
            for (const MapPoint& p : l.points) {
                b.w = std::min(b.w, p.east_m);
                b.s = std::min(b.s, p.north_m);
                b.e = std::max(b.e, p.east_m);
                b.n = std::max(b.n, p.north_m);
            }
            lake_boxes_.push_back(b);
            has_water_ = true;
        };
        for (std::size_t i = 0; i < def_.lakes.size(); ++i) add_lake(def_.lakes[i], false, i);
        if (!def_.far_ground) return;
        for (std::size_t i = 0; i < def_.far_ground->lakes.size(); ++i) add_lake(def_.far_ground->lakes[i], true, i);
        for (const MapLineDef& r : def_.far_ground->rivers) {
            far_water_.Add(r.points, 0.5 * r.width_m);
            has_water_ = true;
        }
        for (const MapSettlementDef& t : def_.far_ground->settlements) {
            bool laid = def_.InCore(t.centre.east_m, t.centre.north_m);
            for (const MapSettlementDef& s : def_.settlements) laid = laid || s.id == t.id;
            for (const MapSettlementDef& s : def_.detail_settlements) laid = laid || s.id == t.id;
            if (laid) continue;
            clutter_towns_.push_back({t.centre.east_m, t.centre.north_m, t.radius_m, t.kind == "village"});
        }
    }

    // How much of the micro relief a detail area's node keeps (0 to 1): none on and near the lines (15 m from their
    // edge, then over 45 m), on levelled sites and in towns (50 m beyond their edge, then over 50 m).
    double MicroWeight(double e, double n, const std::vector<const Flat*>& flats, const std::vector<const MapSettlementDef*>& towns) const {
        const double from_line = lines_.EdgeDistance(e, n, 60.0);
        double m = noise::Smooth(Clamp((from_line - 15.0) / 45.0, 0.0, 1.0));
        for (const Flat* f : flats) {
            if (m <= 0.0) return 0.0;
            m *= noise::Smooth(Clamp((std::hypot(e - f->e, n - f->n) - f->r) / 50.0, 0.0, 1.0));
        }
        for (const MapSettlementDef* t : towns) {
            if (m <= 0.0) return 0.0;
            m *= noise::Smooth(Clamp((std::hypot(e - t->centre.east_m, n - t->centre.north_m) - t->radius_m - 50.0) / 50.0, 0.0, 1.0));
        }
        return m;
    }

    // Each detail area's ground: the coarse level's triangles at the area's spacing (so its edge is the coarse edge
    // exactly), plus micro relief faded to nothing over the last 300 m to the edge and by MicroWeight. Then the areas
    // join DrawnLevels, finest first.
    void BakeDetail() {
        detail_ground_.assign(def_.detail.size(), MapGrid());
        for (std::size_t i = 0; i < def_.detail.size(); ++i) {
            const MapDetailDef& a = def_.detail[i];
            MapGrid& g = detail_ground_[i];
            g.spacing_m = a.spacing_m;
            g.west_m = a.centre.east_m - a.half_m;
            g.south_m = a.centre.north_m - a.half_m;
            g.cols = static_cast<int>(std::lround(2.0 * a.half_m / a.spacing_m)) + 1;
            g.rows = g.cols;
            g.values.assign(static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows), 0.0);
            // The sites and towns that reach into it.
            std::vector<const Flat*> flats;
            for (const Flat& f : flats_) {
                if (std::fabs(f.e - a.centre.east_m) < a.half_m + f.r + 100.0 && std::fabs(f.n - a.centre.north_m) < a.half_m + f.r + 100.0) flats.push_back(&f);
            }
            std::vector<const MapSettlementDef*> towns;
            for (const std::vector<MapSettlementDef>* list : {&def_.settlements, &def_.detail_settlements}) {
                for (const MapSettlementDef& t : *list) {
                    const double reach = a.half_m + t.radius_m + 150.0;
                    if (std::fabs(t.centre.east_m - a.centre.east_m) < reach && std::fabs(t.centre.north_m - a.centre.north_m) < reach) towns.push_back(&t);
                }
            }
            const std::uint64_t seed = noise::Mix64(def_.seed ^ 0xDE7A11ull ^ HashId(a.id));
            for (int r = 0; r < g.rows; ++r) {
                for (int c = 0; c < g.cols; ++c) {
                    const double e = g.EastOf(c), n = g.NorthOf(r);
                    double v = GroundHeight(e, n);  // the coarse level's triangles (the detail levels are not in yet)
                    if (a.micro_m > 0.0 || !a.meso.empty()) {
                        const double to_edge = a.half_m - std::max(std::fabs(e - a.centre.east_m), std::fabs(n - a.centre.north_m));
                        const double w = noise::Smooth(Clamp(to_edge / 300.0, 0.0, 1.0));
                        if (w > 0.0) {
                            const double m = MicroWeight(e, n, flats, towns);
                            if (m > 0.0) {
                                double add = a.micro_m * (2.0 * noise::Fbm(seed, e, n, 400.0, 3) - 1.0);
                                std::uint64_t ms = noise::Mix64(seed ^ 0x4E5050ull);
                                for (const MapReliefDef& band : a.meso) {
                                    ms = noise::Mix64(ms);
                                    add += band.amplitude_m * (2.0 * noise::Value(ms, e, n, band.wavelength_m) - 1.0);
                                }
                                v += w * m * add;
                            }
                        }
                    }
                    g.At(c, r) = v;
                }
            }
        }
        SetLevels(true);
    }

    // The detail areas' towns, each on its own random stream (so the map proper's layout is the same with or without
    // them), after the country's lines through the areas are laid as strips and bridges. The far ground's woods give way.
    void LayDetailSettlements() {
        LayLinesOf(detail_lines_.roads, detail_lines_.railways, detail_lines_.rivers);
        // Regional ribbons outside the detailed areas need the same spans.
        if (def_.far_ground) LayLinesOf(def_.far_ground->roads,def_.far_ground->railways,def_.far_ground->rivers,true);
        for (const MapSettlementDef& s : def_.detail_settlements) {
            const double clear = s.radius_m + 100.0;
            std::vector<MapBox>& boxes = layout_.boxes;
            boxes.erase(std::remove_if(boxes.begin(), boxes.end(),
                                       [&](const MapBox& b) {
                                           if (b.part != MapPart::Canopy || def_.InCore(b.east_m, b.north_m)) return false;
                                           if (std::hypot(b.east_m - s.centre.east_m, b.north_m - s.centre.north_m) >= clear) return false;
                                           canopy_cells_.erase(CanopyKey(b.east_m, b.north_m));
                                           return true;
                                       }),
                        boxes.end());
            noise::Stream rng(noise::Mix64(def_.seed ^ HashId(s.id)));
            LaySettlement(s, rng, detail_lines_.roads);
            layout_.labels.push_back({s.id, s.name, s.kind, s.centre});
        }
    }

    // ------------------------------------------------------------------ the map proper

    // The hill country's brooks (A.5 step 2) as water strips where the map's own ground is fine enough for them (the
    // core and the detail areas): a hand's breadth over the ground in their valley's floor, 1.5-4 m wide by the area
    // drained (a game value; the bed itself is below the bake's 50 m cells).
    // The villages' ponds (A.3.34): the water a strip along the pond's length as wide as the pond at its level (the banks
    // rise out of it, so the ground draws the shore), and waterside trees on its bank, each a short row on its own draw.
    void LayPonds() {
        for (std::size_t i = 0; i < ponds_.size(); ++i) {
            const Pond& p = ponds_[i];
            const double ue = std::sin(p.heading), un = std::cos(p.heading);
            MapStrip s;
            s.id = "pond_" + p.id;
            s.surface = MapSurface::Water;
            s.width_m = 2.0 * p.ry;
            s.points.push_back({p.c.east_m - p.rx * ue, p.c.north_m - p.rx * un, p.level_m});
            s.points.push_back({p.c.east_m + p.rx * ue, p.c.north_m + p.rx * un, p.level_m});
            layout_.strips.push_back(s);
            const std::uint32_t draw = Hash32(static_cast<std::uint32_t>(def_.seed) ^ static_cast<std::uint32_t>(HashId(p.id)));
            const int trees = static_cast<int>(std::lround(def_.land_use.pond_trees));
            for (int k = 0; k < trees; ++k) {
                const double a = 2.0 * kPi * (static_cast<double>(k) + Unit24(Hash32(draw ^ static_cast<std::uint32_t>(k)))) / std::max(1, trees);
                const double x = (p.rx + 0.6 * p.shore_m) * std::cos(a), y = (p.ry + 0.6 * p.shore_m) * std::sin(a);
                const double e = p.c.east_m + x * ue + y * un, n = p.c.north_m + x * un - y * ue;
                const double h = 8.0 + 4.0 * Unit24(Hash32(draw ^ 0x77u ^ static_cast<std::uint32_t>(k)));
                Box(MapPart::TreeRow, e, n, 7.0, 7.0, h, a, 0.3, true);
                layout_.boxes.back().by_water = true;
                layout_.boxes.back().by_pond = true;
            }
        }
    }

    void LayBrooks() {
        if (!def_.landform.bake) return;
        for (const MapBrookDef& b : def_.landform.bake->brooks) {
            MapStrip s;
            s.surface = MapSurface::Water;
            double area = 0.0;
            int piece = 0;
            const auto flush = [&]() {
                if (s.points.size() >= 2) {
                    s.width_m = std::clamp(1.0 + 0.6 * std::sqrt(area / static_cast<double>(s.points.size()) / 1e6), 1.5, 4.0);
                    s.id = piece == 0 ? b.id : b.id + "_" + std::to_string(piece);
                    ++piece;
                    layout_.strips.push_back(s);
                }
                s.points.clear();
                area = 0.0;
            };
            for (std::size_t i = 0; i < b.points.size(); ++i) {
                const MapPoint& p = b.points[i];
                if (!def_.InCore(p.east_m, p.north_m) && !def_.InDetail(p.east_m, p.north_m)) {
                    flush();
                    continue;
                }
                if (!s.points.empty()) {  // every half cell of the core, so the strip follows the ground
                    const Vec3& q = s.points.back();
                    const double len = std::hypot(p.east_m - q.x, p.north_m - q.y);
                    const int n = std::max(1, static_cast<int>(std::ceil(len / (0.5 * def_.core_spacing_m))));
                    for (int k = 1; k < n; ++k) {
                        const double f = static_cast<double>(k) / n;
                        const double e = q.x + (p.east_m - q.x) * f, nn = q.y + (p.north_m - q.y) * f;
                        s.points.push_back({e, nn, GroundHeight(e, nn) + 0.08});
                        area += b.area_m2[i];
                    }
                }
                s.points.push_back({p.east_m, p.north_m, GroundHeight(p.east_m, p.north_m) + 0.08});
                area += b.area_m2[i];
            }
            flush();
        }
    }

    void Lay() {
        noise::Stream rng(noise::Mix64(def_.seed ^ 0x1A70Full));
        LayLinesOf(def_.roads, def_.railways, def_.rivers);
        LayBrooks();
        LayPonds();
        for (const MapSiteDef& s : def_.sites) {
            // Civil works in a newly generated town cannot advance the district stream.
            const auto* area = def_.DetailAt(s.centre.east_m, s.centre.north_m);
            if (area && area->id.rfind("town_", 0) == 0) {
                noise::Stream local(noise::Mix64(def_.seed ^ HashId(s.id)));
                LaySite(s, local);
            } else {
                LaySite(s, rng);
            }
        }
        for (const MapSettlementDef& s : def_.settlements) LaySettlement(s, rng, def_.roads);
        if (def_.rural_stream_offset >= 0) {
            rng = noise::Stream(noise::Mix64(def_.seed ^ 0x1A70Full));
            for (int i = 0; i < def_.rural_stream_offset; ++i) rng.Next();
        }
        LayFarmsteads(rng);
        LayWoods(rng);
        LayMarshes();
        LayFarmland();
        LayScrub();
        for (const MapSettlementDef& s : def_.settlements) layout_.labels.push_back({s.id, s.name, s.kind, s.centre});
        for (const MapSiteDef& s : def_.sites) layout_.labels.push_back({s.id, s.name, s.kind, s.centre});
    }

    // Roads, railways and rivers as strips; a bridge wherever a road or rail crosses a river.
    void LayLinesOf(const std::vector<MapLineDef>& roads, const std::vector<MapLineDef>& railways, const std::vector<MapLineDef>& rivers, bool regional=false) {
        const auto crossings_of = [this, &rivers, regional](const MapLineDef& line, bool rail) {
            for (const MapLineDef& river : rivers) {
                for (std::size_t i = 1; i < line.points.size(); ++i) {
                    for (std::size_t j = 1; j < river.points.size(); ++j) {
                        double t = 0.0, u = 0.0;
                        if (!mapgeo::Intersect(line.points[i - 1], line.points[i], river.points[j - 1], river.points[j], t, u)) continue;
                        const MapPoint& a = line.points[i - 1];
                        const MapPoint& b = line.points[i];
                        MapCrossing c;
                        c.line_id = line.id;
                        c.river_id = river.id;
                        c.at = {a.east_m + (b.east_m - a.east_m) * t, a.north_m + (b.north_m - a.north_m) * t};
                        if (regional && LaysCountryLinesAt(c.at.east_m,c.at.north_m)) continue;
                        // Two roads meeting on the river share a bridge. A
                        // parallel railway always carries its own deck.
                        bool shared = false;
                        for (const MapCrossing& o : layout_.crossings) {
                            shared = shared || (o.rail==rail && std::hypot(o.at.east_m - c.at.east_m, o.at.north_m - c.at.north_m) < 30.0);
                        }
                        if (shared) continue;
                        c.heading_rad = std::atan2(b.east_m - a.east_m, b.north_m - a.north_m);
                        c.deck_m = WaterHeight(c.at.east_m, c.at.north_m) + (rail ? 5.0 : 4.0);
                        const auto& ra=river.points[j-1];
                        const auto& rb=river.points[j];
                        const double dx=rb.east_m-ra.east_m,dy=rb.north_m-ra.north_m;
                        const double skew=std::abs(dx*std::cos(c.heading_rad)-dy*std::sin(c.heading_rad))/std::max(1.0,std::hypot(dx,dy));
                        c.half_length_m = 0.5*river.width_m/std::max(.26,skew)+30;
                        c.width_m = rail ? 7.0 : std::max(6.0,line.width_m+2.0);
                        c.rail = rail;
                        for (int dir : {-1,1}) {
                            MapPoint last=c.at;
                            double distance=0;
                            for (int k=static_cast<int>(i)-(dir<0 ? 1 : 0);
                                 k>=0 && k<static_cast<int>(line.points.size()) && distance<c.half_length_m+160; k+=dir) {
                                const auto& p=line.points[static_cast<std::size_t>(k)];
                                const double step=std::hypot(p.east_m-last.east_m,p.north_m-last.north_m);
                                if (step<1e-5) continue;
                                c.approach[dir<0 ? 0 : 1].push_back(p);
                                distance+=step;
                                last=p;
                            }
                        }
                        c.key=line.id+"@"+river.id;
                        int ordinal=1;
                        for (const auto& other:layout_.crossings)
                            if (other.line_id==line.id && other.river_id==river.id) ++ordinal;
                        if (ordinal>1) c.key+="#"+std::to_string(ordinal);
                        // Never let the bank protrude through the approach joint.
                        for (double sign : {-1.0,1.0}) {
                            const double d=sign*c.half_length_m;
                            c.deck_m=std::max(c.deck_m,GroundHeight(c.at.east_m+std::sin(c.heading_rad)*d,
                                c.at.north_m+std::cos(c.heading_rad)*d)+.35);
                        }
                        layout_.crossings.push_back(c);
                        {
                            const double w = c.width_m;
                            MapBox deck;
                            deck.part = MapPart::Bridge;
                            deck.east_m = c.at.east_m;
                            deck.north_m = c.at.north_m;
                            deck.base_m = c.deck_m - 1.4;
                            deck.length_m = 2.0 * c.half_length_m;
                            deck.width_m = w;
                            deck.height_m = 1.4;
                            deck.heading_rad = c.heading_rad;
                            layout_.boxes.push_back(deck);
                        }
                    }
                }
            }
        };
        for (const MapLineDef& r : roads) crossings_of(r, false);
        for (const MapLineDef& r : railways) crossings_of(r, true);
        if (regional) return;
        for (const MapLineDef& r : roads) {
            const MapSurface s = r.line_class == "main" ? MapSurface::MainRoad : (r.line_class == "track" ? MapSurface::Track : MapSurface::Road);
            Strip(r, s, 0.25);
        }
        for (const MapLineDef& r : railways) Strip(r, MapSurface::Rail, 0.45);
        for (const MapLineDef& r : rivers) Strip(r, MapSurface::Water, 0.0);
    }

    void Strip(const MapLineDef& line, MapSurface surface, double lift_m) {
        MapStrip s;
        s.id = line.id;
        s.surface = surface;
        s.width_m = line.width_m;
        // A single chord can cut through a slope break on the way into a
        // settlement, even when neither of the authored ends is in its grid.
        // Split only where the draped midpoint would miss by more than 15 cm.
        // Leave bridge decks, ramps, water and the original close map intact.
        const bool drape = surface != MapSurface::Water && def_.far_ground && def_.far_ground->interior;
        const auto append = [&](auto&& self, const Vec3& end, int depth) -> void {
            if (drape && !s.points.empty() && depth < 8) {
                const Vec3 start = s.points.back();
                const Vec3 mid = (start + end) * 0.5;
                if (!def_.InCore(mid.x, mid.y)) {
                    const double target = GroundHeight(mid.x, mid.y) + lift_m;
                    if (std::fabs(mid.z - target) > 0.15) {
                        bool bridge = false;
                        for (const auto& cross : layout_.crossings) {
                            if (std::hypot(mid.x - cross.at.east_m, mid.y - cross.at.north_m) < cross.half_length_m + 150.0) {
                                bridge = true;
                                break;
                            }
                        }
                        if (!bridge) {
                            self(self, Vec3{mid.x, mid.y, target}, depth + 1);
                            self(self, end, depth + 1);
                            return;
                        }
                    }
                }
            }
            s.points.push_back(end);
        };
        for (std::size_t i = 1; i < line.points.size(); ++i) {
            const MapPoint& a = line.points[i - 1];
            const MapPoint& b = line.points[i];
            const double len = std::hypot(b.east_m - a.east_m, b.north_m - a.north_m);
            const bool core = def_.InCore(a.east_m, a.north_m) || def_.InCore(b.east_m, b.north_m) || def_.InDetail(a.east_m, a.north_m) ||
                              def_.InDetail(b.east_m, b.north_m);
            const double step = core ? 0.5 * def_.core_spacing_m : 0.5 * def_.far_spacing_m;
            const int n = std::max(1, static_cast<int>(std::ceil(len / step)));
            for (int k = (i == 1 ? 0 : 1); k <= n; ++k) {
                const double f = static_cast<double>(k) / n;
                const double e = a.east_m + (b.east_m - a.east_m) * f, nn = a.north_m + (b.north_m - a.north_m) * f;
                double h = 0.0;
                if (surface == MapSurface::Water) {
                    h = line.stage_m.empty() ? WaterHeight(e, nn) : line.stage_m[i - 1] + f * (line.stage_m[i] - line.stage_m[i - 1]);
                } else {
                    h = GroundHeight(e, nn) + lift_m;
                    for (const MapCrossing& c : layout_.crossings) {  // up onto the bridge and down again
                        if (c.rail != (surface==MapSurface::Rail) || c.line_id != line.id) continue;
                        const double d=std::hypot(e-c.at.east_m,nn-c.at.north_m);
                        if (d<c.half_length_m+MapCrossing::ramp_m) h=c.Surface(d,h);
                    }
                }
                append(append, Vec3{e, nn, h}, 0);
            }
        }
        layout_.strips.push_back(std::move(s));
    }

    // A point in the site's frame: `fwd` along its heading, `right` to the right of it.
    static MapPoint At(const MapSiteDef& s, double fwd, double right) {
        const double h = s.heading_rad;
        return {s.centre.east_m + fwd * std::sin(h) + right * std::cos(h), s.centre.north_m + fwd * std::cos(h) - right * std::sin(h)};
    }

    void SiteBox(const MapSiteDef& s, MapPart part, double fwd, double right, double length, double width, double height,
                 double turn = 0.0, double sink = 0.5) {
        const MapPoint p = At(s, fwd, right);
        Box(part, p.east_m, p.north_m, length, width, height, s.heading_rad + turn, sink);
    }

    // An earth berm round three sides of a pit `l` long and `w` wide, open to the rear.
    void Revetment(double e, double n, double heading, double l, double w, double height) {
        constexpr double t = 3.0;
        const double sh = std::sin(heading), ch = std::cos(heading);
        const auto put = [&](double fwd, double right, double bl, double bw) {
            Box(MapPart::Revetment, e + fwd * sh + right * ch, n + fwd * ch - right * sh, bl, bw, height, heading);
        };
        put(0.5 * l + 0.5 * t, 0.0, t, w + 2 * t);
        put(0.0, 0.5 * w + 0.5 * t, l, t);
        put(0.0, -0.5 * w - 0.5 * t, l, t);
    }

    void GunPit(double e, double n, double size, double height) {
        constexpr double t = 2.5;
        Box(MapPart::Revetment, e, n + 0.5 * size, size + t, t, height, 0.0);
        Box(MapPart::Revetment, e, n - 0.5 * size, size + t, t, height, 0.0);
        Box(MapPart::Revetment, e + 0.5 * size, n, t, size - t, height, 0.0);
        Box(MapPart::Revetment, e - 0.5 * size, n, t, size - t, height, 0.0);
    }

    void LaySite(const MapSiteDef& s, noise::Stream& rng) {
        const double e = s.centre.east_m, n = s.centre.north_m, h = s.heading_rad;
        if (s.kind == "osa_position") {
            for (const MapPoint& v : s.vehicles) Revetment(v.east_m, v.north_m, h, 11.0, 6.0, 2.2);
            SiteBox(s, MapPart::Pad, 0.0, 0.0, 16.0, 9.0, 0.25);
            Box(MapPart::Mast, e + 45.0, n + 30.0, 0.6, 0.6, 16.0, 0.0);  // the post's radio mast, off the pad
        } else if (s.kind == "dummy_position") {
            const MapPoint a = At(s, 0.0, -50.0), b = At(s, 0.0, 50.0);
            Revetment(a.east_m, a.north_m, h, 11.0, 6.0, 2.2);
            Revetment(b.east_m, b.north_m, h, 11.0, 6.0, 2.2);
        } else if (s.kind == "gun_site") {
            // The pits on a ring 55 m out; one that would stand within 25 m of the water (a site on a river's bank, roadmap
            // S9) goes round the ring, then nearer in or further out, to the first place clear of the water and of the
            // pits already dug (none where every place is wet).
            const int count = s.count > 0 ? s.count : 4;
            std::vector<MapPoint> dug;
            const auto free_at = [&](double pe, double pn) {
                if (water_.Near(pe, pn, kPitWaterClearM)) return false;
                for (const MapPoint& d : dug) {
                    if (std::hypot(pe - d.east_m, pn - d.north_m) < 20.0) return false;
                }
                return true;
            };
            for (int i = 0; i < count; ++i) {
                const double a = kTwoPi * i / count + 0.3;
                bool placed = false;
                for (const double ring : {55.0, 35.0, 75.0}) {
                    for (int k = 0; k < 36 && !placed; ++k) {
                        const double ak = a + kTwoPi * (k % 2 == 0 ? k / 2 : -(k + 1) / 2) / 36.0;
                        const double pe = e + ring * std::sin(ak), pn = n + ring * std::cos(ak);
                        if (!free_at(pe, pn)) continue;
                        GunPit(pe, pn, 9.0, 1.3);
                        dug.push_back({pe, pn});
                        placed = true;
                    }
                    if (placed) break;
                }
            }
        } else if (s.kind == "fuel_depot") {
            const int count = s.count > 0 ? s.count : 6;
            const int per_row = (count + 1) / 2;
            for (int i = 0; i < count; ++i) {
                const double fwd = (i % per_row - 0.5 * (per_row - 1)) * 34.0, right = (i < per_row ? -20.0 : 20.0);
                SiteBox(s, MapPart::Tank, fwd, right, rng.Range(12.0, 18.0), 0.0, rng.Range(8.0, 12.0));
            }
            const double half = 0.5 * per_row * 34.0 + 20.0;
            SiteBox(s, MapPart::Revetment, half, 0.0, 3.0, 90.0, 1.8);
            SiteBox(s, MapPart::Revetment, -half, 0.0, 3.0, 90.0, 1.8);
            SiteBox(s, MapPart::Revetment, 0.0, 45.0, 2.0 * half, 3.0, 1.8);
            SiteBox(s, MapPart::Revetment, 0.0, -45.0, 2.0 * half, 3.0, 1.8);
            SiteBox(s, MapPart::Industrial, -half - 30.0, 0.0, 20.0, 12.0, 6.0);
        } else if (s.kind == "airfield") {
            const double len = s.runway_length_m, w = s.runway_width_m;
            const int shelters = s.count > 0 ? s.count : 10;
            // Dispersal line, parallel to the taxiway. The heliport uses pads only.
            SiteBox(s, MapPart::Pad, 0., 210., .9*len, 66., .25, 0., .2);
            if (s.id == "dombas_heliport") {
                SiteBox(s, MapPart::Hangar, 0., 305., 80., 50., 14.);
                SiteBox(s, MapPart::Tower, 90., 300., 8., 8., 18.);
                return;
            }
            SiteBox(s, MapPart::Runway, 0.0, 0.0, len, w, 0.3, 0.0, 0.2);
            // The parallel taxiway is part of the dispersal pad.
            for (double f : {-0.45, 0.0, 0.45}) SiteBox(s, MapPart::Runway, f * len, 90.0, 20.0, 180.0, 0.25, 0.0, 0.2);
            for (int i = 0; i < shelters; ++i) {
                const double fwd = (i - 0.5 * (shelters - 1)) * (0.8 * len / std::max(shelters - 1, 1));

                SiteBox(s, MapPart::Shelter, fwd, 255.0, 26.0, 24.0, 8.0, kPi / 2);
            }
            SiteBox(s, MapPart::Pad, 0.0, 330.0, 320.0, 140.0, 0.25, 0.0, 0.2);  // the apron
            SiteBox(s, MapPart::Hangar, -100.0, 450.0, 60.0, 45.0, 14.0);
            SiteBox(s, MapPart::Hangar, 0.0, 450.0, 60.0, 45.0, 14.0);
            SiteBox(s, MapPart::Tower, 120.0, 430.0, 8.0, 8.0, 18.0);
            for (int i = 0; i < 4; ++i) SiteBox(s, MapPart::Military, 220.0 + 70.0 * i, 470.0, 50.0, 14.0, 8.0);
        } else if (s.kind == "sam_site") {
            const int count = s.count > 0 ? s.count : 4;
            for (int i = 0; i < count; ++i) {
                const double a = h + kTwoPi * i / count;
                const double pe = e + 75.0 * std::sin(a), pn = n + 75.0 * std::cos(a);
                GunPit(pe, pn, 15.0, 2.0);
                Box(MapPart::Launcher, pe, pn, 7.0, 3.0, 2.5, a);
            }
            SiteBox(s, MapPart::Pad, 0.0, 0.0, 24.0, 18.0, 0.25);
            SiteBox(s, MapPart::Military, 0.0, 0.0, 10.0, 3.0, 3.2);  // the guidance radar's cabins
            SiteBox(s, MapPart::Mast, 0.0, 0.0, 6.0, 1.0, 6.5);
            SiteBox(s, MapPart::Bunker, -120.0, 0.0, 24.0, 12.0, 3.5);
        } else if (s.kind == "field_post") {
            const int count = s.count > 0 ? s.count : 5;
            for (int i = 0; i < count; ++i) {
                const double a = rng.Range(0.0, kTwoPi), d = rng.Range(10.0, 80.0);
                Box(i % 3 == 0 ? MapPart::Military : MapPart::Tent, e + d * std::sin(a), n + d * std::cos(a),
                    i % 3 == 0 ? 7.0 : 6.0, i % 3 == 0 ? 2.5 : 4.5, i % 3 == 0 ? 3.0 : 2.4, rng.Range(0.0, kPi));
            }
            Box(MapPart::Mast, e + 20.0, n - 15.0, 0.5, 0.5, 14.0, 0.0);
        } else if (s.kind == "technical_battery") {
            const int count = s.count > 0 ? s.count : 4;
            for (int i = 0; i < count; ++i) SiteBox(s, MapPart::Industrial, (i - 0.5 * (count - 1)) * 45.0, 40.0, 32.0, 12.0, 6.5);
            SiteBox(s, MapPart::Pad, 0.0, -10.0, 45.0 * count, 50.0, 0.25);
            SiteBox(s, MapPart::Mast, 0.0, 90.0, 0.5, 0.5, 14.0);
        } else if (s.kind == "radar_post") {
            SiteBox(s, MapPart::Pad, 0.0, 0.0, 45.0, 45.0, 0.25);
            SiteBox(s, MapPart::Military, 0.0, 0.0, 9.0, 3.4, 3.6);
            SiteBox(s, MapPart::Mast, 0.0, 0.0, 7.0, 1.0, 7.5);
            SiteBox(s, MapPart::Tent, 25.0, 20.0, 6.0, 4.5, 2.4);
            SiteBox(s, MapPart::Military, -22.0, 18.0, 6.0, 2.5, 2.8);
        } else if (s.kind == "barracks") {
            const int count = s.count > 0 ? s.count : 6;
            const int per_row = (count + 1) / 2;
            for (int i = 0; i < count; ++i) {
                SiteBox(s, MapPart::Military, (i % per_row - 0.5 * (per_row - 1)) * 75.0, i < per_row ? -60.0 : 60.0, 60.0, 12.0, 9.0);
            }
            SiteBox(s, MapPart::Pad, 0.0, 0.0, 75.0 * per_row, 70.0, 0.2);
        } else if (s.kind == "bunker") {
            SiteBox(s, MapPart::Bunker, 0.0, 0.0, 42.0, 26.0, 4.5);
            SiteBox(s, MapPart::Mast, 30.0, 0.0, 0.6, 0.6, 24.0);
            SiteBox(s, MapPart::Mast, -30.0, 10.0, 0.6, 0.6, 24.0);
        } else if (s.kind == "tower") {
            Box(MapPart::Tower, e, n, 6.0, 6.0, 36.0, h);
            SiteBox(s, MapPart::House, -17.0, 0.0, 26.0, 11.0, 11.0);
        } else if (s.kind == "mine") {
            // Colliery headframe, winding house, washery and the loading screens.
            SiteBox(s, MapPart::Pad, 0, 0, 232, 148, 0.4);
            for (double side : {-6.0, 6.0}) {
                for (double end : {-5.0, 5.0}) SiteBox(s, MapPart::Tower, 46 + end, side, 2, 2, 36);
            }
            SiteBox(s, MapPart::Industrial, 46, 0, 16, 17, 8);
            SiteBox(s, MapPart::Industrial, 46, 39, 33, 22, 12);
            SiteBox(s, MapPart::Industrial, -26, 10, 67, 30, 21);
            SiteBox(s, MapPart::Industrial, -76, -38, 53, 17, 10);
            SiteBox(s, MapPart::Chimney, -58, 37, 4, 0, 43);
        } else if (s.kind == "grain_mill") {
            SiteBox(s, MapPart::Industrial, 0, -20, 61, 23, 13);
            SiteBox(s, MapPart::Tower, 28, 13, 12, 14, 34);
            for (int i = 0; i < 8; ++i) SiteBox(s, MapPart::Tank, (i % 4) * 12 - 23, (i / 4) * 12 + 8, 11, 0, 24);
        } else if (s.kind == "waterworks") {
            for (double x : {-23.0, 23.0}) SiteBox(s, MapPart::Tank, x, 12, 38, 0, 3.2);
            SiteBox(s, MapPart::Industrial, 0, -29, 51, 18, 7);
            SiteBox(s, MapPart::Tower, 40, -29, 8, 8, 24);
        } else if (s.kind == "substation") {
            SiteBox(s, MapPart::Pad, 0, 0, 109, 74, 0.25);
            SiteBox(s, MapPart::Station, 0, -26, 41, 12, 5);
            for (int i = -2; i <= 2; ++i) {
                SiteBox(s, MapPart::Industrial, 18 * i, 4, 8, 11, 4);
                for (double y : {-8.0, 24.0}) SiteBox(s, MapPart::Tower, 18 * i, y, 1, 1, 11);
            }
        } else if (s.kind == "factory") {
            const auto works=scenery::WorksFor(s.id);
            for (const auto& hall:works.halls)
                SiteBox(s,MapPart::Industrial,hall.f,hall.r,hall.length,hall.width,hall.height,hall.cross ? kPi/2 : 0.);
            SiteBox(s,MapPart::Chimney,works.stack_f,works.stack_r,5,0,works.stack_h);
            const auto service = [&](const std::string& suffix,std::vector<MapPoint> path) {
                MapLineDef lane;
                lane.id="yard_"+s.id+suffix;
                lane.points=std::move(path);
                lane.width_m=6.0;
                lines_.Add(lane.points,3.0);
                Strip(lane,MapSurface::Road,.25);
            };
            service("_court",{At(s,-161,0),At(s,128,0),At(s,128,119),At(s,-143,119)});
            service("_spur",{At(s,works.spur_f,0),At(s,works.spur_f,works.spur_end)});
            service("_gate",{At(s,-161,-118),At(s,-161,0),At(s,-161,119),At(s,-143,119)});
        } else if (s.kind == "station") {
            SiteBox(s,MapPart::Station,0,-23,39,17,13);
            SiteBox(s,MapPart::Pad,0,6,220,6,.7);
            SiteBox(s,MapPart::Industrial,75,-20,29,14,8);
            SiteBox(s,MapPart::Pad,0,-48,84,20,.12);
        } else if (s.kind == "power_station") {
            SiteBox(s, MapPart::Industrial, 0.0, 0.0, 130.0, 60.0, 36.0);
            for (int i = 0; i < 4; ++i) SiteBox(s, MapPart::Chimney, -45.0 + 30.0 * i, -60.0, 7.0, 0.0, 150.0);
            SiteBox(s, MapPart::CoolingTower, -100.0, 160.0, 90.0, 0.0, 100.0);
            SiteBox(s, MapPart::CoolingTower, 30.0, 160.0, 90.0, 0.0, 100.0);
        }
    }

    bool Clear(double e, double n, double radius_m, double road_clear_m) const {
        return occupied_.Free(e, n, radius_m) && !lines_.Near(e, n, road_clear_m);
    }

    void House(MapPart part, double e, double n, double length, double width, double height, double heading) {
        Box(part, e, n, length, width, height, heading);
        occupied_.Take(e, n, 0.5 * std::hypot(length, width));
    }

    // A surveyed high street, inherited plots and later extensions. The same
    // street edges reserve the ground, drive the frontage planner and render.
    // See docs/scenery/TOWN_PLANS.md for precedents and scale assumptions.
    void LaySettlement(const MapSettlementDef& s, noise::Stream&, const std::vector<MapLineDef>& roads) {
        const bool village = s.kind == "village", city = s.kind == "city";
        const auto seed = noise::Mix64(def_.seed ^ HashId(s.id));
        noise::Stream gen(seed);
        const double r = s.radius_m;
        const bool colliery = s.id == "place_banska" || s.id == "place_rudava" || s.id == "place_kamenny" ||
                              s.id == "place_podhori";
        const bool works = colliery || s.id == "tiszavar" || s.id == "place_zelezna" || s.id == "place_novy_most" ||
                           s.id == "place_kralovo" || s.id == "place_kamenec" || s.id == "place_starov";
        const bool green = village && (s.id == "polany" || (seed % 3 == 1 && s.id != "vrbice"));
        const bool market = !village && !works;
        const double hand = (seed & 8) ? 1.0 : -1.0;
        struct RoadEdge { MapPoint a, b; double width; };
        std::vector<RoadEdge> trunks;
        MapPoint origin = s.centre;
        double bearing = s.heading_rad, best = 2*r;
        for (const auto& road : roads) {
            if (road.line_class == "track" || road.points.size() < 2) continue;
            for (std::size_t i = 1; i < road.points.size(); ++i) {
                const auto& a = road.points[i-1];
                const auto& b = road.points[i];
                const double de = b.east_m-a.east_m, dn = b.north_m-a.north_m;
                const double len = std::hypot(de,dn);
                if (len < 1.0) continue;
                const double along = Clamp(((s.centre.east_m-a.east_m)*de+(s.centre.north_m-a.north_m)*dn)/len,0.0,len);
                const auto at = [&](double f) { return MapPoint{a.east_m+de*f/len,a.north_m+dn*f/len}; };
                const auto p = at(along);
                const double d = std::hypot(p.east_m-s.centre.east_m,p.north_m-s.centre.north_m);
                if (d > r*1.1) continue;
                trunks.push_back({at(std::max(0.0,along-r)),at(std::min(len,along+r)),road.width_m});
                const double cost = d + (road.line_class == "main" ? 0.0 : .06*r);
                if (cost < best) {
                    best = cost;
                    origin = p;
                    bearing = std::atan2(de,dn);
                }
            }
        }
        const double sn = std::sin(bearing), cs = std::cos(bearing);
        // A market and its rear lanes have different depths from the garden
        // suburb and the later slab estates. Rotate the outer surveys at seams.
        const double unit = city ? 165.0 : (village ? 115.0 : 139.0);
        const double depth = village ? gen.Range(88,126) : (works ? 105.0 : gen.Range(78,101));
        const double extent = std::min(.96*r, std::sqrt(s.buildings*(city ? 1370.0 : 1630.0))*0.82);
        const double reach = village ? r*.94 : extent;
        const double swing = gen.Range(.14,.36)*hand;
        const double shear = works ? .015 : gen.Range(-.27,.27);
        const double phase = gen.Range(0,6.28);
        const auto plot = [&](int i, int j) {
            const double v = std::abs(j) * depth;
            const double outer = std::max(0.0,v-2*depth);
            // Several cadastral surveys meet at an older avenue. Later
            // streets turn in groups, retaining common junctions at the seam.
            const double fold = (village || works ? 0.0 : 1.0) * hand;
            const double shift = fold * (city ? 158 : 76) * (std::sin(j*.49+phase)-std::sin(phase));
            const double x = shift + i*unit + (i == 0 ? 0 : 14*std::sin(i*1.73+phase)) + j*depth*shear +
                             (j < 0 ? 1 : -1)*outer*swing + 6*std::sin(j*1.4);
            const double inner = green ? 46.0 : (market ? 62.0 : depth);
            const double turn = (city ? 112 : 60)*fold*std::sin(i*.65)*std::sin(j*.21);
            const double stream = (village ? 21.0 : 0.0)*std::sin(i*.83+phase)*std::abs(j);
            const double y = turn + stream + (j == 0 ? 0.0 : (j>0 ? 1 : -1) * (v - depth + inner + outer*.18)) +
                             (j == 0 ? 0.0 : (works ? 2.0 : 10.0)*std::sin(i*.94+j*.59+phase)) +
                             std::max(0.0,std::abs(x)-2*unit)*swing*(i>0 ? 1 : -.65);
            return MapPoint{origin.east_m+sn*x+cs*y,origin.north_m+cs*x-sn*y};
        };
        struct Edge { int a,b; MapPoint p,q; double width; bool linked; };
        std::vector<Edge> edges;
        const int nx = std::max(2,static_cast<int>(std::ceil(reach/unit)));
        const int ny = village ? (green ? 2 : 1) : std::max(2,static_cast<int>(std::ceil(.86*extent/depth)));
        std::vector<int> parent(static_cast<std::size_t>((2*nx+1)*(2*ny+1)));
        for (int i=0; i<static_cast<int>(parent.size()); ++i) parent[i]=i;
        const auto root = [&](int i) { while (parent[i]!=i) i=parent[i]; return i; };
        const auto node = [&](int i, int j) { return (i+nx)*(2*ny+1)+j+ny; };
        const auto by_trunk = [](const MapPoint& p,const RoadEdge& t,double extra) {
            return mapgeo::DistToSegment(p.east_m,p.north_m,t.a.east_m,t.a.north_m,t.b.east_m,t.b.north_m) < extra+.5*t.width;
        };
        const auto street = [&](int i,int j,int k,int l,double width) {
            const auto a = plot(i,j), b = plot(k,l);
            const double len = std::hypot(b.east_m-a.east_m,b.north_m-a.north_m);
            const int steps = static_cast<int>(std::ceil(len/10.0));
            if (!steps) return;
            bool connected = trunks.empty() && ((i==0 && j==0) || (k==0 && l==0));
            for (const auto& t : trunks) {
                if (by_trunk(a,t,10) && by_trunk(b,t,10)) return;
                double u=0,v=0;
                if (by_trunk(a,t,width*.5) || by_trunk(b,t,width*.5) || mapgeo::Intersect(a,b,t.a,t.b,u,v)) connected = true;
            }
            double prev = 0;
            for (int f=0; f<=steps; ++f) {
                const double e = a.east_m+(b.east_m-a.east_m)*f/steps;
                const double n = a.north_m+(b.north_m-a.north_m)*f/steps;
                if (std::hypot(e-s.centre.east_m,n-s.centre.north_m) > r-10 || water_.Near(e,n,18) ||
                    !occupied_.Free(e,n,7.0) || lane_reach_.Near(e,n,5) || pond_reach_.Near(e,n,6) || WaterAt(e,n)) return;
                const double z = GroundHeight(e,n);
                if (f && std::abs(z-prev) > .095*len/steps) return;
                prev=z;
            }
            const int from = node(i,j), to = node(k,l);
            parent[root(from)] = root(to);
            edges.push_back({from,to,a,b,width,connected});
        };
        for (int j=-ny; j<=ny; ++j) {
            // Ends of streets follow separate land divisions on either bank.
            const double fraction = std::abs(j)/static_cast<double>(ny);
            const double offset = std::sin(phase+j*.84)*.21;
            const double span = (village ? (green && std::abs(j)==1 ? .54 : .69) :
                                 1.0-fraction*(colliery ? .63 : .36))*nx;
            const int lo = std::max(-nx,static_cast<int>(std::round(-span + nx*offset)));
            const int hi = std::min(nx,static_cast<int>(std::round(span + nx*offset)));
            for (int i=lo; i<=hi; ++i) {
                const bool central = std::abs(i)<=1 && std::abs(j)<=1;
                if (i<hi && (j!=0 || trunks.empty()) && (!village || green || j*hand>0 || seed%3==2))
                    street(i,j,i+1,j, village ? 3.8 : (central ? 6.2 : (j%5==0 ? 7.0 : 5.0)));
                if (village && !green && j*hand<0 && seed%3!=2) continue;
                if (j==ny || (green && i==0 && (j==0 || j==-1))) continue;
                if (central || i==lo || i==hi || (i%3==0 && !village) || gen.Chance(works ? .37 : .59))
                    street(i,j,i,j+1, village ? 3.6 : (i%4==0 ? 6.0 : 4.7));
            }
        }
        std::vector<bool> linked(parent.size());
        for (const auto& edge : edges) if (edge.linked) linked[root(edge.a)]=true;
        std::vector<RoadEdge> frontage = trunks;
        std::vector<const Edge*> streets;
        mapgeo::SegmentIndex street_lines;
        for (const auto& edge : edges) {
            if (!linked[root(edge.a)]) continue;
            street_lines.Add({edge.p,edge.q},.5*edge.width);
            streets.push_back(&edge);
            frontage.push_back({edge.p,edge.q,edge.width});
        }
        // Older parcels first. A row shares its building line. In the estates
        // the long elevations face a green court, with a tower on some ends.
        struct Lot { double e,n,h,l,w,z,priority; MapPart kind; int use; int street; };
        std::vector<Lot> lots;
        int index = -static_cast<int>(trunks.size());
        for (const auto& edge : frontage) {
            const int street_index = index++;
            const double de=edge.b.east_m-edge.a.east_m, dn=edge.b.north_m-edge.a.north_m;
            const double len=std::hypot(de,dn);
            if (len < 12) continue;
            const double h=std::atan2(de,dn);
            for (double side : {-1.0,1.0}) {
                const double setback = gen.Range(4.5,8.0);
                const double mix = gen.Uniform();
                for (double d=gen.Range(10,17); d<len-5;) {
                    const double e=edge.a.east_m+d*de/len, n=edge.a.north_m+d*dn/len;
                    const double u = (e-origin.east_m)*sn+(n-origin.north_m)*cs;
                    const double v = (e-origin.east_m)*cs-(n-origin.north_m)*sn;
                    const double dist=std::hypot(e-s.centre.east_m,n-s.centre.north_m);
                    const bool shops = market && std::abs(v)<(city ? 315 : 110) && std::abs(u)<(city ? 485 : 250);
                    const double quarter = std::sin((u*1.47+v)*.006+phase)+std::cos((v*1.85-u)*.004);
                    const bool estate = v*hand > .14*extent && std::abs(u+extent*.19)<extent*.63;
                    const bool terrace = !village && !shops && (works ? (v*hand>70 && mix<.83) :
                        ((city || s.buildings>450) && ((estate && quarter>-.96) ||
                          (city && v*hand<-.26*extent && quarter>.8))));
                    double length=0,width=0,height=0,gap=0,off=0,turn=0;
                    int use=0;
                    if (terrace) {
                        const bool tower = city && mix<.23 && d<22;
                        length=tower ? 20 : (mix<.5 ? 32 : 41);
                        width=tower ? 18 : 15;
                        height=tower ? 28.8 : (mix<.5 ? 12.25 : 15.25);
                        gap=length+gen.Range(9,17);
                        off=.5*length+gen.Range(6,10);
                    } else if (shops) {
                        length = mix<.38 ? 10.4 : (mix<.68 ? 15.9 : 16.4);
                        width = mix<.68 ? 10.3 : 12.1;
                        height = mix<.38 ? 11.0 : (mix<.68 ? 8.2 : 12.0);
                        gap = length+gen.Range(3.8,5.4);
                        off = .5*length+4.35;
                        use = 1;
                    } else {
                        const bool gable = village ? mix<.74 : mix<.28;
                        length = gable ? gen.Range(15,17) : gen.Range(11.6,13.1);
                        width = gable ? gen.Range(8.5,9.4) : gen.Range(10.7,11.7);
                        height = gen.Range(6.35,7.05);
                        turn = gable ? kPi/2 : 0;
                        gap = gen.Range(village ? 19 : 21,village ? 24 : 28);
                        off = length*.5+setback+gen.Range(0,1.4);
                    }
                    d+=gap;
                    if (dist>r || (!shops && !terrace && gen.Chance(.08))) continue;
                    off+=edge.width*.5;
                    const double x=e+side*dn/len*off,y=n-side*de/len*off;
                    const double a=(x-origin.east_m)*sn+(y-origin.north_m)*cs;
                    const double b=(x-origin.east_m)*cs-(y-origin.north_m)*sn;
                    if ((market || green) && std::abs(a)<unit-14 && b*hand>0 && b*hand<(green ? 44 : 59)) continue;
                    const double priority=(shops ? -2 : (terrace ? -.3 : 0))+
                        (.66*std::abs(a)+std::abs(b))/r + gen.Range(0,.31) +
                        (street_index<0 ? -.36 : 0) + .15*quarter;
                    lots.push_back({x,y,h+turn,length,width,height,priority,terrace ? MapPart::Flats : MapPart::House,use,street_index});
                }
            }
        }
        std::stable_sort(lots.begin(),lots.end(),[](const Lot& a,const Lot& b){return a.priority<b.priority;});
        std::vector<bool> used(streets.size());
        int placed=0;
        bool civic=false;
        for (int pass=0; pass<2; ++pass) for (auto lot : lots) {
            if (placed>=s.buildings) break;
            if (std::hypot(lot.e-s.centre.east_m,lot.n-s.centre.north_m)>r-8) continue;
            // Place one parish building or town hall at the first viable
            // central corner. Test its entire envelope before accepting.
            const bool public_lot = !civic && !city && lot.kind==MapPart::House &&
                std::hypot(lot.e-origin.east_m,lot.n-origin.north_m)<std::min(250.0,.5*r);
            if (pass == 0 && !public_lot) continue;
            if (pass == 0) {
                // Shift deeper into the parcel for the wider civic building.
                const double dee=lot.e-origin.east_m,dnn=lot.n-origin.north_m;
                const double dir=(dee*cs-dnn*sn)>0 ? 1.0 : -1.0;
                lot.e+=dir*cs*9.0;
                lot.n-=dir*sn*9.0;
                lot.l=village ? 23.5 : 29.6;
                lot.w=village ? 9.3 : 15.6;
                lot.z=village ? 23.8 : 20.6;
                lot.use=village ? 2 : 3;
            }
            const double radius=.5*std::hypot(lot.l,lot.w);
            if (street_lines.Near(lot.e,lot.n,radius+1.0) || !Clear(lot.e,lot.n,radius,radius+1.0) || water_.Near(lot.e,lot.n,30+radius) ||
                pond_reach_.Near(lot.e,lot.n,radius+2) || lane_reach_.Near(lot.e,lot.n,radius+2)) continue;
            const double si=std::sin(lot.h),co=std::cos(lot.h);
            double low=GroundHeight(lot.e,lot.n), high=low;
            bool dry=!WaterAt(lot.e,lot.n);
            for (double a : {-.5,.5}) for (double b : {-.5,.5}) {
                const double e=lot.e+si*lot.l*a+co*lot.w*b,n=lot.n+co*lot.l*a-si*lot.w*b;
                const double z=GroundHeight(e,n);
                low=std::min(low,z);
                high=std::max(high,z);
                dry = dry && !WaterAt(e,n);
            }
            if (!dry || high-low>std::min(1.1,.058*radius*2)) continue;
            const auto count = layout_.boxes.size();
            House(lot.kind,lot.e,lot.n,lot.l,lot.w,lot.z,lot.h);
            if (layout_.boxes.size()==count) continue;
            layout_.boxes.back().town_use=lot.use;
            civic=civic || pass==0;
            if (lot.street>=0) used[lot.street]=true;
            ++placed;
        }
        // A field behind the last occupied plot should not inherit an empty
        // subdivision. Retain frontage edges and their shortest way out.
        std::vector<std::vector<int>> incident(parent.size());
        std::vector<int> queue,via(parent.size(),-1);
        for (int i=0; i<static_cast<int>(streets.size()); ++i) {
            const Edge& edge=*streets[i];
            for (int corner : {edge.a,edge.b}) {
                incident[corner].push_back(i);
                if (edge.linked && via[corner]<0) { via[corner]=i; queue.push_back(corner); }
            }
        }
        for (std::size_t it=0; it<queue.size(); ++it) {
            const int u=queue[it];
            for (int i : incident[u]) {
                const Edge& edge=*streets[i];
                const int v=edge.a==u ? edge.b : edge.a;
                if (via[v]<0) { via[v]=i; queue.push_back(v); }
            }
        }
        for (auto it=queue.rbegin(); it!=queue.rend(); ++it) {
            for (int i : incident[*it]) if (used[i]) used[via[*it]]=true;
        }
        for (std::size_t i=0; i<streets.size(); ++i) {
            if (!used[i]) continue;
            const Edge& edge=*streets[i];
            MapLineDef line;
            line.id = "street_"+s.id+"_"+std::to_string(i);
            line.width_m = edge.width;
            line.points = {edge.p,edge.q};
            lines_.Add(line.points,.5*edge.width);
            Strip(line, MapSurface::Road, .25);
        }
    }

    bool NearSettlement(double e, double n, double margin_m) const {
        for (const MapSettlementDef& s : def_.settlements) {
            if (std::hypot(e - s.centre.east_m, n - s.centre.north_m) < s.radius_m + margin_m) return true;
        }
        return false;
    }

    bool InForest(double e, double n) const {
        for (const MapPolygonDef& f : def_.forests) {
            if (mapgeo::InPolygon(f.points, e, n)) return true;
        }
        return false;
    }

    // Within margin_m of the far ground's water (its country's lakes and rivers): no wood of the far ground stands there.
    bool OnFarWater(double e, double n, double margin_m) const {
        if (!def_.far_ground) return false;
        for (const MapLakeDef& l : def_.far_ground->lakes) {
            std::vector<MapPoint> shore = l.points;
            shore.push_back(l.points.front());
            if (mapgeo::InPolygon(l.points, e, n) || mapgeo::DistToLine(shore, e, n) < margin_m) return true;
        }
        for (const MapLineDef& r : def_.far_ground->rivers) {
            if (mapgeo::DistToLine(r.points, e, n) < margin_m + 0.5 * r.width_m) return true;
        }
        return false;
    }

    void LayFarmsteads(noise::Stream& rng) {
        int placed = 0;
        for (int tries = 0; placed < def_.farmsteads && tries < def_.farmsteads * 50; ++tries) {
            const double e = rng.Range(def_.west_m + 300.0, def_.east_m - 300.0), n = rng.Range(def_.south_m + 300.0, def_.north_m - 300.0);
            if (NearSettlement(e, n, 300.0) || InForest(e, n) || water_.Near(e, n, 120.0) || !Clear(e, n, 80.0, 50.0)) continue;
            const double heading = rng.Range(0.0, kPi);
            const int count = def_.farm_buildings_min + static_cast<int>(rng.Next() % static_cast<std::uint64_t>(
                                                                    std::max(1, def_.farm_buildings_max - def_.farm_buildings_min + 1)));
            const double sh = std::sin(heading), ch = std::cos(heading);
            for (int i = 0; i < count; ++i) {
                const double fwd = i == 0 ? 0.0 : rng.Range(-35.0, 35.0), right = i == 0 ? 0.0 : (i % 2 ? 22.0 : -22.0);
                const bool barn = i > 0;
                Box(MapPart::Farm, e + fwd * sh + right * ch, n + fwd * ch - right * sh, barn ? rng.Range(16.0, 26.0) : 14.0,
                    barn ? rng.Range(8.0, 12.0) : 8.0, barn ? rng.Range(5.0, 8.0) : 5.0, heading + (barn && rng.Chance(0.5) ? kPi / 2 : 0.0));
            }
            occupied_.Take(e, n, 60.0);
            farmsteads_.push_back({e, n, heading});
            ++placed;
        }
    }

    // A canopy block, unless something stands there.
    void Canopy(double e, double n, double size, std::uint64_t seed) {
        const long long key = CanopyKey(e, n);
        if (canopy_cells_.count(key) != 0) return;  // a named forest, a copse and the river's trees may claim one block
        if (water_.Near(e, n, 10.0) || lines_.Near(e, n, 0.5 * size + 4.0) || !occupied_.Free(e, n, 0.5 * size)) return;
        canopy_cells_.insert(key);
        const double u = noise::Value(seed, e, n, 300.0);
        Box(MapPart::Canopy, e, n, size, size, def_.canopy_min_m + (def_.canopy_max_m - def_.canopy_min_m) * u, 0.0, 1.0);
        // On a slope its top follows the ground's plane across it (A.3.20); on the plain (under 2%) it stays level.
        const double h = 0.5 * size;
        const double ge = (GroundHeight(e + h, n) - GroundHeight(e - h, n)) / size, gn = (GroundHeight(e, n + h) - GroundHeight(e, n - h)) / size;
        if (std::hypot(ge, gn) >= kCanopySlopeMin) {
            layout_.boxes.back().rise_e = ge;
            layout_.boxes.back().rise_n = gn;
        }
    }
    static constexpr double kCanopySlopeMin = 0.02;  // a game value: the plain's woods stay level, as they were

    void LayWoods(noise::Stream& rng) {
        const std::uint64_t seed = noise::Mix64(def_.seed ^ 0xF0E57ull);
        const double b = def_.block_m;
        const auto snap = [](double v, double size) { return (std::floor(v / size) + 0.5) * size; };
        // The named forests.
        for (const MapPolygonDef& f : def_.forests) {
            double w = 1e18, e = -1e18, s = 1e18, nn = -1e18;
            for (const MapPoint& p : f.points) {
                w = std::min(w, p.east_m);
                e = std::max(e, p.east_m);
                s = std::min(s, p.north_m);
                nn = std::max(nn, p.north_m);
            }
            for (double y = snap(s, b); y < nn; y += b) {
                for (double x = snap(w, b); x < e; x += b) {
                    if (mapgeo::InPolygon(f.points, x, y)) Canopy(x, y, b, seed);
                }
            }
        }
        // Break distant woodland into stands. The named forests are the most densely wooded
        // regions. Smaller stands also follow the uplands. Sample the same grid as the copses.
        if (def_.far_ground && !def_.far_ground->forests.empty()) {
            const MapDef& country = *def_.far_ground;
            const double step = def_.far_block_m;
            for (double y = snap(country.south_m, step); y < country.north_m; y += step) {
                for (double x = snap(country.west_m, step); x < country.east_m; x += step) {
                    if (x > def_.west_m - step / 2 && x < def_.east_m + step / 2 &&
                        y > def_.south_m - step / 2 && y < def_.north_m + step / 2) continue;
                    const auto warp = [&](std::uint64_t salt) {
                        return 8500.0 * (noise::Value(seed ^ salt, x, y, 5700.0) - 0.5)
                             + 2400.0 * (noise::Value(seed ^ (salt + 1), x, y, 1600.0) - 0.5);
                    };
                    const double wx = x + warp(12), wy = y + warp(24);
                    bool named = false;
                    for (const MapPolygonDef& f : country.forests) {
                        if (mapgeo::InPolygon(f.points, wx, wy)) { named = true; break; }
                    }
                    const double rise = Clamp((GroundHeight(x, y) - country.base_m - 25.0) / 145.0, 0.0, 1.0);
                    const double pattern = 0.62 * noise::Value(seed ^ 41, x, y, 3600.0)
                                         + 0.38 * noise::Value(seed ^ 42, x, y, 1100.0);
                    // Keep alpine crests open and let gaps persist between belts of trees.
                    const double alpine = Clamp((GroundHeight(x, y) - 1320.0) / 450.0, 0.0, 1.0);
                    if (pattern < (named ? 0.45 : 0.89) - (named ? 0.16 : 0.32) * rise + alpine * 0.76) continue;
                    if (NearSettlement(x, y, step) || OnFarWater(x, y, step * 0.71)) continue;
                    bool blocked = false;
                    for (const auto* lines : {&country.roads, &country.railways}) {
                        for (const auto& line : *lines) {
                            if (mapgeo::DistToLine(line.points, x, y, step + line.width_m) < step * 0.71 + line.width_m / 2) { blocked = true; break; }
                        }
                    }
                    if (!blocked) Canopy(x, y, step, seed);
                }
            }
        }
        // The hill country's woods (A.5 step 4): its steep sides and crests, in the map at its blocks and beyond it at the
        // far ground's, so the panorama's far ridges are wooded too.
        if (def_.land_use.laid && def_.landform.bake) {
            const LandformBake& bake = *def_.landform.bake;
            const double fb = def_.far_block_m;
            // A block is wood where most of it and its neighbours are (a majority of the nine): no lone speck of a block,
            // no one-block hole, so the woods' outlines are whole woods' and their edges fewer.
            const auto wooded = [&](double x, double y, double size) {
                int votes = 0;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) votes += LandUseWood(x + dx * size, y + dy * size) ? 1 : 0;
                }
                return votes >= 5;
            };
            for (double y = snap(bake.south_m, b); y < bake.south_m + bake.spacing_m * (bake.rows - 1); y += b) {
                for (double x = snap(bake.west_m, b); x < bake.west_m + bake.spacing_m * (bake.cols - 1); x += b) {
                    if (def_.InCore(x, y) && wooded(x, y, b)) Canopy(x, y, b, seed);
                }
            }
            for (double y = snap(bake.south_m, fb); y < bake.south_m + bake.spacing_m * (bake.rows - 1); y += fb) {
                for (double x = snap(bake.west_m, fb); x < bake.west_m + bake.spacing_m * (bake.cols - 1); x += fb) {
                    if (std::fabs(x) > def_.far_m - fb || std::fabs(y) > def_.far_m - fb) continue;
                    const bool near_core = x > def_.west_m - 0.5 * fb && x < def_.east_m + 0.5 * fb && y > def_.south_m - 0.5 * fb &&
                                           y < def_.north_m + 0.5 * fb;
                    if (near_core || NearSettlement(x, y, 0.5 * fb + 100.0) || OnFarWater(x, y, 0.5 * fb)) continue;
                    if (wooded(x, y, fb)) Canopy(x, y, fb, seed);
                }
            }
        }
        // Copses scattered over the map, and big woods beyond it.
        const auto copse = [&](double ce, double cn, double radius, double size) {
            for (double y = snap(cn - radius, size); y < cn + radius; y += size) {
                for (double x = snap(ce - radius, size); x < ce + radius; x += size) {
                    const double d = std::hypot(x - ce, y - cn);
                    if (d < radius * (0.65 + 0.6 * noise::Value(seed ^ 0xC0Full, x, y, 0.5 * radius))) Canopy(x, y, size, seed);
                }
            }
        };
        for (int i = 0, tries = 0; i < def_.scatter_count && tries < def_.scatter_count * 40; ++tries) {
            const double r = rng.Range(def_.scatter_min_m, def_.scatter_max_m);
            const double ce = rng.Range(def_.west_m + r, def_.east_m - r), cn = rng.Range(def_.south_m + r, def_.north_m - r);
            if (NearSettlement(ce, cn, r + 150.0) || InForest(ce, cn) || water_.Near(ce, cn, 150.0) || !occupied_.Free(ce, cn, r)) continue;
            copse(ce, cn, r, b);
            ++i;
        }
        const double fb = def_.far_block_m;
        for (int i = 0, tries = 0; i < def_.far_scatter_count && tries < def_.far_scatter_count * 40; ++tries) {
            const double r = rng.Range(def_.far_scatter_min_m, def_.far_scatter_max_m);
            const double ce = rng.Range(-def_.far_m + r, def_.far_m - r), cn = rng.Range(-def_.far_m + r, def_.far_m - r);
            if (def_.InCore(ce, cn) || def_.InCore(ce - r, cn - r) || def_.InCore(ce + r, cn + r) || def_.InCore(ce - r, cn + r) ||
                def_.InCore(ce + r, cn - r) || NearSettlement(ce, cn, r + 300.0) || OnFarWater(ce, cn, r) || !occupied_.Free(ce, cn, r)) {
                continue;
            }
            copse(ce, cn, r, fb);
            ++i;
        }
        // Trees along the river banks, inside the map.
        if (def_.riverside_share > 0.0) {
            for (const MapLineDef& river : def_.rivers) {
                for (double y = snap(def_.south_m, b); y < def_.north_m; y += b) {
                    for (double x = snap(def_.west_m, b); x < def_.east_m; x += b) {
                        const double d = mapgeo::DistToLine(river.points, x, y);
                        if (d < def_.riverside_min_m || d > def_.riverside_max_m) continue;
                        if (noise::Value(seed ^ 0xB4Aull, x, y, 250.0) > def_.riverside_share || NearSettlement(x, y, 100.0)) continue;
                        Canopy(x, y, b, seed);
                    }
                }
            }
        }
    }

    // A point where a farm track, a tree row or a grove may stand: inside the map proper and clear of woods, marsh, water,
    // buildings, sites and settlements; `lines_m` clear of the roads, railways and rivers too (0: the point may be beside
    // one), `built_m` clear of what is built (a grove stands near its own farm).
    bool FarmlandClear(double e, double n, double lines_m, double built_m) const {
        if (!def_.InCore(e, n)) return false;
        if (lines_m > 0.0 && lines_.Near(e, n, lines_m)) return false;
        if (built_m > 0.0 && !occupied_.Free(e, n, built_m)) return false;
        if (water_.Near(e, n, 12.0) || InForest(e, n) || NearSettlement(e, n, 40.0)) return false;
        for (const MapPolygonDef& m : def_.marshes) {
            if (mapgeo::InPolygon(m.points, e, n)) return false;
        }
        const double b = def_.block_m;
        return canopy_cells_.count(CanopyKey((std::floor(e / b) + 0.5) * b, (std::floor(n / b) + 0.5) * b)) == 0;
    }

    bool NearAnySite(double e, double n, double reach_m) const {
        for (const MapSiteDef& s : def_.sites) {
            if (std::hypot(e - s.centre.east_m, n - s.centre.north_m) < reach_m) return true;
        }
        return false;
    }
    // Whether a row or grove there would stand in a site's sectors: within site_clear_m of any site, or position_clear_m of
    // an Osa or dummy position (its launchers stand up to a kilometre out, and the crews fell what masks their antennas).
    bool InSitesSectors(double e, double n) const {
        const MapFarmlandDef& fd = def_.farmland;
        const double position_m = std::max(fd.site_clear_m, fd.position_clear_m);
        for (const MapSiteDef& s : def_.sites) {
            const double reach = s.kind == "osa_position" || s.kind == "dummy_position" ? position_m : fd.site_clear_m;
            if (std::hypot(e - s.centre.east_m, n - s.centre.north_m) < reach) return true;
        }
        return false;
    }

    // Farm tracks along the fields' long sides, then tree rows along some tracks and roads, then a grove round each tanya
    // (roadmap T4). Each from the field grid's own hash, after everything else, so no box laid before moves.
    void LayFarmland() {
        const MapFarmlandDef& fd = def_.farmland;
        if (!fd.laid) return;
        const FieldGrid grid = Fields();
        constexpr double kStepM = 25.0;  // a track's samples
        const std::uint32_t tag = grid.seed ^ 0x7A5C0DEu;
        std::vector<std::vector<MapPoint>> runs;
        int serial = 0;
        ForEachTrackLine([&](const MapPoint& p, const MapPoint& q) {
            const double len = std::hypot(q.east_m - p.east_m, q.north_m - p.north_m);
            const int steps = std::max(1, static_cast<int>(std::ceil(len / kStepM)));
            std::vector<MapPoint> run;
            const auto close_run = [&]() {
                if (run.size() >= 3 || (run.size() == 2 && lane_floor_.Near(run[0].east_m, run[0].north_m, 0.5))) {
                    MapStrip s;
                    s.id = "farm_track_" + std::to_string(++serial);
                    s.surface = MapSurface::Track;
                    s.width_m = fd.track_width_m;
                    // On a detail area's finer ground (its meso relief, roadmap L3) the strip takes a point at
                    // each of its spacings between the run's, so it lies on the swells rather than across them.
                    for (std::size_t j = 0; j < run.size(); ++j) {
                        const MapPoint& m = run[j];
                        if (j > 0) {
                            const MapPoint& a = run[j - 1];
                            const double me =0.5 * (a.east_m + m.east_m), mn = 0.5 * (a.north_m + m.north_m);
                            const MapDetailDef* area = def_.DetailAt(me, mn);
                            // In a sunken lane (A.3.34), every two of its tiles' spacings, so the track lies on its floor.
                            const double fine = area != nullptr ? area->spacing_m : (lane_floor_.Near(me, mn, 1.0) ? 2.0 * def_.land_use.lane_grid_m : kStepM);
                            const int sub = std::max(1, static_cast<int>(std::ceil(kStepM / fine)));
                            for (int k = 1; k < sub; ++k) {
                                const double f = static_cast<double>(k) / sub;
                                const double e = a.east_m + (m.east_m - a.east_m) * f, n = a.north_m + (m.north_m - a.north_m) * f;
                                s.points.push_back({e, n, GroundHeight(e, n) + 0.15});
                            }
                        }
                        s.points.push_back({m.east_m, m.north_m, GroundHeight(m.east_m, m.north_m) + 0.15});
                    }
                    layout_.strips.push_back(std::move(s));
                    runs.push_back(run);
                }
                run.clear();
            };
            // In the hills a track does not climb a bank steeper than a track's grade (A.5 step 5): it stops at
            // its foot and goes on beyond it (the field's edge, not the slope's line).
            const double steepest = def_.land_use.laid ? def_.land_use.max_grade_track : 1e9;
            for (int i = 0; i <= steps; ++i) {
                const double f = static_cast<double>(i) / steps;
                const MapPoint m{p.east_m + (q.east_m - p.east_m) * f, p.north_m + (q.north_m - p.north_m) * f};
                const bool steep = !run.empty() && std::fabs(GroundHeight(m.east_m, m.north_m) - GroundHeight(run.back().east_m, run.back().north_m)) >
                                                       steepest * std::hypot(m.east_m - run.back().east_m, m.north_m - run.back().north_m);
                // Up a sunken lane (A.3.34) the track goes on: the lane is its way up.
                const bool lane = run.empty() ? lane_floor_.Near(m.east_m, m.north_m, 0.5)
                                              : lane_floor_.Near(0.5 * (m.east_m + run.back().east_m), 0.5 * (m.north_m + run.back().north_m), 0.5);
                if (lane) run.push_back(m);
                else if (steep) close_run();
                else if (FarmlandClear(m.east_m, m.north_m, 0.5 * fd.track_width_m + 8.0, 6.0)) run.push_back(m);
                else close_run();
            }
            close_run();
        });
        // A row of trees (a box) along the segment a-b, `side` of the line by `off` m (the road's or track's half width and
        // the row's), unless something stands there or a site's sectors need the sight.
        const auto row = [&](const MapPoint& a, const MapPoint& b, double side, double off, std::uint32_t draw) {
            const double len = std::hypot(b.east_m - a.east_m, b.north_m - a.north_m);
            if (len < 20.0) return;
            const double ue = (b.east_m - a.east_m) / len, un = (b.north_m - a.north_m) / len;
            const double e = 0.5 * (a.east_m + b.east_m) + side * off * un, n = 0.5 * (a.north_m + b.north_m) - side * off * ue;
            if (InSitesSectors(e, n) || !FarmlandClear(e, n, 0.0, 4.0)) return;
            const double h = fd.row_height_min_m + (fd.row_height_max_m - fd.row_height_min_m) * Unit24(Hash32(draw ^ 0x3u));
            Box(MapPart::TreeRow, e, n, 0.92 * len, fd.row_width_m, h, std::atan2(ue, un), 0.3);
        };
        // Along the farm tracks: a piece of four samples at a time, a share of them, on the side each draws.
        for (std::size_t r = 0; r < runs.size(); ++r) {
            const std::vector<MapPoint>& pts = runs[r];
            for (std::size_t i = 0; i + 1 < pts.size(); i += 4) {
                const std::size_t j = std::min(i + 4, pts.size() - 1);
                const std::uint32_t draw = FieldHash(tag ^ 0x11u, static_cast<std::int32_t>(r), static_cast<std::int32_t>(i));
                if (Unit24(draw) >= fd.row_share) continue;
                row(pts[i], pts[j], Unit24(Hash32(draw ^ 0x5u)) < 0.5 ? 1.0 : -1.0, 0.5 * fd.track_width_m + 0.5 * fd.row_width_m + 1.5, draw);
            }
        }
        // On the sunken lanes' banks (A.3.34): shrubs and trees along the top of each bank, a share of each side's 40 m
        // pieces where the lane is a metre or more deep, beyond the bank's top.
        for (std::size_t li = 0; li < lanes_.size(); ++li) {
            const Lane& l = lanes_[li];
            const double len = std::hypot(l.b.east_m - l.a.east_m, l.b.north_m - l.a.north_m);
            const double ue = (l.b.east_m - l.a.east_m) / len, un = (l.b.north_m - l.a.north_m) / len;
            int piece = 0;
            for (double s = 0.0; s + 20.0 < len; s += 40.0, ++piece) {
                const double t = (s + 20.0) / len;
                const double d = l.depth_m * (t < l.peak ? noise::Smooth(t / l.peak) : noise::Smooth((1.0 - t) / (1.0 - l.peak)));
                if (d < 1.0) continue;
                for (int side = -1; side <= 1; side += 2) {
                    const std::uint32_t draw = FieldHash(tag ^ 0x55u, static_cast<std::int32_t>(li), piece * 2 + (side > 0 ? 1 : 0));
                    if (Unit24(draw) >= def_.land_use.lane_row_share) continue;
                    const double off = l.floor_half_m + l.bank_run * d + 0.5 * fd.row_width_m + 0.5;
                    const double e = l.a.east_m + ue * (s + 20.0) + side * off * un, n = l.a.north_m + un * (s + 20.0) - side * off * ue;
                    if (InSitesSectors(e, n) || lines_.Near(e, n, 4.0)) continue;
                    const double h = fd.row_height_min_m + (fd.row_height_max_m - fd.row_height_min_m) * Unit24(Hash32(draw ^ 0x3u));
                    Box(MapPart::TreeRow, e, n, 0.92 * std::min(40.0, len - s), fd.row_width_m, h, std::atan2(ue, un), 0.3, true);
                }
            }
        }
        // Along the main and secondary roads inside the map proper, on the side each piece draws.
        int road_index = 0;
        for (const MapLineDef& road : def_.roads) {
            ++road_index;
            if (road.line_class == "track") continue;
            std::vector<MapPoint> pts;
            for (std::size_t i = 1; i < road.points.size(); ++i) {
                const MapPoint& a = road.points[i - 1];
                const MapPoint& b = road.points[i];
                const double len = std::hypot(b.east_m - a.east_m, b.north_m - a.north_m);
                const int steps = std::max(1, static_cast<int>(std::ceil(len / kStepM)));
                for (int k = pts.empty() ? 0 : 1; k <= steps; ++k) {
                    const double f = static_cast<double>(k) / steps;
                    pts.push_back({a.east_m + (b.east_m - a.east_m) * f, a.north_m + (b.north_m - a.north_m) * f});
                }
            }
            for (std::size_t i = 0; i + 1 < pts.size(); i += 4) {
                const std::size_t j = std::min(i + 4, pts.size() - 1);
                const std::uint32_t draw = FieldHash(tag ^ 0x22u, road_index, static_cast<std::int32_t>(i));
                if (Unit24(draw) >= fd.road_row_share) continue;
                row(pts[i], pts[j], Unit24(Hash32(draw ^ 0x5u)) < 0.5 ? 1.0 : -1.0, 0.5 * road.width_m + 0.5 * fd.row_width_m + 2.5, draw);
            }
        }
        // Along the hills' brooks (A.3.20): alders on one bank, a share of each brook's 100 m pieces, the bank each draws.
        if (def_.land_use.laid && def_.land_use.brook_row_share > 0.0) {
            int brook_index = 0;
            const std::size_t strips = layout_.strips.size();
            for (std::size_t si = 0; si < strips; ++si) {
                const MapStrip& s = layout_.strips[si];
                if (s.surface != MapSurface::Water || s.id.compare(0, 6, "brook_") != 0) continue;
                ++brook_index;
                for (std::size_t i = 0; i + 1 < s.points.size(); i += 4) {
                    const std::size_t j = std::min(i + 4, s.points.size() - 1);
                    const std::uint32_t draw = FieldHash(tag ^ 0x44u, brook_index, static_cast<std::int32_t>(i));
                    if (Unit24(draw) >= def_.land_use.brook_row_share) continue;
                    const std::size_t before = layout_.boxes.size();
                    row({s.points[i].x, s.points[i].y}, {s.points[j].x, s.points[j].y}, Unit24(Hash32(draw ^ 0x5u)) < 0.5 ? 1.0 : -1.0,
                        0.5 * s.width_m + 0.5 * fd.row_width_m + 1.0, draw);
                    if (layout_.boxes.size() > before) layout_.boxes.back().by_water = true;
                }
            }
        }
        // A grove round three sides of each tanya (the fourth, the farm's front, open).
        for (const Farmstead& f : farmsteads_) {
            if (InSitesSectors(f.e, f.n)) continue;
            const double sh = std::sin(f.heading), ch = std::cos(f.heading);
            const double g = fd.grove_width_m;
            struct Belt {
                double fwd, right, length, width;
            };
            const Belt belts[3] = {{-(35.0 + 6.0 + 0.5 * g), 0.0, g, 96.0}, {-8.0, -(38.0 + 0.5 * g), 84.0, g}, {-8.0, 38.0 + 0.5 * g, 84.0, g}};
            for (std::size_t b = 0; b < 3; ++b) {
                const double e = f.e + belts[b].fwd * sh + belts[b].right * ch, n = f.n + belts[b].fwd * ch - belts[b].right * sh;
                if (!FarmlandClear(e, n, 0.0, 0.0)) continue;
                const std::uint32_t draw = FieldHash(tag ^ 0x33u, static_cast<std::int32_t>(std::llround(f.e)), static_cast<std::int32_t>(std::llround(f.n)) + static_cast<std::int32_t>(b));
                const double h = fd.grove_height_min_m + (fd.grove_height_max_m - fd.grove_height_min_m) * Unit24(draw);
                Box(MapPart::TreeRow, e, n, belts[b].length, belts[b].width, h, f.heading, 0.3);
            }
        }
    }

    // Whether a wood's block (of the map proper's size) lies within `reach_m` of (east, north).
    bool NearWoodBlock(double e, double n, double reach_m) const {
        const double b = def_.block_m;
        const double ce = (std::floor(e / b) + 0.5) * b, cn = (std::floor(n / b) + 0.5) * b;
        const int k = static_cast<int>(std::ceil(reach_m / b)) + 1;
        for (int dy = -k; dy <= k; ++dy) {
            for (int dx = -k; dx <= k; ++dx) {
                const double x = ce + dx * b, y = cn + dy * b;
                if (canopy_cells_.count(CanopyKey(x, y)) == 0) continue;
                const double u = std::max(0.0, std::fabs(e - x) - 0.5 * b), v = std::max(0.0, std::fabs(n - y) - 0.5 * b);
                if (std::hypot(u, v) <= reach_m) return true;
            }
        }
        return false;
    }

    // Scrub in the open (L13 step 2, A.3.41; MapLandUseDef's scrub rules): on the hills' grazed slopes and tall grass, a
    // lone bush, a clump or a thicket, each a box (a tree row's part, flagged `scrub`) so the obstacle heights and every
    // sight line see it. One candidate a cell, each from its cell's own hash, after everything else so no box laid
    // before moves; none where a farm track or a row could not stand (FarmlandClear) nor in a site's sectors.
    void LayScrub() {
        const MapLandUseDef& u = def_.land_use;
        if (!u.laid || !def_.landform.bake || (u.scrub_pasture <= 0.0 && u.scrub_tall <= 0.0)) return;
        const LandformBake& bake = *def_.landform.bake;
        const std::uint64_t patches = noise::Mix64(def_.seed ^ 0x5343525542ull);  // "SCRUB"
        const std::uint32_t tag = static_cast<std::uint32_t>(def_.seed) ^ 0x5C2B5u;
        const double c = u.scrub_cell_m;
        const double w = std::max(def_.west_m, bake.west_m), s = std::max(def_.south_m, bake.south_m);
        const double ea = std::min(def_.east_m, bake.west_m + bake.spacing_m * (bake.cols - 1));
        const double nn = std::min(def_.north_m, bake.south_m + bake.spacing_m * (bake.rows - 1));
        for (long long row = CellIndex(s, c); static_cast<double>(row) * c < nn; ++row) {
            for (long long col = CellIndex(w, c); static_cast<double>(col) * c < ea; ++col) {
                const std::uint32_t draw = FieldHash(tag, static_cast<std::int32_t>(col), static_cast<std::int32_t>(row));
                const double e = (static_cast<double>(col) + 0.15 + 0.7 * Unit24(Hash32(draw ^ 0x1u))) * c;
                const double n = (static_cast<double>(row) + 0.15 + 0.7 * Unit24(Hash32(draw ^ 0x2u))) * c;
                const GrassUse g = LandUseGrass(e, n);
                if (g != GrassUse::Pasture && g != GrassUse::Tall) continue;
                double share = g == GrassUse::Pasture ? u.scrub_pasture : u.scrub_tall;
                share *= std::min(u.scrub_slope_most, 1.0 + u.scrub_slope_gain * std::max(0.0, bake.SlopeDeg(e, n) - u.meadow_slope_deg));
                share *= 0.3 + 1.4 * noise::Value(patches, e, n, 400.0);
                if (Unit24(Hash32(draw ^ 0x3u)) >= share) continue;
                // A thicket against a wood (its mantle spreading) or in the tall grass; else a clump or a lone bush.
                const double thicket = NearWoodBlock(e, n, u.scrub_wood_m) ? u.thicket_wood : (g == GrassUse::Tall ? u.thicket_tall : 0.0);
                const double pick = Unit24(Hash32(draw ^ 0x4u)), a = Unit24(Hash32(draw ^ 0x5u)), b2 = Unit24(Hash32(draw ^ 0x6u));
                double len = 0.0, wid = 0.0;
                bool along_contour = false;
                if (pick < thicket) {
                    len = u.scrub_thicket_m * (0.7 + 0.6 * a);
                    wid = len * (0.3 + 0.25 * b2);
                    along_contour = true;
                } else if (pick < thicket + (1.0 - thicket) * u.clump_share) {
                    len = u.scrub_clump_m * (0.7 + 0.6 * a);
                    wid = len * (0.6 + 0.4 * b2);
                } else {
                    len = u.scrub_bush_m * (0.7 + 0.6 * a);
                    wid = len * (0.8 + 0.2 * b2);
                }
                if (InSitesSectors(e, n) || !FarmlandClear(e, n, 0.5 * len + 4.0, 0.5 * len + 2.0)) continue;
                const double h = u.scrub_height_min_m + (u.scrub_height_max_m - u.scrub_height_min_m) * Unit24(Hash32(draw ^ 0x7u));
                // The ground's fall across it: a thicket lies along the contour; its top follows the ground's plane.
                const double half = 0.5 * std::max(len, 8.0);
                const double ge = (GroundHeight(e + half, n) - GroundHeight(e - half, n)) / (2.0 * half);
                const double gn = (GroundHeight(e, n + half) - GroundHeight(e, n - half)) / (2.0 * half);
                const double heading = along_contour && std::hypot(ge, gn) > 0.01 ? std::atan2(gn, -ge) : kPi * Unit24(Hash32(draw ^ 0x8u));
                const std::size_t before = layout_.boxes.size();
                Box(MapPart::TreeRow, e, n, len, wid, h, heading, 0.3);
                if (layout_.boxes.size() == before) continue;  // in a lane or a pond's reach
                MapBox& box = layout_.boxes.back();
                box.scrub = true;
                if (std::hypot(ge, gn) >= kCanopySlopeMin) {
                    box.rise_e = ge;
                    box.rise_n = gn;
                }
            }
        }
    }

    void LayMarshes() {
        const double b = def_.block_m;
        for (const MapPolygonDef& m : def_.marshes) {
            double w = 1e18, e = -1e18, s = 1e18, nn = -1e18;
            for (const MapPoint& p : m.points) {
                w = std::min(w, p.east_m);
                e = std::max(e, p.east_m);
                s = std::min(s, p.north_m);
                nn = std::max(nn, p.north_m);
            }
            for (double y = (std::floor(s / b) + 0.5) * b; y < nn; y += b) {
                for (double x = (std::floor(w / b) + 0.5) * b; x < e; x += b) {
                    if (!mapgeo::InPolygon(m.points, x, y) || water_.Near(x, y, 5.0) || lines_.Near(x, y, 0.5 * b)) continue;
                    Box(MapPart::Marsh, x, y, b, b, 0.25, 0.0, 0.3);
                }
            }
        }
    }

    // The tallest thing standing over each cell of the map, above the ground (woods and buildings).
    // Thin or porous things (masts, chimneys, towers, launchers, tents) and what lies flat do not hide what is behind
    // them; a 50 m cell made opaque by a 0.6 m mast would.
    static bool Opaque(MapPart p) {
        return !(p == MapPart::Marsh || p == MapPart::Pad || p == MapPart::Runway || p == MapPart::Mast || p == MapPart::Chimney ||
                 p == MapPart::Tower || p == MapPart::Launcher || p == MapPart::Tent);
    }

    // The tallest thing standing over each node, above the ground there: every node (the centre of its cell) inside the
    // box's footprint (roadmap R6: no wider than the box). A picture of the obstacles (ObstacleGrid); the paths look the
    // footprints up themselves (ObstacleTop).
    void Stamp(MapGrid& g, const Foot& f) const {
        const int c0 = std::max(0, static_cast<int>(std::ceil((f.e - f.HalfE() - g.west_m) / g.spacing_m)));
        const int c1 = std::min(g.cols - 1, static_cast<int>(std::floor((f.e + f.HalfE() - g.west_m) / g.spacing_m)));
        const int r0 = std::max(0, static_cast<int>(std::ceil((f.n - f.HalfN() - g.south_m) / g.spacing_m)));
        const int r1 = std::min(g.rows - 1, static_cast<int>(std::floor((f.n + f.HalfN() - g.south_m) / g.spacing_m)));
        for (int r = r0; r <= r1; ++r) {
            for (int c = c0; c <= c1; ++c) {
                if (!f.Holds(g.EastOf(c), g.NorthOf(r))) continue;
                double& v = g.At(c, r);
                v = std::max(v, f.TopAt(g.EastOf(c), g.NorthOf(r)) - GroundHeight(g.EastOf(c), g.NorthOf(r)));
            }
        }
    }

    // The footprints of what blocks sight, indexed by cell (the map proper's at 50 m, each detail area's at 25 m, the
    // rest by 50 m cells as they come, and every one in 500 m blocks for the coarse bound), and the obstacle grids drawn
    // from them: the tallest thing over each node of the map proper (50 m) and of each detail area (25 m).
    void BakeObstacles() {
        feet_.clear();
        narrowest_m_ = 0.0;
        for (const MapBox& bx : layout_.boxes) {
            if (!Opaque(bx.part)) continue;
            Foot f;
            f.e = bx.east_m;
            f.n = bx.north_m;
            f.sin_h = std::sin(bx.heading_rad);
            f.cos_h = std::cos(bx.heading_rad);
            f.round = MapPartIsRound(bx.part);
            f.half_l = 0.5 * bx.length_m;
            f.half_w = f.round ? f.half_l : 0.5 * bx.width_m;
            f.top0 = bx.Top();
            f.ge = bx.rise_e;
            f.gn = bx.rise_n;
            f.top = f.top0 + std::fabs(f.ge) * f.HalfE() + std::fabs(f.gn) * f.HalfN();
            f.side = std::max(kFootSpacingFloorM, f.round ? bx.length_m : std::min(bx.length_m, bx.width_m));
            narrowest_m_ = narrowest_m_ > 0.0 ? std::min(narrowest_m_, f.side) : f.side;
            feet_.push_back(f);
        }
        rects_.clear();
        for (const MapDetailDef& a : def_.detail) {
            FootCells c;
            c.cell_m = kDetailObstacleSpacingM;
            c.west_m = a.centre.east_m - a.half_m;
            c.south_m = a.centre.north_m - a.half_m;
            c.cols = c.rows = static_cast<int>(std::ceil(2.0 * a.half_m / c.cell_m)) + 1;
            rects_.push_back(c);
        }
        {
            FootCells c;
            c.cell_m = def_.core_spacing_m;
            c.west_m = def_.west_m;
            c.south_m = def_.south_m;
            c.cols = static_cast<int>(std::ceil((def_.east_m - def_.west_m) / c.cell_m)) + 1;
            c.rows = static_cast<int>(std::ceil((def_.north_m - def_.south_m) / c.cell_m)) + 1;
            rects_.push_back(c);
        }
        for (FootCells& c : rects_) {  // count, then fill
            const std::size_t cells = static_cast<std::size_t>(c.cols) * static_cast<std::size_t>(c.rows);
            std::vector<std::uint32_t> count(cells + 1, 0);
            c.top.assign(cells, Terrain::kNoObstacleTop);
            c.side.assign(cells, 1e300);
            for (int pass = 0; pass < 2; ++pass) {
                for (std::size_t k = 0; k < feet_.size(); ++k) {
                    const Foot& f = feet_[k];
                    const double w = f.e - f.HalfE(), e = f.e + f.HalfE(), s = f.n - f.HalfN(), n = f.n + f.HalfN();
                    if (!c.Overlaps(w, s, e, n)) continue;
                    for (int r = c.Row(s); r <= c.Row(n); ++r) {
                        for (int col = c.Col(w); col <= c.Col(e); ++col) {
                            const std::size_t i = static_cast<std::size_t>(r) * static_cast<std::size_t>(c.cols) + static_cast<std::size_t>(col);
                            if (pass == 0) {
                                ++count[i + 1];
                                c.top[i] = std::max(c.top[i], f.top);
                                c.side[i] = std::min(c.side[i], f.side);
                            } else {
                                c.feet[count[i]++] = static_cast<std::uint32_t>(k);
                            }
                        }
                    }
                }
                if (pass == 0) {
                    for (std::size_t i = 0; i < cells; ++i) count[i + 1] += count[i];
                    c.first = count;
                    c.feet.assign(count[cells], 0);
                }
            }
        }
        loose_.clear();
        // The 500 m blocks over everything that stands: each block's tallest top and narrowest side (no footprint list).
        blocks_ = FootCells();
        blocks_.cell_m = kBlockM;
        tallest_top_m_ = Terrain::kNoObstacleTop;
        tallest_m_ = std::max(0.0, def_.clutter.Tallest());
        for (const Foot& f : feet_) {
            double low = GroundHeight(f.e, f.n);
            for (const double se : {-1.0, 1.0}) {
                for (const double sn : {-1.0, 1.0}) low = std::min(low, GroundHeight(f.e + se * f.HalfE(), f.n + sn * f.HalfN()));
            }
            tallest_m_ = std::max(tallest_m_, f.top - low + 5.0);  // 5 m for the ground between those points
        }
        if (!feet_.empty()) {
            double w = 1e300, e = -1e300, s = 1e300, n = -1e300;
            for (const Foot& f : feet_) {
                w = std::min(w, f.e - f.HalfE());
                e = std::max(e, f.e + f.HalfE());
                s = std::min(s, f.n - f.HalfN());
                n = std::max(n, f.n + f.HalfN());
                tallest_top_m_ = std::max(tallest_top_m_, f.top);
            }
            blocks_.west_m = std::floor(w / kBlockM) * kBlockM;
            blocks_.south_m = std::floor(s / kBlockM) * kBlockM;
            blocks_.cols = static_cast<int>(std::floor((e - blocks_.west_m) / kBlockM)) + 1;
            blocks_.rows = static_cast<int>(std::floor((n - blocks_.south_m) / kBlockM)) + 1;
            const std::size_t cells = static_cast<std::size_t>(blocks_.cols) * static_cast<std::size_t>(blocks_.rows);
            blocks_.top.assign(cells, Terrain::kNoObstacleTop);
            blocks_.side.assign(cells, 1e300);
        }
        for (std::size_t k = 0; k < feet_.size(); ++k) {
            const Foot& f = feet_[k];
            const double w = f.e - f.HalfE(), e = f.e + f.HalfE(), s = f.n - f.HalfN(), n = f.n + f.HalfN();
            for (int r = blocks_.Row(s); r <= blocks_.Row(n); ++r) {
                for (int c = blocks_.Col(w); c <= blocks_.Col(e); ++c) {
                    const std::size_t i = static_cast<std::size_t>(r) * static_cast<std::size_t>(blocks_.cols) + static_cast<std::size_t>(c);
                    blocks_.top[i] = std::max(blocks_.top[i], f.top);
                    blocks_.side[i] = std::min(blocks_.side[i], f.side);
                }
            }
            bool dense = false;  // wholly inside one dense grid: no loose cells needed
            for (const FootCells& c : rects_) dense = dense || (c.Covers(w, s) && c.Covers(e, n));
            if (dense) continue;
            for (long long y = CellIndex(s, kLooseCellM); y <= CellIndex(n, kLooseCellM); ++y) {
                for (long long x = CellIndex(w, kLooseCellM); x <= CellIndex(e, kLooseCellM); ++x) {
                    loose_[PairKey(x, y)].push_back(static_cast<std::uint32_t>(k));
                }
            }
        }
        obstacles_.west_m = def_.west_m;
        obstacles_.south_m = def_.south_m;
        obstacles_.spacing_m = def_.core_spacing_m;
        obstacles_.cols = core_.cols;
        obstacles_.rows = core_.rows;
        obstacles_.values.assign(core_.values.size(), 0.0);
        detail_obstacles_.assign(def_.detail.size(), MapGrid());
        for (std::size_t i = 0; i < def_.detail.size(); ++i) {
            const MapDetailDef& a = def_.detail[i];
            MapGrid& g = detail_obstacles_[i];
            g.spacing_m = kDetailObstacleSpacingM;
            g.west_m = a.centre.east_m - a.half_m;
            g.south_m = a.centre.north_m - a.half_m;
            g.cols = static_cast<int>(std::lround(2.0 * a.half_m / g.spacing_m)) + 1;
            g.rows = g.cols;
            g.values.assign(static_cast<std::size_t>(g.cols) * static_cast<std::size_t>(g.rows), 0.0);
        }
        for (const Foot& f : feet_) {
            if (def_.InCore(f.e, f.n)) Stamp(obstacles_, f);
            for (std::size_t i = 0; i < def_.detail.size(); ++i) {
                const MapDetailDef& a = def_.detail[i];
                if (std::fabs(f.e - a.centre.east_m) < a.half_m + f.HalfE() && std::fabs(f.n - a.centre.north_m) < a.half_m + f.HalfN()) {
                    Stamp(detail_obstacles_[i], f);
                }
            }
        }
    }
    static constexpr double kDetailObstacleSpacingM = 25.0;

    MapDef def_;
    MapGrid core_, far_, country_, beyond_, obstacles_;
    std::vector<MapGrid> detail_ground_, detail_obstacles_;  // per detail area, in Def().detail's order
    std::vector<const MapGrid*> levels_;                    // DrawnLevels
    DetailLines detail_lines_;
    std::vector<Flat> flats_;
    std::vector<LineFit> fits_;                                  // the lines' cuts and fills (BakeLineFits)
    std::vector<Lane> lanes_;                                    // the sunken lanes (BakeLanes)
    std::vector<MapGrid> lane_tiles_;                            // their tiles of finer ground
    std::unordered_map<long long, int> lane_tile_at_;           // a core cell's tile
    std::size_t lane_first_ = 0, lane_end_ = 0;                  // the tiles' range in levels_
    mapgeo::SegmentIndex lane_floor_{250.0}, lane_reach_{250.0}; // their floors, and their banks' tops
    std::vector<Pond> ponds_;                                    // the villages' ponds (BakeLanes)
    mapgeo::SegmentIndex pond_reach_{250.0};                     // their banks
    std::unordered_map<long long, std::vector<int>> fit_cells_;  // by kFitCellM cell
    MapLayout layout_;
    struct Farmstead {
        double e, n, heading;
    };
    std::vector<Farmstead> farmsteads_;  // the tanyas laid (their groves: LayFarmland)
    mapgeo::SegmentIndex lines_{250.0};
    mapgeo::SegmentIndex water_{250.0};
    mapgeo::SegmentIndex river_water_{250.0};  // the rivers alone (NearWater asks the ponds by their ellipses)
    mapgeo::SegmentIndex far_water_{250.0};  // the country's rivers beyond the map proper (WaterAt)
    struct LakeBox {
        double w, s, e, n;  // the shore's bounds
        bool country;       // the country's (beyond the map proper), else the map's
        std::size_t index;
    };
    std::vector<LakeBox> lake_boxes_;
    bool has_water_ = false;
    // Where water may be (WaterAt's quick no): 100 m cells over the water's bounds, set wherever a river's or a lake's
    // bounds, widened by a cell, reach; the exact test follows only there.
    struct WaterGrid {
        double west = 0.0, south = 0.0;
        long long nx = 0, ny = 0;
        std::vector<std::uint64_t> bits;
        static constexpr double kCellM = 100.0;
        long long Cell(double v, double origin) const { return static_cast<long long>(std::floor((v - origin) / kCellM)); }
        bool Maybe(double e, double n) const {
            const long long x = Cell(e, west), y = Cell(n, south);
            if (x < 0 || y < 0 || x >= nx || y >= ny) return false;
            const long long i = y * nx + x;
            return ((bits[static_cast<std::size_t>(i >> 6)] >> (i & 63)) & 1u) != 0;
        }
        void Mark(double w, double s, double e, double n) {
            const long long x0 = std::max(0LL, Cell(w, west) - 1), x1 = std::min(nx - 1, Cell(e, west) + 1);
            const long long y0 = std::max(0LL, Cell(s, south) - 1), y1 = std::min(ny - 1, Cell(n, south) + 1);
            for (long long y = y0; y <= y1; ++y) {
                for (long long x = x0; x <= x1; ++x) {
                    const long long i = y * nx + x;
                    bits[static_cast<std::size_t>(i >> 6)] |= std::uint64_t{1} << (i & 63);
                }
            }
        }
    };
    WaterGrid water_grid_;

    // WaterAt's grid: every river segment's bounds widened by its half width, and every lake's (BuildIndices's lakes).
    void BuildWaterGrid() {
        if (!has_water_) return;
        struct Box {
            double w, s, e, n;
        };
        std::vector<Box> boxes;
        const auto add_river = [&](const MapLineDef& r) {
            const double hw = 0.5 * r.width_m;
            for (std::size_t i = 1; i < r.points.size(); ++i) {
                const MapPoint& a = r.points[i - 1];
                const MapPoint& b = r.points[i];
                boxes.push_back({std::min(a.east_m, b.east_m) - hw, std::min(a.north_m, b.north_m) - hw,
                                 std::max(a.east_m, b.east_m) + hw, std::max(a.north_m, b.north_m) + hw});
            }
        };
        for (const MapLineDef& r : def_.rivers) add_river(r);
        for (const MapLineDef& r : detail_lines_.rivers) add_river(r);
        if (def_.far_ground) {
            for (const MapLineDef& r : def_.far_ground->rivers) add_river(r);
        }
        for (const LakeBox& l : lake_boxes_) boxes.push_back({l.w, l.s, l.e, l.n});
        if (boxes.empty()) return;
        Box all = boxes.front();
        for (const Box& b : boxes) {
            all.w = std::min(all.w, b.w);
            all.s = std::min(all.s, b.s);
            all.e = std::max(all.e, b.e);
            all.n = std::max(all.n, b.n);
        }
        WaterGrid& g = water_grid_;
        g.west = all.w - 2.0 * WaterGrid::kCellM;
        g.south = all.s - 2.0 * WaterGrid::kCellM;
        g.nx = static_cast<long long>(std::ceil((all.e - g.west) / WaterGrid::kCellM)) + 3;
        g.ny = static_cast<long long>(std::ceil((all.n - g.south) / WaterGrid::kCellM)) + 3;
        g.bits.assign(static_cast<std::size_t>((g.nx * g.ny + 63) / 64), 0);
        for (const Box& b : boxes) g.Mark(b.w, b.s, b.e, b.n);
    }
    mapgeo::Occupancy occupied_{40.0};
    std::unordered_set<long long> canopy_cells_;
    // What blocks sight (BakeObstacles): the footprints, their dense cells (the detail areas', then the map proper's),
    // the loose cells beyond them, the 500 m blocks' tallest top and narrowest side.
    std::vector<Foot> feet_;
    std::vector<FootCells> rects_;
    std::unordered_map<long long, std::vector<std::uint32_t>> loose_;
    FootCells blocks_;  // the 500 m blocks: top and side only
    double narrowest_m_ = 0.0;
    double tallest_top_m_ = Terrain::kNoObstacleTop;
    double tallest_m_ = 0.0;
    struct ClutterTown {
        double e, n, r;
        bool village;
    };
    std::vector<ClutterTown> clutter_towns_;
};

// ---------------------------------------------------------------------------------------------- frames

// A point of the map in a scenario's frame, and back. Exact through the Earth-centred frame (Bowring's closed form for
// the geodetic latitude, millimetres at these heights).
class MapFrameLink {
public:
    MapFrameLink(const GeoPoint& map_origin, const GeoPoint& frame_origin) : map_(map_origin), frame_(frame_origin) {
        // The horizontal part of frame -> map is affine: a 2x2 and an offset.
        const Vec3 o = map_.EcefToEnu(frame_.EnuToEcef({0.0, 0.0, 0.0}));
        const Vec3 ex = map_.EcefToEnu(frame_.EnuToEcef({1000.0, 0.0, 0.0}));
        const Vec3 ny = map_.EcefToEnu(frame_.EnuToEcef({0.0, 1000.0, 0.0}));
        off_e_ = o.x;
        off_n_ = o.y;
        a_ = (ex.x - o.x) / 1000.0;
        b_ = (ny.x - o.x) / 1000.0;
        c_ = (ex.y - o.y) / 1000.0;
        d_ = (ny.y - o.y) / 1000.0;
        frame_ecef_ = frame_.EnuToEcef({0.0, 0.0, 0.0});
    }

    // The map's east and north under the scenario's (east, north).
    MapPoint FrameToMap(double east_m, double north_m) const {
        return {off_e_ + a_ * east_m + b_ * north_m, off_n_ + c_ * east_m + d_ * north_m};
    }

    // The point `alt_m` above sea level over the map's (east, north), in the scenario's ENU.
    Vec3 MapToFrame(double east_m, double north_m, double alt_m) const {
        GeoPoint g = Geodetic(map_.EnuToEcef({east_m, north_m, 0.0}));
        g.alt_m = alt_m;
        return frame_.EcefToEnu(GeodeticToEcef(g));
    }

    // The local east, north and up at the map's (east, north), as directions in the scenario's ENU: what stands
    // upright there leans this way in the scenario's frame.
    void AxesAt(double east_m, double north_m, Vec3& east, Vec3& north, Vec3& up) const {
        const GeoPoint g = Geodetic(map_.EnuToEcef({east_m, north_m, 0.0}));
        const double sl = std::sin(g.lat_rad), cl = std::cos(g.lat_rad), so = std::sin(g.lon_rad), co = std::cos(g.lon_rad);
        east = Rotate({-so, co, 0.0});
        north = Rotate({-sl * co, -sl * so, cl});
        up = Rotate({cl * co, cl * so, sl});
    }

    // The scenario's (east, north) over the map's (east, north): the inverse of FrameToMap (exactly: FrameToMap of it
    // is the map's point again).
    void MapToFrameEN(double map_e, double map_n, double& east_m, double& north_m) const {
        const double de = map_e - off_e_, dn = map_n - off_n_;
        const double det = a_ * d_ - b_ * c_;
        east_m = (d_ * de - b_ * dn) / det;
        north_m = (a_ * dn - c_ * de) / det;
    }
    // The point of the ground, or anything standing on it, in the scenario's ENU: `alt_m` above sea level straight under
    // the scenario's frame (its z) at the map's (east, north) (roadmap R5: the vertical the sim's GroundEnu uses, so what
    // the game draws there is where the sim has the ground). Not MapToFrame, whose vertical is the map's local up.
    Vec3 GroundPoint(double map_e, double map_n, double alt_m) const {
        double x = 0.0, y = 0.0;
        MapToFrameEN(map_e, map_n, x, y);
        return GroundPointInFrame(frame_, x, y, alt_m);
    }

    const LocalFrame& MapFrame() const { return map_; }
    const LocalFrame& Frame() const { return frame_; }

private:
    Vec3 Rotate(const Vec3& ecef_dir) const { return frame_.EcefToEnu(frame_ecef_ + ecef_dir); }

    static GeoPoint Geodetic(const Vec3& p) {
        const double a = wgs84::kSemiMajorAxis, b = wgs84::kSemiMinorAxis, e2 = wgs84::kEccentricitySq;
        const double ep2 = (a * a - b * b) / (b * b);
        const double q = std::sqrt(p.x * p.x + p.y * p.y);
        const double th = std::atan2(p.z * a, q * b);
        const double st = std::sin(th), ct = std::cos(th);
        GeoPoint g;
        g.lat_rad = std::atan2(p.z + ep2 * b * st * st * st, q - e2 * a * ct * ct * ct);
        g.lon_rad = std::atan2(p.y, p.x);
        const double sl = std::sin(g.lat_rad);
        const double n = a / std::sqrt(1.0 - e2 * sl * sl);
        g.alt_m = q / std::cos(g.lat_rad) - n;
        return g;
    }

    LocalFrame map_, frame_;
    Vec3 frame_ecef_;
    double off_e_ = 0.0, off_n_ = 0.0, a_ = 1.0, b_ = 0.0, c_ = 0.0, d_ = 1.0;
};

// Roadmap R5's contract, checked: at `samples` random points of every drawn level (where it is the ground), the sim's
// height (MapData::GroundHeight) is the height on the drawn triangle of the cell's corners to a millimetre, and the
// sim's ground point there in the scenario's frame (GroundPointInFrame) lies on the triangle the game draws through
// the corners' GroundPoints, within the chord's sag under the Earth's curve (a triangle is flat, the ground's frame z
// bends: s^2 / 4R over a cell of side s, 1 cm at 500 m, 0.6 m on the 4 km land beyond). False, and why, at the first
// point that does not.
inline bool DrawnGroundAgrees(const MapData& map, const MapFrameLink& link, int samples, std::string* why = nullptr) {
    const std::vector<const MapGrid*> levels = map.DrawnLevels();
    std::uint64_t seed = 0x52355EEDULL;
    const auto uniform = [&seed]() {
        seed = noise::Mix64(seed);
        return static_cast<double>(seed >> 11) * (1.0 / 9007199254740992.0);
    };
    char text[256];
    for (std::size_t li = 0; li < levels.size(); ++li) {
        const MapGrid& g = *levels[li];
        const double sag_m = 1.1 * g.spacing_m * g.spacing_m / (4.0 * wgs84::kMeanRadius) + 2e-3;
        const double width = g.spacing_m * (g.cols - 1), height = g.spacing_m * (g.rows - 1);
        int done = 0;
        for (int tried = 0; done < samples && tried < 100 * samples; ++tried) {
            const double e = g.west_m + uniform() * width, n = g.south_m + uniform() * height;
            if (map.LevelAt(e, n) != static_cast<int>(li)) continue;
            int c = 0, r = 0;
            g.CellOf(e, n, c, r);
            if (!map.DrawsCell(li, c, r)) {
                std::snprintf(text, sizeof(text), "level %zu: the ground at (%.0f, %.0f) is a cell it does not draw", li, e, n);
                if (why != nullptr) *why = text;
                return false;
            }
            const double tx = (e - g.EastOf(c)) / g.spacing_m, ty = (n - g.NorthOf(r)) / g.spacing_m;
            // The triangle's corners (map east, north) and weights at the point.
            int cc[3], rr[3];
            double wt[3];
            if (tx + ty <= 1.0) {
                cc[0] = c; rr[0] = r; cc[1] = c + 1; rr[1] = r; cc[2] = c; rr[2] = r + 1;
                wt[0] = 1.0 - tx - ty; wt[1] = tx; wt[2] = ty;
            } else {
                cc[0] = c + 1; rr[0] = r + 1; cc[1] = c; rr[1] = r + 1; cc[2] = c + 1; rr[2] = r;
                wt[0] = tx + ty - 1.0; wt[1] = 1.0 - tx; wt[2] = 1.0 - ty;
            }
            double h_tri = 0.0;
            Vec3 corner[3];
            for (int k = 0; k < 3; ++k) {
                const double hk = g.At(cc[k], rr[k]);
                h_tri += wt[k] * hk;
                corner[k] = link.GroundPoint(g.EastOf(cc[k]), g.NorthOf(rr[k]), hk);
            }
            const double h = map.GroundHeight(e, n);
            if (std::fabs(h - h_tri) > 1e-3) {
                std::snprintf(text, sizeof(text), "level %zu at (%.0f, %.0f): the sim's ground %.3f m, the drawn triangle's %.3f m", li, e, n, h, h_tri);
                if (why != nullptr) *why = text;
                return false;
            }
            // The drawn triangle in the scenario's frame, at the point's (x, y): weights from the corners' x, y.
            double x = 0.0, y = 0.0;
            link.MapToFrameEN(e, n, x, y);
            const Vec3 a = corner[0], b = corner[1], d = corner[2];
            const double det = (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
            const double u = ((x - a.x) * (d.y - a.y) - (d.x - a.x) * (y - a.y)) / det;
            const double v = ((b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y)) / det;
            const double z_drawn = a.z + u * (b.z - a.z) + v * (d.z - a.z);
            const double z_sim = GroundPointInFrame(link.Frame(), x, y, h).z;
            if (std::fabs(z_drawn - z_sim) > sag_m) {
                std::snprintf(text, sizeof(text), "level %zu at (%.0f, %.0f): the sim's ground point is %.3f m off the drawn triangle (allowed %.3f)", li,
                              e, n, z_sim - z_drawn, sag_m);
                if (why != nullptr) *why = text;
                return false;
            }
            ++done;
        }
        if (done < samples) {
            std::snprintf(text, sizeof(text), "level %zu: only %d of %d points where it is the ground", li, done, samples);
            if (why != nullptr) *why = text;
            return false;
        }
    }
    return true;
}

// Roadmap R5's other half: no ground drawn twice. Every cell a level draws (DrawsCell) shares no area with any finer
// level, so no coarse triangle can lie over (and hide) the finer ground the sim stands things on, or under it. False,
// and why, at the first cell that does.
inline bool NoGroundDrawnTwice(const MapData& map, std::string* why = nullptr) {
    const std::vector<const MapGrid*> levels = map.DrawnLevels();
    char text[256];
    for (std::size_t li = 1; li < levels.size(); ++li) {
        const MapGrid& g = *levels[li];
        for (int r = 0; r + 1 < g.rows; ++r) {
            for (int c = 0; c + 1 < g.cols; ++c) {
                const double w = g.EastOf(c), e = g.EastOf(c + 1), s = g.NorthOf(r), n = g.NorthOf(r + 1);
                for (std::size_t j = 0; j < li; ++j) {
                    const MapGrid& f = *levels[j];
                    const double fe = f.EastOf(f.cols - 1), fn = f.NorthOf(f.rows - 1);
                    const double across = std::min(e, fe) - std::max(w, f.west_m), up = std::min(n, fn) - std::max(s, f.south_m);
                    if (across <= 1e-6 || up <= 1e-6) continue;  // no area in common
                    if (!map.DrawsCell(li, c, r)) break;           // wholly inside a finer level: not drawn
                    std::snprintf(text, sizeof(text), "level %zu's cell (%.0f..%.0f, %.0f..%.0f) is drawn and overlaps level %zu by %.0f x %.0f m",
                                  li, w, e, s, n, j, across, up);
                    if (why != nullptr) *why = text;
                    return false;
                }
            }
        }
    }
    return true;
}

// What stands on the map on the session's day besides its boxes, in the map's frame: the standing crops
// (scenery/standing_crops.hpp StandingCrops, roadmap L5 and D4). MapTerrain merges it with the boxes.
class MapStandingObstacles {
public:
    MapStandingObstacles() = default;
    MapStandingObstacles(const MapStandingObstacles&) = default;
    MapStandingObstacles& operator=(const MapStandingObstacles&) = default;
    virtual ~MapStandingObstacles() = default;
    // How high it stands over the ground at (east, north), its top there above sea level (Terrain::kNoObstacleTop: none),
    // and the tallest within `radius_m`.
    virtual double StandAt(double e, double n) const = 0;
    virtual double TopAt(double e, double n) const = 0;
    virtual double StandWithin(double e, double n, double radius_m) const = 0;
    // A bound on its top over the ground segment's bounds; every stretch of it the segment crosses (as MapData's chords).
    virtual double TopBound(double e0, double n0, double e1, double n1) const = 0;
    virtual void Chords(double e0, double n0, double e1, double n1, double below_m, ObstacleChordSink& sink) const = 0;
    virtual double TallestStand() const = 0;
    virtual double TallestTop() const = 0;
    // The spacing a path looks at it at where no chords are walked (> 0 while anything stands).
    virtual double CellM() const = 0;
};

// The map's ground as a scenario's terrain: heights above sea level under the scenario's (east, north).
class MapTerrain final : public Terrain {
public:
    MapTerrain(std::shared_ptr<const MapData> map, const GeoPoint& frame_origin)
        : map_(std::move(map)), link_(map_->Def().origin, frame_origin) {}

    // What stands on the day besides the boxes (the standing crops); null: nothing.
    void SetStanding(std::shared_ptr<const MapStandingObstacles> standing) {
        standing_ = standing && standing->TallestStand() > 0.0 ? std::move(standing) : nullptr;
    }
    const MapStandingObstacles* Standing() const { return standing_.get(); }

    double HeightAt(double east_m, double north_m) const override {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        return map_->GroundHeight(p.east_m, p.north_m);
    }
    double ObstacleHeightAt(double east_m, double north_m) const override {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        const double box = map_->ObstacleHeight(p.east_m, p.north_m);
        return standing_ ? std::max(box, standing_->StandAt(p.east_m, p.north_m)) : box;
    }
    // The map's boxes as footprints (roadmap R6): a path looks at them at their own spacing (terrain.hpp ObstaclesAlong).
    // The scenario's frame and the map's are an affine pair, near enough a rotation, so a segment stays a segment and
    // a footprint's sides keep their lengths. The standing crops are walked as chords too.
    double ObstacleSpacingM() const override {
        const double narrow = map_->NarrowestObstacle();
        return narrow > 0.0 || !standing_ ? narrow : standing_->CellM();
    }
    double ObstacleTopCeilingM() const override {
        return standing_ ? std::max(map_->TallestObstacleTop(), standing_->TallestTop()) : map_->TallestObstacleTop();
    }
    double ObstacleTallestM() const override {
        return standing_ ? std::max(map_->TallestObstacle(), standing_->TallestStand()) : map_->TallestObstacle();
    }
    bool WaterAt(double east_m, double north_m) const override {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        return map_->WaterAt(p.east_m, p.north_m);
    }
    bool HasWater() const override { return map_->HasWater(); }
    double ObstacleTopAt(double east_m, double north_m) const override {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        const double box = map_->ObstacleTop(p.east_m, p.north_m);
        return standing_ ? std::max(box, standing_->TopAt(p.east_m, p.north_m)) : box;
    }
    double ObstacleTopBoundM(double e0, double n0, double e1, double n1, double below_m, double& spacing_m) const override {
        const MapPoint a = link_.FrameToMap(e0, n0), b = link_.FrameToMap(e1, n1);
        double top = map_->ObstacleTopBound(a.east_m, a.north_m, b.east_m, b.north_m, below_m, spacing_m);
        if (standing_) {
            const double crop = standing_->TopBound(a.east_m, a.north_m, b.east_m, b.north_m);
            if (crop > Terrain::kNoObstacleTop) {
                top = std::max(top, crop);
                spacing_m = spacing_m > 0.0 ? std::min(spacing_m, standing_->CellM()) : standing_->CellM();
            }
        }
        return top;
    }
    bool ObstacleChords(double e0, double n0, double e1, double n1, double below_m, ObstacleChordSink& sink) const override {
        const MapPoint a = link_.FrameToMap(e0, n0), b = link_.FrameToMap(e1, n1);  // affine: a fraction stays a fraction
        // Once the sink has said stop, neither the boxes nor the crops tell it more.
        struct Once final : ObstacleChordSink {
            ObstacleChordSink& to;
            bool going = true;
            explicit Once(ObstacleChordSink& sink_to) : to(sink_to) {}
            bool Chord(double t_in, double t_out, double top_in_m, double top_out_m) override {
                if (going) going = to.Chord(t_in, t_out, top_in_m, top_out_m);
                return going;
            }
        } once(sink);
        map_->ObstacleChords(a.east_m, a.north_m, b.east_m, b.north_m, below_m, once);
        if (standing_ && once.going) standing_->Chords(a.east_m, a.north_m, b.east_m, b.north_m, below_m, once);
        return true;
    }
    // The tallest box whose footprint comes within `radius_m` of the scenario's (east, north) (MapData::ObstacleHeightWithin),
    // or standing crop.
    double ObstacleHeightWithin(double east_m, double north_m, double radius_m) const {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        const double box = map_->ObstacleHeightWithin(p.east_m, p.north_m, radius_m);
        return standing_ ? std::max(box, standing_->StandWithin(p.east_m, p.north_m, radius_m)) : box;
    }
    // The nearest point of a road's centre line to the scenario's (east, north), within `within_m` of it (ENU; its z is
    // not the ground's), and that road's width. False if no road is that near.
    bool NearestRoad(double east_m, double north_m, double within_m, Vec3& centre, double& width_m) const {
        const MapPoint p = link_.FrameToMap(east_m, north_m);
        double best = within_m;
        bool found = false;
        MapPoint at;
        for (const MapLineDef& r : map_->Def().roads) {
            for (std::size_t i = 1; i < r.points.size(); ++i) {
                const MapPoint& a = r.points[i - 1];
                const double de = r.points[i].east_m - a.east_m, dn = r.points[i].north_m - a.north_m;
                const double len2 = de * de + dn * dn;
                const double t = len2 > 0.0 ? std::clamp(((p.east_m - a.east_m) * de + (p.north_m - a.north_m) * dn) / len2, 0.0, 1.0) : 0.0;
                const double qe = a.east_m + t * de, qn = a.north_m + t * dn;
                const double d = std::hypot(p.east_m - qe, p.north_m - qn);
                if (d < best) {
                    best = d;
                    at = MapPoint{qe, qn};
                    width_m = r.width_m;
                    found = true;
                }
            }
        }
        if (found) centre = link_.MapToFrame(at.east_m, at.north_m, 0.0);
        return found;
    }

    const MapData& Map() const { return *map_; }
    const std::shared_ptr<const MapData>& MapPtr() const { return map_; }
    const MapFrameLink& Link() const { return link_; }

private:
    std::shared_ptr<const MapData> map_;
    MapFrameLink link_;
    std::shared_ptr<const MapStandingObstacles> standing_;
};

// ---------------------------------------------------------------------------------------------- loading

namespace detail {

class MapLoader : public ConsoleLoader {
public:
    bool Load(const json::Value& root, MapDef& out) {
        if (!Keys(root, "", {"map_id", "name", "description", "status", "source", "confidence", "notes", "origin", "seed", "extent_km",
                             "far_km", "far_ground", "town_buildings_per_km2", "airspace", "terrain", "rivers", "roads", "railways", "settlements", "farmsteads", "farmland",
                             "forests", "woods", "marshes", "lakes", "sites", "detail_settlements"}) ||
            !RequireString(root, "", "map_id", out.map_id) || !RequireString(root, "", "name", out.name) ||
            !OptionalString(root, "", "description", out.description) || !OptionalString(root, "", "far_ground", out.far_ground_file) ||
            !Provenance(root, "") || !OriginAndSeed(root, out)) {
            return false;
        }
        const json::Value* ext = root.Find("extent_km");
        if (ext == nullptr) return Fail("extent_km", "required");
        double w = 0.0, e = 0.0, s = 0.0, n = 0.0;
        if (!Keys(*ext, "extent_km", {"west", "east", "south", "north"}) || !Number(*ext, "extent_km", "west", w) ||
            !Number(*ext, "extent_km", "east", e) || !Number(*ext, "extent_km", "south", s) || !Number(*ext, "extent_km", "north", n)) {
            return false;
        }
        if (e <= w || n <= s) return Fail("extent_km", "east must be beyond west and north beyond south");
        out.west_m = w * 1000.0;
        out.east_m = e * 1000.0;
        out.south_m = s * 1000.0;
        out.north_m = n * 1000.0;
        double far_km = 150.0;
        if (!OptionalNumber(root, "", "far_km", far_km)) return false;
        if (!OptionalNumber(root, "", "town_buildings_per_km2", out.town_buildings_per_km2)) return false;
        if (out.town_buildings_per_km2 < 0.0 || out.town_buildings_per_km2 > 300.0) return Fail("town_buildings_per_km2", "expected 0 to 300");
        out.far_m = far_km * 1000.0;
        if (out.far_m < std::max({std::fabs(out.west_m), out.east_m, std::fabs(out.south_m), out.north_m})) {
            return Fail("far_km", "the far ground must reach beyond the map");
        }
        if (const json::Value* a = root.Find("airspace")) {
            double r = out.airspace_radius_m / 1000.0;
            if (!Keys(*a, "airspace", {"radius_km", "ceiling_m", "notes"}) || !OptionalNumber(*a, "airspace", "radius_km", r) ||
                !OptionalNumber(*a, "airspace", "ceiling_m", out.airspace_ceiling_m)) {
                return false;
            }
            out.airspace_radius_m = r * 1000.0;
        }
        return LoadTerrain(root, out) && LoadLines(root, "rivers", "river", out.rivers) && LoadLines(root, "roads", "", out.roads) &&
               LoadLines(root, "railways", "rail", out.railways) && LoadSettlements(root, out) && LoadFarmsteads(root, out) && LoadFarmland(root, out) &&
               LoadPolygons(root, "forests", out.forests) && LoadPolygons(root, "marshes", out.marshes) && LoadLakes(root, out.lakes) &&
               LoadWoods(root, out) &&
               LoadSites(root, out) && LoadDetail(root, out) && LoadSettlements(root, "detail_settlements", out.detail_settlements) &&
               DetailTownsInAreas(out);
    }

    // A district's map that extends another (track O, O6; "extends": the base's file): the base as it is, with this file's
    // id, name and description, and its detail areas, their towns and the district's tracks added to the base's, each
    // checked as the base's own are and against them (an area overlapping one of the base's, a track's id twice).
    bool LoadExtension(const json::Value& root, MapDef& out) {
        if (!Keys(root, "", {"map_id", "name", "description", "status", "source", "confidence", "notes", "extends", "terrain", "roads",
                             "detail_settlements"}) ||
            !RequireString(root, "", "map_id", out.map_id) || !RequireString(root, "", "name", out.name) ||
            !OptionalString(root, "", "description", out.description) || !Provenance(root, "")) {
            return false;
        }
        if (const json::Value* t = root.Find("terrain")) {
            if (!Keys(*t, "terrain", {"detail", "notes"})) return false;
        }
        return LoadDetail(root, out) && LoadLines(root, "roads", "", out.roads) &&
               LoadSettlements(root, "detail_settlements", out.detail_settlements) && DetailTownsInAreas(out);
    }

    bool ValidateArea(const MapDef& out, const MapDetailDef& d, const std::string& p) {
        const double w = d.centre.east_m - d.half_m, e = d.centre.east_m + d.half_m;
        const double s = d.centre.north_m - d.half_m, n = d.centre.north_m + d.half_m;
        const bool in_core = out.InCore(w, s) && out.InCore(e, n);
        const bool outside_core = w >= out.east_m || e <= out.west_m || s >= out.north_m || n <= out.south_m;
        if (!in_core && !outside_core) return Fail(p, "must lie wholly inside the map proper or wholly outside it");
        if (std::max({std::fabs(w), std::fabs(e), std::fabs(s), std::fabs(n)}) > out.far_m) return Fail(p, "must lie inside the far ground");
        const double coarse = in_core ? out.core_spacing_m : out.far_spacing_m;
        const double west0 = in_core ? out.west_m : -out.far_m, south0 = in_core ? out.south_m : -out.far_m;
        const auto on_node = [](double v0, double step) { return std::fabs(v0 / step - std::round(v0 / step)) < 1e-9; };
        if (!on_node(w - west0, coarse) || !on_node(e - west0, coarse) || !on_node(s - south0, coarse) || !on_node(n - south0, coarse)) {
            return Fail(p, "its edges must fall on the nodes of the ground it lies in (every " + std::to_string(static_cast<int>(coarse)) + " m)");
        }
        if (!on_node(coarse, d.spacing_m)) return Fail(Join(p, "spacing_m"), "must divide the spacing of the ground it lies in");
        for (const MapDetailDef& o : out.detail) {
            if (o.id == d.id) return Fail(Join(p, "id"), "'" + d.id + "' is listed twice");
            if (std::fabs(o.centre.east_m - d.centre.east_m) < o.half_m + d.half_m && std::fabs(o.centre.north_m - d.centre.north_m) < o.half_m + d.half_m) {
                return Fail(p, "overlaps the detail area '" + o.id + "'");
            }
        }
        return true;
    }

    // The ground another file shapes (a country's, named as a district's "far_ground"): its origin, seed, terrain, rivers
    // and lakes; and its roads and railways (imported into the district's detail areas) and its towns (their places,
    // radii and kinds: the clutter of those the district does not lay out). The rest of that file is its own loader's
    // business.
    bool LoadGround(const json::Value& root, MapDef& out) {
        if (!OriginAndSeed(root, out) || !LoadTerrain(root, out) || !LoadLines(root, "rivers", "river", out.rivers) ||
            !LoadPolygons(root, "forests", out.forests) || !LoadLakes(root, out.lakes) || !LoadLines(root, "roads", "", out.roads) || !LoadLines(root, "railways", "rail", out.railways)) {
            return false;
        }
        if (const json::Value* list = OptionalArray(root, "", "settlements")) {
            for (std::size_t i = 0; i < list->items.size(); ++i) {
                const json::Value& v = list->items[i];
                const std::string p = Index("settlements", i);
                MapSettlementDef s;
                double r = 0.5;
                if (!RequireString(v, p, "id", s.id) || !RequireString(v, p, "kind", s.kind) || !Centre(v, p, s.centre) ||
                    !Number(v, p, "radius_km", r) || !OptionalString(v, p, "name", s.name)) {
                    return false;
                }
                s.radius_m = r * 1000.0;
                out.settlements.push_back(std::move(s));
            }
        } else if (!Message().empty()) {
            return false;
        }
        return true;
    }

protected:  // the country map's loader (simcore/country_map.hpp) reads its terrain, lines and polygons the same way
    bool OriginAndSeed(const json::Value& root, MapDef& out) {
        const json::Value* o = root.Find("origin");
        if (o == nullptr) return Fail("origin", "required");
        double lat = 0.0, lon = 0.0, alt = 0.0;
        if (!Keys(*o, "origin", {"lat_deg", "lon_deg", "alt_m"}) || !Number(*o, "origin", "lat_deg", lat) ||
            !Number(*o, "origin", "lon_deg", lon) || !Number(*o, "origin", "alt_m", alt)) {
            return false;
        }
        out.origin = GeoPoint::FromDegrees(lat, lon, alt);
        double seed = 1.0;
        if (!OptionalNumber(root, "", "seed", seed)) return false;
        out.seed = static_cast<std::uint64_t>(std::max(0.0, seed));
        return true;
    }

    bool Number(const json::Value& o, const std::string& path, const char* key, double& v) {
        if (o.Find(key) == nullptr) return Fail(Join(path, key), "required");
        return OptionalNumber(o, path, key, v);
    }

    bool Point(const json::Value& v, const std::string& path, MapPoint& out) {
        if (!v.Is(json::Type::Array) || v.items.size() != 2 || !v.items[0].Is(json::Type::Number) || !v.items[1].Is(json::Type::Number)) {
            return Fail(path, "expected [east_km, north_km]");
        }
        out = {v.items[0].number * 1000.0, v.items[1].number * 1000.0};
        return true;
    }

    bool Points(const json::Value& obj, const std::string& path, std::size_t min_count, std::vector<MapPoint>& out) {
        const json::Value* pts = obj.Find("points");
        if (pts == nullptr || !pts->Is(json::Type::Array) || pts->items.size() < min_count) {
            return Fail(Join(path, "points"), "needs at least " + std::to_string(min_count) + " points");
        }
        for (std::size_t i = 0; i < pts->items.size(); ++i) {
            MapPoint p;
            if (!Point(pts->items[i], Index(Join(path, "points"), i), p)) return false;
            out.push_back(p);
        }
        return true;
    }

    bool Centre(const json::Value& obj, const std::string& path, MapPoint& out) {
        double e = 0.0, n = 0.0;
        if (!Number(obj, path, "east_km", e) || !Number(obj, path, "north_km", n)) return false;
        out = {e * 1000.0, n * 1000.0};
        return true;
    }

    bool LoadTerrain(const json::Value& root, MapDef& out) {
        const json::Value* t = root.Find("terrain");
        if (t == nullptr) return Fail("terrain", "required");
        if (!Keys(*t, "terrain", {"base_m", "core_spacing_m", "far_spacing_m", "roughness_m", "relief", "hills", "ridges", "valleys", "valley",
                                  "landform", "interior", "detail", "notes"}) ||
            !Number(*t, "terrain", "base_m", out.base_m) || !OptionalNumber(*t, "terrain", "core_spacing_m", out.core_spacing_m) ||
            !OptionalNumber(*t, "terrain", "far_spacing_m", out.far_spacing_m) || !OptionalNumber(*t, "terrain", "roughness_m", out.roughness_m)) {
            return false;
        }
        if (out.core_spacing_m < 10.0 || out.far_spacing_m < out.core_spacing_m) {
            return Fail("terrain", "needs 10 m <= core_spacing_m <= far_spacing_m");
        }
        if (const json::Value* rel = OptionalArray(*t, "terrain", "relief")) {
            for (std::size_t i = 0; i < rel->items.size(); ++i) {
                const std::string p = Index("terrain.relief", i);
                MapReliefDef r;
                double wl = 1.0;
                if (!Keys(rel->items[i], p, {"wavelength_km", "amplitude_m"}) || !Number(rel->items[i], p, "wavelength_km", wl) ||
                    !Number(rel->items[i], p, "amplitude_m", r.amplitude_m)) {
                    return false;
                }
                if (wl <= 0.0) return Fail(Join(p, "wavelength_km"), "must be > 0");
                r.wavelength_m = wl * 1000.0;
                out.relief.push_back(r);
            }
        } else if (!Message().empty()) {
            return false;
        }
        if (const json::Value* hs = OptionalArray(*t, "terrain", "hills")) {
            for (std::size_t i = 0; i < hs->items.size(); ++i) {
                const std::string p = Index("terrain.hills", i);
                const json::Value& h = hs->items[i];
                MapHillDef hill;
                double r = 1.0;
                if (!Keys(h, p, {"id", "east_km", "north_km", "radius_km", "height_m", "notes"}) || !RequireString(h, p, "id", hill.id) ||
                    !Centre(h, p, hill.centre) || !Number(h, p, "radius_km", r) || !Number(h, p, "height_m", hill.height_m)) {
                    return false;
                }
                if (r <= 0.0) return Fail(Join(p, "radius_km"), "must be > 0");
                hill.radius_m = r * 1000.0;
                out.hills.push_back(hill);
            }
        } else if (!Message().empty()) {
            return false;
        }
        if (!Ridges(*t, "ridges", "height_m", out.ridges) || !Ridges(*t, "valleys", "depth_m", out.valleys)) return false;
        if (const json::Value* v = t->Find("valley")) {
            if (!Keys(*v, "terrain.valley", {"depth_m", "half_width_m", "notes"}) || !Number(*v, "terrain.valley", "depth_m", out.valley_depth_m) ||
                !Number(*v, "terrain.valley", "half_width_m", out.valley_half_width_m)) {
                return false;
            }
            if (out.valley_half_width_m <= 0.0) return Fail("terrain.valley.half_width_m", "must be > 0");
        }
        if (!LoadLandform(*t, out.seed, out.landform)) return false;
        const json::Value* basin = t->Find("interior");
        if (!basin) return true;
        MapLandformDef interior;
        if (!Keys(*basin, "terrain.interior", {"landform", "divides", "lowlands", "notes"}) ||
            !Ridges(*basin, "divides", "height_m", interior.divides) ||
            !LoadLines(root, "rivers", "river", interior.outlets)) return false;
        if (interior.divides.empty() || !basin->Find("landform")) return Fail("terrain.interior", "requires divides and landform");
        std::vector<MapPolygonDef> plains, marshes;
        std::vector<MapLakeDef> lakes;
        if (!LoadPolygons(*basin, "lowlands", plains) || !LoadPolygons(root, "marshes", marshes) || !LoadLakes(root, lakes)) return false;
        const auto include = [&](const auto& polygons) {
            for (const auto& poly : polygons) {
                interior.lowlands.push_back(poly.points);
                interior.lowlands.back().push_back(poly.points.front());
            }
        };
        include(plains);
        include(marshes);
        include(lakes);
        if (const auto* towns = OptionalArray(root, "", "settlements")) {
            for (const auto& v : towns->items) {
                MapHillDef town;
                double km = 0.0;
                if (!Centre(v, "settlements", town.centre) || !Number(v, "settlements", "radius_km", km)) return false;
                town.radius_m = 1000.0 * km;
                interior.towns.push_back(town);
            }
        } else if (!Message().empty()) return false;
        if (!LoadLandform(*basin, out.seed, interior) || !interior.bake) return false;
        out.interior = interior.bake;
        return true;
    }

    // terrain.landform (roadmap L11): {"exaggeration", "wavelength_km", "warp_km", "ridged", "regions": [{"id", "relief_m",
    // "blend_km", "points": [[e, n], ...]}]}. Optional; without it the map has no hill country.
    bool LoadLandform(const json::Value& t, std::uint64_t seed, MapLandformDef& out) {
        const json::Value* l = t.Find("landform");
        if (l == nullptr) return true;
        const std::string p = "terrain.landform";
        double wl = out.wavelength_m / 1000.0, warp = out.warp_m / 1000.0;
        if (!Keys(*l, p, {"exaggeration", "wavelength_km", "warp_km", "ridged", "regions", "drainage", "source", "confidence", "notes"}) ||
            !OptionalNumber(*l, p, "exaggeration", out.exaggeration) || !OptionalNumber(*l, p, "wavelength_km", wl) ||
            !OptionalNumber(*l, p, "warp_km", warp) || !OptionalNumber(*l, p, "ridged", out.ridged)) {
            return false;
        }
        if (out.exaggeration < 0.0 || out.exaggeration > 4.0) return Fail(Join(p, "exaggeration"), "between 0 and 4");
        if (wl < 0.2 || wl > 50.0) return Fail(Join(p, "wavelength_km"), "between 0.2 and 50");
        if (warp < 0.0 || warp > 10.0) return Fail(Join(p, "warp_km"), "between 0 and 10");
        if (out.ridged < 0.0 || out.ridged > 1.0) return Fail(Join(p, "ridged"), "between 0 and 1");
        out.wavelength_m = wl * 1000.0;
        out.warp_m = warp * 1000.0;
        const json::Value* regions = OptionalArray(*l, p, "regions");
        if (regions == nullptr) return Message().empty();
        for (std::size_t i = 0; i < regions->items.size(); ++i) {
            const std::string rp = Index(p + ".regions", i);
            const json::Value& r = regions->items[i];
            MapLandformRegionDef region;
            double blend_km = region.blend_m / 1000.0;
            if (!Keys(r, rp, {"id", "relief_m", "blend_km", "points", "notes"}) || !RequireString(r, rp, "id", region.id) ||
                !Number(r, rp, "relief_m", region.relief_m) || !OptionalNumber(r, rp, "blend_km", blend_km) || !Points(r, rp, 3, region.points)) {
                return false;
            }
            if (region.relief_m < 0.0 || region.relief_m > 1000.0) return Fail(Join(rp, "relief_m"), "between 0 and 1000");
            if (blend_km <= 0.0) return Fail(Join(rp, "blend_km"), "must be > 0");
            region.blend_m = blend_km * 1000.0;
            region.ring = region.points;
            region.ring.push_back(region.points.front());
            out.regions.push_back(region);
        }
        if (!LoadDrainage(*l, out.drainage)) return false;
        if (!out.divides.empty()) {
            // A mistaken local spacing over the national extent would allocate
            // tens of millions of flood nodes. Bound the scratch grid first.
            double west = 1e300, east = -1e300, south = 1e300, north = -1e300;
            for (const auto& r : out.regions) {
                for (const auto& point : r.points) {
                    west = std::min(west, point.east_m);
                    east = std::max(east, point.east_m);
                    south = std::min(south, point.north_m);
                    north = std::max(north, point.north_m);
                }
            }
            const double sp = out.drainage.spacing_m;
            if (out.regions.empty() || ((east - west) / sp + 2) * ((north - south) / sp + 2) > 4000000.0)
                return Fail("terrain.interior", "requires regions covering at most four million drainage nodes");
        }
        out.bake = LandformBakeFor(out, seed);
        return true;
    }

    bool LoadDrainage(const json::Value& l, MapLandformDrainageDef& out) {
        const json::Value* d = l.Find("drainage");
        if (d == nullptr) return true;
        const std::string p = "terrain.landform.drainage";
        double channel_km2 = out.channel_area_m2 / 1e6, brook_km2 = out.brook_area_m2 / 1e6, trunk_km = out.trunk_wavelength_m / 1000.0;
        if (!Keys(*d, p, {"spacing_m", "channel_area_km2", "channel_slope", "concavity", "hillslope", "steepness_spread", "floor_m",
                          "trunk_share", "trunk_wavelength_km", "inland_tilt", "brook_area_km2", "notes"}) ||
            !OptionalNumber(*d, p, "spacing_m", out.spacing_m) || !OptionalNumber(*d, p, "channel_area_km2", channel_km2) ||
            !OptionalNumber(*d, p, "channel_slope", out.channel_slope) || !OptionalNumber(*d, p, "concavity", out.concavity) ||
            !OptionalNumber(*d, p, "hillslope", out.hillslope) || !OptionalNumber(*d, p, "steepness_spread", out.steepness_spread) ||
            !OptionalNumber(*d, p, "floor_m", out.floor_m) || !OptionalNumber(*d, p, "trunk_share", out.trunk_share) ||
            !OptionalNumber(*d, p, "trunk_wavelength_km", trunk_km) || !OptionalNumber(*d, p, "inland_tilt", out.inland_tilt) ||
            !OptionalNumber(*d, p, "brook_area_km2", brook_km2)) {
            return false;
        }
        if (out.spacing_m < 20.0 || out.spacing_m > 1000.0) return Fail(Join(p, "spacing_m"), "between 20 and 1000");
        if (channel_km2 <= 0.0 || channel_km2 > 100.0) return Fail(Join(p, "channel_area_km2"), "between 0 and 100");
        if (brook_km2 < channel_km2) return Fail(Join(p, "brook_area_km2"), "at least channel_area_km2");
        if (out.channel_slope < 0.0 || out.channel_slope > 0.5) return Fail(Join(p, "channel_slope"), "between 0 and 0.5");
        if (out.concavity < 0.0 || out.concavity > 2.0) return Fail(Join(p, "concavity"), "between 0 and 2");
        if (out.hillslope <= 0.0 || out.hillslope > 1.0) return Fail(Join(p, "hillslope"), "between 0 and 1");
        if (out.steepness_spread < 0.0 || out.steepness_spread > 0.9) return Fail(Join(p, "steepness_spread"), "between 0 and 0.9");
        if (out.floor_m < 0.0 || out.floor_m > 1000.0) return Fail(Join(p, "floor_m"), "between 0 and 1000");
        if (out.trunk_share < 0.0 || out.trunk_share > 1.0) return Fail(Join(p, "trunk_share"), "between 0 and 1");
        if (trunk_km < 0.2 || trunk_km > 100.0) return Fail(Join(p, "trunk_wavelength_km"), "between 0.2 and 100");
        if (out.inland_tilt < 0.0 || out.inland_tilt > 10.0) return Fail(Join(p, "inland_tilt"), "between 0 and 10");
        out.channel_area_m2 = channel_km2 * 1e6;
        out.brook_area_m2 = brook_km2 * 1e6;
        out.trunk_wavelength_m = trunk_km * 1000.0;
        return true;
    }

    bool LoadLines(const json::Value& root, const char* key, const char* fixed_class, std::vector<MapLineDef>& out) {
        const json::Value* list = OptionalArray(root, "", key);
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index(key, i);
            const json::Value& l = list->items[i];
            MapLineDef line;
            if (!Keys(l, p, {"id", "name", "class", "width_m", "points", "stage_m", "notes"}) || !RequireString(l, p, "id", line.id) ||
                !OptionalString(l, p, "name", line.name) || !Points(l, p, 2, line.points)) {
                return false;
            }
            if (fixed_class[0] != '\0') {
                line.line_class = fixed_class;
                line.width_m = line.line_class == "rail" ? 5.0 : (line.line_class == "oil" ? 1.0 : 60.0);
            } else {
                if (!RequireString(l, p, "class", line.line_class)) return false;
                if (line.line_class == "main") line.width_m = 9.0;
                else if (line.line_class == "secondary") line.width_m = 6.5;
                else if (line.line_class == "track") line.width_m = 4.0;
                else return Fail(Join(p, "class"), "must be main, secondary or track");
            }
            if (const auto* levels = l.Find("stage_m")) {
                if (line.line_class != "river" || !levels->Is(json::Type::Array) || levels->items.size() != line.points.size())
                    return Fail(Join(p, "stage_m"), "expected one level per river vertex");
                for (const auto& z : levels->items) {
                    if (!z.Is(json::Type::Number) || !std::isfinite(z.number) || (!line.stage_m.empty() && z.number > line.stage_m.back()))
                        return Fail(Join(p, "stage_m"), "river levels must be numeric and non-increasing downstream");
                    line.stage_m.push_back(z.number);
                }
                line.IndexReaches();
            }
            if (!OptionalNumber(l, p, "width_m", line.width_m)) return false;
            if (line.width_m <= 0.0 || line.width_m > 400.0) return Fail(Join(p, "width_m"), "must be between 0 and 400 m");
            for (const MapLineDef& o : out) {
                if (o.id == line.id) return Fail(Join(p, "id"), "'" + line.id + "' is listed twice");
            }
            out.push_back(std::move(line));
        }
        return true;
    }

    bool LoadSettlements(const json::Value& root, MapDef& out) { return LoadSettlements(root, "settlements", out.settlements); }

    bool LoadSettlements(const json::Value& root, const char* key, std::vector<MapSettlementDef>& into) {
        const json::Value* list = OptionalArray(root, "", key);
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index(key, i);
            const json::Value& v = list->items[i];
            MapSettlementDef s;
            double r = 0.5, heading = 0.0;
            if (!Keys(v, p, {"id", "name", "kind", "east_km", "north_km", "radius_km", "buildings", "heading_deg", "notes"}) ||
                !RequireString(v, p, "id", s.id) || !RequireString(v, p, "name", s.name) || !RequireString(v, p, "kind", s.kind) ||
                !Centre(v, p, s.centre) || !Number(v, p, "radius_km", r) || !OptionalInt(v, p, "buildings", s.buildings) ||
                !OptionalNumber(v, p, "heading_deg", heading)) {
                return false;
            }
            if (s.kind != "village" && s.kind != "town" && s.kind != "city") return Fail(Join(p, "kind"), "must be village, town or city");
            if (r <= 0.0 || s.buildings < 0) return Fail(p, "needs a radius > 0 and buildings >= 0");
            s.radius_m = r * 1000.0;
            s.heading_rad = DegToRad(heading);
            into.push_back(std::move(s));
        }
        return true;
    }

    // terrain.detail: the detail areas (roadmap R6). Each is a level of the drawn ground, so its edges must fall on the
    // nodes of the level it lies in (the map proper's, or the far ground's beyond it) and it lies wholly in one of them;
    // its spacing divides that level's; the areas do not overlap.
    bool LoadDetail(const json::Value& root, MapDef& out) {
        const json::Value* t = root.Find("terrain");
        if (t == nullptr) return true;
        const json::Value* list = OptionalArray(*t, "terrain", "detail");
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index("terrain.detail", i);
            const json::Value& v = list->items[i];
            MapDetailDef d;
            double half_km = 5.0;
            if (!Keys(v, p, {"id", "east_km", "north_km", "half_km", "spacing_m", "micro_m", "meso", "source", "confidence", "notes"}) ||
                !RequireString(v, p, "id", d.id) || !Centre(v, p, d.centre) || !Number(v, p, "half_km", half_km) ||
                !Number(v, p, "spacing_m", d.spacing_m) || !OptionalNumber(v, p, "micro_m", d.micro_m)) {
                return false;
            }
            d.half_m = half_km * 1000.0;
            if (d.spacing_m < 5.0 || d.spacing_m > out.core_spacing_m) return Fail(Join(p, "spacing_m"), "needs 5 m <= spacing_m <= core_spacing_m");
            if (d.micro_m < 0.0 || d.micro_m > 1.5) return Fail(Join(p, "micro_m"), "needs 0 <= micro_m <= 1.5");
            if (const json::Value* meso = OptionalArray(v, p, "meso")) {
                for (std::size_t k = 0; k < meso->items.size(); ++k) {
                    const std::string q = Index(Join(p, "meso"), k);
                    MapReliefDef r;
                    if (!Keys(meso->items[k], q, {"wavelength_m", "amplitude_m"}) || !Number(meso->items[k], q, "wavelength_m", r.wavelength_m) ||
                        !Number(meso->items[k], q, "amplitude_m", r.amplitude_m)) {
                        return false;
                    }
                    if (r.wavelength_m < 60.0 || r.wavelength_m > 2000.0) return Fail(Join(q, "wavelength_m"), "needs 60 m <= wavelength_m <= 2000 m");
                    if (r.amplitude_m < 0.0 || r.amplitude_m > 3.0) return Fail(Join(q, "amplitude_m"), "needs 0 <= amplitude_m <= 3 m");
                    d.meso.push_back(r);
                }
            } else if (!Message().empty()) {
                return false;
            }
            if (!ValidateArea(out, d, p)) return false;
            out.detail.push_back(std::move(d));
        }
        return true;
    }

    // A detail area's town lies inside one (its streets are the area's lines, its ground the area's).
    bool DetailTownsInAreas(const MapDef& out) {
        for (std::size_t i = 0; i < out.detail_settlements.size(); ++i) {
            if (!out.InDetail(out.detail_settlements[i].centre.east_m, out.detail_settlements[i].centre.north_m)) {
                return Fail(Index("detail_settlements", i), "must lie in a detail area (terrain.detail)");
            }
        }
        return true;
    }

    bool LoadFarmland(const json::Value& root, MapDef& out) {
        const json::Value* f = root.Find("farmland");
        if (f == nullptr) return true;
        MapFarmlandDef& d = out.farmland;
        d.laid = true;
        if (!Keys(*f, "farmland", {"estate_m", "field_length_m", "field_width_m", "track_share", "track_width_m", "row_share", "road_row_share", "row_width_m",
                                   "row_height_m", "site_clear_m", "position_clear_m", "grove_width_m", "grove_height_m", "notes"}) ||
            !OptionalNumber(*f, "farmland", "estate_m", d.fields.estate_m) || !Pair(*f, "farmland", "field_length_m", d.fields.length_min_m, d.fields.length_max_m) ||
            !Pair(*f, "farmland", "field_width_m", d.fields.width_min_m, d.fields.width_max_m) || !OptionalNumber(*f, "farmland", "track_share", d.track_share) ||
            !OptionalNumber(*f, "farmland", "track_width_m", d.track_width_m) || !OptionalNumber(*f, "farmland", "row_share", d.row_share) ||
            !OptionalNumber(*f, "farmland", "road_row_share", d.road_row_share) || !OptionalNumber(*f, "farmland", "row_width_m", d.row_width_m) ||
            !Pair(*f, "farmland", "row_height_m", d.row_height_min_m, d.row_height_max_m) || !OptionalNumber(*f, "farmland", "site_clear_m", d.site_clear_m) ||
            !OptionalNumber(*f, "farmland", "position_clear_m", d.position_clear_m) ||
            !OptionalNumber(*f, "farmland", "grove_width_m", d.grove_width_m) || !Pair(*f, "farmland", "grove_height_m", d.grove_height_min_m, d.grove_height_max_m)) {
            return false;
        }
        if (d.fields.estate_m < 500.0) return Fail("farmland.estate_m", "needs 500 m or more");
        if (d.fields.length_min_m < 50.0 || d.fields.width_min_m < 20.0) return Fail("farmland", "a field needs 50 m by 20 m or more");
        if (d.track_share < 0.0 || d.track_share > 1.0 || d.row_share < 0.0 || d.row_share > 1.0 || d.road_row_share < 0.0 || d.road_row_share > 1.0) {
            return Fail("farmland", "the shares are in 0..1");
        }
        if (d.track_width_m <= 0.0 || d.row_width_m <= 0.0 || d.grove_width_m <= 0.0 || d.site_clear_m < 0.0 || d.position_clear_m < 0.0) return Fail("farmland", "widths are positive");
        if (d.row_height_min_m <= 0.0 || d.grove_height_min_m <= 0.0) return Fail("farmland", "heights are positive");
        if (d.fields.length_max_m > d.fields.estate_m || d.fields.width_max_m > d.fields.estate_m) return Fail("farmland", "a field fits in its estate");
        return true;
    }

    bool LoadFarmsteads(const json::Value& root, MapDef& out) {
        const json::Value* f = root.Find("farmsteads");
        if (f == nullptr) return true;
        if (!Keys(*f, "farmsteads", {"count", "buildings", "notes", "rural_stream_offset"}) ||
            !OptionalInt(*f, "farmsteads", "count", out.farmsteads) ||
            !OptionalInt(*f, "farmsteads", "rural_stream_offset", out.rural_stream_offset)) return false;
        if (out.rural_stream_offset < -1 || out.rural_stream_offset > 1000000) return Fail("farmsteads.rural_stream_offset", "out of range");
        if (const json::Value* b = f->Find("buildings")) {
            if (!b->Is(json::Type::Array) || b->items.size() != 2 || !b->items[0].Is(json::Type::Number) || !b->items[1].Is(json::Type::Number)) {
                return Fail("farmsteads.buildings", "expected [min, max]");
            }
            out.farm_buildings_min = static_cast<int>(b->items[0].number);
            out.farm_buildings_max = static_cast<int>(b->items[1].number);
            if (out.farm_buildings_min < 1 || out.farm_buildings_max < out.farm_buildings_min) return Fail("farmsteads.buildings", "needs 1 <= min <= max");
        }
        return true;
    }

    // terrain.ridges or terrain.valleys: lines with a half width and a height (a valley's depth), both > 0.
    bool Ridges(const json::Value& t, const char* key, const char* height_key, std::vector<MapRidgeDef>& out) {
        const json::Value* list = OptionalArray(t, "terrain", key);
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index(std::string("terrain.") + key, i);
            const json::Value& v = list->items[i];
            MapRidgeDef r;
            double hw = 0.0;
            if (!Keys(v, p, {"id", "points", "half_width_km", height_key, "notes"}) || !RequireString(v, p, "id", r.id) ||
                !Points(v, p, 2, r.points) || !Number(v, p, "half_width_km", hw) || !Number(v, p, height_key, r.height_m)) {
                return false;
            }
            if (hw <= 0.0) return Fail(Join(p, "half_width_km"), "must be > 0");
            if (r.height_m <= 0.0) return Fail(Join(p, height_key), "must be > 0");
            r.half_width_m = hw * 1000.0;
            out.push_back(std::move(r));
        }
        return true;
    }

    bool LoadLakes(const json::Value& root, std::vector<MapLakeDef>& out) {
        const json::Value* list = OptionalArray(root, "", "lakes");
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index("lakes", i);
            const json::Value& v = list->items[i];
            MapLakeDef l;
            if (!Keys(v, p, {"id", "name", "points", "level_m", "depth_m", "notes"}) || !RequireString(v, p, "id", l.id) ||
                !OptionalString(v, p, "name", l.name) || !Points(v, p, 3, l.points) || !Number(v, p, "level_m", l.level_m) ||
                !OptionalNumber(v, p, "depth_m", l.depth_m)) {
                return false;
            }
            if (l.depth_m <= 0.0) return Fail(Join(p, "depth_m"), "must be > 0");
            out.push_back(std::move(l));
        }
        return true;
    }

    bool LoadPolygons(const json::Value& root, const char* key, std::vector<MapPolygonDef>& out) {
        const json::Value* list = OptionalArray(root, "", key);
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index(key, i);
            MapPolygonDef poly;
            if (!Keys(list->items[i], p, {"id", "name", "points", "notes"}) || !RequireString(list->items[i], p, "id", poly.id) ||
                !OptionalString(list->items[i], p, "name", poly.name) || !Points(list->items[i], p, 3, poly.points)) {
                return false;
            }
            out.push_back(std::move(poly));
        }
        return true;
    }

    bool Pair(const json::Value& obj, const std::string& path, const char* key, double& lo, double& hi) {
        const json::Value* v = obj.Find(key);
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array) || v->items.size() != 2 || !v->items[0].Is(json::Type::Number) || !v->items[1].Is(json::Type::Number) ||
            v->items[1].number < v->items[0].number) {
            return Fail(Join(path, key), "expected [low, high]");
        }
        lo = v->items[0].number;
        hi = v->items[1].number;
        return true;
    }

    bool LoadWoods(const json::Value& root, MapDef& out) {
        const json::Value* w = root.Find("woods");
        if (w == nullptr) return true;
        if (!Keys(*w, "woods", {"block_m", "far_block_m", "canopy_m", "scatter", "far_scatter", "riverside", "notes"}) ||
            !OptionalNumber(*w, "woods", "block_m", out.block_m) || !OptionalNumber(*w, "woods", "far_block_m", out.far_block_m) ||
            !Pair(*w, "woods", "canopy_m", out.canopy_min_m, out.canopy_max_m)) {
            return false;
        }
        if (out.block_m < 20.0 || out.far_block_m < out.block_m) return Fail("woods", "needs 20 m <= block_m <= far_block_m");
        if (const json::Value* s = w->Find("scatter")) {
            if (!Keys(*s, "woods.scatter", {"count", "radius_m"}) || !OptionalInt(*s, "woods.scatter", "count", out.scatter_count) ||
                !Pair(*s, "woods.scatter", "radius_m", out.scatter_min_m, out.scatter_max_m)) {
                return false;
            }
        }
        if (const json::Value* s = w->Find("far_scatter")) {
            if (!Keys(*s, "woods.far_scatter", {"count", "radius_m"}) || !OptionalInt(*s, "woods.far_scatter", "count", out.far_scatter_count) ||
                !Pair(*s, "woods.far_scatter", "radius_m", out.far_scatter_min_m, out.far_scatter_max_m)) {
                return false;
            }
        }
        if (const json::Value* s = w->Find("riverside")) {
            if (!Keys(*s, "woods.riverside", {"band_m", "share"}) || !Pair(*s, "woods.riverside", "band_m", out.riverside_min_m, out.riverside_max_m) ||
                !OptionalNumber(*s, "woods.riverside", "share", out.riverside_share)) {
                return false;
            }
        }
        return true;
    }

    bool Runway(const json::Value& obj, const std::string& path, MapSiteDef& s) {
        const json::Value* v = obj.Find("runway_m");
        if (v == nullptr) return true;
        if (!v->Is(json::Type::Array) || v->items.size() != 2 || !v->items[0].Is(json::Type::Number) || !v->items[1].Is(json::Type::Number) ||
            v->items[0].number < 500.0 || v->items[1].number < 10.0 || v->items[1].number > v->items[0].number) {
            return Fail(Join(path, "runway_m"), "expected [length >= 500, width >= 10]");
        }
        s.runway_length_m = v->items[0].number;
        s.runway_width_m = v->items[1].number;
        return true;
    }

    bool LoadSites(const json::Value& root, MapDef& out) {
        const json::Value* list = OptionalArray(root, "", "sites");
        if (list == nullptr) return Message().empty();
        for (std::size_t i = 0; i < list->items.size(); ++i) {
            const std::string p = Index("sites", i);
            const json::Value& v = list->items[i];
            MapSiteDef s;
            double heading = 0.0;
            if (!Keys(v, p, {"id", "name", "kind", "east_km", "north_km", "heading_deg", "count", "runway_m", "vehicles_km", "notes"}) ||
                !RequireString(v, p, "id", s.id) || !RequireString(v, p, "name", s.name) || !RequireString(v, p, "kind", s.kind) ||
                !Centre(v, p, s.centre) || !OptionalNumber(v, p, "heading_deg", heading) || !OptionalInt(v, p, "count", s.count) ||
                !Runway(v, p, s)) {
                return false;
            }
            s.heading_rad = DegToRad(heading);
            bool known = false;
            for (const std::string& k : MapSiteKinds()) known = known || k == s.kind;
            if (!known) return Fail(Join(p, "kind"), "unknown site kind '" + s.kind + "'");
            if (const json::Value* vs = OptionalArray(v, p, "vehicles_km")) {
                for (std::size_t k = 0; k < vs->items.size(); ++k) {
                    MapPoint pt;
                    if (!Point(vs->items[k], Index(Join(p, "vehicles_km"), k), pt)) return false;
                    s.vehicles.push_back(pt);
                }
            } else if (!Message().empty()) {
                return false;
            }
            for (const MapSiteDef& o : out.sites) {
                if (o.id == s.id) return Fail(Join(p, "id"), "'" + s.id + "' is listed twice");
            }
            out.sites.push_back(std::move(s));
        }
        return true;
    }
};

}  // namespace detail

inline bool LoadMapDefJson(const std::string& text, MapDef& out, std::string* error = nullptr) {
    json::Value root;
    std::string parse_error;
    if (!json::Parse(text, root, &parse_error)) {
        if (error) *error = "map: " + parse_error;
        return false;
    }
    detail::MapLoader loader;
    if (!loader.Load(root, out)) {
        if (error) *error = "map: " + loader.Message();
        return false;
    }
    return true;
}

// Reads data/scenery/land_use.json into `out` (laid when it loads).
inline bool LoadLandUseJson(const std::string& text, MapLandUseDef& out, std::string* error = nullptr) {
    json::Value root;
    std::string parse_error;
    const auto fail = [error](const std::string& why) {
        if (error) *error = "scenery/land_use.json: " + why;
        return false;
    };
    if (!json::Parse(text, root, &parse_error)) return fail(parse_error);
    const json::Value* values = root.Find("values");
    if (values == nullptr || !values->Is(json::Type::Object)) return fail("\"values\" missing");
    MapLandUseDef u;
    struct Field {
        const char* key;
        double* to;
        double lo, hi;
    };
    const Field fields[] = {{"wood_slope_deg", &u.wood_slope_deg, 1.0, 60.0},       {"wood_slope_spread_deg", &u.wood_slope_spread_deg, 0.0, 20.0},
                            {"crest_rise_m", &u.crest_rise_m, 0.5, 100.0},          {"crest_share", &u.crest_share, 0.0, 1.0},
                            {"min_relief_m", &u.min_relief_m, 0.0, 100.0},          {"meadow_wetness", &u.meadow_wetness, 0.0, 30.0},
                            {"meadow_slope_deg", &u.meadow_slope_deg, 1.0, 60.0},  {"max_grade_main", &u.max_grade_main, 0.01, 0.3},
                            {"max_grade_road", &u.max_grade_road, 0.01, 0.3},      {"max_grade_track", &u.max_grade_track, 0.01, 0.4},
                            {"max_grade_rail", &u.max_grade_rail, 0.005, 0.1},     {"side_slope", &u.side_slope, 0.5, 5.0},
                            {"formation_m", &u.formation_m, 0.0, 30.0},            {"formation_min_half_m", &u.formation_min_half_m, 0.0, 100.0},
                            {"brook_row_share", &u.brook_row_share, 0.0, 1.0},     {"lane_share", &u.lane_share, 0.0, 1.0},
                            {"lane_depth_m", &u.lane_depth_m, 0.5, 15.0},          {"lane_depth_spread", &u.lane_depth_spread, 1.0, 4.0},
                            {"lane_floor_m", &u.lane_floor_m, 1.0, 12.0},          {"lane_bank_run", &u.lane_bank_run, 0.2, 5.0},
                            {"lane_min_rise_m", &u.lane_min_rise_m, 0.0, 50.0},    {"lane_grid_m", &u.lane_grid_m, 0.5, 10.0},
                            {"lane_row_share", &u.lane_row_share, 0.0, 1.0},       {"pond_radius_m", &u.pond_radius_m, 0.0, 100.0},
                            {"pond_aspect", &u.pond_aspect, 0.2, 1.0},             {"pond_depth_m", &u.pond_depth_m, 0.2, 10.0},
                            {"pond_drop_m", &u.pond_drop_m, 0.0, 3.0},             {"pond_shore_m", &u.pond_shore_m, 0.5, 30.0},
                            {"pond_max_dam_m", &u.pond_max_dam_m, 0.0, 10.0},      {"pond_trees", &u.pond_trees, 0.0, 10.0},
                            {"graze_m", &u.graze_m, 0.0, 20000.0},                 {"wet_tall_cut", &u.wet_tall_cut, 0.0, 1.0},
                            {"scrub_cell_m", &u.scrub_cell_m, 10.0, 500.0},        {"scrub_pasture", &u.scrub_pasture, 0.0, 1.0},
                            {"scrub_tall", &u.scrub_tall, 0.0, 1.0},               {"scrub_slope_gain", &u.scrub_slope_gain, 0.0, 1.0},
                            {"scrub_slope_most", &u.scrub_slope_most, 1.0, 10.0},  {"scrub_wood_m", &u.scrub_wood_m, 0.0, 500.0},
                            {"thicket_wood", &u.thicket_wood, 0.0, 1.0},           {"thicket_tall", &u.thicket_tall, 0.0, 1.0},
                            {"clump_share", &u.clump_share, 0.0, 1.0},             {"scrub_bush_m", &u.scrub_bush_m, 1.0, 20.0},
                            {"scrub_clump_m", &u.scrub_clump_m, 2.0, 50.0},        {"scrub_thicket_m", &u.scrub_thicket_m, 5.0, 200.0},
                            {"scrub_height_min_m", &u.scrub_height_min_m, 0.5, 8.0}, {"scrub_height_max_m", &u.scrub_height_max_m, 0.5, 8.0}};
    for (std::size_t i = 0; i < values->keys.size(); ++i) {
        const std::string& key = values->keys[i];
        const json::Value& v = values->items[i];
        const json::Value* number = v.Find("value");
        if (key == "meadow_crop" || key == "hay_crop" || key == "tall_crop") {
            if (number == nullptr || !number->Is(json::Type::String) || number->string.empty()) return fail(key + ": a crop's id");
            (key == "meadow_crop" ? u.meadow_crop : key == "hay_crop" ? u.hay_crop : u.tall_crop) = number->string;
            continue;
        }
        bool known = false;
        for (const Field& f : fields) {
            if (key != f.key) continue;
            known = true;
            if (number == nullptr || !number->Is(json::Type::Number)) return fail(key + ": a number");
            if (number->number < f.lo || number->number > f.hi) return fail(key + ": out of its range");
            *f.to = number->number;
        }
        if (!known) return fail("no value \"" + key + "\"");
    }
    if (u.scrub_height_min_m > u.scrub_height_max_m) return fail("scrub_height_min_m is above scrub_height_max_m");
    u.laid = true;
    out = u;
    return true;
}

// Loads and builds data/<map_file> (e.g. "maps/kesmark_range.json").
inline std::shared_ptr<const MapData> LoadMap(const std::string& data_dir, const std::string& map_file, std::string* error = nullptr) {
    std::string text;
    if (!detail::ReadTextFile(data_dir + "/" + map_file, text)) {
        if (error) *error = "cannot open " + map_file;
        return nullptr;
    }
    MapDef def;
    json::Value map_root;
    std::string map_error;
    if (!json::Parse(text, map_root, &map_error)) {
        if (error) *error = "map: " + map_error;
        return nullptr;
    }
    if (const json::Value* base = map_root.Find("extends")) {
        // A district's map on another (track O, O6): the base loaded as itself, then this file's areas and tracks added.
        std::string base_text;
        if (!base->Is(json::Type::String) || !detail::ReadTextFile(data_dir + "/" + base->string, base_text)) {
            if (error) *error = "map: extends: cannot open " + (base->Is(json::Type::String) ? base->string : std::string("(not a file name)"));
            return nullptr;
        }
        if (!LoadMapDefJson(base_text, def, error)) return nullptr;
        detail::MapLoader loader;
        if (!loader.LoadExtension(map_root, def)) {
            if (error) *error = "map: " + loader.Message();
            return nullptr;
        }
    } else {
        detail::MapLoader loader;
        if (!loader.Load(map_root, def)) {
            if (error) *error = "map: " + loader.Message();
            return nullptr;
        }
    }
    // The representative clutter heights of the far ground's towns (data/gameplay/clutter.json; none without it).
    if (!LoadClutterHeights(data_dir, def.clutter, error)) return nullptr;
    // Land use on the hills' ground (data/scenery/land_use.json; none without it).
    std::string land_use_text;
    if (detail::ReadTextFile(data_dir + "/scenery/land_use.json", land_use_text) && !LoadLandUseJson(land_use_text, def.land_use, error)) {
        return nullptr;
    }
    if (!def.far_ground_file.empty()) {
        // A district: its far ground is its country's (the same frame, so one ground meets the other at the map's edge).
        std::string far_text;
        json::Value root;
        std::string parse_error;
        if (!detail::ReadTextFile(data_dir + "/" + def.far_ground_file, far_text) || !json::Parse(far_text, root, &parse_error)) {
            if (error) *error = "map: far_ground: cannot read " + def.far_ground_file + (parse_error.empty() ? "" : " (" + parse_error + ")");
            return nullptr;
        }
        auto ground = std::make_shared<MapDef>();
        detail::MapLoader loader;
        if (!loader.LoadGround(root, *ground)) {
            if (error) *error = "map: far_ground " + def.far_ground_file + ": " + loader.Message();
            return nullptr;
        }
        if (std::fabs(ground->origin.LatDeg() - def.origin.LatDeg()) > 1e-9 || std::fabs(ground->origin.LonDeg() - def.origin.LonDeg()) > 1e-9) {
            if (error) *error = "map: far_ground " + def.far_ground_file + ": its origin must be the map's";
            return nullptr;
        }
        // Its extent and grid, as the country is drawn beyond the far ground (country_map.hpp reads them the same way).
        // Without an extent no country is drawn around the map: no lattices beyond the far ground (far_grid_m 0).
        bool extent = false;
        if (const json::Value* ext = root.Find("extent_km")) {
            const json::Value* w = ext->Find("west");
            const json::Value* e = ext->Find("east");
            const json::Value* s = ext->Find("south");
            const json::Value* n = ext->Find("north");
            if (w != nullptr && e != nullptr && s != nullptr && n != nullptr && e->number > w->number && n->number > s->number) {
                ground->west_m = w->number * 1000.0;
                ground->east_m = e->number * 1000.0;
                ground->south_m = s->number * 1000.0;
                ground->north_m = n->number * 1000.0;
                extent = true;
            }
        }
        if (const json::Value* g = root.Find("grid_km")) {
            if (g->Is(json::Type::Number) && g->number >= 0.1 && g->number <= 10.0) def.far_grid_m = g->number * 1000.0;
        }
        if (!extent) def.far_grid_m = 0.0;
        if (def.town_buildings_per_km2 > 0.0) {
            // Expand after district inheritance, so an existing district can host a town without a second mesh.
            for (MapSettlementDef town : ground->settlements) {
                const double x = town.centre.east_m, y = town.centre.north_m;
                if (def.InCore(x, y)) continue;
                const auto same = [&](const MapSettlementDef& other) { return other.id == town.id; };
                if (std::any_of(def.detail_settlements.begin(), def.detail_settlements.end(), same)) continue;
                const double radius = town.radius_m;
                if (!(radius > 0.0 && radius <= 8000.0)) {
                    if (error) *error = "map: invalid town radius for " + town.id;
                    return nullptr;
                }
                if (!def.InDetail(x, y)) {
                    MapDetailDef area;
                    area.id = "town_" + town.id;
                    area.centre = town.centre;
                    area.half_m = std::ceil((radius + 400.0) / 500.0) * 500.0;
                    area.spacing_m = 25.0;
                    area.micro_m = 0.5;
                    area.meso = {{460.0, 1.4}, {180.0, 0.45}};
                    if (!loader.ValidateArea(def, area, area.id)) {
                        if (error) *error = "map: " + loader.Message();
                        return nullptr;
                    }
                    def.detail.push_back(area);
                }
                // Retain authored counts and random streams for the district's existing outlying towns.
                if (std::any_of(def.settlements.begin(), def.settlements.end(), same)) continue;
                town.buildings = static_cast<int>(std::ceil(def.town_buildings_per_km2 * kPi * radius * radius / 1e6));
                // Turn the back streets with the closest through road.
                double closest = radius;
                for (const MapLineDef& road : ground->roads) {
                    for (std::size_t j = 1; j < road.points.size(); ++j) {
                        const MapPoint& a = road.points[j - 1];
                        const MapPoint& b = road.points[j];
                        const double distance = mapgeo::DistToSegment(x, y, a.east_m, a.north_m, b.east_m, b.north_m);
                        if (distance >= closest) continue;
                        closest = distance;
                        town.heading_rad = std::atan2(b.east_m - a.east_m, b.north_m - a.north_m);
                    }
                }
                def.detail_settlements.push_back(std::move(town));
            }
        }
        def.far_ground = std::move(ground);
    }
    return MapData::Build(std::move(def));
}

// LoadMap, built once while anyone holds it: every scenario on the map (the missions menu checks them all) shares one.
inline std::shared_ptr<const MapData> LoadMapCached(const std::string& data_dir, const std::string& map_file, std::string* error = nullptr) {
    static std::mutex lock;
    static std::map<std::string, std::weak_ptr<const MapData>> cache;
    const std::string key = data_dir + "/" + map_file;
    std::lock_guard<std::mutex> guard(lock);
    if (std::shared_ptr<const MapData> held = cache[key].lock()) return held;
    std::shared_ptr<const MapData> built = LoadMap(data_dir, map_file, error);
    if (built) cache[key] = built;
    return built;
}

}  // namespace simcore
