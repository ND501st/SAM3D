# Pannonia scenery runtime

16 December 2026 · [Placement rules](PANNONIA_PLACEMENT.md) · [Terrain and rivers](RIVER_PASS.md)

See [Civil electricity](CIVIL_POWER.md) for the grid, powered glass and outdoor lighting. Start with [River, street and works](REACHES.md) for the current river materials, yards and comparison run. See [Waterfront and neighbourhoods](WATERFRONT.md) for parcel surveys and quay rules. Measurements below describe the initial integration.

## Primary checkout, 16 December 2026

The primary branch includes the map work through `b66ed28` and the civil electricity layer. The country definition is `data/maps/pannonia.json`. The four Kesmark district files use its terrain, water and transport networks. The primary branch keeps its existing editor tools and scenario clock. The district mesh now meets the regional triangles along the entire perimeter, including between the regional vertices. The last coarse cell eases out the extra detail.

The primary checkout passed 99 focused map and scenery tests and the CMake country route test. All four districts laid out the same 57 settlements. A separate check compared heights 1 mm either side of the Kesmark perimeter at 6,404 locations. The greatest difference was 0.000288 m. All five placement plans loaded without skipped instances. The civil service check restored each settlement across all five plans, covering 285 cases.

After the perimeter adjustment, 547 farm tracks in the previous Kesmark cache no longer matched the terrain. The updated native checks rejected that cache. All five plans were then generated again from the primary layout. Both endpoints matched for every assigned strip.

| District and condition | Matched road strips | Open entrances | Skipped models |
|---|---:|---:|---:|
| Kesmark, dry | 9,919 | 10,100 | 0 |
| Kesmark, wet | 9,919 | 10,100 | 0 |
| Dombas | 9,949 | 10,144 | 0 |
| South | 9,949 | 10,160 | 0 |
| Rava dam | 9,957 | 10,169 | 0 |

The UE 5.8 Win64 Development build ran the dry Kesmark map. It surfaced all 9,919 assigned strips and 80,386 patches, loaded 190,722 model instances in 259 groups and resolved all 66,645 light bindings. The terrain adjustment produced 3,020 electrical supports and 2,876 visible spans. The service counts in the [electricity audit](CIVIL_POWER.md) were unchanged. The other four layouts were checked in simcore. The grass master and its five instances were updated for Nanite. The final game run issued no missing grass material usage warnings.

The final 1280 × 720 run passed the physical transformer interruption and restoration test. Nine views averaged 11.24–15.41 ms of GPU time. The first estate view averaged 33.78 ms. These are whole-scene measurements. Unreal reported a virtual shadow map queue overflow and an engine widget material warning. The grass commandlet saved all five instances but reported the existing missing GameFeatureData asset manager entry.

### Refresh the local map

The map exporters compile simcore headers into their executables. Rebuild them when map code changes. The following commands assume an existing Visual Studio build in `simcore/build` and a developer shell at the repository root.

```powershell
cmake --build simcore/build --config Release --target country_dump map_dump
New-Item -ItemType Directory -Force out, build/atlas
simcore/build/Release/country_dump.exe data maps/pannonia.json out/pannonia_map.json
simcore/build/Release/map_dump.exe data maps/kesmark_range.json out/kesmark_range_map.json
cl /std:c++17 /EHsc /bigobj /O2 /Isimcore/include tools/atlas/sample.cpp /Fo:build/atlas/sample.obj /Fe:build/atlas/sample.exe
build/atlas/sample.exe
python tools/atlas/render.py
```

The interactive `out/Pannonia.html` uses a new 125 m surface sample. It requires NumPy and Pillow to generate. The country and district JSON files are separate exports for the older map viewer. Neither viewer supplies map data to the game.

## What ships in this change

The source library comes from 8051cac and the reference planner from bc1fb0f. The four district layouts use the same 1985 rules. The default scene uses the dry assignment for its district. Supply -SimPannoniaWet after generating the corresponding wet plan. Use -SimPannoniaLegacy to compare without the new library. Generated data lives in the ignored build and Unreal content directories and must be regenerated for a new checkout. The worktree retains the current generated outputs.

The reference Python planner is the offline rule evaluator. It queries current simcore geometry and writes the native cache at the same time as its JSON review. The standard-library C++ loader in simcore/scenery/pannonia_placement.hpp checks the district, seed, period, key format, placement heights and available hosts. It determines pivots, ownership and strip identity against the live map. It uses both endpoints for lines sharing a source ID. The renderer checks timestamps on the district, base map, country and recipes. Regenerate plans after changing terrain, code, assets or catalogues. Run the native check for all five plans before starting Unreal. It verifies every road assignment by ID and both endpoints. A change to field boundaries can renumber farm tracks even when every building is still valid. Missing or rejected plans retain original scenery. A missing replacement mesh keeps that host. No gameplay path depends on a review HTML file.

The plan is generated in advance to keep clearance queries and model selection out of frame updates. There is no live rule evaluation after moving a feature, no automatic weather switch, and no independent tile rebake or streaming yet. This is a native consumer of generated assignments. The rule search in Python has not been ported to C++.

## Regenerate

Run at the repository root from a Visual Studio developer shell. Materialise the three art folders with Git LFS first. Python requires NumPy and Pillow for art conversion. The reference planner itself uses the standard library.

