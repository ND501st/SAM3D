# Playing SAM3D

The player's guide to the first playable test: how to start, the lessons, the camera views, and every key. The game
itself carries the same guide: the lessons teach it step by step, and **G** shows every key at any time.

## Starting

Build once (or let the editor build on opening the project), then:

```
.\tools\play.ps1 -Tutorial                  # straight into the first lesson
.\tools\play.ps1 -Lesson senior_operator    # a seat's lesson (driver, operator, senior_operator, deputy_commander, commander)
.\tools\play.ps1                            # the missions menu
.\tools\play.ps1 -Build -Tutorial           # build the code first (close the editor)
```

`play.ps1` runs the game in its own window (`UnrealEditor.exe SAM3D.uproject -game`); the engine is `D:\UE_5.8` unless
`UE_ROOT` says otherwise. When the game's code (`simcore/include`, `unreal/SAM3D/Source`) is newer than its build, it
builds first without being asked: an old build reads the new data with the old loaders and the missions menu says "The
missions don't load: ... unknown key". The lessons play on the Kesmark test range, which needs no Cesium token or
internet. Playing from the editor (Play) works too, but there the editor keeps a few F keys of its own (F8 ejects from
the vehicle, F11 the immersive view): use the standalone game for the full set of views.

**Playing while the code is being worked on.** `play.ps1` plays the checkout it is in, so while its code is being edited
(by Claude or another session) it may not build, or it waits on someone else's build or stops at an open editor's Live
Coding. `play_latest.ps1` plays a copy of its own instead: a second checkout beside this one, `C:\dev\SAM3D-play` (a git
worktree), brought up to the newest commit of the branch this checkout is on and built there. Work not yet committed
never reaches it; when the newest commit doesn't build, the copy goes back to the last one that did.

```
.\tools\play_latest.ps1 -Tutorial           # the newest commit; the same options as play.ps1
.\tools\play_latest.ps1 -NoUpdate           # the copy as it is, at once
.\tools\play_latest.ps1 -UpdateOnly         # bring it up to date and build it, without playing
.\tools\play_latest.ps1 -Ref main           # another branch or commit
```

The first run makes the copy and builds it from nothing (about 12 minutes and 3 GB); later runs build only what
changed. Close the copy's game before updating it. The copy keeps its own `Saved` folder (settings, logs, campaign
saves), and isn't for editing: an update overwrites it. `play.ps1 -NoBuild` plays this checkout's build as it is.

## The missions menu

