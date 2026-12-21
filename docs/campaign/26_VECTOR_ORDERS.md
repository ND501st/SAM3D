# From reported position to fighter orders

Campaign time uses hours, east and north use metres. The course shown as heading in a report is the observer's estimate of travel over the ground. The objective aircraft icon can show a different nose angle.

## Observations

* A radar set keeps its own measured returns per aircraft. A sweep before a usable baseline can update position without erasing an existing course. The first isolated return has no course. The algorithm discards implausible speeds and uses a 10 to 120 second baseline. The sector and national desks can refine the reported motion using their own observations. Members of a formation have separate baselines.
* Ground watchers need two positions in visual reach with line of sight. A 10 second interval gives a rough direction with error by role and visibility. The report still goes through the delay and corroboration rules. It has no measured speed. A nominal 175 m/s scales its small, bounded contribution to patrol planning. A lone checked civilian report has zero planning weight and observer reports cannot vector a fighter.
* Pilots report a grid and an estimated course derived from observations. A radio relay preserves the observation time. Ground control and airborne warning posts can form their own course from multiple observations before speaking to a distant crew. A heading by itself supplies neither an identification nor permission to fire.
* Reported directions are rounded to 45, 15 or 5 degrees according to motion confidence. Presence confidence, position error and motion confidence are separate. Campaign Review retains a fixed measured point and the reported direction. The map uses a dot when the report explicitly lacks a heading. Older logs retain their historical events.

## Assessment and control

Patrol planning uses a bounded forecast of the sector where the traffic is heading. The effect declines with age and ends at three minutes. The retained observation stays at its original position. The sector can separately solve a projected intercept using target velocity, fighter speed, observation age, motion confidence and a seeded uncertainty draw. The decision also checks national boundaries.

A failed projection, a very uncertain solution or a repeat observation cannot initiate an intercept or renew an existing order. New estimates compete against the remaining quality of the accepted solution. Changing radar sites or identifying another member of the same flight can maintain an intercept. A different flight in the same raid cannot take over a fresh solution. A stream of unusable reports cannot postpone the two-minute expiry. Routine CAP retains its own station.

The same distinction applies to alert launches, airborne updates, visiting fighter diversions, the pilot's manoeuvre selection and escort awareness. Direct visual or onboard contact, evasive action and specific support duties remain independent. A generic radio call can put a pilot on watch. It cannot become a waypoint. The controller normally holds isolated reports and can send a nearby warning inside 12 km if recent, relevant and not redundant. This advisory is limited per receiver and subject. Confirmed controller tracks on visiting nets can travel farther. Direct peer calls and explicit escort relief keep separate delivery rules.

The confidence weights, distances, timeouts, observer errors and forecast horizons are game estimates. The saved campaign flag `vector_discipline` enables the changes. Older saves retain the old routing rules. No additional aircraft or new sensors are required.

## Verification

Run `python tools/review/vectors.py --check <recording.samlog>` against current tactical campaigns. Omit `--check` to compare older campaigns. The audit counts controller transmissions, projected orders, fallback orders, turns on unconfirmed reports and reports with heading by source. Also run the air picture, pilot, patrol, battery and emissions audits and `tools/review/radar.cjs` on the bundled HTML. The SimCore review tests cover timed reports, heading conventions, receiver filtering, competing solutions and replay.
