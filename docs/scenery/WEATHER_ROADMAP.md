# Pannonia weather and volumetrics

The aim is a place whose weather can be read from the light and ground. On a cold morning, expect damp verges, a pale horizon and long shadows broken by trees. A shower should darken a road quickly. The road should stay damp as the sky clears, then dry before the shaded ground.

## Delivery order

| Stage | Work | Acceptance check |
| --- | --- | --- |
| 1. Surface climate | Reconstruct temperature, dew point, humidity, near-ground mist, rain, gusts and stored water from a preset and the session sun. Give the afternoon storm its own selectable preset. | Direct entry, a second run and a day rollover agree. A quiet preset stays compatible. Only the simulation clock advances conditions. |
| 2. Atmosphere and materials | Connect the sample to atmospheric scattering, low volumetric fog, shadowed cloud cover, low sun colour, ground and roads. Keep a reduced-cost mode. | Compare dawn, midday, dusk and storm from the same camera. No repeated asset builds. Check foliage shadows and the wet road after rain. |
| 3. Ordinary travel | Use wet surfaces and reduced visibility for road travel. Keep transfers between near and distant movement continuous. | Compare the same road and track in dry and wet conditions. Preserve scheduled stops, rail times and replay. |
| 4. Local weather | Move fronts across the map with prevailing winds, pool mist in valleys and account for elevation, distance to water and tree shelter. | Drive from an exposed crest to the river at dawn. Check adjoining terrain tiles and revisit the same location at the same time. |
| 5. Precipitation and sound | Add wind-bent rain, splash and runoff masks, falling drops on exposed glass, roof shelter, thunder delay and lightning. Test night readability and offer a flash reduction setting. | Compare outside, under a roof and inside. Avoid rain indoors and avoid covering the entire view with a screen filter. |
| 6. Seasonal conditions and endurance | Extend surface storage to frost, snow and thaw. Profile long sessions and multiple hardware tiers. | Compare a full daily cycle, seasonal starts, pause and resume, the forest drive and the riverbank under consistent background load. |

## Moving fronts and storm effects

Stages 4 and 5 cover local showers, valley fog and the wet ground left after a storm. Set `"weather": "thunderstorm"` and use `-SimHour=15.7` to begin at 15:42 local time. The [weather settings](../../data/weather/README.md) describe the scenario copy tool. With the editor closed and `UE_ROOT` set, run `./tools/weather/study.ps1 -Phase materials` to refresh all three generated materials on existing installations.

- **Moving rain.** `WeatherSite` uses horizontal map coordinates in metres. The front follows the wind, with a crosswind bend and a propagation speed of 6 m/s plus the 10 m wind speed, capped at 20 m/s. Smooth bands within it create local showers and dry gaps. This is a fictional weather pattern with a daily repeat. The front passes the map origin at the authored peak hour. The sun stays on local time. Each site reconstructs its own 24-hour history when sampled.
- **Valley air.** Eight terrain samples 640 m from the site estimate the depth of a hollow. Water within the sampled neighbourhood and woodland shelter encourage cooling. Mixing and sunlight disperse the accumulated fog. A pool of at most 21 local Unreal fog volumes follows the camera on a map-aligned 510 m grid. The lower-cost mode uses only regional height fog with local weather inputs. Cloud shadows, directional light shaft occlusion and bloom are enabled in the full mode.
- **Rain and shelter.** A single mesh of wind-slanted, tapered ribbons wraps around the observer. It keeps up to 1,152 quads or 448 with `-SimLeanSky`. Eight intensity bands let the renderer skip invisible drops in lighter rain. Dry and sheltered cameras hide the mesh. One upward visibility trace every 120 ms checks overhead cover when needed. This shelters a camera under a solid roof. It can miss nonblocking geometry and does not clip individual drops against nearby eaves or glass.
- **Lightning and thunder.** Simcore tests potential strikes against rain at the source every 24 seconds. The nearest active event within 11 km can illuminate the sky and produce a short jagged bolt. The bolt and brief light pulses can be disabled with `-SimNoLightning`. Thunder still follows after the estimated sound path divided by 343 m/s. The weather mixer selects a mono strike or roll by distance. Only the closest event in each interval plays. The pulse, frequency, storm shapes and thermal coefficients are game estimates.
- **Rain in the distance.** Four partly transparent bands at 1.4, 3.3, 6.3 and 9.9 km sample the ground, cloud base and rain intensity. Wind moves the tops upwind. One mesh draws the active sections in daylight. Dry weather hides it. These are an approximation of rain seen through haze. There is still one dominant cloud layer. Near the low sun the light shafts now have a longer occlusion range, stronger forward scattering and less bloom.
- **Local wet ground.** A worker samples a 30 km square at 750 m intervals. It reconstructs the same history as the camera at each point, including terrain and tree shelter. A single 41 × 41 texture stores soil and pavement separately. The shaders sample the red and green channels using world east and north. The terrain shader still applies slope drainage, local variation and shoreline wetness. Beyond about 12.6 km along either axis from the grid centre, both shaders blend towards regional values. Untextured terrain keeps its existing colours.
- **Refresh cost.** The grid centre snaps to 3 km increments. Overlapping samples stay in the same place as the observer moves. One task can run at a time. In normal play the field refreshes every eight simulated seconds, or earlier after a large camera move or a change of preset. A seek discards outdated results. In `-SimLeanSky` the field uses 21 × 21 points at 1.5 km intervals every 16 seconds and omits the distant curtains. Use `-SimRegionalWeather` to skip the grid and curtains for diagnosis. In this mode the textured surfaces use the single camera value.
- **Scope.** The sky, nearby rain and foliage use the camera sample. Wetness between grid points is interpolated, so it can differ from the exact sample, particularly along a shower boundary. The gallery reports both readings. Local pace values illustrate the estimate for that location. The simulation still uses regional weather for travel.

