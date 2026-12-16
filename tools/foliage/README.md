# Pannonia vegetation

The [look target](../../docs/scenery/LOOK_TARGET.md) calls for rolling wooded slopes with layered edges, recognisable trees, dense ground cover, crops with depth and a consistent palette from foot to aerial height. The calendar and the parcel plan still describe Pannonia in 1985. The reference images inform the light and the layering. All new meshes and textures are generated from code.

## Follow a plant from the map to the screen

- The map's existing stands, field boundaries, banks, gardens and street trees supply each host's location, species, size and rotation. Buildings and access drives keep their exclusion areas. This pass changes the presentation of the sites, without changing terrain height, tree obstacles or physical collision.
- [vegetation.hpp](../../simcore/include/simcore/scenery/vegetation.hpp) makes 37 woody models. Each of the 14 species has two mature silhouettes. Each of the nine tree species has a separate young form. Trunks, roots, forks and leaf sprays follow the species profile. A place selects one stable variant. Seasonal colour changes affect the leaves and spare the bark.
- Grass, seed heads, dry stems, reeds, wheat, maize, sunflowers, stubble, herbs, ferns and litter use 21 base models plus three flowering sunflower forms between days 157 and 209. [Recipes](../../data/scenery/recipes) control the scatter. Understorey follows the forest margin. Crop rows follow the parcel and scale with the dated stand. The recipe counts are art estimates per group of plants. The original soil clod remains in use. The standing crop surface now shares the row colour calendar. Unreal builds up to twelve 4 km tiles concurrently from read-only data, registers each nonempty tile separately, and culls the crop geometry beyond 12 km. The field pattern remains on the terrain.
- [SimVegetation.h](../../unreal/SAM3D/Source/SAM3D/Private/SimVegetation.h) builds each model once per session. Trees use hierarchical instances and four levels of detail. The nearest models are under 3,400 triangles, the last silhouettes at most ten. Ground plants use spatially limited instances and three levels, under 730 triangles at the nearest and at most 64 at the farthest. These are per model budgets. Tiny details disappear earlier than the sward. Near foliage moves in the vertex shader while the shadow cache stays static.
- `-SimLegacyPlants` switches to the previous registered meshes and fallback renderer. It keeps the current recipes and ground shader. A true before run needs the earlier build, data and material together.

## Rebuild and compare

The Rava bank plot used to point along the centre of the river. It now takes a sheltered, reed-bearing section of the rendered bank close to the anchor and uses the height of the visible margin for the eye. All three p14 views are separate from the 17 matched sites in the original report. Later pairs with the same bank anchor include p14.

The editor helper clears the generated atlas’s machine-specific reimport history. Regenerate from the Python recipe when revising the leaves. The crown, sward and standing crop materials and spray texture are versioned in `/Game/SAM3D/Map`. The local generated ground package still needs a refresh. With the editor closed, use the existing map and ground setup from [Pannonia runtime](../../docs/scenery/PANNONIA_RUNTIME.md). Run these commands in PowerShell from the repository root. Set `UE_ROOT` to the Unreal 5.8 installation folder.

```powershell
$project = (Resolve-Path unreal/SAM3D/SAM3D.uproject).Path
$cmd = Join-Path $env:UE_ROOT 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
& "$env:UE_ROOT/Engine/Build/BatchFiles/Build.bat" SAM3DEditor Win64 Development "-Project=$project" -WaitMutex
$env:SAM3D_GROUND_SHADER_ONLY = '1'
try {
    & $cmd $project -run=pythonscript "-script=$((Resolve-Path tools/ue_build_ground_material.py).Path)" -unattended -nullrhi -NoLiveCoding
} finally {
    Remove-Item Env:SAM3D_GROUND_SHADER_ONLY
}
```

Look for `GROUND: refreshed vegetation shader`. This updates the custom ground expression in place and keeps the existing arrays and instance. To regenerate the tree assets after changing the generator, first run `python -B tools/foliage/atlas.py` with Pillow available. Then run the same Python commandlet with `tools/foliage/material.py` as the script, without the ground environment variable. Rebuild the distant crop material the same way with `tools/ue_build_crop_material.py`.

### Matched views

After preparing each build, run this block once with a new output name. Keep the same engine settings, window size, weather, map and time for both passes. The stock October scenario uses day 288. For the June study change `$run` to `june`. This changes the render calendar to day 171 only for the offscreen study. The game clock stays on the scenario date.

