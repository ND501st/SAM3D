# Pannonia waterfront and neighbourhoods

October 1985 setting · 15 December 2026 · [Runtime and regeneration](PANNONIA_RUNTIME.md) · [Street and bridge pass](TOWN_PLANS.md)

## Review

Open `out/Pannonia-Waterfront.html` in the working tree. The 18 Unreal views cover six terminals, the capital approach, the waterline, a café, a market, a village, housing estates, factories, a station and a river crossing. Seven views also have a matched earlier camera. The asset table searches names, context and catalogue conditions. Download the complete per-plan counts from that page or open `out/Pannonia-Asset-Audit.csv`. An empty earlier column means a baseline was unavailable. The revised layer in `out/Pannonia-Towns.html` includes surveyed infill, market courts and quays inside each town's view.

## Design references

The [historical album of Csepel Freeport, warehouse photographs](https://www.szabadkikoto.hu/images/pdfbook/szabadkikoto_album_SCREEN_download.pdf#page=99) and [crane photographs](https://www.szabadkikoto.hu/images/pdfbook/szabadkikoto_album_SCREEN_download.pdf#page=104) informed the long warehouse frontages and rail-mounted portal cranes. [PestBuda's archival selection](https://pestbuda.hu/en/cikk/20210111_downloadable_album_released_about_90_year_old_freeport_in_csepel) also shows timber handling. The Pannonian sites are fictional, scaled to the available channel width, banks and road approaches. The references span several decades.

## What changed

* The offline planner reads the current map through `tools/placement/layout.cpp`. A finer oriented survey samples the corners and overlapping cells of a new building or surface and checks relief, water, obstacles and protected areas. Existing host assignments still use the catalogue fit tests. A new building also needs a usable forecourt and a clear strip in front of the door. The planner reserves the original service drives before looking for extra parcels.
* `tools/placement/neighbourhoods.py` chooses services from street frontage and settlement size. Examples include a post office, school and inn for some villages, shopping streets and a library in larger centres, and housing, civic services and a campus in the capital. Dormitories require a nearby college. Market courts reserve the middle for circulation. Trees grow inside the outer guards. Back gardens follow house axes, with beds, side fencing, a rear wicket and an open house side.
* Working yards use sector-specific annexes and loading surfaces. There are separate rules for rail-side freight, field equipment, grain and root crops, milk collection, sheds and occasional second farm households. Gates parked along a drive must leave its opening free. A fitting search can still fail. For example the engineering hall did not obtain a free level parcel at Csepely. Tram buildings and route-specific signs require evidence of the facilities they describe.
* Quays require a broad channel and a straight reach near a settlement or transport crossing. The search avoids bridges, checks the water along the berth and tests a road connection, bank slope, deck and ramp. Quays are separated by at least 3.4 km. The deck stands 1.45 m above the sampled water level. A 46 m ramp joins the central lane to the surveyed gravel spur. General freight has two cranes and a cold store. Timber uses a sawmill, strapped stacks and a loaded lighter. Aggregate goes in open bins. The selected cargo type for a regional port is keyed to the town. A change to a neighbouring district cannot reshuffle the cargo.
* `simcore/scenery/pannonia_placement.hpp` reads and validates the quay records and binds deck objects at their raised level. `river_port.hpp` builds a local mesh with distinct long-distance silhouettes, small fittings and a reduced collision mesh. Unreal culls the main structure at 22 km and the fittings at 1.9 km. The apron, ramp, piles of freight, hull and main crane supports use physical geometry. Slab seams, railings, wires and decorative trim remain visual. Library meshes continue to use their existing instancing, collision and distance settings.
* `town_trees.hpp` reserves the developed surfaces for tree and grass clearance. It also adds irregular patches of willow, alder and scrub along banks with road, water and obstacle checks. The Unreal clutter worker retains an immutable copy of the clearance index.

## Reproduce

1. Follow [the build and planning instructions](PANNONIA_RUNTIME.md#regenerate). If a comparison is wanted, save the previous dry range plan in `out/waterfront/previous.json` before regeneration. It is read only by the report. Recompile the layout adapter and native test tool after source changes. Generate all four dry plans and the wet range plan from live layouts, then run `tools/placement/verify.py` on all five and `check_runtime` on the four dry districts.
2. Build SAM3DEditor. Launch UnrealEditor with the SAM3D project and `/Game/Maps/KesmarkRange -game -RenderOffscreen -SimScenario=scenarios/kesmark_range_test.json -SimShotSet=waterfront -SimCloudCoverage=-1 -ResX=1280 -ResY=720 -windowed -unattended -NoSound` and `-SimMapShots=<absolute path to out/waterfront/shots>`. Keep collision enabled. The first view tests the vehicle envelope and two wheel positions at one-metre intervals on each working aisle and ramp. The Unreal log includes a line beginning with `Port check`.
3. Run `python tools/atlas/waterfront.py` and `python tools/atlas/towns.py`. The gallery reuses any available matched captures under `out/urban/shots`. Generated images, plans and reports stay local.

## Results in this worktree

The 57-town atlas includes 36,140 current footprints. Dry Kesmark contains 376 standalone infill buildings and ten port buildings, 25 market squares with 150 stalls, 88 guarded saplings and 18 village wells. It uses 84 of 100 building models, 174 of 200 props and 27 of 72 surface sets. Earlier dry Kesmark used 21, 96 and 16 respectively. All earlier types remain represented. The wet version brings the combined surface count to 28. Sixteen building models and 26 props remain unassigned across the five plans. The audit lists their names, permitted zones and conditions.

| Dry plan | Quays | Library instances | Clear entrances | Matched strips | Service drives |
|---|---:|---:|---:|---:|---:|
| Kesmark | 6 | 190,773 | 10,104 | 9,915 | 9 |
| Dombas | 6 | 191,334 | 10,148 | 9,945 | 9 |
| Rava dam | 7 | 191,857 | 10,173 | 9,953 | 9 |
| South | 7 | 191,563 | 10,164 | 9,945 | 9 |

All dry native checks loaded with zero skipped assignments. The main layout contains two capital landings and one each near Ralje, Tiszavar, Mezovar and Kesmark. The dam and south variants also support a berth near Dravec and Saldanj respectively. The 11 ground and landscape tests passed. All five planner audits passed.

Win64 Development SAM3DEditor built under UE 5.8. The dry Kesmark offscreen game loaded 258 instancing groups, 189,122 collision instances and 80,377 surface patches with zero stale assignments. All 948 wheel traces found support and none of the 474 car sweeps was obstructed. Across 18 captures at 1280 × 720 the median GPU, game thread and render thread samples were 12.39, 13.39 and 17.24 ms respectively. These were single-view samples. The renderer warned of a virtual shadow map marking queue overflow during startup. The existing Cesium metadata, GameFeatureData and experimental Python startup errors were also present. The capture sequence ran to completion.

## Limits

The cargo, cranes and vessels are static. The access checks cover the rendered quays and ramps, with a separate survey for each road spur. They do not simulate a delivery route. New infill uses Unreal collision but is not exported as independent national navigation or simulation obstacles. The procedural sites share an apron size. The river surface still shows repetitive bands in some lighting. The earlier scenario-coordinate validation issue recorded in [the town pass](TOWN_PLANS.md) remains separate.