The next priorities are roof edges and windows, splashes, visible runoff, then seasonal conditions in stage 6. Check the glare of wet soil in low sun and the visibility of distant rain through dense haze on the next lighting pass.

## Spatial atmosphere

The sky provides eleven independently positioned mono sources and two reusable thunder channels. The mixer combines procedural audio with [seven CC0 field recordings](../../data/weather/recordings/README.md) at 24 kHz. Unreal handles listener rotation and speaker layout. Weather has lower priority than speech. The sky loads 4.51 MiB of PCM once on startup. If a recording is unavailable, the mixer can still use another suitable take or generate the missing sound. Use `-SimSyntheticWeather` to force the original procedural mix.

- **Wind and vegetation.** Speed, shelter and gusts change the noise bands. The main wind comes from upwind, modified by listener motion. A second source carries crosswind fluctuations. Nearby woodland adds recorded canopy wind from the direction of the trees. The rustle follows gusts and is mixed with generated leaf movement.
- **Rain and wet surfaces.** Recorded rain on foliage blends with generated rain. The shower and ground impacts arrive from separate bearings. Higher rainfall increases the rate of individual impacts. An overhead trace redirects the balance to roof impacts. Four short side traces estimate how enclosed the camera is. Wet foliage and eaves keep dripping after rain. Motion over wet hard ground brings up spray behind the listener.
- **Banks and wildlife.** The survey samples eight directions at 9 and 32 m. It reuses the map cover raster, water queries and strip index. A nearby bank produces a low, irregular wash. The nearest group of trees carries short bird phrases during quiet daylight, strongest near dawn and dusk. Warm dark conditions bring out insects. Storms suppress both. Surface identity, habitat, tone, gain and timing are artistic estimates.
- **Thunder.** Each delayed cue retains its original strike position. The strike seed selects a take at the flash, avoiding immediate repeats when possible. Two sharp cracks play out to 2.6 km. A longer peal can play out to 4 km. Two rounded rolls enter from 1.8 km. A worker softens high frequencies with distance. Each take keeps its own 8 to 16 second tail. The game thread checks readiness without waiting. The next flash can occur before the first roll ends. The two sounds can overlap. Shelter lowers the level and cuts the high end of an ongoing roll. `-SimNoLightning` preserves audio.
- **Budget.** The mix updates about ten times per simulated second and the land survey twice per second or after a large move. Voices fade to silence and stop when idle. Camera motion moves the local emitters between surveys. Paused simulation time suspends them after a brief grace period. The mix follows `sam3d.fx.Audio` and `sam3d.fx.AudioVolume`. Set `sam3d.WeatherVolume` from 0 to 2 for an independent trim, with 1 as the default. `-SimNoWeatherAudio` disables weather audio alone. Fast-forward above twice real time silences the mix.
- **Limitations.** Roof and wall tests depend on visibility collision. They estimate openness and cannot identify a roof material or every open window. A fast low camera moving over pavement can produce the spray cue. The listener survey estimates wind, vegetation and water locally. It does not simulate sound reflection through whole buildings or river valleys.

