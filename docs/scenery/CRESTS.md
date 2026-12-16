# Pannonia exterior review, pass 20

Open `out/Fleet/Crests/index.html` for the previous and revised models, the photography and the paired Unreal views. The older Portraits and Carriers pages retain their earlier starting points. The interactive viewer uses the immediately preceding version for these 30 entries.

## Scope

- Nine upper silhouettes received new roof contours, stowage, seams and canvas forms. The 21 existing landmark cameras were reused. Twelve have a recorded fit error above 20 pixels. The error belongs to the original camera fit and does not measure the new mesh.
- Thirteen vehicle entries received new body geometry with individual profiles and wheel layouts. The 26 new reference views use approximate camera angles and shared framing for the two renders. The photos retain their own framing. The fictional stand-in uses a related body. Museum photographs, period views, public 3D previews and scale miniatures are mixed. See the [credit register](CREST_SOURCES.md).
- Eight standalone scenery entries received stylised covered shapes and two studio angles apiece. No photographic reconstruction is claimed for these. The covers and the simplified tops on several vehicles remain obvious at close range.
- Public model previews served as visual checks. All geometry is original. The display animation uses the existing five-second loop. Simulation and gameplay code are unchanged.

## Review and verification

The Blender pose and GLB checks passed for all 30. The wheel clearance test reported zero outer tyre contacts on the 22 vehicles. The shell check found positive signed volumes for 30,958 shells. Runtime mesh checks include three levels of detail and the separate rotating scenery mesh.

The Unreal Engine 5.8 offscreen gallery produced 140 distinct 1600 × 900 captures across 70 entries. The audit verified the expected runtime assets and field material. The engine log also contains Cesium, GameFeatures and Python ToolsetRegistry startup errors. The review covers the gallery scene, not full gameplay. The studio and Unreal images show that cab glass, large uninterrupted panels, and clean edges still need close-up work.

The gallery checks compare both revisions in 63 studio views and 60 Unreal views. Chrome decoded 293 images, checked the filters and narrow layout, and verified reversible 3D swaps on 30 entries. The fixed-camera test passed on all 70 entries.

## Refreshing the review

Preserve the existing `Crests/Before` snapshots before making another revision. The core generation scripts are `tools/blender/pannonia_fleet.py` and `tools/blender/check_fleet.py`. The nine refreshed silhouettes use `tools/blender/portrait_views.py` with the line camera tags.

Run `python tools/exhibit_cameras.py` for the additional 42 cameras. Render `tools/blender/exhibit_views.py` in Blender background mode once with `-- --previous` and once without arguments. Regenerate the Unreal gallery and run `tools/audit_fleet_frames.py` on the completed editor log. Pass the local photo root containing the Lines19 and Crests20 folders to `python tools/exhibit_comparison.py`. Finish with `tools/review_fleet.py`, `tools/fleet_viewer.py`, `tools/check_portraits.py`, `tools/check_carriers.py` and `tools/package_fleet.py`.
