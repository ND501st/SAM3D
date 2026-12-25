# 13. Gameplay proposals: a more engaging battery, still 1985

Proposed 11 December 2026, for the project owner's review. Nothing here is built or in the roadmap yet. The owner asked
for "improvements for gameplay", referring back to our research on Cold War operations: new things, not already in a
roadmap, that make the player's experience more engaging while staying realistic. Each proposal below was checked
against `docs/DEVELOPMENT_ROADMAP.md` (phases 8-21 and tracks B, F, G, N, O, R, T), `docs/campaign/01`-`12`,
`docs/air_battle/`, `docs/air_war/`, `docs/crew/` and `docs/command/`, and against what the game has now (the missions
menu, the seats, the lessons). Section 2 lists what was already planned and so left out. New research for the
proposals is in `docs/research/GAMEPLAY_RESEARCH_2026-12.md`; its new sources are registered in `docs/SOURCES.md`.

Every proposal keeps inside the owner's decisions: teamwork with the NPC crew comes first; the player is in the crew or
in command; the player's character learns only what reaches them through people and means of signal; the written
record is the war's memory; the player changes only the two outcomes (assets kept, the enemy's freedom of action
denied); everything is 1985, later cases only as flagged hindsight; public sources only, with a source and a
confidence for every value.

## The top five

| # | Proposal | In one line |
|---|---|---|
| 1 | **The разбор** (§3.1) | After every fight the commander goes over it with the crews from what was written down: praise, blame and tomorrow's drill, spoken by people, never a score |
| 2 | **"Wake me if…"** (§3.2) | Waiting becomes a decision: the player leaves standing orders with the man on duty, time runs fast, and an NPC who judges by what reached him wakes them, or does not |
| 3 | **What comes down** (§3.3) | A parachute near the battery: send men to find the pilot first or stay at the posts; rarely, NATO comes for him; his map, days later, shows how the enemy saw you |
| 4 | **Ghosts on the scope** (§3.4) | The October plain's cranes, the morning inversion and the radiosonde put honest false targets on the scope: the operator judges real or not, and both mistakes cost |
| 5 | **The threatened period** (§3.5) | A campaign can open days before the war: a sudden readiness check graded by an inspector, alarms that are exercises, the news worsening, until one alarm is not |

The other proposals, ranked: praise that is written down (§3.6), «Газы!» (§3.7), rehearse tomorrow's raid (§3.8),
the reconnaissance drone (§3.9), the inquiry (§3.10), the fog and the forecast (§3.11), homes on the map (§3.12), the
battery's MANPADS section as a seat (§3.13). Smaller ideas are in §4, a suggested order in §5.

**A night at battery 21 with the five.** The player is the battery commander against NATO, on day 2. At 22:40 they
hand the post to the radiotelephonist: wake me on «Воздух», on any order, on any mark inside 25 km, at 05:00 (3.2). At
05:10 he wakes them: two slow marks low to the east. The operator-plotter thinks cranes leaving their roost, the senior
operator of 21-1 is not sure (3.4); the commander keeps the radars silent and waits. At 05:31 the warning net's raid
comes in from the west instead. 21-2 fires twice; a parachute is seen over the maize north of Vrbice (3.3). Send the
supply section's four men to find him, or leave him to the militia and keep the battery whole? At 07:00, the
разбор at the post: 21-2's capture was quick, 21-1 reported late, and the journal has the raid at 05:31 but not the
designation at 05:33 (3.1). Three days later the regiment passes on what the pilot's map showed: the battery marked at
the position it left on day 1. In a campaign opened in the threatened period (3.5), the same commander had met this
radiotelephonist a week before, when the inspectors timed the battery out of its park.

## 1. How they were chosen

A proposal had to answer one of the owner's themes, be realistic for an Osa-AK battery and its PU-12M in a Warsaw Pact
army around 1985, and not be in any plan. They are ranked by how much they add to play (decisions with stakes, tension,
feedback, mastery), how well they are sourced, and how much of the work already exists, against their effort.

| Theme | What the game has or plans | What was missing | Proposals |
|---|---|---|---|
| Moment-to-moment decisions and their stakes | Engagements, emission regimes, ARM drills, decoys, IFF and our flights (B10), independent search (21.5) | Honest ambiguity that is not the enemy's doing; decisions off the console with people at stake | 3.3, 3.4, 3.9 |
| Tension and pacing between raids | The director's wakes on what reaches a seat (15.4), the wait in the pause menu (O1), the day's activities (phase 20, on hold) | A way for the player to choose how they wait; a slow build before the first raid | 3.2, 3.5, 3.11 |
| Feedback on how well the crew did | The debrief screen, the regiment's summing up (O5), the combat report from the records (P9) | The crews told by their own commander, in the world, from the records | 3.1, 3.6, 3.10 |
| Progression and the crew as people | Classes, exams, needs and progression per person (phase 19, planned) | Recognition others can read; a person's stake in the wider war | 3.6, 3.12 |
| Surprises operators met | Faults and repairs, jamming, decoys, feints, our fighters, command breaking (phase 21) | Nature on the scope, chemical alarms, things that fall out of the sky | 3.3, 3.4, 3.7, 3.11 |
| Things to learn and master | The lessons per seat, exams, the helper, the drill master | Reading the scope's honest ghosts; preparing for a known enemy habit | 3.4, 3.8 |
| Fun ways into the drills | Lessons, drills, range days and history in the missions menu; the 9Ф632 trainer | Drills with a story and a judge; a short, physical seat | 3.5, 3.6, 3.8, 3.13 |

## 2. Already planned, so left out

These came up and are already in a plan. They are named so the owner can see they were considered.

| Idea | Where it is already |
|---|---|
| Sleep, food, morale and health changing a person's skill; whom the player plays | Phase 19, `06_THE_CREW_AS_PEOPLE.md` |
| Maintenance, wear and faults; scheduling the day; interruptions | Phase 20, G6, G7 (on hold), `07_BETWEEN_FIGHTS.md`, `docs/FAULTS.md` (faults, the ЗИП, repairs built) |
| Specialist classes, exams and norms | `docs/crew/05_SKILL.md` §5, `08_TRAINING_AND_ASSISTANCE.md` §3-4 (published нормативы an open research item) |
| The regiment's marks for the battery and the commander's for his crews; the reveal | O5, `campaign/grading.hpp`, `reveal.hpp` |
| Kills confirmed by the radar company, a neighbour or a wreck | O5's objectives (`12_ORDERS_MAPS_AND_THE_CAMPAIGN.md` §7) |
| Friendly fire, IFF codes, notices of our flights; the same MiG-23 on both sides against the Pact | B10, `docs/air_battle/08_OUR_FIGHTERS.md`, phase 17.2 |
| Dummies, decoy emitters, dummy radio traffic | 7.6, E7, 14.1, `04_WHAT_HAPPENS_AND_WHY.md` §6 |
| Reconnaissance photographs delivered only if the aircraft gets home | 16.1 |
| Captured pilots as facts in the pipeline; interrogation revealing an officer's quirk | B1 (`PilotFate`, `FactKind::Prisoner`), `docs/air_war/06_ADAPTATION_POLITICS_LOGISTICS.md` §1 |
| Rumours, mail, the press as facts | Phase 12's pipeline (`FactKind::Rumour`, `Mail`, `Press`) |
| The enemy's habits learnt and used to schedule | `07_BETWEEN_FIGHTS.md` §6, the analysts' patterns |
| Battery fighting on alone when command breaks; succession | 21.4-21.6 |
| The night check-ins by field telephone | `06_THE_CREW_AS_PEOPLE.md` §4 (`airbase_ek32_2012`) |
| The garrison alert on day 0 | O1 (`12_ORDERS_MAPS_AND_THE_CAMPAIGN.md` §9) |