```powershell
$run = 'pasture'
$plots = 'p24_tall_grass,p06_pasture_bushes,p20_brook_alders,p11_forest_edge,p21_wood_inside,p08_black_locust,p09_poplar_plantation,p19_slope_wood_edge,p25_scrubby_hillside,p05_wheat_stubble,p03_standing_maize,p04_standing_sunflower,p23_sunken_lane,p14_river_bank,p22_village_pond,p18_slope_field_edge,p13_road_verge,p15_town_yard'
$extra = @()
if ($run -eq 'june') {
    $plots = 'summer_wheat,summer_maize,summer_sunflower'
    $extra = @('-SimSummerPlots')
}
$folder = New-Item -ItemType Directory -Path "out/foliage/$run"
$editor = Join-Path $env:UE_ROOT 'Engine/Binaries/Win64/UnrealEditor.exe'
$argsForStudy = @($project,'/Game/Maps/KesmarkRange','-game','-RenderOffscreen',
    '-SimScenario=scenarios/kesmark_range_test.json',"-SimMapShots=$($folder.FullName)",
    '-SimShotSet=plots',"-SimPlots=$plots",'-SimTime=hour','-SimHour=14.3','-SimCloudCoverage=-1',
    '-unattended','-NoSound','-NoSplash','-ResX=1280','-ResY=720','-windowed','-NoLiveCoding') + $extra
Start-Process -FilePath $editor -ArgumentList $argsForStudy -WindowStyle Hidden -Wait
```

Use the original checkout for the initial October capture and the revised build for the other two runs. With the original images in `out/foliage/base`, run `python -B tools/foliage/review.py pasture --summer june` and open `out/Pannonia-Foliage.html`. Omit the summer option for the October comparison alone. Keep the relative image directories beside the report. The report checks names, PNG dimensions, sample counts and timing records before writing. The adjoining CSV records each pair and the difference in milliseconds. The gallery reads the dated study and the three corrected Rava images from the same relative directories.

### Moving camera and wind

Set the run name to `meadow` and use these extra arguments in the October capture above. The first switch accepts a subset of the enabled plots. A second switch repeats the grass and forest edge eye views a few seconds apart.

```powershell
$extra = @('-SimTravelFirst=p03_standing_maize,p11_forest_edge,p24_tall_grass,p25_scrubby_hillside','-SimBreezePair')
```

Use `-SimFoliageTravel` alone in place of those two switches to measure the enabled eye plots and exit without taking pictures. The motion test uses the live plot resolver once, excludes the initial wait and camera cuts, then records ten seconds per route. The first three paths cover 120 m at 1.75 m above the ground. The p25 path covers 240 m, descending from 45 m to 8 m. Camera speed is based on wall time. The moving benchmark skips the normal screenshot loop and writes each buffered CSV between routes.

Each row carries the last completed plant upload. The upload number increments on the game thread when the ring is replaced. The scatter time measures background work and the swap time measures the synchronous update. Count each upload once. A tick on the trace indicates the first sample reporting a new upload. Render and GPU work can lag a game frame.

Keep the original and revised travel CSVs under `out/grove/before` and `out/grove/final`. The first vegetation revision supplies the baseline images in `out/foliage/pasture`. Build the new report alongside the older one.

```powershell
New-Item -ItemType Directory -Force out/grove/final
Copy-Item out/foliage/meadow/*.csv -Destination out/grove/final
python -B tools/foliage/review.py meadow --original pasture --name Pannonia-Valley --include-bank --motion before final --breeze --busy-baseline
```

Omit `--busy-baseline` for new comparisons with isolated runs. Use `--include-bank` only when the two builds use the same p14 anchor. Keep the original PNGs and subdirectories beside the HTML for local viewing.

### Placement survey

In a Visual Studio developer shell with the current assignments in `build/placement`, run the following.

```powershell
New-Item -ItemType Directory -Force build/foliage
cl /bigobj /O2 /W4 /WX /EHsc /std:c++17 /Isimcore/include /Fobuild/foliage/survey.obj /Febuild/foliage/survey.exe tools/foliage/survey.cpp
build/foliage/survey.exe kesmark_range kesmark_dombas kesmark_south kesmark_rava_dam
```

These four maps overlap. Each row reports one complete map after the first district woodland fix. See the later road study for the revised counts. The total includes all 14 species, young trees, shrubs, gardens, street trees and the additional woodland layer after parcel exclusions. The last column includes woods across the entire loaded map, including outlying town grids. It counts instances available for rendering at their locations.

| District | Woody hosts | Young trees | Shrubs | Street and garden hosts | Additional woodland |
| --- | ---: | ---: | ---: | ---: | ---: |
| Kesmark | 1,745,078 | 118,271 | 385,839 | 131,281 | 119,731 |
| Dombas | 1,804,262 | 124,587 | 392,454 | 131,491 | 168,349 |
| Lenta valley | 1,882,322 | 132,730 | 402,393 | 132,306 | 247,646 |
| Rava gorge | 2,115,321 | 158,068 | 429,962 | 134,082 | 467,430 |

