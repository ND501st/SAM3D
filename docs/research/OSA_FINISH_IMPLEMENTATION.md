# Osa interior artwork · 14 December 2026

The [finish review](OSA_FINISH_REVIEW_2026-12.md) compares the November game art with selected G061 interiors. This branch implements its visual changes. The original reference revision is `fc09ece`. The artwork is an interpretation of photographed surface appearance. It does not establish exact historical geometry.

## What changed

- The aisle is a single closed relief mesh. The first trial inherited a rectangular slot because its six pieces changed height independently. The second pass blends those transitions and the ends of the pressed ribs into one sheet. The left and right raised areas and the rear shoulder now have rolled ends. The deck wraps around the opening in one rounded piece. Broad shapes are based on the existing game model. Softening, the depth of the visible recess and the falloff are visual choices informed by g093-c, g095-d, g087-c and g092-a.
- The two mats keep the geometric ribs and use fine non-directional rubber detail. One packed aisle mask separates abrasion, polish and dirt. Its projection uses the mesh coordinates before recentering. The mask includes a single wear path and uneven scuff lengths. It is an artistic sample, without baked lighting.
- The pads have compression, a rolled edge and softer grain. Pouches have shaped flaps, binding and uneven tension. Woven strips replace straight round straps. The tied cloth is a game-art estimate inspired by the drape in g082-b. The reference views g083-a/b, g088-a/b/c, g093-a, g094-d and g095-c/d offer different conditions and camera angles. The cloth treatment does not establish a period arrangement.
- Five dedicated instances isolate these materials. The aisle alone uses the new master with the packed mask. Existing shared normal maps and unrelated material instances retain their original settings. Relative Blender texture links use the sibling texture directory.

## Verification and rebuilding

From this branch run `python -B tools/check_cabin_checkout.py --ref HEAD` after committing the art. This compares the physical files to the art revision and verifies six Unreal import digests. For the original assets run the default check in a clean November-based tree with the latest fetched main. A baseline mismatch is expected on this branch.

Generate the textures first with `python tools/cabin_textures.py --only details`. Build the Blender source with the existing interior generator in Blender 5.2. Only three exported objects changed. The generator's normal full build writes the source file and other exports. For a selective FBX export pass `-- --only SM_OsaHull,SM_CabSeat,SM_OperatorSeat` to the generator. Its selective mode leaves the saved Blender scene alone.

For an editor rebuild use the texture and finish steps at the top of `tools/ue_import_cabin_interior.py`. Import SM_CabSeat alone to preserve its full non-Nanite mesh, then SM_OperatorSeat and SM_OsaHull together. Check the import root before saving. The static mesh editor subsystem is required for the original hull distance field setting. The isolated editor reload validated 35 material slots, the original Nanite choices, distance field resolution scale 8, the new mask and normal-map settings.

| Export | November triangles | Revised triangles |
|---|---:|---:|
| Floor and lining in SM_OsaHull | 80,044 | 98,542 |
| SM_CabSeat | 6,624 | 16,056 |
| SM_OperatorSeat | 2,088 | 8,860 |

A reverse-angle editor check showed a gap under the front return. The rim now follows the wall continuously on both sides. A fixed-camera material comparison at two distances showed a dotted second pattern with the old rib normal. The fine grain preserves the single set of geometric ribs.\n\nThe three bounds and pivots match at the precision of the manifest. Reimported FBX and evaluated, cleaned Blender source agree on polygon counts, material names and vertex positions in both directions. Twenty-seven other Blender mesh objects kept their names and vertex counts. Both seats are closed. The full pre-existing hull export has 146 non-manifold edges before and after. None occur on the new dedicated surface slots. This is not a global cleanup of the remaining artwork. The increased triangle count needs profiling with the full scene.

Close-up renders use isolated lighting. Removed upper faces can leave misleading angular fragments in low section views. Check intact surfaces before changing them. A production game session, frame-time comparison and moving camera test remain separate from the editor asset checks. No controls, gameplay, simulation code, collision settings or placement data changed.
