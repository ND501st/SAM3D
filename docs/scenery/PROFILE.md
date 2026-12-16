# Pannonia • Proportions in profile

Open [the comparison](Profile/index.html) from the extracted Fleet folder. Use **Guides** on the first two views, then move the photo overlay slider over the 1982 view. **Silhouette** removes colour, **Clay** shows unpainted geometry and **Unreal** shows all fourteen engine pairs. Choose **Explore in 3D** to turn the previous and revised meshes under the same camera.

## Why the cab felt short

The previous six-wheel carrier already measured 9.1445 m end to end with trim. Its wheels were crowded together and the long side panels filled the roof almost to the back of the cab. Moving those panels back opened a visible strip of deck. The upper sculpture moved back just 10.6 cm in game space. Its two animated origins moved together. The shorter side glass and steeper front panes now leave a longer visible foredeck.

| Full detail game model | Previous | Revised |
| --- | ---: | ---: |
| Length including trim | 9.1445 m | 9.165 m |
| Front to rear axle span | 5.172 m | 5.400 m |
| Distance between left and right wheel centres | 2.236 m | 2.275 m |
| Main deck height in the artwork | 2.150 m | 2.045 m |

[Vehicle handbook table 5.5](https://www.compancommand.com/tecnica/Avtomobil/Spravochn_Ofic_Avtoslujb.pdf#page=36) supplies the BAZ carrier reference. [Trucksplanet](https://www.trucksplanet.com/catalog/model.php?id=2220) provides a second length and width check. The published length refers to a complete carrier. The bare body length remains uncertain. The main skin spans about 2.74 m. Raised side trim spans 2.824 m, about 4 cm over the published 2.782 m width. Mirrors extend farther. The axle split, deck height, trim, brow and upper pose are visual estimates.

## What the guides measure

The upper photograph on page 9 of *SA-8 Gecko in Detail* shows the upper sculpture facing the other way. The trace covers the body, wheel openings and raised side panels. It omits the moving silhouette. The 1982 image has a comparable pose and a cropped nose. The camera estimates use the carrier ends where visible, wheel centres and apparent tyre diameters. The same camera serves both versions in each pair. The guides have no lens correction for the scan.

The recorded error is the mean absolute horizontal difference between two manually marked side-panel ends and their projected mesh positions. The marks were used to refine the artwork. These numbers describe the fit to those two images only.

| View | Previous | Revised |
| --- | ---: | ---: |
| Book, 1030 px across | 36.8 px | 14.3 px |
| Period, 960 px across | 61.3 px | 7.4 px |

The orange line on the marked front quarter reproduces the supplied outlines. The line in each plain studio profile comes from the old render. The three painted miniatures and their transport versions use original contours, fictional markings and simplified relief. The museum photographs informed their visual weight and colour. The editable meshes are nonfunctional gallery art.

## Checks and reproduction

The seven paired Blender and GLB exports retain their display loops. The static carrier check covers wheel spacing, paired upper pivots and clearance above the rear deck in frame one. All three runtime mesh levels were checked. The Unreal 5.8 gallery rendered 140 distinct frames for 70 entries with the field finish. The transport close-ups show the bodywork. Use the studio details for the painted miniatures. The editor also logged Cesium, GameFeatures and Python startup errors.

1. Preserve previous renders, meshes, GLBs, Blender files and the frame map under the study's Before directory. The seven keys are in tools/traces/profile_views.json. Generate their artwork with the Blender fleet script and check_fleet.py.
2. Run tools/profile_cameras.py and tools/check_profile.py. Run the Blender scripts profile_check.py, profile_views.py, profile_views.py with -- --previous, and profile_clay.py.
3. Render the Unreal fleet gallery to a separate folder. Check its gallery directory and editor log with tools/check_profile_frames.py. Audit all frames with tools/audit_fleet_frames.py and refresh tools/review_fleet.py.
4. Run tools/profile_comparison.py with the photos directory, followed by tools/fleet_viewer.py. The standalone review is assembled with tools/package_profile.py after exporting the two overview boards.
