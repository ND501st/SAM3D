# Unreal project (`unreal/SAM3D`)

A C++ Unreal Engine 5.8 project that links the header-only `simcore` library from the repo root. It uses the
Cesium for Unreal plugin (the 5.8 build from Fab) for real terrain.

## Build

The module builds from the command line without opening the editor (close any running editor first; Live Coding
blocks command-line builds):

```
D:\UE_5.8\Engine\Build\BatchFiles\Build.bat SAM3DEditor Win64 Development -Project=C:\dev\SAM3D\unreal\SAM3D\SAM3D.uproject -WaitMutex -NoHotReload
```

Or double-click `SAM3D.uproject` and let Unreal compile it.

## Unreal MCP (for Claude Code)

The project enables Epic's **Unreal MCP** (`ModelContextProtocol`, experimental, UE 5.8+) and **All Toolsets**
plugins. With the editor open, the MCP server listens on `http://127.0.0.1:8000/mcp` (this PC only, no
authentication). Claude Code reaches it through `.mcp.json` at the repo root, which starts
`tools/unreal_mcp_proxy.py` as the `unreal-mcp` server: a small stdio proxy that is always connected and passes
requests on to the editor while it is open. Python remote execution (`tools/ue_remote.py`) stays on alongside it.

The server starts with the editor: `Config/DefaultEditorPerProjectUserSettings.ini` (in git) sets
`bAutoStartServer=True`, so every checkout and worktree has it. (The same switch is **Edit → Editor Preferences →
General → Model Context Protocol → Auto Start Server**; a user's own choice there overrides the default. It is
read once at editor start-up, so change it, then restart the editor.) If the server is ever off, run
`ModelContextProtocol.StartServer` in the editor console.

Order doesn't matter: Claude Code connects to its MCP servers once, when a session starts, and does not retry, so
the proxy stands in for the editor. It checks for the editor every 5 s and, when it comes up, restarts or closes,
tells Claude Code to fetch the tool list again; the editor's tools appear and vanish by themselves (no `/mcp`
reconnect, which the desktop app doesn't offer anyway). Its own tool `proxy_status` says whether the editor is
reachable. Only one editor can hold port 8000, and a session talks to whichever project's editor owns it: check the
editor is the checkout you mean (a worktree has its own `Binaries/` and `Saved/`; the Cesium ion token is also per
checkout and not in git).

### Working in the live editor

Rules for Claude (or anyone) changing the project through the MCP, from tests of this workflow
(`docs/research/TOOLING_POSTS_2026-11.md`). One of its tools runs Python in the editor with full access, and its edits
are not always undoable.

1. **Commit first.** Save and commit before a session, and at every gate passed.
2. **One system per request**, with what "done" means (a check that can be run or seen), what must not change, and a
   report of every asset and Blueprint created or changed.
3. **No silent workarounds.** If a tool is missing or fails, stop and say so. In one published test a request for a
   procedural city came back as hand-placed meshes.
4. **The map is never placed by hand.** Where trees, fields, roads and buildings stand is simcore's data, drawn by
   `ASimMapActor` (`docs/scenery/TERRAIN_ROADMAP.md` rule 4): something placed in the editor is not in the sight lines
   and not on the other clients. The editor is for inspecting, materials, imported assets, screenshots and logs.
5. **Check after every batch**: each tool's own status (many report failure quietly in their reply), then a
   screenshot and the Output Log's new errors. A successful call does not mean the result is right.
6. **Not while playing or compiling.** Stop Play before asking for changes; send nothing while C++ or shaders compile.
7. **A bug** is reported as steps, expected and actual, and its cause found before anything is changed. After two
   failed fixes, go back to the last commit and ask again in a smaller piece.
8. **Never change the terrain, the lighting and a character in one request.**

## Time compression

`sam3d.TimeScale <x>` (console variable; also `USimWorldSubsystem::SetTimeScale`) runs sim time faster or slower than
real time, from 0.25 to 32. A cold start takes minutes (roadmap 6.2: 3.8 min switch-on, 3.0 min function check), so
`sam3d.TimeScale 8` gets through it in under a minute. The sim stays on its fixed step; only how many steps a frame
runs changes. A frame spends at most `sam3d.StepBudgetMs` (30 ms by default, 8 to 250) stepping it: past that the
frame's remaining sim time is let go, so time compression and the campaign's wait (`sam3d.WaitScale`) run as fast as the
machine allows and the game keeps drawing and answering keys.

## Cabin audio

`USimCrewAudioComponent` (on the Osa vehicle, roadmap 7.7) plays what the commander's headset carries
(`simcore::HeadsetSoundNow`): the R-123M's hiss when his A-1 is on Р-123 and the set works, shut off by ШУМЫ (the
noise suppressor) and quietened under a carrier (a report on the net, our own transmission: the R-124 sidetone), and the
1 kHz call tone of ТОН. ВЫЗОВ, synthesised. The words themselves are the crew's voices (`USimCrewVoiceComponent`,
roadmap 8.10). `sam3d.Audio 0` silences the headset's hiss and tone.

## Weapons' effects and sound (docs/fx/)

