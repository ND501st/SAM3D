# Weather

`presets.json`: the weather a scenario names in its `"weather"` (`simcore/weather_data.hpp`, `simcore/weather.hpp`,
`docs/TEST_RANGE.md`): the surface temperature, dewpoint, QNH, visibility and rain, the surface wind and the winds
aloft, the boundary layer, and the cloud layers (kind, base or "lcl", depth, cover in oktas, cell size, liquid water
content or extinction). Typical days chosen inside textbook ranges (`wmo_cloud_atlas`, `stull_1988`, `kunkel_1984`;
`docs/SOURCES.md`), each with a source and confidence. A preset's `air_war` names the air war's weather it plays
(clear, cloudy, poor).

## Daily cycle

Set a scenario's `"weather": "thunderstorm"` for the afternoon test, or choose `fair_cumulus` to compare the same time in fair weather. The existing scenario choices stay in place. The `-SimTime=hour -SimHour=16` launch options select the peak at the map origin. Use `-SimLeanSky` to turn off the near volumetric fog and cloud shadows while retaining the same simulation.

For a live preview without changing any source scenario, run `./tools/weather/study.ps1 -Phase prepare` in PowerShell 7 at the repository root. Launch the Kesmark map with `-game -SimScenario=../build/sky/weather/storm.json -SimHour=16`. Use `fair.json` for the comparison or `-SimHour=17.05` for the wet road in fading light. The regional storm ends at `-SimHour=17.5`, when the unlit road is already dark.

Each named preset can include this optional member.

```json
"cycle": { "range_c": 9, "storm_hour": 16, "storm_hours": 3, "peak_mmh": 19 }
```

- `range_c` is the maximum cooling below the surface temperature from the daily cycle, from 0 to 35 °C. Use this field alone for days without a storm. The actual swing follows solar elevation with a two-hour lag.
- Supply all three storm fields together. The centre is a local decimal hour in [0, 24). Duration is the full window, from 0.5 to 12 hours. Peak extra rain is greater than 0 and at most 150 mm/h. The window wraps through midnight and repeats daily. The example starts at 14:30, peaks at 16:00 and finishes at 17:30.
- The preset surface rain rate is the background. Without a cycle, dry profiles retain their original temperature, dew point and visibility. Persistent rain still wets the ground.

See the [weather roadmap](../../docs/scenery/WEATHER_ROADMAP.md) for scope, material refresh and the comparison run.

## Moving weather

At other locations the peak can come earlier or later. Wind direction sets front travel. Local bands can leave one road dry while a neighbouring road is wet. A nearby strike may produce thunder even when the observer is out of the rain. Use `-SimNoLightning` to suppress flashes and the visible bolt while keeping the sound. The `-SimLeanSky` setting also cuts the number of rain ribbons and disables local fog volumes and light shafts.

The full sky samples wet ground at 750 m spacing. Reduced cost uses 1.5 km spacing and omits distant rain curtains. Both modes keep the local rain and separate road and soil stores. The camera reads exact conditions and the surfaces interpolate between samples.

With the editor closed and `UE_ROOT` set, run `./tools/weather/study.ps1 -Phase materials` once on an existing installation to update the storm, ground and road shaders together. See the [comparison procedure](../../docs/scenery/WEATHER_ROADMAP.md) for the gallery and rain map.

## Listening

Wind, precipitation, local ground cover, temperature and the sun drive the sound mix. It combines [seven CC0 recordings](recordings/README.md) with procedural effects. No audio import is required. Use `-SimSyntheticWeather` for the original procedural mix. Use `sam3d.WeatherVolume 0.5` in the console for half gain or `-SimNoWeatherAudio` at launch for a silent sky. The default gain is 1. The [listening study](../../docs/scenery/WEATHER_ROADMAP.md#listening-study) includes eight stereo examples and the commands to reproduce them. For an audio-enabled drive use `-Phase drive -WithAudio`.
