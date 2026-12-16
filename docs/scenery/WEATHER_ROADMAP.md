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

Stages 4 and 5 now have a first pass. Set `"weather": "thunderstorm"` and use `-SimHour=15.7` to begin at 15:42 local time. The [weather settings](../../data/weather/README.md) describe the scenario copy tool. Existing local installations need the new generated material. With the editor closed and `UE_ROOT` set, run `./tools/weather/study.ps1 -Phase ribbons`. The complete materials phase also builds this asset.

- **Moving rain.** `WeatherSite` uses horizontal map coordinates in metres. The front follows the wind, with a crosswind bend and a propagation speed of 6 m/s plus the 10 m wind speed, capped at 20 m/s. Smooth bands within it create local showers and dry gaps. This is a fictional weather pattern with a daily repeat. The front passes the map origin at the authored peak hour. The sun stays on local time. Each site reconstructs its own 24-hour history when sampled.
- **Valley air.** Eight terrain samples 640 m from the site estimate the depth of a hollow. Water within the sampled neighbourhood and woodland shelter encourage cooling. Mixing and sunlight disperse the accumulated fog. A pool of at most 21 local Unreal fog volumes follows the camera on a map-aligned 510 m grid. The lower-cost mode uses only regional height fog with local weather inputs. Cloud shadows, directional light shaft occlusion and bloom are enabled in the full mode.
- **Rain and shelter.** A single mesh of wind-slanted, tapered ribbons wraps around the observer. Its topology stays fixed at 1,152 quads or 448 with `-SimLeanSky`. Dry and sheltered cameras hide the mesh. One upward visibility trace every 120 ms checks overhead cover when needed. This shelters a camera under a solid roof. It can miss nonblocking geometry and does not clip individual drops against nearby eaves or glass.
- **Lightning and thunder.** Simcore tests potential strikes against rain at the source every 24 seconds. The nearest active event within 11 km can illuminate the sky and produce a short jagged bolt. The bolt and brief light pulses can be disabled with `-SimNoLightning`. Thunder still follows after the estimated sound path divided by 343 m/s. The procedural mono sample combines a filtered crack, a low rumble and decaying returns. Only the closest event in each interval plays. The pulse, frequency, storm shapes and thermal coefficients are game estimates.
- **Scope.** The sky, rain, foliage and shared road and soil materials follow the local camera reading. A single rendered view still has one cloud layer and one weather input for each surface type. Distant tiles do not receive independent rain masks. The original regional sample remains the travel clock. The gallery's local pace values illustrate the estimate for that location. Simulated traffic still uses the district value.

Next work includes a world-space wetness texture, visible distant rain curtains, individual roof edges and windows, splashes, runoff, spatial rain audio and the seasonal work in stage 6.

## First playable pass

Stages 1–3 provide the regional forecast. The existing cloud field and preset definitions remain separate from this near-ground model.

`SurfaceAt` reconstructs the last 24 hours in five-minute steps. The session caches one result per simulated second. The road film can hold 0.55 mm of water and drains more quickly than the 3 mm store for surface soil. Both receive dew and rain and lose water to drainage and evaporation. These depths represent game storage capacities. The patchy road reflections are a material effect and do not transfer water downhill. Terrain shading retains existing shoreline wetness and reduces the new effect on steep slopes.

The sky actor splits extinction between distant atmospheric haze and a shallow fog layer. Solar elevation, cloud and moisture change the colour and intensity of direct and diffuse light. Cloud shadows and volumetric scattering allow light shafts where the sun, clouds and foreground line up. The dominant cloud layer sets the rendered ceiling. The cloud layout scale follows the layer's cell size. The [14-direction cloud tests](TERRAIN_ROADMAP.md) in A.3.32–33 supply two measured curves for converting cover to the engine material's noise bias. Interpolate between these curves in log scale. During the downpour the cloud bank thickens, so limit its extra bias to preserve shape at the lower edge. Foliage responds to gusts. `-SimLeanSky` retains the animated cloud layer and ordinary height fog.

The route clock advances more slowly for truck and motorcycle travel on wet roads and slower again on soft tracks. Walking uses a separate rate. The existing track classification and surface water set the pace, with no change to the path geometry. Rail schedules and timed waits are preserved. This is a travel-time approximation. It doesn't simulate tyres, braking distance or hydroplaning.

## Reproduce the comparison

Build the editor for UE 5.8. On a fresh checkout, build the [ground](REALISM_PASS.md) and [Pannonia scenery](PANNONIA_RUNTIME.md) first. For an existing installation with generated materials, set `UE_ROOT` to the engine installation directory. Run `./tools/weather/study.ps1 -Phase materials` from the project root once to refresh both generated masters. Close other editors on the project before saving them.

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

The default run refreshes the materials, makes temporary scenario copies in the build directory and renders two fixed cameras at twelve times and a hollow at two times in fair weather, the storm and the reduced-cost storm. One view faces east down the Lazne road. The other looks west over the fields. The camera study changes only the presentation time, leaving the live scenario clock alone. The review script checks logged values against the native samples and produces `out/Pannonia-Weather.html` and `out/Pannonia-Weather.csv`. Keep the capture directory and the generated `Pannonia-Thunder.wav` beside the HTML. The study freezes the flash at its start at 15:42 and 16:28. In live play it decays in under half a second. Choose a time and check **Compare skies and surfaces** to drag a divider across the same frame. In reduced-cost mode the reference is the full storm. The timing numbers in the gallery cover the entire view, including the landscape and buildings.

## Local weather checks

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
