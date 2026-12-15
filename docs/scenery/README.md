# Scenery: ultra-basic models of every asset

For the 1985 civilian libraries, see the [Pannonia placement protocol](PANNONIA_PLACEMENT.md).
It includes the per-asset rules, district planner, interactive review and engine integration procedure.

Written 18 October 2026, after the project owner asked for ultra-basic models of the enemy and friendly assets, and for
scenarios to be tried on the map once it is built in Unreal. The map itself (the ground, towns, woods, roads, the river,
the sites) is `simcore/terrain_map.hpp` and `data/maps/` (another workstream); this folder is the models that stand and fly
on it.

## What there is

`data/scenery/basic_models.json` (112 models), loaded and expanded by `simcore/scenery/basic_models.hpp`
(`simcore::scenery::ModelLibrary`); drawn in Unreal by `FSimBasicModels` (`SimBasicModels.h/.cpp`).

| Group | Models |
|---|---|
| NATO aircraft | F-4G, F-4E, RF-4C, F-16A, F-111F, EF-111A, Tornado IDS, A-10A, F-15C, AH-1S, BQM-74 class decoy |
| Warsaw Pact aircraft | MiG-23MLD, MiG-27, Su-24, Su-25, Su-17M3, MiG-25RB, MiG-25BM, Yak-28PP, Mi-24 |
| The neutral neighbour's | Saab 105 class, Draken class, AB 212 class, Alouette III class |
| The rebels' | An-2, UTVA 75 class, Mi-8, G-2 Galeb class |
| Our side's aircraft | MiG-21, MiG-23ML, Su-22M3, L-39, An-26, An-2, Mi-24D, Mi-8 (and Mi-17), Mi-2: our own models in our colours (`own_grey`, `own_camo`), never the enemy's model of the same type, so a MiG-23 or a Mi-24 of ours is not drawn as the Pact's |
| Generic (a target without a model: by its class) | fighter, bomber, helicopter, drone, light aircraft |
| Missiles | 9M33, an anti-radiation missile; the cruise missiles (Kh-22M, Tomahawk, AGM-86C) |
| Our battery | 9A33 Osa-AK combat vehicle, its dummy, PU-12M, 9T217 reload vehicle, fuel truck, Ural, UAZ-469 |
| Our air defence and army | Kub launcher and radar, S-125 launcher and radar, S-75 launcher and radar, Strela-10, ZU-23, P-19, P-40, T-55, BMP-1, BTR-60 |
| The order of battle's equipment (the nation on the map, N3) | The Osa battery's 9V210M3 and ZIP-2, the Strela-2 launcher, the PU-12, the Shilka, the Strela-1's 9P31, the S-60 and its SON-9, the KS-30 and its SON-30, the AT-T tractor, the D-30, the S-75, S-125 and Kub transloaders, the propellant tanker, the diesel power station, the P-18, P-15 and P-14 radars and the PRV-11 height finder, the PMP pontoon truck |
| Buildings and nature | house, large house, barn, apartment block, industrial hall, shed, barracks, town hall, hospital, station, hangar, bunker, church, chimney, cooling tower, fuel tank, crates, tent, command post tent, antenna mast, conifer, broadleaf tree, road bridge |

Each model is an archetype and its overall dimensions (approximate public figures, for scale only) and colour; the code
builds it from boxes, cylinders, cones and spheres in the model's frame (x forward, y right, z up, metres; the origin on
the ground under the middle, an aircraft's at the middle of its fuselage):

