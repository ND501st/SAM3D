# 13 — Out of the vehicle: hatches, the hull, the ground, and back (roadmap 8.14)

The plan and the design for the crews getting out of their vehicles and back in, standing on the hull, walking the map
and doing jobs outside. The research is `docs/research/MOUNTING_2026-10.md` (20 Oct 2026). It rests on the crew pillars
(`README.md`): nothing is done by "the vehicle", every action has an owner seat, and knowledge moves only through
instruments and voice, which now includes being out of earshot and off the headset.

**The rule:** a crewman's body is always somewhere, and he gets from one place to the next only by the ways the vehicle
has: up from his seat, along the compartment to a hatch, the lid opened, up and out onto the roof, across it to where a
wheel takes him down, and over the ground; back the same way. Every leg takes its time. Nothing teleports, neither the
NPCs nor the player.

## 1. What the sources settle

| Fact | Source | Tier |
|---|---|---|
| The Osa: an entry hatch in the roof; two windscreens, one opened by hand as the crew's emergency exit; an emergency hatch on the engine compartment's roof; a door in the bulkhead | `voenizdat_osa_1991` pp. 173-174 | 1 (owner's exception) |
| The Osa's hatches must not be opened in БР; leave the vehicle only once the readiness to launch is cancelled; not within 10 m of the turbine's exhaust | `voenizdat_osa_1991` p. 207 | 1 |
| The aiming circle 20-50 m ahead of the Osa, 30-40 m ahead of the PU-12M, sighted mutually on the vehicle | `voenizdat_osa_1991` pp. 249-250 | 1 |
| The BTR-60PB's troops get in and out by the roof hatches; two side hatches high near the turret | `fair_btr_compare`, `vk_btr60` | 4 |
| К МАШИНАМ: get out quickly and line up beside the vehicles; ПО МЕСТАМ: get in quickly by the wheels and steps; BTR crews by their hatches, shut once in; a crew in one rank in front of its vehicle, the commander two steps ahead of the right track | `stroevoy_ustav_1993` arts. 145-154 | 1 |
| The pace: 110-120 steps a minute of 70-80 cm; running 165-180 of 85-90 cm | `stroevoy_ustav_1993` art. 31 | 1 |
| The slope: Tobler's hiking function | `tobler_1993` | textbook |
| Vocal effort at 1 m: normal 60, raised 66, loud 72, very loud 78 dB(A) | `iso_9921` | textbook |

Not found and estimated (`data/vehicles/*.json` marks each): the climbing times, the axles' places on the Osa, which
hatch each seat uses by drill, the noise of the machinery, the hull's and an open hatch's loss of a voice.

## 2. The model (simcore)

### 2.1 The vehicle as a body to climb: `data/vehicles/<system>.json`

Loaded with the scenario when the system has one (`ScenarioDef::vehicle`, `simcore/crew_mobility.hpp` `VehicleDef`); the
body frame is the cabin's (x right, y forward, z up, metres, origin on the ground under the reference point).

| Block | What |
|---|---|
| `hull` | The roof's height, the rectangles a man can stand on, the footprint men on the ground walk round |
| `keep_out` | Where he must not stand up top: the Osa's antenna-launcher unit (it turns ±342°, and its radar beam), the PU-12M's mast and roof box |
| `seats` | Where each seat's crewman stands up (the cabin's walk floor) and the points he passes to his hatch (`via_m`: the PU-12M's bench crew squeeze forward past the R-111) |
| `exits` | Each hatch or window: the opening, where he stands under it, where he stands once out (or the ground, `to_ground`), the lid's and the climb's times, the seats that use it, `shut_when` (the conditions under which the drill keeps it shut, with the reason) and `emergency` |
| `ways_down` | Between the hull and the ground: a wheel and a handhold, the top and the bottom, the times down and up |
| `places` | Places round the vehicle: where he stands (`at_m`) and what he faces (`face_m`, the instrument or the set) |
| `jobs` | Console controls worked at a place (and `stay_until`: what holds him there while the work goes on): `nav.pab2` at the PAB-2 35 m ahead, `pwr.ab1_set` and `pwr.ab1_start` at the AB-1 behind, the Osa's `nav.aiming_circle` 35 m ahead |
| `noise` | Machinery that drowns voices while its subsystem runs (the Osa's turbine and diesel, the PU-12M's engines and its AB-1) |
| `lineup` | Where each seat stands for К машинам |

`data/crew/walking.json` holds the man: the pace (walking, running, inside, on the hull, through a wood, the steepest
slope) and how far his voice carries (talking, shouting, the background, the needed ratio, the hull's and a hatch's loss).

### 2.2 A crewman's body over time: `CrewMover`

His body is in one of five places (`BodyPlace`): **seated**, **on his feet inside**, **in a hatch**, **on the hull**, **on the
ground**. A goal (`MoveGoal`: his seat, a place, the line-up, a point on the map, a point on the hull or inside) becomes a
list of legs from where he is:

| Leg | Takes | Moves him |
|---|---|---|
| StandUp | the crew file's `stand_s` | seated → inside |
| CabinWalk | distance at 0.9 m/s | along the compartment, by the seat's `via_m` |
| OpenHatch | the exit's `open_s` (none if it stands open) | — |
| ClimbOut | `climb_out_s` | inside → (in the hatch) → hull, or the ground by a window |
| HullWalk | distance at 0.8 m/s, round a keep-out | across the roof |
| ClimbDown | the way's `down_s` | hull → ground |
| GroundWalk | over the terrain at the pace, the slope and the woods; round the hull | on the map |
| ClimbUp, ClimbIn | `up_s`, `climb_in_s` | ground → hull → inside |
| ShutHatch | `open_s` | the last man in shuts it behind him |
| SitDown | `sit_s` | inside → seated |

Positions on the vehicle are kept in its body frame, so a man on the roof moves with it; on the ground on the map (ENU,
`VehiclePose` converts). A tier's slower hands climb slower: the mover's pace is the tier's reaction time against a
trained man's 1 s (0.7-1.8). He is "inside" (on the intercom, at his instruments) until he is half out of a hatch.

**Exits by the drill.** A crewman leaves by his seat's exit (`stations`). If every exit he may use is shut by the drill
(the Osa in БР with the equipment on), he can't go out, and the runner logs why (p. 207) and tries again every 2 s. The
rule is against leaving: a man already outside comes in to his post by his hatch, and it is shut after him (SAM3D's
reading of p. 207, so the crew chief called back by a target reaches his seat). The emergency exits (the Osa's opening
windscreen) are used only for an emergency goal.

**Not on the traffic side** (`stroevoy_ustav_1993` art. 147, 154: at a road's right edge nobody gets on or off over the
left side). Where the vehicle stands at a road of the scenario's map (within half the road's width and 5 m of its centre
line, SAM3D's estimate for its shoulder and verge: `MapTerrain::NearestRoad`), the side facing the carriageway is the
traffic side (`ScenarioRunner::TrafficSide`; on the centre line, its left). Every mover keeps off it
(`CrewMover::SetKeepOffSide`): his way down and up is by a wheel on the other side, round the roof if his hatch is on the
road's side, and the traffic side's ways only if the vehicle had no other. The player climbing by a wheel on that side
is told to take the other (Unreal). Away from roads no side is kept off.

### 2.3 Jobs outside: a step needs him where it is done

`CrewMember` (procedures.hpp) knows each control's place (`SetOutsideJobs`). When a step's conditions hold and the step
is on a control at a place he isn't at, he goes there first; his reaction time counts from arriving. A step inside needs
him at his seat. He goes out only once the step's conditions hold (not on the march before the halt). **After a job he
stays at its place while its work goes on** (the job's `stay_until`: the squad leader at the aiming circle until the
measurement is done, the driver at the AB-1 until it is lifted down, earthed and cabled); then, if his next step is
inside and still waiting (the GAK running up, the set running up), he walks back and waits at his seat. With nothing to
do he goes back to his seat, unless told to stay (the line-up). The runner (`ScenarioRunner::UpdateMovers`) walks every NPC's body to where his
drill wants it and tells each crew member where his body is.

The first jobs:

| Vehicle | Seat | Job | Place |
|---|---|---|---|
| PU-12M | driver | `pwr.ab1_set`, `pwr.ab1_start` (deploy_power), and back | the AB-1 set, 9 m behind (`csla_pu12_manual`) |
| PU-12M | squad leader | `nav.pab2`, set up and stowed (deploy_orient) | 35 m ahead (p. 249) |
| Osa | commander (crew chief) | `nav.aiming_circle`: `measure_qc` (situational) | 35 m ahead (p. 250) |

The switches stay where they were in the cabins (the cases): for the player they are where the job is started from
(§3).

**The crew chief's compass survey is his walk** (roadmap 6.5, `orientation.hpp`; built 30 Oct 2026). The Osa's
orientation data names the drill that is the survey (`survey_procedure`: `measure_qc`), the measurement it waits for
(`survey_subsystem`: `qc_measured`) and a drill that stows the instrument when he breaks off (`survey_break_procedure`:
`break_off_qc`). An NPC crew chief takes it at a halt once his own seat has nothing in hand (his orders and his set
first, `NpcSurvey` after his think), not while the crew is lined up and not while he can't get out (БР). He walks out
by his hatch and a wheel to the aiming circle 35 m ahead, sets it up, and the survey runs from that moment to the
console's reading (`qc_measured`, 150 s): its Qc, with the survey's error, is then his. He stows it and walks back, and
tells the deputy the Qc (`qc_report`) once the deputy can hear him (`InEarshot`: inside, or near enough outside), so the
deputy's `orient_vehicle` waits for him: about 3.6 minutes from the halt to the deputy hearing it, against 3 minutes in
place before. Stowed before the reading, or left by an NPC called away (К машинам), it gives nothing; moving off spoils
it. Out there he hears neither the intercom nor the reports, and no shout carries to him over the turbine: the first
NPC inside who knows of a target signals him back by flag or lamp (pp. 232-239 for the signals; who and when: SAM3D;
the signaller is not drawn at his hatch), and he stows the aiming circle and comes back to his post; the crew fights in
the gyro's frame as it is. A player crew chief is handed no drill: after К бою the helper has him out to set the aiming
circle up and, once read, stow it (`SeatDuty::Control`).

### 2.4 The voice outside

A man out of the vehicle is off his box (the headset's lead doesn't reach): he hears no intercom, no radio, no call.
What he says goes aloud. `ScenarioRunner::InEarshot(from, to)`: both inside, always (the compartment, as before);
otherwise the speech level at the listener (shouted, 78 dB at 1 m, less 6 dB a doubling of distance, less 25 dB through
the shut hull or 8 dB through an open hatch near the man outside) against the noise there (45 dB in a quiet field, the
machinery running near adding its own) must clear 3 dB. So a shout carries about 30 m in a quiet field, and nobody in
the line-up hears the shut compartment. `CalloutHearers`, `Hear` (what an NPC takes in) and the order path all use it:
an order to a man out of earshot waits until he can hear it.

### 2.5 К машинам and По местам

`ScenarioRunner::OrderDismount` ("К машине!") sends the NPC crew out to their places in the line-up (one rank two steps
ahead of the vehicle, the commander on the right); `OrderMount` ("По местам!") brings them back to their seats, the last
man in shutting his hatch. The line-up hears the commander standing with it; an order from inside the shut vehicle does
not reach it.

Both are orders of the crew data (`order_dismount`, `order_mount` in `data/crew/osa_ak_crew.json` and `pu12m_crew.json`,
actions `dismount` and `mount`), so the order menu offers them: said once on the intercom, then the same work
(`LineUpCrew`, `MountCrew`). The menu greys К машине on a vehicle without a line-up or while the crew is lined up or on
its way there, and По местам while every NPC is in his seat ("уже выполнено").

## 3. The player (Unreal)

The player's body follows the same legs. **Shift+F** follows the whole route in either direction. **X** stops a guided ground walk. See [field detail](FIELD_DETAIL.md) for the paired work.

- **Inside**, X gets him up and walks him (as before). Under a hatch, looking up at it, **F** opens it and climbs out: the
  camera rises through the hatch along the ClimbOut leg (simcore's `PlayerGoTo`, the hull point beside it) and he
  stands on the roof.
- **On the hull**, W A S D walk him on the roof's walkable part (not past its edges, not onto the antenna-launcher unit
  or the mast). At a way down, **F** climbs him down (the ClimbDown leg).
- **On the ground**, W A S D walk him over the terrain at the drill pace, Shift runs; the ground's height under him from
  the world. Near a way down, **F** climbs him up onto the hull; on the hull beside a hatch, **F** climbs him in.
- **A job's switch clicked inside** (the AB-1's, the PAB-2's case) walks him out to its place along the legs, in first
  person, and works it when he is there. Once out, he can also work it there.
- Back inside, X sits him down at the seat he stands by.
- The engine reports his body to simcore every frame (`SetPlayerBody`); from then on a job outside needs him at its
  place (`PlayerJobRefusal`), the intercom doesn't reach him outside, and the NPCs hear him only in earshot.
- The NPC crewmen out of their seats are drawn walking, climbing and working (`USimCrewBodiesComponent`, from
  `ScenarioRunner::CrewBodies` and `simcore::WalkingPose`).
- **Multiplayer**: the server simulates; the client's body goes to the server with each move (the pawn's server call)
  and the bodies mirror.

