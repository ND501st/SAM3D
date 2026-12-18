# Pannonian campaign flight line

The continuous campaign uses the flight line when own aviation is enabled and the mission has a mapped airfield. Start a **new campaign** and open the F10 observer. Select a friendly aircraft to follow its tail through the handoff to a flying target. The detail line shows its phase, fuel and stores. Airfield entries show restrictions and the current engineering job. The crew's own map and instruments retain their normal information rules.

## Who flies

The order of battle in `data/command/oob_pannonia.json` supplies the types and home bases. Each of the following pairs represents a duty flight. The remainder of the regimental establishment stays abstract.

| Station | Duty aircraft | Assignment |
| --- | --- | --- |
| Kecel and Bory | MiG-21MF pair at each | Patrol and interception |
| Tiszavar | MiG-23ML pair | Patrol and interception |
| Soltvar | Su-22M3 pair | Close air support |
| Dombas | One Mi-8 | Inspection party to a damaged field |

All timings, access classes, routes within a field, service rates, fuel and stores fractions, flight profiles, support effects and duty allocations here are fictional game values. The country's site IDs anchor the district layouts in `data/maps/kesmark_range.json`. Runway, taxiway and shelter offsets follow `MapData` in `terrain_map.hpp`.

## Decisions and persistence

* `MissionSession` steps `FlightLine` alongside the campaign. One airframe record owns its identity and resources. Departures use the parallel taxiway and wait for returning traffic. A wingman joins the lead after a holding orbit. A survivor can fly alone.
* During patrol and support the mission runner owns a real friendly aircraft, including IFF, detection, damage and pilot behaviour. The first injected raid starts the continuous air fight. Later packages join it, and the ground controller vectors friendly aircraft from its own delayed picture. The separate raid duty spawner stays off. The package bridge counts only engagements belonging to that package.
* A recent report of opposing forces in a sector with our own troops can dispatch the Su-22s. They fly to the reported line. A completed pass consumes stores and records a campaign action. It reduces the cohesion of one opposing first-echelon formation still in the sector by one percentage point. Empty sectors incur no loss. There is no individual vehicle damage assessment.
* Time on station, fuel reserve, expenditure, damage and pilot recall govern return. A damaged aircraft or one below emergency reserve gets priority and an inspection before service. A lost airframe stays lost. Ground refuelling and rearming happen sequentially. Stocks are local abstractions. Tanker rendezvous in the air and the separate rear-services branch's fleet inventory are outside this model.
* The campaign checkpoint carries the tail, current field and stand, leg, pose, elapsed time, task, fuel, stores and emergency flags. A resumed patrol rejoins the runner from the saved point. Campaign checkpoints occur outside active packages. They do not restore an in-flight missile, a pilot's tactical memory or the exact position in the patrol circuit.
* Departure, recovery and rotary traffic use flight-line poses. They are visible in the entity feed but do not enter the combat simulation during those phases. The gear and service vehicles are generic visual stand-ins. The F10 key remains the tail across changes of 3D actor.

## Airfield decisions

| Remaining function | Access |
| --- | --- |
| 100% | All supported types |
| 50% to below 100% | MiG-21s and helicopters |
| Below 50% | Helicopters only |
| Overrun | No friendly aircraft |

A departure rechecks the strip during taxi and roll. On closure it returns to stand or aborts the roll. A return checks again on final. A diversion reserves a free bay at the nearest compatible mapped field, where the aircraft can service and launch again. If none accepts it, it holds and checks again until it can divert, land or exhaust fuel. The Mi-8 uses the apron. Its visit does not deliver the runway repair load.

The existing engineer teams travel via a working materials yard. In the district theatre with no such yards, general depots provide the load. The game models dispatch, travel and delivery through the team's depot choice and arrival time. It does not deduct a stockpile or simulate a separate convoy. If every eligible depot is unavailable the field waits. On delivery the team needs `max(4, 48 × lost fraction)` hours of work, capped at 48. A fresh loss of function requires another load. The next campaign repair update after completion restores full access. The campaign action replay reconstructs these jobs. Old checkpoints retain their legacy repair history.

## Checks

Run `simcore/tests/test_sorties.cpp` with the simcore test runner. The test covers a full campaign turnaround, save data, a taxi recall, an aborted takeoff, alternate selection, an emergency go-around, rotary access, support dispatch, dynamic raid injection, air control and supply delays. Run `test_rebuild.cpp` for shared engineer ordering and replay.

For an isolated development project, use the KesmarkRange map with `?SimWar=new:rebels?SimSeat=battery_commander`, `-game -unattended -SimSortieCheck` and `-ExecCmds="sam3d.TimeScale 32"`. The unattended development check starts a new game at 10:00 on day two for daylight visibility. The camera follows the Kecel lead, logs each observed phase and exits after a second launch or 5,300 simulated seconds. Screenshots go to the project's Saved screenshots directory when rendering is enabled. This starts a new campaign and may write its checkpoint, so use a disposable project. The local-only scenery option omits distant airfield detail.