## 3. The proposals

Effort: **S** up to about a week of simcore and data with little Unreal; **M** two to four weeks with a scene or a
surface in Unreal; **L** more, across several systems. Risks name what could make it fail as play or as history.

| Rank | Proposal | Themes | Effort | Why this rank |
|---|---|---|---|---|
| 1 | 3.1 The разбор | feedback, mastery, people | M | Comes after every fight; makes the written record matter to the player; most of it is built |
| 2 | 3.2 "Wake me if…" | pacing, teamwork | S-M | The cheapest large change to how a campaign feels; the director's own open item |
| 3 | 3.3 What comes down | surprise, decisions, feedback | M first form, L whole | A decision off the console with people at stake, and the enemy's view of the battery delivered in the world |
| 4 | 3.4 Ghosts on the scope | decisions, mastery, surprise | M | Decisions in the quiet hours with the instruments the player already has; the October plain's own character |
| 5 | 3.5 The threatened period | pacing, ways into the drills | M-L | A slow build to the first raid and the drills with a judge; more work and a choice at the campaign's start |
| 6 | 3.6 Praise written down | progression, people, feedback | S-M | Small, and best built on 3.1 |
| 7 | 3.7 «Газы!» | surprise, teamwork | M | Strong in play, but asks a political question of the factions first |
| 8 | 3.8 Rehearse tomorrow's raid | mastery, ways into the drills | S-M | Leans on phase 20's activities |
| 9 | 3.9 The reconnaissance drone | decisions | S | Small and sharp; one more target kind |
| 10 | 3.10 The inquiry | stakes, the record | M | Best after 3.1 and with B10's trace |
| 11 | 3.11 The fog and the forecast | pacing, surprise | S-M | Weather already moves the air war; the look costs |
| 12 | 3.12 Homes on the map | people | S | Needs phase 19's roster |
| 13 | 3.13 The MANPADS section | ways into the drills, teamwork | L | A second weapon: scope |

### 3.1 The разбор: the fight gone over from the records, by people

