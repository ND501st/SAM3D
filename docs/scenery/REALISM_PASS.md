# Pannonia realism pass

[River profiles, cliffs, fields and transport](RIVER_PASS.md) covers the current 21 watercourses and the new review cameras.

## Mini roadmap

1. Mark landscape transitions from the generated map. Keep the same coordinates across the country, the Kesmark square and the close patches. Preserve town centres, field ownership and ground heights.
2. Replace oversized distant woodland silhouettes. Give stands ragged margins, small clearings and crown-scale light and shade. Retain individual trees at close range.
3. Break up the plains and uplands. Follow the harvest direction across stubble, leave grass at field margins and expose stone in the high country with a gradual treeline.
4. Connect water and settlements to the ground. Trace wet meadows and scrub along the actual banks. Blend farm strips into gardens, worn yards and built-up streets around clusters of buildings.
5. Run the map checks and compare matched Unreal views of mountain, valley, forest, water, farmland and town. Record remaining limits and the steps to regenerate the material.

## How the layers meet

* **Masks.** The renderer builds a second RGBA texture for each cover square. Each channel carries a different quantity. Red follows forest stands and tree rows. Green measures proximity to river strips, ponds and lake shores. Blue marks built ground from homes, farms, flats, factories and stations. Alpha carries the sampled altitude from 0 to 3,000 m above sea level. The shader also uses the mesh normal for local steepness. The weights share the cover mask's exact extent, sampled every 12.5 m on the close 25 m grids and 83⅓ m on the regional grid. They are independent of the camera.
* **Woods.** Irregular groups of crowns, clearings and shaded crown sides replace the old broad raised meshes when the material is available. The local grids use the existing tree instances close up and blend in crown shading from 1,150 to 2,450 m. The country grid always uses the canopy shading. Fine crown shading fades with pixel size. The distant canopy has no geometric height or independent silhouette.
* **High ground and plain.** The shader carries forward the existing crop calendar, scanned surfaces and plot headings. Lower fields have headlands and variation across harvest passes. Ground gets rougher and less cultivated with altitude and grade. Meadow gives way to broken stone along steep slopes and upper divides. These are visual changes. Ground heights, the simulated drainage, settlement centres and field identifiers are unchanged.
* **Water and gardens.** Soft bands of damp ground follow the distance to the water geometry. Broken riparian tree cover gives way to gardens where buildings approach the bank. A central yard and mottled garden suppress crop striping near homes.
* **Streets.** [The town pass](TOWN_PLANS.md) replaced the inferred lane grid with streets that shape the lots. Those streets carry the same road surfaces and frontage service as through roads. They do not extend the national route graph.

## Reproduce locally

Build the editor module, close the editor for this checkout, and use the ground builder in Unreal Python. On a machine with the existing ThirdParty ground arrays and layer flags, set the environment variable SAM3D_GROUND_REUSE to 1 for the commandlet. It reads the installed arrays and writes only the two material assets in /Game/PannoniaGround. On a new installation, follow the import instructions at the top of tools/ue_build_ground_material.py with that variable unset. The generated assets are ignored. The previous ground material and woodland meshes are the fallback when the new material is absent.

Capture with the existing Kesmark scenario and -SimShotSet=realism -SimMapShots=<absolute-output-directory>. The first twelve camera positions match -SimShotSet=interior. Save that earlier capture under out/interior-final, the new set under out/realism and copy tools/atlas/realism.html to out/Pannonia-Realism.html. Open the local page to drag between pairs or inspect the six additional views. The images stay in their respective folders.

## Review on 15 December 2026

The five steps above are implemented and reviewed. The editor module built for Win64 Development. All 11 selected ground layer, country cover and realism tests passed, including overlapping mask windows, a watercourse across the full window and the inner-to-outer altitude transition. In the Kesmark scenario, the final lane pass produced 49,354 segments totalling 2,400.6 km across 56 settlements. Dolina retained its existing through roads because no eligible secondary group joined them. The first street layout was too uniform and a sparse intermediate layout disconnected most blocks. The final rule permits one vacant frontage.

Against the landscape references in LOOK_TARGET, the largest gains are the crowns on Vesna Divide, the return of grass below the exposed ridges on Bela, the vegetated banks in Vesna valley and the side streets at Hollos. The final pass varied the grove and hedge cover, softened exposed stone, broke up the crosshatching on the upper slopes and broadened wet ground on the plain.

Remaining visual limits include sharp estate boundaries, straight stretches of river with sparse banks, regular housing plots and standing crops that still reach some garden edges at Hollos. Standing crops have their own geometry and calendar. Changing their footprints requires a coordinated crop pass. Mountains still follow the regional 250 m mesh. The new surface does not give distant forests a three-dimensional skyline. Trees and crops can overlap some of the new visual lanes. The material uses 13 installed texture layers and three fallback layers. The earlier atlas shows geography and land use only. Use the Unreal frames to judge the surface.