## Evidence from 16 December 2026

The Win64 Development editor built in Unreal 5.8. The focused MSVC build used C++17, /W4 and /WX. All 81 tests passed across the scenery, placement rules, ground, crop calendar and camera suites. Those checks include bounds, unit normals, valid and nondegenerate triangles, UV alignment, decreasing triangle counts, all three summer sites and a dry p14 eye. The four districts above were checked in native code. Only Kesmark was rendered for this comparison.

### Matched October runs

The reference run used the previous map build at `a82f621`. Each run collected 18 sites at three heights using the same 1280 × 720 settings on a Ryzen 5 3600 and RTX 3060 Ti. The table gives the median of 17 per-view means at each height, in milliseconds. Times overlap and cannot be added. Results include the rest of the scene. There is no estimate of driving performance or a packaged game frame rate here.

| Height | GPU | Render thread | Game thread |
| --- | ---: | ---: | ---: |
| Eye | 13.89 → 9.14 | 19.58 → 11.54 | 13.19 → 10.54 |
| Low | 12.38 → 8.48 | 19.68 → 9.88 | 13.90 → 10.77 |
| High | 10.71 → 8.20 | 18.72 → 10.34 | 13.34 → 10.44 |
| All 51 | 12.40 → 8.60 | 19.41 → 10.46 | 13.34 → 10.59 |

After splitting the crop surface into bounded tiles the original October 500,194 triangles occupied 146 nonempty components instead of 589 sections of a single component. The first tiled run took 2.28 seconds to build those meshes against 2.93 seconds in the preceding build.

The first tiled run (`release`) measured 8.61 ms median GPU and 10.49 ms render thread. The high view of p24 was slower than the original, at 12.68 ms GPU and 30.56 ms render. Its square pasture patches also exposed a field colour being assigned across the grass. The final pass (`pasture`) blends the natural cover weights before the field lookup takes over. In the full repeat, p24 high measured 8.20 ms GPU and 9.89 ms render. The two timings do not isolate the cause of the spike. Keep both in the CSV with `--previous release`. Some angular edges remain in distant farmland.

In the repeat, all 51 matched views were faster on each measure than in the original. Each camera sampled 37–96 frames originally and 115–146 in the repeat. The median number of draws in the GPU profiler's graphics frame fell from 2,476 to 890. The crop mesh build took 2.34 seconds in the repeat.

### June crop study

Nine June captures compare two iterations of the new models, before and after tiling, refining the leaves and adding the flowering form. Both iterations used day 171. They precede the final October pasture edge adjustment. All 5,519,670 standing crop triangles were retained. The build changed from 2,610 sections in 30.35 seconds to 279 independently culled tiles in 23.87 seconds. The full crop build is still a substantial startup cost.

| Median across nine views | Earlier iteration | Tiled iteration |
| --- | ---: | ---: |
| GPU | 16.51 ms | 8.37 ms |
| Render thread | 31.39 ms | 10.93 ms |
| Game thread | 11.64 ms | 11.03 ms |

### Diagnostics

Both material scripts logged successful asset saves. The editor commandlets still returned project-level errors about the unrelated missing `GameFeatureData` asset manager rule. The offscreen editor also logged existing experimental Python toolset errors. The captures used the saved assets and no Pannonia shader compile failure was observed. The earlier builds reported a virtual shadow map queue overflow during startup. The last two October runs and the tiled June run logged no such overflow.

## First December follow-up

The October comparison above records the first pass. The follow-up uses that revision as its reference.

- The middle crown uses crossed sprays, branch forks and shaded interior foliage. The last two levels use overlapping banks of leaves and a sloping top. The last level retains the ten-triangle cap. Tests check nonzero projected area along all three axes before masking. The atlas keeps small gaps between leaf clusters.
- The masked crown uses Unreal's two-sided foliage lighting. Only leaves transmit light. The near breeze moves leaf tips and bends the live ground cover according to squared height. Wood, roots, straw and litter remain anchored. Motion fades out by 65 m on crowns and 32 m on ground plants. Instance components disable the vertex offset beyond 70 m and 36 m respectively. Cached tree shadows stay still. This first breeze was art-directed. The next pass connects it to the weather.
- Shorter blades at the base of a tuft, wider tall grass, earth-coloured clods and broken furrows help at eye height. The terrain shader blends a shared grassy margin across parcel edges. Ground detail fades by screen footprint. A standing crop uses its existing row coordinates with filtered furrows, paired wheel lines, and varying crop colour and vigour. Its 225 m UV wrap now also tiles the colour noise. The individual crop radius is 70 m, leaving 16 m for the ring to move after the surface finishes fading in at 54 m. The material blends from 41 to 54 m using the larger of horizontal distance and 74% of slant distance. The upper bound keeps the surface closed when viewed from high above.
- Where the raster terrain lies low below a raised riverbank, the dry slope can extend up to 7.5 m. This needs clearance from transport strips and other channels. Narrow streams, protected bridge sections, still water and regional ribbons keep their profiles. The wet edge and bench are unchanged. Procedural reeds and grasses use the same four sloping triangles per bank segment, with denser grass towards the landward foot of a levee.
- The renderer uploads packed tint data for an entire plant kind in one operation. The moving benchmark samples the last completed upload without synchronising with the scatter worker.

