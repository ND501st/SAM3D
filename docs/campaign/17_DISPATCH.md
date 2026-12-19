# Dispatch, patrols and review

## What to inspect

Run supply_balance with the Pannonia supply theatre and include a .samlog output. Build a review using tools/review/build.py. Select Battery 21, choose a TELAR, then choose a march from March history. The last battery order links to the supported formation. In the Pannonian flight controls use Investigate, Resume, Break off and Intercept to step through recorded reactions. Availability varies by run.

## Who gives orders

The offline runner binds the same command network and order source used by the fronts bench. Simply setting the strategy switch never supplied orders. The original command classes include national SAMs, Kub and radar companies. The player battery normally takes orders from the live session, which the balance runner skips.

ReliefWatch represents an unattended battery duty officer during six-hour reviews. It uses recent reports in the friendly ground picture and only priorities known at the regimental post. The army air defence chief's boldness weights reported pressure and rigidity affects duty duration. It assigns a mobile Osa battery to support a formation and orders a bounded march toward the reported sector. It cannot change the permanent chain of command. It uses the campaign's existing march and movement interfaces. The player keeps authority in live missions. The temporary assignment is an offline decision recorded in the review, outside saveable live crew tasking.

## Position provenance

Named equipment from the order of battle has stable IDs. UnitMove computes individual along-route offsets, compression on short paths and dispersal on arrival. The recorder samples elapsed motion at ten-second intervals between strategic frames, suppressing repeated coordinates. It labels these estimates and holds disabled items at their recorded position. They share the unit's road plan. They have no independent pathfinding or breakdown model. Generic sections and unmanifested freight still represent groups. Older recordings retain schematic placement.

## Aviation

New reactive campaigns use an elongated patrol with tangent turns. The campaign aligns patrols with the sector and the live waypoint generator uses the inbound direction. Old saves lacking reactive_flights retain the previous route. The strategic model checks individual friendly tails on its 30-second clock. It considers forward aspect, weather, light, doctrine skill, vertical separation and the type and service-year sensor table. A local cue changes the observing pilot's task without automatically publishing a sector report. Loss of contact can return a patrol to station. Close visual contact can interrupt a support pass. The existing ground-control path remains separate.

A package can now meet a responding pair on different main route legs. The strategic resolver still adjudicates at most one battle per package. This leaves short encounters between samples, independent opponent reactions and repeated engagements unresolved. Live AirFightSession retains its own sensing and weapons simulation. Future work includes matching the two clocks, terrain occlusion, contrails and ground effects, individual crew perks, cooperative tactics and formal transfers. Check replay parity with and without a recorder.

## Evidence and estimates

The [NDU history of aerial combat over North Vietnam](https://ndupress.ndu.edu/Portals/68/Documents/jfq/jfq-96/JFQ-96_74-83_Angevine.pdf) describes airborne radar and relayed warnings from Teaball. [NATO's E-3A history](https://www.nato.int/en/news-and-events/articles/news/2012/06/20/awacs-celebrate-30th-anniversary) dates the first arrival to 1982. Neither source establishes universal awareness. Existing theatre and faction rules govern availability. The new spacing, patrol dimensions, timing, probabilities, decision weights and thresholds are gameplay estimates. The sensor data retains the qualifications in data/air_war/sensors.json.
