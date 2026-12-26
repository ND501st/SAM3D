# Pannonia campaign review

Choose **Objective truth → Ground** for [formation movement](../fronts/GROUND_MANOEUVRE.md).
**All ground units** starts on. Both armies stay on the map during playback,
scrubbing and zooming. At wide zoom each vehicle becomes a small dot at its
recorded position. The counter covers vehicles in the viewport. Click a
crowded spot to choose a unit, or zoom in to separate nearby positions.
Use **Fit formation** in the inspector to frame a division or regiment's
vehicles at the current time. At close zoom the selected unit's vehicles
appear lighter. New recordings include the opposing formation's role and
assigned width. Actual positions can lag orders during a march.
**Fit all** stops following and frames the full ground campaign for the recording.
**Layers** filters sides, categories and wrecks. Clear **All ground units**
to restore grouping. The viewer remembers this choice when local storage is
available. **Copy view** includes the setting.

Moving units interpolate between recorded samples. Equipment with only
a site position shares its parent marker. Older recordings without vehicle
tracks show only the units and sites they recorded.

Use **Next manoeuvre** to follow a change of orders. The inspector shows the
depth of both flanks and the centre where recorded. **Mix** combines this
with **Air & air defence**. Restricted views use the reports available to that side.

In new terrain recordings the movement menu also lists **Bridge crossing**,
**Road march**, **Town cover**, **Forest cover** and **Crossing blocked** when
available. Select one and press **Next manoeuvre** to follow a recorded
vehicle. At close zoom a bridge symbol marks a road crossing. Its presence
alone does not indicate that the bridge is open. **State** steps through the
recorded bends and stops. Select **Fit all** to return to the overview.

For [individual ground vehicles](16_GROUND_VEHICLES.md), choose **Ground** and
inspect a formation or regiment in objective view. Use its vehicle dropdown
to centre the map and follow a serial. The count includes wrecks. Condition
history links jump to damage, recovery and destruction. Choose **Ground
vehicles** in Losses to isolate destroyed vehicles. Export the history with
the audit tool's `--vehicles vehicles.csv` option. Older logs lack this roster.

The [aircraft jamming model](../research/AIRCRAFT_JAMMING.md) records the contributor
at the time of the pass. Select the signal to see slant range, total interference relative to
receiver noise and the estimated loss of detection probability in percentage points.
If several sources overlap, the line points to the strongest. Self-protection marks the
carrier. The map omits changes below half a percentage point and old package bonuses
with no measured source. Older exported logs still show what their original build recorded.

Campaign review is an offline after-action map. It reads the record of both sides. It does not
publish hidden state to players, the game HUD, command posts or the AI. Treat recordings as
spoilers. They can contain the players' orders, calls, locations and the opposition's plans.

## Start here

Build the standard viewer from the repository root with `python -B tools/review/build.py`.
To split complete 168-hour national recordings into daily chapters, use a fresh
output directory. Each side can also be processed individually.

```powershell
python -B tools/review/audit.py $nato $pact
python -B tools/review/week.py $nato $pact -o out/week
python -B tools/review/build.py --week -o "out/week/Seven-Day Review.html"
```

Keep the generated `days` folder beside the HTML. Use only locally generated or
trusted chapter files because the offline page loads them as scripts. The menu
shows elapsed hours from the campaign start. The timeline keeps absolute campaign
time. At each boundary the next day carries forward state and ten minutes of prior
events. Each PCR1 bookmark identifies its chapter by checksum. The full recordings
remain the source for audits, including cases where both participants belong to
the same fleet. Raw saves and recordings stay local.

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
* Click the clock or press **G** to go to an exact time. Use **D03 01:00** in a campaign
  or **00:06:33.350** in a local replay. Omit the day to stay on the current day.
* Click or drag the timeline. Scroll on the timeline to change the time window around the pointer.
  Use **Reverse** (double left triangle or **R**) and **Play forward** to switch direction at
  the selected speed. **Space** pauses or resumes in the same direction. Playback stops at
  either end. Starting again toward that end plays from the opposite end of the recording.
  The arrow keys jump between matching times, and **[** and **]** move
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

## Share a moment

Select an asset on the map or in **Inspect**. For a question about two assets, press
**Pin** on the first, then select the second. Click the gold comparison button to fit both
positions. **Copy view** or **C** pauses the replay and copies a code. Paste it into a
question, for example “Why wasn't this S-75 tracking the pinned F-15?” Paste the code
back into the viewer with **Ctrl+V** outside a text box, or use **↶** by the copy button.
A clipboard restriction opens a text field with the code selected.

The code identifies the uncompressed recording by CRC32 and the cursor in milliseconds.
It includes asset names and IDs, the observer, camera, selected event, timeline window,
filters including search text, speed and direction. Restoring always starts paused. The
code contains no recording. Keep the same file available or attach it separately for a
new game. Replaying the same seed with another build can produce a different recording.
The CRC distinguishes files for lookup and provides no authentication or privacy.

