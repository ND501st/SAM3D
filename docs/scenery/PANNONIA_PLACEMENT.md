# Pannonia scenery placement protocol · version 1

**15 October 1985 · Reference implementation and rollout procedure**

The planner answers three questions for every generated district. What already exists here? Which asset suits that use and fits the available space? What access, sightlines and neighbouring uses must stay clear?

- [Individual rules for all 372 assets](../../data/scenery/recipes/pannonia/assets.csv) cover [100 buildings](../../art/pannonia/README.md), [200 props](../../art/pannonia-props/README.md) and [72 materials](../../art/pannonia-roads/README.md). The rows use the original catalogue numbers with B, P and R prefixes.
- [Placement profiles](../../data/scenery/recipes/pannonia/profiles.json) set scale limits, clearances, frequencies, entrance widths, surface choices and wear. These are visual estimates. The [period guide](../../art/pannonia-roads/Period.md) records the historical basis of the paint and paving.
- [Build the plan](../../tools/placement/plan.py) to see the proposed assignments on the actual map. The planner writes a review and a native assignment cache. See [runtime integration](PANNONIA_RUNTIME.md) for the importer, live checks, fallbacks and remaining limitations.

## Run and review

From the repository root with the three art folders materialized through Git LFS, use Python 3.10+ and a C++17 compiler. No Python packages are required. The first run builds a small map adapter with `c++` or `CXX`. For another compiler, compile [layout.cpp](../../tools/placement/layout.cpp) with the simcore include directory and pass `--adapter PATH`.

```sh
python3 tools/placement/plan.py
python3 tools/placement/verify.py
python3 tools/placement/plan.py --wet
python3 tools/placement/plan.py --district kesmark_dombas
python3 tools/placement/plan.py --district kesmark_south
python3 tools/placement/plan.py --district kesmark_rava_dam
python3 tools/placement/verify.py build/placement/kesmark*/plan.json
```

Open `build/placement/kesmark_range/review.html` locally. Choose a settlement, station, farm or works. Zoom with the wheel, drag to pan and click a footprint to inspect its rule. Search the list for a number, role or place type. **Unused** shows the requirements of assets that did not win a placement. The schematic uses overall footprints. A pale mark identifies a fitted building's principal façade. Turquoise gaps show reserved entrances. Grey hosts keep their original appearance. The viewer draws centrelines at road width. It lets you locate materials without simulating shading.

The adjacent `plan.json` contains the full proposal. Regenerate after changes to maps, recipes, catalogues or simulation layout. The plans stay in the ignored build tree. Keep the rules and generator under version control. Never edit the plan to move an instance.

## Source and authority

1. Start from the [country map](../../data/maps/pannonia.json). Resolve its district through [LoadMap](../../simcore/include/simcore/terrain_map.hpp), including district extensions. The country supplies regional routes and places. The district supplies the actual sampled strips, bridges, farm tracks, settlement boxes, local terrain and detailed areas. The command defaults to `kesmark_range`. A country symbol alone cannot support a full-size building.
2. The adapter reads civilian building envelopes from `MapData::Layout()`. It excludes reserved sites. Preserve every original centre, heading, height, entrance corridor and existing crossing. Preserve the terrain and route graph. Large new buildings, terrain changes and gameplay obstacles need authoritative simcore support before deployment.
3. Use map-frame east and north in metres, height above sea level and yaw in degrees counterclockwise from east. A host's X direction is the long axis of its box. Its height above grade excludes the buried foundation. A model's centre can differ from its origin. Apply its measured `centre_xy` correction before scale and rotation. Keep the pivot at grade.
4. Derive keys from host part and centimetre coordinates, or the source line and its clipped endpoints. A generated farm track uses geometry in place of its serial number. Two clips of a country line retain the original `source` for lookup. Key each draw by map seed, parent and role. Process proposals in stable order. Changing the camera or the quality preset must never reroll a placement.

## Placement order

