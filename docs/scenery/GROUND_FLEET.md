# Pannonia ground fleet · close inspection

The art worktree supplies 70 original scenic models for IDs in [basic_models.json](../../data/scenery/basic_models.json).
These include 28 tracked vehicles, 15 wheeled entries, 14 trucks, six guns, two standalone launchers, two standalone
radars, the dispatch motorcycle, command tent and mast. The railway pair, player interiors, crew and aircraft
are separate. No positions, game rules or simulation values change.

## Tracked and wheeled body revision

Open `out/Fleet/Carriers/index.html` and choose a catalogue ID. The arrows step through the 41 entries.
The first 33 have isolated Blender body renders, an adjustable overlay and full-asset Unreal pairs.
The final eight have finish comparisons only. Expand **Surface references and 3D previews** to see
the shared construction photos and links for each entry. The [source register](../SOURCES.md#carrier-body-and-finish-comparisons)
records the photographs, licences and 3D preview credits.

### Extent of the changes

* 27 tracked entries use individual profiles for the lower tub, deck, road wheels, storage, flaps and edge rails.
  Track sections follow the wheel envelope, with a flat lower run and shallow dips above. The wheels turn
  in the preview. The individual links remain static. Variants deliberately share some dimensions.
* Six wheeled bodies have separate arched guards, raised lower tubs, tapered cabins, roof lips and storage.
  The two-, three- and four-axle bodies retain the catalogue axle counts.
* Eight standalone props have rounded highlights, smoothing, oxidation and fade adjustments only.
  Their silhouettes have no new geometry study. The mounted equipment on the vehicles retains the existing designs.
* These are original game interpretations. Each entry uses an art profile in `tools/blender/carrier_bodies.py`.
  The profile numbers are visual estimates inside the game envelope. They are not real equipment measurements.

### Evidence and limitations

The 72 fitted views share five photographs. The two tracked views show cargo tractors. The other three
show small all-terrain vehicles. Two further earthmoving photographs guide the finish. None of these
constitute a set of period photographs for each vehicle. External 3D work was viewed through previews only.
The camera fit uses the lower body edge and wheel positions. The angle spans range from 50.1 to 72.3 degrees.
At a common width of 500 pixels, the median error at the selected landmarks is 8.4 pixels. The range is
4.7–37.0 pixels. All twelve head-on and profile ATV comparisons exceed 20 px and are flagged as loose fits.
A tight landmark fit does not establish the accuracy of the full body or its historical appearance.

The wheel test examines outer sidewall triangles against the static body in the neutral pose. Axle ends pass
through the centres of the wheels by design. Five pairs of variants exceed 96.5% mean silhouette overlap
across three projections. The full set has 678 animated nodes. The close-up gallery checks mesh loading,
material assignments and 140 distinct Unreal stills. It does not verify in-game animation or every LOD transition.
The capture used the prebuilt 5.8 editor with platform SDK setup skipped for this process. Existing Cesium,
GameFeatureData and Python toolset startup errors were present. The gallery audit passed.

### Reproduce the comparison

Run the generation and GLB export commands below with the keys in `PROFILES` and `FINISH`. Keep the
previous runtime meshes, audit.json and gallery frames with their frames.json under `out/Fleet/Carriers/Before`.
Capture and audit the new engine views before packaging. Put the credited photo files under the subfolders
listed in `tools/traces/carrier_sources.json` relative to the Carrier16 photo directory. The camera script
reads `tools/traces/carrier.json` and the catalogue. Its output stores the individual cameras and landmarks.

```text
blender -b --factory-startup --python-exit-code 1 -P tools/blender/carrier_clearance.py
python tools/carrier_cameras.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/carrier_views.py
python tools/carrier_comparison.py reference/photos
python tools/review_fleet.py
python tools/check_carriers.py
python tools/fleet_shapes.py
python tools/fleet_viewer.py
python tools/package_fleet.py
```


## Trailer, shelter and carrier bodies

Open `out/Fleet/Cabins/index.html` for 20 comparisons across nine entries. Choose **Trailers, shelters and carriers**
in the fleet gallery to isolate the batch. Each study links to the original photo, the relevant 3D model previews
and two Unreal before/after pairs. The Blender renders isolate the revised coachwork. The game views include the
existing mounted props. The static and animated exports retain those props. There are no changes to gameplay.

| Entries | Geometry covered | What the photos can establish |
| --- | --- | --- |
| son9_radar, son30_radar | Two barrel roofs, wheel spacing, storage and hatches | The same green generator and yellow wagon show the roof and corner treatment from opposite ends. |
| s125_radar, s75_radar | Flat and hipped cabins, louvers, side access and lower frame | The same wagon and generator guide proportions. Neither has the new roof profile. |
| prv11, p14 | Single room on skids and paired rooms with vestibule | The photographs guide the trim of one room. The steps, skids and second room are original. |
| bm21 | Bonnet, cab, steps, axles and lockers | Two cargo truck views constrain the cab and axles. The rear deck is an estimate. |
| pu12, pu12m | Lower hulls, two wheel layouts, cabs and storage | A civilian ATV and two rescue exercise views guide the body edge and wheel line. The glazing, width and deck layouts are original. |

The [reference register](../SOURCES.md#trailer-shelter-and-carrier-body-studies) lists seven distinct photographs
and five 3D previews. The previews include a generated carrier model used only for its outline. These comparisons
use analogues from different dates and do not establish historical accuracy. The dimensions follow the game
catalogue. The fitted camera positions span 68–121 degrees per entry. The side photographs of the carriers have
nearly collinear wheel centres. The solver adds a level-camera and side-view constraint for those two frames.
At a common 500 px width the landmark errors range from 7.4 to 28.8 px RMS. Five comparisons above 20 px are
labelled as loose fits. The photo crops can cut off drawbars or wheels. The fixed Unreal close-up of the single
room mostly shows its roof. Use the orbit viewer for lower angles.

Run the normal generation and export commands below for `son9_radar son30_radar s125_radar s75_radar prv11 p14 bm21 pu12 pu12m`.
Keep the original gallery frames, their frames.json and previous runtime meshes in `out/Fleet/Cabins/Before`.
Supply the credited photos under Cabin16, Service16 and CarStudy relative to the photo root.
After generating the new meshes, capturing the Unreal gallery and auditing the frames, run these checks.

```text
blender -b --factory-startup --python-exit-code 1 -P tools/blender/site_clearance.py
python tools/site_cameras.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/site_views.py
python tools/field_comparison.py reference/photos --site --sources
python tools/review_fleet.py
python tools/check_site.py
python tools/fleet_shapes.py
python tools/fleet_viewer.py
python tools/package_fleet.py
```

The tyre test checks the outer tread against the body in the rest pose. The gallery audit verifies the mesh name,
material and distinct captures. It does not validate runtime animation. The 5.8 capture completed with existing
Cesium, GameFeatureData and Python toolset startup errors. The 140 captures and all 70 material assignments passed.


## Pickup and truck body revision

Open `out/Fleet/Trucks/index.html` or choose **Pickup and truck bodies** in the main gallery.
These eight entries have revised road geometry. The 19 photo comparisons use 12 different photographs.
Cabs shared by different vehicles deliberately use the same photographic evidence. Compare the isolated
body with the source in Blender, then compare both whole-asset shots from the Unreal gallery.
The existing upper props are hidden in the photo comparison, and retained for the game. The study covers
the road bodies only. [Sources and rights](../SOURCES.md#road-body-study) include the later reference
photographs and third-party 3D previews. No outside mesh, texture or badge was imported.

| Road body | Photographs | Widest azimuth spread | Fit RMS at 500 pixels wide | Basis |
| --- | ---: | ---: | --- | --- |
| Long-bed pickup | 3 | 175° | 10.6, 10.1, 13.0 | Two views of one modified 1981 pickup and another front quarter. Original arches, wells, glass surrounds, lamps and ribbed bed. |
| Arched-roof van | 2 | 61° | 9.9, 10.7 | Separate wings and a tapered bonnet. Rear profiles differ in the photographs. |
| Sloped-roof van | 3 | 170° | 27.4, 4.8, 11.9 | Rear outline close at fitted points. Front bumper and wing projection differ sharply from the later example. |
| Flat-roof van | 3 | 114° | 6.1, 8.7, 7.6 | Side and cab angles. Flat service panels are estimated. |
| Drop-side carrier | 2 | 67° | 7.3, 8.6 | Short cab photo landmarks. Extended frame and spare are estimates. |
| Tractor and trailer | 2 | 51° | 9.4, 11.0 | Cab and front axle only. Separate trailer wheel group and frame. |
| Low-bed carrier | 2 | 67° | 7.5, 8.3 | Lowered cab. The underbody and deck dimensions are estimates. |
| Utility flatbed | 2 | 65° | 9.1, 11.9 | Cargo cab with original flat deck and rails. |

The fits report in-sample residuals. They do not independently measure likeness. The cameras use the
coordinate convention documented below. The pickup uses a 2.810 m wheelbase, with height, arches and trim
estimated from different examples. It has less lift than the beige reference. Windows are reflective
surfaces. The flatbed photos give little evidence for the rear decks. These remain works in progress.

### Rebuild the road study

Use the normal generation commands below with a selection of `technical p15 p18 p19 tzm_9t217 s75_transloader s125_transloader kub_transloader`.
Preserve the previous gallery PNGs, frames.json and the eight earlier runtime meshes in `out/Fleet/Trucks/Before`.
Capture and audit the new Unreal gallery before packaging. Supply a photo root with the numbered files listed
in `tools/traces/road_sources.json` under Truck16, plus the shared Service16 and CarStudy folders.

```powershell
blender -b --factory-startup --python-exit-code 1 -P tools/blender/road_clearance.py
python tools/road_cameras.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/road_views.py
python tools/field_comparison.py $photos --road
python tools/review_fleet.py
python tools/check_road.py
python tools/fleet_shapes.py
python tools/fleet_viewer.py
python tools/package_fleet.py
```

The clearance check intersects the outer tyre triangles with stationary body triangles at the neutral pose.
It excludes the axle and wheel centre. It does not test suspension travel, steering or other poses.
The animated previews close after five seconds. Unreal verification here covers stills, asset loading and
the material. The new trailer wheel groups are Blender and GLB preview animation.

## Transport and scenery revision

Open `out/Fleet/Field/index.html` for 18 comparisons of eight models and the [photo and 3D reference credits](../SOURCES.md#transport-and-field-scenery-references).
Select an asset, then use **Overlay** to inspect the camera match. Each section includes an Unreal overview
and a close-up taken before and after the revision. The old and new shapes use the same gallery routine.
The camera framing can change slightly with the bounds of the model.

| Scene | Geometry changes | Landmark RMS at 500 px width | Main uncertainty |
| --- | --- | --- | --- |
| Workshop | Three-axle chassis, rounded cab, shoulder glazing, separate end panels | 8.7, 7.3, 7.6 | The three photographed bodies differ in length and accessories. |
| Spares | Rounded roof van with locker doors and a separate subframe | 8.5, 11.5 | The photos constrain the cab and frame. The body relies on secondary 3D references. |
| Pontoon carrier | Folded ribbed deck halves, long bonnet, wide chassis | 12.4, 18.3 | Largest residual on the front view. That photo shows a cargo bed. |
| Heavy tractor | Raised cab, split screen, long wings and a covered short bed | 9.3, 11.5 | The two photos show different bodies. Track geometry remains approximate. |
| Tanker | Three axles, oval shell, straps, side lockers and ladder | 7.4, 3.9 | Two-axle water truck used as a visual analogue. |
| Generator | Bowed roof, drawbar, stowage rack and louvred service doors | 10.0, 4.3, 2.0 | Three photos span only 11.8 degrees of fitted azimuth. The smallest reference covers about 110 pixels. |
| Shelter | Slanted canvas walls, scalloped fly, shutter rolls and doorway | Manual, 11.4 | The 1986 front and 1981 oblique views show related shelters. The entrance has no walkable interior. |
| Broadcast mast | Three-sided lattice, ladder, guy lines and moving pennant | Both manual | Original scenery based on two different radio towers. |

These are estimated scenery dimensions. The fitted camera uses selected landmarks, with no independent accuracy
estimate. Some photographs show preserved examples or related vehicles. Only the workshop truck was checked
against a locally opened third-party cargo mesh. Other 3D references were public previews. No external meshes or
textures enter the generated scenes. The generator and tractor have the weakest secondary 3D references.

To reproduce the study, preserve the preceding `Detail/frames.json`, gallery PNGs and eight previous runtime meshes
under `out/Fleet/Field/Before` before replacing them. Generate the new scenes and Unreal stills as below.
Pass the private photo root with `Service16` and `CarStudy` subdirectories to the board builder.
The numbered Commons previews correspond to `tools/traces/field_sources.json`.

```powershell
python tools/field_cameras.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/field_views.py
python tools/field_comparison.py $photos
python tools/review_fleet.py
python tools/fleet_viewer.py
python tools/check_field.py
python tools/package_fleet.py
```

The field checks verify the paired screenshots differ, the camera residuals reproduce, the runtime meshes changed,
and rolling axles have left and right wheel pivots. The shell test checks winding. Neither check detects every
intersection. The new Blender and GLB clips have 46 animated groups. Unreal verification covers material and mesh
loading in the gallery and the stills. The new preview clips run in Blender, GLB and the orbit viewer.

## Earlier transport review

Open `out/Fleet/Study/index.html` for previous mesh, photo and rebuilt mesh at each of ten fitted cameras.
The comparison uses the same lens and pose for both meshes. Select **Overlay** and vary opacity to check
the relationship to the photograph. In the main gallery, **Multi-angle studies** shows all 62 entries with geometry studies.
**Finish only** lists the eight other bodies. The finish filter tracks the separate material study.
The [geometry source register](../SOURCES.md#pannonia-transport-geometry-studies) records photos, licences,
period limitations, third-party preview links and scale sources.

| Asset | Rebuilt forms | Fit RMS in pixels at 500 px | Remaining issues |
| --- | --- | --- | --- |
| UAZ | Body sides and wheel openings, folded bonnet, door apertures, cabin, canvas and offset spare | 8.6, 6.1, 8.1, 15.3 | Front photo has the largest perspective discrepancy. Glass is opaque. |
| Dispatch motorcycle | Frame, open spokes, mudguards, tank, seat, rack and engine castings | 6.3, 12.5 | Rear hub alignment and accessory trim vary. No sidecar. |
| Cargo truck | Six-wheel stance, four-pane screen, rounded cab, swept wings, pressed bed and canvas | 8.5, 11.5 | The comparison trucks have different bodies. Bonnet and cloth are estimates. |
| Airfield tanker | Two-axle chassis with rear duals, curved glazing, oval tank and rear enclosure | 4.5, 7.9 | Water truck photographs check the cab. Tank shape follows a separate archive image. |

The fitted camera uses 3D landmarks in millimetres, forward +X, left +Y, height +Z, and manual 2D picks in
the native 500-pixel previews. The lens search assumes square pixels, no distortion and a centred optical axis.
The front tanker view reached the high focal bound. The RMS is a training residual for those points, with
no held-out error estimate. It cannot measure the quality of the rest of the surface. The poses are approximate.
Neither real-world photogrammetry nor historical sign-off is claimed.

Every model has seven fixed WebGL cameras in the orbit viewer. **Clay** suppresses paint and
**Silhouette** isolates the outline. The internal duplicate check projects the actual highest-detail
triangles from three axes, preserving aspect ratio, to 321 × 321 masks. At a review threshold of 96.5%
mean intersection over union, 10 entries form five pairs. This includes deliberate variants. A unique silhouette
does not demonstrate a correct shape.

The utility body lives in `tools/blender/uaz469_model.py` with profile data in `uaz469_trace.py`.
`service_bodies.py` supplies three independent bodies. The code preserves the finish maps and animation
format. There are now 678 animated nodes in the gallery. The two-axle tanker has four wheel groups
including paired rear tyres. The checks cover 16 rotating nodes across the four revised scenes.

### Reproduce the photo board

Keep the previous revision's four Blender files under `out/Fleet/Old` before rebuilding. Run the standard
fleet build and capture the gallery first. Supply the uncommitted photograph root as the argument below.
It contains the 1983 frame in `Fleet16/archive0.jpg` and the other Commons previews in `CarStudy`, named
as in `tools/traces/{uaz469,transport,tanker}.json`. The views use the normalized reference dimensions
stored in those files. NumPy, OpenCV and Blender are required.

```powershell
python tools/blender/uaz469_trace.py
python tools/utility_cameras.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/utility_views.py
python tools/check_transport.py
python tools/fleet_shapes.py
python tools/utility_comparison.py reference/photos
python tools/review_fleet.py
python tools/package_fleet.py
```

Keep both the source images and the generated board out of version control. The board embeds the
Commons photo previews with credit, and links to the game screenshots and animated assets in the extracted folder.
The archive is `out/Pannonia-Carriers.zip`. Earlier archives are snapshots of the older shapes.

## Review the models

Open `out/Fleet/index.html` in a browser. **Compare** reveals the old and new stills, if the first pass is
available under `Original/`. **Explore in 3D** loads a local WebGL 2 preview generated from each animated GLB.
Drag to orbit, Shift-drag to pan, and use the wheel or +/− controls to zoom. Scrub the timeline or press Play.
The light control moves the key light around the vehicle. The viewer needs no network access. The archive links
on the cards do require an internet connection. Extract the entire ZIP together before opening the index.

The engine views show the actual Unreal meshes and material. Blender uses a separate studio setup. The
browser and Blender apply the weathered coat and normal maps over the vertex paint. Lighting and roughness
response differ across renderers. The Unreal captures are the review source for the game.

## Earlier finish study and limitations

The [reference list](../SOURCES.md#pannonia-ground-fleet-photo-register) and
[per-model assignments](fleet_photos.json) distinguish two levels of visual evidence.
Nine models have a reference in the same family, sometimes a different variant. The remaining 61 use
period examples of comparable material or wear. The set spans 1974–1985. Later scenes guide the treatment
of steel, cloth and rubber only. They cannot establish equipment availability in an earlier year.
The record for each model lists a specific cue per image. Black-and-white images support shapes and contrasts.

These are artistic interpretations. The earlier finish study did not include fitted photo cameras, exact
liveries or independent historical validation. Most dimensions remain estimates from the game catalogue.
Similar models share body families. In particular, the roof shapes and wheeled cabs remain simplified,
windows are opaque reflective surfaces, and the weathering uses shared tiling maps. Numbers are fictional.
The local ZiL archive was opened for visual study only. No third-party geometry or photo textures are included.

## Geometry and finish

* Rolled lips, hatch hardware, glazing seals, mud flaps, dished rims, sidewall rings, tread blocks, cargo bundles,
  tent seams, canvas sag and braces add shape at close range. Detail varies by body family.
* Each high-detail mesh gets short-range ambient occlusion at the neutral pose. Twelve rays sample a hemisphere
  at each corner. The vertex paint also carries road dirt, panel variation and selected camouflage colours.
  The shading baked into moving parts follows the parts through the preview animation.
* Three original seamless 1024² textures describe the enamel, surface normal and packed wear, roughness and
  metal response. Panel-space UVs use a metre-scale projection with varying phase and scale to break repetition.
  Unreal reads height and surface class from UV1 to vary the splash line, glass, rubber, exposed edges and canvas.
* The three mesh levels share the PNM2 loader. The first level contains 3,230,608 triangles summed across
  all 70 assets, followed by 752,490 and 252,242. These figures sum the entire catalogue.
* Blender and GLB use rigid nodes. Frames 1–120 play at 24 fps. Frame 121 closes the loop. Wheels turn in
  place and individual track links remain fixed. Five existing scenery rotations run in Unreal.
  The other clips are visual previews and do not drive simulation systems.

## Rebuild

Use Blender 5.2, Python with NumPy and Pillow, and Unreal 5.8. Run from the art checkout.
The tools overwrite the generated files of matching IDs. Append `-- t55 ural_truck` to Blender commands
that take a model selection. Omit the selection to regenerate all. Omit `-- --defer` on the first Blender
command to save and render in one pass, then skip render_fleet.py.

```powershell
python tools/fleet_finish.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/pannonia_fleet.py -- --defer
blender -b --factory-startup --python-exit-code 1 -P tools/blender/check_fleet.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/fleet_shells.py
blender -b --factory-startup --python-exit-code 1 -P tools/blender/render_fleet.py
python tools/review_fleet.py
python tools/fleet_viewer.py
python tools/review_fleet.py
```

The initial review writes the audit consumed by the viewer builder. The final review links its files.
The checks cover orientation, indices, ground contact, level ordering, texture channels, duration, quaternions
and loop closure. They cannot certify photographic likeness or catch every collision.

## Unreal verification

Build SAM3DEditor. Generate the four assets in `/Game/Fleet` with the Python commandlet if absent or
after changing texture data. The runtime path is `build/placement/runtime/fleet_<id>.mesh`, plus five
`_turn.mesh` files. The first available registered art still takes precedence. Missing meshes fall back
to the old shapes, a missing material to the map colour shader. Restart after changes to clear the runtime cache.

```powershell
$project = (Resolve-Path unreal/SAM3D/SAM3D.uproject).Path
$material = (Resolve-Path tools/ue_fleet_finish.py).Path
UnrealEditor-Cmd.exe $project -run=pythonscript "-script=$material" -unattended -AllowCommandletRendering
$shots = (New-Item -ItemType Directory -Force out/Fleet/Detail).FullName
UnrealEditor-Cmd.exe $project /Game/Maps/OsaPractice -game "-SimModelGallery=$shots" -FleetReview -RenderOffscreen -ForceRes -ResX=1600 -ResY=900 -unattended -nosound
python tools/audit_fleet_frames.py
python tools/review_fleet.py
python tools/package_fleet.py
```

The packaging command requires all 70 first-pass PNGs in `out/Fleet/Original` for the comparison slider.
The gallery logs each model ID with the mesh, material and first frame index. The second image is a fixed-offset
closer view. Narrow subjects may occupy little of that crop. The audit uses the last SAM3D.log by default
or accepts a saved log path. It rejects missing, duplicated or low-variance frames and unexpected materials.
Keep the normal gallery command free of `-FleetReview` to capture its usual rows instead.
