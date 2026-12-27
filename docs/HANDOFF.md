# SAM3D — Handoff for the next AI model

## Workspace maintenance

Run `python -B tools/worktree_report.py` for a private inventory of
registered checkouts. Follow [the storage checks](agents/notes/worktree-storage.md)
before removing a local build or worktree. The report makes no changes.

## Ground relief and movement across a changing front

[Open sectors and relief](fronts/GROUND_MANOEUVRE.md#open-sectors-and-relief)
covers the 9th Division, the NATO 5th Panzer handover and the 72nd's
campaign marker. Preserve the `gap_response` save flag. An open sector
owns its relief request until covered. The reserve must arrive on the
map before its power counts. SAMs and transport recheck routes on a
moving front. Run the `open front` tests and check the matched chapters
with `tools/review/relief.cjs` after changing these rules.

## Divisional relief, pockets and interdiction

[Ground Warfare](fronts/GROUND_MANOEUVRE.md#local-relief-and-air-interdiction)
now uses physical regimental handovers. Keep the shared division allowance,
stable vehicle identities and the two save switches for earlier campaigns.
The air planner receives dated activity reports. Reserve locations can
be stale when the package arrives. The live F10 map and objective replay
use the same unit states. Restricted views still use delivered reports.

Use the offline `front_study` executable and
`tools/review/compare_fronts.py` to verify matched campaigns.
The comparison shows the accumulated effect of a group of strikes.
A raid can trigger earlier relief and the attacking side may end up
behind its control. Test outcomes at several stations and hours.
Do not interpret a site's immediate loss percentage as a vehicle count.

## Ground combat and relief

[Ground Warfare](fronts/GROUND_MANOEUVRE.md#losses-isolation-and-reserves)
covers the hourly exchange, isolation, physically arriving relief,
muster and rear damage. Keep the `field_cycle` replay switch. The
authoritative positions and serials live in the motor pool. Staff and
crew keep their own delayed observations. Use `ground_rotation` to
compare the intact and damaged rear exercises, then `supply_balance`
for a campaign with the air war. Ground replacements draw on formation
allowances independently of finite air defence spares. In the civil war,
the 73rd Tank Regiment musters at its assigned garrison in Kesmark.
Preserve this local reserve when changing rear area selection.

## Damaged battery assignments

[Finite air defence stores](campaign/41_BATTERY_SPARES.md) lists opening balances and explains how repairs and replacements draw them down. Preserve the separate depot balance and the save flag when changing freight production or replay.

[Battery recovery](campaign/40_BATTERY_RECOVERY.md) covers mobile warning detachments, reserve mounts and replacement journeys. Preserve equipment IDs across transfers. A recorded component’s current parent is its state row’s host, which can change during the campaign. The original name row stays fixed.

## Equipment failures and changes in radar duty

See [Battery equipment](campaign/38_BATTERY_FUNCTIONS.md) and [Defence watch](campaign/39_DEFENCE_WATCH.md). The campaign counts reports of equipment casualties and records orders on receipt. Preserve the shared equipment roster, the original watch epoch and the distinction between an interrupted search and equipment loss when connecting a new mission or viewer.

## Individual ARM stores and seven-day review

See [ARM stores](campaign/37_ARM_STORES.md) and [handoff notes](agents/notes/flight-weapon-handoff.md). Preserve the per-member station list in campaign and played missions. Flight.arm_fit is the briefing preference. The inventory settles once after the complete outcome. Campaign Review reads the individual issue, release events and freight ledger. The week packer carries the active load across day boundaries. Use the existing week builder with an optional named week folder to preserve earlier recordings.

## Shrike -7 and Standard ARM research

See [briefing](campaign/36_RADAR_SIGNALS.md#choosing-a-head-at-briefing) and [Standard ARM evidence](research/AGM_78_SEEKER_HISTORY.md). Keep the optional store indication isolated from ordinary warning reactions. The -7 is issued from the reported family. The -8 is absent. The campaign and played session use the carried ID through expenditure. The compatibility regression covers 11 combinations across 19 signals. The Standard ARM table remains a game estimate.

## Briefed seeker fits and surface damage

See [briefing](campaign/36_RADAR_SIGNALS.md#choosing-a-head-at-briefing) and [strike damage](campaign/35_SITE_IMPACTS.md). Use the reported radar family at planning time. Never resolve a new fit from current truth during a raid. Keep terminal-only cruise profiles out of the aircraft delivery table. Played gun and rocket releases now wait for their arrival before resolving. Test `ground signals`, `site impacts`, `weapons:`, `opportunity (bridge)`, `fx (bridge)`, `munitions:`, the flight line support action save and helper coverage. Review files generated before these changes retain their old events.

## Receiver agreement and seeker allocation · 26 December 2026

See [signal classification and scenario choices](campaign/36_RADAR_SIGNALS.md#interpreting-a-shared-signal). Preserve the distinction between an unrecognised signal and a conflicting identification. The classifier uses measured cues and returns an ambiguous radar on ties within a side. The F-4G has a documented game estimate for HARM coverage including P-15 and P-19 with the former coverage retained for comparison. The MiG-25BM receives one fixed Kh-58 fit per flight. Use `ground signals`, `em guidance:` and `em arm:` for the classification, warning and data checks. Rebuild played binaries from the same headers and data.

## Ground emitters and AGM-88A · 26 December 2026

See [radar signals and Wild Weasel loads](campaign/36_RADAR_SIGNALS.md). The campaign and played neighbours share signal profiles. Inspect RWR details and per-aircraft stores in fresh recordings. The F-4G transition begins in 1985. Use the flight's assigned fit through resolution and handoff. The generic aircraft/year lookup gives the standard issue only.

## Air defence strike damage · 26 December 2026

See [site impacts](campaign/35_SITE_IMPACTS.md) for component aim points, blast checks, played outcomes and review events. Weapon profiles are unchanged. Campaign site repairs require a delivered shipment. Minor damage takes 48 hours after delivery, moderate damage takes 336 hours and heavy damage is permanent. Use new recordings to assess the balance change.

## Main integration · 26 December 2026

Start with the [project index](../README.md#start-here). Use the same revision for
the editor, simcore headers, source data, staging and review tools. The
[player guide](scenery/PANNONIA_PLAY.md#build-and-launch-from-main) explains the
local dependencies. Check installation in the folder Unreal actually launches.

This line includes the December play, logistics, sortie, pilot identification and
review work. The [campaign index](campaign/README.md) separates current systems
from proposals. The [offline viewer](campaign/14_REVIEW.md) supports campaign
week chapters and audits gzip archives including friendly encounters. Recordings
and locally licensed imports stay outside the repository.

The district layout now follows the revised Bory airfield anchor. Nine country
anchors failed the open-ground test after the scenery changes. Each moved to
the nearest valid point on a 100 m grid, using the country map's rivers, woods
and settlement radii. Regenerate all five district plans. Recordings made
before this revision retain their recorded coordinates.

### Ground warfare · 26 December 2026

For [support passes](fronts/GROUND_MANOEUVRE.md#support-passes), keep
`support_runs` off for saves missing that key. Run the `support runs`
tests and the Ground browser check. Verify the individual release,
remaining load and later outcome. A flight can close its window with
all stores still aboard. Test a cancelled pass and restricted views too.

Keep `combined_arms` off when loading a save without the key. The
[ground tactics and air support](fronts/GROUND_MANOEUVRE.md#ground-tactics-and-air-support)
tests use the `combined arms` filter. Check actual releases separately
from departures, and confirm that a vehicle kill cancels only its victim's
release. In objective Ground review select **Vehicle AA**, then **Next
manoeuvre**. These shortcuts must stay hidden in observer views.

New campaigns enable `ground_paths`. Keep the save default off on read.
See [Ground Warfare](fronts/GROUND_MANOEUVRE.md#terrain-and-counterattacks)
for the road graph, dry links, bridge cuts and reinforcement timing.
Keep vehicle bends in SimCore and flush only driven sections to the recorder.
Run the ground terrain tests and exercise **Bridge crossing** in the Noric
recording. Check both the unrestricted and restricted map.

The four enemy deployments use each plan's doctrine in formation_layout.inl.
Keep the new ground_frontages save key separate from ground_manoeuvre.
Older campaigns must reproduce their original vehicle positions. Check the
faction frontages test on the national map, including the Noric road outside
its named sector and two Rava brigades sharing a sector.

[Campaign Review](campaign/14_REVIEW.md) opens Ground with **All ground units**
enabled in objective view. Keep marker centres at recorded map coordinates.
Run `node tools/review/manoeuvre.cjs` with the bundled ground warfare and
counterattack HTML to check positions, overlap selection and report limits.

[Formation movement](fronts/GROUND_MANOEUVRE.md) ties the simcore vehicle
pool to the ground front, local placements, aircraft sightings, F10 and
objective review. New deployments use the saved ground_manoeuvre switch.
Keep the earlier behaviour for absent keys, preserve the staff report
boundary and reconcile aggregate losses once. The ground clock owns all
decisions. Unreal reads tracks and presents them.

The two seed 6 examples were run through supply_balance with coarse aircraft
samples. The 24-hour Pact campaign recorded 5,674 vehicle identities. The
96-hour Noric campaign recorded 2,376. In the latter, an advance to 17.925 km
was reversed after the hour 49 counterattack. The recording audit and browser
checks covered both. The longer ground-only check covered 12 seeds per
opponent. A separate stress check produced orderly withdrawals in 14 of 18
runs. The next pass should compare the strategic march with road geometry
around crossings and test withdrawal frequency with normal campaign supply.

Passed the strict header build and 63 focused simcore tests. The Unreal
5.8 Development editor was rebuilt. Headless F10 checks on the Noric front
showed 15 friendly and six hostile groups, then 15 and zero with the observer
restricted. The Pact check showed 21 friendly groups, 24 hostile groups and
ten exterior sites. The existing Cesium metadata startup error remains.
No windowed graphics check was made.

### Earlier handoffs

[Air stations and delivery results](campaign/32_AIR_STATIONS.md) covers border patrols, support aircraft, recovery, threat decisions and per-aircraft delivery review.

[Individual sortie stores](campaign/31_INDIVIDUAL_STORES.md) documents the Hunter patrol and mixed delivery distinction, member-level inventory and reassessment in the campaign, and the recording and browser checks.

[Outer air theatre](campaign/30_OUTER_THEATRE.md) covers the expanded border sectors, exterior bases, radar and SAM sites, readiness decisions, package planning, flight performance and review tools. The simulation changes target national supply campaigns. See the verification notes and limitations before extending the exterior force model.

[Combined signal service and pilot recognition](campaign/29_SIGNAL_SERVICE.md) joins 3d71539 and cbff1ea on codex/pannonia-sorties. New supply campaigns enable signal_service. F7 in -SimReview opens the intermediate journals and service map. The dated notes below describe each parent before the merge.

[Pannonian air defence communications](campaign/26_AIR_LINES.md) covers Javor, the relief watches, switchboards, dated delivery, manual capacity, aircraft compatibility, PU-12M returns and briefing receipts. New supply-theatre campaigns use `integrated_air`. Replays without that flag retain the earlier model. Codex worked on `codex/pannonia-sorties`. The seven network cases, strict header check, 24 crew runs and both one-day recording audits passed. Seven older assertions across 247 simcore cases failed on both this branch and its starting revision. The air-front test now returns after its failed expectation instead of accessing an empty log. The Unreal 5.8 editor built and all 11 headless AirWar, PU12M, Knowledge and Missions tests passed with the normal plugins on a separate local MCP port. Cesium startup errors remain. The 3D HQ display remains separate. See the verification record for the remaining fixtures.

[Pilot recognition and release authority](campaign/28_AIR_IDENTITY.md) adds the dynamic_identity save flag, per-pilot assessments, independent controller receipts, erroneous recognition and friendly rounds in continuous air combat. The viewer records the evidence for each assessment. Verified MSVC no-exception headers, 65 review tests, 24 hours at seed 6 for all four opponents, seven NATO/Pact recording audits including tools/review/identity.py, Chrome rewind, perspective changes and 15 bookmarks. No Unreal rebuild. Retain the limited scope and calibration caveats in the chapter when integrating other branches.

[Pilot control and Raven 90](campaign/27_PILOT_HANDOFF.md) covers controller receipt versus local decisions, bounded reacquisition, retirement of pre-commit intercepts, radar rescan, peer updates and the Objective GCI display. The save flag is `tactical_handoff`. Verified the no-exception header build, 62 review tests, both 24-hour seed 6 campaigns, six recording audits, Chrome, the original Raven code and 14 example bookmarks. No projected or fallback orders were recorded during pilot control. Rapid changes to separation remain visible in the Pact run. No Unreal build in this pass.

[Fighter orders and reported courses](campaign/26_VECTOR_ORDERS.md) separates sightings from steering, filters controller relays and records estimated headings from local observations through sector and national receipt. The save flag is `vector_discipline`. Verified MSVC no-exception headers, 59 review tests, both seed 6 one-day campaigns, six recording audits, Chrome and 12 bookmarks. Across the two runs, 692 Pannonian projected orders and no fallback area orders. See `tools/review/vectors.py` for comparisons. No Unreal build in this pass.

[MiG-21bis-L and radar visibility](campaign/25_FISHBED.md) covers the 64 MF and 32 bis-L fleet, voice-only MFs, command guidance, R-25 emergency power, six missile positions, sector handoffs and aircraft transmitter events. The save flag is `fishbed_upgrade`. Verified the MSVC no-exception header check, 81 review, air combat and perception tests, both seed 6 one-day campaigns, emissions, HQ, patrol, battery and pilot audits, Chrome and the original Bulldog bookmark. No Unreal rebuild or new external model.

[Silent intercepts](campaign/24_SILENT_INTERCEPT.md) covers pilot radar standby on copied controller cues, independent voice discipline and the objective inspector. See `silent_intercept.hpp`, `pilot_emissions.inl` and `tools/review/emissions.py`. The earlier offset choice remains separate. Saves without `silent_intercepts` retain the prior behaviour. Verified the MSVC no-exception header check, 54 review tests, both 24-hour seed 6 campaigns, radar and radio evidence, existing audits, browser filtering, rewind and seven jump codes. No Unreal build or cockpit changes in this pass.

[National air picture](campaign/23_AIR_COMMAND.md) covers the two-stage radar and pilot reporting path, intelligence from local observers, duty officer decisions, replay controls and the read-only national board for a future Unreal HQ. Ground watchers now require independent corroboration for patrol influence. Confidence changes retain the location and timestamps of the original fix. New runs of the full Pannonian theatre opt in. Prior saves retain the legacy board. See `air_war/hq.inl`, `command/air_picture.hpp` and `tools/review/air_picture.py`. Checked the no-exception header build, 51 review tests, seed 6 one-day NATO and Pact recordings, receipt timing, patrol and vector bounds, battery and pilot audits, and both browser projections. No playable HQ or Unreal rebuild in this pass.

[Continuous air defence and controller vectors](campaign/22_CONTINUOUS_DEFENCE.md) covers pilot states, radio handoff, shared observations, directional smoke calls, defensive stores, reconnaissance flight sizes, the NATO fighter roster, wingman support, border checks on intercept orders, observation markers, NATO Sparrow allocations, the optional MiG-21MF radar and missile load, the aircraft inspector and fuel recording, fighter manoeuvres, airframe performance, relief patrol planning, escort screening, missile depletion, radio relief, projected vectors on both sides, individual cruise tracks, timed surface rounds and campaign seeker flights.

[Tactical batteries](campaign/21_BATTERIES.md) covers individual receivers, firing vehicles and live scenario differences.

[Campaign radar network](campaign/20_RADAR.md) covers individual search returns, height cues, sector reporting and the Hradec replay.

[Continuous campaign navigation](campaign/19_NAVIGATION.md) covers per-aircraft motion, changes of orders and replay.

[Air tasking](campaign/18_AIR_TASKING.md) covers adaptive planning, fighter duty, camera evidence and the comparison recordings. Preserve the adaptive_tasking save switch and keep the objective staff briefing out of pilot views. Compare actual starts with tools/review/tasking.py and run the route and review tests.

[Radar warnings and fighter rotation](campaign/17_DISPATCH.md#fighter-rotation-and-radar-warnings) use dated equipment and pilot-local indications. Keep the objective emitter join out of the pilot picture. Register raid members before recording motion, including flights on an unfinished first leg. Check both seed-6 campaigns with the recording audit and browser tests. Receiver fits and strategic ground locks include estimates.

[Dispatch and patrols](campaign/17_DISPATCH.md) covers the offline command feed, relief watch, track sampling and live CAP route. Keep the headless battery pilot separate from player control. Continuous campaigns resolve air combat for each aircraft every two seconds. The command clock remains thirty seconds. Preserve separate launch, flight and terminal records and the [historical path fallback](campaign/14_REVIEW.md#strategic-simulation-and-replay). Run test_review, test_sorties, audit.py and ground.cjs.

[Ground vehicles](campaign/16_GROUND_VEHICLES.md) covers persistent formation equipment, service, local hits and review. New campaigns expand the deployed equipment tree and disperse vehicles by sector and echelon. Preserve the dispersed_fleets switch for legacy saves. Install the separate runtime pack with tools/install_fleet.py and verify instanced material support. Preserve legacy replay for saves without the ground_vehicles flag. Aggregate attrition is allocated once. Never add another casualty for the same holding or assign an invented attacker. Verify test_review, test_ground_levels (F5.2), the recording audit and tools/review/ground.cjs.

[Friendly campaign sorties and airfield repair](campaign/15_FRIENDLY_SORTIES.md) describes the duty flights, F10 tracking, diversions, depot deliveries and checkpoint format. Preserve the legacy replay prefix. The supply campaign uses the rear-services roster, replayed flight-line bookings and in-transit engineer cargo. The air staff reads received sector shares and GCI reports. Two existing transports convert to tanker duty via recorded actions. Keep the receiver and donor on the same step, with transports updated first. The live movement targets share the displayed pose. Remote assignments use recorded Guide, Deliver, Expend and Park actions. Keep the crew checkpoint with its sortie. Only a fresh support handover can reclaim a provisional load. An active armed interceptor uses the movement target as its sole air battle participant. A reported support sector and visual confirmation gate remote releases. Do not let hourly turnaround service a guided aircraft. Preserve the departure field across a taxi checkpoint and restore the actual route and fuel allowance. Ground damage goes through the field impact queue. Keep the fleet and cargo in the balance exactly once. Test with test_sorties, test_sustainment and test_rebuild.

[Moving column reports](air_battle/06_OPPORTUNITY.md#moving-column-reports-and-support-requests) cover pilot sightings, wingman calls, spare passes and support requests. Preserve legacy_reports_actions when resaving a campaign.

[Rocket support](research/ROCKET_SUPPORT.md) covers the NPC brief, release counts, historical analogies and checks. Preserve legacy_rockets_actions for old campaign journals.

[Aircraft jamming](research/AIRCRAFT_JAMMING.md) now uses the assigned emitter and
the receiver at each encounter. A campaign replay retains its original decisions up to
the old checkpoint. Keep `legacy_jamming_actions` on the next save. Use the new
aircraft jamming tests and both faction recordings when changing receiver estimates.

[Campaign review](campaign/14_REVIEW.md) covers the external viewer, capture switches and
checks. The offline viewer supports reverse playback, copied view codes, equipment,
aircraft activity and missile trajectories. Rebuild the HTML after editing viewer sources.
New logs are needed for individual launcher histories and the added weapon events.
Run both parking variants again after resolver changes. Keep measured tracks, reconstructed
timed paths and instantaneous campaign engagements distinct.
Launch the new Unreal build with `-SimReview` for a local file. Preserve the
`parking_mode` replay switch when merging. The recording contains objective truth and must stay
out of the player's and NPCs' information paths. The viewer also projects staff, army, post,
regiment and individual observer perspectives from recorded beliefs. Preserve the difference
between collection time and delivery time. The [sensor paths](campaign/14_REVIEW.md#reading-sensor-lines)
use each observer’s own measurements. See the [two replay examples](campaign/14_REVIEW.md#two-examples-in-the-supplied-recordings).
The seed comparison and remaining logistics
work are in [campaign logistics](campaign/13_LOGISTICS.md#review-and-runway-damage-18-december-2026).

[Campaign supply and airfields](campaign/13_LOGISTICS.md) covers the new-game theatre and the
tests for its rear services. Continue uses the theatre stored in each save. Keep physical withdrawals
on the replay log. The game catalogue, country map, air war and battery session must move together.
When combining construction or crew changes, preserve the stock checks on loading at a depot,
the siding handover and the session's depot callback. The new places require a separate scenery pass.
The strict header check, focused release tests and four headless fourteen-day runs have been exercised.
Use `supply_balance` to compare with the [seed 6 returns](campaign/13_LOGISTICS.md#first-full-length-runs).
High losses in the two larger wars warrant a balance review before changing the opening holdings.

[Campaign positions and watch](crew/CAMPAIGN_WORKS.md) links O3, O5, O7 and the field detail.
The first Rebels halt includes a surveyed farm northwest of 21. Try the commander for the
office, cache and barn release or the driver for a signed lane. Keep the temporary post under
battery command. At the logistics merge, avoid billing a direct timber load at both ends.
Try a new Rebels campaign as Osa 21 deputy. Compare the duty slip with the crew briefing
and the post's last return. Do not fill missing reports from the map. Use the formation record
for who can relieve whom. The position on a sector card can be far from a deployed launcher.
Keep the physical register in the air campaign replay and the dated return at the battery seam.

[Shared halt at Kesmark](crew/FIELD_DETAIL.md) connects the O3 crew briefing to a work sheet,
a visiting crew member, a shared load and machine time. Try the linked drill from the Osa deputy seat.
The single-crew field detail retains the shovel route. The map cut follows the currently drawn site.
Keep the original mesh for restoration and test the drawn ramp against the walking surface.

Move the mouse to look around. F10 keeps right-drag for panning. Exercise orbit, free view,
map return, seat and walking with the look check in the field drill. Verify physical mouse
capture after switching windows. The mission menu keeps the notes behind Tab. The field
sheet gives a suggestion, then separate pages for work, transport and time off.

The joint exercise uses the country coordinate frame and a mapped works yard at Kesmark depot.
Keep both vehicle definitions in the same frame. A works request requires the pair, the post,
a countersignature and an open approach. The campaign order card remains the commander's.
Run the crew mobility, orders and mission tests for release, recall, depot travel, handover and
repair. Add -SimHandsCheck to the unattended linked field test for the rhythm and breach frames.
The quiet exercise has no unscripted attack. Check physical input, longer campaign duties,
extended closures, depot inventory and saving active journeys in further work.

[Continue the campaign](scenery/PANNONIA_PLAY.md#checking-continue-the-campaign) has a guarded menu-to-cabin test with screenshots. Include this path in renderer memory checks.

[Scenery reloads](scenery/PANNONIA_PLAY.md#testing-scenery-reloads) use a frame boundary to release the old local meshes before allocating replacements. For memory checks use the guarded player with rendering enabled and make multiple trips across the loading boundary.

[F10 live observer map](scenery/PANNONIA_PLAY.md#live-observer-map) documents the overlay, side restrictions and automated mission check. Keep observer data separate from crew reports and the M map. Test late arrivals as well as the opening frame.

[Driving and campaign movement](scenery/PANNONIA_PLAY.md#driving-and-campaign-movement) covers the driver controls, route playback, ground hierarchy orders and the Unreal check. Campaign motion stays in simcore. The renderer uses individual wheel pivots and track geometry. Battery members currently translate in formation, and session column orders apply to represented groups.

[Vehicle effects](scenery/PANNONIA_PLAY.md#effects-on-the-placed-vehicles) now bind launch, AAA and flak visuals to the site artwork. Check the individual and group-only source cases separately.

The Windows preview uses a [memory-limited launcher](scenery/PANNONIA_PLAY.md#bounded-windows-preview). Regenerate the overlay with the matching game module to keep the local scenery option available.

See [Pannonia play integration](scenery/PANNONIA_PLAY.md) for the mapped menu, campaign district checks and separate player overlay.

[Pass 26 exterior and animation review](scenery/STUDIO.md) replaces the PU-12M body with a BTR-60 derivative, adds the mast loop and revises the exterior art shared by the two Kub vehicles. The local review is out/Fleet/Studio/index.html. Keep .stage, .motion and .mesh files together when exporting. The mission gallery documents which poses are scripted.

[Pass 25 fleet motion](scenery/MOTION.md) adds wheel playback on live vehicle roots and a separate Unreal motion gallery. Open out/Fleet/Motion/index.html for all 70 pairs and the two new miniature comparisons. Keep each .motion file beside the matching .mesh files. Previous exports for both revised scenes are under Motion/Before.

[Pass 24 proportions in profile](scenery/PROFILE.md) revises the OSA carrier silhouette and six painted scenery and transport assets. Open out/Fleet/Profile/index.html for the fixed body trace, 1982 photo slider, 46 studio pairs, clay and Unreal. The previous exports are in Profile/Before.

[Pass 23 cab and finish](scenery/GLAZING.md) revises the OSA and six decorative miniatures and transport scenes. Open out/Fleet/Glazing/index.html and enable Guides for the marked roofline and previous glass. The previous nine-model archive keeps the Pass 22 versions.

[Pass 22 Enamel studies](scenery/ENAMEL.md) covers the OSA, both Strela hulls and six scenery and transport assets. Use out/Fleet/Enamel/index.html for the earlier nine studies. The previous pass remains available below.

[Pass 21 exterior review](scenery/FORMS.md) contains 11 radar studies, six vehicle bodies and four scenery props. Open out/Fleet/Forms/index.html for the previous study, clay views and Unreal pairs. Earlier study counts below are historical.

[Ground fleet](scenery/GROUND_FLEET.md) covers 70 original scenic models, Blender previews, animated GLB export and the optional Unreal meshes. Open out/Fleet/Carriers/index.html for 33 transport bodies and eight finish-only comparisons, out/Fleet/Cabins/index.html for nine transport and shelter studies with analogue references, out/Fleet/Trucks/index.html for the eight truck bodies, out/Fleet/Field/index.html for eight support assets and out/Fleet/Study/index.html for four earlier studies. The 62 geometry studies include shared analogue references and partial body studies. Eight standalone props still lack individual geometry studies. Use the generator in a fresh checkout.

The primary checkout includes the Pannonia country and four district maps, procedural scenery and civil power. See [Pannonia runtime](scenery/PANNONIA_RUNTIME.md) for the 16 December map checks and regeneration instructions. See [civil electricity](scenery/CIVIL_POWER.md) for the service audit. Use the map and data in the same checkout as the executable.

See [the spatial audio study](scenery/WEATHER_ROADMAP.md#spatial-atmosphere) for weather controls, sound previews and audio-enabled driving checks. See [Pannonia weather](scenery/WEATHER_ROADMAP.md) for moving fronts, local soil and road moisture, valley mist, distant rain, lightning, thunder and the camera and drive tests. On existing installations close the editor and run `tools/weather/study.ps1 -Phase materials` to refresh the ground, road and storm shaders together. See [weather authoring](../data/weather/README.md) for the JSON.

For the current vegetation pass, see [Pannonia vegetation](../tools/foliage/README.md). Refresh the local generated ground shader after updating. The crown, sward and crop materials ship with the checkout. Match them with the current code for scenario wind. The vegetation guide includes the woodland survey and road tests. See `tools/foliage/drive_study.ps1` for the cached and uncached comparisons.

*15 Dec 2026 | Local playtest branch | [Installed art checks](agents/notes/play-art.md). Crew82 integration, persistent green hover cue, click feedback, duplicate speech filtering and rendering diagnostics. Six launcher tests, the flight geometry check and the crew body test passed. Manual input and voice playback still need verification.*

*14 Dec 2026 · [Implemented Osa surface pass](research/OSA_FINISH_IMPLEMENTATION.md). Use the art branch with `tools/check_cabin_checkout.py --ref HEAD`. The November baseline is still available separately.*
*14 Dec 2026 · [Osa finish and version check](research/OSA_FINISH_REVIEW_2026-12.md). Verify the source and Unreal import before comparison. The newer study supersedes the first pass for Osa finishes.*
*14 Dec 2026 · [Cabin art review](research/CABIN_ART_REVIEW_2026-12.md). Codex and Astra checked upholstery and archived lighting with Claude. Retain the baseline pending matched captures. No art edits.*
*3D interior work (5 Oct 2026): see `docs/INTERIOR_HANDOFF.md` first.*
*Electromagnetic layer — radar, ESM, EW, C2 (7 Oct 2026, branch `feature/em-environment`): see `docs/EM_HANDOFF.md`.*

*Written 30 Sep 2026; last updated 3 Oct 2026 at the end of the session that played the running game for 6.0. Read this first, then
`docs/BRIEFING_2026-10.md`, the repo's `AGENTS.md`, `docs/DEVELOPMENT_ROADMAP.md` and `docs/ARCHITECTURE.md`.*
*14 Dec 2026: the current status, the repo map and the commands moved here from `CLAUDE.md` ("Current status" below,
sections 4 and 5); the shared agent instructions are `AGENTS.md`. Sections 8-16 are the October history.*

---

## Aircraft and effects audio · 14 December 2026

Codex, local branch `codex/aircraft-sound` from `main` at fc09ece. The [mix notes](fx/README.md#42-usimfxaudio)
and [recording credits](../art/fx/recorded/PROVENANCE.md) cover the revised jet and rotor profiles, the two
helicopter speeds, the launch, motor, rush and gun effects. Keep the 17 changed WAVs in `art/fx/sounds/` together
with `data/fx/sounds.json`. The generator, import mode and tests are in `tools/fx_sounds.py`,
`tools/ue_make_fx_assets.py` and `tools/test_fx_tools.py`. No simulation or C++ changes.

The Mac pass checked the field recordings and offline mixes. Windows regenerated only the 17 changed WAVs
at 9004b84. All 17 SHA-256 values matched their Git LFS pointers. The other 24 WAVs stayed unchanged.
The 41-sound bank check and all 37 FX tool tests passed.

UE 5.8 Win64 Development built successfully. The scoped import reported `FX ASSETS OK`. After import, the
editor's `UAssetImportData::UpdateFilenameOnly` API set the source filenames relative to each package.
Use this step again after a fresh absolute-path import. A separate editor process resolved all 17 paths
to their matching WAVs and verified 13 loops and four one-shots. The stored MD5 values match the files.
All eight `SAM3D.Fx.Audio` tests passed. These processes disabled AllToolsets, GameFeaturesToolset and
GameFeatures for the run only to avoid an unrelated editor validation error.

The non-realtime stereo mixer rendered short excerpts of all 17 sounds in sequence. Waveform checks
matched each to its source. Listen to full passes, loop transitions and overlapping sounds outdoors
and inside the cabin before packaging.

## Current status and next steps

*Moved from `CLAUDE.md` on 14 Dec 2026; keep it current here.*

See `docs/DEVELOPMENT_ROADMAP.md` (phase 6, the accuracy pass, done; phase 7, the battery and PU-12, done in simcore, and the PU-12M command post built through its plan's P0-P8 (console, crew, information chain, battery commander, exterior, interior and cabin, multiplayer, and P8 the post and the player's Osa in one battery, `simcore/battery_link.hpp`: `docs/PU12_DEVELOPMENT.md`; its R-111 and
R-407 worked as sets, the regiment's command net and telecode on their frequencies, `simcore/radio_sets.hpp`,
`docs/research/PU12_RADIOS_2026-10.md`); phase 9, threats (jamming, method Н, target behaviour), done in simcore; phase 10.1-10.2, range days (Ashuluk, Ustka, Kapustin Yar) and battles (the Bekaa 1982, Angola, Cuito Cuanavale 1988) as scenarios, done in simcore (the missions menu's "Ranges and history"); phase 10.3, the 9Ф632 trainer's instructor (`simcore/instructor.hpp`, the F9 panel), done; phase 8, crew and teamwork, re-planned around the crew pillars (`docs/crew/09_IMPLEMENTATION_PLAN.md`): 8.0-8.13 done in a first pass (8.10 bodies and voices, 8.12 a headless balance pass, 8.13 the crews' communications: headsets, boxes, nets, jamming, lines, `simcore/voice_comms.hpp`, `simcore/radio_nets.hpp`, `docs/crew/12_COMMUNICATIONS.md`); the game opens on a missions menu (`data/scenarios/missions.json`, `simcore/missions.hpp`, `ASimMissionMenuHUD`: pick a mission, a vehicle and a seat; Esc pauses with restart, the missions, the debrief); next a person playing the missions through; the EM track has E0-E7, E9 and E10 done (E6 without anti-radiation missiles: decoys, stand-off jamming, emission discipline; E5 the TV as an optical sensor and the command link as an emitter; E9 the clutter round an antenna and water under a path, `docs/EM_ARCHITECTURE.md` §37), E8 started) and `docs/HANDOFF.md`. Known gaps are listed in
`docs/ARCHITECTURE.md` → "Known limitations". Unreal can be driven by script: `tools/ue_remote.py`,
`tools/ue_cabin_check.py` (see `unreal/README.md`).

Modelling equipment from photographs: always follow `docs/MODELLING_FROM_PHOTOS.md` (skill `model-from-photos`): flatten the
photo to mm, trace in 3D with heights, overlap tests, then check the model rendered from the photo's own camera. For a whole
space with many photos (the Osa's compartment), `tools/recon/holistic_diff.py` compares the model with the photos by depth and
surface direction per pixel and says what is wrong, part by part, with a score each edit must raise
(`docs/OSA_INTERIOR_HOLISTIC.md` section 32); each photo's depth map is first fused with the solve's points and the traces, and judged on pins held back from it (section 34).

Multiplayer: the server simulates, clients mirror; players take crew seats (`docs/MULTIPLAYER.md`).

Enemy air command (roadmap phase 11, `docs/air_war/`): officers with characters plan the other side's raids on what their
intelligence believes and learn from what they think happened; raids through the battery's sector become scenarios the
runner plays; the game's missions menu starts a campaign (1-4) and its campaign screen (`ASimCampaignHUD`) runs it, saved
after every step; a first balance pass is done (`docs/air_war/09_BALANCE.md`); once our radars have come under ARM attack the
regiment orders the ARM drill and the raids carry it (E6). The war has a year (1985) and types the year they entered
service: the Pact fires Kh-22 cruise missiles now, NATO's Tomahawks (1986) and CALCMs (1988) come in a later war (A16).
Next: a person playing a campaign through.

**First person** (project owner, 18 Oct 2026; roadmap phase 12, `docs/command/`): the player's character knows only what
reaches them through people and means of signal. Intelligence, warnings and after-action reports are facts held by posts
of our side's chain of command (the national sector, the army, the division, the regiment, the battery, the town's
offices, placed on a map of a small city, a town, villages, works and countryside) and travel by in person, runners,
despatch riders, couriers, telephone, radio, the warning net, sirens, the post and the news (`simcore/command/`). Never
add an omniscient HUD panel: route new information through the pipeline. P1-P8 built (deliveries as scenes, the player
telling people, the enemy's intercept from the calls, the crew's knowledge, radio through the EM layer, several players'
posts, the district drawn, posts changing hands: `docs/command/07_IMPLEMENTATION_PLAN.md`); P9, the reports from the
records, built in first form (`simcore/campaign/report.hpp`: the combat report from the PU-12M's journal, board and
commander's log, the regiment's check against the radar company's log, a trust per unit). **The written record is the war's memory** (project owner, 22 Oct 2026;
`docs/command/01_PRINCIPLES.md` 9): after-action reports are compiled from what the crews wrote down (the
radiotelephonist's journal, `simcore/radio_journal.hpp`, then the board and the commander's log), never from the truth,
and the battery's and regiment's analysis and plans are built on those reports. Keep the record's accuracy carrying
through to the after-action loop in anything that builds reports, our side's picture or its planning.

Out of the vehicle (roadmap 8.14, `docs/crew/13_OUT_OF_THE_VEHICLE.md`): a crewman's body is always somewhere (seated,
inside, in a hatch, on the hull, on the ground) and moves only by the vehicle's real ways, leg by leg with their times
(`simcore/crew_mobility.hpp`, `data/vehicles/`): no teleport, for NPCs or the player. A control worked outside is a job
at a place; the man goes there to work it. Out of the vehicle he is off the intercom and heard only in earshot. The
drill master walks him out to a job and back in its ideal run (`DrillMaster::SetOutside`). The PU-12M's lines are laid
by the crew: a man pays the P-274M out to the line's far end (the job's place `line:<n>`) and the line works only once
laid (`ScenarioRunner::LineLaid`). The lessons know the walk: a step worked outside says where the learner must go,
and the instructor leads him there (`TutorialStatus::away`). At a road the crew gets on and off away from the traffic
(`ScenarioRunner::TrafficSide`). The Osa crew chief's compass survey is his walk out to the aiming circle and back
(the orientation data's `survey_procedure`, `orientation.hpp`): he tells the deputy the Qc once back in earshot, and out
there only a signal from the crew calls him back. Next: the NPCs' bodies mirrored to clients.

Voices (`docs/crew/12_COMMUNICATIONS.md`): inside a vehicle a seat hears the intercom, a radio or a telephone line only
through its headset and its box's selector (`simcore/voice_comms.hpp`); a net only while its set is on, warm, on the net's
numbered frequency and not jammed out (`simcore/radio_nets.hpp`). Route new speech through the callout bus's router, never
straight to every seat. The crew's talk (roadmap 8.15, `docs/crew/15_TALK.md`): the bus takes turns (a gap between
speakers, urgent lines break in, stale lines dropped, one caller per fact), stress is a level per crewman from what he
heard and saw, and the crew menu is a radial marking menu on Caps Lock (eight sectors in fixed places, the replies on U,
I, P). A new callout or order needs a place in its crew data's `"menu"` (`test_crew_talk.cpp` checks every seat's lines).
The emission regime (roadmap 8.16, `docs/crew/16_EMISSION.md`, `data/command/emission_regimes.json`): the regiment's
order or the battery commander's decision, said on the nets, told to each crew by its commander with the turns and
seconds of its bursts; the crew keeps only the regime it was told (`CrewRegime`), the commander orders by the one he heard
(`CommanderRegime`). Never read a regime straight from the scenario's doctrine in crew behaviour.

The helper (`docs/crew/14_HELPER.md`, `simcore/helper.hpp`; the missions menu's Helper, H in the cabin): it shows the
move the player's seat's NPC would make now, so it has no rules of its own. **Every NPC act at a seat goes through
`ScenarioRunner::NpcDoes(seat, SeatDuty)`, never a bare `NpcAt(seat)` check before the act** (`NpcAt` only chooses who
speaks and how fast); a direct act inside the NPC commander's think checks `!shadow_` (the shadow commander thinks in a
player commander's place and must change nothing). After changing the crew's behaviour, the consoles or the missions,
run `helper_coverage` and read its Gaps; `test_helper.cpp` counts the `NpcAt(` uses to make you look.

**The nation on the map** (prioritised 22 Oct 2026, roadmap N0-N6, **done 23 Oct 2026**): whole conflicts simulated
headless on the country of the briefing, so the player feels a small part of a large war. The air war's infrastructure
kinds and checked air defence systems, our order of battle (`simcore/command/oob.hpp`), the country's map
(`simcore/country_map.hpp`, `docs/COUNTRY_MAP.md`), the briefing's assets placed on it
(`data/air_war/theatre_pannonia_nation.json`, which extends the tuned theatre; mobile units move between their prepared
positions), a basic model for every equipment type, ours never drawn as the enemy's (`data/scenery/basic_models.json`).
The air war runs on the nation's theatre (`docs/air_war/09_BALANCE.md` §8): fire channels, warning posts, a played
raid's neighbours (drawn, and the regiment's other Osa batteries fighting in the battery fire model), cruise missiles by
the war's year, and a rebalance for a whole nation (a front's `force_scale`); **the game's new campaigns are fought on
it**. Unreal draws the whole country around the Kesmark range with every asset as basic models, and the campaign screen
shows it. `theatre_pannonia.json` stays the theatre the tests and the first balance pass tuned. Left to 13.8: the
ledgers and the factions' target choice re-read. N7 (23 Oct 2026), the air war as it was fought: weapons and attack
profiles with damage calibrated against history (`docs/air_war/10_WEAPONS.md`, `simcore/examples/air_war_bench.cpp`,
`09_BALANCE.md` sections 9-10), AWACS, tanker and ELINT orbits (`11_SUPPORT.md`), force build-ups (`12_FORCES.md`),
package sizes (`13_PACKAGES.md`), our supply lines on the country's roads and railways and the enemy's armed
reconnaissance (`simcore/air_war/logistics.hpp`, `14_LOGISTICS.md`), and the country's terrain: ranges, gorges, lakes and
marshes (`docs/COUNTRY_MAP.md`).

The battery's war (project owner, 22 Oct 2026; roadmap phases 13-21, `docs/campaign/`): after the nation on the map,
M2, a person's campaign playthrough and the pipeline's P1-P3, the systems the Osa and PU-12M crews, vehicles and battery fit into. **One enemy at a
time**, its doctrine and officers as built (`docs/air_war/`); the strategy layer stays thin (object roles, not an
economy; the regiment's tasking a rule table; the front moved by its units since track F). Every objective has a traceable why: the enemy's war
aims, its officers' target picking and its raids; our objects' roles, the regiment's order and the battery's task. A
battery mission starts with the regiment's combat order and runs as one continuous session to the report from the
records, with the enemy's packages entering it live. The battery's people have needs (sleep, food, morale) that change
their effective skill, and the player may play any fit member of the battery; between fights the battery's activities
hold people and equipment away from readiness, readiness is computed from where everyone is, and the war interrupts at
any time. The enemy's reach (depth, hours, air superiority) is game logic; our doctrine is a profile per adversary; and
command between the layers can break, so NPCs and the player improvise by sourced rules and then reconstitute.
**The player cannot significantly change the wider war**: they change two outcomes, measured in ledgers, the survival
of the assets they protect and the enemy's freedom of action (a battery that survives and threatens makes the enemy
add SEAD, fire ARMs, spend sorties, re-route and lose aircraft). Targets can be rebuilt, but rebuilding needs teams,
materials, transport and time, all of them targetable.
Phase 14 is begun ahead of its gate (30 Oct 2026): the regiment's task given on its net, its tasking (a rule table read
on our intelligence's estimates in the campaign's journal, a new task given into the running session by
`ScenarioRunner::GiveTask`: `simcore/campaign/regiment.hpp`), the battery commander's plan
timed to the ready-by, his preliminary and oral combat orders on the battery net, the march and the task kind's
formation, «к бою готова» up to the regiment as the task's readiness (`simcore/campaign/battery_task.hpp`,
`battery_plan.hpp`, `pu12m_mission_cover.json`). Phase 15.2-15.3 too, in first form: the battery's mission as one
session with an enemy's air campaign on its clock (`simcore/campaign/mission_session.hpp`, `mission_demo --war`), its
packages entering the running session live (`simcore/air_war/package_injector.hpp`: the runner's `AddTargets`,
`AddEmGear`, `AddTriggers`; `LivePackages` runs the campaign in step with the session), held through a whole day
(`mission_demo --hours 24`). With no air picture on the post's board after a raid warning, the battery commander orders
the launchers to search on their own in their sectors (roadmap 21.5, `ScenarioRunner::OrderSearchOwn`).

**Track G, the ground** (project owner, 28 Oct 2026; `docs/campaign/11_BATTERY_LIFE_PROPOSAL.md`, the roadmap's
track G; not gated): command, battery orders and movement first. Routes are derived from the map's data at load and
asked between anchors (places, positions) by id, never authored or saved as node numbers, so a changed map needs no
navigation edits; changes in play are overlays, which a unit plans on only once it believes them. A battery order is
carried by a means to a person who carries it out: no vehicle acts on an order its commander did not hear. Every
element of the battery moves in Unreal, and everything within the player's visual range appears there, where simcore
has it. Wear and maintenance (G6) and the battery's day (G7) are on hold; the TZM and its crew are not playable.
Every other phase (G0-G5, G8-G11) is built in a first form (29 Oct 2026; what each left is in the proposal's "Left:"
lines): a scenario's `"nav"` gives the session the roads, its places and its movers, and a march order may name a place
(`to_place`) that the battery commander plans on the roads when he gives it. Next: a person playing M-G's night march.

**Track R, the review** (project owner, 2 Nov 2026; `docs/DEVELOPMENT_ROADMAP.md` track R; priority, not gated):
damage states drawn by chance per burst (none, light, moderate, heavy, destroyed; flak bursting 5-50 m away mostly does
nothing) with the AAA's accuracy falling with range, both in simcore and drawn from the same bursts; nothing drawn under
the map; aircraft flown with bank, pitch and roll; a more realistic map (free Fab, Epic and online assets as
placeholders, each with its licence recorded); the time of day in the missions menu; pilots who break, dive and jettison
on a warning, a sighted launch or flak, or damage. Damage seen by our crews goes into the records as they saw it.

**The terrain's look target** (project owner, 6 Nov 2026; `docs/scenery/LOOK_TARGET.md`): Kingdom Come: Deliverance
II's countryside is the quality bar for light, relief, foliage and ground. Judge every plot and view against its traits
K1-K14 as well as the place's photographs, and write what differs in each pass's roadmap entry. Its screenshots stay in
`reference/look/kcd2/` (never committed, traced or recreated). Hill country with valleys and land use that follows the
ground is required, made in simcore's ground, not by a plugin or a Landscape (`docs/scenery/TERRAIN_ROADMAP.md` D10-D12,
L11, L12, A.5).

**Track T, the terrain** (project owner, 3 Nov 2026; `docs/scenery/TERRAIN_ROADMAP.md`): the map made to look like the
Great Hungarian Plain in October 1985, from reference photographs (`docs/research/TERRAIN_*_2026-11.md`), with free
textures and models only, each registered with its licence and fetched per machine on the owner's say-so. What blocks
sight is simcore's and is drawn at every quality setting; the ground drawn stays simcore's triangles. T1, the textured
ground, is built in first form (checked with test patterns; the CC0 textures not yet fetched).
**Reworked 5 Nov 2026** (the roadmap's part A, phases L0-L10): **test plots first** (50 x 50 m worlds made by the same
simcore code, judged at 1.7 m, 25 m and 150 m beside their photographs), **recipes as data** (`data/scenery/recipes/`)
that apply each perfected plot's look to every matching part of the map by rule; never place or paint the map by hand.
The ground stays simcore's mesh (no Landscape); relief over about 0.5 m and anything that hides a man is simcore's;
ground cover under that may be generated in Unreal. Assets are our own, built by script from free photographs; Unreal
assets are used in place, never exported through Blender.

**Track F, the fronts** (project owner, 19 Nov 2026; `docs/DEVELOPMENT_ROADMAP.md` track F, `docs/fronts/`): the map is the
only source of truth for where things are (every placed object takes its place from the country map by id); the enemy's air
front starts at the border and moves forward in a sector it judges low risk and high reward (degraded air defence, our
mobile ground assets destroyed), low-level attack and helicopters first; the ground war's units make the front, attacking
or withdrawing (as a unit or dispersed) by their officers' logic, and the ground situation sets our national air defence's
sector priorities. The player learns the front only through reports.

Early-warning sources: the PU-12 is the main source but the crew can switch to others (`simcore/c2_sources.hpp`, `data/command/c2_sources.json`; roadmap 7.8, E4).

---

## 1. What the project is

**SAM3D** is a first-person, realistic 3D surface-to-air missile game in **Unreal Engine 5**, rebuilding the console
and procedure mechanics of **SAM Simulator v930.2** (a free hobbyist "system simulator" by "Hpasp", Hungary) **with
its creator's blessing**. The first system is the **9K33M2 Osa-AK as fielded in the 1980s, played as a battery**:
the player drives the vehicle, orients and deploys it, takes any of the five crew seats or the battery commander's
PU-12, and NPC crew work the *same* controls the player does.

- **Vertical slice:** one Osa-AK battery position, five-man crew, PU-12 designations, one mission from march to stow.
- **Later:** the rest of the battery and the TZM, historic scenarios (Angola 1987–88, Lebanon 1982, training ranges),
  Osa-AKM, then ZSU-23-4 Shilka.
- **Developer:** one person, part-time.

## 2. Where things live

| Thing | Location |
|---|---|
| Repo | The GitHub repository (`origin`) |
| Branches and PRs | Everything is on **`main`**: stacked PRs #1–#8 were merged in order with merge commits on 2 Oct 2026 and their branches deleted. New work: one branch per task from `main` (next: phase 6.1). |
| Unreal | UE 5.8.3, Cesium for Unreal; Unreal MCP (`.mcp.json`, see `unreal/README.md`); level `Content/Maps/OsaPractice` (Git LFS), opened on startup |
| Local reference | `reference/` (git-ignored): SAM Simulator install and data, the creator's documentation set (`manuals/`, incl. `SA-8B_English.pdf` and its text) |
| Research | `docs/research/OSA_RESEARCH_2026-10.md` (findings and sources), `docs/BRIEFING_2026-10.md` (decisions), `docs/research/OSA_CONSOLE_MAP_2026-10.md` (control and feature map by seat; proposals, not adopted yet; checked against `reference/` in §12, open items in §11) |

## 3. Tooling

What an agent can do on the development PC:
- **Build simcore and run everything:** `.\tools\verify.ps1` from a VS developer shell.
- **Build the Unreal module** from the command line when the editor is closed:
  `<UE>/Engine/Build/BatchFiles/Build.bat SAM3DEditor Win64 Development -Project=<repo>/unreal/SAM3D/SAM3D.uproject -WaitMutex -NoHotReload`
  (`<UE>` the engine's folder, `<repo>` the checkout).
  With the editor open, compile through Live Coding from a script (`LiveCoding.Compile`, see below); header changes
  need the editor closed.
- **Drive the open editor by script** (Python remote execution is on): `python tools/ue_remote.py "<python>"`
  (actors, Play, levels, screenshots, console commands). `python tools/ue_cabin_check.py` plays the level with the
  hands-free cabin tour and records every view (state + screenshot) to `out/cabin_check/`. The tour needs the editor
  started with `SAM3D_CABIN_TOUR=6` or the director's **Cabin Tour** ticked.
- **Not possible:** sending keystrokes into a playing game through screen control (the game holds the keyboard).

Gotchas seen so far:
- The editor sometimes hangs on exit after "Exiting." in the log; it does finish. Don't kill it without asking.
- The Epic launcher once half-updated Cesium for Unreal while the editor was open (CesiumEditor.dll new, Runtime old →
  error 127). Fix: finish the update in the launcher with the editor closed, then rebuild.
- `unreal/SAM3D/Config/DefaultEngine.ini` has uncommitted editor additions (an Android File Server block and
  shader formats). Commit only your own lines (stage a constructed blob), never that block.
- Git Bash heredocs mangle `\n` and `\` inside Python strings; write scripts to files instead.

## 4. Repo map

*Current as of 14 Dec 2026, moved from `CLAUDE.md`.*

| Path | What |
|---|---|
| `simcore/` | **Header-only C++17 sim core** (radar, missile, aircraft, procedures, crew, world). Engine-agnostic. |
| `simcore/include/simcore/em/` | **Electromagnetic layer** (`simcore::em`): propagation, calibrated radar, ESM/TDOA, jamming, tracking, knowledge, comms/C2, doctrine, debug overlays. See `docs/EM_ARCHITECTURE.md`, `docs/EM_HANDOFF.md`. |
| `simcore/include/simcore/command/` | **Our side's chain of command and the information pipeline** (`simcore::command`): who is who and where, the means of signal, how a fact reaches the player's character (first person: nothing else does), the air war's news fed in; the people at their posts, the staff list and the communications diagram as papers (`people.hpp`, G8); our radio intercept service for the enemy's air radio: posts, linguists, continuity, the fast road and the day summary into the pipeline (`intercept.hpp`, `FactKind::Intercept`, B9); our aviation: the day's IFF codes and who holds them, the plan of cooperation, the notices of our flights and the crews' rule on them, the fighter regiments' duty and our GCI's picture (`own_air.hpp`, `own_flights.hpp`, `FactKind::OwnAirNotice`, B10); the army's air defence staff's watch on the enemy's air front by its signs (`air_front_watch.hpp`, `FactKind::AirFront`, track F's F2.5); our units' situation reports and orders on the ground war, the army's summary of them and the strikes our troops count (`ground_feed.hpp`, `FactKind::Situation`, F3.8); a post's situation map, the front only as its facts give it, each mark with its source and age, built from the net and the feed's records and never the truth, in `PostViewJson` and the session's debrief (`situation_map.hpp`, F5.1). See `docs/command/`. |
| `simcore/include/simcore/nav/` | **The route service** (`simcore::nav`, roadmap G1): mobility classes, one road graph derived from the map's data (the country's roads and the district's tracks), routes between anchors (places, positions, sites), overlays true and believed, the ground off the road cell by cell (`nav/ground.hpp`); the march plan and the column on it (`nav/march.hpp`, G2), movers at levels M0-M2 (`nav/movers.hpp`), the pipeline's carriers on the roads (`nav/carriers.hpp`), the movement table and exposure (`nav/movement.hpp`, G3), and the session's roads, movers and visual range (`nav/session.hpp`, a scenario's `"nav"`, G11). See `docs/campaign/11_BATTERY_LIFE_PROPOSAL.md` §5.1-5.3, 5.12. |
| `simcore/include/simcore/campaign/` | **The battery's life on the ground** (`simcore::campaign`, track G): the battery area and its places as anchors, position work as jobs (`battery_area.hpp`, G4); the missiles from the rear, the TZMs' runs and the commander's ledger (`stocks.hpp`, G5), a TZM's run in a session on the roads round the bridges down, ordered on the battery net (`TzmRun`, 17.4); the combat report from the post's records, the regiment's check and its trust in each unit (`report.hpp`, P9); the regiment's combat task to the battery (`battery_task.hpp`, 14.1) and the battery commander's plan for it, timed to its ready-by (`battery_plan.hpp`, 14.3); the regiment's tasking by its rules on what reached it (`regiment.hpp`, 14.2), and on the fronts (track F, F4.4: the covered division's withdrawal, its sector's priority and the sky's sharing there as they reached the regiment's posts through the pipeline, `RegimentWatch`, each a task or the sharing told on the battery net); the mission as one session with the enemy's air war on its clock, our radars, warning posts and road bridges following the war's damage to them (`mission_session.hpp`, 15.2, 17.3, 17.4); the player's two outcomes, assets kept and the enemy's freedom of action denied, ledgers from the truth for the debrief only (`outcomes.hpp`, 14.6); the director, waking a seat only on what reaches it and measuring the quiet between (`director.hpp`, 15.4); our air defence commanders' sector priorities (defend, the offence, economy) decided on the reports that reached their posts and ordered through the pipeline (`ad_strategy.hpp`, track F, F4.1), and their orders to our SAM units and radar companies to move, heard at the units' posts (`AdStrategy::MoveOrders`, F4.2), and our fighters shared to the sectors by the priorities the fighter regiment's post holds (`AirCampaign::FighterCoverAt`, F4.3); the game's campaign, the battery between its tasks, its save at the evening briefing and its resume (`battery_state.hpp`, `campaign_save.hpp`, track O's O1, `docs/campaign/12_ORDERS_MAPS_AND_THE_CAMPAIGN.md`); the summing up, the regiment's marks for the battery from its written record and the battery commander's for his crews (`grading.hpp`, O5), and the reveal, the record beside the truth (`reveal.hpp`). Rules from `data/campaign/`. |
| `simcore/include/simcore/scenery/` | **Ultra-basic models** (`simcore::scenery`): every aircraft, vehicle, site and building as a few primitives, from `data/scenery/basic_models.json`; drawn by Unreal's `FSimBasicModels`. See `docs/scenery/`. The munitions (`munitions.hpp`): every bomb, missile, rocket and round as a sourced shape, a body of revolution with fins, bands, retarders and motors, meshed at four LODs for `FSimMunitionModels`. The triangle mesh both use (`trimesh.hpp`); the map's trees, wood masses, houses, barns, flats, halls and bridges as meshes (`map_meshes.hpp`, R6); the map's dressing, where they go: the land cover raster the ground is coloured from, the trees planted in the woods (never above the sight lines' obstacle heights) and the woods' masses, a building's variant (`map_dressing.hpp`, rules in `data/scenery/map_dressing.json`); the crops standing on a day as obstacles to the sight line and as the blocks Unreal draws (`standing_crops.hpp`, heights in `ground_layers.json`); the register of third-party art that may replace them, with its licence rules (`asset_register.hpp`, `data/scenery/assets.json`, `docs/scenery/ASSETS.md`); the ground's textured layers by cover, crop and season and the mask the ground material reads (`ground_layers.hpp`, track T: `docs/scenery/TERRAIN_ROADMAP.md`). |
| `simcore/include/simcore/fx/` | **Weapons' effects for show** (`simcore::fx`): the presentation feed the runner fills (`events.hpp`, `ScenarioRunner::Fx()`: launches, bursts, releases, impacts, gun passes, aircraft down; nothing in the simulation reads it), sound that travels (`acoustics.hpp`: speed of sound, absorption, retarded time, Doppler, booms), blast and fireball scaling, missile, bomb, wreck and round paths, contrails. Drawn by Unreal's `USimFxSubsystem` and heard through `USimFxAudioSubsystem`. See `docs/fx/`. |
| `simcore/include/simcore/flights.hpp` | **Flights and packages in the session** (track B, B1): leader, element lead and wingmen in formation slots by faction and phase, orders with who gave them and the call's delay, succession, the package's nerve, the pilot's override (break, dive, jink, the ARM turn-away), steering each aircraft by its `AircraftDemand` (`aircraft.hpp`); the runner's `OrderFlight`, `RerouteFlight`, `Flight`, `FlightsOf`. A target with no flight is a flight of one and flies as before. See `docs/air_battle/02_FLIGHTS_AND_PILOTS.md` §2.5. |
| `simcore/include/simcore/air_war/` | **Enemy air command** (`simcore::airwar`): the other side's air staff as people, its intelligence picture, the planning cycle, abstract resolution, raids generated as scenarios and the mission bridge back; a package injected into a running session and the campaign run in step with it (`package_injector.hpp`, roadmap 15.3); the faction's jammers of our voice nets by FM 34-40-7's rule, put on the battery net with each package (`comms_jamming.hpp`, 16.2); the dynamic campaign testbed's endless random waves of every type (`test_waves.hpp`, a scenario's `"waves"`, `docs/DYNAMIC_CAMPAIGN_TEST.md`); the enemy's radio, every flight's and post's call a transmission in a session-level EM world with its turn on the net, discipline per faction and officer, and the hours warning's opsec draw (`air_radio.hpp`, a scenario's `"air_radio"`, track B's B9, `docs/air_battle/09_COMMS_AND_INTERCEPT.md`); what a pilot sees and hears (track B, B3): the eye's law, the ground law, each pilot's picture, the warning receivers' displays and the visible events the runner records from the simulation's own sources (`perception.hpp`, `perception_feed.hpp`, `docs/air_battle/03_PERCEPTION.md`); routes as flown, planned over the believed threats and the ground with corridors, gates, turn points and IPs on map features and a different way home (`route_planner.hpp`, track B2, `docs/air_battle/01_ROUTES.md`); command in the air (track B, B5): the faction's posts as people with authority by mission type and year, reports and requests as messages with their delays, the alert pools flying the planner's on-call share, diverts and hunters sent to a reported launch, packages flown time-stepped beside the campaign's clock, and a session's flights obeying only the orders a post may give (`c2.hpp`, `c2_def.hpp`, `package_control.hpp`, a faction's `"c2"`, `docs/air_battle/05_C2_AND_RETASKING.md`); targets of opportunity (track B, B6): a flight leader's chain on what his pilots see (seen, identified, authorised, able, worth it, act) by his faction's rules, his type's ease and his traits, attack passes and gun runs flown on the flights' override layer, claims into the enemy's records as claimed, and the same at the abstract level (`opportunity.hpp`, `opportunity_def.hpp`, `attack_pass.hpp`, `opportunity_session.hpp`, a faction's `"opportunity_rules"`, `docs/air_battle/06_OPPORTUNITY.md`); air combat (track B, B8): the abstract fight that replaced the resolver's flat fighter roll, our regiments' pair or four against the package's sweep, CAP and close escort and then its strikers, every shot through B7's chain (`air_fight.hpp`), and the live fight in a session, fighters that find, identify by the rules of engagement, are vectored by a GCI or an E-3A over B9's nets, lose control, commit and go home on joker and bingo (`air_fight_session.hpp`, `air_fight_def.hpp`, a scenario's `"air_fight"`, `docs/air_battle/07_AIR_TO_AIR.md`); each faction's hot phase (track B, B11): how its flights choose in the air, sourced values moved by their officer and pilot, the gates and the delays (`hot_phase.hpp`, `hot_phase_def.hpp`, a faction's `"hot_phase"`, `docs/air_battle/10_FACTIONS.md`); the fronts (track F): each theatre front's sectors and its line of contact, stations of offsets along the front's line that the campaign and the planner measure from (`front_line.hpp`, a front's `"sectors"`, F2.1), and what the enemy's air staff weighs by sector, the believed SAM cover over the next band against a pre-war baseline and its losses per low-level sortie (`air_front.hpp`, `air_front.mode`, F2.2), and its decision: each sector's air front moved on them by the faction's `"air_front"` block and its chief's traits, journalled, saved as `air_front_mode` (`DecideAirFront`, F2.3; `fronts_bench --air-front`, `docs/fronts/`), read by the planner's depths, the routes' let-down and holding areas and C2's BAI area (`AirFrontView`, F2.4). See `docs/air_war/`. |
| `simcore/include/simcore/ground_war/` | **The ground war** (`simcore::groundwar`, track F, F3): its data and loaders, the enemy's ground forces and plan per faction, our deployment per adversary, every point a place of the map (F1) and every stretch a run of the theatre's sectors (F2.1), the tables with their sources (`ground_data.hpp`, F3.1); a unit's weighted strength, power and effectiveness (`units.hpp`) and the sector's combat as pure tables, FM 101-10-1's losses at 3:1, HERO's advance, Dupuy's factors, a river that holds (`combat.hpp`, F3.2); the war's clock at U0, both sides' formations stepped with the campaign's hour under `ground.mode` 1 on the nation (an event queue, only attacking axes resolved, quiet ones in closed form), moving the line of contact's stations so the air war's distances follow (`ground_war.hpp`, F3.3; `fronts_bench --ground`); the commanders who decide it, people from each side's pool deciding at FM 100-2-1's times or on an event: the enemy's echelons to the axis that moves, stalled axes stopped, our security zone line by line on the division's order, no withdrawal without an order, counterattacks to the border, retreat as a unit or dispersed, the rebels' raids by night, each decision in the journal (`commanders.hpp`, F3.4; `fronts_bench --ground --log`); each side's picture the commanders decide on, its own units by their reports and the other's with an age and an error (contact, the army's intelligence; the enemy's air sightings from its `IntelPicture` and its ground reconnaissance), every report an event, and the enemy's picture's crisis into the air front (`picture.hpp`, F3.5); U1 in the player's battery's sector and either side, a formation's regiments as actors with their shares of its strength, stations, cohesion and commanders, reporting, asking and relieved by the second echelon, up at once and down 6 h after, the same war as U0; marches asked of the route service between anchors once per order, cached by the anchors and the overlay's version, bridges the air war has down cutting their crossings (`ground_war.hpp`, F3.6; `fronts_bench --ground --player-sector battery`); the air war following the units, the theatre's troops objects tied to our formations (their place and working share the unit's, the enemy's strikes on them off its strength and cohesion, the supply lines ending where they are and their stocks as its supply), our objects behind the enemy's line overrun and out of both sides' targets, the relocation rule on the line of contact, NATO's FSCL by sector in C2's labels (`TroopsTie`, `AirCampaign::GroundAir()`, F3.7). See `docs/fronts/03_GROUND_WAR.md`. |
| `simcore/tests/` | Dependency-free unit tests (`SC_TEST`, `SC_EXPECT_NEAR`). |
| `simcore/examples/` | `engagement_demo`: one radar vs one target, writes a Tacview `.acmi`. |
| `prototype/` | Pure-Python mirror of simcore for fast experiments (runs on the Mac too). |
| `unreal/SAM3D/` | UE5 C++ project. Includes simcore through `SimCoreIncludes.h` only. |
| `data/systems/` | Per-system parameters. **Every value needs a source.** `pu12m_radios.json`: the PU-12M's R-111 and R-407 as sets (`simcore/radio_sets.hpp`). |
| `data/procedures/` | Per-system consoles: controls, subsystems, procedures (loaded by `console_data.hpp`). Same sourcing rules. |
| `data/scenarios/` | Scenarios: unit, crew, targets, triggers (loaded by `scenario.hpp`, played by `scenario_runner.hpp`). A scenario's origin, `"date"`, `"utc_offset_h"` and `"clock_start"` are its sky clock: one sun the whole session's light is read from (`simcore/light.hpp`, `docs/LIGHT.md`, R7); the missions menu's time of day moves its start hour (`missions.json` `"time"`); the night sky, the moon and the stars are drawn from the same clock (`docs/LIGHT.md` section 8, `data/scenery/night_sky.json`). |
| `data/cabins/` | 3D cabin layouts: stations, panels, control and lamp positions, the floor a crewman walks on up from his seat (`walk`), the display each hand wheel is worked against (`watch`) (loaded by `cabin.hpp`). Presentation data; lamps need sources. |
| `data/vehicles/` | Each vehicle as a body to climb (`simcore/crew_mobility.hpp`): where each seat stands up, the hatches (and when the drill keeps them shut), the roof and its keep-outs, the ways down by the wheels, the places round it and the jobs done there, the line-up for К машине. Cited like `data/systems/`. See `docs/crew/13_OUT_OF_THE_VEHICLE.md`. `mobility.json`: each kind of mover's speeds for the route service (`simcore/nav/`). `osa_ak_systems.json`: the vehicle's own systems, the engine and drive, the electrics, the lights, the cabin's climate and fire (`simcore/vehicle_systems.hpp`, roadmap C1-C3, C7, C8; `docs/research/OSA_VEHICLE_SYSTEMS_2026-11.md`). |
| `data/gameplay/` | Game-balance numbers for the gameplay engagement model (`engagement.hpp`). Not system data. `visual_range.json`: how far the player's character sees a vehicle by day, dusk and night (`nav/session.hpp`); `after_action.json`: the combat report from the records and the regiment's check (`campaign/report.hpp`); `damage.json` and `aaa.json`: damage states by chance and the guns' fire by range (`damage.hpp`, `aaa.hpp`, `docs/DAMAGE.md`, track R); `light.json`: the sun's thresholds for day, dawn and dusk, night, the TV's daylight and its twilight, the battery's dark and the moon's share of the night (`light.hpp`, `docs/LIGHT.md`, R7, S8); `clutter.json`: the far ground's towns' clutter heights for the line of sight (`terrain_map.hpp`, ITU-R P.1812, R6); `perception.json`: the pilot's eye (NWC TP 5709), the ground law (NWC TP 6005), the launch's signs and the memory of a picture (`air_war/perception.hpp`, track B, B3); `reactions.json`: the enemy pilots' reactions under fire by skill tier and faction profile (`simcore/reactions.hpp`; the chain from cue to call, manoeuvre, chaff and flares, jettison and the flight's decision is `simcore/reaction_chain.hpp`, B4, `docs/air_battle/04_REACTIONS.md`); `ground_war.json`: the ground war's tables, weights by type, posture and ground factors, FM 101-10-1's losses, HERO's advance, crossings, decision times, each side's picture's report delays and spreads, the troops objects' depth out of the line and the stocks that are a unit's full supply, each cited or labelled a game value (`simcore/ground_war/`, F3.1, F3.5, F3.7); `osa_ak_faults.json`: the faults that come about by themselves, their clocks, instruments and repairs (`faults.hpp`, `docs/FAULTS.md`). |
| `data/campaign/` | The battery area's layout rules (`battery_area.json`) and the missiles' logistics (`logistics.json`), cited like `data/systems/` (`simcore/campaign/`); the battery commander's sequence on a task (`battery_plan.json`), the regiment's tasks (`tasks/`, named by a scenario's `"task"`) and its tasking rules (`tasking.json`, the fronts' triggers F4.4); our ground deployment per adversary on its front's sectors, its doctrine and commanders (`ground_defence.json`, `simcore/ground_war/`, F3.1; the regiments' equipment is in `data/command/oob_pannonia.json`); our air defence commanders, their traits and rhythm and the sector priority table (`ad_strategy.json`, F4.1), and the units' move norms by class (its `"moves"`, F4.2: `simcore/air_war/unit_moves.hpp`, `AirCampaign::MoveUnit`: packed, on the roads, set up, off the air meanwhile, lost if overrun first), and the fighters' cover by sector (its `"fighters"`, F4.3); the game's campaigns, one per enemy, and the mission each opens with (`campaigns.json`, O1). |
| `data/command/` | Command posts (PU-12M plotting board): cited like `data/systems/`; loaded by `pu12.hpp`, named by a scenario's `command_post`. Also our side's chain of command, its places and the means of signal (`chain_pannonia.json`, `places_pannonia.json`, `signal_means.json`; `simcore/command/`), and the talk tables ПТ-1/ПТ-2 (`talk_tables.json`, `simcore/talk_tables.hpp`); the battery's orders carried by a means (`battery_orders.json`, `simcore/command/battery_orders.hpp`); our radio intercept service (`intercept.json`: its posts, linguists by tier, the liaison's delay, the enemy's listeners; `simcore/command/intercept.hpp`); our aviation's rules and the Kremniy-2M's codes (`own_air.json`, `iff_codes.json`; `simcore/command/own_air.hpp`, B10), the sky's sharing by a sector's priority (its `"sky_by_sector"`, F4.3). |
| `data/crew/` | The crew: seats, orders, callouts (Russian and English), tasks, world-fact rules (`<system>_crew.json`), skill tiers (`skill_levels.json`), the crewman's body (`body.json`), his pace and his voice's carry out of doors (`walking.json`), the crew's voices (`voices.json`) and the voice each seat's lines are recorded in (`recorded_voices.json`, read by `tools/voice_lines.py`); the crewman's hand torch at night (`torch.json`, `simcore/crew_torch.hpp`, `docs/crew/17_TORCH.md`). See `docs/crew/`. |
| `data/air_war/` | The enemy air command: the fictional theatre, the four adversaries (rebels, neutral neighbour, Warsaw Pact, NATO) with doctrine, intelligence, politics, aircraft, squadrons and officers, and the quirk catalogue. Balance numbers in `data/gameplay/air_war.json`. The air battle's air-to-air weapons, guns, fits, doctrine and the chain of chances' numbers are `air_combat.json`, its airborne sensors `sensors.json` (track B, B7; `simcore/air_war/air_combat*.hpp`; fighter radars in `data/em/fighter_radars_1985.json`); the warning receivers' displays are `sensors.json`'s `rwr_sets` (B3); chaff, flares and drop tanks by type and year are `countermeasures.json` (B4); the air battle's game values and our fighter regiments as the abstract fight sees them are `air_combat.json`'s `fight` and `ours` (B8). Each faction's ground war is `ground_<faction>.json`: its order of battle, commanders, doctrine and plan (track F, F3.1; `simcore/ground_war/`). |
| `data/tutorials/` | The lessons (`simcore/tutorial.hpp`): a first lesson and one per seat of the Osa and of the PU-12M, each step one action on a lit control, shown over a mission named in `missions.json` (`"tutorial"`). See `docs/TUTORIALS.md`. |
| `data/scenery/` | Presentation data: the ultra-basic models of every asset (`basic_models.json`: archetype, size, colour per type; the air war's aircraft ids). Placeholders until real models exist. `munitions.json`: every munition's shape, motor, smoke and charge, cited like `data/systems/`. `map_dressing.json`: the rules of the map's dressing (tree spacing, rows, species, field parcels, crops, cover colours), game values. `recipes/`: the land's recipes, one per land type (roadmap L2, `simcore/scenery/recipes.hpp`): bands across a parcel and scatter processes with their targets; the clutter ring places its kinds (`clutter.json`) by them; `plots.json`: the test plots the look is perfected on (`tools/plot_lab.py`). `assets.json`: the register of third-party art (origin, author, licence, redistributable), empty: every part procedural; `ground_layers.json` and `textures.json`: the ground's layers and their CC0 textures, fetched per machine by `tools/fetch_textures.py` into `art/thirdparty/` (ignored) and made into the ground material by `tools/ue_build_ground_material.py`; files that may not be redistributed live in `unreal/SAM3D/Content/ThirdParty/`, ignored (`tools/check_assets.py`). |
| `data/fx/` | Effect and sound parameters (`effects.json`, `sounds.json`): game values for the weapons' effects, sound levels with their sources. Textures and sounds in `art/fx/`, generated by `tools/fx_textures.py` and `tools/fx_sounds.py`. |
| `data/maps/` | Generated maps (`simcore/terrain_map.hpp`): ground, rivers, roads, towns, woods, military sites, ground out to 150 km. `kesmark_range.json` is the 40 km test map, with two detail areas (battery 21's and the capital's, finer ground levels, R6); the wars' districts (`kesmark_rava_dam.json`, `kesmark_dombas.json`, `kesmark_south.json`, track O, O6) extend it with one area each. See `docs/TEST_RANGE.md`. `pannonia.json` is **the whole country** (`simcore/country_map.hpp`, `docs/COUNTRY_MAP.md`): ground at 1 km, borders, regions, rivers, and roads, railways and pipelines as networks with bridges that can be cut; the Kesmark range is a district of it and must keep agreeing (`tests/test_country_map.cpp`). It is the only source of truth for where things are (track F, F1): its settlements, landmarks and `sites` are places by id, and the theatres' objects, prepared positions and fronts' points (lines and entries among them) and our chain's places name one (`"at"`, the file's `"place_map"`) and stand at its point; move a site and everything anchored to it moves (`docs/fronts/F1_ANCHORS_AS_BUILT.md`). |
| `data/weather/` | Weather presets a scenario names (`"weather"`): winds, cloud layers, the air (`simcore/weather.hpp`). |
| `data/em/` | EM libraries: radars, receivers, jammers, radios, threat libraries. Real systems cite every value (`"provenance": "per_value"`); `generic.json` is placeholder. `air_radios_1985.json`: the air battle's radio sets and our comms intercept receivers (B9). |
| `docs/` | Plan, roadmap, architecture, sources (with tiers), research (`docs/research/`), briefing, dev setup, reverse-engineering notes. |
| `docs/campaign/` | **The battery's war** (planned, roadmap phases 13-21): the enemy's war aims and target picking, what we defend and why, how a battery mission starts (the regiment's order, the battery commander's sequence and working map), what is attacked, defended, ambushed, jammed and reconnoitred around the battery and why, the systems that run it as one continuous mission, the crew as people, the battery's day between fights, the enemy's reach, doctrine by opponent, and command under strain. Start at its README. |
| `docs/air_battle/` | **The air battle** (planned, roadmap track B): the war in the air while it is fought, bounded to 1985: routes as flown, flights and pilots, what a pilot sees and hears, reactions under fire, command and retasking in the air, targets of opportunity, air combat, our fighters and the battery, the enemy's radio and our intercept, each faction in the air. Start at its README. |
| `docs/crew/` | **Crew and teamwork reference** (the design pillars below): roles and knowledge, interdependence, behaviour paths, commands and callouts, skill, the drill master, commander mode, training. `generated/` is written by `tools/crew_map.py`. |
| `reference/` | Git-ignored. Original SAM Sim files, manuals, Ghidra project. |
| `tools/` | Setup and verify scripts for the PC (PowerShell) and Mac (bash); `panel_sheet.py` draws the cabin layout as a page; `button_map.py` draws every control's flow to subsystems, lamps and launch. |

## 5. Commands

```bash
# simcore: build + test (any OS; on Windows run from a "Developer PowerShell for VS 2022")
cmake -S simcore -B simcore/build -DCMAKE_BUILD_TYPE=Release
cmake --build simcore/build --config Release
ctest --test-dir simcore/build -C Release --output-on-failure
./simcore/build/engagement_demo out/demo.acmi     # Windows: simcore\build\Release\engagement_demo.exe
./simcore/build/procedure_demo                    # Osa console session + debrief (run from the repo root)
./simcore/build/scenario_demo                     # play data/scenarios/osa_practice.json, print the debrief, write .acmi
./simcore/build/battery_link_demo                 # the Osa and the PU-12M in one battery (battery_link_practice.json): both debriefs
./simcore/build/mission_demo --war warsaw_pact 1 1  # the bridges mission (the regiment's task) with the Pact's air war live on its clock
./simcore/build/em_demo data out/em_demo.json out/em_demo.acmi   # EM layer MVP: timeline + 11 checks
./simcore/build/air_war_demo nato 5 data out/air_war 1          # enemy air command: a campaign, its raids played as scenarios, the journal
python tools/air_war_view.py out/air_war/air_war_nato.json       # that campaign as a page: the enemy's mind beside what our side learned
./simcore/build/air_war_balance data 20 7                         # every adversary over 20 seeds and two battery postures (docs/air_war/09_BALANCE.md)
./simcore/build/air_war_balance --theatre theatre_pannonia_nation.json data 10 7   # the same on the whole nation (N4); the demo takes --theatre too
./simcore/build/air_war_bench data 400            # weapons, attacks and losses against history (docs/air_war/09_BALANCE.md section 9)
./simcore/build/fronts_bench data --air-front     # track F's cost: the air front's measure and decision by sector against its 1 ms budget (docs/fronts/README.md, Efficiency)
./simcore/build/fronts_bench data --ground --gate  # the ground war's cost by part against 20 ms a campaign day; exits 2 over budget (docs/fronts/03_GROUND_WAR.md)
./simcore/build/fronts_bench data --ground --player-sector battery --gate  # and U1's extra cost in the player's sector against 15 ms, the route service's asks and hits (F3.6)
./simcore/build/air_battle_bench data [--testbed 600]  # 100 aircraft near at A2, far at A2 and A1: ms a step by part (docs/air_battle/02 section 5.4)
./simcore/build/air_combat_bench data [seeds]       # the live air fight in a small world: B8's beside S3's, the far fight off and on (docs/air_battle/07 section 9)
./simcore/build/air_battle_bench data --compare 600    # the testbed with the levels off, off again and on: where the outcomes part
./simcore/build/air_battle_bench data --compare 3600 --seeds 3 --first 1   # the testbed's hour over seeds, levels off and on side by side
./simcore/build/air_battle_bench data --trace 900 [--who id]   # the testbed off and on in lockstep: where each aircraft's place, receiver, picture or stress first part
./simcore/build/em_bench data 500 60 24           # EM scaling benchmark (aircraft, SAM radars, ESM sites)
./simcore/build/own_air_balance data 20            # our fighters and friendly fire by notices and codes (docs/air_battle/08_OUR_FIGHTERS.md)

# Play the game (docs/PLAYING.md): the missions menu, or straight into the first lesson or a seat's lesson
.\tools\play.ps1 [-Tutorial | -Lesson senior_operator] [-Build]
.\tools\play_latest.ps1 [-Tutorial | -Lesson ...] [-NoUpdate]   # the newest commit from its own copy (a separate play checkout)
.\tools\link_art.ps1 [-Worktree <path> | -All]   # the git-ignored third-party art, one shared copy outside the repo linked in (docs/scenery/ASSETS.md)

# Python prototype and tools
python -m pytest prototype tools -q
python prototype/scripts/run_demo.py out/demo_py.acmi
python tools/panel_sheet.py                       # draw the cabin panels flat: out/panel_sheets/osa_ak.html
python tools/check_citations.py                   # every data source registered in docs/SOURCES.md, none tier 5
python tools/button_map.py [pu12m]                # every control's state and what's not built: out/button_map/<system>.html, the list docs/generated/<system>_controls.md
python tools/crew_map.py                          # every crew action and how it connects: docs/crew/generated/osa_ak_action_map.md
python tools/build_osa_interior.py                # rebuild every Osa interior mesh, then the whole interior as one model: out/osa_interior/
out/voice_gen/.venv/Scripts/python -I tools/voice_lines.py   # record the fixed English lines: art/crew_voices/en/<seat>/ (docs/crew/10 section 4)
python tools/pu12m_cabin.py                       # write data/cabins/pu12m.json from the PU-12M interior's trace (after build_pu12m_interior.py)
./simcore/build/crew_balance data 10              # every crew scenario at every skill tier over 10 seeds (docs/crew/11_*)
./simcore/build/helper_coverage data docs/crew/generated/helper_coverage.md   # every mission from every seat following the helper vs the NPC crew
./simcore/build/helper_coverage data - 900 osa_crew_practice:operator --trace --debrief   # one seat: every move, refusal and duty
./simcore/build/crew_pose_dump data out/crew_poses.json [pu12m]   # the crew's bodies posed; draw them: tools/blender/render_crew_poses.py
blender --background --python tools/blender/pu12m_interior_check.py -- --poses out/crew_poses_pu12m.json   # PU-12M interior: what intersects
python tools/em_view.py                           # EM overlays in a browser from em_demo's JSON: out/em_view.html
./simcore/build/map_dump data maps/kesmark_range.json out/kesmark_range_map.json   # the test map's layout (or --height e_km n_km)
python tools/map_view.py out/kesmark_range_map.json --png                          # the test map from above: out/map_view/
python tools/fetch_textures.py --sizes            # the ground's CC0 textures: what a fetch would download (fetch only with the owner's say-so)
<UE>/Engine/Binaries/Win64/UnrealEditor-Cmd.exe <repo>/unreal/SAM3D/SAM3D.uproject -run=pythonscript -script="<repo>/tools/ue_build_ground_material.py" -unattended -nullrhi   # the ground material (absolute paths, from PowerShell)
./simcore/build/country_dump data maps/pannonia.json out/pannonia_map.json         # the whole country (or --route road e1 n1 e2 n2 [cut bridges], --height e n)
./simcore/build/nav_check data 200                # the route service: anchors off the road net listed, the graph and 200 routes timed
./simcore/build/ground_check data 3600            # nothing under the map (R5): the testbed's hour and every map mission, anything under the ground listed
python tools/ue_ground_check.py                   # the same in the game (-SimGroundCheck): every drawn actor against the drawn ground, from the logs
python tools/terrain_views.py run --label t1                            # the terrain's check views V1-V10 (data/scenery/views.json) rendered, with costs and photo links: out/views/t1/index.html
python tools/map_view.py out/pannonia_map.json --png                              # the country with the theatre's objects and fronts
python tools/photo_trace.py rectify tools/traces/r123m_front.json PHOTO   # flatten a reference photo to mm (docs/MODELLING_FROM_PHOTOS.md)
python -X utf8 tools/recon/holistic_diff.py all   # Osa interior: model against every photo by depth; findings, poses, surfaces, score (needs the depth environment; docs/OSA_INTERIOR_HOLISTIC.md section 32)
python -X utf8 tools/recon/holistic_diff.py measure g096-a --poly .38,.42,.65,.42,.65,.74,.38,.74   # a region of a registered photo in metres
blender --background --python tools/blender/build_pu12m_radios.py         # the R-111 and R-407 meshes (check_pu12m_radios.py proves them)

# Everything at once
./tools/verify.sh          # Mac/Linux
.\tools\verify.ps1         # Windows
```

Unreal: open `unreal/SAM3D/SAM3D.uproject` (see `unreal/README.md`). With the editor open Claude reaches it through
Epic's Unreal MCP, following "Working in the live editor" in `unreal/README.md` (commit first, one system per request,
check after every batch, never place the map by hand); without it, commandlets and offscreen `-SimMapShots` renders.
After changing Unreal C++, ask the user to build (or run UnrealBuildTool from the command line if the engine path is known).

## 6. Architecture in one paragraph

**simcore is the game; Unreal is the presentation.** Everything that decides an outcome (detection, tracking,
procedure correctness, crew actions, hits) lives in simcore, which is deterministic and runs without Unreal.
`USimWorldSubsystem::Tick` steps the scenario at a fixed rate; never step simcore from actor ticks. simcore uses ENU
metres (x=E, y=N, z=U); Unreal converts only through the subsystem (via the Cesium georeference when present). The
player's cabin clicks and NPC `CrewMember`s act on the **same** `simcore::ControlPanel`; the player's moves go through
a `ProcedureTracker` so the debrief records early and out-of-order actions.

## 7. Hard rules (from AGENTS.md — do not break)

- simcore: header-only C++17, standard library only, no exceptions/RTTI, no macro-clashing identifiers, SI units with
  suffixes, warnings are errors, every behaviour gets a test, keep `prototype/` in sync where both implement a model.
- Data: **public and declassified sources only**, cited with id, tier and confidence (`docs/SOURCES.md`); code and
  tests use labelled placeholder numbers. **Never commit SAM Simulator's art, sounds, data or `sam.exe`.**
- Unreal: Epic coding standard; game logic in simcore.

## 8. Status

| Phase | State |
|---|---|
| 0–3 | Done: Windows build, consoles and procedures from data, crew orders, debrief, scenarios, gameplay-level engagement model |
| 4 Unreal bring-up | Done except Chaos Vehicles (needs a real mesh), the real model, the performance check |
| 5 3D cabin | Done: layout data, controls, lamps (glowing), instruments (search scope, range indicator, TV with a black-and-white scene capture, βс/εс dials, ДЦ voltmeter), hands-free tour, scripted checks. The practice shoot runs end to end in Unreal: lock at ~28 km, launch at 235 s, **hit** at 257 s (seed 4) |
| Research review | Done (PR #8): research file, briefing, re-plan; the user's video transcript analysed (Korovin's «Техника и вооружение» series added as a tier-1 source) |
| **6 Accuracy pass** | **6.1 done** (branch `feature/five-man-crew`): five seats, one seat per procedure, aiming split per wheel, red start-position dots. Next: 6.2 |

### The enemy air command (18 October 2026)

Roadmap phase 11 (`docs/air_war/`): the other side's air war in simcore. Four adversaries as data (rebels, a neutral
neighbour, the Warsaw Pact, NATO), staffs of officers with traits, skills, quirks, memory and careers, an intelligence
picture with latency, ageing and deception, a planner that explains itself, abstract resolution, and raids through the
battery's sector generated as scenarios the runner plays (`air_war_demo`; seven samples in the missions menu). Next: the
Unreal campaign screen (A10), the ARM drill with the EM track (A11), a balance pass (A12). Shared-tree note: built
alongside the EM session's E1-E6 work; nothing in the runner or the EM layer was changed for it.

### The test range (18 October 2026)

Roadmap 10.4 (`docs/TEST_RANGE.md`): `data/maps/kesmark_range.json` built by `simcore/terrain_map.hpp` (40 by 40 km of
the Kesmark district, ground out to 150 km; boxes only), `data/weather/presets.json` and `simcore/weather.hpp` (winds
that carry the aircraft, cloud that blinds the TV), `simcore/solar.hpp`. Scenarios opt in with `"terrain": {"type":
"map"}` and `"weather"`; `kesmark_range_test.json` plays on it. Unreal: `ASimMapActor`, `ASimSkyWeatherActor`, the level
`/Game/Maps/KesmarkRange` (`tools/ue_build_kesmark_range.py`), `-SimMapShots` for a scripted look. Built alongside the
air war session's basic models (`simcore/scenery/`), which draw the aircraft and vehicles on it.

### The trainer's instructor (18 October 2026)

Roadmap 10.3: the 9Ф632 trainer's instructor seat (`flak11`, ePap). `simcore/instructor.hpp` and
`ScenarioRunner::Instruct` / `InstructorEnter` / `InstructorPicture`: he takes up to two targets and turns them, sends
them up or down, sets their speed, makes them jink, switches their pods, lets them go back to their routes, and enters
new targets. Scripted with the trigger action `"instructor"` (`osa_trainer.json`); in Unreal the instructor panel (F9).
Tests `test_instructor.cpp` (6) and `SAM3D.Instructor.Panel`. Built in a separate worktree (`../SAM3D-p10`) while the
enemy-air-command session builds in the main one.

### Ranges and history (18 October 2026)

Roadmap 10.1-10.2: six scenarios in the missions menu's "Ranges and history" group (`data/scenarios/README.md`): range
days at Ashuluk, Ustka (the two-missile salvo, `doctrine.salvo`) and Kapustin Yar, and the Bekaa (24 July 1982), Angola
(the Pavlov memoir: dug in, night, a Puma in a canyon) and Cuito Cuanavale (20 February 1988). Events from the sources,
profiles placeholders; `test_ranges_history.cpp` plays each. Playing them showed six faults in the shared models, fixed:
a target circled a waypoint inside its turn circle for ever (`aircraft.hpp`, mirrored in the prototype); terrain-following
pull-ups jumped the vertical speed, read as 100+ deg/s manoeuvres by the outcome (`target_behaviour.hpp`: 15 m/s2); a high
target's search track lost its name in the 19-degree beam III (`em_link.hpp`); a manoeuvring target's split track and a
kill's last blip showed as new echoes; НЛЦ lit for a target hidden behind the ground and was called at every flicker.

## 9. The research review (2 Oct 2026) and what it changed

The user asked for a step back: read everything on SAM Simulator and research the real Osa, preferring documents
from operator countries. Main findings (detail and sources in `docs/research/OSA_RESEARCH_2026-10.md`):

- **Crew of five** (commander, deputy commander, senior operator, operator, driver); SAM3D has four seats.
- **Target designation came mostly from the battery's PU-12 by voice** (azimuth, range); SAM3D has no PU-12 yet.
- **Real timings are minutes:** cold switch-on 3.8 min + function check 3.0 min; march-to-combat ≤ 4 min; reaction
  26–40 s. SAM3D powers up in about a minute.
- **Missiles:** six in containers, automatic selection outer first, two channels, ≥ 4 s apart; guidance lamps per
  channel (СХОД → ЗАХВАТ → СР.Л → УЗКИЙ ЛУЧ → К3). SAM3D has no missile load and maps ЗАХВАТ/ВКЛ ВЫС wrongly.
- **TV tracking is manual**, search radar beams matter, the vehicle must be oriented (SAM3D assumes the hull faces
  north).

Consequences: the roadmap was re-sequenced (phase 6 accuracy pass, phase 7 battery and PU-12, phase 8 crew and
mission, then threats and scenarios); the validation set is now Osa events; `docs/SOURCES.md` has source tiers and
Western "facts and stats" pages are no longer used for decisions. On the same day the user supplied a YouTube documentary transcript; it retells V. Korovin's «Техника и вооружение»
series (2010, now a tier-1 source) and adds unverified battery tactics (research file §12, briefing §6). **On 2 Oct
the user adopted every recommendation in `docs/BRIEFING_2026-10.md` §5**: five-man crew now, real timings with time
compression, manual TV tracking for the player, hit chances calibrated to the published ranges, Osa-AK first, Osa
scenarios. Phase 6 can start.

## 10. SAM Simulator, in short

- Seven systems; `.dat` files are images and sounds; logic in `sam.exe` (VB6 native). Its Osa starts deployed, has
  three operator panels plus the PU-12 plotting board, a TV sight, ARMs, jamming, night. "Realistic to the switch";
  "no points are given, as in reality"; a situation ends when you switch the system off.
- The SimHQ development thread (2013–2017, archived) is a primary source: the creator worked with a Greek Osa officer
  ("ePap") who answered as an operator.
- **Ask the creator** for the VB6 source or notes, written art permission, the source conflicts (research §10) and
  his operator contacts. Reverse-engineering is a fallback, only with his OK (`docs/REVERSE_ENGINEERING.md`).

## 11. Physics depth (resolved)

Outcomes come from game-balance numbers (`data/gameplay/`), not weapon physics: phase 3 option 1 (`e5271e7`). The
research adds published single-shot kill-probability ranges to calibrate against (roadmap 6.7). Detailed weapon
physics stays unscheduled.

## 12. Model plan the user set

| Work | Model |
|---|---|
| Architecture, sim-core maths, validation, hardest bugs | Claude Fable 5.1 or Opus 5.5 |
| Reading decompiler output, research synthesis, big refactors | Claude Opus 5.5 |
| Everyday Unreal C++/Blueprints, UI, crew AI, tests | Claude Sonnet 5.5 |
| Bulk data entry, log triage, quick lookups | Claude Haiku 4.5 |

## 13. Next steps

1. **User:** review and send `docs/outreach/creator_message_draft.md`; name the video (title/channel) so
   `video_osa` can be cited properly; acquire the BSU textbook / GDR handbooks if possible.
2. **Phase 6.0 and 6.1: done** (6.1 in PR #10; 6.0 across PRs #12–#16, closed out in `docs/research/OSA_CONSOLE_MAP_2026-10.md` §13 on
   8 Oct 2026). Left open and handed on: a person with both mouse buttons at NAMFI (ЗРП toggle, lock graphics with a target
   in play), the creator's answers (`docs/outreach/creator_message_draft.md` §4), and labels on PU-303 / OO96-9M / OO05-8M,
   which need sharper photographs. **Next: 6.2.**
3. Then 6.2–6.8 in order, each its own PR with tests and a scripted Unreal check where it shows.
4. Creator message: drafted (`docs/outreach/creator_message_draft.md`); send is the user's.

## 14. Working conventions with this user

- PRs on branches for review, not pushes to `main`; stacked PRs are fine.
- Commit/PR attribution: follow the session's instructions; the repo's `AGENTS.md` (and `CLAUDE.md` for Claude) take precedence.
- C++ and Python kept matching, with tests, for any model both implement.
- Prefers Claude to test in Unreal itself (scripts, screenshots) and to explain findings plainly.

## 15. State at the end of the last session (3 Oct 2026, running-game checks)

- **Open PRs, stacked:** #9 `docs/osa-console-map` → #11 `tools/panel-sheet` → #12 `docs/eyes-on-pass` (docs only:
  map, `docs/re/osa.md`, `SOURCES.md`, creator draft; this session added the running-game results to it). #10
  `feature/five-man-crew` (6.1) is separate, from `main`. Merge in that order; retarget the next PR to `main` before
  deleting a merged base branch.
- Work happens in a separate worktree, `../SAM3D-eyeson`, so the main checkout (on
  `feature/five-man-crew` with the editor's uncommitted `DefaultEngine.ini` lines) is not touched. Remove the
  worktree with `git worktree remove ../SAM3D-eyeson` once #12 is merged.
- **Playing SAM Simulator from a session:** it is installed locally, outside the repo, and
  can be driven with desktop control (grant "SAM Simulator"). Hints: the game needs keyboard focus (click an empty
  part of the board before pressing Z / X / C); hold push-buttons about 0.4 s; wheels need a drag that starts on the
  wheel. Escape at the end of a session left the game stuck on a map, so close the process instead. For exact
  states, capture each console form with `PrintWindow` (the forms are `ThunderRT6FormDC` windows, drawn at 1.25× on
  screen) and template-match the sprites in `reference/samsim/osa_view/` with OpenCV (installed into the session
  scratchpad, not the system). `PrintWindow` returns a stale picture of the search scope, so read scopes from live
  screenshots.
- No target was captured. Ashuluk's drone never showed on the scope; Ustka's P-15 and NAMFI's Iris drone did. At
  NAMFI the session got the azimuth line on the drone, ЦУ, the tracking transmitter on and the target spike into the
  range gate, but no capture. The desktop-control tools can't hold the right mouse button (fast slew only turns
  anticlockwise, no coarse range wheel) and the wheels barely move with synthetic drags. To see echoes, capture the
  scope region ~25 times over one turn and take the per-pixel maximum (`burst.ps1` / `maxc.py` style, in the scratchpad).
- A player's video of a full engagement: `video_samsim_osa` (`docs/SOURCES.md`). In a browser pane, YouTube frames
  can be drawn from the `<video>` element into a canvas for crops; the embed player is blocked.
- Data step part 1 is PR #13 (`feature/console-accuracy`, worktree `../SAM3D-console`, stacked on #10): simcore
  tests pass (90); its Unreal changes (red-dot call renamed, power hotkeys to the driver) still need a build.
  Merge order: #9 → #11 → #12, and #10 → #13.
- Approach note: playing SAM Simulator by desktop control is slow and limited by input; the game is tier 3. Prefer
  the data step, the creator's answers and the NVA documents; use the game only for specific questions.
- Earlier state still holds: decisions in briefing §5 adopted; CI was green on PRs #1–#8 before merging.

Early-warning/command sources (E4, roadmap 7.8): `simcore/c2_sources.hpp`, `data/command/c2_sources.json`, `docs/research/EM_C2_SOURCES_2026-10.md`. PU-12 is the main source; the crew can switch (`RequestC2Source`) and an NPC commander falls back on silence.

## 0. The crew pillars (read first)

**Crew and teamwork (the project owner's design pillars, 16 Oct 2026; `docs/crew/README.md`).** Teamwork with NPC
crewmates is paramount. The game has two halves: *in the crew*, the player is one member of the team, learning the
drill and how to operate each seat; *in command*, the player gives the orders, first for the single Osa, then for the
battery. Every NPC works with every other; every action and command is mapped and interconnected (the generated action
map), with behaviour paths, callouts and commands for every environment and outcome. NPC skill levels come from player
progression and quests and affect reaction, speed and accuracy everywhere. An ideal progression of events, the drill
master's perfect performance, is the reference for the training overlay, like a chess engine that always knows the
best move. One crewmate's action depends on others' knowledge and actions (someone must know where the target is,
someone must have driven within reach), and that interdependence is mapped.

## 16. State on 16 October 2026 (phase 9 done in simcore)

Sections 8, 13 and 15 above describe early October. Since then (all as stacked PRs, newest last): the accuracy pass
(phase 6), the EM track to E10 (multiplayer knowledge, client scopes from the knowledge stream), the battery and PU-12
work of phase 7 (7.1-7.8 in simcore, 7.7 in Unreal; drills, TZM and fuel-truck runs; placeholder models of the TZM,
the ATZ and the PU-12M; the PU-12M plan in `docs/PU12_DEVELOPMENT.md`), and now phase 9, threats:

- **Jamming in the engagement (9.1):** the tracking radar follows a noise jammer in angle (`docs/EM_ARCHITECTURE.md`
  §31), the range comes by hand from the search scope or the PU-12, ПОМЕХА fires by method Н, a missile with no range
  and ПОМЕХА off is never fused, and the firing zone has its crossing parameter. Drill `fire_at_jammer`.
- **EMCON TV engagement as a mission (9.2):** `data/scenarios/osa_emcon_tv.json`. The anti-radiation missile threat
  itself is not modelled.
- **Mixed tracking (9.4):** TV angles or the radar on a jammer, with the range by hand.
- **Target behaviour (9.3):** `simcore/target_behaviour.hpp`: terrain following, low strike runs, pop-up helicopters,
  evasion on launch or lock; `terrain.ridges` for cover in scenario files.
- Scenarios: `osa_jamming_em.json`, `osa_low_level_em.json`, `osa_emcon_tv.json`. 323 simcore tests.

Next, as the user set it: NPC crewmate behaviour and teamwork (phase 8), then the PU-12M (`docs/PU12_DEVELOPMENT.md`).

**Phase 8 started the same day** (`docs/crew/`, plan and status in `docs/crew/09_IMPLEMENTATION_PLAN.md`): the
reference documents and the generated action map; crew data and skill tiers; skill in the crew's behaviour; the drill
master (the ideal crew: best move per seat from any state); callouts; the NPC vehicle commander
(`osa_crew_practice.json` is fought from cold with no triggers). 343 simcore tests.

**17 October 2026:** 8.5 knowledge per seat, the rest of 8.2 (judgement, stress, the calibration against the published
reaction time), fault recovery in the drill master, the commander on the march and between fights, the training
overlay and crew menu in Unreal (H, O, T), the crew's grades in the debrief, the battery's fight with fire distribution
(`osa_battery_fight.json`) and one mission end to end (`osa_mission_march.json`). 356 simcore tests. Next: 8.10 (bodies,
animations, voices), playing it on the map, then the PU-12M (`docs/PU12_DEVELOPMENT.md`).

**17 October 2026, later:** 8.10 bodies and voices (`docs/crew/10_BODIES_AND_VOICES.md`):
- simcore's body model and a reach check of the cabin (standing for far panels costs drill time);
- Unreal crew bodies working their controls, a ghost hand;
- callouts spoken through Windows' speech engine (English only: no Russian voice was installed);
- headless Unreal tests `SAM3D.Crew.Speech` and `SAM3D.Crew.Bodies`.

Also:
- the assistance levels and each move's cost (8.7);
- the honest order menu with refusals (8.8);
- the engagement reference and scored decisions in the debrief (8.3);
- sectors of fire (8.9);
- the vehicle oriented in the readiness, and a reload inside the mission (8.11);
- `crew_balance` and the first balance pass (8.12, `docs/crew/11_PLAYTEST_AND_BALANCE.md`).
- the Osa's systems in the NPCs' decisions (IFF, a friend let go, СДЦ, EMCON and the ambush with the TV search, the
  second missile, radios, the fuel truck, kills heard on the net): `docs/crew/09_IMPLEMENTATION_PLAN.md`, fourth
  session; tests `simcore/tests/test_crew_systems.cpp`.

390 simcore tests. Next: a person plays the missions on the map (the crew half and the command half), then the PU-12M
as a seat.

14 Dec 2026 | Aircraft art in feature/finish-oct21. Rebuild the local third-party packages with the updated importer. See docs/scenery/ASSETS.md and docs/scenery/AIRCRAFT_PAINT.md. Updated 28 local imports and 41 variant finishes, engine effects and close-range animation. Editor build, mesh and material checks and offscreen base colour review passed. Check motion and exhaust in a live flight before release. Keep local third-party content out of git.

### Pannonia vehicle art review

The [exterior study workflow](scenery/PORTRAITS.md) and [photo register](scenery/PORTRAIT_SOURCES.md) cover the individually reviewed bodies. See `tools/blender/study_bodies.py` for the M113, Saurer 4K 4FA, BTR-70 and M3. Use the same solved camera to compare previous and revised meshes. The older Carriers checks document the shared analogues. Only the Portraits checks establish that the complete revisions were rendered against their own photo sets. Eleven new photo views and eight Unreal stills cover the four new entries. Three camera fits remain loose.

The [BMP and Marder comparison notes](scenery/PORTRAITS.md) cover the eleven views in `tools/traces/profile_views.json`. Open `out/Fleet/Portraits/index.html` to switch Blender revisions, inspect the overlay or open both Unreal pairs. Thirty fleet entries still lack a dedicated study in this series.

New [exterior studies](scenery/PORTRAITS.md) for nine entries use the twenty-one image cameras in `tools/traces/line_views.json`. See `out/Fleet/Portraits/index.html` for the full image comparisons and engine pairs. Thirteen shared studies and eight surface-only entries remain outside this individual series.

See the [latest exterior review](scenery/CRESTS.md) for nine upper contour refinements, thirteen individual vehicle bodies and eight covered scenery studies. Open out/Fleet/Crests/index.html to compare the immediate previous version against the new version in Blender and Unreal.

## Reconnaissance profiles

See [aircraft reconnaissance](research/AIRCRAFT_RECCE.md). The planner compares close and oblique passes. The campaign and mission bridge share exposure rules. Keep legacy_recce_actions separate from the jamming boundary when combining save changes. Rebuild the viewer exporter before recording new campaigns.
