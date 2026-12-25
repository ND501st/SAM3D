# Track association and territorial intent

This extends [pilot identification](33_PILOT_IDENTIFICATION.md) in the continuous campaign pilot mode with dynamic identification enabled. The policy is fictional and the thresholds are gameplay estimates.

## Who considers the airspace hostile?

| Observer | Opposing territory |
|---|---|
| Pannonian pilot | Outside Pannonia, with the nearest mapped border belonging to the campaign opponent |
| NATO, Warsaw Pact or neutral faction pilot fighting Pannonia | Inside Pannonia |
| Internal rebellion | No international frontier is assumed |

A pilot needs three fixes spanning at least four seconds with no gap longer than ten seconds between consecutive observations. A single detection does not qualify. The pilot evaluates the measured position against the map, excluding a strip one sensor resolution cell wide along the border. Ties and uncertainty between different neighbours at frontier junctions are excluded as well. Missing map data, other neighbouring countries and the unassigned border do not qualify. The nearest border is an approximation outside the country because the game map does not define complete foreign political polygons.

A qualifying unidentified contact is labelled hostile. The presumption ends on the next observation outside opposing territory and is never stored as visual recognition. Entering the observer's own airspace alone confers no hostile label. A friendly reply, recognised friendly, conflicting traffic or unresolved association blocks a territorial declaration. Other evidence such as a witnessed launch, a visual identification or a correlated controller report has its own rules. Friendly recognition can fail. A friendly aircraft without a recognised reply can therefore be mistaken for an opponent. A hostile label still needs a current observation and a viable weapon solution for release.

## What happens when contacts cross?

1. Each crew gathers radar, visual and infrared detections from one assessment. It receives noisy positions and a range-dependent resolution estimate. The association routine receives no aircraft names, package, faction or world identifiers.
2. Each local track predicts a position from its measured velocity. The matcher checks elapsed time, distance, altitude and manoeuvre allowance, then assigns candidate pairs in increasing cost order. Each parent and each plot can be used once. A close competing match, including a coasting parent, causes a hold.
3. Overlapping plots form connected groups. Each group uses one centroid. Its parent predictions coast separately for up to ten seconds, then restart from the group. The first distinct fix after confusion or a merge is still held. A second consistent fix marks reacquisition. Identity evidence must be established again. A contact absent more than 18 seconds receives a new number.
4. The simulator routes the result back to individual actors for physics, communications and replay. Reassignment retires the displaced association. It clears old hostile evidence, radar lock credit and old controller replies. A recognised friendly is protected for up to 180 seconds after the last positive observation. A competing association inherits a short hold, never renewed by reassignment alone. The crew remembers time spent investigating even as track numbers change. Sustained threats and new identification take precedence over returning to monitoring.

This is a deterministic, single-best assignment with ambiguity holds. It does not maintain a probability distribution over all possible track permutations. It models sensor resolution on simulated detections, so the objective recording can distinguish members that the pilot cannot. Station networks retain the original subject keys and formation reporting. The new pilot numbers are independent of those keys and of any other crew's numbers.

## Controller checks

After a successful request, an airborne controller takes four seconds to answer and a ground controller takes six, rounded to the next pilot update. The returning call checks station availability, range, readability, line of sight and track continuity. Sector, headquarters, ground control and airborne desks compare overlapping reports delivered to that desk. A report with unknown height cannot distinguish two otherwise coincident contacts by altitude. At the aircraft, competing fresh plots veto ambiguous corroboration. Reports retain their original observation times. A local track reassigned during the delay cannot inherit the reply.

## Inspection and checks

Select an individual aircraft and expand **Pilot ID**. Amber indicates an unresolved match or a reassignment. Green marks reacquisition. The earlier assessments show that crew's track numbers, group and reasons at the displayed time. The number only has meaning for that observer. The displayed clearance is the last assessment, not an indication that a weapon was fired. Older logs still use their original evidence.

Run `tools/review/association.py` on objective recordings whose names include the faction. It checks territorial positions against the map, holds on group and confusion events, and the latest assessment before each gun or missile release. Counts are notices, including refreshes, not unique engagements. Use `tools/review/identity.py` for friendly losses and `tools/review/inventory.py` for individual stores.

## Matched campaign check

The comparison uses the first two hours of each national campaign with the same seeds as the earlier identification pass. These small samples test the mechanics. Changing one early engagement can change every later encounter.

| Campaign and seed | Earlier unresolved seconds | Revised unresolved seconds | Earlier investigations ≥60 s | Revised investigations ≥60 s |
|---|---:|---:|---:|---:|
| NATO 6 | 464 | 164 | 4 | 1 |
| NATO 19 | 140 | 110 | 0 | 0 |
| Warsaw Pact 6 | 280 | 116 | 1 | 0 |
| Warsaw Pact 19 | 1,272 | 1,332 | 2 | 6 |
| Total | 2,156 | 1,722 | 7 | 7 |

The longest investigation went from 100 to 92 seconds. In Warsaw Pact 19, pilots spent about 90 seconds on unresolved investigations before ending or switching. An investigation measures time spent on the task before identification, a switch or a task change. It does not count sightings when the pilot was doing something else.

Across the new runs, the audit checked 171 territorial assessment notices against their measured plots. Exact objective positions were also available at 152 of those timestamps. All 54 releases (53 missiles and one gun event) had a recorded hostile assessment. None targeted a friendly. Three territorial notices across two observer-contact pairs incorrectly labelled a friendly hostile. Those contacts had no recognised friendly veto at the time. The four trials do not establish a general friendly-fire rate.

In Warsaw Pact 19, inspect tail 99 at 05:25:30. The pilot has track 15 in a merged pair and holds fire. At 05:25:40 the pilot reacquires track 15 and still needs identification. In Warsaw Pact 6, inspect raid/13/4/member/1 at 05:22:38. Tail 42 appears on a merged return and emerges four seconds later with a different local number. At 05:27:46, raid/10/4/member/1 holds on raid/10/1/member/4 because it received a friendly reply before reassignment.
