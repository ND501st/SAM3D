## BTR-60 and M2 exterior review

Start at `out/Fleet/Portraits/index.html` after building the local review package. The [photo register](PORTRAIT_SOURCES.md) records each view. The two BTR entries use the PB interpretation of the project's generic name. The M2 study uses early photographs from 1983 to 1987. The original catalogue dimensions inform scale. The body shapes are artistic estimates.

The seven archive frames use independent perspective solutions and show the complete meshes. The low BTR view and the Bradley rear view informed adjustments after the first mesh pass. The board reports point reprojection errors at 960 pixels. They measure framing and local correspondence. They do not establish full silhouette accuracy. The Bradley detail is a tight crop with the largest error. Crew, open panels and vehicle pose also differ. The BTR nose and rear roof transition, and the Bradley shoulder and upper contour still merit visual review.

### Rebuild

Use the normal fleet environment and its existing finish maps. Keep the previous GLBs and Unreal screenshots with their frame manifest in `out/Fleet/Portraits/Before` before replacing the models. The gallery uses those for the older comparison state.

1. Run `blender -b --factory-startup --python-exit-code 1 -P tools/blender/pannonia_fleet.py -- btr60 btr60_rebels m2`. Run the same command with `check_fleet.py` and `carrier_clearance.py` in place of the generator. The gallery animation uses the existing rigid object loops.
2. Run `python tools/portrait_cameras.py` and `blender -b --factory-startup --python-exit-code 1 -P tools/blender/portrait_views.py`. Do not hide upper meshes. The local photo folder is named Portrait16. Save 960 px Commons previews there under the source names recorded in `tools/traces/portraits.json`.
3. Capture the full game gallery with FleetReview and audit it with `tools/audit_fleet_frames.py`. Use the verified frames in Detail. Run `python tools/portrait_comparison.py <parent-of-portrait-folder>`, then the fleet inventory, viewer, shape check and packager.
4. Check the paired frames in the local review and switch between Previous and Revised in Orbit. Both meshes use the same camera, lighting and frame. The main gallery's Compare action goes back to the earliest studio version.

No third-party model files or textures are needed. The public preview links are secondary visual sources.


### Additional individual studies

The M113, Saurer 4K 4FA, BTR-70 and M3 are built in `tools/blender/study_bodies.py` using the existing fleet generator. Use the four asset IDs `m113 saurer_4k4f btr70 m3` for the rebuild, rig and clearance checks above. The M3 uses the Bradley shell with a separate aft profile and stowage. Both five-wheel profiles have two fewer animated wheel objects than the previous versions.

The [register](PORTRAIT_SOURCES.md) identifies the individual images. For these entries use Studies17 next to Portrait16, with the numeric JPEG basenames from `tools/traces/additional_views.json`. For corresponding previous renders, run the camera renderer again with `-- --previous austrian aFront minsk saumur bLow usFront usRear usSide mEarly mSide mBack`. Always use the same camera for both meshes. A new photo series needs new camera points.

Each of the eleven additional views is paired with both Blender revisions. The front Saurer and side M113 exhibits have different roof treatments. The M3 photographs show an open rear or a later load. The BTR front panel differs between the displays. A fit over 20 pixels RMS is labelled loose. This image-space warning is separate from mechanical clearance checks. Run `python tools/check_portraits.py` and `python tools/check_carriers.py` after the audited Unreal capture.

### BMP and Marder studies

The four scene IDs are `bmp1 bmp1_warsaw_pact bmp2 marder`. Their exterior art in `tools/blender/profile_bodies.py` uses the existing fleet exporter and display nodes. The two BMP-1 finishes share the main body with distinct roof panels, edges and stowage. The BMP-2 shares lower geometry. The Marder has its own shell, wheel layout and pressed skirts. The upper silhouettes are simplified.

Place the credited JPEGs in Profiles18 alongside Portrait16, using the numeric basenames in `tools/traces/profile_views.json`. Run the camera and render commands above. For the two matching renders use the same set of tags `dSide dFront dRear eastFront eastRear twoFront twoRear twoBow rhein hamburg kiel` with and without `--previous`. Preserve the previous Blender scenes and Unreal frames in Portraits/Before first. The board links each mesh to the original credit and terms via the photograph.

The photographs include later exhibits and period scenes. Four views have landmark errors above 20 pixels RMS at preview size. Treat eastFront, twoFront, twoBow and hamburg as approximate. The most useful checks are the BMP-1 side, both eastern rear quarters and the two wider Marder photographs. Focus on the body silhouette, as the vehicle loads and poses differ. The Marder preview is stylised. Its period photographs carry more weight.

### Nine further vehicle exteriors

Use `m1 m60a3 leopard1 leopard2 t55 t55_rebels t72 t64 sk105` for the generation, GLB and wheel checks. Keep the prior Blender files, GLBs and Unreal frames under Portraits/Before. The original scenery meshes in `tools/blender/line_bodies.py` use the existing game envelopes, with the two T-55 entries sharing the underlying body. Their stowage layouts and paints differ. These are estimates made against selected photos with the original display animation. The new optional track path in carrier_bodies follows the end wheels for this group only.

Store the numeric JPEGs from `tools/traces/line_views.json` in Lines19 beside Portrait16. Run the camera solver, then render both revisions with the tags `maple swiss elm sign snow bridge summer copse field heath park arch wall grass yard prairie hall curve terrace vienna aisle`. The gallery option **Photo + both revisions** shows the previous and revised Blender scenes at the same camera pose. Unreal pairs are separate overview and close-up captures. The web viewer uses the local credit and licence details from the photo register.

The two M1 groups in the field partly overlap, and the 1981 picture gives a clearer front view. The M60A3 profile includes an obscuring road sign. For Leopard 1 the photos show grass and motion blur, and the 1A4 scan preview is a related body reference. The T-64 and SK-105 have side and oblique museum pairs. The T-72 exhibits differ in side sheeting. The Dutch rear view for Leopard 2 has a sloping horizon. Its camera uses a weak elevation constraint to keep the deck visible. Museum paint, stowage, poses and the simplified upper shapes differ from the photos. RMS above 20 px is flagged. RMS measures projected landmark error in the photo.