```powershell
New-Item -ItemType Directory -Force build/placement
cl /std:c++17 /EHsc /bigobj /O2 /Isimcore/include tools/placement/layout.cpp /Fo:build/placement/layout.obj /Fe:build/placement/layout.exe
cl /std:c++17 /EHsc /bigobj /O2 /Isimcore/include tools/placement/check_runtime.cpp /Fo:build/placement/check_runtime.obj /Fe:build/placement/check_runtime.exe
python tools/placement/pack.py
$districts = 'kesmark_range','kesmark_dombas','kesmark_south','kesmark_rava_dam'
foreach ($district in $districts) {
    python tools/placement/plan.py --adapter build/placement/layout.exe --district $district
}
python tools/placement/plan.py --adapter build/placement/layout.exe --wet
python tools/placement/verify.py (Get-ChildItem build/placement/kesmark*/plan.json).FullName
python tools/placement/check_art.py
build/placement/check_runtime.exe @districts kesmark_range-wet
```

Build SAM3DEditor for UE 5.8. Run tools/ue_pannonia_scenery.py in the editor Python commandlet on the project with -run=pythonscript -script=<absolute-file> -unattended -nullrhi. For a changed texture library set PANNONIA_REIMPORT=1 before running the commandlet. PANNONIA_GROUPS=R rebuilds roads alone and G rebuilds the model materials including powered glass. L updates only the powered material when the arrays already exist. The original ground material has its own [build procedure](REALISM_PASS.md). Keep the source tree beside the project when running the editor or -game. A packaged game would need a separate staging step for the caches.

For matched reviews run the Kesmark scenario with -SimShotSet=plots -SimPlots=p13_road_verge,p15_town_yard -SimSceneryReview -SimTerrainReview -SimCloudCoverage=-1 -SimMapShots=<absolute-output-directory>. Omit -SimTerrainReview for only the two plots and seven neighbourhood cameras. Copy tools/atlas/realism.html to out/Pannonia-Geology.html with the combined capture in out/combined and the previous 18 images in out/realism.

## Mesh and surface behaviour

* GLBs retain their grade origin, local bounds offset, vertex colour, UVs and material slice. The import conversion swaps the glTF Y and Z axes, reversing winding once. The render transform rotates local X into the planned map heading. Positions and axes pass through MapFrameLink. Standard building fallback boxes remain authoritative in simcore.
* The 300 models have three levels each. The two coarser meshes cluster positions and drop collapsed faces. Each design shares a single instanced mesh across its 256 m owner tiles, batched by tile within the group. Screen thresholds are 0.105 and 0.027. Prop cull distances scale with radius from 100 m to 2.8 km, and buildings from 9 to 50 km. Distant visibility and collision are separate. Tall structures remain visible longest.
* Mesh collision uses simple boxes and multiple spans for open structures. Very low surface details rely on ground collision. Road textures, stamps, verge strips and access overlays never add a blocking surface. These are approximate Unreal bodies. Decorative props have no separate simcore movement or route obstruction. There is no operable gate system. Frontages leave open drives and stop at obstructions. Closed gate meshes stay unused.
* One model material uses 24 shared slices at 256 px. The 72 road sets share 512 px slices. Base colour is sRGB, the other arrays are linear. The normal green channel is flipped in the shader. Roughness, metallic and occlusion come from the packed channels. Road height contributes shading only. Auxiliary paint and wear masks are reserved for later use. Long road UVs restart at whole repeats to avoid losing fractional precision. Existing bridge deck profiles are retained. Main and secondary country strips use their class surfaces, and district roads use planner-selected details and edge intervals.
* The placement audit checks geometry and clearances before render. It does not certify every rendered collision shape. Some legacy proxy buildings remain obvious. The original 250 m regional grid still limits rock silhouettes and bank detail. The editor may report a virtual shadow map queue overflow on wide views.

## Earlier review record

These counts predate the [updated streets and bridges](TOWN_PLANS.md). Regenerate from the current map before comparing results.

All 1,102 LFS files matched their SHA-256 IDs. The two independent dry Kesmark assignments and JSON reviews matched byte for byte. The selector tests exercised every one of the 372 rules. The dry district used 117 designs. Specialist designs wait for compatible hosts. The wet test changed depressed track materials and retained placement geometry.

| District | Models | Surface patches | Replaced hosts | Matched strips |
|---|---:|---:|---:|---:|
| Kesmark | 55,728 | 12,292 | 19,893 | 815 / 815 |
| Dombas | 55,816 | 12,397 | 19,940 | 817 / 817 |
| Rava dam | 55,850 | 12,386 | 19,930 | 817 / 817 |
| South | 55,801 | 12,387 | 19,927 | 819 / 819 |

All four checks loaded the matching live simcore layout with zero stale model rows. The Kesmark native check also samples each tunnel at 101 points. It verifies both portal elevations, interior cover, length, grade and the fallback for a flat plain. The full graphical review uses the Kesmark scenario, which includes the country and the other settlements. The remaining scenario variants were checked through the planner and native loader. In the Kesmark run Unreal built 102 groups in 2.40 s, including 55,710 instances with collision. This is the cost of building the groups alone on this machine. Capture timings include the remainder of the scene and are not an isolated asset benchmark.

The 41 offscreen 1280 × 720 captures in the UE 5.8 Development editor gave median times of 10.41 ms on the GPU, 12.68 ms on the game thread and 15.21 ms on the render thread. The p13 verge and p15 yard eye views recorded 13.73 and 16.21 ms on the GPU. These are camera samples from the combined run before the final tunnel approach detailing. They do not measure sustained play, streaming or performance in a packaged build.
