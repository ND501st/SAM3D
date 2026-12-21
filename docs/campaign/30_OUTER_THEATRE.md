# Outer air theatre

## Playing the campaign

Use the supply theatre with NATO or the Warsaw Pact. New campaigns enable `outer_air`. For a bundled review, select Objective truth and Air. The theatre examples open just after a departure. Click an opposing field to inspect its activity, then a flight to see its members, speed, altitude and fuel. Decisions & mission record includes the planning rationale. Search the event log for **Alert launch** or **Field scramble**. Use the Pannonian perspective to check what reports actually made it to the desk.

The blue and red lines follow existing country-outline vertices. There are eight approaches per side. The southern rim retains nonbelligerent sectors. Ground fronts, combat sectors and deployed armies retain their original anchors. Ridge profiles extend beyond the ground mesh. Outside it, the same natural-height function supplies terrain samples for line of sight. The review shows schematic relief.

## Planning and command

| Game decision | Inputs and constraints |
| --- | --- |
| Organise a sortie | A squadron has a stable home among four air stations. Existing squadron availability, reservations, stocks and range checks apply. The route includes the outward transit, assembly, approach and return. The simulation staggers departures within a package. |
| Choose objectives | The planner values assessed air operations, radar and SAM function, and sustainment. It considers fighter pressure, recent electronic reports, damage estimates and the age of the last assessment. A recent strike discounts repeat attempts until a newer report arrives. |
| Price risk | The planner counts overlapping defences separately. It scores the primary route against believed radar zones, logs the reason for accepting exposure and discounts risk for allocated support. A briefed jammer can be lost or fail. Risk can still outweigh the available protection. |
| Assign support | Depending on intelligence, judgement, weather, availability and doctrine, the package can include escort, a later sweep, jamming and a diversion. Crewed demonstrations turn short. Reconnaissance uses part of the sensor swath as stand-off. Uncrewed decoys still take risks. |
| Respond | The other side's warning sites sample Pannonian aircraft with terrain, horizon, probability and location error. A report accepted by an active control post can advance an already allocated fighter flight and bias its assembly point. Existing voice capacity, delivery and local pilot rules apply in flight. |
| Protect a field | Pannonia looks for multiple converging reports on the national board. It launches available pairs from the threatened station, with a cooldown for repeat launches. The decision has no direct access to enemy intent. |

A visible diversion can alter the reported picture. There is no guaranteed interception or forced diversion of defenders. The game's existing electronic intelligence and communication services supply the planner. There is no new raw signal decoder.

## Performance and limits

Aircraft performance starts with each game's airframe data. Remaining fuel and carried stores reduce speed, acceleration and climb capability. A density approximation varies performance and consumption with altitude. The role, release state and jettison state approximate the stores load. This is a game model with estimated coefficients, without individual engine maps, exact drag indices or wind. Campaign Review derives TAS in km/h and knots from successive three-dimensional positions up to ten seconds apart. Vertical motion uses the recording's AGL coordinate, so rapidly changing ground can affect the estimate. GS remains horizontal.

Opposing bases are simulation locations. Flight counts show actual departures and active flights. There is no independently modelled enemy maintenance queue, permanent tail roster, runway damage or parked-aircraft population at these fields. Returns remain tied to the package clock. The exterior batteries are aggregate sites with terrain checks, finite inventory, cooldown, projectile travel, result and attribution. Their individual launchers, resupply, maintenance and destruction do not use the full Pannonian battery model. The game ranges, shot probabilities, placement, timing and alert criteria are fictional tuning. The no-flag save path omits exterior stations. Map and route-scoring changes are shared, so preserve old recordings for exact comparison. No Unreal scenery is added.

## Historical background

- The [USAF Museum's account of Operation Bolo](https://www.nationalmuseum.af.mil/Visit/Museum-Exhibits/Fact-Sheets/Display/Article/196006/operation-bolo/) illustrates how an apparent mission can differ from its purpose. The game lets observers draw their own conclusions from visible flights.
- The [1979 US assessment of Soviet air forces](https://www.cia.gov/readingroom/docs/1979-01-31b.pdf#page=66) and the US Army's [FM 100-2-1, chapter 12](https://www.glscott.org/uploads/2/1/3/3/21330938/fm100-2-1.pdf) provide historical context for the project's existing controller and readiness roles. These are external assessments. The game uses the faction authority tables for this scenario.
- The [Gulf War Air Power Survey](https://media.defense.gov/2010/Sep/27/2001329817/-1/-1/0/gulf_war_air_power_survey-vol4.pdf#page=191), [RAND's Kosovo study](https://www.rand.org/content/dam/rand/pubs/monograph_reports/2007/MR1406.pdf#page=72) and [2003 coalition account](https://www.af.mil/News/Article-Display/Article/139639/coalition-bringing-all-powers-to-bear-on-iraq/) informed the distinction between planned tasks, supporting aircraft and observed results. Later examples do not add modern equipment to earlier factions.
- [NASA on density effects](https://www1.grc.nasa.gov/beginners-guide-to-aeronautics/density-effects/) provides physical background. All coefficients in AirProfile are gameplay estimates.

## Verification

Build the header check and the review tests. Run supply_balance with each opponent, one day, seed 6 and a recording. Run `tools/review/outer_air.py` on both raw recordings. Use `tools/review/build.py` with gzip copies named `theatre-nato.gz` and `theatre-warsaw_pact.gz`. Run `node tools/review/theatre.cjs <html> [bookmarks.txt]` to check the two views, station details, rewind, TAS and perspective isolation.

### First 24 hours, seed 6

| Measure | NATO | Warsaw Pact |
| --- | ---: | ---: |
| Flights at departure | 49 | 78 |
| Stations used | 4 | 3 |
| Planned approach gates used | 8 | 6 |
| Flights on Pannonian HQ picture | 49 | 72 |
| Opposing EWR search returns, including repeated sightings | 9,236 | 13,501 |
| Advanced fighter departures | 4 | 12 |
| Pannonian field scramble events | 1 | 6 |
| Recorded exterior battery launches | 0 | 0 |
| Recorded flight recoveries | 39 | 65 |

Recovery and departure counts concern whole flights. Their difference is not a loss count. Every departure matched the recorded location of its assigned station. Repeated stationary samples above 100 m totalled 8 aircraft-seconds and 12 aircraft-seconds respectively. Short pauses remain during investigation, recovery and loiter. Bereznik saw no departures in this run. These are single-seed observations. They cannot establish an improvement in casualty rates.

Strict MSVC headers passed. The full review suite passed before the final dash adjustment. The final build passed the three focused tests, including a temporary close-contact scenario that verified battery fire and resolution. Both recordings passed the outer-air, identity, vector, emission, air-picture, patrol, battery and pilot audits. Headless Chrome checked the station frame, speed, ranges, rewinding, perspective isolation and fourteen bookmark round trips. The compressed logs in the review matched the raw recordings byte for byte on decompression.
