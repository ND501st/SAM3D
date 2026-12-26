# Ground warfare · movement on both sides

## Playing and reviewing

Start a new Pannonia campaign with fronts enabled. **F10** opens the live
observer map. At the default local setting (`sam3d.Views 2`), enable **Enemy**
to see opposing formations, their home air stations, radar and area air
defence where the campaign models them. The gold line is the current ground
front. Position markers move with campaign time. An arrow gives the travel
direction of a moving formation or regiment. Inspect a stack to cycle through
units at the same location. Zoom to 25 metres per pixel or closer for
individual vehicles in the viewport, including those outside the local scene.

At level 1 the live map only shows friendlies. The crew's **M** map, staff
reports and pilot observations retain their own sources, delays and errors.

In objective Campaign Review select **Ground**. Leave **All ground units**
on to keep both armies and their individual vehicles visible at every zoom.
Click a cluster to pick a unit without moving the camera. **Fit formation**
frames a selected formation or regiment at the current time. At close zoom,
lighter dots identify its vehicles. **Fit all** frames both armies again.
The viewer interpolates movement between recorded points
and keeps equipment at the site when only the site location is known.

**Next manoeuvre** advances to a formation changing orders.
Pick a movement type to narrow the list.
Inspect the formation to follow it, see its readiness and compare the centre
with the two flanks. A is toward lower station numbers along the original
border and B toward higher ones. Each chart shares a scale within that axis.
A gap is measured in map depth from the border. Select a regiment or vehicle
for the finer track. Turn on **Mix** and **Air & air defence** to see the
sorties in the same interval. A staff perspective switches to the reports
then available to that side.

### Following a low pass

In **Ground** choose **Vehicle AA** and click **Next manoeuvre**. The
inspector opens at the firing vehicle and lists its weapon, the aircraft
and the outcome. The **Pass broken off** and **Aircraft lost to vehicles**
filters appear when the recording contains those outcomes. **Pannonian CAS**,
**Opposing CAS** and **Helicopter raid** jump to recorded releases.
**Cancelled CAS** shows where an opposing attack run ended without
a release. Check the pilot's reason before attributing it to a vehicle. Counts are events per aircraft, so a
pair can produce two. Enable **Mix** and **Air & air defence** for the rest
of the flight. Coarse recordings interpolate aircraft between samples.
The burst event records the actual hull position and the aircraft height.

### Finding a crossing

In **Ground**, choose **Bridge crossing** in the movement menu and press
**Next manoeuvre**. The viewer follows a vehicle recorded on a road deck.
Use the state buttons to inspect the approach and exit. **Road march**,
**Forest cover**, **Town cover** and **Crossing blocked** are available
when the recording contains examples. At close zoom the map shows woodland,
the town footprint, river widths and road decks. A deck symbol marks the
map location. Traffic and bridge condition can change during the campaign.
**Fit all** returns to the overview.

## Historical basis and interpretation

