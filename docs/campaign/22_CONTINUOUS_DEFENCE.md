# Air defence and controller vectors

## Reading a replay

Choose a Pannonian fighter under objective truth and leave sortie events enabled. For 30 seconds after an instruction the dashed line ends at a circle. Green marks a projected meeting point and amber marks a reported area. The event details give the report age, motion confidence before ageing and horizontal distance ahead of the observation. A circle is a controller instruction. It says nothing about whether the aircraft found its target. A wingman can fly offset, and a pilot can take over after a local sighting.

The previous controller sent pilots to a plot. Now the sector board estimates horizontal motion from separate accepted observations of the same subject and raid. Each observation has already passed through sensor error, reporting delay and controller availability. Displacement relative to measurement error, manual handling and consistency with earlier estimates determine confidence. Age reduces the probability of using that motion. The random draw is keyed to the campaign seed, raid and observation time so repeated evaluation of a single plot cannot reroll it.

The controller projects through the report delay and solves for equal arrival times at the fighter's estimated outbound speed. The total extrapolation is capped at four minutes from observation. An unreachable solution, insufficient evidence or an old report gives an area to investigate. The controller has no access to future waypoints or the target's actual current position. The existing local pursuit model remains separate. Visiting fighter escorts, sweeps and patrols can also divert on ground control or AWACS warnings. The controller must have warning authority, the right net, service year, reach and an available channel. Ground stations check the horizon and terrain. Each receiving flight builds a motion history separately for each transmitting post and subject. An unreceived report cannot improve a solution. A reported position can trigger investigation but cannot supply visual identification or authorize a shot. The vector marks the predicted contact point. The route planner flies a bounded diversion toward it and may return to the original mission.

## Surface engagements

The recurrent campaign runs surface engagements on the air clock. A station selects from airborne raid members, checks its equipment and channel availability, charges stock at launch, and resolves a moving round later. Loss of guidance, target disappearance, expiry, miss, damage and destruction are separate outcomes. A battery can fire again within a single pass. Campaign gun bursts resolve at the next update. The campaign uses an effective missile speed and a probability of damage, with a separate simulation for the live scenario. Cruise missiles enter the same radar sweeps and surface clock as crewed tracks. Each has a stable slot. Interception consumes stock and produces a missile loss without a pilot casualty. The legacy resolver remains available in scenarios that do not run the recurrent air clock.

Live neighbour emitters use the location and identity of the individual radar. The live electromagnetic model follows the seeker and records the burst and the affected device. Where signatures are unavailable the game reuses search and tracking emitter definitions. The recurrent campaign now advances the same EM seeker and fuze in 0.1-second steps inside a local scene centred on the assigned radar. A carrier needs a current receiver indication and a compatible seeker. Availability and radio silence update every two seconds. Campaign Review records intermediate positions, launch and burst. Misses do not trigger a second damage roll. The local scene approximates terrain as flat and contains only the selected emitter, so adjacent decoys and retargeting between sites remain limited to live scenarios. Tactical sets without their own waveform use the two Osa profiles as game proxies. Long-wave surveillance radars are excluded from this substitution.

## NATO reconnaissance and fighter strength

The district pool starts with 30 F-4Es, 12 F-4Gs, six RF-4Cs, 24 F-16As and 24 F-15Cs. The national theatre multiplies these counts by 1.5, giving 45, 18, nine, 36 and 36 respectively. Counting reconnaissance Phantoms, the opening family ratio is 2:1:1. The F-4E can fly fighter cover alongside its existing tasks. Losses, reinforcements and readiness can change the mix on any particular sortie.

Photo reconnaissance uses one element of up to two aircraft. The planner can send the last serviceable aircraft alone. Damage assessment uses a single aircraft and advance reconnaissance is capped at two. RF-4Cs remain unarmed. Escorts and sweeps have separate callsigns and can fly alongside the photo aircraft. In the original recording 02f5bf25, Wolf 20 was a pair, with Magnum 22 on a sweep.

## Fighter escorts

Escorts protect the nearest active reconnaissance, attack, jamming or suppression flight in their package. Every two seconds a fighter can leave the scheduled route to screen a threat within 55 km of the protected flight and 75 km of itself. The pilot uses recent onboard observations (30 seconds) and received reports (90 seconds). These limits are gameplay settings. Screening can start before identification. The normal identification and release rules still govern firing. Short-range stores bring the screen closer to the protected flight. Close pursuit and defensive breaks can interrupt the screen.

