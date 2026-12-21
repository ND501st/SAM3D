# National air picture

> **Current campaign behaviour.** [Pannonian air defence communications](26_AIR_LINES.md) supersedes the original fallback order and manual timing below. New integrated campaigns have Javor as the primary HQ. [Aircraft fits](25_FISHBED.md) also adds the bis-L command receiver. The older description remains useful for replaying earlier saves.

## Which desk knows what

For the fictional early-1980s Pannonian network, use a national Almaz-2 display, regional Vozdukh-1M reporting and fighter control, and distinct tactical battery circuits. A radio call or an illuminated scope alone does not place a track on the national map.

* The [Warsaw Pact report released through the CIA, p. 35](https://www.cia.gov/readingroom/docs/1978_03_28_OFFICIAL_REPORT.pdf#page=35) describes an Almaz-2 at a national or air army command post, capacity for 80 targets, and an installation in Bulgaria. [Pages 9–10](https://www.cia.gov/readingroom/docs/1978_03_28_OFFICIAL_REPORT.pdf#page=9) discuss the uneven rollout. Treat proposals for later years as plans. The choice to equip Pannonia is a scenario decision.
* The [East German radar troops' technical history of WP-1M](https://www.nva-futt.de/besonderheiten/technik/tta/wp1m.html) describes WP-01M radar reporting and WP-02M fighter guidance with compatible airborne equipment. Pannonia retains the three control channels in [own_air.json](../../data/command/own_air.json). These are game channels. The current roster uses automated airborne command reception for the MiG-23ML on automated orders. Other fighters and manual orders use voice. The link carries instructions, without a cockpit copy of the national picture.
* [The PU-12M communications equipment record](https://www.rwd-mb3.de/pages/pu12b.htm) and [the crew communications study](../crew/12_COMMUNICATIONS.md) place ASPD-U in the tactical command chain. Battery reports here abstract that traffic. No bit-level protocol or guaranteed national connection is assumed.

The contemporary report supports the command structure with high confidence. The operator histories support the separation of functions. All reporting delays, error distributions, relay paths, observer staffing, capacity policy and planning weights below are game parameters.

## Trace a contact

1. In objective Campaign Review select an individual P-18. Each measured echo has its own time and position. Height remains unknown until separate evidence arrives. The inspector links to the most recent sector and HQ receipts credited to that set. They may be different contacts. Click a receipt to stop at the corresponding desk and time.
2. A reporting site selects one measured return per flight per ten-second batch. It can include a height fix. A sector receives an automated plot after the configured ten-second delay from observation. A battery report waits at least twenty seconds from batching. A copied pilot call needs another fifteen seconds to be plotted. An unclassified call remains advisory. A degraded or alternate radar reporting circuit uses a manual delay of three to six minutes. Site reports go to the nearer sector, its alternate or Javor depending on availability. Pilot calls use the actual receiving controller.
3. Each sector correlates by flight within the raid. A fresher observation can replace an older one. An advisory cannot displace a current firm fix. Motion estimates use separate samples at least ten seconds apart for each aircraft and desk. A height may be carried forward for up to forty seconds at merge. The plot shows the time and place of the observation. Projection is a separate guidance decision. A firm plot ages out at ninety seconds. Old manual reports become search information.
4. The national post receives accepted changes ten seconds later. A degraded national post or Javor reserve takes sixty seconds. Loss of a desk clears that desk. Queued transfers require a working originating sector at delivery. A national outage leaves local guidance possible. The national board holds up to 80 flight tracks. It drops older advisories first under pressure.
5. Choose **Pannonia** with **Local contacts** off to see staff reports and own operations. Choose **National Air Defence central command post** to isolate its air picture. Choose a sector to see that desk, or a radar to see raw returns. Numbering is local to each board. Inspect the observation age, source, route, height evidence and receipt time. Switching on local contacts deliberately overlays knowledge the national staff may lack.

## Ground reports

A deterministic ten-second look tests air activity near named settlements, gun positions, radar stations and airfields. Terrain where available, weather, darkness, distance, height and observer role affect detection. Recognising affiliation is a separate roll with possible mistakes. Unidentified traffic includes own aircraft. A report gives an uncertain grid and no measured height. An observer waits three minutes before reporting the same flight again.

| Observer | Initial delay | Extra per km from nearest capital, city or town centre |
|---|---:|---:|
| Civilian | 180–360 s | 15 s |
| Reservist | 90–180 s | 8 s |
| Sentry | 45–90 s | 3 s |
| Gun crew | 20–55 s | 1 s |

The watch network is a fictional abstraction of telephone access. Distance is straight-line and villages have no guaranteed exchange. There is no simulation of individual telephone cables, civilian loyalties or movement between settlements. Sightings remain search-only for two minutes after receipt at each desk. A firmer track retains its position and can gain confidence from the sighting. The staff may remember a location after its symbol has expired.

## Corroborating ground intelligence

For new campaigns the officer gives no patrol planning weight to an isolated ground source. Confidence refers to the **presence of aircraft** in the reported area. The following are tunable game estimates. Planning weights are relative to an ordinary firm fix, before age and position uncertainty.

| Evidence at this desk | Confidence | Planning weight |
|---|---:|---:|
| One ground source | 10% | 0 |
| Two independent ground sources | 35% | 0.20 |
| Three or more independent ground sources | 50% | 0.30 |
| Ground report with independent radar, battery or pilot evidence | 60% | 0.40 |
| Other advisory with ground support | 45% | 0.30 |
| Firm fix with ground support | 90% | 1.10 |

An ordinary firm fix starts at 80%. A ground sighting remains search-only even when corroborated. Each desk checks reports that it has actually received. It can compare a delayed call with up to twenty minutes of historical evidence. Times of observation must be within sixty seconds, the reports must be associated with the same flight, and a possible friendly must agree with another possible friendly. The horizontal tolerance is the sum of both position errors (at least 1.5 km) plus 200 metres per second of separation, capped at 12 km. This approximates movement between observations. A relay, a repeat from the same observer, or another sensor at the same site provides no extra vote.

Incoming support can change confidence without moving a plotted contact. The inspector records the supporting source and time of corroboration. A confidence-only change keeps the original position, observation and receipt times, motion estimate, affiliation and expiry. The sector relays the original evidence and HQ evaluates it independently. An expired fix may corroborate an old sighting without becoming live again. Campaign saves predating `corroborate_sightings` preserve the earlier flat weights.

## NPC and Unreal contract

The adaptive duty officer uses national reports in the two-hour patrol history. Advisory evidence from other sources has one fifth of the base weight before corroboration, uncertainty and age. A fresh national match contributes to the sector's prioritisation score. Sector guidance still assigns one control objective per raid at a time and enforces existing home-vector and channel checks. Neither a civilian report nor an unknown pilot call supplies firing authority. Friendly IFF radar sweeps stay local, while the normal own-operation layer supplies friendly dispositions.

The association key uses simulation flight identity internally. There is no probabilistic track splitting, cross-border link or independent reconstruction of an order of battle. Compressed flight symbols and uncertainty are intentional. Some local mounted and optical sights never generate a report. The player HQ surface is future work. Bind a read-only display to `AirCampaign::NationalAirPicture()` after simulation updates. Display desk serial, report, times and uncertainty, never internal subject keys or live object coordinates. The campaign replay flag `national_picture` defaults off for old saves and on for new campaigns with field perception, sector reports and the central post.

## Checks

Run the review tests, then `python tools/review/air_picture.py <logs...>` to verify source, sector and national timestamps. Run `node tools/review/radar.cjs <bundled HTML>` for the P-18, sector and staff projections. Counts are accepted plot updates, not unique aircraft, and depend on the campaign seed.
