# Pannonia campaign review

Campaign review is an offline after-action map. It reads the record of both sides. It does not
publish hidden state to players, the game HUD, command posts or the AI. Treat recordings as
spoilers. They can contain the players' orders, calls, locations and the opposition's plans.

## Start here

Open the generated **Pannonia Review.html** in a recent Edge or Chrome. No server, account or
network connection is needed. Drop one or more `.samlog` or `.samlog.gz` files anywhere.
Choose a recording from the top bar.
On Windows, drag a campaign save JSON or one or more recordings onto
`tools/review/Open review.cmd`. It finds the local executable in `build/core`, replays saves,
and opens a separate HTML file. This shortcut requires Python and the checkout's game data.
Each recording has its own campaign seed and time origin.

* Select **Air & air defence**, **Logistics**, **Ground** or **ELINT / SIGINT** to isolate a topic.
  Enable **Mix** or Shift-click to combine topics. The same event appears once when two topics
  match. **All** clears the topic selection. **Layers** handles individual sides, map symbols,
  events, paths, notifications and the base map. Its **Reset** button restores the defaults.
* Drag the map and scroll to zoom. **F** fits the theatre. A number at a field counts parked
  survivors. Zoom closer for individual tails, or open a base to list its linked aircraft.
  Co-located symbols spread out for selection. The inspector always gives the recorded coordinates.
  Remove **Group symbols** for the detailed display at any scale.
* Click or drag the timeline. Scroll on the timeline to change the time window around the pointer.
  Space plays and pauses, the arrow keys jump between matching times, and **[** and **]** move
  one thousandth of a window. Choose the one-second window to step in milliseconds. This does
  not increase the sampling rate. The time bar includes recorded events later than the cursor.
  **Full history** includes earlier staff orders when available. T− times precede the start of
  the war. A session can include earlier decisions without recording vehicle positions then.
  Later log entries are dimmed. The map and the selected unit's status follow the cursor.
* Search **Events** for a callsign, report, order or location. Select an event to seek and inspect.
  Follow the links to its source, aim point, parent package, field or formation. A package plan
  records the rationale available to the planner. The results record what actually occurred.
  Use **Inspect** for an inventory. Search for `stores` for national accounts.
* In **Losses**, choose our aircraft, enemy aircraft, missiles, ground assets or local kills.
  Click a cause to filter the entire ledger. Click a loss to see its evidence, then a cited hit
  to visit the strike itself. Use **Back** to return to the original time, view and filter.
  The totals cover all matching entries in the recording. They are not counts to date.
* In **ELINT / SIGINT**, choose transmissions, intercepts, emissions or jamming in **Events**.
  Blue links show message paths, dashed purple links point to listeners and gold links show
  interference. Click a notification or endpoint to inspect the source, destination, listener and
  message. An endpoint with no recorded position appears in text. Paths mark observations at
  their recorded locations. They are briefly retained on screen for legibility. A highlighted
  event isolates its own links. A transmission alone does not establish delivery or comprehension.

## Record another game

Build the CMake targets `supply_balance`, `playtest` and `review_export`. These examples run
from the project root with those programs on the executable search path. Choose a fresh output
name for each recording. The programs replace a recording with the same name.

```powershell
supply_balance data nato 14 6 build/nato.samlog
supply_balance data nato 14 6 build/old.samlog --legacy-parking
playtest data new:nato osa:commander 0.5 --npc --review build/session.samlog
review_export data scenario data/scenarios/osa_jamming_em.json build/ew.samlog 600
review_export data save campaign.json build/import.samlog
python tools/review/demo_radio.py
review_export data scenario build/air-radio-demo.json build/radio.samlog 600
python tools/review/build.py build/nato.samlog build/old.samlog build/ew.samlog build/radio.samlog
python tools/review/audit.py build/nato.samlog build/old.samlog --csv build/losses.csv
```

The builder uses only the Python standard library. Without arguments it produces an empty viewer
with the country map. Named recordings are compressed into the HTML for portable use. The default
output is `build/review/Pannonia Review.html`. The audit command checks record structure, unique
tail losses and agreement with the final fleet. Its optional CSV contains all kill and asset-loss
rows. The radio demo writes a disposable copy of the existing B13 scenario with two receiver posts.
It leaves the original mission intact.

**Unreal** requires a build containing these changes. Launch with `-SimReview` and play normally.
The authoritative world's recorder opens a uniquely named file under the project's
`Saved/Reviews` directory. A scenario change ends one file and starts another. Campaign sessions
record the strategic campaign and the linked stations on one clock. The older air campaign game
instance also records its strategic campaign. Its separate played raid uses the world recorder.
Normal startup leaves recording disabled. A crash or an in-progress file may lack a footer.
The viewer marks it partial and uses the last complete checkpoint.