## 4. Hooks for the later tasks (not built)

An outside task is data: a **place** (where, what he faces) and a **job** (a console control worked there, with its time
as a subsystem's `start_time_s`, and the drill's procedure). The later tasks fit the same form:

| Task | Place(s) | Job | Needs |
|---|---|---|---|
| Laying a field telephone line (P-274) to a launcher or the regiment (`ru_pu12_text`: four lines at 500 m in 25-30 min) | a reel's walk from the vehicle to the far end: a moving place along a line | `line<n>.laid` on the RTK-1's lines (`radio_nets.hpp` LineDef, today taken as laid) | **built (30 Oct 2026), section 4.1** |
| Servicing the AB-1, changing a wheel, the engine | the set, a wheel, the engine deck | maintenance switches | the fault model's repairs |
| A dugout and a command post workspace | surveyed work site | [First playable detail](FIELD_DETAIL.md) | two people, shovels, a delivered timber load for the roof. Camouflage remains open |
| Rest, meals, guard | the vehicle's side, a tent | the battery's routine (halts every 3-4 h, `voenizdat_osa_1991` p. 236) | the time of day |
| Signals on the march by flags and lamps (pp. 232-239) | the commander in his hatch | a signal control | the hatch as a place to stand |

### 4.1 Wire: the PU-12M's lines (built 30 Oct 2026)

