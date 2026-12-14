# SAM3D — shared agent instructions

SAM3D is a first-person Unreal Engine 5 simulator of a Soviet 9K33M2 Osa-AK battery in the 1980s. The project rebuilds the console and procedure mechanics of SAM Simulator v930.2 with the creator's blessing. Start with `docs/BRIEFING_2026-10.md` and `docs/research/OSA_RESEARCH_2026-10.md` for the research basis and owner decisions; use `docs/DEVELOPMENT_ROADMAP.md` for current scope and sequence.

## Where to look

- `simcore/`: engine-independent, header-only C++17 simulation. `simcore/include/simcore/` contains radar, missile, aircraft, procedures, crew, campaign, command, air war, ground war, navigation, scenery and effects.
- `simcore/tests/`: dependency-free C++ tests and `header_check.cpp`.
- `prototype/`: Python mirror for models also implemented there.
- `unreal/SAM3D/`: UE5 presentation, input, UI and animation; see `unreal/README.md`.
- `data/`: sourced system, procedure, scenario, campaign and presentation inputs.
- `docs/`: research, decisions, architecture and roadmap. `docs/SOURCES.md` defines source tiers and citations.
- `tools/`: setup, validation, Unreal and modelling utilities.

## Non-negotiable design rules

- **The simulation decides; Unreal presents.** Outcomes and game logic belong in simcore. `USimWorldSubsystem` steps it at a fixed rate; never step it from actor ticks. Player and NPC crew work the same `simcore::ControlPanel` through the procedure/crew systems.
- simcore is header-only C++17, standard library only: no Unreal types, third-party dependencies, exceptions or RTTI. Avoid identifiers that collide with Windows/Unreal macros. Use SI units with suffixes; ENU is x=East, y=North, z=Up. Unreal coordinate conversion belongs in `USimWorldSubsystem`.
- Keep Python prototype behaviour in sync when both implementations model the same thing. Add focused tests for changed behaviour; physics tests should use hand calculations or reference tables. Treat compiler warnings as errors.
- System data needs a source and confidence. Prefer public, declassified operator-country documents and historical records; record disagreements and explain the chosen value. Label gameplay placeholders. Follow the source policy and any explicitly documented owner exception in `docs/SOURCES.md`.
- Never commit SAM Simulator's original art, sounds, data or executable. Reference material belongs in the ignored `reference/` area. Check third-party asset licences before adding art.
- Historical equipment, doctrine, weapons and scenery must fit the scenario's year. Gate equipment by service date and distinguish period evidence from later or modern references.

## Crew, information and player knowledge

- Teamwork between crew is a core design pillar. Every action has an owning seat, prerequisites, knowledge and communications. See `docs/crew/README.md` and `docs/crew/09_IMPLEMENTATION_PLAN.md`.
- The player's character knows only information delivered to them through instruments, people and communications. Do not add omniscient HUD knowledge. Route new information through the command/information pipeline in `simcore/command/`.
- The written record is the war's memory: reports and plans derive from what posts recorded, not hidden simulation truth. Preserve source, age and uncertainty as information moves between posts.
- A crew member is always in a physical place. Movement outside vehicles follows real paths and takes time; do not teleport crew.
- Route crew speech through the callout bus/router and the communications model; do not broadcast directly to every seat. Respect headset, radio, net, range and jamming state.
- NPC actions at a seat go through `ScenarioRunner::NpcDoes(seat, SeatDuty)`. `NpcAt` is for choosing who speaks and how quickly, not for gating an act. The helper previews the NPC move and must not invent separate behaviour rules.
- Crew knowledge of emission regime follows what was communicated to each crew/commander; do not read scenario doctrine directly inside crew behaviour.

## Crew pillars (project owner, 16 Oct 2026; `docs/crew/README.md`)

1. Teamwork with NPC crewmates is paramount.
2. Two halves of the game: *in the crew*, the player is one member learning the drill and each seat; *in command*, the player gives the orders, first for the single Osa, then for the battery.
3. Every action and command is mapped and interconnected: an owner seat, preconditions that are other seats' actions or knowledge, and a callout that tells the others. Nothing is done by "the vehicle". Knowledge moves only through instruments and voice; no NPC acts on the truth.
4. Behaviour paths for every environment and outcome, with callouts, instructions and commands for every action (`docs/crew/03_*`, `04_*`, `data/crew/<system>_crew.json`). A new callout or order needs a place in its crew data's `"menu"`.
5. Skill levels from progression affect reaction, speed and accuracy everywhere (`docs/crew/05_SKILL.md`, `data/crew/skill_levels.json`).
6. The drill master (`simcore/drill_master.hpp`, `docs/crew/06_*`) gives the ideal next move for every seat from any state; it is the training reference.
7. Interdependence is mapped: to lock a target someone must know where it is and someone must have driven within reach (`docs/crew/02_INTERDEPENDENCE.md`).

