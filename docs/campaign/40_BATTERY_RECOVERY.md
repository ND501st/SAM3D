# Battery recovery and routine rotations

## Reading the campaign

Open a station in objective view and inspect **Battery duty** and **Equipment**. A detached post uses the original unit ID, so earlier contacts stay on its timeline. Select a vehicle to follow it through local reserve, packing, transit and check-in. The equipment roster changes on installation. Rewind before installation to see the original assignment. A wreck retains its original loss record and a replacement keeps its own ID and loaded rounds.

A local commander can use surviving equipment immediately. The hourly service review records the changed duty. HQ must receive the relevant casualty before requesting a replacement. Local decisions and delivered reports therefore have different times. The two commands still make the loss-driven watch decisions described in [Defence watch](39_DEFENCE_WATCH.md).

## Historical scope

The [US Air Force museum’s SA-2 description](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/196037/sa-2-surface-to-air-missile/) distinguishes acquisition equipment, the guidance set and launchers. This matters in the game because an S-75 launcher needs the battery’s guidance equipment. An Osa vehicle has its own engagement equipment.

The [unit history of East German FuTB-43](https://www.nva-futt.de/futb43/geschichte.html) traces a P-12 and a PRW-11 in the December 1980 establishment of FuTK-431 back to missile unit FRA-132. It also describes the June 1983 exchange of a P-12 and a P-18 between radar companies. This is a retrospective account of actual reassignment. It gives no wartime timetable or rule for distributing survivors after a strike.

The [US Army’s Vietnam retrospective](https://www.lineofdeparture.army.mil/Journals/Air-Defense-Artillery/ADA-Journal-2023-Issue-1/Air-Defenders-are-Force-Protectors/) describes anti-aircraft units taking on ground and convoy protection. The [National Weather Service history](https://www.weather.gov/timeline/radarfaq) describes surplus naval aircraft radar adapted for weather observation. Both demonstrate changes of role. They also illustrate why a different role may need equipment modifications or crew training. The simulation assigns only existing capabilities. It adds no new ground-fire mode or improvised radar conversions.

The functions of separate components and the precedent for reassignment have historical support. The damage thresholds, transfer policy, equipment compatibility checks, durations, transport cost, officer effects and review cadence are fictional Pannonian rules. No source located establishes automatic wartime redistribution of surviving S-75 launchers.

## Combining losses

Each rule looks at the remaining roster. A primary duty summarizes the site while independent restrictions still apply together. For example a company that loses a height finder and its trucks can report horizontal plots from its present location. It needs both transport and a restored height channel to return to full duty. A repairable set stays with the unit through its existing parts and work order. A written-off part can never return through repair.

| Roster or failure | Work that can continue | Additional contingency |
| --- | --- | --- |
| P-14 and P-18 company | A surviving search set and height set retain their own coverage. A missing height finder leaves horizontal plots only. | Rotate a movable company, request an available matching height set, or hold position when transport is unavailable. |
| All search sets lost | A height finder cannot search independently. | Retain it during repairs. After permanent loss, offer the idle height set to another company. A compatible replacement search set can restore the post. |
| Independent P-19 or P-40 | The other post keeps its separate picture. | Wait for repair or replacement. The regiment retains control over its fixed assignment. |
| S-75 or S-125 director | Surviving acquisition equipment keeps reporting. Recoverable directors stay on the repair list. | After a write-off, use the radar company movement profile for the detached search team. Keep launchers and handling vehicles parked in local reserve and offer matching replacements. |
| S-75 or S-125 search set | A functioning director can still use an available outside cue. | Seek a replacement search set or repair. Without a valid cue the director has no independent broad search. |
| Kub combined radar | A disabled combined set removes both organic search and control. | Wait through a recoverable outage. Offer stranded launchers and handling vehicles after a write-off. With only launchers lost the surviving set keeps observation duty. |
| Osa and Shilka | Surviving integrated vehicles retain their own equipment. A failed command section leaves local control. | Rebuild the affected element or continue at reduced strength. An intact Osa remains a complete vehicle. Its launcher is never lent as a separate component. |
| S-60 and KS-30 | Surviving guns can fall back to the existing local sight rules. | Keep working guns in place, use extra towing trips where possible, or request a matching spare tractor. |
| ZU-23, Strela-1 and separate Strela-2 teams | Surviving mounts continue locally within their existing limits. | Retain repairable mounts and request supplies. If all mounts are lost, retain the roster for recovery. |
| Generator failure, diesel exhaustion | One surviving supplied generator keeps the shared plant running. | Restart on delivery, request a replacement generator or recover idle equipment after total permanent power loss. |
| Handling, transport and support | Loaded rounds remain available after a handling loss. A partial transport section takes longer to move. | Request a matching service vehicle. Missing workshop or spares support requires extra field kits on a repair delivery. |
| No usable equipment or overrun | No new observations or launches. | Preserve earlier loss records. A captured destination cannot accept reinforcements. |

## Orders, movement and accounting

See [finite air defence stores](41_BATTERY_SPARES.md) for the opening equipment, component sets and repair limits in supply campaigns.

New detailed campaigns retain the authored local moves and add a routine review every eight campaign hours. Restricted sites can also move at four-hour reviews. At most one routine rotation and one additional restricted rotation can start at a routine review, or two restricted moves in different sectors. Higher priority orders take precedence. A rolling day allows one added rotation for a routine unit and up to two for a restricted one within its class limit. Availability, supply, sector coverage, command reachability, earlier moves, combat commitments, damage, elapsed time and officer traits affect selection. A planned move has separate packing, travel, setup and check times.

Every two hours HQ can match one known write-off with an available spare. Exact equipment model, role and rack capacity must match. Healthy units can offer redundant service equipment while keeping the last working team. Each end receives an order over its own circuit. Both are checked again at dispatch. Fuel is charged to one of the two participating stores. The measured journey uses the campaign road service and class travel times. Delivery is checked on the next hourly service tick. A moved receiver can cause a return journey. If neither end can accept the asset it stays in reserve. The donor has a vacant slot with no vehicle ID, load or repair order. Rounds still on the original wreck remain stranded.

The moving load has a recorded route and status. It uses an estimated transport allocation and has no separate escort or attackable convoy entity. Personnel travel as part of their equipment section. The post keeps its original campaign object and supply link. In-place reserves stay attached administratively and appear at their parked positions. The ground combat layer does not gain independent new companies. Authored player controls, standalone scenarios and fixed exterior rosters keep their existing authority. Older saves without the recovery flag retain the original watch schedule.

## Verification

The recovery suite exercises damage grades, duty selection, reserve geometry, incompatible equipment, protected spares, transfer identity and ammunition accounting. The campaign case injects a failed director and a separate launcher loss at two simulated S-75 batteries. It checks departure and arrival snapshots, scheduled travel and roster replacement. The viewer test checks forward scrubbing, reversal, repeated selection and day-boundary ownership.

### Recorded results

With campaign seed 6 and the same two injected search failures as the original watch test, the first 18 hours produced eight additional movement orders against NATO and five against the Warsaw Pact. The original policy produced three in each matchup. The figures count starts under the watch system, excluding local hops and ordinary staff orders. They measure movement frequency. A separate matched casualty study would be necessary to estimate a survival effect.

The S-75 test started with a permanent guidance outage in the north-western capital unit and a permanent launcher loss in the eastern unit. Both reports reached HQ at hour 2. The north-western battery dispatched launcher 4 at hour 3, charged 143 simulation litres to transport and retained seven vehicles in local reserve. The launcher carried one missile. At hour 8 the Osa 25 battery started a routine rotation below the threshold for restricted watch. The recipient installed the launcher at hour 10 and its former launcher’s round remained on the wreck. The service ledger balanced.