| Archetype | Built from |
|---|---|
| jet | fuselage, nose cone, canopy, wings (swept, delta, straight, or a variable sweep half spread), tailplane (none for a delta), one or two fins, nozzles |
| prop | box fuselage, propeller disc, wing (or two for a biplane), tail; two engines: a nacelle and a propeller under each wing |
| helicopter | cabin and glazed nose, tail boom, mast, main and tail rotor discs, fin, stub wings for gunships, skids |
| drone, missile | body, nose, wings or fins |
| wheeled, tracked | hull, wheels or tracks, cab, turret and gun (or several shorter barrels side by side: the Shilka), missiles on their launchers, a radar dish (its own `diameter_m` where given) or array (its own `span_m` and `antenna_h_m`) on a mast, a tall mast (the PU-12M's) |
| truck | cab, cargo body, tank or box body, wheels, a radar array (the P-19's 7 by 1.6 m, or its own `span_m` and `antenna_h_m`); a missile transporter's low bed with its `missiles` lying on it (`missile_m`, `diameter_m`) |
| radar | a radar post: its cabin, the post the antenna turns on, the antenna `span_m` wide and `antenna_h_m` tall (the P-14's great array, the PRV-11's tall narrow one), facing forward |
| launcher, gun | base, turntable, rails with missiles at their elevation; barrels |
| building, church, tower, tent | walls and a 45-degree pitched roof (or flat), a tower and spire; cylinders for chimneys, cooling towers and tanks |
| tree, mast, crates, bridge | trunk and crown; pole and crossbar; stacked boxes; a deck on piers |

A search radar's antenna turns: a model's `antenna_rpm` (turns a minute) turns the part its archetype marks as the
antenna (`Part::turns`: the dish, the array, the radar post's antenna) round the vertical through its centre. In Unreal
it is a rotating movement on that part (`FSimBasicModels::Build`). The P-15 and P-19 turn in 6 s (`rusarmy_p15_p19`,
`ru_wiki_p19`), the P-18 in 10 s (`ru_wiki_p18`); the P-14's 4 and the P-40's 6 turns a minute are estimates. The
PRV-11 height finder and the fire-control radars do not turn.

## Munitions

Written 31 October 2026 (docs/fx/README.md section 3.2). `data/scenery/munitions.json` (62 munitions), loaded by
`simcore/scenery/munitions.hpp` (`simcore::scenery::MunitionLibrary`), gives every munition a shape finer than the basic
models' missile archetype, and the numbers the effects read: every weapon of `data/air_war/weapons.json` (bombs, cluster
dispensers, the Snakeye, the Durandal and the FAB-500ShN on their retarders, guided and glide bombs, rockets, ATGMs,
air-to-ground missiles; the aircraft's guns as rounds with no model), our 9M33M2 and 9M33M3 (the M2's wings fold in
pairs; the tail's tracers for the TV sight), the neighbours' SAMs and MANPADS, the anti-radiation missiles and the
cruise missiles, and the guns' rounds (23, 37, 57 and 130 mm).

- **Shape**: a body of revolution (nose ogive, conical, hemisphere, blunt or flat; a cylinder whose diameter may step for
  a booster; a boattail, cone or flat tail), fin sets as thin plates (count, span, chords, the root's leading edge,
  sweep, roll), ring tails, paint bands, a retarder (blades, ballute, chute) and a dispenser's opening. Positions along
  the body are fractions of its length. Colours: US bombs olive drab with a yellow band, US missiles white with yellow
  and brown bands (MIL-STD-709C); the Soviet colours are estimates. Only one source gave fin chords (the V-600P's
  wing): the rest are estimates, to be traced from photos.
- **Effects**: the motor (boost and sustain seconds, its smoke dense to none, the sustainer's when it differs, the plume's
  colour, a tracer for an optical sight), how long the trail lingers (`smoke_s`, a game value), the charge as a TNT
  equivalent (on one basis for every bomb: a source's TNT equivalent, else the fill times its explosive's factor, see the
  file's notes), and a round's calibre, muzzle velocity, rate, barrels, tracer burn and colour, self-destruct window and fuze.
- **Names**: `MunitionLibrary::Resolve` takes a munition's id, a weapons.json id, an air defence system's id
  (`osa` → 9M33M2, `zu23` → its 23 mm round), a basic model's id (`missile_9m33`, `missile_arm`, `kh22m`, `tlam_c`,
  `agm86c`) or an alias (`9m33`, the EM library's ARMs).
- **Meshes**: `BuildMesh(spec, lod)` gives positions, normals, linear colours and indices in the munition's frame (x
  forward, y right, z up, metres, the origin at its middle): 24 sides at level 0, 12, 6, and at level 3 a box with no
  fins. `BuildPart` gives the Snakeye's blades open and the 9M33M2's (or the Kh-22's ventral fin's) wings folded, both in
  place of the mesh, and a ballute or chute behind the tail to draw with it.
- **Checks**: `simcore/tests/test_munitions.cpp` resolves every weapon, system, model and ARM; builds every shape at
  every level and checks it against its length, diameter and span; checks a cylinder, an ogive, a boattail and a booster
  by hand, every round's ballistics, the parts, and that the loader refuses unknown keys, kinds, colours and fins inside
  the body or past the tail.

## How the game uses them

- **Aircraft**: a scenario target names its model (`"model": "su24"`; the air war's raids write each aircraft's type),
  else its class picks one (`fallbacks`: fighter, bomber, helicopter, drone, default), else its Tacview tags (a
  rotorcraft is a helicopter). `USimWorldSubsystem::GetEntityStates` puts it in `FSimEntityState.Model`; the director
  draws the entity with it at its real size.
- **Missiles**: our 9M33.
- **The battery's vehicles**: the real models where they exist (the TZM, the fuel truck, the PU-12M:
  `ASimEntityActor::UseVehicleModel`), else the basic model of their kind (`ground`: launcher → the 9A33, dummy → the
  dummy), else a box.
- **The map**: its sites can use the same library for their vehicles and buildings.
- **Air defence sites** (the nation on the map N4, 23 Oct 2026): `"systems"` gives each air defence system of the air
  war (`osa`, `kub`, `s75`, `s125`, `strela10`, `zu23`, `aaa`, `manpads`...) its site as models and a spread:
  `ModelLibrary::SiteLayout(system)` puts the first model at the centre when the site has several kinds (the S-125's
  radar, the Kub's 1S91) and the rest on a ring `spread_m` out, facing out; a site of one kind (a ZU-23 battery, an Osa
  pair) stands all on the ring. A raid's neighbours (`"neighbours"` in the scenario) are drawn so
  (`ASimScenarioDirector::SpawnNeighbourSites`) on the ground under them (`ScenarioRunner::GroundEnu`: the terrain's
  altitude brought into ENU, which far from the origin is not altitude), placed through the level's georeference and set
  on its ground by a trace as the Cesium tiles load; one whose tile never loads (tens of kilometres off) stands as far
  from the scenario's ground as its nearest neighbour that found it. An Osa battery that fights stands where its
  launchers fire from (`ScenarioRunner::NeighbourLaunchers`). Seen in game runs 23 Oct 2026: an S-125 site and a ZU-23
  battery on the ground by the Osa, the PU-12M's board with their blue marks, and in a raid on the map the Shilka
  platoon nearest the battery.
- **The nation's assets on the map** (the nation on the map N5, 23 Oct 2026): `"kinds"` gives every other kind of theatre
  object its site the same way (an airfield's hangars and fighters, a refinery's hall, tanks and chimneys, a radar
  company's P-18, P-19 and PRV-11, a troops' tanks and BMPs, ...); `ModelLibrary::ObjectLayout(kind, system)` takes an
  air defence's system first, its kind otherwise, and nothing for a city (the country map's towns are drawn instead).
  `ASimMapActor` draws every object of the running campaign's theatre so (else the nation's theatre file), where the
  campaign has it, the wrecked ones dark, but not what the scenario draws itself (its own battery, its dummies, its
  neighbours): 157 objects, 797 models on the nation's theatre.