### Follow-up checks

The Win64 Unreal 5.8 development editor built successfully. The strict C++17 header check and 82 focused scenery tests passed. The eight matching clutter cases also passed after adjusting the crop transition. The same project-level asset manager and experimental Python diagnostics described above are still present. Each material script logged its save before the editor commandlet returned the two asset manager errors.

The 1280 × 720 offscreen test follows four Kesmark plots. The reference travel run included concurrent CPU tests. The first revised trial had 41 intervals above 33.3 ms, 40 on p25, including slow frames between uploads. The first isolated repeat recorded no such interval in 3,341 frames. The later crop material and radius change required another run. These short samples cannot rule out longer streaming stalls.

The final October run measured 3,505 frames over 40 seconds, including 35 plant uploads. The pooled median was 11.36 ms and the 95th and 99th percentiles were 12.88 and 13.81 ms. Median synchronous upload time was 2.71 ms. No frame exceeded 33.3 ms. This run measures frame intervals during movement. The separate fixed views report average thread times while the screenshot tool is active.

| Route | Frames | Median interval | 95th percentile | Worst frame | Median GPU | Median swap |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Maize | 914 | 10.91 ms | 12.05 ms | 13.51 ms | 9.14 ms | 3.62 ms |
| Wood edge | 815 | 12.20 ms | 13.65 ms | 17.16 ms | 10.55 ms | 2.14 ms |
| Tall grass | 875 | 11.41 ms | 12.54 ms | 13.29 ms | 9.44 ms | 3.90 ms |
| Scrubby slope | 901 | 11.09 ms | 12.56 ms | 18.58 ms | 9.46 ms | 2.43 ms |

Across the 54 matched views (18 sites at three heights), median GPU time rose from 8.64 to 8.90 ms and render-thread time from 10.48 to 11.44 ms. Median game-thread time changed from 10.59 to 10.42 ms. The revised study sampled 98 to 142 frames per view. The four short motion tests and the stills cover this district on day 288 at 1280 × 720. The June data earlier in this document predates the new materials.

The two repeat frames show moving grass at p24 and changing sprays at p11. Compare the still furrows below the trees with the canopy above. The pictures also contain temporal antialiasing and sky changes. The final log records all four travel routes and 56 captures, with no Pannonia material compile failures or virtual shadow map overflow.

## Weather, ground cover and district woods

The old follow-up above records the first moving comparison. The weather pass used the same cameras and day 288, with `meadow` as its baseline and `timber` as the revised build.

- The grass base uses a jittered lattice. Flowers and dry seed heads keep their clusters. The test at the meadow found 7 of 3,600 ground samples outside the estimated footprint of the short blades. This checks spacing. Screen coverage also depends on the gaps between blades.
- A litter cluster now contains curled leaves, raised midribs and broken twigs. The renderer aligns it with the slope. Fern and litter colours change in patches over mottled ground. Ploughed clods gather in uneven groups. Drilled fields have a thinner scattering.
- Beyond the individual plants, crop shading follows the rows, tramlines and patches of flattened growth. A filtered height signal changes the surface normal. Larger changes in colour follow world position across the UV wrap. This is relief in the material. The distant mesh still has a flat upper contour between terrain samples.
- Each world has one dynamic crown material and one ground plant material. The map actor reads air velocity at 10 m and 1.5 m from the scenario weather. Wind uses Unreal X north and Y east. The simulation supplies the direction the air travels. The actor sends changes to the materials twice a second at most. Leaf tips and stems respond to gusts along that direction. Roots and litter stay fixed. The two levels share the scenario wind profile across the map. Trees do not generate individual wind shadows.
- A district can contain woods made of 400 m blocks. Previously these had edge trees and an empty interior when the terrain shader replaced the distant canopy. The new near layer uses a nominal spacing of 18 m for those blocks and keeps the existing 12 m core lattice. The same species, age, sapling and understorey rules apply to both. Height is capped in hollows. The overlap test includes partial blocks, then tests every plant against the actual area, road and water bounds. Building and driveway exclusions apply before rendering.
- The additional layer has its own instance list so its size cannot consume the garden allocation. Unreal shares the existing species instances, LODs and 2.5 km upper culling distance for woodland interiors. Generation and instance storage still cost time and memory at load. Culling applies to drawing.

