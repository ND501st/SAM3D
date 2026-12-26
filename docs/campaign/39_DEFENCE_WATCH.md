# After losses, commanders can change the radar watch

## Reading the decision

In a new detailed campaign, follow **Equipment loss received** in the defence event log. The first time the threshold is met, the national sector commander and the army air defence chief each decide whether to change the watch. **Routine watch retained** and **Restricted watch ordered** show the officer, reported totals, chance and draw. Each site subsequently records **Intermittent watch** or **Reserve watch** when it receives an order. Select the site or receiver in objective view with Equipment enabled. Click the watch order to jump to its receipt time. Ground radar status shows its actual state. The order may persist while a set is in transit, has lost power or is under repair.

The earlier warning about the first anti-radiation missile remains a local crew precaution. It does not count as a casualty or switch the national posture. No commander receives a feed of enemy missile launches from the objective simulation.

## Historical basis

The [UK parliamentary account of 6 May 1999](https://publications.parliament.uk/pa/ld199899/ldhansrd/vo990506/text/90506-05.htm) describes intermittent operation during Allied Force. The [US Department of Defense after-action report](https://ciaotest.cc.columbia.edu/casestudy/media/pap01_aar.pdf#page=92) and [Benjamin Lambeth’s RAND study](https://www.rand.org/content/dam/rand/pubs/monograph_reports/MR1365/RAND_MR1365.pdf#page=16) discuss survival, movement, concealment and the accompanying constraints on engagement. Pannonia borrows that tradeoff from a later conflict. Its 1985 equipment, reporting paths and movement rules remain in effect. All thresholds, probabilities, duty cycles, service costs and review periods below are game balance choices.

## Rules in the simulation

- A disabled search or height set counts toward the warning total. Fire controllers, integrated launch vehicles, launchers and radar guns count toward the combat total. A combined radar counts once. Equipment under repair counts when its loss is reported. The campaign counts each equipment ID once, even after repair. Burned fuel, temporary silence, shortages, destroyed trucks and repeated reports cannot raise the count.
- A review starts at two warning losses, three combat losses, or three combined losses across at least two sites. Both commanders use the common reported total. Each has separate traits from the strategy data, a seeded planning score and a duty quirk. A retained routine watch is reconsidered after four or six hours. More confirmed losses increase adoption probability. Once adopted the order lasts for the campaign. The independent draws are reproducible for a given seed and decision history.
- Reports and orders travel separately, each taking at least one hourly command update. Active circuits must hold, with retries after a break or HQ handover. A unit that has lost its local command path can miss the order. The player retains manual control. The regime requires the detailed supply theatre and active campaign air defence strategy. Saves with no adaptive defence flag retain routine watch. Replaying older actions against revised map data can change the resulting campaign.
- Intermittent duty allows two of four simulated search sweeps. Reserve duty allows two of six. Sites and individual receivers have different phases. Normal antenna rotation, existing limits on which vehicles search, and cues still apply. A height finder can finish a requested reading and a working controller can support a round already in flight. A broken or unpowered set cannot operate. A quiet period costs fresh observations and can allow an old plot to expire. The model gives no extra armour or guaranteed missile misses.
- Restricted units use the existing order and march system. The original watch model reviewed one extra move every six hours. New campaigns use the [rotation and recovery rules](40_BATTERY_RECOVERY.md). Other orders have priority. Position availability, local coverage for radar companies, supply, transport, prior losses, command personality and a seeded draw affect selection. A unit supporting a round stays put. Packing, the road journey, setup and checks all cost time. The campaign moves the formation together. Additional towing trips extend the march duration.
- At supplied sites with a generator roster, the shared plant consumes 12 game litres per operating hour on routine watch or 8 on restricted watch. Redundancy does not multiply consumption. Ten radar companies draw diesel through road deliveries. A delivery can restart a dry plant on the next supply update. A destroyed generator requires repair or a surviving backup. If workshop or spares support is missing, the repair team requires one extra stock lot per missing service in addition to its preparation time. A lost convoy cannot satisfy the work order.
- Simulated border stations use a component roster and their own sensor, controller and launcher identifiers. Each exterior battery retains its twelve-round allocation. The campaign has no comparable off-map logistics or cross-border damage campaign. The loss-driven command process belongs to Pannonia in either matchup. Standalone missions without a campaign order start on routine watch. The live mission bridge applies orders to NPC neighbours. Human console controls remain local.

## Checks

The **watch policy** tests cover both faction configurations. The campaign cases inject one failed search set at each of two radar companies in a fresh scenario. They check the initial reporting delay, the journal order, physical moves and a short segment of the review recording. These are controlled regression tests. They cannot establish a change in week-long losses. The exterior battery case brings a patrol and a battery into contact on a test map and checks the controller, search state and finite missile events. The rebuild cases cover a dry site, actual fuel delivery, a shortage of tractors and repair kits.

### Original watch model, controlled 18-hour check

Both test campaigns used seed 6 and a deliberately injected outage at Hradec and Bor. Neither campaign had delivered a restriction at hour 2. Each had 47 sites on a restricted watch at hour 18. The resulting moves differed.

| Opponent | Qualifying reports by hour 18 | First move | Second move | Third move |
| --- | --- | --- | --- | --- |
| NATO | 2 | Hradec | Osa 22 | Bor |
| Warsaw Pact | 7 | Hradec | Bor | Capital radar company |

The last move in each run started at hour 18 and had a later readiness time. These counts include the two injected losses. The runs verify the decision path and recorded behaviour. Comparing casualties requires longer, matched runs with and without the policy.

In the separate eight-hour continuous NATO recording with no injected damage, HQ received one qualifying report at hour 4, for the P-18 at Belozem. Both commands retained their original watch throughout. This case checks the behaviour below threshold.
