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

### Following relief and losses

Choose **Ground fire** and **Next manoeuvre** in an objective recording.
The map frames the firing vehicle and wreck together. The dashed line
identifies the credited pair at the hour of loss. Click **Firing vehicle**
in the inspector to follow the other end. The option needs both sides,
ground vehicles and the kills log enabled. **Breaking contact** and
**Consolidating** follow actual vehicle legs. **Surrenders** selects
the loss at its recorded time. Older campaigns may instead offer
**Abandoned vehicles**. **Assembly losses** appears when a recorded
barracks strike destroys equipment that had actually gathered there.

Choose **Relief column**, then follow the replacement to the front.
The outgoing formation changes to **Withdrawing** on handover.
**Rebuilding**, **Mustering** and **Rebuilt reserve** show the return
journey and the preparation for another order. A formation's inspector
shows its assembly area, the share of its original establishment still
available, vehicles separated and surrendered, and the remaining pool.
For Pannonia, check command, freight, industrial capacity and barracks
condition separately when refit slows. These are objective diagnostics.

For local handovers, follow **Regimental relief**, **Regiment retiring**
and **Regiment refitting**. Inspect the regiment for its connected
vehicles, arrival count, time on the line and replacements issued.
Use **Moving reserve orders** and **Mustering reserve orders** for
the assigned locations. A reserve may have moved since the report.
Choose **Interdiction hits** to find actual losses of function. The plan
lists the objective and the source and age of the report at planning time.
A mission that missed or turned back has no hit entry. A reserve
site's impact percentage measures immediate disruption. The next ground
update applies the configured share to strength and cohesion, then
synchronises the site with the surviving unit. Check the regiment for
its actual count of working vehicles.

### Comparing the fronts

The paired Ground Warfare chapters include two recorded lines. Red
shows the live campaign. Dashed blue shows a control run from the same
seed with damage withheld on successful interdiction hits against the
assigned objective. All other combat continues. Toggle **Compare fronts**
or use **Peak gap** to jump to the largest absolute difference in the
chapter. The distance compares penetration at the same station and hour.
The hit count includes successful damage events since the campaign began.
A package can produce several hits. A wider local gap can favour either
army. Once damage changes the campaign, later orders, losses, repairs
and random draws can diverge. The comparison measures the combined
result and cannot attribute a particular advance to a single bomb.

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
The sector model still resolves each formation’s share of the battle.
Individual vehicle exchanges are described below.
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
   A split formation follows its connected body while that body is the
   majority. The separated hulls retain their own map points.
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

### Support passes

Start a new mapped campaign with ground warfare enabled. In objective
Ground review, select **Su-25 releases**, **A-10A releases**, **Rocket
salvos**, **Pop-up** or **Remask**, then **Next manoeuvre**. A choice
appears only when the recording contains a visible example. In Inspect,
use **Go to impact** and **Back to release**. The movement button resumes
from that aircraft even if two crews fired at the same time. The report
age describes what went into the original plan. The impact can be on
empty ground after a formation has moved.

The earlier flight flag marked the end of a scheduled pass. Count a
release from the aircraft's own weapons event. For a planned low pass the
planner preserves the delivery heights through staging, prices the route
to the actual field and works back from the booked time at loaded speed
and climb limits. An aircraft still converging on its first pass with
fuel and recovery time can have one short extension. It keeps the same
load reserved during the approach. A withdrawal, evasion or loss can
still prevent delivery. The recorded decision and result belong to the
individual aircraft.

Ground liaison can use a dated contact grid after a newer strength
report. A later request against the same grid must be separated by at
least an hour. A single flight can answer a small request. A faction
with airborne alert can reserve one pair from an eligible CAS squadron
before filling the rest from the largest reserves. Both the squadron and
the existing alert allowance must cover the pair. This gives NATO's A-10A
squadron a chance to answer a call. A general alert with a whole flight
available can still send that full flight. Ground-only alert schedules
retain their original allocation rules. A 20% increase in planned support aircraft turnaround capacity
and shorter Pannonian dispatch intervals are game balance estimates.
They do not guarantee that a crew, a fresh request or stores are available.