Fighters on patrol, sweep or escort duty recover after expending their missiles and finishing support for their last semi-active round. Gun-only loads are exempt. Pannonian patrols release their assignment to the existing controller. Visiting escorts can request cover on depletion, fuel reserve or when outnumbered with only short-range weapons. A receiving CAP or sweep within 45 km can cover the reported position for the remaining life of the call. Relief depends on radio delivery and availability. It does not spawn reinforcements or permanently transfer a flight.

Inspect individual aircraft or their flight in objective view with sorties enabled. New recordings show remaining stores and recent decisions. Search for Screen package, Request escort relief, Accept escort relief and Return to base.

A sweep can temporarily screen its own package when a reported threat gets within 35 km of the protected flight. An armed fighter can interrupt a scheduled leg to investigate. Package members can call for cover over the flight net during a warning, break or close encounter, or when low on stores or fuel near a contact. A helper needs a readable call and available missiles. A recent reported contact can guide the response, otherwise the caller gives its own position. The receiver still needs its own firing clearance. The cover task lasts 24 seconds unless renewed or cancelled. A defensive break takes priority.

To distinguish a decision from manoeuvre onset, compare **Cover wingman** under Sorties with the following route revision. In the seed 6 national run with the revised roster, Wolf 51-1 screens the solo Tiger 50 at 07:27:58. Wolf 51-2 receives the call at 07:29:42 and changes course at 07:29:44. A warning interrupts that response.

## Fighter decisions and motion

The campaign pilot picks a direct approach, offset or stand-off from local fixes and delivered reports. Successive reports can supply an estimated direction. On a single plot the pilot guesses, so a surprise approach can fail. An apparent closing target or a lock warning discourages an offset. The target's private awareness is never an input. Flight members share a seeded preference for splitting, and a receiver on a different flight can take a supporting angle. Each must have a cue. This is opportunistic coordination with no negotiated time-on-target. The pilot reconsiders within 24 seconds, earlier on a new subject, loss of reach, warning or close encounter.

A silent offset suspends onboard radar search and emissions. The pilot can lose track. Radar support for an existing semi-active shot takes precedence. There is no hidden reduction in the other aircraft's receiver sensitivity. The actual sensor, identification and firing rules still apply.

An aircraft that expends its last extended-reach missile may preserve short-range missiles and turn away. For this gameplay decision a forward range of at least 15 km counts, as does a rear-only weapon reaching 20 km. R-23T, R-24T, R-27T and R-73 in the current data retain extended cover. AIM-9L/M have an 8 km forward range and count as close weapons. These are posture thresholds only. The missile envelope is still calculated separately. Total missile depletion triggers recovery for missile-equipped fighters.

For guarded reconnaissance the planner can reserve a second pair from available squadrons on a trailing sweep. Pannonia's duty planner can raise the patrol ceiling by one pair when all patrols are committed under threat. Existing readiness, fuel, launch timing and radio checks apply.

CombatMotion steps the shared Aircraft model in increments up to 0.2 s during tactical turns. Bank, airspeed, load, roll and climb persist during the manoeuvre. Visiting types use faction flight data. The ten Pannonian fleet types have provisional gameplay profiles in combat_motion.hpp. Routine routes and recovery still use strategic navigation. Review reports ground speed and absolute turn rate from consecutive samples, so brief peaks may be smoothed. The decision buttons are historical events.

## Pannonian patrol borders

Routine CAP uses a fixed national boundary from the country map, separately from sector priorities and the moving front. The planner checks the full orbit, including turns, and searches inland for a better station if necessary. A scramble keeps its own home station. Reaching an intercept point sends the fighter back toward that station unless a new order intervenes. The controller checks a report aged by its estimated motion before assigning a fighter. An external contact must have credible motion into the country within two minutes. The rendezvous must be inside, including the wingman's offset. Expired or outbound tasks release the fighter. A close defensive break or the geometry of a turn can still take an aircraft across the line. Run `python tools/review/patrol.py --vectors <recording.samlog>` to check on-station samples, orders and intercept route endpoints separately.

At tactical zoom the objective review expands flights with recorded member tracks. It also expands when members separate on screen. A grouped marker follows the first surviving airborne member. Older recordings with shared positions keep their original grouping.

## Reading observations

Select an aircraft to see clickable radar symbols beside reporting ground search radars. Dim symbols show older reports. Arrows run from the observing aircraft to its recorded fix, with opposing observations on opposite sides. Sensor filters still apply. An aircraft can see a return before positively identifying it. The map uses the recorded observation point, which can differ from the actual position.

A sampled missile still airborne at the recording cutoff ends at the final sample. The inspector marks the outcome unknown. A launch exactly at cutoff has only the launch position.

## Aircraft inspector