After changing crew behaviour, consoles or missions, run `helper_coverage` and read its Gaps (`docs/crew/14_HELPER.md`). A direct act inside the NPC commander's think checks `!shadow_`.

## simcore and Unreal conventions

- In simcore, never use identifiers that Unreal or Windows define as macros: `check`, `verify`, `ensure`, `PI`, `TEXT`, `IN`, `OUT`, `ERROR`, `near`, `far`, `small`, `interface`, `min`, `max`, `DELETE` (`simcore/tests/header_check.cpp` enforces it). Warnings are errors (`-Wall -Wextra -Wshadow -Wconversion -Werror`, MSVC `/W4 /WX`).
- ENU `z` is not altitude far from the origin: use `LocalFrame::AltitudeOf`. Degrees only at API edges (`FromDegrees`, `DegToRad`).
- Unreal: Epic coding standard (tabs, `F`/`U`/`A`/`E` prefixes, `b` for bools), categories `SAM3D|...`. Unreal includes simcore only through `SimCoreIncludes.h`. Convert coordinates only through `USimWorldSubsystem::EnuToUnreal` / `UnrealToEnu` (ENU m to Unreal cm, X=North, Y=East). After changing Unreal C++, ask the owner to build unless the engine path is known.

## The map, routes and the war

- `data/maps/pannonia.json` is the only source of truth for where things are. Its settlements, landmarks and sites are places by id; theatre objects, prepared positions, front points and our chain's places name one (`"at"`) and stand at its point (`docs/fronts/F1_ANCHORS_AS_BUILT.md`). The Kesmark range is a district of it and must keep agreeing (`simcore/tests/test_country_map.cpp`).
- Units stand where their commanders' orders put them; never hand-place them. Fix the decision that explains the state, not the symptom.
- Routes are derived from the map's data at load and asked between anchors by id, never authored or saved as node numbers. Changes in play are overlays a unit plans on only once it believes them. A battery order is carried by a means to a person; no vehicle acts on an order its commander did not hear.
- The player cannot significantly change the wider war. They change two outcomes, measured in ledgers: the survival of the assets they protect and the enemy's freedom of action. One enemy at a time; the strategy layer stays thin; every objective has a traceable why. Rebuilding needs teams, materials, transport and time, all targetable. The player learns the front only through reports.

## Terrain and the look

- The look target is Kingdom Come: Deliverance II's countryside (`docs/scenery/LOOK_TARGET.md`, traits K1-K14), judged with the place's photographs. Its screenshots stay in git-ignored `reference/look/kcd2/`: never committed, traced or recreated. Hill country with valleys is required, made in simcore's ground.
- Test plots first, then recipes as data (`data/scenery/recipes/`) applied by rule; never place or paint the map by hand. The ground stays simcore's mesh (no Landscape or terrain plugin). Relief over about 0.5 m and anything that hides a man is simcore's and is drawn at every quality setting (`docs/scenery/TERRAIN_ROADMAP.md`).
- Free assets only, each registered with its licence (`data/scenery/assets.json`, `tools/check_assets.py`) and fetched only with the owner's say-so. Never claim or buy assets on the owner's accounts; list candidates for the owner.
- For the fictional nation, judge scenery by eye against photographs, not real-world statistics. This does not relax sourcing for systems, crews and doctrine.

The full repo map and command list are in `docs/HANDOFF.md` sections 4 and 5.

## Modelling and collaboration

- For equipment built from photographs, follow `docs/MODELLING_FROM_PHOTOS.md` and `.agents/skills/model-from-photos/SKILL.md`. For whole interiors, use the holistic photo comparison process documented in `docs/OSA_INTERIOR_HOLISTIC.md`.
- Work from a dedicated branch/worktree. Never have two agents edit the same checkout concurrently. Share durable project lessons in `docs/agents/notes/` and keep `docs/HANDOFF.md` current; chat memory is not shared context.
- Hand work across through the branch and written handoff: summarize changed files, decisions, remaining work and any checks actually run. Do not claim checks that were not run. Follow the user's instructions about commits, pushes and tests.
- Before a broad build, run the lightweight header check for simcore changes and fix its errors first. For broader validation, use the relevant commands in `tools/verify.ps1` or `tools/verify.sh`; run only what the task calls for.

## Shared project notes

Read `docs/agents/notes/README.md` for durable lessons on stacked changes, validation order, NPC coverage, evidence and period constraints. Add a note there when a project lesson will help future work; keep machine, account and other private setup details out of this public repository.

## Starting and handing over work

Read [the shared project guide](docs/agents/PROJECT.md) for the record of decisions, research, roles and cross-worktree review. Check the current branch and any local handoff before editing.
