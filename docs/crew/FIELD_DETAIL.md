# Field detail at Kesmark

18 December 2026 · Pannonia play branch · Roadmap 8.14, G4, G7 and phase 20

## Playing the detail

Choose **Drills → Field detail at Kesmark**. Start as the deputy commander. The drill gives you a quiet two-hour window, a cold vehicle and a second pair of hands. It ends on the scenario clock. Go back to the menu at any time. Construction also works at suitable halts in local missions with a vehicle and an available NPC.

| Control | Action |
| --- | --- |
| Semicolon | Open or fold the work sheet. Folding it leaves the current job running. |
| Comma and period | Select a line. |
| Slash | Confirm the selected line. |
| F | Take the next physical step at a hatch or wheel. During a guided walk, turn back to your seat. |
| Shift+F | From a seat, follow the full route to the ground. From outside, board and sit down. |
| X | Stop a guided ground walk. A climb finishes before you can stop. |
| M | Look for the pencilled circle on the held map, subject to normal map access. |
| Ctrl+Z, Alt+Z, Shift+Z | Speed up, slow down and return to normal time. The rest of the simulation continues too. |

1. **Form the pair from your seat.** Select the right side for the first run. The party uses the vehicle's actual exits. Wait at the map case for your partner. A seat already occupied by a player or busy on a drill is unavailable. The NPC commander stays free for command duties.
2. **Agree on a priority.** Choose the post shelter first for earlier access to timber. Choose the dugout first for earlier rest. Stay together for the oral work briefing and readback. The pair run their own detail within the halt. Formal battery orders still come through the existing campaign briefing and papers.
3. **Work in stages.** Each completed stage stops for your decision. Mark the corners, raise the canvas, fit the map board and log. At the cut, lift the turf, excavate and dress the banks. A pair with shovels can finish the banks without transport. Walk away and work stops. Return within reach and earshot to resume, or pause to do something else. M and the rendezvous line help you find the site.
4. **Receive a load.** With the post shelter complete and a clear approach, arrange timber delivery. The lorry can arrive while you dig. Pause or finish a stage, meet the driver, unload together and release the lorry. The roof requires both the cut and the timber. A site with foot access only can never take a delivery.
5. **Take a break.** Rest by the banks or under the roof. At the case, play double-six block dominoes or the matchstick game. In dominoes each player has seven tiles. Match either end and empty your rack, or hold fewer pips if both pass. There is no draw pile. The tiles nearest you show your hand. Your partner’s tiles stay face down. With matches, take one to three and leave the last for your partner. Neither game uses stakes. Campaign recovery has a shared one-hour cooldown. Winning grants no extra benefit.
6. **Return.** Stand down to bring the pair back. If recalled, return yourself with Shift+F. Rejoin from a halt within 100 m. At a campaign checkpoint the site, work amounts, priority and remaining recovery cooldown survive. After loading, form a new pair and rebook a pending delivery. The checkpoint does not retain a game in progress. If the lorry is still waiting, return to the site and unload before striking camp. Striking the camp requires a second confirmation and discards that site.

## Evidence and liberties

| Decision | Basis | Limits |
| --- | --- | --- |
| Walking, boarding, hatch closure and roadside access | [Soviet general regulations, 1979 edition](https://djvu.online/file/qIpQTTciwFvow), drill arts. 31, 157–161 and 166. See [mounting research](../research/MOUNTING_2026-10.md). | The right-shoulder restriction is explicit. The game's symmetric traffic-side rule, climbing durations and seat-specific routes are estimates. The regulation permits several BTR exits. It does not identify a single route through the fitted PU-12M. |
| Osa access and the halt | The project's approved 1991 Osa textbook, pp. 173–174, 207 and 236. [Vehicle study](../research/OSA_BOOK_WWP_2026-11.md) and [crew paths](13_OUT_OF_THE_VEHICLE.md). | The textbook postdates the scenario. Its two-hour upper limit concerns a meal halt. The drill borrows that window for training. It supplies no construction norm. |
| Briefing and local post | [Command research](../research/CHAIN_OF_COMMAND_RESEARCH_2026-10.md), [posts](../research/COMMAND_POSTS_2026-11.md), [campaign briefing](../campaign/10_BRIEFING_FORCES_AND_NATION.md). | The PU-12M remains the battery command vehicle. A case on a box, a canvas workspace, and the two-person work readback are dramatic simplifications. Building the shelter confers no command authority or radio capability. |
| Labour and materials | [Battery life research §4](../research/BATTERY_LIFE_RESEARCH_2026-10.md), [activities](../campaign/07_BETWEEN_FIGHTS.md), [proposal §§5.4 and 5.8](../campaign/11_BATTERY_LIFE_PROPOSAL.md). | The local works crew uses the existing Ural cargo art. The load and driver are represented by a timed dispatch, final approach, wait and unloading. There is no depot allocation, excavator, fuel consumption or independent driver body. |
| Rest and recreation | [Soviet internal service regulations](https://militera.lib.ru/regulations/russr/1975_uvs/index.html), arts. 189 and 322–323 in the [1979 compilation](https://djvu.online/file/qIpQTTciwFvow). [Museum record for dominoes](https://ar.culture.ru/ru/subject/domino-1). | Camp duties, rest and free-time games have period support. The museum example is earlier. Neither source establishes these exact games, rules, roster or routines in an Osa unit. |

All work times, labour multipliers, morale adjustments, survey radii, truck availability and game rules are **gameplay estimates**. At unit effort the post takes five minutes, the cut thirty, unloading two and roofing ten. The two-hour drill is deliberately compressed. The three-hour machine estimate in the G4 data concerns a vehicle emplacement and is inapplicable here.

## Implementation and testing

- `simcore/field_party.hpp` owns the work sheet, earned labour, local lorry and games. `ScenarioRunner` checks place, voice, duties, halt, drill and recall on its fixed step. The player and partner are drawn from their existing movers. A partner's new duty takes priority. The work sheet represents the pair's decisions locally. It adds no new broadcast voice lines.
- The survey samples a patch and final lorry lane against the ground, standing obstacles, water and roads. It prefers a usable approach within the selected sector. This is local survey logic. It does not validate the entire foot route or a cross-country truck journey.
- Campaign saves carry one site per runner. The Osa and post store separate sites. The pair can work with an attached delivery crew, but two independently played crews cannot share a project. The drill does not write a campaign checkpoint.
- Unreal draws progressive above-ground earth banks, a roof, canvas and tools. The dugout suggests a cut as in `SimPositionWork`. There is no terrain excavation, walkable interior, collision, concealment or protection benefit. The crew can take a break at the site.
- Run the simcore header check, crew mobility and missions tests, then helper coverage. For a development build use `/Game/Maps/KesmarkRange?SimMission=field_detail?SimSeat=deputy_commander` and `-SimFieldCheck=<capture-folder>`. The scripted drill uses the same field orders, fixed steps and guided camera. Check the log for the return with closed hatches and inspect the eight frames. Manual keyboard testing remains a separate check.
