# Pannonia • Fleet in motion

Open Motion/index.html. Choose **Alternate frames** to compare two Unreal renders from one fixed camera. Open **Play in 3D** for the five-second display loop. On a rolling vehicle, choose **Drive** and press **Play** to preview a short forward and reverse movement. The slider also scrubs both modes. Blender and GLB downloads are provided for all 70 entries.

The new display and transport studies have side, front quarter, rear quarter and overhead pairs. Outline mode shows the silhouette of each rendered scene. These are original miniature sculpts with an invented profile, layered relief and painted trim. They are not measured reconstructions. The older profile study and previous exports remain available in the project.

## Results

- 70 GLB clips. Each rotation channel was checked at 121 sample times over five seconds. All 678 animated pivots agreed with the runtime index.
- 58 models have 620 wheel nodes in total. The remaining 12 exhibits have no rolling rig. Some wheeled models are trailers or static displays with wheels. A wheel rig does not imply independent driving.
- 14 display nodes rotate continuously and 44 have a short sweep, including nonvehicle props. These are art loops. The five-second preview cycle does not establish real equipment speeds.
- Unreal 5.8 built successfully. The offscreen motion gallery verified a forward step, rest, reverse and return on the wheel components. It checked the other display transforms at a sample pose and on return. All 70 entries produced two distinct 1280 × 720 images using the field finish. Existing Cesium, GameFeatures and Python startup errors were still present.
- The browser rendered the starting pose, a changed pose and the end of the loop for every model. The full list of image pairs and changed pixel counts is in Motion/verified.json.

## Limits

Vehicle roots that use the new Unreal component turn wheels from the distance each wheel travels. Map decorations keep their existing static meshes. Track belts remain rigid. The gallery scripts exercise the visual component directly. No live mission was tested. The display sweeps are independent of gameplay. Target tracking, combat timing, individual firing and reloading, and effect placement are outside this review.

## Reproducing the checks in the project

The Blender generator writes a motion index with each PNM2 export. Run tools/blender/pannonia_fleet.py in background Blender with arguments -- --motion-index to rebuild only the part maps. The index stores vertex and triangle ranges for all three detail levels, plus pivots and source checksums. The renderer falls back to the complete stationary mesh when an index is missing or stale. The actor component uses signed travel, disregards jumps over 25 m and leaves simulation state untouched.

Use the fleet review command with -FleetMotionReview in addition to -FleetReview and direct the captures to out/Fleet/Motion/UE. Preserve the editor log at out/Fleet/Motion/motion-ue.log. Run tools/check_fleet_motion.py, tools/motion_review.py, tools/review_fleet.py and tools/fleet_viewer.py in that order. The local headless checks turn.cjs and page.cjs take the Fleet output directory. Run the former before packaging to generate all 32 comparison images. tools/package_motion.py takes an empty destination or a directory without a previous archive of the same name.