Up/Down a mission, H the helper (Off, Hints, On: below), T the time of day (Shift+T back), Enter (or Start) to choose
who to play, Q to quit. The time of day is the mission's own, dawn, day, dusk, night or an hour (`,` and `.` move it by
half an hour), each by the sun at the mission's place and date: the TV sees only by day and in twilight, the battery
signals by lamps and marches by night in the dark, and the sky follows the same sun (docs/LIGHT.md). The lessons, the
battles on their dates and the air war's raids hold their own time. Choosing
shows the mission's crew: every crewman of its vehicles, in command or in the crew, with his duties under the one chosen,
and outside with no seat. Up/Down or 1-9 a crewman, Enter, Play or a second click on him to play, Esc or Back to the
missions. (Left/Right on the mission's page still pick where to start.) The groups:

| Group | What it is |
|---|---|
| **Tutorial** | Start here (the camera, the cabin, the controls), then a lesson for each seat of the Osa. |
| Missions | NPC commanders run the crew and the battery by the drill. Take a seat and do your part, or command. The HARM drill and the Shrike drill are the ARM threat: in the senior operator's seat watch the scope for a small fast mark coming straight at you, or a target that came at you turning away, and call it; in the commander's, everything off once your missile in the air has burst. |
| Drills | Scripted shoots: the scenario gives the orders. Watch, or take a seat and keep up. |
| Ranges and history | Range days and the Osa's battles. |
| Air war | Raids planned by the enemy air command (and the campaign screen). |
| Test range | The Kesmark map with a raid at the bridges; the dynamic campaign test, the capital's air defences under endless waves of every aircraft (docs/DYNAMIC_CAMPAIGN_TEST.md). |

## The campaign

The menu's Campaign box (track O, docs/campaign/12_ORDERS_MAPS_AND_THE_CAMPAIGN.md): 1-4 a new campaign against that
enemy (for now only the rebels; the others come with their districts), then who you play in the battery's PU-12M; C
continues the saved one. The war is one long battery mission from the regiment's evening briefing on its first day,
with the enemy's air war on the same clock: its raids come when its officers send them, and you learn only what reaches
your seat. It is saved at each evening briefing (19:00, once the sky is clear), in `Saved/Campaign/campaign.json`.
In the pause menu (Esc), W waits: time runs at `sam3d.WaitScale` (360 times by default, 1 to 600) until something
reaches you (a word heard at your seat, a new contact, a new mark on the board) or the next briefing's save; Esc stops
it. A frame steps the simulation for at most `sam3d.StepBudgetMs` (30 ms): on a slower machine the wait runs as fast as
it can and the game keeps drawing and answering keys. R goes back to the last save, M to the menu. Shift+1-4 and Shift+C open the air war's old campaign screen, now the
developer's view. The Osa's seats are not in the campaign yet.

## The helper

Turn it on in the missions menu (H; kept for every mission) or in a mission (H, also in the pause menu). It shows the move
the crewman in your seat would make now, the way a lesson shows its step but without the lesson's card: the control
pulses green, the crew menu's line is green for an order or report, at the post the target's number is starred, and a
line at the top says what and why. *On* shows it at once, *Hints* once you hesitate longer than your seat's crewman
would, *Watch the crewman* (H in the cabin) what the NPC at a seat you haven't taken does next. N lets it make the move
for you. In command it is the NPC commander thinking in your place: his next order. `docs/crew/14_HELPER.md`.

## The lessons

Eleven lessons, first in the missions menu (`docs/TUTORIALS.md` lists what each teaches). Start with **Start here**: the
camera, the views, the cabin, and one of each kind of control. Then the seats, in any order: **the driver**, **the
operator**, **the senior operator**, **the deputy commander**, and **the commander, in command**. Each seat lesson puts
you in that seat of the Osa 21, cold at a halt by the Kesmark bridges, with the rest of the crew at their posts. It
shows you your panels first, then takes you through your part of the drill one switch at a time, from «К бою!»
(action stations) to the launch at a practice drone. The commander's orders come when you are ready for them. In
the commander's own lesson the battery's PU-12M is on the battery net: you turn your A-1 between the intercom (ВС) and
the net (Р-123), report the vehicle ready, and read back the target the battery commander gives you.
Then the **PU-12M**, the battery's command post, seat by seat: the driver-electrician (the AB-1 generator), the
radiotelephone operator (the radios, the mast, the telecode's path, every message written in the journal, the sets
kept on frequency when a net moves or is jammed), the squad leader (orienting the post, the radio data, the check of
communications),
the operator-plotter (the air-picture net in his headset onto the board, each new target called aloud to the commander) and the battery commander (deploying the post, his
RTK-1, the regiment's ПТ-1 group read by hand against the talk table on his desk, a target to a launcher with the DT-2
marker and the ДХ keys and its read-back, the battery net out of jamming, a telephone line answered).

**Headsets, boxes and lines.** Every crewman wears a шлемофон plugged into his box (docs/crew/12_COMMUNICATIONS.md). With
it off (J) you hear only voices in the cabin, and not every one over the turbine: no intercom, no radio, no telephone.
The box at your seat decides what your headset is on: the intercom, or a radio (K and Shift+K turn it; on a radio you
still hear the intercom). The Osa's commander has the A-1 (intercom or one of the two R-123M), the deputy the A-2, the
driver the ПВ; the senior operator and the operator are on the intercom. In the PU-12M the commander's RTK-1 talks on one
set and listens to a second, and has five telephone lines; the PVS-1 (radiotelephonist), PVS-2 (squad leader) and PVS-3
(driver) each pick the intercom or a set; the plotter's headset is a second one on PVS-1, so he hears what the
radiotelephonist's box is turned to. The radiotelephonist writes every message his radios bring into the journal open on
his table: click the page and it comes up before your eyes; the oldest message you heard stands on its line, its words
printed, a box for each group of digits: type them as you heard them (Backspace rubs out, Tab the next box, Enter writes
the line, S the short form: the number and the time only; Esc puts the page down). One not written within half a minute
is lost; what you write is what the page says, and the plotter plots a report he missed as the page has it. The radio
lines on the screen fade in seconds: a missed report is found again only on that page (anyone may click it to read). A ringing line or the Osa's TA-57: Y answers, Y again
puts it down. The bottom left of the screen shows your headset, your box and the sets it reaches (● alive), a call and
a ringing line; the radio log above it shows only what your seat heard. Only a headset on a set hears its hiss between
the words; the set's ШУМЫ (the noise suppressor) silences it, at the cost of some range.

**The papers.** On the radiotelephonist's table lie his radio data (each net's frequencies by number, the call signs, the
changes as Ч+minutes, the telecode channel, the lines); on the commander's desk the talk tables (ПТ-1, and the signal table
ПТ-2 with its flares). They are paper, in Russian as issued, and as light or dark as the cabin round them.

**On the march** the battery keeps radio silence but for fire control (the 1991 textbook): the battery commander's march
orders reach the column as flag signals (lamps at night), and the post's orders on its nets are refused until the battery
has to fight. A raid within reach opens the radio again.

