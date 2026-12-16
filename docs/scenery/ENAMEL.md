# Pannonia exterior art · Enamel studies

Open `Enamel/index.html` from the Fleet folder after extracting the archive. The gallery works locally. The **Clay** filter strips away the paint for a clearer look at the forms. **Unreal** shows the engine captures. Select **Explore in 3D** to move the camera or switch between the old and new models. Each revised model includes an editable Blender file and a GLB.

## What changed

- The OSA has a continuous lower body, reshaped nose, recessed glass, wipers, lamp guards, wheel arches, new tyres, rear deck and revised roof silhouette. The paint carries fictional markings, chips and vertical streaks. Six saved views accompany the studio comparisons. Other saved exterior views and two earlier art previews informed the visual review.
- The two Strela bodies share one local upper sculpture by art direction. Body colours and mounting heights vary. This design choice makes no historical claim about interchangeability.
- The SA-2, SA-3 and SA-6 scenery sets each have their own painted display miniature. The corresponding transport scenes reuse the same artwork at their existing scene scale. Markings and profiles are stylised.
- All nine entries keep their previous animation groups. The display loops are cosmetic. No equipment behaviour or simulation settings changed.

## What was checked

Each before and after studio pair uses the same camera. Photo angles were estimated by eye. Framing, dates, paint schemes and poses vary. The three detail crops for the OSA and the final view for each other subject are intentionally tight.

The nine Blender files passed the loop checks and the positive volume test across 14,095 shells. The seven vehicles passed the static tyre clearance test. Both exported Strela upper meshes contain 12,460 matching triangles in local coordinates, within floating point precision.

Unreal Engine 5.8 rendered an overview and a close view per entry with the fleet material. The standard close camera aims at the vehicle body and can miss the upper artwork. Use the last studio view or the orbit viewer to see that detail. The gallery captures passed despite Cesium, GameFeatures and Python startup errors elsewhere in the project.

## Reproduction in the art checkout

The nine keys and studio views are in `tools/traces/enamel_views.json`. The generator routes these subjects through `tools/blender/enamel.py`. Preserve the old artwork, mesh buffers, engine frames and frame map under `out/Fleet/Enamel/Before` before replacing any exports.

1. Run the fleet Blender generator and `check_fleet.py` for the selected keys. Run `python tools/check_enamel.py` after exporting both GLBs.
2. Run `python tools/enamel_cameras.py`. Render with `tools/blender/enamel_views.py` once for the new versions and once with `-- --previous`. Run `tools/blender/enamel_clay.py` for the clay views.
3. Run the Unreal fleet gallery, audit the frames, then rebuild the inventory with `tools/review_fleet.py`. Use `tools/enamel_comparison.py` with the local photos directory as its argument. Run `tools/fleet_viewer.py` to package the interactive views.
4. Run `tools/package_enamel.py` with an output directory to build the nine-entry review. The zip writer requires a fresh destination filename.
