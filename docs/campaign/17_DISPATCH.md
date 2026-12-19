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

Fresh campaigns enable recurrent_air. Older saves without that flag keep their legacy resolution. Strategic scans interleave with route steps. The opponent assesses at flight level and Pannonia at tail level. The picture includes visual and radar cues, masking, contrails and available reports. A responding pair can meet the same package again after 90 seconds. Survivors carry their remaining stores. Tests in test_air_fight cover a distant escort and exhausted stores.

A strategic encounter still resolves in a single tick. Range checks use participating aircraft positions in three dimensions. AAM records identify the shooter and target and store both positions at resolution. The review estimates flight time backwards using mean speed and draws an interpolated path. It cannot recover the launch time, guidance history or a missing historical shooter. Legacy package attribution is a lead for inspection only. Live AirFightSession has its own simulation.

## Crossing contacts and altitude

For recurrent campaigns, finish friendly movement before comparing positions at the decision tick. Evaluate nearby Pannonian airborne looks along the previous leg every five seconds using interpolated positions and reduced detection probabilities. The opposing flight still evaluates at the 30-second tick. Local radar and eye reports have separate identities, times and expiry. A return to base blocks a new pursuit while allowing observations. The inspector lists current air contacts. In a pilot view an unclassified radar return hides true affiliation.

The [RP-21 display description](https://www.mig-21-online.de/mig-21/funkmessvisier-2/) is a secondary source for a 20 km scale and sectors of ±30° horizontally and ±12° vertically. The campaign approximates a level nose and uses the display sector as a search gate. Detection range and probability remain gameplay estimates. Base clear-weather detection and classification gates are 9.5 km and 4.56 km respectively. Air-to-air looks use an estimated contrast multiplier up to 1.75 for high aircraft against the sky, with a further factor of 1.3 for directed attention. A possible trail above 7,500 m AGL can cue a search out to 30 km in good daylight. This is a probabilistic proxy without atmospheric ice or humidity modelling. A trail reports a coarse area and cannot identify a type.

For up to 90 seconds after a local fix, a returning blank scan leaves the pursuing patrol searching on estimated course. Course uses consecutive fixes of the same flight, capped at 350 m/s horizontally and 25 m/s vertically. The search order survives loss of a visual line. Fuel, weapons and recovery still constrain the response. Recurrent encounters include decoy flights. A participating patrol with a local fix no older than ten seconds on an active flight in the encounter has already acquired the package. An estimate or a trail never passes this check. A failed acquisition with fresh course memory leaves the pilot searching. The original rounds-nato case has a 412 m pass between tail 4 and raid/3/4 at 26,880,000 ms. The historical recording retains its original outcome.

The inspector shows the slope of the current recorded AGL leg. Diversions start at the interpolated altitude and can change height toward a reported contact or separate vertically before rejoining. The nominal 25 m/s limit is an estimate. Level patrol and return legs are intentional. These heights do not model aircraft attitude or an independent vertical manoeuvre by each wingman.

## Reading a recording

The inspector shows millisecond timestamps and distinguishes sampled positions from interpolation. Coordinates retain six decimal places in the recording. This precision describes the model, not independent telemetry. Strategic ground frames can be an hour apart. Named travelling components use the ten-second estimates described above, including corresponding route offsets in the Unreal director. Fresh campaigns also allow routine regimental relief based on command and unit condition. The review records changes of intent and encounters. Internal evaluations between events are not a decision transcript.

Use audit.py on both samlogs and ground.cjs on the combined review with the original Dispatch NATO recording included. Check the air layer, shooter and target navigation, rewind, repeated encounters and equipment separation. Remaining limits include contacts between scans, paired response requirements, abstract missile timing, independent pilot tactics, crew perks and formal transfers.

## Evidence and estimates

The [NDU history of aerial combat over North Vietnam](https://ndupress.ndu.edu/Portals/68/Documents/jfq/jfq-96/JFQ-96_74-83_Angevine.pdf) describes airborne radar and relayed warnings from Teaball. [NATO's E-3A history](https://www.nato.int/en/news-and-events/articles/news/2012/06/20/awacs-celebrate-30th-anniversary) dates the first arrival to 1982. Neither source establishes universal awareness. Existing theatre and faction rules govern availability. The new spacing, patrol dimensions, timing, probabilities, decision weights and thresholds are gameplay estimates. The sensor data retains the qualifications in data/air_war/sensors.json.
