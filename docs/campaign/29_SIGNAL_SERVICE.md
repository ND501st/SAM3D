# Pannonia • Signal service and pilot integration

This build joins [the national network](26_AIR_LINES.md) at 3d71539 to [reported courses](26_VECTOR_ORDERS.md), [pilot handoffs](27_PILOT_HANDOFF.md) and [pilot identification](28_AIR_IDENTITY.md) at cbff1ea. Start a new supply-theatre campaign. Javor, the underground national post near the capital, is the primary HQ. The central reserve takes new traffic when Javor is unavailable.

## Following one report

A report has an observation time and separate receipt times. The originating sector keeps its own copy. At each main sector site the intermediate Almaz-3 simulation books an RM-01M input slot, then a separate RM-02M check. Each journal keeps its last 32 completed receipts. The intermediate board expires its own entries. A checked copy still has to travel to the current national desk. A relief watch can call directly on a surviving voice path. Both manual work and intermediate queues have finite capacity.

A regimental PU-12M plot slip remains advisory through the chain. The Osa crew and staff retain their existing knowledge limits. Briefings use delivered information. The controller needs a working link to send a course order. The pilot retains the local contact and identification rules from cbff1ea. Neither a copied sighting nor a switch of desks confers clearance.

## Inspecting the game

Launch the combined Unreal project with `-SimReview`, then open the air campaign. Press **F7** to open Signals review. The review reads the current campaign and has no authority to issue orders.

| Key | Action |
| --- | --- |
| Tab | Cycle input journal, checked reports and line service |
| Left or Right | Change sector |
| Up or Down | Select a receipt |
| Enter or Backspace | Keep or clear a comparison copy |
| Space | Advance the campaign as usual |
| Escape or F7 | Close the review |

The service map shows the three buried trunks, their lengths, fault locations, power reserves and line parties. The separate Hradec radio relay has no buried span. Unreal places joint markers, terminal cabinets and buried segments from the same route data when a campaign scene loads. The map and journals are diagnostic views outside the crew seats.

## Time and physical assumptions

The [Hungarian account by Mátyás Csaba Palik, pp. 64–70](https://www.repulestudomany.hu/tdk/2014_Palik_Matyas_Csaba_SZD.pdf#page=64) informs the separation of the installations and workstation roles. The [fixed communications history, pp. 60–62](https://www.puskashirbaje.hu/pdf/MH_allando_tavkozlesi_halozat_II.pdf#page=60) describes the mix of permanent communications services. See [the original source notes](26_AIR_LINES.md) for the period and fit decisions. Pannonia's sites, staffing and timings are game assumptions.

- Each buried trunk has two geographic legs through its named crossing. A newly recorded wreck within 75 m of either leg can open it. A single work order represents outstanding damage on that trunk. A down carrier also prevents use after a splice.
- The first two exchanges supply line parties. Each available party travels from its last position at an estimated 32 km/h in a straight line. A splice takes 1.5 hours. Busy parties leave new jobs waiting. A coarse clock advance processes intervening completions.
- Standby power preserves telephone service and loses automatic switching. The game allows six hours on a full reserve and twelve hours to replenish it. Repeated cuts draw on the remaining reserve.
- Entry and checking each take two seconds before transport. The queue limit is 96 seconds. Edit the estimates in `data/command/air_lines.json`. Observations retain their original age.
- The signal model simulates staff work and network effects. Physical routes are approximations between map landmarks. The game does not reproduce electronic protocols, individual switchboard wiring, complete playable operator cabins or individual repair vehicles. The command-room art project remains paused.

## Verification

Run the simcore cases filtered by `signal service:` and `air lines:`. The joined replay case saves a regimental report between input and checking with identity, vector discipline and pilot handoff enabled. It compares the two journals and national delivery each second through 85 seconds, then compares the serialized saves. Removing the new `signal_service` setting exercises earlier integrated saves. Removing `integrated_air` exercises pre-network saves.

For campaign recordings run `supply_balance data nato 1 6 nato.samlog` and repeat with `warsaw_pact`. Use the scripts under `tools/review`, including `vectors.py --check` and `identity.py`. For Unreal run AirWar, PU12M, Knowledge and Missions. A successful automation run alone does not establish online terrain availability.

## Combined build results • 21 December 2026

The strict header check, 69 campaign review tests, six signal-service cases and the joined replay test passed. The Osa and PU-12M helper check completed 24 runs with zero gaps. Unreal 5.8 Win64 Development built and all 11 AirWar, PU12M, Knowledge and Missions tests passed after the last HUD edit.

| Seed 6, one simulation day | NATO | Warsaw Pact |
| --- | ---: | ---: |
| Distinct flights at HQ | 50 | 80 |
| Reported battery updates at HQ | 27 | 30 |
| Pilot voice updates at HQ | 36 | 98 |
| First P-18 observation to sector | 10 s | 10 s |
| First P-18 sector to national desk | 14 s | 14 s |
| Received vectors carrying course | 400 / 400 | 434 / 434 |
| Recorded friendly-fire shots | 0 | 3 |

Both recordings passed air_picture, pilots, patrol, battery, emissions, vectors with --check, and identity. The examples above describe this seed only.

The wider mission, campaign-save and C2 suite passed 103 of 106. Its five failed assertions in three cases matched the pre-merge log exactly. The bridges mission expected a package and a negative crew report, the evening save expected vehicle 22 on watch, and the interdiction fixture expected a newly learned target. The other previously documented district and country tests were outside this rerun.

OsaPractice loaded its EM scenario and cabin in both headless and offscreen rendering runs and exited successfully. Cesium ion returned HTTP 401. The 201 by 201 sample request failed at every point, leaving the scenario's own flat terrain in place. The Cesium plugin also reported an uninitialized metadata enum on startup. To retest, sign in under Window → Cesium in this checkout and check the project token's asset access. Credentials must remain outside version control. The F7 panels and cable geometry compiled but have not been visually checked in a full campaign.
