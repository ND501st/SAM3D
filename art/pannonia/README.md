# Pannonia · 100 buildings

A library of 100 original, metre-scale building exteriors for SAM3D's fictional 1985 setting. The nine initial studies retain their numbers and model files. There are 91 additions, for 20 buildings in each collection.

Open [the searchable catalogue](index.html) locally after extracting the archive. Select a building to see its dimensions, triangle count, part count, full render and GLB download. Use the arrow keys to browse within the current results. Keep the folders together for the file links.

[All 100 at a glance](Pannonia.jpg) · [Comparison at a common scale](renders/gallery.png) · [Four close views](Details.jpg)

| Collection | Catalogue numbers | Examples |
|---|---|---|
| [Villages](sheets/village.jpg) | 001–003, 010–026 | Porch longhouse, village school, watermill and parish church |
| [Towns](sheets/town.jpg) | 004, 027–045 | Station, cinema, market street shop and arcaded merchant house |
| [Cities](sheets/city.jpg) | 005, 046–064 | Ten-storey tower, municipal bathhouse, playhouse and tram depot |
| [Farms](sheets/farm.jpg) | 006–007, 065–082 | Grain elevator, cooperative winery, glasshouse and windmill |
| [Industry](sheets/industrial.jpg) | 008–009, 083–100 | Engineering hall, brick kiln, riverside sawmill and spinning mill |

## Editing and importing

Open [Pannonia.blend](Pannonia.blend) in Blender 4.2 or later. The five groups contain 100 numbered collection assets, each with a preview. Find them under Current File in the Asset Browser. Move a building's parent empty to reposition it, or edit its component meshes. Use Material Preview or Rendered shading. All 36 texture images are packed. The floor, camera and lights belong to the review scene.

Each file in [models](models) contains one exterior and its own embedded texture maps. The GLBs use glTF Y-up coordinates and metres. The origin is at grade near the centre of the footprint. In Blender height is Z and the primary façade usually faces −Y. The church and longhouse have street gables at +X. [Catalogue dimensions](catalogue.json) include projections, chimneys, ramps and aerials. The dimensions in the category sheets are rounded to 0.1 m.

The set contains 1,495,436 triangles in 692 editable mesh groups. Geometry includes roof profiles, joinery, relief, trim, exposed services, catwalks and other silhouette details. Small relief includes mortar, aggregate, timber grain, chipped paint and overlapping tiles.

## Surface maps

Twelve original repeating materials use metre-based UVs. Each has an sRGB colour map, a tangent-space normal map (+Y) and a linear MR map with roughness in green and metallic in blue. Apply the material's metallic factor. Multiply the base texture by linear vertex colour (`COLOR_0`) to preserve paint colour, material variation and shading at grade.

| Map resolution | Surfaces |
|---|---|
| 1024 × 1024 | Render, brick, clay, cast concrete, ashlar and slate |
| 512 × 512 | Timber boards, zinc, ribbed cladding and shiplap |
| 256 × 256 | Glass and enamel |

## Scope

The models use opaque glazing and intersecting construction elements. These are static exterior assets with one detail level. Interiors, collision meshes, distance versions and a second UV channel for baked lighting are outside this release. Material UVs tile and overlap.

The project owns the geometry, lettering and surface maps. Designs and dimensions are artistic estimates informed by the SAM3D built environment notes and the T7 scenery plan. Place references come from the country map in `data/maps/pannonia.json`. They describe possible uses. No map placements, simulation or Unreal content have changed.

Before instancing, match footprint, height and floor count to each plot. Check candidate part families in the catalogue and prepare normalised copies for the scenery system while retaining the metre-scale masters. Verify vertex colour handling, distance transitions and rendering cost in Unreal.

## Rebuilding

Run these commands from the extracted folder containing `art` and `tools`, or from the SAM3D root. Use Python 3 with NumPy and Pillow, and Blender 4.2.1. Keep any hand edits separately because generation replaces the outputs. The standalone build uses the bundled catalogue for place names if the country map is absent.

```sh
python3 tools/blender/pannonia/build.py --textures
python3 tools/blender/pannonia/validate.py
blender --background --factory-startup --python-exit-code 1 -P tools/blender/pannonia/studio.py -- both longhouse kocka church market flats barn silos works boiler
blender --background --factory-startup --python-exit-code 1 -P tools/blender/pannonia/studio.py -- batch all
blender --background --factory-startup --python-exit-code 1 -P tools/blender/pannonia/studio.py -- save overview
python3 tools/blender/pannonia/sheets.py
```

Omit `--textures` to reuse the existing maps. The two individual render passes above use a larger resolution for the initial studies. Use `-- both all` in their place for full-resolution renders throughout. The save pass uses the individual PNGs for the collection previews. Set `PN_SERIF`, `PN_BOLD` and `PN_REGULAR` to local font file paths if the system lacks Georgia, Arial or DejaVu fonts.

The generator checks face and UV area, finite values and ground contact. Validation checks counts, bounds, embedded images and distinct triangle geometry independent of colours, labels and draw order. Blender reimports the GLBs, verifies dimensions, triangles, parts, UVs and colours, and reopens the saved scene to verify the collections, previews and packed images.