## Checks

- `simcore/tests/test_scenery.cpp`: every aircraft any adversary flies has a model (helicopters as helicopters); every
  battery vehicle kind has one; every equipment type of our order of battle (`data/command/oob_pannonia.json`) has one,
  and none of our aircraft is drawn as a model an adversary flies; a target's model, class and tags pick the right one; every model is built and is its
  stated size (parts within 1.6 times its length and span; masts may stand higher), the trucks, guns, launchers and
  radars too; the loader refuses unknown archetypes
  and colours; a generated raid's aircraft carry their models through the scenario loader.
- **The gallery** (Unreal, `ASimModelGallery`): `UnrealEditor.exe SAM3D.uproject /Game/Maps/OsaPractice -game
  -SimModelGallery=<folder>` lays every model out in rows on a flat ground high above the terrain, labelled, and
  photographs the rows (`gallery_<n>.png`). Its camera has a fixed exposure bias (−9 EV): on its bright slab high above
  the terrain the auto exposure washed every view out white (found and fixed 22 October 2026). Run it from PowerShell
  (Git Bash turns `/Game/...` into a path) with `-RenderOffscreen` to keep the window off the screen.
- **Scenario photographs**: add `-SimShots=<folder> -SimShotTimes=20,60,120` (and `-SimTimeScale=6` to run the sim
  faster between them) to any scenario run: at each time the sim pauses, a chase camera behind the nearest aircraft, a
  view over the battery and one of the nearest neighbour's site are photographed (`shot_<t>_air.png`,
  `shot_<t>_battery.png`, `shot_<t>_neighbour.png`), the log lists every entity with its model, and the sim goes on;
  after the last the game quits. In Git Bash, set `MSYS_NO_PATHCONV=1` so `/Game/...` isn't turned into a Windows path.
  **Found and fixed 23 October 2026:** the vehicle's view component (`USimViewComponent`) took the view back every frame,
  so since it came in these photographs (and the map's, `-SimMapShots`) showed its orbit view of the vehicle, not the
  photographer's camera; with a photographer on the command line it now leaves the camera alone.

## The map's meshes (R6)

`simcore/scenery/map_meshes.hpp` builds the map's dressing as triangle meshes (`TriMesh`, `scenery/trimesh.hpp`, shared
with the munitions): a tree of each kind (`TreeMesh`: oak, poplar, pine, black locust; four LODs down to the crown
alone), the mass of a wood seen from afar (`CanopyMassMesh`, four variants), a house (`HouseMesh`: walls 0.68 of its
height under a gable or hipped roof, its ridge at the box's top, four variants of walls, roof and ridge), a barn, a
block of flats with a band of windows a floor, an industrial hall under a sawtooth roof, and a bridge from a crossing's
plain numbers (its two ends, the bed and the width: deck, parapets, piers at most 28 m apart). Buildings and masses are
on the unit cube the map's boxes are drawn with today, so the same transform places either; a tree is one unit tall
with a crown one unit across. Each is a set of closed convex solids, flat-shaded, deterministic (clients rebuild them).
Colours are game values, placeholders until real assets.

In Unreal, `FSimRuntimeMesh::Build` turns any `TriMesh` LOD list into a static mesh (the munitions' builder, moved);
`FSimMapAssets::MeshFor(part, variant)` gives the register's real asset where one is on this machine, else the
procedural mesh. The register of third-party art and its licence rules: [ASSETS.md](ASSETS.md).

### The map's dressing (R6)

`simcore/scenery/map_dressing.hpp`, with its rules in `data/scenery/map_dressing.json` (every value a game value with
its confidence), says where the meshes go. Presentation only: nothing in the simulation reads it.

* `BakeCover`: the land cover of the map proper and each detail area as 25 m cells: farmland in parcels (250-700 m
  along the furrows, 80-250 m across, the furrows turning from one 3 km square to the next) each with its crop by
  share, then the levelled sites (military ground), woods, marsh, buildings with a 15 m garden, military works, roads
  and railways and water. A road, railway or river is at least one 25 m cell wide and unbroken: besides its band, every
  cell its centreline crosses is stamped (`dressing_detail::StampCrossed`, a supercover walk, both side cells at an
  exact corner), so a narrow track on the skew is a 4-connected line of cells, not a dotted one (S9,
  `test_map_leftovers.cpp`). `CoverRaster::ColourAt` gives the ground's colour, `CoverDetail` the ground material's
  detail kind (0 a field, 1 grass and litter in woods, marsh and by water, 2 hard ground in towns, military ground and
  roads).
* `PlaceTrees`: a wood's block inside a detail area planted whole (a tree every 7 m each way, jittered), elsewhere in
  the map proper two rows along each side open to the fields (8 m apart) and a mass inside; the far ground's woods
  masses only. Kinds by share (oak, pine, black locust, poplar; poplars within 60 m of a river). Each tree's base is
  0.3 m into the ground; its top is the wood's top less up to 15 % of its height, and never above the ground plus
  `MapData::ObstacleHeight` there, so no drawn tree stands above what blocks the sim's sight lines. None within 4 m
  of a road's, railway's or river's edge, none in the water, none outside the map proper and the detail areas.
  Kesmark: about 159 000 trees, 20 000 masses, built in about 0.4 s (`map_dump` prints the counts).
* `BuildingVariant`, `FlatsFloors`, `BuildingPart`: a house's variant by a hash of its place, a block's storeys by its
  height, the part key a box is drawn by (`house`, `flats`, `barn`, `industrial`).
* Deterministic: a function of the map and the rules alone, in the layout's order, so every client builds the same.

In Unreal `ASimMapActor` draws them: the ground's vertices in the map proper and the detail areas coloured from the
cover; the trees one instanced component per kind (`bDrawTrees`, culled at `TreeCullDistanceM`, 8 km), the masses
one per variant, neither with collision; houses, barns, flats and halls through `FSimMapAssets::MeshFor` on the
boxes' own transforms; each crossing's `BridgeMesh` over its deck box, kept unseen and QueryOnly for the traces;
roads with 1.5 m shoulders and rivers with 6 m banks; everything on the sim's ground points
(`MapFrameLink::GroundPoint`). `-SimMapShots` adds a tree close up, a Kesmark street, a bridge's pier and the
capital from 150 m. The ground tiles are R5's, unchanged, so `SAM3D.Map.GroundAgrees` and `DrawnGroundAt` still
judge what is drawn.

### The ground's textures (track T, T1)

`simcore/scenery/ground_layers.hpp`, with its rules in `data/scenery/ground_layers.json`: the ground's surface layers
(meadow, stubble, maize stubble, ploughland, forest floor, marsh, yard, trampled, verge, bank, and the summer's standing
crops), which layer a cell wears by its cover, its crop and the season (autumn in the scenario's September to November),
each layer's texture from the register `data/scenery/textures.json` and its repeat (dividing 600 m). `BakeGroundMask`
gives one texel per 25 m cell of each land cover square: the layer, the furrows' heading, the field's own shade, and
whether the layer turns with the furrows. Presentation only; every client bakes the same.

The textures (CC0, Poly Haven and ambientCG) are fetched per machine by `python tools/fetch_textures.py` into
`art/thirdparty/textures/` (ignored), with the owner's say-so (`--sizes` first). `tools/ue_build_ground_material.py`, run
in a commandlet, makes the texture arrays, `M_SimGround` and `MI_SimGround` under `/Game/ThirdParty/Ground/` (ignored).
`ASimMapActor` gives each detail level and the map proper a dynamic instance with its square's mask; a machine without
the material keeps the vertex colours. With `SAM3D_GROUND_PATTERN=1` the builder lays test patterns instead, to check
the turn, the repeats and the cells in `-SimMapShots` before any texture is fetched; its view `furrows` looks along a
turned field's furrows from 1.7 m (they run straight ahead when the turn is right). How it works and what is next:
[TERRAIN_ROADMAP.md](TERRAIN_ROADMAP.md) sections 6.1 and 7.

### The ground's and the ribbons' materials (S9)

Textures made here, not fetched: `tools/map_textures.py` draws them from seeded spectral noise (numpy), so they are
the project's own (`Own`, nothing for the register) and a rerun gives the same files (`art/map/textures/`,
`tools/tests/test_map_textures.py`: every channel about 0.5 so it leaves the colour it multiplies as it is on the
average, tileable, deterministic). Each channel is a brightness the material multiplies the land cover's own colour by,
so the dressing's colours (`map_dressing.json`) stay what they are and the texture only adds grain:

* `T_MapGroundDetail` (512 square, tiles both ways): R a field's clods and the crop's rows (0.25 m apart), G grass and
  leaf litter, B hard ground's gravel on packed earth, A soft blotches for the macro variation.
* `T_MapGroundNormal`: a soil-and-grass relief.
* `T_MapRibbon` (1024 along, one tile 10 m, by 128 across, the ribbons' UVs): R asphalt (aggregate, patches,
  hairline cracks, broken edges), G a dirt track's two ruts, B a railway's ballast, sleepers every 0.6 m and the rails'
  heads, A water's ripples along the flow.

`tools/ue_make_map_materials.py` (run in the editor, or headless:
`UnrealEditor-Cmd.exe SAM3D.uproject -run=pythonscript -script=tools/ue_make_map_materials.py -unattended`) imports
them into `/Game/SAM3D/Map/Textures` (linear, as data) and builds two materials:

* `M_SimMapGround`: the colour from the land cover, either the vertices' (UV0 is east and north in km) or, with
  `UseCover` 1, a texture of the cover grid itself (`CoverTex`, one texel a 25 m cell, placed by `CoverRect`), times
  the detail texture's channel for the detail kind (the vertex colour's or the cover texture's alpha), sampled every
  `DetailTileM` (4 m) and again at 3.7 times that to break the repeat, faded to plain colour from 300 m to 2.3 km
  (`DetailFadeStartCm`, `DetailFadeLengthCm`), times the macro blotches every `MacroTileM` (900 m); the normal map at
  `NormalStrength`. Every value a game value.
* `M_SimMapRibbon`: `Colour` times the ribbon texture's `Channel` (a mask: one of R, G, B, A), `UScale`, `Roughness`.

The script also gives `M_SimMapVertexColor` (the procedural trees, masses and buildings, `FSimMapAssets`) the instanced
static mesh usage it lacked: without it the game drew them in the engine's default material.

`ASimMapActor` gives each ground tile `GroundMaterialFor` its level's cover grid (the map proper's and each detail
area's: a transient texture of the cells' colours, tinted browner up the hills as the vertices are, and their detail
kind in alpha), the far ground the vertices' colours with the detail kind from the country's land cover (a town hard
ground, forest and marsh grass); the map's strips, shoulders and banks and the country's ribbons and lakes
`RibbonMaterial` with their surface's channel (roads asphalt, tracks, shoulders, banks and pipelines dirt, railways the
railway's, water the ripples at roughness 0.1). Without the materials (a machine that has not run the script) every
part falls back to the flat and vertex colours it had before.

The haze near the ground is drawn as an exponential height fog on `ASimSkyWeatherActor`: of Koschmieder's extinction
for the day's visibility (the atmosphere's aerosol, R7's sky), `HeightFogShare` (0.3, a game value) is the fog's and
the rest stays the atmosphere's, so together they keep the day's visibility; its density thins upward over
`HeightFogScaleHeightKm` (1.2 km, as the aerosol). The engine's density units are taken as remembered from its source
(per 1000 cm) and are to be confirmed with `-SimMapShots`.

## On the map

The map (`/Game/Maps/KesmarkRange`, `data/maps/kesmark_range.json`) draws the district; a scenario plays on its ground
with `"terrain": {"type": "map", "map": "maps/kesmark_range.json"}`. The campaign's raids are written that way
(`USimAirCampaignSubsystem::WriteRaidScenario` sets `ScenarioFormat::map_file`) and fought in that level when it
exists. A raid run on the map from the command line:

```bash
MSYS_NO_PATHCONV=1 UnrealEditor.exe SAM3D.uproject /Game/Maps/KesmarkRange -game -SimScenario=scenarios/air_war_pact_dead.json -SimShots=<folder> -SimShotTimes=180,248,278,338 -SimTimeScale=6 -RenderOffscreen
```

(the sample raids in `data/scenarios/` are on flat ground; copies with the map's terrain were used for the first test,
18 October 2026: `unreal/SAM3D/Saved/MapTests/`).

### The first test on the map (18 October 2026)

Five sample raids (NATO strike, DEAD and decoys; the Pact's massed strike and DEAD) and one generated on the map were
played on `/Game/Maps/KesmarkRange` with the photographer: every aircraft drawn with its own model at its real size
(the chase shots: F-16A, A-10A, MiG-25RB, MiG-25BM, F-4E, BQM-74 class decoys), the battery's launchers as the 9A33, its
dummies, the TZM, fuel truck and PU-12M as their vehicle models. The NPC crews fought: in the decoy raid a 9M33 hit a
decoy at 485 s; in the Pact DEAD raid launch was permitted at 322 s; the generated NATO raid's crew searched in bursts
while its F-4Es passed 7.6 km out. What the test found, and what was done:

- **The battery stood in a wood.** In the decoy raid the player's Osa and launcher 22 stood inside a wood with a 17 m
  canopy (the campaign moves the battery without seeing the map). Raids written for the map now set the battery and
  its dummies on the nearest open ground (`docs/air_war/07_INTEGRATION.md`, "On the map").
- **The photographer looked into the wood.** The battery view now picks the first of eight sides (then higher) whose
  line of sight clears the map's woods and buildings, tested against the map's obstacle heights (the map's blocks have
  no collision).
- **A sphere floated over the battery** in every mission: the game mode's stand-in pawn, left behind when the director
  puts the player in the vehicle. The director now removes it. The photographer names anything drawn 7-30 m over the
  vehicle in the log, so a part placed outside it shows up.

Not yet: the player's own Osa is still the drivable vehicle's own boxes (hull, turret, antenna, animated by the sim),
not the 9A33 basic model the other launchers use; the sim's line of sight ignores the map's woods (`ObstacleHeightAt` is
there for E9).
