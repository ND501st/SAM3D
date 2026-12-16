# Pannonia exterior art, pass 21

Open `out/Fleet/Forms/index.html`. The menu selects an entry. Each studio row shares a camera across the two Blender versions. Clay isolates geometry under neutral lighting. Unreal shows wide and close views of both versions. Use Explore in 3D to compare the revisions from any direction. In the standalone archive the path starts at `Fleet/Forms/index.html`.

## What changed

| Entries | Visual changes | Limits visible in review |
| --- | --- | --- |
| s75_radar, s125_radar | Separate transport silhouettes, asymmetric forms, curved and framed surfaces, new paint | The original game staging and photographed display poses differ. |
| son9_radar, son30_radar | New short and long body profiles, wheel surrounds, doors, seams and curved roofs | The second entry uses related museum trailers as analogues. |
| p14, prv11 | Custom curved open surfaces and supporting silhouettes | The existing in-game shelter footprints are retained. |
| p15, p18, p19 | Individually composed upper silhouettes, roof trim, revised contrast on open frames | Some references are wide collection views. The relative directions of the body and upper artwork vary with pose. |
| p40 | Cab profile, window and door details, a curved open frame and revised display pose | Fine lines lose contrast against bright backgrounds. |
| kub_radar, kub_launcher | New upper contours, body panelling, roof rails, rounded edges and recesses | The tops are simplified scenery. Studio renders use fixed display poses. |
| osa_9a33, dummy_osa | Reshaped nose, window planes, less reflective glass, cut-away wheel arches and side panels | The stand-in is an invented variant. Its three reference slots use the related vehicle. |
| strela1_9p31, strela10 | Distinct wheeled and tracked bodies, revised glass, surface breaks and roof forms | The close-up views still show cleaner edges than the museum examples. |
| zsu_23_4 | New stepped top, rolled shoulders, recessed side panels and a revised rear contour | The largest surfaces could use finer tonal variation. |
| s75_launcher, s125_launcher, zu23, s60_gun | Individual nonfunctional scenery sculptures replace the large continuous covers | Three studio views each, clay and Unreal comparisons. No direct photographic reconstruction. |

The [photo and preview register](FORM_SOURCES.md) covers 49 different photographs used in 51 comparison slots. Only 17 entries have photo rows. The source set includes archive and more recent museum photographs. Eleven entries have secondary artist or miniature preview links. Public previews are for visual comparison only. The mesh artwork was authored locally.

## Accuracy and checks

Angles in `tools/traces/form_views.json` are estimates by eye. For each camera, `tools/form_cameras.py` fits the combined previous and current vertex bounds to one frame. A photo retains its original crop. Do not interpret the resulting side-by-side images as a calibrated overlay or the proportions as measured from a survey. Scale starts from existing game scenery. The changes are visual and preserve the existing animation loops. No gameplay changes were made.

The following checks passed on the final assets.

- Blender pose and GLB export checks on all 21, positive volumes across 25,789 individual shells, and zero outer tyre contacts on 15 wheeled or tracked entries.
- All 26 affected runtime files validated at three levels of detail. The second Unreal 5.8 offscreen run returned 140 distinct 1600 × 900 images for the 70 entries with the field material. Cesium, GameFeatures and Python tooling still emitted startup errors. Those remain unresolved.
- The gallery verifies 63 changed studio pairs and 42 changed engine pairs. The narrow browser layout, image decoding, clay and Unreal filters and 21 reversible version swaps were checked. All 70 models passed seven preset camera checks.

## Rebuilding the review

Keep the preceding version of the affected Blender, GLB, runtime, preview and engine files in `Forms/Before` with its frame mapping. `tools/blender/pannonia_fleet.py` calls `exhibit_bodies.py` and `pavilion.py`. Use the fleet generator, `check_fleet.py`, `carrier_clearance.py` and `fleet_shells.py` from the [fleet workflow](GROUND_FLEET.md). Run `python tools/form_cameras.py`, then render `tools/blender/form_views.py` in Blender background mode twice, once with `-- --previous` and once without. Render `tools/blender/form_clay.py` separately.

Refresh the engine stills and audit the editor log with `tools/audit_fleet_frames.py`. Run `tools/review_fleet.py`, `tools/fleet_viewer.py`, then `tools/form_comparison.py` with the local photo root containing Forms21 and Crests20. `tools/package_fleet.py` builds the portable review. The older comparison pages are historical studio studies. Use the Forms page for this revision's before and after pair.