To examine a code locally, run the following with the original HTML, a log, a gzip log
or a directory of logs. Omit `--source` to print just the view. The decoder also accepts
the code on standard input.

```text
python tools/review/viewcode.py "PCR1.…" --source "build/review/Pannonia Review.html"
```

In objective mode the decoder can report the last recorded state, related events and
explicitly linked plots. The viewer interpolates moving objects between states. For an
observer's picture restore the code in the viewer so the correct visibility rules apply.

## Damage and losses

**Damage** shows confirmed non-terminal hits in amber. Filter by aircraft, ground units,
infrastructure or transport. **Losses** records terminal events in red. A single fatal
strike is counted once. A damaged aircraft can later appear in Losses at a different
time. Repair queues include only survivors. In **Events**, use **Condition** for
changes in aggregate function such as supply attrition, and **Reports** for claims.
The two objective ledgers stay hidden in faction and observer views.

In the NATO 14-day run, select **Damage → Aircraft** and search for **Buick 72**.
Member 1 takes damage at **D04 16:40:15.432**. The same F-4G is lost to friendly fire
at **D04 17:00:33.593**. Select its earlier damage entry to return to the hit.
The CSV exports use the same aircraft identifier for both events. Damage times and
position samples use elapsed milliseconds. The existing loss export uses elapsed seconds.

## Follow an aircraft or inspect a battery

Select **NATO · 14 days · Individual tracks** or **Warsaw Pact · 14 days · Individual tracks**.
Select a flight, then **Fit formation** to frame its surviving members. Each row opens
one aircraft. The number is a persistent slot for that sortie. A lost aircraft stays
at its last recorded position while the others continue. Select **Back to flight** to
return to the formation. The roster separates confirmed losses, damage and exits.

In the Warsaw Pact run try **D01 05:57:56.410**, flight **201 80**, a four-aircraft Su-25
formation. Scrub back a second and follow member 1 through the loss. The other three exit.
Archived recordings keep their original identifiers. A roster marked **Legacy recording**
uses the shared track and the recorded loss points. Its individual positions and identities
cannot be recovered.

Campaign raid members use the faction's formation for the aircraft role and route phase.
SimCore records each slot's east, north and height above ground at route vertices and at
its damage and loss events. The viewer interpolates between the recorded points. Campaign
combat still resolves many engagements at flight level. A slot identifies a casualty
within that model. Local Unreal tracks come from the running world. Pannonian rear-area
aircraft retain their existing individual duty and assigned-leg records.

The **Equipment & sections** layer shows the known vehicle roster where present.
Other campaign targets use the number of aim points defined in their theatre profiles.
Their sections represent functional capacity, including grouped vehicles and storage.
The grouped view draws these schematically around the parent. **All ground units**
keeps site sections at their recorded coordinates when inspected. Select
**Fit formation** for aircraft positions at true map scale.

Use `tools/review/audit.py --aircraft aircraft.csv --damage damage.csv` with the recordings to export the
individual campaign samples. Times are elapsed milliseconds from the recording origin.


* Choose **Air & air defence** and select an aircraft. Blue dashed circles appear on
  entry to nominal search coverage and amber circles on entry to nominal engagement
  range. They clear independently on exit. Select a site or a credited ground
  shootdown to see its ranges directly. **Fit ranges** fits the largest enabled
  radius. The Osa search reference uses the aircraft's altitude, or the high
  reference without an airborne selection. Cycle the altitude button to compare
  low and high reference values. **Layers → Air defence ranges** can turn these
  off or show every visible site.
* The values come from the game data. Some systems have only an engagement radius.
  A staff estimate stays at its reported location. A circle alone gives no evidence
  of a detection, radar lock, clear line of sight, authority to fire or usable stock.
  The comparison shows horizontal distance and the available sensor evidence.
  Campaign pass coverage is an estimate. Local sensor lines distinguish search, echo,
  lock, optical tracking and sighting by eye.
* In the revised NATO recording, search **Inspect** for `S-75M2`. A complete fire unit
  includes the P-18, guidance radar, six separate launchers, two transloaders and
  generator. The Osa batteries have individual TELARs. Click a symbol or an equipment
  button for its state. The small fan around a campaign site is schematic. All members
  use the site's map coordinate. Local exercises use the individual vehicle positions
  provided by the exercise. Old files with a matching order of battle can show a roster
  without individual ammunition or damage history.
* The campaign gives each mount a stable ID. Its rounds come from the same stock as the
  parent unit. Salvos cycle through working mounts. A disabled radar can block firing and
  a damaged TELAR holds its load until repaired. The resolver checks ammunition and
  remaining channels again after anti-radar damage on the same pass. Salvos have at most
  two campaign missile rounds. The log attributes each round to its launching mount where
  the game resolves one. Other damage can still be assessed at site level.