`USimFxSubsystem` reads the running scenario's presentation feed (`ScenarioRunner::Fx()`) with its own cursor and draws
what happened: missile smoke trails and contrails as ribbons, explosions, dust, fire and smoke as camera-facing sprites in
a few instanced meshes, flashes lighting the smoke from a small pool of point lights, scorch decals, tracers and flak,
bombs falling on their paths and wrecks falling burning (the entity actors follow `GetWreckPose`). An explosion is a full
particle effect over `sam3d.fx.FullPx` pixels on the largest view (the camera or the TV sight), a 2D impostor down to
`sam3d.fx.ImpostorPx`, a glow at night below that, and nothing past `sam3d.fx.MaxRange` or the weather's visibility;
nothing spawns outside the views. `USimFxAudioSubsystem` plays every aircraft's engine, motors, explosions, gun bursts
and sonic booms at their retarded time, with Doppler, the air's absorption as a low-pass and the cabin's muffling,
only the loudest `sam3d.fx.MaxVoices`. Budgets: `sam3d.fx.MaxSprites`, `MaxRibbons`, `MaxLights`, `MaxDecals`,
`MaxMunitions`; `sam3d.fx.Enable 0` and `sam3d.fx.Audio 0` turn them off; `stat SAM3DFx` shows the counts and times.
The materials, textures and sounds under `/Game/SAM3D/FX` are made by `tools/ue_make_fx_assets.py` from `art/fx/`
(generated by `tools/fx_textures.py` and `tools/fx_sounds.py`). Photographs: `-SimFxShots=<folder>` plays
`scenarios/osa_practice.json` in place of the level's own scenario (or `-SimScenario=scenarios/<file>.json` when given;
add `-SimFxShotsNight` for night and `-SimFxShotsOnly=a+b` for some subjects) sets up standard shots, writes them, logs each subject's effects and sound
cost (mean and peak ms, the most sprites, ribbons and lights) and quits; automation tests `SAM3D.Fx.*` run headless.

