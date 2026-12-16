# Pannonia · Roads and paths

[Browse the catalogue](index.html) · [Overview](Roads.jpg) · [Period and placement](Period.md) · [Blender library](Pannonia-Roads.blend) · [Manifest](catalogue.json)

Extract the archive with its folders intact. Open `art/pannonia-roads/index.html` in a browser, choose a tile and switch between the shaded preview and individual maps. **Show repeats** tests the intended tiling directions. Use the arrow keys to move through the current selection. The catalogue works offline.

The library contains 72 original material sets with 322 PNG maps, plus one separate compatibility texture. The [period guide](Period.md) gives the historical basis and limits of the reconstruction for 15 October 1985. These are visual assets. The project map, terrain geometry, road network and Unreal content remain unchanged.

## Material families

| Sheet | Count | Application |
| --- | ---: | --- |
| [Ground surfaces](sheets/surfaces.jpg) | 12 | Tile in both directions at 2 × 2 m. Each 1024 × 1024 surface can also supply extra detail on a large junction. |
| [Roads and paths](sheets/ribbons.jpg) | 14 | Run **U** along the route, one repeat per 10 m. Map **V** once from edge to edge. Widths range from 1.2 to 9 m. Each strip is 2048 pixels long. |
| [Bends and junctions](sheets/shapes.jpg) | 20 | Place on a square, using straight alpha to blend the outer edges. There are 12 paved plans at 24 × 24 m and eight earth paths at 8 × 8 m. |
| [Details](sheets/features.jpg) | 26 | Layer the transparent paint, ironwork, repairs, tracks, water and litter over a base. Repeat the stripe, solid/broken pair, two yellow restriction lines and kerb along U. Clamp the rest. |

**Scale comes from `metres` in the manifest.** Many textures have different pixel and physical aspect ratios. Width is the horizontal image span, height the vertical span, including any transparent border. The 9 m main road, 6.5 m secondary and 4 m track follow SAM3D's default widths. For example, a 30 m by 4 m farm track takes U from 0 to 3 and V from 0 to 1. The ruts run near V = 0.3 and 0.7. Offset U between disconnected fields to vary the wear.

### Joining the shapes

Rotate an entire plane in quarter turns to preserve the tangent frame. Connect the same family on matching opposite edges. The paved openings are 6.5 m wide and the earth openings are 1.26 m wide. For example, take the north end of **27 Straight** to the south leg of **30 T junction**, then connect the left and right branches to rotated straights. Keep a gravel or grass surface underneath the alpha fringe. Blend to longitudinal road strips over a short transition where their surface or paint differs.

The `ports` list gives each edge and its signed offset as a fraction of **half** the tile side. N is image top, E right, S bottom and W left. Positive offsets go right for N/S and down for E/W. A value of 0.46875 means 240 pixels from centre, or 5.625 m on pavement and 1.875 m on a path. The two ends of a switchback can share one edge. Use the port positions after rotation. These plans do not specify a vehicle turning radius or change routing.

## Using the maps

| PNG suffix | Colour space | Connection |
| --- | --- | --- |
| `BaseColor` | sRGB, linear alpha | Albedo. Shapes and features carry straight alpha. Use it for opacity and to mask every affected material channel. |
| `NormalGL` | Non-colour | Tangent space, +Y. Flip green once on import to a DirectX normal workflow such as Unreal. |
| `ORM` | Linear | Red is cavity occlusion, green roughness, blue metallic. |
| `Height` | Linear, 16-bit grayscale | Relief in millimetres is `250 × sample − 125` for a normalized sample. Zero sits at 0.5. Use selectively to avoid applying relief twice. |
| `Masks` | Linear | Strips and shapes only. Red isolates the primary surface from the edging, green the paint, blue wet areas on strips or wear on shapes. Unused channels can be empty. |

For layered work, blend normals in the same tangent frame and use linear space for material data. The JPGs include preview lighting and a background behind transparent areas. Use the PNGs for production.

**Blender 4.2** · The packed file has four scenes with metre-scale sample planes, orthographic cameras and 72 tagged material assets. Switch to Material Preview or Rendered to inspect alpha, specular response and normal detail. The height and mask nodes are available for optional connections. The default shader uses the supplied normal, roughness, metallic and a subtle cavity tint.

**SAM3D** · [T_MapRibbon.png](compatibility/T_MapRibbon.png) is a separate candidate for the existing 1024 × 128 variation texture. Keep sRGB off and preserve all four channels. Red is unmarked asphalt, green a double track also sampled on shoulders and banks, blue rail, alpha water. The last two are byte-identical to the output of `tools/map_textures.py`. Values vary around 0.5. This file cannot select the 72 materials by itself. The full sets require material assignments. No Unreal import or in-engine test has been performed. Start with scenery plot `p13_road_verge` and check repeat distance, bank appearance, tangents, alpha fringes and visibility at ground level before wider use.

## Rebuilding

Run from the extracted root containing both `tools` and `art`. Builds regenerate the maps, catalogue and review images in place. Working metadata goes to `build/roads`. The scripts use NumPy and Pillow, tested with Python 3.12, NumPy 2.3.5 and Pillow 13.0.0. The sheet generator uses Georgia and Arial on macOS with DejaVu fallbacks. Set `PN_SERIF`, `PN_REGULAR` and `PN_BOLD` to local font paths if needed.

```sh
python3 tools/roads/build.py
python3 tools/roads/sheets.py
python3 tools/roads/verify.py
blender --background --factory-startup --python-exit-code 1 -P tools/roads/blender.py
```

The last command regenerates and reopens the packed library. The Python checks cover unique base colours, map types, normal lengths, repeat edges, transparent borders, 49 opening profiles and the compatibility channels. All texture generation is procedural. No external imagery or font files are distributed.
