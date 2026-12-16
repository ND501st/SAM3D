# Pannonia · 200 scenery objects

This set complements the 100 Pannonia buildings. It contains 200 original, metre-scale props for the project's fictional 1985 setting. Each numbered model has distinct geometry. A composed object such as a stack of logs, a loaded cart or a section of fence occupies one catalogue entry.

Open [the offline catalogue](index.html) after extracting the archive. Search by number, type or material. Select an object to see its dimensions, mesh count, triangle count, full render and individual GLB. Use the arrow keys to move between filtered results. Keep the adjacent folders together for file links.

[All 200 objects](Objects.jpg) · [Same-scale comparison](renders/gallery.png) · [Farmyard](renders/Farmyard.png) · [Market](renders/Market.png) · [Industrial stockyard](renders/Stockyard.png)

| Numbers | Collection | Examples |
|---|---|---|
| 001–020 | [Farm & harvest](sheets/harvest.jpg) | Rolled hay, sheaves, manure, compost, milk churn and barrow |
| 021–040 | [Fences & gates](sheets/fences.jpg) | Willow hurdles, chain link, sliding gate and masonry walls |
| 041–060 | [Lights & utilities](sheets/lighting.jpg) | Gooseneck lamp, park lantern, line poles, hydrant and pump |
| 061–080 | [Signs & wayfinding](sheets/signs.jpg) | Village markers, direction posts, tram stops and market clock |
| 081–100 | [Boxes & freight](sheets/cargo.jpg) | Fruit crates, parcels, cartons, barrels and machinery cases |
| 101–120 | [Timber & forestry](sheets/timber.jpg) | Sawlogs, firewood, branch bundles, sleepers and cable reel |
| 121–140 | [Piles & bulk goods](sheets/bulk.jpg) | Coal, gravel, sand, rubble, scrap and stacked peat |
| 141–160 | [Steel & construction](sheets/steelwork.jpg) | Steel coil, I-beams, pipes, rails, culverts and scaffolding |
| 161–180 | [Workshop & yard](sheets/yard.jpg) | Benches, shelving, carts, tank, hose reel and yard tools |
| 181–200 | [Street & garden](sheets/street.jpg) | Benches, café seating, public telephone, market stall and well |

## Working with the assets

Open [Pannonia-Props.blend](Pannonia-Props.blend) in Blender 4.2 or later. The ten parent collections hold 200 numbered collection assets with thumbnails and category and material tags. Find them under Current File in the Asset Browser. Use the parent empty to move one complete object. Collection offsets compensate for the display arrangement. All 36 texture maps are packed. The gallery floor, lights and camera belong to the review scene.

For individual imports, use the self-contained GLBs under [models](models). Each file uses glTF Y-up metres. In Blender the ground plane is XY, vertical is Z, and the front normally faces −Y. Origins are at grade. The [catalogue data](catalogue.json) reports overall X, Y and height bounds, including projections. Fence dimensions include the end posts. Allow for shared posts when joining sections. The three staged renders illustrate relative scale and reuse. Their arrangements are recorded in the scene script.

The 200 objects contain 538,350 triangles in 363 mesh groups. Twelve original surfaces each have an sRGB colour map, a tangent-space +Y normal and a linear metallic-roughness map. Roughness uses green and metallic uses blue. Preserve the material metallic factor and multiply base colour by linear vertex colour (`COLOR_0`) to retain paint, tint and shading. Surface UVs tile and overlap. Map resolutions range from 192 to 512 pixels per side. The source textures are in [textures](textures).

Geometry, lettering and textures are original project art. Dimensions, construction and ageing are artistic estimates. The props are full-detail static exterior models and may use intersecting parts. The lamp lenses are opaque. Lights, opening gates, rotating wheels and other behaviours would need engine setup. Collision, lower-detail versions and baked-lighting UVs are outside this release. There are no map placements or changes to game behaviour. Review small wires and high-detail piles at the target viewing distances before deployment.

## Rebuilding

From the folder containing `art` and `tools`, use Python 3 with NumPy and Pillow and Blender 4.2.1. The source is under `tools/blender/props`. Save manual edits separately before regenerating files.

```sh
python3 tools/blender/props/build.py --textures
python3 tools/blender/props/validate.py
blender --background --factory-startup --python-exit-code 1 -P tools/blender/props/studio.py -- all
blender --background --factory-startup --python-exit-code 1 -P tools/blender/props/studio.py -- save overview
blender --background --factory-startup --python-exit-code 1 -P tools/blender/props/studio.py -- scenes all
python3 tools/blender/props/sheets.py
```

The builder accepts category keys such as `harvest` or `steelwork`. Omit `--textures` to reuse existing maps. The Blender script also accepts a prop number or category for individual renders. The save pass uses the individual renders as thumbnails. For the review sheets, set `PN_SERIF`, `PN_REGULAR` and `PN_BOLD` to font paths if Georgia, Arial and DejaVu are unavailable.

Validation checks the counts, ground contact, dimensions, triangle and part totals, embedded image hashes, indices, vertex colours and normals. Geometry fingerprints ignore triangle order, names and materials. Blender reimports the GLBs, checks dimensions and mesh attributes, and reopens the saved scene to verify the previews, instance offsets and packed maps.
