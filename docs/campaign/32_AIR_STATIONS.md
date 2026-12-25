# Border patrols, recovery and delivery results

## Reading a recording

Use Objective truth and the Air filter. Click a flight, then its members. The aircraft card shows a pending release until the recorded result arrives. The Weapons log links each delivery to its own carrier. A miss means the attack produced no effective hit in the game model. It cannot establish physical impact coordinates or distinguish a dud from a near miss. A wreck at impact has a separate no-effect result. A cancelled pass retains its stores. These results do not constitute a crew report or a damage assessment.

The planned delivery tick is still shared. Each eligible crew must reach its own release slot. Its own position, height, guidance checks and weapon rolls determine the result. Stores on that aircraft share a result summary. Aircraft attacking the same object share weather, target state and some mission factors. An impact can remove the last working component before the next one arrives. The simplified opportunity gun and rocket pass remains a separate formation-level model. Pannonian close support records release and effect on its existing pass tick.

The upper-left arcs show recorded airborne radar emissions in Objective truth. Two mint arcs mean search and three gold arcs mean missile guidance. A collapsed flight shows guidance if any member is guiding, otherwise search if any member is searching. Expand the flight to check which specific aircraft are transmitting. Filters → Display → Aircraft radar emissions toggles this independently of contact lines. No symbol appears for standby, unavailable data or aircraft below the campaign transmitter threshold of 50 m AGL.

A blue burst means chaff and an amber burst means flares. The burst lasts 6.5 seconds of simulation time and follows the Chaff & flares filter. Old aircraft trails dim in eight steps. Selecting a flight keeps five minutes of trail instead of the routine 90 seconds. Wreck crosses fade to 19 percent and return to full opacity on selection. Old recordings cannot supply missing outcomes.

## Ground transmitters and anti-radiation weapons

Filters → Display → Ground radar emissions shows mint arcs during search or height measurement and gold arcs during tracking. Expand the site to see its individual sets. The exterior stations model a continuous area watch while operating. The component transitions require new recordings. These symbols are confined to Objective truth.

The national campaign reads each fitted missile’s minimum and maximum range. The previous carrier setting is the low-level value, limited by the weapon. Blending from 300 m to 6,000 m AGL is a gameplay approximation. The continuous resolver uses the current height, while exported scenario limits use the entry height. The range is a ceiling, not a guarantee of a release or hit.

Hunter planning includes standalone radar companies. The PRV-11 uses the existing microwave search waveform as a game proxy only while measuring height. P-14 and P-18 remain outside the modelled seeker bands. Conventional DEAD missions can attack the site. A disabled height finder leaves other sets operational.

In the two-hour NATO seed 6 check, Hammer 10 fired four AGM-78Bs at the Kisvar height finder between 05:53:30 and 05:54:36. The first hit and the others missed. All four were released before the first arrived. The game still permits duplicated shots at a common emitter.

## What changed in the campaign

* National campaigns schedule support from available squadrons, with takeoff, alternating station legs and landing. AWACS and electronic intelligence availability in the live simulation is gated by station times. Planning still forecasts daily support. The game uses a surveillance package internally and displays the assigned role. Tanker capacity is reserved from the existing receiver pool. Live transfers require on-station availability and a receiver outside Pannonia and clear of manoeuvring combat. The budget still uses an abstract offload allocation, with no physical boom, queue or rendezvous check against a particular tanker.
* Fighter pairs draw from the sortie budget. Some probe across the border and others remain on station. Controller and flight-net calls can send them to assist. The available force may leave gaps. Patrol locations vary by sector and shift. A warning near a fresh home vector can cause a short bearing check. It cannot supply identification, range or weapons clearance.
* Crews assess perceived contacts, approach, time to safety, nearby fighter support, weapons, crew skill and a keyed draw. An exposed formation can delay its entry once or break off and return. A split gives members opposing offsets during escape. This is a local decision or a response to a controller warning. There is no separate officer approval queue. Flight mates can request cover by radio. Immediate defence, weapons guidance, fuel and boundaries can take precedence.
* Departing attack aircraft use climb-limited high or low transit and a delivery-specific terminal profile. The route uses a friendly exit before recovery. A withdrawing aircraft already outside the country can go straight home. Distances and mission timers can still leave aircraft short of a fix. The expanded airfield spacing increases transit costs.
* Both hostile coalitions allocate helicopter work earlier, with forward pads. Home close-support requests can dispatch armed Mi-24D pairs if range, readiness and supplies allow. No extra airframes were added.

## Historical basis and design judgement