### Repeat the district checks

Use the editor, project and ground preparation above. Create the Kesmark `timber` run with the same moving camera switches as `meadow`. Keep the two sets of PNGs, timings and travel CSVs. These commands prepare separate review scenarios under the ignored build directory, leaving the game scenarios intact. Each one changes the map and weather only. Use fresh output folders for the district runs and save the log before opening the next map.

```powershell
python -B tools/foliage/districts.py
New-Item -ItemType Directory -Force build/grove | Out-Null
foreach ($study in (Get-Content build/understory/runs.json -Raw | ConvertFrom-Json)) {
    $outdir = New-Item -ItemType Directory -Path ("out/foliage/wood-"+$study.key)
    $argsForDistrict = @($project,'/Game/Maps/KesmarkRange','-game','-RenderOffscreen',
        "-SimMapShots=$($outdir.FullName)",'-SimTime=hour','-SimHour=14.3','-SimCloudCoverage=-1',
        '-unattended','-NoSound','-NoSplash','-ResX=1280','-ResY=720','-windowed','-NoLiveCoding') + $study.args
    Start-Process -FilePath $editor -ArgumentList $argsForDistrict -WindowStyle Hidden -Wait
    Copy-Item unreal/SAM3D/Saved/Logs/SAM3D.log -Destination ("build/grove/wood-"+$study.key+"-game.log")
}
python -B tools/foliage/districts.py --audit
New-Item -ItemType Directory -Force out/grove/final,out/grove/timber | Out-Null
Copy-Item out/foliage/meadow/*.csv -Destination out/grove/final
Copy-Item out/foliage/timber/*.csv -Destination out/grove/timber
python -B tools/foliage/review.py timber --original meadow --name Pannonia-Woodland --include-bank --motion final timber --breeze --districts
```

The report can also include a repeat of the four routes without still images. Use a new output folder under `out/grove/timber-repeat`. Pass the four route IDs as `-SimPlots` with `-SimFoliageTravel` and the same time and resolution. Add `--motion-repeat timber-repeat` to the report command. This preserves the first four traces and shows the repeat beside them.

The two optional plot switches `-SimPlotEastKm` and `-SimPlotNorthKm` change the origin for the habitat search. Every request still uses the live map. The audit checks the map ID, completed shots, stale placements, wind components and target coordinates. Only local targets are shown. For a before view of the forest edge, keep its PNGs, timings and audited `review.json` from the earlier run under `wood-<key>-open` beside `wood-<key>`. The report requires the same district, weather and target coordinates before linking it.

### Results on 16 December 2026

The Unreal 5.8 Win64 Development build, standalone C++17 header check and all 83 focused tests passed. The current material generators saved their assets. The editor still reports the earlier project-level GameFeatureData and experimental Python toolset errors. All four game logs show zero stale placements. No material compilation failures, failed ensures or virtual shadow map overflows were recorded in these four captures.

The table gives the median of the per-camera averages at 1280 × 720. The times for different threads overlap. Dressing includes generating the trees and the land cover. The editor also builds ground meshes, roads and the rest of the scene. Full startup takes much longer. The district scenarios overlap and differ in weather and visible scenery, so their times do not isolate the cost of trees.

| Map | Local views | Wind at 10 m / 1.5 m | Dressing | GPU | Game thread | Render thread |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Kesmark | 54 | 5 / 2.94 m/s | 5.10 s | 9.00 ms | 10.99 ms | 11.81 ms |
| Dombas | 12 | 3 / 1.77 m/s | 3.45 s | 8.44 ms | 10.49 ms | 9.80 ms |
| Lenta valley | 12 | 2 / 1.18 m/s | 3.42 s | 8.55 ms | 10.50 ms | 10.01 ms |
| Rava gorge | 12 | 8 / 4.70 m/s | 3.70 s | 8.64 ms | 10.22 ms | 10.16 ms |

The Kesmark comparison sampled 80–142 frames per revised view. Its previous medians were 8.90 ms GPU, 10.42 ms game and 11.44 ms render. Each other district supplied local maize, forest edge, woodland interior and tall grass at three heights. The pasture bush and scrub thicket searches returned locations in the core map and were excluded. The forest edge at Dombas now has visible trees at the same target where the first capture showed an empty field. A district's interior camera used to resolve back in the core. It now searches inside the requested detail grid.

