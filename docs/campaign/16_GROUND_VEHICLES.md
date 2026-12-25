# Persistent ground vehicles

SimCore owns identities, positions and outcomes. Unreal and Campaign Review
consume that state. A rendered object is never a second combatant.

| Phase | Work | Acceptance |
|---|---|---|
| 1 | Expand equipment counts under fielded formations for both sides | Stable owner, type and serial with no duplicate child trees |
| 2 | Deploy, march and disperse individual vehicles | Positions persist across detail changes and losses |
| 3 | Connect pilot and ground observations to those positions | Observation identifies a subject without giving the pilot objective truth |
| 4 | Resolve direct hits, uncertain releases and friendly fire | Only the struck vehicle changes state, with damage separate from loss |
| 5 | Account for recovery, maintenance and replacements | No free resurrection, no second charge for an aggregate loss |
| 6 | Feed readiness and losses to campaign commanders | Formation strength and holdings reflect vehicle outcomes |
| 7 | Record vehicle histories and inspect them in Campaign Review | Scrubbing, owner links, damage and terminal positions remain consistent |
| 8 | Present the same identities in local missions and Unreal | Nearby vehicles have separate poses and distant vehicles cost no actors |

Verify with the 9th Motor Rifle Division and its opponents before applying
the same rules to all deployed formations. Use seed-controlled replay and
compare recording on and off. Keep older campaigns on their original rules.

## Implementation and scope

1. New campaigns with the ground war enabled build vehicle records from each fielded formation's equipment tree. The roster covers equipment with combat weights, truck entries and UAZ-469s. Dedicated air defence sites keep their own components. A vehicle ID includes side, owner, model and serial. Replacements have separate IDs. Saves without the vehicle flag retain legacy behaviour.
2. The strategic clock issues hourly orders. New campaigns [move vehicles between those orders](../fronts/GROUND_MANOEUVRE.md) and track local pressure on each flank. Columns use ordered spacing. Vehicle movement is bounded by distance and fuel. Deployment offsets, speed and fuel consumption are gameplay estimates. Local missions use SessionNav for visible motion. The hourly positions do not reconstruct every bend of a local road.
3. Pannonian close support evaluates nearby individual vehicles on the forward axes. Distance, visibility, identification errors and uncertain decisions apply to those contacts. Enemy vehicle crews can report aircraft. In a played mission enemy pilots can see operational Pannonian vehicles and select them on opportunity passes. Abstract enemy packages still use theatre targets.
4. A strategic direct hit may damage, immobilise or destroy one vehicle. A wrong identification can hit a friendly. Successful local destruction returns the vehicle ID and impact point to the campaign. A successful local kill is terminal. Aggregate combat still uses the campaign tables. Whole losses are allocated to roster members at the hourly update. These have no known individual attacker. The review records the attacking tail for direct CAS and a generic attack description when the weapon is unspecified.
5. New direct casualties require supply for recovery. Immobilised vehicles enter workshop repair after four hours and need another twelve hours plus parts. A damaged operational vehicle can be repaired after four hours. The existing aggregate repair pool handles combat table returns. Pannonian service draws from available depots within 40 km when rear services are enabled. Last-mile delivery is abstract, as are enemy supplies. Vehicle ammunition is a percentage. These timings, quantities and thresholds are game tuning.
6. Direct disablement and destruction remove weighted holdings once. Restoration returns the holding. Strength changes notify command and readiness affects supply for tied formations. The strategic staff still issues formation orders.
7. In objective Campaign Review select Ground, inspect a formation or regiment and use the model dropdown to centre on a vehicle. The roster includes wrecks and shows current status counts. Condition history jumps to each change. Zooming in or switching off grouping exposes nearby individual markers. The loss list separates ground vehicles from sites. The complete inventory is withheld from restricted awareness views. Use the audit tool's --vehicles CSV for state samples.
8. Local missions materialise nearby vehicles with their existing faction model. Unreal reads mover poses and darkens wrecks. Distant vehicles retain campaign records. The current implementation uses the existing actor and visibility system. This does not measure frame rate in a crowded scene.

## Verification

Use test_review for the 9th Motor Rifle Division, direct damage, blocked repair,
return to service, permanent destruction and replay. Use test_ground_levels
with the F5.2 filter for local mission checks. Build a review with NATO and
Warsaw Pact ground recordings first and run node tools/review/ground.cjs
against the HTML to check the roster, selected marker, loss time and rewind.

## Frontage and visual assets

New campaigns use the sector limits, axis widths and current first-echelon
membership described in [Ground War section 3](../fronts/03_GROUND_WAR.md).
The existing game tables supply the frontage. The sector may be wider than
the nominal frontage for a thin screen. Each forward regiment occupies a
share of the sector. The opposing force uses its assigned axis. The existing
3 km and 12 km depth scales bound the bands for forward groups, reserves,
artillery and transport. The exact spacing within a group, depth fractions
and grouping of ten consecutive slots are gameplay estimates. They are
independent of camera distance and consume no campaign random numbers.

Positions follow the local line normal. Surviving vehicles move towards
their assigned points subject to fuel and march speed. Wrecks stay in place.
Unassigned rear units retain their assembly layout. This does not select
individual covered positions or perform obstacle avoidance. Local sessions
update hull destinations after a 15 m change. A save without dispersed_fleets
retains the previous strategic vehicle placement.

Install an existing fleet export with the command below from the project root.
The source should have build/placement/runtime and unreal/SAM3D/Content/Fleet.
The installer checks the 70 models against the catalogue before copying.
Generated assets are local build inputs. Keep them with the staged game.

    python tools/install_fleet.py PATH_TO_FLEET_EXPORT
    python tools/placement/fleet.py

The Unreal vehicle actors use the existing fleet body component. Wheel
rotation and track links respond to travelled distance where the model has
those joints. Site equipment retains its existing controls. Railway stock
and airfield service props use separate artwork. The engine can still use
the basic shapes if an export is absent.
