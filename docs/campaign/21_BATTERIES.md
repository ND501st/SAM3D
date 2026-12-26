# Tactical air defence in the campaign and live scenarios

## Reading a recording

Open Tactical Battery Review and select a run. It opens at a deployed receiver's recorded track, preferring an Osa. Inspect the parent to see its vehicles together. Select an individual vehicle for its own observations, status and most recent firing or incoming ARM event. Use View from here for the local picture. A return, a command cue and a firing decision are distinct. Dashed tracking lines are observations. The earlier campaign coverage intervals are estimates.

## Command and equipment

The national command and movement planner still assigns the mission and location. The sector board delivers delayed reports. A fresh group report can alert a battery. Local receivers check aircraft independently of flight role, with sampled sweeps, altitude and signature estimates, terrain and interference. The campaign resolver uses recent local evidence for the relevant flight to choose eligible mounts. It retains parent IDs for command, scoring and intelligence and child IDs for the firing record. A two-coordinate radar supplies no altitude.

| Equipment | Game interpretation |
|---|---|
| S-75, S-125 | Local search or sector cue, shared director, separate rails and loaders. A guidance loss stops the engagement capability. A search loss can leave external cueing available. |
| Kub | Shared acquisition and guidance vehicle with separate launchers. |
| Osa | Integrated search and track on each vehicle. A disabled vehicle removes its own channel and ready load. |
| Shilka, Strela-1 | Individual radar guns and passive launchers respectively. Strela has no invented radar transmitter. |
| S-60, KS-30, ZU-23 | Shared gun director where present. Optical mounts log bursts without radar. |

The game rotates a watch among healthy integrated vehicles. An alert expands the watch temporarily. A lost Osa command vehicle relaxes coordination. The campaign allocates surviving eligible mounts in rotation, subject to channel and stock constraints. A longer shared-director engagement may employ a second launcher or supporting guns. Additional fire does not grant independent extra kill rolls. The number of guns in a ZU-23 section without a manifest is estimated from its aim points.

The existing formed march, setup and check phases remain in use. Dispersal and road compression use the same equipment slot for radar position, presentation and movement. The Osa pair layout comes from the existing game formation. Local road movement, ordered moves and the player's independent march inhibit campaign radar activity. The game applies a modest concealment modifier to established mobile positions in the human intelligence model.

## Scope and estimates

Campaign and live play have different clocks. Campaign engagements are still evaluated per pass, with flight-level authorization and estimated SAM launch times and paths. Local track symbols mark recorded in-range returns. They do not prove continuous illumination. Command delay, watch timing, radar curves, salvo size, camouflage and formation offsets are gameplay estimates. Guns count bursts without individual shell stock in the strategic game. Command networks do not simulate each voice exchange.

ScenarioRunner and MissionBridge use the roster for live neighbouring gun and missile effects. The detailed player console, autonomous Osa fire model and native electromagnetic seeker remain separate. The bridge's abstract ARMs can select active neighbouring sets. The [ground signal registry](36_RADAR_SIGNALS.md) also supplies live radar companies without launchers. Legacy missions without vehicle manifests can retain site-level behaviour. Live missions keep their existing tactical timing, reload and assignment rules. The Unreal director uses the shared layout where supported by a model. No new art is included.

## Historical basis

* [East German S-75 history](https://www.flak11.de/S-75.htm) distinguishes guidance equipment and launchers.
* [P-15 service history](https://www.flak11.de/RBS-15.htm) describes its association with Newa units.
* [US Army ODIN on Kub](https://odin.t2com.army.mil/WEG/Asset/2K12_Kub_%28SA-6_Gainful%29_Russian_Surface-to-Air_Missile_System) describes the separate radar vehicle.
* [PU-12 service history](https://www.flak11.de/PU12-0.htm) describes battery posts and the wider reporting network.
* [FM 100-2-3, organization chart](https://upload.wikimedia.org/wikipedia/commons/a/a7/Fm100-2-3_-_The_Soviet_Army%2C_Troops%2C_Organization%2C_and_Equipment.pdf#page=47) provides a late Soviet comparison for mixed regimental air defence. Pannonia retains its scenario order of battle.

## Checks

Use tools/review/audit.py and tools/review/battery.py on the two completed tactical logs. The latter checks source IDs, event endpoints against recorded vehicle locations, observation modes and closure. Run tools/review/radar.cjs on the bundled HTML with Playwright and Chrome for the opening track, individual observer and firing links. The focused C++ suites cover inventory, channel loss, movement, FX and battery behaviour.
