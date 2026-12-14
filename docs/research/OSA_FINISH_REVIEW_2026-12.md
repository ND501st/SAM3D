# Osa cabin art • floor, lining and upholstery

Second review, 14 December 2026. This supersedes the broad recommendation to keep the interiors unchanged in the [first review](CABIN_ART_REVIEW_2026-12.md). Keep the current source lineage. Rework the way the pressed floor and lower painted shoulders catch light, then separate the textile materials. No production art was changed.

## Establish which model is on screen

The comparison baseline is main at `fc09ece26c262669490238f77434e25f730d3e28`. The FBX was last changed in `8df26c0` on 14 November. Unreal imported the updated artwork in `d974e34` on 16 November. The October branch contains a substantially simpler floor. Its preview cannot establish missing forms in the November art.

Run `python tools/check_cabin_checkout.py --ref origin/main` in this checkout before treating it as a baseline. Use `--root` to check another local tree. The command uses a local ref without fetching anything. For this exact study use `--ref fc09ece26c262669490238f77434e25f730d3e28`. It checks committed LFS records and actual files, including the MD5 embedded by Unreal. A deliberate art experiment can differ from the baseline. Investigate a failed check before replacing anyone's work.

| Check | Observation |
|---|---|
| FBX and Unreal package | SHA-256 prefixes `fae1d497bf38` and `54b61606b73f`. The package records the FBX digest `36fb292de9ebb9a30a3dd9d6f509056c`. |
| Blender source | With bevel and triangulation evaluated, the hull and its exported mesh both have 40,914 vertices, 43,513 polygons and 18 material slots. The sorted distribution of normalised vertex distances from the centroid matches. This checks geometry consistency. It cannot prove that every edge and face matches. Both checked seat meshes also agree. |
| Checkout comparison | 321 LFS files checked per tree across cabin_interior, cabin_parts, cabin_textures and Unreal's Cabin folder. The research, build, play and book trees each pass. |
| Shader inputs | The Grime, PaintN, RibN and VinylN 1024-square source images match their Unreal import digests. Material instance packages reference the normal textures discussed below. |
| Render evidence | Neutral Blender studies isolate surface relief. Material selection, lighting and visibility differ from the game. The archived 16 November game captures have no pinned binary ID. No fresh Unreal cabin render is claimed. |

## Decisions by surface

| Priority | Evidence and discrepancy | Art test and acceptance |
|---|---|---|
| 1 • Pressed aisle | G061 g093-c shows shallow rounded ends, a continuous shoulder and patches of abrasion following the contact path. The current relief renders as separate square-edged panels and slender straight strips. Game frame 13 shows straight dark joins. | Compare one short run of softened pressed transitions with the original. Hold finish and camera fixed. The raised path should read as a continuous formed sheet under light from either side. Repeat in the complete game scene before approving. |
| 1 • Wheel rises | g087-c, g088-b, g083-a and g092-a support a raised shoulder with planes, softened crests, rim polish and dark boundary wear. The model has mirrored front rises with a short faceted roll and a separate cap. The aft rise has a broad slope. | Retain the broad break. Test the top highlight, toe shadow and cap seam in close-up with a moving light. Keep angles that read as folded sheet. Avoid extrapolating an unseen opposite side, or making every rise a round tunnel. |
| 1 • Rubber | g083-a and g083-b show long parallel ribs, dull troughs and abraded edges. Both game mats already carry ribs in the mesh. At the importer's default tiling, the texture spacing differs from the mesh. This may cause interference. | Compare current shading with the rib normal disabled on the two ribbed surfaces only. Check stills and slow camera motion at two distances. If a second pattern disappears, keep the moulding and use a fine, directionless rubber normal there. |
| 2 • Coating | g093-c and g098-a show both pale patches and directional scuffs. The shared grime recipe primarily darkens the paint. | Try a local mask that changes gloss and lightens rubbed-through areas separately from dark residue. Keep larger undisturbed areas. Use neutral paint swatches in the same light. |
| 2 • Upholstery | g088-a/b show broad cushion dimples and polished rolled edges. Frame 19 shows a dense, even grain across the seam. The current cushion has a strong planar inset. | Introduce a gentle crown, restrained creases and seam compression before increasing texture detail. Compare the highlight width at seated viewing distance. |
| 2 • Canvas | g088-c and g094-d show slack corners, a soft edge binding and an irregular flap. g095-c and the Shaw photo show webbing bending under its own weight. The model uses a stiff rounded flap and straight runs. | Give canvas a woven normal separate from vinyl, reduce hard-edge uniformity and test a single gravity-driven fold. Keep the existing frame. Compare silhouettes with texture off as well as on. |
| 3 • Loose textiles | g082-b shows a gathered curtain and g096-a a hanging soft fold. The October and November material in the archive does not establish the exact period state of every textile. | Reuse one restrained folded textile only where it can be seen at playing size. Keep later stickers, incidental debris and personal clutter out of the baseline. |

## Reproducible texture findings

The two mats have 77 long, level crest patches in the FBX sample. The longer edge follows V. Grouping by UV span yielded 38 and 37 adjacent intervals. Median U spacing multiplied by the 128-cycle peak of the source normal's red channel gives **1.805 and 1.819 texture cycles per interval**. This is a predicted risk of interference. It does not establish visible shimmer in the final game, where mip selection and filtering matter.

The [importer](../../tools/ue_import_cabin_interior.py) assigns VinylN to both Canvas and Vinyl_Olive, with different tiling and strength. The [texture generator](../../tools/cabin_textures.py) uses cell noise for this grain. A rougher, finer copy still lacks directional weave. For the shared grime term alone, applying the importer's formula to the uncompressed mask gives median base colour reductions of 7.8% for the steel floor and 3.1% for the interior paint. This does not measure screen brightness.

## Evidence limits

- The [holistic research](../OSA_INTERIOR_HOLISTIC.md), sections 15, 24–27, 30 and 37, is chronological. The early flat-floor description predates later modelling work. The diagram discussed in section 24 omits local floor relief. The [section trace](../../tools/traces/osa_interior/shell_section.json), [floor artwork](../../tools/blender/cab_floor_trace.py) and [shell record](../../data/cabins/osa_ak_shell.json) distinguish broad forms from estimated contours. Use photos for appearance. Do not derive hidden contours from a schematic.
- The [book index](OSA_BOOK_WWP_2026-11.md) uses scan IDs. Subtract two for the printed page. The photos show preserved examples. Keep observed wear distinct from a period finish.
- The [Air Combat Command gallery](https://www.acc.af.mil/News/Article-Display/Article/1063030/an-up-close-look-at-the-20th-fw-mission/) confirms the [Shaw photograph](https://media.defense.gov/2017/Jan/26/2001690923/1200/1200/0/170120-F-DV125-019.JPG) was taken on 20 January 2017. It supports the contrast between dark olive upholstery and relaxed tan webbing. The [museum gallery photograph](https://opisybroni.pl/wp-content/uploads/2021/07/full-17362-54334-_3226503.jpg) supports a dark painted overhead surface and a fabric edge. Neither gives a calibrated colour standard.
- This is an art and version review. Equipment identification, technical placements and operating procedures are outside its scope. No reference scans or private paths are included.