**Simcore** callers attach a shared `simcore::review::Recorder` to `AirCampaign::Observe` before
advancing. Call `SessionStep`, `SceneStep` or `WorldStep` after advancing a session, scenario or
standalone world. Sample before draining a standalone world's events. Force a final sample and
close the file. Recording is synchronous and adds file I/O. Keep it off for performance profiling.

## What the simulation actually knows

| Evidence | Resolution and interpretation |
| --- | --- |
| Clock | Game milliseconds relative to the campaign, with its start clock shown separately. Independent scenarios use elapsed time. An imported save replays saved actions. A continued session starts at the resume point. |
| Aircraft and missiles | Package flights use their route points and remaining strength. Abstract ferry and support legs identify assigned routes. Individual Pannonian tails have duty, field, fuel and service state. Interpolation joins moving samples. It does not create a simulated trajectory for a statistical shot. |
| Local action | Linked post and Osa use separate identifiers. Moving aircraft, simulated vehicles and missiles are sampled at about 5 Hz, with additional event samples. Crew log, radio, shots, kills and world events retain their simulation timestamps. |
| Ground and industry | Ground fronts, formations, regiments, depot stocks, cargo, route cuts, deliveries, holds, captures and repairs are recorded when the simulation changes them. Columns interpolate only on a known, unchanged route between adjacent movement samples. A strategic column is an aggregate. Individual models appear only where the local runner simulates them. |
| Kill credit | Direct hits use resolver records. Fighter combat records the type and gun or missile selected. The abstract ground defence may resolve a system rather than an individual round. A parking loss cites the field's contributing strikes in that damage step. Multiple contributing hits cannot uniquely identify a weapon for a parked tail. An overrun or a failed diversion has no weapon credit. |
| Signals | The campaign uses actual command messages, collection reports, retries and package jamming modifiers. A battery-area listener is approximate. Local calls may have a known net but no single addressee. Reception, the original words and a linguist's written report are distinct. Receiver observations are sampled, with repeated emitter pulses coalesced per second. A radar interference indication uses a look with at least 0 dB J/N or angle tracking. A net-wide result does not prove every vehicle lost the call. |
| Limits | Decoy drones are expended in the campaign flight record and excluded from the crewed-aircraft kill ledger. Local kills and campaign adjudication can describe the same action. Keep those ledgers separate. A save cannot restore unsaved vehicle paths, radio words or instrument history. Closed or damaged infrastructure can later return to service and be lost again. |

## Recording format v1

One UTF-8 JSON array per line. The first element names the record. Times are game milliseconds.
Positions are east, north and up in metres relative to the theatre or standalone scenario frame.
The viewer sorts by event time and preserves write order for ties. The recorder emits changes,
not a full map snapshot at every tick.

| Record | Remaining fields |
| --- | --- |
| m | version, opponent, seed, clock offset, recorder mode, first game time |
| n | object id, layer, side, display name, type, parent |
| s | time, id, x, y, z, status, function or strength in thousandths, detail, host, interpolation flag |
| e | time, layer, id, title, detail, related id, x, y, z, cause, optional signal payload |
| signal payload | source, destination, listener, duration in ms. Each endpoint holds a label and three nullable coordinates |
| f | time, front polyline as alternating east and north |
| r | time, line id, route polyline |
| t / end | latest completed time or final time |

Map geometry comes from `data/maps/pannonia.json` at viewer build time. A standalone scenario uses
a local grid. Keep the viewer with its matching campaign version when archiving old recordings.

## Checks

The two tests in `test_review.cpp` cover a runway-only strike, mixed strikes, capture,
legacy parking, recording neutrality, JSON rows and a replayed save. Run the six
`test_sustainment.cpp` cases alongside them for stock conservation, handover, repairs,
diversions, force availability, fuel and continued games.

The optional browser regression uses Node, Playwright and a local Chrome installation.
Run `node tools/review/smoke.cjs "build/review/Pannonia Review.html" build/nato.samlog`
against a populated viewer. The last argument is optional. It checks an additional file drop.
The suite opens each embedded recording, verifies filtering, camera and timeline stability,
checks signal paths and opens the loss inspector. Browser automation is only needed for
this development test.

The 18 December check used an unattended Unreal 5.8 game with the null renderer on the practice
map. Its first 380 seconds of the B13 example recorded 177 crew events, 45 radio entries, 26
weapon events and one kill. All 26 weapon rows and the kill matched the standalone scenario
to the millisecond. The local recording credits an F-4E and AIM-7F at 286.250 seconds.
The check covers the game recorder and clock. It does not validate rendered scenery. The launch
also reported Cesium metadata and remote tile errors.

The 14-hour NATO seed 6 save replay recorded one combat loss with the new version field.
Removing that field from a copy reproduced 32 additional parked losses at Dombas. Six-hour
campaign balance returns matched byte for byte with recording enabled and disabled on the
original baseline and through 72 hours in the revised NATO and Warsaw Pact games.
