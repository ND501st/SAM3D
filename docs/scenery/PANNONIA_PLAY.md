# Pannonia play build

Start from `main` for the player, environment and [campaign review](../campaign/14_REVIEW.md). The country and four districts share terrain, settlement, vegetation, water, civil lighting and weather systems.

## Build and launch from main

Use a fresh runtime folder with the same directory layout as the repository. Build
`SAM3DEditor` for UE 5.8 with this revision's `simcore/include` and
`unreal/SAM3D` source, config, fonts, project file and LFS content. Include
`art/crew_voices`. Keep local licensed packages under the player's
`unreal/SAM3D/Content/ThirdParty`. See [local imports](ASSETS.md) and
[flight art checks](../agents/notes/play-art.md).

An editor build alone can load the practice map while missing the detailed
buildings or aircraft. Generate [district plans and scenery](PANNONIA_RUNTIME.md#regenerate)
and [fleet exports](GROUND_FLEET.md) before staging. In the example below,
`$assets` is a checkout or installed player with matching mesh exports and
materials. The current checkout provides the freshly generated plans and data.
Use the same revision for all inputs on a fresh build.

```powershell
python -B tools/placement/prepare_play.py --assets $assets --plans . --output out/player-overlay --install $player
python -B tools/check_player_build.py --installed --root $player
python -B tools/placement/prepare_play.py --verify --output $player --installed $player
```

The installer requires an empty data destination and refuses conflicting files.
Verification checks the staged hashes, fleet, five plans, map, terrain, crew and
aircraft. An LFS pointer cannot substitute for a package. Rebuild district plans
after map or recipe changes. Keep saves and review recordings outside disposable
build directories.

Set `UE_ROOT` to the local Unreal installation and run one of these from the
player folder with 64-bit Python.

| Command | Opens |
| --- | --- |
| `python -B launch_player.py menu` | Regular menu |
| `python -B launch_player.py review` | Menu with campaign review recording enabled |
| `python -B launch_player.py capital` | Capital scenery check |
| `python -B launch_player.py check` | Unattended map load with a local log |

The [offline viewer](../campaign/14_REVIEW.md#start-here) opens recordings separately.
For an aircraft failure run `tools/ue_check_flight_art.py` against the player project
to test the imports in Unreal. For buildings, check the game log for
`Pannonia:` and verify the plan, replacement hosts and instance counts.

## Player data

The source catalogue explicitly selects the Kesmark level for the three additional map missions. The player staging tool creates a separate copy of the data and generated scenery. The staged menu contains the following routes.

| Group | Pannonia entries | Total |
| --- | ---: | ---: |
| Lessons | 11 | 11 |
| Missions | 17 | 17 |
| Drills | 15 | 15 |
| Theatre examples | 7 | 7 |
| Test range | 2 | 4 |
| Historical and other ranges | 0 | 7 |

The test range includes Kesmark and `dynamic_campaign_test` at the capital. The two camera fixtures retain their own environments. The campaign uses the national map, with eight scenario files across Kesmark, Dombas, South and Rava Dam. The night sky keeps the play build's clock, moon and exposure controls.

The staging tool interprets missions and drills with the Kesmark origin and the seven standalone theatre examples as player scenes in Pannonia. It gives 35 flat scenario files mapped terrain in the disposable copy, including both sides of a linked entry. It leaves the original developer fixtures in the repository. Previously scripted ground shapes such as the single-ridge exercise give way to the generated terrain in that copy. Old scenario notes may still describe flat ground. Authored weather is retained. Mapped menu scenes without a specified preset receive fair cumulus. Campaign district selection and the campaign's weather remain under the campaign's control.

## Prepare a disposable build

Start with a clean play build at the integration revision. Keep existing installations and saves separate. Materialise the Git LFS files for the map, materials and [weather audio](../../data/weather/recordings/README.md). Follow [the scenery runtime instructions](PANNONIA_RUNTIME.md) to generate the four dry plans, wet Kesmark plan, 300 runtime meshes and local Unreal content. A matching generated checkout can supply these files. The three locally licensed ground arrays stay in the installed game.

### Ground fleet

Generate the [70 ground models](GROUND_FLEET.md) and [their animation files](STUDIO.md) in the assets checkout before staging. Run `python tools/fleet_finish.py`, then `blender -b --factory-startup --python-exit-code 1 -P tools/blender/pannonia_fleet.py -- --defer`. Run the Unreal Python commandlet in the ground fleet instructions to create the four finish packages. Check the resulting directory with `python tools/placement/fleet.py .`. Generated runtime data and Unreal imports stay local.

The staging tool checks each rig against its meshes and each stage file against its rig. The manifest includes 75 meshes, 70 motion files, 70 stage files and four material and texture packages, plus the separate PU-12M mast rig from the source checkout. A missing file or mismatched export stops staging. The fleet path is enabled by default. The legacy flag also disables the generated scenery.

### Field detail

Open [Shared halt at Kesmark](../crew/FIELD_DETAIL.md) under Training → Drills for two crews or Field detail for shovel work. Press the semicolon key in a held seat
to choose the work. Keep field_osa and field_post together with the country roads and chain data. The two exercise files now use the country origin. The catalogue now includes 61 entries. Keep field_relief, field_osa, field_post and field_detail in the staged data.

### Live observer map

Press **F10** during a mission to open a north-up view. Press **F10** again or **Esc** to return to the previous view. The mission keeps running. The gold ring marks your vehicle. Blue and red identify the two sides. Look for rectangles and diamonds on the ground, directional aircraft symbols in the air and gold-tipped streaks for missiles. A number beside a symbol counts the members in a stack. Zoom in to separate them or click repeatedly to inspect each one.

| Action | Controls |
| --- | --- |
| Inspect a unit | Hover or left-click. Click empty ground to clear. |
| Keep the selection centred | F or the Follow button. Panning releases it. |
| Move around | Right-drag to pan. Use the wheel or + and - to zoom. |
| Find yourself or fit all visible units | Home or End |
| Toggle friendly units, enemies, missiles | 1, 2, 3 or the three counters |
| Toggle labels and recent trails | L and T |
| Measure distance and bearing | R, then click two points. Press R to exit. |

Auto Fit expands the overview when new units approach the edge. Zoom, pan or follow to take control of the view. Press End to restore Auto Fit.

The three top counters describe the whole available picture. Missiles have their own count and respect their side's filter. Your own symbol stays visible. A stack only joins symbols of the same side and type. The map draws terrain, towns and transport lines from the game data in a shared frame, even when the mission origin differs from the country origin. The grid shows map distances. The lower right shows the pointer location.

In a [ground campaign](../fronts/GROUND_MANOEUVRE.md), the unrestricted observer shows both armies, the current front and enemy air stations, radar and area defences where available. Arrows indicate formation movement. Zoom to 25 m per pixel or closer to see individual vehicles outside the local scene.

The default local observer view (`sam3d.Views 2`) includes both sides. Level 1 limits the view to friendlies and level 0 disables F10. Mirror clients use the friendly subset of their replicated state. The observer never sends contacts, orders or edits into simcore. **M** still opens the crew's paper map.

The map shows live simulation entities, the placed site vehicles, moving columns beyond camera range, campaign units and in-flight missiles. A formation represented only at campaign scale has a formation symbol. The display cannot resolve individual vehicles that the scenario does not simulate. Entity-backed exhaust effects do not add a second missile. Selections and recent trails expire when their source disappears.

The interaction follows the [Eagle Dynamics F10 guide](https://www.digitalcombatsimulator.com/upload/iblock/c07/DCS-A-10C_GUI_Manual_EN.pdf#page=30). The map uses original artwork and Pannonia terrain. Symbol priority and alternate label positions follow [Mapbox's label placement guidance](https://docs.mapbox.com/help/dive-deeper/optimize-map-label-placement/). Shape and text supplement colour as recommended by [W3C](https://www.w3.org/WAI/WCAG22/Understanding/use-of-color).

Run `SAM3D.Views.LiveMap` in Unreal automation. For a disposable development run, add `-unattended -SimLiveMapCheck` to a mission. The observer opens, returns to the previous view, reopens and logs unit and missile counts under `ObserverCheck`. Drawing records under `Saved/LiveMap` support checking the layout without a graphics device. For a final visual check in a window, zoom over an aircraft, cycle a ground stack, follow a track, measure two points, then return to the same seat.

### Driving and campaign movement

Sit in the driver's seat in a manually driven mission. W accelerates forward and S requests reverse. Holding the opposite key brakes to zero, pauses briefly and then engages the other direction. A and D steer. Release them to centre the steering, release the pedal to coast, or hold Space to brake. Walking and the free camera keep their own controls. Campaign, linked and remote vehicles follow the simulation so camera input cannot displace them.

Simcore advances the driver's signed speed and steering in fixed steps. The exterior rig supplies the wheelbase and the centre of the fixed axles. Unreal draws between snapshots, converts compass headings through the map projection and rolls the wheels or tracks from the distance travelled on each side. A vehicle returning from a road job keeps its callsign and model.

- Use `MissionSession::DirectColumns(id, side, to)` for a column, regiment or parent represented among the current ground units. Destinations are session-local east and north in metres. Group orders move the centre of the column heads and preserve their spacing. The next strategic redeployment takes precedence. The campaign continues to simulate distant formations at its normal level of detail.
- Use `MissionSession::DirectSites(id, to, key)` in the same coordinates, or `AirCampaign::MoveUnit(id, to, key)` in theatre coordinates, to direct a mobile site or an owning command group. Give each order a unique key. A direct site ID takes precedence. The campaign records accepted members separately for replay. Busy, overrun, disabled, decoy and player sites are skipped. Existing campaign movement settings still apply.
- Send battery 22 with `MoveUnit("osa_22", destination, "demo-single")`, then the other available members with `MoveUnit("sam_15", destination, "demo-group")`. Explicit Osa orders use the existing mobile column travel schedule. Routine relocations also retain a journey for display. The individual models keep their formation offsets from the battery centre. There is no individual obstacle avoidance or traffic control at junctions.

Run the simcore tests filtered by `driving:` for gear changes, wheel paths, fixed-step playback, group orders, rerouting and campaign replay. In an unattended development build, `-SimDriveCheck` with the dynamic campaign test mission and the driver's seat runs a forward turn, reverse turn and brake. The `DriveCheck` lines contain metres, compass degrees, signed m/s, both front steering angles and right-wheel roll in radians read from the actual mesh components. Run `SAM3D.Fleet.Driving` and `SAM3D.PU12M` for interpolation, vehicle changes and the mast.

### Effects on the placed vehicles

The scenario director registers each live site launcher and gun with the effects world as it places the actor. Display rigs, transports, radars and unrelated scenery stay outside the list. Level and scenario changes clear the list. A feed rewind restarts each group's independent animation order.

A numbered launch uses its own actor. When an event identifies only a group, the visible launch or burst cycles through that group's eligible vehicles in layout order. This assignment is cosmetic. It cannot identify an individual shooter that the event never named. Sources without supported vehicle art, including shoulder-carried launches, keep their original feed position.

The upper turns in the vehicle's local frame during a pass or displayed flight. The rig combines the rotating housing and raised assembly, so tilt is limited. The base stays still. Visible pieces use their existing nine-second restore clip. Each gun burst stays on one mount, using the rotating barrel points for its flashes and tracers. Exact flak keeps the original air burst independent of the ground flash. Simulation state, player controls, audio and hit outcomes are unchanged.

Run the editor test `SAM3D.Fleet.VisualCycle`. For a disposable game check, start the capital driver mission with `-unattended -SimFleetFxProbe` in an editor build with automation enabled. At frame 120 an isolated FX world applies controlled visual events to the live art. Inspect the `Fleet probe` totals and `Fleet check` rows. Do not use this flag in a play session. In a separate mission use `-SimFleetFxTrace` alone to log actual source ids, actor names and origin offsets. The gun trace reports the displacement from the previous mount after the first burst. Keep the preview memory guard in both cases.

### Player checks

Run the following in a Visual Studio developer prompt from the integration root. Replace the assets argument with the matching generated checkout if needed. Use a new output directory for each build.

```powershell
python -B tools/placement/prepare_play.py --assets . --output build/player-overlay --installed .
cl /nologo /std:c++17 /bigobj /utf-8 /EHsc /W4 /WX /O1 /Isimcore/include tools/placement/check_modes.cpp /Fo:build/check_modes.obj /Fe:build/check_modes.exe
$campaign = Get-Content build/player-overlay/data/campaign/campaigns.json -Raw | ConvertFrom-Json
$routes = foreach ($entry in $campaign.adversaries) { $entry.mission; $entry.osa_mission }
& ./build/check_modes.exe build/player-overlay/data @routes
python -B tools/placement/prepare_play.py --verify --output build/player-overlay --installed .
```

The overlay is a companion to the compiled integration. It is not a standalone game. Its manifest lists SHA-256 hashes. For an installation in a separate player copy, apply its `data` and `unreal/SAM3D/Content` folders first and its `build/placement` folder last. Keep assignments newer than the maps and recipes, as the renderer rejects stale plans. Keep the install's other content, user files and saves. Do not distribute the locally generated asset bundle as a Git commit.

## Bounded Windows preview

Copy the staged `launch_player.py` to the player root beside `data`, `build` and `unreal`. Use 64-bit Python 3 on Windows and set `UE_ROOT` to the engine directory. From the player root use `python -B launch_player.py menu` for the menu, or `python -B launch_player.py capital` for the capital. A direct editor launch bypasses the launcher limits.

The launcher checks free system commit and physical RAM before opening the engine. It requires 18 GiB of commit headroom and 10 GiB of available RAM. It reserves 6 GiB of the initial commit headroom for other activity by limiting the Windows job to the smaller of 18 GiB or the remaining allowance. Other applications can still consume system resources. The limit includes child processes in the same job. Exhausting it may close the game. For menu and capital launches the preview budgets shader work and sets a 512 MiB texture streaming pool before the first frame. It uses screen-space reflections and conventional shadows with Lumen and distance-field shading disabled. These settings apply to that process only. The launcher also caps the frame rate at 45 fps.

When you resume a campaign, the engine can load the terrain, cabin and vehicle textures at once. The preview uses the Binned2 allocator, a 128 MiB Nanite streaming pool and 100% TSR history. It budgets 16 MiB for temporary texture streaming memory and spreads texture uploads over multiple frames. It can reduce individual textures by one mip level when the texture pool fills. Some close-up detail may look softer while textures load.

The cabin HUD keeps a dark loading card for the first six rendered frames and fades it out by frame 18. The mission continues during the fade.

`-SimLocalScenery` builds terrain tiles within 10 km of the current vehicle on each axis. It draws trees out to 4.5 km, props to 6 km, buildings to 8 km and world layouts to 10 km. It skips the separate distant country meshes. After 3 km of travel, the previous scenery stays visible for the rest of the frame. Before the next frame, the game unregisters those components, waits for rendering work, collects the discarded objects and releases unused allocator memory before creating new meshes. This can pause the game during travel. Local visual detail and distant camera views differ from a full build. The simulation map, vehicle catalogue and mission data remain intact.

Run `python -B tools/placement/test_launch_player.py` in the source checkout for the launch checks. In the installed preview, `python -B launch_player.py check` loads the capital driver scene with the null rendering backend. Inspect `capital-check.log` for the scenery phases and advancing mission time. This checks CPU memory and loading. GPU memory and display stability need separate validation.

### Checking Continue the campaign

Use a disposable player copy with a copy of the campaign save. Use the normal menu launch arguments from `tools/placement/launch_player.py`, including the startup settings, memory allocator and plugin switches. Limit the job to 12 GiB for this check. Append `-unattended -RenderOffscreen -SimMenuTest=<capture-folder> -SimMenuPick=continue -SimStartupFrames=<capture-folder> -benchmark -FPS=15 -BENCHMARKSECONDS=32`. Supply an absolute capture folder. Add `-SimSceneryReloadCheck` to exercise three changes of scenery as well.

Confirm that the log records the saved campaign choice before the mission begins. Inspect the menu image and cabin frames 2, 20 and 64. Frame 2 should still show the loading card. Check both later frames for exposure, detail and missing textures. Record the whole job's peak separately from the process readings at each scenery phase. A direct level launch skips the menu and can have a smaller memory peak.

### Testing scenery reloads

Use a disposable player copy with a campaign save. Start the development player on `/Game/Maps/KesmarkRange?SimWar=continue` with `-game -SimLocalScenery -unattended -SimSceneryReloadCheck -SimLiveMapCheck -benchmark -FPS=15 -BENCHMARKSECONDS=21` under the normal launcher memory limit. Keep the normal graphics options and use `-RenderOffscreen` to exercise rendering without opening a play window.

Only the unattended test moves the scenery centre. It shifts 3.3 km east at four seconds, another 3.4 km north at eight seconds and back at fourteen seconds. The campaign vehicle stays under simulation control. Check for four `Local scenery ready` messages and three matching pairs of `before release` and `after release`. Compare process memory across each pair and check the launcher peak separately. Test an ordinary windowed journey as well when assessing long sessions.

## Checks

The 18 December field activities add two mapped drills to the original checks below. The current menu has 52 mapped entries among 61 in total. The mission loader test covers all 61 and the Unreal menu test checks the deputy commander start. [The field drill](../crew/FIELD_DETAIL.md) explains the independent offscreen check. Include the installed map and underlying assets with a test overlay.

### Earlier integration checks

The native mission loader accepted the 50 Pannonia menu entries. All eight campaign files resolved their district. The native scenery reader accepted all five placement caches, with zero skipped instances. The original environment covered 957 files. With the fleet, the stage verifier checks 1,178 files plus the installed map level and ground arrays. These checks do not cover individual spawn clearance, camera views, gameplay progression or saved campaigns. Review those in a disposable player copy before replacing any working installation.