In the PU-12M the plotting board folds on its hinge; the operator-plotter swings it open by its latch. He writes on it
what the regiment reads out on the air-picture net, square by square, out to 200 km (the IT-45 is the battery
commander's: the plotter doesn't copy it): with the cross on the board the mouse wheel picks the number of a report
heard (a small chip beside the cross), a click writes it there. Within
5 cm of the right square the mark is exact; further off it lands off the target. The air-picture lines fade in a few
seconds: remember the square. He calls each new target to the commander aloud as he writes it (Caps Lock, then «Новая цель …»,
filled in from the board), and a turn or a lost target the same way: the NPC commander has a new target from that call,
or only half a minute later from his own look at the board, and a report left unsaid for two minutes is missed in the
debrief. The battery commander
reads it for warning: his aids line gives each track's range and when it will be here, and the regiment's last
two-digit command. On the ДХ, СВ / Ч / ГР / Н1-Н3 set friend, foe, group and height zone on the target in the window; the
ФР block's КОНТРОЛЬ position puts a training echo on the tube; the switch on the ФР block picks the cabled radar's type.
Radio traffic is spoken through a radio voice and drawn in its net's colour (amber the air picture and the
radiotelephonist's read-out from the journal, cyan the command net, blue the battery net, violet the regiment's net, green the covered
regiment's, pale yellow a telephone line). docs/research/PLOTTING_BOARD_2026-10.md.

How a step works:

- **The card** (top right) says where you are (the lesson, the chapter, step n of N), what to do, the control and the
  position to set it to (or the order or report to give), why, and the keys. Its last line always says what happens
  next: *Enter: continue* to read on, *Your move*, or *Waiting for ...* when the drill isn't ready for the move yet.
- **The control is lit**: it pulses green in the cabin with a small lamp on it, a green bracket on the screen marks it
  with the position to set, and an arrow at the edge of the screen points to it when it is out of view. **L** turns
  your head onto it.
- **Only the lit control works** in a seat lesson; anything else says why not. Do the step and the next one comes up,
  with a tick at the top of the screen. A hand wheel shows a gauge: where the wheel is, the mark, which way to turn.
- **Orders and reports**: Caps Lock opens the crew menu, a ring of eight sectors; the sector with the step's line and the
  line itself are green. Point the mouse at it and click (or flick out to it), or press its number; 0 says the green
  line at once. It counts at once; the intercom says it when it is free.
- **Waits** run time faster on their own (the turbine spinning up, the radar warming); it goes back to normal for your
  next move.
- **The instructor** reads each new step aloud (English; `sam3d.InstructorVoice 0` in the console silences him).
- **Backspace** goes back a step to read it again (what was done stays done; Enter goes on). **N** skips a step: the
  instructor does it for you (his ghost hand shows the move), so the drill goes on as if you had.

A headless perfect student plays every lesson through in `simcore/tests/test_tutorial.cpp`; each seat lesson ends with
a launch some 7.5 minutes of sim time in.

## Camera views

As in DCS: each F key is a kind of view, and pressing it again moves to the next of its kind.

| Key | View | Again |
|---|---|---|
| F1 | The cabin, at a crew seat | the next seat |
| F2 | Round your own vehicle | closer / further |
| F3 | Fly-by: the camera waits ahead of what it follows and watches it pass | a new place |
| F4 | Chase, behind what the camera follows | from ahead |
| F5 | The nearest aircraft, seen from your vehicle, the lens closed on it | the next nearest |
| F6 | Your missile in flight (the newest first); it stays where the missile ended | the next missile |
| F7 | Ground units: your vehicle, then the battery's others | the next |
| F8 | Aircraft | the next |
| F10 | Live observer map | return to the previous view |
| F11 | Free camera: W A S D, Q down, E up, Shift faster, wheel the speed | |
| F12 | Every asset in turn, ours and the enemy's: your vehicle, the aircraft, their bombs and missiles, our missiles, the battery's vehicles, then the air defence sites, radars and the map's objects; the label says whose | the next (Shift+F12: the one before) |

Move the mouse to look around in the cabin, on foot and in F11, or to turn the camera in F2, F7, F8 and F12. No button is needed. On the F10 map, right-drag to pan. Use the wheel for camera distance and the F5 lens. F3 and F4 follow the subject of the last camera. For example, F8 then F4 chases the aircraft.

