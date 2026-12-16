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

## First playable pass

Stages 1–3 have an initial implementation. The new [scenario settings](../../data/weather/README.md) drive the whole district. The existing cloud field and preset definitions remain separate from this near-ground model. Local showers, terrain shelter, visible drops and storm audio are future work.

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
pwsh -File tools/weather/study.ps1 -Tag weather
python -B tools/weather/review.py --tag weather
```

The default run refreshes the materials, makes temporary scenario copies in the build directory and renders two fixed cameras at ten times in fair weather, the storm and the reduced-cost storm. One view faces east down the Lazne road. The other looks west over the fields. The camera study changes only the presentation time, leaving the live scenario clock alone. The review script checks logged values against the native samples and produces `out/Pannonia-Weather.html` and `out/Pannonia-Weather.csv`. Keep the capture directory beside the HTML. Choose a time and check **Compare skies and surfaces** to drag a divider across the same frame. In reduced-cost mode the reference is the full storm. The timing numbers in the gallery cover the entire view, including the landscape and buildings.

## October checks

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