### Listening study

From the repository root in an x64 Visual Studio developer prompt, run the commands below with assertions enabled. Open `out/Pannonia-Sound/index.html` beside the eight WAVs. The test expects the seven weather recordings to be materialised in Git LFS. This is a stereo monitor of the mix, with scripted environments and a simple panner. The engine performs its own spatialisation. Listen to the wind rotation, the thunder from the left, the step under a roof at four seconds, the dripping woodland, the riverbank at dusk and the wet road. Compare scenes 02 and 08 for the same shower with the new and original thunder at 1.8 km. Scene 07 places a distant roll to the right at 5.4 km. The checks cover file format, loop seams, distance selection, missing recordings, channel balance, spatial changes, wet and dry transitions, occlusion, clip bounds, day and night and repeatability.

```bat
if not exist build\sky mkdir build\sky
if not exist out\Pannonia-Sound mkdir out\Pannonia-Sound
cl /nologo /utf-8 /std:c++17 /W4 /WX /bigobj /O2 /EHsc /I simcore/include /I unreal/SAM3D/Source/SAM3D/Private tools/weather/listen.cpp /Fo:build/sky/listen.obj /Fe:build/sky/listen.exe
build\sky\listen.exe
python -B tools/weather/listen.py
```

### Driving with sound

The forest tile visibility test records how far the camera can move before the nearest distance threshold could be crossed. It skips unchanged decisions until that distance is reached. The first appearance of a different hand pose could trigger a synchronous static mesh load during a drive. The normal body cache now loads the six hand variants during setup. The foliage ring reserves instance storage before each upload and skips navigation updates for nonblocking ground cover. Rain buckets reuse precomputed positions and thresholds. Dry skies skip the distant rain mesh calculation.

```powershell
./tools/weather/study.ps1 -Phase drive -Tag audioRain -WithAudio
./tools/weather/study.ps1 -Phase drive -Tag soundRoad -DriveHour 16.273 -WithAudio
./tools/weather/study.ps1 -Phase drive -Tag audioLong -DriveHour 16.273 -DriveSeconds 150 -WithAudio -IncrementalGC
python -B tools/weather/drive.py --tag audioRain
python -B tools/weather/drive.py --tag soundRoad --compare audioRain
python -B tools/weather/drive.py --tag audioLong
```

The longer route seeks the nearest sufficiently long road to the same starting plot. Its timings include additional terrain. `-WithAudio` enables the Unreal mixer for the drive only. The log records the number of weather callbacks, sampled mix update time and active voices. Sampled control cost excludes rendering PCM and Unreal's audio processing. The check counts a foliage upload only when its sequence number changes.

### Field recording checks

The eight listening examples produced identical PCM on repeat renders. The strongest sample was 0.458 of full scale. Scenes 02 and 08 matched sample for sample until the thunder arrived at five seconds. The full storm examples measured −28.62 and −29.11 dBFS RMS respectively.

The UE 5.8 Development build loaded all seven recordings. A 1.2 km audio drive at 16.273 h played a 14 second peal at 3,133 m and an 8 second crack at 1,272 m. Both buffers drained completely. The latest start was 40 ms after the scheduled time. A third roll at 6,815 m was due after the drive ended. There were 10,734 mixer callbacks and no reported mixer underruns during travel. The drive averaged 62.3 FPS with a 19.86 ms p95 frame and a 54.23 ms maximum near garbage collection. Unreal reported insufficient cache space during the run, so treat the timings as indicative.

### Sound and driving results

The Development editor built with UE 5.8. Before field recordings were added, all six original listening examples rendered twice with identical samples. The strongest peak was 0.371 of full scale. At the shelter transition, energy above 2.5 kHz went from about 40% outdoors to 4% under cover and back to 41% outside. These values describe the scripted stereo example. They do not measure the player's headphones or room.

