# Pannonia scenery runtime

15 December 2026 · [Placement rules](PANNONIA_PLACEMENT.md) · [Terrain and rivers](RIVER_PASS.md)

See [Civil electricity](CIVIL_POWER.md) for the grid, powered glass and outdoor lighting. Start with [River, street and works](REACHES.md) for the current river materials, yards and comparison run. See [Waterfront and neighbourhoods](WATERFRONT.md) for parcel surveys and quay rules. Measurements below describe the initial integration.

## What ships in this change

The source library comes from 8051cac and the reference planner from bc1fb0f. The four district layouts use the same 1985 rules. The default scene uses the dry assignment for its district. Supply -SimPannoniaWet after generating the corresponding wet plan. Use -SimPannoniaLegacy to compare without the new library. Generated data lives in the ignored build and Unreal content directories and must be regenerated for a new checkout. The worktree retains the current generated outputs.

The reference Python planner is the offline rule evaluator. It queries current simcore geometry and writes the native cache at the same time as its JSON review. The standard-library C++ loader in simcore/scenery/pannonia_placement.hpp checks the district, seed, period, key format, placement heights and available hosts. It determines pivots, ownership and strip identity against the live map. It uses both endpoints for lines sharing a source ID. The renderer checks timestamps on the district, base map, country and recipes. Rebuild manually after code, asset or catalogue changes. Missing or rejected plans retain original scenery. A missing replacement mesh keeps that host. No gameplay path depends on a review HTML file.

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
build/placement/check_runtime.exe @districts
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
