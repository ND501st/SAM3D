# Strike damage at air defence sites

## Reading a hit in Campaign Review

The flight carries the reported site position. For a known formation, each member gets an equipment aimpoint relative to that fix. The first choices are fire control and search, followed by TELARs, launchers, guns and height finders as available. Additional aircraft cycle through those jobs. Support trucks, reloaders and generators can suffer collateral damage. The order does not consult hidden disabled flags. An old report can therefore send a pilot back to a damaged set or to the wrong position.

The **Assigned aim point** event records the intended component. **Impact** rows under weapons give each store's simulated location, aim, failure to function and component losses. The aircraft's release and overall delivery result still appear once per delivery. Damage and destruction events on the parent refer to the whole site. The parent position is its reference point. Individual positions come from the game's formation layout and remain estimates.

A disabled radar can take a battery out of action with vehicles left intact. Losing both search sets or all power can take a radar company offline. A site that has lost one redundant set can still report targets. Function measures the site's aggregate condition. For a particular radar, inspect its own state. Repairs can bring the site or an individual component back later.

## What the model does

- `AssignSiteAim` uses the nominal formation offset and the flight's intelligence fix. The release freezes that point. Moving the site or redirecting the flight later does not redirect a falling store.
- `SiteFall` samples the circular error distribution used by `WeaponKill`. A store gets one reliability check and each item inside the configured footprint gets a separate effect check with the site's protection applied. A single burst can disable multiple items. Repeated hits on disabled equipment do not earn another loss.
- The store profiles in `data/air_war/weapons.json` cover bombs, retarded and guided bombs, clusters, runway weapons, guided missiles, ATGMs, rockets, guns and the terminal effects of the three cruise missile types. A cruise missile still owns its flight and its accuracy. Its terminal record has no release geometry or aircraft load. The new terminal profiles and distance curves are game balance estimates.
- For each armed store, `SurfacePattern` scales the chance inside the footprint by distance, preserving zero effect against protected target classes. A support truck, radar and armoured vehicle in one formation can have different outcomes. Gun and rocket passes use a directional footprint and the configured effect per burst or salvo. The visual round count does not multiply damage. A fired burst in a played campaign raid reaches the ground after its travel time. Independent bomb falls in one played release share a visual event and arrival time.
- Strategic and local Pannonian support use the existing FAB-250 or S-5 load. A hit can affect several vehicles of either side. The ground war still owns the vehicle severity roll. Old support actions without a named store default to the bomb. At campaign scale this remains a single support pass at the action time. The standalone random-wave effects testbed has no campaign damage ledger.
- Scripted played loads missing a weapon definition retain the scenario fallback. The common footprint does not replace the electromagnetic seeker simulation for anti-radar missiles.
- Active campaign anti-radar missiles use the receiver and seeker already modelled. The [individual signal profiles](36_RADAR_SIGNALS.md) distinguish PRV-11 emissions from the P-14 and P-18 surveillance sets. The campaign checks nearby station equipment against the simulated burst, including a miss of the intended emitter.
- Played raids carry nearby site rosters into the mission. Conventional hits on those sites update the live firing group and return stable component IDs with the outcome. The campaign applies that list when accepting the outcome. Old outcomes can omit it. Played missions retain their own release and salvo timing and the player's battery layout.
- Section-based objects still use target-class aim points. These include airfields, depots, bridges and stations without an itemized equipment roster. There is no general simulation of damage spreading between separate sites. A formation footprint is a game abstraction. It does not model fragment trajectories, shielding by buildings or individual radar subassemblies.

## Damage and repair

The campaign uses the same rules for both opponents. Eligibility covers radar companies, SAM and gun batteries, their support equipment, command posts, headquarters, airfields, bridges, depots, factories, utilities and other fixed installations. Aircraft turnaround, troop replacement and the separate transport replacement ledger have their own rules.

| Grade | Repair load | Work after unloading |
| --- | ---: | --- |
| Minor | 1 lot | 48 hours |
| Moderate | 3 lots | 336 hours |
| Heavy | None | Irreparable for the rest of the campaign |

These durations are game rules. Repair lots, severity thresholds and the division of labour are balance choices. The simulation first decides if a component is disabled. Within the game's effective footprint, the inner quarter of the radius grades as heavy damage, through 65% as moderate and the outer band as minor. A direct casualty without measured separation defaults to moderate. A site with aggregate damage uses the share lost after accounting for its individual equipment. Loss of up to 25% is minor, up to 50% is moderate, and more is heavy. A lost fire-control radar can make a battery completely inactive without writing off all its launchers. Secondary damage to a previously disabled item is not simulated.

The existing engineer transport slots draw parts for air defence and command assets or construction stores for fixed works, plus diesel, from open, stocked depots, factories or ports. A trip must have a valid route when the campaign road network is present. Freight in transit stays on the inventory ledger. Losses en route debit that cargo. A shipment to an abandoned position cannot start the work. The truck is free again after unloading. Local crews then work in parallel. The campaign applies completion on the first simulation update at or after the deadline. A theatre with no freight inventory never grants supplies automatically.

Inspect an individual item in Campaign Review for severity and whether it is waiting for a delivery, under repair or written off. The site entry shows inbound supplies. Dispatch, unloading and completion appear in logistics events. Old recordings retain the previous results. Played raid outcomes persist minor and heavy component IDs. The campaign reconstructs the rest by replaying its action history, so old saves replayed with revised rules may diverge.

## Verification

Run the `site repair` and `site impacts` test filters in `simcore_tests`. These cover the two aggressor factions, stale fixes, target movement, retasking, unarmed stores, redundant sets, multiple exposures, save compatibility, a played scenario and review rows. Changes in equipment loss frequency can affect campaign balance. Compare fresh runs by time spent operational as well as end-of-week survivors.