The four ten-second paths in Kesmark have three sets of measurements. The revised runs used the same binary and assets. Another Unreal commandlet was active during startup of the first revised run. The repeat sampled editor and compiler processes every three seconds and saw no other editor, shader compiler or MSVC compiler in 61 samples. Neither observation establishes the cause of the first run's stalls. Both traces are retained in the comparison.

| Kesmark travel | Frames | Median | 95th | 99th | Worst | Above 33.3 ms | Plant uploads |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Previous build | 3,505 | 11.36 ms | 12.88 ms | 13.81 ms | 18.58 ms | 0 | 35 |
| Revised, before stills | 2,144 | 15.61 ms | 34.18 ms | 46.71 ms | 126.39 ms | 117 | 23 |
| Revised, movement alone | 3,550 | 11.20 ms | 12.56 ms | 14.01 ms | 19.09 ms | 0 | 35 |

On the repeat, median synchronous plant upload took 2.64 ms. On the initial run some background scatter jobs took over a second, with fewer completed uploads. Profile contention over a longer drive before relying on the repeat for a frame budget. These results cover short editor runs on one machine.

## Woodland variation and road tests

The follow-up to the weather pass uses `timber` as its reference. Keep that build's captures and the three audited `wood-<district>` directories. Generate fresh images in `growth` and `growth-<district>`. The comparison shows an earlier district image only when its habitat and target coordinates match.

### Changes to the view

- The larger woodland blocks have 23 rows per axis in place of 22 at the current scale. In natural stands, groups of smaller trees occupy some of the gaps. Plantation rows keep their regular spacing within each block. A 34 m variation in height and spread continues across block boundaries. The extra trunks use the same terrain, road, shore and development checks as the original trees. The near interiors still cull by 2.5 km.
- The forest floor uses the woodland mask and ground texture variation to approximate reduced skylight under trees, while keeping brighter patches in openings. The plant material limits high reflectance. Unreal still casts the tree shadows. The shader has no per-tree calculation of incoming sunlight.
- The crop surface now fades in from 31 to 49 m, with a patchy edge and smaller features along the rows. A second, darker row fills gaps at the parcel edge. The outer face and the top share the same fade to avoid a dark slot under the top. The upper part of a standing crop bends down into this surface. A separate UV tile identifies maize, wheat and sunflowers. Roots stay in place. The 100 m ring includes standing crops within 70 m. This leaves 5 m beyond the full surface plus the 16 m ring step. The upper surface still uses the existing field mesh.
- A moving camera reuses the candidates in the overlapping 4 m cells. The cache retains at most 16 MiB of candidate storage plus the cell table. Crowded cells that do not fit are still evaluated. Every query reapplies distance falloff, plant width and crop range. A new map, set of rules or day invalidates the cached cells. Each live component has one worker and one window. The cold path remains available with `-SimColdClutter`.

### Reproduce the checks

For the native check, run in a Visual Studio developer shell from the repository root. It compares all plant fields in order at every 16 m step over the first 4 km of two named roads in June and October.

```powershell
New-Item -ItemType Directory -Force build/woodrun | Out-Null
cl /nologo /utf-8 /std:c++17 /W4 /WX /bigobj /O2 /EHsc /I simcore/include tools/foliage/drive_scatter.cpp /Fo:build/woodrun/paired.obj /Fe:build/woodrun/paired.exe
& build/woodrun/paired.exe
```

Build the editor and refresh the local ground material as described above. The standing crop and sward materials ship with the code. To rebuild only the sward with `tools/foliage/material.py`, set `SAM3D_SWARD_ONLY=1` for that commandlet. This keeps the existing atlas and crown package.

```powershell
& ./tools/foliage/drive_study.ps1
python -B tools/foliage/districts.py --audit --prefix growth
python -B tools/foliage/review.py growth --original timber --name Pannonia-Forest-Roads --include-bank --breeze --districts growth --drives growth-cold growth
```

The script expects `UE_ROOT`, an editor that is closed and empty output paths. Set `-Tag` to use a different prefix and change the report arguments accordingly. The script records other editor and compiler processes at three-second intervals. Logs stay under the ignored build directory.

`-SimDriveSeconds=120` turns the short camera paths into 120-second road runs at 16 m/s. For each eye plot the camera follows the nearest sufficiently long road strip, using its elevation over terrain and across raised decks. This is a moving scenery camera without vehicle physics. The two modes run separately. The second takes stills only after the drives. The report verifies the road IDs, stations, lengths and cache mode. Frame samples carry the last completed upload, so worker and upload statistics use only rows where the upload number changes. Queue time precedes worker start. Recipe time is part of worker time. Lag measures the horizontal distance to the last uploaded centre.