Helicopter crews approach low and rise in succession, then descend as
they leave or break off. An order changes the aircraft's goal. Actual
movement follows the flight model. The period references are the
[16 September 1971 Congressional Record, p. 32265](https://www.govinfo.gov/content/pkg/GPO-CRECB-1971-pt24/pdf/GPO-CRECB-1971-pt24-6-3.pdf#page=48)
on masking, brief exposure and visibility limits, and
[Air Force Magazine, September 1980, pp. 46–47](https://www.airandspaceforces.com/app/uploads/2024/08/AFmag_1980_09.pdf#page=49)
on cooperation between scouts and attack helicopters. These are qualitative
influences. The stagger, heights and timing are low-confidence game
estimates. Changing profile gives no automatic sighting or immunity.

An opposing rocket pass in this model expends the remaining rack once.
SimCore holds the aim point fixed from release and resolves the impact
after the store's estimated travel time. Review draws a single interpolated
salvo between recorded endpoints. There is no individual rocket tracking.
Existing Pannonian CAS load events do not identify individual rockets.
Coarse recordings retain motion samples for support aircraft.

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

## Losses, isolation and reserves

The rates below are game estimates. They apply to a new mapped campaign
with combined arms. There is no additional firing loop in Unreal.

- Each hour both sides use the same snapshot of fighting vehicles.
  Simcore matches whole write-offs from sector combat to nearby opponents
  with ammunition. It applies the casualties after choosing both sets of
  shots. A staggered five-hour opportunity allows a local loss even when
  aggregate wear has yet to produce a whole write-off. Only an extra
  loss debits the holding again. Unmatched aggregate losses retain an
  unknown cause. A wreck keeps its ID and a replacement gets a new one.
- The line and a local screen of opposing vehicles guard each bend of
  every driven road or cross-country leg. Exposed vehicles may break
  contact while a friendly route remains. Once overrun they lose service.
  Survivors may gather near a friendly group in the same pocket, including
  one from another regiment. Every bend must stay inside the pocket and
  clear of enemy vehicles. Pressure, support, fuel, ammunition, strength
  and cohesion determine whether they hold or surrender. Surrender ends
  the vehicle immediately with a distinct cause and no shooter credit.
  A destroyed vehicle stays lost. Surviving vehicles can reconnect when
  control returns with a 350 m margin. Only older campaigns use timed
  abandonment. A formation with at least half its
  operational fighting vehicles separated cannot be dispatched.
  The model samples territory along the front and local occupied roads.
  It does not compute a continuous territorial ownership map.
- Reserves gather around friendly barracks or their faction's rear
  assembly areas. A local reserve regiment keeps its assigned garrison
  while it remains safely behind the line. Two thirds must be within 3.5 km. Preparation takes
  six effective hours for a normal formation or twelve for a front
  reserve. A local commander can request relief below 92% of original
  strength, or at 98% or less after sustained fighting. The senior uses
  the reported picture, staff delay and spare availability. An arrival
  time is a lower bound. At least half the column must reach its positions.
  A co-holder can cover a retirement if the other fronts remain manned.
  The staff space planned handovers on the same axis by twelve hours.
- The outgoing unit must get back to its assembly area. Rebuilding takes
  at least twelve effective hours, with a finite replacement allowance of
  20% of original strength. Each hour can restore up to 0.6% of original
  personnel and each equipment type at full capacity. Vehicles in repair
  occupy their existing slots. The unit needs 60% strength and 70%
  cohesion to reform, then must complete muster again. The original
  establishment stays fixed across tours. A shattered formation can
  exhaust its pool without returning. Air defence battery spares have
  their own [stock balance](../campaign/41_BATTERY_SPARES.md).
- Pannonian headquarters and command posts affect orders and work.
  Depot and transport service affect movement and distribution. Power
  and factories affect industrial output. Each provider group weighs
  its nearest facility at 55% and the national mean at 45%. Barracks
  condition, freight, industry and command multiply for refit capacity.
  A fresh drop at a barracks also damages the share physically assembled
  there and interrupts work. Continuing damage reduces output every
  hour without repeating the initial loss. The opposing army uses its
  existing aggregate supplies and individual vehicle losses.

### Local relief and air interdiction

These are gameplay estimates. In both ground detail levels, line duty,
equipment loss and requests for relief add urgency. A division can
send a spare regiment with at least 60% connected strength. The old
regiment holds its assignment until the command delay has elapsed and
at least half of the incoming operational vehicles have reached the
handover area. A lost, cut off or overdue relief can fail. The retiring
regiment has to reach its own refit area. Work uses supply, command,
freight and industry and takes at least six effective hours. Replacements
use fresh serials, share the division's finite allowance and exclude
vehicles already in repair. Orders to move or rebuild the entire formation
take precedence over local handovers.

NATO and Pact strike plans can nominate known bridges, depots, barracks,
headquarters and industry. Bridges contribute to the transport capacity
used for distribution. Only a report can identify moving or mustering
reserves. The game attaches activity to a dated sighting from reconnaissance,
satellite imagery, pilot reports, agents or intercepted traffic. It uses
the existing delivery delays and map uncertainty. Moving reports expire
for nomination after six hours and muster reports after twelve. Old reports
may still prompt reconnaissance. Plans compete for available sorties and
remain subject to political limits, risk and weather. A crew can visually
recognise the assigned objective in its search area before release.
Recognition still leaves aim error. A reserve can leave before a raid arrives.

To reproduce a comparison, run the offline target from the repository root.
The normal run creates one recording per day. Use a fresh file for each
paired chapter. For the other opponent use `nato` and separate filenames.

```
front_study warsaw_pact 7 6 out/pact.samlog > out/campaign.csv
front_study warsaw_pact 7 6 --control > out/control.csv
python tools/review/compare_fronts.py out/campaign.csv out/control.csv out/pact.samlog.1 out/front-pact-1.gz
python tools/review/build.py -o out/fronts.html out/front-pact-1.gz
```

The comparison tool checks for identical plans and front positions before
the first damage, matching first hits, and agreement between the measured
line and each hourly replay. Control mode exists only in the offline study.
The game and the restricted crew views receive no comparison data.

### Open sectors and relief

New mapped field campaigns set `gap_response`. A save without the key
continues with its original movement and relief rules.

In the earlier Pact seed 6 supply replay, the 9th asked to retire at H+63
and was told to hold at H+67. It broke at H+69. Its request was lost when
it left the axis. The 7th became available at H+79. The opposing centre
then reached its 60.87 km objective at H+80 with the slower flank at
25.93 km. Use elapsed hours for those figures. The review clock starts
at 04:00.

A sector now remembers when its last holder left. After the reporting
delay the army retries following each muster, ahead of routine rotations.
A counterattack under way or a relief already on the road precludes a
second dispatch. The national commander can release the national reserve
after 12 hours if the reported breach has reached the main zone. The
reserve follows the usual planning, march and assembly checks. Even if
the old occupant returns, the arrival order only closes the gap.

In the original NATO seed 6 recording the 5th Panzer withdrew at H+152
because the 1st Armored was on the same axis. The two divisions were
about 25 km apart. A voluntary handover to a co-holder now needs at least
a fifth of its available vehicles within one first-echelon depth of the
old position. A collapse can still force a withdrawal. The south-western
group is the campaign object for the 72nd Motor Rifle Regiment. It follows
the regiment's track and cannot make a separate local move. Isolated
vehicles remain on the map even when their parent group moves away.

On an open axis a supplied attacker can maintain the terrain-adjusted
pursuit rate even after a poor combat draw. Its wings can close up as
the centre waits at a river. A stalled force can restart. At the first
objective the main drive can continue to its next deeper planned goal
when unopposed. The Pact route continues toward Kesmark. Crossings and
the final limit still apply. Raids and politically limited drives do
not acquire additional objectives. All thresholds for these decisions
are game estimates.

### Movement behind the front

The campaign checks entire route segments against the moving line.
A road or rail detour excludes cut bridges and edges in enemy territory.
A convoy holds if no path remains. A changed endpoint or route consumes
real movement time from the convoy's last position. A mobile site under
pressure packs, moves and sets up. If the front cuts an active march,
the unit stops where the column has reached and can try a new route
or be overrun. Static sites can still be lost. These checks use the
game's line of contact, sampled at intervals of at most 250 m.
The player retains control of mission orders.

In Campaign Review, choose **Follow unit** on the Ground map at the
current time. Use **Exploiting gap** or **Relief column** in the movement
list to find the events recorded in a chapter. **Peak gap** continues
to compare interdiction outcomes for the same rules and seed.

### Seven-day checks with open sectors

The supply campaign starts at 04:00. Each row below covers seven
days. The last column gives the largest signed difference in penetration
at a sampled station with interdiction damage enabled compared with
the same seed with that damage withheld. A positive value means the
attacker went deeper. Changing the route or timing of a relief can
also reduce penetration. These are individual replays, not averages.

| Campaign | Hits | Largest difference |
| --- | ---: | ---: |
| Pact seed 6 | 6 | −8.82 km at H+122 |
| NATO seed 6 | 11 | +4.10 km at H+168 |
| NATO seed 13 | 9 | −5.78 km at H+168 |

In the Pact run, the 9th broke at H+66. The centre continued past its
first goal at H+75. At H+80 the centre was 66.55 km in and the slower
flank 60.09 km in. The 7th received its relief order at H+88 and took
up the defence at H+103, 98 km in. Follow the 7th at D04 22:00 and
D05 12:00 to see the march and the deployment.

In both NATO runs, follow the 5th Panzer at D07 15:00 to see it
exploiting the opening. At D07 18:00 the 72nd was defending a pocket
in seed 6 and dispersing in seed 13. The south-western group shared
its position in both. The regiment marker stayed in place through
19:00 in both runs. It follows the mean position of surviving combat
vehicles, so losses in a separated group can still shift the centre.
Individual vehicles retain their own tracks.

For an example of a mobile site leaving, select the Rava dam S-125
in the Pact run at D01 19:00 and again at 22:00. The Paksany S-125
reported a route cut at H+140 and H+143 in the two NATO runs.
The fourth column on the southern road was held on an enemy-controlled
route at D06 04:00 in NATO seed 6.

### Seven-day comparison results before open-sector changes

All three campaigns used the supply theatre with fronts enabled.
The controls flew the missions and withheld only the designated
interdiction damage. The runs matched through the last hourly sample
before the first such hit. Each row gives the largest local difference
in penetration. A negative value means the attackers covered less ground
there than in the control. The final range spans all stations.

| Opponent and seed | Assigned packages | Packages that damaged their target | Damage events | Peak local difference | First peak hour | Final range |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Warsaw Pact 6 | 32 | 2 | 8 | −5.69 km | 75 | −1.29 to +1.21 km |
| NATO 6 | 27 | 3 | 3 | −93 m | 157 | −93 to +89 m |
| NATO 13 | 26 | 4 | 5 | −12.18 km | 155 | −5.62 to 0 km |

In the Pact run the central ammunition depot fell from full function
to 25% around hour 28. The western group was hit while mustering on
day seven. In NATO seed 13 the 93rd Tank Regiment was struck around
hour 59. Its operational count went from 94 to 92 at the next ground
update. Across these runs both factions ordered attacks on moving
reserves, depots, bridges, headquarters and industry. Confirmed damage
to assigned objectives was confined to depots and mustering reserves.
The results show changes in local front positions, with no consistent
advantage for the attacker. A larger sample is needed to estimate
the average effect on campaign balance.

## Save and recording contract

New campaigns enable `local_relief` and `rear_tasking`. Missing keys
retain earlier rotation, isolation and air planning behaviour.


New mapped campaigns store `field_cycle`. Restoring a save without this
flag keeps its prior loss, movement and reorganisation rules. Start a new
campaign to use the new rules. Older recordings have no inferred shooters.


New mapped campaigns use `support_runs` with `combined_arms`.
A save without the new key retains the prior flight and alert rules.
Old recordings cannot acquire inferred launches or timed rocket paths.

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

## Repeating the ground exercise

Build `ground_rotation` and run the following from the repository root.
The recorder uses seed 6, clear weather and normal vehicle servicing.
The second exercise imposes a controlled rear outage, with no aircraft.
From hours 11 through 72, Polna barracks, command facilities, depots,
refineries and factories run at half capacity. At hour 73 the exercise
restores their function. Compare the printed CSVs with a full campaign
from `supply_balance`, which flies missions and accounts for stocks.

```text
ground_rotation data warsaw_pact field-cycle.samlog
ground_rotation data warsaw_pact rear-outage.samlog --rear-outage
python tools/review/build.py -o exercise.html field-cycle.samlog rear-outage.samlog
```

In the intact Pact exercise the tank brigade left at hour 22. The 7th
Division withdrew at 33, began rebuilding at 51 and was ready again at
91. It marched out at 109 and defended again at 121. The exercise
recorded 231 individual ground kills and 188 abandonments across both
sides. These counts exclude unmatched sector losses.

In the outage exercise the brigade dropped to 91% strength at hour 11
and its rear capacity fell to 6.25%. It left at hour 24. The division
withdrew at 37, began rebuilding at 58 and was ready for dispatch at 112.
These examples show the effect in one game scenario. They do not estimate
historical casualty rates.

### Air and supply campaign check

In the seven-day Pact supply campaign at seed 6, the brigade held the
sector when the 7th Division withdrew at hour 33. At hour 96 the 7th
was back in reserve at 93% strength and 51% supply. The 9th was still
rebuilding at 58% strength and 9% supply. By hour 168 both the Pact
35th and 39th divisions had completed refits. The two armies recorded
110 credited ground kills, 194 abandonments, four handovers and three
completed refits. The rear stock balance passed at every six-hour sample.

The Rava dam was overrun at hour 13. Power loss reduced industrial
capacity to 96.1% in this run. This example shows the effect of capture.
The paired exercise above isolates damage at facilities independently
of aircraft tasking and damage attribution.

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

For the air support chapters, keep the following file stems. The first
Pact chapter opens on a day-two Su-25 rocket pass. The next opens on
day three and includes a cancellation. The NATO examples show the
A-10A pair on day one and an AH-1S rocket pass on day two. The A-10A
bookmark uses the same campaign as the covering force. The first six
hours suffice for the pair. The last chapter uses a different seed
to exercise vehicle fire.

~~~text
supply_balance data warsaw_pact 2 6 out/pact-support.samlog --review-last-day --coarse-review
supply_balance data warsaw_pact 3 6 out/pact-cas.samlog --review-last-day --coarse-review
supply_balance data nato 1 6 out/nato-cas.samlog --coarse-review
supply_balance data nato 2 6 out/rocket-support.samlog --review-last-day --coarse-review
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

### Support flight comparison

Seed 6 on the supply theatre, against `47a7915`, with both sides under
simulation control. The same windows were recorded on both builds.
Count each departing Pannonian CAS aircraft and each opposing CAS strike
or helicopter raid aircraft in a logged departure. Exclude escorts and
ground units. Count an aircraft expending its load once, even when the
load has several stores or misses. A flight entering at the map edge
without a departure record is outside the departure count. The Rava
vehicle-fire example at seed 13 and the short A-10A bookmark do not
add extra departures.

| Opponent and window | Aircraft departures | Aircraft releasing |
| --- | ---: | ---: |
| Pact days 1–3 | 158 → 160 | 82 → 103 |
| NATO days 1–5 | 146 → 158 | 108 → 118 |
| Noric days 1–4 | 50 → 62 | 19 → 22 |
| Rava day 1 | 16 → 18 | 5 → 8 |
| Total | 370 → 398 | 214 → 251 |

Opposing fixed-wing CAS went from 6 releases in 32 departures to 29
in 34. The earlier NATO calls went to F-4Es and F-16As. In the new
day-one recording, both A-10As in Hammer 40 released AGM-65Bs. Their
hits registered 17.208 and 21.379 seconds later. A hit in the theatre
ledger does not establish an individual vehicle kill.

The earlier Pact Su-25s had 12 departures and zero releases. In the new
recordings, eight aircraft fired S-8 salvos on day two. Ground vehicles
had vacated the grid from the six-hour-old report used at planning.
All eight missed. Three more Su-25s released RBK-500s on day three and
one broke off under threat. Across the two northern campaigns, all 26
S-8 and six Hydra 70 salvo events matched a release by the same aircraft
and a later result at the recorded arrival time. Six were hits, eighteen
missed and eight reached a wreck.

Helicopter departures across the four campaigns rose from 144 to 148,
but releases fell from 94 to 90. Pannonian helicopter releases rose from
53 to 57, while opposing releases fell from 41 to 33. The new profile
allows crews to withdraw before reaching release height. Treat the
figures as one seed with different subsequent combat histories.

### Earlier campaign comparison through `47a7915`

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

Two further recordings were outside the comparison. On Pact day two at
`47a7915`, three flights of four Su-25s departed and none released.
In **Rava · vehicle AA · seed 13** the firing T-55 is credited
with a single Mi-24D loss. The browser check verifies both ends of the
event and rejects a subsequent CAS release by that aircraft.
