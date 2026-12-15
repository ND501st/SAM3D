# Rivers, shorelines and working districts

Pannonia, October 1985 · [Earlier waterfront pass](WATERFRONT.md) · [Regenerating scenery](PANNONIA_RUNTIME.md)

## Choosing the Unreal water tools

This project uses a generated height field and multiple map resolutions. Every surveyed watercourse already has centreline points, widths and water levels. Its road and railway decks, the barge hulls and the raised working aprons all depend on those levels.

* Epic's [River Water Body](https://dev.epicgames.com/documentation/en-us/unreal-engine/water-body-actors-in-unreal-engine) supports variable-height splines, a width, a depth and a velocity field. The [5.8 water mesh component](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/Water/UWaterMeshComponent?application_version=5.8) uses a tiled quadtree. A conversion would require reproducing the imported detail runs, their boundaries and the river profiles in the plugin's actors.
* The installed 5.8 Water Advanced plugin depends on Niagara Fluids and Water. It is a candidate for local interactive effects. No gameplay system in this pass needs a country-sized shallow-water simulation. The Water, Water Advanced and Water Extras descriptors in this engine installation are marked experimental.
* The implemented path uses [Single Layer Water](https://dev.epicgames.com/documentation/en-us/unreal-engine/single-layer-water-shading-model-in-unreal-engine) directly on procedural mesh sections. The engine handles volume absorption, scattering, reflections and refraction. No Water Body actors, Water Zone, extra landscape or new project plugin dependency are required. The colour coefficients are visual choices for silty inland water.

## What the geometry supplies

`SampleReach` in `simcore/scenery/stream_surface.hpp` keeps the incoming water stage across each row, including the existing seasonal stream profile. It samples the direction at each station and estimates signed curvature over a longer run. At a sharp survey point the directions are averaged over a distance based on the width. Diagonal cross sections extend to the measured perpendicular width within a limited miter. This keeps the inside edge moving forwards at the Rava bridge bend. Inside bends develop wider shelves. Exposed outside banks get more gravel. The shoreline offsets depend on position and are bounded by channel width. They are suppressed alongside fixed quay walls and crossing approaches. The renderer uses a submerged toe, a damp bench and an outer edge tucked under the actual ground. A local segment index of the other drawn channels eases each bank below stage at a confluence. It uses the same effective widths as the renderer at each map scale. The simulation water mask stays unchanged. Small differences between the drawn margin and the simulation are possible.

The first UV set carries the downstream tangent in Unreal's north/east order. The second carries a distance in metres and a current or bank exposure value. Two overlapping intervals move fine ripples downstream while the larger colour variation stays fixed to the bed. Motion slows at the margins. Pond profiles have no downstream speed. The river shader retains wind movement. Both the local and country meshes use these materials, with the original ribbons as a fallback when the generated materials are unavailable.

Near the player, a 128 m grid holds the two sloping panels of each eligible bank. The clutter ring finds the nearby panels, samples their triangles and places reeds close to the waterline and smaller tufts higher up. Developed ground and the deep parts of drawn channels are excluded. These short-lived plant instances receive surface lighting but are excluded from distance field lighting, dynamic indirect lighting contribution and ray tracing.

## Town and factory ground

Neighbourhoods share paving stock in blocks of 175 m. Market courts draw from setts, flags or cobbles. Estate entrances use flags, broomed concrete or asphalt. Service lanes, gravel loading spurs and street repairs use separate strip and detail layers. The road material adds irregular weathering, variable slab tones and joint wear. A second ground treatment covers trodden aggregate, dusty back lots and verge vegetation between paved areas.

Seven works plans use site-relative metre coordinates, including the works bearing. `works_plan.hpp` keeps the shared perimeter entrances, then varies the hall axes, bay counts, stacks, open stock courts and loading spurs. The engineering shed at Csepely now has four catalogue-sized hosts. The foundry, textile, sugar, kiln and mill yards have their own production arrangements. Sector selection follows the named works across districts. Additional loading pads must clear the other surfaces and pass a ground survey. The plant plans are fictional planning decisions for these sites.

## Regeneration

1. Follow [the runtime guide](PANNONIA_RUNTIME.md#regenerate) to rebuild the layout adapter, placement plans, road and model materials, and native checker. Recompile the adapter after changing the works plans. Existing source textures and packed model data can be reused.
2. Build SAM3DEditor for Win64 Development. Execute `tools/ue_river_material.py` through the Unreal Python commandlet. Run `tools/ue_pannonia_scenery.py` with `PANNONIA_GROUPS=R` for changes to paving alone. Rebuild `tools/ue_build_ground_material.py` with `SAM3D_GROUND_REUSE=1` if the texture arrays already exist. As in earlier passes, generated content in PannoniaScenery and PannoniaGround stays outside Git.
3. Use the [earlier offscreen capture settings](WATERFRONT.md#reproduce), changing the set to `-SimShotSet=reaches` and the output folder to `out/reaches/shots`. Keep the earlier images under `out/waterfront/shots` for comparison. Use `python tools/atlas/reaches.py` for the slider and optional per-view frame timings, `python tools/atlas/towns.py` for the town plans and `python tools/atlas/waterfront.py` for the asset audit.

## Checks

The C++17 header check passed with warnings as errors. The 15 ground tests include new assertions for flow direction magnitude, stage continuity, quay edges, standing water, open confluences and the Rava bridge turn at both map scales and clearance of factory halls, chimneys and haul roads. The regenerated dry plans passed the native cache checks with zero skipped assignments and nine connected service drives in each. The placement verifier passed for these four plans and the wet range variant.

| Layout | Quays | Matched road strips | Clear openings | Model instances |
|---|---:|---:|---:|---:|
| Kesmark | 6 | 9,922 | 10,100 | 190,722 |
| Dombas | 6 | 9,952 | 10,144 | 191,283 |
| Rava dam | 7 | 9,960 | 10,169 | 191,806 |
| South | 7 | 9,952 | 10,160 | 191,512 |

Relative to the previous waterfront pass, the range kept its six terminal locations, their cargo functions and the original non-industrial replacement sites. All previously used catalogue keys remain active. The four full-size engineering shops and six gravel approaches introduce B008 and R018. The dry plan uses 85 buildings, 174 props and 28 materials. The wet variant adds one surface. The 25 markets now have 13 sett, 11 cobble and one flagged surface. There are 13 additional loading pads at factories and stations.

The three Unreal 5.8 material commandlets logged successful Python execution and saved the requested assets. They also exited with status 1 due to the project's existing GameFeatureData configuration error. Check the script result and material diagnostics in the Unreal log when regenerating these assets. The editor build completed in Win64 Development.

A separate survey of the generated Kesmark layout sampled 59,004 river cross sections before quay and bridge overrides. All 539 longitudinal edges checked within 200 m of the bridge turn advanced downstream. The survey found 59 bank midpoints inside another channel across 33 strip IDs. In all 59 cases the three corresponding bank vertices lay below their own water stage. This checks sampled bank stations. It cannot detect every possible triangle intersection between stations.

## Unreal capture

The dry Kesmark offscreen game used both native materials on the district and country river meshes. The run loaded 259 instancing groups, 189,070 collision instances and 80,388 surface patches with zero stale placements. All six terminals retained access. The wheel traces covered 948 points with zero gaps, and all 474 car sweeps cleared the deck and ramp. These checks cover the central drive through each terminal.

The comparison page pairs 18 views with the earlier waterfront pass. The low channel, bank, weaving works and foundry add four new views. The numbers below are medians of 18 per-view means for 1280 × 720 offscreen captures in milliseconds. Each mean covers 1.5 seconds before capture. These samples describe short, stationary views. A sustained drive remains unmeasured.

| Capture set | GPU | Game thread | Render thread |
|---|---:|---:|---:|
| Previous waterfront | 12.39 | 13.39 | 17.24 |
| Current rivers and yards | 12.46 | 12.83 | 16.47 |

Across the matching river and port views the GPU median was 13.93 ms, previously 13.44 ms. The slowest of the 22 final views averaged 16.70 ms over the bridge. The fixed-camera comparison also confirmed the folded gravel spur at the inside of the Rava turn is gone.

The first two bank captures measured 81.49 and 77.08 ms on the GPU. Lumen spent 65.27 and 51.59 ms updating 300 cards on the individual profiled frames. With the [moving clutter ring excluded from that lighting work](../agents/notes/clutter-ring-lighting.md) and the new planting pattern, successive runs measured 14.55, 14.24 and 14.47 ms. Wet surfaces still receive reflections. The change is local to the grass and reed components.

Cesium metadata, GameFeatureData and experimental Python startup errors remained in the log, along with the virtual shadow map warning for non-Nanite geometry. Check those separately. The existing [scenario-coordinate issue](TOWN_PLANS.md) is outside this pass.

## Limits

The flow animation uses local slope and bends as visual cues. It has no hydrodynamic solver, floating-body response or dynamic wakes. The generated geometry still has some sharply defined material edges where the bank meets the terrain. At long range some vegetation cards are conspicuous. Review these transitions, the repeated paving at large market squares and the amount of open, undressed yard space around each works before treating every location as finished.