* Aircraft inspection shows incoming observations, the crew's ground picture, photo
  returns, calls, jamming and countermeasures when recorded. A sent report and receipt
  are distinct. An unlinked sighting gives no evidence that anyone else heard about it.
  A local release can carry a cartridge count. A campaign interception records a flight's
  chaff or flare response without a cartridge count. **Layers** controls these separately.

## Read a missile path

Choose **Local · ARM drill**. The first HARM is sampled from 00:01:40.000 to its burst
at 00:02:12.400. The second starts at 00:01:43.800 and hits at 00:02:15.700. Click the
trail or missile. **Whole path** moves to the end. **Replay at 1×** starts at the
first recorded point. Reversing removes the travelled portion in order. At theatre scale
choose a missile event or **Fit path** to zoom in. Use **Layers → Missile paths** to
isolate anti-radiation, surface-to-air, air-to-ground or air-to-air missiles. These
objective paths are hidden in observer views.

| Line | Evidence |
| --- | --- |
| Solid | Recorded positions, with the cursor interpolated between samples. |
| Short dashes | Reconstructed movement between timed endpoints from the campaign or the game’s effects feed. A planned endpoint can be the only one available on an incomplete shot. |
| Long dashes | Campaign engagement resolved at a single time. The arrow connects the two resolved positions or the release and aim point. No flight time or guidance history is implied. Older logs may use estimated positions of an explicitly linked pair. |

**Warsaw Pact · Bor impact review** covers day one of seed 6. Select Bor and scrub
from 06:03:56 to 06:04:11. The objective marker and loss ledger follow the damaging
impact. The owning staff view uses its next status return. Enemy contacts use their own
reports. A pilot claim and an assessment of zero function are separate states.
Older recordings can move a late ledger entry to an explicit matching fatal hit.
The viewer leaves ambiguous cases at their recorded timestamps.

The campaign schedules guided salvo arrivals using slant range and estimated mean speed
(350 m/s for Shturm, 300 m/s for other air-to-ground missiles, 600 m/s for ARMs).
Bomb fall time uses altitude and gravity. SAM paths estimate launch backward from the
campaign intercept at 700 m/s. Local guidance simulations keep their sampled tracks.
The campaign resolves a salvo together. Individual missile steering is outside this model.

A Bor-type company has eight co-located equipment entries from the order of battle.
Hits disable working items individually. Losing both search sets or both generators
takes the site offline. Surviving items show **Site inactive**. The campaign repair
schedule restores critical equipment before supporting vehicles.

For a timed air-to-ground example, choose **Local · Gun crews**, then search
**Events** for `tow`. Hammer24-1 releases at 00:08:50.550. The impact is recorded at
00:09:09.294. The path between those two events is reconstructed.

A launch does not imply a hit. Check the recorded end, damage and kill events separately.
Attribution to a system alone cannot identify the exact missile variant. The Unreal 3D
scene already shows missiles, motor effects and smoke. In development builds use
`-SimReviewPaths` or the console variable `sam.ReviewPaths 1` to draw the last 12 seconds
of missile motion, including coast. Use `sam.ReviewPaths 0` to stop adding segments.
This optional visual aid is independent of `-SimReview` recording. Neither changes the AI's
picture.

## Compare what each side knew

**Objective truth** is the default. Open it in the header to choose Pannonia, the opponent
or an observer by role, name, callsign or ID. You can also select a unit and use **View from here**.
The time stays fixed. Use **Follow** in the small map caption to keep a moving observer centred.
The × in that caption returns to objective truth. To switch from one side's roster to the
other, first return to objective truth. A recording made before awareness capture still opens
in objective view. A save replayed through the updated exporter can reconstruct campaign reports.

In objective view the asset description lists recorded observers and the latest changes.
Use **See plot** to inspect a reported position at the same time. A report can place the unit
somewhere else or identify it incorrectly. The reported label, source, observation time,
receipt time, age, estimated condition, confidence and error radius appear when recorded.
An error circle on a selected plot shows one standard deviation. A pilot's range error is
drawn as a circle for scale. It does not describe bearing accuracy.

**Events → Contact changes** isolates sightings, identifications, losses of contact, reacquisitions
and new reports. Routine updates are quiet in the default event list. In an observer view the
timeline, events, search, links and inventory follow the cursor. The right arrow advances to the
next matching event. A short outline marks a change. Older estimates dim. A hollow fading ring
marks a lost contact at its last reported location. It is distinct from the casualty cross.
Switch these marks off with **Layers → Contact outlines**. The full kill ledger and the exact
munition evidence stay in objective view. A claim of destruction can be wrong.

### Two examples in the supplied recordings