The 1280 × 720 offscreen checks followed the Lazne road at 16 m/s with Unreal audio enabled. The first two seconds of an earlier heavy run peaked at 89.32 ms during a wait for a hand mesh. With the alternate meshes preloaded, the repeat peaked at 23.46 ms over that section and the log showed no mesh wait during travel. Report full-run timings separately from that local result. Several launches reported low cache space, so these figures are specific to this machine.

| Rain and collection | Distance | Average FPS | p95 frame | p99 frame | Maximum frame | Audio callbacks |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Light, default | 1.2 km | 63.2 | 18.76 ms | 20.99 ms | 53.22 ms | 12,536 |
| Heavy, default | 1.2 km | 62.4 | 19.07 ms | 22.41 ms | 53.11 ms | 10,582 |
| Heavy, incremental test | 2.4 km | 63.5 | 18.12 ms | 20.13 ms | 49.27 ms | 19,074 |

The light shower drew a median of 308 rain quads and ranged from 143 to 439. The heavy runs used all 1,152. All nine completed thunder buffers across the three runs drained to zero bytes. No route logged a mixer underrun or a mesh wait. Both 75-second drives peaked at garbage collection around 47.5 seconds.

The longer run included 148 foliage uploads with a median game-thread swap of 1.91 ms. Mixer controls took a median 0.029 ms in sampled updates, with up to seven concurrent ambience sources. The two garbage collections coincided with peaks of 49.27 and 47.65 ms. Incremental collection stays opt-in. The longer drive changes the route, so a direct comparison cannot isolate the setting's effect. Next, verify the live directional mix in an occupied interior, at a mapped river bend and at a forest edge. Check the first collection iteration again on a machine with more free cache space.

## First playable pass

Stages 1–3 provide the regional forecast. The existing cloud field and preset definitions remain separate from this near-ground model.

`SurfaceAt` reconstructs the last 24 hours in five-minute steps. The session caches one result per simulated second. The road film can hold 0.55 mm of water and drains more quickly than the 3 mm store for surface soil. Both receive dew and rain and lose water to drainage and evaporation. These depths represent game storage capacities. The patchy road reflections are a material effect and do not transfer water downhill. Terrain shading retains existing shoreline wetness and reduces the new effect on steep slopes.

The sky actor splits extinction between distant atmospheric haze and a shallow fog layer. Solar elevation, cloud and moisture change the colour and intensity of direct and diffuse light. Cloud shadows and volumetric scattering allow light shafts where the sun, clouds and foreground line up. The dominant cloud layer sets the rendered ceiling. The cloud layout scale follows the layer's cell size. The [14-direction cloud tests](TERRAIN_ROADMAP.md) in A.3.32–33 supply two measured curves for converting cover to the engine material's noise bias. Interpolate between these curves in log scale. During the downpour the cloud bank thickens, so limit its extra bias to preserve shape at the lower edge. Foliage responds to gusts. `-SimLeanSky` retains the animated cloud layer and ordinary height fog.

The route clock advances more slowly for truck and motorcycle travel on wet roads and slower again on soft tracks. Walking uses a separate rate. The existing track classification and surface water set the pace, with no change to the path geometry. Rail schedules and timed waits are preserved. This is a travel-time approximation. It doesn't simulate tyres, braking distance or hydroplaning.

## Reproduce the comparison

Build the editor for UE 5.8. On a fresh checkout, build the [ground](REALISM_PASS.md) and [Pannonia scenery](PANNONIA_RUNTIME.md) first. For an existing installation with generated materials, set `UE_ROOT` to the engine installation directory. Run `./tools/weather/study.ps1 -Phase materials` from the project root once to refresh the storm, ground and road materials. Close other editors on the project before saving them.

For the complete study run the following from a Visual Studio developer command prompt with Python 3 and PowerShell 7. The native tool and game sample the same 15 October at Kesmark. Use a new tag for repeat runs to preserve previous captures.