The first new task outside. A line of the scenario's `radio_data.lines` with `"laid": false` is laid by the crew:

* **The far end** is a place that is not the vehicle's: the job's place `line:<n>` (`data/vehicles/pu12m.json`) is line n's
  far set, the scenario's `far_end`, else beside the battery's vehicle of that call sign or the cabled radar, `far_set_m`
  (8 m, estimate) short of it on the post's side (`ScenarioRunner::LineFarEnd`). The regiment's line has none: it is laid
  from the regiment.
* **The order**: «Линии проложить!» (`order_lay_lines`, the menu's "Battery net and lines"). Its drills are `lay_line1..4`,
  one man to a line (the driver, the squad leader, the radiotelephonist, the plotter: SAM3D's choice, since the norm's seven
  minutes for four lines of 500 m allow one line a man at the laying pace); only the lines the crew can lay now are given
  (`ProcedureWanted`): not one laid, one with no far end of ours or one beyond the cable (the run a tenth over the straight
  line, at most `cable_m`, 500 m). The NPC commander gives it once the post is deployed (`ready_halted`).
* **The walk**: he goes out to `line:<n>` as to any job, and on the ground no faster than the cable is paid out (the
  `wire.lay_mps`, 1.2 m/s, `ru_pu12_text`; `MoveGoal::max_mps`). The cable follows him: a point every 5 m, its length the way
  he walked (`ScenarioRunner::Wires`). At the far end the run is out (the input `line<n>_run`); he connects the far set
  (`wire.line<n>` worked there), stays while it is connected (`line<n>_laid`, 20 s, estimate), rings the post on it
  («Линия проложена. Проверка связи.», answered at the RTK-1) and walks back at his own pace.
* **The line** is laid while `line<n>_laid` is ready (`ScenarioRunner::LineLaid`): only then do its calls ring, a
  designation go by it and the radar's crew ring on it. A scenario's laid lines start so (`StartLines`).
* **The player** at a layer's seat clicks the line's switch in the cabin and is walked out along it at the laying pace;
  arrived, the switch is worked there. Walking to the far end by himself lays no cable, and the job refuses him.

In `pu12m_deploy_wire.json` (four lines to far sets 446 m out, `test_crew_mobility.cpp`) the post is deployed at 1060 s;
the four men are out by 1069 s, each pays out 443-445 m of cable (89-90 points) at no more than 1.20 m/s, the lines are
laid at 1464-1468 s (about 400 s from the order), the check calls ring and are answered, and the men are back in their
seats by 1796 s, inside the norm's 25 minutes (1500 s) from the halt.

A job now holds its man at its place after his drill's last step while the work he started there is under way (a
`stay_until` subsystem starting, `CrewMember::WorkUnderWay`): a one-step drill (the line's connection, the radar cable at
its drum) no longer lets him walk off before it is done.

