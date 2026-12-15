# Osa crew · summer study, 1982

These five original characters follow the stations in data/crew/osa_ak_crew.json. The year and season are art direction. The paintings in art/crew_body/Concept82 are design studies. The game meshes use simplified shapes and flat material colours.

## Evidence and uncertainty

[Soviet Ministry of Defence Order 250, 1 November 1973](https://e-ecolog.ru/docs/VGlS1RJLN8q3M6XaG3Hpc), articles 59–60 and figure 76, supports the enlisted temperate summer silhouette with closed tunic, protective-colour trousers tucked into boots and waist belt. The regulation specifies a side cap. The padded headset here is a vehicle-specific inference carried forward from the game. The officer shares the basic silhouette for this prototype. Colour, pocket construction, fasteners and shoulder tabs are approximate. Omit specific rank and branch insignia pending a matched Soviet crew close-up.

[FRR-11 archive](https://www.flak11.de/FRR11Gesch1.htm) · [Osa crew group, GS88a](https://www.flak11.de/FRR11Gesch/GS88a.JPG) · [related unit portrait](https://www.flak11.de/FRR11Gesch/RW_3BTTR-1.JPG). Reviewed for scale, padded headgear and clothing volume. The small East German photographs cannot resolve Soviet tailoring, colour or the kit carried by individuals in 1982. No archive pixels were incorporated. No exact-period Soviet Osa crew portrait was verified.

## Cast and personal effects

| Station | Recognition cues | Worn prop |
| --- | --- | --- |
| Commander | Long face, dark moustache, open brass frame buckle | Brown cross-body map case |
| Deputy | Square jaw, broad brow | Flapped satchel |
| Senior operator | Tapered chin and lighter brows | Pocket notebook and pencil |
| Operator | Round face and short nose | Covered canteen |
| Driver | Broad cheeks, blunt nose | Work gloves |

The kit is fictional character dressing. The torso mesh carries it through every pose. No pickup logic, independent straps, mouth animation or separate glove state. The rig uses the existing segmented joint transforms and interchangeable hands. Only the seated head adds a small local oscillation in Unreal. The Blender review loop is a separate performance for checking pivots.

## Rebuild and review

Run tools/blender/build_crew_body.py in background Blender, then tools/ue_import_crew_body.py through Unreal Python. Keep joint origins, station suffixes and material slot names intact. Run SAM3D.Crew.Bodies in the editor. Check the lighter notebook against the chest and the hip props against thighs, seat edges and forearms in a rendered cabin. Unverified areas include seated intersections, the strap over the back, close-up facial likeness, and performance in a cooked build.

