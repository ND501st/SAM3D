# Command posts

Data for the battery and regiment command posts (roadmap phase 7), loaded by `simcore/pu12.hpp`. A scenario names one
with its top-level `"command_post"` (e.g. `"command/pu12.json"`).

| File | What |
|---|---|
| `regiment_radars.json` | Library of the regiment's radar types (P-19, P-40) that feed the PU-12M: range and antenna height, cited. A scenario's `"c2.regiment"` block places them; the PU-12's board then holds only the targets some radar covers (within range, above its horizon) |
| `pu12.json` | PU-12M battery command post: the plotting board's update period, range rings, the radar battery's tactical number and the post's navigation errors |
| `aspd_u.json` | The PU-12M's ASPD-U when the player's vehicle is the post (`simcore/command_post.hpp`): 100 targets, 12 semi-automatic tracks at 2-3 s each, heights in 0.2 km steps and three zones, speeds in 12.5 m/s steps, the IT-45's three scales, the telecode's cycle and the R-407's reach, the plotter's time per mark, the radiotelephonist's journal (a line, the short form under load, his memory), and the navigation errors oriented, not oriented and driving (the KP-4's 1 %) |

| `battery_tactics.json` | The battery's march spacing, threat spacing, short-halt offset, combat formation (pairs), halts and speeds; the drills' numbers (river standoff, speed afloat, ambush dwell), the TZM's 12 missiles and its fuel for the launchers (an estimate), the fuel truck's 3.8 m³ (roadmap 7.3, 7.5; `video_osa`, unverified, and estimates) |
| `prepared_positions.json` | A prepared position's echo factors (emplacement, nets), the dummies' echo and the time to leave the emplacement (roadmap 7.6; estimates) |
| `chain_pannonia.json` | Our side's chain of command around battery 21 (`docs/command/02_CHAIN_OF_COMMAND.md`): 38 posts from the national air defence sector and the army's chief of air defence to vehicle 21-1's driver, the Kesmark garrison commandant, civil defence, the police, the militia and the village council, each with a holder, a home place, a superior, links and the means of signal it has; the routines (briefings, visits, courier runs, the news). Loaded by `simcore/command/data.hpp` |
| `places_pannonia.json` | Where they sit (`docs/command/05_PLACES.md`): the small city of Novo Varosd, the town of Kesmark, five villages, the works, the regiment's and the division's posts, the radar posts, the air base; on the air war's theatre, the battery's places moving with it |
| `signal_means.json` | The means of signal between people (`docs/command/03_MEANS.md`): in person, runners, despatch riders, courier runs, field and town telephones, radio, the early-warning net, the teleprinter, sirens, the field post, the state radio; and how an NPC relays (`utin_2018`; speeds and times estimates) |
| `oob_pannonia.json` | Our side's **order of battle** (`simcore/command/oob.hpp`; the nation on the map, N0): the services (the General Staff, the Ground Forces, the National Air Defence, the Air Force, the rear services, the Interior ministry) and every unit under them as a tree, each with the chain's posts that lead it, the theatre objects it appears as, its equipment (every type a basic model id, `data/scenery/basic_models.json`, N3) and its establishment. Filled from `docs/campaign/10_BRIEFING_FORCES_AND_NATION.md` §4-9 (N2): 97 units, each owning its objects in the nation's theatre (`data/air_war/theatre_pannonia_nation.json`). Every military object of that theatre belongs to one unit and every post to at most one (`tests/test_country_map.cpp`) |
| `battery_orders.json` | The battery's orders carried by a means (`simcore/command/battery_orders.hpp`, roadmap G10.2-G10.5): the R-123M's warm-up and transmitter times (`r123m_training`), how far flags and lamps are read and the time to pass a signal down the column, speech and a direct telephone's times, one speaker at a time on the net, and the giver's rule for a silence (estimates and game values); the runner's pace comes from `signal_means.json`'s messenger |
| `intercept.json` | **Our radio intercept service** for the enemy's air radio (track B, B9; `simcore/command/intercept.hpp`, `docs/air_battle/09_COMMS_AND_INTERCEPT.md` sections 4-5): the tiers' delay and error rates, the fast road's times (the liaison's five minutes, a doubt checked by telephone, a call relayed untranslated), the posts (the centre with every language, two forward posts with one or two), and where the enemy's own listeners stand by faction (`PlaceEnemyListeners`). Game values ordered by `osipov_2013`, `nsa_purple_dragon_1993`, `npic_1981_intercept` and `bischoff_fufutakl`; the posts' chiefs and liaisons are in `chain_pannonia.json` and their places in `places_pannonia.json` |
| `own_air.json` | **Our aviation** (track B, B10; `simcore/command/own_air.hpp`, `docs/air_battle/08_OUR_FIGHTERS.md`): our fighters' `hot_phase` (B11, the enemy factions' block without alert pools or authority: `docs/air_battle/10_FACTIONS.md` sections 6-7), the fighter regiments' readiness states and their take-off times (`fm_100_2_1_1984`), the duty's rule table (pairs at readiness 1 and 2 by day and night, more on a raid warning, the scramble's reach), the airborne-alert zones and the pursuit limit (`mt_turchin_coop`), our GCI's channels, picture age and error (`vizh_tikshaev_pvo`, `mt_1973_nvn`), a notice's coding work per hop and its corridor (`mt_franchuk_front`), the IFF change's job and the pilot's missed change, the cooperation defaults (`mitronin_1976`) and what the enemy learns of our corridors. Game values where marked. A scenario's `"own_air"` block names it |
| `iff_codes.json` | The Kremniy-2M's codes (`soviet_iff`): 12 filters, 1-8 in peace and 9-12 in war, changed every 1-6 hours by a schedule; the day's table as a paper carried by hand, issued the evening before (a game value). `command::IffSchedule` draws a day's changes from it; a crew or post without the table keeps the code it had |
| `c2_sources.json` | Library of other early-warning and command sources (EWR voice net, division early-warning net, neighbouring battery, observation post, data link) the crew can switch to; the PU-12 stays the main source |

A scenario's `"c2"` block makes instances (`id`, library `type`, `position`, `net`, `link_range_m`, `outages`) and sets the commander's policy (`primary`, `active`, `auto_fallback`, `fallback_order`, `presets`, `select_s`, `retune_s`, `primary_stable_s`, `heard_life_s`). Triggers: `c2_source` (change source, or `"none"`), `c2_fail`, `c2_restore`. A player changes source with `ScenarioRunner::RequestC2Source`. See `docs/research/EM_C2_SOURCES_2026-10.md`.

When the player's vehicle is the PU-12M itself, the scenario has a `"post"` block instead of `"command_post"`:
`{ "board": "command/pu12.json", "aspd": "command/aspd_u.json", "library": "command/regiment_radars.json", "regiment":
{ "position", "radars": [ { "id", "type", "position" } ], "outages": [ { "from_s", "to_s", "reason", "kind" } ],
"command_net_mhz", "telecode_mhz", "telecode_return_mhz", "mast", "messages": [ { "at_s", "text" } ] }, "radar": { "type",
"position" }, "radios": { "r111_presets_mhz": [4], "own_nets_mhz": { "fug1": ... }, "prepared", "repeat_s", "repeats",
"notes" } }`. The regiment's command post sends its radars' picture by telecode while the post is within the R-407's
reach of it and its net is on the air; with the frequency plan (`telecode_mhz`, `post.radios`) and a console that binds
its sets (`"radios"`, `data/procedures/README.md`) the R-407 itself must be on that channel (`simcore/radio_sets.hpp`,
`data/systems/pu12m_radios.json`), and an outage of `"kind": "interference"` jams the channel instead of taking it off
the air. The regiment's `messages` are said on its command net (`command_net_mhz`) and heard on the post's R-111, repeated
`repeats` times `repeat_s` apart until it receipts them. `r111_presets_mhz` are the R-111's four presets (0 for none,
the first the net), `own_nets_mhz` the post's R-123Ms (their transmissions can trip the R-111's input protection), and
`prepared` false leaves the sets' scales and drums for the crew to set; `radar` is one cabled to the post (the primary picture). The regiment's radar
battery also reads its picture out on the air-picture voice net (FuG-1, `aspd_u.json` `air_net_*`), out to the board's
200 km. The post's board is written by its own plotter, what he hears on that net first, then the IT-45, one mark at a
time (`ScenarioRunner::Post`, `PostScope`, `PlayerPlot`; `docs/research/PLOTTING_BOARD_2026-10.md`).