Left: winding the lines back in when the post leaves (the cable stays on the ground); Unreal drawing the cable on the ground
(`Wires()` has its points); a line cut by fire or vehicles and its repair; the free men sent before the post is deployed.

**Planned** (the battery's war, `docs/campaign/07_BETWEEN_FIGHTS.md`, roadmap phase 20): the battery's activities between
fights (maintenance, rest, meals, digging, wire, guard, briefings) run as jobs at places in this form, and the time to
readiness is computed from where every person is and the legs to their seat.

## 5. Status and what is next

| Step | Status |
|---|---|
| Research (`docs/research/MOUNTING_2026-10.md`) | done |
| `simcore/crew_mobility.hpp`: the data, the pace, the voice, the mover; `CrewMember` jobs; the runner's movers, earshot, К машинам / По местам | done, `simcore/tests/test_crew_mobility.cpp` |
| The vehicles' files (Osa, PU-12M) and the first jobs | done (times estimated) |
| Unreal: the player through the hatch, on the hull, down, over the ground, back; NPCs drawn walking; the job switches walk him out | done, to be tested in the game |
| The order menu's К машине / По местам | done |
| The drill master knowing the walk: its ideal run walks a man out to a job and back, a job's cost counts the way (`DrillMaster::SetOutside`, the runner's `WaySeconds`) | done 29 Oct 2026, `test_crew_mobility.cpp` |
| The lessons knowing the walk: a step worked outside says where the learner must go (out to the job's place, back in for a control inside), the card shows it, L leads him to a job's place, and the instructor (N) leads him there before working it (`TutorialStatus::away`, `TutorialGuide::Lead`; `docs/TUTORIALS.md`) | done 30 Oct 2026, `test_tutorial.cpp` |
| The dismount on the safe side of a road: at a road of the map the crew gets down and up away from the traffic (section 2.2) | done 30 Oct 2026, `test_crew_mobility.cpp` |
| Wire laying as the first new outside task: the PU-12M's lines paid out to their far ends (section 4.1) | done 30 Oct 2026, `test_crew_mobility.cpp`, `pu12m_deploy_wire.json` |
| The crew chief's compass survey as his walk out to the aiming circle and back, the Qc told once he is heard; a man outside comes in through a hatch combat work keeps shut (sections 2.2, 2.3) | done 30 Oct 2026, `test_orientation.cpp`, `test_crew_mobility.cpp` |