```bat
if not exist build\sky mkdir build\sky
cl /nologo /utf-8 /std:c++17 /W4 /WX /bigobj /O2 /EHsc /I simcore/include tools/weather/day.cpp /Fo:build/sky/day.obj /Fe:build/sky/day.exe
build\sky\day.exe >build\sky\day.csv
cl /nologo /utf-8 /std:c++17 /W4 /WX /bigobj /O2 /EHsc /I simcore/include tools/weather/front.cpp /Fo:build/sky/rainfield.obj /Fe:build/sky/rainfield.exe
build\sky\rainfield.exe >build\sky\field.csv 2>build\sky\strikes.csv
pwsh -File tools/weather/study.ps1 -Tag weather
python -B tools/weather/review.py --tag weather
```

The default run refreshes the materials, makes temporary scenario copies in the build directory and renders two fixed cameras at twelve times and a hollow at two times in fair weather, the storm and the reduced-cost storm. One view faces east down the Lazne road. The other looks west over the fields. The camera study changes only the presentation time, leaving the live scenario clock alone. The review script checks logged point values against the native samples, verifies a fresh grid for each image and produces `out/Pannonia-Weather.html` and `out/Pannonia-Weather.csv`. Keep the capture directory and the generated `Pannonia-Thunder.wav` beside the HTML. The study freezes the flash at its start at 15:42 and 16:28. In live play it decays in under half a second. Choose a time and check **Compare skies and surfaces** to drag a divider across the same frame. In reduced-cost mode the reference is the full storm. The timing numbers in the gallery cover the entire view, including the landscape and buildings.

The district panel animates 73 five-minute steps from 13:00 to 19:00. Switch between rainfall, road film and soil water while it runs. This map samples a level 40 km district every kilometre to isolate the moving front. The engine uses the terrain and a smaller moving grid. Rain is in mm/h and the two water stores are percentages of their individual capacities.

## Wet ground and distant rain checks

The UE 5.8 Development editor built successfully and the ten focused native tests passed. All 78 shots at 1280 × 720 passed the point checks and had a fresh grid for their own camera and time. A previous run caught two premature captures when a worker took over four seconds. The camera study now waits for the grid before starting the timing window and fails on a timeout. The live game never waits for the calculation.

At 16:28 the dry road camera retained 94.3% pavement water. The interpolated value there was 94.6%. The fields 4.8 km away received 13.87 mm/h. Across all the full-detail storm views, the largest absolute differences between exact and interpolated readings were 1.30 percentage points for road film and 1.13 for soil. At reduced detail these rose to 2.60 and 2.83 points. The log checks interpolation before texture quantisation. The final colour also depends on local material masks and lighting.

| Mode | Views with distant rain geometry | Median worker time | Median game-thread time to publish | Median whole-view GPU time |
| --- | ---: | ---: | ---: | ---: |
| Fair | 0 of 26 | 367 ms | 1.15 ms | 11.39 ms |
| Storm | 12 of 26 | 378 ms | 1.34 ms | 12.54 ms |
| Reduced storm | 0 of 26 | 271 ms | 0.09 ms | 11.67 ms |

These are update times for a change of camera or hour. They include work to move material bindings when the centre shifts. The reduced run overlapped other desktop workloads and received cache storage warnings. Use the measurements as checks on this machine. They are unsuitable for isolating the cost of a single feature. The shader refresh saved all three materials with the existing project configuration warning. No shader compilation errors were found.

### Driving in rain

Run only one capture at a time. On this desktop two level loads ran out of committed memory during overlapping workloads. The editor alone used about 20.5 GiB of committed memory at the point of failure. The retries succeeded after freeing disk space and waiting for a quieter desktop. Use a fresh tag to keep the failed run available for diagnosis.

Run the following after the camera study. The first drive repeats the original light shower. The second starts near the rain peak over the road. Each drive writes a separate log and CSV. Use a fresh tag if the output folder already exists.

```powershell
./tools/weather/study.ps1 -Phase drive -Tag light
./tools/weather/study.ps1 -Phase drive -Tag heavy -DriveHour 16.273
python -B tools/weather/drive.py --tag light
python -B tools/weather/drive.py --tag heavy --compare light
./tools/weather/study.ps1 -Phase drive -Tag phased -DriveHour 16.273 -IncrementalGC
python -B tools/weather/drive.py --tag phased --compare heavy
```