For a separate collection test and a fresh set of stills, use the following after the first study finishes.

```powershell
& ./tools/foliage/drive_study.ps1 -Phase collection -Seconds 180
& ./tools/foliage/drive_study.ps1 -Phase stills -Tag growth-harvest
& ./tools/foliage/drive_study.ps1 -Phase summer -Tag growth
python -B tools/foliage/review.py growth-harvest --summer growth-june --original timber --name Pannonia-Forest-Roads --include-bank --breeze --districts growth --drives growth-cold growth --collection growth-default growth-incremental
```

Run `& ./tools/foliage/drive_study.ps1 -Phase control -Tag growth-repeat -Seconds 180` to repeat just the first of the longer runs. Supply `growth-repeat-default` in place of `growth-default` to compare that repeat.

The two longer runs use the cache and verbose garbage collection logs. The second run enables incremental reachability and gathering with a 2 ms reachability time limit for this process only. These tests leave the project settings alone. The stills pass records verbose vegetation events to check loading after camera cuts.

### Current woodland survey

All 14 species were present on each map. The new counts include the extra regeneration trees and the revised sapling share. The last two columns show the separate, distance-limited layer for outer woods. They are already included in their respective map totals.

| Map | All woody plants | Young trees | Shrubs | Previous outer woods | Revised outer woods |
| --- | ---: | ---: | ---: | ---: | ---: |
| Kesmark | 1,775,708 | 126,618 | 387,380 | 119,731 | 144,594 |
| Dombas | 1,845,334 | 133,912 | 394,585 | 168,349 | 203,310 |
| Lenta valley | 1,939,024 | 143,383 | 405,384 | 247,646 | 298,237 |
| Rava gorge | 2,217,084 | 172,453 | 435,622 | 467,430 | 563,082 |

### Native road results

All 24,322,586 records matched across 1,000 paired queries in each of two passes. The second run of the native tool gave these medians. The Unreal build was running concurrently. These times exclude instance transforms, uploads and rendering.

| Road | Day | Matched plant records | Cells reused | Cold | Cached |
| --- | ---: | ---: | ---: | ---: | ---: |
| Lazne | 288 | 4,745,379 | 89.92% | 62.04 ms | 12.97 ms |
| Dubnik | 288 | 4,852,779 | 89.79% | 37.24 ms | 9.47 ms |
| Lazne | 171 | 9,057,837 | 87.64% | 52.26 ms | 16.77 ms |
| Dubnik | 171 | 5,666,591 | 84.08% | 42.19 ms | 15.95 ms |

The June routes reached 16,777,152 bytes of retained candidates. June simulations exercise the crop calendar. The new editor captures use October.

### October road study

The Development editor build and 84 focused tests passed. The comparison uses two 120 s road sections on the same Lazne road at 1280 × 720. They overlap by 319 m. The first 12 s after launch of the first route and the first 3 s after the camera change are excluded. Each measurement saw 119 plant uploads. These are the original matched road tests, before the final adjustment to the crop edge shader. A later stills pass checks that adjustment.

| Section | Cell reuse | Median worker | Median upload | Median frame | 95th frame | Peak frame | Frames above 33.3 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Maize | off | 105.20 ms | 1.72 ms | 11.43 ms | 13.13 ms | 52.02 ms | 2 |
| Maize | 90.1% | 48.10 ms | 1.76 ms | 11.57 ms | 13.60 ms | 51.82 ms | 2 |
| Forest | off | 103.36 ms | 2.38 ms | 11.51 ms | 12.92 ms | 50.99 ms | 2 |
| Forest | 90.2% | 67.97 ms | 2.52 ms | 11.80 ms | 14.25 ms | 66.82 ms | 2 |

Median plant selection fell from 72.57 to 14.28 ms and 57.22 to 14.46 ms. Worker time includes selection, ground sampling and transform preparation. Cached candidate memory peaked at 11.71 MiB. The furthest camera distance to the last upload was 20.14 m, within the 21 m overlap. The cache reduced CPU work. Measured frame times were slightly higher in the second pass. The cached forest section rose from an 11.71 ms median in its first quarter to 12.93 ms in its last. The other three sections stayed within 0.05 ms. The three-second peer samples saw shader workers during the first few seconds of the uncached maize run.

All eight pauses above 33.3 ms occurred on the game thread, away from the exact upload frame. Each pair was about 61.1 seconds apart.

### Pauses during longer runs

The collection comparison follows 2.88 km of Lazne road from station 16,485.9 m with the cache on. Each run lasts three minutes. The game log records collector starts. The report uses the frame number at the final CSV sample and timestamps to resolve frame number wraps. The recorded cost can appear after the start tick, so each event peak covers that tick and the next two. The comparison in the gallery uses the isolated repeat and the incremental run.

