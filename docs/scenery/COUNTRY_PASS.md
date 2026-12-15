# Pannonia landscape, 15 December 2026

[River profiles, cliffs, fields and transport](RIVER_PASS.md) covers the current 21 watercourses and the new review cameras.

[Current realism roadmap and visual checks](REALISM_PASS.md)

The country file owns the outline, range axes, valleys, waterways, regional woodlands, settlement centres and connecting roads. The Kesmark map supplies the close landscape and the civilian compounds inherited by the three districts. Geographic quantities, populations, facilities and density are estimates for a fictional country.

## What changed

* The original 19 settlement centres stay fixed. The 14 added towns and 24 villages bring the total to 57 settlements. The country has 39 roads, 12 rivers, two lakes and three marshes. The northern divide and western highlands have folded spurs and tributary valleys. The 125 m samples inside the border range from 91 m on the plain to 2,790 m in the northern mountains. The renderer uses the existing gravel texture for exposed upper slopes.
* The 50 m core with its 10 m close patch retains its original layout. Its saved rural random stream offset preserves the farms when river geometry changes. Outside it, the 250 m ground extends to 154 km. Outlying detail patches use 25 m spacing to divide the grid exactly. Apply town patches after district inheritance so existing district ground takes precedence.
* Each town receives a single layout. The 19 new civilian compounds comprise five mills, five factories, four mines, two waterworks, two substations and a station. These are scenery built from the available mesh families.
* CountrySurface applies slope and elevation to crop selection. The upper slopes carry pasture and rough grass. Individual trees and shrubs fill local patches. CountryGardens breaks up crop strips around homes with garden pasture and deciduous trees. The [realism pass](REALISM_PASS.md) supersedes the distant woodland meshes with crown shading on the ground. The overlapping lobed meshes remain available for machines without the new material. The base range with gardens rendered 1,499,999 individual trees and shrubs plus 134,838 woodland masses. The garden sampler thins its additions across the country to stay within the tree budget. Recheck it before increasing understorey density.
* The major waterways are authored paths with carved valleys. Water level and channel gradient still need visual review after edits. Drainage shapes the land during generation. Seasonal flow and changing water levels remain outside this model. Distant woodland remains stylised. Some fields still have angular edges, and houses beyond the main streets need more varied local streets and yards.

## Interior drainage

The 40 × 40 km Kesmark map retains its 50 m drainage calculation. The optional `terrain.interior` object in `data/maps/pannonia.json` runs the same priority flood, upstream accumulation, valley profile, talus limit and spill fill at 250 m on the regional grid. Both loaders share the result. The close map and the western railway approach sit inside a protected lowland. All 102,400 heights sampled across the original square at 125 m agreed with the previous build.

Nine overlapping regions set the hills' relief. Eighteen curving divides guide drainage through and around the hills. Valleys widen as the area they drain increases. Relief fades close to settlements, permanent water and the main alluvial plains. Existing rivers, lake shores, marshes and protected lowlands seed the flood. The river lines and town centres are unchanged. A change to the ridges, towns, water or drainage parameters invalidates the shared bake. The limit of four million grid nodes bounds memory use during generation.

The drainage layer contains 1,222,533 cells. The test walks uphill from the outlets and reaches every cell, including flats. This property applies to the added layer alone. The atlas can show the 499 simulated stream paths with catchments of at least 24 km². These show where the generator routed runoff. Final ground also includes the original terrain, road grades, lake beds and other local adjustments. Only the separately mapped waterways carry visible water.

Road and rail strips outside the core gain extra samples wherever a midpoint misses terrain by more than 15 cm, except around bridges. Run the detailed strip test after changing the terrain or the road network. The existing 30 cm check measured a maximum deviation of 14.8 cm on this build.

| Interior region | Highest 125 m sample |
| --- | ---: |
| Cerna Gora | 1,774 m |
| Bela Range | 1,762 m |
| Orlava Hills | 1,360 m |
| Vesna Divide | 1,240 m |
| Hradec Hills | 1,215 m |
| Siro Karst | 956 m |

The names and search windows in the atlas are geographic review labels. The location and height of the summit in each window come from the sampled ground.

## Review

Run the country map, ground, world map, ground layers, map dressing and district scenery tests. In the Kesmark level use -SimMapShots=<output-directory> for the landscape sweep. Add -SimShotSet=country for the 57 town views. Optionally filter with -SimTowns=kesmark,dravec,place_kamenny. Use -SimShotSet=relief for the northern mountains or -SimShotSet=interior for the new ranges, valleys and Kesmark approaches. The review run used -SimCloudCoverage=-1 for visibility. Compare the original close views too.

The offline atlas is a review aid. In a Windows developer shell from the repository root, with Python, Pillow and NumPy installed, run

    mkdir out
    cl /std:c++17 /EHsc /O2 /Isimcore/include tools/atlas/sample.cpp /Fo:out/sample.obj /Fe:out/sample.exe
    out/sample.exe
    python tools/atlas/render.py
    python tools/atlas/surface.py

Open out/Pannonia.html for the atlas, out/Pannonia-Interior.png for a relief print, or out/Pannonia-Relief.png for land cover. To enable comparisons, save the previous run's out/relief.bin as out/start-relief.bin and its matching data/maps/pannonia.json as out/start-pannonia.json before sampling again, with identical extent and spacing. Both HTML files embed their data and work offline.

The WebGL 2 viewer in out/Pannonia-3D.html uses the same heights with illustrative elevation colours. It opens at 2× vertical scale. Select 1× for true proportions, drag to orbit, Shift-drag to pan and scroll to zoom. The previous-terrain button keeps the camera fixed.

The map uses the generated ground. Land cover is sampled at 125 m for the atlas and the elevation readout uses 250 m samples. The default view shows 250 m contours. Switch on Land cover to see woods and fields. The renderer uses the Windows Segoe UI and Georgia fonts. It reads generated simcore heights and cover, then draws lines and labels from the map files.