* Open **Linked · PU-12M and Osa 21**. At **00:03:30** choose **Post**, **Osa 21**,
  launcher **22**, then launcher **24**. The post has five board marks. Osa 21 has four
  radar returns. Launcher 22 holds track 6202 and launcher 24 holds 6203. Rewind before
  00:02:54 and launcher 22 has yet to acquire its first lock.
* Open **NATO · Revised** with seed 6. In **Losses** choose **Ground assets** and search
  for Dombas. Select the helicopter base loss at **D01 16:48:54.297**. Use **See plot** for NATO.
  The Tornado IDS strike at D01 16:48:54 used a JP233. The base is recorded as destroyed.
  The pre-war assessment on the enemy map still says 100% operational. At **D01 18:00**
  the staff receives the pilot account, records the destruction claim and estimates 46%
  operational. A claim and the staff's working estimate are separate fields. The revised
  parking model records no aircraft losses at Dombas for this damage step.

### Reading sensor lines

Open **Layers → Sensor lines** to hide all paths, isolate a method or switch off
**Unselected units**. Hover over a line to read the source, time and measurement. Select a
symbol to emphasise its connections. The small key above the scale shows the patterns in use.
Select **Events → Contact changes** for individual detections, changes of method and drops.
A sensor losing contact can leave another sensor's track in place.

| Line | Meaning |
| --- | --- |
| Widely spaced dashes | Search radar plot or fighter radar fix |
| Dash and dot | Echo on the tracking radar display without a confirmed radar lock |
| Short dashes | Radar track, including a lock on a jammer, an abstract launcher lock or a radar-directed gun pass |
| Close dots | Optical or TV track |
| Widely spaced dots | Visual observation or a manually aimed gun pass |
| Grey estimate | A selected campaign defence's modelled exposure interval. No sensor lock is inferred |

From **Losses → Local kills**, open a loss to see the recorded shooter and weapon.
When an observer and victim match a recorded sensor plot, **Last plot** jumps to that
observer's final fix through the event time. This shortcut can open a much older observation.
A link does not prove that this particular sensor supplied missile guidance.

The end ring is the measured point. Even in objective view it can miss the symbol of the
aircraft. A short line without an end ring gives direction only. Angular tracking and range
are recorded separately. The TV sight can use a command board range, an estimate by size,
a search radar reading or radar ranging. The source appears in the plot description.
The patterns distinguish methods. Spacing has no time or distance scale.

A pilot's held picture can retain a fix after the last sighting. Older lines fade and the
inspector gives the observation time. The pilot model groups aided visual recognition with
the eye observation when that is how the model reports it. A gun crew's measured position
includes the pass's own angle and range errors before lead. The detailed gun simulation
provides the firing pass only. It provides no time for an earlier first sighting.
Older files without sensor metadata retain their original descriptions.

* **Local · Osa TV sight** opens at **00:06:33.350**. The crew tracks visually with a board
  range. Both radars are silent. The simulator confirms a hit by missile 1 at
  **00:07:02.700**. The crew drops the track at **00:07:02.750**.
* **Local · Gun crews** opens at **00:10:28.450**. Select **View from here** on the ZU-23 at
  the radio plant. The crew sees an unclassified gun sight plot. The objective recording
  identifies Jackal 21-1. The first pass ends at **00:10:31.500**. Rewind or advance slowly
  to see the gap before the next pass. The second pass starts at **00:10:34.050**. The
  simulator records a loss at **00:10:37.000** and attributes it to this gun crew. Both
  passes are visible separately in the sensor CSV.

### How to interpret the view

* The two faction views combine their own side's recorded operations with the information held
  about the opposition. Friendly operational positions are context. They do not prove that each
  headquarters had a real-time feed from every vehicle. The opponent's target assessments use
  the planner's merged intelligence picture, including uncertainty, ageing, suspected decoys,
  false fixes and mistaken damage claims. The planner can retain low-confidence estimates
  indefinitely. The viewer only drops records that the corresponding model actually removes.
* Pannonia's warning net records a raid as a historical report when the campaign processes its
  outcome. Its symbol marks the reported objective for one hour, then remains in history.
  The warning net supplies no continuous track. **Local contacts** adds field observations
  to either staff picture. In a standalone scenario these are the only pictures available.
* Each side's army has its own reported front and strength estimates. A sector report is
  placed at the centre of the reported sector on the believed line. An unlocated report is
  text only. Higher commanders use the side's shared ground picture. A formation can see
  its own state, subordinate regiments and its recorded axis reports. A regiment can see
  its own state and its formation's reports. **Army reports** explicitly adds the shared
  picture. In played sessions, **Command network** opens individual posts' situation maps
  from the information network, including their plans, orders and reports held. The map is
  sampled once a simulated second and retains report timestamps.