In objective view, select a flight or aircraft to see its roster, task, elapsed sortie time and individual aircraft cards. Tail pairs use a shared filed lead and departure timestamp. The first active member supplies a grouped track. GS is horizontal ground speed from consecutive positions. Expand telemetry, routes and decisions for coordinates, turn rates, orders and the original evidence. These controls never substitute objective aircraft data for observer plots.

Detailed motion rows optionally append remaining fuel and tank capacity in kilograms after yaw. The aircraft card reads the latest recorded value through the cursor. Legacy visiting recordings may show a marked flight estimate from the most recent route leg. A percentage-only live recording uses its recorded percentage. Unavailable loads stay unknown. Missile counts and gun seconds come from air weapon inventory events. Planned per-aircraft strike loads use the flight release event, and anti-radar inventory is reported at flight level.

## NATO Sparrow allocation

From the 1985 scenario onward, choose a single Sparrow generation per sortie member. The package, flight and original member slot identify the aircraft. Standalone fights use the scenario target ID. A separate seeded draw keeps a member's choice stable when the leader is lost or the aircraft meets another flight. A small sample can differ from the specified probabilities.

| Type | Sparrow load | Other air weapons in 1985 |
|---|---|---|
| F-15C | Four, 50% AIM-7F or 50% AIM-7M | Four AIM-9Ms and gun |
| F-4E | Four AIM-7Fs | Four AIM-9Js and gun |
| F-4G | Two, 50% AIM-7F or 50% AIM-7M | Two AIM-9Js |
| F-16A (Block 10/15) | None | Two AIM-9Ms and gun |
| RF-4C | None | None |

The early F-16A retains its search radar, two Sidewinders and gun. Only older saves explicitly recording the interim two-Sparrow load can replay with it. The F-4E retains its original load. The F-15C and F-4G use `sparrow_count` and `aim7f_share` in `data/air_war/air_combat.json`. The selected stores replace any existing Sparrow allocation. New saves retain their settings in `sparrow_loads`. Pre-change saves and earlier eras use the historical baseline.

## Pannonian MiG-21MF equipment

The standard MF carries two R-13Ms, two R-60s (R-60Ms from 1984) and a GSh-23L. The optional `mig21mf_r3r` equipment set exchanges the R-13Ms for two R-3Rs and uses the RP-22 radar. Aircraft identity, flight model, warning receiver and gun remain unchanged. The R-3R uses the short-range semi-active missile model with no inertial grace period. Head-on shots are possible within the game envelope. Maximum head-on range varies from 4 km at ground level to 8 km at reference altitude. The minimum range is 1 km. Radar support, identification, aspect, seeker angle and launch load still apply. It has its own inventory, shot and munition ID. Its mesh and motor effects use the K-13 as a visual proxy.

In `data/air_war/air_combat.json`, set `alternate_share` on `mig21mf` between 0 (standard only) and 1 (all eligible Pannonian tails). The default 0.35 is a probability per aircraft, so the actual fraction varies. The campaign seed and tail ID keep the choice stable across rearming and repeat contacts. Saves record the original shares. Older saves without these shares retain the baseline fleet. Standalone air fights use their scenario seed and target ID. Both fits start in the 1974 game era. The standard lookup remains the baseline for abstract planning. Air weapons still consume the campaign's pooled air loads.

