# Cabin art and reference review

14 December 2026 · SAM3D source baseline `b10244ca73331ae6bf7638a0f4d9d34825bbb3d3`

**Follow-up.** The [Osa finish and version study](OSA_FINISH_REVIEW_2026-12.md) supersedes this initial recommendation for Osa surfaces.

**Initial recommendation.** Keep both interiors as the baseline. The best Osa candidate is one small study of fabric drape and polished cushion edges. The PU-12M needs a repeatable rendering comparison before any art changes. This review covers upholstery, decorative finishes, lighting and evidence quality. Controls, equipment geometry and operating procedures are outside its scope.

## Osa

Astra first compared the archived photos with the art without reading the design rationale. We then checked the later captures and [Claude's modelling notes](../OSA_INTERIOR_HOLISTIC.md). Use the [book index](OSA_BOOK_WWP_2026-11.md) for G061. Printed page numbers run two behind the scan numbers. The [source register](../SOURCES.md) rates the photographs and prose separately. A preserved example can show how material folds while leaving its period colour and condition uncertain.

| Evidence | Reading | Decision |
|---|---|---|
| G061 g082-b and the early comparison sheet | Canvas has uneven slack and folded edges. The simplified bags read as hard forms. Some paired renders have black foreground occlusion. | Keep the simple forms until a second unobstructed angle shows the same fabric. Treat later stickers and loose personal items as unverified for the depicted period. |
| g087-c, g088-b and g093-c | Abrasion concentrates along raised edges and floor traffic paths. Smooth centres contrast with worn rims. | Try a small roughness variation on a copy. Avoid uniform grime. Leave the plain painted roof alone. |
| g094-d and g095-c | Broad upholstery and webbing have different sheen and tension. | Keep existing seams and grain. If both views qualify, test shallow folds in the fabric alone. |
| 16 November, frames 13 and 14 | Grain and seams are already conspicuous in 13. Very dark area is 6.69% in 13 and 45.80% in 14. These are different compositions. | Review visibility in the same view before adding detail. The early comparison does not establish a missing shader. |

The design record already describes simplified canvas, deliberate omission of later stickers and selective wear. The proposed experiment tests how those choices read in the game. It does not justify a new interior mesh.

### A correction made during review

Claude initially proposed g096-a and g100-b to judge fabric and treated g082-b as permanently unresolved. The archived 10 November `holistic/diff/score.json` (SHA-256 prefix `ce85f1c26e88`) lists **both proposed views** in `views_not_registered`. Its 19 accepted views cannot support that proposed pair. The refined camera file (`sfm/refined/cameras.json`, `10b79924696a`) contains g082-b. This entry establishes the existence of an estimate only. The earlier pending label, a camera estimate and acceptance in a particular comparison are different claims.

After reviewing that evidence Claude withdrew the pair. For a future study, use two accepted views of the same visible fabric from a single recorded run. Check the camera alignment by eye. Exclude obstructions. Compare the fabric region and review the whole picture for regressions. Keep the original if the apparent improvement is within alignment uncertainty or visible in only one view.

## PU-12M

[PU visual research](PU12_VISUALS_2026-10.md) cites interior photography separately from the G041 publisher previews. The G041 entry in the [source register](../SOURCES.md) concerns pages 78–87 of a preserved earlier example. The team saw low-resolution previews. The G061 book index still lists the G041 volume for acquisition. No full G041 scan was verified here. [Development notes](../PU12_DEVELOPMENT.md) mark cushions as estimates and record a change intended to reduce cast shadows. The G041 evidence is too weak to fix a period paint colour, fabric colour or exact cushion finish.

### What changed across the archive

The three 18 October groups contain 35 matching filenames each. We used the middle group as the reference for the later lamp group. The earlier group provides context. All numbers are percentages of pixels except the last row.

| Metric | Early | Reference | Lamp |
|---|---:|---:|---:|
| Median very dark area across 35 views | 2.270 | 2.350 | 4.521 |
| Median bright area across 35 views | 0.173 | 0.188 | 0.974 |
| Median pure white area | 0.007 | 0.007 | 0.007 |
| Very dark area in frame 04 | 4.482 | 4.477 | 2.692 |
| Bright area in frame 04, face sample A | 0.000 | 0.000 | 23.492 |
| Bright area in frame 04, face sample B | 16.403 | 16.798 | 40.909 |
| Sample B intensity spread, 90th minus 10th percentile | 135.069 | 133.061 | 83.472 |

The paired dark-area changes split 18 increases to 17 decreases. Their median is **+0.004 percentage points**. Separately calculated group medians obscure that split. The largest opposite shifts are in frames 21 (−8.92 points) and 25 (+18.05 points). Use these alongside 04 as counterexamples.

Both face samples in 04 contain zero pure-white pixels in every set. The lightest values occupy more of each sample in the lamp group. The narrower range suggests a loss of tonal separation, especially in sample B. Pose, overlay and framing changes could contribute. Neither sample proves widespread clipping. The archive labels alone cannot establish which rendering change caused this.

**Decision after discussion.** Claude challenged a lamp-only explanation with earlier findings about skylight and exposure. We agreed to keep the current settings. If the owner reopens lighting work, compare the same camera, pose, resolution, exposure and scene time on one build. Vary one factor per pair, starting with exposure, then daylight contribution, lamp strength, skin material and tone mapping. Review faces, cloth and a neutral painted surface together. Only change a setting if the effect repeats and the counterexample views retain shadow detail. Respect the lighting hold recorded in the [interior handoff](../INTERIOR_HANDOFF.md).

## Files actually checked

Blender 5.2.2 imported the following FBX files into separate empty scenes. Each SHA-256 matched the baseline's Git LFS object ID. Each yielded one mesh with a UV layer. The table counts imported polygons and distinct referenced materials. These facts do not establish visual quality or the material bindings in a live Unreal build.

| Decorative asset | SHA-256 prefix | Polygons | Materials |
|---|---|---:|---:|
| SM_CabSeat | 756b997afa39 | 4,008 | 6 |
| SM_OperatorSeat | c54123cffde8 | 1,404 | 4 |
| SM_PU12MFrontSeat | ac90540a5e6c | 364 | 2 |
| SM_PU12MBench | 086d801f30bc | 820 | 2 |

Astra independently checked those four files plus the Grime, PaintN, RibN and VinylN cabin textures against the same baseline in two local installations. A third checkout had different Osa seat files. Match hashes before comparing installations.

## Repeat the measurements

Use [cabin_art_light.py](../../tools/cabin_art_light.py) with Pillow and NumPy. Supply the parent containing `pu12m_around_before`, `pu12m_around` and `pu12m_around_lamp`, then the `cabin_shots_1116_around` folder. Keep results with the local media.

```sh
python tools/cabin_art_light.py "$PU_PARENT" "$OSA_FOLDER" > cabin-light.csv
```

The 174 unique PNGs are 1280 × 720. There are six extra region rows. The tool includes the HUD in whole frames, measures all three RGB channels below 16 for very dark pixels and all three at 255 for pure white. Bright pixels have weighted display value above 240, using 0.2126R + 0.7152G + 0.0722B on 8-bit values. These are display measurements, not physical luminance. The two small face samples apply to archived frame 04 only. Use the stored image hashes to identify re-exports. The archive does not establish which commit rendered each image.

## Handoff

- **Codex** maintains the evidence list, metrics, and the artwork comparison. Record build, source hashes, view, time, exposure and exclusions on the next capture.
- **Claude** reviews the live Unreal finish and any repeatable differences once a candidate build is selected. Lighting changes remain on hold.
- **Astra** can judge anonymised A/B pairs before reading implementation notes. Retain the baseline if the difference disappears at normal playing size.

These are proposed roles. This review changes documentation and measurement tooling only. No book images, game captures, private notes or asset binaries are included.