The air battle (roadmap B13) is drawn from the same feed and the entities: our fighters with our models (a scenario's
`"air_fight"` fighter with no model of its own is drawn as its type when it is the enemy's), every member of a flight
banked by simcore's bank, a flare salvo as bright points falling and burning out with their smoke, a chaff salvo as a
pale cloud blooming behind the aircraft and drifting on the wind, jettisoned stores and drop tanks tumbling down inert
(`FSimMunitionModels`), air-to-air missiles shaped from `munitions.json` with the missiles' smoke and motor, chasing their
target until their end (a hit bursts on it; a miss flies on and destroys itself), a fighter's gun burst as tracers from
its nose; heard as flare pops, the missile's launch and motor, its burst and the gun's loop (`USimFxAudioSubsystem`). The
enemy's calls are never played: they reach the player only through our intercept post's report on the battery net
(`command/intercept.hpp`). The tuning is `data/fx/effects.json`'s `air_battle`; the tests `SAM3D.Fx.AirBattle` and
`SAM3D.Fx.World.MunitionMeshes`. Photographs: `-SimAirShots=<folder>`, only watching, photographs close to the aircraft
the first banked aircraft, flight in formation (over the hindmost member's shoulder, the others beyond it), fighter of
ours, our own 9M33 in flight, flare salvo, chaff salvo, jettison, air-to-air launch and end, and air gun burst
(`shot_air_<what>_<delay>s.png`, the log naming each aircraft's model, side and bank). With no `-SimScenario` it plays
two scenarios in one run: `scenarios/air_battle_shots.json` for all but the flares, then `scenarios/air_battle_flares.json`
(NATO's waves low over a Strela-2 team, whose launch the pilots answer with flares; no IR SAM fires in the first). Each
plays until its subjects are taken, it ends, or `-SimAirShotsMaxS=<s>` (default 900) of it have passed; then the check
quits, logging the subjects it never saw (gun bursts come only when a fight closes to gun range). A `-SimScenario=` given
is played alone for every subject. From PowerShell:

```powershell
& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "C:\dev\SAM3D\unreal\SAM3D\SAM3D.uproject" -game -RenderOffscreen -ResX=1280 -ResY=720 -SimAirShots=C:/dev/SAM3D/out/air_shots -log
```

## First level: Osa practice scenario on Cesium terrain

The level is in the repository (`Content/Maps/OsaPractice`, stored with Git LFS: run `git lfs install` once per
clone) and the editor opens it on startup. It holds a `CesiumGeoreference`, Cesium World Terrain with Bing Maps
aerial imagery, a `CesiumSunSky` and a **Sim Scenario Director** (scenario `scenarios/osa_practice_em.json`: the practice shoot with the EM layer behind the radars, since 16 Oct 2026; terrain
tileset set). Don't place a Sim Osa Vehicle in it: the director spawns the player's.

1. Open `SAM3D.uproject`.
2. **Window → Cesium** and sign in to Cesium ion once per machine (or paste your own token). The token is saved under
   `Content/CesiumSettings/`, which git ignores; the level itself holds none.
3. Press **Play**. The director loads the scenario, moves the georeference origin onto the scenario origin
   (46.9° N, 19.7° E), samples terrain heights for the simulation after a few seconds, spawns the Osa placeholder
   at the unit's position and gives you control of it, and spawns a cone for the target drone.

**The missions menu** (roadmap M2: play without the editor). The game itself (`UnrealEditor.exe SAM3D.uproject -game`,
or a packaged build) opens on the missions menu instead of the director's scenario; the editor's Play keeps playing the
director's ScenarioFile (set the director's **Mission Menu** to Always to see the menu there too).

- The list is `data/scenarios/missions.json` (`simcore/missions.hpp`): the missions, where NPC commanders run the crew
  and the battery, and the drills, where the scenario gives the orders. The selected one shows its scenario's name and
  description and where you start: the vehicle (the Osa or the PU-12M in the battery link) and the seat. The
  commander's seat is the game's "in command" half and any other seat "in the crew"; "outside" starts you outside the
  vehicle. Up/Down a mission, Left/Right where to start, Enter (or Start) to play, Q to quit.
- **The time of day** (roadmap R7, `docs/LIGHT.md`): T (Shift+T back) turns the mission's own time, dawn, day, dusk,
  night or an hour (`,` `.` by half an hour), labelled by the scenario's sun ("Dusk 17:08"); a mission whose entry holds
  its time ("time": "fixed") shows it and offers nothing. The choice goes as `?SimTime=<preset>[?SimHour=<h>]`
  (`ASimMissionMenuHUD::TimeOptionsFor`); `USimWorldSubsystem::LoadScenario` applies it (`simcore::ApplyTimeChoice`, both
  halves of a battery link) and logs "Time of day: ...". `-SimTime=`/`-SimHour=` on the command line do the same, even
  for a held mission (a developer's override); `-SimFxShotsNight` loads at night. `ASimSkyWeatherActor` turns its sun by
  the scenario's sky clock (`GetSkyClock`, `GetSunNow`), its own DayOfYear/LocalTimeHours only an editor fallback; on a
  level without it (OsaPractice) the director turns the level's atmosphere sun once a second if it is Movable, and logs
  a warning if it is not (making it Movable is a level edit). A restart (R) reuses the URL, so the time chosen holds.
- Starting reopens the level with `?SimMission=<id>[?SimVehicle=post][?SimSeat=<station>]`
  (`ASimMissionMenuHUD::OptionsFor`). The director plays `scenarios/<id>.json` and puts you in that seat
  (`ASimOsaVehicle::StartInSeat`: into the cabin, the seat taken from its NPC). A mission from the menu shows no
  engineering lines, only the HUD's radio lines.
- **Esc** in a mission opens its menu: the sim pauses (single player); Enter back to the mission, R restart, M the
  missions (`?SimMenu`), Q quit. When the scenario ends, a banner says so and the menu shows the debrief's totals and
  the crew's grades. A networked game only resumes or quits, and runs on meanwhile.
- Scripted check: `-SimMenuTest=<folder> -SimMenuPick=<mission>:<vehicle>:<seat>` photographs the menu (`menu.png`,
  `menu_pick.png`), starts the pick, photographs the player's first view (`started.png`) and the mission's menu
  (`mission_menu.png`), then quits, logging each view's frame rate and game, render and GPU times and checking the view mode stayed lit
(`-SimViewShotLast=N`: only the last N views, the cabin's).

Performance (19 Oct 2026, the tutorial at 1600x900: about 100 fps in every view, from 9): the cabin's instruments are
drawn only while the camera is in the cabin, at most `sam3d.CabinDisplayHz` times a second (default 30), and only when
their picture changes (a dial, a meter, a tube switched off); all their lines, rings and discs go to the canvas as one
triangle list per picture (each canvas item costs the render thread a draw of its own); the search scope's scale is
drawn once. The TOV monitor films the world at `sam3d.TvHz` (default 15) while it is on and the camera is in the cabin.
`sam3d.CabinDisplaySkipKinds` (a bit mask of display kinds) is there to find the next expensive one. Test `SAM3D.Missions.Menu`.

**The first playable test** (`docs/PLAYING.md`): `.\tools\play.ps1 -Tutorial` opens the first lesson straight away,
`-Lesson <seat>` a seat's lesson (the missions menu's Tutorial group: `data/tutorials/`, `docs/TUTORIALS.md`). The
lesson's card is `ASimCabinHUD::DrawGuide` (with the bracket or edge arrow on the step's control from
`USimCabinComponent::GetHighlightTarget`, the wheel gauge, the done tick, the menu line); `ASimOsaVehicle::HandleLesson`
takes Enter and L and refuses what a strict lesson doesn't allow (`USimWorldSubsystem::GetTutorialRefusal`); the
instructor's voice is `USimCrewVoiceComponent`. Tests `SAM3D.Missions.Tutorial`, `SAM3D.Missions.SeatLesson`; scripted
check `-SimTutorialAutoplay=<folder>` plays the lesson and photographs each step (`docs/TUTORIALS.md`). The camera views are on the F keys as in DCS (`USimViewComponent`): F1 the cabin and its
seats, F2 your vehicle, F3 fly-by, F4 chase, F5 the nearest aircraft from your vehicle, F6 your missile, F7 the ground
units, F8 the aircraft, F10 the map, F11 a free camera; the same key again for the next of its kind. Ctrl+Z / Alt+Z /
Shift+Z speed time up, slow it, set it back. G shows every key. `Config/DefaultInput.ini` takes the engine's debug view
modes off F1-F5, F9 and F11. Test `SAM3D.Missions.Tutorial`. Scripted check: `-SimViewShots=<folder>` (with
`-SimShotDelay=<s>`, default 15) steps through the views in the running game and photographs each with the HUD, then
quits.

In play:

| Keys | Action |
|---|---|
| W / S, A / D, Space | Drive, steer, brake. Stopping tells the sim the vehicle is at a halt. |
| F1-F8, F10, F11 | Camera views (`docs/PLAYING.md`); move the mouse to turn, scroll to zoom and right-drag on F10 to pan |
| Ctrl+Z, Alt+Z, Shift+Z | Time faster, slower, normal |
| G | Every key |
| 1 | Power up: driver starts the GTA (`power_up`), operator switches on the equipment (`equipment_on`) |
| 2 | Senior operator: search on the march (waits for power) |
| 3 | Come into action at a halt: operator unlocks the АПУ and switches on the drives, driver puts the generator on line, deputy commander orients the vehicle (gyro to the crew chief's Qc, `orient_vehicle`) |
| 4 | Acquire: senior operator with the SOC, deputy commander readies ЦУ АЗ (queued after orienting), operator switches on the SSC |
| 5, 6 | Deputy commander: prepare for firing; launch (both queued) |
| 7 | TV-only engagement: senior operator turns the azimuth, deputy commander does the rest |
| 8 | Stow for the march: operator (SSC off, drives off, АПУ locked), deputy commander, driver |
| 9 | Shut down: senior operator stops the SOC, operator switches the equipment off, driver shuts down the GTA (queued) |
| C | Enter or leave the 3D cabin |

In the cabin (placeholder shapes from `data/cabins/osa_ak.json`):

| Input | Action |
|---|---|
| Mouse | Look around the seat |
| Tab | Next seat: driver, commander, senior operator, operator, deputy commander |
| Left click | Flip a switch or cover, step a selector or key forward, press a button |
| Right click | Step a selector or key back |
| Left drag / scroll on a hand wheel | Turn it (a wheel lock must be released first) |

The instruments work: the SOC scope (sweep, fading echoes, the SSC azimuth line and range gate), the SSC range
indicator (two sweeps and the range counter), the βс and εс dials (lit by their ПОДСВЕТКА switches), the ДЦ
voltmeter, and the TOV monitor, which films the world along the SSC wheels in black and white.

The crosshair names the control under it and its position. Clicks go through the player's procedure tracker
(`USimWorldSubsystem::PlayerSetControl`), so mistakes reach the debrief; only physical refusals (a closed cover,
a key jumping a position) show on screen. The crew keeps working the same switches, so you see their actions too.

The practice scenario also gives the crew these orders itself as the drone approaches (its triggers), so you can
just watch. The status line at the top shows power, the АПУ, the search antenna (it folds for transport), the
radars, missile preparation, the track and the lamps; debrief lines scroll below it (hits green, misses and
faults red) and go to the Output Log (`LogSAM3D`). Driving off with the АПУ unlocked faults it, as in the sim.

**Your Cesium ion token** is saved by the plugin under `Content/CesiumSettings/`, which is git-ignored so it
never reaches the repository.

## The Kesmark test range (no Cesium)

`Content/Maps/KesmarkRange` (made by `tools/ue_build_kesmark_range.py` through the editor commandlet, with the map's
vertex-colour material `/Game/SAM3D/Map/M_SimMapVertexColor`) draws the generated 40 km map
(`data/maps/kesmark_range.json`) and the weather at play time: `ASimMapActor` (ground, ribbons, instanced boxes, in the
scenario's frame, curved with the Earth), `ASimSkyWeatherActor` (sun from `simcore/solar.hpp`, physically based sky with
the day's haze, volumetric cloud on the weather's main layer; `-SimCloudCells` adds the sim's own cloud as boxes), and a
director with Cesium off playing `scenarios/kesmark_range_test.json`. The missions menu's "Test range" opens it.
`docs/TEST_RANGE.md` has the details.

```
UnrealEditor.exe SAM3D.uproject /Game/Maps/KesmarkRange -game -SimScenario=scenarios/kesmark_range_test.json
UnrealEditor.exe SAM3D.uproject /Game/Maps/KesmarkRange -game -RenderOffscreen -SimScenario=scenarios/kesmark_range_test.json -SimMapShots=C:/dev/SAM3D/out/map_shots
```

From Git Bash, pass the level from PowerShell or cmd: Git Bash rewrites `/Game/...` into a Windows path.

Cesium for Unreal 2.30's Gaussian splat subsystem crashed the game when a map was opened again (the missions menu, a
restart): "Assertion failed: Index >= 0" in `UCesiumGaussianSplatSubsystem::Tick`. It keeps raw pointers to its actor
and world across maps, and a new world at the old address made it call `IsValid` on freed memory. SAM3D draws no
Gaussian splats, so `USimWorldSubsystem` stops that subsystem in game worlds (`StopCesiumSplatSubsystem`). Remove the
workaround once a Cesium release tracks those pointers safely.

## Hands-free test run

Tick **Cabin Tour** on the Sim Scenario Director, or start the editor with the environment variable
`SAM3D_CABIN_TOUR=<seconds per view>`. On Play the camera enters the cabin and steps through every seat and a
close-up of every instrument while the scenario plays itself, logging each view (`LogSAM3D: Cabin tour view 4/10 at
t=78 s: Senior operator - SOC indicator`). A run can then be checked from screenshots and the log without the
keyboard. C stops it.

```
set SAM3D_CABIN_TOUR=6
D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe C:\dev\SAM3D\unreal\SAM3D\SAM3D.uproject
```

## Cabin parts library

The cabin's knobs, toggles, lamps, buttons, jacks, sockets, latches and hand wheels are meshes built from code in
Blender: `tools/blender/build_cabin_parts.py` writes `art/cabin_parts/*.fbx` and `cabin_parts.blend`, and
`tools/ue_import_cabin_parts.py` imports them into the open editor as `/Game/SAM3D/Cabin/Parts/SM_*` (all through Git
LFS). Each part is 1 m across at unit scale; the cabin scales and tints it from `data/cabins/<system>.json`, and falls
back to engine basic shapes for any part that isn't imported.

```
"C:\Program Files\Blender Foundation\Blender 4.2\blender.exe" --background --python tools/blender/build_cabin_parts.py -- --preview out/parts_preview.png
python tools/ue_import_cabin_parts.py
```

## Battery support vehicles

Placeholder exteriors (no interiors) for the battery's other vehicles: the TZM 9T217 transloader, the ATZ-3.8-131 fuel
truck and the PU-12M command post, at their published sizes. `tools/blender/build_support_vehicles.py` writes
`art/support_vehicles/SM_*.fbx` (Git LFS); `tools/ue_import_support_vehicles.py` imports them as
`/Game/SAM3D/Vehicles/SM_TZM_9T217`, `SM_ATZ_38_131` and `SM_PU12M` (editor closed, through the commandlet).
`ASimEntityActor::UseVehicleModel` gives battery entities of kind `reload`, `fuel` and `command_post` these meshes and
falls back to a box when one isn't imported. The PU-12M at full detail, with its interior: `docs/PU12_DEVELOPMENT.md`.

```
"C:\Program Files\Blender Foundation\Blender 4.2\blender.exe" --background --python tools/blender/build_support_vehicles.py -- --preview out/support_vehicles
D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe C:/dev/SAM3D/unreal/SAM3D/SAM3D.uproject -run=pythonscript -script="C:/dev/SAM3D/tools/ue_import_support_vehicles.py" -unattended -nullrhi
```

## Scripting the open editor

Python remote execution is on (`Config/DefaultEngine.ini`), so scripts can drive the open editor: start and stop
Play, list, add or delete actors, set properties, save levels, take screenshots.

```
python tools/ue_remote.py "print(unreal.SystemLibrary.get_engine_version())"
python tools/ue_remote.py -f my_script.py
```

`tools/ue_cabin_check.py` uses it to check the cabin with no hands: it restarts Play with the cabin tour (the editor
must run with the tour on), records sim time, equipment, lamps, the track and a screenshot at every view, and writes
`out/cabin_check/<time>/report.md` and the debrief. `--at 70:tov.power=1` moves a control at a sim time.

## Code map

| File | Purpose |
|---|---|
| `Source/SAM3D/Public/SimCoreIncludes.h` | The only place Unreal code includes `simcore` (wrapped in `THIRD_PARTY_INCLUDES_*`). |
| `SimWorldSubsystem` | Runs the simulation at a fixed step: a `simcore::ScenarioRunner` (scenario mode) or the older demo `World`. Console API for Blueprints and C++ (controls, wheels, equipment states and progress, inputs, crew orders), debrief events, Cesium terrain sampling, coordinate conversion. |
| `SimScenarioDirector` | Level actor: loads the scenario, syncs the Cesium georeference, requests terrain, spawns and possesses the player's vehicle, spawns proxies, prints status and debrief. |
| `SimOsaVehicle` | Placeholder drivable Osa (engine box shapes): kinematic driving over the ground, turret follows the tracking antenna's azimuth, search antenna folds with the sim's stowage progress, number keys give crew orders, C enters the cabin. |
| `SimCabinComponent` | Builds the cabin's panels, controls and lamps from the loaded cabin layout and shows the console state on them every frame; tracing, hover text, clicks and wheel turns for the vehicle. |
| `SimCabinDisplayComponent` | One instrument: draws the scope, range indicator, dial or meter into a render target every frame (or films the TV picture with a scene capture) and shows it on a quad on the panel. Uses the ProceduralMeshComponent plugin and the engine's `Widget3DPassThrough_Opaque` material. |
| `SimCabinHUD` | Crosshair, hover text, feedback and key help while in the cabin. |
| `SimMapActor` | Draws a generated map (`simcore/terrain_map.hpp`) in the running scenario's frame: ground tiles with collision, roads/rail/river ribbons, every building, wood block and site part as instanced boxes; around it the whole country (`CountryFile`, `simcore/country_map.hpp`: its ground at 1 km tinted by its land cover, its lakes' surfaces, rivers, roads, railways, pipelines, towns, border) and the nation's assets as basic models (`bDrawAssets`: the running campaign's theatre, else `TheatreFile`). `-SimMapShots=<folder>` photographs it. |
| `SimSkyWeatherActor` | The sun, sky atmosphere, sky light and volumetric cloud from the sim's weather and the sun's place. |
| `SimEntityActor` | Visual proxy for one target or missile. Subclass in Blueprint for real meshes and effects. |
| `SimFxSubsystem`, `SimFxAudioSubsystem` | The weapons' effects and their sound from the feed (`docs/fx/`); `SimFxEffects.cpp` turns events into effects, `SimFxLogic` holds the testable LOD and budget rules, `SimFxShots` the photographer. |
| `SimMunitionModels` | Munition meshes built from `data/scenery/munitions.json` (`simcore/scenery/munitions.hpp`), one static mesh per munition (and per part), with up to four LODs inside it. |
| `SimAirCampaignSubsystem` | The air war's campaign (`simcore::airwar::AirCampaign`), kept by the game instance across level loads: starts and saves campaigns, advances to the next raid, writes the raid's scenario to `Saved/AirWar/`, steps the mission bridge while it plays, brings the outcome back. |
| `SimCampaignHUD` | The campaign screen between raids: the map of what our side knows, the intelligence summary, the enemy staff's dossiers, the raids seen, the battery's posture, the raid warning and the choice to fight it or let it pass, the reveal at the end. |

## Electromagnetic layer (radar, ESM, jamming, C2)

`FSimEmLayer` (`Public/SimEmLayer.h`) runs simcore's electromagnetic layer inside `USimWorldSubsystem::Tick` at a
fixed 10 Hz and draws its debug overlays with `DrawDebug*`. For now it runs the MVP demo scenario
(`simcore/em/demo_scenario.hpp`, generic placeholder equipment) at the current sim origin and terrain; linking it to
the Osa scenario's console and scopes is roadmap phase E2/E3. Console (PIE or game):

| Command | Effect |
|---|---|
| `sam3d.em.Start` / `sam3d.em.Stop` | start / stop the EM demo |
| `sam3d.em.Debug <mask>` | overlays: 0 none, -1 all; 1 truth, 2 emitters, 4 beams, 8 coverage, 16 line of sight, 32 signal paths, 64 bearings, 128 fixes, 256 uncertainty, 512 tracks, 1024 C2 links, 2048 comms traffic, 4096 jamming, 8192 status, 16384 detection |
| `sam3d.em.Owner <node>` | whose knowledge the overlays show: 0 command posts, -1 every node |

Blueprint/C++: `StartEmDemo`, `StopEmDemo`, `IsEmDemoRunning`, `GetEmTimeSeconds`, `GetEmStatusText` on
`USimWorldSubsystem`. The layer is stopped when the scenario, the demo world or the sampled Cesium terrain is
replaced (it holds a pointer to the active world's terrain). Overlays are rebuilt after each EM step and redrawn
every frame. Design: `docs/EM_ARCHITECTURE.md`; handover: `docs/EM_HANDOFF.md`.

## Coordinates

`simcore` works in ENU metres (x=East, y=North, z=Up) at the scenario origin. Convert only through
`USimWorldSubsystem::ToUnreal` / `ToEnu`:

- **With a Cesium georeference** (the director sets it): ENU → latitude/longitude/height → Unreal through the
  georeference. This matches Cesium's frame (at the origin, +X east, +Y south) and handles Earth curvature.
- **Without one**: a flat mapping, Unreal X = North, Y = East, Z = Up (cm) (`EnuToUnreal` / `UnrealToEnu`).

Headings go through `YawToHeadingDeg` / `HeadingToYawDeg`: Unreal yaw is clockwise from north only in the flat
mapping; with the Cesium georeference Unreal X points east at the origin. The vehicle reports its true heading to the
sim each tick, the director spawns it facing the scenario's heading, and the turret turns by the wheel's true azimuth
minus the hull's true heading.

## Crew and teamwork (phase 8)

The crew pillars (`docs/crew/README.md`) decide what Unreal shows of the crew: in the crew, the player in one seat
with the drill master's assistance overlay (the best next control highlighted, with why and when: `docs/crew/08_*`);
in command, the order menu (`docs/crew/07_*`) with honest greying, the crew's callouts as voice and HUD lines, and the
crew's picture as they reported it. Built so far: `USimWorldSubsystem::OrderCrew` (orders by procedure id), the
order hotkeys of `ASimOsaVehicle`, `GiveCrewOrder` (a whole order of `data/crew/<system>_crew.json`, e.g.
`order_k_boyu`: the order menu's backend) and `GetDrillAdvice` (a seat's best next move toward a task, with why and
when: the overlay's backend). The crew's callouts reach the HUD as radio lines (net "intercom").

In the cabin:

- **H** cycles the training overlay: guided (the drill master's next control for this seat pulses green, a ghost hand
  shows the move, the HUD says what, why and when), hint (the same once you hesitate), demonstrate (the seat's NPC does
  it while the overlay names his move), off. A move off the drill shows what it cost. An exam scenario keeps it off.
- **O** opens the crew menu: at the commander's seat the orders of the crew data, at any other seat that seat's
  reports. 1-9 choose, 0 next page, Esc close. Orders that can't be carried out now are greyed with the reason, and the
  crew answers "Не могу" if you give one anyway.
- **T** takes this seat from its NPC (his orders become yours, the crew waits for you and reminds you) or gives it back.

With the board (B) open, the battery's other launchers are listed under it (missiles, target, phase). To play the crew
half, choose a mission in the missions menu and a seat other than the commander's (in the editor: set the director's
ScenarioFile to `scenarios/osa_crew_practice.json`, NPC commander, or `scenarios/osa_mission_march.json`).

**Bodies and voices** (roadmap 8.10, `docs/crew/10_BODIES_AND_VOICES.md`):

- `USimCrewBodiesComponent` (on the vehicle, in the cabin's frame) draws each NPC crewmate working his controls. Its
  poses come from simcore's `BodyAnimator`. The body at the camera's seat is hidden.
- The meshes are built from code and imported with the editor closed. Engine shapes stand in for any not imported.

  ```
  "C:\Program Files\Blender Foundation\Blender 4.2\blender.exe" --background --python tools/blender/build_crew_body.py
  D:/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe C:/dev/SAM3D/unreal/SAM3D/SAM3D.uproject -run=pythonscript -script="C:/dev/SAM3D/tools/ue_import_crew_body.py" -unattended -nullrhi
  ```
- `USimCrewVoiceComponent` speaks every callout in its seat's voice through Windows' speech engine (`FSimSpeech`,
  SAPI). It speaks Russian when a Russian voice is installed (Settings > Time & language > Speech > Add voices),
  English otherwise. Recorded lines in `art/crew_voices/<language>/[<seat>/]<callout>.wav` take precedence.
- Console: `sam3d.Voice 0/1`, `sam3d.VoiceLanguage auto|ru|en`, `sam3d.VoiceVolume`.
- Headless checks:

  ```
  UnrealEditor-Cmd.exe SAM3D.uproject -ExecCmds="Automation RunTests SAM3D.Crew;Quit" -unattended -nullrhi
  ```

## Air war campaign (docs/air_war/)

The missions menu has an **AIR WAR CAMPAIGN** box: **1-4** start a campaign against the rebels, the neutral neighbour,
the Warsaw Pact or NATO (a fresh seed each time); **C** continues the campaign under way, or the one saved in
`Saved/AirWar/campaign.json` (written after every step: a campaign survives quitting the game). The level reopens with
`?SimCampaign` and `ASimScenarioDirector` shows the campaign screen (`ASimCampaignHUD`):

- the game is first person (`docs/command/`): the screen shows only what has reached the player's character through
  the chain of command (`simcore/command/`, owned by the subsystem and fed after every step of the campaign);
- the map (left): the enemy's front and entry points, our objects (where they are, not how they stand: damage only as
  it was reported to the player), towns and the district's villages and posts, battery 21 with its 10 km reach and its
  dummies, the raids reported to the player in the last day (brighter through the battery's sector); a click marks a
  position, **M** moves the battery there (30 km at most, not within 8 km of the front);
- the panels (right, **Tab** or **1-4**): **What you know** (each delivery: when, who, by what means, where; the paper
  or only the summary), **Your chain** (the player's post, superior, contacts and people, where each is now, the coming
  briefings, visits, courier runs and news), the battery's posture (Up/Down a row, Left/Right change it: emission, EMCON
  discipline, radio discipline, dummy traffic, decoy emitters, nets, fight silent, move every N hours), the raids
  reported to the player;
- **Space** runs the war until a raid comes through the battery's sector (or a day passes); then the warning shows as
  it reached the player ("'Vozdukh!' 05:14, the regiment's duty officer on the radio ..."), or that none came in time;
  **[ ]** choose the seat, **Enter** fights it, **L** lets it pass (fought without you, abstractly);
- **E** ends the campaign and reveals the enemy's staff as it really was; **Q**/**Esc** back to the missions menu.

Fighting a raid writes `Saved/AirWar/raid_<id>.json` (on the Kesmark range map's ground and with the day's weather when
the map exists: `data/maps/kesmark_range.json`) and opens `/Game/Maps/KesmarkRange` (else the current level) with
`?SimAirWarRaid=<id>&SimSeat=<seat>`; the director plays it like any mission. While it plays the subsystem steps the
mission bridge (`simcore/air_war/mission_bridge.hpp`: weapon release, ARMs at a radiating radar, the enemy's ELINT);
when the scenario ends (or our vehicle is hit) the outcome goes into the campaign and the campaign screen comes back
after 20 s. A raid left early (Esc → the missions, restart, quit) counts as far as it went. Standalone games only for
now (a networked campaign would live on the server).

Checks: `UnrealEditor-Cmd.exe SAM3D.uproject -ExecCmds="Automation RunTests SAM3D.AirWar;Quit" -unattended -nullrhi`
(a campaign's raid written, loaded by the world subsystem, read by the bridge, completed); `-game -SimCampaignTest=<folder>`
photographs the campaign screen (`campaign.png`), advances to a raid and photographs it (`campaign_raid.png`), then quits.

## Not done yet

- Chaos Vehicles physics for driving (needs a vehicle mesh with wheel bones); driving is kinematic.
- Real Osa model and deploy/stow animation beyond the placeholder antenna fold.
- Cabin: audio cues, a real interior (the cabin is floating placeholder panels inside the hull box, which is
  see-through from inside), real instrument faces.
- Corrections from the October 2026 research (roadmap phase 6): a fifth seat (the cabin has four; the real vehicle
  has commander, deputy commander, senior operator, operator and driver), missile containers and per-channel guidance
  lamps, the elevation display and a TV channel tracked by hand (simcore has these now; the cabin shows some).
- The PU-12 command post and plotting board (phase 7), and the crew order menu (phase 8); crew orders are number keys
  for now.
- The electromagnetic layer drives no scope or lamp yet; it runs as a separate demo with overlays (roadmap E2/E3).

Early-warning source (roadmap 7.8): `USimWorldSubsystem::RequestC2Source`, `GetActiveC2Source`, `GetC2SourceIds` (Blueprint, category SAM3D|Command) written 11 Oct 2026, NOT YET BUILT (editor was open). Still to do: a UI/cabin control for it.

Multiplayer knowledge (roadmap E10): add a `SimKnowledge` component (`USimKnowledgeComponent`) to the PlayerController. The server sends that player its node's view (NodeId 0 = the scenario unit's own node) twice a second; read it with `GetPictureTracks`, `GetEsmContacts`, `GetSensorTracks` or bind `OnKnowledgeUpdated`. Headless test: `UnrealEditor-Cmd.exe SAM3D.uproject -ExecCmds="Automation RunTests SAM3D.Knowledge;Quit" -unattended -nullrhi`.

Battery, board and radio (roadmap 7.7): the practice map plays `scenarios/osa_battery_practice.json` (the whole battery in a prepared position). The battery's other vehicles and the dummy positions appear as box stand-ins (`ASimScenarioDirector::GroundActorClass` / `GroundScale`); B shows the PU-12 plotting board; radio traffic runs as lines at the bottom left (`ASimCabinHUD`).

Multiplayer crew: `ASimCrewGameMode` gives every player a crew seat and a knowledge stream; a network client mirrors the server's simulation and never steps its own. Details and checks in `docs/MULTIPLAYER.md`; networked smoke test `tools/ue_crew_smoke.ps1` (dedicated server and two headless clients; `-Pu12m` for the command post).

The PU-12M (`docs/PU12_DEVELOPMENT.md`): when the scenario's own vehicle is the command post (`scenarios/pu12m_deploy.json`, `pu12m_battery.json`), `ASimOsaVehicle` wears `SM_PU12M` and its mast (`USimPu12MastComponent`) instead of the Osa's boxes, and the director loads `cabins/pu12m.json` (an empty `CabinFile` loads the scenario's own vehicle's cabin; "none" loads none). In the cabin: at the battery commander's seat `[` `]` pick a target on the post's board and 1-5 give it to that launcher on the battery net; at the operator-plotter's seat `[` `]` pick a target on the IT-45 and P writes it on the board (take the seat with T first). Art: `tools/blender/pu12m_model.py` (exterior), `tools/blender/build_pu12m_interior.py` (interior), imported headless with the editor closed by `UnrealEditor-Cmd.exe SAM3D.uproject -run=pythonscript -script=C:/dev/SAM3D/tools/ue_import_pu12m.py -unattended -nullrhi` (`SAM3D_PU12M_STEPS=interior` for the interior alone; it takes every `art/pu12m_interior/SM_*.fbx`, the R-111's and the R-407's `SM_RadioR111`, `SM_RadioR407` among them, whose materials, `Lens_Amber` the newest, `python tools/ue_import_cabin_interior.py materials` makes first). The sets' meters read the sets (`simcore::MeterValue`). A battery link (`-SimScenario=scenarios/battery_link_practice.json`, docs/PU12_DEVELOPMENT.md P8) puts the Osa and the PU-12M in one battery: the player starts in the Osa (`-SimVehicle=post` for the post) and **V** moves him to the other vehicle, whose crew he leaves behind fighting on as NPCs. Networked, each player joins in his vehicle (`-SimVehicle=post` or `osa`; docs/MULTIPLAYER.md). The interior is imported without Nanite (its fallback mesh made the round parts polygons) and with finer distance fields, set through `USimEditorScripting` (a commandlet has no static mesh editor subsystem, and the import pipeline's build settings don't reach the mesh). The compartment is closed: while the camera is in it the level's sky lights are put out (`ASimOsaVehicle::SetDaylightShut`; Lumen otherwise tints the cream lining mauve), and from outside the cabin is hidden (`USimCabinComponent::SetCabinHidden`). At the battery commander's seat the instruments work too: the DT-2's two wheels put the IT-45's marker on a target, the ДХ's digits pick a number, ЦУ and a digit give it to that launcher, СБР clears.

Command-line options for scripted runs: `-SimScenario=scenarios/<file>.json` plays that scenario whatever the map's director says (server and clients alike). `-SimCabinShots=<folder> [-SimShotDelay=<s>]` photographs every seat and instrument of the cabin after the delay (default 20 s), one PNG each, then quits: with `UnrealEditor.exe SAM3D.uproject -game -RenderOffscreen -ResX=1280 -ResY=720` a run is checked from its pictures alone, no window and no editor (the PU-12M's: `-SimScenario=scenarios/pu12m_battery.json -SimCabinShots=C:/dev/SAM3D/out/pu12m_cabin_shots -SimShotDelay=40`). `-SimShotsAround` adds five more views from every seat (left, right, behind, down, up) to check the cabin all round; `-SimVehicle=post` photographs the post in a battery link. `-SimShotsUI` keeps the HUD in the pictures; `-SimInstructor` starts with the instructor panel open.

**The instructor panel** (roadmap 10.3, the 9Ф632 trainer): F9 opens it where the simulation runs (single player, or the
server). It lists every target in the sky as it is (range, bearing, heading, height, speed, held, jammer) and has the keys
while open: Tab the next target, Left/Right turn it 30 degrees, Up/Down its height, -/= its speed, E a manoeuvre (a jink),
J its jammer, R let it go back to its route, N a training drone 30 km out ahead of the vehicle; the trainer holds two
targets at a time. `USimWorldSubsystem::Instruct`, `InstructorEnterDrone`, `GetInstructorPicture`; test
`SAM3D.Instructor.Panel`.

