# Playtest plan: every seat, the battery's moves and the regiment's tasks

The owner, 11 Dec 2026: "I'm not certain the movement issue was entirely fixed. ... develop a plan to playtest in every
seat, simcore etc and troubleshoot. Develop a plan to ensure the battery and individual OSA movements are working, and
mission changes work as well. If required, develop a more efficient way to playtest."

This plan has three layers, cheapest first. Every check says what passes, as what the player sees or hears in the game
and as what the log or the headless run shows.

1. **simcore** (section 3): the suite, the benches and checks, and **`playtest`**, a headless driver that plays one seat
   of a campaign the way the owner plays it in the game (section 2). Minutes per seat and war; no window.
2. **The game window** (section 6): the same seat in windowed Unreal, at the seat in question, to see what the game
   draws. Only for what layer 1 cannot show (the drawing, the keys, the menus) and to confirm a fix (the owner's rule:
   fixes are seen in the game, not only headless).
3. **The results** (section 8): a table per check, with what was fixed.

## 1. What is played

### 1.1 The seats

| Vehicle | Seat (`<seat>` for `playtest`) | What it does in a move |
|---|---|---|
| Osa 21 (the player's launcher, linked to the post) | `osa:commander` | Hears «К маршу!» / «К бою!» on the battery net, reads it back, orders his crew (stow, march, deploy), reports «к маршу готов» / «к бою готов»; may choose his spot within 1 km of his place (D3) |
| | `osa:deputy_commander` | Stows and deploys the launcher; orients the vehicle (on the commander's Qc) |
| | `osa:senior_operator` | The search radar: off for the march, «Поиск в движении» if ordered, on at the position |
| | `osa:operator` | The tracking radar and the launcher-antenna unit: stowed and locked for the march, unlocked at the position |
| | `osa:driver` | Drives in the column (the battery drives the hull; the driver's own keys W/S/A/D/Space), «Стою!» at halts, the power take-off |
| PU-12M (the battery's post) | `battery_commander` | Gives the battery its orders (march, halts, «К бою!», rest), plans the regiment's task to its ready-by, reports ready to the regiment |
| | `squad_leader` | The post's deployment, the plotting board's crew |
| | `operator` | The plotting board, the ASPD-U |
| | `radio_operator` | Says the orders on the battery and regiment nets, keeps the radio journal |
| | `driver` | Drives the post in the column, the generator |

Launchers 22-24 are NPC launchers of the post's battery (no seat to play); the TZMs and the fuel truck are not playable
(track G). Their moves are watched from every seat's run.

### 1.2 The missions menu

| Group | Entries | How checked |
|---|---|---|
| Lessons (`tutorial`) | 11: the first lesson, five Osa seats, five PU-12M seats | `helper_coverage` plays every mission from every seat; in the game, each lesson to its last step once (6.4) |
| Missions | 17 | `helper_coverage` (every seat against the NPC crew); the four with a battery march in the game (6.3) |
| Drills | 13 | `helper_coverage` |
| Ranges and history | 7 | `helper_coverage` |
| Air war | 7 | `helper_coverage` |
| Test range | 4 | `ground_check` (nothing under the map) and the game's F-views |
| Campaigns | 1-4: the rebels, the neutral neighbour, the Warsaw Pact, NATO | `playtest` from every seat of both vehicles (section 4), then in the game (6.1, 6.2) |

## 2. The faster way: `playtest`

Until now a play test meant launching Unreal windowed, driving it with `tools/ue_remote.py`, pressing N and Esc then W,
and reading `Saved/Logs/SAM3D.log` afterwards: about 10 minutes of setup per seat and war, one game at a time on the PC,
and the log only says what was said, not where each launcher stood. Twenty seats and wars by hand is days.

`simcore/examples/playtest.cpp` plays one seat of a campaign headless, exactly as the game does it:

- it starts or continues the campaign as `USimWorldSubsystem::StartCampaign` does (`NewCampaign`, or a save read with
  `LoadCampaignSaveJson` and `ResumeCampaign`), steps `MissionSession` at the game's 0.05 s, runs the `Director` and
  takes the seams (the game's saves);
- the player in the seat presses N about once a second (the helper's move, the first it can make, passing over waits,
  the driver's halt and blocked moves: `DoHelpMove`), and when N has had nothing to do for 20 s he presses Esc then W,
  waiting until something reaches his seat (the director's wake) or the campaign saves;
- it watches the post's battery (what the game draws round the player) and the player's Osa, and checks M1-M5, T1, F1,
  Z1 and W1 (section 4); exit code 0 when all pass. `--relief h` holds the battery worn from that hour (R1), `--resave`
  continues from the save written at the first seam (D2).

```
simcore\build\Release\playtest.exe data new:warsaw_pact osa:senior_operator 12
simcore\build\Release\playtest.exe data C:\dev\SAM3D-play\unreal\SAM3D\Saved\Campaign\campaign.json osa:commander 24
simcore\build\Release\playtest.exe data new:nato battery_commander 30 --resave      # the day after a save, Continue
simcore\build\Release\playtest.exe data new:rebels osa:driver 12 --npc            # nobody in the seat: the baseline
```

It prints the orders on the battery net with each launcher's times (heard, moved, deployed and how far from its place),
the battery's modes, the tasks, the fuel and the hours the Osa's power was cut, the TZM's runs, the player's N moves and
waits and what woke him, a state line every 10 game minutes, and the checks. A 12-hour day takes 4-25 minutes of wall
time. What it cannot show: the drawing (hulls, the camera, LODs), the keys and menus, the frame budget of the game's wait
(the same steps, only slower in wall time), and memory. Those stay for the game window.

`tools/playtest_matrix.py` runs it over many seats and wars a few at a time and prints the checks as a table (a row a
run, the reasons of each failure under it); without `--runs` it plays all ten seats in all four wars:

```
python tools/playtest_matrix.py --jobs 4                       # 40 runs of 12 game hours: out/playtest/matrix.txt
python tools/playtest_matrix.py --runs my_runs.txt --jobs 4    # a line a run: <name> <new:war | save.json> <seat> [hours] [flags]
```

`tools/playtest_log.py [SAM3D.log]` reads a game's log the same way after a play in the window (section 6): the campaign,
the waits and what woke them, the orders and read-backs, the halts per ten game minutes, the fuel, and whether the game
exited cleanly or its log was cut off.

## 3. simcore

| Check | Command (Release build) | Passes when | Time |
|---|---|---|---|
| S1 the suite | `ctest --test-dir simcore/build -C Release --output-on-failure` (`tools/test.ps1` is not on this branch) | every test passes (`N tests, 0 failed`) | 30-60 min (the build about as long) |
| S2 the helper's coverage | `helper_coverage data docs/crew/generated/helper_coverage.md` | no player row worse than HEAD's (compare with `git show HEAD:docs/crew/generated/helper_coverage.md`, not only the Gaps list) | ~20 min |
| S3 a day of war | `mission_demo --war warsaw_pact 1 1 --hours 24` (and `--war nato`, `rebels`, `neutral`); a campaign's first day: `mission_demo --campaign warsaw_pact data --hours 24` | runs to the end, the battery ready by its ready-by, raids entering live, no session error | ~3 min each |
| S4 nothing under the map | `ground_check data 3600` | no entity under the ground listed | 2-30 min (the testbed's hour is most of it) |
| S5 the roads | `nav_check data 200` | no anchor off the road net, 200 routes found | <1 min |
| S6 `playtest` | section 4, every seat and war | every check PASS | 2-8 min a run |

## 4. Movement and mission changes: the checks

Each check is run by `playtest` and confirmed in the game at the seat named in section 6.

| Id | What | Passes when (headless: `playtest`) | Passes when (in the game) |
|---|---|---|---|
| M1 | Each launcher (21, the player's, and 22-24) leaves with the battery on «К маршу!» | the column moves off within an hour of the march order, and every launcher that heard it moves within 15 min of the column | from F7 (ground units) or F10 (the map above) all four launchers and the post pull out together; at the Osa's seats the hull moves; the log has «К маршу!», the read-back «к маршу, понял» and «к маршу готов» before the first move |
| M2 | Each keeps its place in the column | no launcher more than 5 km from every other vehicle of the battery for 30 min while it marches; fewer than 30 stops in a moving column | the column holds its order on the road; «Стою!» only at the halts, not every few seconds |
| M3 | Each deploys at its place on «К бою!» | within 30 min of the battery's combat formation each launcher is deployed, within 200 m of its place (its slot, or the spot its commander chose) | at the main position the four launchers stand apart in their sectors, radars up; «к бою готов» from each on the net, then the battery's to the regiment |
| M4 | No launcher stuck | no launcher stands 300 m or more from its goal, still, for 20 min while the battery marches or forms up (unless it is away, broken, struck, detached, or waiting its turn) | no launcher left behind in the park or on the road |
| M5 | The player's Osa is where the post's battery has it | the Osa's own hull and the post's vehicle 21 within 5 m all the way | the hull the player sits in and the 21 seen from F7 are the same vehicle, moving together |
| R1 | The march to rest and back (O7: `worn_relieved`) | over several days: the relief given, the battery marches to the regiment's rear, rests, and is given its task back (T1 for each) | at the rest place the battery stands down; the next task's march leaves from there |
| P1 | A march order to a place (`to_place`) | the battery commander plans it on the roads; M1-M4 hold on it (the first task of every war is one: Kesmark barracks to the war's district) | the column takes the roads to the named place |
| Z1 | The TZM's runs and the fuel truck | each TZM run (`order_tzm_run`, for missiles or for fuel) that sets off reaches the technical battery (within 12 h) and is back from it no slower than it went out, plus 1.5 h for the loading; each way's time is listed | the TZM drives off on the roads and returns; the fuel truck or TZM comes alongside at the halt |
| D2 | Moves on day 2 and later, after a save is loaded | `--resave` at the first seam, or a save file: M1-M4 and T1 hold in the continued session | Continue (C) from the save: the battery's next march leaves with every launcher |
| T1 | A new task into a running session (`ScenarioRunner::GiveTask`, `campaign/regiment.hpp`) | each task the regiment gives is planned (`TaskPlan`), its march ordered, and the battery reported ready by its ready-by (or within an hour of it) | the regiment's order heard on the net; the battery commander's new plan and orders; the launchers follow (M1-M4) |
| F1 | Fuel | the player's Osa that asked for fuel is refuelled within an hour of the battery's next stop (on the move the run waits for the halt, `Battery::RequestService`), and never runs dry; the hours its power was cut are listed | the fuel truck or TZM alongside at the halt; the log's `fuel` lines |
| W1 | Waits end | no wait at an Osa seat runs through the Osa's power cut without waking the player; the longest wait is reported (a long quiet one is what the wait is for) | Esc, W: the wait stops at the next word heard, contact, board mark, duty owed, power cut or save (`Campaign: woken at`) |

## 5. The runs

Every seat of both vehicles, in every war, from a new campaign, for 12 game hours (the opening march and the first
position); one 30 h run per war with `--resave` (the day after the save); and the owner's own saves (the day-2 save,
`C:\dev\SAM3D-play\unreal\SAM3D\Saved\Campaign\campaign.json`, backed up first). A seat that fails is run again with
`--npc` to tell a helper gap (the player's N cannot do what the NPC does) from a battery or session fault (it fails
with the NPC crew too).

## 6. In the game window

One game at a time on this PC; launch from PowerShell (Git Bash mangles `/Game` paths); never close a game you did not
start. The game is launched outside the Claude app's process tree (6.5).

`tools/ue_play_seat.py <seat> [--until-h 2] [--scale 16] [--shots F10,F7]` plays the seat in the running window as
`playtest` does headless (the helper's move each second, Esc W when it has none, until a game hour), through Python remote
execution, and takes the screenshots at the end; `tools/playtest_log.py` then reads the game's log. A new campaign
saves at its first task: make the play copy's `Saved/Campaign/campaign.json` read-only for the run (the game logs that
it could not save and goes on) and check it against its backup afterwards. At night the views need `viewmode unlit`.

### 6.1 The Osa's seats in a campaign

`UnrealEditor.exe <uproject> "/Game/Maps/KesmarkRange?SimWar=new:${War}?SimSeat=osa:${Seat}" -game -windowed -ResX=1280 -ResY=720 -log`
(or `?SimWar=continue` for the save). Press N until the helper has nothing, Esc then W; at each wake, N again. Look:
F7 and F10 for the column, F4 behind the Osa. Read the log for «К маршу!», the read-back, «к маршу готов», «Стою!»
(halts only), «к бою готов», `fuel` lines, `Campaign: waiting at` and `Campaign: woken at`.

### 6.2 The PU-12M's seats in a campaign

As 6.1 with `SimSeat=${Seat}` (battery_commander first: he gives the orders by the crew menu or N). Look at the plotting
board (B) and F10; the log's `battery_order` lines and the radio journal.

### 6.3 The missions with a march

`osa_mission_march`, `osa_battery_orders`, `pu12m_battery_march` (to the Lazne woods, `to_place`), `pu12m_mission_cover`:
each from its commander's seat with N, to the end; the debrief's march lines.

### 6.4 The lessons

Each of the 11 to its last step once per release (`tools/play.ps1 -Lesson <seat>`); the lesson's card says done.

### 6.5 Launching so the game survives the Claude app

The owner's game of 11 Dec 2026 did not crash: the Claude desktop app updated itself at 15:22:12 local ("stealth update
after idle timeout"), stopped the session that had launched the game and killed its terminal's process tree, and the
game with it (its log ends at 04:22:15 UTC, 15:22:15 local; no crash report, no Windows error, no memory exhaustion
event). `tools/play.ps1` now starts the game through WMI (`Win32_Process.Create`), outside the job of whatever terminal
ran it, so an app update or a closed terminal no longer takes the game down.

## 7. Leads from the owner's last play (11 Dec 2026)

See section 8's rows L1-L3.

## 8. Results (11 Dec 2026, branch `claude/playtest-plan-6b275c`)

### 8.1 simcore

| Check | Result |
|---|---|
| S1 the suite | PASS: at `a6afb7c` locally, 1 719 tests, 0 failed (60 min; before the session's fixes 1 711, 0 failed); at `0dd9114` the six areas the last fix touches (93 tests) locally; at `aebf747` the CI's macOS and Windows jobs, every ctest entry passed (Windows 15 of 15, 45 min). The CI's Ubuntu job lost its runner mid-build at `aebf747` (GitHub: "lost communication with the server", no log), not a test |
| S2 the helper's coverage | PASS: 360 runs, 28 gaps; no player row worse than HEAD's. The battery commander's improve: in the post's two march missions 1 401 orders fall to 3-4 (8.3, 1), and in its two deploy missions the 51 СЪЁМ presses out of order go (8.3, 7); the deploy's refusals (125, HEAD 115) are all one gap that was already there, «Воздух» to the covered with no way on the net. `docs/crew/generated/helper_coverage.md` regenerated |
| S3 a day of war | PASS on readiness: each war's first day (seed 1, 24 h) runs to its end with no session error, the battery ready 7 min before its ready-by (NATO's second task 9 min before). The Pact's packages enter live (2); the rebels', the neutral's and NATO's seed-1 first day sends none at the battery, the same at the branch's base (`aa44196`), so `mission_demo` exits 1 on its "a package played" check there |
| S4 nothing under the map | PASS: 0 of 16 scenarios with anything under the ground |
| S5 the roads | PASS: 200 of 200 routes, 0.019 ms each; 263 anchors more than 3 km off a road, none cut off |
| S6 `playtest` | the table below |

### 8.2 `playtest`, every seat (12 game hours from a new campaign; the final build)

| Run | M1-M5 | T1 | Z1 | W1 | F1 |
|---|---|---|---|---|---|
| Pact, the Osa's five seats | PASS | PASS | PASS | PASS | FAIL (8.4) |
| Rebels, the post's five seats | PASS | PASS | PASS | PASS | PASS |
| Pact's driver, NATO's squad leader, the neutral's radio operator (16 h) | PASS | PASS | PASS | PASS | FAIL (8.4) |
| The battery commander in all four wars, after 8.3 (7) | PASS | PASS | PASS | PASS | PASS (rebels, neutral), FAIL (Pact, NATO: 8.4) |
| Neutral, the Osa's commander and the battery commander | PASS | PASS (ready-by 15:01, after the 12 h) | PASS | PASS | PASS |
| NATO, the Osa's commander and driver, the battery commander | PASS | PASS (two tasks, the relocation at 5:00) | PASS | PASS | FAIL (8.4) |
| Rebels, the Osa's commander | PASS | PASS | PASS | PASS | PASS |
| Pact, the battery commander | PASS | PASS | PASS | PASS | FAIL (8.4) |
| D2: the owner's day-2 save, the Osa's commander and the battery commander | PASS | PASS | PASS (the TZM's run round the wrecked bridges: 6:51 each way) | PASS | FAIL (8.4) |
| D2: `--resave`, 30 h (NATO battery commander, neutral senior operator) | PASS | PASS (NATO: three tasks, the relocation and O7's help elsewhere) | PASS | PASS | FAIL (8.4) |
| R1: `--relief`, 30 h (rebels battery commander, Pact Osa commander) | PASS (the relief march and back) | PASS | PASS | PASS | PASS (rebels), FAIL (Pact: 8.4) |

Before the fixes (the same runs, the first build): the battery commander's seat failed M1 or T1 in every war (8.3, 1),
the post's radio operator and driver failed T1 (8.3, 2), the Osa's driver said «Топлива половина!» 9 500-13 500 times
a run (8.3, 4), and NATO's relocation and the rebels' relief left 21 an hour behind its battery from the battery
commander's seat (8.3, 5). The Osa's seats passed M1-M5 and T1 from the start: the battery's and the launchers' moves
on «К маршу!» and «К бою!», the column, the places and the mission changes held from every Osa seat in every war.

### 8.3 What was fixed (each with a test)

1. **The post's march never left with a player battery commander.** After «К маршу!» his «Пункт управления
   свернуть!» was owed again every step; following the helper he gave it 28 000-36 000 times, each began the stowing
   afresh, and the column stood forming for ten hours. A player's «Свернуть!» counts as given now
   (`ScenarioRunner::GiveCrewOrder`). Test: `battery mission (14.3): a player battery commander's march leaves` (without
   the fix: «Свернуть!» 4 635 times, the column never off).
2. **Waits slept through what the seat owed.** The director woke a waiting player only on words heard, contacts and
   board marks: the battery commander slept through his own plan's times (the march 1 h 20 min late), the post's radio
   operator through «Свернуть!» (an order on the intercom is a crew callout, so not "heard"), the post's driver through
   «К бою!» and then through his drill's next step. It now wakes on a duty newly owed (`duty`), a drill handed to the
   seat and its next step coming within reach (`drill`), and the vehicle's power cut at the fuel's reserve (`power`;
   lead L2: the owner's senior operator waited through it). Tests: `director: ...` (four).
3. **The TZM never fetched fuel.** Its runs to the technical battery were for missiles only and only a relief refilled
   its 600 l, so from the first day's evening the player's Osa asked for fuel and nobody came (the owner's day-2 save
   had the TZM's fuel at 0). The battery commander now reckons its fuel from what its chief says and sends it «за
   горючим» below `tzm_fuel_low_l` (150 l, `data/command/battery_tactics.json`); the technical battery fills it on the
   run. Test: `supply in the session (17.4): the TZM short of fuel for the launchers goes to the technical battery`.
4. **A player driver's «Топлива половина!» was owed again the step after he said it.** Test: `fuel: a player driver
   calls «Топлива половина!» once`.
5. **The helper showed a player battery commander the combat order at the map table where his NPC gives it by radio**
   (a spread battery, or the ready-by near). The Osa's commander walked 24 min to the post and back and his launcher
   left the relocation (NATO) and the relief march (rebels) an hour after the rest. The duty now names the way the NPC
   would take (`order_battery_combat_order_radio` or `_ground`). Test: `combat order (O3): a player battery commander
   is shown the order the way his NPC would give it`.
6. **The game killed by the Claude app (lead L1).** `tools/play.ps1` starts the game outside the terminal's process
   tree (6.5).
7. **Found in the game window: the battery commander pressed СЪЁМ for 16 game minutes while his post stowed.** The stow
   drill puts the ФР block at КОНТРОЛЬ before the ASPD-U goes off; the block's imitated echo came on the tube and a player
   owed its take-off. СЪЁМ is a button that springs back, so its duty never read as done, and the helper showed it until
   the duty lapsed: 30 s headless at N each game second, 16 game minutes at the game's x16. The ASPD-U went off late,
   the column formed at 1:01:45 (headless 0:44:40) and the battery reported ready 13 min after its ready-by. The same
   lingering duty sat ahead of the next echo's marker duties, so a player following the helper never took off a second
   echo of a cabled radar. A player now owes only the picture's echoes, and an echo taken off settles its duties.
   Test: `command post scenario: a player battery commander stowing is not owed the imitated echo; an echo taken off
   settles its СЪЁМ` (without the fix: the ASPD-U off after 31.4 s and 51 presses; the second echo never taken off).

### 8.4 Still open

- **F1, fuel at a position: fixed (12 Dec 2026, branch `claude/atz-fuel-truck`).** Every Osa at a position runs its
  GTA at 75 l/h and asks for fuel every two hours; the battery's one TZM carried 600 l for the launchers, and its run
  to the technical battery takes 2 h 40 min (NATO) to 6-7 h (the Pact's, round the wrecked Rava bridges) each way, so
  the player's Osa went dark for an hour or more on the first evening of the Pact's and NATO's wars. The four campaign
  batteries now field their ATZ (3800 l; `docs/campaign/10_BRIEFING_FORCES_AND_NATION.md`'s "an ATZ (modelled)"),
  which refuels the launchers and the session's Osa before the TZM, and which the battery commander sends on the
  battery net to the nearest fuel depot once it is under half (roadmap 17.4). `playtest data new:warsaw_pact
  battery_commander 12` and `new:nato`: every check PASS; at a position the ATZ is on its way within a second of the
  Osa's ask (the Pact: asked 10:19:47, tank full 10:39:26; NATO: asked 6:13:55, 8:29:02 and 10:44:09, each full in
  15 min). `tools/playtest_matrix.py --jobs 2`: all 40 runs PASS on every check (M1-M5, T1, F1, Z1, W1). The power
  cuts left come on the march (refuelled at the next halt, as F1 allows): the next item. Left: the ATZ's pump rate and
  capacity from the tanker's own documents (the capacity is its designation's, the pump rate an unsourced estimate),
  and the depots' stocks.
- **Searching on the move drains the tank on a long march: fixed (13 Dec 2026, branch `campaign-next`).** The Osa
  searching on the move burns 100 l/h; from about 225 l at «К маршу!» its power was cut 70-90 min into a march, before
  the first halt (12 600 s, sourced), and it drove on the reserve without its scopes for up to 2.5 h (every war's
  opening march). The launchers now search on the march in turns, the others with their power off
  (`voenizdat_osa_1991` p233, `Battery::SearchesOnMarch`), and a launcher whose gauge is down to its request level gives up its turns for the rest of the march
  (`ScenarioRunner::OwnSearchesOnMarch`): the crew keeps the reserve for the radios and the guidance at the position.
  The opening march's test (`opening march (O6)`) on 10 791 s of march from 232 l: the turbine on 1 662 s, the turns
  given up for the fuel 1 647 s, the power cut on the march 0 s, deployed with 99 l. The search off for a march under no raid warning is now the doctrine's against the Pact and NATO (roadmap 21.3,
  `data/campaign/doctrine.json`). Left: the `playtest` runs' F1 not yet repeated on this build.
- **The game window (section 6)**: 8.5.
- **The cabin (lead L3)**: left to the starting session, as asked.

### 8.5 The game window

The play copy at `a6afb7c`, the rebels' war, the battery commander's seat, played by `tools/ue_play_seat.py` at x16 to
2:00 (the owner's save read-only for the run, unchanged after it):

| Check | Result |
|---|---|
| The march leaves once | PASS: «Пункт управления свернуть!» given once; «К маршу!» at 0:35:44, read back by 21-24 and the TZM, each in its place in the column by 0:45:00 |
| Waits wake on duties | PASS: woken at 19:09 for the preliminary order and 19:35 for the oral combat order (`duty`), at 20:28 for «К бою!», at 20:42 for the commander's radios' drill (`drill`) |
| The battery at its position | PASS: «К бою!» at 1:28:12, 20-24 deployed 1:37:50-1:43:58, «в назначенный район прибыла ... к бою готова» to the regiment at 1:44:15; the PU-12M drawn at its new position with its mast up and the AB-1 set out (F7, unlit) |
| Ready by the ready-by | FAIL, fixed: 13 min late because of 8.3 (7); headless at 1-s N it was in time |
| After 8.3 (7) | PASS: the play copy at `144d905`, the same war and seat: 14 helper moves, 21 waits, no СЪЁМ; «К маршу!» at 0:35:53, the column formed at 0:45:55 (headless 0:44:08), «К бою!» at 1:12:17, 20-24 deployed 1:21:51-1:24:45, «в назначенный район прибыла ... к бою готова» to the regiment at 1:28:36, ready-by 1:31:00 (headless 1:26:33); the TZM refuelled 21 and set up by 1:33:22. F7 (unlit): the PU-12M at its new position, mast up, the AB-1 set out. The owner's save unchanged |
| The waits alone | PASS: a run between them misread the helper's result and asked for the wait after every three seconds even with a move to make; the director's wakes alone still carried the seat through the march, ready at 1:30:31 (`ue_play_seat.py` reads Unreal's Python's success flag since) |

### 8.6 Leads from the owner's play (section 7)

| Lead | Finding |
|---|---|
| L1 the game died at 04:22:15 UTC | not a crash: the Claude app's update killed the session's terminal and the game with it; fixed in `tools/play.ps1` (6.5) |
| L2 the wait's clock jumped 3 676 → 8 144 s; fuel asked at 150 l, power cut at 99 l | the jump is the wait doing its work (nothing reached the seat); the power cut during it now wakes the seat; the fuel: 8.3 (3), 8.4 |
| L3 the cabin's controls | not touched (the starting session's) |