Every value is `{"value": ..., "source": "...", "confidence": "..."}`, cited like `data/systems/` (`docs/SOURCES.md`).

The board (`samsim_osa` p20) writes each target once a minute as a four-digit number (the radar battery's tactical
number, then a sequence number) and its height in hectometres over a two-digit code: the tens digit is the type
(0 jamming, 1 friend, 2 training target, 3 border violator, 4 supervisor, 5 own target, 6 rule violator, 8 enemy,
9 no IFF), the ones digit the formation size. The training target's 2 is the Soviet report's index ("учебная воздушная
цель", `bguir_tsp`); SAM Simulator has 7 for a practice target and 2 for "identified" (owner's decision, 19 Oct 2026:
the written source's 2). 7 is left unassigned. A scenario target gives its type with `"board_type"` (default:
1 for a friend, else 9) and its formation with `"formation"` (default 1). With the radars silent, the vehicle crews
aim by the designations the battery commander has given them (roadmap 7.2) instead of the truth: each target inside `designation_range_m` is read out by voice on every plot, one message at a time (`operator_delay_s`, `message_s`), and the vehicle commander passes it on (`pass_on_s`). A designation is a minute old at worst, off by the post's navigation error, and the crew only has it once it is passed on. The debrief logs each one ("Commander ... designation 6201: azimuth 00-71, range 45 km, height 12 hm").