* In abstract campaigns, air-defence contact windows are **estimates** from the resolver's
  eligible engagement geometry, including terrain masking where modelled. They are not
  simulated radar echoes. Each site has its own intervals. Real local scenario tracks use
  commander board readings, radar returns, launcher locks, fighters' held contacts and pilot
  sightings. A designation alone does not count as a lock. Local transitions are checked at
  each recorded step, with movement updates around 5 Hz. Separate observers or sensors can
  disagree. A vehicle with no modelled observations shows its own state only.
* The offline file contains all sides. Perspective filtering is a review aid. Do not distribute
  the file as a fog-of-war-safe player feed or use it as NPC input.

## Record another game

Build the CMake targets `supply_balance`, `playtest` and `review_export`. These examples run
from the project root with those programs on the executable search path. Choose a fresh output
name for each recording. The programs replace a recording with the same name.

```powershell
supply_balance data nato 14 6 build/nato.samlog
supply_balance data nato 14 6 build/old.samlog --legacy-parking
playtest data new:nato osa:commander 0.5 --npc --review build/session.samlog
review_export data scenario data/scenarios/osa_jamming_em.json build/ew.samlog 600
review_export data scenario data/scenarios/osa_emcon_tv.json build/optics.samlog 600
review_export data scenario data/scenarios/dynamic_campaign_test.json build/guns.samlog 900
review_export data scenario data/scenarios/pu12m_battery.json build/pu12m_battery.samlog 900
review_export data scenario data/scenarios/osa_battery_fight.json build/osa_battery_fight.samlog 900
review_export data link data/scenarios/battery_link_practice.json build/linked.samlog 720
review_export data save campaign.json build/import.samlog
python tools/review/demo_radio.py
review_export data scenario build/air-radio-demo.json build/radio.samlog 600
python tools/review/build.py build/nato.samlog build/old.samlog build/ew.samlog build/radio.samlog build/optics.samlog build/guns.samlog
python tools/review/audit.py build/nato.samlog build/old.samlog build/guns.samlog build/optics.samlog --csv build/losses.csv --sensors build/sensors.csv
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
| n | object id, layer, side, display name, type, parent, optional system ID, engagement radius (m), optional altitude and search radius pairs (m) |
| s | time, id, x, y, z, status, function or strength in thousandths, detail, host, interpolation flag |
| e | time, layer, id, title, detail, related id, x, y, z, cause, optional signal payload, optional weapon path (null signal) |
| weapon path | pass, launch or end, two ENU triples, weapon ID. Local rows append end time, station, source, shot number or store count, outcome and delivery |
| signal payload | source, destination, listener, duration in ms. Each endpoint holds a label and three nullable coordinates |
| f | time, front polyline as alternating east and north |
| r | time, line id, route polyline |
| v | observer ID, side, title, observer type, superior ID |
| k | receipt or update time, viewer side, track serial, objective subject ID, layer, assessed side, label, source, observed time, status, nullable x/y/z, sigma in metres, confidence in thousandths, detail, scope, observer ID, optional sensor method and optional bearing in millidegrees when range is unknown |
| l | contact lost time, track serial |
| b | received time, side or post ID, believed front polyline, report or sampling time |
| i | start and end times, flight ID, observing site ID, entry and exit coordinates in x/y/z order |
| q | observation time, objective subject ID, source and observed x/y/z. This row alone never informs staff |
| d | time, recipient side, layer, author, journal text visible to the side |
| t / end | latest completed time or final time |

The seven awareness rows extend v1. Older viewers require an update for these files. A negative
confidence or sigma means unavailable. The objective joins support after-action comparison only.
The same serial can disappear and return. A change to confidence during decay is not a sighting.
A session attached partway through a campaign records the picture it finds at that time.
The original receipt time of an already held estimate may be unavailable.

Sensor tags are `search`, `echo`, `track`, `optic` and `eye`. The optional sensor CSV is an objective
export with one row per continuous method and subject on a local plot. It includes the observer,
subject, first identification during the interval, last observation, last reported fix or bearing,
end time and reason. The start and end use game milliseconds. A row still open at the end is
marked accordingly. Recording an observed end is different from confirming a casualty.
Staff reports and estimated coverage do not enter the sensor CSV.

Map geometry comes from `data/maps/pannonia.json` at viewer build time. A standalone scenario uses
a local grid. Keep the viewer with its matching campaign version when archiving old recordings.

## Checks

The six tests in `test_review.cpp` cover shared launcher stock, radar loss, rearming, a runway-only strike, mixed strikes, capture,
legacy parking, recording neutrality, coverage intervals, awareness rows and a replayed save. Run the six
`test_sustainment.cpp` cases alongside them for stock conservation, handover, repairs,
diversions, force availability, fuel and continued games.

The optional browser regression uses Node, Playwright and a local Chrome installation.
Run `node tools/review/smoke.cjs "build/review/Pannonia Review.html" build/nato.samlog`
against a populated viewer. The last argument is optional. It checks an additional file drop.
The suite opens each embedded recording, verifies reverse playback, filtering, camera and timeline stability,
checks signal paths and opens the loss inspector. Browser automation is only needed for
development checks. Run
`node tools/review/awareness.cjs "build/review/Pannonia Review.html"` to exercise delayed
and inaccurate reports, reverse playback across identification, a dropped and reacquired track, rapid switches,
a missing feed, time reversal, old files and the embedded examples. It also checks that
a bearing without a range never becomes a point, the five direct sensor modes can be
filtered, two linked stations produce one casualty per aircraft, and the gun crew's
plot never gains the identity shown to the reviewer. Run the additional
`node tools/review/aircraft.cjs "build/review/Pannonia Review.html"` check for the roster,
range crossings, reporting, reverse trajectories, pair comparison, restricted views,
wrong recording rejection, code restoration and narrow screens.

Rebuild both parking variants with the same resolver before comparing losses. The change
to individual firing readiness can change a campaign's subsequent random sequence.
Previous captures remain useful as historical runs.

The 19 December development build passed 188 focused SimCore checks including
campaign saves, equipment, supply, damage, perception and engagement. The strict header
check also passed. The offscreen Unreal launch check used
`-SimReviewPaths -SimFxShotsOnly=sam_launch_neighbour` with the project's
`-SimFxShots` harness. Its six images show a thin trace alongside the smoke. The
trace can be faint at distance. This exercise covers a neighbouring SAM launch.
The editor build used the existing UE 5.8 Development target with
`-ForceUnity -DisableAdaptiveUnity -BytesPerUnityCPP=300900` to separate source files
with conflicting private helper names. The speech translation unit restores the Windows
`FillMemory` macro after its platform headers so the campaign can be compiled in the
same translation unit.

The 19 December Unreal versus SimCore comparison covered the air battle (380 s),
silent Osa (424.7 s) and ARM drill (365 s). The three Unreal games used the normal
game loop with rendering disabled. Over matching intervals all 7,479 contact updates,
137 drops, 42 weapon path events, 324 ARM state records, two countermeasure releases,
30 other weapon events and five kill records matched SimCore exactly. The ARM drill
has 322 in-flight positions and two exit records. Its two burst records distinguish
the first ground impact from the second missile's hit.

The 18 December check ran the air battle and the silent Osa in unattended Unreal 5.8 games on
the practice map with rendering disabled. The 380-second air battle recorded 5,207 sensor
samples and 78 contact drops. The simulator credits an F-4E and AIM-7F at 286.250 seconds and
the Osa's first missile at 340.850 seconds. The TV exercise recorded 147 optical samples and
one drop. All 5,354 sensor samples, 5,725 total contact updates, 79 drops, 28 weapon events
and three kills matched the standalone runs exactly over the same intervals. Both games exited
successfully after rebuilding with the recorder header private to the recording subsystems.
The logs still report Cesium metadata and remote tile errors and editor Python toolset errors.
Those earlier checks covered the recorder and clock with rendering disabled.

The focused release run passed 127 tests covering engagement, damage, fighter behaviour, ground
reports, perception, situation maps and review. All five recorder tests passed again after the
local loss attribution change. The supplied ZU-23 example records both firing passes and links
the loss to the recorded gun crew and its configured round.

The 14-hour NATO seed 6 save replay recorded one combat loss with the new version field.
Removing that field from a copy reproduced 32 additional parked losses at Dombas. Six-hour
campaign balance returns matched byte for byte with recording enabled and disabled on the
original baseline and through 72 hours in the revised NATO and Warsaw Pact games.

### Finding Pannonian flights

In objective truth use **Next Pannonian flight** to jump to and follow a departure.
Choose a role or phase beside the button to jump directly to a scramble,
vector, interception, CAS launch, CAS pass, diversion or cargo delivery.
The selector only offers events in the current recording. It is hidden
outside objective truth. Recordings with CAP open on the first patrol.
The flight line uses the roster tail ID, so selecting the aircraft links its
parked, airborne and recovery states. Session samples are approximately one
second apart. The altitude coordinate is theatre ENU up, not height above terrain.
Order, phase and crew reason are separate. A support assignment need not be a strike.

The two campaign runners answer different questions.

* A new campaign in playtest or an Unreal mission session with review enabled
  records the continuous flight line. CAP, alert, local support and tanker
  decisions run here. The campaign may already have advanced to briefing time.
* The normal supply_balance runner, air_war_balance on a supply theatre,
  and new standalone Unreal air campaigns use the strategic flight line.
  Operators receive launch, position, task, fuel, stores, contact and
  recovery events on the same clock as enemy packages. A continuous
  MissionSession keeps its own tactical controller to avoid dispatching
  a second set of aircraft. Saves without continuous_duty retain their
  original model. The --legacy-parking comparison also uses the old runner.
* Archived strategic recordings label estimated assignments as abstract.
  Older recordings can have co-timed departure and arrival events, which
  cannot establish an airborne trajectory.

### Strategic simulation and replay

Continuous strategic campaigns advance aircraft motion, individual local
observations, firing decisions and airborne rounds every two seconds. Command
planning, the sector board and voice circuits retain their 30-second clock.
The flight controller and package resolver draw on the same rear services fleet.
Loading reconstructs flights by replaying the seed and actions. For comparisons
across builds keep the original .samlog, since a changed decision can alter the
rest of a seed replay.

Each moving tail and raid member has a separate motion stream. The optional
row `["a",ms,id,east,north,agl,yaw]` uses metres and clockwise screen radians
from east. The inspector converts this track angle to degrees clockwise from
north. Straight segments of constant velocity and heading can omit redundant
samples for up to ten seconds. The map interpolates between them. The angle
describes travel over the map and does not encode pitch or bank. An aircraft's
status still comes from its state rows. A leg that reports an earlier SAM hit
discards buffered motion past that loss. For a timing control, append
`--coarse-review` to supply_balance to omit the motion rows only.

Select a tail or expand a flight to inspect its members. The flight marker is
the assigned route reference. Members can depart their slots during pursuit
or a defensive break. Use the flight filter to find **Hold fire**, **Reacquire**,
**Switch target** and **Defensive break**. The inspector links to the latest
decision for twenty seconds. **Air encounter** groups bursts by opposing pair
for counting. The grouping has no effect on firing eligibility.

A missile launch and its end share a round ID. Intermediate motion uses the
same ID. **Replay at 1×** follows the round from launch. The shooter and target
buttons pin the other aircraft. The strategic model uses estimated mean speed,
two-second arrival resolution and the existing probabilistic weapon model.
A terminal position on a miss indicates where the model resolved the attempt.
A lost target ends the round. Gun bursts use a separate weapon event.
Historical single-tick encounters retain their estimated path labels.

Sector shares, time of day, alert rules, open runways, fleet readiness,
fuel and stores determine the available patrols. The warning simulation
uses functioning radar sites and current positions with estimated range
gates. A patrol can redirect or an alert pair can launch. Each airborne aircraft evaluates its own contacts against its remaining
weapons and the faction's engagement rules. The tactical runner retains its
own sensors and weapon simulation.

CAS uses recent friendly and opposing formation reports in the same sector.
A pass must still have a valid request on arrival. Expenditure comes from
the aircraft and disruption goes through the ground war's CloseSupport.
New visual campaigns apply disruption to the sighted formation only.
This awards no individual vehicle kills. The live
mission can separately record the weapon and its trajectory. Cargo goes
to its receiver on arrival or back to the actual recovery field after an
aborted delivery. Service and rearming draw from that field.

All flight-line rates, range gates, formation offsets, relief intervals and
support effects are fictional gameplay estimates. The strategic model
does not resolve each friendly cockpit, radar pulse or weapon flight.
The review audit reports distinct moving tails, launches by role, phase
counts and collapsed scheduled legs. Use --duty pannonian-sorties.csv for
a separate event ledger keyed by recording and tail.

## Sector reports and flight calls

In a new continuous campaign, choose **Ground control** in the Pannonian
flight menu and jump to a call. The inspector shows the group number,
reported grid in theatre kilometres, height above ground and age of the
plot. **Radar report** jumps back to the matching station and command post.
The link requires the same post, observation time and reported plot. Use
**Flight reports** for acknowledgements and contact or support reports.
**Air liaison** finds support requests from the ground. Signals and Radio
control their visibility.

Compare the same moment from the station, sector post and pilot viewpoints.
A station sees its own estimate first. The command post and staff acquire
it at delivery. A fighter receives a vector on a subsequent campaign tick.
A personal radio log contains the messages addressed to or sent by that
observer, without the map coordinates of the other endpoint. Both members
of a directed pair receive the plot. The leader handles calls, with routine
repeats limited to one per two minutes per group. A report of stores
released is not confirmation of damage.

The design follows the GCI and command-link discussion in
[Our fighters](../air_battle/08_OUR_FIGHTERS.md) and the source notes in
[own_air.json](../../data/command/own_air.json). The model uses a representative
warning radar per raid, with interference, horizontal error and a finite
number of controller channels. It uses the configured automated delay
rounded up to a 30-second tick, then another tick to guide the pair.
A degraded post or alternate uses the manual delay (180–360 seconds).
The manual figures are a historical comparator. The specific channel count,
radio timing, expiry intervals and MiG-23ML link availability are game
assumptions. Older saves keep their original reporting model.

The strategic review records calls on campaign ticks. The short signal
line is a display cue. The live mission retains its own faster radar and
control loop. The audit reports transmitted messages
by title in air_ground_calls and a histogram of plot ages per receiving
aircraft in vector_age_seconds.

## Visual and voice campaigns

Use **Pilot sightings** or **Ground sightings** in the flight menu.
The dotted eye line leads to a reported position. A detected silhouette
has no affiliation in a participant's view. A closer look can establish a
broad class such as a helicopter. The objective view can also name the
airframe or formation involved. Losing sight ends the local plot on the
first missed 30-second sample. A crossing between samples may go unseen.

Aircraft look for ground formations, forward elements and the representative
aircraft of strike, helicopter and air-defence suppression flights. Airfield
and warning radar crews look for those flights. Opposing formations can see
Pannonian aircraft from their recorded ground positions. A formation's
forward elements may be kilometres away from its map anchor. Their position
comes from the ground battle's advance along the axis. The pilot navigates by
the latest reported depth or the sector estimate. Choose **No visual ID** to jump to aborted passes. In recordings made
before probabilistic recognition, a support crew which cannot identify
forward elements at arrival retains its stores. Identification here
does not mean reading a vehicle serial or determining individual damage.

**Visual reports** shows pilot calls to the nearest available relay or
army command. Check **Missed calls** for a transmission the addressee
could not copy. An unsuccessful airborne voice vector leaves the last
order in effect. Ground dispatch, liaison tasking and command links use
separate channels. A delivered visual call creates a staff plot one tick
later. Its last position expires after three minutes. A sighting alone
does not create a new army order.

**Voice intercepts** shows which simulated receiver overheard a call.
The listener's view contains only the words copied. It omits the transmitter
and addressee coordinates. A failed call may still be heard elsewhere.
An intercept does not automatically identify a transmitter or authorize a
strike. Use --voice radio.csv for the objective message ledger, including
both the original words and separate intercepted excerpts. The sensors CSV
contains the local detection and identification intervals.

These are coarse gameplay assumptions with low confidence. Clear daylight
detection limits are 9.5 km for aircraft and 6.5 km for ground concentrations.
Classification requires 48 percent of that slant range. Cloudy, poor and
night conditions multiply visibility by 0.72, 0.23 and 0.17 respectively.
The recognition distinction is consistent with the visual recognition
discussion in [TC 3-01.80](https://rdl.train.army.mil/catalog-ws/view/100.ATSC/9132D7F5-95A6-4723-A29E-B1D4B6F8E3CE-1456490341914/tc3_01x80.pdf#page=15),
a later comparator. No period equipment performance is inferred from it.
The voice model follows the abstract campaign radio's effective-earth
convention. Reception and scanning chances, assumed monitoring by forward
controllers, radar control and airborne warning posts, and the broken
text approximation are game estimates. No terrain occlusion, cockpit
blind spots, voice audio, language interpretation or tactical frequency
matching is inferred. Old saves preserve the earlier model.

## Recognition and close support

New strategic campaigns distinguish the observer's assessment from the
actual object. All numbers here are fictional balancing assumptions.
Older saves without visual_errors replay with their previous decisions.

* **Misidentifications** jumps to an erroneous assessment. The objective
  inspector displays both labels and the probability for that look.
  Aircrews and observers can confuse helicopters with fixed-wing aircraft.
  A pilot can misjudge the affiliation of ground troops in either direction.
  Local plots, radio calls and relayed plots use the assessment. A new
  **Corrected IDs** entry marks a correction on a subsequent look.
* **Uncertain CAS** shows a decision and its engagement probability.
  An armed pilot needs a current request and an available command post.
  The pilot prefers the nearest visually assessed opponent in the assigned
  sector. If the only candidates are unclassified movement, there is one
  decision on the nearest such contact. A pilot who sees neither movement
  nor an opponent returns armed. A recognised friendly is excluded.
* **Friendly fire** links an actual friendly hit to the relevant decision
  or erroneous identification at the same time. The reverse link also
  appears in the objective inspector. These entries appear only when
  present. The simulated effect is disruption to the selected formation
  and its component regiments, with the same expenditure and cohesion
  penalty used for opposing units. No personnel or equipment losses are
  inferred. The original pilot call leaves the effect unconfirmed.
* Use --recognition recognition.csv to export the objective evidence.
  Multiple looks can record the same mistake. Count release or impact
  rows separately from assessments.

The probability of error starts at 2 percent. It increases by up to 14
percentage points with squared distance relative to the recognition limit,
by up to 12 points as visibility degrades, and by 4 points for forward
elements. A keyed draw belongs to the observer, subject and encounter.
Consecutive classified looks use the same draw against the current risk.
The model represents one active formation on each side of an axis, with
the defending screen 600 metres inside the front. This is a proxy for
forward troops, separate from the formation's rear anchor.

For unclassified movement, the base willingness to engage ranges from 10
percent at the detection boundary to 55 percent near recognition distance.
Multiply by current visibility, and by 0.4 if friendly troops are recognised
nearby in the sector. This decision uses a different draw from recognition.
A friendly hit can follow a mistaken hostile assessment or a decision to
release against unclassified movement.