Sources disagree on MF radar equipment. [Rothenburg's aviation museum](https://luftfahrtmuseum-rothenburg.de/flugzeuge/mig-21/mig-21-mf/) documents the RP-21MA, while [Eduard's MF overview](https://www.eduard.com/out/media/84177.pdf#page=1) describes an RP-22. [Polot's R-3 history](https://polot.net/en/r-3-r-13m-guided-missile-2020-3936) links the R-3R to the RP-22. The mixed fleet is a fictional Pannonian choice. Radar performance, missile parameters and availability dates are game estimates.

For a playback check, use the 24-hour seed 6 Atoll recordings in objective view. In the NATO run select MiG-21MF 6 and play through D01 05:19:08. Its R-3R count drops from two to one while aircraft 7 still has both. At 05:19:22 aircraft 6 fires an R-60M. The Pact run shows aircraft 53 firing an R-3R at 05:33:00 and the result four seconds later. These are regression examples for this version.

## Pilot decisions and voice reports

For new continuous campaigns, each pilot keeps a current purpose separately from the best target for a shot. A scheduled turn, a weapon cooldown or momentarily losing the target cannot on its own take control away. Repeated evidence of a better task can change the purpose. Warnings can interrupt it immediately. After a break the pilot checks again before resuming. If a local contact vanishes, the pilot can search its last estimated path for up to 18 seconds. Escorts can use a copied wingman observation immediately and hold the last cover point for up to four seconds between cues. Uncrewed decoys remain targetable and follow their plans without generating pilot decisions. A new report carries its original date. The pilot can search the reported area but needs a local fix and the usual identification checks to shoot.

Mission, cautious, committed, close fight, evasive, rejoining and recovering are individual pilot states. In Campaign Review select a member or tail and expand the state line to see its previous state, reason, observation, alternatives, weapons decision and recent radio calls where recorded. Selecting a flight shows the acting lead. The detailed state is available in objective truth. A specific controller or aircraft sees its own dated messages and estimates. A missed transmission does not appear in the intended recipient's picture. The radio filter applies to the Air view as well as Signals.

A copied commitment holds routine vectors and relief assignments while warnings continue. Status is renewed after 60 seconds. A missed call retries after 10 seconds and a missed release expires after 90 seconds without renewal. The aircraft can still act locally without a working radio. Wingmen can copy a call immediately. A controller passes a rounded search area to other flights on a later communications tick, subject to channel capacity, range and reception. Identified Pannonian pilot reports can also enter the sector board. Loss claims require a surviving visual witness. A copied identified loss retires older warnings for that track at that post, without declaring the entire package destroyed.

The [1973 pilot account](https://www.airandspaceforces.com/app/uploads/2024/09/AFmag_1973_10.pdf#page=43) and [1987 TAC report](https://www.acc.af.mil/Portals/92/Docs/ACC%20SAFETY/COMBAT%20EDGE/TAC87_07.pdf#page=18) inform the NATO use of Judy for takeover with a local contact. The [later joint brevity glossary](https://www.alssa.mil/Portals/9/Documents/mttps/brevity_2025.pdf?ver=cm6IQtKGlwVtQPbVyTxsYg%3D%3D) informs terminology such as Fox One and Fox Two. Non-NATO calls use plain English game translations. Controller replies describe the game's existing identification policy. The procedures, thresholds, clock sectors, and timings are game approximations.

### Launch sightings and store losses

Clock directions are relative to the caller's nose at the time of observation. Smoke sightings use the actual air or surface launch point, visibility, terrain, viewing direction and pilot skill. A nearby member of the same flight can call out a plume the intended victim missed. Radar warnings are separate. A copied call can prompt a break and a mixed countermeasure burst without revealing a seeker or confirming a target. The simulation samples the launch, not each later point of the smoke trail. The call is a recorded message, without recorded speech audio.

The year-specific fits in `data/air_war/countermeasures.json` set initial stocks. Unsupported fits have no dispensers or tanks. The reaction profiles in `data/gameplay/reactions.json` govern jettison decisions, with an estimated 25% fallback for Pannonian close support. A tank represents an estimated tenth of the existing capacity, capped at 30% total. External fuel drains first. Losing tanks reduces capacity and removes only the remaining external fuel. The game applies a simplified surface missile probability adjustment for a break and appropriate countermeasures. A dropped attack load cancels only that member's pass. The roster records the loss separately from group weapons release. This model belongs to the strategic campaign shared with Unreal. The separate played encounter uses its existing reaction chain.

For a comparison run append `--shadow-pilots` to the campaign recorder command. Only proposed decisions are added. `--legacy-pilots` keeps the previous behaviour. Saves lacking the mode use legacy replay. Run `python tools/review/pilots.py --baseline old.samlog shadow.samlog` to check unchanged records, then run it on the new logs to audit AAM calls, controller holds and repeated route changes. The turn metric looks for three alternating heading changes of at least ten degrees around a return to route of at most thirty seconds on recorded raid members.

## Sources and checks

The [1959 Electronic Design account of SAGE](https://www.worldradiohistory.com/Archive-Electronic-Design/1959/Electronic-Design-1959-01-21.pdf#page=8) describes a computed interception point. [MIT Lincoln Laboratory](https://www.ll.mit.edu/about/history/sage-semi-automatic-ground-environment-air-defense-system) describes the wider computer-assisted air defence system. A [declassified assessment of Soviet command arrangements](https://www.cia.gov/readingroom/docs/CIA-RDP80B01500R000100090003-2.pdf#page=3) provides context for fighter and missile coordination. The confidence curve, timing limits and damage probabilities are game parameters.

Run the review, routes, FX bridge, battery and ARM drill test groups. For both recordings run tools/review/audit.py and tools/review/battery.py. Open the bundled viewer through tools/review/radar.cjs to check both campaigns in Chrome. The Unreal automation group SAM3D.AirWar includes a campaign raid and an emitter drill.