Desert Storm was a US-led coalition operation. The [Air Mobility Command tanker history](https://www.amc.af.mil/Portals/12/documents/AFD-141230-027.pdf#page=78) and [552nd Air Control Wing history](https://www.552acw.acc.af.mil/Portals/109/Docs/AFD-101209-036.pdf#page=57) support scheduling enablers separately from strike waves. Use assembly or rendezvous for forming a package and holding or on station for waiting. These are different activities.

The [GAO air campaign evaluation](https://www.gao.gov/assets/nsiad-97-134.pdf#page=39) discusses survivability and delivery trade-offs at altitude. The [Strike Eagle account](https://www.acc.af.mil/News/Article-Display/Article/660249/desert-storm-the-strike-eagles-opening-act/) illustrates how a particular mission could differ. Neither establishes a universal four-stage altitude sequence. The [Army history of Task Force Normandy](https://www.armyupress.army.mil/Portals/7/educational-services/staff-rides/VSR/Task-Force-Normandy/1.%20Task%20Force%20Normandy%20Read%20Ahead%20Guidance%20and%20Packet.pdf#page=38) and [Air University recovery history](https://www.airuniversity.af.mil/Portals/10/AUPress/Books/B_0102_WHITCOMB_COMBAT_SEARCH_RESCUE.pdf#page=135) document helicopter employment and wingman assistance. An [Air University account of alert diversions](https://www.airuniversity.af.edu/Portals/10/AUPress/Books/B_0102_WHITCOMB_COMBAT_SEARCH_RESCUE.pdf#page=165) describes ground alert, a controller handoff and an airborne top-up. A force can keep support available without putting every crew into a continuous orbit. The [Air Force account of pilot warnings](https://www.afjag.af.mil/Portals/77/documents/AFD-081204-037.pdf#page=78) informs the distinction between receiver indications and confirmed tracks. Patrol cadence, radii, decision weights and probabilities here are game design choices. The historical accounts do not validate the same settings across factions.

## Reproduction

Run the test_review filters named **orbit pass**, **individual stores**, **outer air** and **silent intercept**. Use tools/review/orbit.py on the resulting station recordings to count departures, audit member results and flag pending releases. A recording stopped during weapon flight may legitimately have pending releases. Run tools/review/orbit.cjs against the bundled review with Playwright and Chrome to test playback, result timing and PCR1 restoration.

## Six-hour smoke test, seed 6

The strict MSVC header build and ten filtered tests passed. The combined viewer restored 28 PCR1 views in Chrome. The tests checked pending results one millisecond before impact, rewind, countermeasure timing and suppression in the home awareness view. The recording audits covered 64 NATO-scenario and 102 Pact-scenario air-to-air launches, including launches by the home side.

In NATO at 06:49:02.929, Buick 40 released from four aircraft. At 06:49:31.486, numbers 1 and 2 missed and 3 and 4 hit. Eight transfers, four CAP flight departures and two tanker departures appear in that run. Raven 90 split at 06:07:30. In the Pact run at 05:30:31.928, two Su-24s hit while a third arrived over a wreck. Seven of the nine Pact deliveries fell on already wrecked targets. A friendly loss at 07:58:04 and 27 cancelled passes deserve a longer balance study. No hold-short event or hostile helicopter departure occurred in this window, so the samples do not validate their rates. The logs are diagnostic examples, not a full war or an Unreal playtest.

## Individual release decisions and continuous identification

The planned attack time opens a 24-second window for each surviving aircraft on a flown strike. Its formation offset no longer moves the release point. Each pilot checks the actual track at an individual cadence offset. The pilot aims for the planned altitude. If the aircraft is close enough, a different altitude may be accepted with a larger delivery error. The decision uses the last available motion sample. Each member has its own random stream for weapon effects, and arrivals share the actual remaining condition of the target.

An immediate warning, defensive break or urgent fighter threat blocks the drop. Recent danger rules out both a discretionary off-height bomb drop and another approach for 30 seconds. An undamaged pilot with spare fuel, time and no such threat may turn back once. Renewed danger can interrupt that second pass. Cancellation, loss before release, misses and impacts on wrecks have separate review events. The window and risk settings are game tuning. Abstract flights without motion samples and armed reconnaissance retain their earlier release clock.

A continuous local track can preserve a visual identification or a controller-correlated hostile assessment. The extension ends on conflicting traffic, a gap over ten seconds or after three minutes without renewed confirmation. A fresh local observation is still required to shoot. Eligible missiles compete on estimated envelope confidence, reliability, usable range margin and the need for continued guidance. Doctrine breaks near ties.

Run the **identity:**, **orbit pass** and **individual stores** filters. The browser check in tools/review/passes.cjs expects completed deliveries in the sample recordings. It checks release decisions against results, restores PCR1 selections and rewinds past each highlighted decision.

## Defensive control during a radar warning

A short evasive turn and the time the pilot retains control are separate. In live pilot mode a persistent lock, a warning from outside the forward sector, a guidance indication, a strong displayed signal or a close onboard observation on the indicated bearing can sustain defensive control. Searching radars alone cannot. The pilot waits ten seconds after the last displayed lock, or fourteen for an urgent warning, before returning to routine task selection. These times are game settings.

The pilot uses the indicated sector and any displayed strength class. The simulated SPO-10 has four direction sectors, no range and no separate launch indication. A strength class on other receivers represents signal power, not measured distance. A warning does not identify the emitter for the pilot, supply a weapon solution or announce a passive infrared launch.

After the immediate break, an armed fighter can watch a forward threat sector and contest a matching local contact. A rear threat or missile guidance calls for separation. The pilot reassesses the direction every eight seconds. A fighter with missiles and spare fuel can turn back to contest a persistent pursuit. Guidance warnings preempt this choice. An unrelated investigation cannot take the controls during either response. Recovery still takes precedence after the break. GCI holds routine orders on receipt of a pilot status call. An unheard call leaves the pilot free to decline the order. Use the **pilot warnings**, **pilot handoff** and **pilot intent** tests to check these transitions.

### Course changes during an intercept

Use **Projected intercept** to locate a delivered GCI solution. The flight lead logs each applied correction in orders-only mode. **Local pursuit** marks an onboard fix. A search warning near a reported bearing directs visual attention on either side without changing the flight path. The pilot retains steering authority during a tactical handoff, including during the slower contact assessment cycle.

For defensive steering, a change of at least 60 degrees in the warning sector needs four seconds of consistent indications. The display, initial break and launch response remain immediate. After defensive control ends, a Pannonian patrol can hold its course for up to twelve seconds inside national airspace while awaiting guidance. A fresh assignment, threat or recovery can interrupt this. With a bearing alone, the pilot aims up to eight degrees ahead of the current heading on each scan. A matching local contact up to four seconds old can guide the turn for up to ten seconds after the last fix without extending weapons clearance. A cover request advances the meeting point along the wingman's reported course and speed until the next call or expiry. These thresholds are game settings.
