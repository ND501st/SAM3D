# Pannonian campaign flight line

The continuous campaign uses the flight line when own aviation is enabled and the mission has a mapped airfield. Start a **new campaign** and open the F10 observer. Select a friendly aircraft to follow its tail through the handoff to a flying target. The detail line shows its phase, fuel and stores. Airfield entries show restrictions and the current engineering job. The crew's own map and instruments retain their normal information rules.

## The campaign fleet

New continuous games load `theatre_pannonia_supply.json`. The order of battle and supply table create 254 individual records. The count follows the data. The flight line uses the same roster as the campaign's rear services, including losses and aircraft displaced before the battery joined the war. The serial belongs to the airframe's original station. Its current station, parking bay and sortie number can change.

| Initial establishment | Aircraft | Strength |
| --- | --- | ---: |
| Fighter regiments | MiG-21MF, MiG-21bis, MiG-23ML | 108 |
| Fighter-bomber regiment and reconnaissance squadron | Su-22M3 | 34 |
| Training regiment | L-39 | 30 |
| Transport squadron | An-2, An-26 | 18 |
| Helicopter regiment | Mi-2, Mi-8, Mi-24D | 64 |

Kecel, Bory, Tiszavar, Soltvar, Lovas, Javor, the capital airport, Hradec, Lenta, Ralje and the Dombas helicopter base use the country's named anchors. The dispersal lane and bay spacing follow the runway length and the site's stand capacity. Dombas has pads only. Layouts, rig dimensions, combat effects, timing, thresholds, cargo units and issue rates are fictional game values.

Each fighter regiment can supply a duty pair. A reported request can call up a pair of fighter-bombers. The scheduler gives less-used available tails priority. A helicopter can take an inspection party to a damaged strip. Reserves still fly campaign support, ferry and other assignments. The game samples those trips from the campaign clock for display. They have simpler paths and retain the campaign's combat and service resolution. The district theatre and older games without a supply table keep their small independent duty flight.

## Decisions and persistence

* `MissionSession` steps `FlightLine` alongside the campaign. One airframe record owns its identity and resources. Departures use the parallel taxiway and wait for returning traffic. A wingman joins the lead after a holding orbit. A survivor can fly alone.
* During patrol and support the mission runner owns a real friendly aircraft, including IFF, detection, damage and pilot behaviour. The first injected raid starts the continuous air fight. Later packages join it, and the ground controller vectors friendly aircraft from its own delayed picture. The separate raid duty spawner stays off. The package bridge counts only engagements belonging to that package.
* A recent report of opposing forces in a sector with our own troops can dispatch the Su-22s. They fly to the reported line. A completed pass consumes stores and records a campaign action. It reduces the cohesion of one opposing first-echelon formation still in the sector by one percentage point. Empty sectors incur no loss. There is no individual vehicle damage assessment.
* Time on station, fuel reserve, expenditure, damage and pilot recall govern return. A damaged aircraft or one below emergency reserve gets priority and an inspection before service. A lost airframe stays lost. Ground refuelling and rearming happen sequentially. An inspection draws one part. Fuel moves in batches from the current base's jet fuel stock into the tank. A spent load requires a replacement from that base. The aircraft waits if stock is missing and issues resume on resupply. Refuelling is on the ground.
* A replayed booking excludes the aircraft from simultaneous campaign dispatch and automatic servicing. Burn is posted in batches and on changes of phase. The first expenditure commits one load, even when a fighter fires several times. Inventory moves, loss, diversion and release are all campaign actions. Both the tank contents and the remaining stores count toward the freight balance.
* The campaign checkpoint carries the tail, current field and stand, leg, pose, elapsed time, task, fuel, stores and emergency flags. A resumed patrol rejoins the runner from the saved point. Campaign checkpoints occur outside active packages. They do not restore an in-flight missile, a pilot's tactical memory or the exact position in the patrol circuit.
* Departure, recovery and rotary traffic use flight-line poses. They are visible in the entity feed but do not enter the combat simulation during those phases. Fixed-wing gear uses model-specific stances and folding struts. The fuel truck uses the project ATZ model. Workshop, ordnance and paving trucks have distinct procedural bodies. The Su-22 and MiG-23 use the existing art substitutions where installed. The F10 key remains the tail across changes of 3D actor.

## Airfield decisions

| Remaining function | Access |
| --- | --- |
| 100% | All supported types |
| 50% to below 100% | MiG-21s and helicopters |
| Below 50% | Helicopters only |
| Overrun | No friendly aircraft |

A departure rechecks the strip during taxi and roll. On closure it returns to stand or aborts the roll. A return checks again on final. A diversion reserves a free bay at the nearest compatible mapped field, where the aircraft can service and launch again. If none accepts it, it holds and checks again until it can divert, land or exhaust fuel. The Mi-8 uses the apron. Its visit does not deliver the runway repair load.

The existing engineer teams travel via a working materials yard. In the district theatre with no such yards, general depots provide the load. In a supply game the team draws 250 litres of diesel and one to ten lots of materials according to the lost fraction, rounded up. A country road route must exist. The material stock leaves the yard and stays in the freight balance as engineer cargo. An engineering truck follows the saved job's road geometry in the observer. Unloading transfers cargo to consumption and starts work. An invalidated delivery is recorded as a loss. There is no separate combat target for the truck en route. If every eligible depot is unavailable the field waits. On delivery the team needs `max(4, 48 × lost fraction)` hours of work, capped at 48. A fresh loss of function requires another load. The next campaign repair update after completion restores full access. The campaign action replay reconstructs these jobs. Old checkpoints retain their legacy repair history.

## Checks

Run `simcore/tests/test_sorties.cpp` with the simcore test runner. The test covers a full campaign turnaround, save data, a taxi recall, an aborted takeoff, alternate selection, an emergency go-around, rotary access, support dispatch, dynamic raid injection, air control and supply delays. Run `test_sustainment.cpp` and `test_rebuild.cpp` for shared fleet conservation, engineer ordering and replay. The dedicated tests also cover duplicate issues, stock starvation and redelivery after damage.

For an isolated development project, use the KesmarkRange map with `?SimWar=new:rebels?SimSeat=battery_commander`, `-game -unattended -SimSortieCheck` and `-ExecCmds="sam3d.TimeScale 32"`. The unattended development check starts a new game at 10:00 on day two for daylight visibility. The camera follows the Kecel lead, logs each observed phase and exits once that tail returns to readiness, on a second launch or after 5,300 simulated seconds. The log records the size of the roster, the number of relief aircraft dispatched and the freight balance. Screenshots go to the project's Saved screenshots directory when rendering is enabled. This starts a new campaign and may write its checkpoint, so use a disposable project. In a development check, `-SimLocalScenery` keeps the departure field in the detail window. Distant terrain can be absent from patrol frames in this mode.