**F10** opens the [live observer map](scenery/PANNONIA_PLAY.md#live-observer-map). It starts with both sides and in-flight missiles. Use the wheel to zoom and right-drag to pan. Click a symbol to select it, click again to cycle through a stack, or press **F** to follow. **Home** finds your vehicle and **End** fits the map to all visible units. **R** starts a two-point ruler. **F10** or **Esc** returns to the preceding view.

The observer views leave the crew's information unchanged. **M** still opens the paper map. The console variable `sam3d.Views` sets the view policy. Use 2 for unrestricted local views, 1 for friendly views only or 0 for the cabin and your own vehicle.

## Time

Ctrl+Z faster (x2 up to x32), Alt+Z slower (to x0.25), Shift+Z normal. The top of the screen shows TIME xN while it
is not 1. The simulation keeps its fixed step; only how many steps a frame runs changes. Single player and the server.

## Every key

| Keys | What |
|---|---|
| F1-F8, F10-F12 | Camera views (above) |
| F9 | The trainer's instructor panel (roadmap 10.3; where the simulation runs: single player or the server) |
| Mouse movement, wheel | Turn the camera, closer / further |
| Ctrl+Z, Alt+Z, Shift+Z | Time faster, slower, normal |
| W / S, A / D, Space | Drive, steer, brake (a halt for the crew): from the driver's seat only in a mission (from the others the commander orders it) |
| C | In and out of the cabin |
| Tab | The next seat |
| Mouse (cabin) | Look round; the cross names the control |
| Left / right click | Switch on, step forward, press / step back |
| Hold left / right on a spring lever | Hold it over (ВЛЕВО — ВПРАВО: left, right); let go and it springs back |
| Click a stepping button | Each click turns its wheel on, round to the first (СВЕТОФИЛЬТР: blue, clear, orange) |
| Drag or wheel on a hand wheel | Turn it; held, your eyes go to the display it is worked against (the scope, the range indicator, the IT-45) and come back when you let go |
| X | Get up and walk in the cabin (W A S D, the mouse looks round, any control in arm's reach works); X by a seat sits you down in it, T then takes it over |
| F | Out of the vehicle and back (your seat taken, T): under a hatch, or in the seat below it, the hatch opens and you climb out onto the roof; at the roof's edge by a wheel, down; on the ground by a wheel, up; on the roof by a hatch, in. Each climb takes its real time, seen from your eyes |
| W A S D, Shift (outside) | Walk on the roof (not past its edges or onto the antenna unit or the mast) or over the ground at the drill pace; Shift runs. Never through the hull |
| Click a job's case inside | A job done outside (the PU-12M's AB-1 set and PAB-2 aiming circle, the Osa's aiming circle): you are walked out to it and do it there. Out there, look at it within 3 m and click |
| T | Take this seat, or give it back |
| Caps Lock | The crew menu, a ring of eight sectors always in the same places (docs/crew/15_TALK.md §5): orders at the commander's seat (with his words on the battery net: his readiness, a read-back), reports at any other. Tap to open and point with the mouse and click, or hold, flick to the sector and on to the line, and let go. 1-8 the places clockwise from the top, 0 the green (advised) line, 9 or the wheel the next page, Backspace back, Tab (commander) whom to order first, Esc close |
| U / I / P | Reply «Есть!» / «Выполнено!» / «Повторите!» (the last line said to you said again) |
| H | The helper: off, hints, on, watch the crewman (kept for the next missions) |
| N | The helper makes its move for you (outside a lesson) |
| J | Your headset on or off |
| K / Shift+K | Turn your intercom box (ВС, РСТ-1..4; the Osa's А-1: off, intercom, radio) |
| Y | Answer a ringing line or telephone; again: put it down |
| 1-9 | Quick crew drills (outside the crew menu) |
| B | In the PU-12M: its plotting board. In a launcher: the designations the crew has heard (the board is in the post), and what your crewman knows of the air from his scope and what he was told |
| V | The other vehicle (a battery link) |
| [ ], 1-5 | PU-12M battery commander: pick a board target, give it to a launcher |
| Wheel, click on the board | PU-12M plotter: pick the number to write, write it where you click |
| G | Every key |
| Enter | A lesson's reading step: continue |
| L | A lesson: look at what the step lights up (from the lesson's seat) |
| N | A lesson: skip a step (the instructor does it) |
| Backspace | A lesson: back a step |
| Esc | Pause: resume, restart, the missions, quit; the debrief at the end |

## Known limits of this test

- Models are placeholders (docs/scenery/): the Osa is boxes outside, the drones orange shapes. The battery's other
  vehicles are drawn on the ground under their sim position (which is at their antennas).
- With the player in command, *К бою!* doesn't switch the deputy commander's TV on, so the crew data's "ready at a
  halt" task never completes and *К бою!* never greys as done (the NPC commander gets there through the drill
  master). The commander's lesson waits for the search radar instead and orders the TV look on its own. The
  engagement doesn't need the TV.
- The lessons are in English; the crew's words are Russian with the English beside them.
- Multiplayer: the views and the lessons are each player's own; time keys work on the server only.
- Frame rate: about 100 fps in every view at 1600x900 on the development PC (19 Oct 2026). If the cabin runs slowly,
  `sam3d.CabinDisplayHz 15` and `sam3d.TvHz 10` in the console (~) lower how often the instruments and the TV redraw.
