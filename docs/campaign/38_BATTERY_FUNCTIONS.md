# Battery equipment and outages

## Reading a new campaign recording

Select a station or battery in objective view and open Equipment. Select a vehicle to inspect its duty, condition and any restriction. A search radar can be on the air while its battery cannot fire. A disabled part, a surviving part waiting for power or a cue, and a whole site lost to ground action have different meanings.

At a radar company, follow the local search report, the PRV height fix and the copy received by the sector or HQ. The cue time and the time the height was measured can differ. A retained height has an age and a source. After 40 simulated seconds it becomes unknown, even in a gap between sweeps. The horizontal track has its own expiry. A second aircraft in the same flight cannot inherit that height. A fresh measurement from another source can supply height again. An interruption does not erase what has already reached a controller.

## What depends on what

| Equipment | Consequence in the campaign |
| --- | --- |
| P-14 and P-18 at a company | Each has its own sweep and location. Either working search set can cue the height finder. |
| PRV-11 | A dedicated cued measurement. Losing it removes that source of altitude. Search and reporting continue. |
| P-19 and P-40 | Separate regimental posts, each with its own search set. Common transport is divided across the posts. |
| Shared generators | One surviving generator with diesel can sustain the site. Losing the last cuts powered sensors and central fire control. Exhausting diesel also stops the plant until supplies arrive. |
| S-75 and S-125 | Search and the director can fail separately. A surviving director can use an available outside cue in the campaign. A surviving search set can report after loss of fire control or launchers. |
| Kub | The combined radar and the individual launchers have separate states. A round already in flight depends on its assigned controller. |
| Osa and Shilka | Each integrated vehicle loses its own receiver and weapons together. A lost command post cuts the automatic reporting and cue path. Local sets can continue. The shared PU-12 is represented once with the gun element of mixed units. |
| S-60 and KS-30 | Without a director, surviving crews use local sights under the game's visual limits. Towed units require available transport to start a move. |
| ZU-23, Strela-1 and dedicated Strela-2 teams | Local mounts have separate losses. The militia's common roster is divided among the sites that draw from it. |
| Transloaders | Loaded weapons remain usable. Handling capacity falls with the surviving share of loaders. No loader means no transfer from local stocks. Disabled racks cannot receive new rounds. |
| Transport, fuel truck and liaison vehicles | Lost transport increases the time needed for the next move. A shortage of tractors adds round trips to move the remaining working guns. A radar company without any assigned trucks cannot start a move. |
| Workshop and spares vehicles | External repair preparation takes four extra hours for missing workshop support and two for missing spares. One extra kit per missing service travels on the repair convoy. The original repair grade and work times still apply. |

## Scope and assumptions

These are game rules. The shared generator bus, visual fallback, transport delays and repair preparation are estimates. Movement is timed per formation. The workshop and spares affect mobilisation of a repair team, with no automatic replenishment. Losing an auxiliary vehicle changes the site's aggregate condition. That same loss is divided out when evaluating an otherwise healthy crew.

The full equipment model applies to the Pannonian campaign order of battle. Reduced standalone scenarios assume organic services for omitted roles. Objects without a manifest keep their authored sections, including the Bugac battalion headquarters. Border stations have component rosters, a separate reporting path and a finite initial load. Their depot and repair networks remain abstract. See [Defence watch](39_DEFENCE_WATCH.md). The player console retains its own equipment, crew, communications and electrical simulation. The mission bridge uses the roster for neighbouring sites and their emissions. Portable teams embedded in a larger unit without their own issue of ammunition do not gain an additional independent weapon stock.

Campaign Review reads the recorded status of each component. A new recording is required to see new status labels. Old recordings retain their original observations. Changing the simulation can change outcomes when replaying an older action log.

## Verification

The battery cases in the review and rebuild test suites exercise the national roster, separate receiver failures and height expiry at both desks, a played scenario, continuing controller support, local sight fallback, movement restrictions and a depot delivery through a damaged loading section. The stock test checks the depot, convoy, receiving store and ready rounds against the conservation ledger.
