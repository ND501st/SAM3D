# Pannonia vegetation

The [look target](../../docs/scenery/LOOK_TARGET.md) calls for rolling wooded slopes with layered edges, recognisable trees, dense ground cover, crops with depth and a consistent palette from foot to aerial height. The calendar and the parcel plan still describe Pannonia in 1985. The reference images inform the light and the layering. All new meshes and textures are generated from code.

## Follow a plant from the map to the screen

- The map's existing stands, field boundaries, banks, gardens and street trees supply each host's location, species, size and rotation. Buildings and access drives keep their exclusion areas. This pass changes the presentation of the sites, without changing terrain height, tree obstacles or physical collision.
- [vegetation.hpp](../../simcore/include/simcore/scenery/vegetation.hpp) makes 37 woody models. Each of the 14 species has two mature silhouettes. Each of the nine tree species has a separate young form. Trunks, roots, forks and leaf sprays follow the species profile. A place selects one stable variant. Seasonal colour changes affect the leaves and spare the bark.
- Grass, seed heads, dry stems, reeds, wheat, maize, sunflowers, stubble, herbs, ferns and litter use 21 base models plus three flowering sunflower forms between days 157 and 209. [Recipes](../../data/scenery/recipes) control the scatter. Understorey follows the forest margin. Crop rows follow the parcel and scale with the dated stand. The recipe counts are art estimates per group of plants. The original soil clod remains in use. The standing crop surface now shares the row colour calendar. Unreal builds up to twelve 4 km tiles concurrently from read-only data, registers each nonempty tile separately, and culls the crop geometry beyond 12 km. The field pattern remains on the terrain.
- [SimVegetation.h](../../unreal/SAM3D/Source/SAM3D/Private/SimVegetation.h) builds each model once per session. Trees use hierarchical instances and four levels of detail. The nearest models are under 3,400 triangles, the last silhouettes at most ten. Ground plants use spatially limited instances and three levels, under 730 triangles at the nearest and at most 64 at the farthest. These are per model budgets. Tiny details disappear earlier than the sward. Foliage stays static for shadow cache reuse.
- `-SimLegacyPlants` switches to the previous registered meshes and fallback renderer. It keeps the current recipes and ground shader. A true before run needs the earlier build, data and material together.

## Rebuild and compare

The Rava bank plot used to point along the centre of the river. It now takes a sheltered, reed-bearing section of the rendered bank close to the anchor and uses the height of the visible margin for the eye. All three p14 views are separate from the 17 matched sites in the report.

The editor helper clears the generated atlas’s machine-specific reimport history. Regenerate from the Python recipe when revising the leaves. The new Unreal material and texture are versioned in `/Game/SAM3D/Map`. The local generated ground package still needs a refresh. With the editor closed, use the existing map and ground setup from [Pannonia runtime](../../docs/scenery/PANNONIA_RUNTIME.md). Run these commands in PowerShell from the repository root. Set `UE_ROOT` to the Unreal 5.8 installation folder.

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

Look for `GROUND: refreshed vegetation shader`. This updates the custom ground expression in place and keeps the existing arrays and instance. To regenerate the tree assets after changing the generator, first run `python -B tools/foliage/atlas.py` with Pillow available. Then run the same Python commandlet with `tools/foliage/material.py` as the script, without the ground environment variable.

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

### Placement survey

In a Visual Studio developer shell with the current assignments in `build/placement`, run the following.

```powershell
New-Item -ItemType Directory -Force build/foliage
cl /bigobj /O2 /W4 /WX /EHsc /std:c++17 /Isimcore/include /Fobuild/foliage/survey.obj /Febuild/foliage/survey.exe tools/foliage/survey.cpp
build/foliage/survey.exe kesmark_range kesmark_dombas kesmark_south kesmark_rava_dam
```

The four maps overlap. Never sum the district counts. All 14 species were present in each of the current runs.

| District | Woody hosts | Young trees | Shrubs | Street and garden hosts |
| --- | ---: | ---: | ---: | ---: |
| Kesmark | 1,624,884 | 104,907 | 370,404 | 131,281 |
| Dombas | 1,635,450 | 106,364 | 370,399 | 131,491 |
| South | 1,634,213 | 105,164 | 370,719 | 132,306 |
| Rava Dam | 1,647,398 | 104,970 | 371,438 | 134,082 |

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

## Where the scenes still need work

| Look target | Review in engine | Remaining gap |
| --- | --- | --- |
| K4 and K5, woodland | Compare the forks, bark, saplings and undergrowth in the locust and poplar stands. Check the changing branch heights at the ploughed boundary. | Individual sprays remain visible in backlit bushes and some stands still have open gaps along their lower edge. |
| K6 and K12, ground | Inspect the grass at p24, the grazed slope and the verge. Blades now emerge from the turf and the gaps share its colour. | Bare patches and the regular spacing of clods still stand out. Direct light can wash out fine stems. |
| K7, crops | Inspect summer rows and the dry October plants separately. The height and colour of the distant crop follow the parcel's state. | The transition from individual plants to the far surface can still show from above. Wind animation remains disabled to keep shadow caches stable. |
| K13, banks | Check the reeds on the waterline and the stubble beyond the Rava. The older camera was submerged. | The coarse terrain under the raised river margin still makes a steep embankment. |
| K14, distance | Compare the same location from the ground and both aerial heights. | Distant trees use silhouettes. Moving-camera transitions and streaming hitches need a separate drive test. |

Keep the photographic and lighting comparison open. These are procedural assets. The country-scale relief, sky, weather and water simulation did not change in this pass.