**What the player does.** When the battery stands down after a raid (or at the day's end), its commander holds the
разбор: the crews' commanders at the PU-12M, or each vehicle commander with his crew at the vehicle afterwards. He goes
through the fight in order from what was written down: the radiotelephonist's journal, the board's marks, his own log of
the launchers' reports, the vehicle's crew reports. A kill is what a crew judged from the signs on its instruments
("the target mark broke up after the burst"), not a fact, until something else confirms it. Each item is a person
speaking: "21-1 reported capture 40 seconds after my designation; the norm is less. Senior operator, what held you?"
"The journal has no line for the 05:12 raid: the regiment will ask." "21-3 held fire on the MiG in the corridor: right,
the notice had reached them." He ends with whom he thanks and what the battery drills tomorrow.

- **In a seat**, the player stands in the line and hears their own part, praised or blamed by name, from what the
  record shows of it. A crew whose record is poor gets a vague, unfair разбор, because the commander can say only what
  was written.
- **As battery commander** (or vehicle commander), the player holds it. The NPC drafts an agenda from the records and
  the drill master's verdicts; the player picks the items to raise, whom to thank, whom to reprimand, and tomorrow's
  drill (§3.8). Those choices move each person's morale (phase 19) and are written in the commander's log, where the
  regiment's summing up can read them.

**Why it is engaging.** Every fight gets its payoff: a scene with people in it, not a screen. The player learns what
mattered (the drill master's ideal timeline makes the remarks specific) without a score, as SAM Simulator's "no points"
rule wants. It shows, every time, that the record is the war's memory: what was not written cannot be praised or
defended. And the commander gets a people decision with consequences: fairness.

**Historical basis.** A Pact air defence exercise with live firing ended with a preliminary critique (разбор) held
personally by the exercise's director, with the range chief and the instructor groups present: its aim was to judge
readiness from the course and results and to let the commander teach his subordinates directly (`vr_1972_pvo_exercise`
pp. 80-82). The full critique took two to three days to prepare and rested on the umpires' cards, photographs of the
scopes and boards, and the target numbers written down at the time (`mt_lavrinovich_mdex` pp. 7, 9, 12-13). The NVA's
SAM regiments were checked for admission before a live firing and judged by an evaluation report after it
(`barch_dvh19_158808`). On a range day the regiment's chief of staff held a short разбор of the shortcomings after the
last platoon had fired, and closed by praising the battery's officers and sergeants (`svetozarsky_shilka_firing`, a
Shilka officer's memoir). A national air defence regiment's live firing was graded by the share of its fire capability
realised (one of two targets missed was unsatisfactory), and a bad result in 1980 cost its chief of staff, its political
officer and three of four battery commanders their posts (`dyakov_voennoe_zakulisye`, another branch, written after
1991). The battery's own papers are the textbook's: the combat actions journal, the observation post's
reconnaissance journal, the journal of commands, instructions and reports (`voenizdat_osa_1991` p. 244); and the crew's
judgement of a kill is a reading of signs, with the signs of a miss beside them (the mark breaking up after the burst, a
sharp fall in elevation, a jammer's strobe gone, fire on the TV; the missile's reply still there after the meeting,
pp. 267-268). Whether the Osa carried a recorder is uncertain: one veteran tells of "objective control means" taken out
of Osa cabins and sealed after a shoot in Syria in 1983 (`korovin_tiv_2010`, quoting Gabrusev), the textbook describes
none, and a 2019 study says such equipment sat mainly at command posts (`kobzev_2019_ok`). So the разбор reads the
journals. Also: the grading words and norm bands already in use (отлично / хорошо / удовлетворительно,
`docs/crew/08_TRAINING_AND_ASSISTANCE.md` §3); the journal's rules (`pvo_bu_x_1984` art. 24, 37; `pvo_bu_ix_1984`
App. 7; `rrs_1986` art. 153-154); the check of an operator's record against a live plot
(`docs/research/PLOTTING_BOARD_2026-10.md`).

**Builds on.** The combat report from the records (`campaign/report.hpp`, its record types that carry nothing the page
does not show); the commander's marks for his crews (`campaign/grading.hpp`); the session's log and deviations
(`debrief.hpp`, `ScenarioRunner::MoveVerdicts`); the drill master's ideal timeline (`drill_master.hpp`); a scene of
spoken lines in order (`command/scenes.hpp`, `campaign/briefings.hpp`); the journal (`radio_journal.hpp`); the crew's
recorded voices (`data/crew/recorded_voices.json`).

**Where it fits.** Phase 18, as the battery's own step between the fight and the report sent up (18.1), and the spoken
form of O5's marks for the crews. Not planned: the plan's debrief is a screen (`05_THE_SYSTEMS.md` §12) and O5's
summing up is the regiment's.

**Effort and risks.** **M.** The agenda is a rule over records that already exist (S); the scene reuses the briefings'
form (S); the line-up at the post and the voices are the Unreal part. Risks: repetition after many fights (keep it to
three to five items, only what changed, and let the player leave); lines with numbers need the voices' fields; it must
never use the truth, only the records.

### 3.2 "Wake me if…": the man on duty decides when the player wakes

**What the player does.** Before the player's character lies down, eats, or drives to the regiment's briefing, they hand
over to the man on duty (at the PU-12M the duty operator or the radiotelephonist; in a launcher its deputy commander)
with standing orders from the crew menu: wake me on «Воздух»; on any mark inside N km; on any order from the regiment;
when the TZM is back; at 05:30; report every hour. Then time runs fast. Nothing on screen says what is coming. The NPC on
duty wakes the player only on what has reached *him*, judged against the orders, at his skill and (once phase 19 exists)
his tiredness: a 1st-class radiotelephonist wakes the commander at the first mark; a tired recruit wakes him four minutes
late, or for a flock of cranes. Woken, the player walks from the tent to the seat on their own legs, and the battery is
as ready as its people are.

**Why it is engaging.** Waiting becomes the player's decision, with stakes on both sides: tight orders cost sleep and
patience, loose ones cost minutes when it matters. Every wake is a small jolt of tension (who is calling, and why), and
the player learns to trust, or not, the people they work with. It is the commander's real job, delegation, and it keeps
the first-person rule: the game never decides to wake you; a person does, on what he knows.

**Historical basis.** Readiness Nos. 1-3 and the duty subunit at the senior duty command post (`pvo_bu_ix_1984`); the
night at an Osa unit, the duty officer calling each vehicle on the field telephone and the crews with the handset to the
ear (`airbase_ek32_2012`); the radiotelephonist's duty to report every message to the commander (`pvo_bu_x_1984`
art. 24). From 1985 the NVA's Osa regiment kept a duty battery for the Pact's duty system: a command post manned all
the time by a duty officer and plotters, the duty radar at the lowest stage; the battery's crews admitted to duty and
mounted daily, 7 minutes from stage 2 to stage 1 and 4 to 8 more to ready to launch; and in summer 1985-86 the battery
lived at its position, 2 km from the barracks, with frequent checks (`flak11_dhs`). A Soviet division's park and
garrison were covered round the clock by a duty air defence battalion, the duty passing among the regiments
(`murakhovsky_tanki_uhodyat`, a tank officer's memoir). The national air defence's rule was to act at once on a mark and
make sure afterwards, since making sure took 5-10 minutes on average (`strecha_pvos_1986`, another branch).

**Builds on.** The director (`campaign/director.hpp`: wakes only on what reaches a seat, its quiet stretches measured;
its "Left:" already names "the player's own alarm"); the pause menu's wait (O1, `sam3d.WaitScale`); every NPC act through
`ScenarioRunner::NpcDoes`; the crew menu's orders (`docs/crew/15_TALK.md`, a `"menu"` place in the crew data); the walk
(`crew_mobility.hpp`); later the sleep of phase 19 and the roster of 19.3.

**Where it fits.** Roadmap 15.4 (time and the events that wake the player), ahead of G7. Not planned: the player's own
standing orders, and an NPC who judges them.

**Effort and risks.** **S-M.** The rules are the director's, moved from "what reached the player's seat" to "what
reached the man on duty, as he judges it against the orders"; the menu is data. Risks: without phase 19's sleep the
choice costs only the walk from the tent, so its first form is weaker; a late wake must be explicable afterwards (the
разбор, §3.1, can say "the radiotelephonist wrote the mark at 05:10 and woke you at 05:14: your order said inside
20 km").

### 3.3 What comes down: pilots, wrecks and the enemy's rescue

**What the player does.** An aircraft falls near the battery: the observation post or a crew sees a parachute come
down in the maize. The battery commander decides: report it and leave the search to the territorial defence and the
militia, or send men from the battery (off their posts, the battery less ready) to find him first. A pilot who is not
found hides and moves by night, and a farmer's telephone call to the police may be the next anyone hears of him. Now and
then, against NATO, the enemy comes for him: helicopters low with an escort, into the battery's zone, a prize that also
brings the threat to the battery's door. If the pilot is taken, his maps and papers go up the chain; days later, through
the pipeline, the regiment tells the battery what they showed: "his map had your battery at the Lazne woods position",
or at the one it left two days ago. A party sent to the wreck finds a type plate, names the aircraft and its pods for
the analysts, confirms the kill for the regiment, and may find that the guns at the bridge claim it too.

**Why it is engaging.** It is a surprise that is also a decision, with people and readiness at stake. The rescue is a
rare, high-value target that is not the enemy's main plan. The captured map is feedback from the enemy's side, in the
world: what the enemy believed about the battery, read from the enemy's real picture of it, delivered late and
second-hand. And the wreck is a moment the crews remember: crews often never saw their own result, and the wreck and
the pilot's things came to them later.

**Historical basis.** Downed airmen were usually taken by the people nearest: Powers by villagers near Sverdlovsk in
1960, his maps and kit seized (`kommersant_2025_powers`, `orlov_1998_u2`); two US pilots in Nghe An by twenty village
militiamen in 1967 (`dod_ir_1971_thuong_yen`); an RB-66's crew near Gardelegen in East Germany in 1964
(`frus_1964_68_v14_d16`). The wreck was proof and intelligence: political officers cut type plates out of wrecks in
Egypt in 1970 (`sovsekretno_2015_kavkaz`); a team of several agencies was on the U-2's wreck within hours
(`orlov_1998_u2`); a GRU team gathered over 700 items from US wrecks in Vietnam, racing its own allies to them
(`kommersant_1998_vietnam`); an S-75 crew in Vietnam saw its result only because the aircraft fell 5-6 km away, and was
later brought the pilot's logbook (`rg_2020_mccain`). On NATO's side, rescue in a Central European war was judged
beyond the rescue force: the USAF's 67th Aerospace Rescue and Recovery Squadron at Woodbridge flew HH-53s and HC-130s;
the A-10 was the only designated rescue escort and Europe's A-10s were not tasked to train for it; the chance of
recovery fell fast after the first hour; and crews were expected to evade for days (`jahnke_1985_rescue_helo`,
`holland_1988_sandy`, `bone_1988_csar`, `usaf_67sos_factsheet`; as hindsight, planners judged rescue against Soviet
forces infeasible before 1990, `wormley_2003_csar`). Not found: a Pact rule on hunting downed airmen, and what captured
maps gave air defence; both stay game values.

**Builds on.** B1's pilot fates (`PilotFate`: ejected, captured, rescued after a game delay, `docs/air_battle/02_FLIGHTS_AND_PILOTS.md`);
the prisoner as a fact at the division's intelligence (`FactKind::Prisoner`, `command/air_war_feed.hpp`) and the
interrogation that reveals an officer's quirk (`docs/air_war/06_ADAPTATION_POLITICS_LOGISTICS.md` §1); the enemy's
picture of our side (`air_war/intel.hpp`) as the source of the map's marks; `FactKind::EnemyKnowsBattery`; a rescue
injected as a package (`air_war/package_injector.hpp`); our observation of parachutes and wrecks
(`04_WHAT_HAPPENS_AND_WHY.md` §5); the party's walk and drive (`crew_mobility.hpp`, `nav/`); O5's kills confirmed by a
wreck (`campaign/grading.hpp`); the militia in the chain (`basta_lm`).

**Where it fits.** Track B (B1's rescue as a live package instead of a delay), phase 16 (the enemy around the battery),
phase 18 (consequences as facts). Not planned: the rescue in the session, the battery's search party, and the captured
papers as a fact about the battery.

**Effort and risks.** **L** whole; **M** for a first form with the search, the papers and the wreck and no live
rescue. Risks: NATO itself thought rescue in Central Europe hardly possible, so the rescue must be rare (most pilots end
with our militia, as the sources suggest); the search party is a side trip and must stay the battery commander's choice;
the map's marks must come from the enemy's belief, never from the truth; what a captured map holds is a game value.

### 3.4 Ghosts on the scope: cranes, the inversion and the radiosonde

**What the player does.** On an October dawn the search radar and the PU-12M's board show slow returns moving over the
plain at a few hundred metres: flocks of cranes and geese leaving their roosts. On a still morning under an inversion
the scope fills with distant ground the radar should not see. A radiosonde balloon climbs from the weather station at
its fixed hours; chaff from someone else's raid drifts in on the wind. The operator judges each one with the
instruments (speed, height, how it holds through the moving-target filter, no answer to IFF, how it moves) and the
commander chooses whether to search with that filter on, a cleaner scope for a shorter reach; the plotter
decides what goes on the board; the commander decides whether to wake the battery or radiate.

**Why it is engaging.** It is a decision every few minutes in the quiet hours, with costs both ways: a false alarm
wakes tired people, gives the battery's radar away and may spend a missile; a real target written off as birds is
worse. It is mastery of the instruments the player already has, and it is honest: nothing is the enemy's trick, yet
the enemy can hide in it (a helicopter low and slow is not so different from a flock). It gives the autumn plain its own
character.

**Historical basis.** An Osa crew on duty once took a flock of crows onto tracking out of boredom, and the antenna
unit shook as the birds changed height (`airbase_ek32_2012`, p. 2): the tracking radar could hold a flock. Radar
"angels" were shown to be birds in the war (`lack_varley_1945`); birds as radar targets are reviewed in `vaughn_1985`.
The plain's cranes in 1985 numbered thousands, not today's hundreds of thousands. The Hortobágy's roosts held a few
hundred to about 2,000 in autumn 1985, the first cranes arriving on 27 September (`kovacs_1986_hortobagy_cranes`).
Kardoskút in the south-east, then the main staging site, peaked at 10,000 on 19 October 1983, the big arrivals coming
behind cold fronts (`bankovics_1986_kardoskut`). The Hortobágy's peak has risen from about 3,000 to about
140,000 since 1980 (`vegvari_2015_cranes`), so present-day counts must not be used. Cranes leave the roost before sunrise and come back in
waves from late afternoon until dark (`kovacs_1986_hortobagy_cranes`), at about 50 km/h (`aquila_1986_crane_volume`).
Migrating flocks fly mostly at 100-500 m and sometimes near 1,000 m (`skov_2025_crane_altitude`, a modern measurement);
the flights between roost and fields are lower (an estimate). Inversions over the basin are mostly winter cold-air
pools; the nightly ones break up in the morning (`szabone_andre_2019_pcap`). That the beam bends under them is
textbook, but no Hungarian climatology of it was found. Szeged and Budapest launched radiosondes every day (the station
table in `cseplo_2019_fog`). The cost of false alarms is on record: before the Bekaa strike of 1982, months of feigned
raids, then a dummy raid at dawn and chaff drifting over the positions with nothing flying, wore the Syrian crews'
vigilance down, and the strike came at lunchtime on reduced shifts (`paprcka_1984` pp. 50-51). The national air
defence acted on a mark at once and made sure afterwards, which took 5-10 minutes on average (`strecha_pvos_1986`).
Former operators say many Osa commanders kept the moving-target mode off because it cut the detection range
(`wrk_2pvo_msd_zrp`, an anonymous compilation): a choice between a cleaner scope and a longer reach. Not found: a Pact
account of a bird false alarm on the P-15, P-19, Kub or Strela-10, or of crews and balloons; how the Osa's
moving-target filter treated birds or rain. Those stay game values.

**Builds on.** The EM layer's radars and clutter (`em/radar_system.hpp`, the clutter round an antenna, E9;
`docs/EM_ARCHITECTURE.md` §37, whose "Left:" names ducting); propagation (`em/propagation.hpp`, ITU-R P.1812 and P.526);
the weather (`weather.hpp`, which has no inversion yet); the board (`pu12.hpp`) and the journal (`radio_journal.hpp`): a
flock plotted and reported becomes a line the regiment's check finds answers to nothing the radar company said, which
`campaign/report.hpp` already calls a ghost; the director's wakes (§3.2).

**Where it fits.** The EM track (ducting is its open item) and phase 9's target behaviour; data in `data/gameplay/`.
Not planned: birds, the inversion and balloons as targets.

**Effort and risks.** **M.** Flocks as slow targets with a radar cross-section and a daily timetable, the inversion as a
weather state that raises the far clutter, the balloon as a scheduled target. Risks: the Osa's search radar filters
slow movers, so how much of a flock shows is the radar's moving-target filter's (a model question before any data);
too many ghosts bore; the cross-sections and numbers will be partly game values.

### 3.5 The threatened period: a prologue from peace to war

**What the player does.** A campaign may open some days before the war, in the garrison. At 04:00 comes a sudden
readiness check from above: the alarm, the battery out of the park within the norm, the march to the alternate area,
an inspector with a stopwatch timing the crews, a mark for the battery and its commander. Then the news worsens on the
state radio; leave is cancelled; the battery goes to its field positions "for an exercise" and loads live missiles;
alarms come that are exercises, until one is not. What the player chose in those days (how much readiness to hold, how
much digging, how much rest) is the state the first raid finds the battery in.

**Why it is engaging.** A slow build makes the first raid matter. It teaches the drills inside the story, against a
judge with a stopwatch, which is the fun way into them the lessons lack. It gives the player the uncertainty real crews
lived with: is this the war? And it is the one time the battery can prepare without being shot at, so the choices made
then are visible later.

**Historical basis.** Soviet troops had four degrees of combat readiness, constant, increased, military danger and
full, each with its measures (recall, filling up, the move to the concentration area, deployment)
(`ru_wiki_boevaya_gotovnost`, after the Soviet military encyclopaedias); a Polish plan of 1984 for reaching them has a
table of time norms (`polish_ipn_wsgb_1984`). The Czechoslovak army defined the threatened period as the build-up of
tension before a war, used to raise readiness, deploy and assemble (`csla_terminology_1983_obdobi_ohrozeni`). In the
NVA's Osa regiment the first platoon's two launchers and a loader were kept loaded in the park for the alarm, 12
missiles on the launchers and 12 on the loader; officers often drove because few conscripts could drive the chassis;
the batteries reached their alternate areas 72-90 minutes after the alarm and were ready with all four launchers at
two hours; and an exercise alarm was announced with codes that left parts of the drill out ("missiles do not leave the
park", "do not recall people from leave") (`flak11_gefechtsbereitschaft`). In its inspection of 1986 the regiment
occupied its areas with live missiles, then unloaded them and took them back (`flak11_frr11_chronik`). An alarm check
judged the time to leave the park, the time to reach the concentration area and whether everything arrived, against
norms set per unit for summer and winter; a regiment commander who missed them got at best a warning of incomplete
fitness for his post (`murakhovsky_tanki_uhodyat`; the penalty is the regulation's, `dusvs_1975` art. 69). The
Czechoslovak army inspected a unit every three to four years, a separate unit for 7-8 days, with 8-10 days' notice
unless it opened with a readiness check, which was never announced; the inspectors had to find each commander's
personal share in what they found (`zika_inspekcni_prohlidky_1986`). Batteries drilled readiness monthly, by day and then
by night; until the officers arrived the conscript deputies and the duty men commanded, so the first minutes decided the
result (`jandacek_dilci_nacviky_1986`); checks were to be held on rest days too, and commanders were warned against
hidden "reserves" that made them easier (`florian_bergman_bojova_pohotovost_1986`).

**Builds on.** O1's day 0 in garrison and the alert (`data/campaign/campaigns.json`, `campaign/mission_session.hpp`);
the war's start as a fact (`FactKind::War`) and the news (`campaign/briefings.hpp`'s morning news, `FactKind::Press`);
the lessons and exams (`tutorial.hpp`, `data/tutorials/`) as the inspector's drills; the marks (`campaign/grading.hpp`);
the march and positions (track G); the air war's campaign started on its own day 0, which stays the enemy's decision.

**Where it fits.** Track O's campaign opening (before O1's day 0) and phase 10 (training). Not planned: days before the
war, and an inspector.

**Effort and risks.** **M-L.** Risks: it delays the action, so it must be a choice at "New campaign" (start in the
threatened period or at war); ambiguity must come from the world (exercise alarms are announced as alarms, as they
were, with their codes), never from hiding the truth the player's character would know. No Soviet book of norms for
the troops' air defence was found (`08_TRAINING_AND_ASSISTANCE.md` §3's open item stays open); the NVA regiment's
timeline and the Czechoslovak inspection rules give the shape, and since alarm norms were set per unit, the game's
minutes are honest game values.

### 3.6 Praise that is written down: the battery's papers, the regiment's table, awards

**What the player does.** Good work becomes paper that other people read. The political deputy's combat leaflet
(«Боевой листок») names a crew's catch, from the records; the commander thanks a man before the formation; the
battery's marks and the best crews stand in the regiment's table of its batteries; the commander writes
recommendations for a badge, a class or a medal, which the regiment grants or not on what reached it. The rewards are
the regulation's own: thanks, a letter to a man's home about his service, his photograph at the unit's unfurled
Banner, the excellence badge, his name in the unit's book of honour, and once in his service up to ten days' leave
home. As a crewman, the player sees their name in the leaflet; as commander, they choose who earned it.

**Why it is engaging.** Recognition is the progression players feel. It is visible, social (one battery against
another, one crew against another), and human: it can be unfair, because it rests on what was written and on a person's
judgement. It gives the drills a reason to beat the norm, and the commander a fairness decision with morale as the
stake.

**Historical basis.** The 1975 disciplinary regulations list a soldier's rewards: thanks, an extra leave, a gift or
money, a photograph at the unfurled Battle Banner, a letter to his home or former workplace, the excellence badge,
an entry in the unit's book of honour and short leave of up to ten days; the larger ones need a regiment commander;
short leave at most once in a conscript's service; the badge only after two training periods running excellent; all
announced aloud or in an order, before the formation or at a meeting, the letters home read out (`dusvs_1975`
arts. 22-41). Enlisted specialists held classes 1-3 and master, with badges (`russianwarrior_class_badges`); the NVA had
its badge for the best (`de_wiki_bestenabzeichen`), and its units' "best unit" and "best battery" titles stand in the
archive's records (`barch_frr3_bester_truppenteil`, `rwd_mb3_bfrtb3`). The combat leaflet was a subunit's hand-made
sheet, put out on exercises, firings, duty and guard (`bse_boevoy_listok`, the Soviet encyclopaedia). Socialist
competition was the recommended spur for readiness drills (`jandacek_dilci_nacviky_1986`), and political organs were
told to fight the overstating of results (`kovar_politicke_organy_1987`). Praise could run ahead of the facts: medals
were given for kills never confirmed (Egypt 1970, `sovsekretno_2015_kavkaz`; Syria 1983, `korovin_tiv_2010`), and in
Angola in 1987 the air defence reported a kill almost daily against one aircraft and one or two drones actually down
(`kuito_memoirs` p. 309). An award had to be written up by the man's direct superior, who could refuse (p. 253), and an
adviser's combat days went into his personal file from his written reports (p. 241). Not found: the «Молния» sheet or
honour boards in air defence units, and how a battery's competition was scored.

**Builds on.** The regiment's marks and trust (`campaign/grading.hpp`, O5); the commander's marks for his crews (the
same); the career (`command/02_CHAIN_OF_COMMAND.md`: `PlayerTo`, whose "Left:" is what gives a change, the player's
promotions among it); classes and morale (phase 19.2, 19.4); the morning orders (`campaign/briefings.hpp`); papers held
by people (`command/people.hpp`); `FactKind::BatteryNews`; the political deputy's round (`places_pannonia.json`).

**Where it fits.** O5's consequences, P8's "what gives a change", phase 19's morale and classes. Not planned.

**Effort and risks.** **S-M.** Risks: it must not become a score on screen (SAM Simulator's rule): it is paper in the
world, read by people; socialist competition was also ritual and paperwork, which the game should show honestly.

### 3.7 «Газы!»: chemical alarms and work in protective kit

**What the player does.** A chemical warning reaches the battery (the warning net, the regiment, the observation post,
the PU-12M's own survey kit). The crews mask up, the vehicle's filter-ventilation unit goes to filtering with
overpressure, the hatches stay shut. Inside the Osa they work in masks: the intercom is harder to understand, hands are
slower, the mask's glasses narrow and blur the view. Outside, the wire, the reload from the TZM and the compass survey take far longer
in protective suits. The commander decides when the survey allows the masks off. Most alarms are false.

**Why it is engaging.** A sudden change of how everything works, which tests the crew's teamwork when it is hardest to
talk; and a decision with stakes (unmask early and work faster, or stay slow and safe). It is the Cold War battlefield
as crews trained for it.

**Historical basis.** An Osa veteran's crew of four put on the ОЗК suit as overalls inside the vehicle within the
norm, and at readiness No. 1 the driver fetched the crew's rifles and gas masks (`airbase_ek32_2012`, p. 3). The
"excellent" norms for the ОЗК were 4 min 35 s as overalls, 3 min as a cape with sleeves and 35 s for the cape thrown
on, with 4 h the most allowed (`ru_wiki_ozk`, relaying a 1975 sergeants' textbook). How long the suit can be worn falls
with the heat, from 15-20 min above +30 °C to more than 3 h below +15 °C (`russianwarrior_op1`), so an October day
allows hours. An NVA SAM regiment's night alarm of 1968 went on, after full readiness in the morning, to a chemical
alarm in protective suits (`kanonier_13_2016`, another branch and before the period). A ČSLA military-medicine journal wrote in 1978 that the mask narrows the field of view and dulls
sharpness and colour, that hearing protection hinders speech and the suit tires the wearer, and that troops tended not
to wear the kit in exercises for those reasons (`vzl_skalicky_1978`). The Osa has a filter-ventilation unit
(`mon_2112_80` p. 26, in `docs/research/OSA_VEHICLE_SYSTEMS_2026-11.md`); the PU-12M carries a DP-3B radiometer and a
chemical survey kit (`docs/PU12_DEVELOPMENT.md`); the division has a chemical defence unit
(`10_BRIEFING_FORCES_AND_NATION.md`). Not found: the cabin's overpressure, the filter's life, a citable gas-mask norm.

**Builds on.** The vehicle's own systems (`vehicle_systems.hpp`, `data/vehicles/osa_ak_systems.json`: the protection
switch and the blower, C7-C8); the skill dimensions and their multipliers like `stress_factor`
(`docs/crew/05_SKILL.md`); the intercom's intelligibility (`voice_comms.hpp`); the hatches and the jobs outside
(`data/vehicles/`, `crew_mobility.hpp`); a warning as a fact through the pipeline.

**Where it fits.** Phase 19 (health, heat), phase 20 (activities in kit) and 21.3 (doctrine per adversary). Not
planned.

**Effort and risks.** **M.** Risks: whether any faction uses chemical weapons is a war-level political decision the
factions' files do not make; the first form should be alarms and precautions only (no casualties), the use left to
the owner; one more thing for the crew to carry, so false alarms must be few enough to stay tense.

### 3.8 Rehearse tomorrow's raid: the trainer and the drill plan from the intelligence

**What the player does.** At the evening briefing the battery commander hears what the analysts make of the enemy ("the
dawn raider", "decoys first", helicopters along the river). Back at the post he orders tomorrow's drills: an hour on the
regiment's 9Ф632 trainer for 21-1's crew, with the instructor flying the expected raid; or a dry run of the ARM drill
at the vehicles. In a seat the player takes that drill (the trainer's instructor already exists). It costs rest and
keeps a vehicle off watch; it gives experience on that drill and, for a few days, quicker work on that pattern.

**Why it is engaging.** It joins three things the player already meets apart: the intelligence, the training and the
raid. When the expected raid comes and the crew handles it in the drill's times, the player sees why. It is also a short,
repeatable way into the drills inside the campaign, with a reason each time.

**Historical basis.** The 9Ф632 trainer let the instructor enter the air picture and change targets' behaviour while
the crew worked, with ECCM drills among its exercises (`flak11`; ePap in `samsim_thread`; `voenizdat_osa_1991`
pp. 201-204). The troops' SAM regiments fired live on a range at least every two years
(`mil_ru_pvo_sv_emba`, an excerpt; `flak11_aschuluk_frr11`); the NVA's Osa regiment was admitted to its firing of 1988
only after a four-week field camp, and in 1989 its batteries spent a week or more each at a fighter airfield training
against real MiG-21s (`flak11_frr11_chronik`); the Czechoslovak army moved to joint training with real aircraft in
1983, firing at aircraft that appear low and unexpected with little time to shoot among its aims (`vr_hadek_1984`).
Former Osa operators remember the norm for "excellent" as 13 s from designation to tracking by hand (`wrk_2pvo_msd_zrp`,
anonymous: an estimate). So the regiment's own practice was to train for the expected enemy's habits; what is new here
is choosing the drill from tomorrow's intelligence.

**Builds on.** `instructor.hpp` and `osa_trainer.json` (the instructor's actions; the drill as a scripted instructor);
the analysts' patterns (`air_war/campaign.hpp`, "what our side saw"; `FactKind::Intsum`); the activities of phase 20;
experience per seat (19.4); the drill master to grade the drill.

**Where it fits.** Phase 20 (training as an activity) and 19.4. Not planned: the drill's content chosen from the
intelligence, and a short-lived "practised" effect.

**Effort and risks.** **S-M.** Risks: the practised effect is a game value and must stay modest; the trainer is the
regiment's, so its hour costs a drive and a booking.

### 3.9 The reconnaissance drone: is it worth a missile?

**What the player does.** A small, fast drone crosses the battery's sector low on a programmed route, photographing.
The commander has seconds: fire (one or two of six missiles, the radar on, the battery perhaps revealed) or let it pass
and be photographed. Its film reaches the enemy only if the drone gets home.

**Why it is engaging.** A sharp dilemma that comes back, with stakes on both sides and both visible in the ledgers
already kept: reconnaissance denied is one of the player's two outcomes (`outcomes.hpp`, 14.6).

**Historical basis.** In 1985 the Pact's armies flew the Tu-143 «Рейс»: 8 m long, 875-950 km/h, photographing from
200-1,000 m, 60-80 km out on a programmed route and back to a parachute landing, about 13 minutes in the air
(`aviadejavu_tu143`); the Group of Soviet Forces in Germany had five squadrons of them, about 12 drones each
(`16va_reys`). NATO's armies flew the smaller CL-89 (3.7 m, about 740 km/h, about 60 km out, film by day and an
infrared linescan, parachute recovery), the Bundeswehr and the British Army among them (`wiki_cl89`, a pointer). A ČSLA
estimate of 1986 put 95-165 tactical reconnaissance drones opposite one front, up to about 275 drone sorties on the
first day and 150 a day after, based 5-50 km behind the line and working 20-180 km deep. It left them mainly to the
ground forces' own air defence, because fighters were inefficient against such small, short flights (`vr_mokras_1986`).
Their results had to be delivered within 45 minutes; small drones survived well because they were small, and could
also serve as decoys, some with infrared emitters imitating helicopters (`vr_zizla_fousek_1982`). The Osa's own
developers ran a study of defence against drones from 1980 whose results went straight into serial production, and in
1982 Israel sent drones at the SAMs supplied to Syria to make them spend missiles before the strike
(`korovin_tiv_2010`).

**Builds on.** 16.1 (photographs delivered only if the aircraft gets home), the enemy's air reconnaissance in its
picture (`air_war/intel.hpp`), the factions' aircraft files (a `recce` role), packages entering live
(`package_injector.hpp`), the basic models (`data/scenery/basic_models.json`), the freedom-of-action ledger
(`campaign/outcomes.hpp`).

**Where it fits.** Phase 16.1 and the factions' files. Not planned: drones as reconnaissance means.

**Effort and risks.** **S.** The Pact faction gets the Tu-143 and NATO the CL-89, each with its sourced figures; the
rebels and the neutral neighbour get none unless their files say otherwise. Risks: a drone's radar cross-section is
small, so its kill chance stays with the gameplay model's classes; the sortie rates are a front's, so a battery should
see a drone now and then, not hourly.

### 3.10 The inquiry: when it goes wrong

**What the player does.** After a friendly fire, a missile spent on a ghost, or a covered object struck while the
battery was not ready, a commission comes from the regiment or the division. It reads the journal, the board and the
log, and asks the crews. Its finding rests on the record: a crew that wrote down the notice it never got is cleared; a
journal with a gap leaves the blame on whoever was on duty. The player as commander answers; as a crewman, testifies.
The finding moves the regiment's trust and the careers.

**Why it is engaging.** It turns the record into something with high stakes, so writing things down well is part of
play. Mistakes become stories with consequences, not just lost points.

**Historical basis.** After the failed interception of the U-2's overflight of 9 April 1960 a commission
investigated and many generals and officers were punished (`orlov_1998_u2`). Friendly fire by Soviet-built SAMs was
common and its causes are on record: a MiG-19 shot down beside Powers' U-2 when a break-up read as jamming (1960,
`orlov_1998_u2`); an Egyptian Il-28 shot down in 1970 because it carried a withdrawn IFF set; a Strela-2 gunner who hit
an Egyptian airliner because the brigade's order made anything low near the coast an enemy, and was commended and given
ten days' leave for obeying it (`sovsekretno_2015_kavkaz`); Arab SAMs downing perhaps as many Arab aircraft as Israeli
ones in 1973 (`werrell_2005` p. 154, an estimate). In exercises up to a quarter of the targets engaged were our own
aircraft (`mt_turchin_coop`), and a fighter that attacked under SAM fire was counted lost to its own side
(`mt_lavrinovich_mdex` p. 12). No formal inquiry into a SAM fratricide was found; the airliner case shows what decided
one: the order the man could show he had.

**Builds on.** The regiment's check and trust (`campaign/report.hpp`); B10's friendly-fire trace (`command/own_air.hpp`);
the journal (`radio_journal.hpp`); the marks (`campaign/grading.hpp`); the career (P8); a scene (`command/scenes.hpp`).

**Where it fits.** Phase 18 and 21, P8's changes. Not planned.

**Effort and risks.** **M.** Risks: punishing a player for the game's own randomness; the finding must follow only the
records, so a careful crew is always cleared; the tone.

### 3.11 The fog and the forecast

**What the player does.** Each morning the division's weather bulletin reaches the battery through the pipeline: cloud
base, visibility, mist at dawn, fog with the coming warm front, the wind. On the plain in October, the morning mist
and a front's fog blind the TV sight and the observation post until they lift, but keep the neutral neighbour's day
jets at home (its file gives it neither night nor all-weather aircraft); NATO flies anyway. Rain means the tarpaulin
over the antenna unit, one more thing to pull off at the alarm. The commander plans maintenance and sleep on the
forecast, and it is sometimes wrong.

**Why it is engaging.** Weather becomes a signal the player reads and plans on, with consequences that differ by enemy.
Fog on the plain is also the setting's look.

**Historical basis.** Radiation fog is the plain's commonest kind: it forms after midnight, is reported most at
06 UTC, usually clears soon after sunrise, and comes on calm days. Fog peaks in December and January; October is a
month of mist (visibility 1-5 km), and in October fog comes mostly with warm or occluded fronts. Mist was at its worst
of the whole record in the 1980s, from sulphate pollution, with about half as much again in the north-east
(`cseplo_2019_fog`, in the Hungarian Meteorological Service's journal). An Osa veteran in Poland kept the antenna unit
under a laced tarpaulin through the autumn rain, pulled off at readiness No. 1; starting up with it on broke the
search radar's antenna (`airbase_ek32_2012`, p. 2). No figure for the TV sight in haze was found; Koschmieder's law
with the fog's water content (`kunkel_1984`) gives one.

**Builds on.** The weather (`weather.hpp`; meteorological visibility and Koschmieder's law already in the TV sight,
`docs/EM_ARCHITECTURE.md`); the air war's weather by day (`weather.mode`, the share of days not clear by month) and the
factions' night and all-weather flags (`docs/air_war/01_FACTIONS.md`); the safe windows by adversary
(`07_BETWEEN_FIGHTS.md` §7); a fact through the pipeline.

**Where it fits.** Phase 20's scheduling and 21.1's reach; tracks R and T for the look. Not planned: fog and the
forecast as a fact.

**Effort and risks.** **S-M.** Risks: fog in Unreal is a presentation cost; the forecast's error is a game value.

### 3.12 Homes on the map

**What the player does.** Every person in the battery comes from a place of the country map (a town, a village); the
player's character too. When the war strikes that place, the news reaches him as everything does, by the state radio, a
letter, a rumour, or not at all. His work changes (morale, phase 19), and his commander can answer: let him write, ask
the regiment for news, talk to him.

**Why it is engaging.** The player cannot change the war (the owner's rule), but the war reaches their people anyway.
It makes the abstract air war personal, through the pipeline, with no scripting: the strikes are the enemy's real
choices.

**Historical basis.** Conscripts made up most of the crews, called up twice a year (`10_BRIEFING_FORCES_AND_NATION.md`
§8); bad news from home is already one of morale's inputs (`06_THE_CREW_AS_PEOPLE.md` §3). Home was part of the
regulation's world: a letter to a soldier's home or former workplace about his service, read out before the formation,
was one of his rewards, and short leave home one of the highest (`dusvs_1975` arts. 22, 40); intakes came twice a
year, in April and October (`jandacek_dilci_nacviky_1986`), so an October battery has men a few weeks in uniform.

**Builds on.** The registry of people (`command/people.hpp`) and phase 19's roster; the country map's settlements
(`country_map.hpp`); the air war's strikes on towns and their civilian casualties (`02_WHAT_WE_DEFEND.md`, the faction's
`collateral_sensitivity`); `FactKind::Press`, `Mail`, `Rumour`.

**Where it fits.** Phase 19 (19.1's roster, 19.2's morale). Not planned: a home place per person and the war's events
routed to it.

**Effort and risks.** **S** once phase 19's roster exists. Risks: melodrama; keep it to sober forms (the news, a
letter, a request to the regiment) and to the war's real events.

### 3.13 The battery's MANPADS section as a seat

**What the player does.** The textbook's battery has three MANPADS launchers (`voenizdat_osa_1991` p. 226;
`10_BRIEFING_FORCES_AND_NATION.md`). The player takes a Strela-2M gunner's place on the battery's flank, in the sector
the commander gave the section: watching by eye along the helicopter line, told of targets on the battery net or by the
section leader, identifying by eye, waiting for the seeker's tone, firing, and reporting. The Osa's crews and the PU-12M
depend on him for what comes in under their radars.

**Why it is engaging.** A short, physical role with no console to learn: a fun first way into the battery, a contrast
with the Osa's instruments, and a reason to understand the battery's sectors and its net. It is teamwork from outside
the vehicle.

**Historical basis.** The battery's composition (`voenizdat_osa_1991` p. 226); the MANPADS section's sector in the
combat order (`03_THE_BATTERY_MISSION.md`); the Strela-2's launch sequence and flight (`wiki_manpads`, `mis_sams`,
`ru_wiki_sams`); the ground observer's eye (`humrro_1968_ground_observer`, already used for perception). An Osa
veteran remembers two Strela crews covering his launcher's position (`airbase_ek32_2012`, p. 2). ČSLA exercises found
that units on high ground struggled to see attack helicopters at about 30 m against broken ground, and named the
battery's own observers as the source of low-level warning (`vr_strelka_1989`, four years after the period). Former
operators list the battery's MANPADS section with three launch mechanisms (`wrk_2pvo_msd_zrp`); the NVA's Osa duty
forces of 1987-90 kept two Strela-2s at the PU-12 (`flak11_dhs`); its regimental air defence batteries trained Strela
gunners in eight-week courses (`msr7_frabttr`).

**Builds on.** The Strela-2 teams that already fight in the air battle checks (track B; the missions menu's "NATO
flights low over a Strela-2 team"); the munitions' shapes (`scenery/munitions.hpp`); the ground observer's eye
(`air_war/perception.hpp`); the crew menu and the battery net (`radio_nets.hpp`); the walk (`crew_mobility.hpp`).

**Where it fits.** A new seat in phase 19.5's "whom the player plays". Not planned: a playable MANPADS gunner.

**Effort and risks.** **L.** A new weapon system with its own lesson, the seeker's tone and its limits (sun, cloud,
the target's aspect). Risks: scope (a second weapon before the Osa's campaign is played through); the Strela-2M's
seeker data from public sources is thin, so its chances stay with the gameplay model.

## 4. Smaller ideas

Each is a line or two of work or of design, noted so it is not lost. None is in a plan.

| Idea | What | Builds on |
|---|---|---|
| A missile that does not leave | A hang-fire or a motor failure at launch: the launch console's lamps say so, the crew's drill for it, the next missile; the technical battery hears of the batch | The launch console (`data/procedures/osa_ak.json`), `faults.hpp`, `stocks.hpp` |
| Traffic and refugees on the march | Requisitioned trucks, carts and people leaving the towns slow a column; the traffic regulators' points matter | Track G's traffic side (`ScenarioRunner::TrafficSide`), the commandant's regulators (`11_BATTERY_LIFE_PROPOSAL.md` §5.3) |
| The vehicle's own temper | Each launcher has a block its crew knows to be weak, and the crew's knack for it (a person's knowledge, lost when he leaves) | `faults.hpp` per vehicle, phase 19's people |
| The enemy's leaflets and broadcasts | NATO's or the Pact's leaflets and radio in the nation's language, collected by the political deputy; a morale input through the pipeline | `FactKind::Press`, `Rumour`; phase 19 morale |
| The commander's working notebook | A dated page beside the working map where the player writes what they want to remember; it is a record, so the разбор and an inquiry can read it | `command/held_map.hpp`, `radio_journal.hpp`'s dictation |
| A stranger at the position | A villager asking questions near the dummies: the guard's report, the special department's warning; the enemy's agents (`03_INTELLIGENCE.md` §2) made visible | The chain's posts, the enemy's agents in `air_war/intel.hpp` |

## 5. A suggested order

1. **3.2 and 3.1 first.** They change how the existing campaign feels (the wait, the end of a fight) and need nothing
   that is not built: the director, the records, the marks, the briefings' scenes.
2. **3.4 and 3.3's first form** (the papers and the wreck), which add decisions inside the sessions that already run.
3. **3.5 with track O's next campaign work**, and 3.6 with it (the inspector's marks and the regiment's table are the
   same machinery).
4. **The rest with the phases they lean on**: 3.7, 3.8, 3.11 and 3.12 with phases 19-20; 3.9 with 16.1; 3.10 after 3.1
   and B10; 3.13 when a second weapon is wanted.

Each would get its own short design note and roadmap row once the owner picks it, as track G and track O did.

## 6. Research left open

What the three research passes did not find (details in `docs/research/GAMEPLAY_RESEARCH_2026-12.md` §12); each is a
game value, labelled as one, until a source turns up:

- **Norms and grades** (3.1, 3.5, 3.6): a Soviet book of norms for the troops' air defence (the inspector's minutes);
  the grading of an army SAM battery's live firing (found only for the national air defence); how a battery's
  socialist competition was scored; the «Молния» sheet in air defence units.
- **Downed airmen** (3.3): a Pact rule for hunting and holding them; what captured maps and interrogation gave air
  defence; a period NATO figure for the share recovered.
- **Ghosts** (3.4): a Pact account of birds or balloons on the scope; how the Osa's moving-target filter treated birds
  and rain; bird cross-sections from Vaughn's tables; a Hungarian climatology of ducting.
- **Kit and faults** (3.7, §4): the Osa's cabin overpressure and filter life; a citable gas-mask norm; any failure rate
  or repair time for an Osa subsystem or a missile at launch.
- **Recognition** (3.10, 3.13): a Pact recognition course of the 1980s; a rule on firing on sight alone.
- **Hungarian sources**: searches in Hungarian found nothing on any of these; a pass by a Hungarian reader (the army's
  journals, *Haditechnika*) would be the next step.

Worth reading next: the Polish readiness plan's time-norm table (IPN BU 3523/18), the Bundesarchiv file DVH 19/158808,
the 1975 internal service regulations on the alarm, and Shazly's *The Crossing of the Suez* on fratricide in 1973.
