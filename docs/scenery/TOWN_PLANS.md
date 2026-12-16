# Pannonia town plans and crossings

October 1985 setting · revised 15 December 2026 · [Placement runtime](PANNONIA_RUNTIME.md) · [Landscape](RIVER_PASS.md)

[The subsequent waterfront pass](WATERFRONT.md) adds civic buildings, yards, gardens and terminals to these streets. The revised town atlas includes the additional footprints.

## Reading the plans

Open out/Pannonia-Towns.html and choose a settlement. The controls compare the earlier and revised building footprints at the same scale. The earlier layer includes the original through roads. Its renderer used to infer additional lanes in gaps between buildings. Those lanes were never part of the saved placement plan. The rivers and railways are shared geographic references. For individual fences, lamps, access strips and material assignments use build/placement/kesmark_range/review.html.

The proposed places are fictional. The references establish relationships between streets, lots, land uses and relief. They do not establish the exact metres, building counts or proportions of particular years used by this generator. No map tiles, photographs or historic town footprints are included in the game.

## Reference study

### Inherited plots

The [Hungarian National Archives survey of manuscript maps](https://mnl.gov.hu/mnl/bazml/keziratos_terkepek) distinguishes single-street villages with long plots in stream valleys from clustered lowland market towns. See the examples Tornaszentjakab T 160/1, Kondó T 175/1 and Mezőcsát U 429. The [Hungarian Ethnographic Lexicon entry on transverse barns](https://mek.oszk.hu/02100/02115/html/4-368.html) describes one variant in which narrow plots bring the barns together behind the houses. [Hollókő](https://whc.unesco.org/en/list/401/) is useful for the connection between the village, land holdings and cultivation. A protected village is an exceptional survivor. It would give a misleading impression to apply its whole appearance to every place in 1985.

* Vrbice shows the long street with gable ends and a shorter second line. A line of connected sheds would need separate rear access, so the generator leaves room for gardens and only uses outbuildings when the placement rules find a fit.
* At Polany a lane pulls away to form an elongated green. The subdivision can stop short where a pond, difficult grade or existing works interrupts it.
* A parish site or town hall is tested before private lots. A footprint that cannot fit is omitted. Ordinary houses mix the long farm-derived form with squarer detached houses. Their frontages share a setback along a short street.

### Towns and the growth of cities

[Bardejov's documented plan](https://whc.unesco.org/en/list/973) preserves long-lived trading streets, a generous market space and divided plots. Kesmark's older streets reserve a long central opening with a denser run of narrow retail fronts. Its railway and the sugar works give the industrial edge its own focus. Shops and civic buildings have their own uses in the planner and no longer depend on winning a generic house selection.

The [ICOMOS account of Nowa Huta, pp. 46–49](https://publ.icomos.org/publicomos/jlbSai?base=technica&file=2202.pdf&html=Bur&path=K046-58.pdf#page=46) describes an off-centre civic focus near an escarpment, major avenues leading to different destinations, and successive phases of housing. This is a precedent for the relationship of later quarters to older routes and terrain. It is a specialised postwar plan. Copying a symmetrical fan of avenues into all the older market towns would erase that distinction.

The [Prague population atlas study of Jižní Město](https://www.atlasobyvatelstva.cz/sites/default/files/14jiznimestoeng.pdf) follows the village cores, detached housing and separately planned estate districts across cadastral and later maps. Its history also distinguishes proposed neighbourhoods from the parts actually realised. The [1970 Kelenföld aerial, Fortepan / Tamás Urbán](https://fortepan.hu/hu/photos/?id=87264) shows long roads, rows of larger buildings and smaller plots at the edge. In [the 1975 view from Allende Park, Fortepan / Attila Mezei](https://fortepan.hu/hu/photos/?id=293278) pitched roofs remain directly in front of the repetitive slabs. See the change of grain across the river in the capital and the offset workers' estates in Tiszavar. Rows share a height and setback. Some urban row ends have point blocks. The cuts between quarters leave open ground.

[NASA's Landsat and SRTM perspective of Budapest](https://science.nasa.gov/photojournal/budapest-hungary-perspective-view-srtm-elevation-model-with-landsat-overlay/) shows the contrast between the plain and the broken ridges and the bend where the river exits the hills. The later satellite view informs regional relief only. The two banks in Pannonia have different development limits. The retained settlement centres are survey anchors. The built area can shift without moving named map and transport nodes.

### Employment districts

The [Zlín Architecture Manual](https://zam.zlin.eu/en/path/3-factory-premises) and [city architectural guide](https://www.ic-zlin.com/wcd/pages/atraktivity/brozury/01_zlin-architecture-up-to-1945_en.pdf) describe workshops near the station, a repeating structural module, long production buildings and a plan that persisted into nationalisation. Use the repeated bay and independent service court as the precedent. Factories here have two working fronts on a clear service street, a return lane, a stack and, where room permits, a secondary hall. Staggered bays distinguish the sugar works. Stations have a forecourt, a passenger building, a platform and a separate freight building. Existing mining and utility compounds retain their specialist process layouts. Their edges constrain housing. ServiceDrives projects the gates and forecourt edges onto nearby roads. It tries a regional link for outlying works where no local road is available. Each candidate is sampled every three metres or less. The first clear link under 1.5 km and 9% grade becomes a draped service strip. This is local access geometry. It adds no regional route. The access check is specific to stations and factories.

## Generation and limits

MapData::LaySettlement finds a nearby through route and generates short connected streets, with different plot depths, changes in bearing and unequal street lengths. Each settlement has a stable ID-based stream. Local edges sample the grade at intervals of up to 10 m and reject stretches steeper than 9.5%, occupied ground and water. The generator checks centre and corners of a proposed footprint and rejects wet ground or a rise greater than the smaller of 1.1 m and 5.8% of the diagonal. Buildings share the clearance index. Unused edges are pruned while preserving paths back to the through roads. Street intersections are geometric. The national navigation graph retains its original inter-town links. Lanes are local surface and frontage geometry, without a new network of traffic agents.

TownTrees runs after the placement plan has been resolved. It tries regular hornbeam or maple avenues, then smaller garden trees on deeper plots. A spatial index reserves space around the roads, tracks, yards, planned entrance strips, props, footprints and other new trees. These use the existing seasonal tree renderer, instancing and visibility distances. They are visual planting with no additional trunk collision.

The placement adapter carries the lot use to the rule search. Rebuild it and regenerate the assignments every time the urban layout changes. Follow [the runtime recipe](PANNONIA_RUNTIME.md#regenerate). To compare with a previous layout, preserve its plan.json as out/urban/before.json before regenerating. Run python tools/atlas/towns.py in the repository root. The optional comparison plate uses Pillow. The interactive atlas requires no server. The same command copies tools/atlas/streets.html to out/Pannonia-Streets.html. Use out/urban/shots as the capture directory to populate that gallery.

## Bridges

MapData registers road and railway crossings in the core, imported detail areas and remaining country, keeping separate road and rail decks. The span length accounts for crossing angle. BridgeCentre eases both halves onto a common tangent at a bend. The midpoint, the approaches where they join the road or railway, and the reference geometry for navigation all stay fixed. The close terrain raises a bank outside the river ribbon and blends back into the regional grid at district edges. The original strip leaves room for the replacement deck.

MakeBridge generates the span, ramps, beams, piers, guard rails, kerbs and road markings or rail and sleepers. The collision section omits small fittings. A closed crossing has two broken ends, barriers and a clear central gap. There is no persistent hidden box carrying vehicles over that gap. Unreal recooks only the changed component. A matched bridge, station or works keeps its viewpoint and omits the old duplicate scale model. When loading a running campaign the renderer adopts an already wrecked matched bridge. Simcore still retains the original static envelope for its coarse obstacle grid.

ASimMapActor exposes SetBridgeDestroyed(Key, bDestroyed) for scenario or Blueprint events. Keys are available from MapData::Layout().crossings. The two Kesmark examples are b_ralje@rava and rail_main@rava. Send true to close a crossing and false to restore it. When the session has a road graph, the actor binds to its nearby crossing by position and uses the existing session closure and discovery rules. An independent change in session truth also updates the actor. The actor keeps local state for rail and sessions without a road graph. These closures affect the physical deck only, with no rail timetable, train rerouting or persistent campaign state. The map takes events from the road graph and scripted state changes. It does not write changes back to a saved campaign. No damage threshold or structural fracture simulation is assumed.

Use -SimShotSet=towns -SimCloudCoverage=-1 -SimMapShots=<absolute-output-folder> on the Kesmark range scenario. This diagnostic closes and restores the two example spans during capture. The log records wheel-surface probes along both approaches and the deck and a missing centre when closed. The car test sweeps a 4.3 m by 1.9 m body 29 cm above the wheel surface from both banks. This is a kinematic clearance check. It does not reproduce individual vehicle suspension, braking or driver decisions. Tests in test_bridge_span.cpp also check a non-swimming route before closure, during closure and after reopening.

## Review run on 15 December 2026

The current Kesmark layout has 9,086 street segments across 57 places, 1,217.2 km of local streets, 2,848 retail lots and 53 parish or council lots. All 12,000 capital footprints passed the mapped road and river checks. The four dry placement plans rebound to their own map geometry without any skipped rows. The separate wet Kesmark plan passed the planner verification. All 372 catalogue entries passed the compatibility tests. Only qualifying assets appear in a particular district.

| Plan | Models | Surface patches | Hosts replaced | Surfaced strips | Clear entrances | New trees | New drives |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Kesmark range | 140,401 | 38,601 | 35,613 | 9,915 | 10,104 | 101,721 | 9 |
| Dombas | 140,815 | 38,780 | 35,693 | 9,945 | 10,148 | 101,950 | 9 |
| Rava dam | 141,063 | 38,788 | 35,713 | 9,953 | 10,173 | 102,023 | 9 |
| South | 140,927 | 38,780 | 35,713 | 9,945 | 10,164 | 101,955 | 9 |

The additional drive strips are generated from the accepted plan, outside the surfaced strip count. These checks use the shared base country and four separate district configurations. Counts are per load.

The map, mesh, ground, dressing, country and crossing selection passed 90 of 91 native tests. The outstanding scenario-location test reported seven river overlaps and two settlement overlaps. Those scenario coordinates and the check are unchanged by this pass. After the final curve and drive adjustments the two crossing tests and eleven ground layer, cover and realism tests passed again. The road graph check uses a wheeled route with one crossing. The Unreal run uses the Kesmark test map.

Win64 Development SAM3DEditor on UE 5.8 built successfully. The offscreen game loaded the dry Kesmark range with zero stale placements, 117 model instance groups, 140,384 collision instances and nine service connections. All 58 road bridges cleared the car sweep. Across 58 road and 19 rail spans, 57,966 wheel probes had zero misses and a maximum sampled rise of 0.106 m per metre. The two Kesmark examples passed intact, broken and restored probes on the component and in the world. The car stopped at both barricades during the road closure and cleared the crossing again after restoration.

Across 16 offscreen 1280 by 720 views the median GPU, game and render thread times were 11.18, 13.01 and 15.95 ms respectively. These measurements cover individual captures. Sustained play remains unmeasured. Startup logged Cesium metadata validation, a missing GameFeatureData rule and experimental Python tooling errors. The map and all 16 captures completed. This pass did not modify engine plugins or global project settings.