| Pass | Decisions and fallback |
| --- | --- |
| Survey | Index strips and water, derive crossings, preserve deck heights and identify each settlement and civilian site by its containment radius. Leave unrecognized hosts alone. |
| Buildings | Select by zone, slot, positive facts and size. Test every axis, then score closeness to natural size with a small seeded variation. Preserve each box. Retain the existing model when no candidate fits. |
| Road control | Reserve crossings, bridge approaches and line clearances. Place only supported signs. A junction does not imply a particular traffic order. |
| Frontage | Project each eligible host on a nearby through segment. Reserve the clear entrance and short access first. Lay panels away from each jamb. No valid connection means no invented driveway. |
| Street detail | Follow arclength for lamps, poles, verge and pavement wear. Pause at junctions, bridges, access reservations and obstacles. |
| Contents | Assign rear, garden, stock, platform, service, visitor and goods areas from their parent. Try the opposite side if blocked. Leave an empty space after both attempts fail. |

A slot is a particular kind of available space, such as a loading area beside a hall. In the CSV **zones** are alternatives and **requires** lists facts that must all hold. An empty condition still requires the correct zone, slot and fit. The final column is the model front or material mapping convention. Refer to the unique ID as well as the number when editing a rule. The loader refuses duplicate, missing, stale and unrecognized entries.

## Settlement and land use procedures

| Place | Default arrangement | Activation of specialist assets |
| --- | --- | --- |
| City and capital | Maintain the mapped apartment blocks and low-rise fringe. Use the existing grid behind the road. Reserve 3.6 m at a drive, 2 m pavement links and a 30 m lighting rhythm. Keep apartment fronts open. | Place a shopping row on an accessible commercial frontage. Put the theatre, baths, hospital, college and offices on appropriately sized civic hosts. A terminal or tram depot requires a compatible service. |
| Town | Keep the centre compact. Use household plots beyond the commercial core. Reserve 3.6 m openings and 36 m between lamp opportunities. | Put the market at a public space, shops facing footfall and freight activity behind. One town hall per civic centre. A toll house needs a historic bridge site. |
| Village | Use the mapped road frontage and garden behind. Turn a longhouse gable towards the road where the box permits. Use 3.8 m clear entrances, narrow earth walks and timber poles every 38 m. | Reserve the school, post office, hall and parish buildings for named functions. A mill needs a millrace, a halt needs rail access. Avoid continuous city paving. |
| Farm or tanya | Distinguish the farmhouse from secondary sheds. Keep 5 m open for machinery. Use farm fencing, a 4 m gravel link where connected and a clear centre for turning. | Harvest and timber belong at the back. Livestock opens the pen, manger and manure rules. Keep manure apart from water and food handling. Use a press house only with a vineyard and put hives or trellises at an orchard edge. |
| Cooperative farm | Group production, storage, office and servicing by their shared working yard. Separate delivery traffic from domestic access. | Authorize dairy, silo, tobacco, packing, glasshouse and workshop hosts from the production type. Draw the matching small-object groups only after reserving service routes. |
| Factory or works | Use the existing hall footprint. Test up to three equal bays along the long axis. Leave a 7 m opening and 6 m concrete access. Keep service equipment on a flank and bulk stock behind. | Select metal stock for a metal shop, sawlogs and sawdust for a sawmill, coal for a coal yard and slag for a foundry. A waterside plant needs the correct use and water frontage. Keep a free loading apron. |
| Station and freight | Preserve track and platform clearances. Put passenger furniture on the rail-facing side and freight on the service side. Reserve 6 m at a service entrance. | Require track adjacency for station, signal box, sleepers and rails. Keep platform numbers, timetables and tram routes tied to actual services. |
| Fields, meadow and woodland | Preserve generated field tracks and tree rows. Use earth and loose stone along farm approaches. Change only depressed tracks in the wet preview. | Derive field rows and headlands from the field parcel. Reserve crop-specific racks and piles for a matching harvest. Use woodland and meadow paths only where a path connection exists. |

