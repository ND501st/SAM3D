# Air tasking and the fighter watch

## What changed

In the original seed 6 NATO recording, 23 packages started in three clusters and the last one started about 12½ hours into a 24-hour day. The Pact sent 23 packages within a single rolling half hour. The planner tested one nominal hour for each part of the day. Squadron limits, gate separation and timing error then distributed departures around the same few points. A small reconnaissance flight could therefore show up beside nearly every other reconnaissance flight of the day.

The planner now considers the full planning cycle in ten-minute increments. It groups times by the theatre's own day parts and scores weather, other scheduled work, room for follow-ups and the officer's preference for coordinated action. The winning time in each part competes alongside the route, aircraft availability, delivery constraints, expected effect and cost. Requested times can still move for gate separation, punctuality and higher authority. The cycle, allowed roles, aircraft, serviceability, support stocks and command approval remain faction-specific. On-call launches and missile salvos retain their own timing.

The game can leave a long quiet period when conditions or the roster rule out an operation. No background aircraft are spawned to keep the map busy. A sustained effort means separate flights on real assignments between larger efforts. It does not imply continuous coverage of every area.

## How to review it

Open **Air Planning Review** in objective truth. The first two recordings use detailed aircraft tracks. The next two are the previous warning-receiver baseline. The next four vary the seed. The final two show the Noric Republic and Rava Front. These six omit fine motion samples to keep the file smaller. Use the flight menu for reconnaissance, diversions, coordinated waves, independent strikes, small detachments, alerts and patrols. Choices with no qualifying departures are absent. Click a recorded departure in the air tasking panel to inspect that flight at its actual start. The panel is available in objective truth only. The opposing side still has to receive a report.

The order describes what the officer intended. A wave can lose its partners to disapproval, shortages or a change of plan. A small detachment can still carry support. A diversion creates a real contact opportunity. It cannot force a pilot to notice, classify, follow or ignore it. The simulation spends normal squadron resources for aircraft assigned to it.

## Three command perspectives

* **NATO.** The daily plan can mix smaller detachments with coordinated missions. Support roles are sampled from the faction's existing weights. Zero weights stay zero. The planner can allocate a real second flight to a diversion, and route choice prices the staff's estimated exposure and fighter cover along the route. It can choose alternate routes through the existing terrain planner.
* **Warsaw Pact.** The shorter planning cycle and stronger simultaneous bias favour groups. Eligible follow-ups can use gaps, and additional reconnaissance with a group remains distinct from independent collection. Both staffs use their own reports, campaign phase and experience of prior missions.
* **Pannonia.** The sector commander's existing personality shapes the duty desk. A seeded planning skill and one compatible quirk represent the watch. Routine patrols consider assigned priorities, time since coverage, existing patrols and recent delivered plots. The history gives each reported group a single decaying vote, expiring after two hours. Old reports cannot vector an aircraft. Current reports compete by uncertainty, age, consistency and the sector's importance. The selected patrol can vary its altitude band, orientation, circuit size and relief interval. The detailed patrol changes run in continuous campaign duty. The live tactical flight line still has its own immediate controller.

For the attacking staffs, effective planning skill and leadership reflect stress and composure. Creativity, rigidity and quirks influence choices such as a feint or massing. The decision draws are keyed before route options are enumerated. Adding an infeasible option cannot re-roll the staff's preference. An older save without the adaptive tasking flag keeps the legacy scheduling path. The same seed, data and player inputs are intended to reproduce the same campaign.

## Reconnaissance

The planner weighs uncertainty, age of information, return risk and exposure. It can use part of the camera coverage left after allowing for position error and can request an escort pair from available fighter sorties. The camera test stops at the collection time. A future return leg cannot generate a photograph. The existing return-of-film rule withholds the photographs when no member returns. The camera footprint and collection probabilities remain abstract.

## Evidence and limits

The [1984 NATO force comparison](https://archives.nato.int/uploads/r/null/1/3/137795/0228_NATO_and_the_Warsaw_Pact_1984-Force_Comparisons_ENG.pdf#page=13) is a contemporary NATO assessment of the opposing force structure. [Nellis Air Force Base's Red Flag history](https://www.nellis.af.mil/About/Fact-Sheets/Display/Article/2605882/414th-combat-training-squadron-red-flag/) provides context for exercises involving many aircraft roles. The [National Museum of the USAF's RF-4C history](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/195876/USAFmuseum/mcdonnell-douglas-rf-4c-phantom-ii/) describes the aircraft's photographic role. See the project's [route research](../air_battle/01_ROUTES.md) and [national air defence research](../fronts/04_AIR_DEFENCE_STRATEGY.md) for the existing doctrine and command chain. Scheduling weights, timing, camera offset, duty skill, memory decay and probabilities are game estimates. These figures cannot establish historical loss rates.

## Observations in the first 24 hours

Seed 6 compares the same supply theatre with the previous radar-warning build. A start is the first recorded departure in a package. The peak is a rolling 30 minutes. Airborne minutes count the union of recorded opposing flight intervals, including decoys, excluding missile-only flights. They measure activity anywhere in the theatre, including transit. A battery crew may hear or see much less.

| Attacking faction and run | Starts | Peak | Distinct compositions | Airborne minutes | Longest quiet period in minutes |
| --- | ---: | ---: | ---: | ---: | ---: |
| NATO, prior | 23 | 8 | 12 | 168 | 649 |
| NATO, revised | 22 | 2 | 14 | 694 | 190 |
| Warsaw Pact, prior | 39 | 23 | 24 | 158 | 356 |
| Warsaw Pact, revised | 32 | 5 | 25 | 532 | 486 |
| NATO, seed 7 | 24 | 3 | 19 | 607 | 185 |
| Warsaw Pact, seed 7 | 32 | 5 | 22 | 665 | 163 |
| NATO, seed 9 | 11 | 1 | 8 | 369 | 618 |
| Warsaw Pact, seed 9 | 16 | 3 | 7 | 221 | 277 |
| Noric Republic, seed 6 | 3 | 1 | 3 | 64 | 713 |
| Rava Front, seed 6 | 1 | 1 | 1 | 45 | 1246 |

* In NATO seed 6, watch Coyote 21 and Wolf 20 at about 05:55 on day one. Two F-15Cs and two RF-4Cs depart within seconds of each other. All four RF-4C flights in that recording returned photographs. At 07:05 inspect Pannonian tail 7 for a sector 4 patrol prompted by reports.
* Pact seed 6 still has concentrated activity and a long night without aircraft. Its last aircraft departure is about 19:19, despite later missile activity. Reported attacking aircraft losses rose from 39 to 44. NATO losses including decoys fell from 26 to 15. Three seeds are a sensitivity check. The combined change to scheduling, support and patrols does not establish any single cause for attrition.
* Pannonian MiG-23MLs made 12 patrol departures against NATO and 16 against the Pact in seed 6. The patrol reasons on takeoff distinguish planned gap coverage, new reports and immediate alerts. A patrol already airborne can subsequently receive a vector.

## Reproduction

Run supply_balance for each faction for one day, with seeds 6, 7 and 9. Add `--coarse-review` for the two additional seeds. Run `tools/review/audit.py` and `tools/review/tasking.py` on the logs. For the browser test bundle the detailed tasking recordings first, using the tasking- prefix, and run `tools/review/ground.cjs`.
