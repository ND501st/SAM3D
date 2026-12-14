# Aircraft paint guide · 1984–85

Use the faction and operator lists in [Air War](../air_war/01_FACTIONS.md), [Air Battle](../air_battle/10_FACTIONS.md) and the [air research](../research/ENEMY_AIR_RESEARCH_2026-10.md). The unit symbols below are game designs. Swatches approximate period paint families under common lighting. Individual serials, exact stencil layouts, official colour matches and tail-specific camouflage boundaries are outside this pass.

| Operator | Recognition |
|---|---|
| Pannonia | Red star on a cream disc with blue and red rings. Includes the generic MiG-21. |
| Warsaw Pact | Red star with a narrow cream outline. |
| NATO | Subdued star and bars. The British Tornado carries a blue and red roundel. The multinational E-3 uses the common NATO game mark. |
| Noric | Cream triangle in red, adapted from the Austrian motif. |
| Rava Liberation Front | Twin yellow slashes on a dark field, over repainted An-2 and Mi-8 finishes. |

## Paint decisions

| Airframes | Treatment and basis |
|---|---|
| MiG-21, MF and bis | Silver-grey or olive, green and brown over pale blue. See [Czechoslovak MiG-21 profiles](https://www.eduard.com/out/media/1158.pdf#page=21). |
| MiG-23, MiG-27, Su-17/22, Su-25, L-39 | Vary the warmth of the woodland scheme by operator. The L-39 borrows the local tactical palette. See [Eastern European camouflage](https://www.ipms.nl/sigs/sig-oost-europa/sig-oost-europa-artikelen/leeg-oe-maskirovka). |
| MiG-25, Yak-28, Su-24 | Cool grey for the first two, blue-grey over a pale underside for the Su-24. See [Soviet schemes](https://www.theworldwars.net/resources/file.php?r=camo_vvsmod) and [Yak reference](https://www.airhistory.net/airframe/63893/1970503). |
| Mi-8, Mi-24, Mi-2 | [Hungarian Mi-8](https://easternorbat.com/html/hun_early_color_mi-8_eng.html) and [Mi-24 schemes](https://www.hobby.dn.ua/images/catalog/begemot/pdf/72064.pdf#page=2) inform the green and brown or lighter sage finishes. Mi-2 borrows the sage palette. |
| An-2, An-26, Il-20, A-50 | Woodland utility finish, grey transport, pale upper fuselage over grey, and overall cool grey respectively. See [An-2](https://bibliotekanauki.pl/articles/55995821.pdf#page=11) and [A-50 background](https://api.pageplace.de/preview/DT0400.9781473853768_A24816690/preview-9781473853768_A24816690.pdf#page=9). |
| F-4E, F-4G, RF-4C, F-111F, A-10A, F-15C, F-16A | [USAF colour history](https://www.theworldwars.net/resources/file.php?r=camo_usaf) informed Southeast Asia greens and tan on the F-4E and F-111, European I on the other Phantoms and A-10, Compass Ghost greys on the F-15 and a darker F-16 spine. The F-4E shares the dark belly for visual consistency. |
| EF-111A, Tornado IDS, AH-1S | Two greys for the [Raven](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/195968/general-dynamics-ef-111a-raven/), wraparound green and grey for the [RAF Tornado](https://irp.cdn-website.com/70162e62/files/uploaded/RAF_Valley_Aircraft_Movements_1985-5b8d957d.pdf#page=56), [Army olive](https://www.theworldwars.net/resources/file.php?r=camo_usaa) for the Cobra. |
| KC-135, RC-135, E-3 | Grey for the [tanker](https://www.aahs-online.org/pubs/journals/files/514242.pdf#page=15) and [E-3](https://www.airhistory.net/operators/2526/Luxembourg-NATO), pale upper fuselage on the shared RC-135 mesh. |
| Draken, AB212, Alouette III | Blue-green camouflage informed by a [later Swedish Draken profile](https://www.eduard.com/out/media/1135.pdf#page=9). Both helicopters use a common olive utility finish by analogy. |

## Rebuilding

SimFlightPaint.cpp selects the scheme by model ID. Badge centres and radii use local metres. The material samples the imported texture for detail, so dark marks baked into an atlas may still show. Masked and translucent slots retain their materials. Opaque glass painted into a shared atlas can lose colour. The game applies the finish on components, leaving the source downloads intact.

Run UnrealEditor-Cmd with the project and `-run=pythonscript -script=<absolute path to tools/flight/ue_flight_paint.py> -unattended -nullrhi` after changing FlightPaint.ush. Save M_FlightPaint with the project. Check the resulting material with a rendering editor as the headless commandlet skips GPU shader compilation.
