# Pannonia exterior art · Cab and finish

Open `Glazing/index.html` inside the extracted Fleet folder. **Guides** toggles two comparisons at the top. The first reproduces the supplied red roof outlines on both renders. The second traces the earlier glass on both side views. Select a render for its clean full-size version, or choose **Explore in 3D** to move around the model and switch versions.

## OSA

The earlier side pane continued back into the bodywork. In the revised model both side panes are shorter by 41% along the vehicle, with a higher sill and a smaller top edge. The percentage compares the old and new game meshes. It is not a historical measurement. The seals, visor, glazing, mirrors, front lights and painted seams have been redrawn.

A low painted rise now runs from the cab visor up to a short crest. Separate faceted panels stand beside the upper body. The geometry follows the supplied marks and is visible without textures in the clay view. The vehicle retains its existing olive finish and display animation.

The camera for the marked view uses 21 hand-picked landmarks on the cab, body and wheels. It is an approximate perspective fit. The median projection error for the initial fit was about 17 pixels in a 1,144-pixel-wide view. The guides help show residual differences in the slope, crest, end corners and trim. The source photograph is kept out of the package. Five saved photographic previews appear with their credits, and the additional museum photos are listed in the source register.

## Other artwork

The OSA case artwork has three separately shaded volumes per side, softer outer edges, inset colour fields and small decorative marks. The SA-2, SA-3 and SA-6 game miniatures have new surface bevels, raised painted motifs and curved colour bands. Each transport scene shares the same decorative art as its corresponding display. These are original nonfunctional sculptures with fictional markings. This revision makes no changes to game logic.

## Checks and reproduction

The seven models retain their existing animation nodes. Both sides of the exported glass were checked at all three levels of detail. The static tyre clearance test covered the five vehicle bodies. Positive volume tests covered 16,905 separate mesh shells. The detailed OSA mesh has 145,836 triangles. In the side render the sampled glass and adjacent olive paint averaged 48 and 93 on an 8-bit grayscale range. These values apply only to this studio lighting.

The archive includes the revised editable Blender files, GLBs, before and after WebGL views, and the comparison gallery. The full checkout also retains the previous exports under `out/Fleet/Glazing/Before`.

1. Preserve the previous files and engine captures before a new export. Model keys and camera data are in `tools/traces/glazing_views.json`. The source art is in `tools/blender/enamel.py` and `tools/blender/coachwork.py`.
2. Run the Blender fleet generator and `check_fleet.py` for those keys, then `tools/glazing_cameras.py` and `tools/check_glazing.py`. The latter projects the old and revised pane boundaries into the side view.
3. Run the Blender scripts `glazing_views.py`, again with `-- --previous`, then `glazing_clay.py`. Give Unreal a separate run to avoid memory contention.
4. Check the seven engine bindings with `tools/check_glazing_frames.py` using the gallery frame directory and editor log as arguments. Audit the full set of gallery captures, run `tools/review_fleet.py`, then `tools/glazing_comparison.py` with the local photos directory. Rebuild the orbit files with `tools/fleet_viewer.py`. The compact archive writer is `tools/package_glazing.py`.
