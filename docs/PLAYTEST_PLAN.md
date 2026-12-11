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

## 8. Results

(Filled in as the runs are made.)
