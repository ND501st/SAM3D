# Pannonia rear services

## Campaign scope and roadmap

The four new games in [the catalogue](../../data/campaign/campaigns.json) use
[the sustainment theatre](../../data/air_war/theatre_pannonia_supply.json). It inherits the existing
nation and adds places on [the country map](../../data/maps/pannonia.json). The theatre filename in a save
selects the rules. Continue preserves the old theatre for games already in progress.

| Stage | Game behaviour | Check |
| --- | --- | --- |
| 1. Inventory | Per-site capacity, opening holdings, output, losses and typed manifests on the campaign clock | Sum on hand, carried, used and lost equals opening plus output by good |
| 2. Distribution | Rail, road, river, barracks, temporary parks, ground units, SAMs and Horka issues | Cut a crossing, sink or destroy a loaded carrier, reopen the crossing, move the receiver |
| 3. Flying | Regimental fighter roster, usable fields, capacity, shelter, transit, servicing, fuel and losses | Count an aircraft once during ferry and turnaround. Close the intended destination |
| 4. Decisions | Orders, sector duties, formation supply and reported traffic affect existing campaign decisions | Hold reports fixed while changing hidden cargo. Compare all four opponents |
| 5. Continuity | Replay shipments, fighter states and issues to the local session | Compare an uninterrupted run with Continue and keep older rules available |
| 6. Presentation and calibration | Further work on individual ground crews, player reports, scenery and long-run balance | Review at crew height, play all fourteen days, check the nation's balance bands before retuning |

The initial implementation covers the campaign parts of stages 1 through 5. Keep stage 6 open until the
installed game has completed the presentation and balance checks. The design has 90 sites that hold stocks
and 175 routes. These include 144 road routes, 18 rail services, 12 dedicated march routes and one river
service. An inherited march column also uses the road network. A route may operate several vehicles or columns.

The campaign simulation is the authority. The Unreal layer consumes it. New places here are map and theatre
objects. The rock galleries, flight lines and buildings still need to be modelled as scenery. The hidden
quartermaster accounts are for validation. A crew should hear only what its commander, post and radio have passed on.

## Historical basis and choices

