# Air defence and controller vectors

## Reading a replay

Choose a Pannonian fighter under objective truth and leave sortie events enabled. For 30 seconds after an instruction the dashed line ends at a circle. Green marks a projected meeting point and amber marks a reported area. The event details give the report age, motion confidence before ageing and horizontal distance ahead of the observation. A circle is a controller instruction. It says nothing about whether the aircraft found its target. A wingman can fly offset, and a pilot can take over after a local sighting.

The previous controller sent pilots to a plot. Now the sector board estimates horizontal motion from separate accepted observations of the same subject and raid. Each observation has already passed through sensor error, reporting delay and controller availability. Displacement relative to measurement error, manual handling and consistency with earlier estimates determine confidence. Age reduces the probability of using that motion. The random draw is keyed to the campaign seed, raid and observation time so repeated evaluation of a single plot cannot reroll it.

The controller projects through the report delay and solves for equal arrival times at the fighter's estimated outbound speed. The total extrapolation is capped at four minutes from observation. An unreachable solution, insufficient evidence or an old report gives an area to investigate. The controller has no access to future waypoints or the target's actual current position. The existing local pursuit model remains separate. The scenario assigns the sector network to Pannonia. Visiting packages do not acquire an equivalent ground control network by default.

## Surface engagements

The recurrent campaign runs surface engagements on the air clock. A station selects from airborne raid members, checks its equipment and channel availability, charges stock at launch, and resolves a moving round later. Loss of guidance, target disappearance, expiry, miss, damage and destruction are separate outcomes. A battery can fire again within a single pass. Campaign gun bursts resolve at the next update. The campaign uses an effective missile speed and a probability of damage, with a separate simulation for the live scenario. Cruise missiles and legacy scenarios without the recurrent clock retain the older resolver.

Live neighbour emitters use the location and identity of the individual radar. The live electromagnetic model follows the seeker and records the burst and the affected device. Where signatures are unavailable the game reuses search and tracking emitter definitions. The strategic simulation uses a timed ARM impact. It does not integrate a native seeker for each strategic shot.

## Sources and checks

The [1959 Electronic Design account of SAGE](https://www.worldradiohistory.com/Archive-Electronic-Design/1959/Electronic-Design-1959-01-21.pdf#page=8) describes a computed interception point. [MIT Lincoln Laboratory](https://www.ll.mit.edu/about/history/sage-semi-automatic-ground-environment-air-defense-system) describes the wider computer-assisted air defence system. A [declassified assessment of Soviet command arrangements](https://www.cia.gov/readingroom/docs/CIA-RDP80B01500R000100090003-2.pdf#page=3) provides context for fighter and missile coordination. The confidence curve, timing limits and damage probabilities are game parameters.

Run the review, routes, FX bridge, battery and ARM drill test groups. For both recordings run tools/review/audit.py and tools/review/battery.py. Open the bundled viewer through tools/review/radar.cjs to check both campaigns in Chrome. The Unreal automation group SAM3D.AirWar includes a campaign raid and an emitter drill.