The comparison checks the 40 m segment around the earlier run's longest frame. Timing relative to log messages is approximate because the completion message follows the CSV write. A match in time alone does not prove the source of a stall. By default the drive uses `-NoSound`, so timing measures dispatch of thunder cues. Playback and mixing need a separate check.

The `-IncrementalGC` switch applies only to the launched drive process. It requests incremental reachability and gathering with a soft 2 ms reachability budget. Check the drive log for the applied variables and actual collection times. [Epic’s guidance on incremental garbage collection](https://dev.epicgames.com/documentation/en-us/unreal-engine/incremental-garbage-collection-in-unreal-engine) describes the experimental status and reference-tracking requirements. Review UObject references and run endurance tests before considering a default change.

All drives cover 1.2 km in 75 seconds at 16 m/s. Results include the whole landscape. Different background loads mean frame rates and maxima are indicative.

| Drive | Outdoor rain | Average FPS | p95 frame | p99 frame | Longest frame |
| --- | ---: | ---: | ---: | ---: | ---: |
| Light rain | 0.11–1.95 mm/h | 68.0 | 16.69 ms | 18.24 ms | 52.00 ms |
| Heavy rain | 17.42–18.09 mm/h | 64.4 | 18.25 ms | 20.88 ms | 70.73 ms |
| Heavy rain with incremental collection | 17.46–18.10 mm/h | 69.3 | 16.09 ms | 17.26 ms | 43.05 ms |

The original light shower produced a 53.15 ms peak at 49.16 seconds. The repeat produced 52.00 ms at 49.16 seconds, within a few milliseconds of logged garbage collection. The nearest grid publication was 1.15 seconds away. The grid refreshed ten times with a median cost of 1.57 ms on the game thread.

At 49.19 seconds on the heavy rain drive the worst frame coincided with garbage collection. Reachability took 34.61 ms. The nearest grid publication was 2.97 seconds away and the nearest thunder cue was 2.44 seconds away. The incremental comparison reached the same stretch at 49.15 seconds. Collection spanned three frames and the first reachability iteration still took 22.53 ms. Both heavy runs scheduled three strikes and dispatched the two thunder cues due before the end of the drive within 40 ms of their intended starts. Profile object counts, engine allocations and the first collection iteration on a longer drive before changing the project defaults.

## Moving front baseline before the ground grid

At 16:28 on the storm day, the road recorded zero rainfall and 94% of road film capacity. The fields 4.8 km away received 13.87 mm/h. The same event was 3,532 m from the road and 7,589 m from the fields. Simcore returned thunder delays of 10.33 and 22.14 seconds. The hollow on the western side of the district had seven active fog volumes at 06:25 and none at 09:30.

All 78 images at 1280 × 720 matched the native readings at the three camera locations. The 27 selected native tests passed. After adding a bound on how much thinning rain can reduce extinction for custom presets, the eight focused tests including the new regression passed. The commandlet saved the weather material and reported the same existing GameFeatureData error described below.

| Camera study on RTX 3060 Ti | GPU median | Game thread median | Render thread median |
| --- | ---: | ---: | ---: |
| Fair | 11.76 ms | 11.09 ms | 14.91 ms |
| Storm | 12.65 ms | 11.01 ms | 14.89 ms |
| Storm with `-SimLeanSky` | 11.68 ms | 11.31 ms | 14.01 ms |

The stills use a frozen clock. They include the cost to draw rain where present. To measure the moving mesh and thunder scheduler on a 75-second road drive, run `./tools/weather/study.ps1 -Phase drive -Tag front`, then `python -B tools/weather/drive.py --tag front`. The capture uses `-NoSound`. Verify playback with the supplied WAV and check the in-game mix separately. The preview WAV and in-game thunder share the same synthesis code. The gallery displays a simulation estimate of the nearest audible strike and an animation of 73 rainfall grids covering 13:00 to 19:00.

The final Development editor build passed. On the 1.2 km moving-camera check at 1280 × 720, the full storm averaged 65.4 fps over 4,902 frames. Median frame time was 15.05 ms, p95 17.75 ms and p99 19.98 ms. Median GPU time was 13.26 ms. A single game-thread spike reached 53.15 ms at 49.16 seconds of travel. The trace does not identify its cause. Logged outdoor rainfall decreased from 1.93 to 0.11 mm/h. This drive covered light rain. It is not a worst-case storm benchmark.

The live run scheduled three strikes. Two thunder cues were due during the run and were issued 43 ms and 32 ms after their scheduled times. The third was due after the route ended. The timing check covers dispatch with audio muted. The standalone five-second sample was auditioned independently. Full indoor sound mixing and long drives through heavy rain remain to be tested. The dawn views show mostly diffuse shafts, and the storm can still wash out the horizon during a flash.

## Regional baseline before local weather

The first pass covers six presets at one-minute intervals for 8,640 samples. The native tool averaged 0.164 ms to reconstruct one sample on the development machine during compilation. The scenario samples at most once per simulated second. All 77 tests in the selected native suites passed, including four new cases for surface weather and travel. The 60-second Kesmark smoke check completed six runs with zero gaps.

| Local time | Air °C | RH | Visibility | Rain | Road film | Soil water | Road / track / walking pace |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 14:00 | 22.4 | 67% | 24.0 km | 0 mm/h | 0% | 0% | 100 / 100 / 100% |
| 16:00 | 16.6 | 100% | 1.47 km | 19 mm/h | 100% | 100% | 73 / 55 / 82% |
| 17:30 | 17.4 | 91% | 12.84 km | 0 mm/h | 80% | 97% | 89 / 68 / 88% |

The table uses the `thunderstorm` preset. Water percentages are fractions of the respective storage capacities. Visibility is the model output in kilometres. A view in the renderer depends on height, lighting, fog settings and exposure. The travel percentages are relative to each route's dry pace.

Unreal 5.8 Development built successfully. All three offscreen runs exited normally. The study checked 60 images at 1280 × 720, zero stale placements and agreement between the logged weather and independent native samples for all ten times in each run. No weather material compilation failures or engine ensures appeared. Median milliseconds per frame across the 20 camera measurements per mode on a GeForce RTX 3060 Ti were as follows.

| Mode | GPU | Game thread | Render thread |
| --- | ---: | ---: | ---: |
| Fair | 11.39 | 10.58 | 13.45 |
| Afternoon storm | 11.91 | 10.37 | 13.91 |
| Storm with `-SimLeanSky` | 10.85 | 11.74 | 14.59 |

The reduced-cost mode saved 1.06 ms of median GPU time versus the full storm. Render thread time increased slightly in this run. Repeat on a moving route and several hardware tiers before drawing frame-rate conclusions. Each measurement includes the surrounding scene. The study does not measure the time to stream in the district.

At 14:00 the fair road camera shows gaps of blue between cloud cells. At 16:42 the west view shows sunset light catching their edges. The storm camera shows a low grey ceiling at 16:00 and reflections through 17:03. A fixed rural camera has almost no ground detail by 17:30. Next, check twilight exposure with headlamps and settlement lights, look for stronger shafts at a woodland edge and verify the dense storm from above the cloud base. Distinct storm towers will require further material work.

The local ground and road material commandlets saved both masters but returned exit 1 with the existing project GameFeatureData configuration error. The study script checks for successful saves and rejects additional commandlet errors. Game launch also logs existing Cesium metadata and editor Python registration errors and a Nanite usage warning for an engine widget material. Track these separately from the weather materials.

## Evidence and calibration

- [FAO 56, meteorological data](https://www.fao.org/4/x0490e/x0490e07.htm) gives the saturation vapour pressure relation and describes the effects of temperature, vapour deficit, radiation and wind. The game uses a small water store for each surface. It is not a reference evapotranspiration calculation.
- [National Weather Service, fog ingredients](https://www.weather.gov/source/zhu/ZHU_Training_Page/fog_stuff/forecasting_fog/RADIATION_ADVECTION_FOG.html) informs the roles of cooling, humidity and mixing.
- [FHWA, traffic flow in inclement weather](https://ops.fhwa.dot.gov/publications/weatherempirical/weatherempirical.pdf) informs the direction of the travel effect. All pace factors are game estimates for the fictional setting.
- [Epic, volumetric clouds](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-component-in-unreal-engine) and [volumetric fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) describe atmospheric shadows, light shafts and resolution costs. Evaluate them in the actual map with existing exposure.