* **National responsibility.** The [1980 Warsaw Pact wartime statute, sections 51–54](https://www.cia.gov/readingroom/docs/1980_07_25_RATIFICATION_OF_THE_WARTIME_STATUTE_ON_THE_WARSAW_PACT.pdf#page=29)
  describes national provision and restoration of transport, temporary transfer areas, peacetime holdings and
  national maintenance organisations. The source is a declassified translation. It supports separate production,
  distribution and repair functions. It does not specify the output or dispatch thresholds of this fictional country.
* **The regiment.** The [FRR-11 history of the Kub](https://www.flak11.de/2K12.htm) distinguishes command, technical,
  transport and repair units. [Its Osa history](https://www.flak11.de/9K33-0.htm) describes a later conversion.
  The [unit history](https://www.flak11.de/FRR11Gesch1.htm) records local differences including combined support and
  maintenance. Pannonia keeps the five-battery organisation in the [national order of battle](../../data/command/oob_pannonia.json)
  and the Horka testing station from [battery life](11_BATTERY_LIFE_PROPOSAL.md). The East German unit's conversion
  postdates this October 1985 game. A Kub load does not replenish an Osa launcher. The same separation applies to
  Strela, S-75, S-125 and portable systems.
* **Civil railways.** Zbigniew Tucholski's [history of the Polish State Railways and Warsaw Pact transport](https://www.peterlang.com/document/1118007)
  (2020, especially chapters 3 and 4) distinguishes the national railway infrastructure from the military
  transport service and railway troops. This informs the shared rail network. A bridge loss affects
  ordinary distribution and military loads that use that crossing. Civilian passenger timetables,
  gauges and labour rosters are outside this simulation.
* **Transport.** [The original supply study](../air_war/14_LOGISTICS.md) sets the scale of the existing motor
  transport and railway columns using FM 100-2-3, a later US account. New small distribution runs and the
  Rava freight boat are game abstractions. A consumer has to wait for a complete trip. The doctrine of each
  [opponent](../air_war/01_FACTIONS.md) and its political restrictions still determine eligible missions.
* **Protected aviation.** Hrvoje Grgić's [Željava account in Speleolog 56](https://hrcak.srce.hr/file/395787)
  describes the Yugoslav complex with both surface logistics and an underground portion in a mountain.
  [Aeroseum's account of Säve](https://old.aeroseum.se/history-and-background/) puts the Swedish underground
  hangars in the Cold War. These are architectural precedents for a fictional Pact-equipped state.
  We borrow no modern Iranian equipment, targeting practice or electronic systems.
* **Fuel.** NASA Glenn explains [thrust specific fuel consumption](https://www.grc.nasa.gov/www/K-12/BGP/sfc.html)
  and the [lift-squared dependence of induced drag](https://www1.grc.nasa.gov/beginners-guide-to-aeronautics/induced-drag-coefficient/).
  At fixed weight, dynamic pressure rises with speed squared. In a sustained level turn the required lift grows
  with load factor. This motivates the two competing terms in the game model. The [KC-135 history](https://www.tinker.af.mil/News/Article-Display/Article/1229539/tinker-history-boeing-kc-135-stratotanker/)
  and [USAF overview](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/1529736/kc-135-stratotanker/) support
  modelling a finite tanker mission and receiver compatibility. The tanker support pool belongs to the enemy
  faction that fields it. The 1985 continuous campaign can convert two transport aircraft for [Pannonian tanker duty](15_FRIENDLY_SORTIES.md).

The primary design inputs are [the nation's briefing](10_BRIEFING_FORCES_AND_NATION.md),
[our fighters](../air_battle/08_OUR_FIGHTERS.md), the [campaign plan](12_ORDERS_MAPS_AND_THE_CAMPAIGN.md),
the theatre data and the air combat roster. Four design reviews considered conservation, time compression,
the location of each aircraft, disruption during transit, prior reports and save compatibility. All numerical
capacities, probabilities, dispatch thresholds, production rates and service times added here are estimates for play.

## Where stocks are kept

The capital yard and Cegled connect factories and the Rava port with army stores. A river shipment follows
the mapped Rava from the lower wharf to the capital. It uses the existing convoy contact category. Unloading,
subsequent rail shipment and the road delivery are separate transfers. The refinery depends on both the grid
and crude supply. The arms, vehicle, radio, chemical and aircraft works have separate output buffers.
The vehicle works supplies both the army rear and the capital yard. A round trip draws diesel before
departure. A destroyed column needs the replacement delay, personnel and workshop stock. Road and
march columns also draw replacement vehicles. Train and river replacements use an allowance of parts.
Rations at the wharf represent imports. National missile reserves have no domestic production in this campaign.

Dubnik, Polna and Hollos muster reserves. A garrison needs a functioning command chain, people, vehicles,
time and food. March columns bring replacements. Front-line formation supply follows the most depleted
of rations, fuel and ammunition. Moving draws extra fuel. A workshop expends parts before restoring strength.
The ground war receives those changes through its existing object-to-unit ties.

Three paired fuel and ammunition sites serve the northern, western and southern fronts. They start empty.
A command decision releases construction freight for a site on the active front. A work period and material
issue precede the first operational load. Permanent stores can continue serving their ordinary routes.
Hardness reduces material loss, while a closed or captured store cannot issue. The reserve army command
centre at Javor can cover a lost rear command post.

Eleven fields, including the capital airport and Dombas heliport, support a starting roster of
254 aircraft. The existing air combat data provides 108 fighters. Another 146 aircraft come from the
command order of battle, with the reconnaissance squadron at its parent regiment's field. A support
detachment can fly in response to demand at the ground formations. Lift consumes real stocks and carries
rations. The other support flights charge time, fuel and weapons as appropriate. They do not adjudicate
a second ground attack. The six-hourly review can send fighters forward or withdraw them. Support detachments
can disperse from crowded fields to protected parking or evacuate a threatened base. Routine transfers
leave protected fighter space at Javor. Lift units need a field with supplies to resume deliveries.

The three fighter regiments begin at Kecel, Bory and Tiszavar. Hradec, Lenta and Ralje provide a few
dispersal stands. The largest protected reserve is Javor at the western edge of the Javor range.
It has 38 stands including 32 protected places, a buried division headquarters and separate underground
control and ammunition sites. The fuel farm and surface flight operations remain separate logistical concerns.
A usable runway, ground stocks and maintenance capacity determine when returning pilots can fly again.
Stand allocation includes arrivals already on their way. An inbound flight faced with closure needs
fuel and another available destination.

## A delivery to Battery 21

Follow the Osa account from the central missile depot. The railway delivers up to 48 per train to
the Horka technical battery. Other services also compete for room on the campaign clock. An outbound
column owns the load until it arrives. The Osa stores at Horka can already hold missiles at the start.
A low local siding can draw a complete load from that stock. If it is empty, the existing map train
has to bring more. The local battery tests and distributes rounds using its existing machinery.
The detailed battery owns its local launches. A live raid returns the combat report and the neighbours'
expenditures, without charging the same launches again against the abstract battery. Outside the detailed
session the campaign handles the batteries as units. Individual launcher identities across that boundary
are still to come.

## What the two staffs can know

The Pannonian staff uses the current front, garrisons, available command links, vehicles, supplies and
usable flying fields. A command reserve and an alternate air post at Javor can keep work going.
The opposing staff only gets a traffic adjustment where its political rules already give the object
weight. A column reported recently can affect its own evaluation and that of nearby infrastructure.
A prior location, ghost, future report or report at least a day old contributes nothing. The contact
picture contains neither the specific freight aboard nor the balance at the destination.

| Game staff | Existing policy used by the planner |
| --- | --- |
| [Rebels](../../data/air_war/faction_rebels.json) | Troops have greater weight than bridges and depots. Depth and available aircraft constrain the local campaign. |
| [Neutral](../../data/air_war/faction_neutral.json) | Troops take precedence over traffic. Factories, refineries and headquarters are excluded under the initial rules. |
| [Warsaw Pact](../../data/air_war/faction_warsaw_pact.json) | Airfields carry more weight than moving traffic. Both outweigh factories and ports. |
| [NATO](../../data/air_war/faction_nato.json) | Traffic carries more weight than airfields or yards. Power stations, substations and dams are initially excluded. |

These are the fictional campaign's political and staff preferences. They are not historical claims about
the forces that inspired the game. A report may change the ranking of eligible objects. It grants no
new permission to attack. Changes in policy during the campaign still come from the existing event system.

## Accounting boundaries

* The simulation counts diesel in litres and jet fuel in kilograms. Missiles, personnel and vehicles are
  whole items. Other goods are abstract lots. A flight load is one game load per aircraft.
* The transport object owns the cargo from departure to handover. Incoming stock reserves room.
  The depot book ends at issue to the battery, workshop or other consumer. The battery's own ledger
  continues to track the tested and untested stocks, the TZMs and the launchers. Opening loads predate hour zero.
* A carrier on a cut route holds its load. A damaged carrier loses cargo in proportion to its lost working
  share. A reopened source cannot restore a destroyed shipment. The older aggregate supply ledger is
  retained for compatibility. Use the typed account for quantities.
* Fixed campaign time governs production and servicing. The sortie estimate uses the aircraft's cruise speed
  and loaded radius, an equivalent turn on route corners and velocity samples in the live opportunity model.
  At cruise the multiplier is 1. At three times gravity and cruise speed it is 2.68. The coefficients, generic
  tank sizes and fast-jet reheat threshold are tunings. They do not reproduce a type-specific engine deck.
  The enemy aerial transfer models an assigned offload within the existing receiver budget. Friendly refuelling uses a separate flight-line rendezvous, physical contact check and two-airframe inventory transaction.

## Validation and remaining work

Use the release build of `simcore_tests` with the filters `Rear services`, `Sortie fuel`,
`Horka issues` and `legacy theatre orders`. They cover route reachability by commodity, a lost
missile train, closure and reopening, a forced diversion, the four adversaries, local withdrawal,
the prior theatre and a replay comparison. The isolated supply exercise runs for fourteen days.
It holds the front fixed. It cannot establish the balance of a full two-sided war.

For a moving front, build the `supply_balance` CMake target. Run it from the project root with the
data directory, adversary, number of days and seed. For example, `supply_balance data rebels 14 6`
prints CSV returns every six hours with all three front modes set as in a new campaign. A player raid
is resolved by the game. The local crew simulation is absent. This is an offline balance instrument.

For each resource, add on-hand stock, freight, aircraft stores, issues and losses. Compare this with
opening stock plus output. Delivered quantities count handovers, so a single round can appear there
more than once. The columns after delivered describe the whole war at that time and repeat on every
row. Ready fighters are airframes in ready state. The air staff separately checks the field and
command chain. Aircraft losses include all types.

### First full-length runs

Each row is a separate headless run with seed 6, fourteen days and the same opening fleet of 254.
Ready fighters and cut routes are the counts at hour 336. The remaining columns are cumulative.
The replacements column counts personnel added at workshops. Repairs are work cycles.

| Opponent | Ready fighters | Aircraft lost | Fighter sorties | Support sorties | Transfers | Replacements | Repairs | Cut routes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Rebels | 108 | 0 | 2 | 170 | 30 | 5 | 40 | 0 |
| Neutral | 107 | 1 | 10 | 475 | 23 | 80 | 69 | 0 |
| Warsaw Pact | 65 | 150 | 48 | 188 | 31 | 190 | 90 | 11 |
| NATO | 65 | 117 | 74 | 262 | 52 | 130 | 67 | 3 |

All 57 six-hour returns per campaign, including the opening return, balanced for all 15 goods. For
example, the Warsaw Pact game's 1,824 Osa missiles in the distribution system ended as 439 still in
stock, 78 issued and 1,307 lost, with none in transit. Opening rounds on launchers are separate.
Issues cannot be inferred from the 358 handovers along this chain.

The first model left support aircraft at home until recovery. At 72 hours the NATO and Warsaw Pact
games had lost 83 and 110 aircraft respectively. Letting support detachments disperse brought those
figures to 74 and 108. At day fourteen losses went from 133 to 117 and from 160 to 150. The two
runs can diverge after reassignment. These are single-seed observations. Test additional seeds before
tuning airfield losses, the size of the opening missile reserve or the pace of the ground offensive.

### Review and runway damage, 18 December 2026

The [offline review map](14_REVIEW.md) adds a loss ledger, direct hit records, flight and field
histories, dispatch holds and communications evidence. Use the same seed and theatre in each
comparison. These are game observations, not estimates of historical casualties.

The original damage step treated a reduction in airfield function as a proportional attack on
parked aircraft and fuel stores. This made the runway weapon class an efficient way of destroying
whole squadrons. Dombas began with 64 helicopters and only ten protected places. In seed 6 a
single JP233 attack removed 75 percent of its function at hour 12.82. The next damage step
lost 32 parked tails. Two Pact BetAB-500 attacks just before hour 26 cost 41 tails in that run.
The distinct tail identifiers reconcile to the fleet. The large counts came from the damage rule.

New campaigns remember the actual loss of function from runway-class weapons in each damage
step. The field remains impaired, including the effect on launches, recovery and repairs.
That part of the loss no longer doubles as a direct strike on the apron and its stock. Other hits
in the same step still count. Capture still takes everything on site. This is a game abstraction
until the simulation has separate aim points and damage states for the runway, fuel, shelters
and open parking. A save without `parking_mode` retains the earlier calculation. Run
`supply_balance` with `--legacy-parking` to reproduce it.

| Opponent, seed 6, 336 hours | Previous loss total | Revised loss total | Open | Sheltered | Air combat | No alternate |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| NATO | 117 | 67 | 47 | 3 | 17 | 0 |
| Warsaw Pact | 150 | 85 | 65 | 7 | 10 | 3 |
| Rebels | 0 | 0 | 0 | 0 | 0 | 0 |
| Neutral | 1 | 1 | 0 | 0 | 1 | 0 |

| First 72 hours | Seed 6 | Seed 7 | Seed 11 |
| --- | ---: | ---: | ---: |
| NATO, previous → revised | 74 → 53 | 68 → 30 | 71 → 0 |
| Warsaw Pact, previous → revised | 108 → 30 | 89 → 54 | 115 → 71 |

The revised seed 6 outcomes still include 39 and 41 losses at Dombas. Concentration at a
single field deserves a separate review. Seed 11 also shows that the runway rule can produce
three days without losses. These comparisons do not establish a final balance. Aircraft saved
today change the patrols, transfers and diversions available tomorrow. No fighter lethality,
enemy sortie tempo or general protection multiplier was changed.

The logistics staff now records the reason for a hold when the reason changes. It distinguishes
unavailable sites, a severed route, darkness, a pending muster, missing personnel or vehicles,
missing cargo and insufficient round-trip fuel. These are campaign records. Delivery to the
player still depends on the existing information pipeline.

### Repeat with individual launcher readiness

The runs above used the earlier site-level resolver. The 19 December comparison repeats
both parking variants on the same revised resolver. It checks the ammunition on each
working mount, rechecks readiness after radar damage on the same pass and limits the
number of targets to the available salvo. Those changes can shift the later sequence of
events, so compare within each row. The figures below are Pannonian aircraft lost over
14 days, seed 6.

| Opponent | Previous parking | Revised parking | Revised open | Revised sheltered | Air combat | No alternate |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| NATO | 111 | 34 | 17 | 4 | 13 | 0 |
| Warsaw Pact | 138 | 63 | 48 | 5 | 6 | 4 |

The previous parking rule lost 98 aircraft on the ground against NATO and 128 against
the Pact. Air combat and failed diversions were unchanged within both pairs. In the
revised runs the two largest concentrations of parking losses were Bory (11) and Kecel
(10) against NATO, and Lovas (18) and Capital Airport (14) against the Pact. The revised
rebel and neutral runs lost zero and two aircraft respectively. This is one seed. It
does not settle force balance.

### Remaining work

1. Carry campaign launcher identities and loads through the handover to individual local
   launchers and live intercepts. Expand support flight orders and give tanker missions explicit aircraft and rendezvous.
2. Relay recorded dispatch holds through the existing return and duty brief. Let the player learn about a delay without revealing the opponent's state.
3. Build airfield aprons, hangars, mountain galleries, logistics yards and river traffic in the scenery
   layer. Check scale and terrain access from the crew positions. A map place alone supplies no mesh.
4. Play the complete campaign against each faction. Compare serviceable aircraft, unit readiness,
   rail outages, supply delays and crew downtime before adjusting the estimated game values.
