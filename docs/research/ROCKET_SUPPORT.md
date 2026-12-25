# Rocket support in the air campaign

The game already had rocket definitions, attack passes, paths, smoke and impact effects.
In the original seven-day Pannonia seed 6 comparison, only one of 194 flights assigned a
weapon carried rockets. That Galeb flight did not record a release. Three choices mattered.

* The planner scored the expected share of aim points destroyed. It treated every troops
  object as armour. A crew tasked to cover a formation could lose out to bombs or guided
  weapons before it ever reached a mission. The A-10A also lacked a pod option.
* Support requests came after strikes. Budget, phase and available aircraft still matter.
  NATO's opening rollback phase has no helicopter raid allocation. The later phases do.
* A direct helicopter release sent the pod count to the effects system. Fixed-wing passes
  sent the salvo count. The renderer capped both at twelve projectiles and the old flight
  log described even a helicopter missile as rockets.

## NPC decisions

In alternating planning cycles, CAS, armed reconnaissance and helicopter requests are
considered before strike and reconnaissance. This changes priority within the existing
budget. The load planner uses the package serial to vary support briefs deterministically
across missions. It holds that choice steady across candidate routes. A rocket brief is
available at low level in daylight or twilight outside poor weather for area support or
truck convoy searches. The smaller factions can also use it for light attack. Armoured
march columns, hard structures and runway attacks keep ordinary weapon selection.

For a salvo brief the planner compares available multi-round pods by its existing delivery
rules. Without a compatible choice it falls back to ordinary selection. The planner also
values the probability of at least one useful pass across a group, using the existing light
target pass rating as a proxy. This is planning credit only. It adds no damage, does not
mark the target suppressed and does not bypass the commander's risk decision.
The ordinary planner may independently pick rockets.

## Evidence and confidence

These numbers are **game weights** for eligible requests, never sortie quotas or documented
historical percentages. The evidence supports mixed loads and different roles. It does
not establish rockets as the most common weapon across every Cold War exercise.

| Game faction | Brief weight | Evidence and interpretation |
|---|---:|---|
| NATO | 35% fixed-wing, 45% helicopter | The [US Army FY1987 summary](https://history.army.mil/LinkClick.aspx?fileticket=Usxx0Atmyy0%3D&portalid=143#page=45) lists rockets alongside TOW and cannon on the Cobra. The [USAF A-10 fact sheet](https://www.af.mil/Portals/1/documents/aboutus/FactSheets/A10_Thunderbolt_II.pdf#page=2) supports unguided rockets. The two-pod 1985 option is an estimate using the game's Hydra family. |
| Warsaw Pact | 70% | [Soviet Union country study](https://www.marines.mil/Portals/1/Publications/Soviet%20Union%20Study_10.pdf#page=30) describes mixed helicopter support in Afghanistan. [Air Force Magazine, March 1989](https://www.airandspaceforces.com/app/uploads/1989/03/March1989.pdf#page=95) gives period aircraft context. Extrapolation to the fictional European campaign is uncertain. |
| Neutral | 60% | A [1964 Saab 105 brochure](https://zkarj.co.nz/wp-content/uploads/2020/04/1964.06.Saab-105-advert.pdf#page=1) offers rockets alongside other light attack options. The game air arm is fictional. |
| Rebels | 55% | The [SIPRI 1969/70 yearbook](https://www.sipri.org/sites/default/files/SIPRI%20Yearbook%201969%E2%80%9370.pdf#page=50) describes rocket-equipped light trainers in Biafra. This is an analogy for scarce mixed aircraft, not evidence for the specific game types. |

## Checking a change

Run the weapons and opportunity tests. The bridge test compares a gun pass with a
19-round Hydra salvo. Direct releases emit one configured salvo per release. Unreal
allows up to 20 visual rockets and retains its ordinary limit for bombs. Visual round
count does not multiply damage. Keep legacy_rockets_actions on resave.

In the updated seed 6 sample across all four factions, 13 of 200 armed flight records
selected rockets and ten marked release. Across seeds 2, 3, 4 and 6, 72 of 744 selected
rockets and 56 marked release. Counts are by flight, not individual aircraft, hits or
visible effects. Campaign decisions diverge, so denominators differ.
