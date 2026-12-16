# Civil electricity in Pannonia

October 1985 · [Water, town and works review](REACHES.md) · [Building the scenery](PANNONIA_RUNTIME.md)

## Historical references and design choices

The [Hungarian MVM history](https://mvm.hu/en/rolunk/azmvmcsoportrol/tortenetunk) describes the development of regional distribution utilities and nationwide coordination. [ČEZ’s historical chronology](https://www.cez.cz/cs/o-cez/vzdelavani-a-vyzkum/vzdelavani-a-energetika-zabavne/energeti-ahistorie-a-soucasnost/vyznamna-data-ceske-energetiky) records widespread electrification before the period and large thermal generating units entering service in the early 1980s. The [Czech national heritage catalogue](https://www.pamatkovykatalog.cz/trafostanice-15724112) documents a small brick transformer tower with a stone footing, metal door and projecting cornice. The [Bauhaus University Weimar index to East German building catalogues](https://www.uni-weimar.de/fileadmin/user/uni/zentrale_einrichtungen/ub_bibliothek/files/pdf/Baukataloge_03-2022.pdf#page=153) records standardized transformer houses and concrete pole stations. The older towers, postwar cabinets, pole transformers and larger industrial yards are original interpretations of those different generations.

The layout is fictional. The generating mix follows the two existing thermal sites and the Rava hydro installation. Capacities, losses, repair durations, power draw and service territories are gameplay estimates. No real utility network has been imported.

## The simulated network

* `simcore/scenery/civil_power.hpp` consumes the current country, inherited district and optional validated scenery assignments in the map frame. The national settlement list is joined by ID with both sets of detailed settlements. The local footprint positions take precedence. Outlying properties get rural branches. No old layout dump is consulted.
* Generating stations feed regional substations through primary and, where available, alternate lines. Each local branch supplies transformers and individual service meters. The pole-mounted units in the current plan remain at their own coordinates. Added kiosks use surveyed land. Built-in transformer rooms take over when a clear plot is unavailable.
* The model follows available supply from the source, then charges accepted demand and accumulated losses upstream. Equipment is rated from the intact layout. During a shortage, a whole request can be refused in stable address order. Line failure can leave power available through a reserve. A disconnected section gets no electricity. Switching back does not duplicate the service. An intact input is required at each level.
* Civilian factories, mills, mine buildings, stations and waterworks within a reserved site can have an independent branch. A works reports ready only when its own supply and each essential building meter are available. Industrial demand peaks during the day. Residential use peaks in the evening.
* Shops sharing the same building envelope share one meter. Separate infill and dock buildings get independent meters. Station, housing and industrial loads vary with their footprint and use. Open sheds and unglazed buildings can have electrical service without glowing walls.
* The current day and evening load bands use the scenario sky. Lamp demand drops to zero in daylight. The game recalculates on service changes, repair deadlines and day/night transitions. A redraw retains local outages by stable service key. A scenario clock reset clears old local outages.

## Runtime

The grid is a native simcore object owned by the map actor in the running level. It does not edit the country file or any campaign list. The Unreal scene receives the existing civilian availability state of matching generation and substation sites as an independent input. A local repair cannot override an externally closed site.

`UtilityAt` resolves an instanced component contact to its service key. `HasUtilityPower` queries service, and `SetUtilityOutage` accepts a key, an outage flag and a duration in simulated seconds. A duration of zero holds the outage for explicit repair. The actor accepts normal Unreal point and radial damage events with component instance contacts. Local outages use 15 minutes for a service connection, 30 for a transformer, and 60 for other infrastructure. These durations are adjustable game choices. Disconnected customers cease consuming power immediately.

For example, `HasUtilityPower("town/vrbice")` checks a village. For a works, use `works/` followed by its map site ID. `OnUtilityChanged` lets a Blueprint recheck its own availability when the balance changes. It fires once per recalculation, including daylight transitions. The map actor owns the runtime state. It does not replicate local repairs, save them across level changes or simulate a production process inside static scenery.

The shared object material reads an instance value at vertex stage. The signed value selects powered glass or a bulb diffuser. The map actor updates individual values when service changes. Twilight is a shared material parameter. A camera pool of at most 24 nearby lights illuminates the street surface. The light catalogue covers P041 through P050, including the lights tagged as service or visitor props. A paired or multi-arm lamp is one metered fixture. The glass and bulb layer numbers are verified during model packing. In the absence of the generated lighting material, the original scenery material still renders.

## Reproduction

1. Regenerate the district assignments following [Pannonia runtime](PANNONIA_RUNTIME.md#regenerate). Build the strict header check. Compile `tools/placement/check_power.cpp` as C++17 with the simcore include directory, then run it from the repository root with `kesmark_range kesmark_dombas kesmark_rava_dam kesmark_south kesmark_range-wet` as arguments. Save stdout as UTF-8 in `out/grid/audit.txt`.
2. Build SAM3DEditor for Win64 Development. Use the Unreal Python commandlet to run `tools/ue_pannonia_scenery.py`. The regular model material pass now generates both materials. With texture arrays already present, set `PANNONIA_GROUPS=L` to rebuild only the powered material. Keep generated assets and captures local.
3. Follow [the waterfront capture instructions](WATERFRONT.md#reproduce) with `-SimShotSet=grid -SimHour=17.35 -SimTime=hour`, saving images to `out/grid/shots`. This runs the temporary service checks in a separate game session. Use the regular scenario clock in play.
4. Run `python tools/atlas/electricity.py` to assemble `out/Pannonia-Electricity.html`. It displays the two Unreal comparisons, terrain views and the recorded service checks. Its switches do not issue commands to the game.

## Verification

| District | Buildings | Outdoor lights | Transformers |
|---|---:|---:|---:|
| Kesmark | 36,275 | 30,611 | 846 |
| Dombas | 36,356 | 30,611 | 848 |
| Rava dam | 36,379 | 30,611 | 852 |
| South | 36,379 | 30,611 | 849 |
| Kesmark, wet | 36,275 | 30,611 | 846 |

The verifier loads the live layout, checks every eligible envelope and model against its service connection, tests all 57 named settlements in each variant, and rejects stale scenery. All 285 settlement outage and restoration cases passed, including exact return to normal generation. Further checks covered supply balance, disconnected loads, overload bounds, reserve service, loss of all generating input, overlapping local and externally held outages, timed repair, active outages across a rebuild, daytime works operation, clock reset, idle updates, fixture meshes and collision. In the dry range, 36,117 buildings were on settlement branches and 158 on outlying branches.

The base scenery test served all 35,888 Kesmark buildings without a placement cache. With the library active the same check also served 377 infill and 10 dock buildings, plus 30,611 outdoor lights. In both cases all 20 civilian works branches contained essential meters. Their 66 essential building meters are part of the building total.

In the intact Kesmark evening check, 190.3 MW of generation supplied 178.2 MW of simulated demand with 12.1 MW of modelled losses. The capital and Kesmark service tests disconnected 12,035 buildings and 11,151 lights, then 1,470 buildings and 1,291 lights respectively. Every test begins with the full system in service.

## Geometry and limits

The new components use original runtime meshes with a second, simplified detail level. The kiosk, transformer house, cabinet, transformer yard, generating hall and transmission supports have simple collision. Wire spans are visual. Each cable uses the two towers’ individual attachment transforms, so it meets its support even when a route changes slope or direction. The local distribution and service connections are logical, with no wire strung to each customer. Ground surveys avoid roads, steep terrain, water and occupied plots for new local transformers and pylons. Unsuitable overhead sections are treated as buried. The simulation does not model AC voltage, transient behaviour or individual phases. Local outages change service and illumination. The meshes remain in place during repairs.

## Unreal check on 16 December 2026

The Win64 Development editor built successfully with UE 5.8. Only dry Kesmark was run in Unreal. The other layouts were exercised in native simcore. The editor game loaded three generators, seven substations and 846 transformers. These include 86 existing pole units and 760 freestanding transformer houses or kiosks. The survey produced 3,019 supports and 2,873 visible spans. All 66,645 building and light models resolved their connections. The model count differs from the meter count because a model can cover part of a building and some envelopes retain their basic geometry.

A physical collision query and ordinary Unreal damage event interrupted service at a transformer. The local test lost 96 buildings and 298 outdoor lights, then restored full service and generation. The two settlement captures matched the standalone service counts. The mean absolute pixel brightness difference between the powered and restored frames was 1.92 levels out of 255 for the estate and 0.92 for the street. Exposure and sky time advance between captures.

At 1280 × 720 the ten settled camera samples averaged 11.21–16.47 ms on the GPU, 12.30–13.60 ms on the game thread and 13.95–19.01 ms on the render thread. These figures describe the complete views and exclude startup. They do not isolate the grid's cost. The virtual shadow map job queue reported an overflow during initial rendering. The Python commandlet also reported the project's existing missing GameFeatureData asset-manager rule. It saved the powered material, which loaded successfully in the game.