The table includes the intended rollout. The reference pass currently reads house, flats, farm, industrial and station envelopes. It emits facts from the host, named place, nearby rail and water, fitted building and season. Many specialist uses such as a theatre, vineyard or marked bus lane have no dedicated host in today's district data. They remain eligible through the rule interface. Supply a typed feature from the map or a future simcore parcel generator before enabling that use. Do not scatter landmarks or infer an industry from a town name.

### Buildings and objects

- **Fit.** Accept a horizontal scale of 0.78–1.22 and a vertical scale of 0.80–1.20, with largest to smallest scale ratio at most 1.33. Require the appropriate storey count for flats. The selected envelopes include projections. For a multi-bay hall the combined extent fills one host. Review roofs, façades and shared walls before import. Never show both the original proxy and its replacement.
- **Orientation.** Prefer the road-facing of the two permissible directions. B001 and B003 face local +X. Most other assets face −Y. Use the measured centre and final oriented bounds in every clearance calculation. Keep a fallback if a doorway cannot serve its frontage.
- **Fences and gates.** Choose one panel family per run. Use the full measured width including posts and a 15 mm allowance between panels. Begin 15 mm beyond each jamb. Leave residual space at the ends. Stop that side at the first obstruction or grade step above 90 mm. For contiguous cadastral parcels, give each common boundary to its lower stable owner key. The current frontage pass leaves entrances open. Install a moving gate only with the correct gate role, clear width, hinge or slide path and working open state. A closed static mesh must never seal a drive.
- **Surface support.** Keep loads and tools at grade unless a named support exists. A vice needs a bench top. A ladder needs a wall contact. Café furniture needs a terrace. A tree guard requires a tree. Generate support transforms from the parent geometry first. Check load footprint, support height and orientation. Drop a child when its parent is unavailable.
- **Clearance.** Test oriented footprints against other proposals and buffered strips. Reserve 0.8 m beyond paved edges, 0.6 m beyond tracks, 3 m beyond rail and 2 m beyond water. Protect 14 m around junctions plus the candidate radius. Sample corners and centre on the generated terrain. Reject proposed props on wet ground, existing structures or grade changes above 160 mm. Subdivide access across its whole width to check passage. Numerical thresholds are adjustable visual defaults.

### Roads, crossings and paths

1. Follow the **complete sampled polyline**. Preserve width, Z, bridges and ramps. Use cumulative horizontal distance divided by 10 for U and one width for V. Keep continuity at bends and streaming boundaries. Apply main, secondary or earth materials by strip class. Wet mode selects muddy ruts only on tracks with a local depression. Reuse the plain asphalt, chip seal or soil detail surface at the appropriate scale.
2. Infer junctions from incident branches, including an endpoint that meets the middle of another segment. Treat different elevations separately. For simple 6.5 m roads, accept a stamp only when the arms match ports within five degrees. A rail deck also needs a nearly perpendicular rail axis. Keep the original route and trim the surface for an incompatible or complex junction. Never bend a traffic route to fit a square decal.
3. For offset forks, staggered turns, hairpins, lay-bys and doglegs, compare **all** offsets from the [material manifest](../../art/pannonia-roads/catalogue.json) with the adjoining links. Require the same family and width. Road stamps span 24 m and path stamps 8 m. Match 1.26 m trails separately from vehicle tracks. The current pass defers offset plans and unmapped path networks. At a new local street, request a connected link with both ends on existing approved anchors and clearance for its swept width. Reject a crossing without a matching structure. Add any traversable route in simcore first.
4. On paved links apply the swale outside the shoulder or the kerb on the town edge. Break these bands at crossings and clip driveways when drawing. Fit the 2 m swale to available verge space. Use the wear rule for repairs, cracks, ruts and wash. Put a grate on a drainage edge and standing water in a real low spot. Limit wear where a planned marking would become unreadable.
5. Apply the 1985 paint and signs together from the same traffic fact. Match the approach for right-hand traffic. Keep the yellow cycle-lane separator distinct from a white divider on a shared path. Require a real bus lane for BUSZ. Respect baked lettering, including POLANY, KESMARK, CSEPELY, NOVO, kilometre 27 and named streets. The preview derives Kesmark entry boards and simple level-crossing approaches. All other traffic orders need evidence in the map.

