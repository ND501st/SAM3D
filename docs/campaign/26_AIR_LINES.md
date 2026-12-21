# Pannonian air defence communications

The 1985 Pannonian campaign places the national watch at Javor, the existing underground base about 21 km northeast of the capital. The earlier capital post takes over when Javor goes out of service. Each of the two sectors has its own control room and relief watch. The air force, territorial air defence and army air defence retain different duties. A change in the staff picture never moves a mark onto an Osa scope.

## Evidence and decisions

| Evidence | What it changes in Pannonia |
|---|---|
| [Released 1978 Warsaw Pact report, pp. 9–10](https://www.cia.gov/readingroom/docs/1978_03_28_OFFICIAL_REPORT.pdf#page=9) and [technical description, p. 35](https://www.cia.gov/readingroom/docs/1978_03_28_OFFICIAL_REPORT.pdf#page=35) | High confidence in the Almaz-2 role at national or air army level and the figure of 80 targets. Deployment varied by country. The game uses up to 80 correlated flight entries and favours fresh evidence over old advisories. The eviction rule is a game choice. |
| [Hungarian defence history, p. 92](https://honvedelem.hu/images/media/5f58c533d4755601191924.pdf#page=92) and [Mátyás Csaba Palik, 2014, pp. 64–70 and figures 29–30](https://www.repulestudomany.hu/tdk/2014_Palik_Matyas_Csaba_SZD.pdf#page=64) | The March 1985 order and April participation date describe different milestones. The Hungarian example supports a staffed national centre, mixed manual and automatic inputs and a subordinate Almaz-3 echelon. Pannonia represents the intermediate work through sector desks. A separate Almaz-3 installation, foreign network membership and identical equipment at the reserve are unconfirmed. |
| [Hungarian fixed communications history, pp. 60–62](https://www.puskashirbaje.hu/pdf/MH_allando_tavkozlesi_halozat_II.pdf#page=60) | A permanent network with switched telephone, cable and microwave services was a major part of the installation. The game uses Pannonia’s own exchanges, bridges, power sites and Hradec relay. The routes, exchange assignments and service thresholds are fictional. |
| [East German WP-1M operator history](https://www.nva-futt.de/besonderheiten/technik/tta/wp1m.html), [equipment family](https://www.nva-futt.de/besonderheiten/technik/tta/wp-m.html) and [43rd radiotechnical battalion](https://www.nva-futt.de/futb43/futb43.html) | WP-01M reporting and WP-02M fighter control were distinct tasks. The sector gets measured evidence. A controller can then send instructions to a compatible aircraft. Three game channels remain configured in own_air.json. |
| [Rothenburg aircraft museum, MiG-21bis](https://luftfahrtmuseum-rothenburg.de/flugzeuge/mig-21/mig-21-bis/) and the project’s [aircraft fit record](25_FISHBED.md) | Lasur or Lazur reception depends on the aircraft fit. The project assigns command reception to the bis-L and MiG-23ML and keeps both MF fits on voice. This is a roster decision for a fictional country. |
| [PU-12M equipment record](https://www.rwd-mb3.de/pages/pu12b.htm), [FRR-11 PU-12 account](https://www.flak11.de/PU12-0.htm) and [radar troops’ recollections](https://www.nva-futt.de/futb41/erinnerungen.html) | The PU-12M has distinct wired, radio and manual paths. Human operators, plotting, acknowledgement and delays matter. These sources do not establish a direct automatic translation between a battery’s ASPD-U and the national equipment. The game models a regimental copy. |

The period report carries more weight for the echelon and capacity than a general account. The later operator histories help establish roles and chronology. The 1978 discussion of possible installations alone would be weak evidence for a particular 1985 fit. No historical source documents the fictional Pannonian network. The simulation compresses elapsed reporting time to suit its campaign clock.

## What moves between posts

1. An operating sensor or observer supplies a dated observation. A radar can report an uncertain position without a confirmed height. Ground observations need an available telephone path. A military reporting site can attempt local voice if the reporting circuit is unavailable.
2. The sender tries its sector, its alternate and, where a path exists, the other sector’s desks. Vozdukh-1M processing supplies a local board. Voice and degraded copies consume operator time. Aircraft retain their existing local observations, radio conditions, compatibility and reception rules.
3. Each sector sends accepted reports up a separate circuit. An outage during transmission invalidates that copy. The national board loses the old desk’s holdings at transfer. A new watch can learn only from later receipts. There is no automatic backfill.
4. Staff summaries move through the division and regiment as dated facts. A service check runs at the start of a six-hour shift and when the confirmed circuit changes. A sector can send a short return at most once per five minutes. The recipient needs an actual delivery. The message includes the observation time and desk number, never a world-space target reference.
5. The PU-12M’s radio set and its selected wired input and output retain separate conditions. The session copies only the post’s actually transmitted, locally acquired, non-training and non-friendly entries. It keeps the rounded transmitted position, waits for the campaign clock and sends the copy from the regimental post. A copy is advisory. The battery’s coded number has no strategic aircraft identity. Osa crews continue to use local sensors, received orders, warning nets and the existing battery procedures.

## Degradation and recovery

The three exchanges are Novo Varosd, the capital and Tiszavar. Local subscribers use their nearest exchange. The cable triangle shares the capital road, capital rail and Kesmark rail crossings. Hradec provides a separate relay between Novo Varosd and the capital for eligible traffic. A subscriber cannot reconnect to a distant exchange merely because its own one failed. Power loss leaves limited telephone service. The campaign’s damage and repair states drive the dated graph. A restored route can carry a new message.

| Game parameter | Value and meaning |
|---|---|
| Service thresholds | At least 30% function for service and 70% for automation, subject to equipment, location and power state |
| Automatic national transfer | 10 seconds after sector acceptance under normal conditions |
| Radio relay | At least 25 seconds per reporting leg using it |
| Voice and manual national transfer | 48 seconds for the call, then at least 12 seconds of desk work |
| Manual capacity | One operator per receiving desk, 12 seconds per copy and at most 96 seconds of existing queued work |
| Age | Firm plots lose utility after 90 seconds from observation. An advisory can remain visible for 120 seconds from receipt. Its observation time stays unchanged. |

All times and thresholds in this table are estimates. The test with simultaneous manual reports produces receipts at 60 and 72 seconds. That difference comes from the shared operator.

## Boundaries

This is a functional campaign model. There are no newly built command-room interiors or playable national operator consoles. The game models the effect of passing information. It does not emulate the hardware protocols, electrical waveforms, individual cable lengths, telephone patch panels or every workstation.

Further historical distinctions matter for a higher-fidelity implementation. The Hungarian material separates Almaz-3, RM-01M data entry and RM-02M workstations, and describes readiness returns alongside air tracks. Fixed missile formations could also have their own control systems. Evidence from one operator country cannot prove a specific Pannonian installation. Separate cable maintenance crews, generator endurance, controller qualifications, switchboard congestion beyond manual plotting and explicit duty handover records would each require additional modelling. Own flight plans, transponder replies, scheduled airspace and meteorological reports remain distinct sources. Silence alone cannot establish hostility.

## Integration points

- The active game catalogue and Unreal air campaign use the supply theatre. New full-theatre games use the dated network. The narrower district retains its previous model. Replay reads the integrated_air flag and reconstructs accepted plot_slip actions and pending desk work. Saves without the flag follow the previous reporting model.
- The network data lives in data/command/air_lines.json. The command chain, places and order of battle register the watches. The game resolves the map objects at load.
- In simcore, command/air_lines.hpp holds the circuit history, command/air_picture.hpp owns the boards and queues, and air_war/hq.inl selects the receiving desk. CampaignFeed and InfoNet deliver records. Campaign flights handle the strategic watch. The live mission owns the played vehicles and PostRelay copies transmitted reports across the two clocks.
- In Unreal, SimAirCampaignSubsystem checks actual warning receipts. The regimental briefing reads the commander’s delivered information. Campaign Review includes the transport and the receiving national desk. The review is an evidence tool outside the playable seats.

## Reproducing the checks

Run the simcore test executable with the filter `air lines:`. The cases live in test_command.cpp, test_command_post.cpp and test_review.cpp. They cover a cut during a call, detours, standby power, failure during HQ transfer, manual queues, real transmitted ASPD-U entries, campaign replay and actual staff receipts. The replay case starts after a regimental copy has entered campaign time. The short session tray before that boundary is transient.

With the supply theatre and NATO seed 6 the routine notice at 04:00 reaches the regimental duty officer by 04:28, its commander by 04:41 and Battery 21 by 04:42. These are measured game times. Reports with a 15-minute life use the existing urgent path. The four-hour check compares a continuously updated staff record with the record reconstructed from campaign history.

For a full day, run `supply_balance data nato 1 6 nato.samlog` and repeat with `warsaw_pact`. The scripts air_picture.py, pilots.py, patrol.py, battery.py and emissions.py under tools/review read the recordings. The Unreal test `SAM3D.AirWar.AirLines` loads the campaign data and checks an injected regimental slip through to Javor. This test does not manipulate the 3D controls.

## Verification record

| Run | Result |
|---|---|
| Strict MSVC C++17 header check, warnings as errors, exceptions and RTTI disabled | Passed |
| Network tests | All seven passed, included in the command and review count |
| Command, post and review cases | 117 of 118 passed |
| Live missions, C2, campaign saves, battery links and PU-12M cases | 103 of 106 passed |
| Country map cases | 20 of 23 passed |
| Crew helper | 24 runs with zero gaps across the PU-12M plotting lesson, voice-only range day, Osa warning after losing the post and Osa VHF jamming |
| NATO and Warsaw Pact campaigns | Both ran 24 hours with seed 6. Each passed the air-picture, pilot, patrol, battery and emissions checks. |
| Offline circuit viewer | Nine C++ cases checked in Chrome, including the delay between manual copies. Desktop and mobile widths passed. |
| Unreal Engine 5.8 | The Unreal 5.8 editor built and all 11 headless AirWar, PU12M, Knowledge and Missions tests passed with the normal plugins on a separate local MCP port. Cesium startup errors remain. |

The broader simcore checks cover 247 distinct cases across the three suites. Each of the seven failures reproduced on the clean starting revision 4bafa00. The network tests and the separate crew runs are counted as described above.

- The district air-front test expects observations that its fixed seed no longer produces. Previously it accessed the first conclusion in an empty list and crashed. It now reports its original failed assertion safely.
- The bridges mission expects an incoming package that never arrives. The evening save test expects a particular vehicle on watch. The interdiction planning test expects a target learned during the war in its test area.
- Three country tests disagree with the current map about bridge routing, prepared sites and use of prepared positions.

The 24-hour runs check the strategic simulation. The four-hour staff test checks actual message delivery and compares it with rebuilding from campaign history. It recorded 6,743 national arrivals, including 17 manual copies. All 49 time-limited notices reached the regimental duty officer, regimental commander and battery commander before expiry. These figures describe a single seeded run. They are neither historical throughput figures nor a guarantee that every call arrives in a damaged network.

The final headless editor run used the project’s normal plugins on a separate local MCP port. Eleven tests passed across AirWar, PU12M, Knowledge and Missions. That includes AirLines, BatteryLink, Cabin, Mast and the mission menu. An initial default-port run reported MCP socket errors during the three AirWar tests. A separate run with MCP and AllToolsets disabled passed six tests but logged a GameFeatures startup error. Restoring the normal plugin set and isolating the port removed both problems. Cesium still logged a metadata-property initialization error and a token refresh failure before the tests. These checks cover simulation and engine integration. Online terrain and a rendered first-person playthrough were not verified.
