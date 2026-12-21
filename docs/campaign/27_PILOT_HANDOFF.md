# Who is steering the fighter?

## Raven 90, day 1

In the Fishbed NATO recording (fingerprint `d1efaf23`), tail 6 led tail 7 against the Raven 90 F-4G pair. Use the objective view and inspect tail 7 at 5,170,020 ms. The times below belong to that recording only.

| Clock | Pilot and ground control |
| --- | --- |
| 05:24:00 | No. 7 accepted an unconfirmed 56-second-old sighting as a destination. [Vector discipline](26_VECTOR_ORDERS.md) subsequently removed this behaviour. |
| 05:24:44 | No. 7 reported commitment. The sector acknowledged the hold. No. 6 committed two seconds later. |
| 05:25:44 | The controller received No. 7's status update. |
| 05:25:52 | Last independent fix on Raven 90-2 before the turn. The offset put the radar on standby. |
| 05:26:04 | No. 6 passed a fix from 05:26:00. In the old ranking a nearer 05:25:08 report beat the update, even though the pilot discarded reports older than 45 seconds. |
| 05:26:10 | The 18-second local memory expired. No. 7 entered Rejoining, called Disengaged and the controller resumed control. |
| 05:26:12 | The dormant assignment took over. The course swung from about 033° at 05:26:08 to 302° at 05:26:20. |
| 05:26:18–28 | Another call, renewed commitment at :20, steering change at :22 and local detection at :28. The next actual controller vector arrived at 05:29:30. |

The sortie stayed labelled CAP. Its Vector phase describes the assignment. A drawn return leg or a CAP label alone does not establish that the pilot was flying a racetrack. No. 7 took the lead at 05:28:22 as No. 6 withdrew. No. 7 regrouped at 05:36:46 and began recovery at 05:37:08.

## Pilot state and controller knowledge

| State | Who steers |
| --- | --- |
| Mission, Cautious | The pilot follows the route or an accepted order. A warning can raise attention. |
| Committed, Close fight | Local manoeuvre, protection or weapon support owns the controls. |
| Reacquiring | A committed fighter briefly searches along its last observed course. Routine guidance stays suspended. |
| Evasive | Defensive action interrupts the task. Reassess it when the warning clears. |
| Rejoining | Resume the mission. A Pannonian patrol retires the previous intercept and heads back to station pending fresh guidance. |
| Recovering | Return constraints take priority over a new intercept. Immediate defensive action remains available. |

The controller has a per-aircraft record of the last successfully received status. The national picture uses reports. Neither needs to read the pilot's internal state to decide whether to send a routine vector. The pilot separately decides whether to accept it. A missed transmission can produce a declined order. This abstraction shares the hold across the control network and does not simulate separate busy lists at every command post.

Commitment, a transition into or out of search, and release prompt an update. Successful busy reports hold routine vectors for 90 seconds, renewed every 60 seconds. Missed reports retry after 10 seconds while relevant. Warnings can still get through. Select a fighter in Objective with Radio and Sorties enabled, then click the GCI line to read the last received status. The map shows the active manoeuvre point. The filed route remains available separately.

A new report on the same aircraft replaces an older one before range is scored. An expired report cannot block one on another aircraft. A fresh supporting call about the same flight allows up to 42 seconds since the last independent observation, otherwise 30 seconds. The normal 18-second track memory counts toward that budget. A call neither refreshes a local fix nor authorises firing. The search uses the pilot's own observations, releases offset radar silence and respects the national boundary, fuel, damage and return constraints. A continuing tactical task or a warning can interrupt the search. These timings are game parameters.

The new save flag is `tactical_handoff`. Older saves default it off. Live pilot control, recurrent combat and vector discipline are prerequisites. See `simcore/tests/test_review.cpp` for the dropout, failed-call and inbox cases and `tools/review/pilots.py` for the recording audit.

## Historical basis and limits

The US [1985 assessment of Soviet air defence](https://www.cia.gov/readingroom/docs/CIA-RDP88B00745R000100140025-7.pdf#page=88) describes GCI leading until target acquisition and pilot takeover. The [East German fighter account](https://www.yojik.eu/languages/DLI/German/Flamric/Vol%2012%20East%20German%20Land%20and%20Air%20Forces.pdf#page=82) similarly describes guidance into onboard radar range. A [Soviet account published in 1987](https://www.booksite.ru/avia/1987/1987_11.pdf#page=20) records a pilot calling “Есть захват!” (lock acquired). A lock report alone does not establish permission to fire or a universal Pact handoff phrase. Pannonian dialogue describes the intended action in English.

The [US Navy F-8 tactical manual](https://georgewright.site/assets/documents/f8TacManual_A.pdf#page=145) distinguishes taking control with JUDY from requesting further direction after losing contact. A [later US multiservice glossary](https://thommos.com/downloads/falcon4/pdf/ms_brevity.pdf#page=16) confirms the situational-awareness role of the controller after JUDY. The NATO game call uses this US convention. “Contact lost, searching, retain control” and “Disengaged, request control” are explanatory game text. No single verbatim drill is assumed across all countries or periods.

## Recording checks

Use `python tools/review/pilots.py` with the recording paths. These are the 24-hour seed 6 runs before and after this change. The baseline is the vector discipline build, not the older Fishbed recording. Both sides are included. A rapid return means the next recorded state after Rejoining is Committed or Close fight within ten seconds.

| Measure | NATO before | NATO after | Pact before | Pact after |
| --- | ---: | ---: | ---: | ---: |
| Projected or area orders during local control | 1 | 0 | 3 | 0 |
| Routine vectors during copied holds | 0 | 0 | 0 | 0 |
| Rapid returns, all purposes | 53 | 22 | 51 | 58 |
| Following assignment expiry | 29 | 6 | 29 | 13 |
| Returning to investigate | 40 | 16 | 49 | 35 |
| Returning to separate from a threat | 11 | 4 | 0 | 21 |

Reason for release and purpose on return are different breakdowns of the same transitions. The campaigns diverge as decisions change. These counts neither establish a general performance rate nor identify every turn as a mistake. Some Pact pilots repeatedly resumed separation when a fresh visual report followed a confidence drop. Inspect raid/6/2/member/1 around 33,030,000 ms in the new Pact recording. In the new NATO run inspect tail 6 from 05:23:00 through 05:23:08 for an example of retained control and reacquisition.
