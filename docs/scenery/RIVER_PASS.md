# Pannonia rivers and mountain passes

15 December 2026 · [Terrain roadmap](TERRAIN_ROADMAP.md) · [Landscape materials](REALISM_PASS.md)

## What to look for

1. Follow the Rava from the northern boundary through its gorge and reservoir. Its water stands at 135 m in the impoundment and drops to 118 m below the dam. It passes Kesmark and meets the Tisava at 98.4 m, then the Vesna near 98.16 m. The Dubna joins farther south. The Rava leaves the country at 92.85 m.
2. Trace the other basin from Lake Siro. The inlet and outlet meet the same 110 m lake surface. The outflow joins the Orlava, which feeds the Lenta and the southwest outlet. The Rava and Tisava enter from beyond the border. The atlas marks these as inflows.
3. Look up the Vysoka and Radna valleys and the Cerna high ground. Bands of steep exposed rock interrupt the forest. The regional terrain carries the steep faces. Short broken ledges are Unreal scenery, clustered along the contour, kept away from settlements and transport and water corridors. Their meshes use the map's collision setting for queries, are batched by tile and culled at 16 km.
4. Check the southwest railway on the north side of the massif and the approaches to the valley. Compare both routes on the same terrain. Check Hollos and the Rava plain for grassy headlands, hedges and fallow edges.

## The capital and the western loops

The Rava now measures 416.3 km. The Bela winds around the northern foothills and across the western plain. The Vrana and Lenta swing out through wider valley floors, and the Siro outlet follows the edge of the karst. The short reach at the existing Kesmark bridges stays fixed.

The Javor Range north of the pass and the Kralovo massif to its south rise immediately east of the capital. The new Jasna drains west into the Rava and the Bystrica drains east into the Tisava. A short saddle separates their headwaters. Both the northeast road and railway approach it along the valley. Regional routes and the tunnel deck are scenery. The transport graph keeps the through connections.

In simcore/scenery/pass_tunnel.hpp, JavorTunnel finds the two hillside intersections on each route tangent and rejects insufficient overburden in the interior. The sampled road deck runs 4,001 m at 0.148% grade and the rail deck runs 4,005 m at 0.143%. The Unreal strips descend under the terrain with arched entrance hoods, retaining walls and dark recessed backs. The elevation grid and its collision remain continuous. The tunnels cannot be driven through. Click the Javor Range in the atlas and zoom in to see the dashed bores. In the 3D viewer use Javor pass and Western meanders.

## How the geography fits together

The 21 named lines cover 2,086.7 km. Their points run downstream. Each stage_m entry is the elevation of the water surface in metres at the matching point. Linear interpolation gives the water level between points. The profile may remain level at impoundments. Keep the common level when editing a confluence, including a tributary joining between two points. Update the shared Kesmark reach in both maps. The map renderer uses the point order for arrows. Diagnostic drainage paths include seasonal streams and remain a separate layer.

The headwaters follow low paths through the sampled relief. The long profile constrains the channel bed and shapes the banks, including the transition into the plain. These are designed elevations for fictional geography. Discharge, flood frequency and sediment transport have not been modelled. Small seasonal brooks can disappear behind local rises. The country mesh still limits the silhouette of narrow ravines and the visible width of water is exaggerated in overview views.

Road and rail alignments are stored in the map. Candidate bends were assessed against slope, height, wet corridors, lateral displacement and change of grade, with a stronger penalty for rail. Fixed route endpoints, Kesmark bridge approaches and settlement positions were retained. At intervals of up to 200 m on the final 125 m relief sample, cumulative absolute elevation change along the 30 edited roads fell from 96,224 to 78,644 m. The five rail lines went from 11,775 to 7,775 m. The southwest railway's sampled high point fell from 1,342 to 235 m. This measures terrain under the alignments. Cuts, tunnels and civil engineering limits still need individual review.

The ground shader uses a common distorted coordinate for regional farm parcels and their crop pattern. Low-frequency bends grow stronger on slopes. Grass and scrub margins widen at wet banks, steep land and towns. In the close grids the field coordinates stay aligned with standing crop geometry. The margins do not change simulation field IDs or trim every upright stalk.

## Repeating the checks

* Run the country map, ground, world map, ground layers, dressing, realism and district tests. The river test samples profiles at intervals of at most 125 m, checks the bed against the surface and checks that every interior mouth meets a receiving water at the right level.
* Follow [the sampling instructions](COUNTRY_PASS.md#review). Keep paired copies of the earlier relief and map as out/start-relief.bin and out/start-pannonia.json if comparing versions. Run `python tools/atlas/watersheds.py out/start-pannonia.json` after sampling to compare alignments. Omit the argument to check just the current profiles and transverse intersections.
* The print map out/Pannonia-Rivers.png shows the drainage systems and longitudinal profiles. Open out/Pannonia.html and select a river or click its line for the profile and fall. Drag the comparison slider to show the earlier terrain and transport. In out/Pannonia-3D.html use the Rivers toggle and the viewpoint list.
* Regenerate the material with tools/ue_build_ground_material.py as in the landscape pass. Follow [the combined capture instructions](PANNONIA_RUNTIME.md#regenerate) for the 41 views in out/combined. Keep the previous 18 screenshots in out/realism for the comparisons. For a quick check of the road and railway entrances, use -SimShotSet=portals in place of the combined shot flags.