| Run | First and last quarter medians | 95th frame | Peaks at the three collections | Frames above 33.3 ms |
| --- | --- | ---: | --- | ---: |
| Default with concurrent editor commandlet | 13.80 to 25.93 ms | 33.08 ms | 52.0, 52.7, 58.3 ms | 482 |
| Default repeat | 11.59 to 11.80 ms | 13.95 ms | 53.2, 49.3, 52.6 ms | 3 |
| Incremental trial | 11.37 to 11.19 ms | 13.02 ms | 43.6, 44.5, 48.4 ms | 3 |

During the repeat each collection traversed about 927,000 references in 28 to 31 ms. The three slow frames arrived about 61.1 seconds apart. None coincided with a vegetation upload. Incremental mode still spent 23 to 25 ms on the first iteration of each scan, despite the 2 ms target. The trial left the same number of frames over 33.3 ms. Keep the collector change confined to the test process. A project-wide change needs broader lifetime and gameplay testing.

The first default pass overlapped another editor commandlet throughout the measurement and reached 98.7 ms on its slowest frame. The vegetation centre briefly lagged by 29.15 m, beyond the 21 m overlap. The sustained slowdown did not reproduce in the isolated repeat. Its maximum lag was 19.08 m. Private memory samples at the start and end of that measurement were around 18,600 and 18,100 MiB. A three-minute camera run cannot rule out longer-term growth or vehicle-specific stalls. For a field comparison close other editor and compiler jobs and record which ones were active.

### Capture review

The Dombas clearing gained a young layer under the canopy. In the lower three quarters of its p21 eye view, the proportion of bright pixels fell from 3.87% to 2.13%. This counts 8-bit screenshot values with 0.2126 R + 0.7152 G + 0.0722 B at least 240. The tree distribution and shadows changed as well as the shader, so this measures the combined appearance. The sunlit slope beyond the stand can still wash out.

The October gallery uses the last full Kesmark stills pass. All 18 eye cameras had an intervening vegetation upload, with 16,537 plants at p21. Across the 54 views, the median GPU time was 8.96 ms against 9.00 ms previously. Median game and render thread times were 10.28 and 10.98 ms against 10.99 and 11.81 ms. These are fixed-camera comparisons under different system loads. Another commandlet ran during the June shots and shader workers overlapped the start of the Dombas captures.

All four map logs recorded zero stale placements. The selected runs had no material compilation failures, failed ensures or virtual shadow map overflow messages. The three district runs predate the final crop-face adjustment. The June run shifts the plant calendar to day 171. It drew 5,519,670 triangles in 279 field tiles. Review wheat and maize from the low camera for the brightness of the ground between the rows. The last field adjustment removed a wide dark strip under the dry maize top in October. A small vertical seam still shows at p03. Compare the edge at eye level as well as from above.

One early Kesmark frame after a long drive showed a bare woodland floor. The isolated repeat at the same camera had 16,537 plants. One intermediate capture with a second commandlet running spent over three seconds on a plant update, longer than the camera's 2.5 s settle time. For sudden camera cuts check verbose clutter messages before trusting a bare frame.

The editor commandlets logged the existing GameFeatureData configuration errors and returned nonzero even when the material save markers succeeded. Check the markers and the actual game log. Experimental Python toolset errors also remain in game startup.

## Where the scenes still need work

| Look target | Review in engine | Remaining gap |
| --- | --- | --- |
| K4 and K5, woodland | Compare the forks, bark, saplings and undergrowth in the locust and poplar stands. Check the changing branch heights at the ploughed boundary. | Individual sprays remain visible in backlit bushes. The coarser district trees can look widely spaced, and sunlit clearings can be overexposed. |
| K6 and K12, ground | Inspect the grass at p24, the grazed slope and the verge. Blades now emerge from the turf and the gaps share its colour. | Bare patches remain between some clumps, especially on steep slopes. Direct light can wash out fine stems. |
| K7, crops | Inspect summer rows and the dry October plants separately. The height and colour of the distant crop follow the parcel's state. | The transition from individual plants to the far surface can still show from above. Distant crop surfaces still have a level top between sampled terrain vertices. |
| K13, banks | Check the reeds on the waterline and the stubble beyond the Rava. The older camera was submerged. | Where a bank cannot spread, a steep embankment can still show. |
| K14, distance | Compare the same location from the ground and both aerial heights. | Distant trees use silhouettes. The road trials use a camera. A long play session with vehicle physics and multiple towns can have different costs. |

Keep the photographic and lighting comparison open. These are procedural assets. This pass reads the weather and leaves the country relief, sky and water simulation unchanged.