## Output and engine handoff

| Plan field | Consumer contract |
| --- | --- |
| `assets`, `usage`, `unused` | Every rule, relative source path, measured size, pivot or texture channels and its outcome. Counts are references, including one per strip, detail layer or edge band. The separate `legacy` variation map is optional. |
| `hosts` | One record per evaluated envelope. A null asset keeps the existing draw. Match by part and map-frame coordinates. `facts` lists building selection evidence. |
| `instances` | Unique key, asset, role, oriented centre, grade and owner tile. Model scale defaults to one. Each access strip has an explicit span and repeat. Project access and decals onto the receiving geometry when drawing. |
| `roads`, `nodes` | Each line preserves its source ID and ordered [east, north, ASL, U] samples. Edge intervals are metres along the line. A node records the connected pieces, treatment and optional stamp. |
| `openings`, `rejects` | Clear entrance spans, number of adjacent panels and counts of failed attempts or kept proxies. A failed attempt can precede a successful alternative. |

**Production integration sequence**

1. Start with `p13_road_verge` and `p15_town_yard` from [plots.json](../../data/scenery/plots.json). Then review a capital block, town, fenced farm, station, industrial yard, bridge and rail crossing. Use the existing eye, low and high cameras. Compare the plain and proposed renders at the same exposure. Check access, façade orientation, clipped edges, repeated dirt patterns and far silhouettes.
2. Build import copies from the GLBs. Preserve metre scale, vertex colour, roughness and metallic factors. Keep sRGB on base colour only. Use the [road map conventions](../../art/pannonia-roads/README.md) for alpha, packed channels, normals and relief. Supply collision, simplified distance meshes and material sharing before broad use.
3. Port accepted rules to a standard-library simcore scenery pass over the same layout. Validate against the reference outputs. Keep placement recipes in their own subdirectory so the ground-clutter loader continues reading its own schema. All gameplay-relevant obstacles and changes to occupied ground must be represented by simcore at every quality level.
4. In [SimMapActor.cpp](../../unreal/SAM3D/Source/SAM3D/Private/SimMapActor.cpp), resolve accepted substitutions in `BuildBoxes` before the current fallback. Apply materials by class and chainage in `BuildStrips`. Use `MapFrameLink::GroundPoint`, local axes and the project's coordinate conversion. Never multiply absolute ASL by 100 as a substitute for frame conversion.
5. Group approved static instances by mesh, material and 256 m owner tile. Use floor division at negative coordinates. Resolve neighbouring conflicts with a halo at least as wide as the largest affected footprint and clearance. Only the owner emits. Rebuild changed owners and their neighbours when inputs change. Keep layout choices stable when streaming or thinning purely decorative detail. Measure memory, draw calls, ground contact, collision and frame cost on the target machine.
6. Keep the current presentation available as a fallback. Verify all asset references, district stability, wet and dry geometry, unobstructed entrances and junction continuity. Compare two independent runs. Review the project header checks before broad C++ testing if simcore changes. Enable a family only after visual and performance review. Revert a bad rule at its source and rebuild the affected tiles.

## Adding a rule

For a new asset, give it a permanent catalogue key. Add one row in `assets.csv`, identify its positive host facts and choose a slot. Update the catalogue count in [library.py](../../tools/placement/library.py). Add a provider for a new slot in the parent pass and a positive and negative case in [verify.py](../../tools/placement/verify.py). For example, a future sawmill host must supply the industrial zone, plant slot, sawmill use and water proximity before B083 is eligible. After acceptance, the yard can offer P101, P102, P120 and P138 along a free stock edge. Without water, omit that specific mill. The same recipe should then work at any suitable generated location.
