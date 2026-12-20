# Continuous campaign navigation

## Roadmap and acceptance criteria

1. Keep per-aircraft position, heading and active leg. Check bounded travel, climb and turn after interruptions.
2. Reassess each tick. Record a dated change of intent on diversion, separation, renewed guidance, fuel recovery and mission resumption. A missing report cannot update the assigned destination.
3. Share the movement integrator between every manned package role and every domestic assignment including support, ferry and cargo. Preserve dispatch and landing accounting.
4. Identify the surviving leader in stable order. Check succession, temporary separation and rejoin without transferring the leader's private observations.
5. Keep original orders immutable and record revisions separately. Test reverse scrubbing, independent overlays, personal-view isolation and old logs. Run all four opponents with Pannonia.

## How to review a sortie

Select a flight or one of its members in objective truth. A flight selection follows its first airborne member for the navigation overlay. Select the individual to keep its identity through a formation change. The inspector has six independent switches. The planning picture and pilot contacts start off. Switch to the pilot's own perspective for the complete filtered picture.

| Overlay | Evidence |
|---|---|
| Dashed lavender | Route as filed at assignment. Domestic patrols file transit, station and recovery. Station movement follows during execution. |
| Cyan | Remaining intent as of the cursor. A temporary steering point can precede the rest of the assignment. |
| Square | Next requested fix, including a moving steering point. |
| Dotted gold | Actual samples for this sortie up to the cursor. Coarse recordings use state samples. |
| Purple rings | Staff estimates logged by filing time. For Pannonia, recent air reports on the command network. |
| Amber | Dated local position reports received by the selected aircraft. Bearing-only warnings stay in the existing RWR display. |

The history groups consecutive updates to a moving fix with the same action and leader. Use the previous and next order buttons for changes of action or command. The history itself stops at the cursor. View codes include overlay switches. An older recording can still be opened but cannot supply missing filed orders.

## Simulation ownership

**Movement.** The continuous campaign uses one movement function for Pannonian patrol, support, tanker, ferry and lift tasks and all opposing aircraft roles including helicopters and decoys. Missiles retain their projectile controller. Domestic sorties may choose an intermediate map feature on a longer transfer. Orbit controllers provide a moving steering point. Entering a turn, evading or leaving a hold uses the last aircraft position. The shared turn and vertical limits, waypoint capture behaviour and rejoin thresholds are gameplay estimates. The leg scheduler still owns the time budget. Aircraft can fall behind.

**Reassessment.** A crew can investigate a local report, separate, follow a copied vector, return to station, rejoin the group or recover. The opposing crew estimates fuel using its own travel and manoeuvres, alongside the existing flight planning budget. These estimates do not withdraw a second fuel allocation. Ground services own Pannonian fuel. The scheduled release check counts surviving aircraft within 1,500 m horizontally and 500 m vertically of their own assigned fixes. Misses are recorded as cancelled passes. A single group delivery uses the first qualifying position. Reconnaissance checks flown segments up to collection time. These tolerances and the camera footprint are game abstractions.

**Formation.** A flight uses the first surviving slot still on assignment for formation fixes. The new lead does not inherit the previous pilot's observations. Nearby wingmen can follow a visible displacement, break away and regain station. The domestic wing can take over reporting when its lead disappears or starts recovery. Existing package radio, message delivery, escort and retasking rules continue to control cooperation between flights. Leadership is at flight level. There is no new independent package commander that rewrites every supporting flight's route after a loss.

**Resolution.** Air-to-air movement remains on the two-second clock. Strategic ground defences still assess exposure over the group route. Individual casualty locations and waypoint states use the flown track at the event time, interpolating within the stored samples. Completed packages discard transient samples after resolution. This is a campaign approximation. Off-map bases, taxi operations and a full physical return after a strategic group abort are outside this model. The separate tactical runner retains its own aircraft dynamics and flight-line controller. Its recorder exports available scenario waypoints, steering demands and domestic task revisions. Heading-only orders show a labelled ten-second projection.

**Evidence.** The additive samlog record is ["j", time_ms, aircraft_id, action, leader_id, points_xyz]. Filed starts a sortie history. Subsequent entries are immutable dated revisions. On-call packages must file before the periodic campaign frame. Observer views never read the objective order stream. Zero or missing location evidence is never reconstructed from a warning bearing. Review tools use navigation.py for motion consistency, navigation.cjs for Chrome and audit.py for the general event ledger.

## Reproduction and measurements

Use the supply_balance executable with arguments data, faction ID, 1 day, seed, output samlog and optionally --coarse-review. Run tools/review/audit.py on all logs and tools/review/navigation.py on detailed campaigns. Use tools/review/build.py to bundle them and tools/review/navigation.cjs to exercise selection, route controls, backward seeking and perspective changes in Chrome.

| Opponent | Seed | Package starts | Airborne minutes | Attacker losses including decoys | Air encounters |
|---|---:|---:|---:|---:|---:|
| NATO | 6 | 22 | 657 | 21 | 113 |
| Warsaw Pact | 6 | 36 | 660 | 42 | 262 |
| Noric Republic | 6 | 3 | 61 | 2 | 2 |
| Rava Front | 6 | 1 | 32 | 2 | 6 |
| NATO | 7 | 24 | 651 | 22 | 171 |
| Warsaw Pact | 7 | 31 | 608 | 43 | 229 |
| NATO | 9 | 11 | 344 | 6 | 26 |
| Warsaw Pact | 9 | 15 | 263 | 11 | 32 |

Each recording covers the first 24 simulated hours. Airborne minutes count the union of intervals across the map as in the air tasking comparison. Seed 6 has detailed motion. Seeds 7 and 9 have coarse state tracks. The smaller rosters leave several roles unexercised. Varying the seed changes the war, so avoid generalising from one day's losses.

The four detailed runs had 5,902 comparable waypoint records and 50 succession events. The release-position check excluded 5 NATO and 27 Pact member passes. All eight recordings closed with no pending air-to-air rounds. Repeating seed 6 with coarse capture reproduced the full supply CSV and every non-motion row for NATO (192,006 rows) and the Pact (316,779 rows). The two earlier air tasking baselines in the viewer predate navigation telemetry.