| Evidence | Design consequence |
| --- | --- |
| [Corps sectors in NATO's Central Region, April 1984, map 702077](https://www.cia.gov/resources/csi/static/nato-intel-contradiction.pdf#page=9) | The map assigns neighbouring commands distinct areas of responsibility. In Pannonia, adjacent assault formations divide their allocated frontage. A covering formation can still screen the whole sector. The map supplies the idea of neighbouring sectors, with no transfer of real boundaries or distances. |
| US Army [FM 100-2-1, July 1984](https://archive.org/details/fm100-2-1), ch. 5, and [Reznichenko, Tactics, 1984 edition in translation](https://archive.org/details/DTIC_ADA183185) | The US assessment and Soviet account inform the distinction between march, deployed first echelon, support and follow-on forces. The [Pact source notes](../research/fronts_2026-11/pact_ground.md) give page references and disagreements. |
| US Army [FM 100-5, Operations, August 1982](https://archive.org/details/FM100-5Operations1982), chs. 6–9 and 11–12, with [NATO source notes](../research/fronts_2026-11/nato_ground.md) | Cover, delay, defence in depth and commitment of reserves are distinct jobs. The scenario's NATO offensive is fictional. No single fixed division frontage is attributed to NATO doctrine. |
| [Warning of War in Europe, September 1989, fig. 1](https://www.cia.gov/resources/csi/static/At-Cold-Wars-End-US-Intelligence-on-the-Soviet-Union-and-Eastern-Europe-1989-1991.pdf#page=363) | Later intelligence estimate used for comparison of first and follow-on groupings only. Equipment, strengths and timing still come from the scenario's period data. |

These sources describe organisations and ideas. **All new geometry, spacing,
speed limits and response coefficients are game estimates**. Existing
[orders and doctrine](03_GROUND_WAR.md) decide when to attack, halt, commit
a reserve, break off or counterattack. No phase is triggered just because the
map has been static for a while.

## How opposing formations occupy the front

The line of contact still has an 8 km breakthrough in the conventional
campaigns. The breakthrough controls where the front moves. The ground
orders of battle and doctrine determine how much ground the troops occupy.
Widths below are distances along the original border. A width in the
inspector describes an order. Vehicles take time to reach their stations.

| Opponent | Deployment in the national scenario |
| --- | --- |
| [Warsaw Pact](../../data/air_war/ground_warsaw_pact.json) | Neighbouring motor rifle divisions each take a 20 km strip. First-echelon regiments divide their strip. The tank division assembles in depth and, when committed, follows the selected penetration on an 8 km frontage. |
| [NATO](../../data/air_war/ground_nato.json) | The cavalry screen covers both 15 km main divisions. Their brigades alternate forward and supporting groups behind the screen. The supporting division has its own 15 km approach. |
| [Neutral Noric Republic](../../data/air_war/ground_neutral.json) | Two brigades lead on a 15 km road axis with the third behind. Territorial regiments assemble separately and take opposite shoulders when released. Their orders follow the route crossing even where it projects outside the named sector. |
| [Rava Front in the civil war](../../data/air_war/ground_rebels.json) | Line brigades divide shared sectors in geographic order and hold dispersed positions. The groups nearest the raid crossing move out and back. The rest remain on the line. The reserve assembles around its own garrison. |

An interval slides along the border to fit at its ends. Each group uses
stable vehicle slots, so losses leave holes. Guns and transport stand
behind the combat groups. Movement uses the existing time, fuel and travel
limits. Enemy reserves head for the assigned positions during the march.
The sector model still resolves combat and losses at formation level.
A raid party represents the visible movement of part of that formation.
Changing the layout can affect the local balance on each flank, sightings
from aircraft and which vehicles are exposed to an air attack.

## One clock, several views

1. At the start of combat, simcore samples the operational fighting vehicles
   on each shoulder of each active conventional axis. It weights local
   presence by supply, cohesion, condition, ammunition and fuel. Relative
   concentration is compared between sides before resolving any axis.
   The absolute strength already enters sector combat. Raids keep their
   existing short incursion model.
2. The central penetration uses the existing sector result, crossing delays
   and limits on advance. Each side of the penetration can lag, give ground
   or regroup. A gap of one half-frontage caps the loss of support at 18%.
   That factor applies to the invading formation's power in both attack and
   counterattack. The existing loss calculation remains the only aggregate
   casualty roll. The front interpolates from centre to each shoulder, then
   tapers into the unaffected line. Overlaps still take the deepest advance.
3. The ground clock completes the previous movement, charges the fuel,
   reconciles whole vehicles and issues destinations for the next hour.
   Co-attacking divisions take separate strips. The screen leads, with
   follow-on regiments, artillery and transport in depth. March packets head
   for the existing assigned axis and arrival time. A broken unit's survivors
   withdraw toward their own rear. The 24 km hourly cap and fuel still bind.
4. A surviving vehicle samples its current path. A disabling or fatal
   hit fixes its location immediately. Aggregate markers are the mean of
   operational hulls at that time, with a unit anchor for empty groups.
   A casualty or reinforcement can shift that mean. The nearest-vehicle
   search first rejects formations outside the swept bounds of their legs.
5. Aircraft identification and close support, local mission placement,
   unrestricted F10 and objective review share those positions. The moving
   contact line continues into air planning, site overruns, reporting and
   supply. Combat runs in simcore. The local navigation system retains
   authority over visible movers, which are drawn only once.

## Terrain and counterattacks

Mixed columns use the day, night and cross-country speeds in
[the ground tables](../../data/gameplay/ground_war.json), which cite
FM 100-2-1, p. 5-2. The counterattack decision retains the commander's
reported strength, momentum and planning delay. The rules below translate
those orders into play. All dimensions, weights and thresholds below are
SAM3D estimates for the fictional country.

* The country road graph supplies the junctions, bends and named bridge
  crossings. [MarchTerrain](../../simcore/include/simcore/ground_war/march_terrain.hpp)
  connects it to dry ground on a 2.4 km mesh. Every off-road segment is
  checked against river widths and lake edges. A short dry move can go
  directly. On longer moves a shared search compares road and field time.
  The vehicles take their own entry and exit links, using their own fuel.
  The speed and fuel limits apply to distance driven around bends.
* The air war's bridge state physically stops traffic. A formation encountering
  a cut records it for rerouting. Without a route it waits on its own bank.
  Repairs reopen the crossing at a ground tick. Bridge cuts during a leg are
  checked when the next hourly order is issued. The strategic axis still
  uses its existing river crossing delays. The map does not add a pontoon
  bridge or model individual vehicle collisions.
* Positions use forest polygons and settlement radii within 800 m of the
  assigned place. Neighbours search in the same order. Marsh, woodland
  and built-up ground slow field travel. Holding under cover adds 12% to
  the local contribution of an assembled fighting vehicle. A late vehicle
  contributes 70%, one held up at a crossing 25%. These are adjustments
  to the existing sector resolution, with losses still reconciled once.
* Commands compare the approaches to both shoulders at the reported depth.
  Cover, the way across water, distance and road access influence the choice.
  One leading packet in three can turn within its frontage while the centre
  holds. Counterattack reserves march to a shoulder and turn inward as the
  penetration shrinks. The scheduled arrival is the earliest commitment.
  Half of each ordered formation's operational fighting vehicles must be
  within a 3 km approach on dry ground. A coordinated counterattack waits
  for the other formations committed to the same axis.
* Ground orders remain hourly. SimCore samples each vehicle between route
  corners and computes the moving mean for each regiment and formation.
  A mean can lie over a river while the formation straddles its banks.
  F10 uses the current segment for direction. Objective review writes
  traversed vehicle turns up to the next observation or hit. Group symbols
  interpolate between recorded samples. Unreal still presents the simulation.

## Ground tactics and air support

New national campaigns with mapped movement enable `combined_arms`.
A save without this field continues under its previous rules. All timings,
grid sizes, mount classes, probabilities and sortie weights below are
fictional balance choices. They use the vehicles and aircraft already
present in the campaign. They are not historical performance data.

While an axis is contested its forward elements update both wings every
three campaign hours. A contact can include a 1.5 km grid occupied at
observation time. The normal reporting delays apply. The strength report
can later replace a fix, and a pilot still has to find the target.

A covering unit probes. A committed formation can reinforce the probe
after a **new** report shows progress. A thin, exposed flank takes
priority over continuing the push. Fatigue, an active crossing, a
counterattack report or stale information can interrupt the manoeuvre.
A halt allows nearby supplied vehicles to close a gap up to the current
tip. The counterattack commander compares reported wing depths and the
approach terrain. Only lead packets turn inside their assigned frontage.
Pact divisions, NATO screens and brigades, and Noric units have different
review intervals. Irregular raids retain their shorter local attacks.

Pannonian ground liaison dispatches helicopter and jet pairs independently.
A sector with a pair on the way waits. An unavailable pair leaves the
request open for other aircraft. Clearance, visual recognition, weather,
serviceability, fuel and rearm still matter. The opposing staff weights
permitted helicopter and support missions before normalising its cycle
budget. For aircraft designated for close support, the permanent base
minimises total distance to the front's entry gates. Flight plans, range
checks and staging use the same base. A line group can still be identified
in daylight when a night raid has ended, at its actual occupied positions. A fresh ground reconnaissance report can refine a known troop
target for these two mission types. An older controller sighting cannot
replace a newer grid. A pass may find a real dispersed vehicle well away
from the supply anchor. A direct hit debits that hull once, without also
charging the anchor.

### Vehicle fire

SimCore checks for one local response per attacking aircraft at the pass.
The current vehicle track, visibility, readiness, movement and ammunition
determine the best available mount. For example, a BMP-2 uses the
autocannon group, a BTR-60 the heavy machine gun group and a BMP-1 the
mounted machine gun group. Unlisted types, support trucks, depleted hulls
and immobilised vehicles cannot fire. A burst takes three percentage
points of the hull's ammunition and imposes a one-minute cooldown.

A harassed pilot can continue. A repelled pilot keeps the load and
withdraws. A kill enters the existing aircraft loss ledger. Dedicated
air defence continues on its own clock. Vehicle fire applies to SimCore
campaign passes, with individual moving vehicles in Unreal. There is
no separate actor-level gun simulation or barrage against general overflights.

## Save and recording contract

New campaigns enable `ground_paths`. Saves lacking this key continue to use
straight hourly legs. Start a new campaign for the terrain rules.

New campaigns use `ground_frontages` with deployed fleets and manoeuvre.
Without this key a save replays its original narrow deployment. Existing
recordings always display their original positions.

New campaigns use `ground_manoeuvre` with deployed fleets. A save lacking
this key replays the prior hourly model. An older save without `ground_mode`
keeps the entire ground war off. Exercise these as different histories.
Turning off the ground front after the fact can change the set of air raids
and invalidate recorded player decisions.

State row column 10 (zero-based) in a new recording can contain **2**. It
describes an outgoing ground move, even if the next state is stationary,
disabled or destroyed. Interpolate only in objective view with a recorded
endpoint within one hour. A value of **1** keeps the previous two-endpoint
rule. A value of **0** holds. The inspector reads recorded depths, never a
future report. Newer review controls also work with old logs without
inventing missing orders.

## Week-long checks

The following results include terrain movement and faction frontages. The seed 6 national
ground test measured each opening span by projecting operational vehicles
onto the original border and taking the distance between the extremes.

| Formation | Previous span | New span |
| --- | ---: | ---: |
| Pact 35th Motor Rifle Division | 3.9 km | 19.8 km |
| Pact 39th Motor Rifle Division | 3.9 km | 19.6 km |
| NATO 2nd Armoured Cavalry Regiment | 7.6 km | 29.3 km |
| NATO 1st Armoured Division | 3.8 km | 14.4 km |
| Noric mechanised division | 7.9 km | 14.8 km |
| Rava Front 2nd Brigade | 0.2 km | 18.5 km |

In a ground-only check, each opponent played seven days on the national
theatre with seeds 1 through 12. Weather stayed clear and the vehicle
service callback accepted all issues. The command and sector logic ran
normally. The counts below are runs with at least one counterattack hour.

| Opponent | Counterattack in 12 runs | Median maximum advance | Median depth at day 7 |
| --- | ---: | ---: | ---: |
| Warsaw Pact | 11 | 42.38 km | 42.38 km |
| NATO | 2 | 38.11 km | 38.11 km |
| Noric Republic | 12 | 17.93 km | 0 km |
| Rava Front | 0 | 2.71 km | 2.29 km |

Depth is the deepest active penetration across all axes. The raid model
has no sustained counterattack. In all 48 runs the shoulders stayed
between zero and the tip and no vehicle leg exceeded 24 km. Formations
gave ground under counterattack. No whole formation entered the spent
state and moved in this well-supplied sample. The separate forced-loss
test verifies the movement of dispersed survivors.

A deliberately severe follow-up used seeds 1–6 on the three conventional
fronts. Pannonian supply was set to 15% before each hour and the service
callback declined all issues. A synthetic damage pulse removed operational
combat vehicles in slots 0–4 of each ten on the first axis's defending
roster at hour 18 (hour 110 for the later NATO opening). Commanders ordered
a withdrawal with survivors moving back in 12 of 18 runs. None dispersed.
This is a check that the orders and movement work under stress. It does
not estimate how often those conditions should occur.

A separate seed 6 check ran all four ground campaigns for fourteen days.
It intersected the actual motion segments with river centre lines. All
27,386 segment intersections fell within 52 m of a road crossing, allowing
for the graph's 50 m junction merging and coordinate rounding. Entering
and leaving a deck can produce two intersections. The Rava raid groups
did not cross a river in that sample.

## Verification

Run the header check and the `ground terrain`, `ground manoeuvre` and `ground war (F3.3)`
cases in `test_ground_war.cpp`. The hand cases cover unequal pressure,
regrouping, a mid-move hit and repair, withdrawal, reverse resolution order,
save restoration and both legacy modes. Also run the ground vehicle test
from `test_review.cpp` and the F5.2 cases in `test_ground_levels.cpp`.

For a portable example build `supply_balance` and run these from the project
root, using the binary's local path and an existing output folder.

```text
supply_balance data warsaw_pact 1 6 out/ground-warfare.samlog --coarse-review
python tools/review/audit.py out/ground-warfare.samlog --vehicles out/hulls.csv
python tools/review/build.py -o out/ground.html out/ground-warfare.samlog
node tools/review/manoeuvre.cjs out/ground.html
```

For the second example, run the same command with the arguments
`data neutral 4 6 out/counterattack.samlog --coarse-review`. Pass both
recordings to the viewer builder in that order. The run picker then opens
the Noric campaign on the first counterattack. The browser test checks that
both armies reverse roles and that the front returns to the border.

For the covering force and the civil war, record one day each with the same
seed and coarse review option. Use faction **nato** with file stem
**nato-screen** and **rebels** with **rava-line**. Rava opens during a
night raid. NATO holds until hour 96. To see the advance too, simulate all
five days and attach the observer for the last 24 hours.
NATO opens on the first recorded movement after the attack order.

~~~text
supply_balance data nato 5 6 out/nato-advance.samlog --review-last-day --coarse-review
~~~

Two optional recordings exercise the air support controls. The first
picks up a mission filed the previous evening. The second is a separate
example selected for a vehicle shootdown. Keep the file stems when
building the viewer.

~~~text
supply_balance data warsaw_pact 2 6 out/pact-support.samlog --review-last-day --coarse-review
supply_balance data rebels 1 13 out/rava-aa.samlog --coarse-review
~~~

Pass the recordings to the viewer builder with the Pact first. Run the same
browser check on the combined page to verify deployment labels and framing.

The example uses coarse aircraft samples to keep file size down. Vehicle
sampling is unchanged. The browser check needs Playwright and Chrome. It
checks both sides, scrubbed midpoints, maximum travel, a missing sample,
the movement controls, the depth chart and a restricted view.

For the live test use a disposable campaign and `-unattended -SimLiveMapCheck`.
Compare `GroundMapCheck` at `sam3d.Views 2` and `1`. Expect no hostile
groups, exterior sites or front vertices at level 1. A quiet hour can have
zero moving groups.

### Campaign comparison

These are observed results in five fixed windows at seed 6 against
revision `945456e`. Each aircraft counts separately. A release counts
a pass that expended stores, regardless of whether a vehicle was hit.
Old → new figures use matching factions, hours and observer settings.

| Recording | Pannonian CAS departures | Pannonian CAS releases | Opposing helicopter releases | Vehicle bursts | Passes stopped by vehicles |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pact day 1 | 24 → 32 | 2 → 9 | 4 → 10 | 10 | 0 |
| NATO day 1 | 24 → 32 | 8 → 30 | 0 → 4 | 32 | 1 |
| NATO day 5 | 24 → 26 | 11 → 21 | 0 → 0 | 25 | 1 |
| Noric days 1–4 | 48 → 50 | 6 → 19 | 0 → 0 | 22 | 2 |
| Rava day 1 | 12 → 16 | 0 → 5 | 0 → 0 | 6 | 1 |
| Total | 132 → 156 | 27 → 84 | 4 → 14 | 95 | 5 |

Pannonian helicopter departures rose from 42 to 56 overall. The southern
fronts gained service while the two northern opening days used more
jets. No opposing fixed-wing CAS release or vehicle kill occurred in
these five windows. Do not count a plan, departure or clearance as a
successful attack.

Two further recordings are outside the comparison. In **Pact air
support** three flights of four Su-25s depart, but the attack does not
deliver. Review the cancelled passes to see the threat and position
checks. In **Rava · vehicle AA · seed 13** the firing T-55 is credited
with a single Mi-24D loss. The browser check verifies both ends of the
event and rejects a subsequent CAS release by that aircraft.
